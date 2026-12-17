/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo64/programas/seguridad/tls13/tls13_dentro.h - lo de dentro
 * de tls13.c (no es la interfaz: esa es tls13.h) */
#ifndef TLS13_DENTRO_H
#define TLS13_DENTRO_H
#include "tls13.h"

static inline size_t t13_hlen(const br_hash_class *h)
{
	return (h->desc >> BR_HASHDESC_OUT_OFF) & BR_HASHDESC_OUT_MASK;
}
/* borrar lo secreto sin que el compilador lo quite: un memset de algo que ya
 * no se lee (o que se libera justo después) es un almacenamiento muerto, y
 * con -O2 desaparece; escribiendo por un puntero volatile, no */
static inline void t13_borra(void *p, size_t n)
{
	volatile unsigned char *v = (volatile unsigned char *)p;
	while (n--)
		*v++ = 0;
}
int t13_azar(void *d, size_t n);
int t13_distintos(const void *a, const void *b, size_t n);
void t13_hmac(const br_hash_class *h, const void *k, size_t kn,
	      const void *d1, size_t n1, const void *d2, size_t n2, uint8_t *out);
void t13_extract(const br_hash_class *h, const void *salt, size_t sn,
		 const void *ikm, size_t in, uint8_t *prk);
void t13_expand(const br_hash_class *h, const uint8_t *prk, size_t pn,
		const void *info, size_t in, uint8_t *out, size_t on);
void t13_expand_label(const br_hash_class *h, const uint8_t *secreto, const char *etiqueta,
		      const void *ctx, size_t cn, uint8_t *out, size_t on);
void t12_prf(const br_hash_class *h, const uint8_t *sec, size_t sn, const char *etiqueta,
	     const void *s1, size_t n1, const void *s2, size_t n2, uint8_t *out, size_t on);
int t13_pss_vale(const br_hash_class *h, const uint8_t *mhash, const br_rsa_public_key *pk,
		 const uint8_t *firma, size_t fn);
size_t t13_ecdsa_der(const uint8_t *raw, size_t rn, uint8_t *der);
#endif
