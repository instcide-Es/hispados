/* nes.h - (CONSOLAS) Hispa-Nes: lo de la consola que, además de
 * «consola_nes» (consola.h), ven el frontal y las pruebas del anfitrión.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef NES_H
#define NES_H
#include "consola.h"

/* la RAM de la consola (0000h-07FFh), sin efectos: para que el frontal diga
 * el estado del juego en las pruebas (Cometas: la X de la nave en 08h, la Y
 * en 09h, las vidas en 0Ah, los puntos en 18h-1Ch: cinco cifras, la primera
 * la de más peso; la mejor puntuación en 1Dh-21h) */
c_u8 nes_ram(c_u16 dir);
/* (pruebas) la RAM entera (2 KB) y la del cartucho (8 KB, la de la pila) */
const c_u8 *nes_ram_entera(void);
const c_u8 *nes_sram(void);
/* (pruebas) empezar en esa dirección en vez de en el vector de «reset» */
void nes_pon_pc(c_u16 pc);

#ifdef NES_TRAZA
/* (pruebas, nestest) antes de cada instrucción: el PC, A, X, Y, P, S y el
 * tiempo en puntos de imagen desde el encendido (como nesnativo_t) */
extern void (*nes_traza)(c_u16 pc, c_u8 a, c_u8 x, c_u8 y, c_u8 p, c_u8 s, c_u32 tiempo);
#endif
#endif
