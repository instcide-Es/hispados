/* ay.c - (CONSOLAS) el AY-3-8912 de Hispa-Spectrum (ay.h). Cada paso es un
 * golpe de reloj del chip entre 8 (unos 221.700 por segundo en el 128K): en
 * él avanzan los tres tonos, el ruido (un registro de desplazamiento de 17
 * bits) y la envolvente (16 pasos por vuelta, las ocho formas de su registro
 * 13). El volumen, en 16 escalones de unos 3 dB (tabla propia).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "ay.h"

struct ay AY;

static const int volumen[16] = { 0, 63, 88, 125, 177, 250, 354, 500, 707, 1000, 1414, 2000, 2828, 4000, 5657, 8000 };

static void env_empieza(void)
{
	AY.env_sube = (AY.reg[13] & 4) != 0;
	AY.env_vol = AY.env_sube ? 0 : 15;
	AY.env_quieta = 0;
	AY.cont_env = 0;
}

void ay_reiniciar(void)
{
	memset(&AY, 0, sizeof AY);
	AY.lfsr = 1;
	AY.reg[7] = 0xFF;
	env_empieza();
}

void ay_escribe(int r, c_u8 v)
{
	static const c_u8 mascara[16] = { 0xFF, 0x0F, 0xFF, 0x0F, 0xFF, 0x0F, 0x1F, 0xFF, 0x1F, 0x1F, 0x1F, 0xFF, 0xFF, 0x0F, 0xFF, 0xFF };

	r &= 15;
	AY.reg[r] = v & mascara[r];
	if (r == 13)
		env_empieza();
}

static void env_paso(void)
{
	int f = AY.reg[13];

	if (AY.env_quieta)
		return;
	AY.env_vol += AY.env_sube ? 1 : -1;
	if (AY.env_vol > 15 || AY.env_vol < 0) {
		int fin = AY.env_sube ? 15 : 0;

		if (!(f & 8)) {			/* (0-7) una rampa y a cero */
			AY.env_vol = 0;
			AY.env_quieta = 1;
		} else if (f & 1) {		/* se queda: al final, o al revés */
			AY.env_vol = (f & 2) ? 15 - fin : fin;
			AY.env_quieta = 1;
		} else if (f & 2) {		/* va y vuelve */
			AY.env_sube = !AY.env_sube;
			AY.env_vol = AY.env_sube ? 0 : 15;
		} else				/* otra vez desde el principio */
			AY.env_vol = AY.env_sube ? 0 : 15;
	}
}

int ay_paso(void)
{
	int c, suma = 0, ep;

	for (c = 0; c < 3; c++) {
		int p = AY.reg[c * 2] | (AY.reg[c * 2 + 1] << 8);

		if (p < 1)
			p = 1;
		if (++AY.cont[c] >= p) {
			AY.cont[c] = 0;
			AY.salida[c] ^= 1;
		}
	}
	{
		int p = AY.reg[6] ? AY.reg[6] : 1;

		/* (el ruido va a la mitad: su contador cuenta de dos en dos pasos) */
		if (++AY.cont_ruido >= p * 2) {
			AY.cont_ruido = 0;
			AY.lfsr = (AY.lfsr >> 1) | (((AY.lfsr ^ (AY.lfsr >> 3)) & 1) << 16);
			AY.ruido_sal = AY.lfsr & 1;
		}
	}
	ep = AY.reg[11] | (AY.reg[12] << 8);
	if (ep < 1)
		ep = 1;
	if (++AY.cont_env >= ep * 2) {
		AY.cont_env = 0;
		env_paso();
	}
	for (c = 0; c < 3; c++) {
		int tono = AY.salida[c] | ((AY.reg[7] >> c) & 1);
		int ruido = AY.ruido_sal | ((AY.reg[7] >> (c + 3)) & 1);

		if (tono & ruido) {
			int v = AY.reg[8 + c];

			suma += volumen[(v & 0x10) ? AY.env_vol : (v & 15)];
		}
	}
	return suma;
}
