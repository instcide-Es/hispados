/* prueba_tapiz.c - (FONDOS) tapiz.c (MINIAT /TAPIZ) en el anfitrión, con
 * ASan y UBSan y las llamadas al núcleo de mentira, para las pruebas de los
 * Fondos de Hispa-DOS (pruebas_fondos.sh):
 *
 *   prueba_tapiz [opciones] RAIZ SALIDA.PPM "ARGUMENTOS"
 *       -pantalla AxB     lo que mide la pantalla (800x600 si no se dice)
 *       -libres MB        la memoria libre que dice el núcleo (64)
 *       -niega            la 172 dice DENEGADO (la visita, otra sesión)
 *       -sinorigen        la 172 con a = 2 (FONDO.ORI) dice DISCO_LLENO
 *   Las rutas («C:\HISPA\X.JPG», «\X.JPG») se buscan en RAIZ (sin la letra,
 *   con «/»). Escribe lo que dice MINIAT, «codigo=N», «origen=RUTA» (la 172
 *   con a = 2) y deja la imagen que recibe la 172 (a = 1) en SALIDA.PPM.
 *   La memoria de stb_image y la de tapiz.c, contada: pasar del tope que
 *   pone tapiz.c es un fallo («fuera del tope»), y también escribir fuera.
 *
 *   prueba_tapiz -fuzz N SEMILLA RAIZ ARCHIVO     N veces ARCHIVO con
 *       octetos cambiados al azar (RAIZ/FUZZ.BIN), sin que nada se rompa
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../miniat.h"

/* ---- la memoria, contada (las direcciones «del programa»: lo pedido) ---- */
static unsigned long long pedido, tope;
static int sin_mem, fuera_tope;		/* (los negados por el tope: tapiz.c y stb_image deben aguantar el NULL) */

static void *fk_malloc(size_t n)
{
	size_t *p;

	if (n > 0x10000000u || (tope && pedido + n + 16 > tope)) {
		sin_mem = 1;
		if (tope && pedido + n + 16 > tope && n <= 0x10000000u)
			fuera_tope++;
		return NULL;
	}
	p = malloc(n + sizeof(size_t));
	if (!p)
		return NULL;
	*p = n;
	pedido += n + 16;
	return p + 1;
}

static void fk_free(void *q)
{
	if (q)
		free((size_t *)q - 1);
}

static void *fk_realloc(void *q, size_t n)
{
	void *r;
	size_t antes;

	if (!q)
		return fk_malloc(n);
	antes = ((size_t *)q)[-1];
	r = fk_malloc(n);
	if (r)
		memcpy(r, q, antes < n ? antes : n);
	fk_free(q);
	return r;
}

#define STBI_MALLOC(n) fk_malloc(n)
#define STBI_REALLOC(p, n) fk_realloc(p, n)
#define STBI_FREE(p) fk_free(p)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 8192
#include "stb_image.h"

/* tapiz.c usa malloc: el contado (lo pone -Dmalloc=prueba_malloc) */
void *prueba_malloc(size_t n)
{
	return fk_malloc(n);
}

unsigned int mt_fin_memoria(void) { return (unsigned int)pedido; }
void mt_tope(unsigned int t) { tope = t; }
void mt_vuelve(unsigned int marca) { if (marca < pedido) pedido = marca; tope = 0; sin_mem = 0; }	/* (lo de mentira no se suelta: da igual) */
int mt_sin_memoria(void) { return sin_mem; }

unsigned char *mt_descodifica(const unsigned char *d, unsigned int n, int *an, int *al, int *comp, int pide)
{
	return stbi_load_from_memory(d, (int)n, an, al, comp, pide);
}

int mt_info(const unsigned char *d, unsigned int n, int *an, int *al, int *comp)
{
	return stbi_info_from_memory(d, (int)n, an, al, comp);
}

/* ---- el núcleo de mentira ---- */
static const char *raiz, *salida;
static unsigned int pant_an = 800, pant_al = 600, libres_mb = 64, niega, sinorigen, llamadas_172, callado;	/* (callado: el fuzz) */
static FILE *abiertos[16];

static unsigned int mt_err(void) { return 0xFFFFFFFFu; }

unsigned int mt_abrir(const char *ruta)
{
	char r[600];
	const char *p = ruta;
	size_t n;
	int i;

	if (p[0] && p[1] == ':')
		p += 2;
	n = (size_t)snprintf(r, sizeof(r), "%s/", raiz);
	for (; *p && n < sizeof(r) - 1; p++)
		r[n++] = *p == '\\' ? '/' : *p;
	r[n] = 0;
	for (i = 0; i < 16 && abiertos[i]; i++)
		;
	if (i == 16)
		return mt_err();
	abiertos[i] = fopen(r, "rb");
	return abiertos[i] ? (unsigned int)i : mt_err();
}

unsigned int mt_leer(unsigned int m, void *d, unsigned int n)
{
	if (m >= 16 || !abiertos[m])
		return mt_err();
	return (unsigned int)fread(d, 1, n, abiertos[m]);
}

unsigned int mt_largo(unsigned int m)
{
	long l, pos;

	if (m >= 16 || !abiertos[m])
		return mt_err();
	pos = ftell(abiertos[m]);
	fseek(abiertos[m], 0, SEEK_END);
	l = ftell(abiertos[m]);
	fseek(abiertos[m], pos, SEEK_SET);
	return (unsigned int)l;
}

void mt_cerrar(unsigned int m)
{
	if (m < 16 && abiertos[m]) {
		fclose(abiertos[m]);
		abiertos[m] = NULL;
	}
}

unsigned int mt_dato(unsigned int n)
{
	switch (n) {
	case 0: return libres_mb * 256;	/* marcos de 4 KB */
	case 11: return pant_an;
	case 12: return pant_al;
	}
	return mt_err();
}

void mt_escribe(const char *t, unsigned int n) { if (!callado) fwrite(t, 1, n, stdout); }
void mt_serie(const char *t, unsigned int n) { (void)t; (void)n; }

unsigned int mt_pon_tapiz(unsigned int an, unsigned int al, const unsigned int *puntos)
{
	FILE *f;
	unsigned int i;

	llamadas_172++;
	if (niega)
		return 0xFFFFFFF0u;
	if (an != pant_an || al != pant_al) {
		printf("prueba: la 172 recibe %u x %u y la pantalla es %u x %u\n", an, al, pant_an, pant_al);
		return 0xFFFFFFF9u;
	}
	f = fopen(salida, "wb");
	if (!f)
		return 0xFFFFFFF8u;
	fprintf(f, "P6\n%u %u\n255\n", an, al);
	for (i = 0; i < an * al; i++) {
		unsigned char c[3] = { (unsigned char)(puntos[i] >> 16), (unsigned char)(puntos[i] >> 8), (unsigned char)puntos[i] };

		if (puntos[i] >> 24)
			printf("prueba: el punto %u lleva algo en el octeto alto (%08X)\n", i, puntos[i]);
		fwrite(c, 1, 3, f);
	}
	fclose(f);
	return 0;
}

unsigned int mt_origen_tapiz(const char *ruta)
{
	if (sinorigen)
		return 0xFFFFFFF8u;	/* DISCO_LLENO */
	if (!callado)
		printf("origen=%s\n", ruta);
	return 0;
}

static void reinicia(void)
{
	int i;

	for (i = 0; i < 16; i++)
		mt_cerrar((unsigned int)i);
	pedido = 0;
	tope = 0;
	sin_mem = 0;
}

int main(int argc, char **argv)
{
	int i = 1, c;

	if (argc >= 6 && !strcmp(argv[1], "-fuzz")) {
		int n = atoi(argv[2]), k, malos = 0;
		unsigned char *d;
		long l;
		FILE *f = fopen(argv[5], "rb");
		char ruta[600];

		callado = 1;
		srand((unsigned)atoi(argv[3]));
		raiz = argv[4];
		salida = "/dev/null";
		if (!f)
			return 2;
		fseek(f, 0, SEEK_END);
		l = ftell(f);
		fseek(f, 0, SEEK_SET);
		d = malloc((size_t)l);
		if (!d || fread(d, 1, (size_t)l, f) != (size_t)l)
			return 2;
		fclose(f);
		snprintf(ruta, sizeof(ruta), "%s/FUZZ.BIN", raiz);
		for (k = 0; k < n; k++) {
			unsigned char *e = malloc((size_t)l);
			int cambios = 1 + rand() % 16, j;
			long largo = l;

			memcpy(e, d, (size_t)l);
			for (j = 0; j < cambios; j++)
				e[rand() % l] = (unsigned char)rand();
			if (rand() % 4 == 0)
				largo = 1 + rand() % l;	/* y cortado */
			f = fopen(ruta, "wb");
			fwrite(e, 1, (size_t)largo, f);
			fclose(f);
			free(e);
			reinicia();
			c = tapiz("\\FUZZ.BIN");
			if (c != 0 && c != 1 && c != 4)
				malos++;
		}
		printf("fuzz: %d vueltas, %d con un código raro (mallocs negados por el tope: %d)\n", n, malos, fuera_tope);
		return malos ? 1 : 0;
	}
	while (i < argc && argv[i][0] == '-' && argv[i][1]) {
		if (!strcmp(argv[i], "-pantalla") && i + 1 < argc) {
			if (sscanf(argv[i + 1], "%ux%u", &pant_an, &pant_al) != 2)
				return 2;
			i += 2;
		} else if (!strcmp(argv[i], "-libres") && i + 1 < argc) {
			libres_mb = (unsigned)atoi(argv[i + 1]);
			i += 2;
		} else if (!strcmp(argv[i], "-niega")) {
			niega = 1;
			i++;
		} else if (!strcmp(argv[i], "-sinorigen")) {
			sinorigen = 1;
			i++;
		} else
			return 2;
	}
	if (argc - i != 3)
		return 2;
	raiz = argv[i];
	salida = argv[i + 1];
	c = tapiz(argv[i + 2]);
	printf("codigo=%d\n", c);
	printf("llamadas_172=%u\n", llamadas_172);
	printf("pedido_mb=%llu\n", pedido >> 20);
	return 0;
}
