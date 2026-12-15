/* ttf_vale.h - las TrueType sin fiarse de ellas: LA comprobación (una sola)
 * de una letra TrueType y de cada uno de sus glifos antes de dársela a
 * stb_truetype (terceros/stb), que no mira ningún límite: sus tablas dentro
 * del archivo, loca en orden y dentro de glyf, y de cada glifo todo lo que
 * stb va a leer para dibujarlo (los puntos, las banderas y las x y las y de
 * un glifo simple; los componentes de un compuesto, solo los que stb sabe
 * leer, con un tope de hondura y otro del TOTAL de componentes y de puntos).
 * Y el glifo de una letra Unicode por la tabla cmap, mirando los límites
 * (stbtt_FindGlyphIndex no los mira).
 *
 * La usan la oficina (oficina/comun/ttf.c: Pluma, Cuentas, Pintura...),
 * Hispa-PDF (pdf/fuente.c: también las miniaturas de los PDF) y el
 * Navegador (w32/surf/letra.c: las letras de la web). (AUDITORÍA 0.8.28,
 * T2: en la 0.8.28 Hispa-PDF tenía su copia, sin el arreglo de la oficina.)
 * Va entera en la cabecera (funciones «static»): cada programa la compila
 * con lo suyo, sin C aparte que añadir a sus listas. Sin biblioteca de C.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef TTF_VALE_H
#define TTF_VALE_H
#include <stdint.h>

/* lo que se sabe de una letra comprobada (ttv_abre) */
typedef struct {
	const uint8_t *d;
	uint32_t n;
	uint32_t n_glifos, loca, glyf, glyf_n, loca_larga;
	uint32_t head, hhea, hmtx, maxp, cmap, cmap_n;
} ttv;

/* (AUDITORÍA 0.8.28, T4) los topes de un glifo, con todo lo de dentro: la
 * hondura de los compuestos (stb se llama a sí mismo sin tope), y el total
 * de componentes y de puntos (stb junta todos los puntos de un compuesto:
 * 64 componentes en 4 niveles eran 16 millones de glifos que mirar y dibujar) */
#define TTV_HONDO 4
#define TTV_COMPONENTES 256
#define TTV_PUNTOS 65536u

static inline uint32_t ttv_rd16(const uint8_t *d, uint32_t n, uint32_t o)
{
	return o + 2 <= n && o + 2 > o ? (uint32_t)d[o] << 8 | d[o + 1] : 0;
}

static inline uint32_t ttv_rd32(const uint8_t *d, uint32_t n, uint32_t o)
{
	return o + 4 <= n && o + 4 > o ? (uint32_t)d[o] << 24 | (uint32_t)d[o + 1] << 16 | (uint32_t)d[o + 2] << 8 | d[o + 3] : 0;
}

/* una tabla: su sitio y lo que mide (0 si no está o se sale) */
static inline uint32_t ttv_tabla(const uint8_t *d, uint32_t n, const char *nombre, uint32_t *largo)
{
	uint32_t nt = ttv_rd16(d, n, 4), i;

	*largo = 0;
	if (12 + 16 * nt > n)
		return 0;
	for (i = 0; i < nt; i++) {
		const uint8_t *r = d + 12 + 16 * i;
		uint32_t off = ttv_rd32(d, n, 12 + 16 * i + 8), l = ttv_rd32(d, n, 12 + 16 * i + 12);

		if (r[0] == (uint8_t)nombre[0] && r[1] == (uint8_t)nombre[1] && r[2] == (uint8_t)nombre[2] && r[3] == (uint8_t)nombre[3]) {
			if (off > n || l > n - off)
				return 0;
			*largo = l;
			return off;
		}
	}
	return 0;
}

/* comprueba la letra (d, n) para stb (stbtt_InitFont(.., d, 0), y lo que
 * lee luego de head, hhea, hmtx, maxp, loca, glyf y la cabecera de cmap):
 * 1 si se puede usar (y rellena v). Solo las TrueType de una pieza (glyf);
 * ni las CFF ni las colecciones */
static inline int ttv_abre(ttv *v, const uint8_t *d, uint32_t n)
{
	uint32_t l, head, hhea, hmtx, maxp, loca, glyf, cmap, lh, lx, ll, lg, lm, lc, nl, ng, i, nt, larga, antes = 0;

	if (!d || n < 12)
		return 0;
	nt = ttv_rd16(d, n, 4);
	if (nt == 0 || 12 + 16 * nt > n)
		return 0;
	for (i = 0; i < nt; i++) {
		uint32_t off = ttv_rd32(d, n, 12 + 16 * i + 8), largo = ttv_rd32(d, n, 12 + 16 * i + 12);

		if (off > n || largo > n - off)
			return 0;
	}
	head = ttv_tabla(d, n, "head", &l);
	if (!head || l < 54)
		return 0;
	hhea = ttv_tabla(d, n, "hhea", &lh);
	hmtx = ttv_tabla(d, n, "hmtx", &lx);
	maxp = ttv_tabla(d, n, "maxp", &lm);
	loca = ttv_tabla(d, n, "loca", &ll);
	glyf = ttv_tabla(d, n, "glyf", &lg);
	cmap = ttv_tabla(d, n, "cmap", &lc);
	if (!hhea || lh < 36 || !hmtx || !maxp || lm < 6 || !loca || !glyf || !cmap || lc < 4)
		return 0;
	ng = ttv_rd16(d, n, maxp + 4);
	nl = ttv_rd16(d, n, hhea + 34);
	if (ng == 0 || nl == 0 || nl > ng)
		return 0;
	if ((uint64_t)4 * nl + 2 * (uint64_t)(ng - nl) > lx)
		return 0;
	larga = ttv_rd16(d, n, head + 50);
	if (larga > 1)
		return 0;
	if ((uint64_t)(ng + 1) * (larga ? 4 : 2) > ll)
		return 0;
	if (4 + 8 * ttv_rd16(d, n, cmap + 2) > lc)
		return 0;
	/* loca: en orden y dentro de glyf */
	for (i = 0; i <= ng; i++) {
		uint32_t x = larga ? ttv_rd32(d, n, loca + 4 * i) : 2 * ttv_rd16(d, n, loca + 2 * i);

		if (x < antes || x > lg)
			return 0;
		antes = x;
	}
	v->d = d;
	v->n = n;
	v->n_glifos = ng;
	v->loca = loca;
	v->glyf = glyf;
	v->glyf_n = lg;
	v->loca_larga = larga;
	v->head = head;
	v->hhea = hhea;
	v->hmtx = hmtx;
	v->maxp = maxp;
	v->cmap = cmap;
	v->cmap_n = lc;
	return 1;
}

/* dónde empieza y acaba el glifo g en el archivo (a == b: vacío) */
static inline void ttv_glifo_sitio(const ttv *v, uint32_t g, uint32_t *a, uint32_t *b)
{
	*a = v->loca_larga ? ttv_rd32(v->d, v->n, v->loca + 4 * g) : 2 * ttv_rd16(v->d, v->n, v->loca + 2 * g);
	*b = v->loca_larga ? ttv_rd32(v->d, v->n, v->loca + 4 * g + 4) : 2 * ttv_rd16(v->d, v->n, v->loca + 2 * g + 2);
}

static inline int ttv__glifo(const ttv *v, uint32_t g, int hondo, uint32_t *comp, uint32_t *pts)
{
	const uint8_t *d = v->d;
	uint32_t n = v->n, a, b, p, fin;
	int nc;

	if (g >= v->n_glifos || hondo > TTV_HONDO)
		return 0;
	ttv_glifo_sitio(v, g, &a, &b);
	if (a == b)
		return 1;	/* (vacío) */
	if (b < a || b - a < 10)
		return 0;
	/* (AUDITORÍA 0.8.28, T2) y dentro del ARCHIVO: ttv_rd16 da 0 fuera de
	 * él y aquí todo parecería bien, pero stb lo lee tal cual */
	if ((uint64_t)v->glyf + b > n)
		return 0;
	p = v->glyf + a;
	fin = v->glyf + b;
	nc = (int)(int16_t)ttv_rd16(d, n, p);
	if (nc >= 0) {
		uint32_t q = p + 10, puntos, ins, i, xs = 0, ys = 0, ultimo = 0;

		if (q + 2 * (uint32_t)nc + 2 > fin)
			return 0;
		for (i = 0; i < (uint32_t)nc; i++) {
			uint32_t e = ttv_rd16(d, n, q + 2 * i);

			if (i && e < ultimo)
				return 0;
			ultimo = e;
		}
		puntos = nc ? ultimo + 1 : 0;
		*pts += puntos;
		if (*pts > TTV_PUNTOS)
			return 0;
		ins = ttv_rd16(d, n, q + 2 * (uint32_t)nc);
		q += 2 * (uint32_t)nc + 2 + ins;
		/* las banderas (con sus repeticiones) y lo que miden las x y las y */
		for (i = 0; i < puntos;) {
			uint32_t fl, rep = 1;

			if (q >= fin)
				return 0;
			fl = d[q++];
			if (fl & 8) {
				if (q >= fin)
					return 0;
				rep += d[q++];
			}
			if (i + rep > puntos)
				rep = puntos - i;	/* (stb para en los puntos) */
			xs += rep * ((fl & 2) ? 1 : (fl & 16) ? 0 : 2);
			ys += rep * ((fl & 4) ? 1 : (fl & 32) ? 0 : 2);
			i += rep;
		}
		return (uint64_t)q + xs + ys <= fin;
	} else {
		uint32_t q = p + 10, fl;

		do {
			uint32_t sub;

			if (q + 4 > fin || ++*comp > TTV_COMPONENTES)
				return 0;
			fl = ttv_rd16(d, n, q);
			sub = ttv_rd16(d, n, q + 2);
			/* (AUDITORÍA 0.8.28, T2) sin ARGS_ARE_XY_VALUES (2), puntos que
			 * casan: stb no los sabe leer y no avanza por sus dos números, así
			 * que lee lo de detrás como otro componente (un glifo cualquiera
			 * que aquí nunca se ha comprobado, y fuera del archivo): no vale */
			if (!(fl & 2))
				return 0;
			q += 4 + ((fl & 1) ? 4 : 2);
			if (fl & 8)
				q += 2;
			else if (fl & 0x40)
				q += 4;
			else if (fl & 0x80)
				q += 8;
			if (q > fin)
				return 0;
			/* (cada componente, con su árbol entero: lo que se haya visto
			 * antes no vale aquí, que la hondura y los totales son de ESTE
			 * glifo; los topes hacen que esto acabe pronto) */
			if (sub == g || !ttv__glifo(v, sub, hondo + 1, comp, pts))
				return 0;
		} while (fl & 0x20);
		return 1;
	}
}

/* ¿stb puede dibujar el glifo g? (stbtt_GetGlyphShape, stbtt_GetGlyphBox y
 * lo que los usa). Quien la llama guarda la respuesta si quiere (cada
 * llamada mira el glifo con todos sus componentes, acotada por los topes) */
static inline int ttv_glifo_vale(const ttv *v, uint32_t g)
{
	uint32_t comp = 0, pts = 0;

	return ttv__glifo(v, g, 0, &comp, &pts);
}

/* el glifo del carácter c en la subtabla cmap que empieza en «off» del
 * archivo (formatos 0, 4, 6 y 12), mirando los límites; 0 si no está */
static inline uint32_t ttv_cmap_busca(const uint8_t *d, uint32_t n, uint32_t off, uint32_t c)
{
	uint32_t f;

	if (!off || off >= n)
		return 0;
	f = ttv_rd16(d, n, off);
	if (f == 0)
		return c < 256 && off + 6 + c < n ? d[off + 6 + c] : 0;
	if (f == 6) {
		uint32_t primero = ttv_rd16(d, n, off + 6), cuantos = ttv_rd16(d, n, off + 8);

		if (c < primero || c >= primero + cuantos)
			return 0;
		return ttv_rd16(d, n, off + 10 + 2 * (c - primero));
	}
	if (f == 4) {
		uint32_t seg2 = ttv_rd16(d, n, off + 6), segs = seg2 / 2, i;
		uint32_t fines = off + 14, inis = fines + seg2 + 2, deltas = inis + seg2, rangos = deltas + seg2;

		if (c > 0xFFFF || rangos + seg2 > n)
			return 0;
		for (i = 0; i < segs; i++) {
			uint32_t fin_ = ttv_rd16(d, n, fines + 2 * i), ini = ttv_rd16(d, n, inis + 2 * i);

			if (c > fin_)
				continue;
			if (c < ini)
				return 0;
			{
				uint32_t delta = ttv_rd16(d, n, deltas + 2 * i), ro = ttv_rd16(d, n, rangos + 2 * i), g;

				if (!ro)
					return (c + delta) & 0xFFFF;
				g = ttv_rd16(d, n, rangos + 2 * i + ro + 2 * (c - ini));
				return g ? (g + delta) & 0xFFFF : 0;
			}
		}
		return 0;
	}
	if (f == 12) {
		uint32_t grupos = ttv_rd32(d, n, off + 12), i;

		if (grupos > (n - off) / 12)
			return 0;
		for (i = 0; i < grupos; i++) {
			uint32_t a = ttv_rd32(d, n, off + 16 + 12 * i), b = ttv_rd32(d, n, off + 20 + 12 * i), g = ttv_rd32(d, n, off + 24 + 12 * i);

			if (c >= a && c <= b)
				return g + (c - a);
		}
	}
	return 0;
}

/* la subtabla de Unicode de cmap (3,10 > 3,1 > 0,x > 3,0): su sitio en el
 * archivo, o 0 */
static inline uint32_t ttv_cmap_unicode(const ttv *v)
{
	uint32_t k = ttv_rd16(v->d, v->n, v->cmap + 2), mejor = 0, prio = 0, i;

	for (i = 0; i < k; i++) {
		uint32_t r = v->cmap + 4 + 8 * i, pl = ttv_rd16(v->d, v->n, r), en = ttv_rd16(v->d, v->n, r + 2), off = ttv_rd32(v->d, v->n, r + 4), p = 0;

		if (off >= v->cmap_n)
			continue;
		if (pl == 3 && en == 10)
			p = 4;
		else if (pl == 3 && en == 1)
			p = 3;
		else if (pl == 0)
			p = 2;
		else if (pl == 3 && en == 0)
			p = 1;
		if (p > prio) {
			prio = p;
			mejor = v->cmap + off;
		}
	}
	return mejor;
}

/* el glifo de la letra Unicode c (0: no la tiene; o el número no es de un glifo) */
static inline uint32_t ttv_glifo_de(const ttv *v, uint32_t cmap_uni, uint32_t c)
{
	uint32_t g = ttv_cmap_busca(v->d, v->n, cmap_uni, c);

	return g < v->n_glifos ? g : 0;
}

#endif
