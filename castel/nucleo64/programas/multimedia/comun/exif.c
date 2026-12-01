/* exif.c - Hispa-64, multimedia: leer los datos EXIF (exif.h). TIFF de los
 * dos órdenes (II y MM), la IFD0, la de EXIF (0x8769) y la del GPS (0x8825);
 * cada desplazamiento se comprueba contra el largo (un archivo roto o malo no
 * puede hacer leer fuera) y se corta a 64 entradas encadenadas.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <stdio.h>
#include "exif.h"

typedef struct {
	const uint8_t *d;
	uint32_t n;
	int mm;			/* 1: «MM», de mayor a menor */
} tiff;

static uint32_t l16(const tiff *t, uint32_t o)
{
	if (o + 2 > t->n || o + 2 < o)
		return 0;
	return t->mm ? (uint32_t)(t->d[o] << 8 | t->d[o + 1]) : (uint32_t)(t->d[o + 1] << 8 | t->d[o]);
}

static uint32_t l32(const tiff *t, uint32_t o)
{
	if (o + 4 > t->n || o + 4 < o)
		return 0;
	if (t->mm)
		return (uint32_t)t->d[o] << 24 | (uint32_t)t->d[o + 1] << 16 | (uint32_t)t->d[o + 2] << 8 | t->d[o + 3];
	return (uint32_t)t->d[o + 3] << 24 | (uint32_t)t->d[o + 2] << 16 | (uint32_t)t->d[o + 1] << 8 | t->d[o];
}

/* lo que mide cada tipo de TIFF */
static uint32_t tam_tipo(uint32_t tipo)
{
	static const uint8_t t[] = { 0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8 };
	return tipo < sizeof t ? t[tipo] : 0;
}

/* dónde están los datos de una entrada (en ella misma si caben en 4) */
static int datos(const tiff *t, uint32_t ent, uint32_t *tipo, uint32_t *cuantos, uint32_t *donde)
{
	uint32_t tt = l16(t, ent + 2), c = l32(t, ent + 4), sz = tam_tipo(tt);

	if (!sz || c > 0x10000)
		return -1;
	*tipo = tt;
	*cuantos = c;
	*donde = sz * c <= 4 ? ent + 8 : l32(t, ent + 8);
	if (*donde > t->n || sz * c > t->n - *donde)
		return -1;
	return 0;
}

static void texto(const tiff *t, uint32_t ent, char *d, int cabe)
{
	uint32_t tipo, c, o, i;
	int k = 0;

	d[0] = 0;
	if (datos(t, ent, &tipo, &c, &o) || tipo != 2)
		return;
	for (i = 0; i < c && k < cabe - 1; i++) {
		uint8_t b = t->d[o + i];

		if (!b)
			break;
		d[k++] = (char)(b >= 32 && b < 127 ? b : (b >= 0xC0 ? b : (b >= 0x80 ? b : ' ')));
	}
	/* sin los espacios del final (las cámaras rellenan) */
	while (k > 0 && d[k - 1] == ' ')
		k--;
	d[k] = 0;
}

static uint32_t entero(const tiff *t, uint32_t ent)
{
	uint32_t tipo, c, o;

	if (datos(t, ent, &tipo, &c, &o) || !c)
		return 0;
	if (tipo == 3 || tipo == 8)
		return l16(t, o);
	if (tipo == 4 || tipo == 9)
		return l32(t, o);
	if (tipo == 1 || tipo == 7)
		return t->d[o];
	return 0;
}

static void racional(const tiff *t, uint32_t ent, int k, int *num, int *den)
{
	uint32_t tipo, c, o;

	*num = *den = 0;
	if (datos(t, ent, &tipo, &c, &o) || (tipo != 5 && tipo != 10) || (uint32_t)k >= c)
		return;
	*num = (int)l32(t, o + 8 * (uint32_t)k);
	*den = (int)l32(t, o + 8 * (uint32_t)k + 4);
	if (*num < 0 || *den < 0)
		*num = *den = 0;
}

static double grados(const tiff *t, uint32_t ent)
{
	double r = 0, f = 1;
	int k, n, d;

	for (k = 0; k < 3; k++) {
		racional(t, ent, k, &n, &d);
		if (d)
			r += (double)n / d / f;
		f *= 60;
	}
	return r;
}

static void ifd(const tiff *t, uint32_t o, mm_exif *e, int nivel)
{
	uint32_t n, i, ent;
	char ref_lat = 0, ref_lon = 0;
	uint32_t e_lat = 0, e_lon = 0, e_alt = 0;
	int alt_bajo = 0;
	char fecha_arch[24] = "";

	if (nivel > 3 || o + 2 > t->n)
		return;
	n = l16(t, o);
	if (n > 512)
		return;
	for (i = 0; i < n; i++) {
		uint32_t etq;

		ent = o + 2 + 12 * i;
		if (ent + 12 > t->n)
			return;
		etq = l16(t, ent);
		e->hay = 1;
		if (nivel == 2) {	/* la del GPS */
			char r[4];

			switch (etq) {
			case 1: texto(t, ent, r, sizeof r); ref_lat = r[0]; break;
			case 2: e_lat = ent; break;
			case 3: texto(t, ent, r, sizeof r); ref_lon = r[0]; break;
			case 4: e_lon = ent; break;
			case 5: alt_bajo = entero(t, ent) == 1; break;
			case 6: e_alt = ent; break;
			}
			continue;
		}
		switch (etq) {
		case 0x010F: texto(t, ent, e->marca, sizeof e->marca); break;
		case 0x0110: texto(t, ent, e->modelo, sizeof e->modelo); break;
		case 0x0112: e->orientacion = (int)entero(t, ent); if (e->orientacion < 1 || e->orientacion > 8) e->orientacion = 0; break;
		case 0x0131: texto(t, ent, e->programa, sizeof e->programa); break;
		case 0x0132: texto(t, ent, fecha_arch, sizeof fecha_arch); break;
		case 0x8769: ifd(t, l32(t, ent + 8), e, 1); break;
		case 0x8825: ifd(t, l32(t, ent + 8), e, 2); break;
		case 0x829A: racional(t, ent, 0, &e->exp_num, &e->exp_den); break;
		case 0x829D: racional(t, ent, 0, &e->f_num, &e->f_den); break;
		case 0x8827: e->iso = (int)entero(t, ent); break;
		case 0x9003: texto(t, ent, e->fecha, sizeof e->fecha); break;
		case 0x9209: e->flash = entero(t, ent) & 1; break;
		case 0x920A: racional(t, ent, 0, &e->focal_num, &e->focal_den); break;
		case 0xA002: e->an = (int)entero(t, ent); break;
		case 0xA003: e->al = (int)entero(t, ent); break;
		case 0xA405: e->focal35 = (int)entero(t, ent); break;
		case 0xA434: texto(t, ent, e->objetivo, sizeof e->objetivo); break;
		}
	}
	if (nivel == 0 && !e->fecha[0])
		memcpy(e->fecha, fecha_arch, sizeof e->fecha);
	if (nivel == 2 && e_lat && e_lon) {
		e->lat = grados(t, e_lat) * (ref_lat == 'S' ? -1 : 1);
		e->lon = grados(t, e_lon) * (ref_lon == 'W' ? -1 : 1);
		e->gps = 1;
		if (e_alt) {
			int a, b;

			racional(t, e_alt, 0, &a, &b);
			if (b)
				e->alt = (double)a / b * (alt_bajo ? -1 : 1);
		}
	}
}

int mm_exif_lee(const uint8_t *d, uint32_t n, mm_exif *e)
{
	tiff t;
	uint32_t i;

	memset(e, 0, sizeof *e);
	e->flash = -1;
	if (!d || n < 8)
		return -1;
	/* «Exif\0\0» delante (JPEG, WebP), o nada (HEIF y AVIF lo quitan; PNG eXIf) */
	for (i = 0; i + 8 <= n && i < 16; i++)
		if ((d[i] == 'I' && d[i + 1] == 'I' && d[i + 2] == 42 && d[i + 3] == 0) || (d[i] == 'M' && d[i + 1] == 'M' && d[i + 2] == 0 && d[i + 3] == 42))
			break;
	if (i + 8 > n || i >= 16)
		return -1;
	t.d = d + i;
	t.n = n - i;
	t.mm = d[i] == 'M';
	ifd(&t, l32(&t, 4), e, 0);
	return 0;
}

/* «1/250», «0,5», «2» */
static void fraccion(char *d, int cabe, int n, int den, int decimales)
{
	if (den <= 0) {
		d[0] = 0;
		return;
	}
	if (n > 0 && n < den && den % n == 0)
		snprintf(d, (size_t)cabe, "1/%d", den / n);
	else if (n % den == 0)
		snprintf(d, (size_t)cabe, "%d", n / den);
	else {
		char *c;

		snprintf(d, (size_t)cabe, "%.*f", decimales, (double)n / den);
		if ((c = strchr(d, '.')))
			*c = ',';
	}
}

static int linea(char *d, int cabe, int *k, const char *t)
{
	int l = (int)strlen(t);

	if (*k + l + 2 > cabe)
		return 0;
	if (*k)
		d[(*k)++] = '\n';
	memcpy(d + *k, t, (size_t)l + 1);
	*k += l;
	return 1;
}

int mm_exif_texto(const mm_exif *e, char *d, int cabe)
{
	char l[200], a[40], b[40];
	int k = 0, n = 0;

	d[0] = 0;
	if (!e->hay)
		return 0;
	if (e->marca[0] || e->modelo[0]) {
		/* sin repetir la marca si el modelo ya la lleva («Canon Canon EOS») */
		if (e->marca[0] && strncmp(e->modelo, e->marca, strlen(e->marca)))
			snprintf(l, sizeof l, "Cámara: %s %s", e->marca, e->modelo);
		else
			snprintf(l, sizeof l, "Cámara: %s", e->modelo[0] ? e->modelo : e->marca);
		n += linea(d, cabe, &k, l);
	}
	if (e->objetivo[0]) {
		snprintf(l, sizeof l, "Objetivo: %s", e->objetivo);
		n += linea(d, cabe, &k, l);
	}
	if (e->fecha[0] && strlen(e->fecha) >= 16) {
		/* «2026:11:30 18:05:12» → «30/11/2026 a las 18:05» */
		snprintf(l, sizeof l, "Hecha el %.2s/%.2s/%.4s a las %.5s", e->fecha + 8, e->fecha + 5, e->fecha, e->fecha + 11);
		n += linea(d, cabe, &k, l);
	}
	if (e->exp_den || e->f_den || e->iso) {
		int m = 0;

		l[0] = 0;
		if (e->exp_den) {
			fraccion(a, sizeof a, e->exp_num, e->exp_den, 1);
			m += snprintf(l + m, sizeof l - (size_t)m, "%s s", a);
		}
		if (e->f_den) {
			fraccion(b, sizeof b, e->f_num, e->f_den, 1);
			m += snprintf(l + m, sizeof l - (size_t)m, "%sf/%s", m ? ", " : "", b);
		}
		if (e->iso)
			m += snprintf(l + m, sizeof l - (size_t)m, "%sISO %d", m ? ", " : "", e->iso);
		snprintf(a, sizeof a, "Exposición: ");
		memmove(l + strlen(a), l, strlen(l) + 1);
		memcpy(l, a, strlen(a));
		n += linea(d, cabe, &k, l);
	}
	if (e->focal_den) {
		fraccion(a, sizeof a, e->focal_num, e->focal_den, 1);
		if (e->focal35)
			snprintf(l, sizeof l, "Distancia focal: %s mm (%d mm en 35 mm)", a, e->focal35);
		else
			snprintf(l, sizeof l, "Distancia focal: %s mm", a);
		n += linea(d, cabe, &k, l);
	}
	if (e->flash >= 0)
		n += linea(d, cabe, &k, e->flash ? "Flash: saltó" : "Flash: no saltó");
	if (e->gps) {
		char *c;

		snprintf(l, sizeof l, "Lugar: %.5f %s, %.5f %s", e->lat < 0 ? -e->lat : e->lat, e->lat < 0 ? "S" : "N",
			 e->lon < 0 ? -e->lon : e->lon, e->lon < 0 ? "O" : "E");
		while ((c = strchr(l, '.')))
			*c = ',';
		n += linea(d, cabe, &k, l);
		if (e->alt != 0) {
			snprintf(l, sizeof l, "Altitud: %.0f m", e->alt);
			n += linea(d, cabe, &k, l);
		}
	}
	if (e->programa[0]) {
		snprintf(l, sizeof l, "Programa: %s", e->programa);
		n += linea(d, cabe, &k, l);
	}
	return n;
}
