/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/unidades.h - el conversor de unidades de la
 * Calculadora de Hispa-64: las magnitudes (longitud, superficie, volumen y
 * cocina, masa, temperatura, velocidad, tiempo, datos, energía, potencia,
 * presión, ángulo, consumo) y sus unidades, con el factor a la unidad base
 * de cada una (la del Sistema Internacional); la temperatura y el consumo,
 * con su cuenta propia.
 */
#ifndef UNIDADES_H
#define UNIDADES_H

typedef struct {
	const char *nombre;	/* «kilómetro» */
	const char *simbolo;	/* «km» */
	long double factor;	/* cuántas de la base es una (0: cuenta propia) */
} unidad;

typedef struct {
	const char *nombre;	/* «Longitud» */
	const unidad *u;
	int n;
	int de, a;		/* las de entrada y salida de serie */
} magnitud;

extern const magnitud magnitudes[];
extern const int n_magnitudes;

/* convierte v de la unidad i a la j de la magnitud m; 0 si no se puede
 * (una temperatura por debajo del cero absoluto, un consumo de cero) */
int convierte(int m, int i, int j, long double v, long double *r);

#endif
