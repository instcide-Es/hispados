/*
 * radio_hermes.c - La Wi-Fi de PC Card con el chip Hermes I de Lucent/Agere:
 * Lucent WaveLAN/IEEE, ORiNOCO Silver y Gold (PC24E-H-ET y hermanas). 802.11b,
 * 16 bits a 5 V, redes abiertas y WEP de 64 y 128 bits. NO puede con WPA ni
 * WPA2 (el Hermes I no tiene TKIP ni AES): se dice claramente.
 *
 * Es una tarjeta «full MAC»: su firmware, que va en la flash de la tarjeta
 * (no hay que cargarle nada), busca las redes, se autentica, se asocia y
 * cifra con WEP él solo; se le dan tramas Ethernet (en 802.3 con LLC/SNAP) y
 * las devuelve igual. Por eso no pasa por w80211.c: hace lo mismo que él
 * pero mandando al firmware (struct completa, nucleo.h).
 *
 * HSPPCM la deja configurada en la PC Card (lib/pcic_wl.inc: 64 puertos de
 * 16 bits, el COR, sin IRQ) y HSPWIFI nos da su puerto (hl_pcm_io). Todo va
 * por esos puertos, sin interrupciones: se mira la tarjeta en cada tic.
 *
 * Escrito con la documentación pública del Hermes/Prism (los registros, las
 * órdenes, los «BAP», los registros LTV y sus RID, los sucesos) y, para ver
 * qué hace la tarjeta de verdad, el controlador orinoco/hermes de Linux
 * (GPL-2.0), solo leído: el orden de la puesta en marcha, el WEP de los
 * firmwares de Agere (FC20h, FC21h, FCB0h, FCB1h), la búsqueda (F101h y la
 * extendida F102h de los 9.x), el estado del enlace (F200h), los
 * descriptores de envío y recepción y el desencapsulado LLC/SNAP.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
#include "nucleo.h"
#include "llamadas.h"

void hl_udelay(unsigned long us);
extern d32 hl_pcm_io;

/* ------------------------------------------------- registros (64 puertos) */
#define H_CMD		0x00
#define H_PARAM0	0x02
#define H_PARAM1	0x04
#define H_PARAM2	0x06
#define H_STATUS	0x08
#define H_RESP0		0x0A
#define H_INFOFID	0x10
#define H_SELECT0	0x18
#define H_OFFSET0	0x1C
#define H_RXFID		0x20
#define H_ALLOCFID	0x22
#define H_TXCOMPLFID	0x24
#define H_SWSUPPORT0	0x28
#define H_EVSTAT	0x30
#define H_INTEN		0x32
#define H_EVACK		0x34
#define H_DATA0		0x36

#define H_CMD_BUSY	0x8000
#define H_OFF_BUSY	0x8000
#define H_OFF_ERR	0x4000
#define H_MAGIA		0x7D1F

/* sucesos */
#define EV_TICK		0x8000
#define EV_WTERR	0x4000
#define EV_INFDROP	0x2000
#define EV_INFO		0x0080
#define EV_DTIM		0x0020
#define EV_CMD		0x0010
#define EV_ALLOC	0x0008
#define EV_TXEXC	0x0004
#define EV_TX		0x0002
#define EV_RX		0x0001

/* órdenes */
#define O_INIT		0x0000
#define O_ENABLE	0x0001
#define O_DISABLE	0x0002
#define O_ALLOC		0x000A
#define O_TX		0x000B
#define O_RECL		0x0100
#define O_INQUIRE	0x0011
#define O_ACCESS	0x0021
#define O_WRITE		0x0100

/* registros de configuración (RID) */
#define R_PORTTYPE	0xFC00
#define R_OWNMAC	0xFC01
#define R_DESIREDSSID	0xFC02
#define R_OWNSSID	0xFC04
#define R_OWNNAME	0xFC0E
#define R_WEPON		0xFC20		/* Agere */
#define R_AUTH		0xFC21		/* Agere: 1 abierta, 2 clave compartida */
#define R_CREATEIBSS	0xFC81
#define R_WEPKEYS	0xFCB0		/* Agere: las 4 claves */
#define R_TXKEY		0xFCB1		/* Agere */
#define R_SCANSSID	0xFCB2		/* Agere */
#define R_SCANCHAN	0xFCC2
#define R_PRIID		0xFD02
#define R_NICID		0xFD0B
#define R_CHANNELLIST	0xFD10
#define R_STAID		0xFD20
#define R_CURSSID	0xFD41
#define R_CURBSSID	0xFD42
#define R_COMMSQUAL	0xFD43
#define R_CURTXRATE	0xFD44
#define R_PRIVACYOPT	0xFD4F
#define R_CURCHANNEL	0xFDC1

/* tramas de información */
#define I_TALLIES	0xF100
#define I_SCAN		0xF101
#define I_CHANNELINFO	0xF102
#define I_LINKSTATUS	0xF200
#define I_SECSTAT	0xF202

/* el envío y la recepción */
#define D_802_3		46		/* tras el descriptor (14) y la cabecera 802.11 (32) */
#define D_802_2		60
#define RX_BADCRC	0x0001
#define RX_NODESCIFRA	0x0002
#define RX_MSGTYPE	0xE000
#define RX_1042		0x2000
#define RX_TUNNEL	0x4000
#define TX_OK_EX	0x0006		/* avisar del envío, bien o mal */

#define DBM(x) ((int)(x) - 0x95)	/* unidades de Agere -> dBm */
#define NINGUNA "hispados-sin-red"	/* la red «deseada» cuando no se quiere ninguna */

static struct {
	d32 io;
	o8 mac[6];
	p16 nic[4], pri[4], sta[4];	/* id, variante, versión, subversión */
	unsigned fw;			/* versión del firmware de estación: mayor << 16 | menor */
	int ext_scan;			/* 9.x: búsqueda con los elementos (se ve si es WPA) */
	int alt_txcntl;			/* 9.x: el control de envío al final de la cabecera 802.11 */
	p16 canales;			/* los permitidos (bit 0 = canal 1) */
	p16 privacidad;			/* FD4Fh: la tarjeta tiene WEP */
	p16 txfid;
	int tx_ocupado;
	unsigned long t_tx;
	int encendida;
	/* la conexión */
	o8 estado, fallo;
	o8 ssid[33]; int ssid_n;
	o8 clave[13]; int clave_n;
	int auth;			/* 1 abierta, 2 clave compartida */
	int probada_compartida;
	unsigned long t_con, t_cal;
	int perdida;
	o8 bssid[6];
	int canal, senal, vel;
	/* la búsqueda */
	int barriendo, limpia;
	unsigned long t_barre;
	struct w_red redes[W_MAX_REDES];
	int nredes;
	/* cuentas */
	d32 tx, rx, tx_err, rx_desc, rx_nodescifra, reconexiones, info_perdida;
	d32 rx_al_con, nodescifra_al_con;
	int avisado_clave;
	int rota;			/* la tarjeta ya no contesta (FFFFh) */
} h;

static struct radio la_radio;

/* ------------------------------------------------------------- los puertos */
#ifdef HERMES_MODELO
/* las pruebas: la tarjeta es un modelo (tests/wifi/hermes_modelo.c) */
p16 hm_lee(d32 puerto);
void hm_escribe(d32 puerto, p16 v);
static inline p16 lee(int r) { return hm_lee(h.io + r); }
static inline void pon(int r, p16 v) { hm_escribe(h.io + r, v); }
#else
static inline p16 lee(int r)
{
	p16 v;
	__asm__ __volatile__("inw %w1, %w0" : "=a"(v) : "Nd"((p16)(h.io + r)));
	return v;
}
static inline void pon(int r, p16 v)
{
	__asm__ __volatile__("outw %w0, %w1" : : "a"(v), "Nd"((p16)(h.io + r)));
}
#endif

static int presente(void)
{
	return lee(H_SWSUPPORT0) == H_MAGIA;
}

/* una orden; espera EV_CMD (plazo en ms) -> el resultado de la tarjeta (0
 * bien, >0 su código de error), -1 sin contestar, -2 ocupada */
static int orden(p16 cmd, p16 p0, int plazo, p16 *resp0)
{
	unsigned long t = hl_jiffies();
	p16 r, st;

	while ((r = lee(H_CMD)) & H_CMD_BUSY) {
		if (r == 0xFFFF || hl_jiffies() - t > 100)
			return -2;
		hl_udelay(5);
	}
	pon(H_PARAM2, 0);
	pon(H_PARAM1, 0);
	pon(H_PARAM0, p0);
	pon(H_CMD, cmd);
	t = hl_jiffies();
	while (!((r = lee(H_EVSTAT)) & EV_CMD)) {
		if (r == 0xFFFF || hl_jiffies() - t > (unsigned long)plazo)
			return -1;
		hl_udelay(10);
	}
	st = lee(H_STATUS);
	if (resp0)
		*resp0 = lee(H_RESP0);
	pon(H_EVACK, EV_CMD);
	return (st >> 8) & 0x7F;
}

/* el BAP 0 apuntando a (fid, desplazamiento) -> 0 bien */
static int bap(p16 id, p16 off)
{
	unsigned long t = hl_jiffies();
	p16 r;

	while ((r = lee(H_OFFSET0)) & H_OFF_BUSY) {
		if (hl_jiffies() - t > 20)
			return -1;
		hl_udelay(1);
	}
	pon(H_SELECT0, id);
	pon(H_OFFSET0, off);
	t = hl_jiffies();
	while ((r = lee(H_OFFSET0)) & (H_OFF_BUSY | H_OFF_ERR)) {
		if ((r & H_OFF_ERR) && !(r & H_OFF_BUSY))
			return -2;
		if (hl_jiffies() - t > 20)
			return -1;
		hl_udelay(1);
	}
	return r == off ? 0 : -3;
}

static void bap_lee(void *b, int n)
{
	o8 *d = b;
	p16 w;

	for (; n >= 2; n -= 2, d += 2) {
		w = lee(H_DATA0);
		d[0] = w;
		d[1] = w >> 8;
	}
	if (n) {
		w = lee(H_DATA0);
		d[0] = w;
	}
}

static void bap_pon(const void *b, int n)
{
	const o8 *s = b;

	for (; n >= 2; n -= 2, s += 2)
		pon(H_DATA0, s[0] | (s[1] << 8));
	if (n)
		pon(H_DATA0, s[0]);
}

/* leer un registro LTV -> octetos de datos (sin el tipo), <0 error */
static int rid_lee(p16 rid, void *b, int max)
{
	p16 len, tipo;
	int n, r;

	r = orden(O_ACCESS, rid, 500, NULL);
	if (r)
		return r < 0 ? r - 10 : -r;
	if (bap(rid, 0))
		return -20;
	len = lee(H_DATA0);
	tipo = lee(H_DATA0);
	if (!len || len > 1024)
		return -21;
	if (tipo != rid)
		hl_log(1, "Hermes: el registro %04Xh dice ser el %04Xh\n", rid, tipo);
	n = (len - 1) * 2;
	if (n > max)
		n = max;
	memset(b, 0, max);
	bap_lee(b, n);
	return n;
}

static int rid_pon(p16 rid, const void *b, int n)
{
	int r;

	if (bap(rid, 0))
		return -20;
	pon(H_DATA0, (n + 1) / 2 + 1);
	pon(H_DATA0, rid);
	bap_pon(b, n);
	r = orden(O_ACCESS | O_WRITE, rid, 500, NULL);
	if (r)
		hl_log(1, "Hermes: no se ha podido escribir el registro %04Xh (%d)\n", rid, r);
	return r;
}

static int rid_pon16(p16 rid, p16 v)
{
	o8 b[2] = { v, v >> 8 };
	return rid_pon(rid, b, 2);
}

static int rid_lee16(p16 rid, p16 *v)
{
	o8 b[2];
	int r = rid_lee(rid, b, 2);

	if (r >= 2)
		*v = b[0] | (b[1] << 8);
	return r < 2 ? -1 : 0;
}

/* un nombre de red (registro de 2 + 32 octetos) */
static int pon_ssid(p16 rid, const o8 *s, int n)
{
	o8 b[34];

	memset(b, 0, sizeof(b));
	b[0] = n;
	memcpy(b + 2, s, n);
	return rid_pon(rid, b, 2 + n);
}

static void escribe_mac(char *d, const o8 *m)
{
	static const char hx[] = "0123456789ABCDEF";
	int i;

	for (i = 0; i < 6; i++) {
		*d++ = hx[m[i] >> 4];
		*d++ = hx[m[i] & 15];
		*d++ = i < 5 ? ':' : 0;
	}
}

static const char *nombre_seg(int s)
{
	static const char *const t[] = { "abierta", "WEP", "WPA (TKIP)", "WPA2", "otra (WPA2-Empresa, WPA3...)",
					 "WPA2 con TKIP", "cifrada (WEP o WPA: el firmware no lo dice)" };
	return s >= 0 && s <= 6 ? t[s] : "?";
}

/* -------------------------------------------------- la puesta en marcha */
int hermes_busca(void)
{
	p16 c;

	if (!hl_pcm_io)
		return 1;
	h.io = hl_pcm_io;
	c = lee(H_CMD);
	hl_log(2, "Hermes: E/S %04Xh, registro de órdenes %04Xh, sucesos %04Xh\n", h.io, c, lee(H_EVSTAT));
	if (c == 0xFFFF) {
		hl_log(0, "Hermes: la tarjeta no contesta en %04Xh (todo FFFFh): ¿se ha sacado?\n", h.io);
		return -1;
	}
	pon(H_SWSUPPORT0, H_MAGIA);
	if (!presente()) {
		hl_log(0, "Hermes: SWSUPPORT0 no guarda lo escrito (%04Xh): no es un Hermes o no contesta\n",
		       lee(H_SWSUPPORT0));
		return -1;
	}
	return 0;
}

static void lee_id(p16 rid, p16 *d, const char *que)
{
	o8 b[8];
	int i, r = rid_lee(rid, b, 8);

	for (i = 0; i < 4; i++)
		d[i] = r >= 8 ? (b[2 * i] | (b[2 * i + 1] << 8)) : 0;
	if (r >= 8)
		hl_log(2, "Hermes: %s: id %04Xh, variante %u, versión %u.%02u\n", que, d[0], d[1], d[2], d[3]);
	else
		hl_log(1, "Hermes: %s: no se puede leer (%d)\n", que, r);
}

int hermes_monta(struct radio **rr)
{
	unsigned long t;
	p16 ev, v;
	o8 b[34];
	char m[18];
	int r, i;

	memset(&h, 0, sizeof(h));
	h.io = hl_pcm_io;
	/* la puesta a cero del firmware (como hermes_init de Linux): callada,
	 * todo visto, la orden libre y INIT, que borra SWSUPPORT0 */
	pon(H_INTEN, 0);
	pon(H_EVACK, 0xFFFF);
	t = hl_jiffies();
	while (lee(H_CMD) & H_CMD_BUSY) {
		if (hl_jiffies() - t > 100)
			break;
		hl_udelay(5);
	}
	ev = lee(H_EVSTAT);
	pon(H_EVACK, ev);
	pon(H_PARAM2, 0);
	pon(H_PARAM1, 0);
	pon(H_PARAM0, 0);
	pon(H_CMD, O_INIT);
	t = hl_jiffies();
	while (!((ev = lee(H_EVSTAT)) & EV_CMD)) {
		if (hl_jiffies() - t > 3000)
			break;
		hl_udelay(50);
	}
	pon(H_SWSUPPORT0, H_MAGIA);
	if (!(ev & EV_CMD)) {
		hl_log(0, "Hermes: la tarjeta no acaba de ponerse a cero (sucesos %04Xh tras 3 s)\n", ev);
		return -5;
	}
	r = (lee(H_STATUS) >> 8) & 0x7F;
	pon(H_EVACK, EV_CMD);
	hl_log(2, "Hermes: puesta a cero hecha en %lu ms (resultado %d)\n", hl_jiffies() - t, r);
	if (r || !presente()) {
		hl_log(0, "Hermes: la puesta a cero ha fallado (resultado %d)\n", r);
		return -5;
	}
	/* quién es */
	lee_id(R_NICID, h.nic, "tarjeta (NIC)");
	lee_id(R_PRIID, h.pri, "firmware primario");
	lee_id(R_STAID, h.sta, "firmware de estación");
	if (h.nic[0] >= 0x8000) {
		hl_log(0, "Hermes: no es una tarjeta de Lucent/Agere (NIC %04Xh: Intersil o Symbol): no está hecha\n", h.nic[0]);
		return -6;
	}
	h.fw = (h.sta[2] << 16) | h.sta[3];
	h.ext_scan = h.fw >= 0x90000;
	h.alt_txcntl = h.fw >= 0x90000;
	hl_log(2, "Hermes: FIRMWARE Lucent/Agere %u.%02u (en la flash de la tarjeta; no se carga nada)\n",
	       h.sta[2], h.sta[3]);
	if (h.fw < 0x40020)
		hl_log(1, "Hermes: un firmware de antes de la 4.32: puede que no tenga WEP\n");
	hl_log(2, "Hermes: WPA y WPA2: NO (el chip Hermes I solo sabe WEP)%s\n",
	       h.fw >= 0x9002a ? "; este firmware tendría WPA con TKIP, que Hispa-DOS no usa" : "");
	/* la MAC */
	r = rid_lee(R_OWNMAC, b, 6);
	if (r < 6) {
		hl_log(0, "Hermes: no se puede leer la MAC (%d)\n", r);
		return -7;
	}
	memcpy(h.mac, b, 6);
	escribe_mac(m, h.mac);
	hl_log(2, "Hermes: MAC %s\n", m);
	if (rid_lee16(R_CHANNELLIST, &h.canales) == 0) {
		char c[64], *p = c;
		for (i = 0; i < 14; i++)
			if (h.canales & (1 << i)) {
				if (i >= 9)
					*p++ = '1';
				*p++ = '0' + (i + 1) % 10;
				*p++ = ' ';
			}
		*p = 0;
		hl_log(2, "Hermes: canales permitidos (%04Xh): %s\n", h.canales, c);
	}
	if (rid_lee16(R_PRIVACYOPT, &h.privacidad) == 0)
		hl_log(2, "Hermes: WEP en la tarjeta: %s (%u)\n", h.privacidad ? "sí" : "NO", h.privacidad);
	if (rid_lee(R_OWNNAME, b, 34) > 2 && b[0] && b[0] <= 32) {
		b[2 + b[0]] = 0;
		hl_log(3, "Hermes: nombre de la estación «%s»\n", b + 2);
	}
	(void)v;
	la_radio.nombre = "Lucent WaveLAN (Hermes)";
	memcpy(la_radio.mac, h.mac, 6);
	*rr = &la_radio;
	return 0;
}

static int alloc_tx(p16 tam)
{
	unsigned long t;
	p16 ev;
	int r = orden(O_ALLOC, tam, 500, NULL);

	if (r)
		return -1;
	t = hl_jiffies();
	while (!((ev = lee(H_EVSTAT)) & EV_ALLOC)) {
		if (hl_jiffies() - t > 500)
			return -2;
		hl_udelay(10);
	}
	h.txfid = lee(H_ALLOCFID);
	pon(H_EVACK, EV_ALLOC);
	return 0;
}

/* la red que se quiere y su clave, con el puerto parado; y en marcha */
static int programa(void)
{
	o8 k[64];
	int r;

	orden(O_DISABLE, 0, 1000, NULL);
	h.encendida = 0;
	if (h.clave_n) {
		memset(k, 0, sizeof(k));
		k[0] = h.clave_n;		/* la clave 0: su longitud (5 o 13) y sus octetos */
		memcpy(k + 2, h.clave, h.clave_n);
		rid_pon(R_WEPKEYS, k, 64);
		rid_pon16(R_TXKEY, 0);
		rid_pon16(R_AUTH, h.auth);
		rid_pon16(R_WEPON, 1);
	} else {
		rid_pon16(R_WEPON, 0);
	}
	if (h.ssid_n) {
		pon_ssid(R_DESIREDSSID, h.ssid, h.ssid_n);
		pon_ssid(R_OWNSSID, h.ssid, h.ssid_n);
	} else {
		pon_ssid(R_DESIREDSSID, (const o8 *)NINGUNA, sizeof(NINGUNA) - 1);
		pon_ssid(R_OWNSSID, (const o8 *)NINGUNA, sizeof(NINGUNA) - 1);
	}
	r = orden(O_ENABLE, 0, 2000, NULL);
	if (r) {
		hl_log(0, "Hermes: el puerto no se pone en marcha (%d)\n", r);
		return -1;
	}
	h.encendida = 1;
	return 0;
}

int hermes_enciende(void)
{
	if (alloc_tx(2366) && alloc_tx(1585)) {
		hl_log(0, "Hermes: la tarjeta no da un búfer para enviar\n");
		return -8;
	}
	hl_log(3, "Hermes: búfer de envío %04Xh\n", h.txfid);
	rid_pon16(R_PORTTYPE, 1);		/* estación de una red con punto de acceso */
	if (h.fw >= 0x60006)
		rid_pon16(R_CREATEIBSS, 0);
	pon_ssid(R_OWNNAME, (const o8 *)"Hispa-DOS", 9);
	h.auth = 1;
	if (programa())
		return -9;
	pon(H_INTEN, 0);			/* sin interrupciones: se la mira en cada tic */
	h.estado = W_PARADO;
	hl_log(2, "Hermes: radio en marcha, sin red (para buscar: WIFI REDES)\n");
	return 0;
}

/* ------------------------------------------------------------ la búsqueda */
static void barrer(void)
{
	int r;

	if (!h.encendida)
		return;
	if (h.ext_scan) {
		rid_pon16(R_SCANSSID, 0);	/* cualquier nombre */
		rid_pon16(R_SCANCHAN, 0x7FFF);
	}
	r = orden(O_INQUIRE, h.ext_scan ? I_CHANNELINFO : I_SCAN, 500, NULL);
	if (r) {
		hl_log(1, "Hermes: la tarjeta no acepta la búsqueda (%d)\n", r);
		return;
	}
	h.barriendo = 1;
	h.limpia = 1;
	h.t_barre = hl_jiffies();
	hl_log(3, "Hermes: buscando redes%s\n", h.ext_scan ? " (búsqueda extendida)" : "");
}

static int barriendo(void)
{
	return h.barriendo;
}

static int redes(struct w_red **l)
{
	*l = h.redes;
	return h.nredes;
}

static void ordena(void)
{
	int i, j;
	struct w_red t;

	for (i = 1; i < h.nredes; i++)
		for (j = i; j > 0 && h.redes[j].senal > h.redes[j - 1].senal; j--) {
			t = h.redes[j];
			h.redes[j] = h.redes[j - 1];
			h.redes[j - 1] = t;
		}
}

static void anota(const o8 *bssid, const o8 *ssid, int ssid_n, int canal, int nivel, p16 cap, int seg, p16 intervalo)
{
	struct w_red *w;
	char m[18];
	int i;

	if (ssid_n > 32)
		ssid_n = 32;
	for (i = 0; i < h.nredes; i++)
		if (!memcmp(h.redes[i].bssid, bssid, 6))
			break;
	if (i == h.nredes) {
		if (h.nredes == W_MAX_REDES)
			return;
		h.nredes++;
	}
	w = &h.redes[i];
	memset(w, 0, sizeof(*w));
	memcpy(w->bssid, bssid, 6);
	memcpy(w->ssid, ssid, ssid_n);
	w->ssid_n = ssid_n;
	w->canal = canal;
	nivel = DBM(nivel);
	if (nivel > -10)
		nivel = -10;
	if (nivel < -100)
		nivel = -100;
	w->senal = nivel;
	w->capacidad = cap;
	w->intervalo = intervalo;
	w->seguridad = seg;
	w->visto = hl_jiffies();
	escribe_mac(m, bssid);
	hl_log(2, "Hermes: red «%.*s», canal %d, señal %d dBm, %s, BSSID %s\n", ssid_n, ssid, canal, w->senal,
	       nombre_seg(seg), m);
}

/* la seguridad de una búsqueda extendida: por sus elementos (RSN = WPA2;
 * el de Microsoft 00:50:F2:01 = WPA) */
static int seg_elementos(p16 cap, const o8 *e, int n)
{
	int wpa = 0, rsn = 0;

	if (!(cap & 0x10))
		return W_SEG_ABIERTA;
	while (n >= 2 && e[1] + 2 <= n) {
		if (e[0] == 48)
			rsn = 1;
		if (e[0] == 221 && e[1] >= 4 && e[2] == 0x00 && e[3] == 0x50 && e[4] == 0xF2 && e[5] == 1)
			wpa = 1;
		n -= e[1] + 2;
		e += e[1] + 2;
	}
	return rsn ? W_SEG_WPA2 : wpa ? W_SEG_WPA : W_SEG_WEP;
}

static void info_scan(int n)
{
	static o8 b[35 * 50];
	int i;

	if (n > (int)sizeof(b))
		n = sizeof(b);
	bap_lee(b, n);
	h.nredes = 0;
	hl_log(2, "Hermes: búsqueda acabada: %d red(es) (%d octetos)\n", n / 50, n);
	for (i = 0; i + 50 <= n; i += 50) {
		const o8 *a = b + i;
		p16 cap = a[14] | (a[15] << 8);
		int sl = a[16] | (a[17] << 8);
		anota(a + 6, a + 18, sl, a[0] | (a[1] << 8), a[4] | (a[5] << 8), cap,
		      (cap & 0x10) ? W_SEG_CIFRADA : W_SEG_ABIERTA, a[12] | (a[13] << 8));
	}
	ordena();
	h.barriendo = 0;
}

static void info_ext(int n)
{
	static o8 b[1024];
	const o8 *e, *ssid = (const o8 *)"";
	int en, ssid_n = 0, canal = 0;
	p16 cap;

	if (n == 0) {
		hl_log(2, "Hermes: búsqueda extendida acabada: %d red(es)\n", h.nredes);
		ordena();
		h.barriendo = 0;
		return;
	}
	if (n > (int)sizeof(b))
		n = sizeof(b);
	bap_lee(b, n);
	if (n < 62)
		return;
	if (h.limpia) {
		h.nredes = 0;
		h.limpia = 0;
	}
	/* agere_ext_scan_info: ruido y nivel en 2-3, la cabecera 802.11 desde
	 * el 10 (BSSID en 26), la baliza desde el 48 (marca de tiempo 8,
	 * intervalo, capacidades) y sus elementos desde el 60 */
	cap = b[58] | (b[59] << 8);
	e = b + 60;
	en = n - 60;
	{
		const o8 *x = e;
		int k = en;
		while (k >= 2 && x[1] + 2 <= k) {
			if (x[0] == 0) {
				ssid = x + 2;
				ssid_n = x[1];
			} else if (x[0] == 3 && x[1] >= 1) {
				canal = x[2];
			}
			k -= x[1] + 2;
			x += x[1] + 2;
		}
	}
	anota(b + 26, ssid, ssid_n, canal, b[3], cap, seg_elementos(cap, e, en), b[56] | (b[57] << 8));
}

/* ---------------------------------------------------------- la conexión */
static void lee_bss(void)
{
	o8 b[34];
	p16 v;

	if (rid_lee(R_CURBSSID, b, 6) >= 6)
		memcpy(h.bssid, b, 6);
	if (rid_lee16(R_CURCHANNEL, &v) == 0)
		h.canal = v;
	if (rid_lee(R_COMMSQUAL, b, 6) >= 6) {
		int s = DBM(b[2] | (b[3] << 8));
		if (s > -10)
			s = -10;
		if (s < -100)
			s = -100;
		h.senal = s;
	}
	if (rid_lee16(R_CURTXRATE, &v) == 0)
		h.vel = v == 6 ? 11 : v * 2;	/* en Agere, el 6 es 5,5 Mbit/s */
}

static void info_enlace(p16 e)
{
	static const char *const t[] = { "sin conectar", "CONECTADO", "desconectado", "cambio de punto de acceso",
					 "punto de acceso fuera de alcance", "punto de acceso otra vez al alcance",
					 "LA ASOCIACIÓN HA FALLADO" };
	char m[18];

	hl_log(2, "Hermes: enlace: %s (%u)\n", e <= 6 ? t[e] : "?", e);
	if (!h.ssid_n)
		return;
	switch (e) {
	case 1:
	case 3:
	case 5:
		if (h.estado != W_CONECTADO && h.perdida)
			h.reconexiones++;
		h.estado = W_CONECTADO;
		h.fallo = W_F_NADA;
		h.perdida = 0;
		lee_bss();
		h.t_cal = hl_jiffies();
		h.rx_al_con = h.rx;
		h.nodescifra_al_con = h.rx_nodescifra;
		h.avisado_clave = 0;
		escribe_mac(m, h.bssid);
		hl_log(2, "Hermes: conectado a «%.*s» (punto de acceso %s, canal %d, señal %d dBm, %s%s)\n",
		       h.ssid_n, h.ssid, m, h.canal, h.senal,
		       h.clave_n ? (h.clave_n == 13 ? "WEP de 128 bits" : "WEP de 64 bits") : "abierta",
		       h.clave_n ? (h.auth == 2 ? ", autenticación de clave compartida" : ", autenticación abierta") : "");
		break;
	case 2:
	case 4:
		if (h.estado == W_CONECTADO) {
			h.estado = W_ASOCIANDO;
			h.fallo = W_F_PERDIDA;
			h.perdida = 1;
			h.t_con = hl_jiffies();
		}
		break;
	case 6:
		if (h.clave_n && h.auth == 1 && !h.probada_compartida) {
			/* puede que el punto de acceso quiera la autenticación de
			 * clave compartida (WEP «Shared Key»): se prueba */
			hl_log(2, "Hermes: se prueba con la autenticación de clave compartida\n");
			h.auth = 2;
			h.probada_compartida = 1;
			h.t_con = hl_jiffies();
			programa();
			break;
		}
		h.estado = W_ASOCIANDO;
		/* con la compartida, un rechazo es que la clave no es esa */
		h.fallo = (h.clave_n && h.auth == 2) ? W_F_CLAVE : W_F_ASOC_RECHAZADA;
		break;
	}
}

static void info(void)
{
	p16 fid = lee(H_INFOFID), len, tipo;
	int n;

	if (bap(fid, 0)) {
		h.info_perdida++;
		return;
	}
	len = lee(H_DATA0);
	tipo = lee(H_DATA0);
	n = len ? (len - 1) * 2 : 0;
	switch (tipo) {
	case I_LINKSTATUS:
		info_enlace(lee(H_DATA0));
		break;
	case I_SCAN:
		info_scan(n);
		break;
	case I_CHANNELINFO:
		info_ext(n);
		break;
	case I_TALLIES:
	case I_SECSTAT:
		break;
	default:
		hl_log(3, "Hermes: información %04Xh de %d octetos (no se usa)\n", tipo, n);
	}
}

static void conectar(const o8 *ssid, int n, const o8 *clave, int clave_n)
{
	int i;

	if (n > 32)
		n = 32;
	memcpy(h.ssid, ssid, n);
	h.ssid[n] = 0;
	h.ssid_n = n;
	h.estado = W_ASOCIANDO;
	h.fallo = W_F_NADA;
	h.perdida = 0;
	h.probada_compartida = 0;
	h.auth = 1;
	h.t_con = hl_jiffies();
	memset(h.bssid, 0, 6);
	if (clave_n == 32) {
		hl_log(0, "Hermes: «%.*s» pide WPA2: esta tarjeta (Hermes I) NO puede con WPA ni WPA2; solo redes abiertas y WEP\n",
		       n, ssid);
		h.estado = W_PARADO;
		h.fallo = W_F_SEGURIDAD;
		h.clave_n = 0;
		return;
	}
	for (i = 0; i < h.nredes; i++)
		if (h.redes[i].ssid_n == n && !memcmp(h.redes[i].ssid, ssid, n) &&
		    (h.redes[i].seguridad == W_SEG_WPA || h.redes[i].seguridad == W_SEG_WPA2 ||
		     h.redes[i].seguridad == W_SEG_WPA2_TKIP || h.redes[i].seguridad == W_SEG_OTRA)) {
			hl_log(0, "Hermes: «%.*s» es %s: esta tarjeta (Hermes I) NO puede con WPA ni WPA2\n", n, ssid,
			       nombre_seg(h.redes[i].seguridad));
			h.estado = W_PARADO;
			h.fallo = W_F_SEGURIDAD;
			h.clave_n = 0;
			return;
		}
	h.clave_n = (clave && (clave_n == 5 || clave_n == 13)) ? clave_n : 0;
	if (h.clave_n)
		memcpy(h.clave, clave, h.clave_n);
	hl_log(2, "Hermes: conectando con «%.*s» (%s)\n", n, ssid,
	       h.clave_n ? (h.clave_n == 13 ? "WEP de 128 bits" : "WEP de 64 bits") : "abierta");
	if (programa()) {
		h.fallo = W_F_SIN_RESPUESTA_ASOC;
		return;
	}
}

static void desconectar(void)
{
	if (h.ssid_n)
		hl_log(2, "Hermes: desconectado de «%.*s»\n", h.ssid_n, h.ssid);
	h.ssid_n = 0;
	h.clave_n = 0;
	memset(h.clave, 0, sizeof(h.clave));
	h.estado = W_PARADO;
	h.fallo = W_F_NADA;
	h.auth = 1;
	programa();
}

/* ------------------------------------------------------ envío y recepción */
static void recibe(void)
{
	static o8 d[2400], e[1600];
	o8 desc[46];
	p16 fid = lee(H_RXFID), st, fc, n;
	const o8 *src;
	int s;

	if (bap(fid, 0)) {
		h.rx_desc++;
		return;
	}
	bap_lee(desc, 46);
	st = desc[0] | (desc[1] << 8);
	fc = desc[14] | (desc[15] << 8);
	n = desc[44] | (desc[45] << 8);
	if (st & RX_NODESCIFRA) {
		h.rx_nodescifra++;
		return;
	}
	if (st & RX_BADCRC) {
		h.rx_desc++;
		return;
	}
	if (n < 8 || n > 2304) {
		h.rx_desc++;
		return;
	}
	if (bap(fid, D_802_2)) {
		h.rx_desc++;
		return;
	}
	bap_lee(d, (n + 1) & ~1);
	/* LLC/SNAP (AA AA 03 00 00 00 u 00 00 F8): una trama Ethernet II */
	if (!(d[0] == 0xAA && d[1] == 0xAA && d[2] == 0x03 && d[3] == 0 && d[4] == 0 && (d[5] == 0 || d[5] == 0xF8))) {
		h.rx_desc++;
		return;
	}
	if (n - 8 + 14 > (int)sizeof(e)) {
		h.rx_desc++;
		return;
	}
	src = (fc & 0x0200) ? desc + 30 : desc + 24;	/* FromDS: la de origen va en la 3 */
	memcpy(e, desc + 18, 6);
	memcpy(e + 6, src, 6);
	memcpy(e + 12, d + 6, n - 6);
	s = DBM(desc[7]);
	if (s < -10 && s > -100)
		h.senal = s;
	h.rx++;
	w_entrega_eth(e, n - 6 + 12);
}

static void atiende(void)
{
	int k;
	p16 ev, fid;

	if (!h.io || h.rota)
		return;
	for (k = 0; k < 24; k++) {
		ev = lee(H_EVSTAT);
		if (ev == 0xFFFF) {
			hl_log(0, "Hermes: la tarjeta no contesta (FFFFh): ¿se ha sacado de la ranura?\n");
			h.rota = 1;
			h.estado = W_PARADO;
			h.fallo = W_F_PERDIDA;
			return;
		}
		ev &= ~EV_CMD;
		if (!ev)
			break;
		if (ev & EV_RX) {
			recibe();
			pon(H_EVACK, EV_RX);
		}
		if (ev & EV_INFO) {
			info();
			pon(H_EVACK, EV_INFO);
		}
		if (ev & (EV_TX | EV_TXEXC)) {
			if (ev & EV_TXEXC)
				h.tx_err++;
			pon(H_TXCOMPLFID, 0xFFFF);
			pon(H_EVACK, ev & (EV_TX | EV_TXEXC));
			h.tx_ocupado = 0;
		}
		if (ev & EV_ALLOC) {
			fid = lee(H_ALLOCFID);
			if (fid == h.txfid)
				h.tx_ocupado = 0;
			pon(H_ALLOCFID, 0xFFFF);
			pon(H_EVACK, EV_ALLOC);
		}
		if (ev & EV_INFDROP)
			h.info_perdida++;
		if (ev & (EV_INFDROP | EV_TICK | EV_WTERR | EV_DTIM))
			pon(H_EVACK, ev & (EV_INFDROP | EV_TICK | EV_WTERR | EV_DTIM));
	}
}

static void sondear(void)
{
	unsigned long a;

	atiende();
	if (h.rota)
		return;
	a = hl_jiffies();
	if (h.barriendo && a - h.t_barre > 6000) {
		hl_log(1, "Hermes: la búsqueda no ha contestado en 6 s\n");
		h.barriendo = 0;
	}
	if (h.tx_ocupado && a - h.t_tx > 200) {
		hl_log(1, "Hermes: el envío no acaba (200 ms): se da por hecho\n");
		h.tx_ocupado = 0;
		h.tx_err++;
	}
	if (h.estado == W_ASOCIANDO && h.ssid_n) {
		if (h.clave_n && h.auth == 1 && !h.probada_compartida && a - h.t_con > 10000 && !h.perdida) {
			hl_log(2, "Hermes: 10 s sin conectar con la autenticación abierta: se prueba la de clave compartida\n");
			h.auth = 2;
			h.probada_compartida = 1;
			h.t_con = a;
			programa();
		} else if (a - h.t_con > 20000 && h.fallo == W_F_NADA) {
			int i, vista = 0;
			for (i = 0; i < h.nredes; i++)
				if (h.redes[i].ssid_n == h.ssid_n && !memcmp(h.redes[i].ssid, h.ssid, h.ssid_n))
					vista = 1;
			h.fallo = vista ? W_F_SIN_RESPUESTA_ASOC : W_F_NO_ESTA;
			hl_log(1, "Hermes: 20 s sin conectar con «%.*s» (%s)\n", h.ssid_n, h.ssid,
			       vista ? "la red se ve" : "la red no se ha visto al buscar");
		}
	}
	if (h.estado == W_CONECTADO) {
		if (a - h.t_cal > 2000) {
			lee_bss();
			h.t_cal = a;
		}
		/* WEP: si llegan tramas que la tarjeta no sabe descifrar y
		 * ninguna buena, la clave no es la de la red */
		if (h.clave_n && !h.avisado_clave && h.rx == h.rx_al_con &&
		    h.rx_nodescifra - h.nodescifra_al_con >= 3) {
			h.fallo = W_F_CLAVE;
			h.avisado_clave = 1;
			hl_log(0, "Hermes: llegan tramas que no se pueden descifrar y ninguna buena: la clave WEP no parece la de la red\n");
		}
	}
}

static int enviar_eth(const o8 *t, int n)
{
	static o8 b[D_802_3 + 14 + 8 + 1500];
	unsigned long a;
	int l, r;

	if (h.estado != W_CONECTADO || h.rota)
		return -1;
	if (n < 14 || n > 1514)
		return -2;
	a = hl_jiffies();
	while (h.tx_ocupado) {
		atiende();
		if (hl_jiffies() - a > 50)
			return -3;
		hl_udelay(20);
	}
	memset(b, 0, D_802_3);
	if (h.alt_txcntl) {
		b[44] = TX_OK_EX;
	} else {
		b[12] = TX_OK_EX;
	}
	/* 802.3: destino, origen y la longitud (de LLC/SNAP en adelante) */
	memcpy(b + D_802_3, t, 12);
	l = 6 + (n - 12);
	b[D_802_3 + 12] = l >> 8;
	b[D_802_3 + 13] = l;
	b[D_802_3 + 14] = 0xAA;
	b[D_802_3 + 15] = 0xAA;
	b[D_802_3 + 16] = 0x03;
	b[D_802_3 + 17] = b[D_802_3 + 18] = b[D_802_3 + 19] = 0;
	memcpy(b + D_802_3 + 20, t + 12, n - 12);
	l = D_802_3 + 20 + (n - 12);
	if (bap(h.txfid, 0))
		return -4;
	bap_pon(b, l);
	r = orden(O_TX | O_RECL, h.txfid, 100, NULL);
	if (r) {
		h.tx_err++;
		return -5;
	}
	h.tx_ocupado = 1;
	h.t_tx = hl_jiffies();
	h.tx++;
	return 0;
}

static void estado(struct w_info *i)
{
	memset(i, 0, sizeof(*i));
	i->estado = h.estado;
	i->fallo = h.fallo;
	i->canal = h.canal;
	i->senal = h.senal;
	memcpy(i->bssid, h.bssid, 6);
	memcpy(i->ssid, h.ssid, h.ssid_n);
	i->ssid_n = h.ssid_n;
	i->seguridad = h.clave_n ? W_SEG_WEP : W_SEG_ABIERTA;
	i->nredes = h.nredes;
	i->barriendo = h.barriendo;
	memcpy(i->mac, h.mac, 6);
	i->tx = h.tx;
	i->rx = h.rx;
	i->tx_err = h.tx_err;
	i->rx_desc = h.rx_desc + h.rx_nodescifra;
	i->reconexiones = h.reconexiones;
}

void hermes_cuentas(d32 *bien, d32 *mal, int *vel)
{
	*bien = h.tx - h.tx_err;
	*mal = h.tx_err;
	*vel = h.estado == W_CONECTADO ? h.vel : 0;
}

void hermes_resumen(void)
{
	char m[18];

	escribe_mac(m, h.mac);
	hl_log(2, "HERMES: E/S %04Xh, firmware de estación %u.%02u (primario %u.%02u, NIC %04Xh v%u.%u), MAC %s\n",
	       h.io, h.sta[2], h.sta[3], h.pri[2], h.pri[3], h.nic[0], h.nic[2], h.nic[3], m);
	hl_log(2, "HERMES: puerto %s, búsqueda %s, %d red(es) vistas; WEP en la tarjeta: %s; WPA/WPA2: no\n",
	       h.encendida ? "en marcha" : "PARADO", h.ext_scan ? "extendida" : "de Lucent (sin saber si es WEP o WPA)",
	       h.nredes, h.privacidad ? "sí" : "no");
	hl_log(2, "HERMES: tramas sin descifrar %u, descartadas %u, info perdidas %u, sucesos %04Xh\n",
	       h.rx_nodescifra, h.rx_desc, h.info_perdida, h.io ? lee(H_EVSTAT) : 0);
}

static void parar(void)
{
	orden(O_DISABLE, 0, 1000, NULL);
	h.encendida = 0;
	h.estado = W_PARADO;
}

const struct completa hermes_completa = {
	sondear, barrer, barriendo, redes, conectar, desconectar, estado, enviar_eth, LL_CAP_WEP
};

static struct radio la_radio = { .parar = parar };
