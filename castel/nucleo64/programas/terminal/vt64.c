/* vt64.c - Hispa-64, el TERMINAL: el emulador de cada pestaña (vt64.h).
 * Sale del de SSH.BIN de Hispa-Pentium 0.8.16 (castel/nucleo32/ssh/vt.c;
 * lo que se entiende es lo mismo), con una estructura por pestaña, de
 * cualquier tamaño, lo que sube guardado (el desplazamiento largo), el texto
 * de las líneas (copiar y buscar) y el ratón para los programas. El dibujo,
 * en terminal.c. Sin llamadas al sistema (lo prueba el anfitrión).
 *
 * Lo que se entiende (el «xterm-256color» de terminfo):
 *  - C0: BEL BS HT LF VT FF CR; ESC 7 8 D E H M c = > ( ) y los DCS, OSC, APC,
 *    PM y SOS (hasta ST o BEL);
 *  - CSI: @ A B C D E F G H I J K L M P S T X Z ` a b c d e f g h l m n p q r
 *    s t u, con «?», «>», «=», «$», «!» y espacio; los parámetros con «;» y
 *    con «:» (38:2::r:g:b, 4:3); ED 3 borra lo guardado;
 *  - SGR: negrita, tenue, cursiva, subrayado, parpadeo, inverso, oculto,
 *    tachado; 16, 256 y 24 bits (fondo y letra);
 *  - modos: 1, 7, 12, 25, 47, 1047, 1048, 1049, 1000/1002/1003/1006 (el
 *    ratón, que se manda), 1004, 2004, 2026; IRM (4);
 *  - preguntas: DA1, DA2, XTVERSION, DSR 5/6 (y ?6), DECRQM, OSC 10/11/12/4
 *    con «?», el tamaño (CSI 14/16/18 t); el título (OSC 0/2);
 *  - letras anchas (CJK, emoji: dos columnas) y las de ancho 0.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "vt64.h"

/* ---------------------------------------------------------------- textos sin printf */
static int pon_num(char *o, int v)
{
	char t[12];
	int n = 0, i = 0;

	if (v < 0)
		o[i++] = '-', v = -v;
	do
		t[n++] = (char)('0' + v % 10);
	while ((v /= 10) && n < 11);
	while (n)
		o[i++] = t[--n];
	return i;
}

static void responde(struct vt *t, const char *s, int n)
{
	if (n < 0)
		for (n = 0; s[n]; n++)
			;
	if (t->nresp + n <= (int)sizeof t->resp) {
		memcpy(t->resp + t->nresp, s, (size_t)n);
		t->nresp += n;
	}
}

/* «ESC [ a ; b X» y parecidos: pre, los números (hasta 3; -1 los acaba) y fin */
static void responde_num(struct vt *t, const char *pre, int a, int b, int c, const char *fin)
{
	char o[64];
	int n = 0, i;

	for (i = 0; pre[i]; i++)
		o[n++] = pre[i];
	n += pon_num(o + n, a);
	if (b >= 0) {
		o[n++] = ';';
		n += pon_num(o + n, b);
	}
	if (c >= 0) {
		o[n++] = ';';
		n += pon_num(o + n, c);
	}
	for (i = 0; fin[i]; i++)
		o[n++] = fin[i];
	responde(t, o, n);
}

/* ---------------------------------------------------------------- el ancho */
int vt_ancho(uint32_t c)
{
	if (c == 0x200B || c == 0x200C || c == 0x200D || c == 0x2060 || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x0300 && c <= 0x036F) ||
	    (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xE0100 && c <= 0xE01EF))
		return 0;
	if ((c >= 0x1100 && c <= 0x115F) || c == 0x2329 || c == 0x232A || (c >= 0x231A && c <= 0x231B) || (c >= 0x23E9 && c <= 0x23EC) ||
	    c == 0x23F0 || c == 0x23F3 || (c >= 0x25FD && c <= 0x25FE) || (c >= 0x2614 && c <= 0x2615) || (c >= 0x2648 && c <= 0x2653) ||
	    c == 0x267F || c == 0x2693 || c == 0x26A1 || (c >= 0x26AA && c <= 0x26AB) || (c >= 0x26BD && c <= 0x26BE) ||
	    (c >= 0x26C4 && c <= 0x26C5) || c == 0x26CE || c == 0x26D4 || c == 0x26EA || (c >= 0x26F2 && c <= 0x26F3) || c == 0x26F5 ||
	    c == 0x26FA || c == 0x26FD || c == 0x2705 || (c >= 0x270A && c <= 0x270B) || c == 0x2728 || c == 0x274C || c == 0x274E ||
	    (c >= 0x2753 && c <= 0x2755) || c == 0x2757 || (c >= 0x2795 && c <= 0x2797) || c == 0x27B0 || c == 0x27BF ||
	    (c >= 0x2B1B && c <= 0x2B1C) || c == 0x2B50 || c == 0x2B55 || (c >= 0x2E80 && c <= 0x303E) || (c >= 0x3041 && c <= 0x33FF) ||
	    (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xA000 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) ||
	    (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE6) ||
	    (c >= 0x1F300 && c <= 0x1F64F) || (c >= 0x1F680 && c <= 0x1F6FF) || (c >= 0x1F900 && c <= 0x1F9FF) ||
	    (c >= 0x1FA70 && c <= 0x1FAFF) || (c >= 0x20000 && c <= 0x3FFFD))
		return 2;
	return 1;
}


/* ---------------------------------------------------------------- la pantalla */
#define CEL(t, x, y) ((t)->p[(y) * (t)->cols + (x)])

static void limpia(struct vt *t, int y, int x0, int x1)
{
	int x;

	if (y < 0 || y >= t->filas)
		return;
	if (x0 < 0)
		x0 = 0;
	if (x1 > t->cols)
		x1 = t->cols;
	for (x = x0; x < x1; x++) {
		struct vt_celda *c = &CEL(t, x, y);

		c->c = ' ';
		c->fg = t->fg;
		c->bg = t->bg;	/* (borrar deja el fondo de ahora: el «bce» de xterm) */
		c->at = 0;
	}
	/* una letra ancha partida por lo borrado: la otra mitad, también */
	if (x0 > 0 && (CEL(t, x0 - 1, y).at & VT_ANCHA) && x0 < t->cols) {
		CEL(t, x0 - 1, y).c = ' ';
		CEL(t, x0 - 1, y).at = 0;
	}
	if (x1 < t->cols && (CEL(t, x1, y).at & VT_SEGUNDA)) {
		CEL(t, x1, y).c = ' ';
		CEL(t, x1, y).at = 0;
	}
	if (x1 >= t->cols)
		t->sigue[y] = 0;
	t->sucia[y] = 1;
	t->cambios++;
}

/* ---- lo que sube (el anillo de la historia) ---- */
static int en_blanco(const struct vt_celda *c)
{
	return (c->c == ' ' || c->c == 0) && c->bg == VT_DEF && !(c->at & (VT_INVERSO | VT_SUBRAYA | VT_TACHADO));
}

/* la fila y de la pantalla, a lo guardado (si cabe la memoria; si no, se pierde) */
static void guarda_fila(struct vt *t, int y)
{
	struct vt_linea *l;
	int n = t->cols, k;

	if (!t->hist_max)
		return;
	while (n > 0 && en_blanco(&CEL(t, n - 1, y)))
		n--;
	if (t->hist_n == t->hist_max) {
		/* lleno: se tira la primera */
		l = &t->hist[t->hist_ini];
		free(l->c);
		l->c = NULL;
		t->hist_ini = (t->hist_ini + 1) % t->hist_max;
		t->hist_n--;
		t->quitadas++;
	}
	k = (t->hist_ini + t->hist_n) % t->hist_max;
	l = &t->hist[k];
	l->c = n ? malloc(sizeof(struct vt_celda) * (size_t)n) : NULL;
	if (n && !l->c)
		n = 0;
	if (n)
		memcpy(l->c, &CEL(t, 0, y), sizeof(struct vt_celda) * (size_t)n);
	l->n = (uint16_t)n;
	l->sigue = t->sigue[y];
	t->hist_n++;
}

void vt_borra_historia(struct vt *t)
{
	int i;

	for (i = 0; i < t->hist_n; i++) {
		struct vt_linea *l = &t->hist[(t->hist_ini + i) % t->hist_max];

		free(l->c);
		l->c = NULL;
	}
	t->quitadas += (uint64_t)t->hist_n;
	t->hist_n = 0;
	t->hist_ini = 0;
	t->cambios++;
}

static void sube(struct vt *t, int ini, int fin, int n)	/* de ini a fin (incluida), n filas arriba */
{
	int f;

	if (ini < 0 || fin >= t->filas || ini > fin)
		return;
	if (n > fin - ini + 1)
		n = fin - ini + 1;
	/* (lo que sale por arriba de la pantalla de siempre, a lo guardado) */
	if (ini == 0 && !t->alterna)
		for (f = 0; f < n; f++)
			guarda_fila(t, f);
	for (f = ini; f <= fin - n; f++) {
		memcpy(&CEL(t, 0, f), &CEL(t, 0, f + n), sizeof(struct vt_celda) * (size_t)t->cols);
		t->sigue[f] = t->sigue[f + n];
		t->sucia[f] = 1;
	}
	for (; f <= fin; f++)
		limpia(t, f, 0, t->cols);
	t->cambios++;
}

static void baja(struct vt *t, int ini, int fin, int n)
{
	int f;

	if (ini < 0 || fin >= t->filas || ini > fin)
		return;
	if (n > fin - ini + 1)
		n = fin - ini + 1;
	for (f = fin; f >= ini + n; f--) {
		memcpy(&CEL(t, 0, f), &CEL(t, 0, f - n), sizeof(struct vt_celda) * (size_t)t->cols);
		t->sigue[f] = t->sigue[f - n];
		t->sucia[f] = 1;
	}
	for (; f >= ini; f--)
		limpia(t, f, 0, t->cols);
	t->cambios++;
}

static void avance(struct vt *t)
{
	if (t->cy == t->abajo)
		sube(t, t->arriba, t->abajo, 1);
	else if (t->cy < t->filas - 1)
		t->cy++;
}

static void retroceso_linea(struct vt *t)	/* RI */
{
	if (t->cy == t->arriba)
		baja(t, t->arriba, t->abajo, 1);
	else if (t->cy > 0)
		t->cy--;
}

static void tabs_de_siempre(struct vt *t)
{
	int i;

	for (i = 0; i < t->cols; i++)
		t->tabs[i] = i % 8 == 0 && i;
}

static void todo_sucio(struct vt *t)
{
	memset(t->sucia, 1, (size_t)t->filas);
	t->cambios++;
}

static void reinicia(struct vt *t)
{
	int f;

	t->fg = t->bg = VT_DEF;
	t->at = 0;
	for (f = 0; f < t->filas; f++)
		limpia(t, f, 0, t->cols);
	t->cx = t->cy = t->envolver = 0;
	t->arriba = 0;
	t->abajo = t->filas - 1;
	t->cursor_visible = 1;
	t->forma_cursor = 0;
	t->teclas_app = t->teclado_app = t->origen = t->insertar = 0;
	t->autoenvolver = 1;
	t->pegado = t->foco = t->sincro = t->raton = t->raton_sgr = 0;
	t->g0_lineas = 0;
	t->s_cx = t->s_cy = 0;
	t->s_fg = t->s_bg = VT_DEF;
	t->s_at = 0;
	tabs_de_siempre(t);
}

static void acota(int *cols, int *filas)
{
	if (*cols < 2)
		*cols = 2;
	if (*filas < 1)
		*filas = 1;
	if (*cols > VT_MAX_COLS)
		*cols = VT_MAX_COLS;
	if (*filas > VT_MAX_FILAS)
		*filas = VT_MAX_FILAS;
}

int vt_inicia(struct vt *t, int cols, int filas, int historia)
{
	size_t n;

	memset(t, 0, sizeof *t);
	t->tinta = 0xD8DEE6;
	t->fondo = 0x15181D;
	t->celda_an = 8;
	t->celda_al = 16;
	acota(&cols, &filas);
	n = (size_t)cols * (size_t)filas;
	t->p = calloc(n, sizeof(struct vt_celda));
	t->alt = calloc(n, sizeof(struct vt_celda));
	t->sigue = calloc((size_t)filas, 1);
	t->sigue_alt = calloc((size_t)filas, 1);
	t->sucia = calloc((size_t)filas, 1);
	t->tabs = calloc((size_t)cols, 1);
	if (historia > 0)
		t->hist = calloc((size_t)historia, sizeof(struct vt_linea));
	if (!t->p || !t->alt || !t->sigue || !t->sigue_alt || !t->sucia || !t->tabs || (historia > 0 && !t->hist)) {
		vt_libre(t);
		return -1;
	}
	t->hist_max = historia > 0 ? historia : 0;
	t->cols = cols;
	t->filas = filas;
	reinicia(t);
	memcpy(t->alt, t->p, sizeof(struct vt_celda) * n);
	return 0;
}

void vt_libre(struct vt *t)
{
	if (t->hist)
		vt_borra_historia(t);
	free(t->hist);
	free(t->p);
	free(t->alt);
	free(t->sigue);
	free(t->sigue_alt);
	free(t->sucia);
	free(t->tabs);
	t->hist = NULL;
	t->p = t->alt = NULL;
	t->sigue = t->sigue_alt = t->sucia = t->tabs = NULL;
}

/* otro tamaño: lo de dentro se queda (por arriba a la izquierda); si encoge
 * de alto, lo de arriba sube a lo guardado (en la pantalla de siempre), como
 * en xterm, para que el cursor siga en su sitio */
int vt_tamano(struct vt *t, int cols, int filas)
{
	struct vt_celda *np[2];
	uint8_t *ns[2], *nsu, *nt;
	int k, x, y, quita = 0;

	acota(&cols, &filas);
	if (cols == t->cols && filas == t->filas)
		return 0;
	np[0] = calloc((size_t)cols * (size_t)filas, sizeof(struct vt_celda));
	np[1] = calloc((size_t)cols * (size_t)filas, sizeof(struct vt_celda));
	ns[0] = calloc((size_t)filas, 1);
	ns[1] = calloc((size_t)filas, 1);
	nsu = calloc((size_t)filas, 1);
	nt = calloc((size_t)cols, 1);
	if (!np[0] || !np[1] || !ns[0] || !ns[1] || !nsu || !nt) {
		free(np[0]), free(np[1]), free(ns[0]), free(ns[1]), free(nsu), free(nt);
		return -1;
	}
	if (t->cy >= filas)
		quita = t->cy - filas + 1;
	/* (lo que se va por arriba, a lo guardado: solo en la de siempre) */
	if (!t->alterna)
		for (y = 0; y < quita; y++)
			guarda_fila(t, y);
	for (k = 0; k < 2; k++) {
		struct vt_celda *p = k ? t->alt : t->p;
		uint8_t *s = k ? t->sigue_alt : t->sigue;
		/* (la otra pantalla no sube: en la de siempre lo hace la de dentro) */
		int q = quita;

		for (y = 0; y < filas; y++) {
			for (x = 0; x < cols; x++) {
				struct vt_celda *d = &np[k][y * cols + x];

				if (y + q < t->filas && x < t->cols)
					*d = p[(y + q) * t->cols + x];
				else
					d->c = ' ', d->fg = d->bg = VT_DEF, d->at = 0;
			}
			if (y + q < t->filas)
				ns[k][y] = s[y + q];
			/* (una letra ancha partida por el borde: fuera) */
			if (cols < t->cols && (np[k][y * cols + cols - 1].at & VT_ANCHA))
				np[k][y * cols + cols - 1].c = ' ', np[k][y * cols + cols - 1].at = 0;
		}
	}
	free(t->p), free(t->alt), free(t->sigue), free(t->sigue_alt), free(t->sucia), free(t->tabs);
	t->p = np[0];
	t->alt = np[1];
	t->sigue = ns[0];
	t->sigue_alt = ns[1];
	t->sucia = nsu;
	t->tabs = nt;
	t->cols = cols;
	t->filas = filas;
	tabs_de_siempre(t);
	t->cy -= quita;
	if (t->cy < 0)
		t->cy = 0;
	if (t->cx >= cols)
		t->cx = cols - 1;
	t->s_cy -= quita;
	if (t->s_cy < 0)
		t->s_cy = 0;
	if (t->s_cy >= filas)
		t->s_cy = filas - 1;
	if (t->s_cx >= cols)
		t->s_cx = cols - 1;
	t->arriba = 0;
	t->abajo = filas - 1;
	t->envolver = 0;
	todo_sucio(t);
	return 0;
}

static void pon_letra(struct vt *t, uint32_t c)
{
	int w = vt_ancho(c);
	struct vt_celda *e;

	if (w == 0)
		return;		/* (los acentos sueltos y los selectores: nada) */
	if (t->g0_lineas && c >= 0x60 && c <= 0x7E) {
		static const uint16_t dec[31] = {
			0x25C6, 0x2592, 0x2409, 0x240C, 0x240D, 0x240A, 0x00B0, 0x00B1, 0x2424, 0x240B, 0x2518, 0x2510, 0x250C, 0x2514, 0x253C, 0x23BA,
			0x23BB, 0x2500, 0x23BC, 0x23BD, 0x251C, 0x2524, 0x2534, 0x252C, 0x2502, 0x2264, 0x2265, 0x03C0, 0x2260, 0x00A3, 0x00B7,
		};
		c = dec[c - 0x60];
	}
	if (t->envolver) {
		if (t->autoenvolver) {
			t->sigue[t->cy] = 1;	/* (la envolvió el ancho) */
			t->cx = 0;
			avance(t);
		}
		t->envolver = 0;
	}
	if (w == 2 && t->cx == t->cols - 1) {
		/* (no cabe: a la línea siguiente) */
		limpia(t, t->cy, t->cx, t->cols);
		if (!t->autoenvolver)
			return;
		t->sigue[t->cy] = 1;
		t->cx = 0;
		avance(t);
	}
	if (t->insertar) {
		int n = t->cols - t->cx - w;

		if (n > 0)
			memmove(&CEL(t, t->cx + w, t->cy), &CEL(t, t->cx, t->cy), sizeof(struct vt_celda) * (size_t)n);
	}
	/* encima de media letra ancha: la otra media, fuera */
	if (CEL(t, t->cx, t->cy).at & VT_SEGUNDA && t->cx > 0)
		CEL(t, t->cx - 1, t->cy).c = ' ', CEL(t, t->cx - 1, t->cy).at = 0;
	if (CEL(t, t->cx, t->cy).at & VT_ANCHA && t->cx + 1 < t->cols && w == 1)
		CEL(t, t->cx + 1, t->cy).c = ' ', CEL(t, t->cx + 1, t->cy).at = 0;
	e = &CEL(t, t->cx, t->cy);
	e->c = c;
	e->fg = t->fg;
	e->bg = t->bg;
	e->at = t->at | (w == 2 ? VT_ANCHA : 0);
	if (w == 2) {
		e[1].c = 0;
		e[1].fg = t->fg;
		e[1].bg = t->bg;
		e[1].at = t->at | VT_SEGUNDA;
	}
	t->sucia[t->cy] = 1;
	t->cambios++;
	t->ultima = c;
	if (t->cx + w >= t->cols) {
		t->cx = t->cols - 1;
		t->envolver = 1;
	} else
		t->cx += w;
}

static void alterna(struct vt *t, int si, int guarda_cursor, int borra)
{
	struct vt_celda *x;

	if (si == t->alterna)
		return;
	if (si && guarda_cursor) {
		t->s_cx = t->cx, t->s_cy = t->cy, t->s_fg = t->fg, t->s_bg = t->bg, t->s_at = t->at;
		t->s_envolver = t->envolver;
	}
	x = t->p;
	t->p = t->alt;
	t->alt = x;
	{
		uint8_t *s = t->sigue;

		t->sigue = t->sigue_alt;
		t->sigue_alt = s;
	}
	t->alterna = si;
	if (si && borra) {
		int f;

		for (f = 0; f < t->filas; f++)
			limpia(t, f, 0, t->cols);
	}
	if (!si && guarda_cursor) {
		t->cx = t->s_cx, t->cy = t->s_cy, t->fg = t->s_fg, t->bg = t->s_bg, t->at = t->s_at;
		t->envolver = t->s_envolver;
	}
	todo_sucio(t);
}


static uint32_t color_ext(struct vt *t, int *i)
{
	int k = *i, n = t->npar;
	uint32_t r = VT_DEF;

	/* con «:» (38:5:n, 38:2::r:g:b o 38:2:r:g:b) */
	if (k + 1 < n && t->sub[k + 1]) {
		int g[8], ng = 0, j = k + 1;

		while (j < n && t->sub[j] && ng < 8)
			g[ng++] = t->par[j++];
		*i = j - 1;
		if (ng >= 2 && g[0] == 5)
			return VT_IDX | (uint32_t)(g[1] & 255);
		if (g[0] == 2 && ng >= 4) {
			int a = ng >= 5 ? ng - 3 : 1;

			return VT_RGB | (uint32_t)(g[a] & 255) << 16 | (uint32_t)(g[a + 1] & 255) << 8 | (uint32_t)(g[a + 2] & 255);
		}
		return r;
	}
	/* con «;» */
	if (k + 2 < n && t->par[k + 1] == 5) {
		*i = k + 2;
		return VT_IDX | (uint32_t)(t->par[k + 2] & 255);
	}
	if (k + 4 < n && t->par[k + 1] == 2) {
		*i = k + 4;
		return VT_RGB | (uint32_t)(t->par[k + 2] & 255) << 16 | (uint32_t)(t->par[k + 3] & 255) << 8 | (uint32_t)(t->par[k + 4] & 255);
	}
	*i = n;
	return r;
}

static void sgr(struct vt *t)
{
	int i;

	if (t->npar == 0)
		t->npar = 1, t->par[0] = 0, t->sub[0] = 0;
	for (i = 0; i < t->npar; i++) {
		int p = t->par[i];

		if (t->sub[i])
			continue;	/* (lo de detrás de «:» que no es un color: 4:3...) */
		switch (p) {
		case 0: t->fg = t->bg = VT_DEF; t->at = 0; break;
		case 1: t->at |= VT_NEGRITA; break;
		case 2: t->at |= VT_TENUE; break;
		case 3: t->at |= VT_CURSIVA; break;
		case 4:
			if (i + 1 < t->npar && t->sub[i + 1]) {
				if (t->par[i + 1] == 0)
					t->at &= (uint16_t)~VT_SUBRAYA;
				else
					t->at |= VT_SUBRAYA;
				i++;
			} else
				t->at |= VT_SUBRAYA;
			break;
		case 5: case 6: t->at |= VT_PARPADEO; break;
		case 7: t->at |= VT_INVERSO; break;
		case 8: t->at |= VT_OCULTO; break;
		case 9: t->at |= VT_TACHADO; break;
		case 21: t->at |= VT_SUBRAYA; break;
		case 22: t->at &= (uint16_t)~(VT_NEGRITA | VT_TENUE); break;
		case 23: t->at &= (uint16_t)~VT_CURSIVA; break;
		case 24: t->at &= (uint16_t)~VT_SUBRAYA; break;
		case 25: t->at &= (uint16_t)~VT_PARPADEO; break;
		case 27: t->at &= (uint16_t)~VT_INVERSO; break;
		case 28: t->at &= (uint16_t)~VT_OCULTO; break;
		case 29: t->at &= (uint16_t)~VT_TACHADO; break;
		case 38: t->fg = color_ext(t, &i); break;
		case 39: t->fg = VT_DEF; break;
		case 48: t->bg = color_ext(t, &i); break;
		case 49: t->bg = VT_DEF; break;
		case 58: (void)color_ext(t, &i); break;	/* (el color del subrayado: no se usa) */
		default:
			if (p >= 30 && p <= 37)
				t->fg = VT_IDX | (uint32_t)(p - 30);
			else if (p >= 40 && p <= 47)
				t->bg = VT_IDX | (uint32_t)(p - 40);
			else if (p >= 90 && p <= 97)
				t->fg = VT_IDX | (uint32_t)(p - 90 + 8);
			else if (p >= 100 && p <= 107)
				t->bg = VT_IDX | (uint32_t)(p - 100 + 8);
		}
	}
}

/* ---------------------------------------------------------------- los modos */
static int modo_privado(struct vt *t, int m, int si)	/* -1: no se sabe; si < 0, solo pregunta */
{
	int *v = 0;

	switch (m) {
	case 1: v = &t->teclas_app; break;
	case 6: v = &t->origen; break;
	case 7: v = &t->autoenvolver; break;
	case 12: return 2;		/* (el parpadeo del cursor: no parpadea) */
	case 25: v = &t->cursor_visible; break;
	case 1000: case 1002: case 1003:
		if (si >= 0)
			t->raton = si ? m : 0;
		return t->raton == m ? 1 : 2;
	case 1006:
		if (si >= 0)
			t->raton_sgr = si;
		return t->raton_sgr ? 1 : 2;
	case 1015: return 2;
	case 1004: v = &t->foco; break;
	case 2004: v = &t->pegado; break;
	case 2026:
		if (si >= 0)
			t->sincro = si;
		return t->sincro ? 1 : 2;
	case 47: case 1047:
		if (si >= 0)
			alterna(t, si, 0, m == 1047 && si);
		return t->alterna ? 1 : 2;
	case 1048:
		if (si > 0)
			t->s_cx = t->cx, t->s_cy = t->cy;
		else if (si == 0)
			t->cx = t->s_cx, t->cy = t->s_cy;
		return 1;
	case 1049:
		if (si >= 0)
			alterna(t, si, 1, 1);
		return t->alterna ? 1 : 2;
	default:
		return 0;
	}
	if (si >= 0) {
		*v = si;
		if (m == 6) {
			t->cx = 0;
			t->cy = si ? t->arriba : 0;
		}
		if (m == 25 || m == 7)
			t->sucia[t->cy] = 1;
	}
	return *v ? 1 : 2;
}


static void csi(struct vt *t, uint8_t f)
{
	int p0 = t->npar > 0 ? t->par[0] : 0, p1 = t->npar > 1 ? t->par[1] : 0, n = p0 ? p0 : 1, i;

	if (t->privado == '?') {
		if (f == 'h' || f == 'l') {
			for (i = 0; i < t->npar; i++)
				modo_privado(t, t->par[i], f == 'h');
		} else if (f == 'p' && t->inter == '$')
			responde_num(t, "\x1b[?", p0, modo_privado(t, p0, -1), -1, "$y");
		else if (f == 'n' && p0 == 6)
			responde_num(t, "\x1b[?", t->cy + 1, t->cx + 1, -1, "R");
		else if (f == 'J' || f == 'K') {
			t->privado = 0;
			csi(t, f);
		} else if (f == 'u')
		{ /* (el protocolo de teclado de kitty: no lo hay; no se contesta) */ }
		return;
	}
	if (t->privado == '>') {
		if (f == 'c')
			responde(t, "\x1b[>41;380;0c", -1);
		else if (f == 'q') {
			/* XTVERSION */
			responde(t, "\x1bP>|Hispa-64 Terminal (xterm)\x1b\\", -1);
		}
		return;
	}
	if (t->privado == '=' || t->privado == '<')
		return;
	if (t->inter == ' ') {
		if (f == 'q') {
			t->forma_cursor = p0;
			t->sucia[t->cy] = 1;
		}
		return;
	}
	if (t->inter == '!') {
		if (f == 'p') {	/* DECSTR */
			t->cursor_visible = 1, t->insertar = 0, t->origen = 0, t->autoenvolver = 1;
			t->arriba = 0, t->abajo = t->filas - 1, t->fg = t->bg = VT_DEF, t->at = 0;
		}
		return;
	}
	if (t->inter == '$' || t->inter == '"' || t->inter == '\'')
		return;
	if (f != 'b')
		t->envolver = 0;
	switch (f) {
	case 'A': t->cy -= n; if (t->cy < t->arriba && t->cy + n >= t->arriba) t->cy = t->arriba; break;
	case 'B': case 'e': t->cy += n; if (t->cy > t->abajo && t->cy - n <= t->abajo) t->cy = t->abajo; break;
	case 'C': case 'a': t->cx += n; break;
	case 'D': t->cx -= n; break;
	case 'E': t->cy += n, t->cx = 0; if (t->cy > t->abajo && t->cy - n <= t->abajo) t->cy = t->abajo; break;
	case 'F': t->cy -= n, t->cx = 0; if (t->cy < t->arriba && t->cy + n >= t->arriba) t->cy = t->arriba; break;
	case 'G': case '`': t->cx = n - 1; break;
	case 'd': t->cy = (t->origen ? t->arriba : 0) + n - 1; break;
	case 'H': case 'f': t->cy = (t->origen ? t->arriba : 0) + (p0 ? p0 : 1) - 1, t->cx = (p1 ? p1 : 1) - 1; break;
	case 'I': for (i = 0; i < n; i++) { do t->cx++; while (t->cx < t->cols - 1 && !t->tabs[t->cx]); } break;
	case 'Z': for (i = 0; i < n; i++) { do t->cx--; while (t->cx > 0 && !t->tabs[t->cx]); } break;
	case 'J':
		if (p0 == 0) {
			limpia(t, t->cy, t->cx, t->cols);
			for (i = t->cy + 1; i < t->filas; i++)
				limpia(t, i, 0, t->cols);
		} else if (p0 == 1) {
			for (i = 0; i < t->cy; i++)
				limpia(t, i, 0, t->cols);
			limpia(t, t->cy, 0, t->cx + 1);
		} else if (p0 == 2) {
			for (i = 0; i < t->filas; i++)
				limpia(t, i, 0, t->cols);
		} else if (p0 == 3)
			vt_borra_historia(t);	/* (ED 3: lo guardado, como xterm) */
		break;
	case 'K':
		if (p0 == 0)
			limpia(t, t->cy, t->cx, t->cols);
		else if (p0 == 1)
			limpia(t, t->cy, 0, t->cx + 1);
		else
			limpia(t, t->cy, 0, t->cols);
		break;
	case 'L': if (t->cy >= t->arriba && t->cy <= t->abajo) { baja(t, t->cy, t->abajo, n); t->cx = 0; } break;
	case 'M': if (t->cy >= t->arriba && t->cy <= t->abajo) { sube(t, t->cy, t->abajo, n); t->cx = 0; } break;
	case 'S': sube(t, t->arriba, t->abajo, n); break;
	case 'T': if (t->npar <= 1) baja(t, t->arriba, t->abajo, n); break;
	case 'P':
		if (n > t->cols - t->cx)
			n = t->cols - t->cx;
		memmove(&CEL(t, t->cx, t->cy), &CEL(t, t->cx + n, t->cy), sizeof(struct vt_celda) * (size_t)(t->cols - t->cx - n));
		limpia(t, t->cy, t->cols - n, t->cols);
		break;
	case '@':
		if (n > t->cols - t->cx)
			n = t->cols - t->cx;
		memmove(&CEL(t, t->cx + n, t->cy), &CEL(t, t->cx, t->cy), sizeof(struct vt_celda) * (size_t)(t->cols - t->cx - n));
		limpia(t, t->cy, t->cx, t->cx + n);
		break;
	case 'X': limpia(t, t->cy, t->cx, t->cx + n); break;
	case 'b':
		for (i = 0; i < n && i < 1000 && t->ultima; i++)
			pon_letra(t, t->ultima);
		break;
	case 'm': sgr(t); break;
	case 'r':
		t->arriba = (p0 ? p0 : 1) - 1;
		t->abajo = (p1 ? p1 : t->filas) - 1;
		if (t->arriba < 0 || t->abajo >= t->filas || t->arriba >= t->abajo)
			t->arriba = 0, t->abajo = t->filas - 1;
		t->cx = 0;
		t->cy = t->origen ? t->arriba : 0;
		break;
	case 's': t->s_cx = t->cx, t->s_cy = t->cy; break;
	case 'u': t->cx = t->s_cx, t->cy = t->s_cy; break;
	case 'g':
		if (p0 == 0 && t->cx < t->cols)
			t->tabs[t->cx] = 0;
		else if (p0 == 3)
			memset(t->tabs, 0, (size_t)t->cols);
		break;
	case 'h': case 'l':
		for (i = 0; i < t->npar; i++)
			if (t->par[i] == 4)
				t->insertar = f == 'h';
		break;
	case 'n':
		if (p0 == 6)
			responde_num(t, "\x1b[", (t->origen ? t->cy - t->arriba : t->cy) + 1, t->cx + 1, -1, "R");
		else if (p0 == 5)
			responde(t, "\x1b[0n", -1);
		break;
	case 'c':
		if (p0 == 0)
			responde(t, "\x1b[?62;22c", -1);
		break;
	case 't':
		if (p0 == 18)
			responde_num(t, "\x1b[8;", t->filas, t->cols, -1, "t");
		else if (p0 == 14)
			responde_num(t, "\x1b[4;", t->filas * t->celda_al, t->cols * t->celda_an, -1, "t");
		else if (p0 == 16)
			responde_num(t, "\x1b[6;", t->celda_al, t->celda_an, -1, "t");
		break;
	}
	if (t->cx < 0) t->cx = 0;
	if (t->cx >= t->cols) t->cx = t->cols - 1;
	if (t->cy < 0) t->cy = 0;
	if (t->cy >= t->filas) t->cy = t->filas - 1;
}


static void hex4(char *o, int v)
{
	static const char h[] = "0123456789abcdef";

	o[0] = h[(v >> 4) & 15], o[1] = h[v & 15], o[2] = h[(v >> 4) & 15], o[3] = h[v & 15];
}

static void responde_color(struct vt *t, const char *pre, uint32_t rgb)
{
	char o[64];
	int n = 0, i;

	for (i = 0; pre[i]; i++)
		o[n++] = pre[i];
	memcpy(o + n, "rgb:", 4), n += 4;
	hex4(o + n, (int)(rgb >> 16) & 255), n += 4, o[n++] = '/';
	hex4(o + n, (int)(rgb >> 8) & 255), n += 4, o[n++] = '/';
	hex4(o + n, (int)rgb & 255), n += 4;
	o[n++] = 0x1b, o[n++] = '\\';
	responde(t, o, n);
}

static void osc(struct vt *t)
{
	int num = 0, i = 0, k;
	char *s;

	t->osc[t->nosc < (int)sizeof t->osc ? t->nosc : (int)sizeof t->osc - 1] = 0;
	while (t->osc[i] >= '0' && t->osc[i] <= '9')
		num = num * 10 + t->osc[i++] - '0';
	if (t->osc[i] != ';')
		return;
	s = t->osc + i + 1;
	if (num == 0 || num == 2) {
		for (k = 0; s[k] && k < (int)sizeof t->titulo - 1; k++)
			t->titulo[k] = s[k];
		t->titulo[k] = 0;
		t->titulo_nuevo = 1;
	} else if ((num == 10 || num == 11 || num == 12) && s[0] == '?') {
		char pre[8] = "\x1b]1?;";

		pre[3] = (char)('0' + num - 10);
		responde_color(t, pre, num == 11 ? t->fondo : t->tinta);
	} else if (num == 4) {
		/* «4;n;?»: el color n de la paleta */
		int c = 0;

		k = 0;
		while (s[k] >= '0' && s[k] <= '9')
			c = c * 10 + s[k++] - '0';
		if (s[k] == ';' && s[k + 1] == '?' && c < 256) {
			char pre[16] = "\x1b]4;";
			int n = 4;

			n += pon_num(pre + n, c);
			pre[n++] = ';';
			pre[n] = 0;
			responde_color(t, pre, vt_rgb(t, VT_IDX | (uint32_t)c, 0));
		}
	}
	/* (8: los enlaces; 52: el portapapeles; 7, 133...: no se usan) */
}

/* ---------------------------------------------------------------- lo que llega */
enum { E_NORMAL, E_ESC, E_CSI, E_OSC, E_OSC_ESC, E_CADENA, E_CADENA_ESC, E_JUEGO, E_JUEGO1, E_OTRO };

void vt_entra(struct vt *t, const uint8_t *d, uint32_t n)
{
	uint32_t i;

	for (i = 0; i < n; i++) {
		uint8_t c = d[i];

		/* el UTF-8 (solo fuera de las órdenes) */
		if (t->estado == E_NORMAL) {
			if (t->utf_falta) {
				if ((c & 0xC0) == 0x80) {
					t->utf_v = t->utf_v << 6 | (c & 63);
					if (--t->utf_falta == 0)
						pon_letra(t, t->utf_v > 0x10FFFF ? 0xFFFD : t->utf_v);
					continue;
				}
				t->utf_falta = 0;
				pon_letra(t, 0xFFFD);
			}
			if (c >= 0xC2 && c < 0xE0) {
				t->utf_v = c & 31, t->utf_falta = 1;
				continue;
			}
			if (c >= 0xE0 && c < 0xF0) {
				t->utf_v = c & 15, t->utf_falta = 2;
				continue;
			}
			if (c >= 0xF0 && c < 0xF5) {
				t->utf_v = c & 7, t->utf_falta = 3;
				continue;
			}
			if (c >= 0x80) {
				pon_letra(t, 0xFFFD);
				continue;
			}
		}
		/* lo de control vale en medio de una orden (menos en las cadenas) */
		if (c < 32 && t->estado != E_OSC && t->estado != E_CADENA && t->estado != E_OSC_ESC && t->estado != E_CADENA_ESC) {
			switch (c) {
			case 7: t->campana++; break;
			case 8: if (t->cx > 0) t->cx--; t->envolver = 0; break;
			case 9:
				do
					t->cx++;
				while (t->cx < t->cols - 1 && !t->tabs[t->cx]);
				if (t->cx >= t->cols)
					t->cx = t->cols - 1;
				break;
			case 10: case 11: case 12: avance(t); t->envolver = 0; break;
			case 13: t->cx = 0; t->envolver = 0; break;
			case 14: case 15: break;
			case 24: case 26: t->estado = E_NORMAL; break;
			case 27:
				t->estado = E_ESC;
				break;
			}
			continue;
		}
		switch (t->estado) {
		case E_NORMAL:
			if (c == 127)
				break;
			pon_letra(t, c);
			break;
		case E_ESC:
			t->estado = E_NORMAL;
			switch (c) {
			case '[':
				t->estado = E_CSI;
				t->npar = 0;
				t->privado = t->inter = 0;
				memset(t->par, 0, sizeof t->par);
				memset(t->sub, 0, sizeof t->sub);
				break;
			case ']': t->estado = E_OSC; t->nosc = 0; break;
			case 'P': case '_': case '^': case 'X': t->estado = E_CADENA; break;
			case '(': t->estado = E_JUEGO; break;
			case ')': case '*': case '+': case '-': case '.': case '/': t->estado = E_JUEGO1; break;
			case '#': case '%': case ' ': t->estado = E_OTRO; break;
			case '7':
				t->s_cx = t->cx, t->s_cy = t->cy, t->s_at = t->at, t->s_fg = t->fg, t->s_bg = t->bg;
				t->s_envolver = t->envolver, t->s_g0 = t->g0_lineas;
				break;
			case '8':
				t->cx = t->s_cx, t->cy = t->s_cy, t->at = t->s_at, t->fg = t->s_fg, t->bg = t->s_bg;
				t->envolver = t->s_envolver, t->g0_lineas = t->s_g0;
				break;
			case 'D': avance(t); break;
			case 'E': t->cx = 0; avance(t); break;
			case 'H': if (t->cx < t->cols) t->tabs[t->cx] = 1; break;
			case 'M': retroceso_linea(t); break;
			case 'c': if (t->alterna) alterna(t, 0, 0, 0); reinicia(t); vt_borra_historia(t); break;
			case '=': t->teclado_app = 1; break;
			case '>': t->teclado_app = 0; break;
			case '\\': break;
			}
			break;
		case E_CSI:
			if (c >= '0' && c <= '9') {
				if (t->npar == 0)
					t->npar = 1;
				if (t->par[t->npar - 1] < 100000)
					t->par[t->npar - 1] = t->par[t->npar - 1] * 10 + c - '0';
			} else if (c == ';' || c == ':') {
				if (t->npar == 0)
					t->npar = 1;
				if (t->npar < 24) {
					t->sub[t->npar] = c == ':';
					t->par[t->npar++] = 0;
				}
			} else if (c == '?' || c == '>' || c == '=' || c == '<') {
				t->privado = c;
			} else if (c >= 0x20 && c <= 0x2F) {
				t->inter = c;
			} else if (c >= 0x40 && c <= 0x7E) {
				csi(t, c);
				t->estado = E_NORMAL;
			}
			break;
		case E_OSC:
			if (c == 7) {
				osc(t);
				t->estado = E_NORMAL;
			} else if (c == 27)
				t->estado = E_OSC_ESC;
			else if (t->nosc < (int)sizeof t->osc - 1)
				t->osc[t->nosc++] = (char)c;
			break;
		case E_OSC_ESC:
			if (c == '\\') {
				osc(t);
				t->estado = E_NORMAL;
			} else {
				t->estado = E_ESC;
				i--;	/* (ESC y otra cosa: lo que sea) */
			}
			break;
		case E_CADENA:
			if (c == 27)
				t->estado = E_CADENA_ESC;
			else if (c == 7)
				t->estado = E_NORMAL;
			break;
		case E_CADENA_ESC:
			t->estado = c == '\\' ? E_NORMAL : E_CADENA;
			break;
		case E_JUEGO:
			t->g0_lineas = c == '0';
			t->estado = E_NORMAL;
			break;
		case E_JUEGO1:
		case E_OTRO:
			t->estado = E_NORMAL;
			break;
		}
	}
}


/* ---------------------------------------------------------------- los colores */
uint32_t vt_rgb(const struct vt *t, uint32_t c, int es_fondo)
{
	static const uint32_t b16[16] = { 0x000000, 0xCD3131, 0x0DBC79, 0xE5E510, 0x2472C8, 0xBC3FBC, 0x11A8CD, 0xE5E5E5,
					  0x666666, 0xF14C4C, 0x23D18B, 0xF5F543, 0x3B8EEA, 0xD670D6, 0x29B8DB, 0xFFFFFF };
	static const uint8_t nivel[6] = { 0, 95, 135, 175, 215, 255 };

	if (c & VT_RGB)
		return c & 0xFFFFFF;
	if (c & VT_IDX) {
		int i = (int)(c & 255);

		if (i < 16)
			return t->paleta ? t->paleta[i] : b16[i];
		if (i < 232) {
			i -= 16;
			return (uint32_t)nivel[i / 36] << 16 | (uint32_t)nivel[i / 6 % 6] << 8 | nivel[i % 6];
		}
		i = 8 + (i - 232) * 10;
		return (uint32_t)i << 16 | (uint32_t)i << 8 | (uint32_t)i;
	}
	return es_fondo ? t->fondo : t->tinta;
}


/* ---------------------------------------------------------------- las líneas */
uint64_t vt_primera(const struct vt *t)
{
	return t->quitadas;
}

uint64_t vt_total(const struct vt *t)
{
	return t->quitadas + (uint64_t)t->hist_n + (uint64_t)t->filas;
}

const struct vt_celda *vt_linea_de(const struct vt *t, uint64_t l, int *n, int *sigue)
{
	if (l < t->quitadas || l >= vt_total(t))
		return NULL;
	l -= t->quitadas;
	if (l < (uint64_t)t->hist_n) {
		const struct vt_linea *h = &t->hist[(t->hist_ini + (int)l) % t->hist_max];

		*n = h->n;
		if (sigue)
			*sigue = h->sigue;
		return h->c;
	}
	l -= (uint64_t)t->hist_n;
	*n = t->cols;
	if (sigue)
		*sigue = t->sigue[l];
	return &t->p[l * (uint64_t)t->cols];
}

static int utf8(uint32_t c, char *o);

int vt_texto(const struct vt *t, uint64_t l0, int c0, uint64_t l1, int c1, char *d, int cabe)
{
	int k = 0;
	uint64_t l;

	if (cabe <= 0)
		return 0;
	for (l = l0; l <= l1; l++) {
		int n, sigue = 0, x, a, b, fin;
		const struct vt_celda *c = vt_linea_de(t, l, &n, &sigue);

		a = l == l0 ? c0 : 0;
		b = l == l1 ? c1 : n;
		if (b > n)
			b = n;
		/* (sin los blancos del final, si la línea acaba ahí) */
		fin = b;
		if (c && !(l == l1 && c1 < n))
			while (fin > a && (c[fin - 1].c == ' ' || c[fin - 1].c == 0))
				fin--;
		for (x = a; c && x < fin; x++) {
			char u[4];
			int m;

			if (c[x].at & VT_SEGUNDA)
				continue;
			m = utf8(c[x].c ? c[x].c : ' ', u);
			if (k + m >= cabe)
				return k;
			memcpy(d + k, u, (size_t)m);
			k += m;
		}
		if (l < l1 && !sigue) {
			if (k + 1 >= cabe)
				return k;
			d[k++] = '\n';
		}
	}
	return k;
}

static int pon(char *o, const char *s)
{
	int n = 0;

	while (s[n]) {
		o[n] = s[n];
		n++;
	}
	return n;
}

static int utf8(uint32_t c, char *o)
{
	if (c < 0x80)
		return o[0] = (char)c, 1;
	if (c < 0x800)
		return o[0] = (char)(0xC0 | c >> 6), o[1] = (char)(0x80 | (c & 63)), 2;
	if (c < 0x10000)
		return o[0] = (char)(0xE0 | c >> 12), o[1] = (char)(0x80 | ((c >> 6) & 63)), o[2] = (char)(0x80 | (c & 63)), 3;
	return o[0] = (char)(0xF0 | c >> 18), o[1] = (char)(0x80 | ((c >> 12) & 63)), o[2] = (char)(0x80 | ((c >> 6) & 63)), o[3] = (char)(0x80 | (c & 63)), 4;
}

int vt_tecla(const struct vt *t, uint32_t c, int mods, char *o)
{
	int n = 0, mod = 1 + ((mods & VT_M_MAYUS) ? 1 : 0) + ((mods & VT_M_ALT) ? 2 : 0) + ((mods & VT_M_CTRL) ? 4 : 0);
	static const char letra_cursor[] = "ABCD";

	if (c >= VT_T_ARRIBA && c <= VT_T_IZQUIERDA) {
		char l = letra_cursor[c == VT_T_ARRIBA ? 0 : c == VT_T_ABAJO ? 1 : c == VT_T_DERECHA ? 2 : 3];

		if (mod > 1) {
			n = pon(o, "\x1b[1;");
			n += pon_num(o + n, mod);
			o[n++] = l;
			return n;
		}
		o[0] = 0x1b, o[1] = t->teclas_app ? 'O' : '[', o[2] = l;
		return 3;
	}
	if (c == VT_T_INICIO || c == VT_T_FIN) {
		char l = c == VT_T_INICIO ? 'H' : 'F';

		if (mod > 1) {
			n = pon(o, "\x1b[1;");
			n += pon_num(o + n, mod);
			o[n++] = l;
			return n;
		}
		o[0] = 0x1b, o[1] = t->teclas_app ? 'O' : '[', o[2] = l;
		return 3;
	}
	if (c == VT_T_INSERT || c == VT_T_SUPR || c == VT_T_REPAG || c == VT_T_AVPAG || (c >= VT_T_F1 + 4 && c < VT_T_F1 + 12)) {
		static const int fn[8] = { 15, 17, 18, 19, 20, 21, 23, 24 };
		int k = c == VT_T_INSERT ? 2 : c == VT_T_SUPR ? 3 : c == VT_T_REPAG ? 5 : c == VT_T_AVPAG ? 6 : fn[c - VT_T_F1 - 4];

		n = pon(o, "\x1b[");
		n += pon_num(o + n, k);
		if (mod > 1) {
			o[n++] = ';';
			n += pon_num(o + n, mod);
		}
		o[n++] = '~';
		return n;
	}
	if (c >= VT_T_F1 && c < VT_T_F1 + 4) {
		if (mod > 1) {
			n = pon(o, "\x1b[1;");
			n += pon_num(o + n, mod);
			o[n++] = (char)('P' + (c - VT_T_F1));
			return n;
		}
		o[0] = 0x1b, o[1] = 'O', o[2] = (char)('P' + (c - VT_T_F1));
		return 3;
	}
	if (c == VT_T_TAB_ATRAS)
		return pon(o, "\x1b[Z");
	if (c == VT_T_TAB)
		return (mods & VT_M_MAYUS) ? pon(o, "\x1b[Z") : (o[0] = '\t', 1);
	if (c == VT_T_INTRO) {
		/* (Mayús o Alt con Intro: una línea nueva sin mandar, como en Claude Code) */
		if (mods & (VT_M_MAYUS | VT_M_ALT))
			return o[0] = 0x1b, o[1] = '\r', 2;
		return o[0] = '\r', 1;
	}
	if (c == VT_T_RETROCESO) {
		if (mods & VT_M_CTRL)
			return o[0] = 8, 1;
		if (mods & VT_M_ALT)
			return o[0] = 0x1b, o[1] = 127, 2;
		return o[0] = 127, 1;
	}
	if (c == VT_T_ESC)
		return o[0] = 0x1b, 1;
	if (c >= 0x110000)
		return 0;
	if (mods & VT_M_ALT)
		o[n++] = 0x1b;
	if ((mods & VT_M_CTRL) && ((c >= 'a' && c <= 'z') || (c >= '@' && c <= '_')))
		return o[n++] = (char)(c & 0x1F), n;
	if ((mods & VT_M_CTRL) && c == ' ')
		return o[n++] = 0, n;
	return n + utf8(c, o + n);
}

int vt_pega(const struct vt *t, const char *d, int n, char *o)
{
	int k = 0, i;

	if (t->pegado)
		k = pon(o, "\x1b[200~");
	for (i = 0; i < n; i++) {
		char c = d[i];

		if (c == '\r' && i + 1 < n && d[i + 1] == '\n')
			continue;
		if (c == '\n')
			c = '\r';
		/* (dentro de lo pegado no puede ir el final de lo pegado) */
		if (c == 0x1b && t->pegado)
			continue;
		o[k++] = c;
	}
	if (t->pegado)
		k += pon(o + k, "\x1b[201~");
	return k;
}

/* ---------------------------------------------------------------- el ratón */
int vt_raton(const struct vt *t, int boton, int suelta, int col, int fila, int mods, char *o)
{
	int b = boton, n;

	if (!t->raton)
		return 0;
	/* (1000: pulsar y soltar; 1002: también mover pulsado; 1003: mover siempre) */
	if ((boton & 32) && t->raton == 1000)
		return 0;
	if ((boton & 32) && (boton & 3) == 3 && t->raton != 1003)
		return 0;
	if (mods & VT_M_MAYUS)
		b |= 4;
	if (mods & VT_M_ALT)
		b |= 8;
	if (mods & VT_M_CTRL)
		b |= 16;
	if (t->raton_sgr) {
		n = pon(o, "\x1b[<");
		n += pon_num(o + n, b);
		o[n++] = ';';
		n += pon_num(o + n, col + 1);
		o[n++] = ';';
		n += pon_num(o + n, fila + 1);
		o[n++] = suelta ? 'm' : 'M';
		return n;
	}
	/* (el de X10: soltar es el botón 3; hasta la columna 223) */
	if (suelta)
		b = (b & ~3) | 3;
	if (col > 222)
		col = 222;
	if (fila > 222)
		fila = 222;
	o[0] = 0x1b, o[1] = '[', o[2] = 'M';
	o[3] = (char)(32 + b), o[4] = (char)(33 + col), o[5] = (char)(33 + fila);
	return 6;
}
