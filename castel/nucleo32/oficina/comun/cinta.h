/* cinta.h - la Oficina 64 (la oficina «de hoy» de Hispa-64; tema.h): la
 * cinta, que en el estilo de hoy hace de barra de menús y de barras de
 * herramientas a la vez:
 *
 *   ┌ Documento  Redactar  Añadir  ...            [💾] [↶] [↷] [PDF] [☾] ? ┐  las pestañas y los rápidos
 *   │ [📋 Pegar] [✂] [⎘] | Normal ▾  DejaVu ▾  12 ▾ | N K S ... | Más ▾   │  los botones de la pestaña
 *
 * La pestaña elegida va en negrita y con una raya gruesa debajo (se ve por
 * la forma, no por el color). Los botones son ui_boton (ui.h) con su
 * rótulo; los que no caben pasan a «»», que abre un menú con sus nombres.
 * Cada pestaña acaba con sus «Más ▾» (UB_MENU), que abren los menús de
 * siempre: todo lo de los menús clásicos sigue a mano.
 * Solo con OFI_HOY (Hispa-64 y el anfitrión).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_CINTA_H
#define OFI_CINTA_H
#include "ui.h"

#define CINTA_PESTANAS 12

typedef struct {
	const char *nombre;	/* «&Redactar» */
	ui_boton *b;
	int n;
} ui_pestana;

typedef struct {
	ui_pestana *p;
	int n;
	int activa;
	ui_boton *rapidos;	/* a la derecha de las pestañas */
	int n_rapidos;
	int plegada;		/* solo las pestañas (Ver > Barras) */
	/* (lo pone ui_cinta_pinta) */
	int y, al_pestanas, al_botones;
	int px[CINTA_PESTANAS], pan[CINTA_PESTANAS];
	int primero_fuera;	/* el primer botón que no cabe (-1: caben todos) */
	int x_fuera, y_fuera, an_fuera;	/* el botón «»» */
} ui_cinta;

/* lo que se ve: CINTA_* y el índice */
enum { CINTA_NADA, CINTA_PESTANA, CINTA_BOTON, CINTA_RAPIDO, CINTA_FUERA };

int ui_cinta_alto(const ui_cinta *c);
/* pinta la cinta: «encima» y «pulsado» como en ui_barra (de los botones de la
 * pestaña); «encima_p» la pestaña con el ratón encima; «encima_r» y
 * «pulsado_r», los rápidos. Da lo alto */
int ui_cinta_pinta(lienzo *l, int x, int y, int an, ui_cinta *c, int encima, int pulsado, int encima_p, int encima_r, int pulsado_r);
/* qué hay en (x, y): CINTA_*; en *cual, el índice (de la pestaña, del botón
 * o del rápido); en *flecha, como ui_boton_en */
int ui_cinta_en(const ui_cinta *c, int x, int y, int *cual, int *flecha);
/* la pestaña de la letra de Alt+letra (-1 ninguna) */
int ui_cinta_letra(const ui_cinta *c, u32 letra);
/* el menú de los que no caben (para so_menu): sus rótulos, separados por «|»;
 * en orden[], el índice de cada opción en la pestaña. Da cuántas */
int ui_cinta_menu_fuera(const ui_cinta *c, char *t, u32 cabe, int *orden, int max);
/* lo de los botones (activo, apagado, el texto de las listas, el color),
 * copiado de los de unas barras con el mismo id */
void ui_cinta_copia_estado(ui_cinta *c, const ui_boton *b, int n);
/* el botón de la cinta (de cualquier pestaña o de los rápidos) con ese id */
ui_boton *ui_cinta_boton(ui_cinta *c, int id);

/* para las pruebas: dice (dice(), una línea) dónde están las pestañas y los
 * rápidos, si ha cambiado desde la última vez: «PROG: cinta: Documento=60,
 * Redactar=150...; rápidos: 1001=1003...» (el centro de cada uno; y = el de
 * la fila) */
void ui_cinta_dice(const ui_cinta *c, const char *prog);

/* (lo usa ui.c para ui_barra con el estilo de hoy) */
int ui_barra_hoy(lienzo *l, int x, int y, int an, ui_boton *b, int n, int encima, int pulsado);
int ui_alto_barra_hoy(void);
/* un botón de hoy en (x, y) con su alto; da lo ancho (sin pintar si l es NULL) */
int ui_boton_hoy(lienzo *l, ui_boton *p, int x, int y, int lado, int encima, int pulsado);

#endif
