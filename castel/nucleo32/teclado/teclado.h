/* teclado.h - (TABLETA) el teclado en pantalla (teclado.c): lo que usan el
 * programa (principal.c) y las pruebas del anfitrión (prueba.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef TECLADO_H
#define TECLADO_H
#include "lienzo.h"

int tk_alto(int an, int al, int letra);	/* lo que mide para esa pantalla */
void tk_prepara(int an, int al, int letra);
int tk_alto_ventana(void);
void tk_pinta(lienzo *l);
int tk_toque(int x, int y, int largo);	/* 1: repintar; 2: esconderlo */
void tk_campo_nuevo(void);
void tk_ajustes(int corrector, int autocorrige);
void tk_dice_teclas(int ox, int oy);
void tk_propuestas(char *d, u32 cabe);
int tk_pagina(void);
int tk_mira_pulsada(void);
int tk_geometria(void);
int tk_donde(const char *nombre, int k, int *x, int *y);
int tk_segura(const u32 *p, u32 n, u32 *a);

#endif
