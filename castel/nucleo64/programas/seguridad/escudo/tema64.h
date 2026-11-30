/* tema64.h - Escudo de Hispa-64: los colores del estilo de hoy, claro y
 * oscuro, los mismos de la Oficina 64 (rama h64-oficina:
 * castel/nucleo32/oficina/comun/ui.c, ui_temas «claro» y «oscuro»), más
 * los tres del estado (bien, atención, mal), que nunca van solos: siempre
 * con su signo y su palabra. Cuando se junte con h64-oficina, esto pasa a
 * ser ui_t de tema.h (los nombres de los campos son los mismos).
 * Qué tema: OFI_TEMA=claro|oscuro, o «tema=» de $HOME/.config/aspecto.txt
 * o de $HOME/.config/oficina/ajustes.txt; si no, claro.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef ESCUDO64_TEMA_H
#define ESCUDO64_TEMA_H
#include "so.h"

typedef struct {
	const char *nombre;
	int oscuro;
	u32 fondo, fondo2, raya, raya_fuerte, tinta, tinta_gris, acento, encima, pulsado, campo, aviso, sobre_acento;
	u32 bien, ojo, mal;
} tema64;

extern const tema64 temas64[2];
extern const tema64 *T;
void tema64_elige(void);
int tema64_letra(int an, int al);	/* 14/16/20/24 por lo alto de la pantalla */
int tema64_contraste(u32 a, u32 b);	/* las WCAG 2, en centésimas (450 = 4,5:1) */
#endif
