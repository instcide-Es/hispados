/* zx.h - (CONSOLAS) Hispa-Spectrum: lo del ordenador que, además de
 * «consola_zx» (consola.h), ven el frontal y las pruebas del anfitrión.
 * Las ROM de Sinclair/Amstrad no van con Hispa-Spectrum: las da el frontal
 * (las del usuario) con zx_pon_roms.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef ZX_H
#define ZX_H
#include "consola.h"

/* las ROM (16 KB cada una; 0 si no está): la del 48K y las dos del 128K (la
 * 0, el editor del 128; la 1, el BASIC del 48). Se copian. Sin la del 48K,
 * vale la 1 del 128K. Da lo que hay: 1 el 48K, 2 el 128K (las dos) */
int zx_pon_roms(const c_u8 *rom48, const c_u8 *rom128_0, const c_u8 *rom128_1);
#define ZX_HAY_48 1
#define ZX_HAY_128 2

/* el formato del archivo que se va a cargar: «Z80», «SNA», «TAP» o «TZX»
 * (sin él, se mira el contenido: «ZXTape!» es TZX; los tamaños de .SNA) */
void zx_formato(const char *extension);

/* el teclado del Spectrum: las 8 semifilas (FEFEh, FDFEh ... 7FFEh), bits
 * 0-4, 1 = pulsada; antes de cada cuadro. Fila 0: Mayús Z X C V; 1: A S D F
 * G; 2: Q W E R T; 3: 1 2 3 4 5; 4: 0 9 8 7 6; 5: P O I U Y; 6: Intro L K J
 * H; 7: Espacio Símbolo M N B */
void zx_teclas(const c_u8 filas[8]);

/* opcion(): «joystick» 0 Kempston, 1 Sinclair 1 (6 izq., 7 der., 8 abajo,
 * 9 arriba, 0 fuego), 2 cursores (5 izq., 6 abajo, 7 arriba, 8 der., 0
 * fuego); «modelo» 48 o 128 (para encender con reiniciar() sin instantánea,
 * y para las cintas). opcion("modelo", 0) da el de ahora */

/* ¿hay una ROM para el modelo de ahora? (si no, cuadro() no hace nada) */
int zx_con_rom(void);

/* (pruebas) la memoria como la ve el procesador ahora, sin efectos; y el
 * banco n (0-7) del 128K */
c_u8 zx_ram(c_u16 dir);
const c_u8 *zx_banco(int n);
#endif
