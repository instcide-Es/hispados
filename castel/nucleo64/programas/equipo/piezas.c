/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/piezas.c - Hispa-64: las piezas comunes de
 * ARCHIVOS y AJUSTES (piezas.h). */
#include <string.h>
#include <math.h>
#include <time.h>
#include "piezas.h"
#include "texto.h"

/* ---- los colores de los iconos: la tinta del tema, el papel y el acento ---- */
static u32 C_TINTA, C_PAPEL, C_ACENTO, C_ACENTO_CLARO, C_RELLENO;
static int X0, Y0, T;
/* coordenadas en una rejilla de 32 x 32, a dieciseisavos de punto */
#define PX(v) (X0 * 16 + (int)((v) * T / 2))
#define PY(v) (Y0 * 16 + (int)((v) * T / 2))

static void colores(int apagado)
{
	u32 fondo = ui_t->oscuro ? ui_t->fondo : 0xFFFFFF;

	C_TINTA = UI_TINTA;
	C_ACENTO = UI_ACENTO;
	C_PAPEL = ui_t->oscuro ? ui_mezcla(ui_t->campo, ui_t->tinta, 30) : 0xFFFFFF;
	C_ACENTO_CLARO = ui_mezcla(UI_ACENTO, fondo, ui_t->oscuro ? 120 : 165);
	C_RELLENO = ui_mezcla(UI_TINTA, fondo, ui_t->oscuro ? 170 : 215);
	if (apagado) {
		C_TINTA = ui_mezcla(C_TINTA, ui_t->fondo, 140);
		C_ACENTO = ui_mezcla(C_ACENTO, ui_t->fondo, 140);
		C_ACENTO_CLARO = ui_mezcla(C_ACENTO_CLARO, ui_t->fondo, 120);
	}
}

static int grosor(void)
{
	int g = T * 16 / 20;

	return g < 16 ? 16 : g;
}

static void pol(lienzo *l, const float *v, int n, u32 c)
{
	int xy[64], k;

	for (k = 0; k < n && k < 32; k++) {
		xy[2 * k] = PX(v[2 * k]);
		xy[2 * k + 1] = PY(v[2 * k + 1]);
	}
	lz_poligono(l, xy, n, c);
}

/* el borde de un polígono cerrado */
static void contorno(lienzo *l, const float *v, int n, u32 c)
{
	int k;

	for (k = 0; k < n; k++) {
		int j = (k + 1) % n;

		lz_linea(l, PX(v[2 * k]), PY(v[2 * k + 1]), PX(v[2 * j]), PY(v[2 * j + 1]), grosor(), c);
	}
}

static void figura(lienzo *l, const float *v, int n, u32 relleno, u32 borde)
{
	pol(l, v, n, relleno);
	contorno(l, v, n, borde);
}

static void raya(lienzo *l, float x0, float y0, float x1, float y1, u32 c)
{
	lz_linea(l, PX(x0), PY(y0), PX(x1), PY(y1), grosor(), c);
}

static void raya_g(lienzo *l, float x0, float y0, float x1, float y1, int g, u32 c)
{
	lz_linea(l, PX(x0), PY(y0), PX(x1), PY(y1), g, c);
}

static void rect(lienzo *l, float x, float y, float an, float al, u32 relleno, u32 borde)
{
	float v[8] = { x, y, x + an, y, x + an, y + al, x, y + al };

	figura(l, v, 4, relleno, borde);
}

static void circulo(lienzo *l, float cx, float cy, float r, u32 c)
{
	lz_circulo(l, PX(cx), PY(cy), (int)(r * T / 2), c);
}

/* un arco (de a0 a a1 grados, 0 = a la derecha, en el sentido del reloj) */
static void arco(lienzo *l, float cx, float cy, float r, float a0, float a1, u32 c)
{
	int k, n = 12;
	float pa = a0;

	for (k = 1; k <= n; k++) {
		float a = a0 + (a1 - a0) * k / n;

		raya(l, cx + r * cosf(pa * 3.14159f / 180), cy + r * sinf(pa * 3.14159f / 180),
		     cx + r * cosf(a * 3.14159f / 180), cy + r * sinf(a * 3.14159f / 180), c);
		pa = a;
	}
}

static void aro(lienzo *l, float cx, float cy, float r, u32 c)
{
	arco(l, cx, cy, r, 0, 360, c);
}

/* ---- las partes de los iconos ---- */
static void hoja(lienzo *l)
{
	float v[10] = { 6, 2, 20, 2, 27, 9, 27, 30, 6, 30 };
	float d[6] = { 20, 2, 20, 9, 27, 9 };

	figura(l, v, 5, C_PAPEL, C_TINTA);
	pol(l, d, 3, C_RELLENO);
	raya(l, 20, 2, 20, 9, C_TINTA);
	raya(l, 20, 9, 27, 9, C_TINTA);
}

static void lineas(lienzo *l, float y0, int n, float x0, float x1)
{
	int k;

	for (k = 0; k < n; k++)
		raya(l, x0, y0 + k * 4, k == n - 1 ? (x0 + x1) / 2 + 2 : x1, y0 + k * 4, C_TINTA);
}

static void carpeta(lienzo *l, int abierta)
{
	float atras[12] = { 2, 6, 12, 6, 15, 9, 30, 9, 30, 28, 2, 28 };

	figura(l, atras, 6, C_ACENTO_CLARO, C_TINTA);
	if (abierta) {
		float del[8] = { 5, 14, 31, 14, 28, 28, 2, 28 };

		figura(l, del, 4, C_ACENTO_CLARO, C_TINTA);
	} else {
		raya(l, 2, 12, 30, 12, C_TINTA);
	}
}

/* lo que va encima de la carpeta de un sitio (la casa, la flecha...) */
static void marca_casa(lienzo *l, float cx, float cy, float s)
{
	float tejado[6] = { cx - 6 * s, cy, cx, cy - 6 * s, cx + 6 * s, cy };
	float cuerpo[8] = { cx - 4.5f * s, cy, cx + 4.5f * s, cy, cx + 4.5f * s, cy + 6 * s, cx - 4.5f * s, cy + 6 * s };

	figura(l, cuerpo, 4, C_PAPEL, C_TINTA);
	figura(l, tejado, 3, C_ACENTO, C_TINTA);
	rect(l, cx - 1.2f * s, cy + 2.5f * s, 2.4f * s, 3.5f * s, C_TINTA, C_TINTA);
}

static void marca_flecha_abajo(lienzo *l, float cx, float cy, float s)
{
	float p[6] = { cx - 5 * s, cy, cx + 5 * s, cy, cx, cy + 5 * s };

	raya_g(l, cx, cy - 6 * s, cx, cy, grosor() * 2, C_ACENTO);
	figura(l, p, 3, C_ACENTO, C_ACENTO);
}

static void marca_monte(lienzo *l, float x, float y, float an, float al)
{
	float m[6] = { x, y + al, x + an * 0.45f, y + al * 0.25f, x + an * 0.8f, y + al };
	float m2[6] = { x + an * 0.5f, y + al, x + an * 0.72f, y + al * 0.55f, x + an, y + al };

	pol(l, m, 3, C_ACENTO);
	pol(l, m2, 3, ui_mezcla(C_ACENTO, C_TINTA, 90));
	circulo(l, x + an * 0.82f, y + al * 0.12f, an * 0.11f, C_TINTA);
}

static void marca_nota(lienzo *l, float cx, float cy, float s)
{
	circulo(l, cx - 2 * s, cy + 4 * s, 2.2f * s, C_TINTA);
	raya(l, cx - 0.2f * s, cy + 4 * s, cx - 0.2f * s, cy - 5 * s, C_TINTA);
	raya_g(l, cx - 0.2f * s, cy - 5 * s, cx + 3.5f * s, cy - 3 * s, grosor() * 2, C_ACENTO);
}

static void marca_play(lienzo *l, float cx, float cy, float s)
{
	float p[6] = { cx - 3 * s, cy - 4 * s, cx + 4 * s, cy, cx - 3 * s, cy + 4 * s };

	figura(l, p, 3, C_ACENTO, C_TINTA);
}

static void marca_doc(lienzo *l, float cx, float cy, float s)
{
	float v[8] = { cx - 4 * s, cy - 5 * s, cx + 4 * s, cy - 5 * s, cx + 4 * s, cy + 5 * s, cx - 4 * s, cy + 5 * s };

	figura(l, v, 4, C_PAPEL, C_TINTA);
	raya(l, cx - 2 * s, cy - 2 * s, cx + 2 * s, cy - 2 * s, C_TINTA);
	raya(l, cx - 2 * s, cy + 1 * s, cx + 2 * s, cy + 1 * s, C_TINTA);
}

static void disco(lienzo *l, int clase)
{
	float v[8] = { 3, 9, 29, 9, 29, 25, 3, 25 };

	figura(l, v, 4, C_RELLENO, C_TINTA);
	raya(l, 3, 19, 29, 19, C_TINTA);
	circulo(l, 25, 22, 1.4f, C_ACENTO);
	if (clase == 1) {	/* el del sistema: una marca de visto */
		raya_g(l, 8, 13, 11, 16, grosor() * 3 / 2, C_ACENTO);
		raya_g(l, 11, 16, 17, 11, grosor() * 3 / 2, C_ACENTO);
	}
}

static void usb(lienzo *l)
{
	float cuerpo[8] = { 9, 12, 23, 12, 23, 30, 9, 30 };
	float boca[8] = { 11, 3, 21, 3, 21, 12, 11, 12 };

	figura(l, boca, 4, C_PAPEL, C_TINTA);
	rect(l, 13, 6, 2, 2, C_TINTA, C_TINTA);
	rect(l, 17, 6, 2, 2, C_TINTA, C_TINTA);
	figura(l, cuerpo, 4, C_ACENTO_CLARO, C_TINTA);
	raya(l, 13, 24, 19, 24, C_TINTA);
}

static void tarjeta(lienzo *l)
{
	float v[10] = { 8, 3, 21, 3, 26, 8, 26, 29, 8, 29 };
	int k;

	figura(l, v, 5, C_ACENTO_CLARO, C_TINTA);
	for (k = 0; k < 4; k++)
		raya(l, 11 + k * 3.5f, 5, 11 + k * 3.5f, 10, C_TINTA);
	raya(l, 11, 22, 22, 22, C_TINTA);
}

static void papelera(lienzo *l, int llena)
{
	float cuerpo[8] = { 7, 9, 25, 9, 23, 30, 9, 30 };
	int k;

	if (llena) {
		float p1[8] = { 9, 3, 15, 1, 17, 7, 11, 8 };
		float p2[8] = { 16, 4, 22, 2, 24, 7, 18, 8 };

		figura(l, p1, 4, C_PAPEL, C_TINTA);
		figura(l, p2, 4, C_ACENTO_CLARO, C_TINTA);
	}
	figura(l, cuerpo, 4, C_RELLENO, C_TINTA);
	rect(l, 5, 7, 22, 2.5f, C_PAPEL, C_TINTA);
	for (k = 0; k < 3; k++)
		raya(l, 12 + k * 4, 13, 12 + k * 4, 26, C_TINTA);
}

static void monitor(lienzo *l)
{
	float pie[8] = { 13, 24, 19, 24, 21, 29, 11, 29 };

	rect(l, 2, 4, 28, 19, C_RELLENO, C_TINTA);
	rect(l, 4.5f, 6.5f, 23, 14, C_ACENTO_CLARO, C_ACENTO_CLARO);
	figura(l, pie, 4, C_RELLENO, C_TINTA);
}

static void lupa(lienzo *l)
{
	aro(l, 13, 13, 8, C_TINTA);
	raya_g(l, 19, 19, 28, 28, grosor() * 2, C_TINTA);
}

static void flecha(lienzo *l, int dir)
{
	/* 0 izquierda, 1 derecha, 2 arriba */
	if (dir == 0) {
		raya(l, 26, 16, 7, 16, C_TINTA);
		raya(l, 7, 16, 14, 9, C_TINTA);
		raya(l, 7, 16, 14, 23, C_TINTA);
	} else if (dir == 1) {
		raya(l, 6, 16, 25, 16, C_TINTA);
		raya(l, 25, 16, 18, 9, C_TINTA);
		raya(l, 25, 16, 18, 23, C_TINTA);
	} else {
		raya(l, 16, 27, 16, 7, C_TINTA);
		raya(l, 16, 7, 9, 14, C_TINTA);
		raya(l, 16, 7, 23, 14, C_TINTA);
	}
}

static void ext_en_hoja(lienzo *l, int x, int y, int t, const char *ext)
{
	char e[8];
	int an, h, bx, by, i;

	if (!ext || !ext[0] || t < 40)
		return;
	for (i = 0; ext[i] && i < 5; i++)
		e[i] = ext[i];
	e[i] = 0;
	an = lz_ui_ancho_negrita(e);
	h = lz_ui_alto();
	if (an + 8 > t * 26 / 32)
		return;
	bx = x + t / 2 - an / 2 - 4;
	by = y + t * 21 / 32 - h / 2;
	lz_redondeado(l, bx, by, an + 8, h, 3, C_ACENTO);
	lz_ui_negrita(l, bx + 4, by + lz_ui_base(), e, ui_t->oscuro ? 0x10141A : 0xFFFFFF);
}

void pi_icono(lienzo *l, int ic, int x, int y, int t, int apagado, const char *ext)
{
	X0 = x;
	Y0 = y;
	T = t;	/* (la rejilla es de 32: PX(v) = x*16 + v*t/2 dieciseisavos) */
	colores(apagado);
	switch (ic) {
	case PI_CARPETA:
		carpeta(l, 0);
		break;
	case PI_CARPETA_ABIERTA:
		carpeta(l, 1);
		break;
	case PI_CASA:
		carpeta(l, 0);
		marca_casa(l, 16, 17, 1);
		break;
	case PI_DOCUMENTOS:
		carpeta(l, 0);
		marca_doc(l, 16, 20, 1);
		break;
	case PI_DESCARGAS:
		carpeta(l, 0);
		marca_flecha_abajo(l, 16, 19, 1);
		break;
	case PI_IMAGENES:
		carpeta(l, 0);
		marca_monte(l, 9, 14, 14, 11);
		break;
	case PI_MUSICA_C:
		carpeta(l, 0);
		marca_nota(l, 16, 19, 0.9f);
		break;
	case PI_VIDEOS:
		carpeta(l, 0);
		marca_play(l, 16, 20, 1);
		break;
	case PI_ARCHIVO:
		hoja(l);
		break;
	case PI_TEXTO:
		hoja(l);
		if (t < 40)
			lineas(l, 13, 4, 10, 23);
		else
			lineas(l, 12, 2, 10, 23);
		break;
	case PI_DOCUMENTO:
		hoja(l);
		rect(l, 9, 11, 15, 3, C_ACENTO, C_ACENTO);
		if (t < 40)
			lineas(l, 18, 3, 10, 23);
		break;
	case PI_HOJA:
		hoja(l);
		if (t < 40) {
			rect(l, 9, 12, 15, 15, C_PAPEL, C_TINTA);
			raya(l, 9, 17, 24, 17, C_TINTA);
			raya(l, 9, 22, 24, 22, C_TINTA);
			raya(l, 14, 12, 14, 27, C_TINTA);
			raya(l, 19, 12, 19, 27, C_TINTA);
		} else {
			rect(l, 9, 11, 15, 6, C_PAPEL, C_TINTA);
			raya(l, 14, 11, 14, 17, C_TINTA);
			raya(l, 19, 11, 19, 17, C_TINTA);
		}
		break;
	case PI_PDF:
		hoja(l);
		if (t < 40) {
			rect(l, 8, 15, 17, 8, C_ACENTO, C_TINTA);
			lineas(l, 12, 1, 10, 23);
		} else
			lineas(l, 12, 2, 10, 23);
		break;
	case PI_IMAGEN:
		hoja(l);
		if (t < 40)
			marca_monte(l, 9, 13, 15, 13);
		else
			marca_monte(l, 9, 10, 15, 6);
		break;
	case PI_MUSICA:
		hoja(l);
		marca_nota(l, 16, t < 40 ? 19 : 12, t < 40 ? 1 : 0.6f);
		break;
	case PI_VIDEO:
		hoja(l);
		marca_play(l, 16, t < 40 ? 19 : 12, t < 40 ? 1 : 0.6f);
		break;
	case PI_COMPRIMIDO: {
		int k;

		hoja(l);
		for (k = 0; k < 6; k++)
			rect(l, k % 2 ? 16 : 13.5f, 4 + k * 3, 2.5f, 2, C_TINTA, C_TINTA);
		rect(l, 13, 23, 5, 5, C_ACENTO, C_TINTA);
		break;
	}
	case PI_PROGRAMA:
		rect(l, 3, 5, 26, 22, C_PAPEL, C_TINTA);
		rect(l, 3, 5, 26, 5, C_ACENTO, C_TINTA);
		raya(l, 8, 16, 12, 19, C_TINTA);
		raya(l, 12, 19, 8, 22, C_TINTA);
		raya(l, 14, 22, 20, 22, C_TINTA);
		break;
	case PI_WEB:
		circulo(l, 16, 16, 12, C_ACENTO_CLARO);
		aro(l, 16, 16, 12, C_TINTA);
		raya(l, 4, 16, 28, 16, C_TINTA);
		raya(l, 16, 4, 16, 28, C_TINTA);
		raya(l, 6, 10, 26, 10, C_TINTA);
		raya(l, 6, 22, 26, 22, C_TINTA);
		break;
	case PI_CODIGO:
		hoja(l);
		raya(l, 13, 14, 9, 18, C_ACENTO);
		raya(l, 9, 18, 13, 22, C_ACENTO);
		raya(l, 19, 14, 23, 18, C_ACENTO);
		raya(l, 23, 18, 19, 22, C_ACENTO);
		raya(l, 17, 13, 15, 23, C_TINTA);
		break;
	case PI_PAPELERA:
		papelera(l, 0);
		break;
	case PI_PAPELERA_LLENA:
		papelera(l, 1);
		break;
	case PI_EQUIPO:
	case PI_PANTALLA:
		monitor(l);
		break;
	case PI_DISCO:
		disco(l, 0);
		break;
	case PI_SISTEMA:
		disco(l, 1);
		break;
	case PI_USB:
		usb(l);
		break;
	case PI_TARJETA:
		tarjeta(l);
		break;
	case PI_EXPULSAR: {
		float p[6] = { 16, 6, 27, 19, 5, 19 };

		figura(l, p, 3, C_TINTA, C_TINTA);
		rect(l, 5, 23, 22, 3.5f, C_TINTA, C_TINTA);
		break;
	}
	case PI_BUSCAR:
		lupa(l);
		break;
	case PI_ATRAS:
		flecha(l, 0);
		break;
	case PI_ADELANTE:
		flecha(l, 1);
		break;
	case PI_SUBIR:
		flecha(l, 2);
		break;
	case PI_REFRESCAR:
		arco(l, 16, 16, 10, -60, 230, C_TINTA);
		raya(l, 21, 7.3f, 26, 4, C_TINTA);
		raya(l, 21, 7.3f, 25, 11.5f, C_TINTA);
		break;
	case PI_VISTA_ICONOS:
		rect(l, 5, 5, 9, 9, C_RELLENO, C_TINTA);
		rect(l, 18, 5, 9, 9, C_RELLENO, C_TINTA);
		rect(l, 5, 18, 9, 9, C_RELLENO, C_TINTA);
		rect(l, 18, 18, 9, 9, C_RELLENO, C_TINTA);
		break;
	case PI_VISTA_LISTA: {
		int k;

		for (k = 0; k < 4; k++) {
			rect(l, 4, 5 + k * 6.5f, 4, 4, C_TINTA, C_TINTA);
			raya(l, 11, 7 + k * 6.5f, 28, 7 + k * 6.5f, C_TINTA);
		}
		break;
	}
	case PI_VISTA_DETALLES: {
		int k;

		rect(l, 4, 5, 24, 4, C_RELLENO, C_TINTA);
		for (k = 0; k < 3; k++)
			raya(l, 4, 15 + k * 6, 28, 15 + k * 6, C_TINTA);
		raya(l, 17, 5, 17, 29, C_TINTA);
		break;
	}
	case PI_MENU: {
		int k;

		for (k = 0; k < 3; k++)
			raya_g(l, 6, 9 + k * 7, 26, 9 + k * 7, grosor() * 3 / 2, C_TINTA);
		break;
	}
	case PI_MAS:
		raya_g(l, 16, 6, 16, 26, grosor() * 3 / 2, C_TINTA);
		raya_g(l, 6, 16, 26, 16, grosor() * 3 / 2, C_TINTA);
		break;
	case PI_CERRAR:
		raya_g(l, 9, 9, 23, 23, grosor() * 3 / 2, C_TINTA);
		raya_g(l, 23, 9, 9, 23, grosor() * 3 / 2, C_TINTA);
		break;
	case PI_ORDEN_ARRIBA: {
		float p[6] = { 16, 9, 25, 22, 7, 22 };

		pol(l, p, 3, C_TINTA);
		break;
	}
	case PI_ORDEN_ABAJO: {
		float p[6] = { 7, 10, 25, 10, 16, 23 };

		pol(l, p, 3, C_TINTA);
		break;
	}
	case PI_RED:
		rect(l, 12, 3, 8, 7, C_ACENTO_CLARO, C_TINTA);
		rect(l, 3, 22, 8, 7, C_ACENTO_CLARO, C_TINTA);
		rect(l, 21, 22, 8, 7, C_ACENTO_CLARO, C_TINTA);
		raya(l, 16, 10, 16, 16, C_TINTA);
		raya(l, 7, 16, 25, 16, C_TINTA);
		raya(l, 7, 16, 7, 22, C_TINTA);
		raya(l, 25, 16, 25, 22, C_TINTA);
		break;
	case PI_WIFI:
		arco(l, 16, 26, 20, 225, 315, C_TINTA);
		arco(l, 16, 26, 13.5f, 225, 315, C_TINTA);
		arco(l, 16, 26, 7, 225, 315, C_TINTA);
		circulo(l, 16, 26, 2.3f, C_ACENTO);
		break;
	case PI_SONIDO: {
		float p[12] = { 4, 12, 10, 12, 17, 5, 17, 27, 10, 20, 4, 20 };

		figura(l, p, 6, C_ACENTO_CLARO, C_TINTA);
		arco(l, 17, 16, 6, -50, 50, C_TINTA);
		arco(l, 17, 16, 11, -50, 50, C_TINTA);
		break;
	}
	case PI_RELOJ:
		circulo(l, 16, 16, 13, C_PAPEL);
		aro(l, 16, 16, 13, C_TINTA);
		raya(l, 16, 16, 16, 8, C_TINTA);
		raya_g(l, 16, 16, 22, 19, grosor() * 3 / 2, C_ACENTO);
		break;
	case PI_TECLADO: {
		int k, f;

		rect(l, 2, 8, 28, 17, C_PAPEL, C_TINTA);
		for (f = 0; f < 2; f++)
			for (k = 0; k < 6; k++)
				rect(l, 4.5f + k * 4, 11 + f * 4.5f, 2.5f, 2.5f, C_TINTA, C_TINTA);
		raya_g(l, 9, 21.5f, 23, 21.5f, grosor() * 2, C_ACENTO);
		break;
	}
	case PI_USUARIOS:
		circulo(l, 16, 10, 6, C_ACENTO_CLARO);
		aro(l, 16, 10, 6, C_TINTA);
		arco(l, 16, 30, 11, 180, 360, C_TINTA);
		raya(l, 5, 30, 27, 30, C_TINTA);
		break;
	case PI_ENERGIA:
		rect(l, 3, 9, 23, 14, C_PAPEL, C_TINTA);
		rect(l, 26, 13, 3, 6, C_TINTA, C_TINTA);
		rect(l, 5.5f, 11.5f, 12, 9, C_ACENTO, C_ACENTO);
		break;
	case PI_ACTUALIZA:
		arco(l, 16, 16, 11, 200, 340, C_TINTA);
		arco(l, 16, 16, 11, 20, 160, C_TINTA);
		raya(l, 26.3f, 12.2f, 27.5f, 6, C_TINTA);
		raya(l, 26.3f, 12.2f, 21, 10, C_TINTA);
		raya(l, 5.7f, 19.8f, 4.5f, 26, C_TINTA);
		raya(l, 5.7f, 19.8f, 11, 22, C_TINTA);
		break;
	case PI_ACERCA:
		circulo(l, 16, 16, 13, C_ACENTO_CLARO);
		aro(l, 16, 16, 13, C_TINTA);
		circulo(l, 16, 9.5f, 1.8f, C_TINTA);
		raya_g(l, 16, 14, 16, 24, grosor() * 2, C_TINTA);
		break;
	case PI_ASPECTO:
		/* medio claro y medio oscuro */
		circulo(l, 16, 16, 12, C_PAPEL);
		{
			int r0 = l->rx0, r1 = l->rx1;

			if (l->rx0 < x + t / 2)
				l->rx0 = x + t / 2;
			if (l->rx0 < l->rx1)
				circulo(l, 16, 16, 12, C_TINTA);
			l->rx0 = r0;
			l->rx1 = r1;
		}
		aro(l, 16, 16, 12, C_TINTA);
		break;
	case PI_RATON:
		rect(l, 9, 4, 14, 24, C_PAPEL, C_TINTA);
		raya(l, 9, 13, 23, 13, C_TINTA);
		raya(l, 16, 4, 16, 13, C_TINTA);
		rect(l, 15, 6, 2, 4, C_ACENTO, C_ACENTO);
		break;
	default:
		hoja(l);
	}
	if (ic >= PI_ARCHIVO && ic <= PI_CODIGO && ic != PI_PROGRAMA && ic != PI_WEB)
		ext_en_hoja(l, x, y, t, ext);
}

/* ---- el recorte, dentro del que ya hubiera ---- */
void pz_recorta_zona(lienzo *l, int x, int y, int an, int al, int *g)
{
	g[0] = l->rx0;
	g[1] = l->ry0;
	g[2] = l->rx1;
	g[3] = l->ry1;
	if (x > l->rx0)
		l->rx0 = x;
	if (y > l->ry0)
		l->ry0 = y;
	if (x + an < l->rx1)
		l->rx1 = x + an;
	if (y + al < l->ry1)
		l->ry1 = y + al;
	if (l->rx1 < l->rx0)
		l->rx1 = l->rx0;
	if (l->ry1 < l->ry0)
		l->ry1 = l->ry0;
}

void pz_recorte_vuelve(lienzo *l, const int *g)
{
	l->rx0 = g[0];
	l->ry0 = g[1];
	l->rx1 = g[2];
	l->ry1 = g[3];
}

/* ---- el campo de una línea ---- */
static int alante_letra_(const char *t, int i);

static int ancho_n(const char *t, int n)
{
	char b[1024];

	if (n <= 0)
		return 0;
	if (n > 1023)
		n = 1023;
	memcpy(b, t, (size_t)n);
	b[n] = 0;
	return lz_ui_ancho(b);
}

void cm_pon(campo *c, const char *t)
{
	copia(c->t, t ? t : "", sizeof c->t);
	c->ancla = 0;
	c->cur = (int)largo(c->t);
	c->desp = 0;
}

/* (un campo secreto se pinta con un punto por letra: un campo de mentira
 * con los puntos, y el cursor en su sitio) */
static void cm_pinta_secreto(lienzo *l, campo *c, int x, int y, int an, int al)
{
	campo d;
	int i = 0, k = 0, cur = 0, anc = 0;

	memset(&d, 0, sizeof d);
	while (c->t[i] && k < (int)sizeof d.t - 4) {
		if (i == c->cur)
			cur = k;
		if (i == c->ancla)
			anc = k;
		i = alante_letra_(c->t, i);
		memcpy(d.t + k, "\xe2\x80\xa2", 3);
		k += 3;
	}
	if (i == c->cur)
		cur = k;
	if (i == c->ancla)
		anc = k;
	d.t[k] = 0;
	d.cur = cur;
	d.ancla = anc;
	d.foco = c->foco;
	d.pista = c->pista;
	cm_pinta(l, &d, x, y, an, al);
	c->x = x;
	c->y = y;
	c->an = an;
	c->al = al;
}

void cm_pinta(lienzo *l, campo *c, int x, int y, int an, int al)
{
	int pad = ui_esc(8), base = y + (al - lz_ui_alto()) / 2 + lz_ui_base(), xc, a, b, guarda[4];

	if (c->secreto) {
		cm_pinta_secreto(l, c, x, y, an, al);
		return;
	}

	c->x = x;
	c->y = y;
	c->an = an;
	c->al = al;
	lz_redondeado(l, x, y, an, al, ui_esc(5), UI_BLANCO);
	if (c->foco) {
		lz_marco_redondeado(l, x, y, an, al, ui_esc(5), UI_ACENTO);
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, ui_esc(5), UI_ACENTO);
	} else
		lz_marco_redondeado(l, x, y, an, al, ui_esc(5), UI_RAYA_FUERTE);
	xc = ancho_n(c->t, c->cur);
	/* que el cursor se vea */
	if (xc - c->desp > an - 2 * pad)
		c->desp = xc - (an - 2 * pad);
	if (xc - c->desp < 0)
		c->desp = xc;
	if (c->desp < 0)
		c->desp = 0;
	pz_recorta_zona(l, x + 2, y + 2, an - 4, al - 4, guarda);
	a = c->ancla < c->cur ? c->ancla : c->cur;
	b = c->ancla < c->cur ? c->cur : c->ancla;
	if (c->foco && a != b)
		lz_rect(l, x + pad - c->desp + ancho_n(c->t, a), y + ui_esc(5), ancho_n(c->t, b) - ancho_n(c->t, a), al - 2 * ui_esc(5), UI_PULSADO);
	if (!c->t[0] && c->pista)
		lz_ui(l, x + pad, base, c->pista, UI_TINTA_GRIS);
	else
		lz_ui(l, x + pad - c->desp, base, c->t, UI_TINTA);
	if (c->foco)
		lz_rect(l, x + pad - c->desp + xc, y + ui_esc(5), 2, al - 2 * ui_esc(5), UI_TINTA);
	pz_recorte_vuelve(l, guarda);
}

static int atras_letra(const char *t, int i)
{
	if (i <= 0)
		return 0;
	i--;
	while (i > 0 && ((u8)t[i] & 0xC0) == 0x80)
		i--;
	return i;
}

static int alante_letra(const char *t, int i);
static int alante_letra_(const char *t, int i)
{
	return alante_letra(t, i);
}

static int alante_letra(const char *t, int i)
{
	int n = (int)largo(t);

	if (i >= n)
		return n;
	i++;
	while (i < n && ((u8)t[i] & 0xC0) == 0x80)
		i++;
	return i;
}

static void borra_eleccion(campo *c)
{
	int a = c->ancla < c->cur ? c->ancla : c->cur, b = c->ancla < c->cur ? c->cur : c->ancla;

	if (a == b)
		return;
	memmove(c->t + a, c->t + b, largo(c->t + b) + 1);
	c->cur = c->ancla = a;
}

static void mete(campo *c, const char *s)
{
	u32 n = largo(s), l;

	borra_eleccion(c);
	l = largo(c->t);
	if (l + n >= sizeof c->t)
		return;
	memmove(c->t + c->cur + n, c->t + c->cur, l - (u32)c->cur + 1);
	memcpy(c->t + c->cur, s, n);
	c->cur += (int)n;
	c->ancla = c->cur;
}

static int es_sep(char ch)
{
	return ch == ' ' || ch == '/' || ch == '.' || ch == '-' || ch == '_' || ch == '\\';
}

int cm_tecla(campo *c, const so_suceso *s)
{
	u32 t = s->tecla;
	int mayus = s->mods & SO_CON_MAYUS, ctrl = (s->mods & SO_CON_CONTROL) || so_control();
	int n = (int)largo(c->t);

	if (t == SO_INTRO || t == SO_ESC || t == SO_TAB || t == SO_T_MAYUS_TAB || t == SO_T_ARRIBA || t == SO_T_ABAJO
	    || t == SO_T_RE_PAG || t == SO_T_AV_PAG || (t >= SO_T_F1 && t <= SO_T_F12))
		return 0;
	if (t == SO_T_IZQUIERDA || t == SO_T_DERECHA || t == SO_T_INICIO || t == SO_T_FIN) {
		int i = c->cur;

		if (t == SO_T_INICIO)
			i = 0;
		else if (t == SO_T_FIN)
			i = n;
		else if (!mayus && c->cur != c->ancla)
			i = (t == SO_T_IZQUIERDA) == (c->cur < c->ancla) ? c->cur : c->ancla;
		else if (t == SO_T_IZQUIERDA) {
			i = atras_letra(c->t, i);
			if (ctrl)
				while (i > 0 && !es_sep(c->t[i - 1]))
					i = atras_letra(c->t, i);
		} else {
			i = alante_letra(c->t, i);
			if (ctrl)
				while (i < n && !es_sep(c->t[i]))
					i = alante_letra(c->t, i);
		}
		c->cur = i;
		if (!mayus)
			c->ancla = i;
		return 2;
	}
	if (t == SO_RETROCESO || t == SO_T_SUPR) {
		if (c->cur == c->ancla) {
			if (t == SO_RETROCESO)
				c->ancla = atras_letra(c->t, c->cur);
			else
				c->ancla = alante_letra(c->t, c->cur);
		}
		borra_eleccion(c);
		return 1;
	}
	if (t == 1) {		/* Ctrl+A */
		c->ancla = 0;
		c->cur = n;
		return 2;
	}
	if ((t == 3 || t == 24) && c->secreto)
		return 0;
	if (t == 3 || t == 24) {	/* Ctrl+C, Ctrl+X */
		int a = c->ancla < c->cur ? c->ancla : c->cur, b = c->ancla < c->cur ? c->cur : c->ancla;

		if (a != b)
			so_al_portapapeles(c->t + a, (u32)(b - a));
		if (t == 24 && a != b) {
			borra_eleccion(c);
			return 1;
		}
		return 2;
	}
	if (t == 22) {		/* Ctrl+V */
		u32 m;
		char *p = so_del_portapapeles(&m);

		if (p) {
			char b[1024];
			u32 i, k = 0;

			for (i = 0; i < m && k < sizeof b - 1; i++)
				if (p[i] != '\n' && p[i] != '\r' && p[i] != '\t')
					b[k++] = p[i];
			b[k] = 0;
			so_suelta(p);
			mete(c, b);
			return 1;
		}
		return 0;
	}
	if (t >= 32 && t < SO_T_BASE && t != 127) {
		char b[8];
		int k = utf8_pon(t, b);

		b[k] = 0;
		mete(c, b);
		return 1;
	}
	return 0;
}

int cm_dentro(const campo *c, int x, int y)
{
	return x >= c->x && x < c->x + c->an && y >= c->y && y < c->y + c->al;
}

void cm_raton(campo *c, int x, int veces, int arrastra)
{
	int pad = ui_esc(8), rx = x - c->x - pad + c->desp, i = 0, n = (int)largo(c->t);

	if (c->secreto) {
		c->cur = c->ancla = n;
		return;
	}

	while (i < n) {
		int j = alante_letra(c->t, i), m = (ancho_n(c->t, i) + ancho_n(c->t, j)) / 2;

		if (rx < m)
			break;
		i = j;
	}
	if (arrastra) {
		c->cur = i;
		return;
	}
	if (veces >= 3) {
		c->ancla = 0;
		c->cur = n;
	} else if (veces == 2) {
		int a = i, b = i;

		while (a > 0 && !es_sep(c->t[a - 1]))
			a = atras_letra(c->t, a);
		while (b < n && !es_sep(c->t[b]))
			b = alante_letra(c->t, b);
		c->ancla = a;
		c->cur = b;
	} else
		c->cur = c->ancla = i;
}

/* ---- los botones ---- */
int pz_boton_ancho(int icono, const char *t, int al)
{
	int pad = ui_esc(12), ic = al - ui_esc(12);

	return pad + (icono >= 0 ? ic + (t && t[0] ? ui_esc(6) : 0) : 0) + (t ? lz_ui_ancho(t) : 0) + pad;
}

int pz_boton(lienzo *l, int x, int y, int al, int icono, const char *t, int principal, int encima, int apagado)
{
	int an = pz_boton_ancho(icono, t, al), r = ui_esc(6), pad = ui_esc(12), ic = al - ui_esc(12), cx = x + pad;
	u32 fondo = principal ? ui_t->principal : ui_t->boton, tinta = principal ? ui_t->sobre_acento : UI_TINTA;

	if (apagado) {
		fondo = UI_FONDO;
		tinta = UI_TINTA_GRIS;
	} else if (encima)
		fondo = principal ? ui_t->principal_pulsado : UI_ENCIMA;
	lz_redondeado(l, x, y, an, al, r, fondo);
	lz_marco_redondeado(l, x, y, an, al, r, principal && !apagado ? ui_t->principal_borde : UI_RAYA_FUERTE);
	if (encima && !apagado)	/* (el ratón encima: también un borde más grueso, la forma) */
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, r, principal ? ui_t->principal_borde : UI_ACENTO);
	if (icono >= 0) {
		pi_icono(l, icono, cx, y + (al - ic) / 2, ic, apagado, NULL);
		cx += ic + ui_esc(6);
	}
	if (t)
		lz_ui(l, cx, y + (al - lz_ui_alto()) / 2 + lz_ui_base(), t, tinta);
	return an;
}

void pz_boton_icono(lienzo *l, int x, int y, int lado, int icono, int encima, int apagado, int activo)
{
	int r = ui_esc(6), ic = lado - ui_esc(14);

	if (ic < lado * 3 / 5)
		ic = lado * 3 / 5;

	if (activo) {
		lz_redondeado(l, x, y, lado, lado, r, UI_PULSADO);
		lz_marco_redondeado(l, x, y, lado, lado, r, UI_ACENTO);
		lz_rect(l, x + ui_esc(8), y + lado - ui_esc(4), lado - 2 * ui_esc(8), ui_esc(3), UI_ACENTO);
	} else if (encima && !apagado)
		lz_redondeado(l, x, y, lado, lado, r, UI_ENCIMA);
	pi_icono(l, icono, x + (lado - ic) / 2, y + (lado - ic) / 2, ic, apagado, NULL);
}

int pz_interruptor_ancho(void)
{
	return ui_esc(44) + ui_esc(8) + lz_ui_ancho_negrita("No");
}

int pz_interruptor(lienzo *l, int x, int y, int on, int foco, int apagado)
{
	int an = ui_esc(44), al = ui_esc(24), r = al / 2, b = al - ui_esc(8);
	u32 fondo = on ? UI_ACENTO : UI_BLANCO, borde = on ? UI_ACENTO : UI_RAYA_FUERTE;

	if (apagado) {
		fondo = UI_FONDO;
		borde = UI_RAYA;
	}
	lz_redondeado(l, x, y, an, al, r, fondo);
	lz_marco_redondeado(l, x, y, an, al, r, borde);
	if (foco)
		lz_marco_redondeado(l, x - 3, y - 3, an + 6, al + 6, r + 3, UI_ACENTO);
	/* la bola: a la derecha y llena (sí), a la izquierda y hueca (no): la forma */
	if (on)
		lz_circulo(l, (x + an - r) * 16, (y + r) * 16, b * 8, ui_t->sobre_acento);
	else {
		lz_circulo(l, (x + r) * 16, (y + r) * 16, b * 8, UI_TINTA_GRIS);
		lz_circulo(l, (x + r) * 16, (y + r) * 16, b * 8 - 40, UI_BLANCO);
	}
	lz_ui_negrita(l, x + an + ui_esc(8), y + (al - lz_ui_alto()) / 2 + lz_ui_base(), on ? "Sí" : "No", apagado ? UI_TINTA_GRIS : UI_TINTA);
	return pz_interruptor_ancho();
}

void pz_deslizador(lienzo *l, int x, int y, int an, int v, int max, const char *unidad, int foco)
{
	char t[32];
	int al = ui_esc(24), carril = ui_esc(6), tn, pos, r = ui_esc(9);

	fmt(t, sizeof t, "%d%s%s", v, unidad && unidad[0] ? " " : "", unidad ? unidad : "");
	tn = lz_ui_ancho("100 %") + ui_esc(10);
	an -= tn;
	if (max <= 0)
		max = 1;
	pos = x + r + (an - 2 * r) * v / max;
	lz_redondeado(l, x + r, y + (al - carril) / 2, an - 2 * r, carril, carril / 2, UI_RAYA);
	lz_redondeado(l, x + r, y + (al - carril) / 2, pos - x - r, carril, carril / 2, UI_ACENTO);
	lz_circulo(l, pos * 16, (y + al / 2) * 16, r * 16, UI_BLANCO);
	lz_circulo(l, pos * 16, (y + al / 2) * 16, r * 16 - 32, UI_ACENTO);
	lz_circulo(l, pos * 16, (y + al / 2) * 16, r * 8, UI_BLANCO);
	if (foco)
		lz_marco_redondeado(l, x - 3, y - 3, an + 6, al + 6, ui_esc(6), UI_ACENTO);
	lz_ui_negrita(l, x + an + ui_esc(10), y + (al - lz_ui_alto()) / 2 + lz_ui_base(), t, UI_TINTA);
}

int pz_deslizador_valor(int x, int an, int xr, int max)
{
	int r = ui_esc(9), tn = lz_ui_ancho("100 %") + ui_esc(10), v;

	an -= tn;
	if (an - 2 * r <= 0)
		return 0;
	v = (xr - x - r) * max / (an - 2 * r);
	if (v < 0)
		v = 0;
	if (v > max)
		v = max;
	return v;
}

void pz_progreso(lienzo *l, int x, int y, int an, int al, int mil)
{
	if (mil < 0)
		mil = 0;
	if (mil > 1000)
		mil = 1000;
	lz_redondeado(l, x, y, an, al, al / 2, UI_BLANCO);
	if (mil > 0)
		lz_redondeado(l, x, y, an * mil / 1000 < al ? al : an * mil / 1000, al, al / 2, UI_ACENTO);
	lz_marco_redondeado(l, x, y, an, al, al / 2, UI_RAYA_FUERTE);
}

int pz_alto_lateral(void)
{
	return lz_ui_alto() + ui_esc(14);
}

int pz_lateral(lienzo *l, int x, int y, int an, int icono, const char *t, int elegida, int encima, int sangria)
{
	int al = pz_alto_lateral(), ic = lz_ui_alto(), cx = x + ui_esc(12) + sangria;
	char b[300];

	if (elegida) {
		lz_redondeado(l, x + ui_esc(4), y + 1, an - ui_esc(8), al - 2, ui_esc(6), UI_PULSADO);
		lz_redondeado(l, x + ui_esc(4), y + ui_esc(5), ui_esc(4), al - 2 * ui_esc(5), 2, UI_ACENTO);
	} else if (encima)
		lz_redondeado(l, x + ui_esc(4), y + 1, an - ui_esc(8), al - 2, ui_esc(6), UI_ENCIMA);
	if (icono >= 0) {
		pi_icono(l, icono, cx, y + (al - ic) / 2, ic, 0, NULL);
		cx += ic + ui_esc(8);
	}
	pz_recorta(t, b, sizeof b, x + an - cx - ui_esc(6), elegida);
	if (elegida)
		lz_ui_negrita(l, cx, y + (al - lz_ui_alto()) / 2 + lz_ui_base(), b, UI_TINTA);
	else
		lz_ui(l, cx, y + (al - lz_ui_alto()) / 2 + lz_ui_base(), b, UI_TINTA);
	return al;
}

void pz_recorta(const char *t, char *d, u32 cabe, int an, int negrita)
{
	copia(d, t, cabe);
	if ((negrita ? lz_ui_ancho_negrita(d) : lz_ui_ancho(d)) <= an)
		return;
	while (d[0]) {
		u32 k = largo(d);

		while (k > 0 && ((u8)d[k - 1] & 0xC0) == 0x80)
			k--;
		if (!k)
			break;
		d[k - 1] = 0;
		{
			char p[600];

			fmt(p, sizeof p, "%s\xe2\x80\xa6", d);
			if ((negrita ? lz_ui_ancho_negrita(p) : lz_ui_ancho(p)) <= an || !d[0])
				break;
		}
	}
	anade(d, "\xe2\x80\xa6", cabe);
}

void pz_tarjeta(lienzo *l, int x, int y, int an, int al, int elegida, int encima)
{
	int r = ui_esc(8);

	lz_redondeado(l, x, y, an, al, r, elegida ? UI_PULSADO : encima ? UI_ENCIMA : UI_FONDO2);
	lz_marco_redondeado(l, x, y, an, al, r, elegida ? UI_ACENTO : UI_RAYA);
	if (elegida)
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, r, UI_ACENTO);
}

/* ---- tamaños y fechas ---- */
void pz_tamano(u64 n, char *d, u32 cabe)
{
	static const char *u[] = { "KB", "MB", "GB", "TB" };
	double v = (double)n;
	int k = -1;

	if (n == 1) {
		copia(d, "1 octeto", cabe);
		return;
	}
	if (n < 1024) {
		fmt(d, cabe, "%u octetos", (u32)n);
		return;
	}
	while (v >= 1024 && k < 3) {
		v /= 1024;
		k++;
	}
	if (v < 10)
		fmt(d, cabe, "%u,%u %s", (u32)v, (u32)(v * 10) % 10, u[k]);
	else
		fmt(d, cabe, "%u %s", (u32)(v + 0.5), u[k]);
}

void pz_fecha(i64 t, char *d, u32 cabe)
{
	time_t tt = (time_t)t, ahora = time(NULL);
	struct tm a, h;

	if (t <= 0) {
		copia(d, "\xe2\x80\x94", cabe);
		return;
	}
	localtime_r(&tt, &a);
	localtime_r(&ahora, &h);
	if (a.tm_year == h.tm_year && a.tm_yday == h.tm_yday)
		fmt(d, cabe, "hoy, %d:%02d", a.tm_hour, a.tm_min);
	else if ((a.tm_year == h.tm_year && a.tm_yday == h.tm_yday - 1)
		 || (h.tm_yday == 0 && a.tm_year == h.tm_year - 1 && a.tm_mon == 11 && a.tm_mday == 31))
		fmt(d, cabe, "ayer, %d:%02d", a.tm_hour, a.tm_min);
	else
		fmt(d, cabe, "%02d/%02d/%d %d:%02d", a.tm_mday, a.tm_mon + 1, a.tm_year + 1900, a.tm_hour, a.tm_min);
}
