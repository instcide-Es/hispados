/* ay.h - (CONSOLAS) el chip de sonido AY-3-8912 de Hispa-Spectrum (el del
 * 128K): tres canales de tono, uno de ruido y la envolvente, escrito desde
 * su hoja de datos pública. Sin coma flotante.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef AY_H
#define AY_H
#include "consola.h"

struct ay {
	c_u8 reg[16];
	c_u8 elegido;			/* el último registro elegido (FFFDh) */
	int cont[3], salida[3];		/* los tonos */
	int cont_ruido, ruido_sal;
	c_u32 lfsr;
	int cont_env, env_vol, env_sube, env_quieta;
};
extern struct ay AY;

void ay_reiniciar(void);
void ay_escribe(int r, c_u8 v);
/* un paso de reloj/8 (medio periodo de un tono de periodo 1); da la suma de los tres canales (0 a 3 x 8000) */
int ay_paso(void);
#endif
