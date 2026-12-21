/*
 * radio_iwl.c - Las Wi-Fi de Intel de la familia 7000 (Wireless-AC 7265,
 * 7265D, 3165 y 3168: la del ASUS GL553VD; y las 7260 y 3160: la 7260 del
 * Dell Chromebook 11 3120) para el Wi-Fi de Hispa-DOS, con el firmware de
 * Intel (iwlwifi-7265D-29.ucode; iwlwifi-7260-17.ucode en la 7260), que hace
 * él mismo casi todo:
 * aquí está lo que hace iwlwifi de Linux por encima de él, escrito de nuevo
 * (iwlwifi es GPL-2.0/BSD; de allí solo se toman los hechos: los números de
 * los registros, los bits, la forma de las órdenes y su orden; lo de cada
 * paso dice de qué función de Linux 6.6 sale):
 *
 *   - el transporte PCIe «gen1» (pcie/trans.c, rx.c, tx.c): despertar la
 *     tarjeta (prepare_card_hw, apm_init), la cola de recepción (256 RBD,
 *     el «rb_stts»), las colas de envío (TFD de 128 octetos), la carga del
 *     firmware por el canal de servicio del FH, sección a sección, y el
 *     planificador (SCD) cuando el firmware dice ALIVE;
 *   - la capa MVM (mvm/fw.c, nvm.c, scan.c, sta.c): la imagen INIT (leer la
 *     MAC del NVM, calibrar y guardar el «PHY DB»), la imagen RT (devolverle
 *     el PHY DB, las antenas, DQA, la estación auxiliar, el país por LAR) y
 *     el ESCANEO, que hace el firmware (la orden LMAC: SCAN_OFFLOAD_REQUEST,
 *     porque este firmware no tiene el escaneo UMAC). Las balizas llegan
 *     como dos paquetes, el del PHY (0xC0, la señal y el canal) y la trama
 *     (0xC1), y van a la gestión 802.11 de siempre (w80211.c).
 *
 * ETAPA 1 (23/11/2026): encontrar la tarjeta, cargar el firmware, escanear y
 * ver las redes.
 *
 * ETAPA 2 (28/11/2026): CONECTARSE (mvm/mac-ctxt.c, binding.c, quota.c,
 * sta.c, time-event.c, tx.c, rs.c, power.c; pcie/tx.c). En bss(), con el
 * punto de acceso que elige w80211.c: el contexto MAC 0 (una estación, con
 * su BSSID), el PHY 0 a su canal, el BINDING 0, la estación 0 (ADD_STA v7),
 * su cola por DQA (la 5, la de gestión: por ella van la gestión y los datos
 * sin QoS, como en Linux; SCD_QUEUE_CFG en el FIFO de voz) y un TIME_EVENT
 * para que el firmware se quede en el canal mientras se autentica y se
 * asocia (se pide otro si acaba antes). Asociado: la estación con su AID, el
 * LQ_CMD (sin adaptación de velocidad: de la más alta del punto de acceso a
 * la más baja), el MAC asociado (con el DTIM de su baliza), TIME_QUOTA (todo
 * el tiempo para el binding 0), el filtro de balizas apagado, MAC_PM_POWER
 * sin ahorro, y fuera el TIME_EVENT. Al soltarlo: la cola (vaciada antes),
 * REMOVE_STA, la cuota, el binding; el MAC se queda sin BSSID. Las tramas
 * salen con TX_CMD por la cola 5 (TFD + 3 TB: los primeros 20 octetos
 * copiados, el resto de la orden con la cabecera 802.11, el cuerpo; la tabla
 * de octetos del planificador al día; el firmware numera); lo recibido
 * (REPLY_RX_PHY + REPLY_RX_MPDU) va a w80211_rx tal cual, desde r_sondear y
 * no desde dentro de atiende() (w80211 puede llamar a bss(), que manda
 * órdenes y vuelve a atiende()).
 *
 * EL CIFRADO, EN wpa.c (clave = NULL): las tramas llegan a w80211 cifradas y
 * se mandan ya cifradas (TX_CMD sin sec_ctl; el firmware, sin claves), como
 * iwlwifi con «swcrypto=1». Se ha elegido así, y no CCMP en el firmware
 * (ADD_STA_KEY), porque es lo que se puede hacer bien sin la tarjeta: el
 * CCMP de wpa.c es el de las Broadcom y las Atheros, probado con sus
 * renovaciones (la clave vieja que sigue valiendo un rato, el paso 4 con la
 * vieja, las de grupo alternando el KeyID, el PN contra las repetidas), y al
 * firmware solo se le pide que pase las tramas sin tocarlas; con el firmware
 * cifrando habría que acertar a ciegas las ranuras de las claves, los bits
 * del estado de lo descifrado, la cabecera CCMP que deja y el orden de poner
 * y quitar claves en cada renovación, y el modelo solo diría que se hace lo
 * que se cree. La CPU del ASUS (un Core de 7.ª generación) cifra con AES lo
 * que da el Wi-Fi sin notarse. iwl_pon_clave (ADD_STA_KEY) se queda, sin
 * usar, para cuando se quiera.
 *
 * LO QUE SOLO SE SABRÁ EN EL ASUS (WIFI.LOG): «TIME_EVENT ... en marcha» (si
 * no, el firmware no estaría en el canal al autenticarse), que lleguen la
 * autenticación y la asociación («802.11: autenticado», «asociado»), «iwl:
 * asociado (AID ...)», el acuerdo de 4 pasos y, si algo no va, «el firmware no
 * acepta ...», «el firmware rechaza una orden: error ..., orden NN» o «la cola
 * 5 está llena» (el firmware no contesta a TX_CMD). Sin Smart FIFO
 * (REPLY_SF_CFG_CMD): se usa lo que traiga el firmware. Sin interrupciones:
 * se sondea en cada vuelta del servicio.
 *
 * LA 7260 Y LA 3160 (21/12/2026; el Dell Chromebook 11 3120 «Candy»:
 * 8086:08B1, subsistema 8086:C470). Son de la misma familia y van con el mismo
 * controlador; su firmware es el 17 (iwlwifi-7260-17.ucode e
 * iwlwifi-3160-17.ucode: el último que publicó Intel para ellas). Lo que
 * cambia, y de dónde sale cada cosa:
 *   - Lo de la TARJETA (cfg/7000.c de Linux: lo dice el ID del PCI, como
 *     allí): «host_interrupt_operation_mode» en las dos (el bit 31 de
 *     CSR_INT_COALESCING al poner la recepción, y el oscilador que cuenta el
 *     despertar de L1, OSC_CLK, en apm_init) y «lp_xtal_workaround» solo en
 *     la 7260 (al parar la tarjeta, en vez del reinicio de siempre, dejar
 *     encendido el cristal de bajo consumo: xtal_bajo). La 7265 no lleva
 *     ninguna de las dos.
 *   - Lo del FIRMWARE (lo dicen sus TLV de capacidades, no su número): el 17
 *     tiene DQA (la cola de órdenes es la 0, igual), ADD_STA v7, el escaneo
 *     LMAC y las mismas órdenes de asociarse que el 29, pero NO tiene LAR:
 *     no se le manda MCC_UPDATE (no la conoce) y los canales que valen son
 *     los de su NVM; ni «MPLUT» en la convivencia con el Bluetooth. Con el
 *     29 sigue todo como estaba.
 *   - Las antenas, las del firmware (PHY_SKU): dos en la 7260 y la 7265, una
 *     en la 3160 (TX_ANT, la recepción del escaneo y del contexto PHY).
 * Del subsistema, Linux saca además si es de una banda o sin 11ac: aquí no
 * cambia nada (se escanea y se asocia en 2,4 GHz con 802.11b/g).
 *
 * No depende de Linux ni del equipo: la tarjeta se ve por «struct iwl_plat»
 * (iwl.h). En WIFI.BIN la pone radio_iwl_pc.c; en el anfitrión, el modelo
 * de la tarjeta de tests/wifi/iwl_modelo.c (castel/pruebas.sh, parte 54).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
#include "nucleo.h"
#include "iwl.h"
#include "iwl_fw.h"

/* ------------------------------------------------------------ registros */
#define CSR_HW_IF_CONFIG	0x000
#define CSR_INT_COALESCING	0x004
#define CSR_INT			0x008
#define CSR_INT_MASK		0x00C
#define CSR_FH_INT_STATUS	0x010
#define CSR_RESET		0x020
#define CSR_GP_CNTRL		0x024
#define CSR_HW_REV		0x028
#define CSR_GIO			0x03C
#define CSR_UCODE_DRV_GP1_CLR	0x05C
#define CSR_MBOX_SET		0x088
#define CSR_SHADOW_CTRL		0x0A8
#define CSR_GIO_CHICKEN		0x100
#define CSR_DBG_HPET_MEM	0x240
#define CSR_DBG_LINK_PWR	0x250
/* (la 7260) los registros compartidos del APMG, por el CSR (leer: el
 * registro con un 2 en los bits 29:28 a CTRL y el valor sale en DATA;
 * escribir: el valor a DATA y el registro con un 3 a CTRL) */
#define CSR_SHR_CTRL		0x0EC
#define CSR_SHR_DATA		0x0F4
#define CSR_MONITOR_CFG		0x214
#define SHR_APMG_XTAL_CFG	0x1C0
#define SHR_APMG_DL_CFG		0x1C4
#define SHR_APMG_GP1		0x1DC
#define HBUS_MEM_WADDR		0x410
#define HBUS_MEM_WDAT		0x418
#define HBUS_PRPH_WADDR		0x444
#define HBUS_PRPH_RADDR		0x448
#define HBUS_PRPH_WDAT		0x44C
#define HBUS_PRPH_RDAT		0x450
#define HBUS_WRPTR		0x460

#define HW_IF_NIC_READY		0x00400000
#define HW_IF_PREPARE		0x08000000
#define HW_IF_HAP_WAKE_L1A	0x00080000
#define GP_MAC_CLOCK_READY	0x00000001
#define GP_INIT_DONE		0x00000004
#define GP_MAC_ACCESS_REQ	0x00000008
#define GP_GOING_TO_SLEEP	0x00000010
#define GP_XTAL_ON		0x00000400
#define HW_IF_PERSISTENTE	0x40000000
#define INT_COAL_MODO_ANFITRION	0x80000000	/* IWL_HOST_INT_OPER_MODE */
#define GP_RFKILL_RADIO_ON	0x08000000
#define INT_FH_RX		0x80000000
#define INT_HW_ERR		0x20000000
#define INT_FH_TX		0x08000000
#define INT_SW_ERR		0x02000000
#define INT_ALIVE		0x00000001

/* FH (la base es 0x1000) */
#define FH_RSCSR0_STTS_WPTR	0x1BC0
#define FH_RSCSR0_RBDCB_BASE	0x1BC4
#define FH_RSCSR0_WPTR		0x1BC8
#define FH_RSCSR0_RDPTR		0x1BCC
#define FH_RCSR0_CONFIG		0x1C00
#define FH_RCSR0_RBDCB_WPTR	0x1C08
#define FH_RCSR0_FLUSH		0x1C10
#define FH_RSSR_RX_STATUS	0x1C44
#define FH_KW_MEM_ADDR		0x197C
#define FH_TCSR_CONFIG(c)	(0x1D00 + 0x20 * (c))
#define FH_TCSR_BUF_STS(c)	(0x1D08 + 0x20 * (c))
#define FH_SRVC_SRAM_ADDR	0x19C8
#define FH_TFDIB_CTRL0		0x1948
#define FH_TFDIB_CTRL1		0x194C
#define FH_TX_CHICKEN		0x1E98
#define FH_TSSR_TX_STATUS	0x1EB0
#define FH_SRVC		9

/* periferia */
#define APMG_CLK_EN		0x3004
#define APMG_CLK_DIS		0x3008
#define APMG_PS_CTRL		0x300C
#define APMG_PCIDEV_STT		0x3010
#define APMG_RTC_INT_STT	0x301C
#define LMPM_CHICK		0xA01FF8
#define OSC_CLK			0xA04068
#define SCD_SRAM_BASE		0xA02C00
#define SCD_DRAM_BASE		0xA02C08
#define SCD_TXFACT		0xA02C10
#define SCD_QUEUE_RDPTR0	0xA02C68
#define SCD_QUEUE_STATUS0	0xA02D0C
#define SCD_GP_CTRL		0xA02DA8
#define SCD_AGGR_SEL		0xA02E48
#define SCD_EN_CTRL		0xA02E54

/* las órdenes (grupo 1 salvo DQA, grupo 5) y las notificaciones (grupo 0) */
#define N_ALIVE			0x01
#define N_ERROR			0x02
#define N_INIT_COMPLETE		0x04
#define C_PHY_CONTEXT		0x08
#define C_ADD_STA_KEY		0x17
#define C_ADD_STA		0x18
#define C_SCD_QUEUE_CFG		0x1D
#define C_SCAN_LMAC		0x51
#define C_PHY_CFG		0x6A
#define N_PHY_DB		0x6B
#define C_PHY_DB		0x6C
#define N_SCAN_COMPLETE		0x6D
#define C_POWER_TABLE		0x77
#define C_NVM_ACCESS		0x88
#define C_TX_ANT		0x98
#define C_BT_CONFIG		0x9B
#define N_RX_PHY		0xC0
#define N_RX_MPDU		0xC1
#define C_MCC_UPDATE		0xC8
#define C_DQA_ENABLE		0x00	/* grupo 5 */
/* (ETAPA 2) asociarse y mandar tramas */
#define C_REMOVE_STA		0x19
#define C_TX			0x1C	/* y su respuesta, en la cola de la trama */
#define C_MAC_CONTEXT		0x28
#define C_TIME_EVENT		0x29
#define N_TIME_EVENT		0x2A
#define C_BINDING		0x2B
#define C_TIME_QUOTA		0x2C
#define C_LQ			0x4E
#define N_MISSED_BEACONS	0xA2
#define C_MAC_PM_POWER		0xA9
#define C_BEACON_FILTER		0xD2

#define NRBD		256		/* el anillo de recepción */
#define NRB		64		/* búferes de verdad: la ranura s usa el s % NRB */
#define RBTAM		4096
#define NTFD		256
#define NCMD		32		/* los «primeros TB» de las órdenes */
#define TROZO		0x8000		/* lo que se carga de una vez del firmware */
#define CMDTAM		8192
/* (ETAPA 2) la cola de las tramas: con DQA, la de gestión de la estación
 * del punto de acceso (IWL_MVM_DQA_MIN_MGMT_QUEUE, la 5, en el FIFO de voz):
 * por ella van, como en Linux, la gestión y los datos sin QoS (los que manda
 * w80211.c); la estación del punto de acceso es la 0; el contexto MAC, el
 * PHY y el «binding», el 0 */
#define QT		5
#define FIFO_VO		3
#define STA_AP		0
#define NTX		32		/* tramas en vuelo en la cola 5 */
#define TXTAM		2432		/* por trama: la orden (4 + 56), la cabecera 802.11 y el resto */
#define NDIF		32		/* tramas recibidas que esperan a w80211.c */
#define DIFTAM		2400

/* ------------------------------------------------------------ el estado */
static const struct iwl_plat *P;
static const struct iwl_fw *FW;
static const char *modelo = "Intel";
static d32 hw_rev;
/* lo propio de la 7260 y la 3160 (cfg/7000.c: por el ID del PCI) */
static int con_osc;		/* host_interrupt_operation_mode: las dos */
static int con_xtal;		/* lp_xtal_workaround: solo la 7260 */
static int ant_tx = 3, ant_rx = 3;	/* las antenas que dice el firmware (PHY_SKU) */
static o8 *ctl;			/* RBD (1 K) en 0, rb_stts en 0x400, primeros TB (32 x 64) en 0x800 */
static d32 ctl_f;
static o8 *rbs; static d32 rbs_f;
static o8 *tfd[3]; static d32 tfd_f[3];	/* las colas 0 (órdenes), 1 (la auxiliar) y 5 (las tramas) */
static o8 *bc; static d32 bc_f;
static o8 *kw; static d32 kw_f;
static o8 *cmd; static d32 cmd_f;
static o8 *trozo; static d32 trozo_f;
static int rx_lee, rx_wptr = -1;
static int wp0;			/* la cola de órdenes (la 0) */
static int esperando, esp_idx, resp_listo, resp_n;
static o8 resp[2048];
static int alive, alive_ok, init_completo, escaneando;
static d32 scd_base;
static o8 ultima_phy[0x44]; static int hay_phy;
static d32 tx_bien, rx_tramas, rx_malas, errores_fw;
static int vivo;
static struct radio iwlr;
/* el PHY DB de la imagen INIT, para devolvérselo a la RT */
#define MAX_PHYDB 48
static struct { p16 tipo, n; d32 en; } phydb[MAX_PHYDB];
static int n_phydb;
static o8 phydb_datos[65536];
static d32 phydb_usado;
static o8 canal_flags[14];	/* 2,4 GHz: 1 vale, 2 escaneo activo */
/* (ETAPA 2) */
static o8 *txb; static d32 txb_f;	/* NTX búferes de TXTAM y, detrás, sus primeros TB (NTX x 64) */
static int wp5, rp5, tx_vuelo, tx_llena_dicha;
static d32 tx_mal, tx_vel;		/* tx_vel: la última velocidad buena (en medios Mbit/s) */
static struct {
	int hay, asociado;
	o8 bssid[6];
	int canal, intervalo, ranura_corta;
	o8 vels[16]; int nvel;
	p16 aid;
	/* la última baliza suya: para el DTIM del contexto MAC */
	int baliza, dtim_cuenta, dtim_periodo, dtim_pendiente;
	c64 tsf; d32 hora;
} ap;
static int mac_puesta, binding_puesto, sta_puesta, cola_puesta, quota_puesta, lq_puesta;
static int te_vivo, te_espera;
static d32 te_uid, te_cuantos, te_t;
static int canal_pedido = 1;
/* lo recibido espera aquí a w80211.c: no se le da desde dentro de atiende()
 * (w80211 puede llamar a bss(), que manda órdenes y vuelve a atiende()) */
static o8 dif[NDIF][DIFTAM];
static p16 dif_n[NDIF]; static signed char dif_s[NDIF]; static o8 dif_c[NDIF];
static int dif_cab, dif_fin;
static d32 dif_perdidas;
static int descifrada_dicha;
static void tx_resp(int idx, const o8 *d, int n);
static d32 te_n_uid = 0xFFFFFFFFu, te_n_accion, te_n_estado;	/* la última TIME_EVENT_NOTIFICATION */
static void te_aplica(void);

static d32 R(d32 r) { return P->lee(r); }
static void W(d32 r, d32 v) { P->pon(r, v); }
static void PON_BITS(d32 r, d32 m) { W(r, R(r) | m); }
static void QUITA_BITS(d32 r, d32 m) { W(r, R(r) & ~m); }
static d32 PR(d32 a) { W(HBUS_PRPH_RADDR, (a & 0xFFFFF) | (3 << 24)); return R(HBUS_PRPH_RDAT); }
static void PW(d32 a, d32 v) { W(HBUS_PRPH_WADDR, (a & 0xFFFFF) | (3 << 24)); W(HBUS_PRPH_WDAT, v); }
static void PPON(d32 a, d32 m) { PW(a, PR(a) | m); }
static void PQUITA(d32 a, d32 m) { PW(a, PR(a) & ~m); }
static p16 le16(const o8 *p) { return p[0] | (p[1] << 8); }
static d32 le32(const o8 *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((d32)p[3] << 24); }
static void pon16(o8 *p, p16 v) { p[0] = v; p[1] = v >> 8; }
static void pon32(o8 *p, d32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* espera a que (registro & m) == v, hasta «us» microsegundos */
static int espera_reg(d32 r, d32 m, d32 v, d32 us)
{
	d32 t;

	for (t = 0; t <= us; t += 10) {
		if ((R(r) & m) == v)
			return 0;
		P->espera_us(10);
	}
	return -1;
}

/* ------------------------------------------------------- el «NIC access» */
/* Como apmg_wake_up_wa de Linux para la 7000: se pide una vez y se tiene
 * mientras la tarjeta esté en marcha (sin ahorro de energía; se sondea) */
static int coge_acceso(void)
{
	PON_BITS(CSR_GP_CNTRL, GP_MAC_ACCESS_REQ);
	if (espera_reg(CSR_GP_CNTRL, GP_MAC_CLOCK_READY | GP_GOING_TO_SLEEP, GP_MAC_CLOCK_READY, 15000) < 0) {
		hl_log(0, "iwl: la tarjeta no da acceso a sus registros (GP_CNTRL %08X)\n", R(CSR_GP_CNTRL));
		return -1;
	}
	return 0;
}

/* -------------------------------------------- despertar (pcie/trans.c) */
static int lista_hw(void)		/* iwl_pcie_set_hw_ready */
{
	PON_BITS(CSR_HW_IF_CONFIG, HW_IF_NIC_READY);
	if (espera_reg(CSR_HW_IF_CONFIG, HW_IF_NIC_READY, HW_IF_NIC_READY, 50) == 0) {
		PON_BITS(CSR_MBOX_SET, 0x20);	/* OS_ALIVE */
		return 0;
	}
	return -1;
}

static int prepara(void)		/* iwl_pcie_prepare_card_hw */
{
	int i;
	d32 t;

	if (lista_hw() == 0)
		return 0;
	PON_BITS(CSR_DBG_LINK_PWR, 0x80000000);
	P->espera_us(2000);
	for (i = 0; i < 10; i++) {
		PON_BITS(CSR_HW_IF_CONFIG, HW_IF_PREPARE);
		for (t = 0; t < 150000; t += 500) {
			if (lista_hw() == 0)
				return 0;
			P->espera_us(500);
		}
		P->espera_us(25000);
	}
	hl_log(0, "iwl: la tarjeta no se deja preparar (HW_IF_CONFIG %08X)\n", R(CSR_HW_IF_CONFIG));
	return -1;
}

static int apm_init(void)		/* iwl_pcie_apm_init, la 7000 */
{
	PON_BITS(CSR_GIO_CHICKEN, 0x20000000 | 0x00800000);
	PON_BITS(CSR_DBG_HPET_MEM, 0xFFFF0000);
	PON_BITS(CSR_HW_IF_CONFIG, HW_IF_HAP_WAKE_L1A);
	PON_BITS(CSR_GIO, 0x00000002);		/* sin L0s */
	PON_BITS(CSR_GP_CNTRL, GP_INIT_DONE);
	if (espera_reg(CSR_GP_CNTRL, GP_MAC_CLOCK_READY, GP_MAC_CLOCK_READY, 25000) < 0) {
		hl_log(0, "iwl: el reloj de la tarjeta no arranca (GP_CNTRL %08X)\n", R(CSR_GP_CNTRL));
		return -1;
	}
	if (coge_acceso() < 0)
		return -1;
	if (con_osc) {
		/* (la 7260 y la 3160) el oscilador que cuenta el tiempo de salir
		 * de L1, forzado (OSC_CLK_FORCE_CONTROL): así, leyéndolo dos veces
		 * antes y dos después, que es como lo quiere la tarjeta */
		PR(OSC_CLK);
		PR(OSC_CLK);
		PPON(OSC_CLK, 0x8);
		PR(OSC_CLK);
		PR(OSC_CLK);
	}
	PW(APMG_CLK_EN, 0x200);			/* DMA_CLK_RQT */
	P->espera_us(20);
	PPON(APMG_PCIDEV_STT, 0x800);		/* L1_ACT_DIS */
	PW(APMG_RTC_INT_STT, 0x10000000);
	return 0;
}

static void sin_interrupciones(void)
{
	W(CSR_INT_MASK, 0);
	W(CSR_INT, 0xFFFFFFFF);
	W(CSR_FH_INT_STATUS, 0xFFFFFFFF);
}

static int arranca_hw(void)		/* _iwl_trans_pcie_start_hw */
{
	if (prepara() < 0)
		return -1;
	PON_BITS(CSR_RESET, 0x80);		/* SW_RESET */
	P->espera_us(6000);
	if (prepara() < 0 || apm_init() < 0)
		return -1;
	sin_interrupciones();
	W(CSR_INT_MASK, 0x80);
	return 0;
}

static int prepara(void);

static d32 shr_lee(d32 r)		/* iwl_trans_pcie_read_shr */
{
	W(CSR_SHR_CTRL, (r & 0xFFFF) | (2u << 28));
	return R(CSR_SHR_DATA);
}

static void shr_pon(d32 r, d32 v)	/* iwl_trans_pcie_write_shr */
{
	W(CSR_SHR_DATA, v);
	W(CSR_SHR_CTRL, (r & 0xFFFF) | (3u << 28));
}

/* (la 7260) iwl_pcie_apm_lp_xtal_enable: al parar la tarjeta, en vez del
 * reinicio de siempre, se deja encendido su cristal de bajo consumo (el «LP
 * XTAL», que un reinicio apaga): sin él la tarjeta parada y sin firmware
 * gasta de más, y es como la deja Linux antes de cargar la otra imagen. Los
 * pasos, en su orden: pedir el cristal (XTAL_ON), reiniciar y volver a
 * tomarla, despertarla (INIT_DONE y el reloj), dejar la «persistencia» (para
 * que otro reinicio no lo apague), pedir el cristal también al APMG,
 * reiniciar otra vez, encender el LP XTAL (APMG_GP1), apagar el reloj de la
 * línea de retardo, el modo persistente, soltar INIT_DONE, el monitor de los
 * recursos del cristal, y soltar las dos peticiones */
static void xtal_bajo(void)
{
	d32 xtal;

	PON_BITS(CSR_GP_CNTRL, GP_XTAL_ON);
	PON_BITS(CSR_RESET, 0x80);		/* SW_RESET, y volver a tomarla */
	P->espera_us(6000);
	if (prepara() == 0) {
		PON_BITS(CSR_GP_CNTRL, GP_INIT_DONE);	/* iwl_finish_nic_init */
		if (espera_reg(CSR_GP_CNTRL, GP_MAC_CLOCK_READY, GP_MAC_CLOCK_READY, 25000) == 0 && coge_acceso() == 0)
			goto sigue;
	}
	hl_log(1, "iwl: (!) la 7260 no despierta para dejar su cristal de bajo consumo: se para sin él\n");
	QUITA_BITS(CSR_GP_CNTRL, GP_XTAL_ON);
	return;
sigue:
	PQUITA(APMG_PCIDEV_STT, 0x200);		/* PERSIST_DIS, fuera */
	QUITA_BITS(CSR_GP_CNTRL, GP_MAC_ACCESS_REQ);
	xtal = shr_lee(SHR_APMG_XTAL_CFG);
	shr_pon(SHR_APMG_XTAL_CFG, xtal | 0x80000000);	/* XTAL_ON_REQ */
	PON_BITS(CSR_RESET, 0x80);
	P->espera_us(6000);
	if (prepara() < 0)
		hl_log(1, "iwl: (!) la 7260 no se deja tomar otra vez al dejar su cristal\n");
	shr_pon(SHR_APMG_GP1, shr_lee(SHR_APMG_GP1) | 0x00000004 | 0x80000000);	/* WF_XTAL_LP_EN | CHICKEN_BIT_SELECT */
	shr_pon(SHR_APMG_DL_CFG, shr_lee(SHR_APMG_DL_CFG) & ~0x00000100u);		/* DL_CLOCK_POWER_UP, fuera */
	PON_BITS(CSR_HW_IF_CONFIG, HW_IF_PERSISTENTE);
	QUITA_BITS(CSR_GP_CNTRL, GP_INIT_DONE);
	PON_BITS(CSR_MONITOR_CFG, 0x10);	/* MONITOR_XTAL_RESOURCES */
	QUITA_BITS(CSR_GP_CNTRL, GP_XTAL_ON);
	P->espera_us(10);
	shr_pon(SHR_APMG_XTAL_CFG, xtal & ~0x80000000u);
}

static void para_hw(void)		/* _iwl_trans_pcie_stop_device */
{
	int c;

	sin_interrupciones();
	PW(SCD_TXFACT, 0);
	for (c = 0; c < 8; c++)
		W(FH_TCSR_CONFIG(c), 0);
	espera_reg(FH_TSSR_TX_STATUS, 0x00FF0000, 0x00FF0000, 5000);
	W(FH_RCSR0_CONFIG, 0);
	espera_reg(FH_RSSR_RX_STATUS, 0x01000000, 0x01000000, 1000);
	PW(APMG_CLK_DIS, 0x200);
	P->espera_us(5);
	QUITA_BITS(CSR_GP_CNTRL, GP_MAC_ACCESS_REQ);
	PON_BITS(CSR_RESET, 0x200);		/* STOP_MASTER */
	espera_reg(CSR_RESET, 0x100, 0x100, 100);
	if (con_xtal) {				/* iwl_pcie_apm_stop, la 7260 */
		xtal_bajo();
	} else {
		PON_BITS(CSR_RESET, 0x80);
		P->espera_us(6000);
		QUITA_BITS(CSR_GP_CNTRL, GP_INIT_DONE);
	}
	PON_BITS(CSR_RESET, 0x80);
	P->espera_us(6000);
	prepara();
	sin_interrupciones();
	W(CSR_INT_MASK, 0x80);
	vivo = 0;
}

/* ------------------------------------------------ las colas (rx.c, tx.c) */
static void rx_init(void)
{
	int s;

	for (s = 0; s < NRBD; s++)
		pon32(ctl + 4 * s, (rbs_f + (s % NRB) * RBTAM) >> 8);
	memset(ctl + 0x400, 0, 16);
	W(FH_RCSR0_CONFIG, 0);
	W(FH_RCSR0_RBDCB_WPTR, 0);
	W(FH_RCSR0_FLUSH, 0);
	W(FH_RSCSR0_RDPTR, 0);
	W(FH_RSCSR0_WPTR, 0);
	W(FH_RSCSR0_RBDCB_BASE, ctl_f >> 8);
	W(FH_RSCSR0_STTS_WPTR, (ctl_f + 0x400) >> 4);
	/* activo, sin mirar el FIFO vacío, interrupción al anfitrión, RB de
	 * 4 K, el plazo 0x11 y el anillo de 2^8 */
	W(FH_RCSR0_CONFIG, 0x80801114);
	P->pon(CSR_INT_COALESCING, (R(CSR_INT_COALESCING) & ~0xFFu) | 0x40);
	if (con_osc)				/* (la 7260 y la 3160) su fallo al agrupar interrupciones */
		PON_BITS(CSR_INT_COALESCING, INT_COAL_MODO_ANFITRION);
	rx_lee = 0;
	rx_wptr = -1;
}

/* la tarjeta puede llenar las ranuras de rx_lee a wptr-1: como mucho NRB-1,
 * para que dos ranuras que comparten búfer no estén nunca a la vez */
static void rx_repone(void)
{
	int w = ((rx_lee + NRB - 1) & 0xFF) & ~7;

	if (w != rx_wptr) {
		rx_wptr = w;
		W(FH_RSCSR0_WPTR, w);
	}
}

static d32 cbbc(int q)
{
	return q < 16 ? 0x19D0 + 4 * q : q < 20 ? 0x1BF0 + 4 * (q - 16) : 0x1B20 + 4 * (q - 20);
}

static void tx_init(void)
{
	int q;

	PW(SCD_TXFACT, 0);
	W(FH_KW_MEM_ADDR, kw_f >> 4);
	for (q = 0; q < 31; q++)
		W(cbbc(q), tfd_f[q == 0 ? 0 : q == QT ? 2 : 1] >> 8);
	PPON(SCD_GP_CTRL, 0x00040000 | 0x00000001);
	wp0 = 0;
}

static void sram_pon(d32 a, d32 v)
{
	W(HBUS_MEM_WADDR, a);
	W(HBUS_MEM_WDAT, v);
}

static void tx_arranca(void)		/* iwl_pcie_tx_start, tras ALIVE */
{
	d32 b = PR(SCD_SRAM_BASE), i;
	int c;

	if (b != scd_base)
		hl_log(1, "iwl: (!) el SCD dice %08X y el ALIVE %08X: se usa el del SCD\n", b, scd_base);
	scd_base = b;
	W(HBUS_MEM_WADDR, scd_base + 0x600);
	for (i = 0; i < 0x87; i++)
		W(HBUS_MEM_WDAT, 0);
	PW(SCD_DRAM_BASE, bc_f >> 10);
	/* la cola de órdenes: la 0, en el FIFO 7 */
	PW(SCD_EN_CTRL, 0);
	PW(SCD_QUEUE_STATUS0, 0x00080000);
	PQUITA(SCD_AGGR_SEL, 1);
	wp0 = 0;
	W(HBUS_WRPTR, 0);
	PW(SCD_QUEUE_RDPTR0, 0);
	sram_pon(scd_base + 0x600, 0);
	sram_pon(scd_base + 0x604, 0x00400040);
	PW(SCD_QUEUE_STATUS0, 0x017F001F);
	PW(SCD_EN_CTRL, 1);
	PW(SCD_TXFACT, 0xFF);
	for (c = 0; c < 8; c++)
		W(FH_TCSR_CONFIG(c), 0x80000008);
	PON_BITS(FH_TX_CHICKEN, 2);
	PQUITA(APMG_PCIDEV_STT, 0x800);
}

/* ------------------------------------------------------- lo que llega */
/* (ETAPA 2) lo que el controlador necesita de las tramas del punto de
 * acceso, antes de dárselas a w80211.c: de sus balizas, el TSF, la hora de
 * la tarjeta y el DTIM (el contexto MAC asociado los pide: mac-ctxt.c,
 * iwl_mvm_set_fw_dtim_tbtt); de la respuesta a la asociación, el AID */
static void mira_trama(const o8 *t, int n)
{
	int i;

	if (!ap.hay || n < 24 || memcmp(t + 16, ap.bssid, 6) != 0)
		return;
	if ((t[0] == 0x80 || t[0] == 0x50) && n >= 36) {
		ap.tsf = 0;
		for (i = 7; i >= 0; i--)
			ap.tsf = (ap.tsf << 8) | t[24 + i];
		ap.hora = hay_phy ? le32(ultima_phy + 4) : 0;
		for (i = 36; i + 2 <= n && i + 2 + t[i + 1] <= n; i += 2 + t[i + 1])
			if (t[i] == 5 && t[i + 1] >= 2) {	/* TIM: la cuenta y el periodo del DTIM */
				ap.dtim_cuenta = t[i + 2];
				ap.dtim_periodo = t[i + 3] ? t[i + 3] : 1;
			}
		if (t[0] == 0x80)
			ap.baliza = 1;
	} else if (t[0] == 0x10 && n >= 30 && memcmp(t + 4, iwlr.mac, 6) == 0 && !(t[26] | t[27])) {
		ap.aid = (t[28] | (t[29] << 8)) & 0x3FFF;
	}
}

static void llega_trama(const o8 *d, int n)	/* REPLY_RX_MPDU_CMD */
{
	int bc_ = le16(d), senal = -100, canal = 0;
	d32 st;

	if (n < 4 + bc_ + 4 || bc_ < 24) {
		rx_malas++;
		return;
	}
	st = le32(d + 4 + bc_);
	if ((st & 3) != 3) {			/* CRC_OK y OVERRUN_OK */
		rx_malas++;
		return;
	}
	if (hay_phy) {
		int ea = ultima_phy[0x1C], eb = ultima_phy[0x1D];
		int sa = ea ? -ea : -128, sb = eb ? -eb : -128;
		senal = sa > sb ? sa : sb;
		canal = le16(ultima_phy + 0x16);
	}
	rx_tramas++;
	mira_trama(d + 4, bc_);
	/* (sin la clave en la tarjeta, lo cifrado llega tal cual: lo descifra
	 * wpa.c; si el firmware dijera que lo ha descifrado él, no cuadraría) */
	if (((st >> 8) & 7) != 0 && ((st >> 8) & 7) != 7 && (st & 0x800) && !descifrada_dicha++)
		hl_log(1, "iwl: (!) el firmware dice que ha descifrado una trama (estado %08X) y no tiene claves\n", st);
	if (bc_ > DIFTAM || (dif_fin + 1) % NDIF == dif_cab) {
		dif_perdidas++;
		return;
	}
	memcpy(dif[dif_fin], d + 4, bc_);
	dif_n[dif_fin] = bc_;
	dif_s[dif_fin] = senal;
	dif_c[dif_fin] = canal;
	dif_fin = (dif_fin + 1) % NDIF;
}

/* lo recibido, a w80211.c (desde r_sondear, fuera de atiende) */
static void entrega_diferidas(void)
{
	while (dif_cab != dif_fin) {
		int i = dif_cab;
		w80211_rx(dif[i], dif_n[i], dif_s[i], dif_c[i]);
		dif_cab = (dif_cab + 1) % NDIF;
	}
}

static void guarda_phydb(const o8 *d, int n)
{
	int t, l, i, grupo;

	if (n < 4)
		return;
	t = le16(d);
	l = le16(d + 2);
	if (l > n - 4 || !l)
		return;
	grupo = (t == 4 || t == 5) && l >= 2 ? le16(d + 4) : -1;
	for (i = 0; i < n_phydb; i++)		/* una nueva del mismo tipo y grupo sustituye a la de antes */
		if (phydb[i].tipo == t && (grupo < 0 || le16(phydb_datos + phydb[i].en) == grupo) && phydb[i].n == l) {
			memcpy(phydb_datos + phydb[i].en, d + 4, l);
			return;
		}
	if (n_phydb >= MAX_PHYDB || phydb_usado + l > sizeof phydb_datos) {
		hl_log(0, "iwl: no cabe el PHY DB (tipo %d, %d octetos)\n", t, l);
		return;
	}
	phydb[n_phydb].tipo = t;
	phydb[n_phydb].n = l;
	phydb[n_phydb].en = phydb_usado;
	memcpy(phydb_datos + phydb_usado, d + 4, l);
	phydb_usado += (l + 3) & ~3u;
	n_phydb++;
}

static void paquete(const o8 *p, int dn)
{
	int c = p[4], seq = le16(p + 6);
	const o8 *d = p + 8;

	if (!(seq & 0x8000) && esperando && ((seq >> 8) & 0x1F) == 0 && (seq & 0xFF) == esp_idx) {
		resp_n = dn < (int)sizeof resp ? dn : (int)sizeof resp;
		memcpy(resp, d, resp_n);
		resp_listo = 1;
		esperando = 0;
		return;
	}
	switch (c) {
	case N_ALIVE:
		alive = 1;
		if (dn >= 0x44) {
			alive_ok = le16(d) == 0xCAFE;
			scd_base = le32(d + 0x28);
			hl_log(2, "iwl: ALIVE %s (estado %04X, firmware %u.%u, SCD en %08X, errores en %08X)\n",
			       alive_ok ? "bien" : "MAL", le16(d), le32(d + 4), le32(d + 8), scd_base, le32(d + 0x14));
		} else
			hl_log(0, "iwl: ALIVE de %d octetos: no es la forma que se espera\n", dn);
		break;
	case N_PHY_DB:
		guarda_phydb(d, dn);
		break;
	case N_INIT_COMPLETE:
		init_completo = 1;
		break;
	case N_RX_PHY:
		if (dn >= 0x44) {
			memcpy(ultima_phy, d, 0x44);
			hay_phy = 1;
		}
		break;
	case N_RX_MPDU:
		llega_trama(d, dn);
		break;
	case N_SCAN_COMPLETE:
		escaneando = 0;
		hl_log(2, "iwl: escaneo acabado (estado %d, %u tramas oídas)\n", dn > 2 ? d[2] : -1, rx_tramas);
		break;
	case C_TX:				/* (ETAPA 2) una trama de la cola 5, mandada */
		if (!(seq & 0x8000) && ((seq >> 8) & 0x1F) == QT)
			tx_resp(seq & 0xFF, d, dn);
		break;
	case N_TIME_EVENT:
		/* (puede llegar en la misma vuelta que la respuesta, antes de saber
		 * su número: se guarda y lo mira protege()) */
		if (dn >= 24) {
			te_n_uid = le32(d + 8);
			te_n_accion = le32(d + 16);
			te_n_estado = le32(d + 20);
			te_aplica();
		}
		break;
	case N_MISSED_BEACONS:
		if (dn >= 20 && le32(d + 8) >= 8)
			hl_log(1, "iwl: (!) el firmware no oye las balizas del punto de acceso (%u seguidas; %u de %u)\n",
			       le32(d + 8), le32(d + 16), le32(d + 12));
		break;
	case N_ERROR:
		errores_fw++;
		hl_log(0, "iwl: el firmware rechaza una orden: error %08X, orden %02X, secuencia %04X\n",
		       dn >= 4 ? le32(d) : 0, dn >= 5 ? d[4] : 0, dn >= 7 ? le16(d + 5) : 0);
		break;
	}
}

static void un_rb(const o8 *b)
{
	int o = 0;

	while (o + 12 < RBTAM) {
		d32 lf = le32(b + o);
		int len = lf & 0x3FFF, total = len + 4;
		if (lf == 0x55550000 || total < 8 || o + ((total + 63) & ~63) > RBTAM)
			break;
		paquete(b + o, len - 4);
		o += (total + 63) & ~63;
	}
}

/* lo que haya llegado */
static void atiende(void)
{
	d32 in = R(CSR_INT);
	int r;

	if (in == 0xFFFFFFFF)
		return;
	if (in) {
		W(CSR_INT, in);
		if (in & INT_FH_RX)
			W(CSR_FH_INT_STATUS, 0x40030000);
		if (in & (INT_HW_ERR | INT_SW_ERR)) {
			errores_fw++;
			hl_log(0, "iwl: FALLO DEL FIRMWARE (CSR_INT %08X)\n", in);
		}
	}
	r = le16(ctl + 0x400) & 0xFF;
	while (rx_lee != r) {
		un_rb(rbs + (rx_lee % NRB) * RBTAM);
		rx_lee = (rx_lee + 1) & 0xFF;
	}
	rx_repone();
}

/* ------------------------------------------------------- las órdenes */
static int orden(int grupo, int id, const void *datos, int n, int espera_ms)
{
	o8 *t = tfd[0] + 128 * wp0, *primero = ctl + 0x800 + 64 * (wp0 % NCMD);
	int total = 8 + n, k, nt = 1, o;
	d32 t0;

	if (total > CMDTAM)
		return -1;
	cmd[0] = id; cmd[1] = grupo;
	pon16(cmd + 2, wp0);			/* cola 0, índice wp0 */
	pon16(cmd + 4, n);
	cmd[6] = cmd[7] = 0;
	memcpy(cmd + 8, datos, n);
	memset(t, 0, 128);
	k = total < 20 ? total : 20;
	memcpy(primero, cmd, k);
	pon32(t + 4, ctl_f + 0x800 + 64 * (wp0 % NCMD));
	pon16(t + 8, k << 4);
	for (o = k; o < total; o += 0xFF0, nt++) {
		int l = total - o < 0xFF0 ? total - o : 0xFF0;
		pon32(t + 4 + 6 * nt, cmd_f + o);
		pon16(t + 8 + 6 * nt, l << 4);
	}
	t[3] = nt;
	esp_idx = wp0;
	esperando = 1;
	resp_listo = 0;
	wp0 = (wp0 + 1) & 0xFF;
	W(HBUS_WRPTR, wp0);
	t0 = P->ms();
	while (!resp_listo) {
		atiende();
		if (P->ms() - t0 > (d32)espera_ms) {
			esperando = 0;
			hl_log(0, "iwl: la orden %02X (grupo %d) no tiene respuesta en %d ms\n", id, grupo, espera_ms);
			return -1;
		}
		if (!resp_listo)
			P->espera_us(200);
	}
	return 0;
}

static d32 estado_resp(void) { return resp_n >= 4 ? le32(resp) : 0xFFFFFFFF; }

/* ------------------------------------------------- cargar el firmware */
static int carga_imagen(const struct iwl_imagen *im, const char *cual)
{
	int i;
	d32 o, t0, total = 0;

	sin_interrupciones();
	if (!(R(CSR_GP_CNTRL) & GP_RFKILL_RADIO_ON))
		hl_log(1, "iwl: (!) el interruptor de la radio está apagado (rfkill)%s\n",
		       im == &FW->img[IWL_IMG_INIT] ? ": la de calibrar se carga igual" : "");
	W(CSR_UCODE_DRV_GP1_CLR, 0x2);
	W(CSR_UCODE_DRV_GP1_CLR, 0x4);
	W(CSR_INT, 0xFFFFFFFF);
	/* nic_init: apm, la alimentación, la radio (nic_config), las colas */
	if (apm_init() < 0)
		return -1;
	PW(APMG_PS_CTRL, PR(APMG_PS_CTRL) & ~0x03000000u);
	{
		d32 v = (R(CSR_HW_REV) & 0xF) | (((FW->phy_sku >> 0) & 3) << 10) | (((FW->phy_sku >> 2) & 3) << 14) |
			(((FW->phy_sku >> 4) & 3) << 12) | 0x200;
		W(CSR_HW_IF_CONFIG, (R(CSR_HW_IF_CONFIG) & ~0xFF0Fu) | v);
		PPON(APMG_PS_CTRL, 0x00400000);
	}
	rx_init();
	tx_init();
	PON_BITS(CSR_SHADOW_CTRL, 0x800FFFFF);
	W(CSR_INT_MASK, INT_FH_TX);
	W(CSR_UCODE_DRV_GP1_CLR, 0x2);
	W(CSR_UCODE_DRV_GP1_CLR, 0x2);
	for (i = 0; i < im->n; i++) {
		const struct iwl_sec *s = &im->sec[i];
		if (s->destino == IWL_SEP_CPU1_CPU2 || s->destino == IWL_SEP_PAGINACION)
			break;
		for (o = 0; o < s->tam; o += TROZO) {
			d32 l = s->tam - o < TROZO ? s->tam - o : TROZO, dst = s->destino + o;
			int ext = dst >= 0x40000 && dst <= 0x57FFF;
			memcpy(trozo, s->datos + o, l);
			if (ext)
				PPON(LMPM_CHICK, 1);
			W(FH_TCSR_CONFIG(FH_SRVC), 0);
			W(FH_SRVC_SRAM_ADDR, dst);
			W(FH_TFDIB_CTRL0, trozo_f);
			W(FH_TFDIB_CTRL1, l);
			W(FH_TCSR_BUF_STS(FH_SRVC), 0x00101003);
			W(FH_TCSR_CONFIG(FH_SRVC), 0x80100000);
			t0 = P->ms();
			while (!(R(CSR_INT) & INT_FH_TX)) {
				if (P->ms() - t0 > 5000) {
					hl_log(0, "iwl: la tarjeta no acaba de cargar el trozo %08X (%u octetos) de %s\n", dst, l, cual);
					return -1;
				}
				P->espera_us(20);
			}
			W(CSR_INT, INT_FH_TX);
			W(CSR_FH_INT_STATUS, 3);
			if (ext)
				PQUITA(LMPM_CHICK, 1);
			total += l;
		}
	}
	hl_log(2, "iwl: imagen %s cargada: %u octetos en %d secciones; se suelta la CPU\n", cual, total, i);
	W(CSR_INT_MASK, 0xBA00008B);
	alive = alive_ok = 0;
	W(CSR_RESET, 0);
	t0 = P->ms();
	while (!alive) {
		atiende();
		if (P->ms() - t0 > 1000) {
			hl_log(0, "iwl: el firmware (%s) no dice ALIVE en 1 s (CSR_INT %08X, GP_CNTRL %08X)\n", cual,
			       R(CSR_INT), R(CSR_GP_CNTRL));
			return -1;
		}
		P->espera_us(200);
	}
	if (!alive_ok)
		return -1;
	tx_arranca();
	vivo = 1;
	return 0;
}

/* ------------------------------------------------------------ MVM */
static int bt_config(void)
{
	o8 b[8];

	pon32(b, 1);			/* BT_COEX_NW */
	/* SYNC2SCO y HIGH_BAND_RET; MPLUT, si el firmware lo tiene (el 17 no) */
	pon32(b + 4, 0x11 | (iwl_fw_capa(FW, IWL_CAPA_BT_MPLUT) ? 0x04 : 0));
	return orden(1, C_BT_CONFIG, b, 8, 2000);
}

/* rxchain_info de PHY_CONTEXT (phy-ctxt.c, iwl_mvm_phy_ctxt_set_rxchain): las
 * antenas de recibir que valen, y una cadena en reposo y una activa */
static d32 rxchain_phy(void) { return ((d32)ant_rx << 1) | (1u << 10) | (1u << 12); }

static int ant_y_phy(int img)
{
	o8 b[12];

	pon32(b, ant_tx);
	if (orden(1, C_TX_ANT, b, 4, 2000) < 0)
		return -1;
	pon32(b, FW->phy_sku);
	pon32(b + 4, FW->img[img].flujo);
	pon32(b + 8, FW->img[img].evento);
	return orden(1, C_PHY_CFG, b, 12, 2000);
}

/* el primer trozo (2 K) de la sección «sec» del NVM */
static int lee_nvm(int sec, o8 *d, int cabe)
{
	o8 b[8];
	int n;

	b[0] = 0; b[1] = 0;
	pon16(b + 2, sec);
	pon16(b + 4, 0);
	pon16(b + 6, 0x800);
	if (orden(1, C_NVM_ACCESS, b, 8, 2000) < 0 || resp_n < 8 || le16(resp + 6) != 0)
		return -1;
	n = le16(resp + 2);
	if (n > resp_n - 8)
		n = resp_n - 8;
	if (n > cabe)
		n = cabe;
	memcpy(d, resp + 8, n);
	return n;
}

static int fase_init(void)
{
	o8 nvm[0x800];
	int n, i;
	d32 t0;

	if (carga_imagen(&FW->img[IWL_IMG_INIT], "INIT") < 0)
		return -1;
	n_phydb = 0;
	phydb_usado = 0;
	init_completo = 0;
	bt_config();
	n = lee_nvm(0, nvm, sizeof nvm);
	if (n < 0x30) {
		hl_log(0, "iwl: no se puede leer la sección HW del NVM (%d)\n", n);
		return -1;
	}
	iwlr.mac[0] = nvm[0x2B]; iwlr.mac[1] = nvm[0x2A];
	iwlr.mac[2] = nvm[0x2D]; iwlr.mac[3] = nvm[0x2C];
	iwlr.mac[4] = nvm[0x2F]; iwlr.mac[5] = nvm[0x2E];
	hl_log(2, "iwl: MAC %02x:%02x:%02x:%02x:%02x:%02x (del NVM)\n", iwlr.mac[0], iwlr.mac[1], iwlr.mac[2],
	       iwlr.mac[3], iwlr.mac[4], iwlr.mac[5]);
	if (iwlr.mac[0] & 1 || !(iwlr.mac[0] | iwlr.mac[1] | iwlr.mac[2] | iwlr.mac[3] | iwlr.mac[4] | iwlr.mac[5]))
		hl_log(1, "iwl: (!) esa MAC no vale\n");
	n = lee_nvm(1, nvm, sizeof nvm);
	memset(canal_flags, 0, sizeof canal_flags);
	/* (iwl-nvm-parse.c) la sección SW, en palabras de 16 bits: la versión
	 * en la 0, la radio en la 1, el SKU en la 2 y los canales desde la 20h
	 * (el octeto 40h; hasta la 7260 se miraba en el octeto 20h, que no son
	 * los canales: no se notaba porque con LAR los dice el firmware), los
	 * 14 de 2,4 GHz primero: el bit 0, que vale; el 3, que se puede
	 * escanear activo */
	if (n >= 0x40 + 28) {
		int valen = 0;
		for (i = 0; i < 14; i++) {
			p16 f = le16(nvm + 0x40 + 2 * i);
			canal_flags[i] = (f & 1 ? 1 : 0) | (f & 8 ? 2 : 0);
			valen += f & 1;
		}
		hl_log(2, "iwl: NVM versión %04X, radio %04X, SKU %04X (%s%s%s%s); canales de 2,4 GHz que valen: %d\n", le16(nvm),
		       le16(nvm + 2), le16(nvm + 4), le16(nvm + 4) & 1 ? "2,4 GHz" : "", le16(nvm + 4) & 2 ? ", 5 GHz" : "",
		       le16(nvm + 4) & 4 ? ", 11n" : "", le16(nvm + 4) & 8 ? ", 11ac" : "", valen);
	} else
		hl_log(1, "iwl: (!) la sección SW del NVM no se lee entera (%d octetos): se escanean los 13 canales\n", n);
	if (ant_y_phy(IWL_IMG_INIT) < 0)
		return -1;
	t0 = P->ms();
	while (!init_completo) {
		atiende();
		if (P->ms() - t0 > 2000) {
			hl_log(0, "iwl: la calibración no acaba en 2 s (%d trozos del PHY DB)\n", n_phydb);
			return -1;
		}
		P->espera_us(500);
	}
	hl_log(2, "iwl: calibrada: %d trozos del PHY DB (%u octetos)\n", n_phydb, phydb_usado);
	return 0;
}

static int manda_phydb(void)
{
	static const int orden_tipos[4] = { 1, 2, 4, 5 };
	int k, i, n = 0;

	for (k = 0; k < 4; k++)
		for (i = 0; i < n_phydb; i++) {
			static o8 tmp[4 + 4096];
			if (phydb[i].tipo != orden_tipos[k])
				continue;
			if (phydb[i].n > 4096) {
				hl_log(0, "iwl: un trozo del PHY DB (tipo %d) de %d octetos no cabe en una orden: no se devuelve\n",
				       phydb[i].tipo, phydb[i].n);
				continue;
			}
			pon16(tmp, phydb[i].tipo);
			pon16(tmp + 2, phydb[i].n);
			memcpy(tmp + 4, phydb_datos + phydb[i].en, phydb[i].n);
			if (orden(1, C_PHY_DB, tmp, 4 + phydb[i].n, 2000) < 0)
				return -1;
			n++;
		}
	return n;
}

static int fase_rt(void)
{
	o8 b[44];
	int i, n;

	para_hw();
	if (arranca_hw() < 0 || carga_imagen(&FW->img[IWL_IMG_RT], "RT") < 0)
		return -1;
	memset(b, 0, 4);
	pon32(b, ant_tx);
	if (orden(1, C_TX_ANT, b, 4, 2000) < 0)
		return -1;
	n = manda_phydb();
	if (n < 0)
		return -1;
	if (ant_y_phy(IWL_IMG_RT) < 0)
		return -1;
	bt_config();
	memset(b, 0, 4);			/* DQA: la cola de órdenes es la 0 */
	if (iwl_fw_capa(FW, IWL_CAPA_DQA) && orden(5, C_DQA_ENABLE, b, 4, 2000) < 0)
		return -1;
	/* la estación auxiliar (la del escaneo): la 1, con la cola 1 en el FIFO 5 */
	W(HBUS_WRPTR, 0 | (1 << 8));
	memset(b, 0, 12);
	b[1] = 1; b[2] = 8; b[3] = 1; b[4] = 1; b[6] = 5; b[7] = 64;
	if (orden(1, C_SCD_QUEUE_CFG, b, 12, 2000) < 0)
		return -1;
	memset(b, 0, 44);
	pon16(b + 2, 0xFFFF);
	pon32(b + 4, 4);			/* MAC_INDEX_AUX, color 0 */
	b[0x10] = 1;
	pon32(b + 0x28, 2);
	if (orden(1, C_ADD_STA, b, 44, 2000) < 0 || (estado_resp() & 0xFF) != 1) {
		hl_log(0, "iwl: la estación auxiliar no se da de alta (%08X)\n", estado_resp());
		return -1;
	}
	/* el contexto PHY 0, en el canal 1 */
	memset(b, 0, 36);
	pon32(b + 4, 1);
	b[0x10] = 1; b[0x11] = 1;
	pon32(b + 0x14, ant_tx);
	pon32(b + 0x18, rxchain_phy());
	orden(1, C_PHY_CONTEXT, b, 36, 2000);
	memset(b, 0, 4);			/* sin ahorro de energía (CAM): se sondea */
	orden(1, C_POWER_TABLE, b, 4, 2000);
	/* el país: el que diga el firmware, si tiene LAR (mvm/mvm.h,
	 * iwl_mvm_is_lar_supported: en la familia 7000, lo que diga el TLV de
	 * capacidades). El firmware 17 (7260, 3160 y 7265 sin «D») no lo tiene
	 * ni conoce MCC_UPDATE: los canales que valen son los de su NVM, ya
	 * leídos en fase_init (iwl-nvm-parse.c, iwl_init_channel_map) */
	if (!iwl_fw_capa(FW, IWL_CAPA_LAR)) {
		int valen = 0;
		for (i = 0; i < 13; i++)
			valen += canal_flags[i] & 1;
		hl_log(2, "iwl: este firmware no tiene LAR (el país no lo dice él): los canales, los del NVM (%d de 2,4 GHz)\n", valen);
		hl_log(2, "iwl: en marcha (%d órdenes del PHY DB devueltas)\n", n);
		return 0;
	}
	memset(b, 0, 28);
	pon16(b, 0x5A5A);
	b[2] = 0x10;
	if (orden(1, C_MCC_UPDATE, b, 28, 2000) == 0 && resp_n >= 16) {
		d32 nc = le32(resp + 12);
		hl_log(2, "iwl: país «%c%c» (estado %u, %u canales)\n", resp[5], resp[4], le32(resp), nc);
		if (resp_n >= (int)(16 + 4 * nc) && nc >= 14)
			for (i = 0; i < 14; i++) {
				d32 f = le32(resp + 16 + 4 * i);
				canal_flags[i] = (f & 1 ? 1 : 0) | (f & 8 ? 2 : 0);
			}
	} else
		hl_log(1, "iwl: (!) MCC_UPDATE sin respuesta: el escaneo puede no ir\n");
	hl_log(2, "iwl: en marcha (%d órdenes del PHY DB devueltas)\n", n);
	return 0;
}

/* ------------------------------------------------------------ escanear */
static int escanea(void)
{
	static o8 s[0x6EC];
	static const o8 velocidades[16] = { 1, 8, 0x02, 0x04, 0x0B, 0x16, 0x0C, 0x12, 0x18, 0x24, 50, 4, 0x30, 0x48, 0x60, 0x6C };
	o8 *pr;
	int i, n = 0;

	memset(s, 0, sizeof s);
	s[5] = 10; s[6] = 110; s[7] = 44; s[8] = 90;
	/* rx_chain_select (scan.c, iwl_mvm_scan_rx_chain): las antenas de
	 * recibir, en «las que valen», «las forzadas» y «las de MIMO», y forzado */
	pon16(s + 0x0A, (ant_rx << 1) | (ant_rx << 4) | (ant_rx << 7) | 1);
	pon32(s + 0x0C, 0x81);			/* PASS_ALL | EXTENDED_DWELL: activo, con el SSID comodín */
	pon32(s + 0x18, 1);			/* empieza en 2,4 GHz */
	pon32(s + 0x1C, 0x44);
	pon32(s + 0x20, 0x3000); pon32(s + 0x24, 0x420A); s[0x28] = 1;
	pon32(s + 0x2C, 0x3000); pon32(s + 0x30, 0x400D); s[0x34] = 1;
	pon32(s + 0x2E0, 6);
	pon32(s + 0x2E4, 1);
	s[0x2EE] = 1; s[0x2EF] = 1;
	for (i = 0; i < 13; i++) {
		o8 *c;
		if (canal_flags[0] && !(canal_flags[i] & 1))
			continue;		/* (si el firmware dijo los canales, solo los que valen) */
		c = s + 0x2FC + 12 * n++;
		pon32(c, 0x10000002);
		pon16(c + 4, i + 1);
		pon16(c + 6, 1);
	}
	s[4] = n;
	pr = s + 0x4DC;
	pon16(pr + 0, 0); pon16(pr + 2, 26);
	pon16(pr + 4, 26); pon16(pr + 6, sizeof velocidades);
	pon16(pr + 8, 26 + sizeof velocidades); pon16(pr + 10, 0);
	pon16(pr + 12, 26 + sizeof velocidades); pon16(pr + 14, 0);
	pr += 16;
	pr[0] = 0x40;
	memset(pr + 4, 0xFF, 6);
	memcpy(pr + 10, iwlr.mac, 6);
	memset(pr + 16, 0xFF, 6);
	memcpy(pr + 26, velocidades, sizeof velocidades);
	hay_phy = 0;
	escaneando = 1;
	/* (0.8.10, el ASUS GL553VD: «no acepta el escaneo (FFFFFFFF)» y luego
	 * escaneaba bien) la respuesta puede no traer el estado (menos de 4
	 * octetos): FFFFFFFF es «no lo dice», no un fallo; solo vale como
	 * fallo un estado que diga algo distinto de 0 */
	if (orden(1, C_SCAN_LMAC, s, sizeof s, 2000) < 0 || (resp_n >= 4 && estado_resp() != 0)) {
		escaneando = 0;
		hl_log(0, "iwl: el firmware no acepta el escaneo (%08X)\n", estado_resp());
		return -1;
	}
	if (resp_n < 4)
		hl_log(2, "iwl: la respuesta al escaneo no trae su estado (%d octetos): se da por buena\n", resp_n);
	hl_log(2, "iwl: escaneando %d canales de 2,4 GHz\n", n);
	return 0;
}

/* ---------------------------------------------- la radio para w80211.c */
/* ------------------------------------------ (ETAPA 2) asociarse y mandar
 * Como MVM con la familia 7000 y este firmware (versión 29, DQA, sin
 * SESSION_PROT ni DYNAMIC_QUOTA ni TLC_OFFLOAD): lo de cada orden dice de qué
 * función de Linux 6.6 sale. El cifrado NO lo hace la tarjeta: las tramas
 * llegan a wpa.c cifradas y se mandan ya cifradas (como iwlwifi con
 * «swcrypto=1»: TX_CMD sin sec_ctl y el firmware sin claves); ver la cabecera */
#define ACC_ADD		1	/* FW_CTXT_ACTION_* */
#define ACC_MODIFY	2
#define ACC_REMOVE	3
#define CTXT_INVALIDO	0xFFFFFFFFu
#define TXF_ACK		0x00000008	/* TX_CMD_FLG_* */
#define TXF_STA_RATE	0x00000010
#define TXF_SEQ_CTL	0x00002000
#define TXF_MH_PAD	0x00100000
#define TASA_CCK	0x00000200	/* RATE_MCS_CCK_MSK_V1 */
#define TASA_ANT_A	0x00004000	/* RATE_MCS_ANT_A_MSK: la que no comparte con el Bluetooth (non_shared_ant) */

/* la velocidad (en medios Mbit/s) en la forma del firmware (rate_n_flags
 * v1: el PLCP, CCK o no, y la antena); 0 si no es una de 802.11b/g */
static d32 tasa(int v)
{
	static const o8 medios[12] = { 2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108 };
	static const o8 plcp[12] = { 10, 20, 55, 110, 13, 15, 5, 7, 9, 11, 1, 3 };
	int i;

	for (i = 0; i < 12; i++)
		if (medios[i] == v)
			return plcp[i] | (i < 4 ? TASA_CCK : 0) | TASA_ANT_A;
	return 0;
}

static int medios_de(d32 t)		/* al revés: para decir la velocidad */
{
	static const o8 medios[12] = { 2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108 };
	static const o8 plcp[12] = { 10, 20, 55, 110, 13, 15, 5, 7, 9, 11, 1, 3 };
	int i;

	for (i = 0; i < 12; i++)
		if (plcp[i] == (t & 0xFF) && (i < 4) == !!(t & TASA_CCK))
			return medios[i];
	return 0;
}

/* las velocidades de los acuses (mac-ctxt.c, iwl_mvm_ack_rates): las básicas
 * y las obligatorias más bajas que ellas */
static void velocidades_acuse(d32 *cck, d32 *ofdm)
{
	static const o8 orden_ofdm[8] = { 12, 18, 24, 36, 48, 72, 96, 108 };
	static const o8 orden_cck[4] = { 2, 4, 11, 22 };
	int i, k, baja_c = 100, baja_o = 100;
	d32 c = 0, o = 0;

	for (i = 0; i < ap.nvel; i++) {
		int v = ap.vels[i] & 0x7F;
		if (!(ap.vels[i] & 0x80))
			continue;
		for (k = 0; k < 4; k++)
			if (orden_cck[k] == v) { c |= 1u << k; if (k < baja_c) baja_c = k; }
		for (k = 0; k < 8; k++)
			if (orden_ofdm[k] == v) { o |= 1u << k; if (k < baja_o) baja_o = k; }
	}
	if (4 < baja_o) o |= 1u << 4;		/* 24 */
	if (2 < baja_o) o |= 1u << 2;		/* 12 */
	o |= 1;					/* 6 */
	if (3 < baja_c) c |= 1u << 3;		/* 11 */
	if (2 < baja_c) c |= 1u << 2;		/* 5,5 */
	if (1 < baja_c) c |= 1u << 1;		/* 2 */
	c |= 1;					/* 1 */
	*cck = c;
	*ofdm = o;
}

static int resp_bien(const char *que)
{
	if (resp_n >= 4 && estado_resp() != 0) {
		hl_log(0, "iwl: el firmware no acepta %s (estado %08X)\n", que, estado_resp());
		return -1;
	}
	return 0;
}

/* MAC_CONTEXT_CMD de una estación (mac-ctxt.c, iwl_mvm_mac_ctxt_cmd_sta):
 * 148 octetos (la versión 1 con la unión más grande, la de P2P) */
static int contexto_mac(int accion, int asociado)
{
	o8 c[0x94];
	d32 cck, ofdm;
	int i;

	memset(c, 0, sizeof c);
	pon32(c + 0x00, 0);			/* id_and_color: el MAC 0, color 0 */
	pon32(c + 0x04, accion);
	pon32(c + 0x08, 5);			/* FW_MAC_TYPE_BSS_STA */
	pon32(c + 0x0C, 0);			/* tsf_id: el A */
	memcpy(c + 0x10, iwlr.mac, 6);
	if (ap.hay)
		memcpy(c + 0x18, ap.bssid, 6);
	else
		memset(c + 0x18, 0xFF, 6);
	velocidades_acuse(&cck, &ofdm);
	pon32(c + 0x20, cck);
	pon32(c + 0x24, ofdm);
	/* (cck_short_preamble a 0: el preámbulo largo vale siempre; w80211 no
	 * dice el de la red) */
	pon32(c + 0x30, ap.hay && ap.ranura_corta ? 0x10 : 0);	/* MAC_FLG_SHORT_SLOT */
	/* MAC_FILTER_ACCEPT_GRP siempre (lo de todos, como Linux) y las balizas
	 * (MAC_FILTER_IN_BEACON) también asociados: w80211 sabe por ellas que el
	 * punto de acceso sigue ahí (no se usa el filtro de balizas) */
	pon32(c + 0x34, 0x04 | 0x40);
	/* QoS: los de mac80211 para una red sin WMM (w80211 manda sin QoS):
	 * CWmin 15, CWmax 1023, AIFS 2, en las cuatro */
	for (i = 0; i < 4; i++) {
		o8 *a = c + 0x3C + 8 * i;
		pon16(a, 15); pon16(a + 2, 1023); a[4] = 2; a[5] = 1u << i;	/* AC_BK..AC_VO, en los FIFO 0..3 */
	}
	if (ap.hay) {
		o8 *s = c + 0x64;		/* struct iwl_mac_data_sta */
		d32 bi = ap.intervalo ? ap.intervalo : 100;
		if (asociado) {
			d32 desp = (d32)ap.dtim_cuenta * bi * 1024;
			c64 t = ap.tsf + desp;
			pon32(s + 0x00, 1);		/* is_assoc */
			pon32(s + 0x04, ap.hora + desp);	/* dtim_time */
			pon32(s + 0x08, (d32)t); pon32(s + 0x0C, (d32)(t >> 32));
			pon32(s + 0x28, ap.hora);	/* assoc_beacon_arrive_time */
		}
		pon32(s + 0x10, bi);
		pon32(s + 0x18, asociado ? bi * (ap.dtim_periodo ? ap.dtim_periodo : 1) : 0);
		pon32(s + 0x20, 10);			/* listen_interval: el de la asociación de w80211 */
		pon32(s + 0x24, asociado ? ap.aid : 0);
	}
	if (orden(1, C_MAC_CONTEXT, c, sizeof c, 2000) < 0 || resp_bien("el contexto MAC") < 0)
		return -1;
	mac_puesta = 1;
	return 0;
}

/* PHY_CONTEXT_CMD (v1, 36 octetos): el 0, al canal del punto de acceso */
static int contexto_phy(int canal)
{
	o8 b[36];

	memset(b, 0, sizeof b);
	pon32(b + 4, ACC_MODIFY);
	b[0x10] = 1; b[0x11] = canal;		/* 2,4 GHz, 20 MHz */
	pon32(b + 0x14, ant_tx);
	pon32(b + 0x18, rxchain_phy());
	if (orden(1, C_PHY_CONTEXT, b, sizeof b, 2000) < 0)
		return -1;
	return resp_bien("el cambio de canal");
}

/* BINDING_CONTEXT_CMD v1 (binding.c, iwl_mvm_binding_cmd): el 0 une el MAC 0
 * con el PHY 0. Contesta con el estado: 0 bien */
static int binding(int accion)
{
	o8 b[24];

	memset(b, 0, sizeof b);
	pon32(b + 0, 0);
	pon32(b + 4, accion);
	pon32(b + 8, accion == ACC_REMOVE ? CTXT_INVALIDO : 0);
	pon32(b + 12, CTXT_INVALIDO);
	pon32(b + 16, CTXT_INVALIDO);
	pon32(b + 20, 0);			/* el PHY 0 */
	if (orden(1, C_BINDING, b, sizeof b, 2000) < 0 || resp_bien("el binding") < 0)
		return -1;
	binding_puesto = accion != ACC_REMOVE;
	return 0;
}

/* TIME_QUOTA_CMD v1 (quota.c, iwl_mvm_update_quotas): con una sola
 * interfaz asociada, todo el tiempo (128) para el binding 0 */
static int cuota(int toda)
{
	o8 b[48];
	int i;

	memset(b, 0, sizeof b);
	for (i = 0; i < 4; i++)
		pon32(b + 12 * i, CTXT_INVALIDO);
	if (toda) {
		pon32(b + 0, 0);
		pon32(b + 4, 128);
	}
	if (orden(1, C_TIME_QUOTA, b, sizeof b, 2000) < 0 || resp_bien("el reparto del tiempo") < 0)
		return -1;
	quota_puesta = toda;
	return 0;
}

/* ADD_STA v7 (44 octetos; sta.c, iwl_mvm_sta_send_to_fw): la estación del
 * punto de acceso, la 0, en el MAC 0; sin agregación (tid_disable_tx todo) */
static int estacion(int modifica, int colas)
{
	o8 b[44];

	memset(b, 0, sizeof b);
	b[0] = modifica;			/* STA_MODE_ADD / STA_MODE_MODIFY */
	pon16(b + 2, 0xFFFF);
	pon32(b + 4, 0);			/* mac_id_n_color */
	if (!modifica || colas >= 0)
		memcpy(b + 8, ap.bssid, 6);
	b[0x10] = STA_AP;
	if (colas >= 0 && modifica)
		b[0x11] = 0x80;			/* STA_MODIFY_QUEUES */
	pon32(b + 0x18, (3u << 26) | (3u << 28) | (1u << 17));	/* station_flags_msk: FAT, MIMO, RTS_MIMO_PROT */
	if (ap.asociado)
		pon16(b + 0x24, ap.aid);
	pon32(b + 0x28, colas > 0 ? (d32)colas : 0);
	if (orden(1, C_ADD_STA, b, sizeof b, 2000) < 0 || (estado_resp() & 0xFF) != 1) {
		hl_log(0, "iwl: la estación del punto de acceso no se da de alta (%08X)\n", estado_resp());
		return -1;
	}
	sta_puesta = 1;
	return 0;
}

/* la cola 5 (sta.c, iwl_mvm_enable_txq; pcie/tx.c, iwl_trans_pcie_txq_enable
 * sin «cfg»: el planificador lo pone el firmware con SCD_QUEUE_CFG) */
static int cola(int activa)
{
	o8 b[12];

	memset(b, 0, sizeof b);
	if (activa) {
		rp5 = wp5;
		tx_vuelo = 0;
		W(HBUS_WRPTR, (wp5 & 0xFF) | (QT << 8));
	}
	b[1] = STA_AP; b[2] = 8;		/* el TID de la gestión (IWL_MAX_TID_COUNT) */
	b[3] = QT; b[4] = activa; b[6] = activa ? FIFO_VO : 0; b[7] = activa ? 64 : 0;
	pon16(b + 8, activa ? wp5 : 0);
	if (orden(1, C_SCD_QUEUE_CFG, b, sizeof b, 2000) < 0)
		return -1;
	cola_puesta = activa;
	if (!activa) {
		rp5 = wp5;
		tx_vuelo = 0;
	}
	return 0;
}

/* TIME_EVENT_CMD (time-event.c, iwl_mvm_protect_session): que el firmware se
 * quede en el canal mientras se autentica y se asocia (sin cuota aún) */
static int protege(int espera)
{
	o8 b[36];
	d32 t0;

	memset(b, 0, sizeof b);
	pon32(b + 0, 0);
	pon32(b + 4, ACC_ADD);
	pon32(b + 8, 0);			/* TE_BSS_STA_AGGRESSIVE_ASSOC */
	pon32(b + 12, 0);			/* apply_time: ya */
	pon32(b + 16, 500);			/* max_delay (TU) */
	pon32(b + 24, 1);			/* interval */
	pon32(b + 28, 1000);			/* duration: 1000 TU (1 s); se pide otra si acaba sin asociarse */
	b[32] = 1;				/* repeat */
	b[33] = 0;				/* max_frags: TE_V2_FRAG_NONE */
	pon16(b + 34, 0x0001 | 0x0002 | 0x0800);	/* HOST_EVENT_START | HOST_EVENT_END | START_IMMEDIATELY */
	te_espera = 1;
	te_vivo = 0;
	te_uid = 0xFFFFFFFEu;
	te_n_uid = 0xFFFFFFFFu;
	te_t = P->ms();
	if (orden(1, C_TIME_EVENT, b, sizeof b, 2000) < 0 || resp_n < 12 || le32(resp) != 0) {
		hl_log(0, "iwl: el firmware no acepta el TIME_EVENT (%08X)\n", estado_resp());
		te_espera = 0;
		return -1;
	}
	te_uid = le32(resp + 8);
	te_cuantos++;
	te_aplica();				/* (si la notificación ya ha llegado) */
	hl_log(3, "iwl: TIME_EVENT pedido (%u)\n", te_uid);
	if (!espera)
		return 0;
	t0 = P->ms();
	while (te_espera && P->ms() - t0 < 1000) {
		atiende();
		if (te_espera)
			P->espera_us(200);
	}
	if (te_espera) {
		hl_log(1, "iwl: (!) el TIME_EVENT no empieza en 1 s: se sigue igual\n");
		te_espera = 0;
	}
	return 0;
}

/* lo que dice la última TIME_EVENT_NOTIFICATION, si es del nuestro
 * (time-event.c, iwl_mvm_te_handle_notif) */
static void te_aplica(void)
{
	if (te_n_uid != te_uid || (!te_espera && !te_vivo))
		return;
	if (te_n_accion & 1) {			/* TE_V2_NOTIF_HOST_EVENT_START */
		if (te_espera)
			hl_log(te_n_estado == 1 ? 2 : 0, "iwl: TIME_EVENT %u %s\n", te_uid, te_n_estado == 1 ?
			       "en marcha: el firmware se queda en el canal" : "NO empieza (el firmware no puede quedarse en el canal)");
		te_vivo = te_n_estado == 1;
		te_espera = 0;
	}
	if (te_n_accion & 2) {			/* ..._END */
		te_vivo = te_espera = 0;
		hl_log(3, "iwl: TIME_EVENT %u acabado\n", te_uid);
	}
	te_n_uid = 0xFFFFFFFFu;
}

static void desprotege(void)		/* iwl_mvm_remove_time_event */
{
	o8 b[36];

	if (!te_vivo)
		return;
	memset(b, 0, sizeof b);
	pon32(b + 4, ACC_REMOVE);
	pon32(b + 8, te_uid);
	orden(1, C_TIME_EVENT, b, sizeof b, 2000);
	te_vivo = 0;
}

/* LQ_CMD (88 octetos): la tabla de velocidades de los datos (este firmware
 * no la hace: rs.c). Sin adaptación de velocidad: de la más alta que admite
 * el punto de acceso hacia abajo, dos intentos con cada una, y lo que sobra
 * con la más baja (el firmware recorre la tabla al repetir) */
static int tabla_lq(void)
{
	o8 b[88];
	int v[12], nv = 0, i, k, j;

	memset(b, 0, sizeof b);
	for (i = 0; i < ap.nvel; i++) {
		int x = ap.vels[i] & 0x7F;
		if (!tasa(x))
			continue;
		for (k = 0; k < nv && v[k] != x; k++)
			;
		if (k == nv && nv < 12)
			v[nv++] = x;
	}
	if (!nv)
		v[nv++] = 2;
	for (i = 0; i < nv; i++)		/* de mayor a menor */
		for (k = i + 1; k < nv; k++)
			if (v[k] > v[i]) { j = v[i]; v[i] = v[k]; v[k] = j; }
	b[0] = STA_AP;
	b[6] = 1;				/* single_stream_ant_msk: ANT_A */
	b[7] = 3;				/* dual_stream_ant_msk: ANT_AB */
	pon16(b + 12, 4000);			/* agg_time_limit (LINK_QUAL_AGG_TIME_LIMIT_DEF) */
	b[14] = 3;				/* agg_disable_start_th */
	b[15] = 64;				/* agg_frame_cnt_limit */
	for (i = 0; i < 16; i++)
		pon32(b + 20 + 4 * i, tasa(v[i / 2 < nv ? i / 2 : nv - 1]));
	if (orden(1, C_LQ, b, sizeof b, 2000) < 0 || resp_bien("la tabla de velocidades") < 0)
		return -1;
	lq_puesta = 1;
	hl_log(2, "iwl: velocidades de los datos: de %d,%d a %d,%d Mbit/s\n", v[0] / 2, v[0] & 1 ? 5 : 0, v[nv - 1] / 2,
	       v[nv - 1] & 1 ? 5 : 0);
	return 0;
}

/* asociado: el filtro de balizas apagado (REPLY_BEACON_FILTERING_CMD, la v3
 * de 44 octetos, todo a cero: iwl_mvm_disable_beacon_filter) y sin ahorro de
 * energía (MAC_PM_POWER_TABLE, 40 octetos; power.c, iwl_mvm_power_build_cmd
 * en CAM: solo el «keep alive», 25 s) */
static void sin_ahorro(void)
{
	o8 b[44];

	memset(b, 0, sizeof b);
	if (orden(1, C_BEACON_FILTER, b, 44, 2000) == 0)
		resp_bien("el filtro de balizas");
	memset(b, 0, sizeof b);
	pon32(b, 0);
	pon16(b + 6, 25);
	if (orden(1, C_MAC_PM_POWER, b, 40, 2000) == 0)
		resp_bien("el ahorro de energía");
}

/* quitarlo todo (al desconectar o al cambiar de punto de acceso): la cola,
 * la estación, la cuota, el binding; el contexto MAC se queda (sin BSSID) */
static void suelta_ap(void)
{
	o8 b[4];

	desprotege();
	if (cola_puesta) {
		/* lo que quede en la cola (la desautenticación de w80211), que
		 * salga antes de quitarla (Linux la vacía: iwl_mvm_flush_sta) */
		d32 t0 = P->ms();
		while (tx_vuelo && P->ms() - t0 < 200) {
			atiende();
			if (tx_vuelo)
				P->espera_us(200);
		}
		cola(0);
	}
	if (sta_puesta) {
		memset(b, 0, sizeof b);
		b[0] = STA_AP;
		if (orden(1, C_REMOVE_STA, b, 4, 2000) == 0)
			resp_bien("quitar la estación");
		sta_puesta = 0;
	}
	if (quota_puesta)
		cuota(0);
	if (binding_puesto)
		binding(ACC_REMOVE);
	ap.hay = ap.asociado = 0;
	lq_puesta = 0;
	if (mac_puesta)
		contexto_mac(ACC_MODIFY, 0);
}

static void r_bss(const o8 *b, int asociado, int intervalo, int ranura_corta, const o8 *v, int nv)
{
	if (!vivo)
		return;
	if (!b) {
		if (ap.hay) {
			hl_log(2, "iwl: fuera del punto de acceso (...:%02x:%02x)\n", ap.bssid[4], ap.bssid[5]);
			suelta_ap();
		}
		return;
	}
	if (ap.hay && (memcmp(ap.bssid, b, 6) != 0 || (!asociado && ap.asociado)))
		suelta_ap();
	if (!ap.hay) {
		/* empezar: MAC, PHY al canal, binding, la estación, su cola y el
		 * TIME_EVENT (mac80211.c: add_interface, assign_vif_chanctx,
		 * sta_state NOTEXIST->NONE, mgd_prepare_tx) */
		memset(&ap, 0, sizeof ap);
		ap.hay = 1;
		memcpy(ap.bssid, b, 6);
		ap.canal = canal_pedido;
		ap.intervalo = intervalo;
		ap.ranura_corta = ranura_corta;
		ap.nvel = nv > 16 ? 16 : nv;
		memcpy(ap.vels, v, ap.nvel);
		hl_log(2, "iwl: con el punto de acceso ...:%02x:%02x en el canal %d (contexto MAC 0, PHY 0, estación 0, cola %d)\n",
		       b[4], b[5], ap.canal, QT);
		if (contexto_mac(mac_puesta ? ACC_MODIFY : ACC_ADD, 0) < 0 || contexto_phy(ap.canal) < 0 ||
		    binding(ACC_ADD) < 0 || estacion(0, 0) < 0 || cola(1) < 0 || estacion(1, 1u << QT) < 0) {
			hl_log(0, "iwl: no se puede preparar la tarjeta para este punto de acceso\n");
			return;
		}
		protege(1);
		return;
	}
	if (asociado && !ap.asociado) {
		/* asociado (sta_state ASSOC, rs_rate_init, bss_info_changed ASSOC):
		 * la estación con su AID, la tabla de velocidades, el MAC asociado,
		 * todo el tiempo, sin filtro de balizas ni ahorro; y fuera el
		 * TIME_EVENT */
		ap.asociado = 1;
		ap.intervalo = intervalo;
		ap.dtim_pendiente = !ap.baliza;
		estacion(1, -1);
		tabla_lq();
		contexto_mac(ACC_MODIFY, 1);
		cuota(1);
		sin_ahorro();
		desprotege();
		hl_log(2, "iwl: asociado (AID %u, DTIM cada %d balizas de %d TU%s)\n", ap.aid, ap.dtim_periodo ? ap.dtim_periodo : 1,
		       ap.intervalo, ap.baliza ? "" : "; sin baliza aún: se dice cuando llegue");
	}
}

static int r_canal(int c)
{
	if (c >= 1 && c <= 14)
		canal_pedido = c;		/* (el escaneo lo hace el firmware; este, para bss()) */
	return 0;
}

/* una trama 802.11 por la cola 5 (pcie/tx.c, iwl_trans_pcie_tx, y
 * mvm/tx.c, iwl_mvm_set_tx_cmd e iwl_mvm_set_tx_cmd_rate): la orden TX_CMD
 * con la cabecera corta (4 octetos) en un búfer: los primeros 20 octetos van
 * copiados en el primer TB; el segundo, el resto de la orden y la cabecera
 * 802.11 (hasta múltiplo de 4: si hay relleno, TX_CMD_FLG_MH_PAD); el
 * tercero, el cuerpo. Y la tabla de octetos del planificador al día */
static int cab_80211(const o8 *t)
{
	int l = 24;

	if ((t[1] & 3) == 3)
		l += 6;
	if ((t[0] & 0x8C) == 0x88)
		l += 2;				/* QoS */
	return l;
}

static int r_enviar(const o8 *t, int n, int vel)
{
	int idx, k, cab, l1, tb1, datos, nulo, eapol, i;
	o8 *b, *tc, *primero, *f;
	d32 bf, pf, fl, tasa_ = 0;

	if (!vivo || n < 24)
		return -1;
	if ((t[0] & 0xFC) == 0x40)
		return 0;			/* los sondeos los manda el firmware al escanear (barre_sola) */
	if (!ap.hay || !cola_puesta || memcmp(t + 4, ap.bssid, 6) != 0)
		return -1;
	if (tx_vuelo >= NTX - 1)
		atiende();			/* (las respuestas de lo mandado) */
	if (tx_vuelo >= NTX - 1) {
		tx_mal++;
		if (!tx_llena_dicha++)
			hl_log(1, "iwl: (!) la cola %d está llena: el firmware no dice que haya mandado lo de antes\n", QT);
		return -1;
	}
	cab = cab_80211(t);
	if (n < cab || 4 + 0x38 + cab + 4 + (n - cab) > TXTAM)
		return -1;
	idx = wp5;
	k = idx % NTX;
	b = txb + k * TXTAM;
	bf = txb_f + k * TXTAM;
	primero = txb + NTX * TXTAM + 64 * k;
	pf = txb_f + NTX * TXTAM + 64 * k;
	memset(b, 0, 4 + 0x38);
	b[0] = C_TX; b[1] = 0;
	pon16(b + 2, (QT << 8) | idx);
	tc = b + 4;
	datos = (t[0] & 0x0C) == 0x08;
	nulo = datos && (t[0] & 0x40);
	eapol = datos && n >= cab + 8 && t[cab + 6] == 0x88 && t[cab + 7] == 0x8E && !(t[1] & 0x40);
	fl = TXF_SEQ_CTL;			/* (w80211 no numera: lo hace el firmware) */
	if (!(t[4] & 1))
		fl |= TXF_ACK;
	/* prioridad frente al Bluetooth (coex.c, iwl_mvm_bt_coex_tx_prio): la
	 * gestión, el acuerdo de claves y las vacías, la 3; los datos, la 1 (BE) */
	fl |= (d32)(!datos || nulo || eapol ? 3 : 1) << 11;
	if (datos && !vel && lq_puesta) {
		fl |= TXF_STA_RATE;		/* de la tabla del LQ_CMD, desde la primera (initial_rate_index 0) */
	} else {
		tasa_ = tasa(vel);
		if (!tasa_) {
			/* la más baja del punto de acceso (la de la gestión) */
			int m = 0;
			for (i = 0; i < ap.nvel; i++)
				if (tasa(ap.vels[i] & 0x7F) && (!m || (ap.vels[i] & 0x7F) < m))
					m = ap.vels[i] & 0x7F;
			tasa_ = tasa(m ? m : 2);
		}
	}
	l1 = 4 + 0x38 + cab - 20;
	tb1 = (l1 + 3) & ~3;
	if (tb1 != l1)
		fl |= TXF_MH_PAD;
	pon16(tc + 0x00, n);
	pon16(tc + 0x02, 0);			/* offload_assist: sin sumas */
	pon32(tc + 0x04, fl);
	pon32(tc + 0x0C, tasa_);
	tc[0x10] = STA_AP;
	tc[0x11] = 0;				/* sec_ctl: sin cifrar (ya va cifrada) */
	pon32(tc + 0x28, 0xFFFFFFFFu);		/* life_time: TX_CMD_LIFE_TIME_INFINITE */
	pon32(tc + 0x2C, pf + 4 + 8);		/* dram_lsb_ptr: el «scratch» de la copia del primer TB */
	tc[0x30] = 0;
	tc[0x31] = 60;				/* rts_retry_limit */
	tc[0x32] = 15;				/* data_retry_limit */
	tc[0x33] = datos ? 0 : 8;		/* tid_tspec: IWL_TID_NON_QOS o el de la gestión */
	/* pm_frame_timeout: PM_FRAME_ASSOC (3) en la asociación, PM_FRAME_MGMT
	 * (2) en la otra gestión y el acuerdo de claves, PM_FRAME_NONE (0) en los datos */
	pon16(tc + 0x34, !datos ? ((t[0] & 0xF0) == 0x00 || (t[0] & 0xF0) == 0x20 ? 3 : 2) : eapol ? 2 : 0);
	memcpy(tc + 0x38, t, cab);
	memset(b + 4 + 0x38 + cab, 0, tb1 - l1);
	f = b + 20 + tb1;
	memcpy(f, t + cab, n - cab);
	memcpy(primero, b, 20);
	/* el TFD: 3 TB (o 2 sin cuerpo) */
	{
		o8 *d = tfd[2] + 128 * idx;
		int nt = 2;
		memset(d, 0, 128);
		pon32(d + 4, pf);
		pon16(d + 8, 20 << 4);
		pon32(d + 10, bf + 20);
		pon16(d + 14, tb1 << 4);
		if (n > cab) {
			pon32(d + 16, bf + 20 + tb1);
			pon16(d + 20, (n - cab) << 4);
			nt = 3;
		}
		d[3] = nt;
	}
	/* la tabla de octetos del planificador (iwl_txq_gen1_update_byte_cnt_tbl):
	 * el largo + 4 del CRC + 4 del delimitador, con la estación arriba */
	{
		o8 *e = bc + 640 * QT + 2 * idx;
		p16 v = (p16)((n + 8) | (STA_AP << 12));
		pon16(e, v);
		if (idx < 64)
			pon16(bc + 640 * QT + 2 * (256 + idx), v);
	}
	wp5 = (idx + 1) & 0xFF;
	tx_vuelo++;
	W(HBUS_WRPTR, wp5 | (QT << 8));
	return 0;
}

/* la respuesta del firmware a una trama (mvm/tx.c, iwl_mvm_rx_tx_cmd_single:
 * TX_RSP v3 en la familia 7000, el estado en +36) */
static void tx_resp(int idx, const o8 *d, int n)
{
	d32 st;

	if (n < 40 || ((idx - rp5) & 0xFF) >= ((wp5 - rp5) & 0xFF))
		return;				/* (no es de lo que está en vuelo: de antes de poner la cola otra vez) */
	st = le16(d + 36) & 0xFF;
	if (st == 1 || st == 2) {		/* TX_STATUS_SUCCESS, DIRECT_DONE */
		tx_bien++;
		tx_vel = medios_de(le32(d + 4));
		w80211_tx_hecho(1);
	} else {
		tx_mal++;
		hl_log(3, "iwl: trama %d no mandada (estado %02X, %d intentos)\n", idx, st, d[3]);
		w80211_tx_hecho(0);
	}
	rp5 = (idx + 1) & 0xFF;
	tx_vuelo = (wp5 - rp5) & 0xFF;
	tx_llena_dicha = 0;
}

/* (w80211 pide el barrido antes de empezar a escuchar: el escaneo se manda
 * en la vuelta siguiente, para que no se pierda ninguna baliza) */
static int escaneo_pedido;
static void r_sondear(void)
{
	if (!vivo)
		return;
	if (escaneo_pedido && !escaneando) {
		escaneo_pedido = 0;
		escanea();
	}
	atiende();
	entrega_diferidas();
	if (!vivo || !ap.hay)
		return;
	/* sin asociar aún y acabado el TIME_EVENT: otro (w80211 sigue probando;
	 * si el firmware no lo acepta, cada medio segundo como mucho) */
	if (!ap.asociado && sta_puesta && cola_puesta && !te_vivo && !te_espera && P->ms() - te_t >= 500)
		protege(0);
	/* asociado sin haber oído una baliza: el contexto MAC con su DTIM al
	 * llegar la primera (como Linux con BSS_CHANGED_BEACON_INFO) */
	if (ap.asociado && ap.dtim_pendiente && ap.baliza) {
		ap.dtim_pendiente = 0;
		contexto_mac(ACC_MODIFY, 1);
	}
}
static void r_barrido(int empieza) { if (vivo && empieza) escaneo_pedido = 1; }
static void r_parar(void)
{
	if (vivo)
		para_hw();
	ap.hay = ap.asociado = 0;
	mac_puesta = binding_puesto = sta_puesta = cola_puesta = quota_puesta = lq_puesta = 0;
	te_vivo = te_espera = 0;
	dif_cab = dif_fin = 0;
}

/* (NO SE USA: el CCMP lo hace wpa.c; ver la cabecera) las claves de WPA2,
 * a la tarjeta: ADD_STA_KEY (mvm/sta.c,
 * iwl_mvm_send_sta_key e __iwl_mvm_remove_sta_key). Todas de la estación 0
 * (el punto de acceso, la del ADD_STA de la etapa 2). La de pares va en la
 * posición 0 o 1 de la tabla de claves del firmware, alternando: al
 * renovarla, la nueva se pone en la otra y la vieja se quita después (cuando
 * w80211 ve llegar tramas con la nueva, o a los W_T_VIEJA ms), como hace
 * mac80211 (primero la nueva, luego quitar la vieja). Las de grupo, en la
 * 2 + KeyID, con el bit de multidifusión. El CCMP lo hace el firmware; el
 * número de paquete (PN) lo pone y lo comprueba el controlador, así que el
 * contador de recepción no se le da. La orden es de 64 octetos (la v1) o de
 * 76 si el firmware tiene la API TKIP_MIC_KEYS (la v2: las claves MIC de TKIP
 * y el contador de envío, a cero). Ni la clave ni nada de ella va al registro */
#define STA_KEY_FLG_CCM		0x0002
#define STA_KEY_FLG_WEP_KEY_MAP	0x0008
#define STA_KEY_NOT_VALID	0x0800
#define STA_KEY_MULTICAST	0x4000
int iwl_pon_clave(int par, int id, int ranura, const o8 *tk, const o8 *rsc)
{
	o8 c[76];
	int n = iwl_fw_api(FW, IWL_API_TKIP_MIC_KEYS) ? 76 : 64;
	p16 fl = ((par ? 0 : id) & 3) << 8;
	int k;

	(void)rsc;
	if (!vivo)
		return -1;
	memset(c, 0, sizeof c);
	c[0] = 0;				/* sta_id: el punto de acceso */
	c[1] = par ? (ranura & 1) : 2 + (id & 3);	/* key_offset */
	if (tk) {
		fl |= STA_KEY_FLG_CCM;
		memcpy(c + 4, tk, 16);		/* key[32]: los 16 de CCMP */
	} else {
		fl |= STA_KEY_FLG_WEP_KEY_MAP | STA_KEY_NOT_VALID;	/* NO_ENC: quitarla */
	}
	if (!par)
		fl |= STA_KEY_MULTICAST;
	pon16(c + 2, fl);
	k = orden(1, C_ADD_STA_KEY, c, n, 2000);
	memset(cmd + 8, 0, n);			/* (la copia de la orden, sin la clave) */
	if (k < 0 || (estado_resp() & 0xFF) != 1) {
		memset(c, 0, sizeof c);
		hl_log(0, "iwl: la tarjeta no acepta la clave %s (%08X)\n", par ? "por pares" : "de grupo", estado_resp());
		return -1;
	}
	memset(c, 0, sizeof c);
	hl_log(3, "iwl: clave %s %s (posición %d)\n", par ? "por pares" : "de grupo", tk ? "puesta" : "quitada",
	       par ? (ranura & 1) : 2 + (id & 3));
	return 0;
}

/* ------------------------------------------------------------ la entrada */
int iwl_reconoce(d32 id, const char **m)
{
	static const struct { p16 d; const char *n; int estado; } t[] = {
		{ 0x095A, "Intel Wireless-AC 7265", 0 }, { 0x095B, "Intel Wireless-AC 7265", 0 },
		{ 0x3165, "Intel Wireless-AC 3165", 0 }, { 0x3166, "Intel Wireless-AC 3165", 0 },
		{ 0x24FB, "Intel Wireless-AC 3168", 0 },
		/* (21/12/2026, el Dell Chromebook 11 3120) con su firmware, el 17 */
		{ 0x08B1, "Intel Wireless-AC 7260", 0 }, { 0x08B2, "Intel Wireless-AC 7260", 0 },
		{ 0x08B3, "Intel Wireless-AC 3160", 0 }, { 0x08B4, "Intel Wireless-AC 3160", 0 },
		{ 0x24F3, "Intel Wireless 8260 (aún no: familia 8000)", 1 }, { 0x24FD, "Intel Wireless 8265 (aún no: familia 8000)", 1 },
		{ 0x9DF0, "Intel Wireless-AC 9560/9462 CNVi, Cannon Point-LP (aún no: familia 9000)", 1 },
		{ 0xA370, "Intel Wireless-AC 9560/9462 CNVi, Cannon Point-H (aún no: familia 9000)", 1 },
		{ 0x31DC, "Intel Wireless-AC 9560/9462 CNVi, Gemini Lake (aún no: familia 9000)", 1 },
		{ 0x30DC, "Intel Wireless-AC 9560 CNVi (aún no: familia 9000)", 1 },
		{ 0x2526, "Intel Wireless-AC 9260 (aún no: familia 9000)", 1 },
		{ 0x271B, "Intel Wireless-AC 9162 (aún no)", 1 }, { 0x271C, "Intel Wireless-AC 9162 (aún no)", 1 },
		{ 0x02F0, "Intel CNVi de Comet Lake: AX201 o 9560 (aún no: familia 22000, gen2)", 1 },
		{ 0x06F0, "Intel CNVi de Comet Lake-H: AX201 o 9560 (aún no: gen2)", 1 },
		{ 0x34F0, "Intel CNVi de Ice Lake: AX201 o 9560 (aún no: gen2)", 1 },
		{ 0x4DF0, "Intel CNVi de Jasper Lake: AX201 o 9560 (aún no: gen2)", 1 },
		{ 0xA0F0, "Intel CNVi de Tiger Lake-LP: AX201 o 9560 (aún no: familia 22000, gen2)", 1 },
		{ 0x43F0, "Intel CNVi de Tiger Lake-H: AX201 o 9560 (aún no: gen2)", 1 },
		{ 0x2723, "Intel Wi-Fi 6 AX200 (aún no: gen2)", 1 },
		{ 0x2725, "Intel Wi-Fi 6E AX210 (aún no: gen3)", 1 },
		{ 0x51F0, "Intel CNVi de Alder Lake-P: AX211/AX201 (aún no: gen3)", 1 },
		{ 0x51F1, "Intel CNVi de Raptor Lake-P: AX211/AX201 (aún no: gen3)", 1 },
		{ 0x54F0, "Intel CNVi de Alder Lake-N: AX211/AX201 (aún no: gen3)", 1 },
		{ 0x7A70, "Intel CNVi de Raptor Lake-S: AX211 (aún no: gen3)", 1 },
		{ 0x7AF0, "Intel CNVi de Alder Lake-S: AX211 (aún no: gen3)", 1 },
		{ 0x7E40, "Intel CNVi de Meteor Lake: AX211/BE200 (aún no)", 1 },
	};
	int i;

	if ((id & 0xFFFF) != 0x8086)
		return -1;
	for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++)
		if (t[i].d == (id >> 16)) {
			if (m)
				*m = t[i].n;
			return t[i].estado;
		}
	return -1;
}

/* los nombres de linux-firmware para esta tarjeta (por la revisión del chip) */
const char *const *iwl_nombres_para(d32 id, d32 rev)
{
	static const char *const n7265d[] = { "iwlwifi-7265D-29.ucode", NULL };
	static const char *const n7265[] = { "iwlwifi-7265-17.ucode", "iwlwifi-7265D-29.ucode", NULL };
	static const char *const n3168[] = { "iwlwifi-3168-29.ucode", NULL };
	/* (la 7260 y la 3160: el 17 es el último que publicó Intel para ellas) */
	static const char *const n7260[] = { "iwlwifi-7260-17.ucode", NULL };
	static const char *const n3160[] = { "iwlwifi-3160-17.ucode", NULL };
	int d = id >> 16;

	if (d == 0x24FB)
		return n3168;
	if (d == 0x08B1 || d == 0x08B2)
		return n7260;
	if (d == 0x08B3 || d == 0x08B4)
		return n3160;
	if ((d == 0x095A || d == 0x095B) && (rev & 0xFFF0) != 0x210)
		return n7265;
	return n7265d;
}

int iwl_arranca(const struct iwl_plat *p, d32 id, const struct iwl_fw *fw, struct radio **r)
{
	P = p;
	FW = fw;
	iwl_reconoce(id, &modelo);
	hw_rev = R(CSR_HW_REV);
	if (hw_rev == 0xFFFFFFFF) {
		hl_log(0, "iwl: la tarjeta no contesta (sus registros dan FF)\n");
		return -1;
	}
	{
		/* (iwl-csr.h, CSR_HW_REV_TYPE_*) el tipo del chip */
		d32 tipo = hw_rev & 0xFFF0, d = id >> 16;
		int es7260 = d == 0x08B1 || d == 0x08B2, es3160 = d == 0x08B3 || d == 0x08B4;

		hl_log(2, "iwl: %s, CSR_HW_REV %08X (tipo %03X%s, paso %u)\n", modelo, hw_rev, (hw_rev >> 4) & 0xFFF,
		       tipo == 0x210 ? ": 7265D" : tipo == 0x140 ? ": 7260" : tipo == 0x160 ? ": 3160" : tipo == 0x180 ? ": 7265" : "",
		       (hw_rev & 0xC) >> 2);
		/* lo propio de la 7260 y la 3160 lo dice el ID del PCI (cfg/7000.c) */
		con_osc = es7260 || es3160;
		con_xtal = es7260;
		if ((es7260 && tipo != 0x140) || (es3160 && tipo != 0x160) || (!con_osc && (tipo == 0x140 || tipo == 0x160)))
			hl_log(1, "iwl: (!) el tipo del chip (%03X) no es el que se espera de %04X:%04X: se sigue con lo del ID\n",
			       tipo >> 4, id & 0xFFFF, d);
		if (con_osc)
			hl_log(2, "iwl: %s: con el oscilador de L1 forzado y el modo de interrupción del anfitrión%s\n",
			       es7260 ? "7260" : "3160", con_xtal ? ", y el cristal de bajo consumo al pararla" : "");
	}
	if (!fw->hay_phy_sku || !fw->img[IWL_IMG_INIT].n || iwl_fw_capa(fw, IWL_CAPA_UMAC_SCAN) || fw->n_cpu != 1) {
		hl_log(0, "iwl: este firmware no es de la familia 7000 (sin INIT o PHY_SKU, o con escaneo UMAC, o %u CPU)\n", fw->n_cpu);
		return -1;
	}
	if (!iwl_fw_capa(fw, IWL_CAPA_DQA))
		hl_log(1, "iwl: (!) este firmware no tiene DQA: la cola de órdenes de este controlador es la de DQA\n");
	/* las antenas, las que dice el firmware (PHY_SKU: mvm.h,
	 * iwl_mvm_get_valid_tx_ant; en la familia 7000 el NVM no las recorta) */
	ant_tx = (fw->phy_sku >> 16) & 0xF;
	ant_rx = (fw->phy_sku >> 20) & 0xF;
	if (!ant_tx || !ant_rx || ant_tx > 7 || ant_rx > 7) {
		hl_log(1, "iwl: (!) el firmware dice unas antenas que no valen (TX %X, RX %X): se usan las dos\n", ant_tx, ant_rx);
		ant_tx = ant_rx = 3;
	}
	hl_log(2, "iwl: firmware %u: %s, %s, %s; antenas TX %X, RX %X\n", fw->ver, iwl_fw_capa(fw, IWL_CAPA_DQA) ? "con DQA" : "SIN DQA",
	       iwl_fw_capa(fw, IWL_CAPA_LAR) ? "con LAR (el país lo dice él)" : "sin LAR (los canales, del NVM)",
	       iwl_fw_api(fw, IWL_API_TKIP_MIC_KEYS) ? "claves v2" : "claves v1", ant_tx, ant_rx);
	if (!ctl) {
		ctl = P->dma(4096, &ctl_f);
		rbs = P->dma(NRB * RBTAM, &rbs_f);
		tfd[0] = P->dma(NTFD * 128, &tfd_f[0]);
		tfd[1] = P->dma(NTFD * 128, &tfd_f[1]);
		tfd[2] = P->dma(NTFD * 128, &tfd_f[2]);
		txb = P->dma(NTX * TXTAM + NTX * 64, &txb_f);
		bc = P->dma(0x5000, &bc_f);
		kw = P->dma(4096, &kw_f);
		cmd = P->dma(CMDTAM, &cmd_f);
		trozo = P->dma(TROZO, &trozo_f);
		if (!ctl || !rbs || !tfd[0] || !tfd[1] || !tfd[2] || !txb || !bc || !kw || !cmd || !trozo) {
			hl_log(0, "iwl: no hay memoria de DMA para las colas\n");
			return -1;
		}
	}
	memset(&ap, 0, sizeof ap);
	mac_puesta = binding_puesto = sta_puesta = cola_puesta = quota_puesta = lq_puesta = 0;
	te_vivo = te_espera = 0;
	wp5 = rp5 = tx_vuelo = 0;
	dif_cab = dif_fin = 0;
	canal_pedido = 1;
	if (arranca_hw() < 0 || fase_init() < 0 || fase_rt() < 0)
		return -1;
	iwlr.nombre = modelo;
	iwlr.canal = r_canal;
	iwlr.enviar = r_enviar;
	iwlr.sondear = r_sondear;
	iwlr.barrido = r_barrido;
	iwlr.bss = r_bss;
	iwlr.parar = r_parar;
	iwlr.clave = NULL;			/* el CCMP, en wpa.c (ver la cabecera) */
	iwlr.barre_sola = 1;
	*r = &iwlr;
	return 0;
}

int iwl_escaneando(void) { return escaneando; }

void iwl_cuentas(d32 *bien, d32 *mal, int *vel)
{
	*bien = tx_bien + rx_tramas;
	*mal = rx_malas + errores_fw + tx_mal;
	*vel = tx_vel;
}

void iwl_resumen(void)
{
	hl_log(2, "iwl: %s: %u tramas oídas, %u malas, %u perdidas esperando; %u mandadas, %u sin mandar; %u errores del firmware\n",
	       modelo, rx_tramas, rx_malas, dif_perdidas, tx_bien, tx_mal, errores_fw);
}
