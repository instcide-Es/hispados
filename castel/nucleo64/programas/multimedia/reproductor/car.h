/* car.h - el Reproductor de Hispa-64: las carátulas a la medida (car.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef RP_CAR_H
#define RP_CAR_H
#include "so.h"
/* la imagen (los octetos del archivo) a un cuadrado de lado x lado,
 * 0xFFRRGGBB (malloc); NULL si no se sabe leer */
u32 *car_lee(const u8 *d, u32 n, int lado);
#endif
