/* lpe_sim.h - (SONIDO-BT) lo que lpe_sim.c toma de SONIDO.BIN (lo mínimo de
 * sonido.h, sin las llamadas al núcleo).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef LPE_SIM_H
#define LPE_SIM_H
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int16_t i16;
#define ANILLO (64 * 1024)
struct estado_sonido {
	u32 version, tarjeta, hz, pci, dma_isa, salida, detecta, auriculares;
	u32 volumen, silencio, sistema, voces, cambios, puertos, memoria, irq;
	char nombre[48];
	char codec[48];
	char detalle[80];
};
struct tarjeta {
	int (*empezar)(void);
	u32 (*posicion)(void);
	void (*cada_vez)(void);
	void (*vigilar)(void);
	void (*callar)(void);
};
#define SALIDA_ALTAVOZ 0
#define SALIDA_AURICULARES 1
extern struct estado_sonido estado;
extern int estado_cambiado;
extern char ini_texto[2048];
extern u8 *anillo;
extern u32 anillo_fis;
extern u32 hz_salida;
int formatear(char *d, int cabe, const char *p, ...);
int vformatear(char *d, int cabe, const char *p, __builtin_va_list va);
void h_apunta(const char *f, ...);
u32 divide64(u64 n, u32 d);
int h_ini(const char *texto, const char *clave, char *valor, int cabe);
#ifndef LPE_SIM
#define LPE_SIM 1
#endif
#include "lpe.h"
#endif
