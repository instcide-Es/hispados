/* prueba_tema.c - la Oficina 64: la prueba de los temas (pruebas_hoy.sh):
 * el contraste de las WCAG 2 de cada par de colores que se lee (texto
 * 4,5:1; bordes, foco y lo que se pulsa 3:1) en el claro y el oscuro de hoy;
 * que ui_contraste da lo de la norma (negro sobre blanco 21:1...); que el
 * clásico sigue con los colores de siempre (los de Hispa-Pentium); y la
 * escala de la letra según la pantalla. Se enlaza con so_anfitrion.c (que
 * llama a ofi_principal).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "tema.h"
#include "texto.h"

const char ofi_programa[] = "PRUEBA";
static int bien, mal;

static void mira(const char *que, int ok, const char *detalle)
{
	if (ok)
		bien++;
	else {
		mal++;
		printf("  MAL: %s %s\n", que, detalle);
	}
}

typedef struct {
	const char *a, *b;
	int min;	/* en centésimas */
} par;

static u32 campo(const ui_tema *t, const char *n)
{
#define C(x) if (!strcmp(n, #x)) return t->x;
	C(fondo) C(fondo2) C(raya) C(raya_fuerte) C(tinta) C(tinta_gris) C(acento) C(encima) C(pulsado) C(campo) C(aviso)
	C(sobre_acento) C(titulo_a) C(titulo_tinta) C(boton) C(principal) C(principal_pulsado) C(tirador) C(mesa) C(celda)
	C(celda_tinta) C(cabecera) C(cabecera_elegida) C(cabecera_tinta) C(cinta) C(rejilla)
#undef C
	return 0xFF00FF;
}

int ofi_principal(const char *args)
{
	static const par pares[] = {
		/* el texto: 4,5:1 */
		{ "tinta", "fondo", 450 }, { "tinta", "fondo2", 450 }, { "tinta", "campo", 450 }, { "tinta", "cinta", 450 },
		{ "tinta", "encima", 450 }, { "tinta", "pulsado", 450 }, { "tinta", "boton", 450 }, { "tinta", "aviso", 450 },
		{ "tinta", "mesa", 450 }, { "tinta_gris", "fondo", 450 }, { "tinta_gris", "fondo2", 450 }, { "tinta_gris", "cinta", 450 },
		{ "titulo_tinta", "titulo_a", 450 }, { "sobre_acento", "principal", 450 }, { "sobre_acento", "principal_pulsado", 450 },
		{ "sobre_acento", "acento", 450 }, { "celda_tinta", "celda", 450 }, { "cabecera_tinta", "cabecera", 450 },
		{ "cabecera_tinta", "cabecera_elegida", 450 },
		/* lo que no es texto: 3:1 */
		{ "raya_fuerte", "fondo", 300 }, { "raya_fuerte", "fondo2", 300 }, { "raya_fuerte", "campo", 300 },
		{ "acento", "fondo", 300 }, { "acento", "fondo2", 300 }, { "acento", "campo", 300 }, { "acento", "cinta", 300 },
		{ "acento", "pulsado", 300 }, { "acento", "celda", 300 }, { "acento", "cabecera_elegida", 300 },
		{ "tirador", "fondo", 300 }, { "principal", "fondo2", 300 },
	};
	int k, i;
	char d[160];

	(void)args;
	/* la fórmula: negro sobre blanco, 21:1; lo mismo con lo mismo, 1:1; el gris de la norma */
	mira("contraste negro/blanco", ui_contraste(0x000000, 0xFFFFFF) >= 2095 && ui_contraste(0x000000, 0xFFFFFF) <= 2105, "");
	mira("contraste igual", ui_contraste(0x777777, 0x777777) == 100, "");
	fmt(d, sizeof d, "(%d)", ui_contraste(0x767676, 0xFFFFFF));
	mira("contraste #767676/blanco 4,54", ui_contraste(0x767676, 0xFFFFFF) >= 450 && ui_contraste(0x767676, 0xFFFFFF) <= 458, d);
	fmt(d, sizeof d, "(%d)", ui_contraste(0x2563C9, 0xFFFFFF));
	mira("contraste #2563C9/blanco 5,67", ui_contraste(0x2563C9, 0xFFFFFF) >= 558 && ui_contraste(0x2563C9, 0xFFFFFF) <= 575, d);
	for (k = TEMA_HOY_CLARO; k <= TEMA_HOY_OSCURO; k++) {
		const ui_tema *t = &ui_temas[k];
		int peor = 99999;

		mira("el tema de hoy es de hoy", t->hoy == 1 && t->oscuro == (k == TEMA_HOY_OSCURO), t->nombre);
		for (i = 0; i < (int)(sizeof pares / sizeof pares[0]); i++) {
			int c = ui_contraste(campo(t, pares[i].a), campo(t, pares[i].b));

			fmt(d, sizeof d, "%s: %s sobre %s, %d,%02d:1 (hace falta %d,%02d:1)", t->nombre, pares[i].a, pares[i].b, c / 100, c % 100,
			    pares[i].min / 100, pares[i].min % 100);
			mira("contraste", c >= pares[i].min, d);
			if (pares[i].min == 450 && c < peor)
				peor = c;
		}
		printf("tema %s: el texto con menos contraste, %d,%02d:1\n", t->nombre, peor / 100, peor % 100);
	}
	/* el clásico: los colores de Hispa-Pentium, sin tocar */
	ui_tema_pon(TEMA_CLASICO);
	mira("el clásico es el de siempre", !ui_hoy() && UI_FONDO == 0xEEF2F7 && UI_FONDO2 == 0xF7F9FC && UI_RAYA == 0xC3CDDA &&
	     UI_RAYA_FUERTE == 0x8794A6 && UI_TINTA == 0x18222F && UI_TINTA_GRIS == 0x8A94A3 && UI_ACENTO == 0x2563C9 &&
	     UI_ENCIMA == 0xDCE6F5 && UI_PULSADO == 0xC4D5EF && UI_BLANCO == 0xFFFFFF && UI_AVISO == 0xFFF4D6, "");
	mira("el clásico manda si no se pide otro", ui_tema_cual() == TEMA_CLASICO, "");
	/* la escala: por lo alto de la pantalla */
	mira("letra 800", ui_letra_para(1280, 800) == 14, "");
	mira("letra 1080", ui_letra_para(1920, 1080) == 16, "");
	mira("letra 1440", ui_letra_para(2560, 1440) == 20, "");
	mira("letra 2160", ui_letra_para(3840, 2160) == 24, "");
	printf("== temas: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
