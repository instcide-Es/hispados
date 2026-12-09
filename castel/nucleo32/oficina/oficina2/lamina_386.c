/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * lamina_386.c - las láminas de la oficina de Hispa-386 y Hispa-486 (los
 * .PRE de Presentaciones y los .PUB de Publicaciones: programas/comun/
 * lamina.inc) leídas en las láminas de hoy (lamina.h): cada gama abre lo de
 * las anteriores (comun/retro.h). El mismo fuente para Presentaciones 2 y
 * Publicaciones 2 de Hispa-Pentium y para la Oficina 64 de Hispa-64.
 *
 * EL ARCHIVO de entonces (los números, con el octeto bajo delante):
 *     0   8 octetos  la firma: «PRESENT», 26 o «PUBLICA», 26
 *     8   dw ancho y dw alto de la lámina, en puntos de lámina (96 por pulgada)
 *     12  dw margen                         14  dw cuántas láminas
 *     16  dw cuántos objetos                18  dw octetos de cada ficha (40 o 48)
 *     20  dd octetos de datos
 *     24  las fichas y, detrás, los datos (los textos, en la página 437; las
 *         imágenes, un octeto por punto con los colores de Hispa Ventanas)
 *     y al final, si los hay, 4 octetos del programa: en Presentaciones, el
 *     tema, la transición y si los puntos salen de uno en uno
 * LO QUE SE CONSERVA: el tamaño de la lámina y el margen, las láminas en su
 * orden, cada objeto en su sitio y en su orden (cajas de texto, rectángulos,
 * elipses, líneas e imágenes) con su texto, su letra, su cuerpo, negrita,
 * cursiva y subrayado, su alineación, sus colores, su borde y su grosor; las
 * listas con viñetas y sus niveles (las numeradas, con sus números escritos);
 * las cadenas de cajas (el texto que sigue en otra); las notas del orador;
 * el fondo y el adorno del tema (como formas, al fondo de cada diapositiva)
 * y la transición. Las medidas pasan de puntos de lámina a puntos de
 * imprenta (x 0,75). LO QUE NO TIENE SITIO en las láminas de hoy y se deja:
 * los grupos de objetos (cada objeto queda en su sitio, suelto) y los huecos
 * vacíos de las plantillas («aquí va una imagen»).
 * Se lee sin fiarse: todo con topes, y un archivo cortado o que no cuadra no
 * se abre (y lo dice). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lamina.h"
#include "retro.h"
#include "letras.h"

#define V_MAX_OBJ 4000		/* (el programa de entonces: 200) */
#define V_MAX_PAG 256		/* (32) */
#define V_MAX_LADO 4096		/* (1124) */

enum { VT_TEXTO = 1, VT_RECT, VT_ELIPSE, VT_LINEA, VT_IMAGEN };
enum { VB_VINETAS = 1, VB_OCULTO = 2, VB_HUECO = 4, VB_NUMEROS = 8 };
enum { VP_TITULO = 1, VP_CUERPO, VP_CUERPO2, VP_SUBTIT, VP_IMAGEN, VP_NOTAS = 9 };
#define V_NADA 0xFF

typedef struct {
	int tipo, pag, estilo, alin;
	i32 x, y, an, al;
	u8 tinta, fondo, borde, grosor, letra, cuerpo;
	int img_an, img_al, papel, band;
	u32 dat, largo;
	int grupo, cadena, eslabon;
	int id;		/* el del objeto de hoy (0: no se ha hecho) */
} ficha;

static const double ESC = 0.75;	/* de puntos de lámina (96 por pulgada) a puntos (72) */

/* el texto de una caja (437) a UTF-8 (de malloc); las listas numeradas,
 * con su número escrito delante de cada párrafo */
static char *texto_de(const u8 *s, u32 n, int numeros)
{
	bufer b;
	u32 i = 0;
	int cuenta[3] = { 0, 0, 0 };
	char *t;

	memset(&b, 0, sizeof b);
	/* (el 10 del final de la caja no abre un párrafo vacío) */
	if (n && s[n - 1] == 10)
		n--;
	while (i < n) {
		u32 nivel = 0;

		while (i < n && s[i] == 9 && nivel < 2) {
			buf_c(&b, '\t');
			nivel++;
			i++;
		}
		if (numeros && i < n && s[i] != 10) {
			u32 k;

			cuenta[nivel]++;
			for (k = nivel + 1; k < 3; k++)
				cuenta[k] = 0;
			if (nivel == 0)
				buf_fmt(&b, "%d. ", cuenta[0]);
			else
				buf_fmt(&b, "%c) ", 'a' + (cuenta[nivel] - 1) % 26);
		}
		for (; i < n && s[i] != 10; i++) {
			u32 c = s[i];

			if (c == 9)
				buf_c(&b, '\t');
			else if (c >= 32)
				buf_u32(&b, de437((u8)c));
		}
		if (i < n) {
			buf_c(&b, '\n');
			i++;
		}
	}
	buf_c(&b, 0);
	t = b.mal || !b.d ? NULL : strdup((const char *)b.d);
	buf_suelta(&b);
	return t;
}

/* una caja de color del adorno del tema, al fondo de la diapositiva */
static void adorno(lam_doc *d, int pag, u8 color, int x, int y, int an, int al)
{
	lam_obj *o = lam_obj_nuevo(d, pag, LO_FORMA);

	if (!o)
		return;
	o->forma = LF_RECT;
	o->papel = LR_ADORNO;
	o->x = x * ESC;
	o->y = y * ESC;
	o->an = an * ESC;
	o->al = al * ESC;
	o->con_relleno = 1;
	o->relleno = retro_color(color);
	o->grosor = 0;
}

/* los temas de Presentaciones de Hispa-386 (programas/presenta/temas.inc):
 * el fondo y el tema de hoy que más se le parece (para su nombre) */
static const struct {
	u8 fondo;
	int hoy;
} TEMAS[6] = { { 9, 0 }, { 0, 1 }, { 2, 2 }, { 8, 3 }, { 6, 3 }, { 12, 5 } };

static void fondo_tema(lam_doc *d, int pag, int tema, int an, int al)
{
	lam_pag *p = &d->p[pag];

	p->fondo = p->fondo2 = retro_color(TEMAS[tema].fondo);
	p->degradado = 0;
	/* (los adornos están hechos para la diapositiva de 800 x 600) */
	if (an != 800 || al != 600)
		return;
	switch (tema) {
	case 0:	/* Claro: una franja abajo, con un tramo ocre */
		adorno(d, pag, 2, 0, 572, 800, 28);
		adorno(d, pag, 10, 0, 572, 120, 28);
		break;
	case 1:	/* Oscuro: una banda terracota a la izquierda, con su filo */
		adorno(d, pag, 4, 0, 0, 22, 600);
		adorno(d, pag, 10, 22, 0, 4, 600);
		break;
	case 2:	/* Petróleo: una franja más clara abajo y un bloque ocre */
		adorno(d, pag, 3, 0, 560, 800, 40);
		adorno(d, pag, 10, 640, 560, 160, 40);
		adorno(d, pag, 14, 620, 560, 12, 40);
		break;
	case 3:	/* Terracota: una banda a la izquierda y una raya abajo */
		adorno(d, pag, 4, 0, 0, 26, 600);
		adorno(d, pag, 5, 26, 578, 774, 6);
		adorno(d, pag, 10, 0, 540, 26, 60);
		break;
	case 4:	/* Arena: un marco doble */
		adorno(d, pag, 1, 10, 10, 780, 3);
		adorno(d, pag, 1, 10, 587, 780, 3);
		adorno(d, pag, 1, 10, 10, 3, 580);
		adorno(d, pag, 1, 787, 10, 3, 580);
		adorno(d, pag, 13, 17, 17, 766, 1);
		adorno(d, pag, 13, 17, 582, 766, 1);
		adorno(d, pag, 13, 17, 17, 1, 566);
		adorno(d, pag, 13, 782, 17, 1, 566);
		break;
	case 5:	/* Atardecer: de añil arriba a petróleo abajo, y una raya ocre */
		p->fondo = retro_color(12);
		p->fondo2 = retro_color(2);
		p->degradado = 1;
		adorno(d, pag, 10, 0, 586, 800, 4);
		break;
	}
}

static int cmp_eslabon(const void *a, const void *b)
{
	const ficha *x = *(const ficha *const *)a, *y = *(const ficha *const *)b;

	return x->eslabon != y->eslabon ? x->eslabon - y->eslabon : (x < y ? -1 : x > y);
}

int lam_es_386(const u8 *d, u32 n)
{
	int c = retro_clase(d, n);

	return c == RETRO_PRE386 || c == RETRO_PUB386;
}

lam_doc *lam_lee_386(const u8 *dat, u32 n, const char **error)
{
	int clase = retro_clase(dat, n);
	u32 an, al, margen, np, no, tf, nd, i, base;
	ficha *f = NULL;
	lam_doc *d = NULL;
	int tema = 0, trans = 0, k;
	static const int TRANS[4] = { LT_NINGUNA, LT_CORTINA, LT_DESLIZA, LT_FUNDIDO };

	*error = "no es una presentación ni una publicación de Hispa-386";
	if (clase != RETRO_PRE386 && clase != RETRO_PUB386)
		return NULL;
	*error = "el archivo está cortado o estropeado (no cuadra con lo que dice su cabecera)";
	if (n < 24)
		return NULL;
	an = retro_16(dat + 8);
	al = retro_16(dat + 10);
	margen = retro_16(dat + 12);
	np = retro_16(dat + 14);
	no = retro_16(dat + 16);
	tf = retro_16(dat + 18);
	nd = retro_32(dat + 20);
	if (an < 16 || al < 16 || an > V_MAX_LADO || al > V_MAX_LADO || !np || np > V_MAX_PAG || no > V_MAX_OBJ || tf < 40 || tf > 1024)
		return NULL;
	if ((u64)24 + (u64)no * tf + nd > n)
		return NULL;
	base = 24 + no * tf;
	if (n >= base + nd + 4 && clase == RETRO_PRE386) {
		tema = dat[base + nd];
		trans = dat[base + nd + 1];
		if (tema > 5)
			tema = 0;
		if (trans > 3)
			trans = 0;
	}
	*error = "no hay memoria para abrirlo";
	if (no) {
		f = calloc(no, sizeof *f);
		if (!f)
			return NULL;
	}
	for (i = 0; i < no; i++) {
		const u8 *p = dat + 24 + i * tf;
		ficha *x = &f[i];

		x->tipo = p[0];
		x->pag = p[1];
		x->estilo = p[2];
		x->alin = p[3];
		x->x = (i32)retro_32(p + 4);
		x->y = (i32)retro_32(p + 8);
		x->an = (i32)retro_32(p + 12);
		x->al = (i32)retro_32(p + 16);
		x->tinta = p[20];
		x->fondo = p[21];
		x->borde = p[22];
		x->grosor = p[23];
		x->letra = p[24];
		x->cuerpo = p[25];
		x->img_an = (int)retro_16(p + 26);
		x->img_al = (int)retro_16(p + 28);
		x->papel = p[30];
		x->band = p[31];
		x->dat = retro_32(p + 32);
		x->largo = retro_32(p + 36);
		if (tf >= 48) {
			x->grupo = p[40];
			x->cadena = p[41];
			x->eslabon = p[42];
		}
		/* lo que no cuadra: el archivo no se abre */
		if (x->tipo < VT_TEXTO || x->tipo > VT_IMAGEN || (u32)x->pag >= np || x->dat > nd || x->largo > nd - x->dat ||
		    x->x < -32000 || x->x > 32000 || x->y < -32000 || x->y > 32000 || x->an < -32000 || x->an > 32000 || x->al < -32000 || x->al > 32000) {
			*error = "el archivo está cortado o estropeado (un objeto no cuadra)";
			free(f);
			return NULL;
		}
		if (x->tipo == VT_IMAGEN && (u64)x->img_an * (u64)x->img_al != x->largo) {
			*error = "el archivo está cortado o estropeado (una imagen no cuadra)";
			free(f);
			return NULL;
		}
	}
	d = lam_nuevo(clase == RETRO_PRE386 ? LAM_PRESENTA : LAM_PUBLICA, an * ESC, al * ESC);
	if (!d) {
		free(f);
		return NULL;
	}
	for (i = 0; i < np; i++)
		if (lam_pag_nueva(d, -1) < 0) {
			lam_suelta(d);
			free(f);
			return NULL;
		}
	d->margen = margen * ESC;
	d->tema = clase == RETRO_PRE386 ? TEMAS[tema].hoy : 0;
	for (i = 0; i < np; i++) {
		lam_pag *p = &d->p[i];

		if (clase == RETRO_PRE386) {
			fondo_tema(d, (int)i, tema, (int)an, (int)al);
			p->transicion = TRANS[trans];
		} else {
			p->fondo = p->fondo2 = 0xFFFFFF;
			p->degradado = 0;
		}
	}
	for (i = 0; i < no; i++) {
		ficha *x = &f[i];
		lam_obj *o;
		const u8 *s = dat + base + x->dat;

		if (x->tipo == VT_TEXTO && (x->band & VB_OCULTO)) {
			/* lo escondido: las notas del orador de su diapositiva */
			if (x->papel == VP_NOTAS && x->largo && !d->p[x->pag].notas)
				d->p[x->pag].notas = texto_de(s, x->largo, 0);
			continue;
		}
		if (x->tipo == VT_TEXTO && (x->band & VB_HUECO))
			continue;	/* el sitio vacío de una imagen */
		o = lam_obj_nuevo(d, x->pag, x->tipo == VT_TEXTO ? LO_TEXTO : x->tipo == VT_IMAGEN ? LO_IMAGEN : LO_FORMA);
		if (!o)
			break;
		x->id = o->id;
		o->papel = LR_LIBRE;
		o->x = x->x * ESC;
		o->y = x->y * ESC;
		o->an = x->an * ESC;
		o->al = x->al * ESC;
		o->con_relleno = x->fondo != V_NADA;
		o->relleno = x->fondo != V_NADA ? retro_color(x->fondo) : 0xFFFFFF;
		o->grosor = x->borde != V_NADA ? (x->grosor ? x->grosor : 1) * ESC : 0;
		o->borde = x->borde != V_NADA ? retro_color(x->borde) : 0x1A1410;
		o->color = retro_color(x->tinta);
		o->alin = x->alin == 1 ? LA_CENTRO : x->alin == 2 ? LA_DCHA : LA_IZQ;
		o->valin = LV_ARRIBA;
		o->margen = 4 * ESC;
		o->interlinea = 1;
		/* (las letras de hoy no miden lo mismo que las de entonces: si el
		 * texto no cabe en su caja, se encoge la letra antes que perderlo de vista) */
		o->ajusta = 1;
		switch (x->tipo) {
		case VT_TEXTO:
			o->forma = LF_RECT;
			o->papel = x->papel == VP_TITULO ? LR_TITULO : x->papel == VP_CUERPO || x->papel == VP_CUERPO2 ? LR_CUERPO :
				   x->papel == VP_SUBTIT ? LR_SUBTITULO : LR_LIBRE;
			copia(o->familia, x->letra == 0 ? FAM_MONO : retro_tipo(x->letra), sizeof o->familia);
			o->tam = retro_cuerpo(x->cuerpo);
			o->negrita = (x->estilo & 1) || retro_tipo_negrita(x->letra);
			o->cursiva = (x->estilo >> 1) & 1;
			o->subrayado = (x->estilo >> 2) & 1;
			o->vinetas = (x->band & VB_VINETAS) && !(x->band & VB_NUMEROS);
			if (x->largo) {
				char *t = texto_de(s, x->largo, (x->band & VB_NUMEROS) != 0);

				if (t) {
					lam_obj_pon_texto(o, t);
					free(t);
				}
			}
			break;
		case VT_RECT:
			o->forma = LF_RECT;
			break;
		case VT_ELIPSE:
			o->forma = LF_ELIPSE;
			break;
		case VT_LINEA:
			/* de un extremo al otro: el ancho y el alto pueden ser negativos */
			o->forma = LF_LINEA;
			o->con_relleno = 0;
			if (o->grosor <= 0)
				o->grosor = ESC;
			break;
		case VT_IMAGEN: {
			u32 nb = 0;
			u8 *bmp = retro_bmp(s, x->img_an, x->img_al, &nb);

			o->con_relleno = 0;
			if (bmp) {
				o->img = lam_img_mete(d, bmp, nb, "bmp");
				so_suelta(bmp);
			}
			break;
		}
		}
		if (x->tipo != VT_LINEA) {
			/* (una caja al revés: se endereza) */
			if (o->an < 0) {
				o->x += o->an;
				o->an = -o->an;
			}
			if (o->al < 0) {
				o->y += o->al;
				o->al = -o->al;
			}
			if (o->an < 1)
				o->an = 1;
			if (o->al < 1)
				o->al = 1;
		}
	}
	/* las cadenas de cajas: cada una sigue en la del eslabón siguiente */
	for (k = 1; k < 256 && no; k++) {
		ficha **c;
		u32 m = 0, j;

		for (i = 0; i < no; i++)
			if (f[i].cadena == k && f[i].tipo == VT_TEXTO && f[i].id)
				m++;
		if (m < 2)
			continue;
		c = malloc(m * sizeof *c);
		if (!c)
			break;
		for (i = 0, j = 0; i < no; i++)
			if (f[i].cadena == k && f[i].tipo == VT_TEXTO && f[i].id)
				c[j++] = &f[i];
		qsort(c, m, sizeof *c, cmp_eslabon);
		for (j = 0; j + 1 < m; j++) {
			lam_obj *o = lam_obj_id(d, c[j]->id, NULL);

			if (o)
				o->sigue = c[j + 1]->id;
		}
		free(c);
	}
	free(f);
	lam_reparte(d);
	*error = NULL;
	return d;
}
