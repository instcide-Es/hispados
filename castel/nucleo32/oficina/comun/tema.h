/* tema.h - la oficina: los temas de la cara de los programas (los colores
 * de ui.h y el estilo con que se pintan las barras y los cuadros).
 *
 *   - «clásico»: el de siempre (Hispa-Pentium). Es el que hay si nadie dice
 *     nada: con él, todo se pinta punto por punto como antes.
 *   - «de hoy», claro y oscuro: el de la Oficina de Hispa-64 (la sección
 *     «La Oficina 64» de docs/64/HISPA-64.md): plano, la cinta con
 *     pestañas, los iconos de una tinta y un acento, la letra a la escala
 *     de la pantalla. Lo pide cada programa (ui_tema_pon), nunca la
 *     biblioteca sola: así el Navegador, Pintura y lo de Hispa-Pentium que
 *     comparten ui.c no cambian.
 *
 * Nada se distingue solo por el color (Carlos es daltónico): lo activo va
 * con una raya o en negrita, el foco con un borde grueso, lo apagado con su
 * texto aclarado; y los pares de texto y fondo cumplen el contraste de las
 * WCAG (4,5:1 el texto, 3:1 los bordes y lo que se pulsa): lo mide
 * ui_contraste y lo comprueba la prueba de los temas.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_TEMA_H
#define OFI_TEMA_H
#include "so.h"

enum { TEMA_CLASICO, TEMA_HOY_CLARO, TEMA_HOY_OSCURO, TEMA_N };

typedef struct {
	const char *nombre;
	int hoy;		/* el estilo de hoy (la cinta, plano) */
	int oscuro;
	/* las barras y los cuadros */
	u32 fondo;		/* las barras */
	u32 fondo2;		/* la de los menús, los cuadros */
	u32 raya;		/* lo que separa (adorno) */
	u32 raya_fuerte;	/* el borde de lo que se pulsa o se escribe (3:1) */
	u32 tinta;		/* el texto (4,5:1 sobre fondo, fondo2 y campo) */
	u32 tinta_gris;		/* el texto apagado */
	u32 acento;		/* el foco, lo elegido (3:1) */
	u32 encima;		/* el ratón encima */
	u32 pulsado;		/* pulsado, o activo */
	u32 campo;		/* lo de escribir (el «blanco» de antes) */
	u32 aviso;
	u32 sobre_acento;	/* el texto sobre el acento */
	/* los cuadros */
	u32 titulo_a, titulo_b;	/* la barra del título (de arriba abajo) */
	u32 titulo_tinta;
	u32 titulo_borde;
	u32 boton;		/* un botón */
	u32 principal;		/* el botón de Intro */
	u32 principal_pulsado;
	u32 principal_borde;
	u32 tirador;		/* el de las barras de desplazamiento */
	u32 margen_regla;	/* los márgenes, en la regla */
	/* lo de los documentos */
	u32 mesa;		/* debajo de las páginas (Pluma) */
	u32 sombra;		/* la sombra de la página */
	u32 celda;		/* el fondo de las celdas sin relleno (Cuentas) */
	u32 celda_tinta;	/* el texto «automático» de esas celdas */
	u32 rejilla;		/* la cuadrícula */
	u32 cabecera;		/* las cabeceras de filas y columnas */
	u32 cabecera_elegida;
	u32 cabecera_tinta;
	u32 cinta;		/* (de hoy) la fila de las pestañas */
} ui_tema;

extern const ui_tema *ui_t;
extern const ui_tema ui_temas[TEMA_N];

void ui_tema_pon(int cual);
int ui_tema_cual(void);
/* ¿el estilo de hoy? */
#define ui_hoy() (ui_t->hoy)

/* el contraste de dos colores, como las WCAG 2 (en centésimas: 450 = 4,5:1) */
int ui_contraste(u32 a, u32 b);
/* la mezcla de dos colores (a de 0 a 255: cuánto de «b») */
u32 ui_mezcla(u32 a, u32 b, int cuanto);

/* (de hoy) la escala de la interfaz: el tamaño de la letra de los menús y
 * las barras (puntos de pantalla) que va con una pantalla de an x al. Sin
 * los DPI de verdad, por lo alto: hasta 999, 14; hasta 1299, 16; hasta
 * 1799, 20; más, 26 */
int ui_letra_para(int an, int al);
/* los puntos de antes a la escala de la letra de ahora (14 = 100 %) */
int ui_esc(int puntos);

#endif
