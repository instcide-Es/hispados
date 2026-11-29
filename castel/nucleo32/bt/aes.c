/* aes.c - (BLE) el AES-128 (FIPS-197), solo cifrar un bloque, para el
 * emparejamiento de Bluetooth de bajo consumo (SMP, le.c: las funciones c1 y
 * s1 de la norma, Bluetooth Core 5.3, volumen 3, parte H, 2.2). Es pequeño y
 * lento a propósito (se usa una docena de veces al emparejar). Lo usan
 * también las pruebas (tests/bt/modelo.c: el ratón BLE de mentira).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdint.h>

static uint8_t sbox(uint8_t x)
{
	/* la caja S: el inverso en GF(2^8) y la transformación afín */
	uint8_t inv = 0, p, q, i;

	if (x) {
		/* x^254 = x^-1 */
		uint8_t r = 1, b = x;
		int e = 254;
		while (e) {
			if (e & 1) {
				/* r = r * b */
				uint8_t a1 = r, b1 = b, s = 0;
				for (i = 0; i < 8; i++) {
					if (b1 & 1)
						s ^= a1;
					a1 = (a1 << 1) ^ ((a1 & 0x80) ? 0x1B : 0);
					b1 >>= 1;
				}
				r = s;
			}
			{
				uint8_t a1 = b, b1 = b, s = 0;
				for (i = 0; i < 8; i++) {
					if (b1 & 1)
						s ^= a1;
					a1 = (a1 << 1) ^ ((a1 & 0x80) ? 0x1B : 0);
					b1 >>= 1;
				}
				b = s;
			}
			e >>= 1;
		}
		inv = r;
	}
	p = inv;
	q = p ^ (uint8_t)((p << 1) | (p >> 7)) ^ (uint8_t)((p << 2) | (p >> 6)) ^ (uint8_t)((p << 3) | (p >> 5)) ^
	    (uint8_t)((p << 4) | (p >> 4));
	return q ^ 0x63;
}

static uint8_t xt(uint8_t a) { return (a << 1) ^ ((a & 0x80) ? 0x1B : 0); }

/* sale = AES-128(llave, entra), los dos de 16 octetos (el orden de la norma
 * de AES: el octeto 0 primero) */
void aes128(const uint8_t llave[16], const uint8_t entra[16], uint8_t sale[16])
{
	static uint8_t s[256];
	static int hecha;
	uint8_t k[176], e[16], t[16], rc = 1;
	int i, r, c;

	if (!hecha) {
		for (i = 0; i < 256; i++)
			s[i] = sbox(i);
		hecha = 1;
	}
	for (i = 0; i < 16; i++)
		k[i] = llave[i];
	for (i = 16; i < 176; i += 4) {
		uint8_t a = k[i - 4], b = k[i - 3], cc = k[i - 2], d = k[i - 1];
		if (i % 16 == 0) {
			uint8_t x = a;
			a = s[b] ^ rc, b = s[cc], cc = s[d], d = s[x];
			rc = xt(rc);
		}
		k[i] = k[i - 16] ^ a, k[i + 1] = k[i - 15] ^ b, k[i + 2] = k[i - 14] ^ cc, k[i + 3] = k[i - 13] ^ d;
	}
	for (i = 0; i < 16; i++)
		e[i] = entra[i] ^ k[i];
	for (r = 1; r <= 10; r++) {
		/* SubBytes y ShiftRows */
		for (c = 0; c < 4; c++)
			for (i = 0; i < 4; i++)
				t[4 * c + i] = s[e[4 * ((c + i) % 4) + i]];
		/* MixColumns (no en la última) */
		if (r < 10)
			for (c = 0; c < 4; c++) {
				uint8_t a0 = t[4 * c], a1 = t[4 * c + 1], a2 = t[4 * c + 2], a3 = t[4 * c + 3];
				e[4 * c] = xt(a0) ^ xt(a1) ^ a1 ^ a2 ^ a3;
				e[4 * c + 1] = a0 ^ xt(a1) ^ xt(a2) ^ a2 ^ a3;
				e[4 * c + 2] = a0 ^ a1 ^ xt(a2) ^ xt(a3) ^ a3;
				e[4 * c + 3] = xt(a0) ^ a0 ^ a1 ^ a2 ^ xt(a3);
			}
		else
			for (i = 0; i < 16; i++)
				e[i] = t[i];
		for (i = 0; i < 16; i++)
			e[i] ^= k[16 * r + i];
	}
	for (i = 0; i < 16; i++)
		sale[i] = e[i];
}

/* (SMP) la «e» de la norma: los octetos al revés (el SMP los da con el menos
 * significativo primero; AES, al revés) */
static void da_vuelta(uint8_t *d, const uint8_t *o)
{
	int i;

	for (i = 0; i < 16; i++)
		d[i] = o[15 - i];
}

void smp_e(const uint8_t k[16], const uint8_t p[16], uint8_t r[16])
{
	uint8_t kk[16], pp[16], rr[16];

	da_vuelta(kk, k);
	da_vuelta(pp, p);
	aes128(kk, pp, rr);
	da_vuelta(r, rr);
}

/* c1 (volumen 3, parte H, 2.2.3): la confirmación del emparejamiento de
 * antes (LE Legacy). Todo con el octeto menos significativo primero, como va
 * por el aire: preq y pres, los 7 octetos de las peticiones; iat/rat, el tipo
 * de dirección (0 pública, 1 al azar); ia/ra, las direcciones */
void smp_c1(const uint8_t k[16], const uint8_t r[16], const uint8_t preq[7], const uint8_t pres[7], uint8_t iat, const uint8_t ia[6],
	    uint8_t rat, const uint8_t ra[6], uint8_t sale[16])
{
	uint8_t p1[16], p2[16], t[16];
	int i;

	/* p1 = pres || preq || rat || iat (del más al menos significativo) */
	p1[0] = iat, p1[1] = rat;
	for (i = 0; i < 7; i++)
		p1[2 + i] = preq[i], p1[9 + i] = pres[i];
	/* p2 = padding || ia || ra */
	for (i = 0; i < 6; i++)
		p2[i] = ra[i], p2[6 + i] = ia[i];
	for (i = 12; i < 16; i++)
		p2[i] = 0;
	for (i = 0; i < 16; i++)
		t[i] = r[i] ^ p1[i];
	smp_e(k, t, t);
	for (i = 0; i < 16; i++)
		t[i] ^= p2[i];
	smp_e(k, t, sale);
}

/* s1: la clave de corto plazo (STK) = e(k, r1' || r2'), con los 8 octetos
 * bajos de cada una: srand y mrand */
void smp_s1(const uint8_t k[16], const uint8_t srand_[16], const uint8_t mrand[16], uint8_t sale[16])
{
	uint8_t r[16];
	int i;

	for (i = 0; i < 8; i++)
		r[i] = mrand[i], r[8 + i] = srand_[i];
	smp_e(k, r, sale);
}
