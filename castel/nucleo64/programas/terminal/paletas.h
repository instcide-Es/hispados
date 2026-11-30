/* paletas.h - Hispa-64, el TERMINAL: los colores de cada tema (los usa
 * terminal.c; vt64_prueba.c mide su contraste con las WCAG).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef PALETAS_H
#define PALETAS_H
#include <stdint.h>

/* ---- los colores del terminal: los 16 de cada tema ----
 * (el claro: oscuros, para leerse sobre el blanco; el oscuro: claros sobre
 * el fondo oscuro; cada uno con 4,5:1 o más contra su fondo y la tinta de
 * siempre con 7:1, menos el negro —el 0— del oscuro, que es para el fondo:
 * lo mide vt64_prueba.c) */
static const uint32_t pal_claro[16] = {
	0x1A212B, 0xB3261E, 0x1A7F37, 0x7D5B00, 0x1F5FC4, 0x9A2C9E, 0x0B6E80, 0x5F6B78,
	0x5D6876, 0xC62828, 0x22863A, 0x8A6500, 0x2560D0, 0xA733AB, 0x0A7C8F, 0x3D4652,
};
static const uint32_t pal_oscuro[16] = {
	0x3A4250, 0xFF7B72, 0x56D364, 0xE3B341, 0x79B8FF, 0xD2A8FF, 0x56D4DD, 0xD0D7DE,
	0x8B949E, 0xFFA198, 0x7EE787, 0xF2CC60, 0xA5D6FF, 0xE2C5FF, 0x87E5EE, 0xF6F8FA,
};
#define FONDO_CLARO 0xFFFFFF
#define TINTA_CLARO 0x1A212B
#define FONDO_OSCURO 0x161A20
#define TINTA_OSCURO 0xE6EAF0

#endif
