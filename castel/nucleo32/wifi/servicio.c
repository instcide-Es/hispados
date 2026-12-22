/* =============================================================================
 *  servicio.c - WIFI.BIN, el servicio Wi-Fi de Hispa-Pentium (docs/PENTIUM.md,
 *  «El Wi-Fi»): la tarjeta Wi-Fi, la gestión 802.11 y WPA2, para RED.BIN.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 *  Es el núcleo Wi-Fi de Hispa-486 (wifi/: w80211.c, wpa.c, la radio de las
 *  Broadcom con brcmsmac y bcma de Linux, la de las Atheros con ath9k de
 *  Linux, y la radio de mentira de las pruebas), los mismos fuentes, como un
 *  programa del anillo 3. Lo de aquí hace lo que en Hispa-486 hacían el
 *  residente (drivers/hspwifi.asm) y wifi/nucleo/nucleo.c:
 *   - se apunta como servicio Wi-Fi (llamada 91: el núcleo le da los puertos,
 *     IOPL 3), pide 2 MB de memoria física seguida para el montón del
 *     controlador (94: los anillos de DMA y los paquetes salen de ahí, y así
 *     la dirección física de cualquier cosa del montón es una suma) y pone los
 *     registros de la tarjeta a su vista (95);
 *   - busca la tarjeta, la monta y enciende la radio, en tres pasos que se
 *     apuntan en WIFI.LOG (cerrado tras cada línea mientras arranca: si algo
 *     se cuelga, lo último del archivo es lo último que se hizo);
 *   - es «una tarjeta más» de RED.BIN: le pasa las tramas Ethernet que llegan
 *     y recoge las que hay que enviar (la orden O_WIFI_CAMBIO por la llamada
 *     90, en cada vuelta), con el enlace («asociada y con las claves
 *     puestas»); la IP la pide RED.BIN (DHCP), como con el cable;
 *   - atiende a la ventana del Wi-Fi (REDWIFI.BIN) por la llamada 100:
 *     buscar, la lista, conectar (la contraseña se convierte en la clave de
 *     WPA2 a trozos, sin parar el servicio), desconectar, olvidar;
 *   - recuerda las redes en WIFI.INI: el nombre y la clave ya preparada (la
 *     PMK, nunca la contraseña), cifrada con AES con una llave del equipo
 *     (WIFI.LLV, hecha al azar la primera vez), y si se conecta sola;
 *   - y se conecta sola a la mejor red recordada que se vea; si se pierde,
 *     w80211.c vuelve a buscarla cada 5 segundos.
 *  Lo dice al núcleo (llamada 96) para el icono de la bandeja: el estado, las
 *  barras de la señal y la tarjeta (para pararle el DMA si el servicio se
 *  acaba, y para el Administrador de dispositivos).
 *  Con «/SIMULA» (o «WifiSimulada=SI» en RED.INI, que lo pasa RED.BIN), la
 *  radio de mentira de wifi/nucleo/sim.c: una red «HispaPrueba» (WPA2, clave
 *  «clave de prueba») con DHCP, ARP y eco en 192.168.77.1: las pruebas.
 * ============================================================================= */
#include "hispa_linux.h"
#include "base.h"
#include "nucleo.h"
#include "wifi.h"

#define VERSION "0.1"

int brcm_busca(void);
int brcm_monta(struct radio **r);
int brcm_enciende(void);
void brcm_cuentas(d32 *bien, d32 *mal, int *vel);
int brcm_radio_apagada(void);			/* (HPRADIO) */
void brcm_mira_patilla(const char *cuando);	/* (HPRADIO) */
int ath_busca(void);
int ath_monta(struct radio **r);
int ath_enciende(void);
void ath_cuentas(d32 *bien, d32 *mal, int *vel);
void ath_resumen(void);
#include "../hispac/letra_sistema.h"	/* (0.8.29) hl_letra_sistema: la unidad del sistema (la 43) */
#include "iwl.h"			/* (INTEL) wifi/nucleo/radio_iwl.c */
#include "rtl.h"			/* (RTL8723BS) wifi/nucleo/radio_rtl.c, por SDIO */
int vsnprintf(char *buf, size_t tam, const char *f, va_list ap);
int snprintf(char *b, size_t n, const char *f, ...);

/* (BT-UART) la RTL8723BS lleva también el Bluetooth (por la UART, BT.BIN):
 * cada segundo, cómo está (la DATO_BT del núcleo), para repartir la antena
 * (radio_rtl.c, rtl_coex) */
#define DATO_BT 18
static void mira_coex(void);
u32 hl_pentium_tics(void);

/* las tarjetas que se saben llevar (las de nucleo.c de Hispa-486) */
struct conductor {
	const char *familia;
	int (*busca)(void);
	int (*monta)(struct radio **r);
	int (*enciende)(void);
	void (*cuentas)(d32 *bien, d32 *mal, int *vel);
	void (*resumen)(void);
	int (*apagada)(void);	/* (HPRADIO) 1: la radio, apagada por la patilla W_DISABLE# (la tecla del Wi-Fi) */
	void (*patilla)(const char *cuando);	/* (HPRADIO) lo que dicen la patilla y las GPIO, a WIFI.LOG */
	void (*recupera)(void);	/* (0.8.15) conectado y sin recibir nada: lo que pueda hacer la radio */
};
static const struct conductor conductores[] = {
	{ "Broadcom BCM43224/43225/4313 (brcmsmac)", brcm_busca, brcm_monta, brcm_enciende, brcm_cuentas, NULL,
	  brcm_radio_apagada, brcm_mira_patilla },
	{ "Atheros AR9285/AR9280/AR9287 (ath9k)", ath_busca, ath_monta, ath_enciende, ath_cuentas, ath_resumen },
	{ "Intel Wireless-AC 7265/3165/3168 y 7260/3160 (como iwlwifi/MVM; con su firmware en X:\\FIRMWARE, \\FIRMWARE o \\HISPA\\FIRMWARE)", iwl_busca, iwl_monta, iwl_enciende, iwl_cuentas, iwl_resumen },
	/* (RTL8723BS) la última: no está en el PCI (va por SDIO, la tercera
	 * controladora SDHCI de las tabletas Bay Trail) */
	{ "Realtek RTL8723BS por SDIO (las tabletas Bay Trail; rtl8723bs de Linux; con su firmware rtl8723bs_nic.bin en X:\\FIRMWARE, \\FIRMWARE o \\HISPA\\FIRMWARE)", rtl_busca, rtl_monta, rtl_enciende, rtl_cuentas, rtl_resumen, NULL, NULL, rtl_recupera },
};
static const struct conductor *cond;

static void mira_coex(void)
{
	static u32 visto;
	u32 d, t = hl_pentium_tics();
	int e;

	if (!cond || cond->enciende != rtl_enciende || t - visto < 100)
		return;
	visto = t;
	d = sc(SC_DATO, DATO_BT, 0, 0);
	if (ES_ERROR(d) || (d & 0xFF) != 3)	/* (BTE_ENCENDIDO) */
		e = 0;
	else if (d & 0x40000)
		e = 4;				/* («btantena» en la línea del cargador) */
	else if (d & 0x100000)
		e = 3;				/* (emparejando o conectando) */
	else if (d & 0x20000)
		e = 6;				/* (Bluetooth-4: solo buscando) */
	else
		e = (d >> 8) & 0xFF || (d & 0x80000) ? 2 : 1;	/* (con algo conectado, aunque no sea del núcleo: como un HID) */
	rtl_coex(e);
	/* (Bluetooth-2) para BT.LOG: cómo está la antena (la 249) */
	{
		d32 v[8];
		rtl_coex_regs(v);
		sc(249, 0, (u32)v, 0);
	}
}
static const u16 ids_brcm[] = { 0x4353, 0x4357, 0x4727, 0x0576, 0xa8d8, 0 };
static const u16 ids_ath[] = { 0x002B, 0x002A, 0x002E, 0x0029, 0x002D, 0x0024, 0x0023, 0x0027, 0x002C, 0 };

#ifdef CHIP_SIMULADO
/* WIFISIM.BIN (las pruebas): el controlador de verdad (brcmsmac y bcma) contra
 * el modelo de la tarjeta de tests/wifi/tarjeta_sim.c, con el punto de acceso
 * de mentira detrás: prueba todo lo de aquí (la memoria de DMA, los registros,
 * el microcódigo del disco) sin la tarjeta */
#include "tarjeta_sim.h"
static struct radio *ap_sim;
static int (*canal_real)(int);
static void (*sondear_real)(void);
static int canal_sim(int c) { if (!tsim_4313) tsim_canal = c; return canal_real(c); }	/* (en la BCM4313, el canal lo saca el modelo del PHY) */
static void sondear_sim(void) { ap_sim->canal(tsim_canal); ap_sim->sondear(); sondear_real(); }
#endif
#ifdef RTL_SIMULADO
/* (RTL8723BS) WIFISIM.BIN con «chiprtl»: el SDIO y el controlador de la
 * RTL8723BS de verdad contra el modelo de la controladora, la tarjeta y el
 * chip de tests/wifi/rtl_sim.c, con el punto de acceso de mentira detrás */
#include "rtl_sim.h"
static struct radio *ap_sim;
static void (*sondear_real)(void);
static void sondear_sim(void) { ap_sim->canal(rtl_canal); ap_sim->sondear(); sondear_real(); }
static void espera_sim(d32 us) { hl_udelay(us); }
static d32 ms_sim(void) { return hl_jiffies(); }
#endif

static struct radio *la_radio;
static int listo, simulada;
extern int sim_ausente, sim_ip_otra;	/* (CORTES) (wifi/nucleo/sim.c) */
static u32 sim_vuelve;			/* (CORTES) el tic en que vuelve el punto de acceso simulado */
static u32 aparato = 0xFFFFFFFF;	/* la tarjeta en el PCI (bus << 16 | aparato << 11 | función << 8) */
static int hay_sdio;			/* (RTL8723BS) la tarjeta está, por SDIO (no en el PCI) */
static int rtl_otra_vez;		/* (RTL8723BS) volver a buscarla (ACPI.BIN puede aprenderla en este arranque) */
static int rtl_intentos;		/* (RTL8723BS) las veces que se ha vuelto a buscar */
static char nombre_tarjeta[48] = "Wi-Fi";
static u32 hz = 100;
static char carpeta[16] = "\\";		/* «X:\HISPA\» o «X:\» (la letra de la unidad del sistema) */
/* (0.8.11, SIN-ADMIN) el diagnóstico: WIFI.LOG se escribe siempre (sin
 * «Registro=SI», que solo puede poner un administrador), en \HISPA, donde
 * lo lee cualquiera (y lo copia a una memoria USB); nuevo en cada arranque
 * (no en cada WIFI.BIN: RED.BIN pasa «/OTRA» si ya lo ha lanzado antes) y,
 * si algo sale mal, con un DIAGNÓSTICO al final, una vez por cada cosa */
static int otra_vez;			/* «/OTRA»: no es el primer WIFI.BIN de este arranque */
static u32 diag_t0;			/* el tic en que empezó WIFI.BIN */
static void mira_busqueda(void);
static int diag_hecho;			/* los diagnósticos ya escritos (un bit por causa) */
#define DIAG_ARRANQUE 1
#define DIAG_SIN_REDES 2
#define DIAG_NO_CONECTA 4
static void diagnostico(int causa, const char *que);
/* (HPRADIO) la radio apagada por la patilla W_DISABLE# de la tarjeta (en los
 * HP, la tecla del Wi-Fi o la BIOS): el controlador ya está montado; se mira
 * la patilla cada segundo (como Linux, rfkill_poll) y, al encenderse, se
 * enciende la radio sin volver a cargar nada */
static int rf_espera;			/* esperando a que la patilla diga «encendida» */
static u32 rf_desde, rf_mirada;		/* el tic en que empezó a esperar; el de la última mirada */
static u32 rf_dicho;			/* los segundos de espera ya apuntados (cada minuto) */
static int hp_leido;			/* RADIOHP.TXT (de ACPI.BIN) ya copiado a WIFI.LOG */
static u32 hp_mirado;			/* el tic en que se buscó la última vez */
#ifdef CHIP_SIMULADO
extern int tsim_rfd;			/* (HPRADIO) tests/wifi/tarjeta_sim.c */
#endif

/* ============================================================== el tiempo */
u32 hl_pentium_tics(void) { return sc(SC_TICS, 0, 0, 0); }
/* (0.8.18) los µs del reloj (la 250/0): para el punto de acceso de mentira
 * («/v/»: el aire, con el reloj de verdad) y para no dormir a medias de una descarga */
extern d32 (*sim_micros)(void);
static d32 micros(void)
{
	u32 d[2] = { 0, 0 };

	sc(250, 0, (u32)d, 0);
	return d[0];
}
/* (USUARIOS) cuatro octetos del pozo del azar del núcleo (la llamada 210): 1 si los ha dado */
int hl_pentium_azar(u32 *v) { return sc(210, (u32)v, 4, 0) == 4; }
u32 hl_pentium_hz(void) { return hz; }

/* ========================================== el registro: serie y WIFI.LOG */
/* Cada línea del registro (ya en la página 437: base.c la convierte) va al
 * puerto serie («wifi: ...», lo que leen las pruebas) y a WIFI.LOG: mientras
 * arranca, el archivo se escribe y se cierra en cada línea; luego, una vez
 * por segundo y en lo importante. */
static char linea[200];
static int linea_n, linea_salta = 8;		/* (cada línea empieza con su hora: «%7lu ») */
static int cada_linea = 1;
static char pend[8192];
static int pend_n;
static int escribe_archivo(const char *nombre, const void *d, u32 n, int al_final);
static void marca_firmadas(int *firmadas);	/* (0.8.30, AP3-3) */
/* (0.8.30, AP2-12 de Claude 1) el nombre de una red, para WIFI.LOG: sin
 * letras de control (un nombre con un salto de línea escribía en WIFI.LOG
 * renglones que no eran suyos). Cuatro a la vez (en una misma línea, varias) */
static const char *a_log(const void *ssid)
{
	static char b[4][33];
	static int k;
	const u8 *s = ssid;
	char *d = b[k = (k + 1) & 3];
	int i;
	for (i = 0; i < 32 && s[i]; i++)
		d[i] = s[i] < 32 || s[i] == 127 ? '?' : (char)s[i];
	d[i] = 0;
	return d;
}

static void vuelca_registro(void)
{
	if (pend_n > 0) {
		escribe_archivo("WIFI.LOG", pend, pend_n, 1);
		pend_n = 0;
	}
}

void hl_letra_pentium(char c)
{
	if (pend_n < (int)sizeof pend)
		pend[pend_n++] = c;
	if (c == '\r')
		return;
	if (c == '\n') {
		char s[220];
		int n = snprintf(s, sizeof s, "wifi: %s\r\n", linea);
		sc(SC_SERIE, (u32)s, n, 0);
		linea_n = 0;
		linea[0] = 0;
		linea_salta = 8;		/* la hora de la línea («%7lu »): no al puerto serie */
		if (cada_linea || pend_n > (int)sizeof pend - 600)
			vuelca_registro();
		return;
	}
	if (linea_salta > 0) {
		linea_salta--;
		return;
	}
	if (linea_n < (int)sizeof(linea) - 1) {
		linea[linea_n++] = c;
		linea[linea_n] = 0;
	}
}

/* de UTF-8 a la página 437 (lo que enseñan las ventanas de Castel) */
static void a437(char *d, const char *s, int cabe)
{
	static const u16 t[] = {
		0xe1, 0xa0, 0xe9, 0x82, 0xed, 0xa1, 0xf3, 0xa2, 0xfa, 0xa3, 0xf1, 0xa4, 0xd1, 0xa5,
		0xfc, 0x81, 0xdc, 0x9a, 0xbf, 0xa8, 0xa1, 0xad, 0xab, 0xae, 0xbb, 0xaf, 0xc9, 0x90,
		0xba, 0xa7, 0xaa, 0xa6, 0xe7, 0x87, 0xc7, 0x80, 0xe0, 0x85, 0xe8, 0x8a, 0xf2, 0x95, 0
	};
	int n = 0, i;

	while (*s && n < cabe - 1) {
		u32 u = (u8)*s++;
		if (u >= 0xc0 && u < 0xe0 && (*s & 0xc0) == 0x80)
			u = ((u & 0x1f) << 6) | (*s++ & 0x3f);
		else if (u >= 0xe0) {
			while ((*s & 0xc0) == 0x80)
				s++;
			u = '?';
		}
		if (u >= 128) {
			for (i = 0; t[i] && t[i] != u; i += 2)
				;
			u = t[i] ? t[i + 1] : '?';
		}
		d[n++] = u;
	}
	d[n] = 0;
}

/* ============================================================ los archivos */
static void ruta(char *d, const char *nombre)
{
	snprintf(d, 40, "%s%s", carpeta, nombre);
}

static u32 error_lee;			/* (WIFIMEM) el error de la última lee_archivo que ha fallado (E_NO_HAY: no está) */

static int lee_archivo(const char *nombre, void *d, u32 cabe)
{
	char r[40];
	u32 m, n;

	ruta(r, nombre);
	m = sc(SC_ABRIR, (u32)r, 0, 0);
	if (ES_ERROR(m)) {
		error_lee = m;
		return -1;
	}
	n = sc(SC_LEER, m, (u32)d, cabe);
	sc(SC_CERRAR, m, 0, 0);
	if (ES_ERROR(n)) {
		error_lee = n;
		return -1;
	}
	return (int)n;
}

static int escribe_archivo(const char *nombre, const void *d, u32 n, int al_final)
{
	char r[40];
	u32 m, e;

	ruta(r, nombre);
	m = sc(SC_ABRIR, (u32)r, al_final ? 3 : 2, 0);
	if (ES_ERROR(m))
		return -1;
	e = sc(SC_ESCRIBIR_ARCHIVO, m, (u32)d, n);
	sc(SC_CERRAR, m, 0, 0);
	return ES_ERROR(e) || e != n ? -1 : 0;
}

/* (WIFIMEM) borrar y cambiar de nombre, en la carpeta del sistema: para
 * guardar WIFI.INI sin quedarse nunca sin él (WIFI.NUE y luego el cambio) */
static void borra_archivo(const char *nombre)
{
	char r[40];

	ruta(r, nombre);
	sc(SC_BORRAR, (u32)r, 0, 0);
}

static int renombra_archivo(const char *viejo, const char *nuevo)
{
	char a[40], b[40];

	ruta(a, viejo);
	ruta(b, nuevo);
	return ES_ERROR(sc(SC_RENOMBRAR, (u32)a, (u32)b, 0)) ? -1 : 0;
}

/* (RTL8723BS) un archivo de texto con su ruta entera («\\SDIO.TXT»,
 * «X:\\SDHCI.TXT»); -1 si no está. Lo usa wifi/nucleo/radio_rtl_pc.c */
int hl_lee_texto(const char *r, char *d, int cabe)
{
	u32 m, n;

	m = sc(SC_ABRIR, (u32)r, 0, 0);
	if (ES_ERROR(m))
		return -1;
	n = sc(SC_LEER, m, (u32)d, cabe - 1);
	sc(SC_CERRAR, m, 0, 0);
	if (ES_ERROR(n))
		return -1;
	d[n] = 0;
	return (int)n;
}

/* (0.8.12c, Acer One 10) La memoria de prueba del Wi-Fi: si en su raíz hay
 * \PONWIFI.TXT y este WIFI.BIN corre desde ella (la unidad del sistema es
 * la memoria: «\»), se copia a lo instalado (C:\HISPA\WIFI.BIN; el de
 * antes, una vez, a C:\HISPA\WIFI.ANT), para que lo instalado lo use sin
 * reinstalar. Si ya es igual, no se escribe nada */
#define WIFI_COMPILADO "pentium-0831, " __DATE__ " " __TIME__
static u8 copia_a[16384], copia_b[16384];

static int copia_archivo(const char *de, const char *a, int si_igual_no)
{
	u32 m, d, n = 0, k, total = 0;
	int igual = 1;

	if (si_igual_no) {
		m = sc(SC_ABRIR, (u32)de, 0, 0);
		d = sc(SC_ABRIR, (u32)a, 0, 0);
		if (ES_ERROR(m) || ES_ERROR(d))
			igual = 0;
		while (igual) {
			n = sc(SC_LEER, m, (u32)copia_a, sizeof copia_a);
			k = sc(SC_LEER, d, (u32)copia_b, sizeof copia_b);
			if (ES_ERROR(n) || ES_ERROR(k) || n != k || memcmp(copia_a, copia_b, n) != 0)
				igual = 0;
			else if (n == 0)
				break;
		}
		if (!ES_ERROR(m))
			sc(SC_CERRAR, m, 0, 0);
		if (!ES_ERROR(d))
			sc(SC_CERRAR, d, 0, 0);
		if (igual)
			return 0;
		n = 0;
	}
	m = sc(SC_ABRIR, (u32)de, 0, 0);
	if (ES_ERROR(m))
		return -1;
	d = sc(SC_ABRIR, (u32)a, 2, 0);
	if (ES_ERROR(d)) {
		sc(SC_CERRAR, m, 0, 0);
		return -2;
	}
	for (;;) {
		n = sc(SC_LEER, m, (u32)copia_a, sizeof copia_a);
		if (ES_ERROR(n) || n == 0)
			break;
		k = sc(SC_ESCRIBIR_ARCHIVO, d, (u32)copia_a, n);
		if (ES_ERROR(k) || k != n) {
			n = 0xFFFFFFFF;
			break;
		}
		total += n;
	}
	sc(SC_CERRAR, d, 0, 0);
	sc(SC_CERRAR, m, 0, 0);
	return ES_ERROR(n) ? -3 : (int)total;
}

static void pon_en_lo_instalado(void)
{
	u32 m;
	int r;
	char pon[16], este[16];

	/* (solo si la carpeta es la raíz: la memoria de arranque; «X:\») */
	if (carpeta[1] != ':' || carpeta[2] != '\\' || carpeta[3])
		return;
	/* (0.8.29, hermano de S1) PONWIFI.TXT y este WIFI.BIN, los de la memoria
	 * de arranque (la unidad del sistema), no los de la de trabajo: una
	 * memoria cualquiera con los dos ponía su WIFI.BIN en C:\HISPA */
	snprintf(pon, sizeof pon, "%sPONWIFI.TXT", carpeta);
	snprintf(este, sizeof este, "%sWIFI.BIN", carpeta);
	m = sc(SC_ABRIR, (u32)pon, 0, 0);
	if (ES_ERROR(m))
		return;
	sc(SC_CERRAR, m, 0, 0);
	m = sc(SC_ABRIR, (u32)"C:\\HISPA\\WIFI.BIN", 0, 0);
	if (ES_ERROR(m)) {
		hl_log(1, "PONWIFI: no hay C:\\HISPA\\WIFI.BIN (¿no está instalado en C:?): no se copia\n");
		return;
	}
	sc(SC_CERRAR, m, 0, 0);
	m = sc(SC_ABRIR, (u32)"C:\\HISPA\\WIFI.ANT", 0, 0);
	if (ES_ERROR(m)) {
		r = copia_archivo("C:\\HISPA\\WIFI.BIN", "C:\\HISPA\\WIFI.ANT", 0);
		hl_log(2, "PONWIFI: el WIFI.BIN de lo instalado, guardado en C:\\HISPA\\WIFI.ANT (%d octetos)\n", r);
	} else {
		sc(SC_CERRAR, m, 0, 0);
	}
	r = copia_archivo(este, "C:\\HISPA\\WIFI.BIN", 1);
	if (r == 0)
		hl_log(2, "PONWIFI: lo instalado (C:\\HISPA\\WIFI.BIN) ya tiene este WIFI.BIN (%s)\n", WIFI_COMPILADO);
	else if (r > 0)
		hl_log(2, "PONWIFI: este WIFI.BIN (%s, %d octetos), copiado a lo instalado: C:\\HISPA\\WIFI.BIN\n", WIFI_COMPILADO, r);
	else
		hl_log(0, "PONWIFI: no se ha podido copiar este WIFI.BIN a C:\\HISPA\\WIFI.BIN (%d; ¿arrancado sin «escritura»?)\n", r);
}

/* ============================================ la memoria y los registros */
#define DMA_PAGINAS 512			/* 2 MB: el montón del controlador */
static u8 *dma_v;
static u32 dma_f, dma_tam;
#define MAX_MAPAS 8
static struct { u32 f, tam; u8 *v; } mapas[MAX_MAPAS];
static int n_mapas;
static u8 basura[4096] __attribute__((aligned(4096)));

void *hl_mapea(u32 fis, u32 tam)
{
	u32 base = fis & ~0xFFFu, des = fis - base, r;
	int i;

	for (i = 0; i < n_mapas; i++)
		if (fis >= mapas[i].f && fis + tam <= mapas[i].f + mapas[i].tam)
			return mapas[i].v + (fis - mapas[i].f);
	if (n_mapas >= MAX_MAPAS) {
		hl_log(0, "no caben más registros a la vista (%08X)\n", fis);
		return basura;
	}
	tam = (des + tam + 0xFFF) & ~0xFFFu;
	r = sc(SC_REGISTROS, base, tam, 0);
	if (ES_ERROR(r)) {
		hl_log(0, "el núcleo no deja ver los registros de %08X (%u octetos): %08X\n", base, tam, r);
		return basura;
	}
	mapas[n_mapas].f = base;
	mapas[n_mapas].tam = tam;
	mapas[n_mapas].v = (u8 *)(r & ~0xFFFu);
	n_mapas++;
	hl_log(3, "Registros %08X (%u K), a la vista en %08X\n", base, tam >> 10, r & ~0xFFFu);
	return mapas[n_mapas - 1].v + des;
}

void *hl_virt_f(u32 fis)
{
	int i;

	if (fis >= dma_f && fis < dma_f + dma_tam)
		return dma_v + (fis - dma_f);
	for (i = 0; i < n_mapas; i++)
		if (fis >= mapas[i].f && fis < mapas[i].f + mapas[i].tam)
			return mapas[i].v + (fis - mapas[i].f);
	return hl_mapea(fis, 4096);
}

u32 hl_fis_f(const void *v)
{
	const u8 *p = v;
	int i;

	if (p >= dma_v && p < dma_v + dma_tam)
		return dma_f + (p - dma_v);
	for (i = 0; i < n_mapas; i++)
		if (p >= mapas[i].v && p < mapas[i].v + mapas[i].tam)
			return mapas[i].f + (p - mapas[i].v);
	{
		static int dicho;
		if (!dicho++)
			hl_log(0, "DMA de una memoria que no es del montón (%p): la tarjeta no la verá\n", v);
	}
	return 0;
}

/* ==================================================== las redes recordadas */
#define MAX_RECORDADAS 16
static struct recordada {
	u8 ssid[33], ssid_n;
	u8 pmk[32];
	u8 abierta, autom;
} rec[MAX_RECORDADAS];
static int n_rec;
/* (las claves de WIFI.INI) dos llaves sacadas de la de WIFI.LLV: una para
 * cifrar (AES-128 en modo contador) y otra para firmar (HMAC-SHA1): una
 * clave cambiada en el archivo no se acepta. Como la llave está en el mismo
 * equipo, esto protege de quien vea solo WIFI.INI (una copia, una foto), no
 * de quien tenga el disco entero: es una ofuscación, y así se dice */
static struct aes llave;
static u8 llave_firma[20];
static int hay_llave;
static struct aes llave_vieja;		/* (la del formato del principio: AES por bloques, sin firma) */

/* (WIFIMEM) WIFI.LLV está pero no se puede leer, o la llave nueva no se ha
 * podido guardar: sin llave no se escribe WIFI.INI (quedaría uno que en el
 * arranque siguiente no se podría leer: la contraseña, «olvidada») */
static int llave_mala;

static void pon_llave(void)
{
	u8 k[16], v[16];
	int i, n;

	if (hay_llave || llave_mala)
		return;
	n = lee_archivo("WIFI.LLV", k, 16);
	if (n < 0 && error_lee != E_NO_HAY) {
		/* está, pero no se puede leer: NO se hace otra (la de antes sigue
		 * siendo la buena; con otra, WIFI.INI no valdría nunca más) */
		hl_log(0, "WIFI.LLV: está en %s, pero no se puede leer (%08X): las redes recordadas no se usan ni se guardan\n", carpeta, error_lee);
		llave_mala = 1;
		return;
	}
	if (n != 16) {
		if (n >= 0)
			hl_log(0, "WIFI.LLV: mide %d octetos y no 16 (estropeada): se hace otra; las redes de antes no se pueden leer\n", n);
		/* la primera vez: al azar (el pozo del núcleo, el contador de ciclos, los tics) */
		for (i = 0; i < 16; i++) {
			u32 t0 = hl_azar(), z = 0;
			sc(SC_DORMIR, 0, 0, 0);
			hl_pentium_azar(&z);
			k[i] = (u8)(t0 ^ (hl_azar() >> 8) ^ hl_pentium_tics() ^ z ^ (z >> 11));
		}
		/* guardada y leída otra vez: si no queda en el disco, no vale */
		if (escribe_archivo("WIFI.LLV", k, 16, 0) < 0 || lee_archivo("WIFI.LLV", v, 16) != 16 || memcmp(k, v, 16) != 0) {
			hl_log(0, "WIFI.LLV: no se puede guardar la llave en %sWIFI.LLV: las redes no se recordarán\n", carpeta);
			memset(k, 0, sizeof k);
			memset(v, 0, sizeof v);
			llave_mala = 1;
			return;
		}
		memset(v, 0, sizeof v);
		hl_log(2, "WIFI.LLV: llave nueva para cifrar las claves de WIFI.INI (%sWIFI.LLV)\n", carpeta);
	}
	{
		u8 d[20];
		hmac_sha1(k, 16, (const o8 *)"WIFI.INI cifrar", 15, d);
		aes_clave(&llave, d);
		hmac_sha1(k, 16, (const o8 *)"WIFI.INI firmar", 15, llave_firma);
		memset(d, 0, sizeof d);
	}
	aes_clave(&llave_vieja, k);
	memset(k, 0, sizeof k);
	hay_llave = 1;
}

static int hex(int c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	c |= 32;
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

static int de_hex(const char *s, u8 *d, int max)
{
	int n = 0;

	while (n < max && hex(s[0]) >= 0 && hex(s[1]) >= 0) {
		d[n++] = hex(s[0]) * 16 + hex(s[1]);
		s += 2;
	}
	return n;
}

static char *a_hex(char *d, const u8 *s, int n)
{
	static const char c[] = "0123456789ABCDEF";
	while (n--) {
		*d++ = c[*s >> 4];
		*d++ = c[*s++ & 15];
	}
	*d = 0;
	return d;
}

/* AES-128 en modo contador: n (8) y el número de bloque, cifrados, por XOR */
static void ctr(const u8 *n, const u8 *e, u8 *s, int largo)
{
	u8 b[16], k[16];
	int i, j;

	for (i = 0; i < largo; i += 16) {
		memcpy(b, n, 8);
		memset(b + 8, 0, 8);
		b[15] = i / 16;
		aes_cifra(&llave, b, k);
		for (j = 0; j < 16 && i + j < largo; j++)
			s[i + j] = e[i + j] ^ k[j];
	}
}

/* la firma (16 octetos) del nombre, el número de un solo uso y lo cifrado */
static void firma(const u8 *ssid, int ns, const u8 *n, const u8 *c, u8 *f)
{
	const o8 *v[3] = { ssid, n, c };
	const size_t l[3] = { ns, 8, 32 };
	u8 m[20];

	hmac_sha1_v(llave_firma, 20, 3, v, l, m);
	memcpy(f, m, 16);
}

/* (AP3-3) ¿está «t» en el texto «b»? */
static int lleva(const char *b, const char *t)
{
	int j;

	for (; *b; b++) {
		for (j = 0; t[j] && b[j] == t[j]; j++)
			;
		if (!t[j])
			return 1;
	}
	return 0;
}

/* (AUDITORÍA 0.8.29, AP3-3) la firma de una red ABIERTA: como la de las de
 * WPA2, con «ABIERTA» de número y 32 ceros de clave (no se confunde con una
 * de WPA2, que lleva su número al azar y su clave) */
static void firma_abierta(const u8 *ssid, int ns, u8 *f)
{
	static const u8 n[8] = { 'A', 'B', 'I', 'E', 'R', 'T', 'A', 0 }, cero[32];

	firma(ssid, ns, n, cero, f);
}

/* WIFI.INI: una línea «Red=AUTO,nombre en hexadecimal,clave» por red (la
 * clave: «2:» y en hexadecimal el número de un solo uso (8), la clave
 * preparada cifrada (32) y la firma (16); (0.8.29) una abierta, «A:» y su
 * firma (16)), con un comentario delante con el nombre a la vista; y
 * (0.8.29) «Firmadas=2»: todas van firmadas.
 * (AUDITORÍA 0.8.29, AP3-3) Antes una abierta iba sin firma (la clave,
 * vacía): quien pudiera escribir WIFI.INI metía un punto de acceso falso
 * como red de confianza que se conecta sola. Ahora, en un WIFI.INI con
 * «Firmadas=2», una línea sin firma no se usa (y se apunta). Uno de antes
 * (sin «Firmadas=») se lee como siempre y se guarda otra vez, ya todo
 * firmado: así las abiertas de los usuarios pasan solas. El formato del
 * principio (32 octetos sin firma), solo si no hay ni «Firmadas=» ni
 * ninguna línea «2:» (es de antes de la firma) */
static void lee_recordadas(void)
{
	static char b[6000];
	int n = lee_archivo("WIFI.INI", b, sizeof b - 1), i, viejas = 0, de_nue = 0, firmadas, con_2;
	char *l, *s;
	void guarda_recordadas(void);

	n_rec = 0;
	if (n < 0 && error_lee == E_NO_HAY) {
		/* (WIFIMEM) se guarda en WIFI.NUE y luego se cambia de nombre: si
		 * se cortó entre medias, lo bueno es WIFI.NUE */
		n = lee_archivo("WIFI.NUE", b, sizeof b - 1);
		if (n > 0) {
			hl_log(1, "WIFI.INI no está, pero sí WIFI.NUE (se cortó al guardar): se usa\n");
			de_nue = 1;
		}
	} else if (n < 0) {
		hl_log(0, "WIFI.INI: está en %s, pero no se puede leer (%08X): no hay redes recordadas\n", carpeta, error_lee);
	}
	if (n <= 0) {
		hl_log(2, "WIFI.INI: ninguna red recordada (%sWIFI.INI)\n", carpeta);
		return;
	}
	b[n] = 0;
	pon_llave();
	firmadas = lleva(b, "\nFirmadas=") || memcmp(b, "Firmadas=", 9) == 0;
	marca_firmadas(&firmadas);
	con_2 = lleva(b, ",2:");
	for (l = b; *l && n_rec < MAX_RECORDADAS; ) {
		char *fin = l;
		while (*fin && *fin != '\n')
			fin++;
		if (*fin)
			*fin++ = 0;
		if ((l[0] | 32) == 'r' && (l[1] | 32) == 'e' && (l[2] | 32) == 'd' && l[3] == '=') {
			struct recordada *r = &rec[n_rec];
			u8 c[32];
			memset(r, 0, sizeof *r);
			s = l + 4;
			r->autom = *s == '1';
			while (*s && *s != ',')
				s++;
			if (*s == ',')
				s++;
			r->ssid_n = de_hex(s, r->ssid, 32);
			r->ssid[r->ssid_n] = 0;
			while (*s && *s != ',')
				s++;
			if (*s == ',')
				s++;
			if (s[0] == '2' && s[1] == ':') {
				u8 t[56], f[16];
				if (!hay_llave) {
					hl_log(0, "WIFI.INI: la clave de «%s» no se puede leer sin WIFI.LLV: no se usa\n", a_log(r->ssid));
					l = fin;
					continue;
				}
				if (de_hex(s + 2, t, 56) != 56) {
					hl_log(0, "WIFI.INI: la clave de «%s» está incompleta: no se usa\n", a_log(r->ssid));
					l = fin;
					continue;
				}
				firma(r->ssid, r->ssid_n, t, t + 8, f);
				if (memcmp(f, t + 40, 16) != 0) {
					hl_log(0, "WIFI.INI: la clave de «%s» no lleva la firma de este equipo (cambiada, o de otro WIFI.LLV): no se usa\n", a_log(r->ssid));
					l = fin;
					continue;
				}
				ctr(t, t + 8, r->pmk, 32);
				memset(t, 0, sizeof t);
			} else if (s[0] == 'A' && s[1] == ':') {
				/* (0.8.29) una abierta, firmada */
				u8 f[16], g[16];
				if (!hay_llave || de_hex(s + 2, g, 16) != 16) {
					hl_log(0, "WIFI.INI: la red abierta «%s» no se puede comprobar (%s): no se usa\n", a_log(r->ssid),
					       hay_llave ? "firma incompleta" : "sin WIFI.LLV");
					l = fin;
					continue;
				}
				firma_abierta(r->ssid, r->ssid_n, f);
				if (memcmp(f, g, 16) != 0) {
					hl_log(0, "WIFI.INI: la red abierta «%s» no lleva la firma de este equipo (cambiada, o de otro WIFI.LLV): no se usa\n", a_log(r->ssid));
					l = fin;
					continue;
				}
				r->abierta = 1;
			} else if (firmadas) {
				hl_log(0, "WIFI.INI: la red «%s» no lleva firma (y en este WIFI.INI van todas firmadas): no se usa\n", a_log(r->ssid));
				l = fin;
				continue;
			} else if (de_hex(s, c, 32) == 32) {
				/* (el formato del principio: se lee y se guarda en el nuevo; solo en
				 * uno de entonces, sin ninguna línea «2:») */
				if (con_2) {
					hl_log(0, "WIFI.INI: la red «%s» va en el formato del principio, sin firma, junto a otras firmadas: no se usa\n", a_log(r->ssid));
					memset(c, 0, sizeof c);
					l = fin;
					continue;
				}
				aes_descifra(&llave_vieja, c, r->pmk);
				aes_descifra(&llave_vieja, c + 16, r->pmk + 16);
				viejas++;
			} else {
				/* (una abierta de antes de la 0.8.29, sin firma: se guarda otra vez, firmada) */
				r->abierta = 1;
				viejas++;
			}
			memset(c, 0, sizeof c);
			if (r->ssid_n)
				n_rec++;
		}
		l = fin;
	}
	hl_log(2, "WIFI.INI: %d redes recordadas (%sWIFI.INI)\n", n_rec, carpeta);
	for (i = 0; i < n_rec; i++)
		hl_log(2, "  «%s»%s%s\n", a_log(rec[i].ssid), rec[i].abierta ? " (abierta)" : " (WPA2)", rec[i].autom ? ", se conecta sola" : "");
	if (viejas)
		hl_log(1, "WIFI.INI: %d redes sin firma (de antes de la 0.8.29): se guardan otra vez, firmadas\n", viejas);
	if (viejas || de_nue)
		guarda_recordadas();
	memset(b, 0, sizeof b);
}

/* (0.8.30, AP3-3 de la comprobación de Claude 1) si las de este equipo ya van
 * todas firmadas no lo dice solo WIFI.INI («Firmadas=2»): quien pudiera
 * escribirlo quitaba esa línea, metía una red abierta y se tomaba por un
 * WIFI.INI «de antes de la 0.8.29» (y se firmaba). La marca va también fuera,
 * en WIFI.FIR (al lado, del equipo: regla_propia, como WIFI.INI y WIFI.LLV):
 * si está (o está y no se puede leer), van todas firmadas. Si WIFI.INI lo
 * dice y WIFI.FIR no está (uno de la 0.8.29, o tras instalar encima), se pone. */
static void marca_firmadas(int *firmadas)
{
	char m[8];
	if (lee_archivo("WIFI.FIR", m, sizeof m) >= 0 || error_lee != E_NO_HAY) {
		*firmadas = 1;
		return;
	}
	if (*firmadas && escribe_archivo("WIFI.FIR", "Firmadas=2\r\n", 12, 0) < 0)
		hl_log(0, "no se puede escribir %sWIFI.FIR (la marca de que van todas firmadas)\n", carpeta);
}

void guarda_recordadas(void)
{
	static char b[6000];
	char *p = b;
	int i, k;

	pon_llave();
	if (!hay_llave) {
		hl_log(0, "las redes no se guardan en WIFI.INI: falta la llave (WIFI.LLV)\n");
		return;
	}
	p += snprintf(p, 400, "; WIFI.INI: las redes Wi-Fi que recuerda Hispa-Pentium (WIFI.BIN).\r\n"
		      "; No se guarda la contrase\xa4""a: se guarda la clave ya preparada de la red,\r\n"
		      "; cifrada y firmada con la llave de este equipo (WIFI.LLV), que est\xa0 al lado:\r\n"
		      "; ofuscada (quien tenga los dos archivos puede entrar en esas redes).\r\n"
		      "; No tocar a mano.\r\nFirmadas=2\r\n");
	for (i = 0; i < n_rec; i++) {
		struct recordada *r = &rec[i];
		u8 c[32];
		p += snprintf(p, 60, "; ");
		for (k = 0; k < r->ssid_n; k++)
			*p++ = (r->ssid[k] >= 32 && r->ssid[k] < 127) ? r->ssid[k] : '?';
		p += snprintf(p, 60, "\r\nRed=%d,", r->autom ? 1 : 0);
		p = a_hex(p, r->ssid, r->ssid_n);
		*p++ = ',';
		if (!r->abierta) {
			u8 t[56];
			u32 a;
			int j;
			for (j = 0; j < 8; j += 4) {
				a = hl_azar() ^ hl_pentium_tics();
				memcpy(t + j, &a, 4);
			}
			ctr(t, r->pmk, t + 8, 32);
			firma(r->ssid, r->ssid_n, t, t + 8, t + 40);
			*p++ = '2';
			*p++ = ':';
			p = a_hex(p, t, 56);
			memset(t, 0, sizeof t);
			memset(c, 0, sizeof c);
		} else {
			u8 f[16];
			firma_abierta(r->ssid, r->ssid_n, f);	/* (AP3-3) */
			*p++ = 'A';
			*p++ = ':';
			p = a_hex(p, f, 16);
		}
		p += snprintf(p, 4, "\r\n");
	}
	/* (WIFIMEM) primero entero en WIFI.NUE y luego, en su sitio: si se corta
	 * a medias, queda el WIFI.INI de antes o el nuevo (lee_recordadas
	 * mira WIFI.NUE si WIFI.INI no está), nunca uno vacío o a medias */
	if (escribe_archivo("WIFI.NUE", b, p - b, 0) < 0) {
		hl_log(0, "no se puede escribir %sWIFI.NUE: las redes no se guardan\n", carpeta);
	} else {
		borra_archivo("WIFI.INI");
		if (renombra_archivo("WIFI.NUE", "WIFI.INI") < 0) {
			hl_log(0, "no se puede cambiar %sWIFI.NUE a WIFI.INI: se escribe directamente\n", carpeta);
			if (escribe_archivo("WIFI.INI", b, p - b, 0) < 0)
				hl_log(0, "no se puede escribir %sWIFI.INI\n", carpeta);
			else
				borra_archivo("WIFI.NUE");
		}
	}
	memset(b, 0, sizeof b);
	{
		int f = 1;		/* (0.8.30, AP3-3) ya van todas firmadas: su marca, si falta */
		marca_firmadas(&f);
	}
}

static struct recordada *busca_rec(const u8 *ssid, int n)
{
	int i;
	for (i = 0; i < n_rec; i++)
		if (rec[i].ssid_n == n && memcmp(rec[i].ssid, ssid, n) == 0)
			return &rec[i];
	return NULL;
}

static void recuerda(const u8 *ssid, int n, const u8 *pmk, int autom)
{
	struct recordada *r = busca_rec(ssid, n);

	if (r && !r->abierta && !pmk) {
		/* una red recordada con contraseña no pasa a abierta por conectar
		 * con otra abierta del mismo nombre (sería una falsa): hay que
		 * olvidarla antes, a propósito */
		hl_log(1, "«%s» está recordada con contraseña: no se cambia a abierta\n", a_log(r->ssid));
		return;
	}

	if (!r) {
		if (n_rec == MAX_RECORDADAS) {
			memmove(&rec[0], &rec[1], sizeof(rec[0]) * (MAX_RECORDADAS - 1));
			n_rec--;
		}
		r = &rec[n_rec++];
	}
	memset(r, 0, sizeof *r);
	memcpy(r->ssid, ssid, n);
	r->ssid_n = n;
	if (pmk)
		memcpy(r->pmk, pmk, 32);
	r->abierta = pmk == NULL;
	r->autom = autom;
	guarda_recordadas();
}

static void olvida(const u8 *ssid, int n)
{
	struct recordada *r = busca_rec(ssid, n);
	if (!r)
		return;
	memmove(r, r + 1, (char *)&rec[n_rec] - (char *)(r + 1));
	n_rec--;
	guarda_recordadas();
}

/* ======================================================= la cola para RED */
#define NCOLA 32
static u8 cola[NCOLA][1514];
static u16 cola_n[NCOLA];
static int cola_cab, cola_fin;
static u32 perdidas;
/* (0.8.18) el ritmo del servicio, para saber por dónde se va el tiempo en una
 * descarga: las vueltas del bucle, los intercambios con RED.BIN y las tramas
 * que van y vienen en ellos, y las veces que se ha esperado un tic */
static u32 r_vueltas, r_cambios, r_a_red, r_de_red, r_esperas, r_llena;
/* y el mayor rato sin mirar la tarjeta (µs) y cuántos han pasado de 5 ms: si
 * es más de lo que tarda en llenarse su cola, se pierden tramas */
static u32 r_hueco, r_huecos5, r_ultima;

void w_entrega_eth(const o8 *t, int n)
{
	int sig = (cola_fin + 1) % NCOLA;

	if (sig == cola_cab || n > 1514) {
		r_llena++;
		perdidas++;
		return;
	}
	memcpy(cola[cola_fin], t, n);
	cola_n[cola_fin] = n;
	cola_fin = sig;
}

/* ============================================= lo que se le dice a quien mira */
static char aviso[96];
static void avisa(const char *f, ...)
{
	char t[200];
	va_list ap;
	va_start(ap, f);
	vsnprintf(t, sizeof t, f, ap);
	va_end(ap);
	a437(aviso, t, sizeof aviso);
}

/* ===================================================== conectar, a trozos */
static struct pbkdf2 pb;
static int calculando;			/* preparando la clave (PBKDF2) */
static u8 c_ssid[33], c_ssid_n, c_autom, c_pmk[32];
static int c_nueva;			/* conectando a una red que aún no está en WIFI.INI */
static int c_abierta;			/* la que se ha pedido es abierta */
static int c_recordar = 1;		/* recordarla al conectar (no: «Recordar la red» quitado) */
static int a_mano;			/* «Desconectar»: no conectarse sola hasta que se pida */
static u32 t_auto;			/* cuándo se mira otra vez si hay una red recordada a la vista */

/* la que mejor se oye con ese nombre y esa seguridad (seg < 0: cualquiera).
 * Una red se elige por el nombre Y la seguridad: una abierta con el nombre
 * de una WPA2 no es la misma red (puede ser una falsa) */
static struct w_red *red_vista_seg(const u8 *ssid, int n, int seg)
{
	struct w_red *l, *m = NULL;
	int k = w80211_redes(&l), i;

	for (i = 0; i < k; i++)
		if (l[i].ssid_n == n && memcmp(l[i].ssid, ssid, n) == 0 && (seg < 0 || l[i].seguridad == seg) &&
		    (!m || l[i].senal > m->senal))
			m = &l[i];
	return m;
}
#define red_vista(s, n) red_vista_seg(s, n, -1)

static void empieza(const u8 *ssid, int n, const u8 *pmk, int nueva, int autom)
{
	memcpy(c_ssid, ssid, n);
	c_ssid[n] = 0;
	c_ssid_n = n;
	c_nueva = nueva;
	c_autom = autom;
	c_abierta = pmk == NULL;
	if (pmk)
		memcpy(c_pmk, pmk, 32);
	a_mano = 0;
	w80211_conectar(ssid, n, pmk);
	avisa("Conectando con «%s»...", c_ssid);
}

/* la mejor red recordada (que se conecte sola) que se vea */
static void conecta_sola(void)
{
	struct w_info i;
	struct recordada *m = NULL;
	int k, mejor = -1000;

	if (a_mano || calculando || !listo || w80211_barriendo())
		return;
	w80211_estado(&i);
	if (i.estado != W_PARADO)
		return;
	/* si ya se está intentando una que se ve, se deja a w80211.c */
	if (i.ssid_n && i.fallo != W_F_NO_ESTA && red_vista_seg(i.ssid, i.ssid_n, c_abierta ? W_SEG_ABIERTA : W_SEG_WPA2))
		return;
	for (k = 0; k < n_rec; k++) {
		struct w_red *v;
		if (!rec[k].autom)
			continue;
		/* (con la seguridad con la que se recordó: nunca una abierta por una WPA2) */
		v = red_vista_seg(rec[k].ssid, rec[k].ssid_n, rec[k].abierta ? W_SEG_ABIERTA : W_SEG_WPA2);
		if (v && v->senal > mejor) {
			mejor = v->senal;
			m = &rec[k];
		}
	}
	if (!m) {
		if (!i.ssid_n && (int)(hl_pentium_tics() - t_auto) >= 0 && n_rec) {
			/* ninguna a la vista: se busca otra vez de vez en cuando */
			t_auto = hl_pentium_tics() + 30 * hz;
			w80211_barrer();
		}
		return;
	}
	if (i.ssid_n == m->ssid_n && memcmp(i.ssid, m->ssid, m->ssid_n) == 0 && c_abierta == m->abierta)
		return;
	c_recordar = 1;
	hl_log(2, "Se conecta sola a la red recordada «%s» (%d dBm)\n", a_log(m->ssid), mejor);
	empieza(m->ssid, m->ssid_n, m->abierta ? NULL : m->pmk, 0, 1);
}

/* lo que pasa con la conexión (cada vuelta) */
static void sigue_conexion(void)
{
	static int visto = -1, fallo_visto = -1;
	static u32 renov_visto;
	struct w_info i;

	if (calculando) {
		if (pbkdf2_sigue(&pb, 256, c_pmk)) {
			calculando = 0;
			memset(&pb, 0, sizeof pb);
			hl_log(2, "Clave de «%s» preparada\n", a_log(c_ssid));
			empieza(c_ssid, c_ssid_n, c_pmk, 1, c_autom);
		}
		return;
	}
	if (!listo)
		return;
	w80211_estado(&i);
	if (i.renov_ptk + i.renov_gtk != renov_visto) {
		/* una renovación de las claves: su línea, a WIFI.LOG ya (si luego
		 * se corta, que se vea hasta dónde llegó) */
		renov_visto = i.renov_ptk + i.renov_gtk;
		vuelca_registro();
	}
	if (i.estado == visto && i.fallo == fallo_visto)
		return;
	visto = i.estado;
	fallo_visto = i.fallo;
	if (i.estado == W_CONECTADO) {
		avisa("Conectado a «%s».", i.ssid);
		if (c_ssid_n && i.ssid_n == c_ssid_n && memcmp(i.ssid, c_ssid, c_ssid_n) == 0 && c_nueva) {
			/* la primera vez que conecta: se recuerda */
			if (c_recordar) {
				recuerda(c_ssid, c_ssid_n, (c_abierta || i.seguridad == W_SEG_ABIERTA) ? NULL : c_pmk, c_autom);
				hl_log(2, "La red «%s» queda recordada en WIFI.INI%s\n", a_log(c_ssid), c_autom ? " (se conectará sola)" : "");
			} else {
				hl_log(2, "La red «%s» no se recuerda (así se ha pedido)\n", a_log(c_ssid));
			}
			c_nueva = 0;
		}
		vuelca_registro();
		return;
	}
	if (i.estado == W_PARADO && i.fallo != W_F_NADA) {
		static const char *const por[] = {
			"", "la red no se ve", "el punto de acceso no contesta", "el punto de acceso no deja entrar",
			"el punto de acceso no contesta a la asociación", "el punto de acceso no acepta la asociación",
			"la contraseña no es la de esta red", "la red usa una seguridad que no se admite (hace falta WPA2-Personal con AES)",
			"el punto de acceso nos ha echado", "se ha perdido la red",
			"el acuerdo de claves no sale bien y han llegado mensajes con la firma mal (¿otro equipo haciéndose pasar por el punto de acceso?)"
		};
		avisa("No se conecta a «%s»: %s.", i.ssid, i.fallo < 11 ? por[i.fallo] : "?");
		/* (SIN-ADMIN) la contraseña mal no es cosa de la tarjeta */
		if (i.fallo != W_F_CLAVE && i.fallo != W_F_SEGURIDAD)
			diagnostico(DIAG_NO_CONECTA, i.fallo < 11 ? por[i.fallo] : "no conecta");
		if (c_nueva && (i.fallo == W_F_CLAVE || i.fallo == W_F_SEGURIDAD)) {
			/* una red nueva con la contraseña mal: no se insiste */
			w80211_desconectar();
			c_nueva = 0;
			a_mano = 1;
			hl_log(1, "No se recuerda «%s»: %s\n", a_log(c_ssid), por[i.fallo]);
		}
		vuelca_registro();
	}
}

/* =========================================== (SIN-ADMIN) el diagnóstico */
/* Al final de WIFI.LOG, lo que le hace falta a quien ayude: la tarjeta, el
 * controlador, lo que ha contado la radio y lo que ha salido mal (sin claves:
 * de los BSSID, como siempre, solo los dos últimos octetos). Una vez por
 * cada causa en cada WIFI.BIN; y se vuelca ya. */
static void diagnostico(int causa, const char *que)
{
	struct w_info i;
	d32 bien = 0, mal = 0;
	int vel = 0;

	if (diag_hecho & causa)
		return;
	diag_hecho |= causa;
	hl_log(2, "==== DIAGNÓSTICO: %s ====\n", que);
	{
		char pci[32] = "";
		if (aparato != 0xFFFFFFFF)
			snprintf(pci, sizeof pci, " en el PCI %02x:%02x.%u", aparato >> 16, (aparato >> 11) & 31, (aparato >> 8) & 7);
		hl_log(2, "Tarjeta: %s%s; controlador: %s\n", nombre_tarjeta, pci, cond ? cond->familia : "(ninguno: no se ha llegado a montar)");
	}
	hl_log(2, "WIFI.BIN %s; radio %s; %u s desde que empezó\n", VERSION, listo ? "en marcha" : "PARADA",
	       (hl_pentium_tics() - diag_t0) / (hz ? hz : 100));
	if (listo) {
		w80211_estado(&i);
		hl_log(2, "Estado %u, fallo %u, canal %u, señal %d dBm; redes vistas %u; enviadas %u, recibidas %u, reconexiones %u\n",
		       i.estado, i.fallo, i.canal, i.senal, i.nredes, i.tx, i.rx, i.reconexiones);
		if (cond && cond->cuentas) {
			cond->cuentas(&bien, &mal, &vel);
			hl_log(2, "La radio: tramas buenas %u, malas %u, velocidad %d\n", (unsigned)bien, (unsigned)mal, vel);
		}
		if (cond && cond->resumen)
			cond->resumen();
	}
	hl_log(2, "(Lo de arriba: la tarjeta, sus datos de fábrica, el PHY y sus calibraciones, paso a paso.)\n");
	hl_log(2, "Este archivo está en %sWIFI.LOG: cópielo a una memoria USB y páseselo a quien le ayude.\n", carpeta);
	hl_log(2, "==== FIN DEL DIAGNÓSTICO ====\n");
	vuelca_registro();
}

/* (0.8.15) el tráfico, conectado: cada 5 s, si ha cambiado, un resumen a
 * WIFI.LOG (lo recibido y lo mandado por la radio y por 802.11); y si en
 * 10 s no entra nada (ni las balizas) estando conectado, un AVISO, el resumen
 * de la radio y lo que ella pueda hacer para volver a oír (el Acer, 28/11:
 * en una descarga larga dejó de funcionar sin apuntar nada) */
static void vigila_trafico(void)
{
	static u32 t_ult, t_rx, rx_ant = 0xFFFFFFFF, tx_ant, b_ant, avisos;
	struct w_info i;
	d32 bien = 0, mal = 0;
	int vel = 0;
	u32 ahora = hl_pentium_tics(), hzz = hz ? hz : 100;

	if (!listo)
		return;
	w80211_estado(&i);
	if (i.estado != W_CONECTADO) {
		rx_ant = 0xFFFFFFFF;
		return;
	}
	if (cond && cond->cuentas)
		cond->cuentas(&bien, &mal, &vel);
	if (rx_ant == 0xFFFFFFFF) {
		rx_ant = i.rx;
		tx_ant = i.tx;
		b_ant = bien;
		t_ult = t_rx = ahora;
		return;
	}
	if (bien != b_ant)
		t_rx = ahora;
	if (ahora - t_ult >= 5 * hzz) {
		if (i.rx != rx_ant || i.tx != tx_ant)
			hl_log(2, "tráfico: 802.11 recibidas %u (+%u), enviadas %u (+%u), fallos %u; la radio, tramas %u (+%u), malas %u; señal %d dBm\n",
			       i.rx, i.rx - rx_ant, i.tx, i.tx - tx_ant, i.tx_err, (unsigned)bien, (unsigned)(bien - b_ant), (unsigned)mal, i.senal);
		if (i.rx - rx_ant >= 200) {
			/* (en dos líneas: el registro corta las de más de 200 letras) */
			hl_log(2, "ritmo: en %u s, %u vueltas, %u intercambios con RED.BIN (%u tramas a la red, %u de vuelta), %u esperas de un tic\n",
			       (ahora - t_ult) / hzz, r_vueltas, r_cambios, r_a_red, r_de_red, r_esperas);
			hl_log(2, "ritmo: la cola llena %u veces, perdidas %u; el mayor rato sin mirar la tarjeta, %u ms (%u de más de 5 ms)\n",
			       r_llena, perdidas, r_hueco / 1000, r_huecos5);
		}
		if (i.rx - rx_ant >= 200 && cond && cond->enciende == rtl_enciende)
			rtl_ritmo();
		r_vueltas = r_cambios = r_a_red = r_de_red = r_esperas = r_llena = r_hueco = r_huecos5 = 0;
		rx_ant = i.rx;
		tx_ant = i.tx;
		b_ant = bien;
		t_ult = ahora;
	}
	if (cond && cond->cuentas && ahora - t_rx >= 10 * hzz) {	/* (con una radio de verdad que cuente lo que oye) */
		avisos++;
		hl_log(1, "AVISO: conectado y en 10 s no ha entrado nada por la radio (ni las balizas; %u veces): se intenta que vuelva a oír\n", avisos);
		if (cond && cond->resumen)
			cond->resumen();
		if (cond && cond->recupera)
			cond->recupera();
		t_rx = ahora;
		vuelca_registro();
	}
}

/* (SIN-ADMIN) ¿ha acabado una búsqueda sin ver ninguna red? (la primera vez: el diagnóstico) */
static void mira_busqueda(void)
{
	static int barria;
	static int vacias;
	struct w_info i;

	w80211_estado(&i);
	if (barria && !i.barriendo && i.nredes == 0 && i.estado != W_CONECTADO) {
		vacias++;
		/* (una sola búsqueda vacía puede ser mala suerte: a la segunda) */
		if (vacias >= 2)
			diagnostico(DIAG_SIN_REDES, "la tarjeta busca, pero no ve ninguna red");
	}
	if (i.nredes > 0)
		vacias = 0;
	barria = i.barriendo;
}

/* ==================================================== RED.BIN: las tramas */
static u8 cambio[MAX_DATOS];
static int ultimo_enlace = -1;
static int con_red;			/* RED.BIN ya sabe de nosotros */

static int senal_ahora(void)
{
	struct w_info i;
	if (!listo)
		return 0;
	w80211_estado(&i);
	return i.senal;
}

static int enlace_ahora(void)
{
	struct w_info i;
	if (!listo)
		return 0;
	w80211_estado(&i);
	return i.estado == W_CONECTADO;
}

static int ponerse_en_red(void)
{
	u32 cab[8];
	u8 mac[8];
	int n = strlen(nombre_tarjeta);

	memset(cab, 0, sizeof cab);
	memset(mac, 0, sizeof mac);
	if (la_radio)
		memcpy(mac, la_radio->mac, 6);
	cab[0] = O_WIFI_PONER;
	memcpy(&cab[1], mac, 8);
	cab[3] = aparato;
	cab[4] = aparato != 0xFFFFFFFF ? hl_pci_lee(aparato >> 16, (aparato >> 8) & 0xff, 0) : 0;
	cab[7] = n;
	memcpy(cambio, nombre_tarjeta, n);
	return sc(SC_RED, (u32)cab, (u32)cambio, 0);
}

/* una vuelta con RED.BIN: lo que ha llegado y lo que hay que enviar. Da 1 si
 * hay que pararse (RED.BIN usa el cable) y 2 si ha habido tramas */
static int con_red_bin(void)
{
	u32 cab[8], r, n, k;
	int hubo = 0, e = enlace_ahora();

	memset(cab, 0, sizeof cab);
	cab[0] = O_WIFI_CAMBIO;
	cab[1] = e ? 1 : 0;
	cab[2] = (u32)senal_ahora();
	n = 0;
	while (cola_cab != cola_fin && n + 2 + cola_n[cola_cab] <= MAX_DATOS) {
		cambio[n] = cola_n[cola_cab];
		cambio[n + 1] = cola_n[cola_cab] >> 8;
		memcpy(cambio + n + 2, cola[cola_cab], cola_n[cola_cab]);
		n += 2 + cola_n[cola_cab];
		cola_cab = (cola_cab + 1) % NCOLA;
		hubo = 2;
		r_a_red++;
	}
	r_cambios++;
	cab[7] = n;
	r = sc(SC_RED, (u32)cab, (u32)cambio, MAX_DATOS);
	if (r == 0xFFFFFFEFu) {			/* SIN_RED */
		/* (0.8.15) RED.BIN ya no está (se ha parado o se ha caído): no es
		 * el cable (en el Acer, sin cable, el registro decía «RED.BIN usa
		 * el cable»; lo que pasó fue esto) */
		hl_log(1, "RED.BIN no contesta (se ha parado o se ha caído, o la red está apagada): el Wi-Fi se para\n");
		return 3;
	}
	ultimo_enlace = e;
	if (r == 0xFFFFFFF9u) {			/* NO_VALE_RED */
		/* (0.8.15) RED.BIN es otro (el núcleo lo ha vuelto a lanzar): ya no
		 * sabe de este WIFI.BIN. Antes seguía la radio bien y la red muerta */
		hl_log(1, "RED.BIN ya no conoce este Wi-Fi (se ha vuelto a lanzar): otra vez a la red\n");
		ponerse_en_red();
		return 0;
	}
	if (ES_ERROR(r))
		return 0;
	n = cab[7];
	for (k = 0; k + 2 <= n; ) {
		u32 l = cambio[k] | (cambio[k + 1] << 8);
		if (k + 2 + l > n || l < 14)
			break;
		if (listo && e)
			w80211_enviar_eth(cambio + k + 2, l);
		k += 2 + l;
		hubo = 2;
		r_de_red++;
	}
	if (cab[1] & 1)
		return 1;
	return hubo;
}

/* ========================================= el núcleo: el icono y la tarjeta */
static void dilo(void)
{
	static u32 dicho = 0xFFFFFFFF, senal_dicha;
	struct w_info i;
	u32 e, b = 0;

	if (!listo) {
		e = WE_SIN_TARJETA;
		i.senal = 0;
	} else {
		w80211_estado(&i);
		if (i.estado == W_CONECTADO) {
			e = WE_CONECTADA;
			/* las barras, como WIFI REDES de Hispa-486 */
			b = i.senal >= -55 ? 4 : i.senal >= -67 ? 3 : i.senal >= -75 ? 2 : 1;
		} else if (i.estado != W_PARADO || calculando) {
			e = WE_CONECTANDO;
		} else {
			e = WE_SIN_CONECTAR;
		}
	}
	e |= b << 8;
	/* (ADMIN-TAREAS) el nombre de la red conectada, para el Administrador de
	 * tareas (un núcleo de antes dice NO_VALE y no hace nada) */
	{
		static u8 red_dicha[33], n_dicho = 0xFF;
		u8 n = (listo && i.estado == W_CONECTADO) ? i.ssid_n : 0;

		if (n > 32)
			n = 32;
		if (n != n_dicho || memcmp(red_dicha, i.ssid, n) != 0) {
			n_dicho = n;
			memcpy(red_dicha, i.ssid, n);
			sc(SC_CUENTAS, 0xFE, (u32)red_dicha, n);
		}
	}
	if (e == dicho && (u32)i.senal == senal_dicha)
		return;
	dicho = e;
	senal_dicha = i.senal;
	sc(SC_ESTADO, e, (u32)i.senal, aparato);
}

/* ======================================================== los pedidos */
static u8 pedido[64 + MAX_DATOS];
static u8 resp_b[MAX_DATOS];

static void contesta(const struct pedido *p, u32 r, u32 uno, const void *d, u32 n)
{
	struct respuesta re;

	if (p->hueco == 0xFFFFFFFF)
		return;
	memset(&re, 0, sizeof re);
	re.serie = p->serie;
	re.datos = (u32)d;
	re.cab[0] = r;
	re.cab[1] = uno;
	re.cab[7] = n > p->cabe ? p->cabe : n;
	sc(SC_CONTESTAR, p->hueco, (u32)&re, 0);
}

static void estado_ui(struct w_estado_ui *s)
{
	struct w_info i;

	memset(s, 0, sizeof *s);
	s->radio = listo;
	s->calculando = calculando;
	memcpy(s->tarjeta, nombre_tarjeta, sizeof s->tarjeta);
	memcpy(s->aviso, aviso, sizeof s->aviso);
	if (!listo)
		return;
	w80211_estado(&i);
	s->estado = i.estado;
	s->fallo = i.fallo;
	s->canal = i.canal;
	s->senal = i.senal;
	s->seguridad = i.seguridad;
	s->barriendo = i.barriendo;
	s->nredes = i.nredes;
	s->tx = i.tx;
	s->rx = i.rx;
	s->reconexiones = i.reconexiones;
	s->ssid_n = i.ssid_n;
	memcpy(s->ssid, i.ssid, 33);
	memcpy(s->mac, i.mac, 6);
	if (calculando) {
		s->ssid_n = c_ssid_n;
		memcpy(s->ssid, c_ssid, 33);
	}
	{
		struct recordada *r = s->ssid_n ? busca_rec(s->ssid, s->ssid_n) : NULL;
		s->autom = r ? r->autom : c_autom;
	}
}

static int conectar(const struct pedido *p, const u8 *d)
{
	u32 n = p->cab[1], nc = p->cab[2];
	struct w_red *v;
	struct recordada *r;
	char clave[64];
	int seg;

	if (!listo)
		return W_R_SIN_RADIO;
	if (n == 0 || n > 32 || n + nc > p->largo || nc > 64)
		return W_R_NO_SE_VE;
	/* cab[3]: bit 0, conectar automáticamente; bit 1, no recordarla; bits 8
	 * a 15, la seguridad de la que se ha elegido en la lista, más 1 (0: la
	 * que haya, como en la Consola) */
	seg = (int)((p->cab[3] >> 8) & 0xff) - 1;
	c_recordar = !(p->cab[3] & 2);
	r = busca_rec(d, n);
	if (seg >= 0)
		v = red_vista_seg(d, n, seg);
	else if (nc > 0 || (r && !r->abierta))
		v = red_vista_seg(d, n, W_SEG_WPA2);	/* con contraseña (o recordada así): la WPA2 */
	else
		v = red_vista(d, n);
	if (!v && seg < 0 && nc == 0)
		v = red_vista(d, n);
	if (v && v->seguridad != W_SEG_ABIERTA && v->seguridad != W_SEG_WPA2)
		return W_R_NO_ADMITIDA;
	if (v && v->seguridad == W_SEG_ABIERTA) {
		if (r && !r->abierta) {
			/* una red abierta con el nombre de una WPA2 recordada: puede
			 * ser una falsa; no se conecta (para usarla, hay que olvidar
			 * antes la recordada) */
			hl_log(1, "«%s» está recordada con contraseña (WPA2) y esta es abierta: no se conecta (¿una red falsa?)\n", a_log(r->ssid));
			avisa("Hay una red abierta que se llama como «%s», que se recordó con contraseña: puede ser falsa y no se usa.", r->ssid);
			return W_R_GEMELA;
		}
		empieza(d, n, NULL, 1, p->cab[3] & 1);
		return W_R_BIEN;
	}
	if (nc == 0) {
		if (r && !r->abierta) {
			if (r->autom != (p->cab[3] & 1)) {
				r->autom = p->cab[3] & 1;
				guarda_recordadas();
			}
			empieza(d, n, r->pmk, 0, r->autom);
			return W_R_BIEN;
		}
		return W_R_FALTA_CLAVE;
	}
	if (nc == 64) {
		/* las 64 cifras de la clave ya preparada, en vez de la contraseña */
		u8 k[32];
		memcpy(clave, d + n, 64);
		if (de_hex(clave, k, 32) == 32) {
			empieza(d, n, k, 1, p->cab[3] & 1);
			memset(k, 0, sizeof k);
			memset(clave, 0, sizeof clave);
			return W_R_BIEN;
		}
	}
	if (nc < 8 || nc > 63)
		return W_R_CLAVE_CORTA;
	memcpy(clave, d + n, nc);
	clave[nc] = 0;
	memcpy(c_ssid, d, n);
	c_ssid[n] = 0;
	c_ssid_n = n;
	c_autom = p->cab[3] & 1;
	pbkdf2_empieza(&pb, clave, d, n);
	memset(clave, 0, sizeof clave);
	calculando = 1;
	w80211_desconectar();
	avisa("Preparando la clave de «%s»...", c_ssid);
	hl_log(2, "Se pide conectar con «%s» (con contraseña: se prepara la clave)\n", a_log(c_ssid));
	return W_R_BIEN;
}

/* (FW-DESCARGA) el firmware de la Wi-Fi de Intel: si falta (el botón
 * «Descargar el firmware de la Wi-Fi» de la ventana), de dónde se baja y con
 * qué huella (firmware.c); y, cuando aparece (lo ha guardado la ventana, o
 * alguien lo ha copiado), otra vez a por la tarjeta sin reiniciar */
static int fw_falta;			/* una Intel de las que se llevan, sin ninguno de sus .ucode */
static int fw_no_arranca;		/* el .ucode está, pero no vale o la tarjeta no arranca */
static u32 fw_mirado;			/* el tic en que se miró la última vez si ya está */
static int arranca(void);
static int fw_intel_esta(void);

static void estado_fw(struct w_fw_ui *s)
{
	const char *const *n = cond && cond->busca == iwl_busca ? iwl_nombres_fw() : NULL;

	/* (si alguien lo ha copiado ya, el botón no sale aunque aún no se haya
	 * vuelto a mirar: la vuelta lo pondrá en marcha) */
	if (fw_falta && !listo && fw_intel_esta())
		fw_llena_estado(s, FWS_NADA, n ? n[0] : NULL, nombre_tarjeta);
	else
		fw_llena_estado(s, fw_falta && !listo ? FWS_FALTA : fw_no_arranca && !listo ? FWS_NO_ARRANCA : FWS_NADA, n ? n[0] : NULL, nombre_tarjeta);
}

static void reintenta_fw(const char *por)
{
	hl_log(2, "---- el firmware de la Wi-Fi de Intel (%s): otra vez a por la tarjeta ----\n", por);
	cada_linea = 1;
	if (arranca() == 0) {
		w80211_barrer();
		if (con_red)
			ponerse_en_red();	/* (ahora con la MAC) */
		avisa("La Wi-Fi de Intel ya tiene su firmware: buscando redes.");
		hl_log(2, "La Wi-Fi de Intel, en marcha con su firmware (sin reiniciar)\n");
	}
	cada_linea = 0;
	vuelca_registro();
}

static void atiende(struct pedido *p, u8 *d)
{
	switch (p->cab[0]) {
	case AVISO_ACABO:
		return;
	case WO_ESTADO: {
		struct w_estado_ui s;
		estado_ui(&s);
		contesta(p, 0, 0, &s, sizeof s);
		return;
	}
	case WO_BUSCAR:
		if (listo && !w80211_barriendo())
			w80211_barrer();
		contesta(p, listo ? 0 : W_R_SIN_RADIO, 0, NULL, 0);
		return;
	case WO_REDES: {
		struct w_red *l;
		struct w_red_ui *u = (struct w_red_ui *)resp_b;
		struct w_info i;
		int n = listo ? w80211_redes(&l) : 0, k, m = 0;
		memset(&i, 0, sizeof i);
		if (listo)
			w80211_estado(&i);
		for (k = 0; k < n && (m + 1) * (int)sizeof(*u) <= (int)sizeof resp_b; k++) {
			struct recordada *r = busca_rec(l[k].ssid, l[k].ssid_n);
			int j, ya = 0;
			/* (recordada solo si es con la misma seguridad: una abierta con
			 * el nombre de una WPA2 recordada sale aparte, sin candado) */
			if (r && (r->abierta != (l[k].seguridad == W_SEG_ABIERTA)))
				r = NULL;
			/* una red con varios puntos de acceso: una vez, con el que mejor
			 * se oye; pero por el nombre Y la seguridad */
			for (j = 0; j < m; j++)
				if (u[j].ssid_n == l[k].ssid_n && memcmp(u[j].ssid, l[k].ssid, l[k].ssid_n) == 0 && u[j].seguridad == l[k].seguridad) {
					ya = 1;
					if (l[k].senal > u[j].senal) {
						u[j].senal = l[k].senal;
						u[j].canal = l[k].canal;
						memcpy(u[j].bssid, l[k].bssid, 6);
					}
				}
			if (ya)
				continue;
			memset(&u[m], 0, sizeof u[m]);
			u[m].canal = l[k].canal;
			u[m].senal = l[k].senal;
			u[m].seguridad = l[k].seguridad;
			u[m].ssid_n = l[k].ssid_n;
			memcpy(u[m].ssid, l[k].ssid, 32);
			memcpy(u[m].bssid, l[k].bssid, 6);
			if (r)
				u[m].marcas |= WR_RECORDADA | (r->autom ? WR_AUTO : 0);
			if (i.estado == W_CONECTADO && i.ssid_n == l[k].ssid_n && memcmp(i.ssid, l[k].ssid, i.ssid_n) == 0 && i.seguridad == l[k].seguridad)
				u[m].marcas |= WR_CONECTADA;
			m++;
		}
		/* la de más señal, arriba */
		for (k = 1; k < m; k++) {
			struct w_red_ui t = u[k];
			int j = k - 1;
			while (j >= 0 && u[j].senal < t.senal) {
				u[j + 1] = u[j];
				j--;
			}
			u[j + 1] = t;
		}
		contesta(p, m, 0, u, m * sizeof(*u));
		return;
	}
	case WO_CONECTAR:
		contesta(p, conectar(p, d), 0, NULL, 0);
		memset(d, 0, p->largo);
		return;
	case WO_DESCONECTAR:
		calculando = 0;
		if (listo)
			w80211_desconectar();
		a_mano = 1;
		c_nueva = 0;
		avisa("Desconectado.");
		hl_log(2, "Desconectado (a mano)\n");
		contesta(p, 0, 0, NULL, 0);
		return;
	case WO_OLVIDAR: {
		struct w_info i;
		u32 n = p->largo > 32 ? 32 : p->largo;
		if (listo) {
			w80211_estado(&i);
			if (i.ssid_n == n && memcmp(i.ssid, d, n) == 0) {
				w80211_desconectar();
				a_mano = 1;
			}
		}
		olvida(d, n);
		avisa("Red olvidada.");
		contesta(p, 0, 0, NULL, 0);
		return;
	}
	case WO_AUTO: {
		u32 n = p->largo > 32 ? 32 : p->largo;
		struct recordada *r = busca_rec(d, n);
		if (r) {
			r->autom = p->cab[1] & 1;
			guarda_recordadas();
		}
		if (c_ssid_n == n && memcmp(c_ssid, d, n) == 0)
			c_autom = p->cab[1] & 1;
		contesta(p, r ? 0 : 1, 0, NULL, 0);
		return;
	}
	case WO_SIMCORTE:
		/* (CORTES) las pruebas: el punto de acceso de mentira desaparece unos segundos */
		/* (cab[2]: 1, DHCP da desde ya 192.168.77.11; 2, otra vez la .10;
		 * con 0 s, no desaparece: solo eso) */
		if (!simulada || p->cab[1] > 600 || p->cab[2] > 2 || (p->cab[1] == 0 && p->cab[2] == 0)) {
			contesta(p, 0xFFFFFFF9u, 0, NULL, 0);
			return;
		}
		if (p->cab[2])
			sim_ip_otra = p->cab[2] == 1;
		if (p->cab[1]) {
			sim_ausente = 1;
			sim_vuelve = hl_pentium_tics() + p->cab[1] * hz;
		}
		hl_log(2, "SIM: el punto de acceso desaparece %u s; DHCP da la 192.168.77.%u\n", p->cab[1], sim_ip_otra ? 11 : 10);
		contesta(p, 0, 0, NULL, 0);
		return;
	case WO_FW_ESTADO:
	case WO_FW_REINTENTA: {
		struct w_fw_ui s;
		if (p->cab[0] == WO_FW_REINTENTA && fw_falta && !listo && fw_intel_esta())
			reintenta_fw("lo pide la ventana");
		estado_fw(&s);
		contesta(p, 0, 0, &s, sizeof s);
		return;
	}
	case WO_FW_EMPIEZA: {
		const char *const *n = cond && cond->busca == iwl_busca ? iwl_nombres_fw() : NULL;
		/* (solo lo que pide la tarjeta que hay: el primero de sus nombres) */
		if (p->cab[1] == FWC_UCODE && (!fw_falta || listo || !n))
			contesta(p, FWE_NO_HACE_FALTA, 0, NULL, 0);
		else
			contesta(p, fw_empieza(p->tarea, p->cab[1], p->cab[2], n ? n[0] : NULL), 0, NULL, 0);
		return;
	}
	case WO_FW_TROZO:
		contesta(p, fw_trozo(p->tarea, p->cab[1], d, p->largo), 0, NULL, 0);
		return;
	case WO_FW_ACABA:
		contesta(p, fw_acaba(p->tarea), 0, NULL, 0);
		return;
	case WO_FW_CANCELA:
		fw_cancela(p->tarea);
		contesta(p, 0, 0, NULL, 0);
		return;
	case WO_REGISTRO: {
		/* lo que queda por volcar va antes a WIFI.LOG; aquí, el resumen */
		struct w_estado_ui s;
		int n;
		estado_ui(&s);
		n = snprintf((char *)resp_b, sizeof resp_b,
			     "WIFI.BIN %s: %s; radio %s; estado %u, fallo %u, red «%s», canal %u, señal %d dBm; "
			     "enviadas %u, recibidas %u, reconexiones %u, perdidas (cola) %u; registro en %sWIFI.LOG\r\n",
			     VERSION, nombre_tarjeta, listo ? "en marcha" : "PARADA", s.estado, s.fallo, s.ssid, s.canal, s.senal,
			     s.tx, s.rx, s.reconexiones, perdidas, carpeta);
		vuelca_registro();
		{
			static char t437[sizeof resp_b];
			a437(t437, (char *)resp_b, sizeof t437);
			n = strlen(t437);
			contesta(p, n, 0, t437, n);
		}
		return;
	}
	}
	contesta(p, 0xFFFFFFF9u, 0, NULL, 0);
}

/* ============================================== buscar y encender la tarjeta */
static void busca_aparato(void)
{
	int bus, df, i;
	const char *m_intel = NULL;

	for (bus = 0; bus < 256; bus++)
		for (df = 0; df < 256; df++) {
			u32 id = hl_pci_lee(bus, df, 0);
			if (id == 0xffffffff || (id & 0xffff) == 0xffff) {
				if (!(df & 7))
					df += 7;
				continue;
			}
			if ((id & 0xffff) == 0x14e4)
				for (i = 0; ids_brcm[i]; i++)
					if ((id >> 16) == ids_brcm[i])
						goto hallado;
			if ((id & 0xffff) == 0x168c)
				for (i = 0; ids_ath[i]; i++)
					if ((id >> 16) == ids_ath[i])
						goto hallado;
			if (iwl_reconoce(id, &m_intel) >= 0)		/* (INTEL) */
				goto hallado;
			if ((hl_pci_lee(bus, df, 8) >> 24) == 0x02)
				hl_log(2, "PCI %02x:%02x.%d: %04X:%04X (red; clase %06X)\n", bus, df >> 3, df & 7,
				       id & 0xffff, id >> 16, hl_pci_lee(bus, df, 8) >> 8);
			if (!(df & 7) && !(hl_pci_lee(bus, df, 0x0c) & 0x800000))
				df += 7;
			continue;
hallado:
			aparato = (bus << 16) | (df << 8);
			/* (SIN-ADMIN) su nombre ya (si no se monta, la ventana dice cuál) */
			snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "%s %04X:%04X",
				 (id & 0xffff) == 0x14e4 ? "Broadcom" : (id & 0xffff) == 0x168c ? "Atheros" : "Intel",
				 id & 0xffff, id >> 16);
			/* (INTEL, el Dell Chromebook 11 3120) de las Intel que se llevan,
			 * su modelo: si falta su firmware, la ventana dice de cuál */
			if ((id & 0xffff) == 0x8086 && m_intel && iwl_reconoce(id, NULL) == 0)
				snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "%s", m_intel);
			return;
		}
}

/* ¿ha dejado el firmware la protección de DMA de Intel (VT-d) cerrada? (como
 * mira_vtd de wifi/nucleo/nucleo.c: solo mira) */
static void mira_vtd(void)
{
	u32 id = hl_pci_lee(0, 0, 0), mch, *m, *u, bar, i;
	static const u16 donde[2] = { 0x5400, 0x5410 };

	if ((id & 0xffff) != 0x8086 || (hl_pci_lee(0, 0, 8) >> 16) != 0x0600)
		return;
	mch = hl_pci_lee(0, 0, 0x48);
	if (hl_pci_lee(0, 0, 0x4c) || !(mch & 1) || (mch & 0x7ffe) || (mch & ~0x7fffu) < 0x100000)
		return;
	m = hl_mapea(mch & ~0x7fffu, 0x8000);
	if ((u8 *)m == basura)
		return;
	for (i = 0; i < 2; i++) {
		bar = m[donde[i] / 4];
		if (!(bar & 1) || m[donde[i] / 4 + 1] || (bar & ~0xfffu) < 0x100000)
			continue;
		u = hl_mapea(bar & ~0xfffu, 0x1000);
		if ((u8 *)u == basura || u[0] < 0x10 || u[0] > 0x7f || u[2] == 0xffffffff || !(u[2] & 0x1f00))
			continue;
		hl_log(2, "VT-d: unidad %s en %08X: traducción de DMA %s\n", i ? "de los aparatos" : "de la gráfica",
		       bar & ~0xfffu, (u[0x1c / 4] & 0x80000000) ? "ENCENDIDA" : "apagada");
		if (i && (u[0x1c / 4] & 0x80000000))
			hl_log(0, "VT-d: el firmware ha dejado cerrada la DMA: la tarjeta no podrá recibir ni enviar\n");
	}
}

static int carga_fw(int i, const char *archivo, const char *nombre)
{
	char r[40];
	u32 m, n, l;
	u8 *b;

	ruta(r, archivo);
	m = sc(SC_ABRIR, (u32)r, 0, 0);
	if (ES_ERROR(m)) {
		hl_log(1, "No está %s (el microcódigo de las Broadcom)\n", r);
		return -1;
	}
	l = sc(SC_LARGO, m, 0, 0);
	/* (AUDITORÍA 0.8.29, AP3-2) con tope, como el de las Intel y el de las Realtek:
	 * con un largo de FFFFFFF0h o más, «l + 16» daba la vuelta (un búfer de nada y
	 * se leía encima). El microcódigo es de 96 K y su cabecera de 180 octetos: de
	 * 16 octetos a 1 MB (y un error de SC_LARGO, también fuera) */
	if (l < 16 || l > 1024 * 1024) {
		sc(SC_CERRAR, m, 0, 0);
		hl_log(0, "%s: %u octetos no es un microcódigo de las Broadcom: no se usa\n", r, l);
		return -1;
	}
	b = hl_malloc(l + 16);
	n = b ? sc(SC_LEER, m, (u32)b, l) : 0;
	sc(SC_CERRAR, m, 0, 0);
	if (!b || n != l) {
		hl_log(0, "No se puede leer %s\n", r);
		return -1;
	}
	hl_fw_pon(i, nombre, b, l);
	hl_log(2, "%s: %u octetos\n", r, l);
	return 0;
}

/* (INTEL) el firmware de las Intel: no es libre y no va con el sistema (ni en
 * el repositorio ni en la memoria USB). (0.8.10, el ASUS GL553VD: el aviso
 * decía \FIRMWARE y la tabla \HISPA\FIRMWARE) Se busca, por este orden, en
 * X:\FIRMWARE (la memoria USB), \FIRMWARE y \HISPA\FIRMWARE de la unidad
 * del sistema, C:\FIRMWARE y C:\HISPA\FIRMWARE, con el nombre de
 * linux-firmware (su nombre largo de VFAT), el primero que haya de los que
 * dice radio_iwl.c para esta tarjeta; y si no, cualquier .UCO de esas
 * carpetas (la memoria copiada sin nombres largos: IWLWIF~1.UCO) que lleve
 * la cabecera TLV de iwlwifi. Se queda en el montón (es memoria de DMA: las
 * secciones se cargan desde ahí). */
#define SC_ENTRADA 12		/* EBX manejador de una carpeta, ECX struct entrada -> 1 si hay otra */
struct entrada_fat {
	char nombre[13];
	u8 atributos;
	u16 reservado;
	u32 tam;
	u16 fecha, hora;
	u32 cluster, libre;
};
/* (0.8.29, S1 de Claude 1) «\FIRMWARE» y «\HISPA\FIRMWARE», con la letra de
 * la unidad del sistema (pon_letra_fw): sin letra eran los de la de trabajo */
static char fw_raiz[16] = "\\FIRMWARE", fw_hispa[24] = "\\HISPA\\FIRMWARE";
/* (0.8.29, al integrar) las listas se hacen en pon_letra_fw sin repetidas:
 * con el sistema en C: (lo de casi siempre), «\FIRMWARE» ya es C:\FIRMWARE y
 * se buscaba (y se decía en el aviso) dos veces; con el sistema en X: (la
 * memoria de arranque sin instalar), lo mismo con X:\FIRMWARE */
static const char *carpetas_todas[6] = { "X:\\FIRMWARE", fw_raiz, fw_hispa, "C:\\FIRMWARE", "C:\\HISPA\\FIRMWARE", NULL };
/* (auditoría 02/12/2026; como SB-4/F23 de Hispa-64) con cuentas de usuario,
 * solo las carpetas del sistema: el firmware lo lee y lo analiza este
 * servicio, con DMA (la Intel), y X:\FIRMWARE, \FIRMWARE y C:\FIRMWARE los
 * puede escribir cualquiera (o venir en una memoria USB) */
static const char *carpetas_sistema[3] = { fw_hispa, "C:\\HISPA\\FIRMWARE", NULL };
static const char *const *carpetas_fw = carpetas_todas;

/* d := las de «todas» (hasta su NULL), sin las que ya estén antes (sin
 * mirar mayúsculas: «c:\FIRMWARE» y «C:\FIRMWARE» son la misma). d cabe
 * siempre: tiene sitio para todas */
static int misma_carpeta(const char *a, const char *b)
{
	for (; *a && *b; a++, b++)
		if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != (*b >= 'a' && *b <= 'z' ? *b - 32 : *b))
			return 0;
	return *a == *b;
}

static void sin_repetidas(const char **d, const char *const *todas)
{
	int i, j, n = 0;

	for (i = 0; todas[i]; i++) {
		for (j = 0; j < n && !misma_carpeta(d[j], todas[i]); j++)
			;
		if (j == n)
			d[n++] = todas[i];
	}
	d[n] = NULL;
}

static void pon_letra_fw(void)
{
	snprintf(fw_raiz, sizeof fw_raiz, "%c:\\FIRMWARE", hl_letra_sistema());
	snprintf(fw_hispa, sizeof fw_hispa, "%c:\\HISPA\\FIRMWARE", hl_letra_sistema());
	sin_repetidas(carpetas_todas, (const char *[]){ "X:\\FIRMWARE", fw_raiz, fw_hispa, "C:\\FIRMWARE", "C:\\HISPA\\FIRMWARE", NULL });
	sin_repetidas(carpetas_sistema, (const char *[]){ fw_hispa, "C:\\HISPA\\FIRMWARE", NULL });
}

/* (auditoría 03/12/2026) ¿hay (o hubo) cuentas? Se mira en la LISTA de
 * \HISPA: abrir \HISPA\USUARIOS.TXT no vale, porque la zona protegida se
 * lo deniega a todos (también a este servicio) aunque exista, y así SB-4 no
 * se aplicaba nunca. Como BT.BIN (3b0bc15d de Claude 2). USUARIOS.TXT, .NUE,
 * .LOG o .ROT: las mismas señales de «hubo cuentas» que Cuentas */
static int hay_cuentas_en_hispa(void)
{
	struct entrada_fat e;
	char h[12];
	u32 m;
	int hay = 0, j;

	snprintf(h, sizeof h, "%c:\\HISPA", hl_letra_sistema());	/* (0.8.29, S1) la del sistema */
	m = sc(SC_ABRIR, (u32)h, 0, 0);

	if (ES_ERROR(m))
		return 0;
	while (!hay && sc(SC_ENTRADA, m, (u32)&e, 0) == 1) {
		e.nombre[12] = 0;
		for (j = 0; e.nombre[j]; j++)
			if (e.nombre[j] >= 'a' && e.nombre[j] <= 'z')
				e.nombre[j] -= 32;
		if (!strcmp(e.nombre, "USUARIOS.TXT") || !strcmp(e.nombre, "USUARIOS.NUE") ||
		    !strcmp(e.nombre, "USUARIOS.LOG") || !strcmp(e.nombre, "USUARIOS.ROT"))
			hay = 1;
	}
	sc(SC_CERRAR, m, 0, 0);
	return hay;
}

static void elige_carpetas_fw(void)
{
	pon_letra_fw();
	carpetas_fw = hay_cuentas_en_hispa() ? carpetas_sistema : carpetas_todas;
	hl_log(2, "Firmware: %s\n", carpetas_fw == carpetas_sistema ? "con cuentas, solo las carpetas del sistema (\\HISPA\\FIRMWARE)" : "sin cuentas, también X:\\FIRMWARE y \\FIRMWARE");
}

/* lee el firmware de «r»: 1 si vale y ya está puesto; 0 si no está; -1 si falla */
static int prueba_fw(const char *r, const char *nombre, int con_cabecera)
{
	u32 m, n, l;
	u8 *b;

	m = sc(SC_ABRIR, (u32)r, 0, 0);
	if (ES_ERROR(m))
		return 0;
	l = sc(SC_LARGO, m, 0, 0);
	if (l < 1024 || l > 4u * 1024 * 1024) {
		sc(SC_CERRAR, m, 0, 0);
		hl_log(0, "%s: %u octetos no parece un firmware de Intel\n", r, l);
		return 0;
	}
	b = hl_malloc(l + 16);
	n = b ? sc(SC_LEER, m, (u32)b, l) : 0;
	sc(SC_CERRAR, m, 0, 0);
	if (!b || n != l) {
		hl_log(0, "No se puede leer %s (%u octetos; ¿cabe en la memoria de la tarjeta?)\n", r, l);
		return -1;
	}
	/* la cabecera TLV de iwlwifi: 0 y «IWL\n» */
	if (con_cabecera && !(b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0 && b[4] == 'I' && b[5] == 'W' && b[6] == 'L' && b[7] == '\n')) {
		hl_log(0, "%s: no lleva la cabecera de un firmware de iwlwifi\n", r);
		return 0;
	}
	hl_log(2, "Firmware de Intel: %s, %u octetos\n", r, l);
	/* (F-2) la huella, en WIFI.LOG. «nombre» es el del MODELO (el que pide la
	 * tarjeta), no el del archivo: con el nombre corto del plan B
	 * (IWLWIFI.UCO) carga_fw_intel pasa nombres[0], y así se encuentra en la lista */
	fw_apunta_huella(nombre, b, l);
	return iwl_pon_fw(b, l, nombre) == 0 ? 1 : -1;
}

static int carga_fw_intel(void)
{
	const char *const *nombres = iwl_nombres_fw();
	char r[112];
	struct entrada_fat e;
	u32 m;
	int i, k, v, j;
	elige_carpetas_fw();
	fw_falta = fw_no_arranca = 0;		/* (FW-DESCARGA) */

	for (i = 0; nombres && nombres[i]; i++)
		for (k = 0; carpetas_fw[k]; k++) {
			snprintf(r, sizeof r, "%s\\%s", carpetas_fw[k], nombres[i]);
			v = prueba_fw(r, nombres[i], 0);
			if (v) {
				if (v < 0) {
					avisa("El firmware de la Wi-Fi de Intel (%s) no vale o no se lee: mire WIFI.LOG.", nombres[i]);
					fw_no_arranca = 1;
				}
				return v > 0 ? 0 : -1;
			}
		}
	/* sin el nombre largo: cualquier .UCO con la cabecera de iwlwifi */
	for (k = 0; nombres && nombres[0] && carpetas_fw[k]; k++) {
		m = sc(SC_ABRIR, (u32)carpetas_fw[k], 0, 0);
		if (ES_ERROR(m))
			continue;
		while (sc(SC_ENTRADA, m, (u32)&e, 0) == 1) {
			e.nombre[12] = 0;
			j = strlen(e.nombre);
			if (j < 5 || (e.atributos & 0x18) || e.nombre[j - 4] != '.' || (e.nombre[j - 3] | 0x20) != 'u' || (e.nombre[j - 2] | 0x20) != 'c' || (e.nombre[j - 1] | 0x20) != 'o')
				continue;
			snprintf(r, sizeof r, "%s\\%s", carpetas_fw[k], e.nombre);
			v = prueba_fw(r, nombres[0], 1);
			if (v) {
				sc(SC_CERRAR, m, 0, 0);
				if (v < 0) {
					avisa("El firmware de la Wi-Fi de Intel (%s) no vale o no se lee: mire WIFI.LOG.", e.nombre);
					fw_no_arranca = 1;
				}
				return v > 0 ? 0 : -1;
			}
		}
		sc(SC_CERRAR, m, 0, 0);
	}
	/* (el Dell Chromebook 11 3120: se vivió como «no ha detectado Wi-Fi») lo
	 * que pasa, a la vista en la ventana del Wi-Fi, no solo en WIFI.LOG */
	/* (FW-DESCARGA) y la ventana del Wi-Fi saca el botón «Descargar el
	 * firmware de la Wi-Fi» (si es de los de la lista de firmware.c) */
	fw_falta = 1;
	fw_mirado = hl_pentium_tics();
	if (nombres && nombres[0] && fw_conocido(nombres[0]))
		avisa("Falta el firmware de la Wi-Fi de Intel (%s): pulse «Descargar el firmware».", nombres[0]);
	else
		avisa("Falta el firmware de la Wi-Fi de Intel: %s en \\FIRMWARE (mire WIFI.LOG).", nombres && nombres[0] ? nombres[0] : "?");
	hl_log(0, "FALTA EL FIRMWARE de la tarjeta %s. Es de Intel (no es libre: no va con Hispa-DOS).\n", nombre_tarjeta);
	{
		static char t[400];
		int q = 0;

		for (i = 0; nombres && nombres[i] && q < 300; i++)
			q += snprintf(t + q, sizeof t - q, " %s", nombres[i]);
		hl_log(0, "  Se ha buscado con estos nombres (el primero que haya):%s\n", t);
		q = 0;
		for (k = 0; carpetas_fw[k] && q < 300; k++)
			q += snprintf(t + q, sizeof t - q, " %s", carpetas_fw[k]);
		hl_log(0, "  en estas carpetas, por orden (y cualquier .UCO de iwlwifi en ellas):%s\n", t);
	}
	hl_log(0, "  (\\FIRMWARE y \\HISPA\\FIRMWARE, en la unidad del sistema). Póngalo en X:\\FIRMWARE\\%s de la memoria USB.\n", nombres && nombres[0] ? nombres[0] : "?");
	hl_log(0, "  Se baja de linux-firmware: https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/intel/iwlwifi\n");
	hl_log(0, "  (O con la ventana del Wi-Fi: «Descargar el firmware de la Wi-Fi», que lo baja de kernel.org si usted acepta la licencia de Intel.)\n");
	return -1;
}

/* (FW-DESCARGA) ¿está ya alguno de los .ucode de esta tarjeta (con su nombre
 * largo, o un .UCO cualquiera) en las carpetas donde se busca? Solo mira si
 * está: lo que vale lo dice carga_fw_intel */
static int fw_intel_esta(void)
{
	const char *const *nombres = iwl_nombres_fw();
	char r[112];
	struct entrada_fat e;
	u32 m;
	int i, k, j, hay = 0;

	for (i = 0; nombres && nombres[i] && !hay; i++)
		for (k = 0; carpetas_fw[k] && !hay; k++) {
			snprintf(r, sizeof r, "%s\\%s", carpetas_fw[k], nombres[i]);
			m = sc(SC_ABRIR, (u32)r, 0, 0);
			if (!ES_ERROR(m)) {
				sc(SC_CERRAR, m, 0, 0);
				hay = 1;
			}
		}
	for (k = 0; carpetas_fw[k] && !hay; k++) {
		m = sc(SC_ABRIR, (u32)carpetas_fw[k], 0, 0);
		if (ES_ERROR(m))
			continue;
		while (!hay && sc(SC_ENTRADA, m, (u32)&e, 0) == 1) {
			e.nombre[12] = 0;
			j = strlen(e.nombre);
			if (j >= 5 && !(e.atributos & 0x18) && e.nombre[j - 4] == '.' && (e.nombre[j - 3] | 0x20) == 'u' && (e.nombre[j - 2] | 0x20) == 'c' && (e.nombre[j - 1] | 0x20) == 'o')
				hay = 1;
		}
		sc(SC_CERRAR, m, 0, 0);
	}
	return hay;
}

/* (RTL8723BS) el firmware de la Realtek: rtl8723bs_nic.bin de linux-firmware
 * (rtlwifi/; allí es un enlace a rtl8723bu_nic.bin); no va con el sistema
 * (su licencia deja repartirlo, pero va aparte). Se busca en las mismas
 * carpetas que el de Intel; sin el nombre largo, cualquier .BIN de ellas que
 * lleve la cabecera de la 8723B (53xxh). Se lee una vez (se queda en el
 * montón). */
static int fw_rtl_hecho;
static int prueba_fw_rtl(const char *r)
{
	u32 m, n, l;
	u8 *b;

	m = sc(SC_ABRIR, (u32)r, 0, 0);
	if (ES_ERROR(m))
		return 0;
	l = sc(SC_LARGO, m, 0, 0);
	if (l < 1024 || l > 0x8000) {
		sc(SC_CERRAR, m, 0, 0);
		return 0;
	}
	b = hl_malloc(l + 16);
	n = b ? sc(SC_LEER, m, (u32)b, l) : 0;
	sc(SC_CERRAR, m, 0, 0);
	if (!b || n != l) {
		hl_log(0, "No se puede leer %s\n", r);
		return -1;
	}
	if (!rtl_es_fw(b, l)) {
		hl_free(b);
		return 0;
	}
	hl_log(2, "Firmware de la Realtek: %s, %u octetos (versión %u.%u)\n", r, l, b[4] | (b[5] << 8), b[6] | (b[7] << 8));
	return rtl_pon_fw(b, l, r) == 0 ? 1 : -1;
}

static int carga_fw_rtl(void)
{
	const char *const *nombres = rtl_nombres_fw();
	char r[112];
	struct entrada_fat e;
	u32 m;
	int i, k, v, j;
	elige_carpetas_fw();

	if (fw_rtl_hecho)
		return 0;
	for (i = 0; nombres && nombres[i]; i++)
		for (k = 0; carpetas_fw[k]; k++) {
			snprintf(r, sizeof r, "%s\\%s", carpetas_fw[k], nombres[i]);
			v = prueba_fw_rtl(r);
			if (v) {
				fw_rtl_hecho = v > 0;
				return v > 0 ? 0 : -1;
			}
		}
	for (k = 0; carpetas_fw[k]; k++) {
		m = sc(SC_ABRIR, (u32)carpetas_fw[k], 0, 0);
		if (ES_ERROR(m))
			continue;
		while (sc(SC_ENTRADA, m, (u32)&e, 0) == 1) {
			e.nombre[12] = 0;
			j = strlen(e.nombre);
			if (j < 5 || (e.atributos & 0x18) || e.nombre[j - 4] != '.' || (e.nombre[j - 3] | 0x20) != 'b' ||
			    (e.nombre[j - 2] | 0x20) != 'i' || (e.nombre[j - 1] | 0x20) != 'n')
				continue;
			snprintf(r, sizeof r, "%s\\%s", carpetas_fw[k], e.nombre);
			v = prueba_fw_rtl(r);
			if (v) {
				sc(SC_CERRAR, m, 0, 0);
				fw_rtl_hecho = v > 0;
				return v > 0 ? 0 : -1;
			}
		}
		sc(SC_CERRAR, m, 0, 0);
	}
	hl_log(0, "FALTA EL FIRMWARE de la Realtek RTL8723BS (rtl8723bs_nic.bin: es de Realtek; no va con Hispa-DOS).\n");
	{
		static char t[300];
		int q = 0;

		for (k = 0; carpetas_fw[k] && q < 250; k++)
			q += snprintf(t + q, sizeof t - q, " %s", carpetas_fw[k]);
		hl_log(0, "  Se ha buscado rtl8723bs_nic.bin (y cualquier .BIN con su cabecera) en:%s\n", t);
	}
	hl_log(0, "  Póngalo en X:\\FIRMWARE\\rtl8723bs_nic.bin de la memoria USB. Se baja de linux-firmware:\n");
	hl_log(0, "  https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/tree/rtlwifi (rtl8723bu_nic.bin, con el nombre rtl8723bs_nic.bin)\n");
	return -1;
}

static int arranca_fin(void);
static int arranca(void)
{
	u32 r, t, u, pk;
	int k, e = 1;

	r = hl_tiempo_inicia();
	if ((int)r < 0) {
		hl_log(0, "este procesador no tiene contador de tiempo (TSC) (%d)\n", (int)r);
		return -1;
	}
	hl_log(2, "Procesador: %u MHz (TSC)\n", hl_tsc_khz() / 1000);
	if (simulada) {
		hl_log(2, "RADIO SIMULADA: red «%s», canal 6 (para probar sin la tarjeta)\n", "HispaPrueba");
		sim_configura("HispaPrueba", "clave de prueba", 6);
		/* el punto de acceso de mentira renueva las claves cada pocos
		 * segundos (los de verdad, cada hora o cada día): así todas las
		 * pruebas con él pasan por las renovaciones */
		sim_renovar_pares_cada = 6000;
		sim_renovar_grupo_cada = 9000;
		hl_log(2, "RADIO SIMULADA: renueva la clave por pares cada 6 s y la de grupo cada 9 s\n");
		la_radio = sim_radio();
		strcpy(nombre_tarjeta, "Wi-Fi simulada (pruebas)");
		w80211_inicia(la_radio);
		listo = 1;
		return 0;
	}
#ifdef CHIP_SIMULADO
	hl_log(2, "NÚCLEO DE PRUEBAS: tarjeta %s simulada, red «HispaPrueba» en el canal 6\n", tsim_4313 ? "BCM4313" : "BCM43224");
	sim_configura("HispaPrueba", "clave de prueba", 6);
	sim_renovar_pares_cada = 6000;	/* (como la radio simulada) */
	sim_renovar_grupo_cada = 9000;
	ap_sim = sim_radio();
	tarjeta_sim_monta(ap_sim);
	{
		/* (HPRADIO) \WIFISIM.TXT «RFKILL=n»: la tarjeta de mentira, con la
		 * patilla W_DISABLE# activa durante las n primeras miradas */
		char t[64];
		int n = hl_lee_texto("\\WIFISIM.TXT", t, sizeof t);
		if (n > 7 && !memcmp(t, "RFKILL=", 7)) {
			tsim_rfd = 0;
			for (n = 7; t[n] >= '0' && t[n] <= '9'; n++)
				tsim_rfd = tsim_rfd * 10 + t[n] - '0';
			hl_log(2, "NÚCLEO DE PRUEBAS: la patilla W_DISABLE# de la tarjeta, activa (radio APAGADA) las %d primeras miradas\n", tsim_rfd);
		}
	}
#endif
#ifdef RTL_SIMULADO
	hl_log(2, "NÚCLEO DE PRUEBAS: Realtek RTL8723BS por SDIO simulada, red «HispaPrueba» en el canal 6\n");
	sim_configura("HispaPrueba", "clave de prueba", 6);
	sim_renovar_pares_cada = 6000;
	sim_renovar_grupo_cada = 9000;
	ap_sim = sim_radio();
	rtl_plat_prueba = rtl_sim_monta(ap_sim, espera_sim, ms_sim);
#endif
	busca_aparato();
	mira_vtd();
	for (k = 0; k < (int)ARRAY_SIZE(conductores) && e == 1; k++) {
		e = conductores[k].busca();
		if (e == 0)
			cond = &conductores[k];
	}
	if (e == 0 && cond->busca == rtl_busca) {	/* (RTL8723BS) */
		hay_sdio = 1;
		strcpy(nombre_tarjeta, "Realtek RTL8723BS (SDIO)");
	}
	/* (RTL8723BS) en una tableta Bay Trail sin la controladora del SDIO a la
	 * vista: ACPI.BIN puede aprenderla en este mismo arranque (\SDIO.TXT) */
	rtl_otra_vez = e == 1 && (hl_pci_lee(0, 0, 0) == 0x0F008086 || hl_pci_lee(0, 0, 0) == 0x22808086);
	vuelca_registro();
	if (e == 1) {
		hl_log(0, "no hay ninguna tarjeta Wi-Fi de las admitidas:\n");
		for (k = 0; k < (int)ARRAY_SIZE(conductores); k++)
			hl_log(0, "  %s\n", conductores[k].familia);
		return -1;
	}
	if (e < 0) {
		/* (INTEL) reconocida, pero de las que aún no se llevan (o sin
		 * dirección de la BIOS): que la ventana lo diga */
		if (k > 0 && conductores[k - 1].busca == iwl_busca)
			avisa("La tarjeta %s aún no se sabe llevar: lo que es, en WIFI.LOG.", nombre_tarjeta);
		return -1;
	}
	hl_log(2, "Se usa la radio de las %s\n", cond->familia);
	hl_log(2, "PASO 1 de 3 hecho: tarjeta encontrada. Sigue el 2: despertarla, leer sus datos de fábrica y montar el controlador\n");
	vuelca_registro();
	if (cond->busca == brcm_busca) {
		carga_fw(0, "BCM43XX.FW", "brcm/bcm43xx-0.fw");
		carga_fw(1, "BCM43XXH.FW", "brcm/bcm43xx_hdr-0.fw");
	}
	if (cond->busca == iwl_busca && carga_fw_intel() < 0)		/* (INTEL) */
		return -1;
	if (cond->busca == rtl_busca && carga_fw_rtl() < 0)		/* (RTL8723BS) */
		return -1;
	e = cond->monta(&la_radio);
	if (cond->busca == rtl_busca && e == -2)
		rtl_otra_vez = 1;	/* (RTL8723BS) el chip apagado: ACPI.BIN puede encenderlo */
	hl_monton_info(&t, &u, &pk);
	if (e) {
		hl_log(0, "PASO 2 de 3: el controlador no se ha podido montar (%d)\n", e);
		if (cond->busca == iwl_busca)		/* (INTEL) */
			avisa("La Wi-Fi de Intel no arranca con su firmware: mande WIFI.LOG para arreglarlo.");
		return -1;
	}
	hl_log(2, "PASO 2 de 3 hecho: controlador montado (montón: %u KB). Sigue el 3: encender la radio\n", u >> 10);
	vuelca_registro();
	e = cond->enciende();
	if (e == -10 && cond->apagada) {
		/* (HPRADIO) apagada por la patilla: el controlador se queda
		 * montado, esperando a la tecla (o a que ACPI.BIN la encienda) */
		hl_log(0, "PASO 3 de 3: la radio está apagada por la patilla W_DISABLE# de la tarjeta (%d)\n", e);
		hl_log(2, "Lo que se intenta: (1) en los HP, ACPI.BIN pide a la BIOS que encienda el Wi-Fi (WMI de HP, consulta 1Bh, como hp-wmi de Linux; "
			  "lo que haya contestado sale aquí debajo, «HP:»); (2) se mira la patilla cada segundo: al pulsar la tecla del Wi-Fi "
			  "(o mover el interruptor), la radio se enciende sola, sin reiniciar\n");
		hl_log(2, "(En los HP: con un cable de red enchufado y «LAN/WLAN Switching» en la BIOS, la BIOS apaga el Wi-Fi mientras haya cable)\n");
		rf_espera = 1;
		rf_desde = rf_mirada = hl_pentium_tics();
		rf_dicho = 0;
		return -2;
	}
	if (e < 0) {
		hl_log(0, "PASO 3 de 3: la radio no se enciende (%d)\n", e);
		return -1;
	}
	return arranca_fin();
}

/* (HPRADIO) lo que queda al encenderse la radio (también cuando se enciende
 * después, al soltarla la patilla) */
static int arranca_fin(void)
{
	u32 t, u, pk;

	if (la_radio->nombre)
		snprintf(nombre_tarjeta, sizeof nombre_tarjeta, "%s", la_radio->nombre);
#ifdef CHIP_SIMULADO
	canal_real = la_radio->canal; la_radio->canal = canal_sim;
	sondear_real = la_radio->sondear; la_radio->sondear = sondear_sim;
#endif
#ifdef RTL_SIMULADO
	sondear_real = la_radio->sondear; la_radio->sondear = sondear_sim;
#endif
	rtl_otra_vez = 0;
	w80211_inicia(la_radio);
	listo = 1;
	hl_monton_info(&t, &u, &pk);
	if (hl_monton_repasa() < 0)
		return -1;
	hl_log(2, "PASO 3 de 3 hecho: radio en marcha (montón: %u KB, pico %u KB de %u)\n", u >> 10, pk >> 10, t >> 10);
	return 0;
}

/* (HPRADIO) lo que ha hecho ACPI.BIN con el Wi-Fi de los HP (la WMI de la
 * BIOS, consulta 1Bh): RADIOHP.TXT, a WIFI.LOG (una vez; ACPI.BIN lo borra
 * al empezar cada arranque y lo escribe al poco) */
static void mira_hp(void)
{
	static char t[1600];
	char *a, *b;
	int n;

	if (hp_leido)
		return;
	n = lee_archivo("RADIOHP.TXT", t, sizeof t - 1);
	if (n <= 0)
		return;
	hp_leido = 1;
	t[n] = 0;
	for (a = t; *a; a = b) {
		for (b = a; *b && *b != '\n'; b++)
			;
		if (*b)
			*b++ = 0;
		n = strlen(a);
		if (n && a[n - 1] == '\r')
			a[n - 1] = 0;
		if (*a)
			hl_log(2, "HP: %s\n", a);
	}
}

/* (HPRADIO) cada segundo, con la radio apagada por la patilla: ¿se ha
 * encendido? Si sí, se enciende la radio y se busca (como al arrancar) */
static void mira_patilla(void)
{
	u32 ahora = hl_pentium_tics(), s;
	int a, e;

	if (!rf_espera || listo || ahora - rf_mirada < hz)
		return;
	rf_mirada = ahora;
	mira_hp();
	s = (ahora - rf_desde) / (hz ? hz : 100);
	a = cond->apagada();
	if (a > 0) {
		if (s >= rf_dicho + 60) {
			rf_dicho = s - s % 60;
			hl_log(2, "La patilla W_DISABLE# sigue diciendo APAGADA (%u s esperando): pulse la tecla del Wi-Fi\n", s);
			vuelca_registro();
		}
		return;
	}
	if (a < 0) {
		rf_espera = 0;
		return;
	}
	hl_log(2, "La patilla W_DISABLE# dice ahora ENCENDIDA (a los %u s): se enciende la radio\n", s);
	cond->patilla("al soltarse");
	cada_linea = 1;
	e = cond->enciende();
	if (e == -10) {
		hl_log(1, "la radio vuelve a estar apagada al encenderla: se sigue esperando\n");
		cada_linea = 0;
		return;
	}
	rf_espera = 0;
	if (e < 0 || arranca_fin() < 0) {
		hl_log(0, "PASO 3 de 3: la radio no se enciende (%d) (después de soltarse la patilla)\n", e);
		diag_hecho &= ~DIAG_ARRANQUE;
		diagnostico(DIAG_ARRANQUE, "la patilla se ha soltado, pero la radio no se ha podido encender");
	} else {
		avisa("Radio encendida.");
		w80211_barrer();
		if (con_red)
			ponerse_en_red();
		hl_log(2, "El Wi-Fi, en marcha después de encenderse la radio (a los %u s de esperar)\n", s);
	}
	cada_linea = 0;
	vuelca_registro();
}

static void para(void)
{
	if (listo && la_radio->parar)
		la_radio->parar();
	listo = 0;
	if (con_red) {
		u32 cab[8];
		memset(cab, 0, sizeof cab);
		cab[0] = O_WIFI_QUITAR;
		sc(SC_RED, (u32)cab, 0, 0);
	}
}

/* ================================================================ la entrada */
int servicio_wifi(void)
{
	char args[128];
	u32 r, m, n, ultimo_volcado, ultimo_tic;
	int quietas = 0;

	sc(SC_CORTE, 1, 0, 0);
	n = sc(SC_ARGUMENTOS, (u32)args, sizeof args - 1, 0);
	args[ES_ERROR(n) || n >= sizeof args ? 0 : n] = 0;
	{
		char *a;
		for (a = args; *a; a++)
			if ((a[0] == '/' || a[0] == '-') && (a[1] | 32) == 's' && (a[2] | 32) == 'i' && (a[3] | 32) == 'm')
				simulada = 1;
		for (a = args; *a; a++)
			if ((a[0] == '/' || a[0] == '-') && (a[1] | 32) == 'g' && (a[2] | 32) == 'e' && (a[3] | 32) == 'm')
				sim_gemela = 1;
		for (a = args; *a; a++)
			if ((a[0] == '/' || a[0] == '-') && (a[1] | 32) == 'o' && (a[2] | 32) == 't' && (a[3] | 32) == 'r')
				otra_vez = 1;		/* (SIN-ADMIN) */
	}
	if (sc(SC_APUNTARSE, 0, 0, 0) != 0)
		return 1;
	diag_t0 = hl_pentium_tics();
	hz = sc(SC_DATO, DATO_HZ, 0, 0);
	if (!hz || ES_ERROR(hz))
		hz = 100;
	/* (0.8.29, S1 de Claude 1) la carpeta, con la letra de la unidad del
	 * SISTEMA: sin letra, era la de trabajo (WIFI.INI, WIFI.LLV y lo demás de
	 * una memoria USB que se estuviera mirando). El núcleo ya lo resuelve en
	 * el sistema (cambio (3)); esto es la segunda defensa */
	snprintf(carpeta, sizeof carpeta, "%c:\\", hl_letra_sistema());
	{
		char h[12];

		snprintf(h, sizeof h, "%c:\\HISPA", hl_letra_sistema());
		m = sc(SC_ABRIR, (u32)h, 0, 0);
		if (!ES_ERROR(m)) {
			sc(SC_CERRAR, m, 0, 0);
			snprintf(carpeta, sizeof carpeta, "%c:\\HISPA\\", hl_letra_sistema());
		}
	}
	/* (nuevo en cada arranque; (SIN-ADMIN) el segundo WIFI.BIN del mismo
	 * arranque sigue detrás: el diagnóstico del primero no se pierde) */
	if (!otra_vez) {
		/* (0.8.15) lo de la vez anterior, a WIFIANT.LOG (antes se perdía: si
		 * se volvía a lanzar sin «/OTRA», o el arranque siguiente) */
		static char ant[65536];
		char r[32];
		int n;

		snprintf(r, sizeof r, "%sWIFI.LOG", carpeta);
		n = hl_lee_texto(r, ant, sizeof ant);
		if (n > 0)
			escribe_archivo("WIFIANT.LOG", ant, n, 0);
		escribe_archivo("WIFI.LOG", "", 0, 0);
	} else {
		hl_log(2, "---- WIFI.BIN otra vez en este arranque (lo de antes, arriba) ----\n");
		rtl_relanzada = 1;	/* (0.8.15) la RTL8723BS, apagada de verdad antes de volver a encenderla */
	}
	fw_prepara(carpeta);		/* (FW-DESCARGA) */
	if (!otra_vez && !simulada)
		pon_en_lo_instalado();
	/* el montón del controlador: 2 MB de memoria física seguida */
	r = sc(SC_DMA, DMA_PAGINAS, (u32)&dma_f, 0);
	if (ES_ERROR(r)) {
		hl_log(0, "no hay 2 MB de memoria física seguida para la tarjeta (%08X)\n", r);
		vuelca_registro();
		return 2;
	}
	dma_v = (u8 *)r;
	dma_tam = DMA_PAGINAS * 4096;
	hl_monton(dma_v, dma_tam);
	hl_log(2, "Hispa-Pentium: el servicio Wi-Fi (WIFI.BIN %s, %s)\n", VERSION, WIFI_COMPILADO);
	hl_log(2, "Memoria para la tarjeta: %u KB en %08X (se ve en %08X)\n", dma_tam >> 10, dma_f, (u32)dma_v);
	sim_micros = micros;
	lee_recordadas();
	vuelca_registro();
	if ((r = arranca()) == (u32)-2) {
		/* (HPRADIO) la radio, apagada por la patilla: se espera */
		mira_hp();
		avisa("La radio del Wi-Fi está apagada: pulse la tecla del Wi-Fi del equipo (la de la antena).");
		diagnostico(DIAG_ARRANQUE, "la tarjeta está, pero su radio está APAGADA por la patilla W_DISABLE# (la tecla o el interruptor del Wi-Fi, o la BIOS); se espera a que se encienda");
		listo = 0;
		dilo();
		vuelca_registro();
	} else if ((int)r < 0) {
		hl_log(0, "El Wi-Fi no se ha podido poner en marcha. Mande el archivo %sWIFI.LOG para arreglarlo.\n", carpeta);
		if (aparato != 0xFFFFFFFF || hay_sdio)
			diagnostico(DIAG_ARRANQUE, "la tarjeta está, pero no se ha podido poner en marcha");
		listo = 0;
		dilo();
		vuelca_registro();
		/* se queda para contestar a la ventana («sin tarjeta») */
	} else {
		w80211_barrer();
	}
	cada_linea = 0;
	vuelca_registro();
	r = ponerse_en_red();
	con_red = !ES_ERROR(r);
	if (!con_red)
		hl_log(1, "RED.BIN no contesta (%08X)\n", r);
	dilo();
	ultimo_volcado = ultimo_tic = hl_pentium_tics();
	for (;;) {
		struct pedido *p = (struct pedido *)pedido;
		int hubo = 0, k, espera;
		static u32 t_trafico, t_vuelta, paso_us;
		static int con_trafico;

		/* (0.8.18) con tráfico pero sin tramas en las últimas vueltas, no se
		 * da una vuelta entera (mirar la tarjeta, el intercambio con
		 * RED.BIN) cada vez que toca el turno: se espera «paso_us» cediendo
		 * (mirar una tarjeta SDIO son cuatro órdenes: en cada turno se
		 * llevaría el procesador que necesitan RED.BIN y quien descarga; en
		 * un equipo lento la descarga iría más despacio que antes). El paso
		 * empieza en medio milisegundo y se dobla en cada vuelta sin tramas
		 * hasta 4 ms (la cola de 16 K de la RTL8723BS aguanta 4 ms hasta a
		 * 32 Mbit/s); en cuanto hay tramas, otra vez sin esperar */
		if (con_trafico && quietas > 2 && micros() - t_vuelta < paso_us) {
			sc(250, 1, 0, 0);
			continue;
		}
		t_vuelta = micros();

		/* (RTL8723BS) la tableta sin la controladora del SDIO a la vista, o
		 * con el chip apagado: ACPI.BIN, si está, la aprende y lo enciende
		 * (\SDIO.TXT, el _PS0) al poco de arrancar: otra vez cada 5 s, el
		 * primer minuto */
		if (rtl_otra_vez && !listo && hl_pentium_tics() - ultimo_tic >= 5 * hz) {
			ultimo_tic = hl_pentium_tics();
			if (++rtl_intentos > 11) {
				rtl_otra_vez = 0;
			} else {
				hl_log(2, "---- otra vez a por el Wi-Fi por SDIO (%d de 11) ----\n", rtl_intentos);
				cada_linea = 1;
				if (arranca() == 0) {
					w80211_barrer();
					if (con_red)
						ponerse_en_red();	/* (ahora con la MAC) */
					hl_log(2, "El Wi-Fi por SDIO, en marcha a la %d.ª vez\n", rtl_intentos + 1);
				}
				cada_linea = 0;
				vuelca_registro();
			}
		}

		/* (FW-DESCARGA) lo que llega del firmware a medias, y si lo que
		 * faltaba ya está (guardado por la ventana o copiado): cada 5 s,
		 * otra vez a por la tarjeta sin reiniciar */
		fw_vigila(hl_pentium_tics(), hz);
		if (fw_falta && !listo && hl_pentium_tics() - fw_mirado >= 5 * hz) {
			fw_mirado = hl_pentium_tics();
			if (fw_intel_esta())
				reintenta_fw("ha aparecido en su carpeta");
		}

		mira_patilla();		/* (HPRADIO) */
		/* (HPRADIO) lo de ACPI.BIN con la BIOS de HP llega al poco de
		 * arrancar: se busca cada segundo, el primer medio minuto */
		if (!hp_leido && hl_pentium_tics() - hp_mirado >= hz && hl_pentium_tics() - diag_t0 < 30 * hz) {
			hp_mirado = hl_pentium_tics();
			mira_hp();
		}

		if (sim_ausente && (int)(hl_pentium_tics() - sim_vuelve) >= 0) {
			sim_ausente = 0;	/* (CORTES) */
			hl_log(2, "SIM: el punto de acceso vuelve\n");
		}
		if (listo) {
			u32 um = micros();

			if (r_ultima && um - r_ultima > r_hueco)
				r_hueco = um - r_ultima;
			if (r_ultima && um - r_ultima > 5000)
				r_huecos5++;
			r_ultima = um;
			la_radio->sondear();
			w80211_tic();
			mira_busqueda();	/* (SIN-ADMIN) */
			mira_coex();		/* (BT-UART) */
			vigila_trafico();	/* (0.8.15) */
		}
		sigue_conexion();
		conecta_sola();
		if (con_red) {
			k = con_red_bin();
			if (k == 1) {
				hl_log(2, "RED.BIN usa el cable: el Wi-Fi se para\n");
				break;
			}
			if (k == 3)
				break;
			hubo |= k;
		}
		dilo();
		/* los pedidos de la ventana; si no hay nada que hacer, se espera un tic */
		if (calculando || hubo || cola_cab != cola_fin)
			quietas = 0;
		else
			quietas++;
		/* (0.8.18) A medias de una descarga no se duerme. Antes, a las tres
		 * vueltas sin tramas (unos microsegundos: lo que tarda el aire en
		 * traer las siguientes) se esperaba un tic entero (10 ms) sin mirar
		 * la tarjeta: en ese rato llegaban más tramas de las que caben en su
		 * cola (16 K en la RTL8723BS), se perdían y el servidor tenía que
		 * volver atrás (con el punto de acceso de mentira a 20 Mbit/s: 927
		 * K/s y 509 vueltas atrás en 10 MB). Ahora, mientras haya habido
		 * tramas en los últimos 50 ms, se cede el procesador (a RED.BIN, a
		 * quien descarga...) y se vuelve a mirar enseguida; sin tráfico,
		 * como siempre: de tic en tic */
		if (hubo) {
			t_trafico = micros(), con_trafico = 1;
			paso_us = 0;
		} else {
			if (con_trafico && micros() - t_trafico > 50000)
				con_trafico = 0;
			paso_us = paso_us < 500 ? 500 : paso_us >= 2000 ? 4000 : paso_us * 2;
		}
		espera = quietas > 2 && !con_trafico;
		r_vueltas++;
		if (espera)
			r_esperas++;
		k = sc(SC_SIGUIENTE, (u32)p, espera ? 1 : 0, 0);
		if (k == 1)
			atiende(p, pedido + sizeof(struct pedido));
		else if (quietas > 2 && !espera)
			sc(250, 1, 0, 0);	/* (dormir 0 µs: ceder) */
		if (hl_pentium_tics() - ultimo_volcado >= hz) {
			ultimo_volcado = hl_pentium_tics();
			vuelca_registro();
		}
	}
	para();
	vuelca_registro();
	return 0;
}
