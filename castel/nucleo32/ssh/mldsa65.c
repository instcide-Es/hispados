/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/mldsa65.c - ML-DSA-65 (FIPS 204, «Module-Lattice-Based
 * Digital Signature Standard», agosto de 2024), escrito desde la norma (no
 * copiado de ninguna biblioteca). Es la segunda firma, la poscuántica, del
 * catálogo de las actualizaciones de Hispa-64 (ACTUALIZAR, con Ed25519 al
 * lado: docs/64/SERVIDOR.md). Keccak (FIPS 202), el de keccak.h, el mismo
 * que usa ML-KEM-768 (mlkem768.c).
 *
 * Los números de los algoritmos son los de la norma. Lo de cada parte:
 *  - Los coeficientes, siempre en [0, q) (q = 8380417); los pequeños con
 *    signo (s1, s2, t0, y, z) también, como su resto módulo q. Las sumas y
 *    restas, con una corrección por máscara; los productos, con la
 *    reducción de Montgomery (R = 2^32), sin dividir.
 *  - Sin ramas ni accesos a memoria que dependan de lo secreto en lo que la
 *    norma pide (3.6.3: los valores intermedios de la firma): Decompose,
 *    Power2Round, MakeHint y la norma infinito, con máscaras; las
 *    comprobaciones de cada vuelta de la firma se hacen todas y se juntan
 *    (no se sabe cuál de ellas la rechaza); en SampleInBall, el cambio de
 *    sitio (c_i <- c_j) recorre todas las posiciones. Lo que se ve es lo que
 *    la norma deja ver: cuántas vueltas da la firma y cuántos octetos se
 *    descartan al muestrear (que no dicen nada de la clave).
 *  - Lo secreto que queda en la pila se borra al acabar (borra()).
 *  - La memoria: Â no se guarda (cada A[r][s] se saca de ρ cuando hace
 *    falta: 1 KB en vez de 30); la comprobación usa unos 12 KB de pila.
 */
#include <stdint.h>
#include <string.h>
#include "mldsa65.h"
#include "keccak.h"	/* Keccak y la esponja (FIPS 202): compartido con mlkem768.c */

/* ---- los parámetros de ML-DSA-65 (tabla 1 de la norma) ---- */
#define N 256
#define Q 8380417
#define D 13
#define TAU 49
#define CT 48			/* λ/4: c̃ (λ = 192) */
#define G1 (1 << 19)		/* γ1 */
#define G2 ((Q - 1) / 32)	/* γ2 = 261888 */
#define K 6
#define L 5
#define ETA 4
#define BETA (TAU * ETA)	/* 196 */
#define OMEGA 55
#define BITS_Z 20		/* 1 + bitlen(γ1 - 1) */
#define BITS_T1 10		/* bitlen(q - 1) - d */
#define BITS_W1 4		/* bitlen((q - 1)/(2γ2) - 1) */
#define BITS_ETA 4		/* bitlen(2η) */
#define W1_OCT (K * N * BITS_W1 / 8)	/* 768 */

typedef int32_t poli[N];

/* ---- las constantes (se calculan una vez, de su definición) ---- */
static uint32_t qinv;		/* q^-1 mod 2^32 */
static int32_t r2;		/* R^2 mod q (R = 2^32) */
static int32_t f_inv;		/* 256^-1 · R mod q: el factor del final de NTT^-1 */
static int32_t zm[N];		/* ζ^brv(m) · R mod q (ζ = 1753) */
static int hecho;

static uint32_t pot(uint64_t b, uint64_t e)	/* b^e mod q (solo con lo público) */
{
	uint64_t r = 1;

	b %= Q;
	while (e) {
		if (e & 1)
			r = r * b % Q;
		b = b * b % Q;
		e >>= 1;
	}
	return (uint32_t)r;
}

static unsigned brv(unsigned m)	/* los 8 bits de m, al revés */
{
	unsigned r = 0, i;

	for (i = 0; i < 8; i++)
		r |= ((m >> i) & 1) << (7 - i);
	return r;
}

static void prepara(void)
{
	uint64_t rm = ((uint64_t)1 << 32) % Q;
	unsigned m, i;

	if (hecho)
		return;
	qinv = Q;		/* Newton: cada vuelta dobla los bits buenos (3, 6, 12, 24, 48) */
	for (i = 0; i < 4; i++)
		qinv *= 2 - Q * qinv;
	r2 = (int32_t)(rm * rm % Q);
	f_inv = (int32_t)((uint64_t)pot(256, Q - 2) * rm % Q);
	for (m = 0; m < N; m++)
		zm[m] = (int32_t)((uint64_t)pot(1753, brv(m)) * rm % Q);
	hecho = 1;
}

/* ---- la aritmética módulo q (todo en [0, q)) ---- */
static int32_t suma(int32_t a, int32_t b)
{
	int32_t s = a + b - Q;

	return s + ((s >> 31) & Q);
}

static int32_t resta(int32_t a, int32_t b)
{
	int32_t s = a - b;

	return s + ((s >> 31) & Q);
}

/* a·b·R^-1 mod q, en [0, q) (Montgomery; a y b en [0, q)) */
static int32_t mulm(int32_t a, int32_t b)
{
	int64_t x = (int64_t)a * b;
	int32_t t = (int32_t)((uint32_t)x * qinv);
	int32_t r = (int32_t)((x - (int64_t)t * Q) >> 32);	/* en (-q, q) */

	return r + ((r >> 31) & Q);
}

/* a·b mod q */
static int32_t mul(int32_t a, int32_t b)
{
	return mulm(mulm(a, b), r2);
}

/* el resto módulo q de un entero pequeño con signo (|v| < q) */
static int32_t de_signo(int32_t v)
{
	return v + ((v >> 31) & Q);
}

/* |x mod± q| (x en [0, q)) */
static int32_t absq(int32_t x)
{
	int32_t m = ((Q - 1) / 2 - x) >> 31;	/* -1 si x > (q-1)/2: es negativo */
	int32_t c = x - (Q & m), s = c >> 31;

	return (c ^ s) - s;
}

/* 1 si algún coeficiente tiene |·| >= cota (sin salir antes) */
static uint32_t pasa(const int32_t *p, size_t n, int32_t cota)
{
	uint32_t f = 0;
	size_t i;

	for (i = 0; i < n; i++)
		f |= (uint32_t)((cota - 1 - absq(p[i])) >> 31) & 1;
	return f;
}

static void borra(void *p, size_t n)
{
	volatile uint8_t *v = p;

	while (n--)
		*v++ = 0;
}

/* ---- la NTT (algoritmos 41 y 42) ---- */
static void ntt(poli w)
{
	unsigned m = 0, len, ini, j;

	for (len = 128; len >= 1; len >>= 1)
		for (ini = 0; ini < N; ini += 2 * len) {
			int32_t z = zm[++m];

			for (j = ini; j < ini + len; j++) {
				int32_t t = mulm(z, w[j + len]);

				w[j + len] = resta(w[j], t);
				w[j] = suma(w[j], t);
			}
		}
}

static void ntt_inv(poli w)
{
	unsigned m = N, len, ini, j;

	for (len = 1; len < N; len <<= 1)
		for (ini = 0; ini < N; ini += 2 * len) {
			int32_t z = Q - zm[--m];	/* -ζ^brv(m) */

			for (j = ini; j < ini + len; j++) {
				int32_t t = w[j];

				w[j] = suma(t, w[j + len]);
				w[j + len] = mulm(z, resta(t, w[j + len]));
			}
		}
	for (j = 0; j < N; j++)
		w[j] = mulm(f_inv, w[j]);
}

/* acc += a∘b (en la NTT) */
static void mas_producto(poli acc, const poli a, const poli b)
{
	unsigned j;

	for (j = 0; j < N; j++)
		acc[j] = suma(acc[j], mul(a[j], b[j]));
}

/* ---- SHAKE ---- */
static void shake(unsigned tasa, uint8_t *s, size_t ns, const uint8_t *a, size_t na, const uint8_t *b, size_t nb,
		  const uint8_t *c, size_t nc)
{
	esponja e;

	esp_inicia(&e, tasa);
	esp_absorbe(&e, a, na);
	if (b)
		esp_absorbe(&e, b, nb);
	if (c)
		esp_absorbe(&e, c, nc);
	esp_cierra(&e, 0x1f);
	esp_exprime(&e, s, ns);
	borra(&e, sizeof e);
}

#define H(s, ns, a, na, b, nb, c, nc) shake(136, s, ns, a, na, b, nb, c, nc)	/* SHAKE256 */

/* ---- los bits (BitsToBytes: el bit i, en el octeto i/8, posición i mod 8) ---- */
static uint32_t lee_bits(const uint8_t *v, size_t pos, unsigned bits)
{
	uint32_t x = 0;
	unsigned k;

	for (k = 0; k < bits; k++, pos++)
		x |= (uint32_t)((v[pos >> 3] >> (pos & 7)) & 1) << k;
	return x;
}

static void pon_bits(uint8_t *v, size_t pos, unsigned bits, uint32_t x)	/* (v, a cero antes) */
{
	unsigned k;

	for (k = 0; k < bits; k++, pos++)
		v[pos >> 3] |= (uint8_t)(((x >> k) & 1) << (pos & 7));
}

/* BitPack (algoritmo 17): w en [-a, b] -> b - w, con «bits» bits; y
 * SimpleBitPack (16) con b = 0 (w ya en [0, 2^bits)): w tal cual */
static void empaqueta(uint8_t *v, const poli w, unsigned bits, int32_t b)
{
	unsigned j;

	memset(v, 0, N * bits / 8);
	for (j = 0; j < N; j++)
		pon_bits(v, (size_t)j * bits, bits, (uint32_t)(b ? resta(b, w[j]) : w[j]));
}

/* BitUnpack (19): z -> b - z; y SimpleBitUnpack (18) con b = 0 */
static void desempaqueta(poli w, const uint8_t *v, unsigned bits, int32_t b)
{
	unsigned j;

	for (j = 0; j < N; j++) {
		int32_t z = (int32_t)lee_bits(v, (size_t)j * bits, bits);

		w[j] = b ? resta(b, z) : z;
	}
}

/* ---- el muestreo ---- */
/* RejNTTPoly (algoritmo 30) de ρ || s || r: A[r][s] de ExpandA (32) */
static void saca_a(poli a, const uint8_t rho[32], unsigned r, unsigned s)
{
	uint8_t x[2] = { (uint8_t)s, (uint8_t)r }, b[3];
	esponja e;
	unsigned j = 0;

	esp_inicia(&e, 168);	/* SHAKE128 */
	esp_absorbe(&e, rho, 32);
	esp_absorbe(&e, x, 2);
	esp_cierra(&e, 0x1f);
	while (j < N) {
		uint32_t z;

		esp_exprime(&e, b, 3);
		z = ((uint32_t)(b[2] & 0x7f) << 16) | ((uint32_t)b[1] << 8) | b[0];	/* CoeffFromThreeBytes (14) */
		if (z < Q)
			a[j++] = (int32_t)z;
	}
}

/* RejBoundedPoly (31) de ρ' || r (2 octetos): η = 4, CoeffFromHalfByte (15): b < 9 -> 4 - b */
static void saca_eta(poli a, const uint8_t rho[64], unsigned r)
{
	uint8_t x[2] = { (uint8_t)r, (uint8_t)(r >> 8) }, z;
	esponja e;
	unsigned j = 0;

	esp_inicia(&e, 136);
	esp_absorbe(&e, rho, 64);
	esp_absorbe(&e, x, 2);
	esp_cierra(&e, 0x1f);
	while (j < N) {
		esp_exprime(&e, &z, 1);
		if ((z & 15) < 9)
			a[j++] = de_signo(4 - (z & 15));
		if ((z >> 4) < 9 && j < N)
			a[j++] = de_signo(4 - (z >> 4));
	}
	borra(&e, sizeof e);
	z = 0;
}

/* ExpandMask (34): y[r] de ρ'' || IntegerToBytes(κ + r, 2), con 20 bits */
static void saca_y(poli y, const uint8_t rho[64], uint32_t k)
{
	uint8_t x[2] = { (uint8_t)k, (uint8_t)(k >> 8) }, v[N * BITS_Z / 8];

	H(v, sizeof v, rho, 64, x, 2, NULL, 0);
	desempaqueta(y, v, BITS_Z, G1);
	borra(v, sizeof v);
}

/* SampleInBall (29): c con τ coeficientes ±1 y los demás 0, de c̃ */
static void bola(poli c, const uint8_t ct[CT])
{
	esponja e;
	uint8_t s[8], b;
	uint64_t signos = 0;
	unsigned i, t, k;

	memset(c, 0, sizeof(poli));
	esp_inicia(&e, 136);
	esp_absorbe(&e, ct, CT);
	esp_cierra(&e, 0x1f);
	esp_exprime(&e, s, 8);
	for (k = 0; k < 8; k++)
		signos |= (uint64_t)s[k] << (8 * k);
	for (i = N - TAU, k = 0; i < N; i++, k++) {
		int32_t cj = 0, sg;

		do
			esp_exprime(&e, &b, 1);
		while (b > i);
		/* c_i <- c_j; c_j <- (-1)^h[k]: recorriendo todas las posiciones */
		sg = (int32_t)((signos >> k) & 1);
		for (t = 0; t <= i; t++) {
			int32_t m = -(int32_t)(((t ^ b) - 1) >> 31 & 1);	/* -1 si t == j */

			cj |= c[t] & m;
		}
		c[i] = cj;
		for (t = 0; t <= i; t++) {
			int32_t m = -(int32_t)(((t ^ b) - 1) >> 31 & 1);

			c[t] = (c[t] & ~m) | ((1 + sg * (Q - 2)) & m);	/* 1 o -1 (q - 1) */
		}
	}
	borra(&e, sizeof e);
	borra(s, sizeof s);
	signos = 0;
	b = 0;
}

/* ---- el redondeo ---- */
/* Power2Round (35): x = r1·2^d + r0, r0 en (-2^(d-1), 2^(d-1)] */
static void p2r(int32_t x, int32_t *r1, int32_t *r0)
{
	*r1 = (x + (1 << (D - 1)) - 1) >> D;
	*r0 = x - (*r1 << D);
}

/* Decompose (36): x = r1·2γ2 + r0, r0 en (-γ2, γ2]; si r1 sale 16 (x - r0 =
 * q - 1): r1 = 0 y r0 - 1. El cociente por 2γ2 = 512·1023 sin dividir */
static void descompone(int32_t x, int32_t *r1, int32_t *r0)
{
	uint32_t y = (uint32_t)(x + G2 - 1) >> 9;
	int32_t a1 = (int32_t)(((uint64_t)y * 4198405u) >> 32);	/* ⌊y/1023⌋ (y < 2^15) */
	int32_t a0 = x - a1 * 2 * G2;
	int32_t m = (15 - a1) >> 31;	/* -1 si a1 == 16 */

	*r1 = a1 & ~m;
	*r0 = a0 + m;
}

static int32_t altos(int32_t x)
{
	int32_t r1, r0;

	descompone(x, &r1, &r0);
	return r1;
}

/* UseHint (40) (solo al comprobar: nada secreto) */
static int32_t usa_pista(int h, int32_t x)
{
	int32_t r1, r0;

	descompone(x, &r1, &r0);
	if (!h)
		return r1;
	return r0 > 0 ? (r1 + 1) & 15 : (r1 + 15) & 15;
}

/* ---- las codificaciones ---- */
/* w1Encode (28) de una fila */
static void w1_fila(uint8_t *v, const poli w1)
{
	empaqueta(v, w1, BITS_W1, 0);
}

/* HintBitUnpack (21): -1 si no está bien hecho */
static int pistas_de(uint8_t h[K][N], const uint8_t *y)
{
	unsigned i, idx = 0, prim;

	memset(h, 0, K * N);
	for (i = 0; i < K; i++) {
		if (y[OMEGA + i] < idx || y[OMEGA + i] > OMEGA)
			return -1;
		prim = idx;
		while (idx < y[OMEGA + i]) {
			if (idx > prim && y[idx - 1] >= y[idx])
				return -1;
			h[i][y[idx]] = 1;
			idx++;
		}
	}
	for (i = idx; i < OMEGA; i++)
		if (y[i])
			return -1;
	return 0;
}

/* skDecode (25) */
static void sk_de(const uint8_t *sk, uint8_t rho[32], uint8_t kk[32], uint8_t tr[64], poli s1[L], poli s2[K], poli t0[K])
{
	unsigned i;
	const uint8_t *p = sk + 128;

	memcpy(rho, sk, 32);
	memcpy(kk, sk + 32, 32);
	memcpy(tr, sk + 64, 64);
	for (i = 0; i < L; i++, p += N * BITS_ETA / 8)
		desempaqueta(s1[i], p, BITS_ETA, ETA);
	for (i = 0; i < K; i++, p += N * BITS_ETA / 8)
		desempaqueta(s2[i], p, BITS_ETA, ETA);
	for (i = 0; i < K; i++, p += N * D / 8)
		desempaqueta(t0[i], p, D, 1 << (D - 1));
}

/* ---- KeyGen_internal (algoritmo 6) ---- */
void mldsa65_claves_de(const uint8_t xi[32], uint8_t pk[MLDSA65_PK], uint8_t sk[MLDSA65_SK])
{
	uint8_t kl[2] = { K, L }, sem[128], *p;
	poli s1[L], s1h[L], s2[K], t, a, t1, t0;
	unsigned r, s;

	prepara();
	H(sem, 128, xi, 32, kl, 2, NULL, 0);	/* ρ (32), ρ' (64), K (32) */
	for (r = 0; r < L; r++) {
		saca_eta(s1[r], sem + 32, r);
		memcpy(s1h[r], s1[r], sizeof(poli));
		ntt(s1h[r]);
	}
	for (r = 0; r < K; r++)
		saca_eta(s2[r], sem + 32, L + r);
	memcpy(pk, sem, 32);
	memset(sk, 0, MLDSA65_SK);
	memcpy(sk, sem, 32);
	memcpy(sk + 32, sem + 96, 32);
	p = sk + 128;
	for (r = 0; r < L; r++, p += N * BITS_ETA / 8)
		empaqueta(p, s1[r], BITS_ETA, ETA);
	for (r = 0; r < K; r++, p += N * BITS_ETA / 8)
		empaqueta(p, s2[r], BITS_ETA, ETA);
	for (r = 0; r < K; r++, p += N * D / 8) {
		unsigned j;

		memset(t, 0, sizeof t);
		for (s = 0; s < L; s++) {
			saca_a(a, sem, r, s);
			mas_producto(t, a, s1h[s]);
		}
		ntt_inv(t);
		for (j = 0; j < N; j++) {
			int32_t x = suma(t[j], s2[r][j]), h1, h0;

			p2r(x, &h1, &h0);
			t1[j] = h1;
			t0[j] = de_signo(h0);
		}
		empaqueta(pk + 32 + r * (N * BITS_T1 / 8), t1, BITS_T1, 0);
		empaqueta(p, t0, D, 1 << (D - 1));
	}
	H(sk + 64, 64, pk, MLDSA65_PK, NULL, 0, NULL, 0);	/* tr */
	borra(sem, sizeof sem);
	borra(s1, sizeof s1);
	borra(s1h, sizeof s1h);
	borra(s2, sizeof s2);
	borra(t, sizeof t);
	borra(t0, sizeof t0);
}

/* ---- Sign_internal (algoritmo 7); pre: el principio de M' (o NULL) ---- */
static void firma(const uint8_t *sk, const uint8_t *pre, size_t npre, const uint8_t *m, size_t n, const uint8_t *mu_dado,
		  const uint8_t rnd[32], uint8_t *sig)
{
	uint8_t rho[32], kk[32], tr[64], mu[64], rpp[64], ct[CT], w1e[W1_OCT], ceros[32] = { 0 };
	poli s1[L], s2[K], t0[K], y[L], yh[L], w[K], c, a, x;
	uint8_t h[K][N];
	uint32_t kappa = 0;
	unsigned r, s, j;

	prepara();
	sk_de(sk, rho, kk, tr, s1, s2, t0);
	for (r = 0; r < L; r++)
		ntt(s1[r]);
	for (r = 0; r < K; r++) {
		ntt(s2[r]);
		ntt(t0[r]);
	}
	if (mu_dado)
		memcpy(mu, mu_dado, 64);
	else
		H(mu, 64, tr, 64, pre, npre, m, n);
	H(rpp, 64, kk, 32, rnd ? rnd : ceros, 32, mu, 64);
	for (;;) {
		uint32_t mal, unos = 0;

		for (r = 0; r < L; r++) {
			saca_y(y[r], rpp, kappa + r);
			memcpy(yh[r], y[r], sizeof(poli));
			ntt(yh[r]);
		}
		kappa += L;
		for (r = 0; r < K; r++) {
			memset(w[r], 0, sizeof(poli));
			for (s = 0; s < L; s++) {
				saca_a(a, rho, r, s);
				mas_producto(w[r], a, yh[s]);
			}
			ntt_inv(w[r]);
			for (j = 0; j < N; j++)
				x[j] = altos(w[r][j]);
			w1_fila(w1e + r * (N * BITS_W1 / 8), x);
		}
		H(ct, CT, mu, 64, w1e, W1_OCT, NULL, 0);
		bola(c, ct);
		ntt(c);
		/* z = y + <<c·s1>> (en y) */
		for (r = 0; r < L; r++) {
			memset(x, 0, sizeof x);
			mas_producto(x, c, s1[r]);
			ntt_inv(x);
			for (j = 0; j < N; j++)
				y[r][j] = suma(y[r][j], x[j]);
		}
		mal = pasa(&y[0][0], (size_t)L * N, G1 - BETA);
		for (r = 0; r < K; r++) {
			poli ct0;

			/* w - <<c·s2>> (en w) */
			memset(x, 0, sizeof x);
			mas_producto(x, c, s2[r]);
			ntt_inv(x);
			for (j = 0; j < N; j++)
				w[r][j] = resta(w[r][j], x[j]);
			/* <<c·t0>> */
			memset(ct0, 0, sizeof ct0);
			mas_producto(ct0, c, t0[r]);
			ntt_inv(ct0);
			mal |= pasa(ct0, N, G2);
			for (j = 0; j < N; j++) {
				int32_t r1, r0, v1, d, sg;

				/* r0 = LowBits(w - cs2): |r0| >= γ2 - β, mal */
				descompone(w[r][j], &r1, &r0);
				sg = r0 >> 31;
				mal |= (uint32_t)((G2 - BETA - 1 - ((r0 ^ sg) - sg)) >> 31) & 1;
				/* MakeHint(-ct0, w - cs2 + ct0): HighBits(w - cs2 + ct0) != HighBits(w - cs2) */
				v1 = altos(suma(w[r][j], ct0[j]));
				d = v1 ^ r1;
				h[r][j] = (uint8_t)(((uint32_t)d | (uint32_t)-d) >> 31);
				unos += h[r][j];
			}
			borra(ct0, sizeof ct0);
		}
		mal |= (uint32_t)(OMEGA - (int32_t)unos) >> 31;
		if (!mal)
			break;
	}
	/* sigEncode (26) */
	memcpy(sig, ct, CT);
	for (r = 0; r < L; r++)
		empaqueta(sig + CT + r * (N * BITS_Z / 8), y[r], BITS_Z, G1);
	{
		uint8_t *p = sig + CT + L * (N * BITS_Z / 8);
		unsigned idx = 0;

		memset(p, 0, OMEGA + K);
		for (r = 0; r < K; r++) {
			for (j = 0; j < N; j++)
				if (h[r][j])	/* (la firma ya sale: h es público) */
					p[idx++] = (uint8_t)j;
			p[OMEGA + r] = (uint8_t)idx;
		}
	}
	borra(rho, sizeof rho);
	borra(kk, sizeof kk);
	borra(rpp, sizeof rpp);
	borra(s1, sizeof s1);
	borra(s2, sizeof s2);
	borra(t0, sizeof t0);
	borra(y, sizeof y);
	borra(yh, sizeof yh);
	borra(w, sizeof w);
	borra(c, sizeof c);
	borra(x, sizeof x);
	borra(w1e, sizeof w1e);
	borra(ct, sizeof ct);
	borra(h, sizeof h);
}

/* ---- Verify_internal (algoritmo 8) ---- */
static int comprueba(const uint8_t *pk, const uint8_t *pre, size_t npre, const uint8_t *m, size_t n, const uint8_t *mu_dado,
		     const uint8_t *sig)
{
	uint8_t tr[64], mu[64], ct2[CT], w1e[W1_OCT], h[K][N], dif = 0;
	poli z[L], c, a, acc, t;
	unsigned r, s, j;

	prepara();
	if (pistas_de(h, sig + CT + L * (N * BITS_Z / 8)))
		return -1;
	for (r = 0; r < L; r++)
		desempaqueta(z[r], sig + CT + r * (N * BITS_Z / 8), BITS_Z, G1);
	if (pasa(&z[0][0], (size_t)L * N, G1 - BETA))
		return -1;
	if (mu_dado)
		memcpy(mu, mu_dado, 64);
	else {
		H(tr, 64, pk, MLDSA65_PK, NULL, 0, NULL, 0);
		H(mu, 64, tr, 64, pre, npre, m, n);
	}
	bola(c, sig);
	ntt(c);
	for (r = 0; r < L; r++)
		ntt(z[r]);
	for (r = 0; r < K; r++) {
		memset(acc, 0, sizeof acc);
		for (s = 0; s < L; s++) {
			saca_a(a, pk, r, s);
			mas_producto(acc, a, z[s]);
		}
		desempaqueta(t, pk + 32 + r * (N * BITS_T1 / 8), BITS_T1, 0);
		for (j = 0; j < N; j++)
			t[j] <<= D;	/* t1·2^d (< q) */
		ntt(t);
		for (j = 0; j < N; j++)
			acc[j] = resta(acc[j], mul(c[j], t[j]));
		ntt_inv(acc);
		for (j = 0; j < N; j++)
			acc[j] = usa_pista(h[r][j], acc[j]);
		w1_fila(w1e + r * (N * BITS_W1 / 8), acc);
	}
	H(ct2, CT, mu, 64, w1e, W1_OCT, NULL, 0);
	for (j = 0; j < CT; j++)
		dif |= ct2[j] ^ sig[j];
	return dif ? -1 : 0;
}

/* ---- ML-DSA.Sign y ML-DSA.Verify (algoritmos 2 y 3): M' = 0 || |ctx| || ctx || M ---- */
int mldsa65_firma(const uint8_t sk[MLDSA65_SK], const uint8_t *m, size_t n, const uint8_t *ctx, size_t nctx,
		  const uint8_t rnd[32], uint8_t sig[MLDSA65_SIG])
{
	uint8_t pre[2 + 255];

	if (nctx > 255)
		return -1;
	pre[0] = 0;
	pre[1] = (uint8_t)nctx;
	if (nctx)
		memcpy(pre + 2, ctx, nctx);
	firma(sk, pre, 2 + nctx, m, n, NULL, rnd, sig);
	return 0;
}

int mldsa65_comprueba(const uint8_t pk[MLDSA65_PK], const uint8_t *m, size_t n, const uint8_t *ctx, size_t nctx,
		      const uint8_t sig[MLDSA65_SIG])
{
	uint8_t pre[2 + 255];

	if (nctx > 255)
		return -1;
	pre[0] = 0;
	pre[1] = (uint8_t)nctx;
	if (nctx)
		memcpy(pre + 2, ctx, nctx);
	return comprueba(pk, pre, 2 + nctx, m, n, NULL, sig);
}

void mldsa65_firma_interna(const uint8_t sk[MLDSA65_SK], const uint8_t *mp, size_t n, const uint8_t mu[64],
			   const uint8_t rnd[32], uint8_t sig[MLDSA65_SIG])
{
	firma(sk, NULL, 0, mp, n, mu, rnd, sig);
}

int mldsa65_comprueba_interna(const uint8_t pk[MLDSA65_PK], const uint8_t *mp, size_t n, const uint8_t mu[64],
			      const uint8_t sig[MLDSA65_SIG])
{
	return comprueba(pk, NULL, 0, mp, n, mu, sig);
}

/* ---- la autoprueba ---- */
int mldsa65_autoprueba(void)
{
	int32_t x, r1, r0;
	poli a, b, p, an, bn;
	int64_t ref[N];
	unsigned i, j;
	uint32_t semilla = 12345;

	prepara();
	if ((uint32_t)(Q * qinv) != 1 || pot(1753, 256) != Q - 1 || pot(1753, 512) != 1 || mulm(f_inv, 256) != 1)
		return 1;
	/* Decompose y Power2Round con todos los valores de [0, q) */
	for (x = 0; x < Q; x++) {
		int32_t e0 = x % (2 * G2), e1;

		if (e0 > G2)
			e0 -= 2 * G2;
		if (x - e0 == Q - 1)
			e1 = 0, e0 -= 1;
		else
			e1 = (x - e0) / (2 * G2);
		descompone(x, &r1, &r0);
		if (r1 != e1 || r0 != e0)
			return 2;
		p2r(x, &r1, &r0);
		e0 = x % (1 << D);
		if (e0 > (1 << (D - 1)))
			e0 -= 1 << D;
		if (r0 != e0 || r1 != (x - e0) >> D || r1 > 1023)
			return 3;
		if (absq(x) != (x > (Q - 1) / 2 ? Q - x : x))
			return 4;
	}
	/* la NTT: el producto en Z_q[X]/(X^256 + 1), contra el de a mano */
	for (i = 0; i < N; i++) {
		semilla = semilla * 1103515245u + 12345u;
		a[i] = (int32_t)(semilla % Q);
		semilla = semilla * 1103515245u + 12345u;
		b[i] = (int32_t)(semilla % Q);
		ref[i] = 0;
	}
	for (i = 0; i < N; i++)
		for (j = 0; j < N; j++) {
			int64_t v = (int64_t)a[i] * b[j] % Q;

			if (i + j < N)
				ref[i + j] = (ref[i + j] + v) % Q;
			else
				ref[i + j - N] = (ref[i + j - N] + Q - v) % Q;
		}
	memcpy(an, a, sizeof a);
	memcpy(bn, b, sizeof b);
	ntt(an);
	ntt(bn);
	memset(p, 0, sizeof p);
	mas_producto(p, an, bn);
	ntt_inv(p);
	for (i = 0; i < N; i++)
		if (p[i] != ref[i])
			return 5;
	ntt(a);
	ntt_inv(a);
	semilla = 12345;
	for (i = 0; i < N; i++) {
		semilla = semilla * 1103515245u + 12345u;
		if (a[i] != (int32_t)(semilla % Q))
			return 6;
		semilla = semilla * 1103515245u + 12345u;
	}
	return 0;
}
