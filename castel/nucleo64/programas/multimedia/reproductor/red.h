/* red.h - el Reproductor de Hispa-64: la red con el programa CURL (red.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef RP_RED_H
#define RP_RED_H
#include <sys/types.h>

typedef struct {
	int fd;
	pid_t pid;
	unsigned long long leidos;
} red_flujo;

/* «icy»: con las cabeceras delante (para icy-metaint) y pidiendo los metadatos */
int red_abre(red_flujo *r, const char *url, int icy);
int red_lee(red_flujo *r, void *d, int n);	/* >0 leídos, 0 nada aún, -1 acabado */
void red_cierra(red_flujo *r);

/* descargas a un archivo (ruta) o a la memoria (ruta NULL): su número, o -1 */
int desc_empieza(const char *url, const char *ruta);
int desc_paso(void);
int desc_estado(int i, unsigned long long *octetos);	/* 0 bajando, 1 hecha, -1 mal */
unsigned char *desc_toma(int i, unsigned int *n);
void desc_suelta(int i);
#endif
