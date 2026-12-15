/* h5.c - (BT-UART) el HCI de 3 hilos (H5, «Three-wire UART», Bluetooth
 * Core 5.3, volumen 4, parte D) de BT.BIN: lo que habla la Realtek RTL8723BS
 * por la UART de las tabletas Bay Trail (el Acer One 10). Por debajo, los
 * octetos tal cual (ua_envia, ua_recibe: la UART del núcleo, uartbt.cas; en
 * las pruebas, el simulador de tests/bt/h5_sim.c); por encima, lo mismo que
 * el USB: órdenes, sucesos y paquetes ACL enteros (tr_envia y tr_recibe de
 * servicio.c, cuando el adaptador es el de la UART).
 *
 *  - cada paquete va entre dos C0h, con C0h y DBh escapados (SLIP: DBh DCh y
 *    DBh DDh) y una cabecera de 4 octetos: su número (seq, 3 bits), el
 *    último recibido (ack, 3 bits), si lleva CRC, si es «fiable», la clase
 *    (1 orden, 2 ACL, 4 suceso, 0 solo el ack, 15 lo del enlace), el largo
 *    (12 bits) y la suma (que todo sume FFh);
 *  - las órdenes y los ACL van «fiables»: numerados, hasta 4 sin contestar
 *    (la ventana), y si en 250 ms no llega su ack, otra vez;
 *  - antes de nada, el enlace: SYNC (01 7E) hasta que conteste (02 7D),
 *    luego CONFIG (03 FC y la ventana) hasta su respuesta (04 7B): activo.
 *
 * Los hechos (los números, los tiempos y el orden) son los de
 * drivers/bluetooth/hci_h5.c de Linux 6.6 (GPL-2.0 o posterior); el código
 * es nuestro.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "bt.h"

#define H5_ACK 0
#define H5_ORDEN 1
#define H5_ACL 2
#define H5_SUCESO 4
#define H5_ENLACE 15
#define H5_VENTANA 4
#define H5_REENVIO 25		/* 250 ms (H5_ACK_TIMEOUT) */
#define H5_SYNC_CADA 10		/* 100 ms (H5_SYNC_TIMEOUT) */
#define MAX_PAQ BT_MAX_PAQ	/* una orden (3 + 255) o un ACL (4 + 1021) */
#define N_COLA 8

static const u8 sync_req[2] = { 0x01, 0x7e }, sync_rsp[2] = { 0x02, 0x7d };
static const u8 conf_req[2] = { 0x03, 0xfc }, conf_rsp[2] = { 0x04, 0x7b };
static const u8 wakeup_req[2] = { 0x05, 0xfa }, woken_req[2] = { 0x06, 0xf9 }, sleep_req[2] = { 0x07, 0x78 };

static struct h5_paq {
	u8 clase;
	u16 n;
	u8 d[MAX_PAQ];
} cola[N_COLA];			/* los fiables: primero los mandados sin ack, luego los que esperan */
static int n_cola, n_sin_ack;	/* cuántos hay; de ellos, los mandados (los primeros) */

static struct {
	int estado;		/* 0 sin enlace, 1 SYNC contestado, 2 activo */
	u8 tx_seq, tx_ack, rx_ack, ventana;
	int ack_pendiente;
	u32 t_envio, t_enlace;
	/* lo que llega */
	u8 rx[4 + 0xfff + 2];
	int rx_n, rx_quiere, rx_fase, rx_esc;	/* fase: 0 buscando C0, 1 dentro */
	/* lo que ha llegado de la UART y aún no se ha mirado */
	u8 cru[1024];
	int cru_i, cru_n;
	/* los paquetes HCI enteros que han llegado, para tr_recibe */
	int l_ini, l_n;
	u32 enviados, recibidos, reenvios, malos, llenos;
} h5;
#define N_LISTOS 32
static struct { int de; u16 n; u8 d[MAX_PAQ]; } listos[N_LISTOS];

static int procesa(u32 espera);
static void relojes(void);

/* =========================================================== mandar */
static int pon_slip(u8 *s, int k, u8 c)
{
	if (c == 0xC0)
		s[k++] = 0xDB, s[k++] = 0xDC;
	else if (c == 0xDB)
		s[k++] = 0xDB, s[k++] = 0xDD;
	else
		s[k++] = c;
	return k;
}

/* un paquete a la UART: fiable (con su número) o no */
static int manda(u8 clase, const u8 *d, int n, int fiable, u8 seq)
{
	static u8 s[2 * (MAX_PAQ + 6) + 2];
	u8 h[4];
	int k = 0, i;

	h[0] = (h5.tx_ack & 7) << 3;
	if (fiable)
		h[0] |= 0x80 | (seq & 7);
	h[1] = clase | ((n & 0x0F) << 4);
	h[2] = n >> 4;
	h[3] = ~(h[0] + h[1] + h[2]);
	h5.ack_pendiente = 0;
	s[k++] = 0xC0;
	for (i = 0; i < 4; i++)
		k = pon_slip(s, k, h[i]);
	for (i = 0; i < n; i++)
		k = pon_slip(s, k, d[i]);
	s[k++] = 0xC0;
	h5.enviados++;
	if (bt_registro_todo)
		bt_log("H5: manda clase %u, %u octetos%s (seq %u, ack %u)\n", clase, n, fiable ? ", fiable" : "", seq & 7, h5.tx_ack);
	return ua_envia(s, k) == k ? 0 : -1;
}

/* lo que cabe en la ventana, a la UART */
static void bombea(void)
{
	while (h5.estado == 2 && n_sin_ack < n_cola && n_sin_ack < h5.ventana) {
		struct h5_paq *p = &cola[n_sin_ack];
		u8 seq = (h5.tx_seq + 0) & 7;
		manda(p->clase, p->d, p->n, 1, seq);
		h5.tx_seq = (h5.tx_seq + 1) & 7;
		n_sin_ack++;
		h5.t_envio = bt_tics();
	}
	if (h5.ack_pendiente)
		manda(H5_ACK, 0, 0, 0, 0);
}

int h5_envia(int clase, const u8 *d, int n)
{
	u8 c = clase == TR_ACL ? H5_ACL : H5_ORDEN;
	u32 t0 = bt_tics();

	if (n > MAX_PAQ || n < 1)
		return -1;
	if (h5.estado != 2) {
		bt_log("H5: sin enlace con el chip: no se manda nada\n");
		return -1;
	}
	/* (con la cola llena, se espera a que lleguen los ack) */
	while (n_cola >= N_COLA) {
		if (bt_tics() - t0 > 200) {
			bt_log("H5: el chip no contesta (la cola de salida, llena 2 s)\n");
			return -1;
		}
		if (procesa(0x80000001u) < 0)
			return -1;
	}
	cola[n_cola].clase = c;
	cola[n_cola].n = n;
	memcpy(cola[n_cola].d, d, n);
	n_cola++;
	bombea();
	return n;
}

/* el ack que llega: fuera los que ya tiene (como h5_pkt_cull) */
static void quita_vistos(void)
{
	int quitar = n_sin_ack, i;
	u8 seq = h5.tx_seq;

	while (quitar > 0) {
		if (h5.rx_ack == seq)
			break;
		quitar--;
		seq = (seq - 1) & 7;
	}
	if (quitar <= 0)
		return;
	for (i = quitar; i < n_cola; i++)
		cola[i - quitar] = cola[i];
	n_cola -= quitar;
	n_sin_ack -= quitar;
	h5.t_envio = bt_tics();
}

/* ============================================================ el enlace */
static void enlace(const u8 *d, int n)
{
	if (n < 2)
		return;
	if (!memcmp(d, sync_req, 2)) {
		if (h5.estado == 2) {
			/* (como h5_peer_reset: los números, de cero; lo que no había
			 * llegado, perdido) */
			bt_log("H5: el chip ha vuelto a empezar (SYNC con el enlace activo): el enlace, de nuevo\n");
			h5.tx_seq = h5.tx_ack = h5.rx_ack = 0;
			n_cola = n_sin_ack = 0;
			h5.estado = 0;
		}
		manda(H5_ENLACE, sync_rsp, 2, 0, 0);
	} else if (!memcmp(d, sync_rsp, 2)) {
		u8 c[3] = { 0x03, 0xfc, H5_VENTANA };
		if (h5.estado == 0)
			bt_log("H5: el chip contesta (SYNC): se le manda CONFIG\n");
		if (h5.estado != 2)
			h5.estado = 1;
		manda(H5_ENLACE, c, 3, 0, 0);
	} else if (!memcmp(d, conf_req, 2)) {
		u8 c[3] = { 0x03, 0xfc, H5_VENTANA };
		manda(H5_ENLACE, conf_rsp, 2, 0, 0);
		manda(H5_ENLACE, c, 3, 0, 0);
	} else if (!memcmp(d, conf_rsp, 2)) {
		h5.ventana = n > 2 && (d[2] & 7) ? d[2] & 7 : H5_VENTANA;
		if (h5.estado != 2)
			bt_log("H5: enlace activo (ventana de %u)\n", h5.ventana);
		h5.estado = 2;
		bombea();
	} else if (!memcmp(d, wakeup_req, 2)) {
		manda(H5_ENLACE, woken_req, 2, 0, 0);
	} else if (!memcmp(d, sleep_req, 2) || !memcmp(d, woken_req, 2)) {
		/* (dormir: no se le deja; se le despierta al mandar) */
	}
}

/* ============================================================ recibir */
static void paquete(void)
{
	const u8 *h = h5.rx;
	int clase = h[1] & 0x0F, n = ((h[1] >> 4) & 0x0F) | (h[2] << 4);

	/* (con la cola de lo llegado llena —se está esperando sitio para mandar,
	 * en h5_envia—, un suceso o un ACL no se queda: no se da por recibido y
	 * el chip lo mandará otra vez; pero su ack sí vale, que es lo que deja
	 * sitio para mandar. Antes se dejaba de leer y se atascaban los dos) */
	if ((clase == H5_SUCESO || clase == H5_ACL) && h5.l_n >= N_LISTOS) {
		h5.rx_ack = (h[0] >> 3) & 7;
		quita_vistos();
		h5.llenos++;
		return;
	}
	if (h[0] & 0x80) {
		h5.tx_ack = (h5.tx_ack + 1) & 7;
		h5.ack_pendiente = 1;
	}
	h5.rx_ack = (h[0] >> 3) & 7;
	quita_vistos();
	h5.recibidos++;
	if (clase == H5_SUCESO || clase == H5_ACL) {
		if (n > MAX_PAQ) {
			h5.malos++;
			return;
		}
		{
			int k = (h5.l_ini + h5.l_n) % N_LISTOS;
			memcpy(listos[k].d, h + 4, n);
			listos[k].n = n;
			listos[k].de = clase == H5_SUCESO ? DE_INTERRUPCION : DE_GRANEL;
			h5.l_n++;
		}
	} else if (clase == H5_ENLACE)
		enlace(h + 4, n);
}

/* un octeto ya sin SLIP */
static void octeto(u8 c)
{
	const u8 *h = h5.rx;

	if (h5.rx_n >= (int)sizeof h5.rx) {
		h5.rx_fase = 0;
		return;
	}
	h5.rx[h5.rx_n++] = c;
	if (h5.rx_n == 4) {
		int fiable = h[0] & 0x80, n = ((h[1] >> 4) & 0x0F) | (h[2] << 4);
		if (((h[0] + h[1] + h[2] + h[3]) & 0xFF) != 0xFF) {
			h5.malos++;
			if (h5.malos < 8)
				bt_log("H5: una cabecera con la suma mal: se tira\n");
			h5.rx_fase = 0;
			return;
		}
		if (fiable && (h[0] & 7) != h5.tx_ack) {
			/* (fuera de orden, o uno repetido: se tira y se dice qué se tiene) */
			h5.ack_pendiente = 1;
			h5.rx_fase = 0;
			return;
		}
		if (h5.estado != 2 && (h[1] & 0x0F) != H5_ENLACE) {
			h5.rx_fase = 0;
			return;
		}
		h5.rx_quiere = 4 + n + ((h[0] & 0x40) ? 2 : 0);
	}
	if (h5.rx_n >= 4 && h5.rx_n == h5.rx_quiere) {
		paquete();
		h5.rx_fase = 0;
	}
}

static void mira(u8 c)
{
	if (c == 0xC0) {
		/* (el principio o el final de uno; si estaba a medias, se tira) */
		if (h5.rx_fase == 1 && h5.rx_n > 0)
			h5.malos++;
		h5.rx_fase = 1;
		h5.rx_n = 0;
		h5.rx_quiere = 0;
		h5.rx_esc = 0;
		return;
	}
	if (h5.rx_fase != 1)
		return;
	if (h5.rx_esc) {
		h5.rx_esc = 0;
		if (c == 0xDC)
			c = 0xC0;
		else if (c == 0xDD)
			c = 0xDB;
		else {
			h5.malos++;
			h5.rx_fase = 0;
			return;
		}
	} else if (c == 0xDB) {
		h5.rx_esc = 1;
		return;
	}
	octeto(c);
}

/* los relojes: el SYNC y el CONFIG mientras no hay enlace; reenviar */
static void relojes(void)
{
	u32 t = bt_tics();

	if (h5.estado != 2) {
		if (t - h5.t_enlace >= H5_SYNC_CADA) {
			h5.t_enlace = t;
			if (h5.estado == 0)
				manda(H5_ENLACE, sync_req, 2, 0, 0);
			else {
				u8 c[3] = { 0x03, 0xfc, H5_VENTANA };
				manda(H5_ENLACE, c, 3, 0, 0);
			}
		}
		return;
	}
	if (n_sin_ack && t - h5.t_envio >= H5_REENVIO) {
		h5.reenvios++;
		if (h5.reenvios < 8 || bt_registro_todo)
			bt_log("H5: sin ack en 250 ms: se mandan otra vez %u (el primero: %s %04X, seq %u; el chip dijo ack %u)\n", n_sin_ack,
			       cola[0].clase == H5_ORDEN ? "la orden" : "ACL", cola[0].d[0] | cola[0].d[1] << 8, (h5.tx_seq - n_sin_ack) & 7, h5.rx_ack);
		h5.tx_seq = (h5.tx_seq - n_sin_ack) & 7;
		n_sin_ack = 0;
		bombea();
	}
	if (h5.ack_pendiente)
		manda(H5_ACK, 0, 0, 0, 0);
}

/* lo que llega de la UART (esperando hasta «espera»), por el H5: los
 * paquetes enteros, a «listos» (con «listos» lleno, los que no caben no se
 * dan por recibidos: paquete) */
static int procesa(u32 espera)
{
	int n;

	if (h5.cru_i >= h5.cru_n) {
		n = ua_recibe(h5.cru, sizeof h5.cru, espera);
		if (n < 0)
			return -1;
		h5.cru_i = 0;
		h5.cru_n = n;
	}
	while (h5.cru_i < h5.cru_n)
		mira(h5.cru[h5.cru_i++]);
	relojes();
	return 0;
}

int h5_recibe(u8 *d, int cabe, int *de, u32 espera)
{
	int n;

	if (!h5.l_n && procesa(espera) < 0)
		return -1;
	/* (AUDITORÍA 0.8.29, AP2-1) un paquete que no cabe en «d», entero fuera (y
	 * contado): antes se daba RECORTADO y sin avisar, junta() (hci.c) cogía lo
	 * que le faltaba del paquete siguiente y desde ahí los límites entre
	 * paquetes ya no coincidían (octetos de carga leídos como una cabecera ACL)
	 * hasta reiniciar. hci_recoge pide ya BT_MAX_PAQ, así que no debería pasar */
	while (h5.l_n && listos[h5.l_ini].n > cabe) {
		h5.malos++;
		bt_log("H5: un paquete de %u octetos no cabe en %u: se tira entero\n", listos[h5.l_ini].n, cabe);
		h5.l_ini = (h5.l_ini + 1) % N_LISTOS;
		h5.l_n--;
	}
	if (!h5.l_n)
		return 0;
	n = listos[h5.l_ini].n;
	memcpy(d, listos[h5.l_ini].d, n);
	*de = listos[h5.l_ini].de;
	h5.l_ini = (h5.l_ini + 1) % N_LISTOS;
	h5.l_n--;
	return n;
}

void h5_inicia(void)
{
	memset(&h5, 0, sizeof h5);
	n_cola = n_sin_ack = 0;
	h5.ventana = H5_VENTANA;
	h5.t_enlace = bt_tics() - H5_SYNC_CADA;
}

int h5_activo(void) { return h5.estado == 2; }

/* el enlace (SYNC y CONFIG), esperando hasta «tics»: 0 si está activo */
int h5_enlaza(u32 tics)
{
	u32 t0 = bt_tics();
	u8 b[MAX_PAQ];
	int de;

	while (h5.estado != 2 && bt_tics() - t0 < tics)
		h5_recibe(b, sizeof b, &de, 0x80000000u | 2);
	return h5.estado == 2 ? 0 : -1;
}

void h5_cuenta(u32 *enviados, u32 *recibidos, u32 *reenvios, u32 *malos)
{
	*enviados = h5.enviados, *recibidos = h5.recibidos, *reenvios = h5.reenvios, *malos = h5.malos;
}
