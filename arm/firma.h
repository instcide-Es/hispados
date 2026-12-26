/* firma.h - SHA-512 (FIPS 180-4) y la comprobación de una firma Ed25519
 * «pura» (RFC 8032, 5.1.7) para la carga por red firmada de Hispa-ARM 0.0.7.
 * No toca el hierro: se compila igual en el anfitrión (pruebas_firma.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_FIRMA_H
#define HISPA_FIRMA_H
#include "hispa.h"

typedef struct {
	u64 h[8];
	u8 blq[128];
	u32 en;			/* octetos en blq */
	u64 tot;		/* octetos en total */
} Sha512;
void sha512_inicia(Sha512 *s);
void sha512_mas(Sha512 *s, const u8 *p, usize n);
void sha512_fin(Sha512 *s, u8 out[64]);

/* el mensaje firmado, en trozos seguidos (la etiqueta, la cabecera, la imagen) */
typedef struct {
	const u8 *p;
	usize n;
} FirmaTrozo;

/* 1 si la firma (R ‖ S, 64 octetos) del mensaje es buena con la clave
 * pública (32 octetos); 0 si no. Reglas estrictas: S < L, la clave con
 * codificación canónica (y < p) y punto de la curva, y R comparada por su
 * codificación (una R no canónica nunca cuadra); ecuación sin cofactor. */
int ed25519_comprueba(const u8 firma[64], const u8 publica[32], const FirmaTrozo *t, int nt);

/* K-9: la autocomprobación. 1 si el TEST 1 de la RFC 8032 (7.1) sale bueno y,
 * con un bit cambiado (en el mensaje, en R, en S y en la clave), FALLA; y si
 * SHA-512("abc") es el de FIPS 180-4. Si no da 1, «actualiza» se niega. */
int firma_autoprueba(void (*entre)(void));	/* «entre»: se llama entre sus dos comprobaciones (o 0) */

#endif
