/* grafico.h - Cuentas 2: los gráficos (columnas, barras, líneas, sectores
 * y dispersión) de los datos de la hoja, con su título, ejes, rayas guía y
 * leyenda. Cada serie se distingue por su trama (columnas, barras,
 * sectores), su marcador y su raya (líneas, dispersión) además de por su
 * color: se leen igual en gris o sin ver los colores.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef CU_GRAFICO_H
#define CU_GRAFICO_H
#include "libro.h"
#include "pintor.h"

/* pinta g (sus datos, de su hoja del libro l) en el rectángulo (x, y, an, al)
 * del pintor; esc: unidades del pintor por punto a 100% */
void gr_pinta(pintor *p, libro *l, const grafico *g, double x, double y, double an, double al, double esc);
const char *gr_nombre_tipo(int tipo);	/* «Columnas»... */
/* un gráfico nuevo para los datos r de h (el tipo; lo demás, lo de siempre) */
void gr_nuevo(grafico *g, hoja *h, rango r, int tipo);
/* lo de cada serie (para la leyenda y los cuadros): su trama, su marcador, su color */
int gr_trama_serie(int i);
int gr_marcador_serie(int i);
u32 gr_color_serie(int i);

/* [Oficina 64] cómo se reparte el rango de un gráfico en series (lo que se
 * guarda en .XLSX y .ODS: los rangos de cada serie, sus nombres y las
 * categorías o, en dispersión, las X) */
#define GR_MAX_SERIES 16
typedef struct {
	int ns;			/* las series */
	int con_cat;		/* en cat, las categorías (o las X) */
	int con_nombres;	/* en nombre[i], la celda del nombre de cada serie */
	u16 hoja;		/* el id de la hoja de los datos */
	rango cat, val[GR_MAX_SERIES], nombre[GR_MAX_SERIES];
} gr_partes;
void gr_reparte(libro *l, const grafico *g, gr_partes *p);
/* lo contrario (al leer): el rango, si van en filas y si hay rótulos */
void gr_junta(grafico *g, const gr_partes *p);

#endif
