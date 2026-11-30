/* estilo.h - Hispa-64, tanda 7: los colores de las ventanas de la seguridad
 * (SEGURIDAD; el Escudo puede usarlos), los del «tema de hoy», claro y
 * oscuro, de la Oficina 64 (rama h64-oficina: comun/tema.h y los valores de
 * ui_temas en comun/ui.c), mientras esa rama no esté junta. Al juntarla, esto
 * pasa a ser ui_t de tema.h (los nombres son los mismos campos).
 *
 * Nada se distingue solo por el color (Carlos es daltónico): lo encendido va
 * con su marca (✓ en la casilla) y su palabra, lo bueno y lo malo con un
 * icono de forma distinta (círculo con ✓, triángulo con !) y su texto, el
 * foco con un borde grueso. Los pares de texto y fondo: 4,5:1 o más (lo mide
 * estilo_contraste; la prueba, pruebas/estilo_prueba.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef SEG_ESTILO_H
#define SEG_ESTILO_H
#include <stdint.h>

typedef struct {
	const char *nombre;
	int oscuro;
	uint32_t fondo, fondo2, raya, raya_fuerte, tinta, tinta_gris, acento, encima, pulsado, campo, aviso, sobre_acento;
	uint32_t bien, mal;		/* el icono de «bien» y el de «cuidado» (con su forma, no solo el color) */
} estilo_t;

extern const estilo_t *es;
extern const estilo_t estilos[2];
/* el del usuario: OFI_TEMA=claro|oscuro, o «tema=» de $HOME/.config/aspecto.txt
 * o de $HOME/.config/oficina/ajustes.txt; si no, claro */
void estilo_elige(void);
int estilo_contraste(uint32_t a, uint32_t b);	/* en centésimas (450 = 4,5:1), como las WCAG 2 */
#endif
