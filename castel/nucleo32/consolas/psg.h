/* psg.h - (CONSOLAS) el sonido de Hispa-System: el SN76489 (tres tonos y un
 * ruido), traducido a C de programas/comun/psg.inc.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef PSG_H
#define PSG_H
#include "consola.h"

#define PSG_MAX 8192
extern c_i16 psg_buf[PSG_MAX];	/* las muestras hechas (16 bits con signo, un canal) */
extern int psg_n;		/* cuántas hay en psg_buf */

void psg_reiniciar(void);	/* callado */
void psg_frecuencia(c_u32 hz, c_u32 lineas_seg, c_u32 reloj);	/* muestras por segundo (0: sin sonido), líneas por segundo y el reloj del procesador (Hz) */
void psg_escribe(c_u8 v);	/* el puerto 7Fh */
void psg_linea(void);		/* las muestras que tocan en esta línea */
#endif
