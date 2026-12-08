/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/datos_int.h - Datos: lo de dentro del motor
 * (datos_motor.c) que usan el CSV y los informes. */
#ifndef DATOS_INT_H
#define DATOS_INT_H
#include "sqlite3.h"
#include "datos.h"
sqlite3 *dm_sqlite(void);
sqlite3_stmt *dm_prepara(const dm_consulta *q, const dm_tabla *t);
void dm_cita(char *d, u32 cabe, const char *n);
int dm_pon_tipo(const char *tabla, const char *campo, int tipo);
int dm_sql(const char *sql);
#ifdef OFI_PENTIUM
const char *dm_traduce(const char *e);	/* «la base está llena» (el tope de 64 MB), en español */
#endif
#endif
