/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo64/programas/seguridad/tls13/tls13_cripto.c - lo criptográfico
 * de tls13.c que no trae BearSSL 0.6, escrito desde las normas:
 *   - HKDF (RFC 5869) y HKDF-Expand-Label / Derive-Secret (RFC 8446, 7.1)
 *   - el PRF de TLS 1.2 (RFC 5246, 5) con SHA-256 o SHA-384
 *   - RSASSA-PSS, la comprobación (RFC 8017, 8.1.2 y 9.1.2, con MGF1)
 *   - ECDSA: de r||s a la DER de la firma (RFC 3279, 2.2.3)
 *   - el azar (getrandom; en Hispa-64, el ChaCha20 con RDSEED del núcleo)
 */
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/random.h>
#include "tls13_dentro.h"

/* ---- el azar ---- */
int t13_azar(void *d, size_t n)
{
	uint8_t *p = d;
	while (n) {
		ssize_t k = getrandom(p, n > 256 ? 256 : n, 0);
		if (k < 0) {
			if (errno == EINTR)
				continue;
			int f = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
			if (f < 0)
				return -1;
			while (n) {
				k = read(f, p, n);
				if (k <= 0) {
					if (k < 0 && errno == EINTR)
						continue;
					close(f);
					return -1;
				}
				p += k;
				n -= (size_t)k;
			}
			close(f);
			return 0;
		}
		p += k;
		n -= (size_t)k;
	}
	return 0;
}

/* comparar sin ramas que dependan de lo comparado: 0 si son iguales */
int t13_distintos(const void *a, const void *b, size_t n)
{
	const uint8_t *x = a, *y = b;
	unsigned r = 0;
	size_t i;
	for (i = 0; i < n; i++)
		r |= x[i] ^ y[i];
	return r != 0;
}

/* ---- HMAC y HKDF (RFC 5869) ---- */
void t13_hmac(const br_hash_class *h, const void *k, size_t kn,
	      const void *d1, size_t n1, const void *d2, size_t n2, uint8_t *out)
{
	br_hmac_key_context kc;
	br_hmac_context hc;
	br_hmac_key_init(&kc, h, k, kn);
	br_hmac_init(&hc, &kc, 0);
	if (n1)
		br_hmac_update(&hc, d1, n1);
	if (n2)
		br_hmac_update(&hc, d2, n2);
	br_hmac_out(&hc, out);
	t13_borra(&kc, sizeof kc);	/* (los estados con la clave dentro) */
	t13_borra(&hc, sizeof hc);
}

/* PRK = HMAC-Hash(salt, IKM); sin salt, HashLen ceros */
void t13_extract(const br_hash_class *h, const void *salt, size_t sn,
		 const void *ikm, size_t in, uint8_t *prk)
{
	uint8_t cero[64];
	size_t hl = t13_hlen(h);
	if (!salt || !sn) {
		memset(cero, 0, sizeof cero);
		salt = cero;
		sn = hl;
	}
	t13_hmac(h, salt, sn, ikm, in, 0, 0, prk);
}

/* OKM = T(1) | T(2) | ...;  T(i) = HMAC(PRK, T(i-1) | info | i) */
void t13_expand(const br_hash_class *h, const uint8_t *prk, size_t pn,
		const void *info, size_t in, uint8_t *out, size_t on)
{
	br_hmac_key_context kc;
	br_hmac_context hc;
	uint8_t t[64];
	size_t hl = t13_hlen(h), tn = 0, k;
	unsigned i;
	br_hmac_key_init(&kc, h, prk, pn);
	for (i = 1; on; i++) {
		uint8_t c = (uint8_t)i;
		br_hmac_init(&hc, &kc, 0);
		if (tn)
			br_hmac_update(&hc, t, tn);
		if (in)
			br_hmac_update(&hc, info, in);
		br_hmac_update(&hc, &c, 1);
		br_hmac_out(&hc, t);
		tn = hl;
		k = on < hl ? on : hl;
		memcpy(out, t, k);
		out += k;
		on -= k;
	}
	t13_borra(t, sizeof t);
	t13_borra(&kc, sizeof kc);
	t13_borra(&hc, sizeof hc);
}

/* HKDF-Expand-Label(Secret, Label, Context, Length): HkdfLabel =
 * uint16 length || opaque label<7..255> ("tls13 " + Label) || opaque context<0..255> */
void t13_expand_label(const br_hash_class *h, const uint8_t *secreto, const char *etiqueta,
		      const void *ctx, size_t cn, uint8_t *out, size_t on)
{
	uint8_t info[2 + 1 + 255 + 1 + 255];
	size_t ln = strlen(etiqueta), n = 0;
	info[n++] = (uint8_t)(on >> 8);
	info[n++] = (uint8_t)on;
	info[n++] = (uint8_t)(6 + ln);
	memcpy(info + n, "tls13 ", 6);
	n += 6;
	memcpy(info + n, etiqueta, ln);
	n += ln;
	info[n++] = (uint8_t)cn;
	if (cn)
		memcpy(info + n, ctx, cn);
	n += cn;
	t13_expand(h, secreto, t13_hlen(h), info, n, out, on);
}

/* ---- el PRF de TLS 1.2: P_hash(secret, label + seed) ---- */
void t12_prf(const br_hash_class *h, const uint8_t *sec, size_t sn, const char *etiqueta,
	     const void *s1, size_t n1, const void *s2, size_t n2, uint8_t *out, size_t on)
{
	br_hmac_key_context kc;
	br_hmac_context hc;
	uint8_t a[64], t[64];
	size_t hl = t13_hlen(h), ln = strlen(etiqueta), k;
	br_hmac_key_init(&kc, h, sec, sn);
	/* A(1) = HMAC(secret, label + seed) */
	br_hmac_init(&hc, &kc, 0);
	br_hmac_update(&hc, etiqueta, ln);
	br_hmac_update(&hc, s1, n1);
	if (n2)
		br_hmac_update(&hc, s2, n2);
	br_hmac_out(&hc, a);
	while (on) {
		br_hmac_init(&hc, &kc, 0);
		br_hmac_update(&hc, a, hl);
		br_hmac_update(&hc, etiqueta, ln);
		br_hmac_update(&hc, s1, n1);
		if (n2)
			br_hmac_update(&hc, s2, n2);
		br_hmac_out(&hc, t);
		k = on < hl ? on : hl;
		memcpy(out, t, k);
		out += k;
		on -= k;
		br_hmac_init(&hc, &kc, 0);
		br_hmac_update(&hc, a, hl);
		br_hmac_out(&hc, a);
	}
	t13_borra(t, sizeof t);
	t13_borra(a, sizeof a);
	t13_borra(&kc, sizeof kc);
	t13_borra(&hc, sizeof hc);
}

/* ---- RSASSA-PSS: comprobar (RFC 8017, 8.1.2 y EMSA-PSS-VERIFY, 9.1.2) ----
 * la sal, de la longitud del resumen (lo que pide TLS 1.3, 4.2.3) */
static void mgf1(const br_hash_class *h, const uint8_t *sem, size_t sn, uint8_t *m, size_t mn)
{
	br_hash_compat_context hc;
	uint8_t c[4], t[64];
	uint32_t i;
	size_t hl = t13_hlen(h), k, j;
	for (i = 0; mn; i++) {
		c[0] = (uint8_t)(i >> 24);
		c[1] = (uint8_t)(i >> 16);
		c[2] = (uint8_t)(i >> 8);
		c[3] = (uint8_t)i;
		h->init(&hc.vtable);
		h->update(&hc.vtable, sem, sn);
		h->update(&hc.vtable, c, 4);
		h->out(&hc.vtable, t);
		k = mn < hl ? mn : hl;
		for (j = 0; j < k; j++)
			m[j] ^= t[j];
		m += k;
		mn -= k;
	}
}

int t13_pss_vale(const br_hash_class *h, const uint8_t *mhash, const br_rsa_public_key *pk,
		 const uint8_t *firma, size_t fn)
{
	uint8_t em[1024], dbm[1024], mp[8 + 64 + 64], hh[64];
	br_hash_compat_context hc;
	size_t k, hl = t13_hlen(h), sl = hl, embits, emlen, i, dblen;
	const uint8_t *n = pk->n;
	size_t nn = pk->nlen;
	unsigned top;
	while (nn && !*n) {
		n++;
		nn--;
	}
	if (!nn || nn > sizeof em)
		return 0;
	k = nn;
	if (fn != k)
		return 0;
	/* los bits del módulo */
	top = n[0];
	embits = (k - 1) * 8;
	while (top) {
		embits++;
		top >>= 1;
	}
	embits -= 1;			/* emBits = modBits - 1 */
	emlen = (embits + 7) / 8;
	memcpy(em, firma, k);
	if (!br_rsa_i31_public(em, k, pk))	/* s^e mod n (y s < n) */
		return 0;
	if (emlen < k) {		/* modBits - 1 múltiplo de 8: el primero, 0 */
		if (em[0])
			return 0;
		memmove(em, em + 1, emlen);
	}
	if (emlen < hl + sl + 2 || em[emlen - 1] != 0xBC)
		return 0;
	dblen = emlen - hl - 1;
	memcpy(dbm, em, dblen);
	/* los bits de arriba de maskedDB, a cero */
	if (8 * emlen - embits && (dbm[0] >> (8 - (8 * emlen - embits))))
		return 0;
	mgf1(h, em + dblen, hl, dbm, dblen);
	if (8 * emlen - embits)
		dbm[0] &= (uint8_t)(0xFF >> (8 * emlen - embits));
	for (i = 0; i < emlen - hl - sl - 2; i++)
		if (dbm[i])
			return 0;
	if (dbm[emlen - hl - sl - 2] != 0x01)
		return 0;
	memset(mp, 0, 8);
	memcpy(mp + 8, mhash, hl);
	memcpy(mp + 8 + hl, dbm + dblen - sl, sl);
	h->init(&hc.vtable);
	h->update(&hc.vtable, mp, 8 + hl + sl);
	h->out(&hc.vtable, hh);
	return !t13_distintos(hh, em + dblen, hl);
}

/* ---- ECDSA: r||s (de br_ecdsa_i31_sign_raw) a SEQUENCE { INTEGER r, INTEGER s } ---- */
static size_t entero_der(uint8_t *o, const uint8_t *x, size_t n)
{
	size_t k = 0;
	while (n > 1 && !*x) {
		x++;
		n--;
	}
	o[k++] = 0x02;
	if (x[0] & 0x80) {
		o[k++] = (uint8_t)(n + 1);
		o[k++] = 0;
	} else
		o[k++] = (uint8_t)n;
	memcpy(o + k, x, n);
	return k + n;
}

size_t t13_ecdsa_der(const uint8_t *raw, size_t rn, uint8_t *der)
{
	uint8_t t[2 * 70];
	size_t k = entero_der(t, raw, rn / 2);
	k += entero_der(t + k, raw + rn / 2, rn / 2);
	/* (con P-256 nunca pasa de 127: un octeto de longitud) */
	der[0] = 0x30;
	der[1] = (uint8_t)k;
	memcpy(der + 2, t, k);
	return k + 2;
}
