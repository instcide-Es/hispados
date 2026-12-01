/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * estilo_prueba.c - Hispa-64, tanda 7: el contraste de los colores de las
 * ventanas de la seguridad (comun/estilo.c), con las WCAG 2: 4,5:1 el texto
 * sobre su fondo, 3:1 los bordes, el foco y los iconos. */
#include <stdio.h>
#include "estilo.h"

static int mal, bien;

static void mira(const char *t, const char *que, unsigned a, unsigned b, int min)
{
	int c = estilo_contraste(a, b);
	if (c < min) {
		mal++;
		printf("MAL %s: %s %06X sobre %06X: %d,%02d:1 (hace falta %d,%02d)\n", t, que, a, b, c / 100, c % 100, min / 100, min % 100);
	} else {
		bien++;
		printf("  %s: %s %d,%02d:1\n", t, que, c / 100, c % 100);
	}
}

int main(void)
{
	int i;
	for (i = 0; i < 2; i++) {
		const estilo_t *e = &estilos[i];
		mira(e->nombre, "el texto sobre la tarjeta", e->tinta, e->fondo2, 450);
		mira(e->nombre, "el texto sobre el fondo", e->tinta, e->fondo, 450);
		mira(e->nombre, "el texto apagado sobre la tarjeta", e->tinta_gris, e->fondo2, 450);
		mira(e->nombre, "el foco (borde) sobre la tarjeta", e->acento, e->fondo2, 300);
		mira(e->nombre, "el borde de las casillas", e->raya_fuerte, e->fondo2, 300);
		mira(e->nombre, "el icono de «bien» sobre la tarjeta", e->bien, e->fondo2, 300);
		mira(e->nombre, "el icono de «cuidado» sobre la tarjeta", e->mal, e->fondo2, 300);
		mira(e->nombre, "la marca dentro del icono", e->campo, e->bien, 300);
		mira(e->nombre, "la ! dentro del triángulo", e->campo, e->mal, 300);
	}
	printf("%d pares bien, %d mal\n", bien, mal);
	return mal != 0;
}
