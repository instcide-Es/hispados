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
/* [0.17, H17-1] lo más que puede traer CATALOGO.FIR (octetos) y cuántas
 * líneas de cada firma (para cambiar de clave): 3 × (8 + 128 + 1) de Ed25519
 * y 3 × (8 + 6618 + 1) de ML-DSA-65 son 20.292 octetos; ACTUALIZAR y su vigía
 * bajan hasta esto (TOPE_FIRMA de actualizar.h es este mismo número) */
#define FIRMACAT_MAX_FIR 32768
#define FIRMACAT_MAX_LIN 3

int firmacat_comprueba(const uint8_t *cat, size_t n, const uint8_t *fir, size_t nf, const uint8_t ed[32],
		       const uint8_t *pq, char *por, size_t cabe, char *corto, size_t cabe_corto);

/* [contra el catálogo congelado] ¿vale aún el catálogo (cat, n; ya
 * comprobado con firmacat_comprueba)? Tiene que traer una línea, y solo
 * una, «caduca=AAAA-MM-DDThh:mm:ssZ» (UTC; la pone catalogo64.py al firmar:
 * va firmada), y «ahora» (segundos desde 1970, UTC) no puede pasar de ella
 * más de FIRMACAT_MARGEN (por los relojes que van mal). 0 vale; 1 vale, pero
 * ya ha pasado la fecha (dentro del margen: en «por», el aviso); 2 vale, pero
 * le quedan menos de FIRMACAT_AVISO (en «por», el aviso); -1 no vale
 * (sin caduca=, mal escrita, repetida o caducado), con «por» y «corto» como
 * en firmacat_comprueba. En «caduca» (si no es NULL), la fecha (0 si no hay). */
#define FIRMACAT_MARGEN (7 * 86400)
/* (decidido 07/12/2026) catalogo64.py firma por 90 días si no se dice otra
 * cosa; desde que le quedan FIRMACAT_AVISO (30 días: con los 90, a partir del
 * día 60) ACTUALIZAR avisa de que hay que volver a firmarlo: devuelve 2 */
#define FIRMACAT_AVISO (30 * 86400)
int firmacat_vigente(const uint8_t *cat, size_t n, int64_t ahora, int64_t *caduca, char *por, size_t cabe, char *corto,
		     size_t cabe_corto);

/* las cifras hexadecimales de «t» (2·n) a «d»: 0 bien, -1 si no lo son */
int firmacat_hex(const char *t, uint8_t *d, size_t n);

/* la huella de una clave ML-DSA-65: las 16 primeras cifras de su SHA3-256 */
void firmacat_huella_pq(const uint8_t pk[MLDSA65_PK], char huella[17]);
#endif
