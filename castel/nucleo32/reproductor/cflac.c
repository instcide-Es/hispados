/* cflac.c - el Reproductor: el codificador de FLAC de «Copiar el CD»,
 * escrito para Hispa-DOS (cod.h). Sin pérdida: decodificado, sale el CD tal
 * cual, bit a bit (lo comprueban las pruebas, con nuestro decodificador y
 * con ffmpeg). Solo lo que hace falta para un CD: estéreo de 16 bits a
 * 44.100 Hz, bloques de 4096 tramas (el último, más corto).
 *
 * Por cada bloque: los cuatro canales posibles (izquierdo, derecho, el
 * medio y la diferencia); en cada uno, el mejor de CONSTANT, VERBATIM,
 * FIXED (órdenes 0 a 4) y LPC (la autocorrelación con la ventana de Tukey,
 * Levinson-Durbin y los coeficientes cuantizados como libFLAC); el residuo,
 * con Rice en particiones. Luego, la pareja de canales que menos ocupa
 * (independientes, izquierdo y diferencia, derecho y diferencia, medio y
 * diferencia). Los niveles 0 a 8, como los de «flac»:
 *
 *   0: solo FIXED, canales independientes      5: LPC hasta 8, particiones hasta 5 (por omisión)
 *   1: FIXED y la mejor pareja                 6: LPC hasta 8, particiones hasta 6
 *   2: FIXED probando los cinco órdenes        7: LPC hasta 12, probando los dos mejores órdenes
 *   3: LPC hasta el orden 6                    8: LPC hasta 12, probándolos todos
 *   4: LPC hasta 8, particiones hasta 4
 *
 * El STREAMINFO (las tramas, los tamaños y el MD5) se reescribe al acabar.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <math.h>
#include "cod.h"
#include "util.h"

#define BLOQUE 4096
#define MAX_LPC 12
#define MAX_PART 8
#define SALIDA_CABE (BLOQUE * 2 * 4 + 1024)

/* ---- lo que se ha decidido para un subcuadro ---- */
enum { SF_CONSTANTE, SF_TAL_CUAL, SF_FIJO, SF_LPC };
typedef struct {
	int tipo, orden, bps;
	int prec, despl;		/* (LPC) */
	i32 coef[MAX_LPC];
	int porden;			/* el orden de las particiones */
	u8 param[1 << MAX_PART];
	int ancho_param;		/* 4 o 5 */
	u32 bits;			/* lo que ocupa (estimado) */
	i32 *res;			/* el residuo (FIXED y LPC) */
} subcuadro;

typedef struct {
	md5 m;
	u32 cuadro;			/* el número del cuadro */
	u32 n;				/* las tramas que esperan en el bloque */
	i32 can[4][BLOQUE];		/* izquierdo, derecho, medio, diferencia */
	i32 res[4][2][BLOQUE];		/* el residuo de cada canal (el mejor y el que se prueba) */
	subcuadro sf[4];
	float ventana[BLOQUE];
	u32 ventana_de;			/* para qué tamaño está hecha */
	double datos_v[BLOQUE];
	u8 *sal;
	u32 min_cuadro, max_cuadro;
	int max_lpc, max_part, parejas, todos_fijos, prueba_lpc;
	u8 *comentarios;
	u32 comentarios_n;
} flac_priv;

/* ---- escribir de bit en bit ---- */
typedef struct { u8 *d; u32 n, cabe; u64 acc; int nb; int lleno; } bits_t;

static void bits(bits_t *b, u32 v, int n)
{
	if (n <= 0)
		return;
	b->acc = (b->acc << n) | (u64)(n == 32 ? v : (v & ((1u << n) - 1)));
	b->nb += n;
	while (b->nb >= 8) {
		b->nb -= 8;
		if (b->n < b->cabe)
			b->d[b->n++] = (u8)(b->acc >> b->nb);
		else
			b->lleno = 1;
	}
}

static void ceros(bits_t *b, u32 n)
{
	while (n >= 24) {
		bits(b, 0, 24);
		n -= 24;
	}
	bits(b, 0, (int)n);
}

static void al_octeto(bits_t *b)
{
	if (b->nb & 7)
		bits(b, 0, 8 - (b->nb & 7));
}

/* ---- las sumas de comprobación ---- */
static u8 crc8_t[256];
static u16 crc16_t[256];

static void tablas_crc(void)
{
	u32 i, k;

	if (crc16_t[1])
		return;
	for (i = 0; i < 256; i++) {
		u32 c = i;
		u32 d = i << 8;

		for (k = 0; k < 8; k++) {
			c = (c & 0x80) ? ((c << 1) ^ 0x07) : (c << 1);
			d = (d & 0x8000) ? ((d << 1) ^ 0x8005) : (d << 1);
		}
		crc8_t[i] = (u8)c;
		crc16_t[i] = (u16)d;
	}
}

static u8 crc8(const u8 *d, u32 n)
{
	u8 c = 0;

	while (n--)
		c = crc8_t[c ^ *d++];
	return c;
}

static u16 crc16(const u8 *d, u32 n)
{
	u16 c = 0;

	while (n--)
		c = (u16)((c << 8) ^ crc16_t[(c >> 8) ^ *d++]);
	return c;
}

/* ---- Rice ---- */
static inline u32 doblado(i32 r) { return ((u32)r << 1) ^ (u32)(r >> 31); }

/* el mejor parámetro de una partición (c muestras, s la suma de lo doblado) y lo que ocupa */
static u32 mejor_param(u32 c, u64 s, int *k_)
{
	int k = 0, mk;
	u64 mejor;

	if (!c) {
		*k_ = 0;
		return 0;
	}
	while (k < 30 && ((u64)c << (k + 1)) < s)
		k++;
	mk = k;
	mejor = (u64)c * (u32)(k + 1) + (s >> k);
	if (k > 0) {
		u64 o = (u64)c * (u32)k + (s >> (k - 1));

		if (o < mejor)
			mejor = o, mk = k - 1;
	}
	if (k < 30) {
		u64 o = (u64)c * (u32)(k + 2) + (s >> (k + 1));

		if (o < mejor)
			mejor = o, mk = k + 1;
	}
	*k_ = mk;
	return mejor > 0xFFFFFFF0u ? 0xFFFFFFF0u : (u32)mejor;
}

/* el residuo (n del bloque, los primeros «orden» no van): el mejor orden de
 * las particiones y sus parámetros, en sf; lo que ocupa, en bits */
static u32 coste_rice(const i32 *res, u32 n, int orden, int max_p, subcuadro *sf)
{
	u64 suma[1 << MAX_PART];
	int p, i, mp = max_p;
	u32 mejor = 0xFFFFFFFFu;

	/* (cada partición, entera y más larga que el orden) */
	while (mp > 0 && ((n & ((1u << mp) - 1)) || (n >> mp) <= (u32)orden))
		mp--;
	{
		u32 tam = n >> mp, j = (u32)orden, fin;
		int q;

		for (q = 0; q < (1 << mp); q++) {
			u64 s = 0;

			fin = (u32)(q + 1) * tam;
			for (; j < fin; j++)
				s += doblado(res[j]);
			suma[q] = s;
		}
	}
	for (p = mp; p >= 0; p--) {
		u32 total = 0, tam = n >> p;
		int ancho = 4, ks[1 << MAX_PART], grande = 0;

		for (i = 0; i < (1 << p); i++) {
			u32 c = tam - (i == 0 ? (u32)orden : 0);

			total += mejor_param(c, suma[i], &ks[i]);
			if (ks[i] > 14)
				grande = 1;
		}
		if (grande)
			ancho = 5;
		total += (u32)(1 << p) * (u32)ancho + 2 + 4;
		if (total < mejor) {
			mejor = total;
			sf->porden = p;
			sf->ancho_param = ancho;
			for (i = 0; i < (1 << p); i++)
				sf->param[i] = (u8)ks[i];
		}
		/* la suma de cada pareja, para el orden de menos */
		if (p > 0)
			for (i = 0; i < (1 << (p - 1)); i++)
				suma[i] = suma[2 * i] + suma[2 * i + 1];
	}
	return mejor;
}

static void escribe_rice(bits_t *b, const i32 *res, u32 n, int orden, const subcuadro *sf)
{
	int p = sf->porden, i;
	u32 tam = n >> p, j = (u32)orden;

	bits(b, sf->ancho_param == 5 ? 1 : 0, 2);
	bits(b, (u32)p, 4);
	for (i = 0; i < (1 << p); i++) {
		u32 fin = (u32)(i + 1) * tam;
		int k = sf->param[i];

		bits(b, (u32)k, sf->ancho_param);
		for (; j < fin; j++) {
			u32 u = doblado(res[j]), q = u >> k;

			if (q + 1 + (u32)k <= 32) {
				/* los q ceros, el 1 y los k de abajo, de una vez */
				if (q + 1 + (u32)k <= 24)
					bits(b, (1u << k) | (u & ((1u << k) - 1)), (int)q + 1 + k);
				else {
					ceros(b, q);
					bits(b, 1, 1);
					bits(b, u & ((1u << k) - 1), k);
				}
			} else {
				ceros(b, q);
				bits(b, 1, 1);
				bits(b, k ? (u & ((1u << k) - 1)) : 0, k);
			}
			if (b->lleno)
				return;
		}
	}
}

/* ---- FIXED ---- */
static void residuo_fijo(const i32 *x, u32 n, int orden, i32 *r)
{
	u32 i;

	for (i = 0; i < (u32)orden && i < n; i++)
		r[i] = 0;
	switch (orden) {
	case 0:
		for (i = 0; i < n; i++)
			r[i] = x[i];
		break;
	case 1:
		for (i = 1; i < n; i++)
			r[i] = x[i] - x[i - 1];
		break;
	case 2:
		for (i = 2; i < n; i++)
			r[i] = x[i] - 2 * x[i - 1] + x[i - 2];
		break;
	case 3:
		for (i = 3; i < n; i++)
			r[i] = x[i] - 3 * x[i - 1] + 3 * x[i - 2] - x[i - 3];
		break;
	case 4:
		for (i = 4; i < n; i++)
			r[i] = x[i] - 4 * x[i - 1] + 6 * x[i - 2] - 4 * x[i - 3] + x[i - 4];
		break;
	}
}

/* el orden de FIXED que menos promete (por la suma de lo absoluto) */
static int mejor_fijo(const i32 *x, u32 n)
{
	u64 s[5] = { 0, 0, 0, 0, 0 };
	u32 i;
	int k, mejor = 0;

	if (n <= 4)
		return 0;
	for (i = 4; i < n; i++) {
		i32 e0 = x[i], e1 = e0 - x[i - 1], e2 = e1 - (x[i - 1] - x[i - 2]);
		i32 e3 = e2 - (x[i - 1] - 2 * x[i - 2] + x[i - 3]);
		i32 e4 = e3 - (x[i - 1] - 3 * x[i - 2] + 3 * x[i - 3] - x[i - 4]);

		s[0] += (u32)(e0 < 0 ? -e0 : e0);
		s[1] += (u32)(e1 < 0 ? -e1 : e1);
		s[2] += (u32)(e2 < 0 ? -e2 : e2);
		s[3] += (u32)(e3 < 0 ? -e3 : e3);
		s[4] += (u32)(e4 < 0 ? -e4 : e4);
	}
	for (k = 1; k < 5; k++)
		if (s[k] < s[mejor])
			mejor = k;
	return mejor;
}

/* ---- LPC ---- */
static void haz_ventana(flac_priv *f, u32 n)
{
	/* Tukey(0,5), la de libFLAC por omisión */
	u32 i, borde = n / 4;

	for (i = 0; i < n; i++) {
		double w = 1;

		if (borde > 1 && i < borde)
			w = 0.5 - 0.5 * cos(M_PI * (double)i / (double)borde);
		else if (borde > 1 && i >= n - borde)
			w = 0.5 - 0.5 * cos(M_PI * (double)(n - 1 - i) / (double)borde);
		f->ventana[i] = (float)w;
	}
	f->ventana_de = n;
}

/* los coeficientes de cada orden (1 a max) y su error, por Levinson-Durbin */
static int levinson(const double *r, int max, double lp[MAX_LPC][MAX_LPC], double *err)
{
	double a[MAX_LPC + 1], na[MAX_LPC + 1], e = r[0];
	int i, j;

	if (e <= 0)
		return 0;
	for (i = 0; i <= MAX_LPC; i++)
		a[i] = 0;
	for (i = 1; i <= max; i++) {
		double acc = r[i], k;

		for (j = 1; j < i; j++)
			acc -= a[j] * r[i - j];
		k = acc / e;
		for (j = 1; j < i; j++)
			na[j] = a[j] - k * a[i - j];
		na[i] = k;
		for (j = 1; j <= i; j++)
			a[j] = na[j];
		e *= 1 - k * k;
		if (e < 0)
			e = 0;
		for (j = 0; j < i; j++)
			lp[i - 1][j] = a[j + 1];
		err[i - 1] = e;
	}
	return max;
}

/* cuantiza (como FLAC__lpc_quantize_coefficients); 0 si va bien */
static int cuantiza(const double *lp, int orden, int prec, i32 *q, int *despl)
{
	double cmax = 0, error = 0;
	int i, log2cmax, d;
	i32 qmax, qmin;

	prec--;
	qmax = (1 << prec) - 1;
	qmin = -(1 << prec);
	for (i = 0; i < orden; i++) {
		double c = fabs(lp[i]);

		if (c > cmax)
			cmax = c;
	}
	if (cmax <= 0)
		return -1;
	frexp(cmax, &log2cmax);
	log2cmax--;
	d = prec - log2cmax - 1;
	if (d > 15)
		d = 15;
	if (d < 0)
		return -1;
	for (i = 0; i < orden; i++) {
		double v;
		i32 k;

		error += lp[i] * (double)(1 << d);
		v = error < 0 ? -floor(-error + 0.5) : floor(error + 0.5);
		k = (i32)v;
		if (k > qmax)
			k = qmax;
		else if (k < qmin)
			k = qmin;
		error -= k;
		q[i] = k;
	}
	*despl = d;
	return 0;
}

static void residuo_lpc(const i32 *x, u32 n, const i32 *q, int orden, int despl, i32 *r, int ancho)
{
	u32 i;
	int j;

	for (i = 0; i < (u32)orden; i++)
		r[i] = 0;
	if (!ancho) {
		for (i = (u32)orden; i < n; i++) {
			i32 s = 0;
			const i32 *h = x + i - 1;

			for (j = 0; j < orden; j++)
				s += q[j] * h[-j];
			r[i] = x[i] - (s >> despl);
		}
	} else {
		for (i = (u32)orden; i < n; i++) {
			i64 s = 0;
			const i32 *h = x + i - 1;

			for (j = 0; j < orden; j++)
				s += (i64)q[j] * h[-j];
			r[i] = x[i] - (i32)(s >> despl);
		}
	}
}

/* la precisión de los coeficientes (la de libFLAC para 16 bits) */
static int precision_de(u32 n)
{
	if (n <= 192) return 7;
	if (n <= 384) return 8;
	if (n <= 576) return 9;
	if (n <= 1152) return 10;
	if (n <= 2304) return 11;
	if (n <= 4608) return 12;
	return 13;
}

static int log2_techo(u32 v)
{
	int k = 0;

	while ((1u << k) < v)
		k++;
	return k;
}

/* el mejor subcuadro de un canal (x, n muestras de bps bits): en *sf (con
 * el residuo en uno de los dos de res) */
static void analiza(flac_priv *f, const i32 *x, u32 n, int bps, subcuadro *sf, i32 *res0, i32 *res1)
{
	subcuadro prueba;
	i32 *mio = res0, *otro = res1;
	u32 i;
	int k;

	memset(sf, 0, sizeof *sf);
	sf->bps = bps;
	/* ¿constante? */
	for (i = 1; i < n && x[i] == x[0]; i++)
		;
	if (i >= n) {
		sf->tipo = SF_CONSTANTE;
		sf->bits = 8 + (u32)bps;
		return;
	}
	sf->tipo = SF_TAL_CUAL;
	sf->bits = 8 + n * (u32)bps;
	/* FIXED */
	for (k = 0; k <= 4; k++) {
		u32 c;

		if (!f->todos_fijos && k != mejor_fijo(x, n))
			continue;
		if ((u32)k >= n)
			break;
		memset(&prueba, 0, sizeof prueba);
		residuo_fijo(x, n, k, otro);
		c = 8 + (u32)k * (u32)bps + coste_rice(otro, n, k, f->max_part, &prueba);
		if (c < sf->bits) {
			i32 *t;

			prueba.tipo = SF_FIJO;
			prueba.orden = k;
			prueba.bps = bps;
			prueba.bits = c;
			prueba.res = otro;
			*sf = prueba;
			t = mio, mio = otro, otro = t;
		}
	}
	/* LPC */
	if (f->max_lpc > 0 && n > (u32)f->max_lpc * 2) {
		double r[MAX_LPC + 1], lp[MAX_LPC][MAX_LPC], err[MAX_LPC];
		int max = f->max_lpc, prec = precision_de(n), ordenes[MAX_LPC], n_ord = 0, o, l;

		if (f->ventana_de != n)
			haz_ventana(f, n);
		for (i = 0; i < n; i++)
			f->datos_v[i] = (double)x[i] * f->ventana[i];
		for (l = 0; l <= max; l++) {
			double s = 0;
			const double *d = f->datos_v;

			for (i = (u32)l; i < n; i++)
				s += d[i] * d[i - l];
			r[l] = s;
		}
		if (levinson(r, max, lp, err)) {
			/* los órdenes que se prueban: el que mejor promete (y el
			 * segundo, o todos) */
			double coste[MAX_LPC];

			for (o = 0; o < max; o++) {
				double b = err[o] > 0 ? 0.5 * log(0.5 / (double)n * err[o]) / M_LN2 : 0;

				if (b < 0)
					b = 0;
				coste[o] = b * (double)(n - (u32)o - 1) + (double)(o + 1) * (double)(prec + bps);
			}
			if (f->prueba_lpc >= max) {
				for (o = 0; o < max; o++)
					ordenes[n_ord++] = o;
			} else {
				int usado[MAX_LPC] = { 0 }, v;

				for (v = 0; v < f->prueba_lpc; v++) {
					int m = -1;

					for (o = 0; o < max; o++)
						if (!usado[o] && (m < 0 || coste[o] < coste[m]))
							m = o;
					if (m < 0)
						break;
					usado[m] = 1;
					ordenes[n_ord++] = m;
				}
			}
			for (l = 0; l < n_ord; l++) {
				int orden = ordenes[l] + 1, d, ancho;
				i32 q[MAX_LPC];
				u32 c;

				if (cuantiza(lp[ordenes[l]], orden, prec, q, &d))
					continue;
				/* (con 32 bits si no se puede pasar: si no, con 64) */
				ancho = bps + prec + log2_techo((u32)orden) > 31;
				residuo_lpc(x, n, q, orden, d, otro, ancho);
				memset(&prueba, 0, sizeof prueba);
				c = 8 + (u32)orden * (u32)bps + 4 + 5 + (u32)(orden * prec) + coste_rice(otro, n, orden, f->max_part, &prueba);
				if (c < sf->bits) {
					i32 *t;

					prueba.tipo = SF_LPC;
					prueba.orden = orden;
					prueba.bps = bps;
					prueba.prec = prec;
					prueba.despl = d;
					memcpy(prueba.coef, q, sizeof(i32) * (u32)orden);
					prueba.bits = c;
					prueba.res = otro;
					*sf = prueba;
					t = mio, mio = otro, otro = t;
				}
			}
		}
	}
}

static void escribe_sub(bits_t *b, const i32 *x, u32 n, const subcuadro *sf)
{
	u32 i;
	int bps = sf->bps;

	switch (sf->tipo) {
	case SF_CONSTANTE:
		bits(b, 0, 8);
		bits(b, (u32)x[0], bps);
		return;
	case SF_TAL_CUAL:
		bits(b, 1 << 1, 8);
		for (i = 0; i < n; i++)
			bits(b, (u32)x[i], bps);
		return;
	case SF_FIJO:
		bits(b, (u32)(8 | sf->orden) << 1, 8);
		for (i = 0; i < (u32)sf->orden; i++)
			bits(b, (u32)x[i], bps);
		escribe_rice(b, sf->res, n, sf->orden, sf);
		return;
	case SF_LPC:
		bits(b, (u32)(0x20 | (sf->orden - 1)) << 1, 8);
		for (i = 0; i < (u32)sf->orden; i++)
			bits(b, (u32)x[i], bps);
		bits(b, (u32)(sf->prec - 1), 4);
		bits(b, (u32)sf->despl, 5);
		for (i = 0; i < (u32)sf->orden; i++)
			bits(b, (u32)sf->coef[i], sf->prec);
		escribe_rice(b, sf->res, n, sf->orden, sf);
		return;
	}
}

/* el número del cuadro, como en UTF-8 */
static void numero_utf8(bits_t *b, u32 v)
{
	if (v < 0x80)
		bits(b, v, 8);
	else if (v < 0x800) {
		bits(b, 0xC0 | (v >> 6), 8);
		bits(b, 0x80 | (v & 0x3F), 8);
	} else if (v < 0x10000) {
		bits(b, 0xE0 | (v >> 12), 8);
		bits(b, 0x80 | ((v >> 6) & 0x3F), 8);
		bits(b, 0x80 | (v & 0x3F), 8);
	} else {
		bits(b, 0xF0 | (v >> 18), 8);
		bits(b, 0x80 | ((v >> 12) & 0x3F), 8);
		bits(b, 0x80 | ((v >> 6) & 0x3F), 8);
		bits(b, 0x80 | (v & 0x3F), 8);
	}
}

/* un cuadro: cabecera, dos subcuadros, la suma. «pareja»: 1 independientes,
 * 8 izquierdo y diferencia, 9 diferencia y derecho, 10 medio y diferencia;
 * tal_cual: los dos subcuadros VERBATIM (si lo otro no cupiera) */
static u32 escribe_cuadro(flac_priv *f, u32 n, int pareja, int tal_cual)
{
	bits_t b;
	int a, c;
	u32 cab;
	subcuadro tc[2];

	b.d = f->sal;
	b.n = 0;
	b.cabe = SALIDA_CABE;
	b.acc = 0;
	b.nb = 0;
	b.lleno = 0;
	switch (pareja) {
	case 8: a = 0, c = 3; break;
	case 9: a = 3, c = 1; break;
	case 10: a = 2, c = 3; break;
	default: a = 0, c = 1; pareja = 1; break;
	}
	bits(&b, 0xFFF8, 16);
	bits(&b, n == BLOQUE ? 12 : 7, 4);	/* 4096, o el tamaño detrás (16 bits) */
	bits(&b, 9, 4);				/* 44.100 Hz */
	bits(&b, (u32)pareja, 4);
	bits(&b, 4, 3);				/* 16 bits */
	bits(&b, 0, 1);
	numero_utf8(&b, f->cuadro);
	if (n != BLOQUE)
		bits(&b, n - 1, 16);
	cab = b.n;
	bits(&b, crc8(b.d, cab), 8);
	if (tal_cual) {
		memset(tc, 0, sizeof tc);
		tc[0].tipo = tc[1].tipo = SF_TAL_CUAL;
		tc[0].bps = a == 3 ? 17 : 16;
		tc[1].bps = c == 3 ? 17 : 16;
		escribe_sub(&b, f->can[a], n, &tc[0]);
		escribe_sub(&b, f->can[c], n, &tc[1]);
	} else {
		escribe_sub(&b, f->can[a], n, &f->sf[a]);
		escribe_sub(&b, f->can[c], n, &f->sf[c]);
	}
	al_octeto(&b);
	if (b.lleno)
		return 0;
	{
		u16 s = crc16(b.d, b.n);

		bits(&b, s >> 8, 8);
		bits(&b, s & 0xFF, 8);
	}
	return b.lleno ? 0 : b.n;
}

static int cuadro(codificador *cd, flac_priv *f)
{
	u32 n = f->n, i, largo, opc[4];
	int pareja, k, mejor;

	if (!n)
		return 0;
	for (i = 0; i < n; i++) {
		i32 l = f->can[0][i], r = f->can[1][i];

		f->can[2][i] = (l + r) >> 1;
		f->can[3][i] = l - r;
	}
	if (f->parejas) {
		for (k = 0; k < 4; k++)
			analiza(f, f->can[k], n, k == 3 ? 17 : 16, &f->sf[k], f->res[k][0], f->res[k][1]);
		opc[0] = f->sf[0].bits + f->sf[1].bits;
		opc[1] = f->sf[0].bits + f->sf[3].bits;
		opc[2] = f->sf[3].bits + f->sf[1].bits;
		opc[3] = f->sf[2].bits + f->sf[3].bits;
		mejor = 0;
		for (k = 1; k < 4; k++)
			if (opc[k] < opc[mejor])
				mejor = k;
		pareja = mejor == 0 ? 1 : mejor == 1 ? 8 : mejor == 2 ? 9 : 10;
	} else {
		for (k = 0; k < 2; k++)
			analiza(f, f->can[k], n, 16, &f->sf[k], f->res[k][0], f->res[k][1]);
		pareja = 1;
	}
	largo = escribe_cuadro(f, n, pareja, 0);
	if (!largo)
		largo = escribe_cuadro(f, n, 1, 1);
	if (!largo) {
		copia(cd->error, sizeof cd->error, "FLAC: el cuadro no cabe");
		return -1;
	}
	if (cod_escribe(cd, f->sal, largo))
		return -1;
	if (!f->min_cuadro || largo < f->min_cuadro)
		f->min_cuadro = largo;
	if (largo > f->max_cuadro)
		f->max_cuadro = largo;
	f->cuadro++;
	f->n = 0;
	return 0;
}

static int flac_da(codificador *cd, const i16 *pcm, u32 tramas)
{
	flac_priv *f = cd->priv;

	md5_mas(&f->m, pcm, tramas * 4);
	while (tramas) {
		u32 k = BLOQUE - f->n, i;

		if (k > tramas)
			k = tramas;
		for (i = 0; i < k; i++) {
			f->can[0][f->n + i] = pcm[2 * i];
			f->can[1][f->n + i] = pcm[2 * i + 1];
		}
		f->n += k;
		pcm += 2 * k;
		tramas -= k;
		if (f->n == BLOQUE && cuadro(cd, f))
			return -1;
	}
	return 0;
}

/* el STREAMINFO (34 octetos) */
static void info(const flac_priv *f, u64 total, const u8 suma[16], u8 *d)
{
	u32 hz = 44100;

	d[0] = BLOQUE >> 8, d[1] = BLOQUE & 0xFF;
	d[2] = BLOQUE >> 8, d[3] = BLOQUE & 0xFF;
	d[4] = (u8)(f->min_cuadro >> 16), d[5] = (u8)(f->min_cuadro >> 8), d[6] = (u8)f->min_cuadro;
	d[7] = (u8)(f->max_cuadro >> 16), d[8] = (u8)(f->max_cuadro >> 8), d[9] = (u8)f->max_cuadro;
	/* 20 bits de la frecuencia, 3 de los canales (-1), 5 de los bits (-1), 36 de las tramas */
	d[10] = (u8)(hz >> 12);
	d[11] = (u8)(hz >> 4);
	d[12] = (u8)(((hz & 0xF) << 4) | (1 << 1) | ((15 >> 4) & 1));
	d[13] = (u8)(((15 & 0xF) << 4) | (u32)((total >> 32) & 0xF));
	d[14] = (u8)(total >> 24), d[15] = (u8)(total >> 16), d[16] = (u8)(total >> 8), d[17] = (u8)total;
	memcpy(d + 18, suma, 16);
}

static int flac_acaba(codificador *cd)
{
	flac_priv *f = cd->priv;
	u8 suma[16], d[34];

	if (cuadro(cd, f))
		return -1;
	md5_acaba(&f->m, suma);
	info(f, cd->dadas, suma, d);
	if (cod_vacia(cd) || so_salta_a(cd->a, 8) || so_escribe(cd->a, d, 34)) {
		copia(cd->error, sizeof cd->error, "FLAC: no se puede rehacer el STREAMINFO");
		return -1;
	}
	return 0;
}

static void flac_suelta(codificador *cd)
{
	flac_priv *f = cd->priv;

	if (f) {
		so_suelta(f->sal);
		so_suelta(f->comentarios);
		so_suelta(f);
	}
	cd->priv = NULL;
}

int cflac_abre(codificador *cd, int nivel, const cod_etiquetas *e)
{
	flac_priv *f = so_pide(sizeof *f);
	u8 cab[4], d[34], suma[16];
	static const u8 relleno[1024];

	if (!f) {
		copia(cd->error, sizeof cd->error, "FLAC: no hay memoria");
		return -1;
	}
	memset(f, 0, sizeof *f);
	cd->priv = f;
	cd->da = flac_da;
	cd->acaba = flac_acaba;
	cd->suelta = flac_suelta;
	f->sal = so_pide(SALIDA_CABE);
	if (!f->sal) {
		copia(cd->error, sizeof cd->error, "FLAC: no hay memoria");
		return -1;
	}
	tablas_crc();
	md5_empieza(&f->m);
	if (nivel < 0)
		nivel = 0;
	if (nivel > 8)
		nivel = 8;
	{
		static const signed char lpc[9] = { 0, 0, 0, 6, 8, 8, 8, 12, 12 };
		static const signed char part[9] = { 3, 3, 3, 3, 4, 5, 6, 6, 6 };
		static const signed char pr[9] = { 0, 0, 0, 1, 1, 1, 1, 2, 12 };

		f->max_lpc = lpc[nivel];
		f->max_part = part[nivel];
		f->prueba_lpc = pr[nivel];
		f->parejas = nivel >= 1;
		f->todos_fijos = nivel == 2;
	}
	f->comentarios = cod_comentarios(e, "Hispa-DOS Reproductor (FLAC propio) 1.0", &f->comentarios_n);
	/* «fLaC», el STREAMINFO (luego se rehace), los comentarios y un relleno */
	memset(suma, 0, sizeof suma);
	info(f, cd->tramas, suma, d);
	if (cod_escribe(cd, "fLaC", 4))
		return -1;
	cab[0] = 0, cab[1] = 0, cab[2] = 0, cab[3] = 34;
	if (cod_escribe(cd, cab, 4) || cod_escribe(cd, d, 34))
		return -1;
	if (f->comentarios) {
		cab[0] = 4;
		cab[1] = (u8)(f->comentarios_n >> 16), cab[2] = (u8)(f->comentarios_n >> 8), cab[3] = (u8)f->comentarios_n;
		if (cod_escribe(cd, cab, 4) || cod_escribe(cd, f->comentarios, f->comentarios_n))
			return -1;
	}
	cab[0] = 0x80 | 1;
	cab[1] = 0, cab[2] = sizeof relleno >> 8, cab[3] = sizeof relleno & 0xFF;
	if (cod_escribe(cd, cab, 4) || cod_escribe(cd, relleno, sizeof relleno))
		return -1;
	return 0;
}
