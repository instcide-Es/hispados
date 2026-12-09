/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/camara_v.h - Hispa-64, la cámara en VENTANAS
 * (camara_v.c; docs/64/HISPA-64.md, sección 75): la pregunta del permiso
 * («¿Dejar que ... use la cámara?») y el aviso de la barra mientras está
 * encendida. */
#ifndef CAMARA_V_H
#define CAMARA_V_H
#include "lienzo.h"

/* lo primero: «dana» vuelve a componer un rectángulo; an x al la pantalla y
 * «barra» lo alto de la barra; «tubo» (o -1): donde se escribe un octeto
 * para despertar a VENTANAS cuando hay algo; «di»: lo que pasa, para quien mira */
void camv_inicia(void (*dana)(int x, int y, int an, int al), int an, int al, int barra, int tubo, void (*di)(const char *t));
/* entra alguien (su uid y su casa), sale (-2: la pantalla de entrada: a
 * nadie se le da permiso) o no hay cuentas (-1) */
void camv_sesion(long uid, const char *casa);
/* (en cada vuelta) lo nuevo del núcleo: quién pide permiso, si está encendida */
void camv_mira(void);
/* (al componer) la pregunta, encima de todo */
void camv_pinta(lienzo *l);
/* (al pintar la barra) el aviso «Cámara encendida» a la izquierda de x1: da su izquierda */
int camv_barra(lienzo *l, int x1, int y);
/* un clic, una letra (Unicode; 10 Intro, 9 Tab, 27 Esc): 1 si era suyo (con la pregunta abierta, todos) */
int camv_pulsa(int x, int y);
int camv_letra(unsigned u);
/* (las pruebas) ¿está la pregunta a la vista?; ¿y el aviso de la barra? */
int camv_pregunta(void);
int camv_encendida(void);
#endif
