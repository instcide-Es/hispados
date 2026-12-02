/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/grafica.h - el Termómetro 64: las gráficas en vivo
 * y del historial. Carlos es daltónico: cada serie se distingue por su TRAZO
 * (continuo y grueso, a rayas, de puntos, de rayas y puntos), su MARCA (un
 * círculo, un cuadrado, un triángulo, un rombo) cada cierto trecho y su
 * NOMBRE con el valor escrito al final de la línea y en la leyenda; el color
 * ayuda, pero nunca es lo único. */
#ifndef TM_GRAFICA_H
#define TM_GRAFICA_H
#include "lienzo.h"

#define GR_MAX 1440		/* las muestras de una serie (un día, de minuto en minuto) */
#define GR_SERIES 4
#define GR_NO (-1e9f)

enum { GR_CONTINUO, GR_RAYAS, GR_PUNTOS, GR_RAYA_PUNTO };
enum { GR_CIRCULO, GR_CUADRADO, GR_TRIANGULO, GR_ROMBO };

typedef struct {
	char nombre[40];	/* «Procesador» */
	const char *unidad;	/* «°C» */
	float v[GR_MAX];	/* GR_NO: no hay dato */
	int n;			/* las que hay (las últimas, al final) */
	int trazo, marca;
	u32 color;
} gr_serie;

typedef struct {
	gr_serie s[GR_SERIES];
	int ns;
	float min, max;		/* el eje (si max <= min, se ajusta solo) */
	float limite;		/* una raya de rayas y puntos con su nombre (GR_NO: ninguna) */
	char limite_nombre[48];
	int segundos;		/* lo que va entre dos muestras (para el eje de abajo) */
	int ventana;		/* las muestras que caben a lo ancho (las últimas; GR_MAX si no se dice) */
	int izquierda;		/* 1: la primera muestra a la izquierda (la prueba); 0: la última a la derecha */
	const char *titulo;
	/* las franjas (la prueba de esfuerzo: «reposo», «carga», «enfriando»):
	 * desde la muestra ini[k], con su nombre; hasta 3 */
	int nf, f_ini[3];
	const char *f_nombre[3];
} grafica;

void gr_empieza(grafica *g, const char *titulo, int segundos);
int gr_serie_nueva(grafica *g, const char *nombre, const char *unidad, int trazo, int marca, u32 color);
void gr_pon(grafica *g, int s, float v);	/* una muestra más (la más vieja se va) */
void gr_vacia(grafica *g);
/* pintarla en el rectángulo (con la leyenda arriba y los ejes) */
void gr_pinta(lienzo *l, const grafica *g, int x, int y, int an, int al);
#endif
