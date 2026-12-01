/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/captura_v.h - Hispa-64: la captura de
 * pantalla en VENTANAS (captura_v.c; el que la guarda, CAPTURA:
 * programas/captura/captura.c). */
#ifndef CAPTURA_V_H
#define CAPTURA_V_H
#include "lienzo.h"

/* lo primero: el búfer de atrás (lo compuesto: an x al, de «paso» puntos por
 * fila), volver a componer un rectángulo, componer ya lo pendiente, y
 * arrancar un programa («/CAPTURA=ARGUMENTO», como el lanza de VENTANAS) */
void captura_inicia(const u32 *atras, int paso, int an, int al, void (*dana)(int, int, int, int), void (*compone)(void),
		    void (*lanza)(const char *));
/* Impr Pant: modo 0 la pantalla entera, 1 la ventana (x, y, an, al: con su
 * marco), 2 una zona (se elige con el ratón) */
void captura_tecla(int modo, int x, int y, int an, int al);
/* (mientras se elige la zona) lo de VENTANAS pasa primero por aquí: 1 si era suyo */
int captura_activa(void);
int captura_pulsa(int x, int y);
int captura_mueve(int x, int y);
int captura_suelta(int x, int y);
int captura_letra(unsigned u);
/* (al componer) ¿se pinta el puntero? (al capturar, no) */
int captura_sin_puntero(void);
/* (al componer, antes del puntero) lo de elegir la zona */
void captura_pinta(lienzo *l);
/* (en cada vuelta) suelta las capturas ya guardadas */
void captura_mira(void);
#endif
