/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/terminal/terminal.c - Hispa-64: el TERMINAL
 * (docs/64/HISPA-64.md, sección «El Terminal»), el intérprete de órdenes
 * (ORDENES) y cualquier programa de consola (vim, less, htop...) en una
 * ventana del escritorio, con el estilo de la Oficina 64 (oficina/comun:
 * tema.h, ui.c, hoy.c):
 *
 *  - pestañas: cada una con su terminal virtual (/dev/ptmx y /dev/pts/N:
 *    pty64.cas) y su intérprete; la activa, más clara, con una raya arriba
 *    y el nombre en negrita (no solo por el color); «+» abre otra, «×» la
 *    cierra; Ctrl+Mayús+T y Ctrl+Mayús+W, Ctrl+Tab y Ctrl+RePág/AvPág;
 *  - xterm-256color (vt64.c: lo de SSH.BIN de Hispa-Pentium): 16, 256 y 24
 *    bits, la otra pantalla, el ratón de los programas, el pegado entre
 *    corchetes, UTF-8 con ñ y tildes, letras anchas; las cajas, los bloques
 *    y el Braille se dibujan (así casan a cualquier tamaño);
 *  - la letra del sistema de ancho fijo (DejaVu Sans Mono, con negrita y
 *    cursiva) a la escala de la pantalla; Ctrl++ y Ctrl+- la cambian y
 *    Ctrl+0 la deja como estaba (se guarda);
 *  - el tema claro y el oscuro (los de la Oficina 64; sus 16 colores, con el
 *    contraste de las WCAG medido contra el fondo: pruebas_terminal.sh);
 *  - copiar y pegar: con el ratón (arrastrar, doble clic la palabra, triple
 *    la línea; con Mayús, aunque el programa quiera el ratón), Ctrl+Mayús+C
 *    y Ctrl+Mayús+V, y el menú del botón derecho y del «☰»;
 *  - el desplazamiento largo (10.000 líneas): la rueda, Mayús+RePág/AvPág,
 *    la barra de la derecha y un aviso abajo de lo que queda por debajo;
 *  - buscar (Ctrl+Mayús+F): en todo lo guardado, sin mirar las tildes (sí
 *    la ñ) y, si se quiere, las mayúsculas; cada resultado con un recuadro
 *    y el de ahora con uno grueso (no solo por el color), «N de M»;
 *  - el cursor no parpadea; la campana se ve (el título de la pestaña
 *    destella un momento con una marca), no suena.
 *
 *   TERMINAL [--claro|--oscuro] [--dir CARPETA] [-e PROGRAMA ARG...]
 * Lo que pasa lo dice por la salida («terminal: lista (...)»): lo miran
 * las pruebas. Ajustes: $HOME/.config/terminal/ajustes.txt (la letra).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "ui.h"
#include "tema.h"
#include "hoy.h"
#include "vt64.h"

const char ofi_programa[] = "TERMINAL";

#ifndef SO_P_TEXTO
#define SO_P_FLECHA 0
#define SO_P_TEXTO 7
#endif
/* (la forma del puntero: en Hispa-64, so_hispa64.c; en el anfitrión no hay) */
__attribute__((weak)) void so_puntero(int v, int forma)
{
	(void)v;
	(void)forma;
}

#define MAX_PEST 12
#define LETRA_MIN 8
#define LETRA_MAX 40

/* ---- los colores del terminal: los 16 de cada tema ----
 * (el claro: oscuros, para leerse sobre el blanco; el oscuro: claros sobre
 * el fondo oscuro; cada uno con 4,5:1 o más contra su fondo, menos el 0 y
 * el 8 —el negro y el gris—, que son de fondo o de lo apagado: 3:1) */
static const uint32_t pal_claro[16] = {
	0x1A212B, 0xB3261E, 0x1A7F37, 0x7D5B00, 0x1F5FC4, 0x9A2C9E, 0x0B6E80, 0x5F6B78,
	0x5D6876, 0xC62828, 0x22863A, 0x8A6500, 0x2560D0, 0xA733AB, 0x0A7C8F, 0x3D4652,
};
static const uint32_t pal_oscuro[16] = {
	0x3A4250, 0xFF7B72, 0x56D364, 0xE3B341, 0x79B8FF, 0xD2A8FF, 0x56D4DD, 0xD0D7DE,
	0x8B949E, 0xFFA198, 0x7EE787, 0xF2CC60, 0xA5D6FF, 0xE2C5FF, 0x87E5EE, 0xF6F8FA,
};
#define FONDO_CLARO 0xFFFFFF
#define TINTA_CLARO 0x1A212B
#define FONDO_OSCURO 0x161A20
#define TINTA_OSCURO 0xE6EAF0

/* ---- las pestañas ---- */
typedef struct {
	struct vt vt;
	int fd;			/* el maestro (-1: ya no) */
	pid_t pid;
	int acabado, codigo;
	char titulo[128];
	int desp;		/* las líneas que se ven de más arriba (0: abajo del todo) */
	u32 destello;		/* (tics) hasta cuándo destella el título (la campana) */
	char *sal;		/* lo que falta por mandar al programa (lo pegado largo) */
	int sal_n, sal_cabe;
	u32 campanas;
	int cur_f, cur_c, cur_v;	/* dónde se pintó el cursor (para borrarlo al moverse) */
} pestana;

static pestana *P[MAX_PEST];
static int np, act;
static int V;			/* la ventana */
static lienzo L;
static int AN, AL;
static int foco_v = 1;		/* la ventana tiene el teclado */
static char prog_e[512];	/* -e PROGRAMA ARG... (separados por \t) */
static char dir_ini[300];

/* ---- la letra ---- */
static int letra_px, letra_base_px;	/* el tamaño (puntos de pantalla) y el de siempre */
static int cara_n, cara_b, cara_c, cara_bc, falsas_b, falsas_c, falsas_bc;
static int CW, CH, ASC;			/* la celda y la línea de base */

/* ---- dónde está cada cosa ---- */
static int H_PEST;			/* lo alto de la barra de las pestañas */
static int H_BUSCA;			/* la de buscar (0 si está cerrada) */
static int X0, Y0, ANT, ALT;		/* la zona del terminal */
static ui_desp barra;
static int x_mas, x_busca, x_menu, an_boton;	/* los botones de la barra */
static int pest_x[MAX_PEST], pest_an;
static int encima = -1;			/* lo que tiene el ratón encima (para resaltarlo) */

/* ---- elegir con el ratón (las líneas, numeradas como en vt64.h) ---- */
static int eligiendo, hay_sel;
static uint64_t sel_l0, sel_l1;
static int sel_c0, sel_c1;		/* [l0,c0] a [l1,c1], c1 incluida */
static int sel_modo;			/* 1 letras, 2 palabras, 3 líneas */
static uint64_t anc_l;
static int anc_c;
static int arrastra_barra = -1, arr_y0, arr_pos0;
static int raton_prog;			/* el programa tiene el ratón pulsado */

/* ---- buscar ---- */
static int buscando;			/* la barra a la vista */
static char patron[256];
static int busca_mayus;
static struct { uint64_t l; int c0, c1; } *res;
static int n_res, cab_res, res_ahora = -1;
static uint32_t res_cambios = 0xFFFFFFFF;
static int res_de = -1;

static int todo_sucio = 1;
static int barra_sucia = 1;

static void dice_(const char *f, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void dice_(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	fputs("terminal: ", stdout);
	vprintf(f, a);
	fputs("\n", stdout);
	fflush(stdout);
	va_end(a);
}

static pestana *PA(void)
{
	return np ? P[act] : NULL;
}

static int oscuro(void)
{
	return ui_t->oscuro;
}

/* ================================================================ la letra */
static void ajustes_ruta(char *d, int cabe)
{
	const char *h = getenv("HOME");

	if (h && h[0] == '/' && strcmp(h, "/") && access(h, W_OK) == 0)
		fmt(d, (u32)cabe, "%s/.config/terminal", h);
	else
		fmt(d, (u32)cabe, "/tmp/terminal-%u", (u32)getuid());
}

static void lee_ajustes(void)
{
	char r[400], l[100];
	FILE *f;

	ajustes_ruta(r, sizeof r);
	strncat(r, "/ajustes.txt", sizeof r - strlen(r) - 1);
	f = fopen(r, "r");
	if (!f)
		return;
	while (fgets(l, sizeof l, f))
		if (!strncmp(l, "letra=", 6) && atoi(l + 6) >= LETRA_MIN && atoi(l + 6) <= LETRA_MAX)
			letra_px = atoi(l + 6);
	fclose(f);
}

static void guarda_ajustes(void)
{
	char r[400], t[440];
	FILE *f;

	ajustes_ruta(r, sizeof r);
	mkdir(r, 0700);
	fmt(t, sizeof t, "%s/ajustes.txt.nuevo", r);
	f = fopen(t, "w");
	if (!f)
		return;
	if (letra_px != letra_base_px)
		fprintf(f, "letra=%d\n", letra_px);
	if (fclose(f) == 0) {
		char d[440];

		fmt(d, sizeof d, "%s/ajustes.txt", r);
		rename(t, d);
	}
}

/* la celda para la letra de ahora */
static void mide_letra(void)
{
	int em = letra_px;

	cara_n = letra_cara(FAM_MONO, 0, 0, NULL);
	cara_b = letra_cara(FAM_MONO, 1, 0, &falsas_b);
	cara_c = letra_cara(FAM_MONO, 0, 1, &falsas_c);
	cara_bc = letra_cara(FAM_MONO, 1, 1, &falsas_bc);
	/* (el ancho: el de la «M», redondeado hacia arriba; lo alto: la letra
	 * entera, de 0,93 em por encima a 0,24 por debajo, y un punto de aire) */
	CW = (letra_milesimas(cara_n, 'M') * em + 999) / 1000;
	if (CW < 4)
		CW = 4;
	CH = (em * 1180 + 999) / 1000 + 1;
	ASC = (em * 930 + 500) / 1000 + (CH - (em * 1164 + 999) / 1000) / 2;
}

/* ================================================================ el dibujo de las celdas */
static u32 mezcla(u32 a, u32 b, int k)
{
	return lz_mezcla_color(a, b, k);
}

/* ---- las cajas (U+2500..257F): los brazos de cada una (arriba, derecha,
 * abajo, izquierda: 0 nada, 1 fino, 2 grueso, 3 doble) ---- */
static const char cajas[128][5] = {
	"0101", "0202", "1010", "2020", "0101", "0202", "1010", "2020", "0101", "0202", "1010", "2020", "0110", "0210", "0120", "0220",
	"0011", "0012", "0021", "0022", "1100", "1200", "2100", "2200", "1001", "1002", "2001", "2002", "1110", "1210", "2110", "1120",
	"2120", "2210", "1220", "2220", "1011", "1012", "2011", "1021", "2021", "2012", "1022", "2022", "0111", "0112", "0211", "0212",
	"0121", "0122", "0221", "0222", "1101", "1102", "1201", "1202", "2101", "2102", "2201", "2202", "1111", "1112", "1211", "1212",
	"2111", "1121", "2121", "2112", "2211", "1122", "1221", "2212", "1222", "2122", "2221", "2222", "0101", "0202", "1010", "2020",
	"0303", "3030", "0310", "0130", "0330", "0013", "0031", "0033", "1300", "3100", "3300", "1003", "3001", "3003", "1310", "3130",
	"3330", "1013", "3031", "3033", "0313", "0131", "0333", "1303", "3101", "3303", "1313", "3131", "3333", "0110", "0011", "1001",
	"1100", "xxxx", "xxxx", "xxxx", "0001", "1000", "0100", "0010", "0002", "2000", "0200", "0020", "0201", "1020", "0102", "2010",
};

static void raya(lienzo *l, int x0, int y0, int x1, int y1, int g, u32 c)	/* (un rectángulo de grosor g, de un punto a otro) */
{
	if (y0 == y1)
		lz_rect(l, x0 < x1 ? x0 : x1, y0 - g / 2, abs(x1 - x0) + (g + 1) / 2, g, c);
	else
		lz_rect(l, x0 - g / 2, y0 < y1 ? y0 : y1, g, abs(y1 - y0) + (g + 1) / 2, c);
}

/* un brazo de (cx, cy) hacia (ex, ey) de peso w */
static void brazo(lienzo *l, int cx, int cy, int ex, int ey, int w, int g, u32 c)
{
	if (w == 1)
		raya(l, cx, cy, ex, ey, g, c);
	else if (w == 2)
		raya(l, cx, cy, ex, ey, g * 2, c);
	else if (w == 3) {
		int d = g + 1;

		if (cy == ey) {
			raya(l, cx - (ex > cx ? d : -d), cy - d, ex, ey - d, g, c);
			raya(l, cx - (ex > cx ? d : -d), cy + d, ex, ey + d, g, c);
		} else {
			raya(l, cx - d, cy - (ey > cy ? d : -d), ex - d, ey, g, c);
			raya(l, cx + d, cy - (ey > cy ? d : -d), ex + d, ey, g, c);
		}
	}
}

static int dibuja_caja(lienzo *l, u32 ch, int x, int y, int an, u32 c)
{
	const char *b = cajas[ch - 0x2500];
	int cx = x + an / 2, cy = y + CH / 2, g = letra_px >= 20 ? 2 : 1;

	if (b[0] == 'x') {
		/* las diagonales */
		if (ch == 0x2571 || ch == 0x2573)
			lz_linea(l, x * 16, (y + CH) * 16, (x + an) * 16, y * 16, g * 16, c);
		if (ch == 0x2572 || ch == 0x2573)
			lz_linea(l, x * 16, y * 16, (x + an) * 16, (y + CH) * 16, g * 16, c);
		return 1;
	}
	if (ch >= 0x256D && ch <= 0x2570) {
		/* las esquinas redondas: un cuarto de círculo */
		int r = (an < CH ? an : CH) / 2, k, px0 = 0, py0 = 0;
		int sx = (ch == 0x256D || ch == 0x2570) ? 1 : -1, sy = (ch == 0x256D || ch == 0x256E) ? 1 : -1;
		int ox = cx + sx * r, oy = cy + sy * r;

		for (k = 0; k <= 8; k++) {
			double a = 3.14159265 / 2 * k / 8;
			int px = (int)((ox - sx * r * cos(a)) * 16);
			int py = (int)((oy - sy * r * sin(a)) * 16);

			if (k)
				lz_linea(l, px0, py0, px, py, g * 16 + 4, c);
			px0 = px, py0 = py;
		}
		/* (y lo recto hasta el borde) */
		raya(l, ox, cy, sx > 0 ? x + an : x, cy, g, c);
		raya(l, cx, oy, cx, sy > 0 ? y + CH : y, g, c);
		return 1;
	}
	if (b[0] != '0')
		brazo(l, cx, cy, cx, y, b[0] - '0', g, c);
	if (b[1] != '0')
		brazo(l, cx, cy, x + an, cy, b[1] - '0', g, c);
	if (b[2] != '0')
		brazo(l, cx, cy, cx, y + CH, b[2] - '0', g, c);
	if (b[3] != '0')
		brazo(l, cx, cy, x, cy, b[3] - '0', g, c);
	return 1;
}

/* los bloques (U+2580..259F) */
static int dibuja_bloque(lienzo *l, u32 ch, int x, int y, int an, u32 c, u32 fondo)
{
	int h2 = CH / 2, a2 = an / 2;

	if (ch == 0x2580)
		lz_rect(l, x, y, an, h2, c);
	else if (ch >= 0x2581 && ch <= 0x2588) {
		int k = (int)(ch - 0x2580), h = CH * k / 8;

		lz_rect(l, x, y + CH - h, an, h, c);
	} else if (ch >= 0x2589 && ch <= 0x258F) {
		int k = 8 - (int)(ch - 0x2588), w = an * k / 8;

		lz_rect(l, x, y, w ? w : 1, CH, c);
	} else if (ch == 0x2590)
		lz_rect(l, x + a2, y, an - a2, CH, c);
	else if (ch >= 0x2591 && ch <= 0x2593)
		lz_rect(l, x, y, an, CH, mezcla(fondo, c, 64 * (int)(ch - 0x2590)));
	else if (ch == 0x2594)
		lz_rect(l, x, y, an, CH / 8 ? CH / 8 : 1, c);
	else if (ch == 0x2595)
		lz_rect(l, x + an - (an / 8 ? an / 8 : 1), y, an / 8 ? an / 8 : 1, CH, c);
	else {
		/* los cuartos: arriba-izq, arriba-der, abajo-izq, abajo-der */
		static const u8 q[10] = { 4, 8, 1, 1 | 4 | 8, 1 | 8, 1 | 2 | 4, 1 | 2 | 8, 2, 2 | 4, 2 | 4 | 8 };
		u8 m = q[ch - 0x2596];

		if (m & 1) lz_rect(l, x, y, a2, h2, c);
		if (m & 2) lz_rect(l, x + a2, y, an - a2, h2, c);
		if (m & 4) lz_rect(l, x, y + h2, a2, CH - h2, c);
		if (m & 8) lz_rect(l, x + a2, y + h2, an - a2, CH - h2, c);
	}
	return 1;
}

/* el Braille (U+2800..28FF): 2 x 4 puntos */
static int dibuja_braille(lienzo *l, u32 ch, int x, int y, int an, u32 c)
{
	static const u8 bit[4][2] = { { 0x01, 0x08 }, { 0x02, 0x10 }, { 0x04, 0x20 }, { 0x40, 0x80 } };
	int f, k, r = an / 5 > 0 ? an / 5 : 1;

	for (f = 0; f < 4; f++)
		for (k = 0; k < 2; k++)
			if ((ch - 0x2800) & bit[f][k]) {
				int px = x + an * (1 + 2 * k) / 4, py = y + CH * (1 + 2 * f) / 8;

				lz_rect(l, px - r / 2, py - r / 2, r, r, c);
			}
	return 1;
}

/* una celda: el fondo y la letra (con sus marcas) */
static void pinta_celda(lienzo *l, const struct vt *t, const struct vt_celda *c, int x, int y, int elegida, int cursor_lleno)
{
	u32 fg = vt_rgb(t, c->fg, 0), bg = vt_rgb(t, c->bg, 1), tmp;
	int an = (c->at & VT_ANCHA) ? 2 * CW : CW, cara = cara_n, falsas = 0;
	u32 ch = c->c;

	if (c->at & VT_SEGUNDA)
		return;
	/* (lo de los 16 colores en negrita: el claro de los 8, como xterm) */
	if ((c->at & VT_NEGRITA) && (c->fg & VT_IDX) && (c->fg & 255) < 8)
		fg = vt_rgb(t, VT_IDX | ((c->fg & 255) + 8), 0);
	if (c->at & VT_INVERSO)
		tmp = fg, fg = bg, bg = tmp;
	if (elegida)
		tmp = fg, fg = bg, bg = tmp;
	if (cursor_lleno)
		tmp = fg, fg = bg, bg = tmp;
	if (c->at & VT_TENUE)
		fg = mezcla(fg, bg, 110);
	lz_rect(l, x, y, an, CH, bg);
	if ((c->at & VT_OCULTO) || ch <= ' ')
		goto marcas;
	if (ch >= 0x2500 && ch <= 0x257F) {
		dibuja_caja(l, ch, x, y, an, fg);
		goto marcas;
	}
	if (ch >= 0x2580 && ch <= 0x259F) {
		dibuja_bloque(l, ch, x, y, an, fg, bg);
		goto marcas;
	}
	if (ch >= 0x2800 && ch <= 0x28FF) {
		dibuja_braille(l, ch, x, y, an, fg);
		goto marcas;
	}
	if ((c->at & VT_NEGRITA) && (c->at & VT_CURSIVA))
		cara = cara_bc, falsas = falsas_bc;
	else if (c->at & VT_NEGRITA)
		cara = cara_b, falsas = falsas_b;
	else if (c->at & VT_CURSIVA)
		cara = cara_c, falsas = falsas_c;
	{
		/* (centrada en su celda: las de otra letra, que miden otra cosa, también) */
		int av = lz_letra(NULL, cara, letra_px * 4, falsas, 0, 0, ch, 0), x4 = x * 4 + (an * 4 - av) / 2;
		lienzo r = *l;

		if (r.rx0 < x) r.rx0 = x;
		if (r.rx1 > x + an) r.rx1 = x + an;
		if (r.ry0 < y) r.ry0 = y;
		if (r.ry1 > y + CH) r.ry1 = y + CH;
		lz_letra(&r, cara, letra_px * 4, falsas, x4 < x * 4 ? x * 4 : x4, y + ASC, ch, fg);
	}
marcas:
	if (c->at & VT_SUBRAYA)
		lz_rect(l, x, y + ASC + (CH - ASC) / 3, an, letra_px >= 20 ? 2 : 1, fg);
	if (c->at & VT_TACHADO)
		lz_rect(l, x, y + ASC - letra_px * 3 / 10, an, letra_px >= 20 ? 2 : 1, fg);
}

/* ================================================================ las líneas que se ven */
/* la línea (numerada como en vt64.h) de la fila f de la zona del terminal */
static uint64_t linea_de_fila(const pestana *p, int f)
{
	return vt_primera(&p->vt) + (uint64_t)p->vt.hist_n - (uint64_t)p->desp + (uint64_t)f;
}

static int en_sel(uint64_t l, int c)
{
	if (!hay_sel)
		return 0;
	if (l < sel_l0 || l > sel_l1)
		return 0;
	if (l == sel_l0 && c < sel_c0)
		return 0;
	if (l == sel_l1 && c > sel_c1)
		return 0;
	return 1;
}

static void pinta_fila(pestana *p, int f)
{
	struct vt *t = &p->vt;
	uint64_t l = linea_de_fila(p, f);
	int n = 0, x, y = Y0 + f * CH, sigue;
	const struct vt_celda *c = vt_linea_de(t, l, &n, &sigue);
	struct vt_celda blanco;
	u32 fondo = vt_rgb(t, VT_DEF, 1);
	int es_cursor = p->desp == 0 && t->cursor_visible && f == t->cy && !p->acabado;
	int i;

	lz_recorte(&L, X0, y, ANT, CH);
	lz_rect(&L, X0, y, ANT, CH, fondo);
	blanco.c = ' ';
	blanco.fg = blanco.bg = VT_DEF;
	blanco.at = 0;
	for (x = 0; x < t->cols; x++) {
		const struct vt_celda *e = (c && x < n) ? &c[x] : &blanco;
		int lleno = es_cursor && x == t->cx && foco_v && (t->forma_cursor <= 2);

		pinta_celda(&L, t, e, X0 + x * CW, y, en_sel(l, x), lleno);
	}
	/* los resultados de buscar: un recuadro (el de ahora, grueso) */
	if (buscando && n_res)
		for (i = 0; i < n_res; i++)
			if (res[i].l == l) {
				int rx = X0 + res[i].c0 * CW, ra = (res[i].c1 - res[i].c0) * CW;
				u32 cc = oscuro() ? 0xF2CC60 : 0x8A5A00;

				if (i == res_ahora) {
					lz_marco_grueso(&L, rx, y, ra, CH, 2, cc);
					lz_rect(&L, rx, y + CH - 3, ra, 3, cc);
				} else
					lz_marco(&L, rx, y, ra, CH, cc);
			}
	/* el cursor: lleno con el teclado; sin él, solo el marco; y sus formas */
	if (es_cursor) {
		int cx = X0 + t->cx * CW;
		u32 cc = vt_rgb(t, VT_DEF, 0);

		if (!foco_v && t->forma_cursor <= 2)
			lz_marco_grueso(&L, cx, y, CW, CH, letra_px >= 20 ? 2 : 1, cc);
		else if (t->forma_cursor == 3 || t->forma_cursor == 4)
			lz_rect(&L, cx, y + CH - (letra_px >= 20 ? 3 : 2), CW, letra_px >= 20 ? 3 : 2, cc);
		else if (t->forma_cursor == 5 || t->forma_cursor == 6)
			lz_rect(&L, cx, y, letra_px >= 20 ? 3 : 2, CH, cc);
	}
	lz_sin_recorte(&L);
}

/* ================================================================ la barra de las pestañas */
static void icono_x(lienzo *l, int cx, int cy, int r, u32 c)
{
	lz_linea(l, (cx - r) * 16, (cy - r) * 16, (cx + r) * 16, (cy + r) * 16, 28, c);
	lz_linea(l, (cx - r) * 16, (cy + r) * 16, (cx + r) * 16, (cy - r) * 16, 28, c);
}

static void icono_mas(lienzo *l, int cx, int cy, int r, u32 c)
{
	lz_rect(l, cx - r, cy - 1, 2 * r + 1, 2, c);
	lz_rect(l, cx - 1, cy - r, 2, 2 * r + 1, c);
}

static void icono_menu(lienzo *l, int cx, int cy, int r, u32 c)
{
	lz_rect(l, cx - r, cy - r * 2 / 3 - 1, 2 * r, 2, c);
	lz_rect(l, cx - r, cy - 1, 2 * r, 2, c);
	lz_rect(l, cx - r, cy + r * 2 / 3 - 1, 2 * r, 2, c);
}

static const char *titulo_de(const pestana *p)
{
	return p->titulo[0] ? p->titulo : "Órdenes";
}

static void pinta_barra(void)
{
	int k, y = 0, h = H_PEST, x;
	char t[160];

	lz_rect(&L, 0, 0, AN, h, UI_FONDO);
	lz_raya_h(&L, 0, h - 1, AN, UI_RAYA);
	an_boton = h - 8;
	x_menu = AN - an_boton - 6;
	x_busca = x_menu - an_boton - 4;
	{
		int libre = x_busca - 8 - an_boton - 10 - 6;

		pest_an = np ? libre / np : 0;
		if (pest_an > ui_esc(230))
			pest_an = ui_esc(230);
	}
	x = 6;
	for (k = 0; k < np; k++) {
		pestana *p = P[k];
		int activa = k == act, a = pest_an - 4, cerrar_x = x + a - h / 2;
		u32 fondo = activa ? UI_BLANCO : (encima == 100 + k ? UI_ENCIMA : UI_FONDO);
		lienzo r = L;

		pest_x[k] = x;
		lz_redondeado(&L, x, y + 4, a, h - 4 + 6, 6, fondo);
		if (activa) {
			/* (la activa: la raya del acento arriba, unida al terminal, el nombre en negrita) */
			lz_marco_redondeado(&L, x, y + 4, a, h - 4 + 6, 6, UI_RAYA_FUERTE);
			lz_rect(&L, x + 1, y + h - 1, a - 2, 2, fondo);
			lz_rect(&L, x + 4, y + 4, a - 8, 3, UI_ACENTO);
		} else if (k + 1 != act && k + 1 < np)
			lz_raya_v(&L, x + a + 1, y + 10, h - 18, UI_RAYA);
		lz_rect(&L, 0, h, AN, 0, 0);
		if (r.rx1 > cerrar_x - 6)
			r.rx1 = cerrar_x - 6;
		/* (el destello de la campana: una marca «♪» delante, que se ve sin color) */
		fmt(t, sizeof t, "%s%s%s", (p->destello && so_tics() < p->destello) ? "♪ " : "", p->acabado ? "(acabada) " : "", titulo_de(p));
		if (activa)
			lz_ui_negrita(&r, x + 12, y + 4 + (h - 4 + lz_ui_base() - lz_ui_alto() / 2) / 2 + 2, t, UI_TINTA);
		else
			lz_ui(&r, x + 12, y + 4 + (h - 4 + lz_ui_base() - lz_ui_alto() / 2) / 2 + 2, t, UI_TINTA);
		/* la × de cerrarla */
		if (encima == 200 + k)
			lz_redondeado(&L, cerrar_x - h / 4 - 3, y + h / 2 - h / 4 + 2 - 3, h / 2 + 6, h / 2 + 6, 4, UI_ENCIMA);
		icono_x(&L, cerrar_x, y + h / 2 + 2, h / 8 + 1, UI_TINTA_GRIS);
		x += pest_an;
	}
	lz_rect(&L, 0, h, AN, 0, 0);
	/* «+» (pestaña nueva), la lupa (buscar) y el «☰» (el menú) */
	x_mas = x + 4;
	if (np < MAX_PEST) {
		if (encima == 1)
			lz_redondeado(&L, x_mas, 4 + 2, an_boton, an_boton - 4, 6, UI_ENCIMA);
		icono_mas(&L, x_mas + an_boton / 2, h / 2 + 2, an_boton / 4, UI_TINTA);
	}
	if (encima == 2 || buscando)
		lz_redondeado(&L, x_busca, 4 + 2, an_boton, an_boton - 4, 6, buscando ? UI_PULSADO : UI_ENCIMA);
	if (buscando)
		lz_rect(&L, x_busca + 6, h - 6, an_boton - 12, 2, UI_ACENTO);	/* (pulsado: con raya) */
	ui_icono(&L, IC_BUSCAR, x_busca + (an_boton - ui_esc(18)) / 2, (h - ui_esc(18)) / 2 + 2, ui_esc(18), 0);
	if (encima == 3)
		lz_redondeado(&L, x_menu, 4 + 2, an_boton, an_boton - 4, 6, UI_ENCIMA);
	icono_menu(&L, x_menu + an_boton / 2, h / 2 + 2, an_boton / 4, UI_TINTA);
}

/* ================================================================ la barra de buscar */
static int bx_campo, ban_campo, bx_aa, bx_ant, bx_sig, bx_cerrar, bx_cuenta;

static void pinta_busca(void)
{
	int y = H_PEST, h = H_BUSCA, cy, bh;
	char t[80];
	lienzo r;

	if (!H_BUSCA)
		return;
	lz_rect(&L, 0, y, AN, h, UI_FONDO2);
	lz_raya_h(&L, 0, y + h - 1, AN, UI_RAYA);
	cy = y + h / 2;
	bh = h - 10;
	lz_ui(&L, 10, cy + lz_ui_base() - lz_ui_alto() / 2, "Buscar:", UI_TINTA);
	bx_campo = 16 + lz_ui_ancho("Buscar:");
	ban_campo = ui_esc(300);
	lz_rect(&L, bx_campo, y + 5, ban_campo, bh, UI_BLANCO);
	lz_marco_grueso(&L, bx_campo, y + 5, ban_campo, bh, 2, UI_ACENTO);	/* (el foco: el borde grueso) */
	r = L;
	r.rx0 = bx_campo + 4;
	r.rx1 = bx_campo + ban_campo - 4;
	{
		int w = lz_ui(&r, bx_campo + 8, cy + lz_ui_base() - lz_ui_alto() / 2, patron, UI_TINTA);

		lz_rect(&L, bx_campo + 8 + w + 1, y + 9, 2, bh - 8, UI_TINTA);	/* el cursor */
	}
	/* «Aa»: las mayúsculas (pulsado: hundido y con raya) */
	bx_aa = bx_campo + ban_campo + 8;
	if (busca_mayus) {
		lz_redondeado(&L, bx_aa, y + 5, bh + 8, bh, 5, UI_PULSADO);
		lz_rect(&L, bx_aa + 4, y + h - 7, bh, 2, UI_ACENTO);
	} else
		lz_marco_redondeado(&L, bx_aa, y + 5, bh + 8, bh, 5, UI_RAYA_FUERTE);
	(busca_mayus ? lz_ui_negrita : lz_ui)(&L, bx_aa + (bh + 8 - lz_ui_ancho("Aa")) / 2, cy + lz_ui_base() - lz_ui_alto() / 2, "Aa", UI_TINTA);
	/* anterior y siguiente: los triángulos */
	bx_ant = bx_aa + bh + 16;
	bx_sig = bx_ant + bh + 4;
	{
		int k;

		for (k = 0; k < 2; k++) {
			int bx = k ? bx_sig : bx_ant, cx = bx + bh / 2, s = bh / 5;
			int xy[6];

			if (encima == 10 + k)
				lz_redondeado(&L, bx, y + 5, bh, bh, 5, UI_ENCIMA);
			xy[0] = (cx - s) * 16, xy[1] = (cy + (k ? -s / 2 : s / 2)) * 16;
			xy[2] = (cx + s) * 16, xy[3] = xy[1];
			xy[4] = cx * 16, xy[5] = (cy + (k ? s : -s)) * 16;
			lz_poligono(&L, xy, 3, UI_TINTA);
		}
	}
	bx_cuenta = bx_sig + bh + 12;
	if (!patron[0])
		t[0] = 0;
	else if (!n_res)
		copia(t, "Sin resultados", sizeof t);
	else if (n_res >= cab_res && cab_res)
		fmt(t, sizeof t, "%d de más de %d", res_ahora + 1, n_res);
	else
		fmt(t, sizeof t, "%d de %d", res_ahora + 1, n_res);
	lz_ui(&L, bx_cuenta, cy + lz_ui_base() - lz_ui_alto() / 2, t, patron[0] && !n_res ? UI_TINTA : UI_TINTA_GRIS);
	bx_cerrar = AN - bh - 8;
	if (encima == 12)
		lz_redondeado(&L, bx_cerrar, y + 5, bh, bh, 5, UI_ENCIMA);
	icono_x(&L, bx_cerrar + bh / 2, cy, bh / 5, UI_TINTA);
}

/* ================================================================ todo */
static void coloca(void)
{
	H_PEST = lz_ui_alto() + 18;
	H_BUSCA = buscando ? lz_ui_alto() + 16 : 0;
	X0 = 6;
	Y0 = H_PEST + H_BUSCA + 4;
	ANT = AN - X0 - UI_DESP - 4;
	ALT = AL - Y0 - 4;
	if (ANT < CW * 2)
		ANT = CW * 2;
	if (ALT < CH)
		ALT = CH;
	barra.x = AN - UI_DESP - 1;
	barra.y = H_PEST + H_BUSCA;
	barra.an = UI_DESP;
	barra.al = AL - barra.y;
}

static void pon_tamano_pty(pestana *p)
{
	struct winsize w;

	if (p->fd < 0)
		return;
	memset(&w, 0, sizeof w);
	w.ws_row = (unsigned short)p->vt.filas;
	w.ws_col = (unsigned short)p->vt.cols;
	w.ws_xpixel = (unsigned short)(p->vt.cols * CW);
	w.ws_ypixel = (unsigned short)(p->vt.filas * CH);
	ioctl(p->fd, TIOCSWINSZ, &w);
}

/* el tamaño de las terminales para la zona de ahora */
static void ajusta_terminales(void)
{
	int k, cols, filas;

	coloca();
	cols = ANT / CW;
	filas = ALT / CH;
	for (k = 0; k < np; k++) {
		pestana *p = P[k];

		p->vt.celda_an = CW;
		p->vt.celda_al = CH;
		if (p->vt.cols != cols || p->vt.filas != filas) {
			vt_tamano(&p->vt, cols, filas);
			pon_tamano_pty(p);
		}
		if (p->desp > p->vt.hist_n)
			p->desp = p->vt.hist_n;
	}
}

static void pon_colores(pestana *p)
{
	p->vt.paleta = oscuro() ? pal_oscuro : pal_claro;
	p->vt.tinta = oscuro() ? TINTA_OSCURO : TINTA_CLARO;
	p->vt.fondo = oscuro() ? FONDO_OSCURO : FONDO_CLARO;
}

static void titulo_ventana(void)
{
	char t[200];

	if (np)
		fmt(t, sizeof t, "%s — Terminal", titulo_de(PA()));
	else
		copia(t, "Terminal", sizeof t);
	so_titulo(V, t);
}

static void pinta_todo(void)
{
	pestana *p = PA();
	int f;

	lz_sin_recorte(&L);
	/* (alrededor del terminal, su fondo) */
	lz_rect(&L, 0, H_PEST + H_BUSCA, AN, AL - H_PEST - H_BUSCA, oscuro() ? FONDO_OSCURO : FONDO_CLARO);
	pinta_barra();
	pinta_busca();
	if (p) {
		for (f = 0; f < p->vt.filas; f++)
			pinta_fila(p, f);
		memset(p->vt.sucia, 0, (size_t)p->vt.filas);
		p->cur_f = p->vt.cy;
		p->cur_c = p->vt.cx;
		p->cur_v = p->vt.cursor_visible;
		barra.total = p->vt.hist_n + p->vt.filas;
		barra.visto = p->vt.filas;
		barra.pos = p->vt.hist_n - p->desp;
		ui_desp_pinta(&L, &barra, encima == 4);
		/* lo que queda por debajo (si se ha subido) */
		if (p->desp > 0) {
			char t[80];
			int w, h = lz_ui_alto() + 8, x, y;

			fmt(t, sizeof t, "↓ %d líneas más abajo (Mayús+Fin)", p->desp);
			w = lz_ui_ancho(t) + 20;
			x = X0 + ANT - w - 8;
			y = AL - h - 8;
			lz_redondeado(&L, x, y, w, h, 6, UI_TINTA);
			lz_ui(&L, x + 10, y + 4 + lz_ui_base(), t, UI_FONDO);
		}
	}
	so_mapa(V, 0, 0, AN, AL, L.p, L.paso);
	todo_sucio = barra_sucia = 0;
}

/* solo lo que ha cambiado */
static void pinta(void)
{
	pestana *p = PA();
	int f, f0 = -1, f1 = -1;

	if (todo_sucio || !p) {
		pinta_todo();
		return;
	}
	if (barra_sucia) {
		pinta_barra();
		so_mapa(V, 0, 0, AN, H_PEST, L.p, L.paso);
		barra_sucia = 0;
	}
	if (p->vt.sincro)
		return;			/* (2026: el programa aún no ha acabado de dibujar) */
	/* (el cursor se ha movido: su fila de antes y la de ahora) */
	if (p->cur_f != p->vt.cy || p->cur_c != p->vt.cx || p->cur_v != p->vt.cursor_visible) {
		if (p->cur_f >= 0 && p->cur_f < p->vt.filas)
			p->vt.sucia[p->cur_f] = 1;
		p->vt.sucia[p->vt.cy] = 1;
		p->cur_f = p->vt.cy;
		p->cur_c = p->vt.cx;
		p->cur_v = p->vt.cursor_visible;
	}
	for (f = 0; f < p->vt.filas; f++)
		if (p->vt.sucia[f]) {
			pinta_fila(p, f);
			p->vt.sucia[f] = 0;
			if (f0 < 0)
				f0 = f;
			f1 = f;
		}
	if (f0 >= 0)
		so_mapa(V, X0, Y0 + f0 * CH, ANT, (f1 - f0 + 1) * CH, L.p + (size_t)(Y0 + f0 * CH) * L.paso + X0, L.paso);
}

/* ================================================================ las pestañas */
static const char *programa_de_ordenes(void)
{
	static const char *const sitios[] = { "/ORDENES", "/sistema/ORDENES", "/boot/prog/ORDENES", NULL };
	const char *e = getenv("TERMINAL_ORDENES");
	int i;

	if (e && e[0])
		return e;
	for (i = 0; sitios[i]; i++)
		if (access(sitios[i], X_OK) == 0)
			return sitios[i];
	return "/ORDENES";
}

static int abre_pestana(void)
{
	pestana *p;
	int m, cols, filas;
	char *nombre;
	pid_t h;

	if (np >= MAX_PEST)
		return -1;
	p = calloc(1, sizeof *p);
	if (!p)
		return -1;
	coloca();
	cols = ANT / CW;
	filas = ALT / CH;
	if (vt_inicia(&p->vt, cols, filas, VT_HISTORIA)) {
		free(p);
		return -1;
	}
	p->vt.celda_an = CW;
	p->vt.celda_al = CH;
	pon_colores(p);
	m = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
	if (m < 0 || grantpt(m) || unlockpt(m) || !(nombre = ptsname(m))) {
		dice_("no hay terminales virtuales (/dev/ptmx: %s)", strerror(errno));
		if (m >= 0)
			close(m);
		vt_entra(&p->vt, (const u8 *)"No se puede abrir una terminal virtual (/dev/ptmx).\r\n", 54);
		p->fd = -1;
		p->acabado = 1;
		P[np++] = p;
		return np - 1;
	}
	p->fd = m;
	pon_tamano_pty(p);
	{
		char ruta_esclavo[64];

		copia(ruta_esclavo, nombre, sizeof ruta_esclavo);
		h = fork();
		if (h == 0) {
			/* el hijo: su sesión, la terminal de control, y el intérprete */
			char *argv[32], e_buf[512], *s;
			int n = 0, fd;
			const char *casa = getenv("HOME");

			setsid();
			fd = open(ruta_esclavo, O_RDWR);
			if (fd < 0)
				_exit(126);
			ioctl(fd, TIOCSCTTY, 0);
			dup2(fd, 0);
			dup2(fd, 1);
			dup2(fd, 2);
			if (fd > 2)
				close(fd);
			signal(SIGCHLD, SIG_DFL);
			signal(SIGINT, SIG_DFL);
			signal(SIGPIPE, SIG_DFL);
			setenv("TERM", "xterm-256color", 1);
			setenv("COLORTERM", "truecolor", 1);
			setenv("TERM_PROGRAM", "Hispa-64 Terminal", 1);
			if (!getenv("LANG"))
				setenv("LANG", "es_ES.UTF-8", 1);
			if (!(dir_ini[0] && chdir(dir_ini) == 0) && casa && casa[0] == '/' && chdir(casa) != 0)
				casa = NULL;
			if (prog_e[0]) {
				copia(e_buf, prog_e, sizeof e_buf);
				for (s = strtok(e_buf, "\t"); s && n < 31; s = strtok(NULL, "\t"))
					argv[n++] = s;
			} else
				argv[n++] = (char *)programa_de_ordenes();
			argv[n] = NULL;
			execv(argv[0], argv);
			{
				const char *msj = "No se puede arrancar el intérprete de órdenes.\n";

				if (write(2, msj, strlen(msj)) < 0)
					_exit(127);
			}
			_exit(127);
		}
	}
	if (h < 0) {
		close(m);
		p->fd = -1;
		p->acabado = 1;
	}
	p->pid = h;
	fcntl(m, F_SETFL, O_NONBLOCK);
	P[np++] = p;
	dice_("pestaña %d: %s en %s (proceso %d), %dx%d", np, prog_e[0] ? "el programa" : "las órdenes", nombre ? nombre : "?", (int)h, cols, filas);
	return np - 1;
}

static void cambia_a(int k)
{
	if (k < 0 || k >= np)
		return;
	act = k;
	hay_sel = eligiendo = 0;
	res_de = -1;
	todo_sucio = 1;
	titulo_ventana();
}

static void cierra_pestana(int k)
{
	pestana *p;

	if (k < 0 || k >= np)
		return;
	p = P[k];
	if (p->fd >= 0)
		close(p->fd);	/* (cuelga la terminal: SIGHUP al intérprete) */
	if (p->pid > 0 && !p->acabado)
		waitpid(p->pid, NULL, WNOHANG);
	vt_libre(&p->vt);
	free(p->sal);
	free(p);
	memmove(&P[k], &P[k + 1], sizeof P[0] * (size_t)(np - k - 1));
	np--;
	dice_("pestaña %d cerrada (quedan %d)", k + 1, np);
	if (act >= np)
		act = np - 1;
	if (act < 0)
		act = 0;
	hay_sel = 0;
	res_de = -1;
	todo_sucio = 1;
	if (np)
		titulo_ventana();
}

/* lo que va al programa (por la cola, si no cabe de una vez) */
static void manda(pestana *p, const char *d, int n)
{
	if (!p || p->fd < 0 || n <= 0)
		return;
	if (!p->sal_n) {
		ssize_t r = write(p->fd, d, (size_t)n);

		if (r > 0) {
			d += r;
			n -= (int)r;
		}
		if (n <= 0)
			return;
	}
	if (p->sal_n + n > p->sal_cabe) {
		int c = (p->sal_n + n) * 2;
		char *q = realloc(p->sal, (size_t)c);

		if (!q)
			return;
		p->sal = q;
		p->sal_cabe = c;
	}
	memcpy(p->sal + p->sal_n, d, (size_t)n);
	p->sal_n += n;
}

static void vacia_cola(pestana *p)
{
	ssize_t r;

	if (!p->sal_n || p->fd < 0)
		return;
	r = write(p->fd, p->sal, (size_t)p->sal_n);
	if (r > 0) {
		memmove(p->sal, p->sal + r, (size_t)(p->sal_n - r));
		p->sal_n -= (int)r;
	}
}

/* el programa ha acabado */
static void acabado(int k)
{
	pestana *p = P[k];
	int s = 0;
	char t[200];

	if (p->acabado)
		return;
	p->acabado = 1;
	if (p->pid > 0 && waitpid(p->pid, &s, 0) == p->pid)
		p->codigo = WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s);
	close(p->fd);
	p->fd = -1;
	dice_("pestaña %d: el programa ha acabado con el código %d", k + 1, p->codigo);
	if (p->codigo == 0 && !getenv("TERMINAL_NO_CIERRA")) {
		cierra_pestana(k);
		return;
	}
	fmt(t, sizeof t, "\r\n\x1b[0;2m[El programa ha acabado con el código %d. Ctrl+Mayús+W cierra la pestaña; Intro abre otra.]\x1b[0m", p->codigo);
	vt_entra(&p->vt, (const u8 *)t, (u32)strlen(t));
	barra_sucia = 1;
}

/* lo que han escrito los programas; cuánto */
static int lee_programas(void)
{
	static u8 b[65536];
	int k, total = 0;

	for (k = 0; k < np; k++) {
		pestana *p = P[k];
		int vuelta;

		if (p->fd < 0)
			continue;
		vacia_cola(p);
		for (vuelta = 0; vuelta < 8; vuelta++) {
			ssize_t r = read(p->fd, b, sizeof b);

			if (r > 0) {
				u32 campanas = p->vt.campana;

				vt_entra(&p->vt, b, (u32)r);
				total += (int)r;
				if (p->vt.nresp) {
					manda(p, p->vt.resp, p->vt.nresp);
					p->vt.nresp = 0;
				}
				if (p->vt.titulo_nuevo) {
					p->vt.titulo_nuevo = 0;
					copia(p->titulo, p->vt.titulo, sizeof p->titulo);
					barra_sucia = 1;
					if (k == act)
						titulo_ventana();
				}
				if (p->vt.campana != campanas) {
					/* la campana se ve: el título destella con una marca */
					p->destello = so_tics() + so_hz() * 3 / 2;
					barra_sucia = 1;
					dice_("pestaña %d: la campana", k + 1);
				}
				if (k == act && p->desp) {
					/* (si se está mirando arriba, lo de arriba no se mueve) */
					;
				}
				continue;
			}
			if (r == 0 || (r < 0 && errno != EAGAIN && errno != EINTR)) {
				acabado(k);
				return total + 1;
			}
			break;
		}
	}
	return total;
}

/* ================================================================ elegir y copiar */
static int es_de_palabra(u32 c)
{
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c == '.' ||
	       c == '/' || c == '~' || c >= 0xC0;
}

static u32 letra_en(const pestana *p, uint64_t l, int c)
{
	int n = 0;
	const struct vt_celda *e = vt_linea_de(&p->vt, l, &n, NULL);

	if (!e || c < 0 || c >= n)
		return ' ';
	return e[c].c ? e[c].c : ' ';
}

static void ajusta_sel(const pestana *p, uint64_t l, int c)
{
	uint64_t a_l = anc_l, b_l = l;
	int a_c = anc_c, b_c = c;

	if (b_l < a_l || (b_l == a_l && b_c < a_c)) {
		uint64_t tl = a_l;
		int tc = a_c;

		a_l = b_l, a_c = b_c, b_l = tl, b_c = tc;
	}
	if (sel_modo == 2) {
		while (a_c > 0 && es_de_palabra(letra_en(p, a_l, a_c - 1)) && es_de_palabra(letra_en(p, a_l, a_c)))
			a_c--;
		while (b_c < p->vt.cols - 1 && es_de_palabra(letra_en(p, b_l, b_c + 1)) && es_de_palabra(letra_en(p, b_l, b_c)))
			b_c++;
	} else if (sel_modo == 3) {
		int n, sigue;

		/* la línea entera (con las que la envuelven) */
		while (a_l > vt_primera(&p->vt) && vt_linea_de(&p->vt, a_l - 1, &n, &sigue) && sigue)
			a_l--;
		while (vt_linea_de(&p->vt, b_l, &n, &sigue) && sigue && b_l + 1 < vt_total(&p->vt))
			b_l++;
		a_c = 0;
		b_c = p->vt.cols - 1;
	}
	sel_l0 = a_l, sel_c0 = a_c, sel_l1 = b_l, sel_c1 = b_c;
	hay_sel = 1;
	todo_sucio = 1;
}

static void copia_sel(void)
{
	pestana *p = PA();
	int cabe = 1 << 20, n;
	char *d;

	if (!p || !hay_sel)
		return;
	d = malloc((size_t)cabe);
	if (!d)
		return;
	n = vt_texto(&p->vt, sel_l0, sel_c0, sel_l1, sel_c1 + 1, d, cabe);
	so_al_portapapeles(d, (u32)n);
	dice_("copiado: %d octetos", n);
	free(d);
}

static void elige_todo(void)
{
	pestana *p = PA();

	if (!p)
		return;
	sel_l0 = vt_primera(&p->vt);
	sel_c0 = 0;
	sel_l1 = vt_total(&p->vt) - 1;
	sel_c1 = p->vt.cols - 1;
	hay_sel = 1;
	todo_sucio = 1;
}

static void pega(void)
{
	pestana *p = PA();
	u32 n = 0;
	char *d = so_del_portapapeles(&n), *o;
	int k;

	if (!d || !p)
		return;
	o = malloc((size_t)n + 16);
	if (o) {
		k = vt_pega(&p->vt, d, (int)n, o);
		manda(p, o, k);
		free(o);
		dice_("pegado: %u octetos", n);
	}
	so_suelta(d);
	p->desp = 0;
	todo_sucio = 1;
}

/* ================================================================ buscar */
/* la letra «doblada»: sin tilde (pero la ñ, ñ) y, si no se miran, en minúscula */
static u32 dobla(u32 c)
{
	static const char *const de = "áàâäÁÀÂÄéèêëÉÈÊËíìîïÍÌÎÏóòôöÓÒÔÖúùûüÚÙÛÜ";
	static const char a[] = "aaaaAAAAeeeeEEEEiiiiIIIIooooOOOOuuuuUUUU";
	const char *s = de;
	int i = 0;

	while (*s) {
		u32 u;
		int m = (int)utf8_lee((const u8 *)s, 4, &u);

		if (u == c) {
			c = (u8)a[i];
			break;
		}
		s += m;
		i++;
	}
	if (!busca_mayus) {
		if (c >= 'A' && c <= 'Z')
			c += 32;
		else if (c == 0xD1)
			c = 0xF1;
	}
	return c;
}

static void busca_todo(void)
{
	pestana *p = PA();
	u32 pat[128];
	int np_ = 0, i;
	uint64_t l;

	n_res = 0;
	res_ahora = -1;
	if (!p || !patron[0])
		return;
	for (i = 0; patron[i] && np_ < 128;) {
		u32 u;

		i += (int)utf8_lee((const u8 *)patron + i, 4, &u);
		pat[np_++] = dobla(u);
	}
	if (!res) {
		cab_res = 5000;
		res = malloc(sizeof *res * (size_t)cab_res);
		if (!res)
			return;
	}
	for (l = vt_primera(&p->vt); l < vt_total(&p->vt) && n_res < cab_res; l++) {
		int n = 0, x, k;
		const struct vt_celda *c = vt_linea_de(&p->vt, l, &n, NULL);

		if (!c)
			continue;
		for (x = 0; x + np_ <= n && n_res < cab_res; x++) {
			for (k = 0; k < np_; k++)
				if (dobla(c[x + k].c ? c[x + k].c : ' ') != pat[k])
					break;
			if (k == np_) {
				res[n_res].l = l;
				res[n_res].c0 = x;
				res[n_res].c1 = x + np_;
				n_res++;
				x += np_ - 1;
			}
		}
	}
	res_cambios = p->vt.cambios;
	res_de = act;
}

/* que se vea el resultado de ahora */
static void ve_res(void)
{
	pestana *p = PA();
	uint64_t abajo;

	if (!p || res_ahora < 0 || res_ahora >= n_res)
		return;
	abajo = vt_primera(&p->vt) + (uint64_t)p->vt.hist_n;	/* la primera de la pantalla */
	if (res[res_ahora].l >= abajo)
		p->desp = 0;
	else {
		int d = (int)(abajo - res[res_ahora].l) + p->vt.filas / 2;

		p->desp = d > p->vt.hist_n ? p->vt.hist_n : d;
	}
	todo_sucio = 1;
	dice_("buscar «%s»: %d de %d", patron, res_ahora + 1, n_res);
}

static void busca_otro(int sentido)
{
	if (!n_res)
		return;
	if (res_ahora < 0)
		res_ahora = sentido > 0 ? 0 : n_res - 1;
	else
		res_ahora = (res_ahora + sentido + n_res) % n_res;
	ve_res();
}

static void busca_nuevo(void)
{
	pestana *p = PA();

	busca_todo();
	/* (el primero desde abajo: el último que se ha visto) */
	if (n_res) {
		res_ahora = n_res - 1;
		(void)p;
		ve_res();
	} else
		dice_("buscar «%s»: sin resultados", patron);
	todo_sucio = 1;
}

static void abre_busca(int si)
{
	buscando = si;
	if (!si)
		n_res = 0, res_ahora = -1;
	ajusta_terminales();
	todo_sucio = 1;
	dice_("buscar: %s", si ? "abierto" : "cerrado");
}

/* ================================================================ la letra y el tema */
static void cambia_letra(int px)
{
	if (px < LETRA_MIN)
		px = LETRA_MIN;
	if (px > LETRA_MAX)
		px = LETRA_MAX;
	if (px == letra_px)
		return;
	letra_px = px;
	mide_letra();
	ajusta_terminales();
	guarda_ajustes();
	todo_sucio = 1;
	dice_("letra %d (la celda, %dx%d)", letra_px, CW, CH);
}

static void cambia_tema(int osc)
{
	int k;

	hoy_pon_tema(osc ? TEMA_HOY_OSCURO : TEMA_HOY_CLARO);
	for (k = 0; k < np; k++) {
		pon_colores(P[k]);
		memset(P[k]->vt.sucia, 1, (size_t)P[k]->vt.filas);
	}
	todo_sucio = 1;
	dice_("tema %s", osc ? "oscuro" : "claro");
}

/* ================================================================ el menú */
#define ETQ_MENU 0x7E10
static const char *const opciones_menu =
	"Copiar  (Ctrl+Mayús+C)|Pegar  (Ctrl+Mayús+V)|Seleccionar todo|-|Buscar…  (Ctrl+Mayús+F)|-|Pestaña nueva  (Ctrl+Mayús+T)|"
	"Cerrar la pestaña  (Ctrl+Mayús+W)|Ventana nueva|-|%s|Letra más grande  (Ctrl++)|Letra más pequeña  (Ctrl+-)|Letra normal  (Ctrl+0)|-|"
	"Borrar lo guardado|Acerca del Terminal";

static void abre_menu(int x, int y)
{
	char m[700];

	fmt(m, sizeof m, opciones_menu, oscuro() ? "Tema claro" : "Tema oscuro");
	so_menu(V, x, y, m, hay_sel ? 0 : 1u, ETQ_MENU);
}

static void acerca(void)
{
	pestana *p = PA();
	const char *t = "\r\n\x1b[1mTerminal de Hispa-64\x1b[0m — xterm-256color, UTF-8, pestañas, buscar y 10.000 líneas guardadas.\r\n"
			"Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.\r\n";

	if (p)
		vt_entra(&p->vt, (const u8 *)t, (u32)strlen(t));
	todo_sucio = 1;
}

static void elige_menu(int o)
{
	pestana *p = PA();

	switch (o) {
	case 0: copia_sel(); break;
	case 1: pega(); break;
	case 2: elige_todo(); break;
	case 4: abre_busca(1); break;
	case 6: if (abre_pestana() >= 0) cambia_a(np - 1); break;
	case 7: cierra_pestana(act); break;
	case 8: so_lanza("TERMINAL", ""); break;
	case 10: cambia_tema(!oscuro()); break;
	case 11: cambia_letra(letra_px + (letra_px >= 20 ? 2 : 1)); break;
	case 12: cambia_letra(letra_px - (letra_px > 20 ? 2 : 1)); break;
	case 13: cambia_letra(letra_base_px); break;
	case 15: if (p) { vt_borra_historia(&p->vt); p->desp = 0; todo_sucio = 1; } break;
	case 16: acerca(); break;
	}
}

/* ================================================================ el teclado */
static int a_vt(u32 t)
{
	switch (t) {
	case SO_T_ARRIBA: return VT_T_ARRIBA;
	case SO_T_ABAJO: return VT_T_ABAJO;
	case SO_T_IZQUIERDA: return VT_T_IZQUIERDA;
	case SO_T_DERECHA: return VT_T_DERECHA;
	case SO_T_INICIO: return VT_T_INICIO;
	case SO_T_FIN: return VT_T_FIN;
	case SO_T_RE_PAG: return VT_T_REPAG;
	case SO_T_AV_PAG: return VT_T_AVPAG;
	case SO_T_SUPR: return VT_T_SUPR;
	case SO_T_INSERTAR: return VT_T_INSERT;
	case SO_T_MAYUS_TAB: return VT_T_TAB_ATRAS;
	case SO_INTRO: return VT_T_INTRO;
	case SO_RETROCESO: return VT_T_RETROCESO;
	case SO_ESC: return VT_T_ESC;
	case SO_TAB: return VT_T_TAB;
	}
	if (t >= SO_T_F1 && t <= SO_T_F12)
		return VT_T_F1 + (int)(t - SO_T_F1);
	return 0;
}

static void desplaza(int n)
{
	pestana *p = PA();

	if (!p)
		return;
	p->desp += n;
	if (p->desp < 0)
		p->desp = 0;
	if (p->desp > p->vt.hist_n)
		p->desp = p->vt.hist_n;
	todo_sucio = 1;
}

static void tecla_busca(u32 t, int mods)
{
	int n = (int)strlen(patron);

	if (t == SO_ESC) {
		abre_busca(0);
		return;
	}
	if (t == SO_INTRO || t == SO_T_F3) {
		busca_otro((mods & SO_CON_MAYUS) ? 1 : -1);	/* (Intro: hacia arriba, lo de antes) */
		todo_sucio = 1;
		return;
	}
	if (t == SO_RETROCESO) {
		while (n > 0 && ((u8)patron[n - 1] & 0xC0) == 0x80)
			n--;
		if (n > 0)
			n--;
		patron[n] = 0;
		busca_nuevo();
		return;
	}
	if (t >= 32 && t < SO_T_BASE && !(mods & SO_CON_CONTROL)) {
		char u[4];
		int m = 0;

		if (t < 0x80)
			u[m++] = (char)t;
		else if (t < 0x800)
			u[m++] = (char)(0xC0 | t >> 6), u[m++] = (char)(0x80 | (t & 63));
		else
			u[m++] = (char)(0xE0 | t >> 12), u[m++] = (char)(0x80 | ((t >> 6) & 63)), u[m++] = (char)(0x80 | (t & 63));
		if (n + m < (int)sizeof patron - 1) {
			memcpy(patron + n, u, (size_t)m);
			patron[n + m] = 0;
		}
		busca_nuevo();
	}
}

static void tecla(u32 t, int mods)
{
	pestana *p = PA();
	char o[32];
	int n, ctrl = (mods & SO_CON_CONTROL) != 0, mayus = (mods & SO_CON_MAYUS) != 0, m = 0;

	/* ---- los atajos del Terminal (con Control y Mayús: los demás, del programa) ---- */
	if (ctrl && mayus && t >= 1 && t <= 26) {
		switch (t + 'A' - 1) {
		case 'C': copia_sel(); return;
		case 'V': pega(); return;
		case 'T': if (abre_pestana() >= 0) cambia_a(np - 1); return;
		case 'W': cierra_pestana(act); return;
		case 'F': abre_busca(!buscando); return;
		case 'N': so_lanza("TERMINAL", ""); return;
		case 'A': elige_todo(); return;
		}
	}
	if (ctrl && (t == '+' || t == '=')) {
		cambia_letra(letra_px + (letra_px >= 20 ? 2 : 1));
		return;
	}
	if (ctrl && t == '-') {
		cambia_letra(letra_px - (letra_px > 20 ? 2 : 1));
		return;
	}
	if (ctrl && t == '0') {
		cambia_letra(letra_base_px);
		return;
	}
	if (t == SO_T_CTRL_TAB || (ctrl && t == SO_T_AV_PAG)) {
		cambia_a((act + 1) % (np ? np : 1));
		return;
	}
	if (ctrl && t == SO_T_RE_PAG) {
		cambia_a((act + np - 1) % (np ? np : 1));
		return;
	}
	if (mayus && !ctrl && (t == SO_T_RE_PAG || t == SO_T_AV_PAG)) {
		desplaza(t == SO_T_RE_PAG ? (p ? p->vt.filas - 1 : 10) : -(p ? p->vt.filas - 1 : 10));
		return;
	}
	if (mayus && !ctrl && (t == SO_T_INICIO || t == SO_T_FIN) && p && !p->vt.alterna) {
		desplaza(t == SO_T_INICIO ? p->vt.hist_n : -p->desp);
		return;
	}
	if (t == SO_T_F11) {
		so_maximiza(V);
		return;
	}
	if (buscando) {
		tecla_busca(t, mods);
		return;
	}
	if (!p)
		return;
	if (p->acabado) {
		if (t == SO_INTRO) {
			cierra_pestana(act);
			if (abre_pestana() >= 0)
				cambia_a(np - 1);
		}
		return;
	}
	/* ---- al programa ---- */
	if (ctrl)
		m |= VT_M_CTRL;
	if (mayus)
		m |= VT_M_MAYUS;
	if (t >= 1 && t <= 26 && ctrl) {
		o[0] = (char)t;
		n = 1;
	} else if (t >= SO_T_ALT && t < SO_T_ALT + 26) {
		n = vt_tecla(&p->vt, 'a' + (t - SO_T_ALT), VT_M_ALT, o);
	} else if (a_vt(t)) {
		n = vt_tecla(&p->vt, (u32)a_vt(t), m, o);
	} else if (t < SO_T_BASE) {
		n = vt_tecla(&p->vt, t, 0, o);
	} else
		n = 0;
	if (n > 0) {
		manda(p, o, n);
		if (p->desp) {
			p->desp = 0;
			todo_sucio = 1;
		}
		if (hay_sel) {
			hay_sel = 0;
			todo_sucio = 1;
		}
	}
}

/* ================================================================ el ratón */
static int fila_col(int x, int y, uint64_t *l, int *c)
{
	pestana *p = PA();
	int f, k;

	if (!p)
		return 0;
	f = (y - Y0) / CH;
	k = (x - X0) / CW;
	if (y < Y0)
		f = -1;
	if (f < 0)
		f = 0;
	if (f >= p->vt.filas)
		f = p->vt.filas - 1;
	if (k < 0)
		k = 0;
	if (k >= p->vt.cols)
		k = p->vt.cols - 1;
	*l = linea_de_fila(p, f);
	*c = k;
	return 1;
}

/* qué hay en (x, y) de la barra de arriba (para resaltarlo): 100+k la
 * pestaña k, 200+k su ×, 1 «+», 2 buscar, 3 el menú, 4 la barra de la
 * derecha, 10/11/12 anterior, siguiente y cerrar la búsqueda; -1 nada */
static int que_hay(int x, int y)
{
	int k;

	if (y < H_PEST) {
		for (k = 0; k < np; k++)
			if (x >= pest_x[k] && x < pest_x[k] + pest_an - 4) {
				int cerrar_x = pest_x[k] + pest_an - 4 - H_PEST / 2;

				if (x >= cerrar_x - H_PEST / 4 - 3 && x < cerrar_x + H_PEST / 4 + 3)
					return 200 + k;
				return 100 + k;
			}
		if (x >= x_mas && x < x_mas + an_boton && np < MAX_PEST)
			return 1;
		if (x >= x_busca && x < x_busca + an_boton)
			return 2;
		if (x >= x_menu && x < x_menu + an_boton)
			return 3;
		return -1;
	}
	if (H_BUSCA && y < H_PEST + H_BUSCA) {
		int bh = H_BUSCA - 10;

		if (x >= bx_ant && x < bx_ant + bh)
			return 10;
		if (x >= bx_sig && x < bx_sig + bh)
			return 11;
		if (x >= bx_cerrar && x < bx_cerrar + bh)
			return 12;
		if (x >= bx_aa && x < bx_aa + bh + 8)
			return 13;
		return -1;
	}
	if (x >= barra.x)
		return 4;
	return -1;
}

static int mods_vt(int mods)
{
	return ((mods & SO_CON_MAYUS) ? VT_M_MAYUS : 0) | ((mods & SO_CON_CONTROL) ? VT_M_CTRL : 0);
}

static int al_programa_raton(const so_suceso *s, int boton, int suelta)
{
	pestana *p = PA();
	char o[32];
	int n, f, c;

	if (!p || !p->vt.raton || (s->mods & SO_CON_MAYUS) || p->desp || s->y < Y0 || s->x >= barra.x)
		return 0;
	f = (s->y - Y0) / CH;
	c = (s->x - X0) / CW;
	if (c < 0) c = 0;
	if (f >= p->vt.filas) f = p->vt.filas - 1;
	if (c >= p->vt.cols) c = p->vt.cols - 1;
	n = vt_raton(&p->vt, boton, suelta, c, f, mods_vt(s->mods), o);
	if (n > 0)
		manda(p, o, n);
	return 1;
}

static void raton(const so_suceso *s)
{
	pestana *p = PA();
	uint64_t l;
	int c, q;

	switch (s->clase) {
	case SO_BAJA:
		q = que_hay(s->x, s->y);
		if (s->botones & SO_BOTON_DER && q < 0 && s->y >= H_PEST + H_BUSCA) {
			abre_menu(s->x, s->y);
			return;
		}
		if (q >= 200) {
			cierra_pestana(q - 200);
			return;
		}
		if (q >= 100) {
			cambia_a(q - 100);
			return;
		}
		if (q == 1) {
			if (abre_pestana() >= 0)
				cambia_a(np - 1);
			return;
		}
		if (q == 2) {
			abre_busca(!buscando);
			return;
		}
		if (q == 3) {
			abre_menu(x_menu, H_PEST);
			return;
		}
		if (q == 10 || q == 11) {
			busca_otro(q == 10 ? -1 : 1);
			return;
		}
		if (q == 12) {
			abre_busca(0);
			return;
		}
		if (q == 13) {
			busca_mayus = !busca_mayus;
			busca_nuevo();
			return;
		}
		if (q == 4 && p) {
			int en = ui_desp_en(&barra, s->x, s->y);

			if (en == 1) desplaza(1);
			else if (en == 2) desplaza(-1);
			else if (en == 3) desplaza(p->vt.filas - 1);
			else if (en == 4) desplaza(-(p->vt.filas - 1));
			else if (en == 5) {
				arrastra_barra = 1;
				arr_y0 = s->y;
				arr_pos0 = p->vt.hist_n - p->desp;
			}
			return;
		}
		if (s->y < H_PEST + H_BUSCA || !p)
			return;
		if (al_programa_raton(s, (s->botones & SO_BOTON_IZQ) ? 0 : (s->botones & SO_BOTON_CEN) ? 1 : 2, 0)) {
			raton_prog = 1;
			return;
		}
		if (s->botones & SO_BOTON_CEN) {
			pega();
			return;
		}
		if (!(s->botones & SO_BOTON_IZQ))
			return;
		fila_col(s->x, s->y, &l, &c);
		sel_modo = s->veces >= 3 ? 3 : s->veces == 2 ? 2 : 1;
		if ((s->mods & SO_CON_MAYUS) && hay_sel && sel_modo == 1) {
			/* Mayús+clic: hasta aquí */
			ajusta_sel(p, l, c);
		} else {
			anc_l = l;
			anc_c = c;
			if (sel_modo == 1)
				hay_sel = 0, todo_sucio = 1;
			else
				ajusta_sel(p, l, c);
		}
		eligiendo = 1;
		return;
	case SO_MUEVE:
		q = que_hay(s->x, s->y);
		if (q != encima && !eligiendo && arrastra_barra < 0) {
			encima = q;
			todo_sucio = 1;
		}
		so_puntero(V, s->y >= Y0 && s->x < barra.x && q < 0 ? SO_P_TEXTO : SO_P_FLECHA);
		if (raton_prog) {
			al_programa_raton(s, 32 + ((s->botones & SO_BOTON_IZQ) ? 0 : (s->botones & SO_BOTON_CEN) ? 1 : 2), 0);
			return;
		}
		if (p && p->vt.raton == 1003 && !eligiendo)
			al_programa_raton(s, 32 + 3, 0);
		if (arrastra_barra >= 0 && p) {
			int pos = (int)ui_desp_arrastra(&barra, arr_pos0, arr_y0, s->y);

			p->desp = p->vt.hist_n - pos;
			desplaza(0);
			return;
		}
		if (eligiendo && p) {
			if (s->y < Y0 && p->desp < p->vt.hist_n)
				desplaza(1);
			else if (s->y >= Y0 + p->vt.filas * CH && p->desp > 0)
				desplaza(-1);
			fila_col(s->x, s->y, &l, &c);
			if (sel_modo == 1 && l == anc_l && c == anc_c && !hay_sel)
				return;
			ajusta_sel(p, l, c);
		}
		return;
	case SO_SUBE:
		if (raton_prog) {
			al_programa_raton(s, 0, 1);
			raton_prog = 0;
			return;
		}
		arrastra_barra = -1;
		if (eligiendo) {
			eligiendo = 0;
			if (hay_sel)
				dice_("elegido: de la línea %llu, %d, a la %llu, %d", (unsigned long long)sel_l0, sel_c0,
				      (unsigned long long)sel_l1, sel_c1);
		}
		return;
	case SO_RUEDA:
		if (!p)
			return;
		if (s->mods & SO_CON_CONTROL) {
			cambia_letra(letra_px + (s->pasos > 0 ? 1 : -1));
			return;
		}
		if (p->vt.raton && !p->desp && !(s->mods & SO_CON_MAYUS) && s->y >= Y0) {
			int k;

			for (k = 0; k < abs(s->pasos); k++)
				al_programa_raton(s, s->pasos > 0 ? 64 : 65, 0);
			return;
		}
		if (p->vt.alterna && !p->desp) {
			/* la otra pantalla (less, vim...) sin ratón: las flechas */
			char o[16];
			int k, n = vt_tecla(&p->vt, s->pasos > 0 ? VT_T_ARRIBA : VT_T_ABAJO, 0, o);

			for (k = 0; k < abs(s->pasos) * 3; k++)
				manda(p, o, n);
			return;
		}
		desplaza(s->pasos * 3);
		return;
	}
}

/* ================================================================ el principio */
/* (las pruebas del anfitrión, TERMINAL_CALMA=ms: antes de cada suceso del
 * guion, que los programas acaben de escribir: nada en «ms» milésimas) */
static int calma_ms;

static long ms_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void espera_calma(void)
{
	long t0 = ms_ahora(), ult = t0;

	while (ms_ahora() - ult < calma_ms && ms_ahora() - t0 < 5000) {
		if (lee_programas())
			ult = ms_ahora();
		else
			usleep(5000);
	}
	pinta();
}

static void pide_args(const char *args)
{
	char a[1024], *s, *g = NULL;
	int en_e = 0;

	copia(a, args, sizeof a);
	for (s = strtok_r(a, " ", &g); s; s = strtok_r(NULL, " ", &g)) {
		if (en_e) {
			if (prog_e[0])
				strncat(prog_e, "\t", sizeof prog_e - strlen(prog_e) - 1);
			strncat(prog_e, s, sizeof prog_e - strlen(prog_e) - 1);
			continue;
		}
		if (!strcmp(s, "--oscuro"))
			setenv("OFI_TEMA", "oscuro", 1);
		else if (!strcmp(s, "--claro"))
			setenv("OFI_TEMA", "claro", 1);
		else if (!strcmp(s, "--dir")) {
			s = strtok_r(NULL, " ", &g);
			if (s)
				copia(dir_ini, s, sizeof dir_ini);
		} else if (!strcmp(s, "-e"))
			en_e = 1;
	}
}

int ofi_principal(const char *args)
{
	int pan, pal, cols, filas, k;
	so_suceso s;
	u32 ult_lectura = 0;

	signal(SIGCHLD, SIG_DFL);	/* (el código del intérprete: con waitpid) */
	if (getenv("TERMINAL_CALMA"))
		calma_ms = atoi(getenv("TERMINAL_CALMA"));
	signal(SIGPIPE, SIG_IGN);
	pide_args(args);
	letras_inicia();
	hoy_inicia("terminal");
	if (ui_tema_cual() == TEMA_CLASICO)
		ui_tema_pon(TEMA_HOY_CLARO);
	letra_base_px = hoy_letra_actual() + 1;
	letra_px = letra_base_px;
	lee_ajustes();
	mide_letra();
	/* el tamaño: 100 x 30 (u 80 x 24 en lo pequeño), lo que quepa */
	so_pantalla(&pan, &pal);
	cols = 100;
	filas = 30;
	H_PEST = lz_ui_alto() + 18;
	AN = cols * CW + 6 + UI_DESP + 6;
	AL = filas * CH + H_PEST + 10;
	if (AN > pan - 40 || AL > pal - 60) {
		cols = 80;
		filas = 24;
		AN = cols * CW + 6 + UI_DESP + 6;
		AL = filas * CH + H_PEST + 10;
	}
	if (AN > pan - 20)
		AN = pan - 20;
	if (AL > pal - 40)
		AL = pal - 40;
	V = so_ventana("Terminal", AN, AL);
	if (!V)
		return 1;
	if (!lz_nuevo(&L, AN, AL))
		return 1;
	so_centra(V);
	coloca();
	if (abre_pestana() < 0)
		return 1;
	act = 0;
	titulo_ventana();
	ajusta_terminales();
	pinta_todo();
	dice_("lista (%dx%d, %d columnas x %d filas, letra %d: la celda %dx%d; tema %s)", AN, AL, P[0]->vt.cols, P[0]->vt.filas, letra_px, CW, CH,
	      oscuro() ? "oscuro" : "claro");
	for (;;) {
		int hubo = lee_programas(), r;

		if (hubo)
			ult_lectura = so_tics();
		if (!np)
			break;
		/* (si se está buscando, lo nuevo también) */
		if (buscando && patron[0] && PA() && (res_de != act || (PA()->vt.cambios != res_cambios && so_tics() - ult_lectura > so_hz() / 4))) {
			int antes = res_ahora;

			busca_todo();
			res_ahora = antes < n_res ? antes : n_res - 1;
			todo_sucio = 1;
		}
		/* (la campana: que se quite la marca) */
		for (k = 0; k < np; k++)
			if (P[k]->destello && so_tics() >= P[k]->destello) {
				P[k]->destello = 0;
				barra_sucia = 1;
			}
		pinta();
		r = so_lee_suceso_plazo(V, &s, hubo ? 1 : 15);
		if (!r)
			continue;
		switch (s.clase) {
		case SO_TECLA:
			tecla(s.tecla, s.mods);
			break;
		case SO_BAJA: case SO_MUEVE: case SO_SUBE: case SO_RUEDA:
			raton(&s);
			break;
		case SO_MENU:
			if (s.etiqueta == ETQ_MENU && s.opcion >= 0)
				elige_menu(s.opcion);
			break;
		case SO_TAMANO:
			if (s.x > 0 && s.y > 0 && (s.x != AN || s.y != AL)) {
				lz_suelta(&L);
				AN = s.x;
				AL = s.y;
				if (!lz_nuevo(&L, AN, AL))
					return 1;
				ajusta_terminales();
				todo_sucio = 1;
				dice_("ventana de %dx%d: %d columnas x %d filas", AN, AL, PA() ? PA()->vt.cols : 0, PA() ? PA()->vt.filas : 0);
			}
			break;
		case SO_FOCO:
			foco_v = s.foco;
			if (PA())
				PA()->vt.sucia[PA()->vt.cy] = 1;
			break;
		case SO_CERRAR:
		case SO_SALE:
			while (np)
				cierra_pestana(np - 1);
			break;
		}
		if (!np)
			break;
		if (calma_ms)
			espera_calma();
	}
	dice_("adiós");
	so_cierra_ventana(V);
	return 0;
}
