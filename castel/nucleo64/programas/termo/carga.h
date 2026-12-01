/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/carga.h - el Termómetro 64: la prueba de esfuerzo
 * (todos los procesadores a la vez, con hilos: coma flotante y enteros) y la
 * prueba de la memoria (los patrones de ram_alg.c, de Pentium, sobre un
 * trozo grande de la memoria libre), las dos en hilos aparte. */
#ifndef TM_CARGA_H
#define TM_CARGA_H
#include <stdint.h>

/* ---- la prueba de esfuerzo ---- */
/* encender la carga en n hilos (0: los que haya); 0 si no se puede */
int ca_enciende(int n);
void ca_apaga(void);
int ca_hilos(void);			/* cuántos cargan ahora (0: parada) */
uint64_t ca_vueltas(void);		/* el trabajo hecho (para ver que corre) */

/* ---- la memoria ---- */
typedef struct {
	int activa, acabada, cancelada;
	int completa;
	uint64_t octetos;		/* lo que se prueba */
	int pasada, pasadas;		/* (la completa: varias) */
	int prueba;			/* RA_* de ahora */
	int pct;			/* lo hecho, 0-100 */
	uint64_t fallos;
	char resultado[900];		/* al acabar: BIEN o el diagnóstico, en llano */
	int segundos;
} ca_memoria;
extern ca_memoria CM;
/* empezar (en su hilo): «completa», más memoria y más pasadas. 0 si no se puede (lo dice CM.resultado) */
int ca_memoria_empieza(int completa);
void ca_memoria_para(void);
/* (MTERMO) probar «mb» megas, sin hilo; da los fallos */
uint64_t ca_memoria_ya(int mb);
#endif
