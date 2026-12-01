/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/caracteres.h - la tabla del Mapa de
 * caracteres (la hace haznombres.py): cada letra de la DejaVu Sans entera,
 * con su nombre en español (si lo tiene) y el de Unicode; y los bloques. */
#ifndef CARACTERES_H
#define CARACTERES_H

typedef struct {
	unsigned cp;
	const char *es, *en;
} car_t;

typedef struct {
	unsigned a, z;
	const char *nombre;
} car_bloque;

extern const unsigned car_n, car_n_bloques;
extern const car_t car_tabla[];
extern const car_bloque car_bloques[];

#endif
