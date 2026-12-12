/*
 * hermes_modelo.c - Un modelo de la Lucent WaveLAN/ORiNOCO de PC Card (chip
 * Hermes I, firmware de Agere) para probar wifi/nucleo/radio_hermes.c sin la
 * tarjeta: en el anfitrión (tests/wifi/hermes_prueba.c) y dentro del núcleo
 * de pruebas para QEMU (HSPWHERM.BIN: tests/run_hermes_tests.sh).
 *
 * Hace lo que se ve desde los 64 puertos: las órdenes (INIT, ENABLE,
 * DISABLE, ALLOC, TX, INQUIRE, ACCESS), el BAP 0 sobre los búferes de la
 * tarjeta y los registros LTV (RID), los sucesos (EVSTAT/EVACK), las tramas
 * de información (búsqueda F101h de Lucent y la extendida F102h de los 9.x,
 * estado del enlace F200h), el envío (descriptor, 802.3 con LLC/SNAP) y la
 * recepción. Detrás, unas redes de mentira (abierta, WEP de 64 y 128 bits,
 * una WEP que solo admite la autenticación de clave compartida y una WPA2,
 * que esta tarjeta no puede usar) y, en la red, un punto de acceso con
 * DHCP, ARP y eco ICMP (192.168.88.1).
 *
 * Se queja (hm_quejas y el registro) de lo que la tarjeta de verdad no
 * perdonaría: una orden sin haber dado por vista la anterior, configurar la
 * red o las claves con el puerto en marcha, leer o escribir fuera del búfer,
 * un registro que no existe, enviar sin estar conectado, un descriptor de
 * envío sin el control de envío o con basura en la cabecera 802.11.
 * NO demuestra que la tarjeta de Carlos se porte así: eso, en el ThinkPad
 * 380XD (WIFI.LOG).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 */
#include "hermes_modelo.h"

#define NB 64
struct hbuf {
	int usado;
	p16 id;
	int n;
	o8 d[2400];
};
static struct hbuf bufs[NB];

int hm_quejas, hm_sacada, hm_difusiones;
d32 hm_tx_bien, hm_rx_dadas;
int hm_wep_puesto, hm_auth_puesta;

static struct hm_red redes_m[8];
static int nredes_m;
static const o8 mac_tarjeta[6] = { 0x00, 0x02, 0x2D, 0x09, 0x52, 0xD7 };	/* la de la etiqueta */
static const o8 ip_ap[4] = { 192, 168, 88, 1 }, ip_dada[4] = { 192, 168, 88, 50 }, ip_otro[4] = { 192, 168, 88, 7 };
static const o8 todos[6] = { 255, 255, 255, 255, 255, 255 };

static struct {
	int fw_mayor, fw_menor;
	int iniciada, puerto;
	p16 param0, status, resp0, sw0, sel, off, allocfid;
	int ev_cmd, ev_alloc, ev_tx;
	struct hbuf *bap_b;
	int bap_pos, bap_err;
	/* la configuración */
	o8 deseada[33]; int deseada_n;
	int wepon, auth, txkey;
	o8 claves[4][14]; int clave_n[4];
	/* colas de tramas para el programa (información y recepción) */
	struct hbuf *info[16]; int ni;
	struct hbuf *rx[16]; int nr;
	/* lo que va a pasar */
	int asoc_pend; unsigned long t_asoc;
	int scan_pend, scan_ext; unsigned long t_scan;
	int asociado, clave_bien;
	struct hm_red *ap;
	unsigned long t_dif;
	p16 sig_fid;
} m;

static void queja(const char *que, unsigned v)
{
	hm_quejas++;
	hl_log(0, "MODELO HERMES: QUEJA: %s (%04Xh)\n", que, v);
}

static struct hbuf *buf_de(p16 id)
{
	int i;
	for (i = 0; i < NB; i++)
		if (bufs[i].usado && bufs[i].id == id)
			return &bufs[i];
	return NULL;
}

static struct hbuf *buf_nuevo(p16 id)
{
	struct hbuf *b = buf_de(id);
	int i;

	if (b)
		return b;
	for (i = 0; i < NB; i++)
		if (!bufs[i].usado) {
			memset(&bufs[i], 0, sizeof(bufs[i]));
			bufs[i].usado = 1;
			bufs[i].id = id;
			return &bufs[i];
		}
	queja("sin búferes en el modelo", id);
	return NULL;
}

static struct hbuf *trama_nueva(void)
{
	struct hbuf *b;

	m.sig_fid = 0x0200 + ((m.sig_fid + 1) & 0x1FF);
	b = buf_nuevo(m.sig_fid);
	if (b)
		memset(b->d, 0, sizeof(b->d));
	return b;
}

void hm_inicia(int fw_mayor, int fw_menor)
{
	memset(&m, 0, sizeof(m));
	memset(bufs, 0, sizeof(bufs));
	m.fw_mayor = fw_mayor;
	m.fw_menor = fw_menor;
	m.sw0 = 0;
	hm_sacada = 0;
}

void hm_redes(const struct hm_red *r, int n)
{
	memcpy(redes_m, r, n * sizeof(*r));
	nredes_m = n;
}

/* ------------------------------------------------- tramas de información */
static void encola_info(struct hbuf *b)
{
	if (m.ni == 16) {
		b->usado = 0;
		return;
	}
	m.info[m.ni++] = b;
}

static void info_enlace(p16 e)
{
	struct hbuf *b = trama_nueva();

	if (!b)
		return;
	b->d[0] = 2; b->d[1] = 0;
	b->d[2] = 0x00; b->d[3] = 0xF2;
	b->d[4] = e; b->d[5] = e >> 8;
	b->n = 6;
	encola_info(b);
}

static void info_busqueda(void)
{
	struct hbuf *b;
	int i;

	if (!m.scan_ext) {
		b = trama_nueva();
		if (!b)
			return;
		for (i = 0; i < nredes_m; i++) {
			o8 *a = b->d + 4 + i * 50;
			const struct hm_red *r = &redes_m[i];
			int l = strlen(r->ssid);
			p16 cap = 0x0001 | (r->tipo != HM_ABIERTA ? 0x0010 : 0);
			a[0] = r->canal; a[2] = 0x20; a[4] = r->nivel;
			memcpy(a + 6, r->bssid, 6);
			a[12] = 100; a[14] = cap; a[15] = cap >> 8;
			a[16] = l; memcpy(a + 18, r->ssid, l);
		}
		b->n = 4 + nredes_m * 50;
		b->d[0] = (b->n - 2) / 2; b->d[1] = ((b->n - 2) / 2) >> 8;
		b->d[2] = 0x01; b->d[3] = 0xF1;
		encola_info(b);
		return;
	}
	for (i = 0; i < nredes_m; i++) {
		const struct hm_red *r = &redes_m[i];
		o8 *a;
		int l = strlen(r->ssid), n;
		p16 cap = 0x0001 | (r->tipo != HM_ABIERTA ? 0x0010 : 0);

		b = trama_nueva();
		if (!b)
			return;
		a = b->d + 4;
		a[2] = 0x20; a[3] = r->nivel;
		a[10] = 0x50;			/* respuesta de sondeo */
		memcpy(a + 26, r->bssid, 6);
		a[56] = 100; a[58] = cap; a[59] = cap >> 8;
		n = 60;
		a[n++] = 0; a[n++] = l; memcpy(a + n, r->ssid, l); n += l;
		a[n++] = 1; a[n++] = 4; a[n++] = 0x82; a[n++] = 0x84; a[n++] = 0x8B; a[n++] = 0x96;
		a[n++] = 3; a[n++] = 1; a[n++] = r->canal;
		if (r->tipo == HM_WPA2) {
			static const o8 rsn[] = { 48, 20, 1, 0, 0x00, 0x0f, 0xac, 4, 1, 0, 0x00, 0x0f, 0xac, 4,
						  1, 0, 0x00, 0x0f, 0xac, 2, 0, 0 };
			memcpy(a + n, rsn, sizeof(rsn));
			n += sizeof(rsn);
		}
		if (n & 1)
			a[n++] = 0;
		b->n = 4 + n;
		b->d[0] = (n + 2) / 2; b->d[1] = ((n + 2) / 2) >> 8;
		b->d[2] = 0x02; b->d[3] = 0xF1;
		encola_info(b);
	}
	b = trama_nueva();			/* la vacía: se acabó */
	if (!b)
		return;
	b->d[0] = 1; b->d[2] = 0x02; b->d[3] = 0xF1;
	b->n = 4;
	encola_info(b);
}

/* --------------------------------------------------------------- la red */
static void entrega(const o8 *dst, const o8 *src, p16 tipo, const o8 *d, int n)
{
	struct hbuf *b;
	o8 *x;
	int l = 8 + n;

	if (!m.asociado || m.nr == 16)
		return;
	b = trama_nueva();
	if (!b)
		return;
	x = b->d;
	x[7] = m.ap ? m.ap->nivel : 0x60;	/* la señal */
	x[14] = 0x08; x[15] = 0x02;		/* datos, FromDS */
	memcpy(x + 18, dst, 6);
	memcpy(x + 24, m.ap->bssid, 6);
	memcpy(x + 30, src, 6);
	x[44] = l; x[45] = l >> 8;
	memcpy(x + 46, dst, 6);
	memcpy(x + 52, src, 6);
	x[58] = l >> 8; x[59] = l;
	x[60] = 0xAA; x[61] = 0xAA; x[62] = 0x03;
	x[66] = tipo >> 8; x[67] = tipo;
	memcpy(x + 68, d, n);
	if (m.ap->tipo == HM_WEP && !m.clave_bien) {
		/* la tarjeta no la sabe descifrar */
		x[0] = 0x02;
		memset(x + 60, 0x5A, l);
	}
	b->n = 68 + n;
	m.rx[m.nr++] = b;
	hm_rx_dadas++;
}

static p16 suma(const o8 *d, int n, d32 ini)
{
	d32 x = ini;
	int i;

	for (i = 0; i + 1 < n; i += 2)
		x += (d[i] << 8) | d[i + 1];
	if (n & 1)
		x += d[n - 1] << 8;
	while (x >> 16)
		x = (x & 0xffff) + (x >> 16);
	return ~x;
}

static void manda_ip(const o8 *dmac, const o8 *ip_o, const o8 *ip_d, int proto, const o8 *carga, int n)
{
	static o8 p[1600];
	p16 c;

	memset(p, 0, 20);
	p[0] = 0x45; p[2] = (20 + n) >> 8; p[3] = 20 + n; p[8] = 64; p[9] = proto;
	memcpy(p + 12, ip_o, 4);
	memcpy(p + 16, ip_d, 4);
	c = suma(p, 20, 0); p[10] = c >> 8; p[11] = c;
	memcpy(p + 20, carga, n);
	entrega(dmac, m.ap->bssid, 0x0800, p, 20 + n);
}

static void dhcp(const o8 *b, int n)
{
	static o8 u[400];
	o8 *r = u + 8, *o;
	int tipo = 0, i = 240;
	static const o8 ip_todos[4] = { 255, 255, 255, 255 };

	if (n < 240 || b[0] != 1)
		return;
	while (i + 2 <= n && b[i] != 255) {
		if (b[i] == 0) { i++; continue; }
		if (b[i] == 53)
			tipo = b[i + 2];
		i += 2 + b[i + 1];
	}
	if (tipo != 1 && tipo != 3)
		return;
	memset(u, 0, sizeof(u));
	r[0] = 2; r[1] = 1; r[2] = 6;
	memcpy(r + 4, b + 4, 4);
	memcpy(r + 10, b + 10, 2);
	memcpy(r + 16, ip_dada, 4);
	memcpy(r + 20, ip_ap, 4);
	memcpy(r + 28, b + 28, 16);
	r[236] = 99; r[237] = 130; r[238] = 83; r[239] = 99;
	o = r + 240;
	*o++ = 53; *o++ = 1; *o++ = tipo == 1 ? 2 : 5;
	*o++ = 54; *o++ = 4; memcpy(o, ip_ap, 4); o += 4;
	*o++ = 51; *o++ = 4; *o++ = 0; *o++ = 0; *o++ = 0x0e; *o++ = 0x10;
	*o++ = 1; *o++ = 4; *o++ = 255; *o++ = 255; *o++ = 255; *o++ = 0;
	*o++ = 3; *o++ = 4; memcpy(o, ip_ap, 4); o += 4;
	*o++ = 6; *o++ = 4; memcpy(o, ip_ap, 4); o += 4;
	*o++ = 255;
	n = 300;
	u[0] = 0; u[1] = 67; u[2] = 0; u[3] = 68; u[4] = (n + 8) >> 8; u[5] = n + 8;
	manda_ip(todos, ip_ap, ip_todos, 17, u, n + 8);
}

static void red(const o8 *origen, p16 tipo, const o8 *d, int n)
{
	if (tipo == 0x0806 && n >= 28 && d[7] == 1 && memcmp(d + 24, ip_ap, 4) == 0) {
		o8 r[28];
		memcpy(r, d, 8);
		r[7] = 2;
		memcpy(r + 8, m.ap->bssid, 6); memcpy(r + 14, ip_ap, 4);
		memcpy(r + 18, d + 8, 10);
		entrega(origen, m.ap->bssid, 0x0806, r, 28);
	} else if (tipo == 0x0800 && n >= 28 && (d[0] & 0x0f) == 5) {
		int largo = (d[2] << 8) | d[3];
		if (largo > n)
			return;
		if (d[9] == 17 && d[22] == 0 && d[23] == 67) {
			dhcp(d + 28, largo - 28);
		} else if (d[9] == 1 && d[20] == 8 && memcmp(d + 16, ip_ap, 4) == 0) {
			static o8 r[1500];
			p16 c;
			memcpy(r, d + 20, largo - 20);
			r[0] = 0; r[2] = 0; r[3] = 0;
			c = suma(r, largo - 20, 0);
			r[2] = c >> 8; r[3] = c;
			manda_ip(origen, ip_ap, d + 12, 1, r, largo - 20);
		}
	}
}

/* lo que manda el programa: descriptor (14), cabecera 802.11 (32, a cero),
 * 802.3 (destino, origen, longitud) y LLC/SNAP con el tipo */
static void envia(struct hbuf *b)
{
	const o8 *x = b->d;
	int i, l, cntl = m.fw_mayor >= 9 ? 44 : 12;
	p16 tc = x[cntl] | (x[cntl + 1] << 8);

	if (!m.puerto)
		queja("envío con el puerto parado", 0);
	if (!(tc & 0x0002))
		queja("descriptor de envío sin el control de envío (TX_OK)", tc);
	for (i = 14; i < 46; i++)
		if (i != cntl && i != cntl + 1 && x[i]) {
			queja("basura en la cabecera 802.11 del envío", i);
			break;
		}
	if (!m.asociado) {
		queja("envío sin estar conectado", 0);
		return;
	}
	l = (x[58] << 8) | x[59];
	if (l < 8 || 60 + l > b->n) {
		queja("longitud 802.3 mal", l);
		return;
	}
	if (memcmp(x + 52, mac_tarjeta, 6))
		queja("el origen no es la MAC de la tarjeta", x[52]);
	if (x[60] != 0xAA || x[61] != 0xAA || x[62] != 0x03 || x[63] || x[64] || x[65]) {
		queja("sin LLC/SNAP", x[60]);
		return;
	}
	hm_tx_bien++;
	if (m.ap->tipo == HM_WEP && !m.clave_bien)
		return;				/* el punto de acceso no la entiende */
	red(x + 52, (x[66] << 8) | x[67], x + 68, l - 8);
}

/* ---------------------------------------------------------- la conexión */
static void intenta(void)
{
	struct hm_red *r = NULL;
	int i, bien;

	m.asoc_pend = 0;
	for (i = 0; i < nredes_m; i++)
		if ((int)strlen(redes_m[i].ssid) == m.deseada_n && !memcmp(redes_m[i].ssid, m.deseada, m.deseada_n))
			r = &redes_m[i];
	if (!r)
		return;				/* no está: el firmware sigue buscando, callado */
	m.clave_bien = m.wepon && m.clave_n[m.txkey] == r->clave_n && !memcmp(m.claves[m.txkey], r->clave, r->clave_n);
	if (r->tipo == HM_WPA2)
		bien = 0;
	else if (r->tipo == HM_ABIERTA)
		bien = !m.wepon;
	else if (!m.wepon)
		bien = 0;
	else if (m.auth == 2)
		bien = m.clave_bien;
	else
		bien = !r->solo_compartida;
	if (!bien) {
		info_enlace(6);
		m.asoc_pend = 1;		/* el firmware lo vuelve a intentar */
		m.t_asoc = hl_jiffies() + 3000;
		return;
	}
	m.asociado = 1;
	m.ap = r;
	m.t_dif = hl_jiffies();
	info_enlace(1);
}

static void avanza(void)
{
	unsigned long a = hl_jiffies();

	if (m.puerto && m.asoc_pend && (long)(a - m.t_asoc) >= 0)
		intenta();
	if (m.scan_pend && (long)(a - m.t_scan) >= 0) {
		m.scan_pend = 0;
		info_busqueda();
	}
	if (m.asociado && hm_difusiones && a - m.t_dif >= (unsigned long)hm_difusiones) {
		/* otro equipo de la red pregunta por una IP (ARP de difusión) */
		o8 r[28] = { 0, 1, 8, 0, 6, 4, 0, 1, 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
		static const o8 otro[6] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
		memcpy(r + 14, ip_otro, 4);
		memcpy(r + 24, ip_ap, 3); r[27] = 8;
		m.t_dif = a;
		entrega(todos, otro, 0x0806, r, 28);
	}
}

/* --------------------------------------------------------- los registros */
static void pon_ltv(struct hbuf *b, p16 rid, const void *d, int n)
{
	b->d[0] = (n + 1) / 2 + 1; b->d[1] = 0;
	b->d[2] = rid; b->d[3] = rid >> 8;
	memcpy(b->d + 4, d, n);
	b->n = 4 + ((n + 1) & ~1);
}

static int lee_rid(p16 rid)
{
	struct hbuf *b = buf_nuevo(rid);
	o8 t[40];
	int i;

	if (!b)
		return 0x7F;
	memset(b->d, 0, 64);
	memset(t, 0, sizeof(t));
	switch (rid) {
	case 0xFD0B: t[0] = 0x05; t[2] = 1; t[4] = 1; t[6] = 0; pon_ltv(b, rid, t, 8); break;
	case 0xFD02: t[0] = 0x15; t[2] = 1; t[4] = 4; t[6] = 30; pon_ltv(b, rid, t, 8); break;
	case 0xFD20: t[0] = 0x1F; t[2] = 1; t[4] = m.fw_mayor; t[6] = m.fw_menor; pon_ltv(b, rid, t, 8); break;
	case 0xFC01: pon_ltv(b, rid, mac_tarjeta, 6); break;
	case 0xFD10: t[0] = 0xFF; t[1] = 0x1F; pon_ltv(b, rid, t, 2); break;
	case 0xFD4F: t[0] = 1; pon_ltv(b, rid, t, 2); break;
	case 0xFC0E: t[0] = 8; memcpy(t + 2, "HERMES I", 8); pon_ltv(b, rid, t, 34); break;
	case 0xFD42: if (m.asociado) memcpy(t, m.ap->bssid, 6); pon_ltv(b, rid, t, 6); break;
	case 0xFDC1: t[0] = m.asociado ? m.ap->canal : 0; pon_ltv(b, rid, t, 2); break;
	case 0xFD43: t[0] = 40; t[2] = m.asociado ? m.ap->nivel : 0; t[4] = 0x20; pon_ltv(b, rid, t, 6); break;
	case 0xFD44: t[0] = 11; pon_ltv(b, rid, t, 2); break;
	default:
		b->usado = 0;
		hl_log(2, "MODELO HERMES: registro %04Xh desconocido\n", rid);
		return 0x7F;
	}
	(void)i;
	return 0;
}

static int escribe_rid(p16 rid)
{
	struct hbuf *b = buf_de(rid);
	const o8 *d;
	p16 len, tipo, v;
	int n;

	if (!b) {
		queja("escribir un registro sin haberlo llenado", rid);
		return 0x7F;
	}
	b->usado = 0;
	len = b->d[0] | (b->d[1] << 8);
	tipo = b->d[2] | (b->d[3] << 8);
	d = b->d + 4;
	n = (len - 1) * 2;
	if (tipo != rid || len < 2 || 4 + n > b->n + 1) {
		queja("registro mal escrito", rid);
		return 0x7F;
	}
	v = d[0] | (d[1] << 8);
	if (m.puerto && rid != 0xFCB2 && rid != 0xFCC2)
		queja("configurar con el puerto en marcha", rid);
	switch (rid) {
	case 0xFC00: if (v != 1) queja("tipo de puerto que no es 1 (red con punto de acceso)", v); break;
	case 0xFC01: case 0xFC0E: case 0xFC81: case 0xFCB2: case 0xFCC2: break;
	case 0xFC02:
	case 0xFC04:
		if (v > 32 || n < 2 + v) {
			queja("nombre de red mal", v);
			return 0x7F;
		}
		if (rid == 0xFC02) {
			memcpy(m.deseada, d + 2, v);
			m.deseada_n = v;
		}
		break;
	case 0xFC20: m.wepon = v; hm_wep_puesto = v; break;
	case 0xFC21:
		if (v != 1 && v != 2)
			queja("autenticación que no es 1 ni 2", v);
		m.auth = v;
		hm_auth_puesta = v;
		break;
	case 0xFCB0: {
		int i;
		if (n < 64) {
			queja("las claves WEP no son 4 de 16 octetos", n);
			return 0x7F;
		}
		for (i = 0; i < 4; i++) {
			int l = d[i * 16] | (d[i * 16 + 1] << 8);
			if (l != 0 && l != 5 && l != 13)
				queja("clave WEP de longitud rara", l);
			m.clave_n[i] = l;
			memcpy(m.claves[i], d + i * 16 + 2, 14);
		}
		break;
	}
	case 0xFCB1: if (v > 3) queja("clave de envío mayor que 3", v); m.txkey = v & 3; break;
	default:
		queja("registro que no se puede escribir", rid);
		return 0x7F;
	}
	return 0;
}

static void orden(p16 c)
{
	int r = 0;
	p16 cod = c & 0x3F;

	if (m.ev_cmd)
		queja("orden sin dar por vista la anterior (EV_CMD)", c);
	if (!m.iniciada && cod != 0x00)
		queja("orden antes de INIT", c);
	switch (cod) {
	case 0x00:
		m.iniciada = 1;
		m.puerto = 0;
		m.asociado = 0;
		m.sw0 = 0;			/* INIT borra SWSUPPORT0 */
		m.wepon = 0;
		m.auth = 1;
		break;
	case 0x01:
		m.puerto = 1;
		m.asociado = 0;
		m.asoc_pend = 1;
		m.t_asoc = hl_jiffies() + 300;
		break;
	case 0x02:
		m.puerto = 0;
		m.asociado = 0;
		m.asoc_pend = 0;
		break;
	case 0x0A:
		if (m.param0 > 2400 || m.param0 < 4) {
			r = 0x7F;
			break;
		}
		if (!buf_nuevo(0x0100))
			r = 0x7F;
		m.allocfid = 0x0100;
		m.ev_alloc = 1;
		break;
	case 0x0B: {
		struct hbuf *b = buf_de(m.param0);
		if (!b || m.param0 != 0x0100) {
			queja("enviar un búfer que no es el de envío", m.param0);
			r = 0x7F;
			break;
		}
		if (!(c & 0x0100))
			queja("envío sin RECL", c);
		envia(b);
		m.ev_tx = 1;
		m.ev_alloc = 1;
		m.allocfid = 0x0100;
		break;
	}
	case 0x11:
		if (!m.puerto || (m.param0 != 0xF101 && m.param0 != 0xF102) ||
		    (m.param0 == 0xF102 && m.fw_mayor < 9)) {
			r = 0x7F;
			break;
		}
		m.scan_pend = 1;
		m.scan_ext = m.param0 == 0xF102;
		m.t_scan = hl_jiffies() + 400;
		break;
	case 0x21:
		r = (c & 0x0100) ? escribe_rid(m.param0) : lee_rid(m.param0);
		break;
	default:
		queja("orden desconocida", c);
		r = 0x7F;
	}
	m.status = (r << 8) | cod;
	m.ev_cmd = 1;
}

/* ----------------------------------------------------------- los puertos */
p16 hm_lee(d32 p)
{
	int r = p - HM_IO;
	p16 v = 0;

	if (hm_sacada || r < 0 || r >= 64)
		return 0xFFFF;
	avanza();
	switch (r) {
	case 0x00: return 0;			/* la orden: nunca ocupada */
	case 0x08: return m.status;
	case 0x0A: return m.resp0;
	case 0x10: return m.ni ? m.info[0]->id : 0;
	case 0x1C: return m.bap_err ? (m.off | 0x4000) : m.off;
	case 0x20: return m.nr ? m.rx[0]->id : 0;
	case 0x22: return m.allocfid;
	case 0x28: return m.sw0;
	case 0x30:
		if (!m.iniciada && !m.ev_cmd)
			return 0;
		v = (m.ev_cmd ? 0x0010 : 0) | (m.ev_alloc ? 0x0008 : 0) | (m.ev_tx ? 0x0002 : 0) |
		    (m.ni ? 0x0080 : 0) | (m.nr ? 0x0001 : 0);
		return v;
	case 0x36:
		if (!m.bap_b || m.bap_err) {
			queja("leer el dato sin un BAP bien puesto", m.sel);
			return 0;
		}
		if (m.bap_pos + 2 > (int)sizeof(m.bap_b->d)) {
			queja("leer fuera del búfer", m.bap_pos);
			return 0;
		}
		v = m.bap_b->d[m.bap_pos] | (m.bap_b->d[m.bap_pos + 1] << 8);
		m.bap_pos += 2;
		return v;
	}
	return 0;
}

void hm_escribe(d32 p, p16 v)
{
	int r = p - HM_IO, i;

	if (hm_sacada || r < 0 || r >= 64)
		return;
	avanza();
	switch (r) {
	case 0x00: orden(v); break;
	case 0x02: m.param0 = v; break;
	case 0x04: case 0x06: break;
	case 0x18: m.sel = v; break;
	case 0x1C:
		m.off = v;
		m.bap_err = 0;
		m.bap_b = buf_de(m.sel);
		if (!m.bap_b && m.sel >= 0xFC00)
			m.bap_b = buf_nuevo(m.sel);	/* un registro que se va a escribir */
		if (!m.bap_b || v >= 2400 || (v & 1))
			m.bap_err = 1;
		m.bap_pos = v;
		break;
	case 0x22: case 0x24: break;
	case 0x28: m.sw0 = v; break;
	case 0x32: if (v) queja("interrupciones encendidas (aquí va por sondeo)", v); break;
	case 0x34:
		if (v & 0x0010) m.ev_cmd = 0;
		if (v & 0x0008) m.ev_alloc = 0;
		if (v & 0x0006) m.ev_tx = 0;
		if ((v & 0x0080) && m.ni) {
			m.info[0]->usado = 0;
			for (i = 1; i < m.ni; i++)
				m.info[i - 1] = m.info[i];
			m.ni--;
		}
		if ((v & 0x0001) && m.nr) {
			m.rx[0]->usado = 0;
			for (i = 1; i < m.nr; i++)
				m.rx[i - 1] = m.rx[i];
			m.nr--;
		}
		break;
	case 0x36:
		if (!m.bap_b || m.bap_err) {
			queja("escribir el dato sin un BAP bien puesto", m.sel);
			return;
		}
		if (m.bap_pos + 2 > (int)sizeof(m.bap_b->d)) {
			queja("escribir fuera del búfer", m.bap_pos);
			return;
		}
		m.bap_b->d[m.bap_pos] = v;
		m.bap_b->d[m.bap_pos + 1] = v >> 8;
		m.bap_pos += 2;
		if (m.bap_pos > m.bap_b->n)
			m.bap_b->n = m.bap_pos;
		break;
	}
}

/* (HSPWHERM.BIN) la tarjeta y las redes para la prueba en QEMU */
void hm_qemu(void)
{
	static const struct hm_red r[] = {
		{ "Biblioteca", { 0x02, 0xAA, 0, 0, 0, 1 }, 1, 0x95 - 48, HM_ABIERTA },
		{ "CasaWEP64", { 0x02, 0xAA, 0, 0, 0, 2 }, 6, 0x95 - 55, HM_WEP, "hispa", 5 },
		{ "CasaWEP128", { 0x02, 0xAA, 0, 0, 0, 3 }, 11, 0x95 - 60, HM_WEP,
		  { 0x12, 0x34, 0x56, 0x78, 0x90, 0x12, 0x34, 0x56, 0x78, 0x90, 0x12, 0x34, 0x56 }, 13 },
		{ "Vecino WPA2", { 0x02, 0xAA, 0, 0, 0, 4 }, 3, 0x95 - 70, HM_WPA2 },
	};
	hm_inicia(7, 52);
	hm_redes(r, sizeof(r) / sizeof(r[0]));
	hm_difusiones = 400;
	hl_log(2, "NÚCLEO DE PRUEBAS: la Lucent WaveLAN (Hermes, firmware 7.52) es un modelo, en 0100h\n");
}
