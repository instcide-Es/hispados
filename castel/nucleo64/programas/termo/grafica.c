/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/grafica.c - el Termómetro 64: las gráficas
 * (grafica.h). Sin parpadeos: se pintan enteras en el lienzo de la ventana. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "grafica.h"
#include "ui.h"

void gr_empieza(grafica *g, const char *titulo, int segundos)
{
	memset(g, 0, sizeof *g);
	g->titulo = titulo;
	g->segundos = segundos;
	g->limite = GR_NO;
	g->ventana = GR_MAX;
}

int gr_serie_nueva(grafica *g, const char *nombre, const char *unidad, int trazo, int marca, u32 color)
{
	gr_serie *s;

	if (g->ns >= GR_SERIES)
		return -1;
	s = &g->s[g->ns];
	memset(s, 0, sizeof *s);
	snprintf(s->nombre, sizeof s->nombre, "%s", nombre);
	s->unidad = unidad;
	s->trazo = trazo;
	s->marca = marca;
	s->color = color;
	return g->ns++;
}

void gr_pon(grafica *g, int k, float v)
{
	gr_serie *s;

	if (k < 0 || k >= g->ns)
		return;
	s = &g->s[k];
	if (s->n < GR_MAX)
		s->v[s->n++] = v;
	else {
		memmove(s->v, s->v + 1, (GR_MAX - 1) * sizeof s->v[0]);
		s->v[GR_MAX - 1] = v;
	}
}

void gr_vacia(grafica *g)
{
	int i;

	for (i = 0; i < g->ns; i++)
		g->s[i].n = 0;
	g->nf = 0;
}

/* ---- el trazo: una línea con su dibujo (la cuenta sigue de un trozo al siguiente) ---- */
typedef struct {
	int trazo;
	float paso;		/* lo andado (puntos) */
} pincel;

static int pinta_aqui(pincel *p, float d)
{
	float x = fmodf(p->paso + d, 1000000.0f);

	switch (p->trazo) {
	case GR_RAYAS: return fmodf(x, 14.0f) < 9.0f;
	case GR_PUNTOS: return fmodf(x, 6.0f) < 2.5f;
	case GR_RAYA_PUNTO: {
		float m = fmodf(x, 20.0f);

		return m < 10.0f || (m >= 13.0f && m < 16.0f);
	}
	}
	return 1;
}

static void trozo(lienzo *l, pincel *p, float x0, float y0, float x1, float y1, int grueso, u32 c)
{
	float dx = x1 - x0, dy = y1 - y0, largo = sqrtf(dx * dx + dy * dy), t;
	int pasos, i;

	if (largo < 0.01f)
		return;
	if (p->trazo == GR_CONTINUO) {
		lz_linea(l, (int)(x0 * 16), (int)(y0 * 16), (int)(x1 * 16), (int)(y1 * 16), grueso * 16, c);
		p->paso += largo;
		return;
	}
	pasos = (int)largo + 1;
	for (i = 0; i < pasos; i++) {
		float a = (float)i / (float)pasos, b = (float)(i + 1) / (float)pasos;

		t = a * largo;
		if (pinta_aqui(p, t))
			lz_linea(l, (int)((x0 + dx * a) * 16), (int)((y0 + dy * a) * 16), (int)((x0 + dx * b) * 16), (int)((y0 + dy * b) * 16), grueso * 16, c);
	}
	p->paso += largo;
}

static void marca(lienzo *l, int forma, int x, int y, int r, u32 c, u32 fondo)
{
	int xy[8], i;

	switch (forma) {
	case GR_CIRCULO:
		lz_circulo(l, x * 16 + 8, y * 16 + 8, (r + 1) * 16, c);
		lz_circulo(l, x * 16 + 8, y * 16 + 8, (r - 1) * 16, fondo);
		break;
	case GR_CUADRADO:
		lz_rect(l, x - r, y - r, 2 * r + 1, 2 * r + 1, c);
		break;
	case GR_TRIANGULO:
		xy[0] = x; xy[1] = y - r - 1;
		xy[2] = x + r + 1; xy[3] = y + r;
		xy[4] = x - r - 1; xy[5] = y + r;
		for (i = 0; i < 6; i++)
			xy[i] = xy[i] * 16 + 8;
		lz_poligono(l, xy, 3, c);
		break;
	default:
		xy[0] = x; xy[1] = y - r - 1;
		xy[2] = x + r + 1; xy[3] = y;
		xy[4] = x; xy[5] = y + r + 1;
		xy[6] = x - r - 1; xy[7] = y;
		for (i = 0; i < 8; i++)
			xy[i] = xy[i] * 16 + 8;
		lz_poligono(l, xy, 4, c);
		break;
	}
}

static void numero(char *d, size_t cabe, float v)
{
	if (fabsf(v - roundf(v)) < 0.05f)
		snprintf(d, cabe, "%d", (int)roundf(v));
	else
		snprintf(d, cabe, "%.1f", (double)v);
	for (; *d; d++)
		if (*d == '.')
			*d = ',';
}

static void tiempo(char *d, size_t cabe, int s)
{
	if (s < 60)
		snprintf(d, cabe, "−%d s", s);
	else if (s < 3600)
		snprintf(d, cabe, "−%d min", s / 60);
	else
		snprintf(d, cabe, "−%d h", s / 3600);
}

void gr_pinta(lienzo *l, const grafica *g, int x, int y, int an, int al)
{
	float mn = g->min, mx = g->max;
	int i, k, n_max = 0, alto = lz_ui_alto(), base = lz_ui_base(), rot[GR_SERIES], n_rot = 0, desp;
	int gx, gy, gan, gal, lx, ancho_eje;
	char t[64];
	u32 fondo = UI_BLANCO, rej = ui_mezcla(UI_RAYA, UI_BLANCO, 128);
	int V = g->ventana > 1 && g->ventana <= GR_MAX ? g->ventana : GR_MAX;

	lz_redondeado(l, x, y, an, al, 6, fondo);
	lz_marco_redondeado(l, x, y, an, al, 6, UI_RAYA);
	/* el título y la leyenda (cada serie: su trazo, su marca, su nombre y su valor) */
	lx = x + 12;
	if (g->titulo) {
		lz_ui_negrita(l, lx, y + 8 + base, g->titulo, UI_TINTA);
		lx += lz_ui_ancho_negrita(g->titulo) + 18;
	}
	for (k = 0; k < g->ns; k++) {
		const gr_serie *s = &g->s[k];
		pincel p = { s->trazo, 0 };
		float ult = GR_NO;
		int cy = y + 8 + base - alto / 3;

		for (i = s->n - 1; i >= 0; i--)
			if (s->v[i] > GR_NO / 2) {
				ult = s->v[i];
				break;
			}
		if (ult > GR_NO / 2) {
			char v[24];

			numero(v, sizeof v, ult);
			snprintf(t, sizeof t, "%s: %s %s", s->nombre, v, s->unidad ? s->unidad : "");
		} else
			snprintf(t, sizeof t, "%s: no se sabe", s->nombre);
		if (lx + 32 + lz_ui_ancho(t) > x + an - 8)
			break;
		trozo(l, &p, (float)lx, (float)cy, (float)lx + 26, (float)cy, s->trazo == GR_CONTINUO ? 3 : 2, s->color);
		marca(l, s->marca, lx + 13, cy, 3, s->color, fondo);
		lx += 32;
		lz_ui(l, lx, y + 8 + base, t, UI_TINTA);
		lx += lz_ui_ancho(t) + 20;
	}
	/* el eje */
	for (k = 0; k < g->ns; k++) {
		const gr_serie *s = &g->s[k];

		if (s->n > n_max)
			n_max = s->n > V ? V : s->n;
		if (g->max <= g->min)
			for (i = 0; i < s->n; i++)
				if (s->v[i] > GR_NO / 2) {
					if (mx <= mn) {
						mn = s->v[i] - 1;
						mx = s->v[i] + 1;
					}
					if (s->v[i] < mn)
						mn = s->v[i];
					if (s->v[i] > mx)
						mx = s->v[i];
				}
	}
	if (g->max <= g->min) {
		if (mx <= mn) {
			mn = 20;
			mx = 100;
		}
		if (g->limite > GR_NO / 2 && g->limite > mx)
			mx = g->limite;
		/* (las temperaturas: 20 grados por lo menos, que un grado no parezca un salto) */
		if (g->ns && g->s[0].unidad && !strcmp(g->s[0].unidad, "°C") && mx - mn < 20) {
			float c = (mx + mn) / 2;

			mn = c - 10;
			mx = c + 10;
		}
		{
			/* de 4 tramos redondos (5, 10, 20, 25, 50... por tramo) */
			static const float pasos[] = { 1, 2, 2.5f, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 2500, 5000 };
			float p = 5;
			int j;

			for (j = 0; j < (int)(sizeof pasos / sizeof pasos[0]); j++) {
				p = pasos[j];
				if (floorf(mn / p) * p + 4 * p >= mx && (g->limite < GR_NO / 2 || floorf(mn / p) * p + 4 * p > g->limite + p / 4))
					break;
			}
			mn = floorf(mn / p) * p;
			mx = mn + 4 * p;
		}
	}
	desp = g->izquierda ? 0 : V - n_max;
	ancho_eje = lz_ui_ancho("100000") + 10;
	gx = x + ancho_eje;
	gy = y + 16 + alto;
	gan = an - ancho_eje - 56;
	gal = al - (gy - y) - alto - 14;
	if (gan < 40 || gal < 30)
		return;
	/* las franjas (con su nombre arriba y una raya: no solo un fondo) */
	for (k = 0; k < g->nf; k++) {
		int a = g->f_ini[k], b = k + 1 < g->nf ? g->f_ini[k + 1] : n_max;
		int xa, xb;

		if (n_max < 2)
			break;
		xa = gx + (int)((long)gan * (desp + a) / (V - 1));
		xb = gx + (int)((long)gan * (desp + b) / (V - 1));
		if (xb > gx + gan)
			xb = gx + gan;
		if (k % 2)
			lz_rect_a(l, xa, gy, xb - xa, gal, UI_TINTA, 14);
		lz_punteada_v(l, xa, gy, gal, UI_TINTA_GRIS);
		if (g->f_nombre[k])
			lz_ui(l, xa + 4, gy + base + 2, g->f_nombre[k], UI_TINTA_GRIS);
	}
	/* la rejilla y los números del eje */
	for (i = 0; i <= 4; i++) {
		float v = mn + (mx - mn) * (float)i / 4.0f;
		int yy = gy + gal - (int)((float)gal * (float)i / 4.0f);

		lz_raya_h(l, gx, yy, gan, rej);
		numero(t, sizeof t, v);
		lz_ui(l, gx - 6 - lz_ui_ancho(t), yy + base / 2 - 1, t, UI_TINTA_GRIS);
	}
	lz_raya_v(l, gx, gy, gal, UI_RAYA);
	lz_raya_h(l, gx, gy + gal, gan, UI_RAYA);
	/* el tiempo, abajo (lo de la derecha es ahora) */
	if (g->segundos > 0) {
		int muestras = V < n_max ? V : n_max;

		(void)muestras;
		if (g->izquierda) {
			snprintf(t, sizeof t, "%d min", g->segundos * (V - 1) / 60);
			lz_ui(l, gx, gy + gal + base + 4, "0", UI_TINTA_GRIS);
			lz_ui(l, gx + gan - lz_ui_ancho(t), gy + gal + base + 4, t, UI_TINTA_GRIS);
		} else
			lz_ui(l, gx + gan - lz_ui_ancho("ahora"), gy + gal + base + 4, "ahora", UI_TINTA_GRIS);
		tiempo(t, sizeof t, g->segundos * (V - 1));
		if (n_max > V / 5 && !g->izquierda) {
			tiempo(t, sizeof t, g->segundos * (n_max - 1));
			lz_ui(l, gx + gan - (int)((long)gan * (n_max - 1) / (V - 1)), gy + gal + base + 4, t, UI_TINTA_GRIS);
		}
	}
	/* el límite (rayas y puntos, con su nombre: no se distingue por el color) */
	if (g->limite > GR_NO / 2 && g->limite >= mn && g->limite <= mx) {
		pincel p = { GR_RAYA_PUNTO, 0 };
		int yy = gy + gal - (int)((g->limite - mn) / (mx - mn) * (float)gal);

		trozo(l, &p, (float)gx, (float)yy, (float)(gx + gan), (float)yy, 2, UI_TINTA);
		snprintf(t, sizeof t, "%s (%d)", g->limite_nombre, (int)g->limite);
		lz_ui_negrita(l, gx + gan - lz_ui_ancho_negrita(t) - 6, yy + base + 4, t, UI_TINTA);
	}
	/* las series: de derecha (ahora) a izquierda; V muestras en el ancho */
	lz_recorte(l, gx, gy - 6, gan + 56, gal + 12);
	n_rot = 0;
	for (k = 0; k < g->ns; k++) {
		const gr_serie *s = &g->s[k];
		pincel p = { s->trazo, 0 };
		float px = 0, py = 0;
		int hay = 0, cada = V / 12 > 0 ? V / 12 : 1, ult_i = -1, ds = g->izquierda ? 0 : V - (s->n > V ? V : s->n), i0 = s->n > V ? s->n - V : 0;

		for (i = s->n > V ? s->n - V : 0; i < s->n; i++) {
			float v = s->v[i], xx, yy;

			if (v < GR_NO / 2) {
				hay = 0;
				continue;
			}
			xx = (float)gx + (float)gan * (float)(ds + i - i0) / (float)(V - 1);
			yy = (float)(gy + gal) - (v - mn) / (mx - mn) * (float)gal;
			if (yy < gy)
				yy = (float)gy;
			if (yy > gy + gal)
				yy = (float)(gy + gal);
			if (hay)
				trozo(l, &p, px, py, xx, yy, s->trazo == GR_CONTINUO ? 3 : 2, s->color);
			if ((s->n - 1 - i) % cada == 0)
				marca(l, s->marca, (int)xx, (int)yy, 3, s->color, fondo);
			px = xx;
			py = yy;
			hay = 1;
			ult_i = i;
		}
		/* el valor al final de la línea, con la marca de la serie */
		if (ult_i >= 0) {
			char v[24];

			int ry = (int)py, j, otra = 1;

			/* (que no se pisen los de dos series) */
			while (otra) {
				otra = 0;
				for (j = 0; j < n_rot; j++)
					if (ry > rot[j] - alto && ry < rot[j] + alto) {
						ry = rot[j] + alto;
						otra = 1;
					}
			}
			if (n_rot < GR_SERIES)
				rot[n_rot++] = ry;
			numero(v, sizeof v, s->v[ult_i]);
			marca(l, s->marca, (int)px + 8, ry, 3, s->color, fondo);
			lz_ui_negrita(l, (int)px + 14, ry + base / 2 - 1, v, UI_TINTA);
		}
	}
	lz_sin_recorte(l);
}
