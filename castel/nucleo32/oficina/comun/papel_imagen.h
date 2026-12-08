/* papel_imagen.h - Hispa-64: el portapapeles de las imágenes (el de los
 * textos es el de VENTANAS, so_al_portapapeles). Una memoria compartida con
 * nombre (/dev/shm/hispa-papel-imagen: «HPI1», el ancho, el alto, cuándo y
 * los puntos 0x00RRGGBB) que deja la captura de pantalla (CAPTURA) y de la
 * que pegará Pintura (o lo que pegue imágenes). Solo con OFI_HOY (POSIX).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_PAPEL_IMAGEN_H
#define OFI_PAPEL_IMAGEN_H
#include "so.h"

#define PAPEL_IMAGEN "/hispa-papel-imagen"

/* la imagen (an x al) al portapapeles; 0 si va bien */
int papel_imagen_pon(const u32 *px, int an, int al);
/* la que hay (de malloc; NULL si no hay), y cuándo se puso (segundos de Unix) */
u32 *papel_imagen_toma(int *an, int *al, long long *cuando);
#endif
