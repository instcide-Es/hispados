/* plat.c - lo que el motor de los ZIP (zip.h, las pl_) pide de los
 * archivos, con las llamadas al núcleo de Hispa-Pentium: abrir, leer,
 * escribir, carpetas y los nombres largos (llamada 28: VFAT). (VFAT) Lo que
 * se saca, con su nombre largo (el núcleo los crea desde la 0.8.18):
 * «Informe de enero.txt» se queda así (con su corto, INFORM~1.TXT, que lo
 * pone el núcleo como Windows).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "pentium.h"
#include "zip.h"

static void limpia(const char *n, char *d, int cabe)
{
	int k = 0;

	for (; *n && k + 1 < cabe; n++)
		d[k++] = *n == '/' ? '\\' : *n;
	d[k] = 0;
}

static uint32_t abre(const char *n, uint32_t modo)
{
	char t[ZIP_MAX_RUTA];

	limpia(n, t, sizeof(t));
	return sc(SC_ABRIR, (uint32_t)t, modo, 0);
}

int pl_abrir(const char *ruta, int modo)
{
	uint32_t m = abre(ruta, modo == PL_CREAR ? PARA_CREAR : PARA_LEER);

	if (ES_ERROR(m))
		return -1;
	return (int)m;
}

int32_t pl_leer(int h, void *b, uint32_t n)
{
	uint32_t r = sc(SC_LEER, (uint32_t)h, (uint32_t)b, n);

	return ES_ERROR(r) ? -1 : (int32_t)r;
}

int32_t pl_escribir(int h, const void *b, uint32_t n)
{
	uint32_t r = sc(SC_ESCRIBIR_ARCHIVO, (uint32_t)h, (uint32_t)b, n);

	return ES_ERROR(r) ? -1 : (int32_t)r;
}

int pl_ir(int h, uint64_t pos)
{
	if (pos > 0xFFFFFFEFu)
		return -1;
	return sc(SC_MOVER, (uint32_t)h, (uint32_t)pos, 0) == (uint32_t)pos ? 0 : -1;
}

uint64_t pl_largo(int h)
{
	uint32_t r = sc(SC_LARGO, (uint32_t)h, 0, 0);

	return ES_ERROR(r) ? 0 : r;
}

int pl_cortar(int h) { return ES_ERROR(sc(SC_CORTAR, (uint32_t)h, 0, 0)) ? -1 : 0; }
void pl_cerrar(int h) { sc(SC_CERRAR, (uint32_t)h, 0, 0); }
char pl_barra(void) { return '\\'; }

int pl_que_es(const char *ruta)
{
	struct entrada e;
	uint32_t m = abre(ruta, PARA_LEER), r;

	if (ES_ERROR(m)) {
		/* «C:» y «C:\»: la raíz */
		if (ruta[0] && ruta[1] == ':' && (!ruta[2] || (ruta[2] == '\\' && !ruta[3])))
			return 2;
		return 0;
	}
	r = sc(SC_ENTRADA, m, (uint32_t)&e, 0);
	sc(SC_CERRAR, m, 0, 0);
	return ES_ERROR(r) ? 1 : 2;
}

int pl_hacer_carpeta(const char *ruta)
{
	char t[ZIP_MAX_RUTA];
	uint32_t r;

	limpia(ruta, t, sizeof(t));
	r = sc(SC_HACER_CARPETA, (uint32_t)t, 0, 0);
	if (!ES_ERROR(r))
		return 0;
	return pl_que_es(ruta) == 2 ? 0 : -1;
}

int pl_borrar(const char *ruta)
{
	char t[ZIP_MAX_RUTA];

	limpia(ruta, t, sizeof(t));
	return ES_ERROR(sc(SC_BORRAR, (uint32_t)t, 0, 0)) ? -1 : 0;
}

int pl_renombrar(const char *de, const char *a)
{
	char t[ZIP_MAX_RUTA], u[ZIP_MAX_RUTA];

	limpia(de, t, sizeof(t));
	limpia(a, u, sizeof(u));
	return ES_ERROR(sc(SC_RENOMBRAR, (uint32_t)t, (uint32_t)u, 0)) ? -1 : 0;
}

void pl_poner_fecha(const char *ruta, uint16_t fecha, uint16_t hora)
{
	(void)ruta;
	(void)fecha;
	(void)hora;		/* (el núcleo no tiene cómo: queda la de ahora) */
}

/* ---- lo que hay en una carpeta ---- */
typedef struct {
	char corto[13];
	char largo[MAX_LARGO];
	uint8_t atributos;
	uint32_t tam;
	uint16_t fecha, hora;
} pl_e;

static int lee_carpeta(const char *carpeta, pl_e **sale)
{
	uint32_t m = abre(carpeta, PARA_LEER), r;
	struct entrada e;
	char largo[MAX_LARGO];
	pl_e *l = NULL;
	int n = 0, cabe = 0;

	*sale = NULL;
	if (ES_ERROR(m))
		return -1;
	for (;;) {
		memset(largo, 0, sizeof(largo));
		r = sc(SC_ENTRADA_LARGA, m, (uint32_t)&e, (uint32_t)largo);
		if (ES_ERROR(r)) {
			sc(SC_CERRAR, m, 0, 0);
			free(l);
			return -1;
		}
		if (r == 0)
			break;
		e.nombre[12] = 0;
		if (!strcmp(e.nombre, ".") || !strcmp(e.nombre, "..") || (e.atributos & 0x08))
			continue;
		if (n == cabe) {
			pl_e *q = realloc(l, (size_t)(cabe * 2 + 16) * sizeof(pl_e));

			if (!q) {
				sc(SC_CERRAR, m, 0, 0);
				free(l);
				return -1;
			}
			l = q;
			cabe = cabe * 2 + 16;
		}
		strcpy(l[n].corto, e.nombre);
		largo[MAX_LARGO - 1] = 0;
		strcpy(l[n].largo, largo[0] ? largo : e.nombre);
		l[n].atributos = e.atributos;
		l[n].tam = e.tamano;
		l[n].fecha = e.fecha;
		l[n].hora = e.hora;
		n++;
	}
	sc(SC_CERRAR, m, 0, 0);
	*sale = l;
	return n;
}

int pl_listar(const char *carpeta, pl_cada cada, void *u)
{
	pl_e *l;
	int n = lee_carpeta(carpeta, &l), i;
	char largo[MAX_LARGO * 3];

	if (n < 0)
		return -1;
	for (i = 0; i < n; i++) {
		de_437_a_utf8((const unsigned char *)l[i].largo, (int)strlen(l[i].largo), largo, sizeof(largo));
		if (cada(u, largo, l[i].corto, (l[i].atributos & 0x10) != 0, l[i].tam, l[i].fecha, l[i].hora))
			break;
	}
	free(l);
	return 0;
}

static int igual_sin_caja(const char *a, const char *b)
{
	for (; *a && *b; a++, b++) {
		char x = *a, y = *b;

		if (x >= 'a' && x <= 'z')
			x -= 32;
		if (y >= 'a' && y <= 'z')
			y -= 32;
		if (x != y)
			return 0;
	}
	return *a == *b;
}

int pl_ficha(const char *ruta, char *largo, int cabe, int *carpeta, uint64_t *tam, uint16_t *fecha, uint16_t *hora)
{
	char t[ZIP_MAX_RUTA], padre[ZIP_MAX_RUTA], *b;
	pl_e *l;
	int n, i;

	limpia(ruta, t, sizeof(t));
	n = (int)strlen(t);
	while (n > 3 && t[n - 1] == '\\')
		t[--n] = 0;
	if (t[0] && t[1] == ':' && (!t[2] || (t[2] == '\\' && !t[3]))) {
		/* una unidad entera: se llama como su letra */
		largo[0] = t[0];
		largo[1] = 0;
		*carpeta = 1;
		*tam = 0;
		*fecha = *hora = 0;
		return 0;
	}
	b = strrchr(t, '\\');
	if (b) {
		memcpy(padre, t, (size_t)(b - t));
		padre[b - t] = 0;
		if (padre[1] == ':' && !padre[2])
			strcat(padre, "\\");
		if (!padre[0])
			strcpy(padre, "\\");
		b++;
	} else if (t[1] == ':') {
		padre[0] = t[0];
		padre[1] = ':';
		padre[2] = 0;
		b = t + 2;
	} else {
		strcpy(padre, ".");
		b = t;
	}
	n = lee_carpeta(padre, &l);
	if (n < 0)
		return -1;
	for (i = 0; i < n; i++)
		if (igual_sin_caja(l[i].corto, b) || igual_sin_caja(l[i].largo, b)) {
			de_437_a_utf8((const unsigned char *)l[i].largo, (int)strlen(l[i].largo), largo, cabe);
			*carpeta = (l[i].atributos & 0x10) != 0;
			*tam = l[i].tam;
			*fecha = l[i].fecha;
			*hora = l[i].hora;
			free(l);
			return 0;
		}
	free(l);
	return -1;
}

/* ---- (VFAT) los nombres de lo que se saca ---- */
/* de 0x80 a 0xFF de la 437 de Hispa (tools/hispa437.py; la tabla de
 * nucleo32/nombres.cas), su número de Unicode */
static const uint16_t de437[128] = {
	0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
	0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
	0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
	0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
	0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
	0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
	0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x00C0, 0x00C1, 0x00C2,
	0x00C3, 0x2563, 0x2551, 0x2557, 0x255D, 0x00C8, 0x00CA, 0x2510,
	0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x00CB, 0x00CC,
	0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x00CD,
	0x00CE, 0x00CF, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D9, 0x00DA,
	0x00DB, 0x2518, 0x250C, 0x2588, 0x2584, 0x00E3, 0x00F5, 0x2580,
	0x03B1, 0x00DF, 0x0152, 0x03C0, 0x03A3, 0x0153, 0x00B5, 0x00A9,
	0x00AE, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
	0x2261, 0x00B1, 0x2265, 0x2264, 0x20AC, 0x2026, 0x00F7, 0x2248,
	0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};

static uint32_t sig_utf8(const unsigned char **pp)
{
	const unsigned char *p = *pp;
	uint32_t c = *p++;
	int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;

	if (n)
		c &= 0x3F >> n;
	while (n-- && (*p & 0xC0) == 0x80)
		c = c << 6 | (*p++ & 0x3F);
	*pp = p;
	return c;
}

/* ¿empieza t por esas tres letras (sin distinguir mayúsculas)? 0 si sí */
static int tres(const char *t, const char *m)
{
	int i;

	for (i = 0; i < 3; i++) {
		char c = t[i];

		if (c >= 'a' && c <= 'z')
			c = (char)(c - 32);
		if (c != m[i])
			return 1;
	}
	return 0;
}

/* (VFAT) el nombre de una parte de la ruta del ZIP (UTF-8) en el disco: el
 * mismo, con su nombre largo (el núcleo los crea desde la 0.8.18), en la 437
 * de Hispa (Á es B6h); una letra que no está en ella o que no vale en un
 * nombre (\ / : * ? " < > | y las de control), «_»; sin los espacios ni los
 * puntos del final; vacío, SINNOMBRE; y uno de los aparatos del DOS (CON,
 * NUL.TXT...), con «_» delante */
void pl_nombre_local(const char *carpeta, const char *comp, int es_carpeta, char *sale, int cabe)
{
	const unsigned char *p = (const unsigned char *)comp;
	char t[ZIP_MAX_RUTA];
	int n = 0, k, i;
	unsigned char b;

	(void)carpeta;
	(void)es_carpeta;
	while (*p && n < 255 && n + 1 < (int)sizeof(t)) {
		uint32_t c = sig_utf8(&p);

		if (c < 0x80)
			b = (unsigned char)c;
		else {
			for (k = 0; k < 128 && de437[k] != c; k++)
				;
			b = k < 128 ? (unsigned char)(0x80 + k) : '_';
		}
		if (b < 0x20 || b == 0x7F || strchr("\\/:*?\"<>|", b))
			b = '_';
		t[n++] = (char)b;
	}
	while (n > 0 && (t[n - 1] == ' ' || t[n - 1] == '.'))
		n--;
	t[n] = 0;
	if (!n) {
		snprintf(sale, (size_t)cabe, "SINNOMBRE");
		return;
	}
	/* los nombres que el DOS guarda para sus aparatos (antes del primer punto) */
	for (i = 0; t[i] && t[i] != '.' && t[i] != ' '; i++)
		;
	if (((i == 3 && (!tres(t, "CON") || !tres(t, "PRN") || !tres(t, "AUX") || !tres(t, "NUL")))
	     || (i == 4 && (!tres(t, "COM") || !tres(t, "LPT")) && t[3] >= '1' && t[3] <= '9'))) {
		snprintf(sale, (size_t)cabe, "_%s", t);
		return;
	}
	snprintf(sale, (size_t)cabe, "%s", t);
}
