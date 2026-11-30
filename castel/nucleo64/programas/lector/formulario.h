/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/lector/formulario.h - los formularios de los PDF en el
 * Lector de Hispa-64: los campos del /AcroForm (de texto, casillas y
 * botones de opción; los demás se ven pero no se cambian), y guardarlos
 * rellenos con una «actualización incremental» (lo de antes, tal cual, y
 * detrás los objetos cambiados, con su aspecto /AP hecho aquí y una tabla
 * nueva que apunta a la de antes): el PDF de antes no se toca por dentro, y
 * cualquier lector ve lo escrito. Con el motor de Hispa-PDF (hpdf.h).
 */
#ifndef FORMULARIO_H
#define FORMULARIO_H
#include "hpdf.h"

enum { CAMPO_TEXTO, CAMPO_CASILLA, CAMPO_OPCION, CAMPO_OTRO };

typedef struct {
	u32 num, gen;		/* el objeto del campo (el que lleva /V) */
	u32 wnum, wgen;		/* el del widget (/Rect, /AP, /AS); el mismo si van juntos */
	int pagina;		/* desde 0 (-1: no se sabe) */
	double rect[4];		/* en puntos del PDF: x0 y0 x1 y1 (abajo a la izquierda) */
	int tipo;		/* CAMPO_* */
	char nombre[160];	/* el de /T (con el de los padres: «datos.nombre») */
	char valor[600];	/* (texto) en UTF-8 */
	char on[64];		/* (casilla, opción) el nombre de su «sí» */
	int marcado;
	int cambiado;
	int solo_leer, multilinea;
	double tam;		/* la letra de /DA (0: que quepa) */
} campo_pdf;

/* los campos del documento (de so_pide; *n cuántos); 0 si no tiene formulario */
int form_lee(pdoc *d, campo_pdf **c, int *n);
/* guarda en «ruta» el documento con los campos cambiados (d->datos, tal
 * cual, y la actualización detrás). 0 si bien; en *error, por qué no */
int form_guarda(pdoc *d, campo_pdf *c, int n, const char *ruta, const char **error);

#endif
