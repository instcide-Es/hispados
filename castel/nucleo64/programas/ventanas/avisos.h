/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisos.h - Hispa-64: las notificaciones en
 * VENTANAS (avisos.c; el lado de los programas, oficina/comun/avisa.h). */
#ifndef AVISOS_H
#define AVISOS_H
#include "lienzo.h"

/* lo primero (el socket «\0hispa-avisos»); «dana» vuelve a componer un
 * rectángulo de la pantalla; an x al la pantalla y «barra» lo alto de la barra */
void avisos_inicia(void (*dana)(int x, int y, int an, int al), int an, int al, int barra);
void avisos_pantalla(int an, int al);		/* [WDDM] la pantalla mide otra cosa */
/* [0.14] lo que hace falta de VENTANAS: lanzar una orden como el usuario
 * (la de un botón o un clic) y hacer sonar un WAV (AVISO.WAV) */
void avisos_ayudas(void (*lanza)(const char *orden), void (*suena)(const char *wav));
/* [h64-aviso-actualizar] lo que hace «Actualizar…» del menú Inicio: lo llama
 * el botón «Instalar ahora» del aviso de las actualizaciones (solo si lo
 * manda el sistema) */
void avisos_sistema(void (*sistema)(void));
/* [0.14] entra alguien (su uid) o sale (-1): solo se ven los suyos y los
 * del sistema, y la lista empieza de cero */
void avisos_sesion(long uid);
/* [arranque seguro] un aviso fijo del sistema (uid 0) hecho por VENTANAS:
 * el driver desactivado porque el equipo no llegó a arrancar (lo dice el
 * núcleo, la llamada 681, op 2; «varios»: había más de uno sin terminar,
 * «puede que no sea este»); su botón «Volver a activarlo» llama a
 * «reactiva» con el nombre del driver */
void avisos_arranque(const char *driver, const char *que_es, int varios, int (*reactiva)(const char *driver));
/* (en cada vuelta) recibe los avisos nuevos y quita los que caducan */
void avisos_mira(void);
/* (al componer) los globos y la lista de hoy */
void avisos_pinta(lienzo *l);
/* (al pintar la barra) la campana a la izquierda de x1: da su izquierda */
int avisos_barra(lienzo *l, int x1, int y);
/* un clic: 1 si era de los avisos (un globo, la lista o la campana) */
int avisos_pulsa(int x, int y);
/* Esc: 1 si ha cerrado la lista */
int avisos_esc(void);
/* (las pruebas) cuántos hay hoy; y dónde está el botón b (1 o 2) del globo
 * g (0 el de abajo): 0 si no lo hay */
int avisos_hoy(void);
int avisos_boton_xy(int g, int b, int *x, int *y);
#endif
