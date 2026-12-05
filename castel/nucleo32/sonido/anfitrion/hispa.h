/* anfitrion/hispa.h - (TRAVELMATE) lo poco de hispac/hispa.h que necesitan
 * las partes de SONIDO.BIN que se prueban en el anfitrión (prueba_ali.c),
 * con la libc de aquí.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_C_H
#define HISPA_C_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef uint64_t u64;
#define formatear snprintf
void h_apunta(const char *f, ...);
void h_dormir(u32 tics);
void h_dormir_us(u32 us);
int h_ini(const char *texto, const char *clave, char *valor, int cabe);
extern u32 h_hz;
#endif
