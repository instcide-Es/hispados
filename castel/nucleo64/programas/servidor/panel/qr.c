/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/qr.c - el Panel Hispa: el código QR del
 * alta del 2FA (la dirección otpauth://totp/...), escrito desde la norma
 * ISO/IEC 18004: modo de octetos, corrección M, versiones 1 a 10 (hasta 213
 * octetos: de sobra para una dirección otpauth), Reed-Solomon en GF(256) con
 * x^8+x^4+x^3+x^2+1, las ocho máscaras con su penalización, y la información
 * de formato (BCH 15,5) y de versión (BCH 18,6). Sale en SVG (la página) o
 * con medios cuadros (la consola). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "comun.h"

/* por versión (1-10), con la corrección M: los de corrección de cada bloque,
 * y los bloques: n1 de d1 octetos de datos, n2 de d1+1 */
static const struct { uint8_t ec, n1, d1, n2; } TAB[11] = {
	{ 0, 0, 0, 0 }, { 10, 1, 16, 0 }, { 16, 1, 28, 0 }, { 26, 1, 44, 0 }, { 18, 2, 32, 0 }, { 24, 2, 43, 0 },
	{ 16, 4, 27, 0 }, { 18, 4, 31, 0 }, { 22, 2, 38, 2 }, { 22, 3, 36, 2 }, { 26, 4, 43, 1 },
};
static const uint8_t ALIN[11][3] = {
	{ 0 }, { 0 }, { 6, 18 }, { 6, 22 }, { 6, 26 }, { 6, 30 }, { 6, 34 }, { 6, 22, 38 }, { 6, 24, 42 }, { 6, 26, 46 }, { 6, 28, 50 },
};

/* ---- GF(256) y Reed-Solomon ---- */
static uint8_t gf_mul(uint8_t a, uint8_t b)
{
	uint8_t r = 0;
	while (b) {
		if (b & 1)
			r ^= a;
		b >>= 1;
		a = (uint8_t)((a << 1) ^ ((a & 0x80) ? 0x1d : 0));
	}
	return r;
}

/* el polinomio generador de grado n (los coeficientes, sin el 1 de delante) */
static void rs_gen(int n, uint8_t *g)
{
	uint8_t raiz = 1;
	int i, j;
	memset(g, 0, n);
	g[n - 1] = 1;
	for (i = 0; i < n; i++) {
		for (j = 0; j < n; j++) {
			g[j] = gf_mul(g[j], raiz);
			if (j + 1 < n)
				g[j] ^= g[j + 1];
		}
		raiz = gf_mul(raiz, 2);
	}
}

static void rs_resto(const uint8_t *d, int nd, const uint8_t *g, int n, uint8_t *r)
{
	int i, j;
	memset(r, 0, n);
	for (i = 0; i < nd; i++) {
		uint8_t f = d[i] ^ r[0];
		memmove(r, r + 1, n - 1);
		r[n - 1] = 0;
		for (j = 0; j < n; j++)
			r[j] ^= gf_mul(g[j], f);
	}
}

/* ---- la matriz ---- */
typedef struct {
	int lado;
	uint8_t m[QR_MAX][QR_MAX];	/* 1 oscuro */
	uint8_t f[QR_MAX][QR_MAX];	/* 1 de función (no se enmascara) */
} mat;

static void pon(mat *q, int x, int y, int v)
{
	q->m[y][x] = (uint8_t)(v != 0);
	q->f[y][x] = 1;
}

static void buscador(mat *q, int cx, int cy)
{
	int dx, dy;
	for (dy = -4; dy <= 4; dy++)
		for (dx = -4; dx <= 4; dx++) {
			int x = cx + dx, y = cy + dy, d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
			if (x >= 0 && x < q->lado && y >= 0 && y < q->lado)
				pon(q, x, y, d != 2 && d != 4);
		}
}

static void alineacion(mat *q, int cx, int cy)
{
	int dx, dy;
	for (dy = -2; dy <= 2; dy++)
		for (dx = -2; dx <= 2; dx++) {
			int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
			pon(q, cx + dx, cy + dy, d != 1);
		}
}

static void formato(mat *q, int mascara)
{
	int datos = (0 << 3) | mascara, r = datos, i, bits, n = q->lado;	/* M = 00 */
	for (i = 0; i < 10; i++)
		r = (r << 1) ^ ((r >> 9) * 0x537);
	bits = ((datos << 10) | r) ^ 0x5412;
	for (i = 0; i <= 5; i++)
		pon(q, 8, i, bits >> i & 1);
	pon(q, 8, 7, bits >> 6 & 1);
	pon(q, 8, 8, bits >> 7 & 1);
	pon(q, 7, 8, bits >> 8 & 1);
	for (i = 9; i < 15; i++)
		pon(q, 14 - i, 8, bits >> i & 1);
	for (i = 0; i < 8; i++)
		pon(q, n - 1 - i, 8, bits >> i & 1);
	for (i = 8; i < 15; i++)
		pon(q, 8, n - 15 + i, bits >> i & 1);
	pon(q, 8, n - 8, 1);
}

static void funciones(mat *q, int v)
{
	int n = q->lado, i, j, na = 0;
	for (i = 0; i < n; i++) {
		pon(q, 6, i, i % 2 == 0);
		pon(q, i, 6, i % 2 == 0);
	}
	buscador(q, 3, 3);
	buscador(q, n - 4, 3);
	buscador(q, 3, n - 4);
	while (na < 3 && ALIN[v][na])
		na++;
	for (i = 0; i < na; i++)
		for (j = 0; j < na; j++)
			if (!((i == 0 && j == 0) || (i == 0 && j == na - 1) || (i == na - 1 && j == 0)))
				alineacion(q, ALIN[v][i], ALIN[v][j]);
	formato(q, 0);		/* (reserva el sitio; luego, el de verdad) */
	if (v >= 7) {
		int r = v, bits;
		for (i = 0; i < 12; i++)
			r = (r << 1) ^ ((r >> 11) * 0x1f25);
		bits = v << 12 | r;
		for (i = 0; i < 18; i++) {
			int b = bits >> i & 1, a = n - 11 + i % 3, c = i / 3;
			pon(q, a, c, b);
			pon(q, c, a, b);
		}
	}
}

static int mascara_toca(int k, int x, int y)
{
	switch (k) {
	case 0: return (x + y) % 2 == 0;
	case 1: return y % 2 == 0;
	case 2: return x % 3 == 0;
	case 3: return (x + y) % 3 == 0;
	case 4: return (x / 3 + y / 2) % 2 == 0;
	case 5: return x * y % 2 + x * y % 3 == 0;
	case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
	default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
	}
}

static void enmascara(mat *q, int k)
{
	int x, y;
	for (y = 0; y < q->lado; y++)
		for (x = 0; x < q->lado; x++)
			if (!q->f[y][x] && mascara_toca(k, x, y))
				q->m[y][x] ^= 1;
}

/* la penalización (las cuatro reglas de la norma) */
static long penaliza(const mat *q)
{
	int n = q->lado, x, y, d, oscuros = 0;
	long p = 0;
	for (d = 0; d < 2; d++)
		for (y = 0; y < n; y++) {
			int racha = 0, ant = -1;
			for (x = 0; x < n; x++) {
				int v = d ? q->m[x][y] : q->m[y][x];
				if (v == ant)
					racha++;
				else {
					if (racha >= 5)
						p += 3 + racha - 5;
					racha = 1;
					ant = v;
				}
			}
			if (racha >= 5)
				p += 3 + racha - 5;
			/* 1011101 con cuatro claros a un lado */
			for (x = 0; x + 11 <= n; x++) {
				static const uint8_t a[11] = { 1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0 }, b[11] = { 0, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1 };
				int k, ia = 1, ib = 1;
				for (k = 0; k < 11; k++) {
					int v = d ? q->m[x + k][y] : q->m[y][x + k];
					ia &= v == a[k];
					ib &= v == b[k];
				}
				p += 40 * (ia + ib);
			}
		}
	for (y = 0; y + 1 < n; y++)
		for (x = 0; x + 1 < n; x++) {
			int v = q->m[y][x];
			if (q->m[y][x + 1] == v && q->m[y + 1][x] == v && q->m[y + 1][x + 1] == v)
				p += 3;
		}
	for (y = 0; y < n; y++)
		for (x = 0; x < n; x++)
			oscuros += q->m[y][x];
	{
		int pc = oscuros * 100 / (n * n), k = abs(pc - 50) / 5;
		p += 10 * k;
	}
	return p;
}

int qr_haz(const char *texto, uint8_t salida[QR_MAX][QR_MAX])
{
	size_t nt = strlen(texto);
	int v, i, j, k;
	uint8_t datos[400], todo[400], g[32], ec[5][32];
	int ndatos = 0, ntodo = 0, bits = 0;
	mat q, mejor;
	long pmejor = -1;
	for (v = 1; v <= 10; v++) {
		int cap = TAB[v].n1 * TAB[v].d1 + TAB[v].n2 * (TAB[v].d1 + 1);
		int largo = 4 + (v < 10 ? 8 : 16) + 8 * (int)nt;
		if (largo <= cap * 8)
			break;
	}
	if (v > 10)
		return 0;
	ndatos = TAB[v].n1 * TAB[v].d1 + TAB[v].n2 * (TAB[v].d1 + 1);
	memset(datos, 0, sizeof datos);
	/* los bits: 0100, la cuenta, los octetos, el terminador y el relleno */
#define BITS(val, n) do { int _b; for (_b = (n) - 1; _b >= 0; _b--, bits++) if ((val) >> _b & 1) datos[bits >> 3] |= (uint8_t)(0x80 >> (bits & 7)); } while (0)
	BITS(4, 4);
	BITS((int)nt, v < 10 ? 8 : 16);
	for (i = 0; i < (int)nt; i++)
		BITS((unsigned char)texto[i], 8);
	{
		int t = ndatos * 8 - bits;
		if (t > 4)
			t = 4;
		bits += t;
	}
	bits = (bits + 7) / 8 * 8;
	for (i = bits / 8, k = 0; i < ndatos; i++, k++)
		datos[i] = k % 2 ? 0x11 : 0xec;
#undef BITS
	/* los bloques, su corrección, y entrelazados */
	{
		int nb = TAB[v].n1 + TAB[v].n2, ne = TAB[v].ec, ini[5], lon[5], maxl = 0;
		rs_gen(ne, g);
		for (i = 0, k = 0; i < nb; i++) {
			lon[i] = TAB[v].d1 + (i >= TAB[v].n1);
			ini[i] = k;
			k += lon[i];
			if (lon[i] > maxl)
				maxl = lon[i];
			rs_resto(datos + ini[i], lon[i], g, ne, ec[i]);
		}
		for (j = 0; j < maxl; j++)
			for (i = 0; i < nb; i++)
				if (j < lon[i])
					todo[ntodo++] = datos[ini[i] + j];
		for (j = 0; j < ne; j++)
			for (i = 0; i < nb; i++)
				todo[ntodo++] = ec[i][j];
	}
	/* la matriz: las funciones y los datos en zigzag */
	memset(&q, 0, sizeof q);
	q.lado = 17 + 4 * v;
	funciones(&q, v);
	{
		int n = q.lado, der, vert, b = 0;
		for (der = n - 1; der >= 1; der -= 2) {
			if (der == 6)
				der = 5;
			for (vert = 0; vert < n; vert++)
				for (j = 0; j < 2; j++) {
					int x = der - j, arriba = ((der + 1) & 2) == 0, y = arriba ? n - 1 - vert : vert;
					if (!q.f[y][x] && b < ntodo * 8) {
						q.m[y][x] = todo[b >> 3] >> (7 - (b & 7)) & 1;
						b++;
					}
				}
		}
	}
	/* la mejor de las ocho máscaras */
	for (k = 0; k < 8; k++) {
		mat t = q;
		long p;
		enmascara(&t, k);
		formato(&t, k);
		p = penaliza(&t);
		if (pmejor < 0 || p < pmejor) {
			pmejor = p;
			mejor = t;
		}
	}
	for (i = 0; i < mejor.lado; i++)
		memcpy(salida[i], mejor.m[i], mejor.lado);
	return mejor.lado;
}

char *qr_svg(const char *texto)
{
	static uint8_t m[QR_MAX][QR_MAX];
	int n = qr_haz(texto, m), x, y, b = 4;
	jb j;
	if (!n)
		return 0;
	jb_ini(&j);
	jb_fmt(&j, "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %d %d\" shape-rendering=\"crispEdges\" role=\"img\" aria-label=\"Código QR para la aplicación del segundo paso\">"
		   "<rect width=\"100%%\" height=\"100%%\" fill=\"#fff\"/><path fill=\"#000\" d=\"", n + 2 * b, n + 2 * b);
	for (y = 0; y < n; y++)
		for (x = 0; x < n; x++)
			if (m[y][x])
				jb_fmt(&j, "M%d %dh1v1h-1z", x + b, y + b);
	jb_txt(&j, "\"/></svg>");
	return j.mal ? (jb_lib(&j), (char *)0) : j.d;
}

char *qr_texto(const char *texto)
{
	static uint8_t m[QR_MAX][QR_MAX];
	int n = qr_haz(texto, m), x, y, b = 2;
	jb j;
	if (!n)
		return 0;
	jb_ini(&j);
	/* claro sobre oscuro de la consola: lo «claro» del QR, con bloques */
	for (y = -b; y < n + b; y += 2) {
		for (x = -b; x < n + b; x++) {
			int a = (y >= 0 && y < n && x >= 0 && x < n) ? m[y][x] : 0;
			int c = (y + 1 >= 0 && y + 1 < n && x >= 0 && x < n) ? m[y + 1][x] : 0;
			if (y + 1 >= n + b)
				c = 1;
			jb_txt(&j, !a && !c ? "\xe2\x96\x88" : !a ? "\xe2\x96\x80" : !c ? "\xe2\x96\x84" : " ");
		}
		jb_txt(&j, "\n");
	}
	return j.mal ? (jb_lib(&j), (char *)0) : j.d;
}
