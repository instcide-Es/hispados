/* f_plu86.c - Pluma 2: los documentos de Pluma de Hispa-8086 (.PLU,
 * h8086/pluma: docs/8086/PLUMA.md): cada gama abre lo de las anteriores
 * (comun/retro.h). Solo se leen: al guardar, Pluma 2 escribe su .PLU (o lo
 * que se elija), sin tocar el original.
 *
 * EL .PLU de Hispa-8086:
 *   0     8   «PLUMA86» y 1Ah          8   versión (1)
 *   9     margen izquierdo del papel, en letras (10)
 *   10    ancho de la línea, de 20 a 78 letras (65)
 *   11    sangría de la primera línea de cada párrafo
 *   12    líneas por página (66)       13, 14  márgenes de arriba y de abajo, en líneas
 *   15    número de la primera página  16, 17  la impresora y las hojas sueltas
 *   32    el encabezado (48, acabado en 0; «#» es el número de página)
 *   80    el pie (48)
 *   128   el texto, en la página 858: CR LF al final de cada párrafo; al
 *         principio de un párrafo, 1Ch centrado, 1Dh a la derecha, 1Eh
 *         justificado y 14h un paso de sangría (5 letras; puede repetirse);
 *         dentro, los códigos de WordStar que encienden y apagan la negrita
 *         (02h), el subrayado (13h) y la cursiva (19h); el tabulador (09h)
 *         y el salto de página (0Ch).
 * LO QUE SE CONSERVA: el texto entero con sus letras (ñ, Á, €...), la
 * negrita, la cursiva y el subrayado, la alineación y la sangría de cada
 * párrafo, la sangría de la primera línea, los saltos de página, los
 * márgenes (a 10 letras por pulgada y 6 líneas por pulgada, como la
 * impresora de entonces), el encabezado y el pie con su número de página y
 * el número de la primera. La letra es la de ancho fijo (la de aquella
 * pantalla), a 12 puntos (10 letras por pulgada). No tiene sitio: qué
 * impresora era y lo de las hojas sueltas.
 * Un .PLU cortado se abre hasta donde llega (es texto: lo que hay, vale).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "archivo.h"
#include "letras.h"
#include "retro.h"

#define LETRA_TW 144	/* una letra de la impresora: 1/10 de pulgada */
#define LINEA_TW 240	/* una línea: 1/6 de pulgada */

/* el encabezado o el pie: su texto, centrado, con «#» como número de página */
static void cabecera(documento *d, parrafo *p, const u8 *s, u16 f, int est)
{
	u32 i;

	par_suelta(p);
	p->p = d->est[est].p;
	p->p.alin = AL_CENTRO;
	p->ancho_maq = -1;
	for (i = 0; i < 48 && s[i]; i++) {
		u32 c = s[i] == '#' ? CAMPO_PAGINA : retro_de858(s[i]);

		if (s[i] >= 32)
			par_inserta_uno(p, p->n, c, f);
	}
}

documento *plu86_lee(const u8 *dt, u32 n, char *error, u32 cabe)
{
	documento *d;
	fmt_letra base;
	u16 fm[8];
	int hay[8];
	u32 i, k = 0;
	u32 trozo[256];
	int attr = 0, ini_par = 1, sangria1, salto = 0;
	parrafo *p;

	if (retro_clase(dt, n) != RETRO_PLU86) {
		copia(error, "No es un documento de Pluma de Hispa-8086.", cabe);
		return NULL;
	}
	if (n < 128) {
		copia(error, "El documento de Pluma de Hispa-8086 está cortado: no llega ni a su cabecera.", cabe);
		return NULL;
	}
	if (dt[8] != 1) {
		fmt(error, cabe, "Es un documento de Pluma de Hispa-8086 de una versión más nueva (%u) que la que se sabe leer.", (unsigned)dt[8]);
		return NULL;
	}
	d = doc_nuevo();
	if (!d)
		return NULL;
	memset(hay, 0, sizeof hay);
	base = fmt_letra_normal();
	copia(base.familia, FAM_MONO, sizeof base.familia);
	base.tam = 24;		/* 12 puntos: 10 letras por pulgada */
	fm[0] = doc_fmt(d, &base);
	hay[0] = 1;
	/* la página: un A4, con los márgenes de entonces */
	{
		int izq = dt[9], ancho = dt[10], sup = dt[13], inf = dt[14];

		if (ancho < 20 || ancho > 78)
			ancho = 65;
		if (izq > 30)
			izq = 10;
		if (sup > 20)
			sup = 3;
		if (inf > 20)
			inf = 3;
		d->marg_izq = izq * LETRA_TW;
		d->marg_der = d->pag_an - d->marg_izq - ancho * LETRA_TW;
		if (d->marg_der < 283)
			d->marg_der = 283;	/* (medio centímetro, al menos) */
		d->marg_sup = (sup < 2 ? 2 : sup) * LINEA_TW;
		d->marg_inf = (inf < 2 ? 2 : inf) * LINEA_TW;
		d->num_inicio = dt[15] ? dt[15] : 1;
	}
	sangria1 = dt[11] > 40 ? 0 : dt[11];
	if (dt[32]) {
		cabecera(d, &d->enc, dt + 32, fm[0], EST_ENC);
		d->hay_enc = 1;
	}
	if (dt[80]) {
		cabecera(d, &d->pie, dt + 80, fm[0], EST_PIE);
		d->hay_pie = 1;
	}
	doc_quita_parrafos(d, 0, d->n_par);
	p = arch_parrafo(d);
#define SUELTA() do { if (k) { arch_letras(d, trozo, k, fm[attr]); k = 0; } } while (0)
#define PARRAFO() do { p = arch_parrafo(d); if (p) { p->p = d->est[EST_SIN_ESPACIO].p; p->p.sang_primera = sangria1 * LETRA_TW; \
		if (salto) { p->p.salto_antes = 1; salto = 0; } } } while (0)
	if (p) {
		p->p = d->est[EST_SIN_ESPACIO].p;
		p->p.sang_primera = sangria1 * LETRA_TW;
	}
	for (i = 128; i < n && !d->sin_memoria && p; i++) {
		u8 c = dt[i];

		if (c == 0x1A)
			break;		/* (el fin de archivo de DOS) */
		if (c == '\r')
			continue;
		if (c == '\n') {
			SUELTA();
			attr = 0;	/* en cada párrafo se empieza sin nada */
			ini_par = 1;
			if (i + 1 < n && dt[i + 1] != 0x1A)
				PARRAFO();
			continue;
		}
		if (c == 0x0C) {
			/* el salto de página: lo de después empieza en otra */
			SUELTA();
			if (p->n || !ini_par) {
				salto = 1;
				PARRAFO();
				ini_par = 1;
			} else
				p->p.salto_antes = 1;
			continue;
		}
		if (ini_par && (c == 0x1C || c == 0x1D || c == 0x1E || c == 0x14)) {
			if (c == 0x14)
				p->p.sang_izq += 5 * LETRA_TW;
			else
				p->p.alin = c == 0x1C ? AL_CENTRO : c == 0x1D ? AL_DER : AL_JUST;
			continue;
		}
		if (c == 0x02 || c == 0x13 || c == 0x19) {
			int bit = c == 0x02 ? 1 : c == 0x19 ? 2 : 4;

			SUELTA();
			attr ^= bit;
			if (!hay[attr]) {
				fmt_letra f = base;

				f.negrita = attr & 1;
				f.cursiva = (attr >> 1) & 1;
				f.subrayado = (attr >> 2) & 1;
				fm[attr] = doc_fmt(d, &f);
				hay[attr] = 1;
			}
			continue;
		}
		ini_par = 0;
		if (c < 32 && c != 9)
			continue;	/* (otros códigos de WordStar: no se ven) */
		if (k == 256)
			SUELTA();
		trozo[k++] = c == 9 ? '\t' : retro_de858(c);
	}
	SUELTA();
#undef SUELTA
#undef PARRAFO
	if (d->sin_memoria) {
		doc_suelta(d);
		copia(error, "No hay memoria para abrirlo.", cabe);
		return NULL;
	}
	if (!d->n_par)
		arch_parrafo(d);
	return d;
}
