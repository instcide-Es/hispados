/* gestdesc/sha256.h - la huella SHA-256 (FIPS 180-4) del gestor de descargas
 * de Hispa-Pentium: para comparar lo bajado con la que pega el usuario.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef GESTDESC_SHA256_H
#define GESTDESC_SHA256_H

typedef struct {
	unsigned int h[8];
	unsigned int n_alto, n_bajo;	/* octetos ya dados (64 bits) */
	unsigned char trozo[64];
	unsigned int en_trozo;
} sha256_ctx;

void sha256_empieza(sha256_ctx *c);
void sha256_da(sha256_ctx *c, const void *d, unsigned int n);
void sha256_acaba(sha256_ctx *c, unsigned char huella[32]);
/* la huella en hexadecimal, en minúsculas (65 octetos con el 0) */
void sha256_hex(const unsigned char huella[32], char *d);

#endif
