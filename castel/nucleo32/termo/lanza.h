/* lanza.h - (0.8.29) el Termómetro lanza sus tareas hijas (TERMO.BIN /CARGA,
 * /MIDE, /DISCO, /RAM, /ENVIAR) y SSH.BIN, siempre los de la unidad del
 * SISTEMA, con su letra: <sistema>:\PROG y, si no está, <sistema>:\HISPA\PROG.
 * (COMPROBACIÓN 0.8.28 de Claude 1) Antes se probaba también «TERMO.BIN» sin
 * barra (de la carpeta de trabajo) ANTES que \HISPA\TERMO.BIN: con la unidad
 * de trabajo en una memoria USB, corría el TERMO.BIN de la memoria. Sin
 * unidad del sistema, no se lanza nada (nunca el de otra).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef TERMO_LANZA_H
#define TERMO_LANZA_H

#include "../hispac/letra_sistema.h"

static inline uint32_t termo_lanza_sistema(const char *prog, const char *args)
{
	char r[40];
	char l = hl_letra_sistema();
	uint32_t x;

	if (l == '?')
		return 0xFFFFFFF0u;
	snprintf(r, sizeof r, "%c:\\%s", l, prog);
	x = sc(SC_LANZAR_SUELTO, (uint32_t)r, (uint32_t)args, 0);
	if (ES_ERROR(x)) {
		snprintf(r, sizeof r, "%c:\\HISPA\\%s", l, prog);
		x = sc(SC_LANZAR_SUELTO, (uint32_t)r, (uint32_t)args, 0);
	}
	return x;
}

#endif
