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

/* (AUDITORÍA 0.8.29, AP2-2) al cancelar (bt_cancela) o al olvidar (le_olvida): la
 * conexión pedida para emparejar «a» (0: cualquiera) y su SMP, fuera. Antes, al
 * cancelar, «quiere» y la LE Create Connection seguían: si el aparato conectaba
 * en los 15 s siguientes, se quedaba conectado sin clave y, con un Security
 * Request suyo, se emparejaba con Just Works sin que nadie lo pidiera */
void le_abandona(struct aparato *a)
{
	if (!a || quiere == a || pendiente == 2) {
		cancela();
		if (!a || quiere == a)
			quiere = 0, crear_en = 0;
	}
	if (smp.a && (!a || smp.a == a))
		smp.a = 0, smp.paso = 0;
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
/* (Bluetooth-5, como hogp de Linux) Las características del servicio HID, con
 * sus descriptores; el mapa de informes (2A4Bh, leído entero con Read Blob);
 * con mapa, el protocolo de informes y los avisos de TODAS las «Report»
 * (2A4Dh) de entrada (su Report Reference, 2908h, da su número y su clase);
 * sin mapa, el de arranque (2A22h, 2A33h). El ratón del Acer («BT5.0 Mouse»)
 * no mandaba nada por la entrada de arranque */
#define G_DESC 6
#define G_REF 7
#define G_MAPA 8
#define MAX_CAR 20
struct car {
	u16 decl, val, fin, uuid, cccd, ref;
	u8 props, rid, rtipo;
};
static struct gatt {
	struct aparato *a;
	int n, i, informes, mapa_n, notifs, cccd_i;
	struct car c[MAX_CAR];
	u8 mapa[MAX_DESC];
} gt[3];

static struct gatt *gatt_de(struct aparato *a, int nuevo)
{
	int k;

	for (k = 0; k < 3; k++)
		if (gt[k].a == a) {
			if (nuevo)
				memset(&gt[k], 0, sizeof gt[k]), gt[k].a = a;
			return &gt[k];
		}
	if (!nuevo)
		return 0;
	for (k = 0; k < 3; k++)
		if (!gt[k].a || !gt[k].a->conectado) {
			memset(&gt[k], 0, sizeof gt[k]);
			gt[k].a = a;
			return &gt[k];
		}
	memset(&gt[0], 0, sizeof gt[0]);
	gt[0].a = a;
	return &gt[0];
}

static void gatt_empieza(struct aparato *a)
{
	u8 d[7] = { 0x10 };		/* Read By Group Type: los servicios primarios (2800h) */

	gatt_de(a, 1);
	a->le_paso = G_SERVICIOS;
	a->g_ini = a->g_fin = 0;
	a->h_proto = a->h_kb = a->h_ms = a->h_cccd = 0;
	a->g_cur = 0;		/* (lo ya recorrido: nada; se pregunta desde la 1) */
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

static const char *nombre_uuid(u16 u)
{
	switch (u) {
	case 0x2A4E: return "Protocol Mode";
	case 0x2A22: return "Boot Keyboard Input";
	case 0x2A32: return "Boot Keyboard Output";
	case 0x2A33: return "Boot Mouse Input";
	case 0x2A4A: return "HID Information";
	case 0x2A4B: return "Report Map";
	case 0x2A4C: return "HID Control Point";
	case 0x2A4D: return "Report";
	}
	return "";
}

/* (AUDITORÍA 0.8.29, AP2-3) ¿lleva lo que se teclea o se mueve? (las Report y
 * las de arranque: sus valores no van a BT.LOG) */
static int aviso_secreto(u16 u)
{
	return u == 0x2A4D || u == 0x2A22 || u == 0x2A33 || u == 0x2A32;
}

/* ¿hace falta mirar sus descriptores? (las Report y las de arranque) */
static int con_descriptores(struct car *c)
{
	return c->uuid == 0x2A4D || c->uuid == 0x2A22 || c->uuid == 0x2A33;
}

static void gatt_siguiente(struct aparato *a);

static void gatt_desc(struct aparato *a)
{
	struct gatt *g = gatt_de(a, 0);
	u8 d[5] = { 0x04 };		/* Find Information */

	for (; g->i < g->n; g->i++)
		if (con_descriptores(&g->c[g->i]) && g->c[g->i].val < g->c[g->i].fin) {
			a->le_paso = G_DESC;
			a->g_cur = g->c[g->i].val + 1;	/* (AP2-9: desde dónde se pregunta) */
			pon16(d + 1, g->c[g->i].val + 1);
			pon16(d + 3, g->c[g->i].fin);
			att(a, d, 5);
			return;
		}
	g->i = 0;
	a->le_paso = G_REF;
	gatt_siguiente(a);
}

/* el mapa de informes: Read y luego Read Blob mientras llegue lleno */
static void gatt_mapa(struct aparato *a)
{
	struct gatt *g = gatt_de(a, 0);
	int k;
	u8 d[5];

	for (k = 0; k < g->n; k++)
		if (g->c[k].uuid == 0x2A4B)
			break;
	a->le_paso = G_MAPA;
	if (k >= g->n) {
		gatt_siguiente(a);
		return;
	}
	if (!g->mapa_n) {
		d[0] = 0x0A;
		pon16(d + 1, g->c[k].val);
		att(a, d, 3);
	} else {
		d[0] = 0x0C;
		pon16(d + 1, g->c[k].val);
		pon16(d + 3, g->mapa_n);
		att(a, d, 5);
	}
}

static int mapa_tiene(struct gatt *g, u8 uso)
{
	int k;

	for (k = 0; k + 3 < g->mapa_n; k++)
		if (g->mapa[k] == 0x05 && g->mapa[k + 1] == 0x01 && g->mapa[k + 2] == 0x09 && g->mapa[k + 3] == uso)
			return 1;
	return 0;
}

static void gatt_listo(struct aparato *a);

/* el CCCD siguiente que encender (Write Request; la respuesta, 13h, sigue) */
static void gatt_cccd_siguiente(struct aparato *a)
{
	struct gatt *g = gatt_de(a, 0);
	u8 d[5];

	for (; g->cccd_i < g->n; g->cccd_i++) {
		struct car *c = &g->c[g->cccd_i];
		int vale = c->cccd && (c->props & 0x10) &&
			   (g->informes ? c->uuid == 0x2A4D && c->rtipo == 1 : (c->uuid == 0x2A22 || c->uuid == 0x2A33));
		if (vale) {
			d[0] = 0x12;
			pon16(d + 1, c->cccd);
			d[3] = 0x01, d[4] = 0x00;
			a->le_paso = G_ESCRIBE;
			att(a, d, 5);
			g->cccd_i++;
			return;
		}
	}
	gatt_listo(a);
}

/* tras los descriptores: las Report Reference, el mapa, el modo y los avisos */
static void gatt_siguiente(struct aparato *a)
{
	struct gatt *g = gatt_de(a, 0);
	u8 d[4];
	int k;

	if (a->le_paso == G_REF) {
		for (; g->i < g->n; g->i++)
			if (g->c[g->i].ref) {
				d[0] = 0x0A;
				pon16(d + 1, g->c[g->i].ref);
				att(a, d, 3);
				return;
			}
		g->mapa_n = 0;
		gatt_mapa(a);
		return;
	}
	/* (tras el mapa) qué protocolo: con mapa de ratón, de mando, o sin
	 * entrada de arranque, el de informes; si no, el de arranque */
	g->informes = g->mapa_n > 0 && (mapa_tiene(g, 0x02) || mapa_tiene(g, 0x04) || mapa_tiene(g, 0x05) || (!a->h_kb && !a->h_ms));
	if (mapa_tiene(g, 0x04) || mapa_tiene(g, 0x05))
		a->mando = 1;
	if (!g->informes && !a->h_kb && !a->h_ms) {
		bt_log("HID de %s, por BLE: ni mapa de informes ni entrada de arranque: no se sabe llevar\n", bt_dir_corta(a->dir));
		a->le_paso = G_NADA;
		a->estado = A_LISTO;
		return;
	}
	if (g->mapa_n) {
		/* (el mapa, en BT.LOG) */
		for (k = 0; k < g->mapa_n; k += 48) {
			char h[100];
			int m = g->mapa_n - k > 48 ? 48 : g->mapa_n - k, j;
			for (j = 0; j < m; j++)
				formatear(h + 2 * j, 3, "%02X", g->mapa[k + j]);
			h[2 * m] = 0;
			bt_log("Mapa de informes de %s (%u-%u de %u): %s\n", bt_dir_corta(a->dir), k, k + m - 1, g->mapa_n, h);
		}
	}
	bt_log("HID de %s, por BLE: el protocolo %s\n", bt_dir_corta(a->dir), g->informes ? "de informes (con su mapa, como Linux)" : "de arranque");
	if (a->h_proto) {
		u8 w[4] = { 0x52 };
		pon16(w + 1, a->h_proto);
		w[3] = g->informes ? 0x01 : 0x00;	/* (Write Command: sin respuesta) */
		att(a, w, 4);
	}
	g->cccd_i = 0;
	gatt_cccd_siguiente(a);
}

static void gatt_listo(struct aparato *a)
{
	struct gatt *g = gatt_de(a, 0);

	a->le_paso = G_LISTO;
	a->estado = A_LISTO;
	a->es_hid = 1;
	a->boot = !(g && g->informes);
	a->protocolo = g && g->informes ? 1 : 0;
	a->hid_clase = a->mando ? 0 : g && g->informes ? (mapa_tiene(g, 0x06) && !mapa_tiene(g, 0x02) ? HID_TECLADO : HID_RATON) :
		       a->h_kb ? HID_TECLADO : HID_RATON;
	if (g && g->informes) {
		memcpy(a->desc, g->mapa, g->mapa_n);
		a->desc_n = g->mapa_n;
	}
	bt_log("HID listo: %s (%s), por BLE (GATT), con el protocolo %s\n", bt_dir_corta(a->dir), a->nombre[0] ? a->nombre : "sin nombre",
	       a->protocolo ? "de informes" : "de arranque");
	bt_guarda();
	bt_estado_cambia();
}

/* una notificación: lo que teclea o mueve, al núcleo */
static void notificacion(struct aparato *a, u16 h, const u8 *v, int n)
{
	struct gatt *g = gatt_de(a, 0);
	struct car *c = 0;
	u8 b[80];
	int k, r;

	if (g) {
		for (k = 0; k < g->n; k++)
			if (g->c[k].val == h)
				c = &g->c[k];
		if (g->notifs >= 20 && !bt_registro_todo)
			a->avisos_callados++;	/* (MANDOS-1) luego, cada 10 s, cuántos (bt_vuelta) */
		else {
			char t[100];
			int m = n > 24 ? 24 : n;
			/* (AUDITORÍA 0.8.29, AP2-3) BT.LOG lo lee cualquiera: de los informes de un
			 * teclado, un ratón o lo que no se sabe qué es (asa sin característica), sin
			 * «Registro=TODO», solo el largo; eran las teclas (lo primero tras despertar
			 * suele ser una contraseña). De un mando de juegos (MANDOS-1), sí */
			if (!bt_registro_todo && !a->mando && (!c || aviso_secreto(c->uuid)))
				m = 0;
			g->notifs++;
			for (k = 0; k < m; k++)
				formatear(t + 2 * k, 3, "%02X", v[k]);
			t[2 * m] = 0;
			if (!m && n)
				formatear(t, sizeof t, "(callados)");
			bt_log("BLE: aviso de %s, asa %04X (%s%s, informe %u): %u octetos: %s\n", bt_dir_corta(a->dir), h, c ? nombre_uuid(c->uuid) : "?",
			       c && !nombre_uuid(c->uuid)[0] ? "otra" : "", c ? c->rid : 0, n, t);
		}
	}
	if (a->le_paso != G_LISTO)
		return;
	if (g && g->informes && c && c->uuid == 0x2A4D) {
		/* (de informes: con su número delante, si el mapa los numera) */
		int m = 0;
		if (c->rid)
			b[m++] = c->rid;
		if (n > (int)sizeof b - 1)
			n = sizeof b - 1;
		memcpy(b + m, v, n);
		m += n;
		if (a->mando) {
			if (a->r_rat < 0) {
				if ((r = l2_ranura_libre()) < 0)
					return;
				a->r_rat = r;
				bt_hid(HID_ALTA, r, HID_MANDO, g->mapa, g->mapa_n);
				bt_dice_mando(a, r);
				bt_log("un mando BLE (ranura %u), con su mapa (%u octetos)\n", r, g->mapa_n);
			}
			bt_hid(HID_INFORME, a->r_rat, HID_MANDO, b, m);
		} else if (a->hid_clase == HID_TECLADO) {
			if (a->r_tec < 0) {
				if ((r = l2_ranura_libre()) < 0)
					return;
				a->r_tec = r;
				bt_hid(HID_ALTA, r, HID_TECLADO, 0, 0);
				bt_log("un teclado BLE (ranura %u), con el protocolo de informes\n", r);
			}
			if (n >= 8)
				bt_hid(HID_INFORME, a->r_tec, HID_TECLADO, v, 8);
		} else {
			if (a->r_rat < 0) {
				if ((r = l2_ranura_libre()) < 0)
					return;
				a->r_rat = r;
				bt_hid(HID_ALTA, r, HID_RATON, g->mapa, g->mapa_n);
				bt_log("un ratón BLE (ranura %u), con el protocolo de informes (su mapa, %u octetos)\n", r, g->mapa_n);
			}
			bt_hid(HID_INFORME, a->r_rat, HID_RATON, b, m);
		}
		return;
	}
	if (h == a->h_kb && n >= 8) {
		if (a->r_tec < 0) {
			if ((r = l2_ranura_libre()) < 0)
				return;
			a->r_tec = r;
			bt_hid(HID_ALTA, a->r_tec, HID_TECLADO, 0, 0);
			bt_log("un teclado BLE (ranura %u), con el protocolo de arranque\n", r);
		}
		bt_hid(HID_INFORME, a->r_tec, HID_TECLADO, v, 8);
	} else if (h == a->h_ms && n >= 3) {
		if (a->r_rat < 0) {
			if ((r = l2_ranura_libre()) < 0)
				return;
			a->r_rat = r;
			bt_hid(HID_ALTA, a->r_rat, HID_RATON, 0, 0);
			bt_log("un ratón BLE (ranura %u), con el protocolo de arranque\n", r);
		}
		bt_hid(HID_INFORME, a->r_rat, HID_RATON, v, n);
	}
}

/* lo que contesta el GATT del aparato */
static void att_llega(struct aparato *a, const u8 *d, int n)
{
	struct gatt *g = gatt_de(a, 0);
	int i, l;

	if (n < 1)
		return;
	if (bt_registro_todo)
		bt_log("ATT: llega %02X (%u octetos) de %s\n", d[0], n, bt_dir_corta(a->dir));
	if (d[0] == 0x1B && n >= 3) {
		notificacion(a, le16(d + 1), d + 3, n - 3);
		return;
	}
	if (d[0] == 0x1D && n >= 3) {	/* (una indicación: su confirmación) */
		u8 c[1] = { 0x1E };
		notificacion(a, le16(d + 1), d + 3, n - 3);
		att(a, c, 1);
		return;
	}
	if (d[0] == 0x02 && n >= 3) {	/* (nos pregunta la MTU: la mínima) */
		u8 c[3] = { 0x03, 23, 0 };
		att(a, c, 3);
		return;
	}
	/* (Bluetooth-4) lo que el aparato le pregunta a nuestro GATT (no tenemos
	 * nada): «no hay» a las búsquedas y «no se sabe» a lo demás */
	if (d[0] == 0x04 || d[0] == 0x06 || d[0] == 0x08 || d[0] == 0x0A || d[0] == 0x0C || d[0] == 0x0E || d[0] == 0x10 ||
	    d[0] == 0x12 || d[0] == 0x16 || d[0] == 0x18 || d[0] == 0x20) {
		u8 c[5] = { 0x01, d[0], n >= 3 ? d[1] : 0, n >= 3 ? d[2] : 0,
			    d[0] == 0x04 || d[0] == 0x06 || d[0] == 0x08 || d[0] == 0x10 ? 0x0A : d[0] == 0x0A || d[0] == 0x0C || d[0] == 0x12 ? 0x01 : 0x06 };
		bt_log("ATT: %s pregunta a nuestro GATT (%02X): no hay nada (error %02X)\n", bt_dir_corta(a->dir), d[0], c[4]);
		att(a, c, 5);
		return;
	}
	if (!g)
		return;
	if (d[0] == 0x01 && n >= 5) {
		/* un error: «no hay más» acaba cada búsqueda */
		u8 cod = d[4];
		if (cod != 0x0A)
			bt_log("GATT de %s: error %02X a la petición %02X (asa %04X)\n", bt_dir_corta(a->dir), cod, d[1], le16(d + 2));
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
			/* todas: dónde acaba cada una, y la tabla en BT.LOG */
			for (i = 0; i < g->n; i++) {
				g->c[i].fin = i + 1 < g->n ? g->c[i + 1].decl - 1 : a->g_fin;
				bt_log("GATT de %s: %04X-%04X %04Xh %s (permisos %02X)\n", bt_dir_corta(a->dir), g->c[i].decl, g->c[i].val, g->c[i].uuid,
				       nombre_uuid(g->c[i].uuid), g->c[i].props);
			}
			g->i = 0;
			gatt_desc(a);
			return;
		case G_DESC:
			g->i++;
			gatt_desc(a);
			return;
		case G_REF:
			g->i++;
			gatt_siguiente(a);
			return;
		case G_MAPA:
			gatt_siguiente(a);
			return;
		case G_ESCRIBE:
			bt_log("HID de %s, por BLE: no deja encender un aviso (%02X)\n", bt_dir_corta(a->dir), cod);
			gatt_cccd_siguiente(a);
			return;
		}
		return;
	}
	switch (a->le_paso) {
	case G_SERVICIOS:
		if (d[0] != 0x11 || n < 2 || !(l = d[1]) || l < 6)
			return;
		{
			/* (AUDITORÍA 0.8.29, AP2-9) cada servicio, detrás del anterior: si el
			 * aparato contesta con asas de antes (o fin < ini), se acaba la búsqueda.
			 * Antes se preguntaba otra vez desde ahí, sin fin, y cada respuesta
			 * alargaba el plazo (a->desde) */
			u16 antes = a->g_cur;
			for (i = 2; i + l <= n; i += l) {
				u16 ini = le16(d + i), fin = le16(d + i + 2);
				if (ini <= a->g_cur || fin < ini)
					break;
				if (l == 6 && le16(d + i + 4) == 0x1812 && !a->g_ini)
					a->g_ini = ini, a->g_fin = fin;
				a->g_cur = fin;
			}
			if (a->g_cur == antes && !a->g_ini) {
				u8 e[5] = { 0x01, 0x10, 0, 0, 0x0A };
				bt_log("GATT de %s: los servicios no avanzan (asa %04X): se acaba la búsqueda\n", bt_dir_corta(a->dir), antes);
				att_llega(a, e, 5);
				return;
			}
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
		if (d[0] != 0x09 || n < 2 || (l = d[1]) < 7)
			return;
		/* (AUDITORÍA 0.8.29, AP2-9) cada característica, desde lo preguntado
		 * (a->g_cur) y detrás de la anterior, dentro del servicio; si ninguna
		 * avanza, se acaba (antes, una de antes hacía preguntar otra vez sin fin) */
		{
			u32 desde = a->g_cur;	/* (de 32: decl + 1 no da la vuelta) */
			int avanza = 0;
			for (i = 2; i + l <= n; i += l) {
				u16 decl = le16(d + i), val = le16(d + i + 3), u = l == 7 ? le16(d + i + 5) : 0;
				if (decl < desde || decl > a->g_fin)
					break;
				desde = decl + 1, avanza = 1;
				if (g->n < MAX_CAR) {
					struct car *c = &g->c[g->n++];
					memset(c, 0, sizeof *c);
					c->decl = decl, c->val = val, c->uuid = u, c->props = d[i + 2];
				}
				if (u == 0x2A4E)
					a->h_proto = val;
				else if (u == 0x2A22)
					a->h_kb = val;
				else if (u == 0x2A33)
					a->h_ms = val;
				a->g_cur = decl;
			}
			if (!avanza || a->g_cur >= a->g_fin) {
				u8 e[5] = { 0x01, 0x08, 0, 0, 0x0A };
				att_llega(a, e, 5);
				return;
			}
		}
		a->g_cur++;
		gatt_caract(a);
		return;
	case G_DESC:
		/* 05h: el formato (1: UUID de 16 bits) y (asa, UUID) */
		if (d[0] == 0x05 && n >= 2 && d[1] == 1) {
			struct car *c = &g->c[g->i];
			u16 ultima = 0;
			u32 desde = a->g_cur;	/* (de 32: h + 1 no da la vuelta) */
			for (i = 2; i + 4 <= n; i += 4) {
				u16 h = le16(d + i), u = le16(d + i + 2);
				/* (AUDITORÍA 0.8.29, AP2-9) desde lo preguntado, en orden y dentro de
				 * su rango: antes, con asas de antes, se volvía a preguntar sin fin */
				if (h < desde || h > c->fin)
					break;
				desde = h + 1;
				ultima = h;
				if (u == 0x2902)
					c->cccd = h;
				else if (u == 0x2908)
					c->ref = h;
			}
			if (c->cccd && (c->uuid == 0x2A22 || c->uuid == 0x2A33) && !a->h_cccd)
				a->h_cccd = c->cccd;
			/* (si quedan más en su rango, se siguen pidiendo) */
			if (ultima && ultima < c->fin) {
				u8 q[5] = { 0x04 };
				a->g_cur = ultima + 1;
				pon16(q + 1, ultima + 1);
				pon16(q + 3, c->fin);
				att(a, q, 5);
				return;
			}
			bt_log("GATT de %s: %04X %s: avisos (CCCD) %04X, Report Reference %04X\n", bt_dir_corta(a->dir), c->val, nombre_uuid(c->uuid),
			       c->cccd, c->ref);
		}
		g->i++;
		gatt_desc(a);
		return;
	case G_REF:
		if (d[0] == 0x0B && n >= 3 && g->i < g->n) {
			g->c[g->i].rid = d[1], g->c[g->i].rtipo = d[2];
			bt_log("GATT de %s: Report %04X: informe %u, %s\n", bt_dir_corta(a->dir), g->c[g->i].val, d[1],
			       d[2] == 1 ? "de entrada" : d[2] == 2 ? "de salida" : d[2] == 3 ? "de rasgos" : "?");
		}
		g->i++;
		gatt_siguiente(a);
		return;
	case G_MAPA:
		if ((d[0] == 0x0B || d[0] == 0x0D) && n >= 1) {
			int m = n - 1;
			if (g->mapa_n + m > (int)sizeof g->mapa)
				m = sizeof g->mapa - g->mapa_n;
			memcpy(g->mapa + g->mapa_n, d + 1, m);
			g->mapa_n += m;
			if (n - 1 == 22 && g->mapa_n < (int)sizeof g->mapa) {
				gatt_mapa(a);	/* (llegó lleno: el resto, con Read Blob) */
				return;
			}
		}
		gatt_siguiente(a);
		return;
	case G_ESCRIBE:
		if (d[0] == 0x13)
			gatt_cccd_siguiente(a);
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
		} else if (a->quiere_emparejar && (!smp.a || smp.a != a || smp.paso == 0)) {
			/* (Bluetooth-4) sin clave: el Pairing Request (otra vez, si hace falta);
			 * (AUDITORÍA 0.8.29, AP2-2) solo si se ha pedido emparejarlo: antes iba
			 * siempre, y con Just Works acababa emparejado sin que nadie lo pidiera */
			u8 q[7] = { 0x01, 0x00, 0x00, 0x05, 16, 0x00, 0x01 };
			smp.a = a, smp.paso = 1, smp.desde = bt_tics();
			memcpy(smp.preq, q, 7);
			manda(a, CID_SMP, q, 7);
		} else if (!a->quiere_emparejar && !a->le_clave)
			bt_log("SMP: no se ha pedido emparejar %s: no se le hace caso\n", bt_dir_corta(a->dir));
		return;
	}
	if (smp.a != a)
		return;
	switch (d[0]) {
	case 0x02:		/* Pairing Response */
		if (smp.paso != 1 || n < 7)
			return;
		/* (auditoría 02/12/2026, BAJO: KNOB) la clave, de 7 octetos o más
		 * (el mínimo de la norma, como Linux): quien esté en medio no la baja
		 * a 1 para adivinarla */
		if (d[4] < 7 || d[4] > 16) {
			falla_smp(a, 0x06, "SMP: la clave que propone es demasiado corta (menos de 7 octetos)");
			return;
		}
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
		/* (auditoría 02/12/2026) solo en el reparto de claves (paso 5: ya
		 * cifrado con la STK); antes, un aparato se saltaba la confirmación
		 * y el código, y quedaba emparejado con una LTK suya */
		if (smp.paso != 5 || !a->cifrado)
			return;
		if (n >= 17)
			memcpy(a->le_ltk, d + 1, 16);
		return;
	case 0x07:		/* Master Identification: su EDIV y su Rand: emparejado */
		if (n < 11 || smp.paso != 5 || !a->cifrado)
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
	a->acl_dichos = a->acl_callados = a->avisos_callados = 0;	/* (MANDOS-1) los 20 primeros ACL (y avisos) de este enlace, a BT.LOG */
	{
		struct gatt *g0 = gatt_de(a, 0);
		if (g0)
			g0->notifs = 0;
	}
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
		/* (AUDITORÍA 0.8.29, AP2-2) ni se ha pedido emparejarlo ni tiene clave (la
		 * conexión de un emparejar cancelado, o de uno olvidado que estaba en la lista
		 * de aceptados): fuera. Antes se quedaba conectado (A_NADA) y su Security
		 * Request lo emparejaba */
		bt_log("BLE: %s ha conectado sin que se haya pedido emparejarlo y sin clave: se corta\n", bt_dir_corta(a->dir));
		a->estado = A_NADA;
		a->por_que = "no se ha pedido emparejarlo";
		hci_manda(0x0406, (u8[]){ a->handle, a->handle >> 8, 0x13 }, 3);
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
		{
			a->por_que = "no se ha podido cifrar";
			hci_manda(0x0406, (u8[]){ a->handle, a->handle >> 8, 0x05 }, 3);
		}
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
	le_abandona(a);		/* (AUDITORÍA 0.8.29, AP2-2) */
	a->quiere_emparejar = 0;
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
