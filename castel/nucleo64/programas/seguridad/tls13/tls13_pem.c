/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo64/programas/seguridad/tls13/tls13_pem.c - leer PEM para
 * tls13.c: las autoridades (CERTIFICATE), la cadena del servidor y su clave
 * EC (EC PRIVATE KEY o PRIVATE KEY), con los decodificadores de BearSSL */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "tls13_dentro.h"

/* Lo que se lee puede ser la clave privada (en PEM y en DER): nada de
 * realloc, que dejaría la copia vieja sin borrar; se crece a mano, borrando,
 * y todo se borra antes de liberarlo (t13_borra). */
static unsigned char *crece(unsigned char *p, size_t usado, size_t nuevo)
{
	unsigned char *q = malloc(nuevo);
	if (!q)
		return 0;
	if (p) {
		memcpy(q, p, usado);
		t13_borra(p, usado);
		free(p);
	}
	return q;
}

struct trozo {
	unsigned char *p;
	size_t n, cap;
};

static void junta(void *c, const void *b, size_t n)
{
	struct trozo *t = c;
	if (t->n + n > t->cap) {
		size_t cap = t->cap ? t->cap : 1024;
		unsigned char *q;
		while (cap < t->n + n)
			cap *= 2;
		q = crece(t->p, t->cap, cap);
		if (!q)
			return;
		t->p = q;
		t->cap = cap;
	}
	memcpy(t->p + t->n, b, n);
	t->n += n;
}

/* (con read y sin stdio: el búfer de un FILE se liberaría sin borrar) */
static unsigned char *lee_archivo(const char *ruta, size_t *n, size_t *cap)
{
	int f = open(ruta, O_RDONLY | O_CLOEXEC);
	unsigned char *b = 0, *q;
	ssize_t k;
	*n = 0;
	*cap = 0;
	if (f < 0)
		return 0;
	for (;;) {
		q = crece(b, *cap, *n + 65536);
		if (!q)
			goto mal;
		b = q;
		*cap = *n + 65536;
		k = read(f, b + *n, 65536);
		if (k < 0 && errno == EINTR)
			continue;
		if (k < 0)
			goto mal;
		if (!k)
			break;
		*n += (size_t)k;
	}
	close(f);
	return b;
mal:
	if (b)
		t13_borra(b, *cap);
	free(b);
	close(f);
	*n = *cap = 0;
	return 0;
}

/* recorre los objetos PEM: cb(nombre, der, n, ctx) por cada uno; -1 si está mal */
static int recorre(const char *ruta, int (*cb)(const char *, unsigned char *, size_t, void *), void *ctx)
{
	br_pem_decoder_context pc;
	size_t n, bcap, p = 0;
	unsigned char *b = lee_archivo(ruta, &n, &bcap);
	struct trozo t = { 0, 0, 0 };
	char nombre[128] = "";
	int dentro = 0, r = 0;
	if (!b)
		return -1;
	br_pem_decoder_init(&pc);
	while (p < n || dentro) {
		size_t k = br_pem_decoder_push(&pc, b + p, n - p);
		p += k;
		switch (br_pem_decoder_event(&pc)) {
		case BR_PEM_BEGIN_OBJ:
			snprintf(nombre, sizeof nombre, "%s", br_pem_decoder_name(&pc));
			t.n = 0;
			br_pem_decoder_setdest(&pc, junta, &t);
			dentro = 1;
			break;
		case BR_PEM_END_OBJ:
			if (cb(nombre, t.p, t.n, ctx) < 0)
				r = -1;
			dentro = 0;
			break;
		case BR_PEM_ERROR:
			r = -1;
			p = n;
			dentro = 0;
			break;
		default:
			if (p >= n) {
				/* (el final sin salto de línea) */
				if (dentro) {
					br_pem_decoder_push(&pc, "\n", 1);
					if (br_pem_decoder_event(&pc) == BR_PEM_END_OBJ && cb(nombre, t.p, t.n, ctx) < 0)
						r = -1;
				}
				dentro = 0;
			}
		}
	}
	if (t.p)
		t13_borra(t.p, t.cap);
	free(t.p);
	t13_borra(b, bcap);
	free(b);
	t13_borra(&pc, sizeof pc);
	return r;
}

static void *copia(const void *p, size_t n)
{
	void *q = malloc(n ? n : 1);
	if (q && n)
		memcpy(q, p, n);
	return q;
}

struct anclas {
	br_x509_trust_anchor *a;
	size_t n;
};

static int una_ancla(const char *nombre, unsigned char *der, size_t n, void *ctx)
{
	struct anclas *A = ctx;
	br_x509_decoder_context dc;
	struct trozo dn = { 0, 0, 0 };
	br_x509_pkey *pk;
	br_x509_trust_anchor *ta, *q;
	if (strcmp(nombre, "CERTIFICATE") && strcmp(nombre, "TRUSTED CERTIFICATE"))
		return 0;
	br_x509_decoder_init(&dc, junta, &dn);
	br_x509_decoder_push(&dc, der, n);
	pk = br_x509_decoder_get_pkey(&dc);
	if (!pk) {
		free(dn.p);
		return 0;		/* (uno que BearSSL no entiende: se salta) */
	}
	q = realloc(A->a, (A->n + 1) * sizeof *A->a);
	if (!q) {
		free(dn.p);
		return -1;
	}
	A->a = q;
	ta = &A->a[A->n++];
	memset(ta, 0, sizeof *ta);
	ta->dn.data = dn.p;
	ta->dn.len = dn.n;
	ta->flags = br_x509_decoder_isCA(&dc) ? BR_X509_TA_CA : 0;
	ta->pkey.key_type = pk->key_type;
	if (pk->key_type == BR_KEYTYPE_RSA) {
		ta->pkey.key.rsa.n = copia(pk->key.rsa.n, pk->key.rsa.nlen);
		ta->pkey.key.rsa.nlen = pk->key.rsa.nlen;
		ta->pkey.key.rsa.e = copia(pk->key.rsa.e, pk->key.rsa.elen);
		ta->pkey.key.rsa.elen = pk->key.rsa.elen;
	} else {
		ta->pkey.key.ec.curve = pk->key.ec.curve;
		ta->pkey.key.ec.q = copia(pk->key.ec.q, pk->key.ec.qlen);
		ta->pkey.key.ec.qlen = pk->key.ec.qlen;
	}
	return 0;
}

int tls13_anclas_pem(const char *ruta, br_x509_trust_anchor **a, size_t *n)
{
	struct anclas A = { *a, *n };
	int r = recorre(ruta, una_ancla, &A);
	*a = A.a;
	*n = A.n;
	return r;
}

struct cadena {
	br_x509_certificate *c;
	size_t n;
};

static int un_cert(const char *nombre, unsigned char *der, size_t n, void *ctx)
{
	struct cadena *C = ctx;
	br_x509_certificate *q;
	if (strcmp(nombre, "CERTIFICATE"))
		return 0;
	q = realloc(C->c, (C->n + 1) * sizeof *C->c);
	if (!q)
		return -1;
	C->c = q;
	C->c[C->n].data = copia(der, n);
	C->c[C->n].data_len = n;
	C->n++;
	return 0;
}

int tls13_cadena_pem(const char *ruta, br_x509_certificate **c, size_t *n)
{
	struct cadena C = { 0, 0 };
	int r = recorre(ruta, un_cert, &C);
	*c = C.c;
	*n = C.n;
	return r < 0 || !C.n ? -1 : 0;
}

static int una_clave(const char *nombre, unsigned char *der, size_t n, void *ctx)
{
	br_ec_private_key *k = ctx;
	br_skey_decoder_context sk;
	const br_ec_private_key *e;
	if (strcmp(nombre, "EC PRIVATE KEY") && strcmp(nombre, "PRIVATE KEY"))
		return 0;
	br_skey_decoder_init(&sk);
	br_skey_decoder_push(&sk, der, n);
	if (br_skey_decoder_last_error(&sk) || br_skey_decoder_key_type(&sk) != BR_KEYTYPE_EC) {
		t13_borra(&sk, sizeof sk);
		return -1;
	}
	e = br_skey_decoder_get_ec(&sk);
	k->curve = e->curve;
	if (k->x) {
		/* (otra clave en el mismo archivo: vale la última; la de antes, borrada) */
		t13_borra(k->x, k->xlen);
		free(k->x);
	}
	k->x = copia(e->x, e->xlen);
	k->xlen = e->xlen;
	t13_borra(&sk, sizeof sk);
	return 0;
}

int tls13_clave_pem(const char *ruta, br_ec_private_key *k)
{
	memset(k, 0, sizeof *k);
	if (recorre(ruta, una_clave, k) < 0 || !k->x)
		return -1;
	return k->curve == BR_EC_secp256r1 ? 0 : -1;
}
