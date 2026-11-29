/* h5_sim.c - (BT-UART) la Realtek RTL8723BS de mentira por la UART (el
 * Bluetooth del Acer One 10), con el HCI de 3 hilos (H5) como lo habla el
 * chip de verdad (drivers/bluetooth/hci_h5.c y btrtl.c de Linux: lo que el
 * anfitrión tiene que hacer):
 *   - arranca de su ROM a 115200 baudios: lo que llegue a otra velocidad, mal;
 *   - el enlace H5: contesta al SYNC y al CONFIG; los paquetes fiables, con
 *     su número en orden y su ack; los suyos, otra vez si no le llega el ack;
 *   - de ROM, la versión (LMP 8723h, revisión 000Bh) y la de la ROM (FC6Dh: 1);
 *     la FC17h cambia su velocidad (tras contestar); las FC20h, el firmware
 *     a trozos de 252, con el índice en orden y el 80h en el último: lo que
 *     llega tiene que ser el parche de su ROM (chip_id 2), con la versión en
 *     los 4 últimos octetos, y la configuración detrás (h5s_firmware_bien);
 *   - con el firmware, todo lo demás al modelo de siempre (modelo.c), con sus
 *     aparatos de mentira (el teclado, el ratón...): sus sucesos, por el H5.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "h5_sim.h"
#include "modelo.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

int h5s_fallos, h5s_firmware_bien, h5s_trozos, h5s_enlazado, h5s_perdidos, h5s_repetidos;
u32 h5s_baudios = 115200;
static char carpeta[512];
static u32 ahora;
static int de_rom, pierde, cuenta_paq;
static u8 esperado[140000], llegado[140000];
static int esperado_n, llegado_n, indice;

/* lo que sale: octetos con la velocidad a la que van */
static struct { u8 c; u32 baudios; } sale[262144];
static int s_ini, s_fin;

/* el H5 del chip */
static u8 tx_seq, tx_ack, rx_ack;
static int estado;			/* 0 sin enlace, 2 activo */
static struct { u8 n_ok; int n; u8 d[1100]; u8 seq; } pend[8];	/* los suyos sin ack */
static int n_pend;
static u32 t_envio;
/* lo que llega */
static u8 rx[5000];
static int rx_n, rx_dentro, rx_esc, rx_mal;

static void fallo(const char *t, int v)
{
	h5s_fallos++;
	fprintf(stderr, "h5_sim: FALLO: %s (%d)\n", t, v);
}

static void pon_octeto(u8 c)
{
	if ((s_fin + 1) % (int)(sizeof sale / sizeof sale[0]) == s_ini)
		return;
	sale[s_fin].c = c;
	sale[s_fin].baudios = h5s_baudios;
	s_fin = (s_fin + 1) % (int)(sizeof sale / sizeof sale[0]);
}

static void slip(u8 c)
{
	if (c == 0xC0)
		pon_octeto(0xDB), pon_octeto(0xDC);
	else if (c == 0xDB)
		pon_octeto(0xDB), pon_octeto(0xDD);
	else
		pon_octeto(c);
}

static int traza = -1;			/* (H5_TRAZA=1: cada paquete, por stderr) */
static void manda(u8 clase, const u8 *d, int n, int fiable, u8 seq)
{
	u8 h[4];
	int i;

	if (traza < 0)
		traza = getenv("H5_TRAZA") != 0;
	if (traza)
		fprintf(stderr, "h5_sim: %u sale clase %u, %u octetos%s seq %u ack %u\n", ahora, clase, n, fiable ? " fiable" : "", seq & 7, tx_ack);
	h[0] = (tx_ack & 7) << 3;
	if (fiable)
		h[0] |= 0x80 | (seq & 7);
	h[1] = clase | ((n & 15) << 4);
	h[2] = n >> 4;
	h[3] = ~(h[0] + h[1] + h[2]);
	pon_octeto(0xC0);
	for (i = 0; i < 4; i++)
		slip(h[i]);
	for (i = 0; i < n; i++)
		slip(d[i]);
	pon_octeto(0xC0);
}

/* un suceso o un ACL del chip: fiable */
static void suyo(u8 clase, const u8 *d, int n)
{
	if (n_pend >= 8) {
		fallo("el anfitrión no da los ack (8 sin contestar)", n_pend);
		n_pend = 0;
	}
	pend[n_pend].n = n;
	memcpy(pend[n_pend].d, d, n);
	pend[n_pend].d[0] = d[0];
	pend[n_pend].seq = tx_seq;
	pend[n_pend].n_ok = clase;
	n_pend++;
	manda(clase, d, n, 1, tx_seq);
	tx_seq = (tx_seq + 1) & 7;
	t_envio = ahora;
}

static void cc(u16 op, const u8 *r, int n)
{
	u8 e[260];

	e[0] = 0x0E, e[1] = 3 + n, e[2] = 1, e[3] = op, e[4] = op >> 8;
	memcpy(e + 5, r, n);
	suyo(4, e, 5 + n);
}

static int lee_archivo(const char *nombre, u8 *d, int cabe)
{
	char r[600];
	FILE *f;
	int n;

	snprintf(r, sizeof r, "%s/%s", carpeta, nombre);
	if (!(f = fopen(r, "rb")))
		return -1;
	n = fread(d, 1, cabe, f);
	fclose(f);
	return n;
}

/* lo que tiene que llegar con las FC20h: el parche de la ROM 1 (chip_id 2) y la configuración */
static void prepara_esperado(void)
{
	static u8 fw[140000], cfg[4096];
	int n = lee_archivo("rtl8723bs_fw.bin", fw, sizeof fw), m = lee_archivo("rtl8723bs_config-OBDA8723.bin", cfg, sizeof cfg), num, i;

	esperado_n = 0;
	if (n < 30 || m < 0)
		return;
	num = fw[12] | fw[13] << 8;
	for (i = 0; i < num; i++)
		if ((fw[14 + 2 * i] | fw[15 + 2 * i] << 8) == 2) {
			int l = fw[14 + 2 * num + 2 * i] | fw[15 + 2 * num + 2 * i] << 8;
			u32 o = fw[14 + 4 * num + 4 * i] | fw[15 + 4 * num + 4 * i] << 8 | (u32)fw[16 + 4 * num + 4 * i] << 16 |
				(u32)fw[17 + 4 * num + 4 * i] << 24;
			memcpy(esperado, fw + o, l - 4);
			memcpy(esperado + l - 4, fw + 8, 4);
			esperado_n = l;
		}
	memcpy(esperado + esperado_n, cfg, m);
	esperado_n += m;
}

/* una orden HCI que llega */
static void orden(const u8 *d, int n)
{
	u16 op = d[0] | d[1] << 8;
	u8 r[16];

	if (n < 3 || n != 3 + d[2]) {
		fallo("una orden con el largo mal", n);
		return;
	}
	if (op == 0x1001) {
		r[0] = 0, r[1] = 6, r[2] = 0x0B, r[3] = 0, r[4] = 6, r[5] = 93, r[6] = 0;
		if (de_rom)
			r[7] = 0x23, r[8] = 0x87;
		else
			r[7] = 0x5d, r[8] = 0x36, r[2] = 0x0B;
		cc(op, r, 9);
		return;
	}
	if (de_rom) {
		switch (op) {
		case 0xFC6D:
			r[0] = 0, r[1] = 1;
			cc(op, r, 2);
			return;
		case 0xFC17: {
			u32 v = d[3] | d[4] << 8 | (u32)d[5] << 16 | (u32)d[6] << 24;
			r[0] = 0;
			cc(op, r, 1);
			h5s_baudios = v == 0x04928002 ? 1500000 : v == 0x0252c014 ? 115200 : 0;
			if (!h5s_baudios)
				fallo("FC17h con una velocidad que no es la de la configuración", (int)v);
			fprintf(stderr, "h5_sim: la UART del chip, a %u baudios\n", h5s_baudios);
			return;
		}
		case 0xFC20: {
			int ix = d[3] & 0x7F, ult = d[3] & 0x80, l = n - 4;
			if (ix != indice)
				fallo("FC20h: el índice no es el que toca", ix);
			indice = indice + 1 == 0x7F ? 1 : indice + 1;
			if (llegado_n + l <= (int)sizeof llegado)
				memcpy(llegado + llegado_n, d + 4, l), llegado_n += l;
			h5s_trozos++;
			r[0] = 0, r[1] = d[3];
			cc(op, r, 2);
			if (ult) {
				h5s_firmware_bien = esperado_n > 0 && llegado_n == esperado_n && !memcmp(llegado, esperado, esperado_n);
				if (!h5s_firmware_bien)
					fallo("el firmware no ha llegado como debe (lo llegado y lo esperado)", llegado_n * 1000 + esperado_n % 1000);
				fprintf(stderr, "h5_sim: el firmware, cargado (%d octetos en %d trozos)%s\n", llegado_n, h5s_trozos,
					h5s_firmware_bien ? "" : ": MAL");
				de_rom = 0;
			}
			return;
		}
		case 0x0C03:
			r[0] = 0;
			cc(op, r, 1);
			return;
		}
		fallo("una orden de ROM que el chip no sabe (sin el firmware)", op);
		r[0] = 0x01;
		cc(op, r, 1);
		return;
	}
	mod_recibe(1, d, n);
}

static void enlace(const u8 *d, int n)
{
	static const u8 sync_req[2] = { 0x01, 0x7e }, sync_rsp[2] = { 0x02, 0x7d }, conf_req[2] = { 0x03, 0xfc }, conf_rsp[3] = { 0x04, 0x7b, 4 };

	if (n < 2)
		return;
	if (!memcmp(d, sync_req, 2)) {
		if (estado == 2) {
			/* (el anfitrión ha vuelto a empezar: los números, de cero, como
			 * h5_peer_reset; el firmware sigue cargado) */
			fprintf(stderr, "h5_sim: SYNC con el enlace activo: el anfitrión vuelve a empezar\n");
			tx_seq = tx_ack = rx_ack = 0;
			n_pend = 0;
			estado = 0;
		}
		manda(15, sync_rsp, 2, 0, 0);
	} else if (!memcmp(d, conf_req, 2)) {
		manda(15, conf_rsp, 3, 0, 0);
		if (estado != 2)
			fprintf(stderr, "h5_sim: enlace activo (el anfitrión, ventana %u)\n", n > 2 ? d[2] & 7 : 0);
		estado = 2;
		h5s_enlazado = 1;
	} else if (!memcmp(d, conf_rsp, 2) || !memcmp(d, sync_rsp, 2)) {
	} else
		fallo("un paquete del enlace que no se sabe", d[0]);
}

static void quita_vistos(void)
{
	int quitar = n_pend, i;
	u8 seq = tx_seq;

	while (quitar > 0 && rx_ack != seq)
		quitar--, seq = (seq - 1) & 7;
	for (i = quitar; i < n_pend; i++)
		pend[i - quitar] = pend[i];
	n_pend -= quitar;
}

static void paquete(void)
{
	const u8 *h = rx;
	int clase = h[1] & 15, n = (h[1] >> 4) | (h[2] << 4);

	if (rx_n < 4 || ((h[0] + h[1] + h[2] + h[3]) & 0xFF) != 0xFF) {
		fallo("una cabecera con la suma mal", rx_n);
		return;
	}
	if (rx_n != 4 + n + ((h[0] & 0x40) ? 2 : 0)) {
		fallo("un paquete con el largo mal", rx_n);
		return;
	}
	if (traza > 0)
		fprintf(stderr, "h5_sim: %u llega clase %u, %u octetos%s seq %u ack %u (espero %u)\n", ahora, clase, n, (h[0] & 0x80) ? " fiable" : "",
			h[0] & 7, (h[0] >> 3) & 7, tx_ack);
	if (pierde && (h[0] & 0x80) && ++cuenta_paq % pierde == 0) {
		h5s_perdidos++;
		return;		/* (como si se hubiera perdido por el camino) */
	}
	if (h[0] & 0x80) {
		if ((h[0] & 7) != tx_ack) {
			h5s_repetidos++;
			manda(0, 0, 0, 0, 0);	/* (lo tiene: el ack otra vez) */
			return;
		}
		tx_ack = (tx_ack + 1) & 7;
	}
	rx_ack = (h[0] >> 3) & 7;
	quita_vistos();
	if (clase == 15) {
		enlace(h + 4, n);
		return;
	}
	if (estado != 2) {
		fallo("un paquete HCI sin el enlace", clase);
		return;
	}
	if (clase == 1)
		orden(h + 4, n);
	else if (clase == 2) {
		if (de_rom)
			fallo("un ACL sin el firmware", n);
		else
			mod_recibe(2, h + 4, n);
	} else if (clase != 0)
		fallo("una clase de paquete que no se sabe", clase);
	/* (los fiables, con su ack: si no hay nada suyo que mandar, uno solo) */
	if ((h[0] & 0x80) && s_ini == s_fin)
		manda(0, 0, 0, 0, 0);
}

void h5s_recibe(const u8 *d, int n, u32 baudios)
{
	int i;

	for (i = 0; i < n; i++) {
		u8 c = d[i];
		if (baudios != h5s_baudios) {
			/* (como el de verdad: no se entiende; si el anfitrión no cambia
			 * nunca de velocidad, el firmware no llega y se ve) */
			if (rx_mal++ == 0)
				fprintf(stderr, "h5_sim: llega algo a %u baudios (el chip va a %u): no se entiende\n", baudios, h5s_baudios);
			continue;
		}
		if (c == 0xC0) {
			if (rx_dentro && rx_n > 0)
				paquete();
			rx_dentro = 1, rx_n = 0, rx_esc = 0;
			continue;
		}
		if (!rx_dentro)
			continue;
		if (rx_esc) {
			rx_esc = 0;
			if (c == 0xDC)
				c = 0xC0;
			else if (c == 0xDD)
				c = 0xDB;
			else {
				fallo("un escape de SLIP mal", c);
				rx_dentro = 0;
				continue;
			}
		} else if (c == 0xDB) {
			rx_esc = 1;
			continue;
		}
		if (rx_n < (int)sizeof rx)
			rx[rx_n++] = c;
	}
}

int h5s_saca(u8 *d, int cabe, u32 baudios)
{
	int n = 0;

	while (n < cabe && s_ini != s_fin) {
		d[n++] = sale[s_ini].baudios == baudios ? sale[s_ini].c : 0x5A;
		s_ini = (s_ini + 1) % (int)(sizeof sale / sizeof sale[0]);
	}
	return n;
}

void h5s_tic(u32 t)
{
	static u8 b[1200];
	int de, n, i;

	ahora = t;
	if (!de_rom) {
		mod_tic(t);
		while (n_pend < 4 && (n = mod_saca(b, sizeof b, &de, 2000, 2000)) > 0)
			suyo(de == 1 ? 4 : 2, b, n);
	}
	if (n_pend && ahora - t_envio >= 25) {
		/* (sin ack: los suyos, otra vez) */
		for (i = 0; i < n_pend; i++)
			manda(pend[i].n_ok, pend[i].d, pend[i].n, 1, pend[i].seq);
		t_envio = ahora;
	}
}

void h5s_reinicia(void)
{
	de_rom = 1;
	h5s_baudios = 115200;
	tx_seq = tx_ack = rx_ack = 0;
	estado = 0;
	h5s_enlazado = 0;
	n_pend = 0;
	rx_n = rx_dentro = rx_esc = rx_mal = 0;
	s_ini = s_fin = 0;
	indice = 0;
	llegado_n = 0;
	h5s_trozos = 0;
	h5s_firmware_bien = 0;
	prepara_esperado();
}

void h5s_pierde(int cada) { pierde = cada; cuenta_paq = 0; }

void h5s_inicia(const char *carpeta_fw)
{
	snprintf(carpeta, sizeof carpeta, "%s", carpeta_fw ? carpeta_fw : ".");
	mod_inicia(MOD_GENERICO, 0);
	h5s_perdidos = h5s_repetidos = 0;
	h5s_reinicia();
}
