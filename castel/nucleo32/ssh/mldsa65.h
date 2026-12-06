/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/mldsa65.h - ML-DSA-65 (FIPS 204, agosto de 2024): la
 * firma poscuántica (mldsa65.c). ML-DSA «puro» (no HashML-DSA).
 * Devuelven 0 si va bien y -1 si no. */
#ifndef MLDSA65_H
#define MLDSA65_H
#include <stddef.h>
#include <stdint.h>
#define MLDSA65_PK 1952		/* la clave pública */
#define MLDSA65_SK 4032		/* la secreta (la expandida de la norma) */
#define MLDSA65_SIG 3309	/* la firma */
#define MLDSA65_SEMILLA 32	/* ξ: de ella sale todo el par de claves */

/* ML-DSA.KeyGen_internal (algoritmo 6): el par de claves que sale de ξ (32
 * octetos al azar: guardar ξ basta para tener la clave secreta) */
void mldsa65_claves_de(const uint8_t xi[32], uint8_t pk[MLDSA65_PK], uint8_t sk[MLDSA65_SK]);

/* ML-DSA.Sign (algoritmo 2) con el contexto ctx (de 0 a 255 octetos; NULL y
 * 0: vacío). rnd: 32 octetos al azar (la variante «hedged», la de siempre);
 * NULL: la determinista (rnd = 32 ceros). -1 si el contexto es largo */
/* [Hispa-Servidor] el contexto (FIPS 204, 5.2) de las firmas del catálogo de
 * las actualizaciones de Hispa-64 (separación de dominios: una firma hecha
 * para otra cosa con la misma clave no vale como firma del catálogo). Lo
 * usan FIRMAPQ (al firmar) y firmacat.c (ACTUALIZAR, al comprobar). Fijado
 * el 07/12/2026, antes de crear la clave de la familia; no se cambia sin
 * cambiar de clave. */
#define MLDSA65_CTX_CATALOGO "hispa64-catalogo-v1"

int mldsa65_firma(const uint8_t sk[MLDSA65_SK], const uint8_t *m, size_t n, const uint8_t *ctx, size_t nctx,
		  const uint8_t rnd[32], uint8_t sig[MLDSA65_SIG]);

/* ML-DSA.Verify (algoritmo 3): 0 si la firma es buena */
int mldsa65_comprueba(const uint8_t pk[MLDSA65_PK], const uint8_t *m, size_t n, const uint8_t *ctx, size_t nctx,
		      const uint8_t sig[MLDSA65_SIG]);

/* las internas (algoritmos 7 y 8; para los vectores de ACVP): con M' (mp, n)
 * tal cual o, si mu no es NULL, con μ ya hecho (64 octetos; mp no se usa) */
void mldsa65_firma_interna(const uint8_t sk[MLDSA65_SK], const uint8_t *mp, size_t n, const uint8_t mu[64],
			   const uint8_t rnd[32], uint8_t sig[MLDSA65_SIG]);
int mldsa65_comprueba_interna(const uint8_t pk[MLDSA65_PK], const uint8_t *mp, size_t n, const uint8_t mu[64],
			      const uint8_t sig[MLDSA65_SIG]);

/* lo de dentro, comprobado (las constantes, la NTT contra el producto de
 * polinomios a mano, Decompose y Power2Round con todos los valores): 0 bien */
int mldsa65_autoprueba(void);
#endif
