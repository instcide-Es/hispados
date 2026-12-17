/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/keccak.h - Keccak-f[1600] y la esponja (FIPS 202),
 * escrito desde la norma: lo comparten ML-KEM-768 (mlkem768.c: SHA3-256,
 * SHA3-512, SHAKE128 y SHAKE256) y ML-DSA-65 (mldsa65.c: SHAKE128 y
 * SHAKE256). Solo cabecera (funciones «static inline»): cada archivo que la
 * incluye lleva su copia, sin otro objeto que enlazar.
 *   esp_inicia(e, tasa)   tasa en octetos: 168 SHAKE128, 136 SHAKE256 y
 *                         SHA3-256, 72 SHA3-512
 *   esp_absorbe(e, d, n)  los datos (las veces que haga falta)
 *   esp_cierra(e, sufijo) 0x1f para SHAKE, 0x06 para SHA3 (con el 1 final)
 *   esp_exprime(e, s, n)  la salida (las veces que haga falta)
 */
#ifndef KECCAK_H
#define KECCAK_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static const uint64_t RC[24] = {
	0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL, 0x8000000080008000ULL,
	0x000000000000808bULL, 0x0000000080000001ULL, 0x8000000080008081ULL, 0x8000000000008009ULL,
	0x000000000000008aULL, 0x0000000000000088ULL, 0x0000000080008009ULL, 0x000000008000000aULL,
	0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL, 0x8000000000008003ULL,
	0x8000000000008002ULL, 0x8000000000000080ULL, 0x000000000000800aULL, 0x800000008000000aULL,
	0x8000000080008081ULL, 0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL,
};
static const unsigned ROT[25] = { 0, 1, 62, 28, 27, 36, 44, 6, 55, 20, 3, 10, 43, 25, 39, 41, 45, 15, 21, 8, 18, 2, 61, 56, 14 };

static inline uint64_t rol(uint64_t x, unsigned n)
{
	return n ? (x << n) | (x >> (64 - n)) : x;
}

static inline void keccak(uint64_t a[25])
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

static inline void esp_inicia(esponja *e, unsigned tasa)
{
	memset(e, 0, sizeof *e);
	e->tasa = tasa;
}

static inline void esp_absorbe(esponja *e, const uint8_t *d, size_t n)
{
	while (n--) {
		e->a[e->pos / 8] ^= (uint64_t)*d++ << (8 * (e->pos % 8));
		if (++e->pos == e->tasa) {
			keccak(e->a);
			e->pos = 0;
		}
	}
}

static inline void esp_cierra(esponja *e, uint8_t sufijo)
{
	e->a[e->pos / 8] ^= (uint64_t)sufijo << (8 * (e->pos % 8));
	e->a[(e->tasa - 1) / 8] ^= 0x80ULL << (8 * ((e->tasa - 1) % 8));
	keccak(e->a);
	e->pos = 0;
}

static inline void esp_exprime(esponja *e, uint8_t *s, size_t n)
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
#endif
