/* copias.h - el arranque con dos copias sobre el FAT (copias.c): lo usan el
 * núcleo, el eslabón y las pruebas del anfitrión.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_COPIAS_H
#define HISPA_COPIAS_H
#include "ranuras.h"
#include "fat.h"

int copias_lee_estado(Fat *f, Estado *e, int *copia);	/* 1 si vale; *copia: la buena */
int copias_escribe_estado(Fat *f, const Estado *n, int sector, char *m, int tam);
/* guarda el paquete en la ranura que NO es la estable, lo relee (remonta: el
 * FAT montado de nuevo) y lo compara, y deja el estado con ella «por probar» */
int copias_guarda(Fat *f, const u8 *paq, u32 tam, char *m, int n, int *ranura,
		  int (*remonta)(Fat *f, void *ctx), void *ctx);
int copias_confirma(Fat *f, int ranura, char *m, int n);
/* la arrancada como «la otra copia» (MODO_OTRA) pasa a ser la estable */
int copias_adopta(Fat *f, int ranura, char *m, int n);
/* 0 si la ranura r está sana EN LA TARJETA (y *i con lo que lleva); si no,
 * el porqué. No necesita búfer: la imagen se suma por trozos. */
const char *copias_ranura_sana(Fat *f, int r, RanuraInfo *i);
/* I-2: 1 con firma (vino por la red), 0 firma a cero (imagen grabada), -1 no se lee */
int copias_ranura_firmada(Fat *f, int r);
int copias_aviso_visto(Fat *f, char *m, int n);
/* el eslabón: decide, escribe el estado si hace falta y deja la elegida en
 * bufer (cabecera + imagen). 1 si hay una que arrancar (d->ranura) */
int copias_elige(Fat *f, u8 *bufer, Decision *d, void (*dice)(const char *t), const char **por);

#endif
