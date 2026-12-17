/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/totp.c - el Panel Hispa: el segundo paso
 * para entrar. Escrito desde las normas:
 *   SHA-1       FIPS 180-4 (sección 6.1)
 *   HMAC        RFC 2104
 *   base32      RFC 4648 (sección 6), sin «=»
 *   HOTP        RFC 4226 (el truncado dinámico, sección 5.3)
 *   TOTP        RFC 6238 (T = (hora - 0) / 30)
 * (SHA-1 aquí solo hace de HMAC, que es lo que piden las apps de TOTP; en
 * HMAC, las colisiones de SHA-1 no cuentan.) */
#include <string.h>
#include "comun.h"

/* ---- SHA-1 ---- */
#define ROTL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

static void sha1_bloque(uint32_t h[5], const uint8_t *b)
{
	uint32_t w[80], a, bb, c, d, e, t;
	int i;
	for (i = 0; i < 16; i++)
		w[i] = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
	for (i = 16; i < 80; i++)
		w[i] = ROTL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
	a = h[0];
	bb = h[1];
	c = h[2];
	d = h[3];
	e = h[4];
	for (i = 0; i < 80; i++) {
		uint32_t f, k;
		if (i < 20) {
			f = (bb & c) | (~bb & d);
			k = 0x5a827999;
		} else if (i < 40) {
			f = bb ^ c ^ d;
			k = 0x6ed9eba1;
		} else if (i < 60) {
			f = (bb & c) | (bb & d) | (c & d);
			k = 0x8f1bbcdc;
		} else {
			f = bb ^ c ^ d;
			k = 0xca62c1d6;
		}
		t = ROTL(a, 5) + f + e + k + w[i];
		e = d;
		d = c;
		c = ROTL(bb, 30);
		bb = a;
		a = t;
	}
	h[0] += a;
	h[1] += bb;
	h[2] += c;
	h[3] += d;
	h[4] += e;
}

typedef struct {
	uint32_t h[5];
	uint8_t b[64];
	uint64_t n;
} sha1_ctx;

static void sha1_ini(sha1_ctx *c)
{
	c->h[0] = 0x67452301;
	c->h[1] = 0xefcdab89;
	c->h[2] = 0x98badcfe;
	c->h[3] = 0x10325476;
	c->h[4] = 0xc3d2e1f0;
	c->n = 0;
}

static void sha1_mas(sha1_ctx *c, const void *d, size_t n)
{
	const uint8_t *p = d;
	while (n) {
		size_t k = c->n % 64, m = 64 - k;
		if (m > n)
			m = n;
		memcpy(c->b + k, p, m);
		c->n += m;
		p += m;
		n -= m;
		if (c->n % 64 == 0)
			sha1_bloque(c->h, c->b);
	}
}

static void sha1_fin(sha1_ctx *c, uint8_t r[20])
{
	uint64_t bits = c->n * 8;
	uint8_t uno = 0x80, cero = 0, l[8];
	int i;
	sha1_mas(c, &uno, 1);
	while (c->n % 64 != 56)
		sha1_mas(c, &cero, 1);
	for (i = 0; i < 8; i++)
		l[i] = (uint8_t)(bits >> (56 - 8 * i));
	sha1_mas(c, l, 8);
	for (i = 0; i < 20; i++)
		r[i] = (uint8_t)(c->h[i / 4] >> (24 - 8 * (i % 4)));
}

void sha1(const void *d, size_t n, uint8_t r[20])
{
	sha1_ctx c;
	sha1_ini(&c);
	sha1_mas(&c, d, n);
	sha1_fin(&c, r);
}

void hmac_sha1(const uint8_t *k, size_t nk, const void *d, size_t n, uint8_t r[20])
{
	uint8_t kk[64], ip[64], op[64], in[20];
	sha1_ctx c;
	int i;
	memset(kk, 0, sizeof kk);
	if (nk > 64)
		sha1(k, nk, kk);
	else
		memcpy(kk, k, nk);
	for (i = 0; i < 64; i++) {
		ip[i] = kk[i] ^ 0x36;
		op[i] = kk[i] ^ 0x5c;
	}
	sha1_ini(&c);
	sha1_mas(&c, ip, 64);
	sha1_mas(&c, d, n);
	sha1_fin(&c, in);
	sha1_ini(&c);
	sha1_mas(&c, op, 64);
	sha1_mas(&c, in, 20);
	sha1_fin(&c, r);
	memset(kk, 0, sizeof kk);
	memset(ip, 0, sizeof ip);
	memset(op, 0, sizeof op);
}

/* ---- SHA-256 (FIPS 180-4, sección 6.2): la huella del certificado del panel ---- */
#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
static const uint32_t K256[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
	0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
	0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
	0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

static void sha256_bloque(uint32_t h[8], const uint8_t *b)
{
	uint32_t w[64], v[8], t1, t2;
	int i;
	for (i = 0; i < 16; i++)
		w[i] = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
	for (i = 16; i < 64; i++)
		w[i] = (ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^ (w[i - 2] >> 10)) + w[i - 7] + (ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 16];
	memcpy(v, h, sizeof v);
	for (i = 0; i < 64; i++) {
		t1 = v[7] + (ROTR(v[4], 6) ^ ROTR(v[4], 11) ^ ROTR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K256[i] + w[i];
		t2 = (ROTR(v[0], 2) ^ ROTR(v[0], 13) ^ ROTR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
		v[7] = v[6];
		v[6] = v[5];
		v[5] = v[4];
		v[4] = v[3] + t1;
		v[3] = v[2];
		v[2] = v[1];
		v[1] = v[0];
		v[0] = t1 + t2;
	}
	for (i = 0; i < 8; i++)
		h[i] += v[i];
}

void sha256(const void *d, size_t n, uint8_t r[32])
{
	uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	const uint8_t *p = d;
	uint8_t b[128];
	size_t i, k, resto = n % 64, ext;
	uint64_t bits = (uint64_t)n * 8;
	for (i = 0; i + 64 <= n; i += 64)
		sha256_bloque(h, p + i);
	memset(b, 0, sizeof b);
	memcpy(b, p + i, resto);
	b[resto] = 0x80;
	ext = resto < 56 ? 64 : 128;
	for (k = 0; k < 8; k++)
		b[ext - 1 - k] = (uint8_t)(bits >> (8 * k));
	sha256_bloque(h, b);
	if (ext == 128)
		sha256_bloque(h, b + 64);
	for (i = 0; i < 32; i++)
		r[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}

/* ---- base64 (RFC 4648, sección 4; el saludo del WebSocket) ---- */
int base64_cod(const uint8_t *d, size_t n, char *s, size_t cabe)
{
	static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t i, k = 0;
	if ((n + 2) / 3 * 4 + 1 > cabe)
		return -1;
	for (i = 0; i + 2 < n; i += 3) {
		uint32_t v = (uint32_t)d[i] << 16 | (uint32_t)d[i + 1] << 8 | d[i + 2];
		s[k++] = A[v >> 18];
		s[k++] = A[(v >> 12) & 63];
		s[k++] = A[(v >> 6) & 63];
		s[k++] = A[v & 63];
	}
	if (n - i == 1) {
		uint32_t v = (uint32_t)d[i] << 16;
		s[k++] = A[v >> 18];
		s[k++] = A[(v >> 12) & 63];
		s[k++] = '=';
		s[k++] = '=';
	} else if (n - i == 2) {
		uint32_t v = (uint32_t)d[i] << 16 | (uint32_t)d[i + 1] << 8;
		s[k++] = A[v >> 18];
		s[k++] = A[(v >> 12) & 63];
		s[k++] = A[(v >> 6) & 63];
		s[k++] = '=';
	}
	s[k] = 0;
	return (int)k;
}

int base64_dec(const char *s, uint8_t *d, size_t cabe)
{
	uint32_t acc = 0;
	int bits = 0;
	size_t k = 0;
	for (; *s; s++) {
		int v;
		char c = *s;
		if (c >= 'A' && c <= 'Z')
			v = c - 'A';
		else if (c >= 'a' && c <= 'z')
			v = c - 'a' + 26;
		else if (c >= '0' && c <= '9')
			v = c - '0' + 52;
		else if (c == '+')
			v = 62;
		else if (c == '/')
			v = 63;
		else if (c == '=' || c == '\n' || c == '\r' || c == ' ')
			continue;
		else
			return -1;
		acc = acc << 6 | (uint32_t)v;
		bits += 6;
		if (bits >= 8) {
			if (k >= cabe)
				return -1;
			d[k++] = (uint8_t)(acc >> (bits - 8));
			bits -= 8;
		}
	}
	return (int)k;
}

/* ---- base32 ---- */
static const char B32[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

int base32_cod(const uint8_t *d, size_t n, char *s, size_t cabe)
{
	size_t i, k = 0;
	uint32_t acc = 0;
	int bits = 0;
	for (i = 0; i < n; i++) {
		acc = acc << 8 | d[i];
		bits += 8;
		while (bits >= 5) {
			if (k + 1 >= cabe)
				return -1;
			s[k++] = B32[(acc >> (bits - 5)) & 31];
			bits -= 5;
		}
	}
	if (bits) {
		if (k + 1 >= cabe)
			return -1;
		s[k++] = B32[(acc << (5 - bits)) & 31];
	}
	s[k] = 0;
	return (int)k;
}

/* acepta minúsculas, espacios y «-» (como lo teclea una persona) y «=» al final */
int base32_dec(const char *s, uint8_t *d, size_t cabe)
{
	uint32_t acc = 0;
	int bits = 0;
	size_t k = 0;
	for (; *s; s++) {
		char c = *s;
		const char *p;
		if (c == ' ' || c == '-')
			continue;
		if (c == '=')
			break;
		if (c >= 'a' && c <= 'z')
			c -= 32;
		p = strchr(B32, c);
		if (!p || !c)
			return -1;
		acc = acc << 5 | (uint32_t)(p - B32);
		bits += 5;
		if (bits >= 8) {
			if (k >= cabe)
				return -1;
			d[k++] = (uint8_t)(acc >> (bits - 8));
			bits -= 8;
		}
	}
	return (int)k;
}

/* ---- HOTP y TOTP ---- */
uint32_t hotp(const uint8_t *k, size_t nk, uint64_t c, int cifras)
{
	uint8_t m[8], h[20];
	uint32_t b, mod = 1;
	int i, o;
	for (i = 0; i < 8; i++)
		m[i] = (uint8_t)(c >> (56 - 8 * i));
	hmac_sha1(k, nk, m, 8, h);
	o = h[19] & 15;
	b = ((uint32_t)(h[o] & 0x7f) << 24) | (uint32_t)h[o + 1] << 16 | (uint32_t)h[o + 2] << 8 | h[o + 3];
	for (i = 0; i < cifras; i++)
		mod *= 10;
	return b % mod;
}

uint32_t totp(const uint8_t *k, size_t nk, int64_t t, int paso, int cifras)
{
	return hotp(k, nk, (uint64_t)(t / paso), cifras);
}

int64_t totp_comprueba(const uint8_t *k, size_t nk, const char *codigo, int64_t t, int64_t ultimo)
{
	uint32_t v = 0;
	int64_t c = t / 30, d, bueno = -1;
	int i;
	for (i = 0; codigo[i]; i++) {
		if (codigo[i] < '0' || codigo[i] > '9')
			return -1;
		v = v * 10 + (uint32_t)(codigo[i] - '0');
	}
	if (i != 6)
		return -1;
	/* los tres se miran siempre (que no se note por el tiempo cuál era) */
	for (d = -1; d <= 1; d++) {
		uint32_t x = hotp(k, nk, (uint64_t)(c + d), 6);
		if (x == v && c + d > ultimo && bueno < 0)
			bueno = c + d;
	}
	return bueno;
}
