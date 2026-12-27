/* miniat.c - MINIAT.BIN, las miniaturas del explorador de archivos de
 * Hispa-Pentium (EQUIPO.BIN, uequipo.cas): un programa del anillo 3 que lee
 * una imagen (BMP, PNG, JPG, GIF, TGA, PSD, PNM: stb_image, de
 * terceros/stb), la deja en pequeño (como mucho LADO x LADO, sin cambiar su
 * forma; lo transparente, sobre blanco) y la escribe en un archivo:
 *
 *     MINIAT ENTRADA SALIDA [LADO]
 *
 * La salida: «HPMI», el ancho y el alto (palabras de 32 bits, la baja
 * primero) y sus puntos 0x00RRGGBB, fila a fila. Acaba con 0 si ha ido
 * bien; 1, si no se ha podido leer la imagen; 2, si no se ha podido escribir.
 *
 * (ICONOS-EXE) Y los iconos de los programas de Windows y de los .ICO
 * (icono_pe.c), de muchos de una vez:
 *
 *     MINIAT /ICONOS LISTA SALIDA
 *
 * LISTA: un archivo de texto con una ruta por renglón (como mucho 64). La
 * salida: «HPIX», cuántos, y de cada uno su estado (ICP_..., icono_pe.h) y,
 * si trae icono, el de 32 x 32 y el de 16 x 16 (0xAARRGGBB). Lo de cada
 * archivo se lee a trozos (nunca entero) y la memoria se devuelve al acabar
 * con cada uno.
 * (FONDOS) Y una imagen de fondo del escritorio, sin ventana (tapiz.c):
 *
 *     MINIAT /TAPIZ RUTA
 *
 * Las llamadas al núcleo, por «int 0x80» (docs/PENTIUM.md, sección 6).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned long long u64;

#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFF0u)
#define MAX_ARCHIVO (24u * 1024 * 1024)

#include "miniat.h"

static u32 llamada(u32 n, u32 a, u32 b, u32 c)
{
	u32 r;

	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}

/* ---- la memoria: la del final del programa, que crece (la llamada 17) ----
 * Va hacia delante y no se devuelve nada (el programa dura una imagen);
 * realloc copia. Cada trozo lleva delante lo que mide. */
static u32 fin_memoria;                 /* (ICONOS-EXE) hasta dónde se ha pedido */
/* (AUDITORÍA 0.8.26, M1) con /ICONOS, hasta dónde puede llegar la memoria de
 * cada archivo (0: sin tope). Un PNG dentro de un .ICO (una «bomba» de zlib)
 * hacía pedir a stb_image cientos de megas antes de mirar el tamaño: con
 * este tope, el malloc falla y stb_image da el archivo por malo */
#define TOPE_ICONOS (8u * 1024 * 1024)
#define MAX_PUNTOS_MIN (16u * 1024 * 1024)
static u32 tope_memoria;
static int sin_memoria;                 /* (FONDOS) algún malloc no ha podido */

void *malloc(size_t n)
{
	u32 r, t = (n + 15) & ~15u;

	if (n > 0x10000000u) {
		sin_memoria = 1;
		return NULL;
	}
	if (tope_memoria && (fin_memoria > tope_memoria || t + 16 > tope_memoria - fin_memoria)) {
		sin_memoria = 1;
		return NULL;
	}
	r = llamada(17, t + 16, 0, 0);
	if (ES_ERROR(r) || r == 0) {
		sin_memoria = 1;
		return NULL;
	}
	fin_memoria = r + t + 16;
	*(u32 *)r = t;
	return (void *)(r + 16);
}

void free(void *p)
{
	(void)p;
}

void *realloc(void *p, size_t n)
{
	void *q;
	u32 antes;

	if (!p)
		return malloc(n);
	antes = *(u32 *)((u8 *)p - 16);
	if (n <= antes)
		return p;
	q = malloc(n);
	if (q)
		memcpy(q, p, antes);
	return q;
}

/* (FONDOS) lo que necesita tapiz.c de aquí (miniat.h) */
u32 mt_abrir(const char *ruta) { return llamada(7, (u32)ruta, 0, 0); }
u32 mt_leer(u32 m, void *d, u32 n) { return llamada(8, m, (u32)d, n); }
u32 mt_largo(u32 m) { return llamada(13, m, 0, 0); }
void mt_cerrar(u32 m) { llamada(9, m, 0, 0); }
u32 mt_dato(u32 n) { return llamada(15, n, 0, 0); }
void mt_escribe(const char *t, u32 n) { llamada(1, (u32)t, n, 0); }
void mt_serie(const char *t, u32 n) { llamada(61, (u32)t, n, 0); }

u32 mt_pon_tapiz(u32 an, u32 al, const u32 *puntos)
{
	struct { u32 ancho, alto, puntos; } it = { an, al, (u32)puntos };

	return llamada(172, 1, (u32)&it, 0);
}

u32 mt_origen_tapiz(const char *ruta)
{
	return llamada(172, 2, (u32)ruta, 0);
}

u32 mt_fin_memoria(void)
{
	if (!fin_memoria) {
		fin_memoria = llamada(17, 0, 0, 0);
		if (ES_ERROR(fin_memoria))
			fin_memoria = 0;
	}
	return fin_memoria;
}

void mt_tope(u32 tope)
{
	tope_memoria = tope;
}

/* (FONDOS) la memoria, otra vez hasta «marca» (lo de después, devuelto al
 * sistema: la llamada 17 con lo que sobra en negativo, como con /ICONOS) */
void mt_vuelve(u32 marca)
{
	if (marca && fin_memoria > marca) {
		llamada(17, (u32)(0 - (fin_memoria - marca)), 0, 0);
		fin_memoria = marca;
	}
	tope_memoria = 0;
	sin_memoria = 0;
}

int mt_sin_memoria(void)
{
	return sin_memoria;
}

int abs(int x)
{
	return x < 0 ? -x : x;
}

void *memcpy(void *d, const void *o, size_t n)
{
	u8 *a = d;
	const u8 *b = o;

	while (n--)
		*a++ = *b++;
	return d;
}

void *memmove(void *d, const void *o, size_t n)
{
	u8 *a = d;
	const u8 *b = o;

	if (a <= b || a >= b + n)
		return memcpy(d, o, n);
	while (n--)
		a[n] = b[n];
	return d;
}

void *memset(void *d, int c, size_t n)
{
	u8 *a = d;

	while (n--)
		*a++ = (u8)c;
	return d;
}

int memcmp(const void *x, const void *y, size_t n)
{
	const u8 *a = x, *b = y;

	for (; n; n--, a++, b++)
		if (*a != *b)
			return *a - *b;
	return 0;
}

size_t strlen(const char *s)
{
	size_t n = 0;

	while (s[n])
		n++;
	return n;
}

int strcmp(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return (u8)*a - (u8)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
	for (; n; n--, a++, b++) {
		if (*a != *b)
			return (u8)*a - (u8)*b;
		if (!*a)
			return 0;
	}
	return 0;
}

#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#define STBI_ASSERT(x) ((void)0)
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "icono_pe.h"

/* (FONDOS) stb_image para tapiz.c (miniat.h) */
unsigned char *mt_descodifica(const unsigned char *d, unsigned int n, int *an, int *al, int *comp, int pide)
{
	if (n > 0x7FFFFFFFu)
		return NULL;
	return stbi_load_from_memory(d, (int)n, an, al, comp, pide);
}

int mt_info(const unsigned char *d, unsigned int n, int *an, int *al, int *comp)
{
	if (n > 0x7FFFFFFFu)
		return 0;
	return stbi_info_from_memory(d, (int)n, an, al, comp);
}

/* el trozo número k de los argumentos (separados por espacios), a d. (Para
 * /ICONOS: las dos rutas las pone Mi equipo, sin espacios) */
static int trozo(const char *a, int k, char *d, int cabe)
{
	int n = 0;

	while (*a == ' ')
		a++;
	while (k > 0 && *a) {
		while (*a && *a != ' ')
			a++;
		while (*a == ' ')
			a++;
		k--;
	}
	while (*a && *a != ' ' && n < cabe - 1)
		d[n++] = *a++;
	d[n] = 0;
	return n;
}

/* ===================================================================== */
/*  (ICONOS-EXE) MINIAT /ICONOS LISTA SALIDA                              */
/* ===================================================================== */
#define MAX_LISTA 64
#define LARGO_LISTA (MAX_LISTA * 264)

unsigned char *icono_png(const unsigned char *d, unsigned int n, int *an, int *al)
{
	int comp;

	if (n > 0x7FFFFFFFu)
		return NULL;
	return stbi_load_from_memory(d, (int)n, an, al, &comp, 4);
}

/* leer de un archivo abierto (su manejador, en ctx) desde pos. (AUDITORÍA
 * 0.8.26, B2) Como mucho LECTURAS por archivo: un .EXE hecho para que tarde
 * pedía 160.000 lecturas (dos llamadas al sistema cada una) */
#define LECTURAS 4096
static u32 lecturas;
static unsigned int lee_archivo(void *ctx, unsigned int pos, void *b, unsigned int n)
{
	u32 m = (u32)ctx, r, hecho = 0;

	if (++lecturas > LECTURAS)
		return 0;
	r = llamada(19, m, pos, 0);
	if (ES_ERROR(r) || r != pos)
		return 0;
	while (hecho < n) {
		r = llamada(8, m, (u32)b + hecho, n - hecho);
		if (ES_ERROR(r) || r == 0)
			break;
		hecho += r;
	}
	return hecho;
}

static int acaba_en_ico(const char *r)
{
	u32 n = strlen(r);

	return n > 4 && r[n - 4] == '.' && (r[n - 3] | 32) == 'i' && (r[n - 2] | 32) == 'c' && (r[n - 1] | 32) == 'o';
}

static int iconos(const char *lista, const char *salida)
{
	static char texto[LARGO_LISTA + 1];
	static u32 p32[1024], p16[256];
	char *rutas[MAX_LISTA];
	u32 m, s, n, i, k, nr = 0, cab[2], estado, marca, largo;
	Fuente f;
	char *c;

	fin_memoria = llamada(17, 0, 0, 0);
	if (ES_ERROR(fin_memoria))
		fin_memoria = 0;
	/* la lista, a la memoria (lo que quepa) */
	m = llamada(7, (u32)lista, 0, 0);
	if (ES_ERROR(m))
		return 1;
	n = 0;
	while (n < LARGO_LISTA) {
		k = llamada(8, m, (u32)texto + n, LARGO_LISTA - n);
		if (ES_ERROR(k) || k == 0)
			break;
		n += k;
	}
	llamada(9, m, 0, 0);
	texto[n] = 0;
	for (c = texto; *c && nr < MAX_LISTA;) {
		char *r = c;

		while (*c && *c != '\r' && *c != '\n')
			c++;
		if (*c)
			*c++ = 0;
		while (*c == '\r' || *c == '\n')
			c++;
		if (*r)
			rutas[nr++] = r;
	}
	s = llamada(7, (u32)salida, 2, 0);
	if (ES_ERROR(s))
		return 2;
	cab[0] = 0x58495048;    /* «HPIX» */
	cab[1] = nr;
	if (llamada(18, s, (u32)cab, 8) != 8) {
		llamada(9, s, 0, 0);
		return 2;
	}
	for (i = 0; i < nr; i++) {
		estado = ICP_NADA;
		marca = fin_memoria;
		tope_memoria = marca ? marca + TOPE_ICONOS : 0;     /* (AUDITORÍA 0.8.26, M1) */
		lecturas = 0;                                       /* (AUDITORÍA 0.8.26, B2) */
		m = llamada(7, (u32)rutas[i], 0, 0);
		if (!ES_ERROR(m)) {
			largo = llamada(13, m, 0, 0);
			if (!ES_ERROR(largo)) {
				f.lee = lee_archivo;
				f.ctx = (void *)m;
				f.largo = largo;
				estado = (u32)icono_de_archivo(&f, acaba_en_ico(rutas[i]), p32, p16);
			}
			llamada(9, m, 0, 0);
		}
		tope_memoria = 0;
		/* lo pedido para este, se devuelve (la memoria crece hacia delante) */
		if (marca && fin_memoria > marca) {
			llamada(17, (u32)(0 - (fin_memoria - marca)), 0, 0);
			fin_memoria = marca;
		}
		if (estado > ICP_NADA)
			estado = ICP_NADA;
		if (llamada(18, s, (u32)&estado, 4) != 4)
			break;
		if (estado == ICP_ICONO && (llamada(18, s, (u32)p32, sizeof p32) != sizeof p32 || llamada(18, s, (u32)p16, sizeof p16) != sizeof p16))
			break;
	}
	llamada(9, s, 0, 0);
	return i == nr ? 0 : 2;
}

int miniatura(void)
{
	static char args[400], entrada[200], salida[200], lado_t[16];
	u32 m, n, largo, i, x, y, lado = 64, an, al, cab[3];
	u8 *datos, *img;
	u32 *puntos;
	int w, h, comp;

	n = llamada(14, (u32)args, sizeof(args) - 1, 0);
	if (ES_ERROR(n))
		return 1;
	args[n < sizeof(args) ? n : sizeof(args) - 1] = 0;
	/* (FONDOS) MINIAT /TAPIZ RUTA (en mayúsculas o minúsculas: se teclea) */
	if (args[0] == '/' && (args[1] | 32) == 't' && (args[2] | 32) == 'a' && (args[3] | 32) == 'p' && (args[4] | 32) == 'i' &&
	    (args[5] | 32) == 'z' && (args[6] == ' ' || args[6] == 0))
		return tapiz(args + 6);
	if (!strncmp(args, "/ICONOS ", 8)) {
		if (!trozo(args, 1, entrada, sizeof(entrada)) || !trozo(args, 2, salida, sizeof(salida)))
			return 1;
		return iconos(entrada, salida);
	}
	/* (AUDITORÍA 0.8.26) «ENTRADA SALIDA [LADO]», pero la ENTRADA (una imagen
	 * del usuario) puede llevar espacios: «P.PNG OTRO.XXX .PNG» hacía
	 * escribir la miniatura en OTRO.XXX. Se parte desde el final: el lado
	 * (si son cifras) y la salida (la pone Mi equipo, sin espacios); lo de
	 * delante, entero, es la entrada */
	{
		int f = (int)strlen(args), k, cifras;

		while (f > 0 && args[f - 1] == ' ')
			args[--f] = 0;
		k = f;
		while (k > 0 && args[k - 1] != ' ')
			k--;
		cifras = k < f;
		for (i = (u32)k; (int)i < f; i++)
			if (args[i] < '0' || args[i] > '9')
				cifras = 0;
		if (cifras) {
			trozo(args + k, 0, lado_t, sizeof(lado_t));
			lado = 0;
			for (i = 0; lado_t[i] >= '0' && lado_t[i] <= '9'; i++)
				lado = lado * 10 + (lado_t[i] - '0');
			if (lado < 8 || lado > 256)
				lado = 64;
			while (k > 0 && args[k - 1] == ' ')
				k--;
			args[k] = 0;
			f = k;
		}
		k = f;
		while (k > 0 && args[k - 1] != ' ')
			k--;
		if (k == 0 || !trozo(args + k, 0, salida, sizeof(salida)))
			return 1;
		while (k > 0 && args[k - 1] == ' ')
			k--;
		args[k] = 0;
		for (k = 0; args[k] == ' '; k++)
			;
		if (!args[k] || strlen(args + k) >= sizeof(entrada))
			return 1;
		memcpy(entrada, args + k, strlen(args + k) + 1);
	}
	/* el archivo, entero a la memoria */
	m = llamada(7, (u32)entrada, 0, 0);
	if (ES_ERROR(m))
		return 1;
	largo = llamada(13, m, 0, 0);
	if (ES_ERROR(largo) || largo == 0 || largo > MAX_ARCHIVO) {
		llamada(9, m, 0, 0);
		return 1;
	}
	datos = malloc(largo);
	if (!datos) {
		llamada(9, m, 0, 0);
		return 1;
	}
	for (i = 0; i < largo; i += n) {
		n = llamada(8, m, (u32)(datos + i), largo - i);
		if (ES_ERROR(n) || n == 0)
			break;
	}
	llamada(9, m, 0, 0);
	if (i < largo)
		return 1;
	/* (AUDITORÍA rel-0828) el modo de las miniaturas, con tope como /ICONOS:
	 * stb_image pide lo que dice la cabecera (una «bomba» de zlib de unos KB
	 * hacía pedir cientos de megas, y descomprimirlos). Como mucho 16 millones
	 * de puntos (una foto de 16 MP), y la memoria de la imagen, como mucho 20
	 * octetos por punto (la de salida, la que descomprime, la del JPEG
	 * progresivo 4:4:4, 13, y la del PNG entrelazado, de 17 a 20, con esta
	 * memoria que no devuelve nada: con 10 se quedaban sin miniatura fotos
	 * corrientes, COMPROBACIÓN 0.8.28 de Claude 1), 3 veces lo que mide el
	 * archivo (lo comprimido que stb copia o va juntando) y los 8 MB de
	 * /ICONOS. En 64 bits, sin dar la vuelta. Un BMP de arriba abajo
	 * dice su alto en negativo (stb_image lo da tal cual aquí, y lo pone en
	 * positivo al leerlo): se quedaba sin miniatura */
	if (!stbi_info_from_memory(datos, (int)largo, &w, &h, &comp) || w <= 0 || h == 0 || h < -STBI_MAX_DIMENSIONS)
		return 1;
	if (h < 0)
		h = -h;
	if ((u64)w * (u64)h > MAX_PUNTOS_MIN)
		return 1;
	{
		u64 t = (u64)fin_memoria + (u64)w * (u64)h * 20 + 3 * (u64)largo + TOPE_ICONOS;

		tope_memoria = t < 0xFFFFF000u ? (u32)t : 0xFFFFF000u;
	}
	img = stbi_load_from_memory(datos, (int)largo, &w, &h, &comp, 4);
	tope_memoria = 0;
	if (!img || w <= 0 || h <= 0)
		return 1;
	/* lo que medirá: lo más que quepa en lado x lado, con su forma */
	if ((u32)w >= (u32)h) {
		an = (u32)w < lado ? (u32)w : lado;
		al = (u32)h * an / (u32)w;
	} else {
		al = (u32)h < lado ? (u32)h : lado;
		an = (u32)w * al / (u32)h;
	}
	if (an == 0)
		an = 1;
	if (al == 0)
		al = 1;
	puntos = malloc(an * al * 4);
	if (!puntos)
		return 1;
	/* cada punto, la media de los que le tocan (y lo transparente, sobre blanco) */
	for (y = 0; y < al; y++) {
		u32 y0 = y * (u32)h / al, y1 = (y + 1) * (u32)h / al;

		if (y1 <= y0)
			y1 = y0 + 1;
		for (x = 0; x < an; x++) {
			u32 x0 = x * (u32)w / an, x1 = (x + 1) * (u32)w / an;
			u32 r = 0, g = 0, b = 0, cuenta = 0, yy, xx, pasos;

			if (x1 <= x0)
				x1 = x0 + 1;
			/* (en las imágenes grandes, uno de cada pocos: basta para verla) */
			pasos = (x1 - x0) > 8 ? (x1 - x0) / 8 : 1;
			for (yy = y0; yy < y1; yy += pasos)
				for (xx = x0; xx < x1; xx += pasos) {
					u8 *p = img + ((size_t)yy * (u32)w + xx) * 4;
					u32 a = p[3];

					r += (p[0] * a + 255 * (255 - a)) / 255;
					g += (p[1] * a + 255 * (255 - a)) / 255;
					b += (p[2] * a + 255 * (255 - a)) / 255;
					cuenta++;
				}
			puntos[y * an + x] = ((r / cuenta) << 16) | ((g / cuenta) << 8) | (b / cuenta);
		}
	}
	m = llamada(7, (u32)salida, 2, 0);
	if (ES_ERROR(m))
		return 2;
	cab[0] = 0x494D5048;	/* «HPMI» */
	cab[1] = an;
	cab[2] = al;
	n = llamada(18, m, (u32)cab, 12);
	if (n == 12)
		n = llamada(18, m, (u32)puntos, an * al * 4);
	llamada(9, m, 0, 0);
	return n == an * al * 4 ? 0 : 2;
}
