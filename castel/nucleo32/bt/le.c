/* le.c - (BLE) los ratones y teclados de Bluetooth de bajo consumo (BLE,
 * «HID sobre GATT», HOGP) en BT.BIN:
 *
 *  - conectar (LE Create Connection) con el que se quiere emparejar; los ya
 *    emparejados, solos: una lista de aceptados (la «white list») con todos
 *    los que no están conectados y una conexión pendiente que salta en cuanto
 *    uno de ellos se anuncia (el ratón que se despierta), como BlueZ;
 *  - emparejar con el SMP de antes («LE Legacy»: el que saben todos los
 *    ratones y teclados BLE, y el único de la RTL8723BS, Bluetooth 4.0): Just
 *    Works con los que no tienen teclado (los ratones) y, con un teclado, un
 *    código de 6 cifras que se enseña en grande y se teclea en él («Passkey
 *    Entry»); la confirmación (c1) y la clave de corto plazo (s1) con el
 *    AES-128 de aes.c; cifrar (LE Start Encryption) y guardar la clave de
 *    largo plazo que da el aparato (LTK, EDIV y Rand, a BT.INI);
 *  - GATT: el servicio HID (1812h), sus características (el modo de
 *    protocolo, 2A4Eh; la entrada de arranque del teclado, 2A22h, y la del
 *    ratón, 2A33h) y su descriptor de avisos (2902h); el protocolo de
 *    arranque (2A4Eh = 0) y los avisos encendidos: lo que manda (las
 *    notificaciones) va al núcleo como un teclado o un ratón más (la 244).
 *
 * Los números (las órdenes, los sucesos, el ATT, el SMP) son los de la norma
 * (Bluetooth Core 5.3, volumen 3, partes F, G y H; volumen 4, parte E, 7.8;
 * HOGP 1.0); el orden de los pasos, el de BlueZ (net/bluetooth/smp.c,
 * profiles/input/hog-lib.c). El código es nuestro.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "bt.h"

void smp_c1(const u8 k[16], const u8 r[16], const u8 preq[7], const u8 pres[7], u8 iat, const u8 ia[6], u8 rat, const u8 ra[6], u8 sale[16]);
void smp_s1(const u8 k[16], const u8 srand_[16], const u8 mrand[16], u8 sale[16]);

#define OP_LE_CREATE_CONN 0x200D
#define OP_LE_CREATE_CANCEL 0x200E
#define OP_LE_CLEAR_WL 0x2010
#define OP_LE_ADD_WL 0x2011
#define OP_LE_START_ENC 0x2019
#define OP_LE_SCAN_ENABLE 0x200C

#define CID_ATT 0x0004
#define CID_LE_SENALES 0x0005
#define CID_SMP 0x0006

/* los pasos del GATT (a->le_paso) */
#define G_NADA 0
#define G_SERVICIOS 1
#define G_CARACT 2
#define G_CCCD 3
#define G_ESCRIBE 4
#define G_LISTO 5

static u16 le16(const u8 *p) { return p[0] | (p[1] << 8); }
static void pon16(u8 *p, u16 v) { p[0] = v, p[1] = v >> 8; }

static struct {
	struct aparato *a;
	u8 preq[7], pres[7], tk[16], mrand[16], sconf[16];
	int paso;		/* 0 nada, 1 petición mandada, 2 confirmación mandada, 3 aleatorio mandado, 4 cifrando, 5 esperando las claves */
	u32 desde;
} smp;
static int pendiente;		/* una LE Create Connection sin contestar: 1 la de emparejar, 2 la de la lista */
static u32 pendiente_desde;
static struct aparato *quiere;	/* el de la de emparejar */
static u32 crear_en;		/* (Bluetooth-3) cuándo mandarla: tras dar tiempo a WIFI.BIN para dejar la antena */
static int reintentos;

/* ================================================================ mandar */
static int manda(struct aparato *a, u16 cid, const u8 *d, int n)
{
	u8 b[80];

	if (n > 70)
		return -1;
	pon16(b, n);
	pon16(b + 2, cid);
	memcpy(b + 4, d, n);
	return hci_acl(a->handle, b, 4 + n);
}

static void att(struct aparato *a, const u8 *d, int n)
{
	if (bt_registro_todo)
		bt_log("ATT: manda %02X (%u octetos) a %s\n", d[0], n, bt_dir_corta(a->dir));
	manda(a, CID_ATT, d, n);
	a->desde = bt_tics();
}

static void falla_smp(struct aparato *a, u8 motivo, const char *por)
{
	u8 d[2] = { 0x05, motivo };	/* Pairing Failed */

	manda(a, CID_SMP, d, 2);
	smp.paso = 0, smp.a = 0;
	bt_fallo(a, por);
}

/* ============================================================== conectar */
static void crea(const u8 *dir, u8 tipo, int lista)
{
	u8 p[25];

	memset(p, 0, sizeof p);
	pon16(p, 0x0060);		/* buscar: cada 60 ms, todo el rato (como Linux al conectar) */
	pon16(p + 2, 0x0060);
	p[4] = lista ? 1 : 0;		/* con la lista de aceptados, o a ese */
	p[5] = tipo;
	if (dir)
		memcpy(p + 6, dir, 6);
	p[12] = 0;			/* nuestra dirección: la pública */
	/* (Bluetooth-3: el Acer daba 3Eh, «no ha llegado a hacerse») cada 7,5 a
	 * 30 ms, sin latencia, 4 s sin oírse, CE 0: lo que admite cualquier
	 * ratón (Linux: 30 a 50 ms); la nuestra, pública, y la suya, la que
	 * dio su anuncio */
	pon16(p + 13, 0x0006);
	pon16(p + 15, 0x0018);
	pon16(p + 17, 0);
	pon16(p + 19, 0x0190);
	bt_log("BLE: LE Create Connection a %s (tipo de dirección %s), %s; cada 7,5-30 ms, supervisión 4 s\n", dir ? bt_dir_corta(dir) : "(la lista)",
	       tipo ? "al azar" : "pública", lista ? "con la lista de aceptados" : "a ese");
	hci_manda(OP_LE_CREATE_CONN, p, 25);
	pendiente = lista ? 2 : 1;
	pendiente_desde = bt_tics();
}

static void cancela(void)
{
	if (pendiente) {
		hci_manda(OP_LE_CREATE_CANCEL, 0, 0);
		pendiente = 0;
	}
}

/* (hci.c) antes de buscar o de una orden que no puede ir con la conexión pendiente */
void le_para(void)
{
	cancela();
}

void le_orden_falla(u16 op)
{
	if (op == OP_LE_CREATE_CONN) {
		pendiente = 0;
		if (quiere)
			bt_fallo(quiere, "el adaptador no deja conectar por BLE");
		quiere = 0;
	}
}

int le_empareja(struct aparato *a)
{
	cancela();
	quiere = a;
	a->quiere_emparejar = 1;
	a->le_clave = 0;
	a->estado = A_CONECTANDO;
	a->desde = bt_tics();
	bt_em(EM_EN_CURSO, a, 0);
	bt_log("Emparejar con %s (%s), por BLE (anuncios: %s%s%s%s%s)\n", bt_dir_corta(a->dir), a->nombre[0] ? a->nombre : "sin nombre",
	       a->le_adv & 1 ? "ADV_IND " : "", a->le_adv & 2 ? "DIRIGIDO " : "", a->le_adv & 12 ? "sin conexión " : "", a->le_adv & 32 ? "extendido " : "",
	       a->le_adv ? "" : "ninguno visto");
	if (a->le_adv && !(a->le_adv & 3))
		bt_log("BLE: %s solo se anuncia para que lo vean, no para conectar: no está en modo de emparejar\n", bt_dir_corta(a->dir));
	else if ((a->le_adv & 2) && !(a->le_adv & 1))
		bt_log("BLE: %s se anuncia DIRIGIDO a un equipo (el último con el que estuvo): si no es este, no se dejará; póngalo en modo de emparejar (o bórrelo de ese equipo)\n",
		       bt_dir_corta(a->dir));
	reintentos = 0;
	if (a->conectado && a->le_con) {
		/* (ya conectado: directamente al SMP) */
		struct aparato *x = a;
		u8 d[7] = { 0x01, 0x00, 0x00, 0x05, 16, 0x00, 0x01 };
		smp.a = x, smp.paso = 1, smp.desde = bt_tics();
		memcpy(smp.preq, d, 7);
		manda(x, CID_SMP, d, 7);
		return 0;
	}
	/* (Bluetooth-3) 1,5 s: WIFI.BIN ve «emparejando» (la 245) cada segundo y
	 * deja la antena al Bluetooth; conectar antes, con la antena por turnos,
	 * no llegaba a hacerse (3Eh) */
	crear_en = bt_tics() + 150;
	return 0;
}

/* ================================================== el GATT: el servicio HID */
static void gatt_empieza(struct aparato *a)
{
	u8 d[7] = { 0x10 };		/* Read By Group Type: los servicios primarios (2800h) */

	a->le_paso = G_SERVICIOS;
	a->g_ini = a->g_fin = 0;
	a->h_proto = a->h_kb = a->h_ms = a->h_cccd = 0;
	a->g_cur = 1;
	a->estado = A_SDP;
	pon16(d + 1, 1);
	pon16(d + 3, 0xFFFF);
	pon16(d + 5, 0x2800);
	att(a, d, 7);
}

static void gatt_caract(struct aparato *a)
{
	u8 d[7] = { 0x08 };		/* Read By Type: las características (2803h) */

	a->le_paso = G_CARACT;
	pon16(d + 1, a->g_cur);
	pon16(d + 3, a->g_fin);
	pon16(d + 5, 0x2803);
	att(a, d, 7);
}

static void gatt_cccd(struct aparato *a)
{
	u8 d[5] = { 0x04 };		/* Find Information: los descriptores de la entrada */
	u16 h = a->h_kb ? a->h_kb : a->h_ms;

	a->le_paso = G_CCCD;
	a->g_cur = h + 1;
	pon16(d + 1, h + 1);
	pon16(d + 3, a->g_fin);
	att(a, d, 5);
}

static void gatt_escribe(struct aparato *a)
{
	u8 d[5];

	/* el protocolo de arranque (Write Command: sin respuesta) */
	if (a->h_proto) {
		d[0] = 0x52;
		pon16(d + 1, a->h_proto);
		d[3] = 0x00;
		att(a, d, 4);
	}
	/* los avisos de la entrada (Write Request: con respuesta) */
	a->le_paso = G_ESCRIBE;
	d[0] = 0x12;
	pon16(d + 1, a->h_cccd);
	d[3] = 0x01, d[4] = 0x00;
	att(a, d, 5);
}

static void gatt_listo(struct aparato *a)
{
	a->le_paso = G_LISTO;
	a->estado = A_LISTO;
	a->es_hid = 1;
	a->boot = 1;
	a->protocolo = 0;
	a->hid_clase = a->h_kb ? HID_TECLADO : HID_RATON;
	bt_log("HID listo: %s (%s), por BLE (GATT), con el protocolo de arranque\n", bt_dir_corta(a->dir),
	       a->nombre[0] ? a->nombre : "sin nombre");
	bt_guarda();
	bt_estado_cambia();
}

/* lo que contesta el GATT del aparato */
static void att_llega(struct aparato *a, const u8 *d, int n)
{
	int i, l;

	if (n < 1)
		return;
	if (bt_registro_todo)
		bt_log("ATT: llega %02X (%u octetos) de %s\n", d[0], n, bt_dir_corta(a->dir));
	/* las notificaciones: lo que teclea o mueve */
	if (d[0] == 0x1B && n >= 3) {
		u16 h = le16(d + 1);
		int r;
		if (a->le_paso != G_LISTO)
			return;
		if (h == a->h_kb && n >= 3 + 8) {
			if (a->r_tec < 0) {
				if ((r = l2_ranura_libre()) < 0)
					return;
				a->r_tec = r;
				bt_hid(HID_ALTA, a->r_tec, HID_TECLADO, 0, 0);
				bt_log("un teclado BLE (ranura %u), con el protocolo de arranque\n", r);
			}
			bt_hid(HID_INFORME, a->r_tec, HID_TECLADO, d + 3, 8);
		} else if (h == a->h_ms && n >= 3 + 3) {
			if (a->r_rat < 0) {
				if ((r = l2_ranura_libre()) < 0)
					return;
				a->r_rat = r;
				bt_hid(HID_ALTA, a->r_rat, HID_RATON, 0, 0);
				bt_log("un ratón BLE (ranura %u), con el protocolo de arranque\n", r);
			}
			bt_hid(HID_INFORME, a->r_rat, HID_RATON, d + 3, n - 3);
		}
		return;
	}
	if (d[0] == 0x1D && n >= 3) {	/* (una indicación: su confirmación) */
		u8 c[1] = { 0x1E };
		att(a, c, 1);
		return;
	}
	if (d[0] == 0x02 && n >= 3) {	/* (nos pregunta la MTU: la mínima) */
		u8 c[3] = { 0x03, 23, 0 };
		att(a, c, 3);
		return;
	}
	/* (Bluetooth-4) lo que el aparato le pregunta a nuestro GATT (no tenemos
	 * nada): «no hay» a las búsquedas y «no se sabe» a lo demás; muchos
	 * ratones preguntan antes de emparejar y, sin respuesta, cortan */
	if (d[0] == 0x04 || d[0] == 0x06 || d[0] == 0x08 || d[0] == 0x0A || d[0] == 0x0C || d[0] == 0x0E || d[0] == 0x10 ||
	    d[0] == 0x12 || d[0] == 0x16 || d[0] == 0x18 || d[0] == 0x20) {
		u8 c[5] = { 0x01, d[0], n >= 3 ? d[1] : 0, n >= 3 ? d[2] : 0,
			    d[0] == 0x04 || d[0] == 0x06 || d[0] == 0x08 || d[0] == 0x10 ? 0x0A : d[0] == 0x0A || d[0] == 0x0C || d[0] == 0x12 ? 0x01 : 0x06 };
		bt_log("ATT: %s pregunta a nuestro GATT (%02X): no hay nada (error %02X)\n", bt_dir_corta(a->dir), d[0], c[4]);
		att(a, c, 5);
		return;
	}
	if (d[0] == 0x01 && n >= 5) {
		/* un error: «no hay más» acaba cada búsqueda */
		u8 cod = d[4];
		if (cod != 0x0A) {
			bt_log("GATT de %s: error %02X a la petición %02X\n", bt_dir_corta(a->dir), cod, d[1]);
			if (cod == 0x05 || cod == 0x0F)
				bt_log("GATT de %s: pide estar emparejado y cifrado\n", bt_dir_corta(a->dir));
		}
		switch (a->le_paso) {
		case G_SERVICIOS:
			if (!a->g_ini) {
				bt_log("%s no tiene el servicio HID (1812h): no es un teclado ni un ratón\n", bt_dir_corta(a->dir));
				a->le_paso = G_NADA;
				a->estado = A_LISTO;
				return;
			}
			a->g_cur = a->g_ini;
			gatt_caract(a);
			return;
		case G_CARACT:
			if (!a->h_kb && !a->h_ms) {
				bt_log("HID de %s, por BLE: sin la entrada de arranque (2A22h ni 2A33h): solo el protocolo de informes, que no se sabe todavía\n",
				       bt_dir_corta(a->dir));
				bt_aviso("Ese aparato BLE no tiene el protocolo de arranque: todavía no se sabe llevar");
				a->le_paso = G_NADA;
				a->estado = A_LISTO;
				return;
			}
			gatt_cccd(a);
			return;
		case G_CCCD:
			bt_log("HID de %s, por BLE: su entrada no tiene el descriptor de avisos (2902h)\n", bt_dir_corta(a->dir));
			a->le_paso = G_NADA;
			a->estado = A_LISTO;
			return;
		case G_ESCRIBE:
			bt_log("HID de %s, por BLE: no deja encender los avisos (%02X)\n", bt_dir_corta(a->dir), cod);
			a->le_paso = G_NADA;
			a->estado = A_LISTO;
			return;
		}
		return;
	}
	switch (a->le_paso) {
	case G_SERVICIOS:
		/* 11h: el largo de cada uno y (inicio, fin, UUID) */
		if (d[0] != 0x11 || n < 2 || !(l = d[1]) || l < 6)
			return;
		for (i = 2; i + l <= n; i += l) {
			u16 ini = le16(d + i), fin = le16(d + i + 2);
			if (l == 6 && le16(d + i + 4) == 0x1812 && !a->g_ini)
				a->g_ini = ini, a->g_fin = fin;
			a->g_cur = fin;
		}
		if (a->g_cur == 0xFFFF || a->g_ini) {
			if (!a->g_ini) {
				bt_log("%s no tiene el servicio HID (1812h)\n", bt_dir_corta(a->dir));
				a->le_paso = G_NADA;
				a->estado = A_LISTO;
				return;
			}
			bt_log("GATT de %s: el servicio HID, de %04X a %04X\n", bt_dir_corta(a->dir), a->g_ini, a->g_fin);
			a->g_cur = a->g_ini;
			gatt_caract(a);
		} else {
			u8 q[7] = { 0x10 };
			pon16(q + 1, a->g_cur + 1);
			pon16(q + 3, 0xFFFF);
			pon16(q + 5, 0x2800);
			att(a, q, 7);
		}
		return;
	case G_CARACT:
		/* 09h: el largo (7) y (la declaración, sus permisos, su valor, su UUID) */
		if (d[0] != 0x09 || n < 2 || (l = d[1]) < 7)
			return;
		for (i = 2; i + l <= n; i += l) {
			u16 decl = le16(d + i), val = le16(d + i + 3), u = l == 7 ? le16(d + i + 5) : 0;
			if (u == 0x2A4E)
				a->h_proto = val;
			else if (u == 0x2A22)
				a->h_kb = val;
			else if (u == 0x2A33)
				a->h_ms = val;
			a->g_cur = decl;
		}
		if (a->g_cur >= a->g_fin) {
			u8 e[5] = { 0x01, 0x08, 0, 0, 0x0A };
			att_llega(a, e, 5);
			return;
		}
		a->g_cur++;
		gatt_caract(a);
		return;
	case G_CCCD:
		/* 05h: el formato (1: UUID de 16 bits) y (asa, UUID) */
		if (d[0] != 0x05 || n < 2 || d[1] != 1)
			return;
		for (i = 2; i + 4 <= n; i += 4) {
			u16 h = le16(d + i), u = le16(d + i + 2);
			if (u == 0x2902) {
				a->h_cccd = h;
				bt_log("GATT de %s: la entrada de arranque del %s en %04X (avisos en %04X)%s\n", bt_dir_corta(a->dir),
				       a->h_kb ? "teclado" : "ratón", a->h_kb ? a->h_kb : a->h_ms, h, a->h_proto ? "; el modo de protocolo" : "");
				gatt_escribe(a);
				return;
			}
			if (u == 0x2803)	/* (otra característica: ya no es suyo) */
				break;
		}
		{
			u8 e[5] = { 0x01, 0x04, 0, 0, 0x0A };
			att_llega(a, e, 5);
		}
		return;
	case G_ESCRIBE:
		if (d[0] == 0x13)
			gatt_listo(a);
		return;
	}
}

/* ==================================================================== SMP */
static void smp_llega(struct aparato *a, const u8 *d, int n)
{
	u8 c[17], m[16];
	int i;

	if (n < 1)
		return;
	if (d[0] == 0x05 && n >= 2) {
		smp.paso = 0, smp.a = 0;
		bt_log("SMP: %s no quiere emparejar (motivo %02X)\n", bt_dir_corta(a->dir), d[1]);
		bt_fallo(a, d[1] == 0x04 ? "no se ha aceptado el código" : d[1] == 0x05 ? "no admite emparejar" : "lo ha rechazado");
		return;
	}
	if (d[0] == 0x0B && n >= 2) {
		/* Security Request: el aparato pide cifrar (si ya tiene la clave) o emparejar */
		bt_log("SMP: %s pide seguridad (Security Request, %02X)\n", bt_dir_corta(a->dir), d[1]);
		if (a->le_clave && !a->cifrado) {
			u8 p[28];
			pon16(p, a->handle);
			memcpy(p + 2, a->le_rand, 8);
			pon16(p + 10, a->le_ediv);
			memcpy(p + 12, a->le_ltk, 16);
			hci_manda(OP_LE_START_ENC, p, 28);
		} else if (!smp.a || smp.a != a || smp.paso == 0) {
			/* (Bluetooth-4) sin clave: el Pairing Request (otra vez, si hace falta) */
			u8 q[7] = { 0x01, 0x00, 0x00, 0x05, 16, 0x00, 0x01 };
			smp.a = a, smp.paso = 1, smp.desde = bt_tics();
			memcpy(smp.preq, q, 7);
			manda(a, CID_SMP, q, 7);
		}
		return;
	}
	if (smp.a != a)
		return;
	switch (d[0]) {
	case 0x02:		/* Pairing Response */
		if (smp.paso != 1 || n < 7)
			return;
		memcpy(smp.pres, d, 7);
		memset(smp.tk, 0, 16);
		/* el método (la tabla de la norma, con nosotros «solo pantalla»):
		 * con un teclado y el MITM de alguno de los dos, el código; si no, Just Works */
		if ((d[1] == 0x02 || d[1] == 0x04) && ((d[3] | smp.preq[3]) & 0x04)) {
			u32 codigo;
			bt_azar(&codigo, 4);
			codigo = 100000 + codigo % 900000;
			smp.tk[0] = codigo, smp.tk[1] = codigo >> 8, smp.tk[2] = codigo >> 16;
			bt_log("SMP: el código, a teclear en %s\n", bt_dir_corta(a->dir));
			bt_em(EM_TECLEAR, a, codigo);
		} else
			bt_log("SMP: %s, Just Works\n", bt_dir_corta(a->dir));
		bt_azar(smp.mrand, 16);
		smp_c1(smp.tk, smp.mrand, smp.preq, smp.pres, 0, bt.dir, a->le_tipo, a->dir, m);
		c[0] = 0x03;		/* Pairing Confirm */
		memcpy(c + 1, m, 16);
		manda(a, CID_SMP, c, 17);
		smp.paso = 2, smp.desde = bt_tics();
		return;
	case 0x03:		/* su Pairing Confirm: le damos nuestro aleatorio */
		if (smp.paso != 2 || n < 17)
			return;
		memcpy(smp.sconf, d + 1, 16);
		c[0] = 0x04;
		memcpy(c + 1, smp.mrand, 16);
		manda(a, CID_SMP, c, 17);
		smp.paso = 3, smp.desde = bt_tics();
		return;
	case 0x04:		/* su Pairing Random: comprobar y cifrar con la STK */
		if (smp.paso != 3 || n < 17)
			return;
		smp_c1(smp.tk, d + 1, smp.preq, smp.pres, 0, bt.dir, a->le_tipo, a->dir, m);
		if (memcmp(m, smp.sconf, 16)) {
			bt_log("SMP: la confirmación de %s no cuadra\n", bt_dir_corta(a->dir));
			falla_smp(a, 0x04, "no se ha aceptado el código");
			return;
		}
		smp_s1(smp.tk, d + 1, smp.mrand, m);
		{
			u8 p[28];
			pon16(p, a->handle);
			memset(p + 2, 0, 10);	/* Rand y EDIV a 0: la STK */
			memcpy(p + 12, m, 16);
			hci_manda(OP_LE_START_ENC, p, 28);
		}
		memset(m, 0, 16);
		memset(smp.tk, 0, 16);
		smp.paso = 4, smp.desde = bt_tics();
		a->estado = A_CIFRANDO;
		return;
	case 0x06:		/* Encryption Information: su LTK */
		if (n >= 17)
			memcpy(a->le_ltk, d + 1, 16);
		return;
	case 0x07:		/* Master Identification: su EDIV y su Rand: emparejado */
		if (n < 11)
			return;
		a->le_ediv = le16(d + 1);
		memcpy(a->le_rand, d + 3, 8);
		a->le_clave = 1;
		a->emparejado = 1;
		a->tipo_clave = 0x10;	/* (BLE) */
		smp.paso = 0, smp.a = 0;
		bt_log("Clave de largo plazo (LTK) nueva para %s, por BLE (no se escribe aquí)\n", bt_dir_corta(a->dir));
		bt_guarda();
		{
			char t[100];
			formatear(t, sizeof t, "Emparejado con %s", a->nombre[0] ? a->nombre : "un aparato BLE");
			bt_aviso(t);
		}
		bt_em(EM_BIEN, a, 0);
		a->quiere_emparejar = 0;
		gatt_empieza(a);
		return;
	case 0x08:		/* Identity Information (su IRK): no se usa */
	case 0x09:
		return;
	}
	(void)i;
}

/* =========================================================== de hci.c */
/* el suceso LE Connection Complete (el subsuceso 01h, sin el 3Eh) */
void le_conectado(const u8 *p, int l)
{
	struct aparato *a;
	u8 st;

	if (l < 19)
		return;
	st = p[1];
	pendiente = 0;
	a = bt_aparato(p + 6, 0);
	if (st) {
		if (st != 0x02 && quiere)
			bt_fallo(quiere, "no se ha podido conectar");
		if (st != 0x02)
			bt_log("BLE: no se ha podido conectar (%02X)\n", st);
		quiere = 0;
		return;
	}
	if (!a) {
		/* (uno que no se conoce: fuera) */
		u8 d[3];
		pon16(d, le16(p + 2) & 0x0FFF);
		d[2] = 0x13;
		hci_manda(0x0406, d, 3);
		return;
	}
	a->handle = le16(p + 2) & 0x0FFF;
	a->conectado = 1;
	a->le_con = 1;
	a->le = 1;
	a->cifrado = 0;
	a->r_tec = a->r_rat = -1;
	a->le_paso = G_NADA;
	a->desde = bt_tics();
	bt_log("Conectado por BLE con %s (%s): intervalo %u (x1,25 ms), latencia %u, supervisión %u0 ms\n", bt_dir_corta(a->dir),
	       a->nombre[0] ? a->nombre : "sin nombre", p[12] | p[13] << 8, p[14] | p[15] << 8, p[16] | p[17] << 8);
	{
		/* (Bluetooth-4) lo que hace Linux al conectar: sus rasgos y su versión */
		u8 q[2];
		pon16(q, a->handle);
		hci_manda(0x2016, q, 2);
		hci_manda(0x041D, q, 2);
	}
	if (a == quiere && a->quiere_emparejar) {
		u8 d[7] = { 0x01, 0x00, 0x00, 0x05, 16, 0x00, 0x01 };	/* solo pantalla, sin OOB, enlazar + MITM, 16, nosotros nada, él su LTK */
		quiere = 0;
		smp.a = a, smp.paso = 1, smp.desde = bt_tics();
		memcpy(smp.preq, d, 7);
		a->estado = A_AUTENTICANDO;
		manda(a, CID_SMP, d, 7);
	} else if (a->le_clave) {
		u8 q[28];
		pon16(q, a->handle);
		memcpy(q + 2, a->le_rand, 8);
		pon16(q + 10, a->le_ediv);
		memcpy(q + 12, a->le_ltk, 16);
		a->estado = A_CIFRANDO;
		hci_manda(OP_LE_START_ENC, q, 28);
	} else {
		a->estado = A_NADA;
	}
	bt_estado_cambia();
}

/* el cifrado de una conexión BLE (de hci.c: Encryption Change) */
void le_cifrado(struct aparato *a, int bien)
{
	if (!bien) {
		bt_log("Cifrado BLE con %s: no%s\n", bt_dir_corta(a->dir), a->le_clave ? " (¿se ha olvidado de nosotros? hay que emparejarlo otra vez)" : "");
		if (smp.a == a || a->quiere_emparejar)
			falla_smp(a, 0x08, "no se ha podido cifrar");
		else
			hci_manda(0x0406, (u8[]){ a->handle, a->handle >> 8, 0x05 }, 3);
		return;
	}
	a->cifrado = 1;
	bt_log("Cifrado BLE con %s\n", bt_dir_corta(a->dir));
	if (smp.a == a && smp.paso == 4) {
		/* (ahora nos da su LTK, su EDIV y su Rand) */
		smp.paso = 5, smp.desde = bt_tics();
		return;
	}
	gatt_empieza(a);
}

int le_desconectado(struct aparato *a, int motivo)
{
	int otra = smp.a == a || a->quiere_emparejar;

	if (smp.a == a)
		smp.a = 0, smp.paso = 0;
	a->le_con = 0;
	a->le_paso = G_NADA;
	/* (Bluetooth-3) 3Eh: la conexión no ha llegado a hacerse: otra vez (2) */
	if (motivo == 0x3E && otra && reintentos < 2) {
		reintentos++;
		bt_log("BLE: con %s no se ha llegado a conectar (3Eh): otra vez (%u de 2)\n", bt_dir_corta(a->dir), reintentos);
		quiere = a;
		a->quiere_emparejar = 1;
		a->estado = A_CONECTANDO;
		a->desde = bt_tics();
		crear_en = bt_tics() + 50;
		return 1;
	}
	return 0;
}

/* lo que llega por L2CAP de una conexión BLE (los canales fijos) */
/* (Bluetooth-4) las señales de L2CAP por LE: la petición de cambiar los
 * parámetros de la conexión (si no se contesta, muchos ratones cortan con
 * 13h): se acepta y se pide al adaptador; lo demás, «no se entiende» */
static void senal_le(struct aparato *a, const u8 *d, int n)
{
	u8 r[16], q[14];

	if (n < 4)
		return;
	bt_log("BLE: señal L2CAP %02X de %s (%u octetos)\n", d[0], bt_dir_corta(a->dir), n);
	if (d[0] == 0x12 && n >= 12) {
		r[0] = 0x13, r[1] = d[1], r[2] = 2, r[3] = 0, r[4] = 0, r[5] = 0;	/* aceptada */
		manda(a, CID_LE_SENALES, r, 6);
		pon16(q, a->handle);
		memcpy(q + 2, d + 4, 8);	/* mín, máx, latencia, supervisión */
		pon16(q + 10, 0), pon16(q + 12, 0);
		hci_manda(0x2013, q, 14);
		bt_log("BLE: %s pide intervalo %u-%u (x1,25 ms), latencia %u, supervisión %u0 ms: aceptado\n", bt_dir_corta(a->dir),
		       d[4] | d[5] << 8, d[6] | d[7] << 8, d[8] | d[9] << 8, d[10] | d[11] << 8);
		return;
	}
	if (d[0] & 1)
		return;		/* (una respuesta) */
	r[0] = 0x01, r[1] = d[1], r[2] = 2, r[3] = 0, r[4] = 0, r[5] = 0;	/* Command Reject: no se entiende */
	manda(a, CID_LE_SENALES, r, 6);
}

/* los subsucesos LE que no son anuncios ni la conexión */
void le_suceso(const u8 *p, int l)
{
	struct aparato *a = 0;
	int i;
	u16 h = l >= 4 ? (p[2] | p[3] << 8) & 0x0FFF : 0xFFFF;

	for (i = 0; i < MAX_APARATOS; i++)
		if (aparatos[i].usado && aparatos[i].conectado && aparatos[i].le_con && aparatos[i].handle == h)
			a = &aparatos[i];
	switch (p[0]) {
	case 0x03:
		if (l >= 10)
			bt_log("BLE: Connection Update Complete (%02X): intervalo %u, latencia %u, supervisión %u0 ms\n", p[1], p[4] | p[5] << 8,
			       p[6] | p[7] << 8, p[8] | p[9] << 8);
		break;
	case 0x04:
		if (l >= 12)
			bt_log("BLE: Read Remote Features Complete (%02X): %02X %02X %02X %02X %02X %02X %02X %02X\n", p[1], p[4], p[5], p[6], p[7],
			       p[8], p[9], p[10], p[11]);
		break;
	case 0x05:
		bt_log("BLE: LTK Request (de esclavo): no se esperaba\n");
		break;
	case 0x06:
		/* Remote Connection Parameter Request: se acepta */
		if (l >= 12) {
			u8 q[14];
			memcpy(q, p + 2, 10);
			pon16(q + 10, 0), pon16(q + 12, 0);
			hci_manda(0x2020, q, 14);
			bt_log("BLE: el aparato pide otros parámetros (intervalo %u-%u): aceptados\n", p[4] | p[5] << 8, p[6] | p[7] << 8);
		}
		break;
	case 0x07:
		bt_log("BLE: Data Length Change\n");
		break;
	default:
		bt_log("BLE: subsuceso LE %02X (%u octetos)\n", p[0], l);
	}
	(void)a;
}

int le_llega(struct aparato *a, u16 cid, const u8 *d, int n)
{
	if (cid == CID_LE_SENALES) {
		senal_le(a, d, n);
		return 1;
	}
	if (cid == CID_ATT)
		att_llega(a, d, n);
	else if (cid == CID_SMP)
		smp_llega(a, d, n);
	else
		return 0;
	return 1;
}

int le_olvida(struct aparato *a)
{
	a->le_clave = 0;
	memset(a->le_ltk, 0, 16);
	memset(a->le_rand, 0, 8);
	a->le_ediv = 0;
	return 0;
}

/* cada vuelta: los relojes del SMP y la conexión pendiente con los emparejados */
void le_vuelta(void)
{
	u32 t = bt_tics();
	int i, n = 0;
	u8 p[7];

	if (smp.a && smp.paso && (int)(t - smp.desde) > (smp.paso == 2 ? 6000 : 3000)) {
		struct aparato *a = smp.a;
		bt_log("SMP: %s no contesta (en el paso %u)\n", bt_dir_corta(a->dir), smp.paso);
		falla_smp(a, 0x08, smp.paso == 2 ? "no se ha tecleado el código" : "no contesta");
	}
	if (crear_en && quiere && (int)(t - crear_en) >= 0) {
		crear_en = 0;
		bt_dice_antena("al conectar por BLE");
		crea(quiere->dir, quiere->le_tipo, 0);
	}
	if (pendiente == 1 && (int)(t - pendiente_desde) > 1500) {
		bt_log("BLE: %s no ha contestado a la conexión en 15 s (sus anuncios: %s%s%s): ¿está en modo de emparejar?\n", quiere ? bt_dir_corta(quiere->dir) : "?",
		       quiere && quiere->le_adv & 1 ? "ADV_IND " : "", quiere && quiere->le_adv & 2 ? "DIRIGIDO " : "", quiere && quiere->le_adv & 12 ? "sin conexión" : "");
		cancela();
		if (quiere)
			bt_fallo(quiere, "no contesta (¿está en modo de emparejar?)");
		quiere = 0;
	}
	if (pendiente || quiere || crear_en || smp.a || bt.buscando || bt.buscando_le || !bt.encendido || bt.em == EM_EN_CURSO || bt.em == EM_TECLEAR)
		return;
	/* los BLE emparejados que no están: a la lista de aceptados, y esperar a que se anuncien */
	for (i = 0; i < MAX_APARATOS; i++)
		if (aparatos[i].usado && aparatos[i].le && aparatos[i].le_clave && !aparatos[i].conectado)
			n++;
	if (!n)
		return;
	hci_manda(OP_LE_CLEAR_WL, 0, 0);
	for (i = 0; i < MAX_APARATOS; i++)
		if (aparatos[i].usado && aparatos[i].le && aparatos[i].le_clave && !aparatos[i].conectado) {
			p[0] = aparatos[i].le_tipo;
			memcpy(p + 1, aparatos[i].dir, 6);
			hci_manda(OP_LE_ADD_WL, p, 7);
		}
	{
		static u32 dicho;
		if (t - dicho > 6000 || !dicho) {
			dicho = t | 1;
			bt_log("BLE: esperando a %u emparejado%s (se conectan en cuanto se anuncian)\n", n, n == 1 ? "" : "s");
		}
	}
	crea(0, 0, 1);
}
