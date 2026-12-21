/*
 * iwl_modelo.c - En el anfitrión: un modelo de una Intel Wireless-AC 7265D
 * (y, desde el 21/12/2026, de una 7260, una 3160 y una 7265 sin «D» con el
 * firmware 17: más abajo) (sus registros CSR, la periferia y la SRAM por HBUS, el canal de servicio
 * del FH, la cola de recepción con su rb_stts, la cola de órdenes con sus
 * TFD) y de lo que haría su firmware (ALIVE, el NVM, la calibración con el
 * PHY DB, las respuestas a las órdenes y un escaneo con tres redes), hecho a
 * mano a partir de la especificación de iwlwifi (docs/PENTIUM.md, «El Wi-Fi
 * de Intel»). Contra él corre el controlador de verdad
 * (wifi/nucleo/radio_iwl.c) y, encima, la gestión 802.11 (w80211.c): así se
 * prueba sin la tarjeta todo el protocolo, hasta la lista de redes.
 *
 * Lo que mira el modelo (y cuenta como fallo si no se cumple): que el
 * firmware llegue entero y a su sitio (octeto a octeto, en trozos de como
 * mucho 128 K y con LMPM_CHICK en la zona extendida), el «NIC access» antes
 * de tocar la periferia, la cabecera ancha de cada orden (grupo y largo), el
 * orden de las órdenes (el PHY DB devuelto entero antes de PHY_CFG, DQA antes
 * de la estación auxiliar, MCC_UPDATE antes de escanear), la forma de la
 * orden de escaneo (canales, la plantilla del probe con nuestra MAC) y que
 * el puntero de escritura de la recepción vaya de 8 en 8 sin dejar a la
 * tarjeta dos ranuras con el mismo búfer.
 *
 * (ETAPA 2, 28/11/2026) Y conectarse: el modelo contesta a MAC_CONTEXT,
 * PHY_CONTEXT, BINDING, ADD_STA del punto de acceso, SCD_QUEUE_CFG de su
 * cola (la 5), TIME_EVENT (con su notificación), LQ_CMD, TIME_QUOTA,
 * BEACON_FILTER, MAC_PM_POWER_TABLE y REMOVE_STA, mirando su forma y su
 * orden (el MAC antes del binding, el binding antes de la estación, la cola
 * después de la estación, el TIME_EVENT antes de autenticarse, la cuota con
 * el MAC asociado, la cola fuera antes de quitar la estación...); coge lo
 * que se manda por TX_CMD en la cola 5 (los TB, el relleno, la tabla del
 * planificador, la velocidad) y se lo da al punto de acceso de mentira de
 * wifi/nucleo/sim.c, y lo que este manda lo entrega como REPLY_RX_PHY y
 * REPLY_RX_MPDU si la tarjeta está en su canal. La prueba: conectar con
 * «HispaPrueba» (WPA2), ARP, DHCP, renovar las dos claves, 600 tramas
 * seguidas y una descarga con las claves renovándose, y desconectar.
 *
 * (LA 7260, 21/12/2026; el Dell Chromebook 11 3120) El modelo es de la
 * tarjeta que diga el firmware: con el 29 (LAR), la 7265D de siempre; con un
 * 17, una 7260 (8086:08B1, CSR_HW_REV 144h), una 3160 (08B3, 164h; una
 * antena) o una 7265 sin «D» (095A, 184h), según su nombre. Con el 17 mira
 * además: que NO se mande MCC_UPDATE (no tiene LAR: no la conoce) y que los
 * canales del escaneo sean los que valen en el NVM (11: su NVM de mentira no
 * da el 12 ni el 13; están en la palabra 20h de la sección SW, no en el
 * octeto 20h), BT_CONFIG sin MPLUT, las antenas del firmware en TX_ANT, en
 * el contexto PHY y en el escaneo; y de la tarjeta: en la 7260 y la 3160, el
 * oscilador de L1 forzado (OSC_CLK) y el bit 31 de CSR_INT_COALESCING antes
 * de soltar la CPU (tras cada reinicio), y en la 7260, al pararla, los doce
 * pasos del cristal de bajo consumo en su orden (y que la 7265 no haga
 * ninguna de las tres cosas).
 *
 *   build/iwl_modelo [iwlwifi-7265D-29.ucode iwlwifi-7260-17.ucode ...]
 *   (sin archivos, con dos firmwares de mentira hechos aquí: un 29 con LAR,
 *   la 7265D, y un 17 sin LAR, la 7260; con ellos, además, con los de
 *   verdad: sus secciones se cargan en el modelo; también vale IWL_FW="ruta
 *   ruta..." en vez de los argumentos)
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "nucleo.h"
#include "iwl.h"
#include "iwl_fw.h"

int iwl_arranca(const struct iwl_plat *p, d32 id, const struct iwl_fw *fw, struct radio **r);
const char *const *iwl_nombres_para(d32 id, d32 rev);
const struct iwl_plat *iwl_plat_prueba;

/* ---------------------------------------------------------- el entorno */
static d32 reloj_us;
static int detalle;
void hl_log(int nivel, const char *f, ...)
{
	va_list ap;
	if (nivel > 2 && !detalle)
		return;
	printf("  | ");
	va_start(ap, f);
	vprintf(f, ap);
	va_end(ap);
}
unsigned long hl_jiffies(void) { return reloj_us / 1000; }
d32 hl_azar(void) { return rand(); }
/* lo que llega para arriba (Ethernet II), como en tests/wifi/prueba_wifi.c:
 * el chorro numerado del punto de acceso de mentira, y lo demás */
static o8 ultima[1600];
static int ultima_n, entregadas;
static long esperado, saltos, repes, rotos;
void w_entrega_eth(const o8 *t, int n)
{
	if (n >= 18 && t[12] == 0x88 && t[13] == 0xb6) {
		long k = t[14] | (t[15] << 8) | (t[16] << 16) | ((long)t[17] << 24);
		int i;
		for (i = 4; i < n - 14; i++)
			if (t[14 + i] != (o8)(k * 31 + i))
				break;
		if (n != 14 + 1400 || i != n - 14)
			rotos++;
		else if (k == esperado)
			esperado++;
		else if (k < esperado)
			repes++;
		else
			saltos++;
		return;
	}
	if (n <= (int)sizeof ultima) {
		memcpy(ultima, t, n);
		ultima_n = n;
	}
	entregadas++;
}

static int bien, mal;
static void mira(int c, const char *q)
{
	if (c)
		bien++;
	else {
		mal++;
		printf("FALLO: %s\n", q);
	}
}
static int fallos_modelo;
static void queja(const char *q, d32 a)
{
	fallos_modelo++;
	if (fallos_modelo < 20)
		printf("MODELO: %s (%08X)\n", q, a);
}

/* ------------------------------------------------- la memoria de DMA */
#define DMA_BASE 0x01000000u
#define DMA_TAM (4u << 20)
static o8 *dma_mem;
static d32 dma_usado;
static void *p_dma(d32 tam, d32 *fis)
{
	d32 o = (dma_usado + 4095) & ~4095u;
	if (o + tam > DMA_TAM)
		return NULL;
	dma_usado = o + tam;
	memset(dma_mem + o, 0, tam);
	*fis = DMA_BASE + o;
	return dma_mem + o;
}
static o8 *virt(d32 f, d32 n)
{
	if (f < DMA_BASE || f - DMA_BASE + n > DMA_TAM) {
		queja("DMA fuera de la memoria dada", f);
		return dma_mem;
	}
	return dma_mem + (f - DMA_BASE);
}
static p16 le16(const o8 *p) { return p[0] | (p[1] << 8); }
static d32 le32(const o8 *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((d32)p[3] << 24); }
static void pon16(o8 *p, p16 v) { p[0] = v; p[1] = v >> 8; }
static void pon32(o8 *p, d32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* ------------------------------------------------------- la tarjeta */
static const o8 MAC[6] = { 0x34, 0xE6, 0xAD, 0x12, 0x34, 0x56 };
/* qué tarjeta es el modelo (cfg/7000.c de Linux: lo propio de cada una) */
static const struct variante {
	const char *nombre;
	d32 id, hw_rev;
	int osc;				/* host_interrupt_operation_mode: 7260 y 3160 */
	int xtal;				/* lp_xtal_workaround: la 7260 */
	p16 nvm_ver;
} V7265D = { "7265D", 0x095A8086, 0x218, 0, 0, 0x0C11 }, V7260 = { "7260", 0x08B18086, 0x144, 1, 1, 0x0A1D },
  V3160 = { "3160", 0x08B38086, 0x164, 1, 0, 0x0709 }, V7265 = { "7265", 0x095A8086, 0x184, 0, 0, 0x0A1D }, *V = &V7265D;
static d32 shr[0x200 / 4];			/* los registros compartidos del APMG */
static int xtal_paso, xtal_hechas, xtal_mal, osc_mal, vio_tx_ant_mal, vio_bt_mal;
static int fw_lar(void);
static d32 fw_ant_tx(void), fw_ant_rx(void);
/* (la 7260) un paso del cristal de bajo consumo: solo cuenta en su orden */
static void xtal(int paso)
{
	if (xtal_paso == paso - 1) {
		xtal_paso = paso;
		if (paso == 12) {
			xtal_hechas++;
			xtal_paso = 0;
		}
	}
}
static d32 csr[0x2000 / 4];
static d32 int_pend;
static d32 prph_dir, mem_dir;
#define NPRPH 64
static d32 prph_a[NPRPH], prph_v[NPRPH];
static int nprph;
static const struct iwl_fw *fw_esperado;
static o8 *sram;				/* lo cargado (por dirección: de 0 a 0x60000 y la de 0x800000) */
static d32 cargado_bytes, trozo_max;
static int imagen_viva = -1;			/* 0 RT, 1 INIT */
static int cuantos_alive, nic_access_falta;
static int hw_r;				/* la ranura siguiente que llenará la tarjeta */
static int rx_listo;
static int tx_r0;
/* lo que ha pasado con las órdenes */
static int vio_bt, vio_nvm, vio_dqa, vio_aux, vio_mcc, vio_scan, vio_phydb, vio_phydb_mal, vio_phycfg_rt, vio_power;
static int orden_mal, cabecera_mal, wptr_mal;
static int clave_n, clave_sta, clave_pos, clave_fl;	/* el último ADD_STA_KEY */
static o8 clave_k[16];
static d32 escaneo_canales;
/* (etapa 2) la asociación: lo que el firmware tiene puesto y lo que ha visto */
static struct radio *ap_sim;		/* el punto de acceso de mentira (wifi/nucleo/sim.c) */
static int con_ap, canal_esc, phy_canal = 1;
static int mac_hay, mac_asoc, mac_aid, mac_dtim; static d32 mac_filtro; static o8 mac_bssid[6];
static int bind_hay, sta0_hay, sta0_aid, q5_activa, q5_ssn, te_corre, te_n, quota_bien, lq_hay, bf_vista, pm_vista;
static d32 sta0_colas, lq0;
static int vio_mac, vio_q5_fuera, vio_bind_fuera, vio_rmsta;
static int tx_r5, tx_n, tx_auth, tx_asoc, tx_datos, tx_cifradas, tx_sta_rate;
static p16 seq_fw;

static d32 *prph_ref(d32 a)
{
	int i;
	for (i = 0; i < nprph; i++)
		if (prph_a[i] == a)
			return &prph_v[i];
	if (nprph < NPRPH) {
		prph_a[nprph] = a;
		prph_v[nprph] = 0;
		return &prph_v[nprph++];
	}
	return &prph_v[0];
}
static int acceso(void) { return csr[0x24 / 4] & 8; }
static int fw_lar(void) { return iwl_fw_capa(fw_esperado, IWL_CAPA_LAR); }
static d32 fw_ant_tx(void) { return (fw_esperado->phy_sku >> 16) & 0xF; }
static d32 fw_ant_rx(void) { return (fw_esperado->phy_sku >> 20) & 0xF; }

/* el PHY DB que da INIT (y que la RT tiene que recibir igual) */
static o8 phydb_ej[5][40];
static int phydb_n[5] = { 30, 34, 6, 6, 12 };
static const int phydb_tipo[5] = { 1, 2, 4, 4, 5 };

/* ---- lo que la tarjeta pone en la cola de recepción ---- */
#define MAXPEND 64
static o8 pend[MAXPEND][2600];
static int pend_n[MAXPEND], pend_c, pend_f;
static void encola(int cmd, int grupo, int seq, const void *d, int n)
{
	o8 *p;
	if ((pend_f + 1) % MAXPEND == pend_c) {
		queja("la cola del modelo se llena", n);
		return;
	}
	p = pend[pend_f];
	pon32(p, (n + 4) & 0x3FFF);
	p[4] = cmd; p[5] = grupo;
	pon16(p + 6, seq);
	memcpy(p + 8, d, n);
	pend_n[pend_f] = 8 + n;
	pend_f = (pend_f + 1) % MAXPEND;
}
static void entrega(void)
{
	while (rx_listo && pend_c != pend_f) {
		int w = csr[0x1BC8 / 4] & 0xFF;
		o8 *rbd = virt(csr[0x1BC4 / 4] << 8, 1024), *rb, *st;
		if (hw_r == w)
			return;			/* sin ranuras: espera a que las dé */
		rb = virt(le32(rbd + 4 * hw_r) << 8, 4096);
		memcpy(rb, pend[pend_c], pend_n[pend_c]);
		pon32(rb + ((pend_n[pend_c] + 63) & ~63), 0x55550000);
		pend_c = (pend_c + 1) % MAXPEND;
		hw_r = (hw_r + 1) & 0xFF;
		st = virt(csr[0x1BC0 / 4] << 4, 16);
		pon16(st, hw_r);
		int_pend |= 0x80000000;
	}
}

static void baliza(int canal, const char *ssid, int rsn, int energia, int oculta)
{
	o8 phy[0x44], m[300];
	int n = 0, l = strlen(ssid);
	memset(phy, 0, sizeof phy);
	pon16(phy + 0x14, 1);
	pon16(phy + 0x16, canal);
	phy[0x1C] = energia;
	phy[0x1D] = energia + 6;
	encola(0xC0, 0, 0x8000, phy, sizeof phy);
	memset(m, 0, sizeof m);
	o8 *t = m + 4;
	t[0] = 0x80;
	memset(t + 4, 0xFF, 6);
	t[10] = 0x00; t[11] = 0x11; t[12] = 0x22; t[13] = 0x33; t[14] = 0x44; t[15] = canal;
	memcpy(t + 16, t + 10, 6);
	n = 24;
	memset(t + n, 0, 8); n += 8;
	t[n++] = 100; t[n++] = 0;
	t[n++] = rsn ? 0x11 : 0x01; t[n++] = 0x04;
	t[n++] = 0; t[n++] = oculta ? 0 : l;
	if (!oculta) { memcpy(t + n, ssid, l); n += l; }
	t[n++] = 1; t[n++] = 4; t[n++] = 0x82; t[n++] = 0x84; t[n++] = 0x8B; t[n++] = 0x96;
	t[n++] = 3; t[n++] = 1; t[n++] = canal;
	if (rsn) {
		static const o8 r[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 2, 0, 0 };
		memcpy(t + n, r, sizeof r);
		n += sizeof r;
	}
	pon16(m, n);
	pon32(m + 4 + n, 3);			/* CRC_OK | OVERRUN_OK */
	encola(0xC1, 0, 0x8000, m, 4 + n + 4);
}

/* ¿una velocidad de 802.11b/g en la forma del firmware (PLCP, CCK y la antena)? */
static int tasa_vale(d32 v)
{
	static const o8 cck[4] = { 10, 20, 55, 110 }, ofdm[8] = { 13, 15, 5, 7, 9, 11, 1, 3 };
	int k, es = 0;
	if (!(v & 0xC000) || (v & ~0xC2FFu))
		return 0;
	for (k = 0; k < 4; k++)
		es |= (v & 0x200) && (v & 0xFF) == cck[k];
	for (k = 0; k < 8; k++)
		es |= !(v & 0x200) && (v & 0xFF) == ofdm[k];
	return es;
}

/* una orden de la cola 0 */
static void orden(const o8 *c, int total)
{
	int id = c[0], grupo = c[1], seq = le16(c + 2), n = le16(c + 4);
	const o8 *d = c + 8;
	o8 r[400];
	int rn = 4, i;

	memset(r, 0, sizeof r);
	if (n != total - 8 || (grupo != 1 && !(grupo == 5 && id == 0))) {
		cabecera_mal++;
		queja("cabecera ancha mal (grupo o largo)", (grupo << 8) | id);
	}
	switch (id | (grupo == 5 ? 0x500 : 0)) {
	case 0x9B:
		vio_bt++;
		if (n != 8 || le32(d) != 1 || le32(d + 4) != (iwl_fw_capa(fw_esperado, IWL_CAPA_BT_MPLUT) ? 0x15u : 0x11u)) {
			vio_bt_mal++;
			queja("BT_CONFIG mal (largo, modo, o MPLUT sin que el firmware lo tenga)", le32(d + 4));
		}
		break;
	case 0x88: {			/* NVM_ACCESS: el primer trozo */
		int sec = le16(d + 2);
		vio_nvm++;
		pon16(r, le16(d + 4)); pon16(r + 4, sec);
		if (sec == 0) {
			o8 *s = r + 8;
			s[0x2A] = MAC[1]; s[0x2B] = MAC[0]; s[0x2C] = MAC[3]; s[0x2D] = MAC[2]; s[0x2E] = MAC[5]; s[0x2F] = MAC[4];
			pon16(r + 2, 0x60);
			rn = 8 + 0x60;
		} else if (sec == 1) {
			o8 *s = r + 8;
			/* la sección SW: la versión, la radio, el SKU y, en la palabra
			 * 20h (el octeto 40h), los canales. Sin LAR (el firmware 17), el
			 * 12 y el 13 no valen (como en una tarjeta de EE. UU.); en el
			 * octeto 20h, donde NO están, algo que parece otra cosa (solo
			 * valdrían los canales pares) */
			pon16(s, V->nvm_ver); pon16(s + 2, 0x3318); pon16(s + 4, 0x0F);
			for (i = 0; i < 14; i++) {
				pon16(s + 0x20 + 2 * i, i & 1 ? 0x109 : 0x100);
				pon16(s + 0x40 + 2 * i, i < (fw_lar() ? 13 : 11) ? 0x109 : 0);
			}
			pon16(r + 2, 0x100);
			rn = 8 + 0x100;
		} else {
			pon16(r + 6, 1);
			rn = 8;
		}
		break;
	}
	case 0x98:
		if (n != 4 || le32(d) != fw_ant_tx()) {
			vio_tx_ant_mal++;
			queja("TX_ANT no dice las antenas del firmware (PHY_SKU)", le32(d));
		}
		break;
	case 0x6A:
		if (imagen_viva == 1) {		/* INIT: calibra y da el PHY DB */
			for (i = 4; i >= 0; i--) {
				o8 b[48];
				pon16(b, phydb_tipo[i]);
				pon16(b + 2, phydb_n[i]);
				memcpy(b + 4, phydb_ej[i], phydb_n[i]);
				encola(0x6B, 0, 0x8000, b, 4 + phydb_n[i]);
			}
			encola(0x04, 0, 0x8000, r, 4);
		} else {
			if (vio_phydb != 5)
				queja("PHY_CFG en la RT sin haber devuelto todo el PHY DB", vio_phydb);
			vio_phycfg_rt++;
		}
		break;
	case 0x6C: {
		int t = le16(d), l = le16(d + 2), ok = 0;
		for (i = 0; i < 5; i++)
			if (phydb_tipo[i] == t && phydb_n[i] == l && memcmp(d + 4, phydb_ej[i], l) == 0)
				ok = 1;
		vio_phydb++;
		if (!ok)
			vio_phydb_mal++;
		break;
	}
	case 0x500: vio_dqa++; break;
	case 0x1D:
		if (n != 12)
			queja("SCD_QUEUE_CFG de otro largo", n);
		if (d[3] == 5) {		/* la de la estación del punto de acceso */
			if (d[4] == 1) {
				if (!sta0_hay || d[1] != 0 || d[2] != 8 || d[5] != 0 || d[6] != 3 || !d[7] || le16(d + 8) != q5_ssn)
					queja("SCD_QUEUE_CFG de la cola 5 mal (estación, TID, FIFO, ventana o su SSN)", le32(d));
				q5_activa = 1;
				tx_r5 = q5_ssn;
			} else if (d[4] == 0) {
				q5_activa = 0;
				vio_q5_fuera++;
			}
			break;
		}
		if (!vio_dqa)
			queja("la cola auxiliar antes de DQA", 0);
		if (d[1] != 1 || d[3] != 1 || d[6] != 5 || d[4] != 1)
			queja("SCD_QUEUE_CFG de la auxiliar mal", le32(d));
		break;
	case 0x18:
		if (n != 44)
			queja("ADD_STA de otro largo (la v7 es de 44)", n);
		if (d[0x10] == 0) {		/* la del punto de acceso */
			if (d[0] == 0) {
				if (!bind_hay || sta0_hay || memcmp(d + 8, mac_bssid, 6) || le32(d + 4) != 0 || le16(d + 2) != 0xFFFF)
					queja("ADD_STA del punto de acceso sin binding, dos veces o mal (BSSID, MAC o TID)", 0);
				sta0_hay = 1;
				sta0_colas = le32(d + 0x28);
			} else if (d[0] == 1) {
				if (!sta0_hay)
					queja("ADD_STA MODIFY sin la estación", 0);
				if (d[0x11] & 0x80) {
					sta0_colas = le32(d + 0x28);
					if (sta0_colas != 0x20 || !q5_activa)
						queja("la estación no tiene la cola 5, o la tiene sin configurar", sta0_colas);
				}
				if (le16(d + 0x24))
					sta0_aid = le16(d + 0x24);
			} else
				queja("ADD_STA con otro modo", d[0]);
		} else {
			vio_aux++;
			if (d[0x10] != 1 || le32(d + 4) != 4 || le32(d + 0x28) != 2)
				queja("ADD_STA de la auxiliar mal", n);
		}
		r[0] = 1;			/* ADD_STA_SUCCESS */
		break;
	case 0x17:			/* ADD_STA_KEY (v1, 64, o v2, 76) */
		clave_n = n;
		clave_sta = d[0]; clave_pos = d[1]; clave_fl = le16(d + 2);
		memcpy(clave_k, d + 4, 16);
		r[0] = 1;			/* ADD_STA_SUCCESS */
		break;
	case 0x08:			/* PHY_CONTEXT (v1): el 0; al asociarse, al canal del punto de acceso */
		if (n != 36 || le32(d) != 0 || (le32(d + 4) != 1 && le32(d + 4) != 2) || d[0x10] != 1 || d[0x11] < 1 || d[0x11] > 13)
			queja("PHY_CONTEXT mal", n);
		if (le32(d + 0x14) != fw_ant_tx() || le32(d + 0x18) != ((fw_ant_rx() << 1) | 0x1400))
			queja("PHY_CONTEXT con otras antenas que las del firmware", le32(d + 0x18));
		phy_canal = d[0x11];
		if (con_ap)
			ap_sim->canal(phy_canal);
		break;
	case 0x28:			/* MAC_CONTEXT (estación) */
		vio_mac++;
		if (n != 0x94 || le32(d) != 0 || le32(d + 8) != 5 || memcmp(d + 0x10, MAC, 6) || !(le32(d + 0x34) & 4))
			queja("MAC_CONTEXT mal (largo, id, tipo, nuestra MAC o ACCEPT_GRP)", n);
		if (le32(d + 4) == 1) {
			if (mac_hay)
				queja("MAC_CONTEXT ADD dos veces", 0);
			mac_hay = 1;
		} else if (le32(d + 4) != 2 || !mac_hay)
			queja("MAC_CONTEXT MODIFY sin ADD (u otra acción)", le32(d + 4));
		memcpy(mac_bssid, d + 0x18, 6);
		mac_filtro = le32(d + 0x34);
		mac_asoc = le32(d + 0x64);
		mac_aid = le32(d + 0x64 + 0x24);
		mac_dtim = le32(d + 0x64 + 0x18);
		if (mac_asoc && (!sta0_hay || !sta0_aid || mac_aid != sta0_aid || !mac_dtim || le32(d + 0x64 + 0x10) != 100 ||
				 !(le32(d + 0x20) & 1) || !(le32(d + 0x24) & 1)))
			queja("el MAC asociado sin la estación, con otro AID, sin DTIM, sin el intervalo o sin las velocidades de los acuses", mac_aid);
		break;
	case 0x2B:			/* BINDING_CONTEXT v1 */
		if (n != 24 || le32(d) != 0 || le32(d + 20) != 0)
			queja("BINDING mal (largo, id o PHY)", n);
		if (le32(d + 4) == 1) {
			if (!mac_hay || bind_hay || le32(d + 8) != 0 || le32(d + 12) != 0xFFFFFFFF || le32(d + 16) != 0xFFFFFFFF)
				queja("BINDING ADD sin MAC, dos veces o sin ser el MAC 0 solo", le32(d + 8));
			if (con_ap && phy_canal != 6)
				queja("BINDING ADD con el PHY en otro canal", phy_canal);
			bind_hay = 1;
		} else if (le32(d + 4) == 3) {
			if (sta0_hay || q5_activa)
				queja("BINDING REMOVE con la estación o su cola aún puestas", 0);
			bind_hay = 0;
			vio_bind_fuera++;
		} else
			queja("BINDING con otra acción", le32(d + 4));
		break;
	case 0x2C:			/* TIME_QUOTA v1 */
		if (n != 48)
			queja("TIME_QUOTA de otro largo", n);
		if (le32(d) == 0) {
			if (!bind_hay || !mac_asoc)
				queja("TIME_QUOTA para el binding 0 sin binding o sin el MAC asociado", 0);
			quota_bien = le32(d + 4) == 128 && le32(d + 12) == 0xFFFFFFFF && le32(d + 24) == 0xFFFFFFFF && le32(d + 36) == 0xFFFFFFFF;
		} else if (le32(d) == 0xFFFFFFFF && le32(d + 12) == 0xFFFFFFFF && le32(d + 24) == 0xFFFFFFFF && le32(d + 36) == 0xFFFFFFFF)
			quota_bien = 0;
		else
			queja("TIME_QUOTA mal", le32(d));
		break;
	case 0x29:			/* TIME_EVENT */
		if (n != 36)
			queja("TIME_EVENT de otro largo", n);
		if (le32(d + 4) == 1) {
			o8 nt[24];
			if (!bind_hay || !sta0_hay)
				queja("TIME_EVENT sin binding o sin la estación", 0);
			if (le32(d) != 0 || le32(d + 8) != 0 || !le32(d + 28) || !(le16(d + 34) & 1) || !(le16(d + 34) & 0x800))
				queja("TIME_EVENT mal (MAC, tipo, duración o política)", le16(d + 34));
			te_n++;
			pon32(r + 8, 0x100 + te_n);
			encola(id, grupo, seq, r, 16);
			memset(nt, 0, sizeof nt);
			pon32(nt + 8, 0x100 + te_n);
			pon32(nt + 16, 1);	/* TE_V2_NOTIF_HOST_EVENT_START */
			pon32(nt + 20, 1);
			encola(0x2A, 0, 0x8000, nt, 24);
			te_corre = 1;
			return;
		} else if (le32(d + 4) == 3) {
			if (!te_corre || le32(d + 8) != (d32)(0x100 + te_n))
				queja("TIME_EVENT REMOVE de uno que no está", le32(d + 8));
			te_corre = 0;
		} else
			queja("TIME_EVENT con otra acción", le32(d + 4));
		rn = 16;
		break;
	case 0x19:			/* REMOVE_STA */
		vio_rmsta++;
		if (n != 4 || d[0] != 0 || !sta0_hay || q5_activa)
			queja("REMOVE_STA mal, de otra o con su cola aún activa", d[0]);
		sta0_hay = 0;
		sta0_aid = 0;
		break;
	case 0x4E: {			/* LQ_CMD */
		int k;
		if (n != 88 || d[0] != 0 || !sta0_hay || !d[6])
			queja("LQ_CMD mal (largo, estación o antena)", n);
		for (k = 0; k < 16; k++)
			if (!tasa_vale(le32(d + 20 + 4 * k)))
				queja("LQ_CMD con una velocidad que no es de 802.11b/g", le32(d + 20 + 4 * k));
		lq0 = le32(d + 20);
		lq_hay = 1;
		break;
	}
	case 0xD2: {			/* el filtro de balizas: apagado */
		int k, z = 1;
		for (k = 0; k < n; k++)
			z &= d[k] == 0;
		if (n != 44 || !z)
			queja("BEACON_FILTER no es el de apagarlo (44 octetos a cero)", n);
		bf_vista = 1;
		break;
	}
	case 0xA9:			/* MAC_PM_POWER_TABLE: CAM */
		if (n != 40 || le32(d) != 0 || le16(d + 4) != 0 || !le16(d + 6))
			queja("MAC_PM_POWER_TABLE mal (largo, MAC, ahorro o keep alive)", n);
		pm_vista = 1;
		break;
	case 0x77: vio_power++; break;
	case 0xC8:
		vio_mcc++;
		if (!fw_lar())
			queja("MCC_UPDATE a un firmware sin LAR (no conoce la orden: en la tarjeta de verdad, un fallo del firmware)", 0);
		if (le16(d) != 0x5A5A || d[2] != 0x10)
			queja("MCC_UPDATE mal", le32(d));
		pon32(r, 0); r[4] = 'S'; r[5] = 'E';
		pon32(r + 12, 51);
		for (i = 0; i < 51; i++)
			pon32(r + 16 + 4 * i, i < 13 ? 0x109 : (i == 13 ? 0 : 0x101));
		rn = 16 + 4 * 51;
		break;
	case 0x51: {
		const o8 *pr = d + 0x4DC + 16;
		vio_scan++;
		if (!vio_mcc && fw_lar())
			queja("escanear sin MCC_UPDATE (LAR)", 0);
		if (le16(d + 0x0A) != ((fw_ant_rx() << 1) | (fw_ant_rx() << 4) | (fw_ant_rx() << 7) | 1))
			queja("el escaneo con otras antenas de recibir que las del firmware", le16(d + 0x0A));
		if (n != 0x6EC || d[4] == 0 || d[4] > 40 || memcmp(pr + 10, MAC, 6) || pr[0] != 0x40 || le32(d + 0x0C) != 0x81
		    || d[0x28] != 1)
			queja("la orden de escaneo no es como debe", n);
		escaneo_canales = d[4];
		pon32(r, 0);
		encola(id, grupo, seq, r, 4);
		if (con_ap) {
			/* el firmware salta por los canales de la orden y manda la
			 * plantilla: contesta quien esté (el punto de acceso de mentira
			 * y sus vecinas) */
			int k;
			for (k = 0; k < d[4]; k++) {
				canal_esc = le16(d + 0x2FC + 12 * k + 4);
				ap_sim->canal(canal_esc);
				ap_sim->enviar(pr, le16(d + 0x4DC + 2) + le16(d + 0x4DC + 6), 2);
				ap_sim->sondear();
			}
			canal_esc = 0;
			ap_sim->canal(phy_canal);
			{
				o8 f[12] = { 0, 1, 1, 0 };
				encola(0x6D, 0, 0x8000, f, 12);
			}
			return;
		}
		baliza(1, "Vecinos", 0, 70, 0);
		baliza(6, "HispaPrueba", 1, 47, 0);
		baliza(11, "", 1, 80, 1);
		{
			o8 f[12] = { 0, 1, 1, 0 };
			encola(0x6D, 0, 0x8000, f, 12);
		}
		return;
	}
	default:
		queja("una orden que el modelo no sabe", (grupo << 8) | id);
	}
	encola(id, grupo, seq, r, rn);
}

static void cola0(int hasta)
{
	o8 *ring = virt(csr[0x19D0 / 4] << 8, 256 * 128);
	while (tx_r0 != hasta) {
		o8 *t = ring + 128 * tx_r0, c[8192];
		int nt = t[3] & 31, k, tot = 0;
		for (k = 0; k < nt; k++) {
			d32 a = le32(t + 4 + 6 * k);
			int l = le16(t + 8 + 6 * k) >> 4;
			if (tot + l > (int)sizeof c) { queja("orden demasiado grande", tot + l); break; }
			memcpy(c + tot, virt(a, l), l);
			tot += l;
		}
		if (le16(c + 2) != tx_r0)
			queja("la secuencia de la orden no es su índice", le16(c + 2));
		orden(c, tot);
		tx_r0 = (tx_r0 + 1) & 0xFF;
	}
}

/* (etapa 2) lo que el punto de acceso de mentira manda: lo oye la tarjeta si
 * está en ese canal (el del PHY, o el que barre) y es para ella (o para
 * todos), y lo entrega como hace el firmware: REPLY_RX_PHY y REPLY_RX_MPDU */
static void aire(const o8 *t, int n, int senal, int canal)
{
	static o8 m[2600];
	o8 phy[0x44];
	int ch = canal_esc ? canal_esc : phy_canal;

	if (!con_ap || !rx_listo || canal != ch || n < 24 || n > 2400)
		return;
	if (!(t[4] & 1) && memcmp(t + 4, MAC, 6))
		return;			/* para otro */
	if (t[0] == 0x80 && mac_asoc && !(mac_filtro & 0x40) && memcmp(t + 16, mac_bssid, 6))
		return;			/* balizas de otros, asociados: sin MAC_FILTER_IN_BEACON, no */
	memset(phy, 0, sizeof phy);
	pon16(phy + 0x14, 1);
	pon16(phy + 0x16, canal);
	phy[0x1C] = -senal;
	phy[0x1D] = -senal + 6;
	encola(0xC0, 0, 0x8000, phy, sizeof phy);
	pon16(m, n);
	pon16(m + 2, 0);
	memcpy(m + 4, t, n);
	pon32(m + 4 + n, 3);		/* CRC_OK | OVERRUN_OK; sin descifrar (no tiene claves) */
	encola(0xC1, 0, 0x8000, m, 4 + n + 4);
}

/* (etapa 2) la cola 5: TX_CMD como en pcie/tx.c (iwl_trans_pcie_tx): el
 * primer TB de 20, el segundo con el resto de la orden y la cabecera 802.11
 * hasta múltiplo de 4, el tercero el cuerpo; la tabla del planificador al
 * día. La trama va al punto de acceso de mentira y se contesta (TX_RSP v3) */
static void cola5(int hasta)
{
	static o8 c[3000], f[2600];
	o8 *ring = virt(csr[(0x19D0 + 4 * 5) / 4] << 8, 256 * 128);

	while (tx_r5 != hasta) {
		o8 *t = ring + 128 * tx_r5, *tc, *h, rsp[44];
		int nt = t[3] & 31, k, tot = 0, l[3] = { 0, 0, 0 }, cab, l1, tb1, cuerpo, datos;
		d32 fl, a0 = le32(t + 4), bcb;
		if (nt < 2 || nt > 3) {
			queja("un TFD de la cola 5 sin 2 o 3 TB", nt);
			nt = nt < 2 ? 2 : 3;
		}
		for (k = 0; k < nt; k++) {
			d32 a = le32(t + 4 + 6 * k);
			l[k] = le16(t + 8 + 6 * k) >> 4;
			if (tot + l[k] > (int)sizeof c) { queja("trama demasiado grande", tot + l[k]); break; }
			memcpy(c + tot, virt(a, l[k]), l[k]);
			tot += l[k];
		}
		tx_n++;
		tc = c + 4;
		h = c + 4 + 0x38;
		fl = le32(tc + 4);
		if (l[0] != 20 || c[0] != 0x1C || c[1] != 0 || le16(c + 2) != ((5 << 8) | tx_r5))
			queja("TX_CMD: el primer TB no es de 20 o la cabecera corta no es (1C, 0, cola 5 e índice)", le16(c + 2));
		cab = 24 + ((h[1] & 3) == 3 ? 6 : 0) + ((h[0] & 0x8C) == 0x88 ? 2 : 0);
		l1 = 4 + 0x38 + cab - 20;
		tb1 = (l1 + 3) & ~3;
		cuerpo = nt == 3 ? l[2] : 0;
		datos = (h[0] & 0x0C) == 0x08;
		if (l[1] != tb1 || !!(fl & 0x00100000) != (tb1 != l1))
			queja("TX_CMD: el segundo TB no acaba en múltiplo de 4 tras la cabecera, o MH_PAD no lo dice", l[1]);
		if (le16(tc) != cab + cuerpo || tc[0x10] != 0 || tc[0x11] != 0 || le32(tc + 0x2C) != a0 + 12 || tc[0x33] != (datos ? 0 : 8))
			queja("TX_CMD: largo, estación 0, sin cifrar en la tarjeta, dram_lsb_ptr al «scratch» o el TID", le16(tc));
		if (!(fl & 0x2000) || (!(h[4] & 1) && !(fl & 8)))
			queja("TX_CMD sin SEQ_CTL o sin pedir el acuse", fl);
		if (fl & 0x10) {
			tx_sta_rate++;
			if (!lq_hay || !datos)
				queja("TX_CMD con la velocidad del LQ sin LQ, o en la gestión", fl);
		} else if (!tasa_vale(le32(tc + 0x0C)))
			queja("TX_CMD con una velocidad que no vale", le32(tc + 0x0C));
		bcb = *prph_ref(0x02C08) << 10;
		if (le16(virt(bcb + 640 * 5 + 2 * tx_r5, 2)) != ((cab + cuerpo + 8) | (0 << 12)) ||
		    (tx_r5 < 64 && le16(virt(bcb + 640 * 5 + 2 * (256 + tx_r5), 2)) != ((cab + cuerpo + 8) | (0 << 12))))
			queja("la tabla de octetos del planificador de la cola 5 no está al día", tx_r5);
		if (!q5_activa || !(sta0_colas & 0x20) || !sta0_hay)
			queja("una trama por la cola 5 sin la cola o la estación", tx_r5);
		if (h[0] == 0xB0) {
			tx_auth++;
			if (!te_corre && !quota_bien)
				queja("la autenticación sin TIME_EVENT (ni cuota): el firmware no estaría en el canal", 0);
		}
		if (h[0] == 0x00)
			tx_asoc++;
		if (datos) {
			tx_datos++;
			if (h[1] & 0x40)
				tx_cifradas++;
		}
		/* el firmware numera (SEQ_CTL) y la manda */
		memcpy(f, h, cab);
		memcpy(f + cab, c + 20 + tb1, cuerpo);
		pon16(f + 22, (p16)(seq_fw++ << 4));
		if (con_ap)
			ap_sim->enviar(f, cab + cuerpo, 0);
		memset(rsp, 0, sizeof rsp);
		rsp[0] = 1;			/* frame_count */
		pon32(rsp + 4, fl & 0x10 ? lq0 : le32(tc + 0x0C));
		rsp[33] = tc[0x33];
		pon16(rsp + 34, le16(h));
		pon16(rsp + 36, 1);		/* TX_STATUS_SUCCESS */
		pon16(rsp + 38, le16(f + 22));
		pon32(rsp + 40, (tx_r5 + 1) & 0xFF);
		encola(0x1C, 0, (5 << 8) | tx_r5, rsp, 44);
		tx_r5 = (tx_r5 + 1) & 0xFF;
	}
}

static int en_imagen(const struct iwl_imagen *im)
{
	int i;
	for (i = 0; i < im->n; i++) {
		const struct iwl_sec *s = &im->sec[i];
		d32 b;
		if (s->destino == IWL_SEP_CPU1_CPU2 || s->destino == IWL_SEP_PAGINACION)
			break;
		b = s->destino >= 0x800000 ? s->destino - 0x800000 + 0x60000 : s->destino;
		if (b + s->tam > 0x80000 || memcmp(sram + b, s->datos, s->tam))
			return 0;
	}
	return 1;
}

static void arranca_cpu(void)
{
	o8 a[0x44];
	if (en_imagen(&fw_esperado->img[IWL_IMG_RT]) && cargado_bytes == iwl_fw_octetos(&fw_esperado->img[IWL_IMG_RT]))
		imagen_viva = 0;
	else if (en_imagen(&fw_esperado->img[IWL_IMG_INIT]) && cargado_bytes == iwl_fw_octetos(&fw_esperado->img[IWL_IMG_INIT]))
		imagen_viva = 1;
	else {
		queja("el firmware no está entero en la SRAM", cargado_bytes);
		return;
	}
	/* (la 7260 y la 3160) lo suyo, antes de soltar la CPU y tras cada
	 * reinicio; las demás, sin ello */
	if (!!(*prph_ref(0x04068) & 8) != V->osc || !!(csr[0x004 / 4] & 0x80000000) != V->osc) {
		osc_mal++;
		queja(V->osc ? "la 7260/3160 sin OSC_CLK forzado o sin el bit 31 de CSR_INT_COALESCING" :
		      "OSC_CLK o el bit 31 de CSR_INT_COALESCING en una tarjeta que no los lleva", csr[0x004 / 4]);
	}
	if (cuantos_alive == 1 && xtal_hechas != V->xtal) {
		xtal_mal++;
		queja(V->xtal ? "la 7260, parada entre INIT y RT sin dejar su cristal de bajo consumo (los 12 pasos, en orden)" :
		      "el cristal de bajo consumo en una tarjeta que no es la 7260", xtal_paso);
	}
	cuantos_alive++;
	memset(a, 0, sizeof a);
	pon16(a, 0xCAFE);
	pon32(a + 4, fw_esperado->ver);
	pon32(a + 0x28, 0x00800000);
	*prph_ref(0x02C00) = 0x00800000;
	encola(0x01, 0, 0x8000, a, sizeof a);
	int_pend |= 1;
}

static d32 p_lee(d32 r)
{
	entrega();
	switch (r) {
	case 0x008: return int_pend;
	case 0x028: return V->hw_rev;		/* 218h la 7265D (paso 2); 144h la 7260; 164h la 3160; 184h la 7265 */
	case 0x450:
		if (!acceso())
			nic_access_falta++;
		return *prph_ref(prph_dir);
	case 0x1EB0: return 0x00FF0000;
	case 0x1C44: return 0x01000000;
	}
	if (r < 0x2000)
		return csr[r / 4];
	return 0;
}

static void p_pon(d32 r, d32 v)
{
	switch (r) {
	case 0x000:
		if (v & 0x40000000)
			xtal(8);			/* el modo persistente */
		csr[0] = v;
		break;
	case 0x0EC: {			/* los registros compartidos: 2 leer, 3 escribir */
		d32 reg = v & 0xFFFF, que = (v >> 28) & 3;
		if (reg >= 0x200 || (que != 2 && que != 3)) {
			queja("un registro compartido que no es, o ni leer ni escribir", v);
			return;
		}
		if (que == 2) {
			csr[0x0F4 / 4] = shr[reg / 4];
			return;
		}
		shr[reg / 4] = csr[0x0F4 / 4];
		if (reg == 0x1C0)
			xtal(shr[reg / 4] & 0x80000000 ? 4 : 12);
		if (reg == 0x1DC && (shr[reg / 4] & 0x80000004) == 0x80000004)
			xtal(6);
		if (reg == 0x1C4 && !(shr[reg / 4] & 0x100))
			xtal(7);
		return;
	}
	case 0x214:
		if (v & 0x10)
			xtal(10);
		break;
	case 0x008: int_pend &= ~v; return;
	case 0x020:
		csr[0x20 / 4] = v | (v & 0x200 ? 0x100 : 0);
		if (v & 0x80) {			/* reinicio: todo de nuevo */
			imagen_viva = -1;
			rx_listo = 0;
			*prph_ref(0x04068) &= ~8u;	/* OSC_CLK y el modo de interrupción, como de fábrica */
			csr[0x004 / 4] &= ~0x80000000u;
			*prph_ref(0x03010) |= 0x200;	/* APMG_PCIDEV_STT: PERSIST_DIS */
			shr[0x1C4 / 4] |= 0x180;
			xtal(xtal_paso == 1 ? 2 : 5);	/* (los dos reinicios del cristal) */
		}
		if (v == 0)
			arranca_cpu();
		return;
	case 0x024:
		if (v & 0x400) {
			if (!V->xtal)
				queja("XTAL_ON en una tarjeta que no es la 7260", v);
			xtal(1);
		} else
			xtal(11);
		if (!(v & 4))
			xtal(9);
		csr[0x24 / 4] = (v & ~1u) | 0x08000000 | (v & 4 ? 1 : 0);
		return;
	case 0x444: prph_dir = v & 0xFFFFF; return;
	case 0x448: prph_dir = v & 0xFFFFF; return;
	case 0x44C:
		if (!acceso())
			nic_access_falta++;
		*prph_ref(prph_dir) = v;
		if (prph_dir == 0x03010 && !(v & 0x200))
			xtal(3);			/* la persistencia: PERSIST_DIS, fuera */
		if (prph_dir == 0x02C68)		/* SCD_QUEUE_RDPTR(0): la cola de órdenes, desde ahí */
			tx_r0 = v & 0xFF;
		return;
	case 0x410: mem_dir = v; return;
	case 0x418: mem_dir += 4; return;
	case 0x460: {
		int q = (v >> 8) & 31, i = v & 0xFF;
		if (q == 0 && (*prph_ref(0x02E54) & 1))	/* (solo con la cola activa: SCD_EN_CTRL) */
			cola0(i);
		if (q == 5) {
			if (q5_activa)
				cola5(i);
			else
				q5_ssn = i;	/* (la cola se pone: el SSN antes de SCD_QUEUE_CFG) */
		}
		return;
	}
	case 0x1BC8: {
		int w = v & 0xFF, k, j;
		if (w & 7) {
			wptr_mal++;
			queja("el puntero de recepción no es múltiplo de 8", w);
		}
		/* las ranuras que tiene la tarjeta no pueden compartir búfer */
		if (csr[0x1BC4 / 4] && rx_listo) {
			o8 *rbd = virt(csr[0x1BC4 / 4] << 8, 1024);
			for (k = hw_r; k != w; k = (k + 1) & 0xFF)
				for (j = (k + 1) & 0xFF; j != w; j = (j + 1) & 0xFF)
					if (le32(rbd + 4 * k) == le32(rbd + 4 * j)) {
						wptr_mal++;
						queja("dos ranuras de la tarjeta con el mismo búfer", (hw_r << 16) | (k << 8) | w);
						k = (w + 255) & 0xFF;
						break;
					}
		}
		csr[r / 4] = v;
		return;
	}
	case 0x1C00:
		csr[r / 4] = v;
		if (v & 0x80000000) {
			rx_listo = 1;
			hw_r = 0;
			pend_c = pend_f = 0;
		} else
			rx_listo = 0;
		return;
	case 0x1E20:			/* el canal de servicio */
		csr[r / 4] = v;
		if (v == 0x80100000) {
			d32 dst = csr[0x19C8 / 4], f = csr[0x1948 / 4], l = csr[0x194C / 4] & 0xFFFFF, b;
			if (!acceso())
				nic_access_falta++;
			if (l > 0x20000)
				queja("un trozo de más de 128 K", l);
			if (l > trozo_max)
				trozo_max = l;
			if (dst >= 0x40000 && dst <= 0x57FFF && !(*prph_ref(0x01FF8) & 1))
				queja("la zona extendida sin LMPM_CHICK", dst);
			b = dst >= 0x800000 ? dst - 0x800000 + 0x60000 : dst;
			if (b + l > 0x80000)
				queja("un trozo fuera de la SRAM", dst);
			else
				memcpy(sram + b, virt(f, l), l);
			cargado_bytes += l;
			int_pend |= 0x08000000;
		}
		return;
	case 0x1BC4:
		/* (el anillo nuevo: lo cargado antes ya no cuenta) */
		cargado_bytes = 0;
		break;
	}
	if (r < 0x2000)
		csr[r / 4] = v;
}

static void p_espera(d32 us) { reloj_us += us ? us : 1; }
static d32 p_ms(void) { reloj_us += 50; return reloj_us / 1000; }
static d32 p_pci(int r) { return r == 0 ? V->id : 0; }
static void p_pcip(int r, d32 v) { (void)r; (void)v; }
static const struct iwl_plat plat = { p_lee, p_pon, p_dma, p_espera, p_ms, p_pci, p_pcip };

/* ---------------------------------------------- un firmware de mentira */
static o8 fwm[400000];
static int fwn;
static void t32(d32 v) { pon32(fwm + fwn, v); fwn += 4; }
static void tlv(d32 t, const void *d, d32 l)
{
	t32(t); t32(l);
	memcpy(fwm + fwn, d, l);
	fwn += (l + 3) & ~3u;
}
static void seccion(d32 tipo, d32 dst, d32 tam, int semilla)
{
	static o8 b[150000];
	d32 i;
	pon32(b, dst);
	for (i = 0; i < tam; i++)
		b[4 + i] = (o8)(i * 7 + semilla + (i >> 8));
	tlv(tipo, b, tam + 4);
}
/* «ver» 29: como el iwlwifi-7265D-29 (LAR, MPLUT, la zona extendida); 17: como
 * el iwlwifi-7260-17 (sus capacidades y su API tal cual: DQA, sin LAR ni
 * MPLUT; dos secciones por imagen) */
static void hace_firmware(int ver)
{
	d32 v[3];
	fwn = 0;
	t32(0); t32(IWL_MAGIA);
	memset(fwm + fwn, 0, 64); strcpy((char *)fwm + fwn, "modelo de pruebas de Hispa"); fwn += 64;
	t32(ver); t32(1); t32(0); t32(0);
	seccion(IWL_TLV_SEC_RT, 0x800000, 0x9000, 1);	/* más que un trozo */
	seccion(IWL_TLV_SEC_RT, 0x000000, 0x12000, 2);
	if (ver >= 29)
		seccion(IWL_TLV_SEC_RT, 0x040000, 0x3000, 3);	/* la zona extendida */
	seccion(IWL_TLV_SEC_RT, IWL_SEP_CPU1_CPU2, 0, 0);
	seccion(IWL_TLV_SEC_INIT, 0x800000, 0x9000, 11);
	seccion(IWL_TLV_SEC_INIT, 0x000000, 0x10000, 12);
	if (ver >= 29)
		seccion(IWL_TLV_SEC_INIT, 0x040000, 0x2000, 13);
	seccion(IWL_TLV_SEC_INIT, IWL_SEP_CPU1_CPU2, 0, 0);
	v[0] = 0x00330018; tlv(IWL_TLV_PHY_SKU, v, 4);
	v[0] = 0; v[1] = 0x008C15FB; v[2] = ver >= 29 ? 0x9133 : 0x1133; tlv(IWL_TLV_DEF_CALIB, v, 12);
	v[0] = 1; v[1] = 0x008C15FB; v[2] = 0; tlv(IWL_TLV_DEF_CALIB, v, 12);
	v[0] = 1; tlv(IWL_TLV_NUM_OF_CPU, v, 4);
	v[0] = 0; v[1] = ver >= 29 ? 0x1D9BFFFB : 0x0D9AFCFB; tlv(IWL_TLV_API_CHANGES_SET, v, 8);
	v[0] = 0; v[1] = ver >= 29 ? 0x0305305A : 0x01051010; tlv(IWL_TLV_ENABLED_CAPABILITIES, v, 8);
	v[0] = 2; v[1] = ver >= 29 ? 0x00116ECA : 0; tlv(IWL_TLV_ENABLED_CAPABILITIES, v, 8);
}

/* ------------------------------------------- (etapa 2) conectarse */
extern int sim_renovar_grupo, sim_renovar_pares, sim_renov_ptk, sim_renov_gtk, sim_snonce_repetido;
extern long sim_chorro_sig, sim_chorro_fin;
static const o8 mac_ap[6] = { 0x02, 0x48, 0x53, 0xaa, 0x00, 0x01 };	/* la de sim.c */

static void corre(struct radio *r, int ms)
{
	while (ms > 0) {
		r->sondear();
		w80211_tic();
		ap_sim->sondear();
		reloj_us += 10000;
		ms -= 10;
	}
}

static int espera_estado(struct radio *r, int e, int ms)
{
	struct w_info i;
	while (ms > 0) {
		corre(r, 10);
		ms -= 10;
		w80211_estado(&i);
		if (i.estado == e)
			return 1;
	}
	return 0;
}

static int manda_arp(void)
{
	o8 t[60];
	memset(t, 0, sizeof(t));
	memset(t, 255, 6);
	memcpy(t + 6, radio->mac, 6);
	t[12] = 8; t[13] = 6;
	t[14] = 0; t[15] = 1; t[16] = 8; t[17] = 0; t[18] = 6; t[19] = 4; t[20] = 0; t[21] = 1;
	memcpy(t + 22, radio->mac, 6);
	t[28] = 192; t[29] = 168; t[30] = 77; t[31] = 10;
	t[38] = 192; t[39] = 168; t[40] = 77; t[41] = 1;
	return w80211_enviar_eth(t, 60);
}

static int manda_dhcp(void)
{
	static o8 t[342];
	memset(t, 0, sizeof(t));
	memset(t, 255, 6);
	memcpy(t + 6, radio->mac, 6);
	t[12] = 8; t[13] = 0;
	t[14] = 0x45; t[16] = 328 >> 8; t[17] = 328 & 255; t[22] = 64; t[23] = 17;
	memset(t + 30, 255, 4);
	t[34] = 0; t[35] = 68; t[36] = 0; t[37] = 67; t[38] = 308 >> 8; t[39] = 308 & 255;
	t[42] = 1; t[43] = 1; t[44] = 6; t[46] = 0x12; t[47] = 0x34;
	memcpy(t + 42 + 28, radio->mac, 6);
	t[42 + 236] = 99; t[42 + 237] = 130; t[42 + 238] = 83; t[42 + 239] = 99;
	t[42 + 240] = 53; t[42 + 241] = 1; t[42 + 242] = 1; t[42 + 243] = 255;
	return w80211_enviar_eth(t, 342);
}

/* con «HispaPrueba» / «clave de prueba» (WPA2) del punto de acceso de
 * mentira: buscar (el escaneo del firmware), autenticarse, asociarse, el
 * acuerdo de 4 pasos, ARP, DHCP (por la clave de grupo), las renovaciones
 * de las claves, una descarga con las claves renovándose y desconectar;
 * todo por TX_CMD y REPLY_RX_MPDU, con el modelo mirando cada orden */
static void conecta(struct radio *r)
{
	extern int sim_renovar_pares_cada, sim_renovar_grupo_cada;
	struct pbkdf2 p;
	struct w_info i;
	o8 pmk[32];
	int ok, tx0, renov_p, renov_g;
	long total = 6000;
	d32 t0;

	sim_configura("HispaPrueba", "clave de prueba", 6);
	ap_sim = sim_radio();
	sim_entrega = aire;
	con_ap = 1;
	ap_sim->canal(phy_canal);
	pbkdf2_empieza(&p, "clave de prueba", (const o8 *)"HispaPrueba", 11);
	while (!pbkdf2_sigue(&p, 4096, pmk))
		;
	w80211_inicia(r);
	w80211_conectar((const o8 *)"HispaPrueba", 11, pmk);
	ok = espera_estado(r, W_CONECTADO, 8000);
	w80211_estado(&i);
	mira(ok, "conecta con «HispaPrueba» (WPA2) por el firmware: escaneo, autenticación, asociación y el acuerdo de 4 pasos");
	mira(i.canal == 6 && memcmp(i.bssid, mac_ap, 6) == 0 && i.seguridad == W_SEG_WPA2 && phy_canal == 6,
	     "en el canal 6 (el PHY también), con el punto de acceso de mentira");
	mira(mac_hay && bind_hay && sta0_hay && q5_activa && te_n >= 1 && tx_auth >= 1 && tx_asoc >= 1,
	     "antes de autenticarse: el MAC, el binding, la estación 0 con la cola 5 y el TIME_EVENT (y la autenticación y la asociación por TX_CMD)");
	mira(mac_asoc && mac_aid == 1 && sta0_aid == 1 && quota_bien && lq_hay && bf_vista && pm_vista && !te_corre,
	     "asociado: el MAC con el AID 1 y su DTIM, la estación con su AID, toda la cuota, el LQ, sin filtro de balizas ni ahorro y fuera el TIME_EVENT");
	mira(r->clave == NULL && tx_cifradas == 0,
	     "el CCMP no es de la tarjeta (clave NULL): el acuerdo de 4 pasos va en claro, por la cola 5");
	tx0 = tx_n;
	entregadas = 0;
	mira(manda_arp() == 0, "un ARP, cifrado por wpa.c, a la cola 5");
	corre(r, 50);
	mira(entregadas == 1 && ultima_n == 42 && ultima[12] == 8 && ultima[13] == 6 && ultima[21] == 2 && memcmp(ultima + 22, mac_ap, 6) == 0,
	     "llega la respuesta del ARP (REPLY_RX_MPDU, descifrada por wpa.c)");
	mira(tx_cifradas >= 1 && tx_n > tx0, "lo mandado tras el acuerdo, cifrado (y por la tabla del LQ)");
	entregadas = 0;
	manda_dhcp();
	corre(r, 50);
	mira(entregadas == 1 && ultima[0] == 255 && ultima[23] == 17 && ultima[42] == 2 && ultima[42 + 242] == 2,
	     "DHCP: el OFFER llega a todos, con la clave de grupo");
	sim_renovar_grupo = 1;
	corre(r, 100);
	entregadas = 0;
	manda_dhcp();
	corre(r, 50);
	w80211_estado(&i);
	mira(entregadas == 1 && i.renov_gtk == 1 && i.estado == W_CONECTADO, "renovada la clave de grupo: lo de todos sigue llegando");
	sim_renovar_pares = 1;
	corre(r, 200);
	entregadas = 0;
	manda_arp();
	corre(r, 50);
	w80211_estado(&i);
	mira(sim_renov_ptk == 1 && i.renov_ptk == 1 && i.estado == W_CONECTADO && entregadas == 1 && i.reconexiones == 0,
	     "renovada la clave por pares (un acuerdo de 4 pasos nuevo, cifrado): sin desconectar, y lo dirigido sigue");
	/* muchas tramas seguidas: 600 ARP, de 8 en 8 (la cola 5 da la vuelta a
	 * sus 256 TFD y a sus 32 búferes) */
	{
		int k, j, bien_ = 0;
		tx0 = tx_n;
		entregadas = 0;
		for (k = 0; k < 75; k++) {
			for (j = 0; j < 8; j++)
				bien_ += manda_arp() == 0;
			corre(r, 10);
		}
		corre(r, 50);
		mira(bien_ == 600 && tx_n - tx0 == 600 && entregadas == 600,
		     "600 ARP seguidos por la cola 5 (da la vuelta al anillo): mandados y contestados todos");
	}
	/* una descarga (8 MB) con las claves renovándose */
	renov_p = sim_renov_ptk;
	renov_g = sim_renov_gtk;
	sim_renovar_pares_cada = 1500;
	sim_renovar_grupo_cada = 2500;
	esperado = saltos = repes = rotos = 0;
	sim_chorro_sig = 0;
	sim_chorro_fin = total;
	t0 = reloj_us;
	while (esperado < total && reloj_us - t0 < 60000000) {
		corre(r, 10);
		w80211_estado(&i);
		if (i.estado != W_CONECTADO)
			break;
	}
	w80211_estado(&i);
	printf("     descarga: %ld de %ld trozos en %u ms; renovaciones %d y %d; saltos %ld, repetidos %ld, rotos %ld; %d tramas por la cola 5\n",
	       esperado, total, (reloj_us - t0) / 1000, sim_renov_ptk - renov_p, sim_renov_gtk - renov_g, saltos, repes, rotos, tx_n);
	mira(esperado == total && saltos == 0 && repes == 0 && rotos == 0 && i.estado == W_CONECTADO && i.reconexiones == 0,
	     "una descarga de 8 MB llega entera, en orden y sin repetidos");
	mira(sim_renov_ptk - renov_p >= 3 && sim_renov_gtk - renov_g >= 2 && i.renov_ptk == (d32)sim_renov_ptk,
	     "con la clave por pares (3 o más veces) y la de grupo (2 o más) renovándose a la vez");
	sim_renovar_pares_cada = sim_renovar_grupo_cada = 0;
	sim_chorro_sig = sim_chorro_fin = 0;
	corre(r, 200);
	w80211_desconectar();
	corre(r, 50);
	mira(!sta0_hay && !q5_activa && !bind_hay && !mac_asoc && !quota_bien && !te_corre && vio_rmsta == 1 && vio_q5_fuera == 1 &&
	     vio_bind_fuera == 1 && mac_hay && mac_bssid[0] == 0xFF,
	     "al desconectar: la cola 5, la estación, la cuota y el binding, fuera; el MAC sin BSSID");
	con_ap = 0;
	sim_entrega = w80211_rx;
}

static int una_vez(const struct iwl_fw *fw, const char *que, const struct variante *var)
{
	struct radio *r;
	struct w_red *l;
	int n, i, vista_v = 0, vista_h = 0, vista_o = 0, e;
	d32 t0;

	V = var;
	printf("-- %s (el modelo: una %s, %04X:%04X, CSR_HW_REV %03Xh)\n", que, V->nombre, V->id & 0xFFFF, V->id >> 16, V->hw_rev);
	memset(csr, 0, sizeof csr);
	memset(shr, 0, sizeof shr);
	xtal_paso = xtal_hechas = xtal_mal = osc_mal = vio_tx_ant_mal = vio_bt_mal = 0;
	hw_r = rx_listo = 0; pend_c = pend_f = 0; cargado_bytes = 0;
	int_pend = 0; nprph = 0; imagen_viva = -1; cuantos_alive = 0; nic_access_falta = 0;
	vio_bt = vio_nvm = vio_dqa = vio_aux = vio_mcc = vio_scan = vio_phydb = vio_phydb_mal = vio_phycfg_rt = vio_power = 0;
	orden_mal = cabecera_mal = wptr_mal = 0; fallos_modelo = 0; trozo_max = 0; tx_r0 = 0;
	con_ap = canal_esc = 0; phy_canal = 1;
	mac_hay = mac_asoc = mac_aid = mac_dtim = 0; mac_filtro = 0;
	bind_hay = sta0_hay = sta0_aid = q5_activa = q5_ssn = te_corre = te_n = quota_bien = lq_hay = bf_vista = pm_vista = 0;
	sta0_colas = lq0 = 0;
	vio_mac = vio_q5_fuera = vio_bind_fuera = vio_rmsta = 0;
	tx_r5 = tx_n = tx_auth = tx_asoc = tx_datos = tx_cifradas = tx_sta_rate = 0;
	sim_renov_ptk = sim_renov_gtk = 0;
	fw_esperado = fw;
	e = iwl_arranca(&plat, V->id, fw, &r);
	mira(e == 0, "el controlador arranca la tarjeta (INIT, la calibración y la RT)");
	if (e)
		return -1;
	mira(cuantos_alive == 2 && imagen_viva == 0, "dos ALIVE (INIT y RT) y queda viva la RT, cargada entera y a su sitio");
	mira(trozo_max <= 0x20000 && trozo_max > 0, "el firmware, en trozos de 128 K como mucho");
	mira(nic_access_falta == 0, "la periferia y el FH, siempre con el «NIC access» pedido");
	mira(memcmp(r->mac, MAC, 6) == 0, "la MAC, la del NVM (con sus octetos cambiados de dos en dos)");
	mira(vio_nvm >= 2 && vio_bt == 2 && vio_bt_mal == 0 && vio_tx_ant_mal == 0,
	     "el NVM leído (secciones 0 y 1), BT_CONFIG en las dos imágenes (con MPLUT solo si el firmware lo tiene) y TX_ANT con las antenas del firmware");
	mira(osc_mal == 0 && xtal_mal == 0 && xtal_hechas == V->xtal,
	     V->xtal ? "la 7260: OSC_CLK forzado y el bit 31 de CSR_INT_COALESCING antes de cada ALIVE, y el cristal de bajo consumo al pararla entre INIT y RT" :
	     V->osc ? "la 3160: OSC_CLK forzado y el bit 31 de CSR_INT_COALESCING antes de cada ALIVE; sin el cristal de la 7260" :
	     "ni OSC_CLK, ni el bit 31 de CSR_INT_COALESCING, ni el cristal de bajo consumo: son de la 7260 y la 3160");
	mira(vio_phydb == 5 && vio_phydb_mal == 0 && vio_phycfg_rt == 1, "el PHY DB devuelto entero a la RT (5 trozos, iguales) antes de PHY_CFG");
	if (fw_lar())
		mira(vio_dqa == 1 && vio_aux == 1 && vio_mcc == 1 && vio_power == 1, "DQA, la estación auxiliar, POWER_TABLE y el país (MCC_UPDATE)");
	else
		mira(vio_dqa == 1 && vio_aux == 1 && vio_mcc == 0 && vio_power == 1,
		     "DQA, la estación auxiliar y POWER_TABLE; sin MCC_UPDATE (este firmware no tiene LAR)");
	w80211_inicia(r);
	w80211_barrer();
	t0 = reloj_us;
	while (w80211_barriendo() && reloj_us - t0 < 5000000) {
		r->sondear();
		w80211_tic();
		reloj_us += 10000;
	}
	if (fw_lar())
		mira(vio_scan == 1 && escaneo_canales == 13, "un escaneo LMAC de los 13 canales que dice el país");
	else
		mira(vio_scan == 1 && escaneo_canales == 11, "un escaneo LMAC de los 11 canales que valen en el NVM (sin LAR)");
	n = w80211_redes(&l);
	for (i = 0; i < n; i++) {
		printf("     red: canal %2d, %4d dBm, «%s», seguridad %d\n", l[i].canal, l[i].senal, l[i].ssid, l[i].seguridad);
		if (l[i].canal == 1 && !strcmp((char *)l[i].ssid, "Vecinos") && l[i].senal == -70 && l[i].seguridad == W_SEG_ABIERTA)
			vista_v = 1;
		if (l[i].canal == 6 && !strcmp((char *)l[i].ssid, "HispaPrueba") && l[i].senal == -47 && l[i].seguridad == W_SEG_WPA2)
			vista_h = 1;
		if (l[i].canal == 11 && l[i].ssid_n == 0)
			vista_o = 1;
	}
	mira(vista_v && vista_h, "las redes en la lista, cada una en su canal, con su señal (la mejor antena) y su seguridad");
	mira(vista_o || n == 2, "la oculta: en la lista sin nombre, o fuera");
	mira(cabecera_mal == 0 && wptr_mal == 0, "cabeceras anchas bien y el puntero de recepción de 8 en 8, sin ranuras con el mismo búfer");
	/* (etapa 2, WPA2) las claves a la tarjeta, como las pide w80211 al
	 * conectar y al renovar: la de pares en la posición 0/1 alternando, la
	 * de grupo en la 2 + KeyID, y quitar la vieja */
	{
		o8 tk[16], rsc[6] = { 0 };
		int k;
		for (k = 0; k < 16; k++)
			tk[k] = 0xA0 + k;
		/* (no se usa: el CCMP lo hace wpa.c; queda iwl_pon_clave para cuando
		 * se quiera en la tarjeta) */
		mira(iwl_pon_clave(1, 0, 1, tk, NULL) == 0 && (clave_n == 64 || clave_n == 76) && clave_sta == 0 &&
		     clave_pos == 1 && clave_fl == 0x0002 && memcmp(clave_k, tk, 16) == 0,
		     "ADD_STA_KEY: la clave por pares (CCM, KeyID 0) en la posición 1, del punto de acceso");
		mira(iwl_pon_clave(0, 2, 0, tk, rsc) == 0 && clave_pos == 4 && clave_fl == (0x4000 | 0x0200 | 0x0002),
		     "ADD_STA_KEY: la de grupo con el KeyID 2, de multidifusión, en la posición 4");
		mira(iwl_pon_clave(1, 0, 0, NULL, NULL) == 0 && clave_pos == 0 && clave_fl == (0x0800 | 0x0008),
		     "ADD_STA_KEY: quitar la de pares vieja (posición 0, NOT_VALID)");
	}
	conecta(r);
	mira(cabecera_mal == 0 && wptr_mal == 0, "conectados: las cabeceras anchas y el puntero de recepción, igual de bien");
	mira(fallos_modelo == 0, "nada raro para el modelo");
	iwl_resumen();
	r->parar();
	mira(xtal_hechas == 2 * V->xtal && fallos_modelo == 0,
	     V->xtal ? "al parar la 7260, otra vez su cristal de bajo consumo (los 12 pasos)" : "y se para como siempre (sin el cristal de la 7260)");
	return 0;
}

int main(int argc, char **argv)
{
	static struct iwl_fw fw;
	char e[120];
	int i;

	dma_mem = calloc(1, DMA_TAM);
	sram = calloc(1, 0x80000);
	for (i = 0; i < 5; i++)
		for (int k = 0; k < 40; k++)
			phydb_ej[i][k] = (o8)(i * 31 + k);
	phydb_ej[2][0] = 1; phydb_ej[2][1] = 0;		/* PAPD: el grupo 1 y el 0 */
	phydb_ej[3][0] = 0; phydb_ej[3][1] = 0;
	phydb_ej[4][0] = 0; phydb_ej[4][1] = 0;
	if (getenv("IWL_DETALLE"))
		detalle = 1;
	mira(iwl_nombres_para(0x095A8086, 0x218)[0] && !strcmp(iwl_nombres_para(0x095A8086, 0x218)[0], "iwlwifi-7265D-29.ucode"),
	     "la 7265D (CSR_HW_REV 210h) pide el 7265D-29");
	mira(!strcmp(iwl_nombres_para(0x095A8086, 0x184)[0], "iwlwifi-7265-17.ucode"), "la 7265 sin «D» pide el 7265-17");
	mira(iwl_reconoce(0x095A8086, NULL) == 0 && iwl_reconoce(0xA0F08086, NULL) == 1 && iwl_reconoce(0x816810EC, NULL) < 0,
	     "la 7265 se lleva; la CNVi de Tiger Lake se reconoce pero aún no; una Realtek no es de Intel");
	{
		const char *m = NULL;
		mira(iwl_reconoce(0x08B18086, &m) == 0 && m && !strcmp(m, "Intel Wireless-AC 7260") && iwl_reconoce(0x08B28086, NULL) == 0 &&
		     iwl_reconoce(0x08B38086, NULL) == 0 && iwl_reconoce(0x08B48086, NULL) == 0,
		     "la 7260 (08B1 y 08B2, la del Dell Chromebook 11 3120) y la 3160 (08B3 y 08B4) se llevan");
		mira(!strcmp(iwl_nombres_para(0x08B18086, 0x144)[0], "iwlwifi-7260-17.ucode") && !iwl_nombres_para(0x08B18086, 0x144)[1] &&
		     !strcmp(iwl_nombres_para(0x08B28086, 0x144)[0], "iwlwifi-7260-17.ucode") &&
		     !strcmp(iwl_nombres_para(0x08B38086, 0x164)[0], "iwlwifi-3160-17.ucode") &&
		     !strcmp(iwl_nombres_para(0x08B48086, 0x164)[0], "iwlwifi-3160-17.ucode"),
		     "la 7260 pide el 7260-17 y la 3160 el 3160-17 (y ningún otro)");
	}
	hace_firmware(29);
	mira(iwl_fw_lee(fwm, fwn, &fw, e, sizeof e) == 0, "el firmware de mentira (29) se lee");
	una_vez(&fw, "con el firmware de mentira (29, con LAR)", &V7265D);
	hace_firmware(17);
	mira(iwl_fw_lee(fwm, fwn, &fw, e, sizeof e) == 0 && iwl_fw_capa(&fw, IWL_CAPA_DQA) && !iwl_fw_capa(&fw, IWL_CAPA_LAR),
	     "el firmware de mentira (17) se lee: con DQA y sin LAR, como el iwlwifi-7260-17");
	memset(sram, 0, 0x80000);
	una_vez(&fw, "con el firmware de mentira (17, sin LAR)", &V7260);
	{
		/* los de verdad: los argumentos, o IWL_FW (uno o varios, con espacios) */
		static char lista[2048];
		char *rutas[16], *q;
		int nr = 0, k;

		for (k = 1; k < argc && nr < 16; k++)
			rutas[nr++] = argv[k];
		if (!nr && getenv("IWL_FW")) {
			snprintf(lista, sizeof lista, "%s", getenv("IWL_FW"));
			for (q = strtok(lista, " "); q && nr < 16; q = strtok(NULL, " "))
				rutas[nr++] = q;
		}
		for (k = 0; k < nr; k++) {
			const char *ruta = rutas[k], *base = strrchr(ruta, '/');
			const struct variante *var;
			FILE *f = fopen(ruta, "rb");
			static o8 real[4 << 20];
			long n;
			if (!f) { printf("no se puede abrir %s\n", ruta); return 1; }
			n = fread(real, 1, sizeof real, f);
			fclose(f);
			mira(iwl_fw_lee(real, n, &fw, e, sizeof e) == 0, "el firmware de verdad se lee");
			/* la tarjeta del modelo, la del firmware: por su nombre; y si no
			 * lo dice, por lo que tiene (LAR: la 7265D; una antena: la 3160) */
			base = base ? base + 1 : ruta;
			var = strstr(base, "7260") ? &V7260 : strstr(base, "3160") ? &V3160 : strstr(base, "7265-") ? &V7265 :
			      strstr(base, "7265D") || strstr(base, "3168") || iwl_fw_capa(&fw, IWL_CAPA_LAR) ? &V7265D :
			      ((fw.phy_sku >> 16) & 0xF) == 1 ? &V3160 : &V7260;
			memset(sram, 0, 0x80000);
			una_vez(&fw, ruta, var);
		}
	}
	printf("iwl_modelo: el controlador de las Intel 7265 y 7260 contra el modelo: %d bien, %d fallos\n", bien, mal);
	return mal != 0;
}
