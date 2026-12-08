/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina_ed.c - el editor de las láminas
 * (lamina_ed.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lamina_ed.h"
#include "letras.h"

#define TIRADOR (ui_esc(9) | 1)

void led_foto(lam_ed *e)
{
	bufer b = { 0 };

	e->foto_pendiente = 0;
	if (lam_escribe(e->d, &b, 1) == 0 && !b.mal)
		o64_pila_pon(&e->pila, b.d, b.n);
	buf_suelta(&b);
}

void led_inicia(lam_ed *e, lam_doc *d)
{
	memset(e, 0, sizeof *e);
	e->d = d;
	e->sel = -1;
	e->pila.actual = -1;
	e->pega_v = e->pega_h = -1;
	e->opc = LP_MARCOS | LP_GUIAS;
	e->encima_tirador = -1;
	e->cur_x = -1;
	lam_reparte(d);
	led_foto(e);
}

void led_pon_doc(lam_ed *e, lam_doc *d)
{
	o64_pila_vacia(&e->pila);
	e->d = d;
	e->pag = 0;
	e->sel = -1;
	e->edita = 0;
	e->zoom = 0;
	e->desp_y = 0;
	e->version++;
	lam_reparte(d);
	led_foto(e);
}

void led_cambio(lam_ed *e, int luego)
{
	e->version++;
	lam_reparte(e->d);
	if (luego) {
		e->foto_pendiente = 1;
		e->t_cambio = so_tics();
	} else
		led_foto(e);
	if (e->al_cambiar)
		e->al_cambiar();
}

static void tras_foto(lam_ed *e)
{
	if (e->pag >= e->d->np)
		e->pag = e->d->np - 1;
	if (e->pag < 0)
		e->pag = 0;
	e->sel = -1;
	e->edita = 0;
	e->version++;
	lam_reparte(e->d);
	if (e->al_cambiar)
		e->al_cambiar();
}

int led_deshacer(lam_ed *e)
{
	const u8 *f;
	u32 n;

	if (e->foto_pendiente)
		led_foto(e);
	f = o64_pila_atras(&e->pila, &n);
	if (!f || lam_de_foto(e->d, f, n))
		return 0;
	tras_foto(e);
	return 1;
}

int led_rehacer(lam_ed *e)
{
	const u8 *f;
	u32 n;

	if (e->foto_pendiente)
		led_foto(e);
	f = o64_pila_adelante(&e->pila, &n);
	if (!f || lam_de_foto(e->d, f, n))
		return 0;
	tras_foto(e);
	return 1;
}

lam_obj *led_obj(lam_ed *e)
{
	lam_pag *p;

	if (e->pag < 0 || e->pag >= e->d->np)
		return NULL;
	p = &e->d->p[e->pag];
	return e->sel >= 0 && e->sel < p->n ? &p->o[e->sel] : NULL;
}

void led_elige(lam_ed *e, int i)
{
	if (e->foto_pendiente)
		led_foto(e);
	e->sel = i;
	e->edita = 0;
}

void led_ir(lam_ed *e, int pag)
{
	if (pag < 0)
		pag = 0;
	if (pag >= e->d->np)
		pag = e->d->np - 1;
	if (e->foto_pendiente)
		led_foto(e);
	e->pag = pag;
	e->sel = -1;
	e->edita = 0;
	e->desp_y = 0;
}

/* ---- el texto de la cadena del elegido ---- */
static lam_obj *cabeza(lam_ed *e)
{
	lam_obj *o = led_obj(e);
	int k, j;

	if (!o)
		return NULL;
	if (!o->es_cola)
		return o;
	for (k = 0; k < e->d->np; k++)
		for (j = 0; j < e->d->p[k].n; j++)
			if (e->d->p[k].o[j].texto && e->d->p[k].o[j].texto == o->src)
				return &e->d->p[k].o[j];
	return o;
}

static const char *texto(lam_ed *e)
{
	lam_obj *c = cabeza(e);

	return c && c->texto ? c->texto : "";
}

static int puede_texto(const lam_obj *o)
{
	return o && (o->tipo == LO_TEXTO || (o->tipo == LO_FORMA && o->forma != LF_LINEA));
}

static void sel_orden(lam_ed *e, u32 *a, u32 *b)
{
	*a = e->cur < e->ancla ? e->cur : e->ancla;
	*b = e->cur < e->ancla ? e->ancla : e->cur;
}

static void reemplaza(lam_ed *e, const char *s)
{
	lam_obj *c = cabeza(e);
	const char *t;
	u32 a, b, n, m = (u32)strlen(s);
	char *nt;

	if (!c)
		return;
	t = c->texto ? c->texto : "";
	n = (u32)strlen(t);
	sel_orden(e, &a, &b);
	if (b > n)
		b = n;
	if (a > b)
		a = b;
	nt = malloc(n - (b - a) + m + 1);
	if (!nt)
		return;
	memcpy(nt, t, a);
	memcpy(nt + a, s, m);
	memcpy(nt + a + m, t + b, n - b);
	nt[n - (b - a) + m] = 0;
	free(c->texto);
	c->texto = nt;
	e->cur = e->ancla = a + m;
	led_cambio(e, 1);
}

static u32 ant_letra(const char *t, u32 p)
{
	if (p == 0)
		return 0;
	p--;
	while (p > 0 && ((u8)t[p] & 0xC0) == 0x80)
		p--;
	return p;
}

static u32 sig_letra(const char *t, u32 p)
{
	u32 n = (u32)strlen(t);

	if (p >= n)
		return n;
	p++;
	while (p < n && ((u8)t[p] & 0xC0) == 0x80)
		p++;
	return p;
}

/* el marco de la página que lleva la posición p (o NULL) y su renglón */
static lam_obj *marco_de(lam_ed *e, u32 p, lam_linea *ln, int *nl, int *cual)
{
	lam_pag *pg = &e->d->p[e->pag];
	const char *src = texto(e);
	u32 n = (u32)strlen(src);
	int j, i;

	for (j = 0; j < pg->n; j++) {
		lam_obj *o = &pg->o[j];

		if (!(o->src == src || (o->texto && o->texto == src)))
			continue;
		if (p < o->vi || (p > o->vf) || (p == o->vf && o->vf < n && !(o->vf == o->vi)))
			if (!(p == o->vf && p == n))
				continue;
		*nl = lam_lineas(o, ln, 400);
		*cual = 0;
		for (i = 0; i < *nl; i++) {
			u32 fin = i + 1 < *nl ? ln[i + 1].ini : o->vf;

			if (p >= ln[i].ini && (p < fin || i + 1 == *nl))
				*cual = i;
		}
		return o;
	}
	return NULL;
}

/* la x (puntos de la página) de la posición p en el renglón */
static double x_en(const lam_obj *o, const lam_linea *L, u32 p)
{
	int fal, cara = lam_cara(o, &fal);
	const char *s = o->src ? o->src : "";
	double x = L->x;
	u32 q = L->ini;

	while (q < p && q < L->fin) {
		u32 c;
		int k = utf8_lee((const u8 *)s + q, L->fin - q, &c);

		x += lam_avance(cara, L->tam, c) + (c == ' ' ? L->hueco : 0);
		q += k;
	}
	return x;
}

/* la posición del texto más cercana a (px, py) en puntos de la página, en el marco o */
static u32 pos_en(const lam_obj *o, double px, double py)
{
	lam_linea ln[400];
	int n = lam_lineas(o, ln, 400), i, mejor = 0, fal, cara = lam_cara(o, &fal);
	double dmin = 1e18;
	const char *s = o->src ? o->src : "";
	u32 q;
	double x;

	if (n == 0)
		return o->vi;
	for (i = 0; i < n; i++) {
		double cy = ln[i].y - ln[i].tam * 0.35, dd = fabs(py - cy);

		if (dd < dmin) {
			dmin = dd;
			mejor = i;
		}
	}
	x = ln[mejor].x;
	for (q = ln[mejor].ini; q < ln[mejor].fin;) {
		u32 c;
		int k = utf8_lee((const u8 *)s + q, ln[mejor].fin - q, &c);
		double a = lam_avance(cara, ln[mejor].tam, c) + (c == ' ' ? ln[mejor].hueco : 0);

		if (px < x + a / 2)
			return q;
		x += a;
		q += k;
	}
	return ln[mejor].fin;
}

/* ---- la vista ---- */
void led_vista(lam_ed *e, int x, int y, int an, int al)
{
	double m = ui_esc(24), ef;

	e->vx = x;
	e->vy = y;
	e->van = an;
	e->val = al;
	ef = (an - 2 * m) / e->d->an;
	if ((al - 2 * m) / e->d->al < ef)
		ef = (al - 2 * m) / e->d->al;
	if (ef < 0.02)
		ef = 0.02;
	e->esc = e->zoom ? ef * e->zoom / 100.0 : ef;
	{
		int pan = (int)(e->d->an * e->esc + 0.5), pal = (int)(e->d->al * e->esc + 0.5);
		int sobra = pal + 2 * (int)m - al;

		if (sobra < 0)
			sobra = 0;
		if (e->desp_y > sobra)
			e->desp_y = sobra;
		if (e->desp_y < 0)
			e->desp_y = 0;
		e->ox = x + (an - pan) / 2;
		if (pan + 2 * m > an)
			e->ox = x + (int)m;
		e->oy = pal + 2 * m <= al ? y + (al - pal) / 2 : y + (int)m - e->desp_y;
	}
}

static void caja_px(lam_ed *e, const lam_obj *o, int *x, int *y, int *an, int *al)
{
	double x0 = o->x, y0 = o->y, x1 = o->x + o->an, y1 = o->y + o->al;

	if (x1 < x0) {
		double t = x0;

		x0 = x1;
		x1 = t;
	}
	if (y1 < y0) {
		double t = y0;

		y0 = y1;
		y1 = t;
	}
	*x = e->ox + (int)floor(x0 * e->esc + 0.5);
	*y = e->oy + (int)floor(y0 * e->esc + 0.5);
	*an = (int)floor(x1 * e->esc + 0.5) - (int)floor(x0 * e->esc + 0.5);
	*al = (int)floor(y1 * e->esc + 0.5) - (int)floor(y0 * e->esc + 0.5);
}

/* los tiradores: 0 arriba izq, 1 arriba, 2 arriba dcha, 3 dcha, 4 abajo dcha,
 * 5 abajo, 6 abajo izq, 7 izq. Una raya: el 0 y el 4 (sus puntas) */
static void tirador_xy(lam_ed *e, const lam_obj *o, int h, int *x, int *y)
{
	int ax = e->ox + (int)floor(o->x * e->esc + 0.5), ay = e->oy + (int)floor(o->y * e->esc + 0.5);
	int bx = e->ox + (int)floor((o->x + o->an) * e->esc + 0.5), by = e->oy + (int)floor((o->y + o->al) * e->esc + 0.5);
	static const int fx[8] = { 0, 1, 2, 2, 2, 1, 0, 0 }, fy[8] = { 0, 0, 0, 1, 2, 2, 2, 1 };

	*x = fx[h] == 0 ? ax : fx[h] == 2 ? bx : (ax + bx) / 2;
	*y = fy[h] == 0 ? ay : fy[h] == 2 ? by : (ay + by) / 2;
}

static int tirador_en(lam_ed *e, const lam_obj *o, int x, int y)
{
	int h, t = TIRADOR / 2 + 3;

	for (h = 0; h < 8; h++) {
		int hx, hy;

		if (o->tipo == LO_FORMA && o->forma == LF_LINEA && h != 0 && h != 4)
			continue;
		tirador_xy(e, o, h, &hx, &hy);
		if (x >= hx - t && x <= hx + t && y >= hy - t && y <= hy + t)
			return h;
	}
	return -1;
}

static void pinta_texto_elegido(lam_ed *e, lienzo *l)
{
	lam_pag *pg = &e->d->p[e->pag];
	const char *src = texto(e);
	u32 a, b;
	int j, i;

	sel_orden(e, &a, &b);
	for (j = 0; j < pg->n; j++) {
		lam_obj *o = &pg->o[j];
		lam_linea ln[400];
		int n;

		if (!(o->src == src || (o->texto && o->texto == src)))
			continue;
		n = lam_lineas(o, ln, 400);
		for (i = 0; i < n; i++) {
			u32 fin = i + 1 < n ? ln[i + 1].ini : o->vf;
			u32 s0 = a > ln[i].ini ? a : ln[i].ini, s1 = b < fin ? b : fin;

			if (a != b && s1 > s0) {
				double x0 = x_en(o, &ln[i], s0), x1 = s1 >= ln[i].fin ? x_en(o, &ln[i], ln[i].fin) + ln[i].tam * 0.3 : x_en(o, &ln[i], s1);
				int px = e->ox + (int)(x0 * e->esc), py = e->oy + (int)((ln[i].y - ln[i].tam * 0.95) * e->esc);

				lz_rect_a(l, px, py, (int)((x1 - x0) * e->esc) + 1, (int)(ln[i].tam * 1.22 * e->esc), ui_t->acento, 90);
			}
		}
	}
	/* el cursor: una raya de dos puntos con un remate arriba y abajo (se ve sobre cualquier fondo) */
	{
		lam_linea ln[400];
		int nl, cual;
		lam_obj *o = marco_de(e, e->cur, ln, &nl, &cual);

		if (o) {
			double x, yb, t;
			int px, py, al, g = ui_esc(2);

			if (nl > 0) {
				x = x_en(o, &ln[cual], e->cur);
				yb = ln[cual].y;
				t = ln[cual].tam;
			} else {
				x = o->x + o->margen + (o->alin == LA_CENTRO ? (o->an - 2 * o->margen) / 2 : o->alin == LA_DCHA ? o->an - 2 * o->margen : 0);
				t = o->tam * (o->esc > 0 ? o->esc : 1);
				yb = o->y + o->margen + t * 0.95;
				if (o->valin != LV_ARRIBA)
					yb += (o->al - 2 * o->margen - t * 1.22) / (o->valin == LV_MEDIO ? 2 : 1);
			}
			px = e->ox + (int)(x * e->esc);
			py = e->oy + (int)((yb - t * 0.95) * e->esc);
			al = (int)(t * 1.22 * e->esc);
			if (al < 8)
				al = 8;
			lz_rect(l, px - g / 2 - 1, py - 1, g + 2, al + 2, 0xFFFFFF);
			lz_rect(l, px - g / 2, py, g, al, 0x000000);
		}
	}
}

void led_pinta(lam_ed *e, lienzo *l)
{
	int pan = (int)(e->d->an * e->esc + 0.5), pal = (int)(e->d->al * e->esc + 0.5);
	lam_obj *o;

	lz_recorte(l, e->vx, e->vy, e->van, e->val);
	lz_rect(l, e->vx, e->vy, e->van, e->val, ui_t->mesa);
	/* la sombra suave de la página */
	{
		int k, s = ui_esc(6);

		for (k = s; k > 0; k--)
			lz_rect_a(l, e->ox + k, e->oy + k, pan, pal, 0x000000, 10 + (s - k) * 2);
	}
	if (e->pag >= 0 && e->pag < e->d->np)
		lam_pinta(e->d, e->pag, l, e->ox, e->oy, e->esc, e->opc);
	lz_marco(l, e->ox - 1, e->oy - 1, pan + 2, pal + 2, ui_t->raya_fuerte);
	o = led_obj(e);
	if (o) {
		int x, y, an, al, h, t = TIRADOR, g = ui_esc(2);

		caja_px(e, o, &x, &y, &an, &al);
		if (e->edita) {
			/* escribiendo: el marco de rayas (otra forma que «elegido») */
			int k;

			for (k = 0; k < g; k++) {
				lz_punteada_h(l, x - 2 - k, y - 2 - k, an + 4 + 2 * k, ui_t->acento);
				lz_punteada_h(l, x - 2 - k, y + al + 1 + k, an + 4 + 2 * k, ui_t->acento);
				lz_punteada_v(l, x - 2 - k, y - 2 - k, al + 4 + 2 * k, ui_t->acento);
				lz_punteada_v(l, x + an + 1 + k, y - 2 - k, al + 4 + 2 * k, ui_t->acento);
			}
			pinta_texto_elegido(e, l);
		} else {
			if (!(o->tipo == LO_FORMA && o->forma == LF_LINEA))
				lz_marco_grueso(l, x - g, y - g, an + 2 * g, al + 2 * g, g, ui_t->acento);
			for (h = 0; h < 8; h++) {
				int hx, hy;

				if (o->tipo == LO_FORMA && o->forma == LF_LINEA && h != 0 && h != 4)
					continue;
				tirador_xy(e, o, h, &hx, &hy);
				lz_rect(l, hx - t / 2, hy - t / 2, t, t, 0xFFFFFF);
				lz_marco_grueso(l, hx - t / 2, hy - t / 2, t, t, h == e->encima_tirador ? 3 : 2, ui_t->acento);
			}
		}
	}
	/* lo que se pega al mover: rayas de trazos */
	if (e->pega_v >= 0) {
		int k;

		for (k = e->vy; k < e->vy + e->val; k += 10)
			lz_rect(l, e->pega_v, k, 1, 6, 0xD6246E);
	}
	if (e->pega_h >= 0) {
		int k;

		for (k = e->vx; k < e->vx + e->van; k += 10)
			lz_rect(l, k, e->pega_h, 6, 1, 0xD6246E);
	}
	lz_sin_recorte(l);
}

/* ---- elegir con el ratón ---- */
static int obj_en(lam_ed *e, int x, int y)
{
	lam_pag *p = &e->d->p[e->pag];
	int i;

	for (i = p->n - 1; i >= 0; i--) {
		lam_obj *o = &p->o[i];

		if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
			/* (cerca de la raya) */
			double ax = e->ox + o->x * e->esc, ay = e->oy + o->y * e->esc, bx = ax + o->an * e->esc, by = ay + o->al * e->esc;
			double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = l2 > 0 ? ((x - ax) * dx + (y - ay) * dy) / l2 : 0, qx, qy;

			if (t < 0)
				t = 0;
			if (t > 1)
				t = 1;
			qx = ax + t * dx;
			qy = ay + t * dy;
			if ((x - qx) * (x - qx) + (y - qy) * (y - qy) <= 36)
				return i;
			continue;
		}
		{
			int ox, oy, an, al;

			caja_px(e, o, &ox, &oy, &an, &al);
			if (x >= ox - 2 && x < ox + an + 2 && y >= oy - 2 && y < oy + al + 2)
				return i;
		}
	}
	return -1;
}

/* pegar a lo que haya cerca (puntos de la página): de los bordes «v[]» del
 * que se mueve, el desplazamiento más corto a un blanco (x) */
static double pega(lam_ed *e, const double *v, int nv, int vertical, double *raya)
{
	lam_pag *p = &e->d->p[e->pag];
	double blancos[160], mejor = 1e9, tope = ui_esc(7) / e->esc;
	int nb = 0, i, j;
	double L = vertical ? e->d->an : e->d->al;

	blancos[nb++] = 0;
	blancos[nb++] = L / 2;
	blancos[nb++] = L;
	if (e->d->margen > 0) {
		blancos[nb++] = e->d->margen;
		blancos[nb++] = L - e->d->margen;
	}
	for (i = 0; i < (vertical ? e->d->ngx : e->d->ngy) && nb < 150; i++)
		blancos[nb++] = vertical ? e->d->guia_x[i] : e->d->guia_y[i];
	for (i = 1; i <= e->d->pliegues && vertical && nb < 150; i++)
		blancos[nb++] = e->d->an * i / (e->d->pliegues + 1);
	for (i = 0; i < p->n && nb < 156; i++) {
		lam_obj *o = &p->o[i];
		double a, b;

		if (i == e->sel)
			continue;
		a = vertical ? o->x : o->y;
		b = a + (vertical ? o->an : o->al);
		blancos[nb++] = a;
		blancos[nb++] = (a + b) / 2;
		blancos[nb++] = b;
	}
	*raya = -1;
	for (i = 0; i < nv; i++)
		for (j = 0; j < nb; j++) {
			double d = blancos[j] - v[i];

			if (fabs(d) <= tope && fabs(d) < fabs(mejor)) {
				mejor = d;
				*raya = blancos[j];
			}
		}
	return *raya >= 0 ? mejor : 0;
}

static void mueve(lam_ed *e, int x, int y, int sin_pegar)
{
	lam_obj *o = led_obj(e);
	double dx = (x - e->mx0) / e->esc, dy = (y - e->my0) / e->esc, r;

	if (!o)
		return;
	o->x = e->orig.x + dx;
	o->y = e->orig.y + dy;
	e->pega_v = e->pega_h = -1;
	if (!sin_pegar) {
		double v[3] = { o->x, o->x + o->an / 2, o->x + o->an }, h[3] = { o->y, o->y + o->al / 2, o->y + o->al };

		o->x += pega(e, v, 3, 1, &r);
		if (r >= 0)
			e->pega_v = e->ox + (int)(r * e->esc + 0.5);
		o->y += pega(e, h, 3, 0, &r);
		if (r >= 0)
			e->pega_h = e->oy + (int)(r * e->esc + 0.5);
	}
}

static void estira(lam_ed *e, int h, int x, int y, int mayus)
{
	lam_obj *o = led_obj(e), *g = &e->orig;
	double px = (x - e->ox) / e->esc, py = (y - e->oy) / e->esc, r;
	double x0 = g->x, y0 = g->y, x1 = g->x + g->an, y1 = g->y + g->al, minimo = 4;

	if (!o)
		return;
	e->pega_v = e->pega_h = -1;
	if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
		if (h == 0) {
			o->x = px;
			o->y = py;
			o->an = x1 - px;
			o->al = y1 - py;
		} else {
			o->an = px - g->x;
			o->al = py - g->y;
		}
		return;
	}
	if (h == 0 || h == 6 || h == 7) {
		double v[1] = { px };

		px += pega(e, v, 1, 1, &r);
		if (r >= 0)
			e->pega_v = e->ox + (int)(r * e->esc + 0.5);
		x0 = px < x1 - minimo ? px : x1 - minimo;
	}
	if (h == 2 || h == 3 || h == 4) {
		double v[1] = { px };

		px += pega(e, v, 1, 1, &r);
		if (r >= 0)
			e->pega_v = e->ox + (int)(r * e->esc + 0.5);
		x1 = px > x0 + minimo ? px : x0 + minimo;
	}
	if (h == 0 || h == 1 || h == 2) {
		double v[1] = { py };

		py += pega(e, v, 1, 0, &r);
		if (r >= 0)
			e->pega_h = e->oy + (int)(r * e->esc + 0.5);
		y0 = py < y1 - minimo ? py : y1 - minimo;
	}
	if (h == 4 || h == 5 || h == 6) {
		double v[1] = { py };

		py += pega(e, v, 1, 0, &r);
		if (r >= 0)
			e->pega_h = e->oy + (int)(r * e->esc + 0.5);
		y1 = py > y0 + minimo ? py : y0 + minimo;
	}
	/* con Mayús (y las imágenes, siempre desde las esquinas): las proporciones */
	if ((mayus || o->tipo == LO_IMAGEN) && (h == 0 || h == 2 || h == 4 || h == 6) && g->an > 0 && g->al > 0) {
		double ra = g->an / g->al, an = x1 - x0, al = y1 - y0;

		if (an / al > ra)
			an = al * ra;
		else
			al = an / ra;
		if (h == 0 || h == 6)
			x0 = x1 - an;
		else
			x1 = x0 + an;
		if (h == 0 || h == 2)
			y0 = y1 - al;
		else
			y1 = y0 + al;
		e->pega_v = e->pega_h = -1;
	}
	o->x = x0;
	o->y = y0;
	o->an = x1 - x0;
	o->al = y1 - y0;
}

int led_raton(lam_ed *e, const so_suceso *s)
{
	lam_obj *o;
	int dentro = s->x >= e->vx && s->x < e->vx + e->van && s->y >= e->vy && s->y < e->vy + e->val;

	if (!e->d->np)
		return 0;
	if (s->clase == SO_MUEVE) {
		if (!(s->botones & SO_BOTON_IZQ) || !e->arrastra) {
			o = led_obj(e);
			{
				int t = o && !e->edita && dentro ? tirador_en(e, o, s->x, s->y) : -1;

				if (t != e->encima_tirador) {
					e->encima_tirador = t;
					A.sucio = 1;
				}
				if (dentro)
					so_puntero(A.v, t >= 0 ? ((t == 1 || t == 5) ? SO_P_TAMANO_V : (t == 3 || t == 7) ? SO_P_TAMANO_H : (t == 0 || t == 4) ? SO_P_TAMANO_D1 : SO_P_TAMANO_D2)
						   : e->edita ? SO_P_TEXTO : obj_en(e, s->x, s->y) >= 0 ? SO_P_MOVER : SO_P_FLECHA);
			}
			return dentro;
		}
		if (e->arrastra == 1)
			mueve(e, s->x, s->y, so_control());
		else if (e->arrastra >= 2 && e->arrastra <= 9)
			estira(e, e->arrastra - 2, s->x, s->y, (s->mods & SO_CON_MAYUS) != 0);
		else if (e->arrastra == 10) {
			o = led_obj(e);
			if (o) {
				int k = obj_en(e, s->x, s->y);
				lam_obj *m = o;

				if (k >= 0 && e->d->p[e->pag].o[k].src == o->src)
					m = &e->d->p[e->pag].o[k];
				e->cur = pos_en(m, (s->x - e->ox) / e->esc, (s->y - e->oy) / e->esc);
			}
		} else if (e->arrastra == 11) {
			double v = e->guia < 16 ? (s->x - e->ox) / e->esc : (s->y - e->oy) / e->esc;

			if (e->guia < 16)
				e->d->guia_x[e->guia] = v;
			else
				e->d->guia_y[e->guia - 16] = v;
		}
		A.sucio = 1;
		return 1;
	}
	if (s->clase == SO_SUBE) {
		if (e->arrastra) {
			int a = e->arrastra;

			e->arrastra = 0;
			e->pega_v = e->pega_h = -1;
			o = led_obj(e);
			if (a >= 1 && a <= 9 && o && (o->x != e->orig.x || o->y != e->orig.y || o->an != e->orig.an || o->al != e->orig.al))
				led_cambio(e, 0);
			else if (a == 11) {
				/* una guía sacada de la página, fuera */
				int i = e->guia;
				double v = i < 16 ? e->d->guia_x[i] : e->d->guia_y[i - 16], L = i < 16 ? e->d->an : e->d->al;

				if (v < 0 || v > L) {
					if (i < 16) {
						memmove(e->d->guia_x + i, e->d->guia_x + i + 1, (e->d->ngx - i - 1) * sizeof(double));
						e->d->ngx--;
					} else {
						i -= 16;
						memmove(e->d->guia_y + i, e->d->guia_y + i + 1, (e->d->ngy - i - 1) * sizeof(double));
						e->d->ngy--;
					}
					ap_avisa("Guía quitada");
				}
				led_cambio(e, 0);
			}
			A.sucio = 1;
			return 1;
		}
		return dentro;
	}
	if (s->clase == SO_RUEDA && dentro) {
		if (so_control() || (s->mods & SO_CON_CONTROL)) {
			int z = e->zoom ? e->zoom : 100;

			z = s->pasos > 0 ? z * 5 / 4 : z * 4 / 5;
			if (z <= 100)
				z = 0;
			if (z > 800)
				z = 800;
			e->zoom = z;
			ap_avisa("Zoom: %d %%", z ? z : 100);
		} else
			e->desp_y -= s->pasos * ui_esc(40);
		A.sucio = 1;
		return 1;
	}
	if (s->clase != SO_BAJA || !dentro)
		return 0;
	A.sucio = 1;
	o = led_obj(e);
	if (o && !e->edita) {
		int t = tirador_en(e, o, s->x, s->y);

		if (t >= 0) {
			e->arrastra = 2 + t;
			e->orig = *o;
			e->mx0 = s->x;
			e->my0 = s->y;
			return 1;
		}
	}
	{
		int k = obj_en(e, s->x, s->y);
		lam_obj *n = k >= 0 ? &e->d->p[e->pag].o[k] : NULL;

		if (s->botones & SO_BOTON_DER) {
			led_elige(e, k);
			return 1;
		}
		/* escribiendo y en el mismo texto: el cursor */
		if (e->edita && o && n && (n == o || (n->src && n->src == o->src))) {
			e->cur = pos_en(n, (s->x - e->ox) / e->esc, (s->y - e->oy) / e->esc);
			if (n != o)
				e->sel = k;
			if (!(s->mods & SO_CON_MAYUS))
				e->ancla = e->cur;
			if (s->veces == 2) {
				/* la palabra */
				const char *t = texto(e);
				u32 a = e->cur, b = e->cur, L = (u32)strlen(t);

				while (a > 0 && t[a - 1] != ' ' && t[a - 1] != '\n')
					a--;
				while (b < L && t[b] != ' ' && t[b] != '\n')
					b++;
				e->ancla = a;
				e->cur = b;
			} else if (s->veces >= 3) {
				const char *t = texto(e);
				u32 a = e->cur, b = e->cur, L = (u32)strlen(t);

				while (a > 0 && t[a - 1] != '\n')
					a--;
				while (b < L && t[b] != '\n')
					b++;
				e->ancla = a;
				e->cur = b;
			}
			e->arrastra = s->veces >= 2 ? 0 : 10;
			return 1;
		}
		if (e->foto_pendiente)
			led_foto(e);
		e->edita = 0;
		e->sel = k;
		if (!n) {
			/* ¿una guía? */
			int i, t = ui_esc(4);

			for (i = 0; i < e->d->ngx; i++)
				if (abs(s->x - (e->ox + (int)(e->d->guia_x[i] * e->esc))) <= t) {
					e->arrastra = 11;
					e->guia = i;
					return 1;
				}
			for (i = 0; i < e->d->ngy; i++)
				if (abs(s->y - (e->oy + (int)(e->d->guia_y[i] * e->esc))) <= t) {
					e->arrastra = 11;
					e->guia = 16 + i;
					return 1;
				}
			return 1;
		}
		if (s->veces >= 2 && puede_texto(n)) {
			e->edita = 1;
			lam_reparte(e->d);
			n = &e->d->p[e->pag].o[k];
			e->cur = e->ancla = pos_en(n, (s->x - e->ox) / e->esc, (s->y - e->oy) / e->esc);
			e->arrastra = 0;
			return 1;
		}
		e->arrastra = 1;
		e->orig = *n;
		e->mx0 = s->x;
		e->my0 = s->y;
	}
	return 1;
}

/* ---- añadir, borrar, copiar y pegar ---- */
lam_obj *led_anade(lam_ed *e, int tipo, int forma)
{
	lam_obj *o;
	double W = e->d->an, H = e->d->al;

	if (e->pag < 0 || e->pag >= e->d->np)
		return NULL;
	if (e->foto_pendiente)
		led_foto(e);
	o = lam_obj_nuevo(e->d, e->pag, tipo);
	if (!o)
		return NULL;
	if (tipo == LO_TEXTO) {
		o->an = W * 0.5;
		o->al = H * 0.18;
		o->x = (W - o->an) / 2;
		o->y = (H - o->al) / 2;
		lam_obj_pon_texto(o, "");
		if (e->d->clase == LAM_PUBLICA)
			o->tam = 14;
	} else if (tipo == LO_FORMA) {
		double l = (W < H ? W : H) * 0.3;

		o->forma = forma;
		o->an = forma == LF_FLECHA ? l * 1.6 : l;
		o->al = forma == LF_LINEA ? 0 : l;
		if (forma == LF_LINEA) {
			o->an = W * 0.3;
			o->grosor = 3;
			o->con_relleno = 0;
		}
		o->x = (W - o->an) / 2;
		o->y = (H - o->al) / 2;
		if (e->d->clase == LAM_PRESENTA && e->d->tema >= 0) {
			o->relleno = lam_temas[e->d->tema].acento;
			o->borde = ui_mezcla(o->relleno, 0x000000, 80);
			o->color = o64_tinta_sobre(o->relleno);
		}
	}
	e->sel = e->d->p[e->pag].n - 1;
	e->edita = tipo == LO_TEXTO;
	e->cur = e->ancla = 0;
	led_cambio(e, 0);
	return &e->d->p[e->pag].o[e->sel];
}

int led_anade_imagen(lam_ed *e, const char *ruta)
{
	u32 n;
	u8 *dt = o64_lee(ruta, &n, 64u * 1024 * 1024);
	char ext[8], *p;
	int i;
	lam_obj *o;
	double W = e->d->an, H = e->d->al, an, al;

	if (!dt) {
		ap_avisa("No se puede leer %s", sin_carpeta(ruta));
		return -1;
	}
	extension(ruta, ext);
	for (p = ext; *p; p++)
		if (*p >= 'A' && *p <= 'Z')
			*p += 32;
	if (!strcmp(ext, "jpeg"))
		copia(ext, "jpg", sizeof ext);
	i = lam_img_mete(e->d, dt, n, ext);
	so_suelta(dt);
	if (i < 0) {
		ap_avisa("%s no es una imagen que se sepa leer (PNG, JPG, GIF o BMP)", sin_carpeta(ruta));
		return -1;
	}
	if (e->foto_pendiente)
		led_foto(e);
	o = lam_obj_nuevo(e->d, e->pag, LO_IMAGEN);
	if (!o)
		return -1;
	o->img = i;
	an = e->d->img[i].an;
	al = e->d->img[i].al;
	/* a lo que quepa en el 60 % de la página, sin agrandarla de más */
	{
		double f = W * 0.6 / an;

		if (H * 0.6 / al < f)
			f = H * 0.6 / al;
		an *= f;
		al *= f;
	}
	o->an = an;
	o->al = al;
	o->x = (W - an) / 2;
	o->y = (H - al) / 2;
	e->sel = e->d->p[e->pag].n - 1;
	e->edita = 0;
	led_cambio(e, 0);
	return 0;
}

void led_borra(lam_ed *e)
{
	if (!led_obj(e))
		return;
	if (e->foto_pendiente)
		led_foto(e);
	lam_obj_borra(e->d, e->pag, e->sel);
	e->sel = -1;
	e->edita = 0;
	led_cambio(e, 0);
}

static lam_obj portapapeles;
static int hay_porta;
static lam_doc *porta_de;

void led_copia(lam_ed *e, int cortar)
{
	lam_obj *o = led_obj(e);

	if (!o)
		return;
	if (e->edita) {
		u32 a, b;
		const char *t = texto(e);

		sel_orden(e, &a, &b);
		if (b > a) {
			so_al_portapapeles(t + a, b - a);
			if (cortar)
				reemplaza(e, "");
		}
		return;
	}
	if (hay_porta)
		free(portapapeles.texto);
	portapapeles = *o;
	portapapeles.texto = o->texto ? strdup(o->texto) : NULL;
	portapapeles.sigue = 0;
	hay_porta = 1;
	porta_de = e->d;
	if (o->texto && o->texto[0])
		so_al_portapapeles(o->texto, (u32)strlen(o->texto));
	ap_avisa(cortar ? "Cortado" : "Copiado");
	if (cortar)
		led_borra(e);
}

void led_pega(lam_ed *e)
{
	if (e->edita) {
		u32 n;
		char *t = so_del_portapapeles(&n);

		if (t) {
			char *q, *d;

			/* (sin los \r) */
			for (q = d = t; *q; q++)
				if (*q != '\r')
					*d++ = *q;
			*d = 0;
			reemplaza(e, t);
			so_suelta(t);
		}
		return;
	}
	if (hay_porta && (porta_de == e->d || portapapeles.img < 0)) {
		lam_obj *o = lam_obj_nuevo(e->d, e->pag, portapapeles.tipo);
		int id;

		if (!o)
			return;
		id = o->id;
		*o = portapapeles;
		o->id = id;
		o->texto = portapapeles.texto ? strdup(portapapeles.texto) : NULL;
		if (porta_de != e->d)
			o->img = -1;
		/* (un poco movido, para que se vea) */
		o->x += 12;
		o->y += 12;
		portapapeles.x += 12;
		portapapeles.y += 12;
		e->sel = e->d->p[e->pag].n - 1;
		e->edita = 0;
		led_cambio(e, 0);
		return;
	}
	{
		u32 n;
		char *t = so_del_portapapeles(&n);

		if (t && t[0]) {
			lam_obj *o = led_anade(e, LO_TEXTO, 0);

			if (o) {
				lam_obj_pon_texto(o, t);
				e->edita = 0;
				led_cambio(e, 0);
			}
		}
		so_suelta(t);
	}
}

void led_duplica(lam_ed *e)
{
	lam_obj *o = led_obj(e), *n;
	int id;

	if (!o)
		return;
	n = lam_obj_nuevo(e->d, e->pag, o->tipo);
	if (!n)
		return;
	o = led_obj(e);
	id = n->id;
	*n = *o;
	n->id = id;
	n->sigue = 0;
	n->texto = o->texto ? strdup(o->texto) : NULL;
	n->x += 12;
	n->y += 12;
	e->sel = e->d->p[e->pag].n - 1;
	e->edita = 0;
	led_cambio(e, 0);
}

/* ---- el estilo ---- */
void led_estilo(lam_ed *e, int que, int valor)
{
	lam_obj *o = led_obj(e), *c;

	if (!o)
		return;
	c = (que <= LE_TAM || que == LE_COLOR) ? cabeza(e) : o;
	if (!c)
		c = o;
	switch (que) {
	case LE_NEGRITA: c->negrita = valor < 0 ? !c->negrita : valor; break;
	case LE_CURSIVA: c->cursiva = valor < 0 ? !c->cursiva : valor; break;
	case LE_SUBRAYADO: c->subrayado = valor < 0 ? !c->subrayado : valor; break;
	case LE_ALIN: c->alin = valor; break;
	case LE_VALIN: c->valin = valor; break;
	case LE_VINETAS: c->vinetas = valor < 0 ? !c->vinetas : valor; break;
	case LE_TAM: {
		double t = valor > 0 ? valor : c->tam;

		c->tam = t < 4 ? 4 : t > 400 ? 400 : t;
		c->ajusta = 0;
		break;
	}
	case LE_COLOR: c->color = (u32)valor; break;
	case LE_RELLENO: o->relleno = (u32)valor; o->con_relleno = 1; if (o->tipo == LO_FORMA) o->color = o64_tinta_sobre(o->relleno); break;
	case LE_SIN_RELLENO: o->con_relleno = 0; break;
	case LE_BORDE: o->borde = (u32)valor; if (o->grosor <= 0) o->grosor = 1.5; break;
	case LE_GROSOR: o->grosor = valor / 10.0; break;
	case LE_AL_FRENTE:
	case LE_AL_FONDO:
		e->sel = lam_obj_orden(&e->d->p[e->pag], e->sel, que == LE_AL_FRENTE);
		break;
	case LE_NIVEL: {
		/* el nivel de los párrafos elegidos (o del del cursor): +1 o −1 */
		lam_obj *h = cabeza(e);
		const char *t = h && h->texto ? h->texto : "";
		u32 a, b, p, n = (u32)strlen(t);
		bufer nb = { 0 };
		int cambia = 0;

		if (!e->edita) {
			a = 0;
			b = n;
		} else
			sel_orden(e, &a, &b);
		while (a > 0 && t[a - 1] != '\n')
			a--;
		for (p = 0; p <= n;) {
			u32 f = p;

			while (f < n && t[f] != '\n')
				f++;
			if (f >= a && p <= b) {
				if (valor > 0 && (f - p < 4 || strncmp(t + p, "\t\t\t\t", 4))) {
					buf_c(&nb, '\t');
					if (e->cur >= p)
						e->cur++;
					if (e->ancla >= p)
						e->ancla++;
					cambia = 1;
				} else if (valor < 0 && t[p] == '\t') {
					p++;
					if (e->cur >= p)
						e->cur--;
					if (e->ancla >= p)
						e->ancla--;
					cambia = 1;
				}
			}
			buf_pon(&nb, t + p, f - p);
			if (f < n)
				buf_c(&nb, '\n');
			p = f + 1;
		}
		buf_c(&nb, 0);
		if (cambia && !nb.mal && h)
			lam_obj_pon_texto(h, (char *)nb.d);
		buf_suelta(&nb);
		if (h && !h->vinetas && valor > 0)
			h->vinetas = 1;
		break;
	}
	}
	led_cambio(e, 0);
}

void led_familia(lam_ed *e, const char *f)
{
	lam_obj *c = cabeza(e);

	if (!c)
		return;
	copia(c->familia, f, sizeof c->familia);
	led_cambio(e, 0);
}

/* ---- el teclado ---- */
static void linea_arriba_abajo(lam_ed *e, int dir)
{
	lam_linea ln[400];
	int nl, cual;
	lam_obj *o = marco_de(e, e->cur, ln, &nl, &cual);

	if (!o || !nl)
		return;
	if (e->cur_x < 0)
		e->cur_x = x_en(o, &ln[cual], e->cur);
	cual += dir;
	if (cual < 0) {
		e->cur = o->vi;
		return;
	}
	if (cual >= nl) {
		e->cur = o->vf;
		return;
	}
	e->cur = pos_en(o, e->cur_x, ln[cual].y - ln[cual].tam * 0.35);
}

int led_tecla(lam_ed *e, const so_suceso *s)
{
	lam_obj *o = led_obj(e);
	u32 t = s->tecla;
	int mayus = (s->mods & SO_CON_MAYUS) != 0, ctrl = (s->mods & SO_CON_CONTROL) != 0;

	if (e->edita && o) {
		const char *tx = texto(e);
		u32 n = (u32)strlen(tx);

		if (ctrl) {
			switch (t) {
			case 5: e->ancla = 0; e->cur = n; return 1;			/* Ctrl+E: todo */
			case 3: led_copia(e, 0); return 1;
			case 24: led_copia(e, 1); return 1;
			case 22: led_pega(e); return 1;
			case 14: led_estilo(e, LE_NEGRITA, -1); return 1;		/* Ctrl+N */
			case 11: led_estilo(e, LE_CURSIVA, -1); return 1;		/* Ctrl+K */
			case 19: led_estilo(e, LE_SUBRAYADO, -1); return 1;		/* Ctrl+S */
			case 17: led_estilo(e, LE_ALIN, LA_IZQ); return 1;		/* Ctrl+Q */
			case 20: led_estilo(e, LE_ALIN, LA_CENTRO); return 1;	/* Ctrl+T */
			case 4: led_estilo(e, LE_ALIN, LA_DCHA); return 1;		/* Ctrl+D */
			case 10: led_estilo(e, LE_ALIN, LA_JUST); return 1;		/* Ctrl+J */
			}
			if (t == SO_T_IZQUIERDA || t == SO_T_DERECHA) {
				/* la palabra anterior o la siguiente */
				u32 p = e->cur;

				if (t == SO_T_IZQUIERDA) {
					while (p > 0 && (tx[p - 1] == ' ' || tx[p - 1] == '\n'))
						p--;
					while (p > 0 && tx[p - 1] != ' ' && tx[p - 1] != '\n')
						p--;
				} else {
					while (p < n && tx[p] != ' ' && tx[p] != '\n')
						p++;
					while (p < n && (tx[p] == ' ' || tx[p] == '\n'))
						p++;
				}
				e->cur = p;
				if (!mayus)
					e->ancla = p;
				return 1;
			}
			return 0;
		}
		if (t != SO_T_ARRIBA && t != SO_T_ABAJO)
			e->cur_x = -1;
		switch (t) {
		case SO_ESC:
			led_foto(e);
			e->edita = 0;
			return 1;
		case SO_T_IZQUIERDA:
			if (e->cur != e->ancla && !mayus)
				e->cur = e->cur < e->ancla ? e->cur : e->ancla;
			else
				e->cur = ant_letra(tx, e->cur);
			if (!mayus)
				e->ancla = e->cur;
			return 1;
		case SO_T_DERECHA:
			if (e->cur != e->ancla && !mayus)
				e->cur = e->cur > e->ancla ? e->cur : e->ancla;
			else
				e->cur = sig_letra(tx, e->cur);
			if (!mayus)
				e->ancla = e->cur;
			return 1;
		case SO_T_ARRIBA:
		case SO_T_ABAJO:
			linea_arriba_abajo(e, t == SO_T_ARRIBA ? -1 : 1);
			if (!mayus)
				e->ancla = e->cur;
			return 1;
		case SO_T_INICIO:
		case SO_T_FIN: {
			lam_linea ln[400];
			int nl, cual;
			lam_obj *m = marco_de(e, e->cur, ln, &nl, &cual);

			if (m && nl)
				e->cur = t == SO_T_INICIO ? ln[cual].ini : ln[cual].fin;
			if (!mayus)
				e->ancla = e->cur;
			return 1;
		}
		case SO_RETROCESO:
			if (e->cur == e->ancla)
				e->ancla = ant_letra(tx, e->cur);
			reemplaza(e, "");
			return 1;
		case SO_T_SUPR:
			if (e->cur == e->ancla)
				e->ancla = sig_letra(tx, e->cur);
			reemplaza(e, "");
			return 1;
		case SO_INTRO:
			reemplaza(e, "\n");
			led_foto(e);
			return 1;
		case SO_TAB:
		case SO_T_MAYUS_TAB: {
			/* al principio del párrafo (o con algo elegido): el nivel */
			int principio = e->cur == 0 || tx[e->cur - 1] == '\n' || tx[e->cur - 1] == '\t';

			if (t == SO_T_MAYUS_TAB || mayus)
				led_estilo(e, LE_NIVEL, -1);
			else if (principio || e->cur != e->ancla)
				led_estilo(e, LE_NIVEL, 1);
			else
				reemplaza(e, "    ");
			return 1;
		}
		default:
			if (t >= 0x20 && t < SO_T_BASE) {
				char b[8];

				b[utf8_pon(t, b)] = 0;
				reemplaza(e, b);
				if (t == ' ')
					led_foto(e);
				return 1;
			}
		}
		return 0;
	}
	/* sin escribir */
	if (ctrl) {
		switch (t) {
		case 3: led_copia(e, 0); return 1;
		case 24: led_copia(e, 1); return 1;
		case 22: led_pega(e); return 1;
		}
		if (!o)
			return 0;
		switch (t) {
		case 14: led_estilo(e, LE_NEGRITA, -1); return 1;
		case 11: led_estilo(e, LE_CURSIVA, -1); return 1;
		case 19: led_estilo(e, LE_SUBRAYADO, -1); return 1;
		case 17: led_estilo(e, LE_ALIN, LA_IZQ); return 1;
		case 20: led_estilo(e, LE_ALIN, LA_CENTRO); return 1;
		case 4:
			if (mayus)
				led_duplica(e);
			else
				led_estilo(e, LE_ALIN, LA_DCHA);
			return 1;
		case 10: led_estilo(e, LE_ALIN, LA_JUST); return 1;
		case 5:		/* Ctrl+E: todo el texto del elegido (escribiendo en él) */
			if (puede_texto(o)) {
				e->edita = 1;
				e->ancla = 0;
				e->cur = (u32)strlen(texto(e));
			}
			return 1;
		}
		return 0;
	}
	if (t == SO_TAB || t == SO_T_MAYUS_TAB) {
		/* los objetos uno a uno, con el teclado */
		int n = e->d->np ? e->d->p[e->pag].n : 0;

		if (n) {
			e->sel = t == SO_T_MAYUS_TAB || mayus ? (e->sel <= 0 ? n - 1 : e->sel - 1) : (e->sel + 1) % n;
			led_dice(e, A.prog);
		}
		return 1;
	}
	if (!o)
		return 0;
	switch (t) {
	case SO_ESC: e->sel = -1; return 1;
	case SO_T_SUPR:
	case SO_RETROCESO: led_borra(e); return 1;
	case SO_T_IZQUIERDA: o->x -= mayus ? 10 : 1; led_cambio(e, 1); return 1;
	case SO_T_DERECHA: o->x += mayus ? 10 : 1; led_cambio(e, 1); return 1;
	case SO_T_ARRIBA: o->y -= mayus ? 10 : 1; led_cambio(e, 1); return 1;
	case SO_T_ABAJO: o->y += mayus ? 10 : 1; led_cambio(e, 1); return 1;
	case SO_INTRO:
	case SO_T_F2:
		if (puede_texto(o)) {
			e->edita = 1;
			e->cur = e->ancla = (u32)strlen(texto(e));
		}
		return 1;
	default:
		if (t >= 0x20 && t < SO_T_BASE && puede_texto(o)) {
			char b[8];

			e->edita = 1;
			e->cur = e->ancla = (u32)strlen(texto(e));
			b[utf8_pon(t, b)] = 0;
			reemplaza(e, b);
			return 1;
		}
	}
	return 0;
}

void led_dice(lam_ed *e, const char *prog)
{
	lam_obj *o = led_obj(e);

	if (!o) {
		dice("%s: elegido ninguno (página %d)", prog, e->pag + 1);
		return;
	}
	dice("%s: elegido %d (%s) caja %d %d %d %d%s", prog, e->sel, o->tipo == LO_TEXTO ? "texto" : o->tipo == LO_IMAGEN ? "imagen" : "forma",
	     (int)o->x, (int)o->y, (int)o->an, (int)o->al, e->edita ? " escribiendo" : "");
}
