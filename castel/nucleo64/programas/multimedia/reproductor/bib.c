/* bib.c - el Reproductor de Hispa-64: la biblioteca de música por discos.
 * Mira la carpeta de la música (y sus carpetas, de a poco: unas cuantas
 * canciones en cada vuelta del bucle, sin parar la ventana) y junta las
 * canciones por disco: el «álbum» de sus etiquetas con su artista, o, sin
 * etiquetas, la carpeta. La carátula de cada disco, cuando se pide: la de
 * la carpeta (FOLDER.JPG, COVER.JPG, FRONT.JPG, ALBUM.JPG, y en PNG o WebP)
 * o la que lleva dentro su primera canción.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "rp_interno.h"

#define MAX_DISCOS 4000
#define MAX_CARP 2048

typedef struct {
	char titulo[128], artista[128], carpeta[MAX_RUTA];
	char **rutas;
	int n;
	u32 seg;
	u8 *car;			/* la carátula (la imagen tal cual) */
	u32 n_car;
	int car_mirada;
} disco;

static disco *D;
static int n_d, cabe_d, cambios_b;
static char *pend[MAX_CARP];		/* las carpetas por mirar */
static int n_pend;
static char raiz[MAX_RUTA];
static void *carp;			/* la que se está mirando */
static char carp_ruta[MAX_RUTA];

static void suelta_todo(void)
{
	int i, j;

	for (i = 0; i < n_d; i++) {
		for (j = 0; j < D[i].n; j++)
			so_suelta(D[i].rutas[j]);
		so_suelta(D[i].rutas);
		so_suelta(D[i].car);
	}
	n_d = 0;
	for (i = 0; i < n_pend; i++)
		so_suelta(pend[i]);
	n_pend = 0;
	if (carp)
		so_cierra_carpeta(carp);
	carp = NULL;
}

static void apunta(const char *r)
{
	size_t l = strlen(r) + 1;

	if (n_pend >= MAX_CARP || !(pend[n_pend] = so_pide(l)))
		return;
	memcpy(pend[n_pend++], r, l);
}

void rpx_bib_mira(const char *c)
{
	suelta_todo();
	if (c && c[0])
		copia(raiz, sizeof raiz, c);
	else
		so_carpeta_musica(raiz, sizeof raiz);
	apunta(raiz);
	cambios_b++;
}

const char *rpx_bib_carpeta(void) { return raiz; }
int rpx_bib_trabajando(void) { return n_pend > 0 || carp != NULL; }
int rpx_bib_n(void) { return n_d; }
int rpx_bib_cambios(void) { return cambios_b; }

static disco *disco_de(const char *titulo, const char *artista, const char *carpeta)
{
	int i;

	for (i = 0; i < n_d; i++) {
		if (titulo[0] && !compara_llano(D[i].titulo, titulo) && (!compara_llano(D[i].artista, artista) || !artista[0] || !D[i].artista[0]))
			return &D[i];
		if (!titulo[0] && !D[i].titulo[0] && !strcmp(D[i].carpeta, carpeta))
			return &D[i];
	}
	if (n_d >= MAX_DISCOS)
		return NULL;
	if (n_d == cabe_d) {
		int c = cabe_d ? cabe_d * 2 : 64;
		disco *n = so_repide(D, (size_t)c * sizeof *n);

		if (!n)
			return NULL;
		D = n;
		cabe_d = c;
	}
	memset(&D[n_d], 0, sizeof D[0]);
	copia(D[n_d].titulo, sizeof D[n_d].titulo, titulo);
	copia(D[n_d].artista, sizeof D[n_d].artista, artista);
	copia(D[n_d].carpeta, sizeof D[n_d].carpeta, carpeta);
	return &D[n_d++];
}

static void anade_cancion(const char *ruta)
{
	etiquetas e;
	disco *d;
	char c[MAX_RUTA];
	origen o;

	memset(&e, 0, sizeof e);
	etiquetas_lee(ruta, &e, 0);
	carpeta_de(ruta, c, sizeof c);
	{
		int k = (int)strlen(c);

		while (k > 1 && c[k - 1] == '/')	/* (sin la barra de detrás: su nombre es lo último) */
			c[--k] = 0;
	}
	d = disco_de(e.album, e.artista, c);
	etiquetas_suelta(&e);
	if (!d)
		return;
	if (!(d->n % 16)) {
		char **n = so_repide(d->rutas, (size_t)(d->n + 16) * sizeof *n);

		if (!n)
			return;
		d->rutas = n;
	}
	d->rutas[d->n] = so_pide(strlen(ruta) + 1);
	if (!d->rutas[d->n])
		return;
	strcpy(d->rutas[d->n++], ruta);
	origen_de_ruta(&o, ruta);
	d->seg += duracion_rapida(&o);
	cambios_b++;
}

static int por_nombre(const void *a, const void *b)
{
	return compara_llano(*(char *const *)a, *(char *const *)b);
}

static int por_disco(const void *a, const void *b)
{
	const disco *x = a, *y = b;
	int c = compara_llano(x->artista, y->artista);

	return c ? c : compara_llano(x->titulo[0] ? x->titulo : base_de(x->carpeta), y->titulo[0] ? y->titulo : base_de(y->carpeta));
}

int bib_ciclo(u32 presupuesto)
{
	u32 t0 = so_ms();
	int hecho = 0;

	while (so_ms() - t0 < presupuesto || !hecho) {
		so_entrada e;

		hecho = 1;
		if (!carp) {
			if (!n_pend) {
				return 0;
			}
			copia(carp_ruta, sizeof carp_ruta, pend[--n_pend]);
			so_suelta(pend[n_pend]);
			carp = so_abre_carpeta(carp_ruta);
			if (!carp)
				continue;
		}
		if (!so_siguiente(carp, &e)) {
			int i;

			so_cierra_carpeta(carp);
			carp = NULL;
			if (!n_pend) {
				/* acabado: en orden (por artista y disco; dentro, por nombre de archivo) */
				for (i = 0; i < n_d; i++)
					qsort(D[i].rutas, (size_t)D[i].n, sizeof(char *), por_nombre);
				qsort(D, (size_t)n_d, sizeof *D, por_disco);
				cambios_b++;
				reg("biblioteca: %d discos en %s", n_d, raiz);
				return 1;
			}
			continue;
		}
		{
			char r[MAX_RUTA];

			fmt(r, sizeof r, "%s/%s", carp_ruta, e.nombre);
			if (e.carpeta)
				apunta(r);
			else if (dec_ext_vale(r))
				anade_cancion(r);
		}
	}
	return 1;
}

void rpx_bib_disco(int i, char *t, int ct, char *a, int ca, int *n, uint32_t *s)
{
	if (i < 0 || i >= n_d)
		return;
	if (t)
		copia(t, ct, D[i].titulo[0] ? D[i].titulo : base_de(D[i].carpeta));
	if (a)
		copia(a, ca, D[i].artista);
	if (n)
		*n = D[i].n;
	if (s)
		*s = D[i].seg;
}

/* FOLDER.JPG y los demás, en la carpeta (sin mirar mayúsculas) */
u8 *caratula_externa(const char *carpeta, u32 *n)
{
	static const char *const nombres[] = { "folder", "cover", "front", "album", "albumart", "portada", "caratula", NULL };
	static const char *const ext[] = { ".jpg", ".jpeg", ".png", ".webp", NULL };
	void *c = so_abre_carpeta(carpeta);
	so_entrada e;
	u8 *d = NULL;

	if (!c)
		return NULL;
	while (!d && so_siguiente(c, &e)) {
		int i, j;

		if (e.carpeta)
			continue;
		for (i = 0; nombres[i] && !d; i++)
			for (j = 0; ext[j] && !d; j++) {
				char t[64];

				fmt(t, sizeof t, "%s%s", nombres[i], ext[j]);
				if (igual_sin_caja(e.nombre, t)) {
					char r[MAX_RUTA];

					fmt(r, sizeof r, "%s/%s", carpeta, e.nombre);
					d = so_lee_todo(r, n, MAX_CARATULA);
				}
			}
	}
	so_cierra_carpeta(c);
	return d;
}

const uint8_t *rpx_bib_caratula(int i, uint32_t *n)
{
	disco *d;

	if (i < 0 || i >= n_d)
		return NULL;
	d = &D[i];
	if (!d->car_mirada) {
		etiquetas e;
		char c[MAX_RUTA];

		d->car_mirada = 1;
		if (d->n) {
			carpeta_de(d->rutas[0], c, sizeof c);
			d->car = caratula_externa(c, &d->n_car);
			if (!d->car) {
				memset(&e, 0, sizeof e);
				if (etiquetas_lee(d->rutas[0], &e, 1) == 0 && e.caratula) {
					d->car = e.caratula;
					d->n_car = e.caratula_largo;
					e.caratula = NULL;
				}
				etiquetas_suelta(&e);
			}
		}
	}
	*n = d->n_car;
	return d->car;
}

void rpx_bib_toca(int i, int anadir)
{
	int j, primera;

	if (i < 0 || i >= n_d || !D[i].n)
		return;
	if (!anadir)
		rpx_vacia();
	primera = L.n;
	for (j = 0; j < D[i].n; j++)
		lista_anade_archivo(&L, D[i].rutas[j]);
	if (primera < L.n)
		rpx_toca(primera);
}
