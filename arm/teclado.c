/* teclado.c - un teclado USB en la Pi (en «modo de arranque» de HID): lo que
 * se teclea va a la consola de la serie, como si llegara por el cable, con
 * la DISTRIBUCIÓN ESPAÑOLA (España): ñ, ç, ¡ ¿, º ª, las tildes con la tecla
 * muerta (´ ` ^ ¨ y luego la vocal), AltGr para | @ # ~ € ¬ [ ] { } \, las
 * flechas, Inicio, Fin y Supr (como las manda un terminal: ESC [ …), Bloq
 * Mayús y la repetición al dejar la tecla pulsada (a los 500 ms, 30 por
 * segundo). Así hay consola sin cable serie: teclado USB y monitor.
 *
 * Cómo: SET_PROTOCOL (0 = arranque) y SET_IDLE (0: solo cuando cambia), y el
 * informe de 8 octetos del extremo de interrupción (los modificadores, un
 * octeto reservado y hasta 6 teclas pulsadas, por su «uso»), pedido cada
 * 10 ms. En la Pi el teclado cuelga del concentrador del LAN9514, que es de
 * alta velocidad, y el teclado es de baja o completa: va por divididas.
 *
 * De dónde sale: «Device Class Definition for HID» 1.11 de usb.org (el
 * protocolo de arranque, el apéndice B con el informe del teclado, las
 * peticiones SET_PROTOCOL y SET_IDLE) y «HID Usage Tables» (la página 7,
 * teclado: el uso de cada tecla). La distribución española, la del teclado
 * de España (la de cualquier PC con Windows o Linux «es»).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "usb.h"

static UsbAparato *ap;
static UsbExtremo ex;
static UsbPedido pedido;
static u8 __attribute__((aligned(64))) informe[64];
static u8 antes[8];
static int mayus, muerta;
static u8 repite_uso, repite_mod;
static u64 repite_ms, siguiente_ms;
static char nombre[48];
static u32 teclas;

int teclado_hay(void) { return ap != 0; }
const char *teclado_nombre(void) { return nombre; }

static u64 ms(void) { return reloj_cuenta() / (reloj_frecuencia() / 1000); }

static void manda(const char *s)
{
	while (*s)
		consola_octeto(&con_serie, (u8)*s++);
}

static void manda_u(u32 u)
{
	char b[5];
	if (u < 0x80) { b[0] = (char)u; b[1] = 0; }
	else if (u < 0x800) { b[0] = (char)(0xC0 | (u >> 6)); b[1] = (char)(0x80 | (u & 63)); b[2] = 0; }
	else { b[0] = (char)(0xE0 | (u >> 12)); b[1] = (char)(0x80 | ((u >> 6) & 63));
	       b[2] = (char)(0x80 | (u & 63)); b[3] = 0; }
	manda(b);
}

/* lo que da cada tecla: normal, con Mayús, con AltGr (0: nada). Las
 * muertas van con su letra en negativo. */
#define MUERTA_AGUDA  (-1)	/* ´ */
#define MUERTA_GRAVE  (-2)	/* ` */
#define MUERTA_CIRC   (-3)	/* ^ */
#define MUERTA_DIER   (-4)	/* ¨ */
typedef struct { u8 uso; int normal, mayus, altgr; } Tecla;
static const Tecla tabla[] = {
	{ 0x1E, '1', '!', '|' }, { 0x1F, '2', '"', '@' }, { 0x20, '3', 0xB7, '#' },
	{ 0x21, '4', '$', '~' }, { 0x22, '5', '%', 0x20AC }, { 0x23, '6', '&', 0xAC },
	{ 0x24, '7', '/', 0 }, { 0x25, '8', '(', 0 }, { 0x26, '9', ')', 0 }, { 0x27, '0', '=', 0 },
	{ 0x2C, ' ', ' ', ' ' },
	{ 0x2D, '\'', '?', 0 }, { 0x2E, 0xA1, 0xBF, 0 },
	{ 0x2F, MUERTA_GRAVE, MUERTA_CIRC, '[' }, { 0x30, '+', '*', ']' },
	{ 0x31, 0xE7, 0xC7, '}' }, { 0x32, 0xE7, 0xC7, '}' },
	{ 0x33, 0xF1, 0xD1, 0 }, { 0x34, MUERTA_AGUDA, MUERTA_DIER, '{' },
	{ 0x35, 0xBA, 0xAA, '\\' }, { 0x36, ',', ';', 0 }, { 0x37, '.', ':', 0 },
	{ 0x38, '-', '_', 0 }, { 0x64, '<', '>', 0 },
	{ 0x54, '/', '/', 0 }, { 0x55, '*', '*', 0 }, { 0x56, '-', '-', 0 }, { 0x57, '+', '+', 0 },
	{ 0x59, '1', '1', 0 }, { 0x5A, '2', '2', 0 }, { 0x5B, '3', '3', 0 }, { 0x5C, '4', '4', 0 },
	{ 0x5D, '5', '5', 0 }, { 0x5E, '6', '6', 0 }, { 0x5F, '7', '7', 0 }, { 0x60, '8', '8', 0 },
	{ 0x61, '9', '9', 0 }, { 0x62, '0', '0', 0 }, { 0x63, '.', '.', 0 },
};

static u32 acento_solo(int m)
{
	return m == MUERTA_AGUDA ? 0xB4 : m == MUERTA_GRAVE ? '`' : m == MUERTA_CIRC ? '^' : 0xA8;
}

/* la vocal con el acento de la tecla muerta (0 si no la hay) */
static u32 compone(int m, u32 c)
{
	static const char vocales[] = "aeiouAEIOU";
	static const u16 aguda[] = { 0xE1, 0xE9, 0xED, 0xF3, 0xFA, 0xC1, 0xC9, 0xCD, 0xD3, 0xDA };
	static const u16 grave[] = { 0xE0, 0xE8, 0xEC, 0xF2, 0xF9, 0xC0, 0xC8, 0xCC, 0xD2, 0xD9 };
	static const u16 circ[]  = { 0xE2, 0xEA, 0xEE, 0xF4, 0xFB, 0xC2, 0xCA, 0xCE, 0xD4, 0xDB };
	static const u16 dier[]  = { 0xE4, 0xEB, 0xEF, 0xF6, 0xFC, 0xC4, 0xCB, 0xCF, 0xD6, 0xDC };
	for (int i = 0; vocales[i]; i++)
		if ((u32)vocales[i] == c)
			return m == MUERTA_AGUDA ? aguda[i] : m == MUERTA_GRAVE ? grave[i] :
			       m == MUERTA_CIRC ? circ[i] : dier[i];
	return 0;
}

static void letra(u32 c)
{
	if (muerta) {
		int m = muerta;
		muerta = 0;
		u32 k = compone(m, c);
		if (k) { manda_u(k); return; }
		manda_u(acento_solo(m));
		if (c == ' ')
			return;
	}
	manda_u(c);
}

static void pulsa(u8 uso, u8 mod)
{
	int ctrl = (mod & 0x11) != 0, shift = (mod & 0x22) != 0;
	int altgr = (mod & 0x40) != 0 || (ctrl && (mod & 0x04));
	teclas++;
	if (uso >= 0x04 && uso <= 0x1D) {		/* letras */
		u32 c = 'a' + (uso - 0x04);
		if (ctrl && !altgr) { char b[2] = { (char)(c & 0x1F), 0 }; manda(b); return; }
		if (altgr) {
			if (uso == 0x08) letra(0x20AC);	/* AltGr+E: € */
			return;
		}
		if (shift ^ mayus)
			c -= 32;
		letra(c);
		return;
	}
	switch (uso) {
	case 0x28: case 0x58: manda("\r"); return;
	case 0x29: muerta = 0; manda("\x1b"); return;
	case 0x2A: muerta = 0; manda("\x7f"); return;
	case 0x2B: manda("\t"); return;
	case 0x39: mayus = !mayus; return;
	case 0x4A: manda("\x1b[H"); return;
	case 0x4D: manda("\x1b[F"); return;
	case 0x4C: manda("\x1b[3~"); return;
	case 0x4F: manda("\x1b[C"); return;
	case 0x50: manda("\x1b[D"); return;
	case 0x51: manda("\x1b[B"); return;
	case 0x52: manda("\x1b[A"); return;
	default: break;
	}
	for (usize i = 0; i < sizeof tabla / sizeof tabla[0]; i++) {
		if (tabla[i].uso != uso)
			continue;
		int v = altgr ? tabla[i].altgr : shift ? tabla[i].mayus : tabla[i].normal;
		if (!v)
			return;
		if (!altgr && (uso == 0x33 || uso == 0x31 || uso == 0x32) && mayus)
			v = shift ? tabla[i].normal : tabla[i].mayus;	/* ñ/ç con Bloq Mayús */
		if (v < 0) {
			if (muerta) {			/* dos muertas: la primera, sola */
				int m = muerta;
				muerta = 0;
				manda_u(acento_solo(m));
				if (m == v)
					return;
			}
			muerta = v;
			return;
		}
		letra((u32)v);
		return;
	}
}

static void informe_llegado(const u8 *r)
{
	u8 mod = r[0];
	for (int i = 2; i < 8; i++) {
		u8 u = r[i];
		if (u < 4)
			continue;		/* 1 = demasiadas teclas a la vez */
		int estaba = 0;
		for (int j = 2; j < 8; j++)
			if (antes[j] == u)
				estaba = 1;
		if (!estaba) {
			pulsa(u, mod);
			repite_uso = u;
			repite_mod = mod;
			repite_ms = ms() + 500;
		}
	}
	/* la que se repite, si se ha soltado, ya no */
	int sigue = 0;
	for (int i = 2; i < 8; i++)
		if (r[i] == repite_uso)
			sigue = 1;
	if (!sigue || repite_uso == 0x39)
		repite_uso = 0;
	repite_mod = mod;
	memcpy(antes, r, 8);
}

void teclado_sondea(void)
{
	if (!ap || !ap->usado) {
		ap = 0;
		return;
	}
	u64 t = ms();
	if (repite_uso && t >= repite_ms) {
		pulsa(repite_uso, repite_mod);
		repite_ms = t + 33;
	}
	if (t < siguiente_ms)
		return;
	siguiente_ms = t + 10;
	int r = dwc2_mira(&pedido);
	if (r >= 8)
		informe_llegado(informe);
	if (r != -1 && !ap->tt_hub)
		dwc2_arma(&pedido);
}

int teclado_prueba(UsbAparato *a)
{
	int pos = 0, ifz = -1;
	const u8 *d;
	while ((d = usb_descriptor(a, &pos, 4)))
		if (d[0] >= 9 && d[5] == 3 && d[6] == 1 && d[7] == 1) {
			ifz = d[2];
			break;
		}
	/* TE-2 (0.0.7): si el teclado de antes ya no está (se desenchufó y aún
	 * no ha pasado teclado_sondea), el nuevo se toma */
	if (ifz < 0 || (ap && ap->usado))
		return 0;
	UsbExtremo nuevo;
	if (!usb_extremo(a, ifz, 0, EP_INTERRUPCION, 1, &nuevo)) {
		/* TE-1: sin extremo de interrupción que valga (paquete de 0…) */
		serie_dice("Teclado USB: el aparato %d no da un extremo de interrupción que valga; no se usa.", a->dir);
		return 0;
	}
	ex = nuevo;
	usb_control(a, 0x21, 0x0B, 0, (u16)ifz, 0, 0);	/* SET_PROTOCOL: arranque */
	usb_control(a, 0x21, 0x0A, 0, (u16)ifz, 0, 0);	/* SET_IDLE: solo al cambiar */
	ap = a;
	memset(antes, 0, sizeof antes);
	pedido.canal = CANAL_TECLADO;
	pedido.ex = &ex;
	pedido.buf = informe;
	pedido.tam = ex.mps > sizeof informe ? sizeof informe : ex.mps;
	a->controlador = "teclado (distribución española)";
	formato(nombre, sizeof nombre, "%s", a->producto[0] ? a->producto : "teclado USB");
	serie_dice("Teclado USB: «%s», con la distribución española; escribe en la consola.", nombre);
	return 1;
}
