/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/caracteres.c - CARACTERES, el Mapa de
 * caracteres de Hispa-64 (docs/64/HISPA-64.md, «Los accesorios de
 * Hispa-64»): el de Hispa-Pentium (ucaract.cas, con las letras de la página
 * 437) hecho otra vez, con todas las de la DejaVu Sans entera (unas 5.900:
 * latín, griego, cirílico, puntuación, monedas, flechas, matemáticas,
 * cuadros, figuras, símbolos y los emoji sencillos que trae):
 *
 *   - a la izquierda, los bloques (y «Usados hace poco»);
 *   - arriba, buscar mientras se escribe: por el nombre en español («eñe»,
 *     «flecha», «euro», «tilde»), por el de Unicode en inglés («arrow»),
 *     por el código («U+00F1», «F1») o por la letra misma;
 *   - en medio, la cuadrícula (la elegida, con marco grueso);
 *   - a la derecha, la elegida en grande, sus nombres, su código, sus octetos
 *     en UTF-8, cómo se escribe en HTML y con el teclado español;
 *   - abajo, «Para copiar»: las que se van eligiendo (Intro o doble clic), y
 *     copiarlas todas de una vez.
 *
 *   CARACTERES [--busca TEXTO]      (con --lista TEXTO, sin ventana: las que
 *                                    encuentra, una por línea)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ap.h"
#include "caracteres.h"

const char ofi_programa[] = "CARACTERES";
extern int ap_letra_amplia;

#define MAX_VIS 6000
static int vis[MAX_VIS], n_vis;		/* las que se ven (índices de car_tabla) */
static int bloque = -1;			/* -1 todos; -2 usados hace poco; si no, el de car_bloques */
static int n_en_bloque[128];
static char buscar[120];
static int elegida;			/* (en vis) */
static int primera_fila;
static char para[1024];			/* «Para copiar» */
#define MAX_RECIENTES 32
static u32 recientes[MAX_RECIENTES];
static int n_recientes;
/* la geometría */
static int gx, gy, gw, gh, celda, cols, filas_vis;
static int bx, by, bw, bh_, bfila, bprimera;	/* la lista de los bloques */
static int dx, dw;				/* el panel de la derecha */
static int px_, pw_;			/* «Para copiar» */
static int sx, sy, sw, sh;			/* el campo de buscar */
static ui_desp desp;
static int encima = -1, pulsado = -1;
static int arrastra_desp, arr_de;
static i32 arr_pos0;
#define MAX_BT 8
static struct { int id, x, y, an, al; const char *t; } bt[MAX_BT];
static int n_bt;
enum { B_COPIAR = 1, B_ANADIR, B_COPIAR_TODO, B_BORRAR_PARA };

static int cara_letras(void)
{
	return ap_letra_amplia >= 0 ? ap_letra_amplia : ap_cara_sans(0);
}

/* ---- buscar ---- */
static void normaliza(const char *s, char *d, u32 cabe)
{
	u32 k = 0;

	while (*s && k + 5 < cabe) {
		u32 c;

		s += utf8_lee((const u8 *)s, largo(s), &c);
		c = minuscula(sin_tilde(c));
		k += (u32)utf8_pon(c, d + k);
	}
	d[k] = 0;
}

static int es_hex(const char *s)
{
	if (!*s)
		return 0;
	for (; *s; s++)
		if (!((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f') || (*s >= 'A' && *s <= 'F')))
			return 0;
	return 1;
}

/* cuánto se parece (0 nada): la letra o el código, el nombre igual, que
 * empiece así, una palabra que empiece así, que lo lleve dentro */
static int coincide(const car_t *c, const char *q, u32 cq, u32 hex, int con_hex)
{
	char n[200];
	const char *p;
	u32 k = largo(q);

	if (cq && c->cp == cq)
		return 100;
	if (con_hex && c->cp == hex)
		return 90;
	normaliza(c->es, n, sizeof n);
	if (n[0] && iguales(n, q))
		return 80;
	if (n[0] && empieza(n, q))
		return 70;
	for (p = n; (p = busca(p, q)); p++)
		if (p == n || p[-1] == ' ' || p[-1] == '(')
			return 60;
	if (iguales(c->en, q))
		return 55;
	for (p = c->en; (p = busca(p, q)); p++)
		if (p == c->en || p[-1] == ' ' || p[-1] == '-')
			return p[k] == 0 || p[k] == ' ' ? 50 : 40;
	if (busca(n, q))
		return 20;
	if (busca(c->en, q))
		return 10;
	{
		/* las palabras de siempre, también en el nombre inglés («flecha»: arrow) */
		static const char *const es_en[][2] = {
			{ "flecha", "arrow" }, { "circulo", "circle" }, { "cuadrado", "square" }, { "triangulo", "triangle" },
			{ "estrella", "star" }, { "corazon", "heart" }, { "rombo", "diamond" }, { "mano", "hand" }, { "cara", "face" },
			{ "nota", "note" }, { "moneda", "currency" }, { "fraccion", "fraction" }, { "raya", "dash" }, { "linea", "line" },
			{ "punto", "dot" }, { "cruz", "cross" }, { "marca", "mark" }, { "tilde", "acute" }, { "dieresis", "diaeresis" },
		};
		u32 i;

		for (i = 0; i < sizeof es_en / sizeof es_en[0]; i++)
			if (empieza(q, es_en[i][0]) && busca(c->en, es_en[i][1]))
				return 5;
	}
	return 0;
}

static void filtra(void)
{
	unsigned i;
	char q[200];
	u32 cq = 0, hex = 0;
	int con_hex = 0;

	n_vis = 0;
	normaliza(buscar, q, sizeof q);
	if (buscar[0]) {
		const char *h = q;
		u32 n = largo(buscar);

		if (utf8_lee((const u8 *)buscar, n, &cq) != (int)n)
			cq = 0;
		if (empieza(h, "u+"))
			h += 2;
		if (es_hex(h) && largo(h) <= 6) {
			con_hex = 1;
			hex = (u32)strtoul(h, NULL, 16);
		}
		{
			/* por lo que se parecen (y, si igual, por su código) */
			static unsigned char pun[MAX_VIS];
			int k, j;

			for (i = 0; i < car_n && n_vis < MAX_VIS; i++) {
				int p = coincide(&car_tabla[i], q, cq, hex, con_hex);

				if (p) {
					pun[n_vis] = (unsigned char)p;
					vis[n_vis++] = (int)i;
				}
			}
			for (k = 1; k < n_vis; k++) {
				int v = vis[k], pk = pun[k];

				for (j = k; j > 0 && pun[j - 1] < pk; j--) {
					vis[j] = vis[j - 1];
					pun[j] = pun[j - 1];
				}
				vis[j] = v;
				pun[j] = (unsigned char)pk;
			}
		}
	} else if (bloque == -2) {
		int k;

		for (k = 0; k < n_recientes; k++)
			for (i = 0; i < car_n; i++)
				if (car_tabla[i].cp == recientes[k]) {
					vis[n_vis++] = (int)i;
					break;
				}
	} else
		for (i = 0; i < car_n && n_vis < MAX_VIS; i++) {
			u32 c = car_tabla[i].cp;

			if (bloque < 0 || (c >= car_bloques[bloque].a && c <= car_bloques[bloque].z))
				vis[n_vis++] = (int)i;
		}
	elegida = 0;
	primera_fila = 0;
	A.sucio = 1;
}

/* ---- lo de la elegida ---- */
static const car_t *la_elegida(void)
{
	return elegida >= 0 && elegida < n_vis ? &car_tabla[vis[elegida]] : NULL;
}

static void como_teclado(u32 c, char *t, u32 cabe)
{
	static const struct { u32 c; const char *t; } tab[] = {
		{ 0xF1, "la tecla Ñ" }, { 0xD1, "Mayús + Ñ" }, { 0xE7, "la tecla Ç" }, { 0xC7, "Mayús + Ç" },
		{ 0x20AC, "AltGr + E" }, { '@', "AltGr + 2" }, { '#', "AltGr + 3" }, { '\\', "AltGr + º" }, { '|', "AltGr + 1" },
		{ 0xAC, "AltGr + 6" }, { '[', "AltGr + `" }, { ']', "AltGr + +" }, { '{', "AltGr + ´" }, { '}', "AltGr + Ç" },
		{ 0xBA, "la tecla º" }, { 0xAA, "Mayús + º" }, { 0xB7, "Mayús + 3" }, { 0xBF, "Mayús + ¡" }, { 0xA1, "la tecla ¡" },
		{ '~', "AltGr + 4" }, { '^', "Mayús + ` y la barra" }, { '`', "` y la barra" }, { 0xB4, "´ y la barra" },
		{ 0xA8, "Mayús + ´ y la barra" }, { '"', "Mayús + 2" }, { '\'', "la tecla '" }, { '/', "Mayús + 7" },
		{ '=', "Mayús + 0" }, { '?', "Mayús + '" }, { '&', "Mayús + 6" }, { '%', "Mayús + 5" }, { '$', "Mayús + 4" },
		{ '(', "Mayús + 8" }, { ')', "Mayús + 9" }, { '*', "Mayús + +" }, { ';', "Mayús + ," }, { ':', "Mayús + ." },
		{ '_', "Mayús + -" }, { '<', "la tecla <" }, { '>', "Mayús + <" },
	};
	u32 i;
	char b[8];
	u32 base;

	t[0] = 0;
	for (i = 0; i < sizeof tab / sizeof tab[0]; i++)
		if (tab[i].c == c) {
			copia(t, tab[i].t, cabe);
			return;
		}
	if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
		fmt(t, cabe, "la tecla %c", (char)(c >= 'a' ? c - 32 : c));
		return;
	}
	if (c >= 'A' && c <= 'Z') {
		fmt(t, cabe, "Mayús + %c", (char)c);
		return;
	}
	/* las vocales con sus signos: la tecla muerta y la letra */
	base = sin_tilde(c);
	if (base != c && base < 128) {
		static const struct { const char *u; const char *t; } m[] = {
			{ "áéíóúÁÉÍÓÚ", "´ y luego" }, { "àèìòùÀÈÌÒÙ", "` y luego" }, { "âêîôûÂÊÎÔÛ", "Mayús + ` y luego" },
			{ "äëïöüÄËÏÖÜ", "Mayús + ´ (¨) y luego" },
		};
		utf8_pon(c, b);
		b[utf8_pon(c, b)] = 0;
		for (i = 0; i < 4; i++)
			if (busca(m[i].u, b)) {
				fmt(t, cabe, "%s %s%c", m[i].t, base < 'a' ? "Mayús + " : "", (char)(base >= 'a' ? base - 32 : base));
				return;
			}
	}
}

static void html(u32 c, char *t, u32 cabe)
{
	static const struct { u32 c; const char *n; } tab[] = {
		{ '<', "&lt;" }, { '>', "&gt;" }, { '&', "&amp;" }, { '"', "&quot;" }, { 0xA0, "&nbsp;" }, { 0xF1, "&ntilde;" },
		{ 0xD1, "&Ntilde;" }, { 0xE1, "&aacute;" }, { 0xE9, "&eacute;" }, { 0xED, "&iacute;" }, { 0xF3, "&oacute;" },
		{ 0xFA, "&uacute;" }, { 0xFC, "&uuml;" }, { 0x20AC, "&euro;" }, { 0xA9, "&copy;" }, { 0xAE, "&reg;" },
		{ 0xBF, "&iquest;" }, { 0xA1, "&iexcl;" }, { 0xAB, "&laquo;" }, { 0xBB, "&raquo;" }, { 0x2014, "&mdash;" },
		{ 0x2013, "&ndash;" }, { 0x2026, "&hellip;" }, { 0xB0, "&deg;" }, { 0xB7, "&middot;" },
	};
	u32 i;

	for (i = 0; i < sizeof tab / sizeof tab[0]; i++)
		if (tab[i].c == c) {
			fmt(t, cabe, "%s  o  &#%u;", tab[i].n, c);
			return;
		}
	fmt(t, cabe, "&#%u;", c);
}

static void lee_ajustes(void)
{
	char *t = ap_lee("ajustes.txt"), v[400];

	n_recientes = 0;
	if (t && ap_valor(t, "recientes", v, sizeof v)) {
		const char *p = v;

		while (*p && n_recientes < MAX_RECIENTES) {
			u32 c;

			p += utf8_lee((const u8 *)p, largo(p), &c);
			recientes[n_recientes++] = c;
		}
	}
	if (t)
		so_suelta(t);
}

static void guarda_ajustes(void)
{
	char t[600], b[8];
	int i;

	copia(t, "recientes=", sizeof t);
	for (i = 0; i < n_recientes; i++) {
		b[utf8_pon(recientes[i], b)] = 0;
		anade(t, b, sizeof t);
	}
	anade(t, "\n", sizeof t);
	ap_guarda("ajustes.txt", t, largo(t));
}

static void reciente(u32 c)
{
	int i;

	for (i = 0; i < n_recientes; i++)
		if (recientes[i] == c) {
			memmove(&recientes[i], &recientes[i + 1], (size_t)(n_recientes - i - 1) * sizeof recientes[0]);
			n_recientes--;
			break;
		}
	if (n_recientes == MAX_RECIENTES)
		n_recientes--;
	memmove(&recientes[1], &recientes[0], (size_t)n_recientes * sizeof recientes[0]);
	recientes[0] = c;
	n_recientes++;
	guarda_ajustes();
}

static void copia_elegida(void)
{
	const car_t *c = la_elegida();
	char b[8];

	if (!c)
		return;
	b[utf8_pon(c->cp, b)] = 0;
	so_al_portapapeles(b, largo(b));
	reciente(c->cp);
	ap_avisa("Copiada «%s» (U+%04X): ya se puede pegar", b, c->cp);
}

static void anade_para(void)
{
	const car_t *c = la_elegida();
	char b[8];

	if (!c)
		return;
	b[utf8_pon(c->cp, b)] = 0;
	if (largo(para) + largo(b) + 1 < sizeof para)
		anade(para, b, sizeof para);
	reciente(c->cp);
	dice("caracteres: para copiar «%s»", para);
	A.sucio = 1;
}

/* ---- pintar ---- */
static void boton(int id, int x, int y, int an, int al, const char *t, int estilo)
{
	ap_boton(&A.l, x, y, an, al, t, estilo, encima == 1000 + id, pulsado == 1000 + id, 0, 0);
	if (n_bt < MAX_BT) {
		bt[n_bt].id = id;
		bt[n_bt].x = x;
		bt[n_bt].y = y;
		bt[n_bt].an = an;
		bt[n_bt].al = al;
		n_bt++;
	}
}

static void pinta_bloques(int x, int y, int an, int al)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), fila = U + ui_esc(10), i, n = (int)car_n_bloques + 2, vis_f;

	lz_rect(l, x, y, an, al, UI_FONDO);
	lz_raya_v(l, x + an - 1, y, al, UI_RAYA);
	bx = x;
	by = y + ui_esc(8);
	bw = an;
	bfila = fila;
	vis_f = (al - ui_esc(16)) / fila;
	bh_ = vis_f * fila;
	if (bprimera > n - vis_f)
		bprimera = n - vis_f;
	if (bprimera < 0)
		bprimera = 0;
	lz_recorte(l, x, by, an - 1, bh_);
	for (i = bprimera; i < n && i < bprimera + vis_f; i++) {
		int ry = by + (i - bprimera) * fila, b = i - 2, act = (i == 0 && bloque == -1) || (i == 1 && bloque == -2) || (i >= 2 && bloque == b);
		const char *t = i == 0 ? "Todos" : "Usados hace poco";

		if (i >= 2) {
			if (b < 0 || !n_en_bloque[b])
				continue;
			t = car_bloques[b].nombre;
		}
		if (act && !buscar[0]) {
			lz_redondeado(l, x + ui_esc(6), ry, an - ui_esc(12), fila - 2, ui_esc(6), UI_PULSADO);
			lz_rect(l, x + ui_esc(6), ry + ui_esc(4), ui_esc(4), fila - ui_esc(10), UI_ACENTO);
		} else if (encima == 2000 + i)
			lz_redondeado(l, x + ui_esc(6), ry, an - ui_esc(12), fila - 2, ui_esc(6), UI_ENCIMA);
		lz_recorte(l, x + ui_esc(16), ry, an - ui_esc(24), fila);
		if (act && !buscar[0])
			lz_ui_negrita(l, x + ui_esc(18), ry + (fila - U) / 2 + lz_ui_base(), t, UI_TINTA);
		else
			lz_ui(l, x + ui_esc(18), ry + (fila - U) / 2 + lz_ui_base(), t, UI_TINTA);
		lz_recorte(l, x, by, an - 1, bh_);
	}
	lz_sin_recorte(l);
}

static void pinta_rejilla(void)
{
	lienzo *l = &A.l;
	int i, filas = (n_vis + cols - 1) / cols, tam = celda * 55 / 100;

	lz_rect(l, gx, gy, gw + UI_DESP, gh, ui_t->campo);
	if (primera_fila > filas - filas_vis)
		primera_fila = filas - filas_vis;
	if (primera_fila < 0)
		primera_fila = 0;
	lz_recorte(l, gx, gy, gw, gh);
	for (i = primera_fila * cols; i < n_vis && i < (primera_fila + filas_vis + 1) * cols; i++) {
		int f = i / cols - primera_fila, c = i % cols, x = gx + c * celda, y = gy + f * celda;
		char b[8];
		u32 cp = car_tabla[vis[i]].cp;
		int w;

		if (i == elegida) {
			lz_rect(l, x + 1, y + 1, celda - 2, celda - 2, UI_PULSADO);
			lz_marco_grueso(l, x + 1, y + 1, celda - 2, celda - 2, ui_esc(3), UI_ACENTO);
		} else if (encima == 3000 + i)
			lz_rect(l, x + 1, y + 1, celda - 2, celda - 2, UI_ENCIMA);
		lz_raya_h(l, x, y + celda - 1, celda, UI_RAYA);
		lz_raya_v(l, x + celda - 1, y, celda, UI_RAYA);
		if (cp == ' ' || cp == 0xA0 || (cp >= 0x2000 && cp <= 0x200F) || (cp >= 0x300 && cp < 0x370)) {
			/* los espacios y los signos que se combinan: con un círculo de punteado detrás */
			if (cp >= 0x300 && cp < 0x370) {
				b[utf8_pon(0x25CC, b)] = 0;
				w = lz_ancho(cara_letras(), tam * 4, 0, b);
				lz_texto(l, cara_letras(), tam * 4, 0, x + (celda - w) / 2, y + celda * 68 / 100, b, UI_TINTA_GRIS);
			} else {
				lz_ui(l, x + (celda - lz_ui_ancho("esp")) / 2, y + celda / 2 + lz_ui_base() / 2, "esp", UI_TINTA_GRIS);
				continue;
			}
		}
		b[utf8_pon(cp, b)] = 0;
		w = lz_ancho(cara_letras(), tam * 4, 0, b);
		lz_texto(l, cara_letras(), tam * 4, 0, x + (celda - w) / 2, y + celda * 68 / 100, b, UI_TINTA);
	}
	lz_sin_recorte(l);
	if (!n_vis)
		lz_ui(l, gx + ui_esc(16), gy + ui_esc(16) + lz_ui_base(), buscar[0] ? "No hay ninguna con ese nombre" : "(ninguna todavía)", UI_TINTA_GRIS);
	desp.x = gx + gw;
	desp.y = gy;
	desp.an = UI_DESP;
	desp.al = gh;
	desp.total = filas;
	desp.visto = filas_vis;
	desp.pos = primera_fila;
	ui_desp_pinta(l, &desp, encima == 4000);
}

static void pinta_detalle(void)
{
	lienzo *l = &A.l;
	const car_t *c = la_elegida();
	int U = lz_ui_alto(), y = gy + ui_esc(12), x = dx + ui_esc(16), w = dw - ui_esc(32), tam = ui_esc(80);
	char b[8], t[200], u[200];

	lz_rect(l, dx, gy, dw, gh, UI_FONDO);
	lz_raya_v(l, dx, gy, gh, UI_RAYA);
	if (!c)
		return;
	/* la letra en grande, en su cuadro */
	lz_redondeado(l, x, y, w, tam * 3 / 2, ui_esc(10), ui_t->campo);
	lz_marco_redondeado(l, x, y, w, tam * 3 / 2, ui_esc(10), UI_RAYA);
	b[utf8_pon(c->cp, b)] = 0;
	{
		int aw = lz_ancho(cara_letras(), tam * 4, 0, b);

		lz_texto(l, cara_letras(), tam * 4, 0, x + (w - aw) / 2, y + tam * 3 / 2 * 72 / 100, b, UI_TINTA);
	}
	y += tam * 3 / 2 + ui_esc(14);
	/* los nombres */
	copia(t, c->es[0] ? c->es : c->en, sizeof t);
	if (t[0] >= 'a' && t[0] <= 'z')
		t[0] = (char)(t[0] - 32);
	lz_recorte(l, x, y, w, 3 * U);
	lz_ui_negrita(l, x, y + lz_ui_base(), t, UI_TINTA);
	lz_sin_recorte(l);
	y += U + ui_esc(4);
	if (c->es[0]) {
		lz_recorte(l, x, y, w, U + 4);
		lz_ui(l, x, y + lz_ui_base(), c->en, UI_TINTA_GRIS);
		lz_sin_recorte(l);
		y += U + ui_esc(4);
	}
	y += ui_esc(10);
	/* los datos: etiqueta y valor */
	{
		u8 o[8];
		int n = utf8_pon(c->cp, (char *)o), k;
		const char *et[4] = { "Código", "UTF-8", "HTML", "Teclado" };
		char val[4][120];

		fmt(val[0], sizeof val[0], "U+%04X  (%u)", c->cp, c->cp);
		val[1][0] = 0;
		for (k = 0; k < n; k++) {
			fmt(u, sizeof u, "%s%02X", k ? " " : "", o[k]);
			anade(val[1], u, sizeof val[1]);
		}
		html(c->cp, val[2], sizeof val[2]);
		como_teclado(c->cp, val[3], sizeof val[3]);
		if (!val[3][0])
			copia(val[3], "no está: cópiela", sizeof val[3]);
		for (k = 0; k < 4; k++) {
			lz_ui(l, x, y + lz_ui_base(), et[k], UI_TINTA_GRIS);
			lz_recorte(l, x + ui_esc(78), y, w - ui_esc(78), U + 4);
			lz_ui(l, x + ui_esc(78), y + lz_ui_base(), val[k], UI_TINTA);
			lz_sin_recorte(l);
			y += U + ui_esc(6);
		}
	}
	y += ui_esc(10);
	{
		int bw2 = (w - ui_esc(10)) / 2, hb = ui_alto_control() + ui_esc(4);

		boton(B_COPIAR, x, y, bw2, hb, "Copiar", AB_PRINCIPAL);
		boton(B_ANADIR, x + bw2 + ui_esc(10), y, bw2, hb, "Añadir abajo", AB_NORMAL);
	}
}

static void pinta_para(int y, int al)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), x = px_, hb = ui_alto_control() + ui_esc(4), bw1 = ui_esc(130), bw2 = ui_esc(100);
	int fw = pw_ - bw1 - bw2 - ui_esc(140) - ui_esc(20), fx = x + ui_esc(126);

	lz_rect(l, 0, y, A.l.an, al, UI_FONDO);
	lz_raya_h(l, 0, y, A.l.an, UI_RAYA);
	lz_ui_negrita(l, x, y + (al - U) / 2 + lz_ui_base(), "Para copiar:", UI_TINTA);
	lz_redondeado(l, fx, y + (al - hb) / 2, fw, hb, ui_esc(6), ui_t->campo);
	lz_marco_redondeado(l, fx, y + (al - hb) / 2, fw, hb, ui_esc(6), UI_RAYA_FUERTE);
	lz_recorte(l, fx + ui_esc(8), y, fw - ui_esc(16), al);
	if (para[0])
		lz_texto(l, cara_letras(), ui_esc(16) * 4, 0, fx + ui_esc(10), y + al / 2 + ui_esc(6), para, UI_TINTA);
	else
		lz_ui(l, fx + ui_esc(10), y + (al - U) / 2 + lz_ui_base(), "Intro o doble clic: la elegida, aquí", UI_TINTA_GRIS);
	lz_sin_recorte(l);
	boton(B_COPIAR_TODO, fx + fw + ui_esc(10), y + (al - hb) / 2, bw1, hb, "Copiar todo", AB_NORMAL);
	boton(B_BORRAR_PARA, fx + fw + ui_esc(20) + bw1, y + (al - hb) / 2, bw2, hb, "Borrar", AB_NORMAL);
}

static void pinta_buscar(void)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), hc = ap_cinta_alto(), h = hc - ui_esc(10);

	sx = ui_esc(12);
	sy = ui_esc(5);
	sw = A.l.an * 45 / 100;
	sh = h;
	lz_redondeado(l, sx, sy, sw, sh, sh / 2, ui_t->campo);
	lz_marco_redondeado(l, sx, sy, sw, sh, sh / 2, UI_ACENTO);
	ui_icono(l, IC_BUSCAR, sx + ui_esc(10), sy + (sh - U + 4) / 2, U - 4, 0);
	lz_recorte(l, sx + U + ui_esc(14), sy, sw - U - ui_esc(30), sh);
	if (buscar[0]) {
		int w = lz_ui(l, sx + U + ui_esc(16), sy + (sh - U) / 2 + lz_ui_base(), buscar, UI_TINTA);

		lz_rect(l, sx + U + ui_esc(16) + w + 1, sy + ui_esc(5), 2, sh - ui_esc(10), UI_TINTA);
	} else {
		lz_rect(l, sx + U + ui_esc(16), sy + ui_esc(5), 2, sh - ui_esc(10), UI_TINTA);
		lz_ui(l, sx + U + ui_esc(22), sy + (sh - U) / 2 + lz_ui_base(), "Buscar por el nombre, el código o la letra", UI_TINTA_GRIS);
	}
	lz_sin_recorte(l);
}

static const char *nombre_bloque(void)
{
	if (bloque >= 0 && bloque < (int)car_n_bloques)
		return car_bloques[bloque].nombre;
	return bloque == -2 ? "Usados hace poco" : "todos los bloques";
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int y0, y1, al_para = ui_alto_control() + ui_esc(24), lb = ui_esc(210);
	char est[200];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	n_bt = 0;
	y0 = ap_cinta_pinta();
	pinta_buscar();
	y1 = l->al - ap_estado_alto() - al_para;
	if (l->an < ui_esc(760))
		lb = ui_esc(160);
	pinta_bloques(0, y0, lb, y1 - y0);
	dw = l->an * 30 / 100;
	if (dw < ui_esc(240))
		dw = ui_esc(240);
	dx = l->an - dw;
	gx = lb;
	gy = y0;
	gw = dx - lb - UI_DESP;
	gh = y1 - y0;
	celda = ui_esc(46);
	cols = gw / celda;
	if (cols < 1)
		cols = 1;
	celda = gw / cols;
	filas_vis = gh / celda;
	if (filas_vis < 1)
		filas_vis = 1;
	pinta_rejilla();
	pinta_detalle();
	px_ = ui_esc(14);
	pw_ = l->an - 2 * ui_esc(14);
	pinta_para(y1, al_para);
	if (buscar[0])
		fmt(est, sizeof est, "%d con «%s»|%u letras", n_vis, buscar, car_n);
	else
		fmt(est, sizeof est, "%d en %s|%u letras", n_vis, nombre_bloque(), car_n);
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* que la elegida se vea */
static void a_la_vista(void)
{
	int f = elegida / (cols ? cols : 1);

	if (f < primera_fila)
		primera_fila = f;
	if (f >= primera_fila + filas_vis)
		primera_fila = f - filas_vis + 1;
}

static void dice_elegida(void)
{
	const car_t *c = la_elegida();

	if (c) {
		char b[8];

		b[utf8_pon(c->cp, b)] = 0;
		dice("caracteres: elegida «%s» U+%04X %s", b, c->cp, c->es[0] ? c->es : c->en);
	}
}

/* ---- el ratón y el teclado ---- */
static int que_hay(int x, int y)
{
	int i;

	for (i = 0; i < n_bt; i++)
		if (ap_en(x, y, bt[i].x, bt[i].y, bt[i].an, bt[i].al))
			return 1000 + bt[i].id;
	if (ap_en(x, y, bx, by, bw, bh_))
		return 2000 + bprimera + (y - by) / bfila;
	if (ap_en(x, y, gx, gy, gw, gh)) {
		int i2 = (primera_fila + (y - gy) / celda) * cols + (x - gx) / celda;

		return (x - gx) / celda < cols && i2 < n_vis ? 3000 + i2 : -1;
	}
	if (ap_en(x, y, desp.x, desp.y, desp.an, desp.al))
		return 4000;
	return -1;
}

static void accion(int id, int veces, int y)
{
	if (id >= 3000 && id < 3000 + n_vis) {
		elegida = id - 3000;
		dice_elegida();
		if (veces >= 2)
			anade_para();
	} else if (id >= 2000) {
		int i = id - 2000;

		bloque = i == 0 ? -1 : i == 1 ? -2 : i - 2;
		buscar[0] = 0;
		filtra();
		dice("caracteres: bloque %s (%d)", i == 0 ? "todos" : i == 1 ? "usados" : car_bloques[i - 2].nombre, n_vis);
	} else
		switch (id - 1000) {
		case B_COPIAR: copia_elegida(); break;
		case B_ANADIR: anade_para(); break;
		case B_COPIAR_TODO:
			if (para[0]) {
				so_al_portapapeles(para, largo(para));
				ap_avisa("Copiado «%s»: ya se puede pegar", para);
			}
			break;
		case B_BORRAR_PARA: para[0] = 0; break;
		}
	(void)y;
	A.sucio = 1;
}

static void raton(const so_suceso *s)
{
	int id, q;

	if (ap_raton_cinta(s, &id)) {
		if (id == AP_AYUDA)
			ap_aviso_cuadro("El Mapa de caracteres", "Escriba para buscar por el nombre («eñe», «flecha», «euro», «arrow») o por el código («U+00F1»). Las flechas mueven la elegida; Intro (o el doble clic) la pone en «Para copiar»; Ctrl+C la copia; Ctrl+Mayús+C copia todo lo de «Para copiar». Esc borra lo que se busca. La rueda pasa las filas.");
		else if (id >= 0)
			ap_orden_comun(id);
		return;
	}
	if (arrastra_desp) {
		if (s->clase == SO_MUEVE && (s->botones & SO_BOTON_IZQ)) {
			primera_fila = ui_desp_arrastra(&desp, arr_pos0, arr_de, s->y);
			A.sucio = 1;
		} else if (s->clase == SO_SUBE)
			arrastra_desp = 0;
		return;
	}
	q = que_hay(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (q != encima) {
			encima = q;
			A.sucio = 1;
		}
	} else if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		if (q == 4000) {
			int d = ui_desp_en(&desp, s->x, s->y);

			if (d == 5) {
				arrastra_desp = 1;
				arr_de = s->y;
				arr_pos0 = primera_fila;
			} else if (d == 1 || d == 3)
				primera_fila -= d == 1 ? 1 : filas_vis;
			else if (d == 2 || d == 4)
				primera_fila += d == 2 ? 1 : filas_vis;
			A.sucio = 1;
			return;
		}
		pulsado = q;
		if (q >= 3000)
			accion(q, s->veces, s->y);
		A.sucio = 1;
	} else if (s->clase == SO_SUBE) {
		if (pulsado >= 0 && pulsado == q && q < 3000)
			accion(q, s->veces, s->y);
		pulsado = -1;
		A.sucio = 1;
	}
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;

	if (ap_tecla_cinta(s))
		return;
	if (s->mods & SO_CON_CONTROL) {
		if (t == 3) {
			if (s->mods & SO_CON_MAYUS)
				accion(1000 + B_COPIAR_TODO, 1, 0);
			else
				copia_elegida();
		}
		return;
	}
	switch (t) {
	case SO_T_DERECHA: elegida++; break;
	case SO_T_IZQUIERDA: elegida--; break;
	case SO_T_ABAJO: elegida += cols; break;
	case SO_T_ARRIBA: elegida -= cols; break;
	case SO_T_AV_PAG: elegida += cols * filas_vis; break;
	case SO_T_RE_PAG: elegida -= cols * filas_vis; break;
	case SO_T_INICIO: elegida = 0; break;
	case SO_T_FIN: elegida = n_vis - 1; break;
	case SO_INTRO: anade_para(); return;
	case SO_T_F1: {
		so_suceso f = { .clase = SO_SUBE };
		(void)f;
		ap_aviso_cuadro("El Mapa de caracteres", "Escriba para buscar por el nombre («eñe», «flecha», «euro», «arrow») o por el código («U+00F1»). Las flechas mueven la elegida; Intro (o el doble clic) la pone en «Para copiar»; Ctrl+C la copia; Ctrl+Mayús+C copia todo lo de «Para copiar». Esc borra lo que se busca.");
		return;
	}
	case SO_ESC:
		if (buscar[0]) {
			buscar[0] = 0;
			filtra();
		}
		return;
	case SO_RETROCESO: {
		u32 n = largo(buscar);

		while (n > 0 && ((u8)buscar[n - 1] & 0xC0) == 0x80)
			n--;
		if (n > 0) {
			buscar[n - 1] = 0;
			filtra();
			dice("caracteres: busca «%s»: %d", buscar, n_vis);
		}
		return;
	}
	default:
		if (t >= 0x20 && t < SO_T_BASE) {
			char b[8];

			b[utf8_pon(t, b)] = 0;
			if (largo(buscar) + largo(b) + 1 < sizeof buscar) {
				anade(buscar, b, sizeof buscar);
				filtra();
				dice("caracteres: busca «%s»: %d", buscar, n_vis);
				dice_elegida();
			}
		}
		return;
	}
	if (elegida >= n_vis)
		elegida = n_vis - 1;
	if (elegida < 0)
		elegida = 0;
	a_la_vista();
	dice_elegida();
	A.sucio = 1;
}

static ui_boton rapidos[8];

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[300];
	unsigned i, k;
	int n;

	ap_mira_args(args);

	copia(a, args ? args : "", sizeof a);
	{
		/* (las comillas que pone so_argumentos a lo que lleva espacios, fuera) */
		char *p, *d;

		for (p = d = a; *p; p++)
			if (*p != '"')
				*d++ = *p;
		*d = 0;
	}
	for (k = 0; k < car_n_bloques && k < 128; k++)
		for (i = 0; i < car_n; i++)
			if (car_tabla[i].cp >= car_bloques[k].a && car_tabla[i].cp <= car_bloques[k].z)
				n_en_bloque[k]++;
	if (empieza(a, "--lista ")) {
		copia(buscar, a + 8, sizeof buscar);
		filtra();
		for (n = 0; n < n_vis && n < 40; n++) {
			const car_t *c = &car_tabla[vis[n]];
			char b[8];

			b[utf8_pon(c->cp, b)] = 0;
			printf("%s U+%04X %s | %s\n", b, c->cp, c->es, c->en);
		}
		printf("(%d)\n", n_vis);
		return 0;
	}
	memset(rapidos, 0, sizeof rapidos);
	n = ap_rapidos(rapidos, 0);
	if (!ap_inicia("caracteres", "Mapa de caracteres", 900, 620))
		return 1;
	A.con_cinta = 1;
	A.cinta.p = NULL;
	A.cinta.n = 0;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.cinta.plegada = 1;
	A.menu = "Copiar la elegida (Ctrl+C)|Copiar todo lo de «Para copiar»|Acerca del Mapa de caracteres";
	lee_ajustes();
	if (empieza(a, "--busca ")) {
		char *f;

		copia(buscar, a + 8, sizeof buscar);
		f = strstr(buscar, " --");
		if (f)
			*f = 0;
	}
	filtra();
	dice("caracteres: lista (%dx%d), %u letras (%s), tema %s", A.l.an, A.l.al, car_n, ap_letra_amplia >= 0 ? "la DejaVu Sans entera" : "solo las recortadas", ui_t->nombre);
	while (!A.sale) {
		if (!ap_espera(&s, 0)) {
			if (A.sucio)
				pinta();
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_RUEDA:
			if (ap_en(s.x, s.y, bx, by, bw, bh_))
				bprimera -= s.pasos * 2;
			else
				primera_fila -= s.pasos * 3;
			A.sucio = 1;
			break;
		case SO_MENU:
			if (s.etiqueta == AP_ETIQ_MENU) {
				if (s.opcion == 0)
					copia_elegida();
				else if (s.opcion == 1)
					accion(1000 + B_COPIAR_TODO, 1, 0);
				else if (s.opcion == 2)
					ap_acerca("Todas las letras y los símbolos de la DejaVu Sans, por bloques; buscarlos por el nombre en español o en inglés y copiarlos.");
				A.sucio = 1;
			}
			break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			encima = -1;
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR: A.sale = 1; break;
		}
	}
	dice("caracteres: adiós");
	ap_fin();
	return 0;
}
