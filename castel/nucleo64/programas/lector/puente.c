/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/lector/puente.c - el Lector de PDF de Hispa-64 junta
 * dos bibliotecas con su «so.h» cada una: la de Hispa-PDF (castel/nucleo32/
 * pdf, tal cual) y la de la Oficina 64 (la ventana, la letra, los cuadros).
 * Lo que piden las dos y tienen igual (la memoria, los archivos, los tics,
 * la raíz...) lo da so_hispa64.c (o so_anfitrion.c de la oficina); aquí, lo
 * que solo pide Hispa-PDF. Sus fmt, vfmt, dice... se compilan con otro
 * nombre (hpdf_fmt...: hazaccesorios.sh), para no chocar con los de la
 * oficina. */
#include <math.h>
#include <stdio.h>
#include <sys/random.h>
#include "hpdf.h"

int so_pagina(void)
{
	return 0;	/* UTF-8 */
}

void so_azar(void *d, u32 n)
{
	u8 *p = d;

	while (n) {
		ssize_t k = getrandom(p, n, 0);

		if (k <= 0) {
			/* (sin azar del sistema: el reloj, mezclado; solo para el /ID) */
			u32 i;

			for (i = 0; i < n; i++)
				p[i] = (u8)(so_tics() * 2654435761u >> (i % 24));
			return;
		}
		p += k;
		n -= (u32)k;
	}
}

double so_pot(double x, double y) { return pow(x, y); }
double so_resto(double x, double y) { return fmod(x, y); }
double so_cos(double x) { return cos(x); }
double so_sen(double x) { return sin(x); }
double so_acos(double x) { return acos(x); }
double so_atan2(double y, double x) { return atan2(y, x); }
double so_ln(double x) { return log(x); }
