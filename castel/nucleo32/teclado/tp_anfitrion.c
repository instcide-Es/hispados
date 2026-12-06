/* tp_anfitrion.c - (TABLETA) lo de tp.h en Linux, para las pruebas del
 * teclado en pantalla (prueba.c): un campo de texto de mentira que recibe
 * lo tecleado (con el retroceso) y los ajustes de TECLADO_CORRECTOR y
 * TECLADO_AUTOCORRIGE (1 si no se dicen).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdlib.h>
#include <string.h>
#include "tp.h"
#include "texto.h"

u32 tp_campo[1024];
u32 tp_n;

int tp_estado(int d[TP_N])
{
	memset(d, 0, sizeof(int) * TP_N);
	d[TP_VERSION] = 1;
	d[TP_CAMPO] = 1;
	d[TP_PAN] = 800;
	d[TP_PAL] = 600;
	return 0;
}

int tp_teclea(u32 k)
{
	if (k == TP_RETROCESO) {
		if (tp_n)
			tp_n--;
	} else if (k == TP_TAB && tp_n < 1023) {
		tp_campo[tp_n++] = 0x21E5;	/* (TAB, 0.8.19) ⇥ y ⇤, para verlos en la prueba */
	} else if (k == TP_MAYUS_TAB && tp_n < 1023) {
		tp_campo[tp_n++] = 0x21E4;
	} else if (k < 0x100 && tp_n < 1023)
		tp_campo[tp_n++] = k == TP_INTRO ? '\n' : de437((u8)k);
	tp_campo[tp_n] = 0;
	return 0;
}

int tp_ventana_nueva(int alto)
{
	(void)alto;
	return 1;
}

void tp_ventana_ve(int si)
{
	(void)si;
}

void tp_ventana_alto(int alto)
{
	(void)alto;
}

u32 tp_ajuste(u32 k)
{
	const char *e = NULL;

	if (k == TP_AJ_CORRECTOR)
		e = getenv("TECLADO_CORRECTOR");
	if (k == TP_AJ_AUTOCORRIGE)
		e = getenv("TECLADO_AUTOCORRIGE");
	if (k == TP_AJ_LETRA)
		return e ? 0 : 0;
	return e ? (u32)atoi(e) : 1;
}
