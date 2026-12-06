/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/mlkem768.c - ML-KEM-768 (FIPS 203, agosto de 2024),
 * escrito desde la norma (no copiado de ninguna biblioteca), con su Keccak
 * (FIPS 202: SHA3-256, SHA3-512, SHAKE128 y SHAKE256). Es lo poscuántico del
 * intercambio de claves híbrido de SSH «mlkem768x25519-sha256» (el de OpenSSH
 * 9.9 en adelante): ver ssh.c (con SSH_MLKEM).
 *
 *  - Sin ramas ni accesos a memoria que dependan de lo secreto: la reducción
 *    módulo q, de Barrett (sin dividir), y en el desencapsulado la elección
 *    entre la clave buena y la del «rechazo implícito», por máscara.
 *  - El encapsulado mira la clave pública como pide la norma (7.2: que
 *    ByteEncode12(ByteDecode12(ek)) sea ek: todos los coeficientes < q).
 *  - mlkem_prueba(): una vuelta entera (clave, encapsular, desencapsular, la
 *    misma clave; y con el texto cifrado cambiado, otra: la del rechazo).
 */
#include <stdint.h>
#include <string.h>
#include "mlkem768.h"

#define N 256
#define Q 3329
#define K 3
#define ETA1 2
#define ETA2 2
#define DU 10
#define DV 4

/* ---- Keccak-f[1600] (FIPS 202) ---- */
static const uint64_t RC[24] = {
	0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL, 0x8000000080008000ULL,
	0x000000000000808bULL, 0x0000000080000001ULL, 0x8000000080008081ULL, 0x8000000000008009ULL,
	0x000000000000008aULL, 0x0000000000000088ULL, 0x0000000080008009ULL, 0x000000008000000aULL,
	0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL, 0x8000000000008003ULL,
	0x8000000000008002ULL, 0x8000000000000080ULL, 0x000000000000800aULL, 0x800000008000000aULL,
	0x8000000080008081ULL, 0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL,
};
static const unsigned ROT[25] = { 0, 1, 62, 28, 27, 36, 44, 6, 55, 20, 3, 10, 43, 25, 39, 41, 45, 15, 21, 8, 18, 2, 61, 56, 14 };

static uint64_t rol(uint64_t x, unsigned n)
{
	return n ? (x << n) | (x >> (64 - n)) : x;
}

static void keccak(uint64_t a[25])
{
	int r, x, y;
	uint64_t c[5], d, b[25];
	for (r = 0; r < 24; r++) {
		for (x = 0; x < 5; x++)
			c[x] = a[x] ^ a[x + 5] ^ a[x + 10] ^ a[x + 15] ^ a[x + 20];
		for (x = 0; x < 5; x++) {
			d = c[(x + 4) % 5] ^ rol(c[(x + 1) % 5], 1);
			for (y = 0; y < 25; y += 5)
				a[y + x] ^= d;
		}
		/* rho y pi: B[y, 2x+3y] = rot(A[x, y]) */
		for (x = 0; x < 5; x++)
			for (y = 0; y < 5; y++)
				b[y + 5 * ((2 * x + 3 * y) % 5)] = rol(a[x + 5 * y], ROT[x + 5 * y]);
		for (y = 0; y < 25; y += 5)
			for (x = 0; x < 5; x++)
				a[y + x] = b[y + x] ^ (~b[y + (x + 1) % 5] & b[y + (x + 2) % 5]);
		a[0] ^= RC[r];
	}
}

typedef struct {
	uint64_t a[25];
	unsigned tasa, pos;	/* octetos por bloque; dónde se va */
} esponja;

static void esp_inicia(esponja *e, unsigned tasa)
{
	memset(e, 0, sizeof *e);
	e->tasa = tasa;
}

static void esp_absorbe(esponja *e, const uint8_t *d, size_t n)
{
	while (n--) {
		e->a[e->pos / 8] ^= (uint64_t)*d++ << (8 * (e->pos % 8));
		if (++e->pos == e->tasa) {
			keccak(e->a);
			e->pos = 0;
		}
	}
}

static void esp_cierra(esponja *e, uint8_t sufijo)
{
	e->a[e->pos / 8] ^= (uint64_t)sufijo << (8 * (e->pos % 8));
	e->a[(e->tasa - 1) / 8] ^= 0x80ULL << (8 * ((e->tasa - 1) % 8));
	keccak(e->a);
	e->pos = 0;
}

static void esp_exprime(esponja *e, uint8_t *s, size_t n)
{
	while (n--) {
		if (e->pos == e->tasa) {
			keccak(e->a);
			e->pos = 0;
		}
		*s++ = (uint8_t)(e->a[e->pos / 8] >> (8 * (e->pos % 8)));
		e->pos++;
	}
}

static void sha3(unsigned bits, const uint8_t *a, size_t na, const uint8_t *b, size_t nb, uint8_t *h)
{
	esponja e;
	esp_inicia(&e, 200 - 2 * bits / 8);
	esp_absorbe(&e, a, na);
	if (b)
		esp_absorbe(&e, b, nb);
	esp_cierra(&e, 0x06);
	esp_exprime(&e, h, bits / 8);
}

/* H (SHA3-256), G (SHA3-512), J y PRF (SHAKE256) */
static void H(const uint8_t *d, size_t n, uint8_t h[32]) { sha3(256, d, n, 0, 0, h); }
static void G(const uint8_t *a, size_t na, const uint8_t *b, size_t nb, uint8_t h[64]) { sha3(512, a, na, b, nb, h); }

static void shake256(const uint8_t *a, size_t na, const uint8_t *b, size_t nb, uint8_t *s, size_t ns)
{
	esponja e;
	esp_inicia(&e, 136);
	esp_absorbe(&e, a, na);
	if (b)
		esp_absorbe(&e, b, nb);
	esp_cierra(&e, 0x1f);
	esp_exprime(&e, s, ns);
}

/* ---- la aritmética módulo q ---- */
typedef int16_t poli[N];

/* x (0 <= x < 2^26) mod q, sin dividir (Barrett: 2^32 / q = 1290167,..) */
static int16_t red(uint32_t x)
{
	uint32_t t = (uint32_t)(((uint64_t)x * 1290167u) >> 32);
	int32_t r = (int32_t)(x - t * Q);
	r -= Q;
	r += (r >> 31) & Q;	/* (si era negativo, +q: sin ramas) */
	r -= Q;
	r += (r >> 31) & Q;
	return (int16_t)r;
}

static int16_t mulq(int16_t a, int16_t b)
{
	return red((uint32_t)a * (uint32_t)b);
}

/* ζ^BitRev7(i), ζ = 17 (la raíz 256-ésima primitiva) */
static int16_t zetas[128];
static int16_t gammas[128];	/* ζ^(2·BitRev7(i)+1) */
static int tablas;

static void haz_tablas(void)
{
	int i, j;
	int16_t pot[256];
	if (tablas)
		return;
	pot[0] = 1;
	for (i = 1; i < 256; i++)
		pot[i] = mulq(pot[i - 1], 17);
	for (i = 0; i < 128; i++) {
		int br = 0;
		for (j = 0; j < 7; j++)
			br |= ((i >> j) & 1) << (6 - j);
		zetas[i] = pot[br];
		gammas[i] = pot[(2 * br + 1) % 256];
	}
	tablas = 1;
}

static int16_t suma(int16_t a, int16_t b)
{
	int32_t r = a + b - Q;
	r += (r >> 31) & Q;
	return (int16_t)r;
}

static int16_t resta(int16_t a, int16_t b)
{
	int32_t r = a - b;
	r += (r >> 31) & Q;
	return (int16_t)r;
}

/* NTT (algoritmo 9) e inversa (algoritmo 10), coeficientes en [0, q) */
static void ntt(poli f)
{
	int len, start, j, i = 1;
	for (len = 128; len >= 2; len /= 2)
		for (start = 0; start < N; start += 2 * len) {
			int16_t z = zetas[i++];
			for (j = start; j < start + len; j++) {
				int16_t t = mulq(z, f[j + len]);
				f[j + len] = resta(f[j], t);
				f[j] = suma(f[j], t);
			}
		}
}

static void ntt_inv(poli f)
{
	int len, start, j, i = 127;
	for (len = 2; len <= 128; len *= 2)
		for (start = 0; start < N; start += 2 * len) {
			int16_t z = zetas[i--];
			for (j = start; j < start + len; j++) {
				int16_t t = f[j];
				f[j] = suma(t, f[j + len]);
				f[j + len] = mulq(z, resta(f[j + len], t));
			}
		}
	for (j = 0; j < N; j++)
		f[j] = mulq(f[j], 3303);	/* 128^-1 mod q */
}

/* h += f ∘ g (algoritmos 11 y 12) */
static void mul_suma(poli h, const poli f, const poli g)
{
	int i;
	for (i = 0; i < 128; i++) {
		int16_t a0 = f[2 * i], a1 = f[2 * i + 1], b0 = g[2 * i], b1 = g[2 * i + 1];
		int16_t c0 = suma(mulq(a0, b0), mulq(mulq(a1, b1), gammas[i]));
		int16_t c1 = suma(mulq(a0, b1), mulq(a1, b0));
		h[2 * i] = suma(h[2 * i], c0);
		h[2 * i + 1] = suma(h[2 * i + 1], c1);
	}
}

/* ---- muestrear ---- */
/* SampleNTT (algoritmo 7): de SHAKE128(ρ‖j‖i) */
static void muestra_ntt(poli a, const uint8_t rho[32], uint8_t j, uint8_t i)
{
	esponja e;
	uint8_t b[3], s[2] = { j, i };
	int n = 0;
	esp_inicia(&e, 168);
	esp_absorbe(&e, rho, 32);
	esp_absorbe(&e, s, 2);
	esp_cierra(&e, 0x1f);
	while (n < N) {
		uint16_t d1, d2;
		esp_exprime(&e, b, 3);
		d1 = b[0] | ((uint16_t)(b[1] & 15) << 8);
		d2 = (b[1] >> 4) | ((uint16_t)b[2] << 4);
		if (d1 < Q)
			a[n++] = (int16_t)d1;
		if (d2 < Q && n < N)
			a[n++] = (int16_t)d2;
	}
}

/* SamplePolyCBD_2 (algoritmo 8) de PRF_2(σ, n) = SHAKE256(σ‖n, 128) */
static void cbd2(poli f, const uint8_t sigma[32], uint8_t n)
{
	uint8_t b[128];
	int i;
	shake256(sigma, 32, &n, 1, b, sizeof b);
	for (i = 0; i < N; i++) {
		int bit = 4 * i;
		int x = ((b[bit / 8] >> (bit % 8)) & 1) + ((b[(bit + 1) / 8] >> ((bit + 1) % 8)) & 1);
		int y = ((b[(bit + 2) / 8] >> ((bit + 2) % 8)) & 1) + ((b[(bit + 3) / 8] >> ((bit + 3) % 8)) & 1);
		int r = x - y;
		f[i] = (int16_t)(r + ((r >> 31) & Q));
	}
}

/* ---- codificar ---- */
static void codifica(uint8_t *o, const poli f, int d)
{
	int i, bit = 0;
	memset(o, 0, 32 * d);
	for (i = 0; i < N; i++) {
		int k;
		for (k = 0; k < d; k++, bit++)
			o[bit / 8] |= (uint8_t)(((f[i] >> k) & 1) << (bit % 8));
	}
}

static void decodifica(poli f, const uint8_t *o, int d)
{
	int i, bit = 0;
	for (i = 0; i < N; i++) {
		int k, v = 0;
		for (k = 0; k < d; k++, bit++)
			v |= ((o[bit / 8] >> (bit % 8)) & 1) << k;
		f[i] = (int16_t)v;	/* (con d = 12 puede ser >= q: lo mira quien llama) */
	}
}

/* Compress_d y Decompress_d: redondeando, sin dividir lo secreto (la división
 * entre 2q, con la multiplicación por M = techo(2^40 / 2q) y >> 40: exacta
 * para lo que llega, menos de 2^24) */
#define M_2Q ((((uint64_t)1 << 40) + 2 * Q - 1) / (2 * Q))
static int16_t comprime(int16_t x, int d)
{
	/* round(2^d·x / q) mod 2^d = floor((2^(d+1)·x + q) / (2q)) */
	uint64_t num = ((uint64_t)x << (d + 1)) + Q;
	uint64_t r = (num * M_2Q) >> 40;
	return (int16_t)(r & ((1u << d) - 1));
}

static int16_t descomprime(int16_t y, int d)
{
	/* round(q·y / 2^d) */
	return (int16_t)(((uint32_t)y * Q + (1u << (d - 1))) >> d);
}

/* ---- K-PKE (algoritmos 13, 14 y 15) ---- */
static void pke_claves(const uint8_t d[32], uint8_t ek[MLKEM_EK], uint8_t dk[384 * K])
{
	uint8_t g[64], kk = K;
	const uint8_t *rho = g, *sigma = g + 32;
	poli A[K][K], s[K], e[K], t[K];
	int i, j, n = 0;
	G(d, 32, &kk, 1, g);
	for (i = 0; i < K; i++)
		for (j = 0; j < K; j++)
			muestra_ntt(A[i][j], rho, (uint8_t)j, (uint8_t)i);
	for (i = 0; i < K; i++)
		cbd2(s[i], sigma, (uint8_t)n++);
	for (i = 0; i < K; i++)
		cbd2(e[i], sigma, (uint8_t)n++);
	for (i = 0; i < K; i++) {
		ntt(s[i]);
		ntt(e[i]);
	}
	for (i = 0; i < K; i++) {
		memcpy(t[i], e[i], sizeof t[i]);
		for (j = 0; j < K; j++)
			mul_suma(t[i], A[i][j], s[j]);
	}
	for (i = 0; i < K; i++) {
		codifica(ek + 384 * i, t[i], 12);
		codifica(dk + 384 * i, s[i], 12);
	}
	memcpy(ek + 384 * K, rho, 32);
	memset(s, 0, sizeof s);
	memset(g, 0, sizeof g);
}

static void pke_cifra(const uint8_t ek[MLKEM_EK], const uint8_t m[32], const uint8_t r[32], uint8_t c[MLKEM_CT])
{
	poli A[K][K], t[K], y[K], e1[K], e2, u[K], v, mu;
	const uint8_t *rho = ek + 384 * K;
	int i, j, n = 0;
	for (i = 0; i < K; i++)
		decodifica(t[i], ek + 384 * i, 12);
	for (i = 0; i < K; i++)
		for (j = 0; j < K; j++)
			muestra_ntt(A[i][j], rho, (uint8_t)j, (uint8_t)i);
	for (i = 0; i < K; i++)
		cbd2(y[i], r, (uint8_t)n++);
	for (i = 0; i < K; i++)
		cbd2(e1[i], r, (uint8_t)n++);
	cbd2(e2, r, (uint8_t)n++);
	for (i = 0; i < K; i++)
		ntt(y[i]);
	/* u = NTT⁻¹(Âᵀ ∘ ŷ) + e1 */
	for (i = 0; i < K; i++) {
		memset(u[i], 0, sizeof u[i]);
		for (j = 0; j < K; j++)
			mul_suma(u[i], A[j][i], y[j]);
		ntt_inv(u[i]);
		for (j = 0; j < N; j++)
			u[i][j] = suma(u[i][j], e1[i][j]);
	}
	/* v = NTT⁻¹(t̂ᵀ ∘ ŷ) + e2 + μ */
	memset(v, 0, sizeof v);
	for (j = 0; j < K; j++)
		mul_suma(v, t[j], y[j]);
	ntt_inv(v);
	decodifica(mu, m, 1);
	for (j = 0; j < N; j++)
		v[j] = suma(suma(v[j], e2[j]), descomprime(mu[j], 1));
	for (i = 0; i < K; i++) {
		for (j = 0; j < N; j++)
			u[i][j] = comprime(u[i][j], DU);
		codifica(c + 32 * DU * i, u[i], DU);
	}
	for (j = 0; j < N; j++)
		v[j] = comprime(v[j], DV);
	codifica(c + 32 * DU * K, v, DV);
	memset(y, 0, sizeof y);
	memset(e1, 0, sizeof e1);
	memset(e2, 0, sizeof e2);
}

static void pke_descifra(const uint8_t dk[384 * K], const uint8_t c[MLKEM_CT], uint8_t m[32])
{
	poli u[K], v, s[K], w;
	int i, j;
	for (i = 0; i < K; i++) {
		decodifica(u[i], c + 32 * DU * i, DU);
		for (j = 0; j < N; j++)
			u[i][j] = descomprime(u[i][j], DU);
		ntt(u[i]);
		decodifica(s[i], dk + 384 * i, 12);
		/* (lo de la clave secreta propia ya está < q; por si acaso, reducido) */
		for (j = 0; j < N; j++)
			s[i][j] = red((uint32_t)s[i][j]);
	}
	decodifica(v, c + 32 * DU * K, DV);
	for (j = 0; j < N; j++)
		v[j] = descomprime(v[j], DV);
	memset(w, 0, sizeof w);
	for (i = 0; i < K; i++)
		mul_suma(w, s[i], u[i]);
	ntt_inv(w);
	for (j = 0; j < N; j++)
		w[j] = comprime(resta(v[j], w[j]), 1);
	codifica(m, w, 1);
	memset(s, 0, sizeof s);
	memset(w, 0, sizeof w);
}

/* ---- ML-KEM (algoritmos 16 a 18 y 19 a 21) ---- */
void mlkem_claves_de(const uint8_t d[32], const uint8_t z[32], uint8_t ek[MLKEM_EK], uint8_t dk[MLKEM_DK])
{
	haz_tablas();
	pke_claves(d, ek, dk);
	memcpy(dk + 384 * K, ek, MLKEM_EK);
	H(ek, MLKEM_EK, dk + 384 * K + MLKEM_EK);
	memcpy(dk + 384 * K + MLKEM_EK + 32, z, 32);
}

int mlkem_ek_vale(const uint8_t ek[MLKEM_EK])
{
	/* (7.2) cada coeficiente de 12 bits, < q */
	int i, mal = 0;
	for (i = 0; i < 384 * K; i += 3) {
		unsigned a = ek[i] | ((unsigned)(ek[i + 1] & 15) << 8), b = (ek[i + 1] >> 4) | ((unsigned)ek[i + 2] << 4);
		mal |= (a >= Q) | (b >= Q);
	}
	return !mal;
}

int mlkem_encapsula_de(const uint8_t ek[MLKEM_EK], const uint8_t m[32], uint8_t c[MLKEM_CT], uint8_t ss[32])
{
	uint8_t h[32], g[64];
	haz_tablas();
	if (!mlkem_ek_vale(ek))
		return -1;
	H(ek, MLKEM_EK, h);
	G(m, 32, h, 32, g);
	pke_cifra(ek, m, g + 32, c);
	memcpy(ss, g, 32);
	memset(g, 0, sizeof g);
	return 0;
}

void mlkem_desencapsula(const uint8_t dk[MLKEM_DK], const uint8_t c[MLKEM_CT], uint8_t ss[32])
{
	const uint8_t *dkp = dk, *ek = dk + 384 * K, *h = ek + MLKEM_EK, *z = h + 32;
	uint8_t m[32], g[64], kb[32], c2[MLKEM_CT];
	unsigned dif = 0, i;
	uint8_t masc;
	haz_tablas();
	pke_descifra(dkp, c, m);
	G(m, 32, h, 32, g);
	shake256(z, 32, c, MLKEM_CT, kb, 32);
	pke_cifra(ek, m, g + 32, c2);
	for (i = 0; i < MLKEM_CT; i++)
		dif |= c[i] ^ c2[i];
	/* masc = 0xFF si son iguales, 0 si no (sin ramas) */
	masc = (uint8_t)(((dif | (0u - dif)) >> 31) - 1);
	for (i = 0; i < 32; i++)
		ss[i] = (uint8_t)((g[i] & masc) | (kb[i] & ~masc));
	memset(m, 0, sizeof m);
	memset(g, 0, sizeof g);
	memset(kb, 0, sizeof kb);
}

/* ---- la prueba ---- */
int mlkem_prueba(void)
{
	uint8_t d[32], z[32], m[32], ek[MLKEM_EK], dk[MLKEM_DK], c[MLKEM_CT], k1[32], k2[32], k3[32];
	int i;
	for (i = 0; i < 32; i++) {
		d[i] = (uint8_t)(i * 7 + 1);
		z[i] = (uint8_t)(i * 13 + 5);
		m[i] = (uint8_t)(i * 31 + 9);
	}
	mlkem_claves_de(d, z, ek, dk);
	if (mlkem_encapsula_de(ek, m, c, k1))
		return -1;
	mlkem_desencapsula(dk, c, k2);
	if (memcmp(k1, k2, 32))
		return -2;
	c[5] ^= 1;
	mlkem_desencapsula(dk, c, k3);
	if (!memcmp(k1, k3, 32))
		return -3;
	/* una clave pública con un coeficiente >= q: no vale */
	ek[0] = 0xFF;
	ek[1] |= 0x0F;
	if (mlkem_encapsula_de(ek, m, c, k1) == 0)
		return -4;
	return 0;
}
