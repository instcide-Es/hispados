/* terminal.c - una zona de la pantalla que repite lo que pasa por la consola
 * serie (lo que escribe Hispa-ARM, que incluye el eco de lo que se teclea):
 * así quien NO tenga el cable ve igual el intérprete de órdenes.
 *
 * Entiende lo que manda la consola: UTF-8 (tildes, ñ, ¿, ¡, €), \r, \n, el
 * retroceso (\b) y las secuencias ANSI que usa la línea con edición: ESC [ n D
 * (izquierda), ESC [ n C (derecha), ESC [ K (borrar hasta el final), ESC [ 2 J
 * y ESC [ H (limpiar) y, desde la 0.0.6, ESC [ 7 m y ESC [ 0 m (o 27 m):
 * el vídeo inverso de los mensajes (la tinta de fondo y el fondo de tinta).
 * Las demás se pasan por alto. Guarda las letras en una
 * tabla (para poder desplazar y repintar) y pinta el cursor como un bloque.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define MAX_COL 240
#define MAX_FIL 64

static u32 celda[MAX_FIL][MAX_COL];
static u8 inversa[MAX_FIL][MAX_COL];	/* 1: en vídeo inverso */
static u8 inv;				/* lo que se escribe ahora, ¿inverso? */
static int par[4], npar;		/* los números de ESC [ a;b;c… */
static int zx, zy, esc, cols, filas, cx, cy, lista, sucio;
static u32 c_tinta, c_fondo, c_cursor;
static u32 cp;			/* UTF-8 a medias */
static int faltan;
static int ansi, ansi_num;	/* 0 nada, 1 tras ESC, 2 dentro de ESC [ */
static int tapada;		/* otra cosa ocupa su sitio en la pantalla: no pinta */

static void pinta_celda(int c, int f, int con_cursor)
{
	if (sucio || tapada || c < 0 || c >= cols || f < 0 || f >= filas)
		return;
	u32 u = celda[f][c] ? celda[f][c] : ' ';
	if (con_cursor)
		letra_pinta(zx + c * 8 * esc, zy + f * 16 * esc, u, esc, c_fondo, c_cursor);
	else if (inversa[f][c])
		letra_pinta(zx + c * 8 * esc, zy + f * 16 * esc, u, esc, c_fondo, c_tinta);
	else
		letra_pinta(zx + c * 8 * esc, zy + f * 16 * esc, u, esc, c_tinta, c_fondo);
}

void terminal_refresca(void)
{
	if (!lista || !sucio || tapada)
		return;
	sucio = 0;
	for (int f = 0; f < filas; f++)
		for (int c = 0; c < cols; c++)
			pinta_celda(c, f, 0);
	pinta_celda(cx, cy, 1);
}

void terminal_limpia(void)
{
	if (!lista)
		return;
	memset(celda, 0, sizeof celda);
	memset(inversa, 0, sizeof inversa);
	cx = cy = 0;
	if (tapada) {
		sucio = 1;
		return;
	}
	rect(zx, zy, cols * 8 * esc, filas * 16 * esc, c_fondo);
	sucio = 0;
	pinta_celda(0, 0, 1);
}

/* tapar (otra cosa se pinta en su sitio: el diagnóstico del USB) y
 * destapar (se repinta entera en el siguiente terminal_refresca) */
void terminal_tapa(int si)
{
	if (tapada && !si)
		sucio = 1;
	tapada = si;
}

static void sube(void)
{
	for (int f = 1; f < filas; f++) {
		memcpy(celda[f - 1], celda[f], sizeof celda[0]);
		memcpy(inversa[f - 1], inversa[f], sizeof inversa[0]);
	}
	memset(celda[filas - 1], 0, sizeof celda[0]);
	memset(inversa[filas - 1], 0, sizeof inversa[0]);
	sucio = 1;		/* se repinta entero en terminal_refresca() */
}

static void nueva_linea(void)
{
	if (cy + 1 < filas)
		cy++;
	else
		sube();
}

static void pon(u32 u)
{
	if (cx >= cols) {	/* al final de la fila, a la siguiente */
		cx = 0;
		nueva_linea();
	}
	celda[cy][cx] = u;
	inversa[cy][cx] = inv;
	pinta_celda(cx, cy, 0);
	cx++;
}

static void ansi_final(char c)
{
	int n = ansi_num ? ansi_num : 1;
	if (c == 'm') {			/* SGR: solo el vídeo inverso */
		if (npar < 4)
			par[npar++] = ansi_num;
		for (int i = 0; i < npar; i++) {
			if (par[i] == 7)
				inv = 1;
			else if (par[i] == 0 || par[i] == 27)
				inv = 0;
		}
		return;
	}
	switch (c) {
	case 'D': cx -= n; if (cx < 0) cx = 0; break;
	case 'C': cx += n; if (cx > cols - 1) cx = cols - 1; break;
	case 'K':
		for (int i = cx; i < cols; i++) {
			celda[cy][i] = 0;
			inversa[cy][i] = 0;
			pinta_celda(i, cy, 0);
		}
		break;
	case 'J':
		if (ansi_num == 2)
			terminal_limpia();
		break;
	case 'H': cx = cy = 0; break;
	default: break;		/* lo demás no hace falta aquí */
	}
}

void terminal_letra(char ch)
{
	if (!lista)
		return;
	u8 b = (u8)ch;
	int ox = cx, oy = cy;
	if (ansi == 1) {
		ansi = b == '[' ? 2 : 0;
		ansi_num = 0;
		npar = 0;
		return;
	}
	if (ansi == 2) {
		if (b >= '0' && b <= '9') {
			ansi_num = ansi_num * 10 + (b - '0');
			if (ansi_num > 999) ansi_num = 999;
			return;
		}
		if (b == ';') {
			if (npar < 4)
				par[npar++] = ansi_num;
			ansi_num = 0;
			return;
		}
		if (b == '?')
			return;
		ansi = 0;
		pinta_celda(ox, oy, 0);
		ansi_final((char)b);
		pinta_celda(cx, cy, 1);
		return;
	}
	if (faltan) {
		if ((b & 0xC0) == 0x80) {
			cp = (cp << 6) | (b & 63);
			if (--faltan == 0) {
				pinta_celda(ox, oy, 0);
				pon(cp);
				pinta_celda(cx < cols ? cx : cols - 1, cy, 1);
			}
			return;
		}
		faltan = 0;	/* mal formada: se olvida y se mira esta */
	}
	if (b >= 0xC0 && b < 0xF8) {
		faltan = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1;
		cp = b & (b >= 0xF0 ? 7 : b >= 0xE0 ? 15 : 31);
		return;
	}
	if (b >= 0x80)
		return;
	pinta_celda(ox, oy, 0);
	switch (b) {
	case 0x1B: ansi = 1; break;
	case '\r': cx = 0; break;
	case '\n': cx = 0; nueva_linea(); break;	/* también vuelve al principio */
	case '\b': if (cx > 0) cx--; break;
	case '\t': do pon(' '); while (cx % 8 && cx < cols); break;
	default:
		if (b >= 0x20 && b < 0x7F)
			pon(b);
		break;
	}
	pinta_celda(cx < cols ? cx : cols - 1, cy, 1);
}

void terminal_inicia(int x, int y, int w, int h, int e, u32 tinta, u32 fondo, u32 cursor)
{
	zx = x; zy = y; esc = e < 1 ? 1 : e;
	cols = w / (8 * esc);
	filas = h / (16 * esc);
	if (cols > MAX_COL) cols = MAX_COL;
	if (filas > MAX_FIL) filas = MAX_FIL;
	if (cols < 10 || filas < 1)
		return;
	c_tinta = tinta; c_fondo = fondo; c_cursor = cursor;
	lista = 1;
	terminal_limpia();
}
