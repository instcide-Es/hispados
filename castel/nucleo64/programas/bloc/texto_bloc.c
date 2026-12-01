/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/texto_bloc.c - el texto del Bloc de notas
 * (texto_bloc.h). */
#include <stdlib.h>
#include <string.h>
#include "texto_bloc.h"

#define MAX_DESHACER 20000

static void *pide(tb_texto *t, size_t n)
{
	void *p = malloc(n ? n : 1);

	if (!p)
		t->mal = 1;
	return p;
}

static int linea_cabe(tb_texto *t, tb_linea *l, int n)
{
	if (n + 1 <= l->cabe)
		return 1;
	{
		int c = l->cabe ? l->cabe : 16;
		char *x;

		while (c < n + 1)
			c *= 2;
		x = realloc(l->t, (size_t)c);
		if (!x) {
			t->mal = 1;
			return 0;
		}
		l->t = x;
		l->cabe = c;
	}
	return 1;
}

static int lineas_cabe(tb_texto *t, int n)
{
	if (n <= t->cabe)
		return 1;
	{
		int c = t->cabe ? t->cabe : 64;
		tb_linea *x;

		while (c < n)
			c *= 2;
		x = realloc(t->ln, (size_t)c * sizeof *x);
		if (!x) {
			t->mal = 1;
			return 0;
		}
		t->ln = x;
		t->cabe = c;
	}
	return 1;
}

static void sucia_desde(tb_texto *t, int l)
{
	int i;

	for (i = l; i < t->n && i < l + 2; i++)
		t->ln[i].estado_bien = 0;
	/* (lo de más abajo se rehace al pintar, si el estado de fin cambia) */
	t->version++;
}

void tb_nuevo(tb_texto *t)
{
	memset(t, 0, sizeof *t);
	lineas_cabe(t, 1);
	memset(&t->ln[0], 0, sizeof t->ln[0]);
	linea_cabe(t, &t->ln[0], 0);
	t->ln[0].t[0] = 0;
	t->n = 1;
}

static void suelta_hz(tb_texto *t, int desde)
{
	int i;

	for (i = desde; i < t->n_hz + t->n_rehacer && i < t->cabe_hz; i++) {
		free(t->hz[i].quitado);
		free(t->hz[i].puesto);
		t->hz[i].quitado = t->hz[i].puesto = NULL;
	}
}

void tb_suelta(tb_texto *t)
{
	int i;

	for (i = 0; i < t->n; i++)
		free(t->ln[i].t);
	free(t->ln);
	suelta_hz(t, 0);
	free(t->hz);
	memset(t, 0, sizeof *t);
}

void tb_pon(tb_texto *t, const char *s, size_t n)
{
	size_t i, ini = 0;

	tb_suelta(t);
	tb_nuevo(t);
	t->n = 0;
	for (i = 0; i <= n; i++) {
		if (i == n || s[i] == '\n' || s[i] == '\r') {
			tb_linea *l;
			int k = (int)(i - ini);

			if (!lineas_cabe(t, t->n + 1))
				return;
			l = &t->ln[t->n];
			memset(l, 0, sizeof *l);
			if (!linea_cabe(t, l, k))
				return;
			memcpy(l->t, s + ini, (size_t)k);
			l->t[k] = 0;
			l->n = k;
			t->n++;
			if (i < n && s[i] == '\r' && i + 1 < n && s[i + 1] == '\n')
				i++;
			ini = i + 1;
		}
	}
	if (!t->n) {
		lineas_cabe(t, 1);
		memset(&t->ln[0], 0, sizeof t->ln[0]);
		linea_cabe(t, &t->ln[0], 0);
		t->ln[0].t[0] = 0;
		t->n = 1;
	}
	t->version++;
}

size_t tb_octetos(const tb_texto *t)
{
	size_t n = 0;
	int i;

	for (i = 0; i < t->n; i++)
		n += (size_t)t->ln[i].n + 1;
	return n;
}

char *tb_saca(const tb_texto *t, const char *salto, size_t *largo)
{
	size_t ls = strlen(salto), n = 0, k = 0;
	char *r;
	int i;

	for (i = 0; i < t->n; i++)
		n += (size_t)t->ln[i].n + (i + 1 < t->n ? ls : 0);
	r = malloc(n + 1);
	if (!r)
		return NULL;
	for (i = 0; i < t->n; i++) {
		memcpy(r + k, t->ln[i].t, (size_t)t->ln[i].n);
		k += (size_t)t->ln[i].n;
		if (i + 1 < t->n) {
			memcpy(r + k, salto, ls);
			k += ls;
		}
	}
	r[k] = 0;
	if (largo)
		*largo = k;
	return r;
}

int tb_compara(tb_pos a, tb_pos b)
{
	if (a.l != b.l)
		return a.l < b.l ? -1 : 1;
	return a.c < b.c ? -1 : a.c > b.c;
}

int tb_eleccion(const tb_texto *t, tb_pos *a, tb_pos *b)
{
	if (!tb_compara(t->cur, t->ancla))
		return 0;
	if (tb_compara(t->cur, t->ancla) < 0) {
		*a = t->cur;
		*b = t->ancla;
	} else {
		*a = t->ancla;
		*b = t->cur;
	}
	return 1;
}

char *tb_trozo(const tb_texto *t, tb_pos a, tb_pos b)
{
	size_t n = 0, k = 0;
	char *r;
	int i;

	if (tb_compara(a, b) > 0) {
		tb_pos x = a;

		a = b;
		b = x;
	}
	for (i = a.l; i <= b.l && i < t->n; i++) {
		int c0 = i == a.l ? a.c : 0, c1 = i == b.l ? b.c : t->ln[i].n;

		n += (size_t)(c1 - c0) + (i < b.l ? 1 : 0);
	}
	r = malloc(n + 1);
	if (!r)
		return NULL;
	for (i = a.l; i <= b.l && i < t->n; i++) {
		int c0 = i == a.l ? a.c : 0, c1 = i == b.l ? b.c : t->ln[i].n;

		memcpy(r + k, t->ln[i].t + c0, (size_t)(c1 - c0));
		k += (size_t)(c1 - c0);
		if (i < b.l)
			r[k++] = '\n';
	}
	r[k] = 0;
	return r;
}

/* ---- lo de dentro (sin deshacer) ---- */
static void crudo_quita(tb_texto *t, tb_pos a, tb_pos b)
{
	tb_linea *la = &t->ln[a.l], *lb = &t->ln[b.l];
	int resto = lb->n - b.c, i;

	if (!linea_cabe(t, la, a.c + resto))
		return;
	memmove(la->t + a.c, lb->t + b.c, (size_t)resto);
	la->n = a.c + resto;
	la->t[la->n] = 0;
	if (b.l > a.l) {
		for (i = a.l + 1; i <= b.l; i++)
			free(t->ln[i].t);
		memmove(&t->ln[a.l + 1], &t->ln[b.l + 1], (size_t)(t->n - b.l - 1) * sizeof t->ln[0]);
		t->n -= b.l - a.l;
	}
	sucia_desde(t, a.l);
}

static tb_pos crudo_inserta(tb_texto *t, tb_pos p, const char *s, size_t n)
{
	size_t i;
	int saltos = 0;
	tb_pos fin = p;

	for (i = 0; i < n; i++)
		saltos += s[i] == '\n';
	if (!saltos) {
		tb_linea *l = &t->ln[p.l];

		if (!linea_cabe(t, l, l->n + (int)n))
			return p;
		memmove(l->t + p.c + n, l->t + p.c, (size_t)(l->n - p.c));
		memcpy(l->t + p.c, s, n);
		l->n += (int)n;
		l->t[l->n] = 0;
		fin.c = p.c + (int)n;
	} else {
		/* la línea se parte: lo de detrás del cursor va a la última nueva */
		tb_linea *l = &t->ln[p.l];
		int resto = l->n - p.c, k;
		char *cola = malloc((size_t)resto + 1);
		size_t ini = 0;

		if (!cola || !lineas_cabe(t, t->n + saltos)) {
			free(cola);
			t->mal = 1;
			return p;
		}
		l = &t->ln[p.l];
		memcpy(cola, l->t + p.c, (size_t)resto);
		memmove(&t->ln[p.l + 1 + saltos], &t->ln[p.l + 1], (size_t)(t->n - p.l - 1) * sizeof t->ln[0]);
		t->n += saltos;
		l->n = p.c;
		k = p.l;
		for (i = 0; i <= n; i++) {
			if (i == n || s[i] == '\n') {
				tb_linea *d = &t->ln[k];
				int m = (int)(i - ini);

				if (k > p.l) {
					memset(d, 0, sizeof *d);
					d->n = 0;
				}
				if (!linea_cabe(t, d, d->n + m + (i == n ? resto : 0)))
					break;
				memcpy(d->t + d->n, s + ini, (size_t)m);
				d->n += m;
				if (i == n) {
					fin.l = k;
					fin.c = d->n;
					memcpy(d->t + d->n, cola, (size_t)resto);
					d->n += resto;
				}
				d->t[d->n] = 0;
				k++;
				ini = i + 1;
			}
		}
		free(cola);
	}
	sucia_desde(t, p.l);
	return fin;
}

/* ---- lo hecho ---- */
static tb_cambio *nuevo_cambio(tb_texto *t)
{
	suelta_hz(t, t->n_hz);
	t->n_rehacer = 0;
	if (t->n_hz >= MAX_DESHACER) {
		/* los más viejos, fuera */
		int k = MAX_DESHACER / 4, i;

		for (i = 0; i < k; i++) {
			free(t->hz[i].quitado);
			free(t->hz[i].puesto);
		}
		memmove(&t->hz[0], &t->hz[k], (size_t)(t->n_hz - k) * sizeof t->hz[0]);
		t->n_hz -= k;
	}
	if (t->n_hz >= t->cabe_hz) {
		int c = t->cabe_hz ? t->cabe_hz * 2 : 64;
		tb_cambio *x = realloc(t->hz, (size_t)c * sizeof *x);

		if (!x) {
			t->mal = 1;
			return NULL;
		}
		memset(x + t->cabe_hz, 0, (size_t)(c - t->cabe_hz) * sizeof *x);
		t->hz = x;
		t->cabe_hz = c;
	}
	memset(&t->hz[t->n_hz], 0, sizeof t->hz[0]);
	t->hz[t->n_hz].grupo = t->grupo;
	t->hz[t->n_hz].cur_antes = t->cur;
	return &t->hz[t->n_hz++];
}

void tb_corta(tb_texto *t)
{
	t->grupo++;
	t->juntar = 0;
}

void tb_quita(tb_texto *t, tb_pos a, tb_pos b)
{
	tb_cambio *c;

	if (tb_compara(a, b) > 0) {
		tb_pos x = a;

		a = b;
		b = x;
	}
	if (!tb_compara(a, b))
		return;
	c = nuevo_cambio(t);
	if (c) {
		c->en = a;
		c->quitado = tb_trozo(t, a, b);
	}
	crudo_quita(t, a, b);
	t->juntar = 0;
}

tb_pos tb_inserta(tb_texto *t, tb_pos p, const char *s, size_t n)
{
	tb_pos fin;

	if (!n)
		return p;
	/* (una letra detrás de la anterior: al mismo cambio) */
	if (t->juntar && t->n_hz > 0 && !t->n_rehacer && t->hz[t->n_hz - 1].puesto && !t->hz[t->n_hz - 1].quitado && n < 8 && !memchr(s, '\n', n)) {
		tb_cambio *c = &t->hz[t->n_hz - 1];
		size_t k = strlen(c->puesto);
		tb_pos e = c->en;

		e.c += (int)k;
		if (e.l == p.l && e.c == p.c && !strchr(c->puesto, '\n')) {
			char *x = realloc(c->puesto, k + n + 1);

			if (x) {
				memcpy(x + k, s, n);
				x[k + n] = 0;
				c->puesto = x;
				return crudo_inserta(t, p, s, n);
			}
		}
	}
	{
		tb_cambio *c = nuevo_cambio(t);

		if (c) {
			c->en = p;
			c->puesto = malloc(n + 1);
			if (c->puesto) {
				memcpy(c->puesto, s, n);
				c->puesto[n] = 0;
			}
		}
	}
	fin = crudo_inserta(t, p, s, n);
	t->juntar = n < 8 && !memchr(s, '\n', n);
	return fin;
}

void tb_escribe(tb_texto *t, const char *s, size_t n)
{
	tb_pos a, b;

	if (tb_eleccion(t, &a, &b)) {
		tb_corta(t);
		tb_quita(t, a, b);
		t->cur = t->ancla = a;
	}
	if (s && n) {
		/* (un espacio o un signo corta el grupo: se deshace por palabras) */
		if (n == 1 && (s[0] == ' ' || s[0] == '\t'))
			tb_corta(t);
		t->cur = tb_inserta(t, t->cur, s, n);
	}
	t->ancla = t->cur;
}

static tb_pos fin_de(const char *s, tb_pos p)
{
	for (; *s; s++)
		if (*s == '\n') {
			p.l++;
			p.c = 0;
		} else
			p.c++;
	return p;
}

int tb_deshace(tb_texto *t)
{
	uint32_t g;

	if (!t->n_hz)
		return 0;
	g = t->hz[t->n_hz - 1].grupo;
	while (t->n_hz > 0 && t->hz[t->n_hz - 1].grupo == g) {
		tb_cambio *c = &t->hz[--t->n_hz];

		if (c->puesto)
			crudo_quita(t, c->en, fin_de(c->puesto, c->en));
		if (c->quitado)
			crudo_inserta(t, c->en, c->quitado, strlen(c->quitado));
		t->cur = t->ancla = c->cur_antes;
		t->n_rehacer++;
	}
	t->juntar = 0;
	t->grupo++;
	if (t->cur.l >= t->n)
		t->cur.l = t->n - 1;
	if (t->cur.c > t->ln[t->cur.l].n)
		t->cur.c = t->ln[t->cur.l].n;
	t->ancla = t->cur;
	return 1;
}

int tb_rehace(tb_texto *t)
{
	uint32_t g;

	if (!t->n_rehacer)
		return 0;
	g = t->hz[t->n_hz].grupo;
	while (t->n_rehacer > 0 && t->hz[t->n_hz].grupo == g) {
		tb_cambio *c = &t->hz[t->n_hz++];
		tb_pos p = c->en;

		t->n_rehacer--;
		if (c->quitado)
			crudo_quita(t, p, fin_de(c->quitado, p));
		if (c->puesto)
			p = crudo_inserta(t, p, c->puesto, strlen(c->puesto));
		t->cur = t->ancla = p;
	}
	t->juntar = 0;
	t->grupo++;
	return 1;
}

int tb_se_deshace(const tb_texto *t)
{
	return t->n_hz > 0;
}

int tb_se_rehace(const tb_texto *t)
{
	return t->n_rehacer > 0;
}

/* ---- moverse ---- */
int tb_sig(const tb_texto *t, int l, int c)
{
	const char *s = t->ln[l].t;
	int n = t->ln[l].n;

	if (c >= n)
		return n;
	c++;
	while (c < n && ((unsigned char)s[c] & 0xC0) == 0x80)
		c++;
	return c;
}

int tb_ant(const tb_texto *t, int l, int c)
{
	const char *s = t->ln[l].t;

	if (c <= 0)
		return 0;
	c--;
	while (c > 0 && ((unsigned char)s[c] & 0xC0) == 0x80)
		c--;
	return c;
}

int tb_letras(const char *s, int n)
{
	int k = 0, i;

	for (i = 0; i < n; i++)
		k += ((unsigned char)s[i] & 0xC0) != 0x80;
	return k;
}

int tb_octeto_de(const char *s, int n, int letra)
{
	int i, k = 0;

	for (i = 0; i < n; i++) {
		if (((unsigned char)s[i] & 0xC0) != 0x80) {
			if (k == letra)
				return i;
			k++;
		}
	}
	return n;
}

int tb_es_de_palabra(uint32_t c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0xC0;
}

static uint32_t letra_en(const char *s, int n, int c)
{
	unsigned char b;
	uint32_t r;
	int k, i;

	if (c >= n)
		return 0;
	b = (unsigned char)s[c];
	if (b < 0x80)
		return b;
	k = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1;
	r = b & (0x3F >> k);
	for (i = 1; i <= k && c + i < n; i++)
		r = r << 6 | ((unsigned char)s[c + i] & 0x3F);
	return r;
}

tb_pos tb_palabra_sig(const tb_texto *t, tb_pos p)
{
	const tb_linea *l = &t->ln[p.l];

	if (p.c >= l->n) {
		if (p.l + 1 < t->n) {
			p.l++;
			p.c = 0;
		}
		return p;
	}
	while (p.c < l->n && tb_es_de_palabra(letra_en(l->t, l->n, p.c)))
		p.c = tb_sig(t, p.l, p.c);
	while (p.c < l->n && !tb_es_de_palabra(letra_en(l->t, l->n, p.c)))
		p.c = tb_sig(t, p.l, p.c);
	return p;
}

tb_pos tb_palabra_ant(const tb_texto *t, tb_pos p)
{
	const tb_linea *l;

	if (p.c == 0) {
		if (p.l > 0) {
			p.l--;
			p.c = t->ln[p.l].n;
		}
		return p;
	}
	l = &t->ln[p.l];
	while (p.c > 0 && !tb_es_de_palabra(letra_en(l->t, l->n, tb_ant(t, p.l, p.c))))
		p.c = tb_ant(t, p.l, p.c);
	while (p.c > 0 && tb_es_de_palabra(letra_en(l->t, l->n, tb_ant(t, p.l, p.c))))
		p.c = tb_ant(t, p.l, p.c);
	return p;
}
