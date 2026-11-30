/* psg.c - (CONSOLAS) el SN76489 de Hispa-System (psg.h), traducido a C de
 * programas/comun/psg.inc. Escrito, como aquel, desde la documentación
 * pública del chip: ocho registros (para cada canal, el periodo de 10 bits o
 * el modo del ruido y la atenuación de 4 bits, en pasos de 2 dB), un octeto
 * «con registro» (bit 7 a 1) y otro «de datos»; el reloj es el del
 * procesador entre 16; el ruido, un registro de desplazamiento de 16 bits
 * (blanco: bits 0 y 3). Un periodo de 0 o 1 deja la salida arriba (así
 * tocan los juegos sonidos grabados, cambiando solo el volumen).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "psg.h"


/* la atenuación (0-15) -> la amplitud de un canal (2 dB por paso) */
static const c_u16 amp[16] = { 7600, 6037, 4795, 3809, 3026, 2403, 1909, 1516, 1204, 957, 760, 604, 480, 381, 303, 0 };

static struct {
	c_u32 per[4];		/* los periodos (el 3, sin uso: el ruido) */
	int cnt[4];		/* lo que queda de cada uno (en 1/65536 de paso) */
	c_u8 sal[4];		/* la salida de cada tono: 0 o 1 */
	c_u8 vol[4];		/* la atenuación */
	c_u8 ruido, reg;
	c_u32 lfsr, acc;
} P;
static c_u32 hz, paso, lineas = 15700;	/* (262 x 59,92; en PAL, 313 x 49,70) */
c_i16 psg_buf[PSG_MAX];
int psg_n;

void psg_reiniciar(void)
{
	memset(&P, 0, sizeof P);
	memset(P.vol, 0x0F, sizeof P.vol);
	P.lfsr = 0x8000;
	psg_n = 0;
}

void psg_frecuencia(c_u32 h, c_u32 l, c_u32 reloj)
{
	c_u32 t = reloj / 16;	/* los tics del sonido por segundo: el reloj del procesador entre 16 */

	hz = h;
	lineas = l ? l : 15700;
	/* (t << 16) / h, en 16.16, sin divisiones de 64 bits (no hay biblioteca) */
	paso = h ? ((t / h) << 16) + ((t % h) << 16) / h : 0;
}

void psg_escribe(c_u8 v)
{
	int r = P.reg;

	if (v & 0x80) {
		r = (v >> 4) & 7;
		P.reg = (c_u8)r;
		if (!(r & 1) && r != 6) {
			P.per[r >> 1] = (P.per[r >> 1] & 0x3F0) | (v & 0x0F);
			return;
		}
	} else if (!(r & 1) && r != 6) {
		P.per[r >> 1] = (P.per[r >> 1] & 0x00F) | (c_u32)(v & 0x3F) << 4;
		return;
	}
	if (r & 1)
		P.vol[r >> 1] = v & 0x0F;
	else {
		P.ruido = v & 7;
		P.lfsr = 0x8000;
	}
}

void psg_linea(void)
{
	int k;

	if (!hz)
		return;
	P.acc += hz;
	while (P.acc >= lineas) {
		int s = 0, d;
		c_u32 per;

		P.acc -= lineas;
		for (k = 0; k < 3; k++) {		/* los tres tonos */
			per = P.per[k];
			if (per <= 1) {
				s += amp[P.vol[k]];
				continue;
			}
			per <<= 16;
			if (per < paso)
				continue;	/* más rápido que las muestras: a medias */
			d = P.cnt[k] - (int)paso;
			while (d <= 0) {
				d += (int)per;
				P.sal[k] ^= 1;
			}
			P.cnt[k] = d;
			s += P.sal[k] ? amp[P.vol[k]] : -amp[P.vol[k]];
		}
		/* el ruido (el registro avanza una vez por cada dos vueltas del contador) */
		if ((P.ruido & 3) == 3) {
			per = P.per[2] << 1;
			if (!per)
				per = 2;
		} else
			per = 0x20u << (P.ruido & 3);
		per <<= 16;
		d = P.cnt[3] - (int)paso;
		while (d <= 0) {
			c_u32 b;
			d += (int)per;
			if (P.ruido & 4)
				b = (P.lfsr ^ (P.lfsr >> 3)) & 1;	/* blanco: bit 0 xor bit 3 */
			else
				b = P.lfsr & 1;
			P.lfsr = (P.lfsr >> 1) | b << 15;
		}
		P.cnt[3] = d;
		s += (P.lfsr & 1) ? amp[P.vol[3]] : -amp[P.vol[3]];
		if (psg_n < PSG_MAX)
			psg_buf[psg_n++] = (c_i16)s;
	}
}
