/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/grabar_v.h - Hispa-64, grabar discos en
 * VENTANAS (grabar_v.c; docs/64/HISPA-64.md, sección 78): la pregunta
 * «¿Grabar el disco?» y el aviso «Grabando disco» de la barra. Como la
 * cámara (camara_v.h). */
#ifndef GRABAR_V_H
#define GRABAR_V_H
#include "lienzo.h"

void grabv_inicia(void (*dana)(int x, int y, int an, int al), int an, int al, int barra, int tubo, void (*di)(const char *t));
/* entra alguien (su uid), sale (-2: la pantalla de entrada) o no hay cuentas (-1) */
void grabv_sesion(long uid);
void grabv_mira(void);
void grabv_pinta(lienzo *l);
int grabv_barra(lienzo *l, int x1, int y);
int grabv_pulsa(int x, int y);
int grabv_letra(unsigned u);
int grabv_pregunta(void);
#endif
