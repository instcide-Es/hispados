/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/comun64/avisa.h - Hispa-64: pedir una notificación al
 * escritorio (ventanas/avisos.h). Para todos los programas de hoy (Correo,
 * Agenda; luego el Reloj, Escudo, Programas, la batería).
 *
 *   av_dato d = { .programa = "Agenda", .icono = AV_IC_CALENDARIO, .fijo = 1 };
 *   ... títulos, botones y órdenes ...
 *   avisa(&d);
 *
 * Sin escritorio (la consola, las pruebas en Linux) no se puede: avisa da
 * -1 y lo dice por la salida de error (con AVISA_ARCHIVO=ruta, en Linux, lo
 * apunta en ese archivo, un aviso por línea: lo miran las pruebas).
 */
#ifndef AVISA_H
#define AVISA_H
#include "avisos.h"

typedef struct {
	const char *programa, *clave, *titulo, *texto;
	const char *boton[2];
	const char *orden[3];
	int icono, fijo;
} av_dato;

/* el id del aviso (>0), o -1 si no hay escritorio */
int avisa(const av_dato *d);
/* quitar uno (por su id) o los de una clave */
int avisa_quita(uint32_t id);
int avisa_quita_clave(const char *clave);
/* ¿está «No molestar»? */
int avisa_no_molestar(void);
#endif
