/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/firmacat.h - la doble firma del catálogo de
 * ACTUALIZAR (Ed25519 + ML-DSA-65): firmacat.c */
#ifndef FIRMACAT_H
#define FIRMACAT_H
#include <stddef.h>
#include <stdint.h>
#include "mldsa65.h"

/* Comprueba CATALOGO.FIR (fir, nf octetos) del catálogo (cat, n): las DOS
 * firmas, la Ed25519 con «ed» y la ML-DSA-65 con «pq» (NULL: este programa
 * no tiene la clave ML-DSA-65, y no vale ningún catálogo). 0 si las dos
 * son buenas; si no, -1 y en «por» (cabe octetos) qué pasa, en español
 * llano (para el aviso), y en «corto» lo mismo en pocas palabras (para el
 * registro: «MAL: ...»). */
int firmacat_comprueba(const uint8_t *cat, size_t n, const uint8_t *fir, size_t nf, const uint8_t ed[32],
		       const uint8_t *pq, char *por, size_t cabe, char *corto, size_t cabe_corto);

/* las cifras hexadecimales de «t» (2·n) a «d»: 0 bien, -1 si no lo son */
int firmacat_hex(const char *t, uint8_t *d, size_t n);

/* la huella de una clave ML-DSA-65: las 16 primeras cifras de su SHA3-256 */
void firmacat_huella_pq(const uint8_t pk[MLDSA65_PK], char huella[17]);
#endif
