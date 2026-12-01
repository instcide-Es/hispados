/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/difer.h - comparar dos textos por líneas para el
 * Bloc de notas de Hispa-64 (como blocdif.cas de Hispa-Pentium): el
 * algoritmo de Myers (1986), con lo igual del principio y del final quitado
 * antes. Quien llama da un número por línea (un «hash»); aquí solo se mira
 * si son iguales. Con más de «tope» líneas distintas, lo de en medio sale
 * como un solo trozo quitado y otro añadido (y lo dice).
 */
#ifndef DIFER_H
#define DIFER_H
#include <stdint.h>

enum { D_IGUAL, D_QUITADO, D_ANADIDO };

typedef struct {
	int clase;		/* D_* */
	int a0, an;		/* las líneas de a (desde a0, cuántas) */
	int b0, bn;		/* las de b */
} dif_trozo;

/* compara: en *tr (de malloc) los trozos, en orden, que cubren a y b
 * enteros. Da 1 si bien, 0 si hubo más de «tope» cambios (sale el trozo
 * grande), -1 sin memoria */
int dif_compara(const uint32_t *a, int na, const uint32_t *b, int nb, int tope, dif_trozo **tr, int *n_tr);
uint32_t dif_hash(const char *s, int n);

#endif
