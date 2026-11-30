/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/comun/juego.h - Hispa-64, los juegos: lo común de
 * los programas de juegos con SDL 2 (las consolas, los juegos, JUEGOS y
 * MANDOS): la letra (DejaVu con stb_truetype), escalar a escala entera
 * (copiando filas enteras: lo que pide la pantalla completa), los mandos
 * (SDL_GameController: el orden de los mandos tipo Xbox del núcleo) y la
 * cuenta de los cuadros por segundo (en pantalla y en el registro). */
#ifndef JUEGO_H
#define JUEGO_H
#include <stdint.h>
#include "SDL.h"

/* ---- la letra ---- */
/* la carga (JUEGOS.TTF de la unidad, o DEJAVU.TTF); 0 si no hay ninguna (y
 * jg_texto no escribe nada) */
int jg_letra(void);
/* escribe t (UTF-8) en s con la base en (x, y), de «alto» puntos; da el ancho */
int jg_texto(SDL_Surface *s, int x, int y, int alto, Uint32 color, const char *t);
int jg_ancho(int alto, const char *t);
void jg_rect(SDL_Surface *s, int x, int y, int an, int al, Uint32 color);

/* ---- escalar ----
 * los puntos (an x al, 0x00RRGGBB) a la superficie (32 bits) en (x, y) a escala
 * entera e: cada fila se hace una vez y se copia e veces */
void jg_escala(SDL_Surface *s, int x, int y, const uint32_t *px, int an, int al, int e);

/* ---- los mandos (SDL_GameController) ---- */
/* los botones de cada jugador (0 y 1): bit SDL_CONTROLLER_BUTTON_* (la cruceta
 * y la palanca izquierda dan DPAD_*); se llama una vez por cuadro */
enum { JG_MAX_JUGADORES = 2 };
void jg_mandos_abre(void);
void jg_mandos_suceso(const SDL_Event *e);
uint32_t jg_mando(int jugador);
int jg_hay_mando(int jugador);
const char *jg_nombre_mando(int jugador);

/* ---- los cuadros por segundo ----
 * jg_cuadro() al acabar cada uno: cuenta, y cada segundo dice por stderr
 * «PROGRAMA: N cuadros por segundo, el peor de M ms, K tarde» (tarde: los
 * que han tardado más de 1,5 veces lo que toca, por el reloj del núcleo);
 * jg_fps() da los del último segundo, para enseñarlos */
void jg_cuenta_empieza(const char *programa, double hz);
void jg_cuadro(void);
int jg_fps(void);
void jg_cuenta_resumen(void);
uint64_t jg_us(void);
/* espera hasta ese momento (de jg_us): duerme mientras quedan más de 11 ms (el
 * tic del núcleo es de 10 ms: dormir menos despierta tarde) y el resto lo pasa
 * cediendo el procesador (sched_yield) */
void jg_espera_hasta(uint64_t us);

/* ---- los pitidos de los juegos (SDL_QueueAudio, 48 kHz, mono) ---- */
int jg_sonido_abre(void);	/* 0 si no hay sonido (se sigue sin él) */
/* un pitido: una cuadrada que va de «hz» a «hz_fin» en «ms», al volumen «vol» (0-100) */
void jg_pita(int hz, int hz_fin, int ms, int vol);
void jg_sonido_cierra(void);
#endif
