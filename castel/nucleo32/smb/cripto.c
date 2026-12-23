/* cripto.c - SMB.BIN: MD4 (RFC 1320), MD5 (RFC 1321), HMAC (RFC 2104), RC4,
 * AES-CMAC (RFC 4493), AES-CCM (RFC 3610, NIST SP 800-38C), AES-GCM (NIST
 * SP 800-38D) y la KDF de NIST SP 800-108 que usa [MS-SMB2] 3.1.4.2. Escrito
 * aquí de las normas; AES, GHASH, SHA-256/512 y HMAC, de BearSSL 0.6
 * (terceros/bearssl, MIT). Lo comprueban los vectores de las normas
 * (smb/pruebas/vectores.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "cripto.h"
#include "bearssl.h"
#include "inner.h"

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);

void borra(void *d, size_t n)
{
	volatile u8 *p = d;

	while (n--)
		*p++ = 0;
}

int iguales_ct(const void *a, const void *b, size_t n)
{
	const u8 *x = a, *y = b;
	u8 r = 0;

	while (n--)
		r |= *x++ ^ *y++;
	return r;
}

/* ------------------------------------------------------------------ */
/*  MD4 y MD5: los dos con el mismo relleno (RFC 1320 3.1, RFC 1321 3.1) */
/* ------------------------------------------------------------------ */
#define ROTL(x, s) (((x) << (s)) | ((x) >> (32 - (s))))

static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static void pon_le32(u8 *p, u32 v) { p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24; }

static void md4_bloque(u32 h[4], const u8 *b)
{
	u32 x[16], a = h[0], bb = h[1], c = h[2], d = h[3];
	static const u8 s1[4] = { 3, 7, 11, 19 }, s2[4] = { 3, 5, 9, 13 }, s3[4] = { 3, 9, 11, 15 };
	static const u8 o3[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
	int i;
	u32 t;

	for (i = 0; i < 16; i++)
		x[i] = le32(b + 4 * i);
	for (i = 0; i < 16; i++) {	/* vuelta 1: F(x,y,z) = xy v ¬xz */
		t = a + ((bb & c) | (~bb & d)) + x[i];
		t = ROTL(t, s1[i & 3]);
		a = d, d = c, c = bb, bb = t;
	}
	for (i = 0; i < 16; i++) {	/* vuelta 2: G = mayoría, + 5A827999 */
		int k = (i & 3) * 4 + (i >> 2);
		t = a + ((bb & c) | (bb & d) | (c & d)) + x[k] + 0x5A827999u;
		t = ROTL(t, s2[i & 3]);
		a = d, d = c, c = bb, bb = t;
	}
	for (i = 0; i < 16; i++) {	/* vuelta 3: H = x^y^z, + 6ED9EBA1 */
		t = a + (bb ^ c ^ d) + x[o3[i]] + 0x6ED9EBA1u;
		t = ROTL(t, s3[i & 3]);
		a = d, d = c, c = bb, bb = t;
	}
	h[0] += a, h[1] += bb, h[2] += c, h[3] += d;
}

static void md5_bloque(u32 h[4], const u8 *b)
{
	static const u32 K[64] = {
		0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
		0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
		0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
		0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
		0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
		0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
		0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
		0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
	static const u8 S[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
	u32 x[16], a = h[0], bb = h[1], c = h[2], d = h[3], f, t;
	int i, g;

	for (i = 0; i < 16; i++)
		x[i] = le32(b + 4 * i);
	for (i = 0; i < 64; i++) {
		if (i < 16)
			f = (bb & c) | (~bb & d), g = i;
		else if (i < 32)
			f = (d & bb) | (~d & c), g = (5 * i + 1) & 15;
		else if (i < 48)
			f = bb ^ c ^ d, g = (3 * i + 5) & 15;
		else
			f = c ^ (bb | ~d), g = (7 * i) & 15;
		t = a + f + K[i] + x[g];
		a = d, d = c, c = bb;
		bb = bb + ROTL(t, S[(i >> 4) * 4 + (i & 3)]);
	}
	h[0] += a, h[1] += bb, h[2] += c, h[3] += d;
}

typedef struct { u32 h[4]; u64 n; u8 b[64]; int k, es5; } md_ctx;

static void md_inicia(md_ctx *c, int es5)
{
	c->h[0] = 0x67452301, c->h[1] = 0xefcdab89, c->h[2] = 0x98badcfe, c->h[3] = 0x10325476;
	c->n = 0, c->k = 0, c->es5 = es5;
}

static void md_mas(md_ctx *c, const void *d, size_t n)
{
	const u8 *p = d;

	c->n += n;
	while (n--) {
		c->b[c->k++] = *p++;
		if (c->k == 64) {
			if (c->es5)
				md5_bloque(c->h, c->b);
			else
				md4_bloque(c->h, c->b);
			c->k = 0;
		}
	}
}

static void md_fin(md_ctx *c, u8 r[16])
{
	u8 l[8];
	u64 bits = c->n * 8;
	int i;

	for (i = 0; i < 8; i++)
		l[i] = (u8)(bits >> (8 * i));
	md_mas(c, "\x80", 1);
	while (c->k != 56)
		md_mas(c, "", 1);
	md_mas(c, l, 8);
	for (i = 0; i < 4; i++)
		pon_le32(r + 4 * i, c->h[i]);
	borra(c, sizeof *c);
}

void md4(const void *d, size_t n, u8 r[16])
{
	md_ctx c;

	md_inicia(&c, 0);
	md_mas(&c, d, n);
	md_fin(&c, r);
}

void md5(const void *d, size_t n, u8 r[16])
{
	md_ctx c;

	md_inicia(&c, 1);
	md_mas(&c, d, n);
	md_fin(&c, r);
}

/* RFC 2104 con MD5 (bloque de 64) */
void hmac_md5(const u8 *clave, size_t nc, const void *d1, size_t n1, const void *d2, size_t n2,
	      const void *d3, size_t n3, u8 r[16])
{
	u8 k[64], t[16];
	md_ctx c;
	int i;

	memset(k, 0, 64);
	if (nc > 64)
		md5(clave, nc, k);
	else
		memcpy(k, clave, nc);
	for (i = 0; i < 64; i++)
		k[i] ^= 0x36;
	md_inicia(&c, 1);
	md_mas(&c, k, 64);
	if (d1)
		md_mas(&c, d1, n1);
	if (d2)
		md_mas(&c, d2, n2);
	if (d3)
		md_mas(&c, d3, n3);
	md_fin(&c, t);
	for (i = 0; i < 64; i++)
		k[i] ^= 0x36 ^ 0x5c;
	md_inicia(&c, 1);
	md_mas(&c, k, 64);
	md_mas(&c, t, 16);
	md_fin(&c, r);
	borra(k, sizeof k);
	borra(t, sizeof t);
}

/* ------------------------------------------------------------------ */
/*  RC4                                                               */
/* ------------------------------------------------------------------ */
void rc4_inicia(rc4_ctx *c, const u8 *clave, size_t n)
{
	int i;
	u8 j = 0, t;

	for (i = 0; i < 256; i++)
		c->s[i] = (u8)i;
	for (i = 0; i < 256; i++) {
		j = (u8)(j + c->s[i] + clave[i % n]);
		t = c->s[i], c->s[i] = c->s[j], c->s[j] = t;
	}
	c->i = c->j = 0;
}

void rc4(rc4_ctx *c, u8 *d, size_t n)
{
	u8 t;

	while (n--) {
		c->i++;
		c->j = (u8)(c->j + c->s[c->i]);
		t = c->s[c->i], c->s[c->i] = c->s[c->j], c->s[c->j] = t;
		*d++ ^= c->s[(u8)(c->s[c->i] + c->s[c->j])];
	}
}

/* ------------------------------------------------------------------ */
/*  SHA-256, HMAC-SHA256 y SHA-512 (BearSSL)                           */
/* ------------------------------------------------------------------ */
void sha256(const void *d, size_t n, u8 r[32])
{
	br_sha256_context c;

	br_sha256_init(&c);
	br_sha256_update(&c, d, n);
	br_sha256_out(&c, r);
}

/* (SM-19) el pozo propio de SMB.BIN (cripto.h) */
void pozo_remueve(struct pozo_smb *p, const void *d, size_t n)
{
	br_sha256_context c;
	u8 t = 0x03;

	br_sha256_init(&c);
	br_sha256_update(&c, &t, 1);
	br_sha256_update(&c, p->estado, 32);
	if (n)
		br_sha256_update(&c, d, n);
	br_sha256_out(&c, p->estado);
	borra(&c, sizeof c);
}

void pozo_saca(struct pozo_smb *p, const u8 nucleo[32], u32 ciclos, u32 tics, u8 *d, size_t n)
{
	br_sha256_context c;
	u8 h[32], s[32], b[12], t;

	while (n) {
		size_t k = n < 32 ? n : 32;
		p->cuenta++;
		pon_le32(b, ciclos), pon_le32(b + 4, tics), pon_le32(b + 8, p->cuenta);
		br_sha256_init(&c);
		br_sha256_update(&c, "Hispa-SMB azar", 14);
		br_sha256_update(&c, p->estado, 32);
		br_sha256_update(&c, nucleo, 32);
		br_sha256_update(&c, b, 12);
		br_sha256_out(&c, h);
		t = 0x01;
		br_sha256_init(&c);
		br_sha256_update(&c, &t, 1);
		br_sha256_update(&c, h, 32);
		br_sha256_out(&c, s);
		memcpy(d, s, k);
		t = 0x02;
		br_sha256_init(&c);
		br_sha256_update(&c, &t, 1);
		br_sha256_update(&c, h, 32);
		br_sha256_out(&c, p->estado);
		d += k, n -= k;
	}
	borra(&c, sizeof c), borra(h, sizeof h), borra(s, sizeof s);
}

void hmac_sha256(const u8 *clave, size_t nc, const void *d1, size_t n1, const void *d2, size_t n2, u8 r[32])
{
	br_hmac_key_context kc;
	br_hmac_context c;

	br_hmac_key_init(&kc, &br_sha256_vtable, clave, nc);
	br_hmac_init(&c, &kc, 0);
	if (d1)
		br_hmac_update(&c, d1, n1);
	if (d2)
		br_hmac_update(&c, d2, n2);
	br_hmac_out(&c, r);
	borra(&kc, sizeof kc);
	borra(&c, sizeof c);
}

void sha512_dos(const void *a, size_t na, const void *b, size_t nb, u8 r[64])
{
	br_sha512_context c;

	br_sha512_init(&c);
	br_sha512_update(&c, a, na);
	br_sha512_update(&c, b, nb);
	br_sha512_out(&c, r);
}

/* ------------------------------------------------------------------ */
/*  AES-128 y AES-CMAC (RFC 4493)                                      */
/* ------------------------------------------------------------------ */
void aes_prepara(aes_clave *k, const u8 clave[16])
{
	k->vueltas = br_aes_keysched(k->sk, clave, 16);
}

void aes_bloque(const aes_clave *k, u8 b[16])
{
	br_aes_big_encrypt(k->vueltas, k->sk, b);
}

/* duplica en GF(2^128) (RFC 4493 2.3: el «Generate_Subkey») */
static void dobla(u8 b[16])
{
	int i;
	u8 c = b[0] & 0x80;

	for (i = 0; i < 15; i++)
		b[i] = (u8)(b[i] << 1 | b[i + 1] >> 7);
	b[15] = (u8)(b[15] << 1);
	if (c)
		b[15] ^= 0x87;
}

void aes_cmac(const u8 clave[16], const void *d, size_t n, u8 r[16])
{
	aes_clave k;
	u8 k1[16], x[16];
	const u8 *p = d;
	size_t i, b;

	aes_prepara(&k, clave);
	memset(k1, 0, 16);
	aes_bloque(&k, k1);
	dobla(k1);				/* K1 */
	memset(x, 0, 16);
	b = n ? (n + 15) / 16 : 1;
	for (i = 0; i + 1 < b; i++) {
		int j;
		for (j = 0; j < 16; j++)
			x[j] ^= p[16 * i + j];
		aes_bloque(&k, x);
	}
	{
		size_t resto = n - 16 * (b - 1), j;
		if (n && resto == 16) {
			for (j = 0; j < 16; j++)
				x[j] ^= p[16 * (b - 1) + j] ^ k1[j];
		} else {
			dobla(k1);		/* K2, para el último incompleto */
			for (j = 0; j < resto; j++)
				x[j] ^= p[16 * (b - 1) + j];
			x[resto] ^= 0x80;
			for (j = 0; j < 16; j++)
				x[j] ^= k1[j];
		}
	}
	aes_bloque(&k, x);
	memcpy(r, x, 16);
	borra(&k, sizeof k);
	borra(k1, 16);
}

/* ------------------------------------------------------------------ */
/*  AES-CCM (RFC 3610)                                                 */
/* ------------------------------------------------------------------ */
/* el bloque A_i del contador (RFC 3610 2.3): banderas L-1, el nonce, i */
static void ccm_ctr(u8 a[16], const u8 *nonce, size_t nn, u32 i)
{
	size_t l = 15 - nn, j;

	memset(a, 0, 16);
	a[0] = (u8)(l - 1);
	memcpy(a + 1, nonce, nn);
	for (j = 0; j < l && j < 4; j++)
		a[15 - j] = (u8)(i >> (8 * j));
}

static void ccm_mac(const aes_clave *k, const u8 *nonce, size_t nn, const u8 *aad, size_t na,
		    const u8 *d, size_t n, size_t m, u8 x[16])
{
	size_t l = 15 - nn, j, i;
	u8 b[16];

	/* B0: banderas, nonce, largo */
	memset(b, 0, 16);
	b[0] = (u8)((na ? 64 : 0) | (((m - 2) / 2) << 3) | (l - 1));
	memcpy(b + 1, nonce, nn);
	for (j = 0; j < l; j++)
		b[15 - j] = j < sizeof(size_t) ? (u8)(n >> (8 * j)) : 0;
	memcpy(x, b, 16);
	aes_bloque(k, x);
	if (na) {
		/* el largo de lo asociado (aquí siempre menos de 65280) y lo asociado */
		u8 t[16];
		size_t k2 = 2, p = 0;
		memset(t, 0, 16);
		t[0] = (u8)(na >> 8), t[1] = (u8)na;
		while (p < na) {
			while (k2 < 16 && p < na)
				t[k2++] = aad[p++];
			for (i = 0; i < 16; i++)
				x[i] ^= t[i];
			aes_bloque(k, x);
			memset(t, 0, 16);
			k2 = 0;
		}
	}
	for (j = 0; j < n; j += 16) {
		for (i = 0; i < 16 && j + i < n; i++)
			x[i] ^= d[j + i];
		aes_bloque(k, x);
	}
}

static void ccm_xor(const aes_clave *k, const u8 *nonce, size_t nn, u8 *d, size_t n)
{
	u8 s[16];
	size_t j, i;
	u32 c = 1;

	for (j = 0; j < n; j += 16, c++) {
		ccm_ctr(s, nonce, nn, c);
		aes_bloque(k, s);
		for (i = 0; i < 16 && j + i < n; i++)
			d[j + i] ^= s[i];
	}
}

void ccm_cifra(const u8 clave[16], const u8 *nonce, size_t nn, const void *aad, size_t na,
	       u8 *d, size_t n, u8 *marca, size_t m)
{
	aes_clave k;
	u8 x[16], s[16];
	size_t i;

	aes_prepara(&k, clave);
	ccm_mac(&k, nonce, nn, aad, na, d, n, m, x);
	ccm_ctr(s, nonce, nn, 0);
	aes_bloque(&k, s);
	for (i = 0; i < m; i++)
		marca[i] = x[i] ^ s[i];
	ccm_xor(&k, nonce, nn, d, n);
	borra(&k, sizeof k);
}

int ccm_abre(const u8 clave[16], const u8 *nonce, size_t nn, const void *aad, size_t na,
	     u8 *d, size_t n, const u8 *marca, size_t m)
{
	aes_clave k;
	u8 x[16], s[16];
	size_t i;
	int r;

	aes_prepara(&k, clave);
	ccm_xor(&k, nonce, nn, d, n);
	ccm_mac(&k, nonce, nn, aad, na, d, n, m, x);
	ccm_ctr(s, nonce, nn, 0);
	aes_bloque(&k, s);
	for (i = 0; i < m; i++)
		x[i] ^= s[i];
	r = iguales_ct(x, marca, m);
	if (r) {
		/* no vale: lo descifrado no se deja */
		ccm_xor(&k, nonce, nn, d, n);
	}
	borra(&k, sizeof k);
	return r ? -1 : 0;
}

/* ------------------------------------------------------------------ */
/*  AES-GCM (SP 800-38D) con nonce de 96 bits                          */
/* ------------------------------------------------------------------ */
static void gcm_marca(const br_aes_big_ctr_keys *ck, const u8 h[16], const u8 nonce[12],
		      const u8 *aad, size_t na, const u8 *c, size_t n, u8 marca[16])
{
	u8 y[16], l[16], e[16];
	u64 ba = (u64)na * 8, bc = (u64)n * 8;
	int i;

	memset(y, 0, 16);
	br_ghash_ctmul32(y, h, aad, na);
	br_ghash_ctmul32(y, h, c, n);
	for (i = 0; i < 8; i++) {
		l[i] = (u8)(ba >> (56 - 8 * i));
		l[8 + i] = (u8)(bc >> (56 - 8 * i));
	}
	br_ghash_ctmul32(y, h, l, 16);
	memset(e, 0, 16);
	br_aes_big_ctr_run(ck, nonce, 1, e, 16);	/* E(J0) */
	for (i = 0; i < 16; i++)
		marca[i] = y[i] ^ e[i];
}

void gcm_cifra(const u8 clave[16], const u8 nonce[12], const void *aad, size_t na, u8 *d, size_t n, u8 marca[16])
{
	br_aes_big_ctr_keys ck;
	u8 h[16];

	br_aes_big_ctr_init(&ck, clave, 16);
	memset(h, 0, 16);
	br_aes_big_encrypt(ck.num_rounds, ck.skey, h);
	br_aes_big_ctr_run(&ck, nonce, 2, d, n);
	gcm_marca(&ck, h, nonce, aad, na, d, n, marca);
	borra(&ck, sizeof ck);
}

int gcm_abre(const u8 clave[16], const u8 nonce[12], const void *aad, size_t na, u8 *d, size_t n, const u8 marca[16])
{
	br_aes_big_ctr_keys ck;
	u8 h[16], t[16];
	int r;

	br_aes_big_ctr_init(&ck, clave, 16);
	memset(h, 0, 16);
	br_aes_big_encrypt(ck.num_rounds, ck.skey, h);
	gcm_marca(&ck, h, nonce, aad, na, d, n, t);
	r = iguales_ct(t, marca, 16);
	if (!r)
		br_aes_big_ctr_run(&ck, nonce, 2, d, n);
	borra(&ck, sizeof ck);
	return r ? -1 : 0;
}

/* ------------------------------------------------------------------ */
/*  SP 800-108, modo contador, una vuelta (L = 128)                    */
/* ------------------------------------------------------------------ */
void kdf_smb3(const u8 clave[16], const void *etiqueta, size_t ne, const void *contexto, size_t nx, u8 r[16])
{
	u8 b[4 + 64 + 1 + 128 + 4], h[32];
	size_t n = 0;

	if (ne > 64 || nx > 128)
		return;
	b[n++] = 0, b[n++] = 0, b[n++] = 0, b[n++] = 1;	/* i = 1 */
	memcpy(b + n, etiqueta, ne), n += ne;
	b[n++] = 0;					/* el separador */
	memcpy(b + n, contexto, nx), n += nx;
	b[n++] = 0, b[n++] = 0, b[n++] = 0, b[n++] = 128;	/* L = 128 bits */
	hmac_sha256(clave, 16, b, n, 0, 0, h);
	memcpy(r, h, 16);
	borra(h, sizeof h);
}
