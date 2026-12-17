/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/actualizar.h - Hispa-64: lo de ACTUALIZAR
 * (actualizar.c) que usa también el vigía de las actualizaciones (vigia.c,
 * rama h64-aviso-actualizar; docs/64/HISPA-64.md, sección 77): bajar a la
 * memoria, la firma y lo que dice el catálogo, lo instalado. */
#ifndef ACTUALIZAR_H
#define ACTUALIZAR_H
#include <stddef.h>
#include <stdint.h>

#define MAX_PAQ 64
#ifndef SIS
#define SIS "/sistema"
#endif
/* [B4] lo más que se baja a la memoria: el catálogo y su firma */
#define TOPE_CATALOGO (1024 * 1024)
#define TOPE_FIRMA 32768	/* [0.17] las dos firmas, hasta 3 líneas de cada una (FIRMACAT_MAX_FIR de firmacat.h: unos 20 KB con 3 y 3); antes, 4096 */

typedef struct {
	char nombre[16], version[24], archivo[64], sha[65], desc[200];
	uint64_t tam;
} paquete;

/* el catálogo leído (catalogo_de) */
extern char base[400], cacert[300], sis_ver[24];
extern uint64_t serie;
extern paquete paq[MAX_PAQ];
extern int n_paq;
extern const char *nombre_clave;
/* la última bajada que ha fallado: 1 la red (curl), 2 el servidor (ultimo_codigo), 3 pasa del tope */
extern int ultimo_fallo;
extern long ultimo_codigo;

void pon_clave(void);
void pon_base(const char *args);
uint8_t *baja_mem(const char *archivo, size_t *n);
int catalogo_de(uint8_t *cat, size_t n, const uint8_t *fir, size_t nf);
/* [0.17] el porqué de -1 (las firmas) y -3 (caducado), y la vigencia con 0 */
extern char cat_por[500], cat_corto[200];
extern int cat_vigencia;
extern int64_t cat_caduca;
int compara_versiones(const char *a, const char *b);
int instalado(const char *nombre, char *ver, int cabe);
/* serie.c: [B5] la serie vista (la mayor de ACTUALIZA.SER y .SNU) y escribirla */
uint64_t lee_serie(void);
int escribe_serie(uint64_t s);

/* vigia.c */
int vigia_principal(const char *args);
int orden_mirar(const char *si_no);
#endif
