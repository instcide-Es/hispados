/* podcast.c - el Reproductor de Hispa-64: los podcasts. Suscribirse a un
 * RSS (su dirección), bajarlo con CURL (red.c) y leer sus episodios (el
 * título, la fecha, la duración de «itunes:duration» y el sonido de
 * «enclosure»); escucharlos en directo (radio.c, sin esperar a bajarlos) o
 * bajarlos a $HOME/Podcasts/<podcast>/ y tocarlos con el motor (entonces
 * se puede ir adelante y atrás); y los escuchados, apuntados.
 * Lo guardado en $HOME/.config/reproductor/: podcasts.txt («dirección<TAB>
 * título»), pod-XXXXXXXX.xml (el último RSS de cada uno) y escuchados.txt
 * (la dirección del sonido de cada episodio escuchado).
 * El RSS se lee a mano (lo que hace falta de él, con las entidades y
 * CDATA): es pequeño y viene de fuera, así que con topes.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "rp_interno.h"
#include "red.h"

#define MAX_POD 100
#define MAX_EPI 400

typedef struct {
	char titulo[200], url[1024], fecha[24];
	u32 seg;
	int oido;
	int desc;			/* bajándose: su descarga (o -1) */
} episodio;

typedef struct {
	char url[1024], titulo[160];
	episodio *e;
	int n;
	int desc;			/* el RSS bajándose (o -1) */
	int estado;			/* 0 listo, 1 bajando, -1 error */
	char msj[160];
} podcast;

static podcast P[MAX_POD];
static int n_pod, cambios_pod;
static char **oidos;
static int n_oidos;
static int sonando_p = -1, sonando_e = -1;

static u32 hash(const char *s)
{
	u32 h = 2166136261u;

	while (*s)
		h = (h ^ (u8)*s++) * 16777619u;
	return h;
}

static void ruta_xml(int p, char *d, int cabe)
{
	fmt(d, cabe, "%spod-%08X.xml", carpeta_rp(), hash(P[p].url));
}

static void guarda_lista(void)
{
	char r[MAX_RUTA], r2[MAX_RUTA + 8], t[1300];
	so_archivo *a;
	int i;

	fmt(r, sizeof r, "%spodcasts.txt", carpeta_rp());
	fmt(r2, sizeof r2, "%s.nuevo", r);
	a = so_crea(r2);
	if (!a)
		return;
	for (i = 0; i < n_pod; i++) {
		fmt(t, sizeof t, "%s\t%s\n", P[i].url, P[i].titulo);
		so_escribe(a, t, (u32)strlen(t));
	}
	so_cierra(a);
	rename(r2, r);
}

static int oido(const char *url)
{
	int i;

	for (i = 0; i < n_oidos; i++)
		if (!strcmp(oidos[i], url))
			return 1;
	return 0;
}

static void guarda_oidos(void)
{
	char r[MAX_RUTA], r2[MAX_RUTA + 8];
	so_archivo *a;
	int i;

	fmt(r, sizeof r, "%sescuchados.txt", carpeta_rp());
	fmt(r2, sizeof r2, "%s.nuevo", r);
	a = so_crea(r2);
	if (!a)
		return;
	for (i = 0; i < n_oidos; i++) {
		so_escribe(a, oidos[i], (u32)strlen(oidos[i]));
		so_escribe(a, "\n", 1);
	}
	so_cierra(a);
	rename(r2, r);
}

static void pon_oido(const char *url, int si)
{
	int i;

	for (i = 0; i < n_oidos; i++)
		if (!strcmp(oidos[i], url)) {
			if (!si) {
				so_suelta(oidos[i]);
				oidos[i] = oidos[--n_oidos];
			}
			guarda_oidos();
			return;
		}
	if (si) {
		char **o = so_repide(oidos, (size_t)(n_oidos + 1) * sizeof *o);
		size_t l = strlen(url) + 1;

		if (!o)
			return;
		oidos = o;
		oidos[n_oidos] = so_pide(l);
		if (!oidos[n_oidos])
			return;
		memcpy(oidos[n_oidos++], url, l);
		guarda_oidos();
	}
}

/* ---- leer el RSS ---- */
/* el texto de dentro de una etiqueta, sin CDATA y con las entidades */
static void limpia(const char *s, int n, char *d, int cabe)
{
	int k = 0, i = 0;

	while (i < n && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t'))
		i++;
	if (n - i >= 9 && !strncmp(s + i, "<![CDATA[", 9)) {
		const char *f;

		i += 9;
		f = strstr(s + i, "]]>");
		if (f && f - s < n)
			n = (int)(f - s);
		while (i < n && k + 1 < cabe)
			d[k++] = s[i++];
		d[k] = 0;
		goto quita_espacios;
	}
	while (i < n && k + 4 < cabe) {
		if (s[i] == '&') {
			const char *e = s + i;
			u32 u = 0;
			int l = 0;

			if (!strncmp(e, "&amp;", 5)) u = '&', l = 5;
			else if (!strncmp(e, "&lt;", 4)) u = '<', l = 4;
			else if (!strncmp(e, "&gt;", 4)) u = '>', l = 4;
			else if (!strncmp(e, "&quot;", 6)) u = '"', l = 6;
			else if (!strncmp(e, "&apos;", 6)) u = '\'', l = 6;
			else if (e[1] == '#') {
				int j = 2, hx = e[2] == 'x' || e[2] == 'X';

				if (hx)
					j++;
				for (; i + j < n && e[j] != ';' && j < 10; j++)
					u = hx ? u * 16 + (u32)(e[j] <= '9' ? e[j] - '0' : (e[j] | 32) - 'a' + 10) : u * 10 + (u32)(e[j] - '0');
				if (e[j] == ';')
					l = j + 1;
			}
			if (l && u && u < 0x110000) {
				k += utf8_pon(u, d + k);
				i += l;
				continue;
			}
		}
		if (s[i] == '<') {	/* (lo de HTML dentro del título: fuera) */
			while (i < n && s[i] != '>')
				i++;
			i++;
			continue;
		}
		d[k++] = s[i] == '\n' || s[i] == '\r' || s[i] == '\t' ? ' ' : s[i];
		i++;
	}
	d[k] = 0;
quita_espacios:
	while (k > 0 && (d[k - 1] == ' ' || d[k - 1] == '\n' || d[k - 1] == '\r'))
		d[--k] = 0;
}

/* <etiqueta ...>texto</etiqueta> dentro de [a, b): el texto */
static int etiqueta(const char *a, const char *b, const char *nombre, char *d, int cabe)
{
	char ab[64], ci[64];
	const char *p = a, *f, *c;
	int ln;

	fmt(ab, sizeof ab, "<%s", nombre);
	fmt(ci, sizeof ci, "</%s>", nombre);
	ln = (int)strlen(ab);
	while ((p = strstr(p, ab)) && p < b) {
		if (p[ln] == '>' || p[ln] == ' ' || p[ln] == '\t' || p[ln] == '\n' || p[ln] == '\r' || p[ln] == '/') {
			f = strchr(p, '>');
			if (!f || f >= b)
				return 0;
			if (f[-1] == '/')
				return 0;
			c = strstr(f + 1, ci);
			if (!c || c > b)
				return 0;
			limpia(f + 1, (int)(c - f - 1), d, cabe);
			return 1;
		}
		p += ln;
	}
	return 0;
}

/* un atributo de la primera <etiqueta> dentro de [a, b) */
static int atributo(const char *a, const char *b, const char *nombre, const char *atr, char *d, int cabe)
{
	char ab[64], at[64];
	const char *p = a, *f, *q;

	fmt(ab, sizeof ab, "<%s ", nombre);
	fmt(at, sizeof at, " %s=", atr);
	p = strstr(p, ab);
	if (!p || p >= b)
		return 0;
	f = strchr(p, '>');
	if (!f || f > b)
		return 0;
	q = strstr(p, at);
	if (!q || q > f) {
		fmt(at, sizeof at, "\n%s=", atr);
		q = strstr(p, at);
		if (!q || q > f)
			return 0;
	}
	q += strlen(at);
	if (*q == '"' || *q == '\'') {
		char c = *q++;
		const char *e = strchr(q, c);

		if (!e || e > f)
			return 0;
		limpia(q, (int)(e - q), d, cabe);
		return 1;
	}
	return 0;
}

static u32 duracion_de(const char *t)
{
	u32 v = 0, partes = 0;

	if (!t[0])
		return 0;
	for (; *t; t++) {
		if (*t >= '0' && *t <= '9')
			partes = partes * 10 + (u32)(*t - '0');
		else if (*t == ':') {
			v = v * 60 + partes;
			partes = 0;
		} else
			break;
	}
	return v * 60 + partes;
}

/* «Mon, 30 Nov 2026 10:00:00 +0000» -> «30/11/2026» */
static void fecha_de(const char *t, char *d, int cabe)
{
	static const char *const meses[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	int dia = 0, mes = 0, ano = 0, i;
	const char *p = strchr(t, ',');

	p = p ? p + 1 : t;
	while (*p == ' ')
		p++;
	dia = a_entero(p);
	while (*p && *p != ' ')
		p++;
	while (*p == ' ')
		p++;
	for (i = 0; i < 12; i++)
		if (!strncmp(p, meses[i], 3))
			mes = i + 1;
	while (*p && *p != ' ')
		p++;
	ano = a_entero(p);
	if (dia && mes && ano)
		fmt(d, cabe, "%02d/%02d/%d", dia, mes, ano);
	else
		copia(d, cabe, t);
}

static int lee_rss(int p, const char *x)
{
	const char *it, *primero = strstr(x, "<item"), *fin;
	podcast *q = &P[p];
	char t[200];

	if (!strstr(x, "<rss") && !strstr(x, "<channel")) {
		copia(q->msj, sizeof q->msj, "No es un RSS de podcast");
		return -1;
	}
	if (etiqueta(x, primero ? primero : x + strlen(x), "title", t, sizeof t) && t[0])
		copia(q->titulo, sizeof q->titulo, t);
	so_suelta(q->e);
	q->e = NULL;
	q->n = 0;
	for (it = primero; it && q->n < MAX_EPI; it = strstr(fin, "<item")) {
		episodio e;
		char dur[32] = "", fe[64] = "";

		fin = strstr(it, "</item>");
		if (!fin)
			break;
		memset(&e, 0, sizeof e);
		e.desc = -1;
		etiqueta(it, fin, "title", e.titulo, sizeof e.titulo);
		if (!atributo(it, fin, "enclosure", "url", e.url, sizeof e.url))
			continue;
		etiqueta(it, fin, "pubDate", fe, sizeof fe);
		fecha_de(fe, e.fecha, sizeof e.fecha);
		etiqueta(it, fin, "itunes:duration", dur, sizeof dur);
		e.seg = duracion_de(dur);
		e.oido = oido(e.url);
		if (!(q->n % 32)) {
			episodio *n = so_repide(q->e, (size_t)(q->n + 32) * sizeof *n);

			if (!n)
				break;
			q->e = n;
		}
		q->e[q->n++] = e;
	}
	fmt(q->msj, sizeof q->msj, "%d episodios", q->n);
	return 0;
}

void pod_lee(void)
{
	char r[MAX_RUTA], *t, *p;
	u32 n;
	int i;

	fmt(r, sizeof r, "%sescuchados.txt", carpeta_rp());
	t = (char *)so_lee_todo(r, &n, 4u * 1024 * 1024);
	for (p = t; p && *p; ) {
		char *f = strchr(p, '\n');

		if (f)
			*f = 0;
		if (*p)
			pon_oido(p, 1);
		p = f ? f + 1 : NULL;
	}
	so_suelta(t);
	fmt(r, sizeof r, "%spodcasts.txt", carpeta_rp());
	t = (char *)so_lee_todo(r, &n, 1024 * 1024);
	for (p = t; p && *p && n_pod < MAX_POD; ) {
		char *f = strchr(p, '\n'), *tab;

		if (f)
			*f = 0;
		tab = strchr(p, '\t');
		if (tab)
			*tab = 0;
		if (!strncmp(p, "http", 4)) {
			memset(&P[n_pod], 0, sizeof P[0]);
			copia(P[n_pod].url, sizeof P[n_pod].url, p);
			copia(P[n_pod].titulo, sizeof P[n_pod].titulo, tab ? tab + 1 : p);
			P[n_pod].desc = -1;
			n_pod++;
		}
		p = f ? f + 1 : NULL;
	}
	so_suelta(t);
	for (i = 0; i < n_pod; i++) {
		char *x;

		ruta_xml(i, r, sizeof r);
		x = (char *)so_lee_todo(r, &n, 16u * 1024 * 1024);
		if (x) {
			lee_rss(i, x);
			so_suelta(x);
		}
	}
	cambios_pod++;
}

int rpx_pod_n(void) { return n_pod; }
int rpx_pod_cambios(void) { return cambios_pod; }

void rpx_pod_nombre(int p, char *d, int cabe)
{
	if (p >= 0 && p < n_pod)
		copia(d, cabe, P[p].titulo);
}

void rpx_pod_actualiza(int p)
{
	int i;

	for (i = 0; i < n_pod; i++)
		if ((p < 0 || p == i) && P[i].desc < 0) {
			P[i].desc = desc_empieza(P[i].url, NULL);
			P[i].estado = P[i].desc < 0 ? -1 : 1;
			copia(P[i].msj, sizeof P[i].msj, P[i].desc < 0 ? "No se puede lanzar CURL" : "Bajando el RSS…");
		}
	cambios_pod++;
}

int rpx_pod_suscribe(const char *url)
{
	int i;

	if (strncmp(url, "http://", 7) && strncmp(url, "https://", 8))
		return -1;
	for (i = 0; i < n_pod; i++)
		if (!strcmp(P[i].url, url)) {
			rpx_pod_actualiza(i);
			return i;
		}
	if (n_pod >= MAX_POD)
		return -1;
	memset(&P[n_pod], 0, sizeof P[0]);
	copia(P[n_pod].url, sizeof P[n_pod].url, url);
	copia(P[n_pod].titulo, sizeof P[n_pod].titulo, url);
	P[n_pod].desc = -1;
	n_pod++;
	guarda_lista();
	rpx_pod_actualiza(n_pod - 1);
	return n_pod - 1;
}

void rpx_pod_quita(int p)
{
	int e;
	char r[MAX_RUTA];

	if (p < 0 || p >= n_pod)
		return;
	if (P[p].desc >= 0)
		desc_suelta(P[p].desc);
	for (e = 0; e < P[p].n; e++)
		if (P[p].e[e].desc >= 0)
			desc_suelta(P[p].e[e].desc);
	ruta_xml(p, r, sizeof r);
	so_borra(r);
	so_suelta(P[p].e);
	memmove(&P[p], &P[p + 1], (size_t)(n_pod - p - 1) * sizeof P[0]);
	n_pod--;
	if (sonando_p == p)
		sonando_p = -1;
	else if (sonando_p > p)
		sonando_p--;
	guarda_lista();
	cambios_pod++;
}

int rpx_pod_estado(int p, char *msj, int cabe)
{
	if (p < 0 || p >= n_pod)
		return -1;
	if (msj)
		copia(msj, cabe, P[p].msj);
	return P[p].estado;
}

int rpx_pod_episodios(int p) { return p >= 0 && p < n_pod ? P[p].n : 0; }

/* $HOME/Podcasts/<podcast>/<archivo>: sin lo que no vale en un nombre */
static void ruta_bajado(int p, int e, char *d, int cabe, int haz)
{
	const char *h = getenv("REPRO_PODCASTS"), *u = P[p].e[e].url, *b, *q;
	char nombre[200], carp[200], base[MAX_RUTA];
	int i, k = 0;

	if (h && h[0])
		copia(base, sizeof base, h);
	else {
		h = getenv("HOME");
		fmt(base, sizeof base, "%s/Podcasts", h && h[0] ? h : "/tmp");
	}
	for (i = 0; P[p].titulo[i] && k < 60; i++) {
		char c = P[p].titulo[i];

		carp[k++] = c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ? '_' : c;
	}
	carp[k] = 0;
	if (!k)
		copia(carp, sizeof carp, "podcast");
	q = strchr(u, '?');
	if (!q)
		q = u + strlen(u);
	for (b = q; b > u && b[-1] != '/'; b--)
		;
	k = 0;
	for (; b < q && k < 120; b++)
		nombre[k++] = *b == '%' || *b == ':' ? '_' : *b;
	nombre[k] = 0;
	if (!k || !strchr(nombre, '.'))
		fmt(nombre, sizeof nombre, "episodio-%08X.mp3", hash(u));
	if (haz) {
		so_haz_carpeta(base);
		fmt(d, cabe, "%s/%s", base, carp);
		so_haz_carpeta(d);
	}
	fmt(d, cabe, "%s/%s/%s", base, carp, nombre);
}

void rpx_pod_episodio(int p, int e, char *t, int ct, char *f, int cf, uint32_t *s, int *o, int *b)
{
	char r[MAX_RUTA];
	episodio *x;

	if (p < 0 || p >= n_pod || e < 0 || e >= P[p].n)
		return;
	x = &P[p].e[e];
	if (t)
		copia(t, ct, x->titulo[0] ? x->titulo : base_de(x->url));
	if (f)
		copia(f, cf, x->fecha);
	if (s)
		*s = x->seg;
	if (o)
		*o = x->oido;
	if (b) {
		ruta_bajado(p, e, r, sizeof r, 0);
		*b = so_existe(r, NULL);
	}
}

int rpx_pod_escucha(int p, int e)
{
	char r[MAX_RUTA];
	int i;

	if (p < 0 || p >= n_pod || e < 0 || e >= P[p].n)
		return -1;
	P[p].e[e].oido = 1;
	pon_oido(P[p].e[e].url, 1);
	cambios_pod++;
	ruta_bajado(p, e, r, sizeof r, 0);
	if (so_existe(r, NULL)) {
		/* el bajado: al final de la lista, con su título, y a sonar */
		origen o;

		origen_de_ruta(&o, r);
		i = lista_anade(&L, &o, P[p].e[e].titulo);
		if (i < 0)
			return -1;
		copia(L.c[i].artista, sizeof L.c[i].artista, P[p].titulo);
		L.c[i].duracion = P[p].e[e].seg;
		rpx_toca(i);
		return 0;
	}
	sonando_p = p;
	sonando_e = e;
	return rpx_radio_toca_url(P[p].e[e].url, P[p].e[e].titulo, RPX_F_PODCAST);
}

int rpx_pod_descarga(int p, int e)
{
	char r[MAX_RUTA];

	if (p < 0 || p >= n_pod || e < 0 || e >= P[p].n || P[p].e[e].desc >= 0)
		return -1;
	ruta_bajado(p, e, r, sizeof r, 1);
	P[p].e[e].desc = desc_empieza(P[p].e[e].url, r);
	cambios_pod++;
	return P[p].e[e].desc < 0 ? -1 : 0;
}

int rpx_pod_bajando(int p, int e, uint32_t *oct)
{
	unsigned long long o = 0;

	if (p < 0 || p >= n_pod || e < 0 || e >= P[p].n || P[p].e[e].desc < 0)
		return 0;
	desc_estado(P[p].e[e].desc, &o);
	if (oct)
		*oct = (uint32_t)(o > 0xFFFFFFFFu ? 0xFFFFFFFFu : o);
	return 1;
}

void rpx_pod_marca(int p, int e, int si)
{
	if (p < 0 || p >= n_pod || e < 0 || e >= P[p].n)
		return;
	P[p].e[e].oido = si;
	pon_oido(P[p].e[e].url, si);
	cambios_pod++;
}

void pod_al_acabar_flujo(void)
{
	sonando_p = sonando_e = -1;
	cambios_pod++;
}

int pod_ciclo(void)
{
	int i, e, c = 0;

	for (i = 0; i < n_pod; i++) {
		if (P[i].desc >= 0) {
			int st = desc_estado(P[i].desc, NULL);

			if (st == 1) {
				unsigned int n;
				char *x = (char *)desc_toma(P[i].desc, &n);

				if (x && lee_rss(i, x) == 0) {
					char r[MAX_RUTA];
					so_archivo *a;

					ruta_xml(i, r, sizeof r);
					a = so_crea(r);
					if (a) {
						so_escribe(a, x, n);
						so_cierra(a);
					}
					P[i].estado = 0;
					guarda_lista();
				} else
					P[i].estado = -1;
				free(x);
			} else if (st < 0) {
				P[i].estado = -1;
				copia(P[i].msj, sizeof P[i].msj, "No se ha podido bajar el RSS");
			}
			if (st != 0) {
				desc_suelta(P[i].desc);
				P[i].desc = -1;
				c = 1;
			}
		}
		for (e = 0; e < P[i].n; e++)
			if (P[i].e[e].desc >= 0) {
				int st = desc_estado(P[i].e[e].desc, NULL);

				if (st != 0) {
					if (st < 0)
						error_pon("No se ha podido bajar «%s»", P[i].e[e].titulo);
					desc_suelta(P[i].e[e].desc);
					P[i].e[e].desc = -1;
					c = 1;
				} else
					c = 1;		/* (para ver lo que lleva) */
			}
	}
	if (c)
		cambios_pod++;
	return c;
}
