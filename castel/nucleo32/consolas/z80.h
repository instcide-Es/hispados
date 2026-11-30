/* z80.h - (CONSOLAS) el procesador Z80 de Hispa-System, en C: traducido de
 * programas/comun/z80.inc (Hispa-386), con el mismo comportamiento (las
 * banderas 3 y 5, el registro oculto «MEMPTR», IXH/IXL, SLL, las DDCB que
 * copian a un registro, las ED repetidas, IN F,(C) y OUT (C),0, HALT, el
 * retraso de una instrucción tras EI) y los mismos momentos en los que se
 * miran las interrupciones: al empezar cada tramo, tras la instrucción de
 * después de EI y tras una salida a un puerto que cambie la patilla.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef Z80_H
#define Z80_H
#include "consola.h"

typedef union {
	c_u16 w;
	struct { c_u8 l, h; } b;	/* (el bajo primero: x86) */
} z80_par;

struct z80 {
	z80_par af, bc, de, hl, ix, iy;
	c_u16 sp, wz, af2, bc2, de2, hl2, pc;
	c_u8 i, r, r7, iff1, iff2, im, halt;
	c_u8 apfase;		/* 1: tras EI, una instrucción más y mirar */
	c_u8 mira;		/* un puerto pide mirar las interrupciones */
	c_u8 irq;		/* la patilla de interrupción (la pone el VDP) */
	c_u8 nmi;		/* 1: una NMI antes de la siguiente */
	int resto, aparte;
};
extern struct z80 Z;
extern int z80_t;		/* los ciclos que quedan del tramo (los mira el contador de puntos) */

/* la memoria, por trozos de 1 KB: z80_lee[n][dirección & 3FFh]; si
 * z80_esc[n] es 0, escribir ahí lo hace z80_fuera */
extern c_u8 *z80_lee[64], *z80_esc[64];
extern void (*z80_fuera)(c_u16 dir, c_u8 v);
extern c_u8 (*z80_in)(c_u16 puerto);
extern void (*z80_out)(c_u16 puerto, c_u8 v);

/* (Hispa-Spectrum) si z80_trampa no es 0, z80_correr vuelve antes de
 * ejecutar la instrucción de esa dirección, con z80_atrapado a 1 y lo que
 * queda del tramo en Z.resto (z80_correr(0) sigue) */
extern c_u16 z80_trampa;
extern int z80_atrapado;
/* (Hispa-Spectrum) la contención: si z80_lento[dirección >> 10] no es 0, cada
 * acceso a ese trozo llama antes a z80_contiende(k) (k: el acceso de la
 * instrucción, 0 el de su código), que resta de z80_t lo que espera */
extern c_u8 z80_lento[64];
extern void (*z80_contiende)(int k);
extern int z80_acceso;

void z80_tablas(void);		/* (una vez) */
void z80_reiniciar(void);
void z80_correr(int ciclos);	/* lo que sobra o falta queda para el siguiente */
#endif
