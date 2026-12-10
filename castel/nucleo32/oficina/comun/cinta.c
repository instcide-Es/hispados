/* cinta.c - la Oficina 64: la cinta y los botones del estilo de hoy
 * (oficina/comun/cinta.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "cinta.h"
#include "texto.h"

/* el ▾ de las listas y los menús: dos rayas (una forma, no un color) */
static void chevron(lienzo *l, int cx, int cy, u32 c)
{
	int d = ui_esc(4);

	if (d < 3)
		d = 3;
	lz_linea(l, (cx - d) * 16, (cy - d / 2) * 16, cx * 16, (cy + d / 2 + 1) * 16, 26, c);
	lz_linea(l, cx * 16, (cy + d / 2 + 1) * 16, (cx + d) * 16, (cy - d / 2) * 16, 26, c);
}

static int icono_lado(void)
{
	return lz_ui_alto() - 4;
}

int ui_alto_barra_hoy(void)
{
	return lz_ui_alto() + ui_esc(18);
}

/* el texto de una lista, recortado a lo que cabe (con «…») */
static void recorta(char *t, int an)
{
	if (lz_ui_ancho(t) <= an)
		return;
	while (t[0] && lz_ui_ancho(t) + lz_ui_ancho("\xe2\x80\xa6") > an) {
		u32 k = largo(t);

		while (k > 0 && ((u8)t[k - 1] & 0xC0) == 0x80)
			k--;
		if (!k)
			break;
		t[k - 1] = 0;
	}
	anade(t, "\xe2\x80\xa6", 64);
}

int ui_boton_hoy(lienzo *l, ui_boton *p, int x, int y, int lado, int encima, int pulsado)
{
	int ic = icono_lado(), pad = ui_esc(7), w, base = y + (lado - lz_ui_alto()) / 2 + lz_ui_base();
	int r = ui_esc(6);
	u32 tinta = p->apagado ? UI_TINTA_GRIS : UI_TINTA;

	switch (p->tipo) {
	case UB_SEPARA:
		w = ui_esc(13);
		if (l)
			lz_raya_v(l, x + w / 2, y + ui_esc(6), lado - 2 * ui_esc(6), UI_RAYA);
		break;
	case UB_LISTA: {
		char t[64];
		int fl = ui_esc(20);

		w = ui_esc(p->ancho);
		if (!l)
			break;
		lz_redondeado(l, x, y + ui_esc(3), w, lado - 2 * ui_esc(3), ui_esc(4), p->apagado ? UI_FONDO : UI_BLANCO);
		lz_marco_redondeado(l, x, y + ui_esc(3), w, lado - 2 * ui_esc(3), ui_esc(4), encima ? UI_ACENTO : UI_RAYA_FUERTE);
		if (encima)	/* (el ratón encima: también más grueso) */
			lz_marco_redondeado(l, x + 1, y + ui_esc(3) + 1, w - 2, lado - 2 * ui_esc(3) - 2, ui_esc(4), UI_ACENTO);
		copia(t, p->texto, sizeof t);
		recorta(t, w - fl - pad - 2);
		lz_recorte(l, x + 2, y, w - fl, lado);
		lz_ui(l, x + pad, base, t, tinta);
		lz_sin_recorte(l);
		chevron(l, x + w - fl / 2 - 2, y + lado / 2, tinta);
		break;
	}
	default: {
		int tw = p->rotulo ? lz_ui_ancho(p->rotulo) : 0, hay_ic = p->icono != IC_NADA;
		int extra = (p->tipo == UB_COLOR || p->tipo == UB_MENU) ? ui_esc(16) : 0;

		w = pad + (hay_ic ? ic : 0) + (hay_ic && tw ? ui_esc(6) : 0) + tw + pad + extra;
		if (!hay_ic && !tw)
			w = lado;
		if (!l)
			break;
		if (p->activo || pulsado)
			lz_redondeado(l, x, y + 2, w, lado - 4, r, UI_PULSADO);
		else if (encima && !p->apagado)
			lz_redondeado(l, x, y + 2, w, lado - 4, r, UI_ENCIMA);
		if (p->activo) {
			/* lo encendido: además del fondo, un borde y una raya gruesa abajo (la forma) */
			lz_marco_redondeado(l, x, y + 2, w, lado - 4, r, UI_ACENTO);
			lz_redondeado(l, x + ui_esc(7), y + lado - 2 - ui_esc(5), w - 2 * ui_esc(7) - extra, ui_esc(3), 1, UI_ACENTO);
		}
		{
			int cx = x + pad;

			if (hay_ic) {
				int iy = y + (lado - ic) / 2 - (p->tipo == UB_COLOR ? ui_esc(2) : 0);

				ui_icono(l, p->icono, cx, iy, ic, p->apagado);
				if (p->tipo == UB_COLOR) {
					int ay = iy + ic - 1;

					lz_rect(l, cx + 1, ay, ic - 2, ui_esc(4), p->color == 0xFF000000u ? UI_BLANCO : p->color);
					lz_marco(l, cx + 1, ay, ic - 2, ui_esc(4), UI_RAYA_FUERTE);
				}
				cx += ic + (tw ? ui_esc(6) : 0);
			}
			if (tw)
				lz_ui(l, cx, base, p->rotulo, tinta);
			if (!hay_ic && !tw)
				lz_ui(l, x + (w - lz_ui_ancho("?")) / 2, base, "?", tinta);
			if (extra) {
				if (p->tipo == UB_COLOR)
					lz_raya_v(l, x + w - extra, y + ui_esc(8), lado - 2 * ui_esc(8), UI_RAYA);
				chevron(l, x + w - extra / 2 - 1, y + lado / 2, tinta);
			}
		}
	}
	}
	if (l) {
		p->x = x;
		p->y = y;
		p->an = w;
		p->al = lado;
	}
	return w;
}

int ui_barra_hoy(lienzo *l, int x, int y, int an, ui_boton *b, int n, int encima, int pulsado)
{
	int h = ui_alto_barra_hoy(), i, cx = x + ui_esc(6), lado = h - ui_esc(8);

	lz_rect(l, x, y, an, h, UI_FONDO);
	lz_raya_h(l, x, y + h - 1, an, UI_RAYA);
	for (i = 0; i < n; i++)
		cx += ui_boton_hoy(l, &b[i], cx, y + ui_esc(4), lado, i == encima, i == pulsado) + ui_esc(2);
	return h;
}

/* ---- la cinta ---- */
static int alto_pestanas(void)
{
	return lz_ui_alto() + ui_esc(14);
}

int ui_cinta_alto(const ui_cinta *c)
{
	return alto_pestanas() + (c && c->plegada ? 0 : ui_alto_barra_hoy());
}

int ui_cinta_pinta(lienzo *l, int x, int y, int an, ui_cinta *c, int encima, int pulsado, int encima_p, int encima_r, int pulsado_r)
{
	int hp = alto_pestanas(), hb = c->plegada ? 0 : ui_alto_barra_hoy(), i, cx = x + ui_esc(10);
	int xr = x + an - ui_esc(6), lado_r = hp - ui_esc(8);
	int pad = ui_esc(14), primer_r = 0;

	c->y = y;
	c->al_pestanas = hp;
	c->al_botones = hb;
	/* la fila de las pestañas */
	lz_rect(l, x, y, an, hp, ui_t->cinta);
	/* (la oficina 2) en una ventana estrecha (800 x 600): las pestañas más
	 * juntas; y si aun así no caben con los rápidos, los rápidos de la
	 * izquierda no salen (lo suyo sigue en su pestaña y en el teclado) */
	{
		int ancho_r = 0, ancho_p, k;

		for (i = 0; i < c->n_rapidos; i++)
			ancho_r += ui_boton_hoy(NULL, &c->rapidos[i], 0, 0, lado_r, 0, 0) + ui_esc(2);
		for (;;) {
			ancho_p = ui_esc(10);
			for (i = 0; i < c->n && i < CINTA_PESTANAS; i++)
				ancho_p += (i == c->activa ? lz_ui_ancho_negrita(c->p[i].nombre) + ui_esc(2) : ui_ancho_amp(c->p[i].nombre)) + 2 * pad + ui_esc(2);
			if (ancho_p + ancho_r + ui_esc(12) <= an || pad <= ui_esc(7))
				break;
			pad--;
		}
		for (k = 0; k < c->n_rapidos && ancho_p + ancho_r + ui_esc(12) > an; k++) {
			ancho_r -= ui_boton_hoy(NULL, &c->rapidos[k], 0, 0, lado_r, 0, 0) + ui_esc(2);
			c->rapidos[k].x = -10000;
			c->rapidos[k].an = 0;
		}
		primer_r = k;
	}
	/* los rápidos, de la derecha a la izquierda */
	for (i = c->n_rapidos - 1; i >= primer_r; i--) {
		int w = ui_boton_hoy(NULL, &c->rapidos[i], 0, 0, lado_r, 0, 0);

		xr -= w;
		ui_boton_hoy(l, &c->rapidos[i], xr, y + ui_esc(4), lado_r, i == encima_r, i == pulsado_r);
		xr -= ui_esc(2);
	}
	for (i = 0; i < c->n && i < CINTA_PESTANAS; i++) {
		int w = ui_ancho_amp(c->p[i].nombre) + 2 * pad, act = i == c->activa;
		int base = y + (hp - lz_ui_alto()) / 2 + lz_ui_base() + ui_esc(1);

		if (act)
			w = lz_ui_ancho_negrita(c->p[i].nombre) + 2 * pad + ui_esc(2);
		c->px[i] = cx;
		c->pan[i] = w;
		if (act) {
			/* la elegida: del color de la fila de los botones (una pestaña de verdad), en negrita y con su raya */
			lz_redondeado(l, cx, y + ui_esc(5), w, hp - ui_esc(5) + ui_esc(6), ui_esc(6), c->plegada ? UI_ENCIMA : UI_FONDO);
			lz_rect(l, cx + pad - ui_esc(2), y + hp - ui_esc(4), w - 2 * (pad - ui_esc(2)), ui_esc(3), UI_ACENTO);
		} else if (i == encima_p)
			lz_redondeado(l, cx, y + ui_esc(5), w, hp - ui_esc(9), ui_esc(6), UI_ENCIMA);
		ui_texto_amp(l, cx + pad, base, c->p[i].nombre, UI_TINTA, act);
		cx += w + ui_esc(2);
	}
	if (hb) {
		/* los botones de la pestaña elegida */
		ui_pestana *p = &c->p[c->activa];
		int by = y + hp, lado = hb - ui_esc(8), fuera_w = ui_esc(36), lim = x + an - ui_esc(6);

		lz_rect(l, x, by, an, hb, UI_FONDO);
		lz_raya_h(l, x, by + hb - 1, an, UI_RAYA);
		cx = x + ui_esc(8);
		c->primero_fuera = -1;
		for (i = 0; i < p->n; i++) {
			int w = ui_boton_hoy(NULL, &p->b[i], 0, 0, lado, 0, 0);
			/* (el último cabe sin el «»») */
			int tope = i == p->n - 1 ? lim : lim - fuera_w;

			if (c->primero_fuera < 0 && cx + w > tope) {
				/* (un separador no va el primero de los de fuera) */
				c->primero_fuera = i;
			}
			if (c->primero_fuera >= 0) {
				p->b[i].x = -10000;
				p->b[i].an = 0;
				continue;
			}
			ui_boton_hoy(l, &p->b[i], cx, by + ui_esc(4), lado, i == encima, i == pulsado);
			cx += w + ui_esc(2);
		}
		if (c->primero_fuera >= 0) {
			ui_boton b;

			memset(&b, 0, sizeof b);
			b.tipo = UB_BOTON;
			b.rotulo = "\xc2\xbb";	/* » */
			c->x_fuera = lim - fuera_w;
			c->y_fuera = by + ui_esc(4);
			c->an_fuera = fuera_w;
			b.x = c->x_fuera;
			{
				int base = by + ui_esc(4) + (lado - lz_ui_alto()) / 2 + lz_ui_base();

				if (encima == -2)
					lz_redondeado(l, c->x_fuera, by + ui_esc(4) + 2, fuera_w, lado - 4, ui_esc(6), UI_ENCIMA);
				lz_ui_negrita(l, c->x_fuera + (fuera_w - lz_ui_ancho_negrita("\xc2\xbb")) / 2, base, "\xc2\xbb", UI_TINTA);
			}
		}
	} else
		lz_raya_h(l, x, y + hp - 1, an, UI_RAYA);
	return hp + hb;
}

static int dentro(const ui_boton *b, int x, int y)
{
	return b->tipo != UB_SEPARA && b->an > 0 && x >= b->x && x < b->x + b->an && y >= b->y && y < b->y + b->al;
}

int ui_cinta_en(const ui_cinta *c, int x, int y, int *cual, int *flecha)
{
	int i;

	*cual = -1;
	if (flecha)
		*flecha = 0;
	if (y < c->y || y >= c->y + c->al_pestanas + c->al_botones)
		return CINTA_NADA;
	if (y < c->y + c->al_pestanas) {
		for (i = 0; i < c->n_rapidos; i++)
			if (dentro(&c->rapidos[i], x, y)) {
				*cual = i;
				return CINTA_RAPIDO;
			}
		for (i = 0; i < c->n && i < CINTA_PESTANAS; i++)
			if (x >= c->px[i] && x < c->px[i] + c->pan[i]) {
				*cual = i;
				return CINTA_PESTANA;
			}
		return CINTA_NADA;
	}
	if (c->primero_fuera >= 0 && x >= c->x_fuera && x < c->x_fuera + c->an_fuera)
		return CINTA_FUERA;
	{
		const ui_pestana *p = &c->p[c->activa];

		for (i = 0; i < p->n; i++)
			if (dentro(&p->b[i], x, y)) {
				*cual = i;
				if (flecha) {
					if (p->b[i].tipo == UB_LISTA)
						*flecha = 1;
					else if (p->b[i].tipo == UB_COLOR)
						*flecha = x >= p->b[i].x + p->b[i].an - ui_esc(16);
				}
				return CINTA_BOTON;
			}
	}
	return CINTA_NADA;
}

int ui_cinta_letra(const ui_cinta *c, u32 letra)
{
	int i;

	letra = minuscula(sin_tilde(letra));
	for (i = 0; i < c->n; i++) {
		const char *a = strchr(c->p[i].nombre, '&');
		u32 k;

		if (!a)
			continue;
		utf8_lee((const u8 *)a + 1, largo(a + 1), &k);
		if (minuscula(sin_tilde(k)) == letra)
			return i;
	}
	return -1;
}

int ui_cinta_menu_fuera(const ui_cinta *c, char *t, u32 cabe, int *orden, int max)
{
	const ui_pestana *p = &c->p[c->activa];
	int i, n = 0;

	t[0] = 0;
	if (c->primero_fuera < 0)
		return 0;
	for (i = c->primero_fuera; i < p->n && n < max; i++) {
		const ui_boton *b = &p->b[i];
		char x[120];

		if (b->tipo == UB_SEPARA)
			continue;
		if (b->rotulo)
			copia(x, b->rotulo, sizeof x);
		else {
			/* (sin rótulo: la ayuda, hasta el paréntesis) */
			u32 k;

			copia(x, b->ayuda ? b->ayuda : "?", sizeof x);
			for (k = 0; x[k]; k++)
				if (x[k] == '(' || x[k] == ':') {
					while (k > 0 && x[k - 1] == ' ')
						k--;
					x[k] = 0;
					break;
				}
		}
		if (b->tipo == UB_LISTA && b->texto[0]) {
			anade(x, ": ", sizeof x);
			anade(x, b->texto, sizeof x);
		}
		if (b->tipo == UB_CONMUTA && b->activo) {
			char y[124];

			fmt(y, sizeof y, "\xc2\xbb %s", x);
			copia(x, y, sizeof x);
		}
		if (n)
			anade(t, "|", cabe);
		anade(t, x, cabe);
		orden[n++] = i;
	}
	return n;
}

void ui_cinta_copia_estado(ui_cinta *c, const ui_boton *b, int n)
{
	int i, j, k;

	for (k = -1; k < c->n; k++) {
		ui_boton *d = k < 0 ? c->rapidos : c->p[k].b;
		int nd = k < 0 ? c->n_rapidos : c->p[k].n;

		for (i = 0; i < nd; i++)
			for (j = 0; j < n; j++)
				if (d[i].id && d[i].id == b[j].id && d[i].tipo != UB_SEPARA) {
					d[i].activo = b[j].activo;
					d[i].apagado = b[j].apagado;
					d[i].color = b[j].color;
					copia(d[i].texto, b[j].texto, sizeof d[i].texto);
					break;
				}
	}
}

ui_boton *ui_cinta_boton(ui_cinta *c, int id)
{
	int i, k;

	for (k = -1; k < c->n; k++) {
		ui_boton *d = k < 0 ? c->rapidos : c->p[k].b;
		int nd = k < 0 ? c->n_rapidos : c->p[k].n;

		for (i = 0; i < nd; i++)
			if (d[i].id == id && d[i].tipo != UB_SEPARA)
				return &d[i];
	}
	return NULL;
}

void ui_cinta_dice(const ui_cinta *c, const char *prog)
{
	static u32 antes;
	char t[900], x[80];
	u32 h = 2166136261u;
	int i;

	for (i = 0; i < c->n && i < CINTA_PESTANAS; i++)
		h = (h ^ (u32)(c->px[i] * 7 + c->pan[i])) * 16777619u;
	for (i = 0; i < c->n_rapidos; i++)
		h = (h ^ (u32)c->rapidos[i].x) * 16777619u;
	h ^= (u32)c->al_pestanas << 20 ^ (u32)c->primero_fuera << 8 ^ (u32)c->activa << 4;
	if (h == antes)
		return;
	antes = h;
	fmt(t, sizeof t, "%s: cinta: y=%d;", prog, c->y + c->al_pestanas / 2);
	for (i = 0; i < c->n && i < CINTA_PESTANAS; i++) {
		fmt(x, sizeof x, " %s=%d", c->p[i].nombre, c->px[i] + c->pan[i] / 2);
		anade(t, x, sizeof t);
	}
	if (c->primero_fuera >= 0 && !c->plegada) {
		fmt(x, sizeof x, "; fuera=%d,%d", c->x_fuera + c->an_fuera / 2, c->y + c->al_pestanas + c->al_botones / 2);
		anade(t, x, sizeof t);
	}
	anade(t, "; rápidos:", sizeof t);
	for (i = 0; i < c->n_rapidos; i++) {
		fmt(x, sizeof x, " %d", c->rapidos[i].x + c->rapidos[i].an / 2);
		anade(t, x, sizeof t);
	}
	dice("%s", t);
}
