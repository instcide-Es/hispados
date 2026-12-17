/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina.c - las láminas (lamina.h): el
 * documento, el texto en sus marcos, pintarlo y el PDF. Guardar y leer el
 * formato propio, en lamina_txt.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lamina.h"
#include "letras.h"
#include "imagen.h"
#include "tema.h"

/* ---- los temas ---- */
const lam_tema lam_temas[] = {
	/* nombre, fondo, fondo2, degradado, letra del título, del texto, tinta del título, del texto, acento, negrita, raya */
	{ "Papel", 0xFFFFFF, 0xFFFFFF, 0, FAM_SANS, FAM_SANS, 0x1A212B, 0x2E3946, 0x1F5FC4, 1, 1 },
	{ "Pizarra", 0x1E2630, 0x2B3644, 1, FAM_SANS, FAM_SANS, 0xF2F5F8, 0xD9E0E8, 0x74AAFF, 1, 1 },
	{ "Mar", 0x0F4C75, 0x1B6CA8, 1, FAM_SANS, FAM_SANS, 0xFFFFFF, 0xE8F1F8, 0xFFD166, 1, 0 },
	{ "Arena", 0xFAF3E3, 0xF1E4C3, 1, FAM_SERIF, FAM_SANS, 0x5A3A12, 0x3D2A14, 0xB5651D, 1, 1 },
	{ "Bosque", 0xF4F8F2, 0xFFFFFF, 0, FAM_SERIF, FAM_SERIF, 0x1D4D2B, 0x22302A, 0x2F7D46, 1, 1 },
	{ "Noche", 0x101418, 0x101418, 0, FAM_SANS, FAM_SANS, 0xFFFFFF, 0xC9D1DA, 0xF29E4C, 1, 1 },
	{ "Asociación", 0xFFFFFF, 0xEAF2FB, 1, FAM_SANS, FAM_SERIF, 0x0B3D7A, 0x1E2A38, 0xC8102E, 1, 1 },
	{ "Contraste alto", 0x000000, 0x000000, 0, FAM_SANS, FAM_SANS, 0xFFFF00, 0xFFFFFF, 0xFFFF00, 1, 1 },
};
const int lam_n_temas = sizeof lam_temas / sizeof lam_temas[0];
const char *const lam_nombre_disp[LD_N] = { "Título", "Título y contenido", "Dos columnas", "Solo el título", "Imagen y texto", "En blanco" };
const char *const lam_nombre_trans[LT_N] = { "Ninguna", "Fundido", "Deslizar", "Cortina", "Acercar" };
const char *const lam_nombre_forma[LF_N] = { "Rectángulo", "Rectángulo redondeado", "Elipse", "Triángulo", "Rombo", "Flecha", "Estrella", "Línea" };

double lam_cm(double cm)
{
	return cm * 72.0 / 2.54;
}

/* ---- el documento ---- */
lam_doc *lam_nuevo(int clase, double an, double al)
{
	lam_doc *d = calloc(1, sizeof *d);

	if (!d)
		return NULL;
	d->clase = clase;
	d->an = an;
	d->al = al;
	d->sig_id = 1;
	d->margen = clase == LAM_PUBLICA ? lam_cm(1.27) : 0;
	return d;
}

static void obj_suelta(lam_obj *o)
{
	free(o->texto);
	o->texto = NULL;
}

static void pag_suelta(lam_pag *p)
{
	int i;

	for (i = 0; i < p->n; i++)
		obj_suelta(&p->o[i]);
	free(p->o);
	free(p->notas);
	memset(p, 0, sizeof *p);
}

void lam_suelta(lam_doc *d)
{
	int i;

	if (!d)
		return;
	for (i = 0; i < d->np; i++)
		pag_suelta(&d->p[i]);
	free(d->p);
	for (i = 0; i < d->nimg; i++) {
		free(d->img[i].datos);
		free(d->img[i].px);
	}
	free(d->img);
	free(d);
}

int lam_pag_nueva(lam_doc *d, int pos)
{
	lam_pag *p;

	if (d->np == d->cabe) {
		int nc = d->cabe ? d->cabe * 2 : 16;
		lam_pag *np = realloc(d->p, nc * sizeof *np);

		if (!np)
			return -1;
		d->p = np;
		d->cabe = nc;
	}
	if (pos < 0 || pos > d->np)
		pos = d->np;
	memmove(d->p + pos + 1, d->p + pos, (d->np - pos) * sizeof *d->p);
	d->np++;
	p = &d->p[pos];
	memset(p, 0, sizeof *p);
	p->img_fondo = -1;
	if (d->clase == LAM_PRESENTA && d->tema >= 0 && d->tema < lam_n_temas) {
		const lam_tema *t = &lam_temas[d->tema];

		p->fondo = t->fondo;
		p->fondo2 = t->fondo2;
		p->degradado = t->degradado;
	} else {
		p->fondo = p->fondo2 = 0xFFFFFF;
	}
	return pos;
}

/* (auditoría 06/12/2026) lo que viene de un archivo, dentro de lo razonable:
 * al menos una diapositiva (un .HPRE sin ninguna tiraba el programa al
 * pintarla: D->p nulo); y las medidas, sin NaN ni infinitos ni valores
 * enormes (un borde de 100000 cm en un .ODP colgaba el pintado; 1e300 o «nan»
 * daban conversiones a int sin definir) */
static double acota(double v, double a, double b, double si_no)
{
	if (!isfinite(v))
		return si_no;
	return v < a ? a : v > b ? b : v;
}

void lam_sanea(lam_doc *d)
{
	int k, j;

	if (!d)
		return;
	d->an = acota(d->an, 10, 20000, 960);
	d->al = acota(d->al, 10, 20000, 540);
	if (!d->np)
		lam_pag_nueva(d, -1);
	for (k = 0; k < d->np; k++)
		for (j = 0; j < d->p[k].n; j++) {
			lam_obj *o = &d->p[k].o[j];

			o->x = acota(o->x, -20000, 20000, 0);
			o->y = acota(o->y, -20000, 20000, 0);
			if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
				/* (una línea va de un extremo al otro: su ancho y su
				 * alto pueden ser 0 o negativos) */
				o->an = acota(o->an, -20000, 20000, 100);
				o->al = acota(o->al, -20000, 20000, 0);
			} else {
				o->an = acota(o->an, 1, 20000, 100);
				o->al = acota(o->al, 1, 20000, 50);
			}
			o->grosor = acota(o->grosor, 0, 200, 0);
			o->tam = acota(o->tam, 1, 400, 18);
			o->interlinea = acota(o->interlinea, 0.5, 5, 1);
			o->margen = acota(o->margen, 0, 500, 0);
		}
}

void lam_pag_borra(lam_doc *d, int i)
{
	if (i < 0 || i >= d->np)
		return;
	pag_suelta(&d->p[i]);
	memmove(d->p + i, d->p + i + 1, (d->np - i - 1) * sizeof *d->p);
	d->np--;
}

void lam_pag_mueve(lam_doc *d, int de, int a)
{
	lam_pag t;

	if (de < 0 || de >= d->np || a < 0 || a >= d->np || de == a)
		return;
	t = d->p[de];
	if (de < a)
		memmove(d->p + de, d->p + de + 1, (a - de) * sizeof t);
	else
		memmove(d->p + a + 1, d->p + a, (de - a) * sizeof t);
	d->p[a] = t;
}

static char *dup(const char *s)
{
	return s ? strdup(s) : NULL;
}

int lam_pag_duplica(lam_doc *d, int i)
{
	int k, n;
	lam_pag *o, *p;

	if (i < 0 || i >= d->np)
		return -1;
	n = lam_pag_nueva(d, i + 1);
	if (n < 0)
		return -1;
	o = &d->p[i];
	p = &d->p[n];
	*p = *o;
	p->o = NULL;
	p->n = p->cabe = 0;
	p->notas = dup(o->notas);
	for (k = 0; k < o->n; k++) {
		lam_obj *q = lam_obj_nuevo(d, n, o->o[k].tipo);
		int id;

		if (!q)
			break;
		o = &d->p[i];
		id = q->id;
		*q = o->o[k];
		q->id = id;
		q->sigue = 0;	/* (las cadenas no se copian) */
		q->texto = dup(o->o[k].texto);
	}
	return n;
}

lam_obj *lam_obj_nuevo(lam_doc *d, int pag, int tipo)
{
	lam_pag *p;
	lam_obj *o;

	if (pag < 0 || pag >= d->np)
		return NULL;
	p = &d->p[pag];
	if (p->n == p->cabe) {
		int nc = p->cabe ? p->cabe * 2 : 8;
		lam_obj *no = realloc(p->o, nc * sizeof *no);

		if (!no)
			return NULL;
		p->o = no;
		p->cabe = nc;
	}
	o = &p->o[p->n++];
	memset(o, 0, sizeof *o);
	o->id = d->sig_id++;
	o->tipo = tipo;
	o->forma = LF_RECT;
	o->img = -1;
	o->x = d->an / 4;
	o->y = d->al / 4;
	o->an = d->an / 2;
	o->al = d->al / 4;
	copia(o->familia, FAM_SANS, sizeof o->familia);
	o->tam = d->clase == LAM_PRESENTA ? 24 : 12;
	o->color = 0x1A212B;
	o->interlinea = 1;
	o->margen = 7.2;
	o->columnas = 1;
	o->esc = 1;
	o->relleno = 0xFFFFFF;
	o->borde = 0x1A212B;
	if (tipo == LO_FORMA) {
		o->con_relleno = 1;
		o->relleno = 0x4F86D9;
		o->grosor = 1.5;
		o->borde = 0x1F4E96;
		o->color = 0xFFFFFF;
		o->alin = LA_CENTRO;
		o->valin = LV_MEDIO;
	}
	if (d->clase == LAM_PRESENTA && d->tema >= 0 && d->tema < lam_n_temas && tipo == LO_TEXTO) {
		const lam_tema *t = &lam_temas[d->tema];

		o->color = t->tinta_texto;
		copia(o->familia, t->fam_texto, sizeof o->familia);
	}
	return o;
}

void lam_obj_borra(lam_doc *d, int pag, int i)
{
	lam_pag *p;
	int k, j, id;

	if (pag < 0 || pag >= d->np)
		return;
	p = &d->p[pag];
	if (i < 0 || i >= p->n)
		return;
	id = p->o[i].id;
	obj_suelta(&p->o[i]);
	memmove(p->o + i, p->o + i + 1, (p->n - i - 1) * sizeof *p->o);
	p->n--;
	/* los que seguían en él, ya no */
	for (k = 0; k < d->np; k++)
		for (j = 0; j < d->p[k].n; j++)
			if (d->p[k].o[j].sigue == id)
				d->p[k].o[j].sigue = 0;
}

int lam_obj_orden(lam_pag *p, int i, int al_frente)
{
	lam_obj t;

	if (i < 0 || i >= p->n)
		return i;
	t = p->o[i];
	if (al_frente) {
		memmove(p->o + i, p->o + i + 1, (p->n - i - 1) * sizeof t);
		p->o[p->n - 1] = t;
		return p->n - 1;
	}
	memmove(p->o + 1, p->o, i * sizeof t);
	p->o[0] = t;
	return 0;
}

lam_obj *lam_obj_id(lam_doc *d, int id, int *pag)
{
	int k, j;

	if (id <= 0)
		return NULL;
	for (k = 0; k < d->np; k++)
		for (j = 0; j < d->p[k].n; j++)
			if (d->p[k].o[j].id == id) {
				if (pag)
					*pag = k;
				return &d->p[k].o[j];
			}
	return NULL;
}

void lam_obj_pon_texto(lam_obj *o, const char *t)
{
	char *n = dup(t ? t : "");

	if (!n)
		return;
	free(o->texto);
	o->texto = n;
}

int lam_img_mete(lam_doc *d, const u8 *datos, u32 n, const char *ext)
{
	int i, an, al;
	u32 *px;
	lam_img *m;

	for (i = 0; i < d->nimg; i++)
		if (d->img[i].n == n && !memcmp(d->img[i].datos, datos, n))
			return i;
	px = imagen_lee(datos, n, &an, &al);
	if (!px)
		return -1;
	if (d->nimg == d->cabe_img) {
		int nc = d->cabe_img ? d->cabe_img * 2 : 8;
		lam_img *ni = realloc(d->img, nc * sizeof *ni);

		if (!ni) {
			so_suelta(px);
			return -1;
		}
		d->img = ni;
		d->cabe_img = nc;
	}
	m = &d->img[d->nimg];
	memset(m, 0, sizeof *m);
	m->datos = malloc(n);
	if (!m->datos) {
		so_suelta(px);
		return -1;
	}
	memcpy(m->datos, datos, n);
	m->n = n;
	/* (imagen_lee pide con so_pide; aquí, a la memoria de siempre) */
	m->px = malloc((size_t)an * al * 4);
	if (!m->px) {
		free(m->datos);
		so_suelta(px);
		return -1;
	}
	memcpy(m->px, px, (size_t)an * al * 4);
	so_suelta(px);
	m->an = an;
	m->al = al;
	if (ext && *ext)
		copia(m->ext, ext, sizeof m->ext);
	else {
		int t = imagen_tipo(datos, n);

		copia(m->ext, t == IMAGEN_JPG ? "jpg" : t == IMAGEN_GIF ? "gif" : t == IMAGEN_BMP ? "bmp" : "png", sizeof m->ext);
	}
	return d->nimg++;
}

/* ---- los temas y las disposiciones ---- */
static void obj_tema(const lam_tema *t, lam_obj *o)
{
	if (o->papel == LR_ADORNO) {
		o->relleno = t->acento;
		return;
	}
	if (o->tipo != LO_TEXTO)
		return;
	if (o->papel == LR_TITULO) {
		o->color = t->tinta_titulo;
		copia(o->familia, t->fam_titulo, sizeof o->familia);
		o->negrita = t->titulo_negrita;
	} else if (o->papel == LR_CUERPO || o->papel == LR_SUBTITULO || o->papel == LR_LIBRE) {
		o->color = o->papel == LR_SUBTITULO ? t->acento : t->tinta_texto;
		copia(o->familia, t->fam_texto, sizeof o->familia);
	}
}

void lam_tema_pon(lam_doc *d, int tema)
{
	const lam_tema *t;
	int k, j;

	if (tema < 0 || tema >= lam_n_temas)
		return;
	d->tema = tema;
	t = &lam_temas[tema];
	for (k = 0; k < d->np; k++) {
		lam_pag *p = &d->p[k];

		p->fondo = t->fondo;
		p->fondo2 = t->fondo2;
		p->degradado = t->degradado;
		for (j = 0; j < p->n; j++)
			obj_tema(t, &p->o[j]);
	}
}

static lam_obj *cuadro(lam_doc *d, int pag, int papel, double x, double y, double an, double al, double tam, const char *texto)
{
	lam_obj *o = lam_obj_nuevo(d, pag, LO_TEXTO);

	if (!o)
		return NULL;
	o->papel = papel;
	o->x = x;
	o->y = y;
	o->an = an;
	o->al = al;
	o->tam = tam;
	o->ajusta = 1;
	lam_obj_pon_texto(o, texto);
	if (d->tema >= 0 && d->tema < lam_n_temas)
		obj_tema(&lam_temas[d->tema], o);
	return o;
}

void lam_disposicion(lam_doc *d, int pag, int disp, const char *titulo, const char *cuerpo)
{
	double W = d->an, H = d->al, m = W * 0.06;
	lam_obj *o;

	switch (disp) {
	case LD_TITULO:
		o = cuadro(d, pag, LR_TITULO, m, H * 0.30, W - 2 * m, H * 0.24, 48, titulo ? titulo : "");
		if (o) {
			o->alin = LA_CENTRO;
			o->valin = LV_ABAJO;
		}
		o = cuadro(d, pag, LR_SUBTITULO, m, H * 0.56, W - 2 * m, H * 0.16, 24, cuerpo ? cuerpo : "");
		if (o) {
			o->alin = LA_CENTRO;
			o->valin = LV_ARRIBA;
		}
		break;
	case LD_TITULO_CONTENIDO:
	case LD_DOS_COLUMNAS:
	case LD_SOLO_TITULO:
	case LD_IMAGEN_TEXTO:
		o = cuadro(d, pag, LR_TITULO, m, H * 0.06, W - 2 * m, H * 0.17, 36, titulo ? titulo : "");
		if (o)
			o->valin = LV_MEDIO;
		if (disp == LD_SOLO_TITULO)
			break;
		if (disp == LD_TITULO_CONTENIDO) {
			o = cuadro(d, pag, LR_CUERPO, m, H * 0.27, W - 2 * m, H * 0.64, 24, cuerpo ? cuerpo : "");
			if (o)
				o->vinetas = 1;
		} else if (disp == LD_DOS_COLUMNAS) {
			o = cuadro(d, pag, LR_CUERPO, m, H * 0.27, (W - 3 * m) / 2, H * 0.64, 22, cuerpo ? cuerpo : "");
			if (o)
				o->vinetas = 1;
			o = cuadro(d, pag, LR_CUERPO, m * 2 + (W - 3 * m) / 2, H * 0.27, (W - 3 * m) / 2, H * 0.64, 22, "");
			if (o)
				o->vinetas = 1;
		} else {
			o = cuadro(d, pag, LR_CUERPO, W * 0.55, H * 0.27, W * 0.45 - m, H * 0.64, 22, cuerpo ? cuerpo : "");
			if (o)
				o->vinetas = 1;
			o = lam_obj_nuevo(d, pag, LO_FORMA);
			if (o) {
				/* el hueco de la imagen: un marco que dice qué poner */
				o->x = m;
				o->y = H * 0.27;
				o->an = W * 0.55 - 2 * m;
				o->al = H * 0.64;
				o->con_relleno = 1;
				o->relleno = 0xE4E7EC;
				o->borde = 0x767F8C;
				o->grosor = 1;
				o->color = 0x3D4652;
				o->tam = 18;
				lam_obj_pon_texto(o, "Imagen: «Añadir» › «Imagen»");
			}
		}
		break;
	default:
		break;
	}
	/* la raya del acento debajo del título (los temas que la llevan) */
	if (d->tema >= 0 && d->tema < lam_n_temas && lam_temas[d->tema].raya && disp != LD_BLANCO && disp != LD_TITULO) {
		o = lam_obj_nuevo(d, pag, LO_FORMA);
		if (o) {
			o->x = m;
			o->y = H * 0.235;
			o->an = W * 0.12;
			o->al = 4;
			o->relleno = lam_temas[d->tema].acento;
			o->grosor = 0;
			o->papel = LR_ADORNO;
		}
	}
}

/* ---- el texto ---- */
int lam_cara(const lam_obj *o, int *falsas)
{
	int f = 0, c = letra_cara(o->familia[0] ? o->familia : FAM_SANS, o->negrita, o->cursiva, &f);

	if (falsas)
		*falsas = f;
	return c;
}

double lam_avance(int cara, double tam, u32 c)
{
	if (c == '\t')
		c = ' ';
	return letra_milesimas(cara, c) * tam / 1000.0;
}

static const char *vineta_de(int nivel)
{
	static const char *const v[] = { "\xe2\x80\xa2", "\xe2\x80\x93", "\xe2\x96\xaa", "\xc2\xbb" };

	return v[nivel & 3];
}

#define COL_HUECO 12.0

/* el maquetador: los renglones del texto src desde «desde» en la caja del
 * objeto, con la letra a «esc»; da dónde se acaba lo que cabe (en *fin) y
 * cuántos renglones (los guarda hasta «max» en ln, si no es NULL) */
static int maqueta(const lam_obj *o, const char *src, u32 desde, double esc, lam_linea *ln, int max, u32 *fin)
{
	int falsas, cara = lam_cara(o, &falsas);
	u32 n = src ? (u32)strlen(src) : 0, p = desde;
	double m = o->margen, bx = o->x + m, by = o->y + m, bw = o->an - 2 * m, bh = o->al - 2 * m;
	int cols = o->columnas > 1 ? o->columnas : 1, col = 0, cuantas = 0, primera_col = 0;
	double cw = (bw - COL_HUECO * (cols - 1)) / cols, y = 0;
	double inter = o->interlinea > 0.5 ? o->interlinea : 1;

	if (cw < 4)
		cw = 4;
	if (bh < 1)
		bh = 1;
	while (p < n || (p == n && p == desde && cuantas == 0)) {
		int ini_par = p == 0 || src[p - 1] == '\n', nivel = 0;
		double tam, sang, lh, ancho = 0, ancho_hasta_esp = 0;
		u32 q, corte = 0, fin_l;
		int hay_esp = 0;

		if (ini_par)
			while (p < n && src[p] == '\t' && nivel < 4) {
				nivel++;
				p++;
			}
		if (!ini_par) {
			/* (seguir un párrafo cortado: su nivel) */
			u32 k = p;

			while (k > 0 && src[k - 1] != '\n')
				k--;
			while (k < n && src[k] == '\t' && nivel < 4) {
				nivel++;
				k++;
			}
		}
		tam = o->tam * esc * (nivel ? (1.0 - 0.08 * nivel) : 1.0);
		sang = nivel * tam * 1.4 + (o->vinetas ? tam * 1.1 : 0);
		lh = tam * 1.22 * inter;
		/* ¿cabe el renglón? */
		if (y + lh > bh + 0.01 && (cuantas > primera_col || y > 0)) {
			if (col + 1 < cols) {
				col++;
				y = 0;
				primera_col = cuantas;
			} else
				break;
		}
		/* las palabras del renglón */
		q = p;
		while (q < n && src[q] != '\n') {
			u32 c;
			int k = utf8_lee((const u8 *)src + q, n - q, &c);
			double a = lam_avance(cara, tam, c);

			if (c == ' ') {
				ancho_hasta_esp = ancho;
				corte = q;
				hay_esp = 1;
			}
			if (ancho + a > cw - sang && q > p && c != ' ') {
				if (!hay_esp)
					corte = q;	/* (una palabra que no cabe: se parte) */
				break;
			}
			ancho += a;
			q += k;
		}
		if (q >= n || src[q] == '\n') {
			fin_l = q;
			corte = q;
			ancho_hasta_esp = ancho;
		} else {
			fin_l = corte;
			if (!hay_esp)
				ancho_hasta_esp = 0;
		}
		if (!hay_esp && fin_l == corte && corte > p && !(q >= n || src[q] == '\n')) {
			/* lo que mide lo partido */
			u32 k2 = p;

			ancho_hasta_esp = 0;
			while (k2 < corte) {
				u32 c;
				int k = utf8_lee((const u8 *)src + k2, n - k2, &c);

				ancho_hasta_esp += lam_avance(cara, tam, c);
				k2 += k;
			}
		}
		if (ln && cuantas < max) {
			lam_linea *L = &ln[cuantas];
			double libre = cw - sang - ancho_hasta_esp, cx = bx + col * (cw + COL_HUECO);
			int ultima = fin_l >= n || src[fin_l] == '\n';

			L->ini = p;
			L->fin = fin_l;
			L->ancho = ancho_hasta_esp;
			L->tam = tam;
			L->nivel = nivel;
			L->vineta = ini_par && o->vinetas && fin_l > p;
			L->hueco = 0;
			L->x = cx + sang;
			if (o->alin == LA_CENTRO)
				L->x += libre / 2;
			else if (o->alin == LA_DCHA)
				L->x += libre;
			else if (o->alin == LA_JUST && !ultima) {
				int esp = 0;
				u32 k;

				for (k = p; k < fin_l; k++)
					if (src[k] == ' ')
						esp++;
				if (esp)
					L->hueco = libre / esp;
			}
			L->y = by + y + tam * 0.95;
		}
		cuantas++;
		y += lh;
		/* lo siguiente: tras el espacio del corte o el salto */
		p = fin_l;
		if (p < n && (src[p] == ' ' || src[p] == '\n')) {
			int salto = src[p] == '\n';

			p++;
			if (salto)
				y += tam * 0.25;	/* (entre párrafos) */
			else
				while (p < n && src[p] == ' ')
					p++;
		}
		if (p >= n)
			break;
	}
	if (fin)
		*fin = p > n ? n : p;
	/* la alineación de arriba abajo (con una columna) */
	if (ln && cols == 1 && o->valin != LV_ARRIBA && cuantas > 0) {
		double sobra = bh - y, d;
		int k;

		if (sobra > 0) {
			d = o->valin == LV_MEDIO ? sobra / 2 : sobra;
			for (k = 0; k < cuantas && k < max; k++)
				ln[k].y += d;
		}
	}
	return cuantas;
}

static int con_texto(const lam_obj *o)
{
	return o->tipo == LO_TEXTO || (o->tipo == LO_FORMA && o->texto && o->texto[0]);
}

void lam_reparte(lam_doc *d)
{
	int k, j;

	/* primero: nadie es cola */
	for (k = 0; k < d->np; k++)
		for (j = 0; j < d->p[k].n; j++) {
			lam_obj *o = &d->p[k].o[j];

			o->es_cola = 0;
			o->src = o->texto ? o->texto : "";
			o->vi = 0;
			o->vf = (u32)strlen(o->src);
			o->desborda = 0;
			o->esc = 1;
		}
	for (k = 0; k < d->np; k++)
		for (j = 0; j < d->p[k].n; j++) {
			lam_obj *s = lam_obj_id(d, d->p[k].o[j].sigue, NULL);

			if (s && s != &d->p[k].o[j] && s->tipo == LO_TEXTO)
				s->es_cola = 1;
		}
	for (k = 0; k < d->np; k++)
		for (j = 0; j < d->p[k].n; j++) {
			lam_obj *o = &d->p[k].o[j], *m;
			const char *src;
			u32 pos = 0, n, fin = 0;
			int vueltas = 0;
			double esc = 1;

			if (!con_texto(o) || o->es_cola)
				continue;
			src = o->texto ? o->texto : "";
			n = (u32)strlen(src);
			if (o->ajusta && !o->sigue) {
				/* encoger hasta que quepa (hasta la mitad) */
				for (esc = 1; esc > 0.5; esc -= 0.05) {
					maqueta(o, src, 0, esc, NULL, 0, &fin);
					if (fin >= n)
						break;
				}
			}
			m = o;
			while (m && vueltas++ < 200) {
				m->src = src;
				m->vi = pos;
				m->esc = esc;
				maqueta(m, src, pos, esc, NULL, 0, &fin);
				m->vf = fin;
				pos = fin;
				if (pos >= n) {
					/* lo que sigue de la cadena, vacío */
					lam_obj *r = lam_obj_id(d, m->sigue, NULL);

					while (r && r != o && vueltas++ < 200) {
						r->src = src;
						r->vi = r->vf = n;
						r = lam_obj_id(d, r->sigue, NULL);
					}
					break;
				}
				{
					lam_obj *s = lam_obj_id(d, m->sigue, NULL);

					if (!s || s == o || s->tipo != LO_TEXTO) {
						m->desborda = 1;
						break;
					}
					m = s;
				}
			}
		}
}

int lam_lineas(const lam_obj *o, lam_linea *ln, int max)
{
	const char *src = o->src ? o->src : o->texto ? o->texto : "";
	u32 fin;
	int n;

	if (o->vi >= o->vf && o->vi > 0)
		return 0;
	n = maqueta(o, src, o->vi, o->esc > 0 ? o->esc : 1, ln, max, &fin);
	/* (lo que se ve: hasta vf) */
	while (n > 0 && n <= max && ln[n - 1].ini >= o->vf && o->vf < (u32)strlen(src))
		n--;
	return n < max ? n : max;
}

/* ---- las formas ---- */
static int forma_puntos(int forma, double x, double y, double an, double al, double *xy, int max)
{
	int n = 0, i;

#define P(a, b) do { if (n < max) { xy[2 * n] = (a); xy[2 * n + 1] = (b); n++; } } while (0)
	switch (forma) {
	case LF_ELIPSE:
		for (i = 0; i < 72; i++) {
			double t = i * 2 * M_PI / 72;

			P(x + an / 2 + an / 2 * cos(t), y + al / 2 + al / 2 * sin(t));
		}
		break;
	case LF_REDONDO: {
		double r = (an < al ? an : al) * 0.16;
		static const double cx[4] = { 1, 1, 0, 0 }, cy[4] = { 0, 1, 1, 0 };
		int c;

		for (c = 0; c < 4; c++) {
			double ox = cx[c] ? x + an - r : x + r, oy = cy[c] ? y + al - r : y + r;

			for (i = 0; i <= 8; i++) {
				double t = (c * 90 + 270 + i * 90.0 / 8) * M_PI / 180;

				P(ox + r * cos(t), oy + r * sin(t));
			}
		}
		break;
	}
	case LF_TRIANGULO:
		P(x + an / 2, y);
		P(x + an, y + al);
		P(x, y + al);
		break;
	case LF_ROMBO:
		P(x + an / 2, y);
		P(x + an, y + al / 2);
		P(x + an / 2, y + al);
		P(x, y + al / 2);
		break;
	case LF_FLECHA:
		P(x, y + al * 0.3);
		P(x + an * 0.62, y + al * 0.3);
		P(x + an * 0.62, y);
		P(x + an, y + al / 2);
		P(x + an * 0.62, y + al);
		P(x + an * 0.62, y + al * 0.7);
		P(x, y + al * 0.7);
		break;
	case LF_ESTRELLA:
		for (i = 0; i < 10; i++) {
			double t = (-90 + i * 36) * M_PI / 180, r = (i & 1) ? 0.4 : 1;

			P(x + an / 2 + an / 2 * r * cos(t), y + al / 2 + al / 2 * r * sin(t));
		}
		break;
	default:
		P(x, y);
		P(x + an, y);
		P(x + an, y + al);
		P(x, y + al);
		break;
	}
#undef P
	return n;
}

/* ---- pintar ---- */
/* la imagen a escala con buena calidad (la media de los puntos al
 * achicar; al agrandar, el más cercano suavizado): la última medida pedida
 * de cada imagen se guarda */
typedef struct {
	const u32 *de;
	int an, al;
	u32 *px;
} img_cache;
static img_cache cache[32];

static const u32 *a_escala(const lam_img *m, int dan, int dal)
{
	img_cache *c = NULL;
	int i, x, y;
	u32 *px;

	if (dan <= 0 || dal <= 0 || (i64)dan * dal > 40000000)
		return NULL;
	if (dan >= m->an && dal >= m->al)
		return NULL;	/* (agrandar: lz_imagen) */
	for (i = 0; i < 32; i++)
		if (cache[i].de == m->px && cache[i].an == dan && cache[i].al == dal)
			return cache[i].px;
	for (i = 0; i < 32 && !c; i++)
		if (!cache[i].de)
			c = &cache[i];
	if (!c) {
		static int turno;

		c = &cache[turno++ & 31];
		free(c->px);
	}
	px = malloc((size_t)dan * dal * 4);
	if (!px) {
		c->de = NULL;
		return NULL;
	}
	for (y = 0; y < dal; y++) {
		int y0 = (int)((i64)y * m->al / dal), y1 = (int)((i64)(y + 1) * m->al / dal);

		if (y1 <= y0)
			y1 = y0 + 1;
		for (x = 0; x < dan; x++) {
			int x0 = (int)((i64)x * m->an / dan), x1 = (int)((i64)(x + 1) * m->an / dan), a, b;
			u32 sa = 0, sr = 0, sg = 0, sb = 0, cu = 0;

			if (x1 <= x0)
				x1 = x0 + 1;
			for (b = y0; b < y1 && b < m->al; b++)
				for (a = x0; a < x1 && a < m->an; a++) {
					u32 p = m->px[(size_t)b * m->an + a], al8 = p >> 24;

					sa += al8;
					sr += ((p >> 16) & 255) * al8;
					sg += ((p >> 8) & 255) * al8;
					sb += (p & 255) * al8;
					cu++;
				}
			if (!cu)
				cu = 1;
			px[(size_t)y * dan + x] = sa ? ((sa / cu) << 24) | ((sr / sa) << 16) | ((sg / sa) << 8) | (sb / sa) : 0;
		}
	}
	c->de = m->px;
	c->an = dan;
	c->al = dal;
	c->px = px;
	return px;
}

static void pinta_img(const lam_doc *d, int img, lienzo *l, int x, int y, int an, int al)
{
	const lam_img *m;
	const u32 *e;

	if (img < 0 || img >= d->nimg)
		return;
	m = &d->img[img];
	e = a_escala(m, an, al);
	if (e)
		lz_imagen(l, e, an, al, x, y, an, al, 1);
	else
		lz_imagen(l, m->px, m->an, m->al, x, y, an, al, 1);
}

static void pinta_texto(const lam_obj *o, lienzo *l, int x0, int y0, double esc)
{
	lam_linea ln[400];
	int n = lam_lineas(o, ln, 400), i, falsas, cara = lam_cara(o, &falsas);
	const char *src = o->src ? o->src : o->texto ? o->texto : "";

	for (i = 0; i < n; i++) {
		lam_linea *L = &ln[i];
		double x = L->x;
		u32 p = L->ini;
		int tam4 = (int)(L->tam * esc * 4 + 0.5), yb = y0 + (int)(L->y * esc + 0.5);

		if (tam4 < 2)
			continue;
		if (L->vineta) {
			const char *v = vineta_de(L->nivel);
			u32 c;

			utf8_lee((const u8 *)v, (u32)strlen(v), &c);
			lz_letra(l, cara, tam4, falsas, (int)((x0 + (x - L->tam * 1.1) * esc) * 4), yb, c, o->color);
		}
		while (p < L->fin) {
			u32 c;
			int k = utf8_lee((const u8 *)src + p, L->fin - p, &c);

			lz_letra(l, cara, tam4, falsas, (int)((x0 + x * esc) * 4), yb, c == '\t' ? ' ' : c, o->color);
			x += lam_avance(cara, L->tam, c) + (c == ' ' ? L->hueco : 0);
			p += k;
		}
		if (o->subrayado && L->fin > L->ini) {
			int g = (int)(L->tam * esc * 0.06 + 0.5);

			lz_rect(l, x0 + (int)(L->x * esc), yb + (int)(L->tam * esc * 0.12 + 0.5), (int)((x - L->x) * esc), g < 1 ? 1 : g, o->color);
		}
	}
}

void lam_pinta_obj(const lam_doc *d, const lam_obj *o, lienzo *l, int x0, int y0, double esc, int opc)
{
	int x = x0 + (int)floor(o->x * esc + 0.5), y = y0 + (int)floor(o->y * esc + 0.5);
	int an = (int)floor((o->x + o->an) * esc + 0.5) - (int)floor(o->x * esc + 0.5);
	int al = (int)floor((o->y + o->al) * esc + 0.5) - (int)floor(o->y * esc + 0.5);
	double xy[200];
	int xyi[200], n, i, g;

	if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
		g = (int)(o->grosor * esc * 16);
		lz_linea(l, x * 16, y * 16, (x + an) * 16, (y + al) * 16, g < 16 ? 16 : g, o->borde);
		return;
	}
	if (o->tipo == LO_IMAGEN) {
		pinta_img(d, o->img, l, x, y, an, al);
		if (o->img < 0 || o->img >= d->nimg) {
			lz_rect(l, x, y, an, al, 0xE4E7EC);
			lz_marco(l, x, y, an, al, 0x767F8C);
		}
	} else if (o->con_relleno || o->grosor > 0) {
		int forma = o->forma;

		if (o->con_relleno && (forma == LF_RECT))
			lz_rect(l, x, y, an, al, o->relleno);
		n = forma_puntos(forma, o->x, o->y, o->an, o->al, xy, 100);
		for (i = 0; i < n; i++) {
			xyi[2 * i] = (int)((x0 + xy[2 * i] * esc) * 16);
			xyi[2 * i + 1] = (int)((y0 + xy[2 * i + 1] * esc) * 16);
		}
		if (o->con_relleno && forma != LF_RECT)
			lz_poligono(l, xyi, n, o->relleno);
		if (o->grosor > 0) {
			g = (int)(o->grosor * esc * 16);
			if (g < 16)
				g = 16;
			for (i = 0; i < n; i++) {
				int j = (i + 1) % n;

				lz_linea(l, xyi[2 * i], xyi[2 * i + 1], xyi[2 * j], xyi[2 * j + 1], g, o->borde);
				/* (las esquinas, redondas) */
				lz_circulo(l, xyi[2 * i], xyi[2 * i + 1], g / 2, o->borde);
			}
		}
	}
	if (o->tipo == LO_IMAGEN && o->grosor > 0) {
		g = (int)(o->grosor * esc + 0.5);
		lz_marco_grueso(l, x, y, an, al, g < 1 ? 1 : g, o->borde);
	}
	if (con_texto(o))
		pinta_texto(o, l, x0, y0, esc);
	if ((opc & LP_MARCOS) && o->tipo == LO_TEXTO && o->papel != LR_LIBRE && !o->es_cola && (!o->texto || !o->texto[0])) {
		/* un cuadro de la disposición, vacío: lo que va en él, en gris (solo al editar) */
		lam_obj t = *o;

		t.texto = o->papel == LR_TITULO ? "Haga doble clic para escribir el título" : o->papel == LR_SUBTITULO ? "Haga doble clic para el subtítulo" : "Haga doble clic para escribir el texto";
		t.src = t.texto;
		t.vi = 0;
		t.vf = (u32)strlen(t.texto);
		t.vinetas = 0;
		t.cursiva = 1;
		t.esc = 1;
		if (t.tam > 28)
			t.tam = 28;
		t.color = ui_mezcla(o->color, 0x808080, 140);
		pinta_texto(&t, l, x0, y0, esc);
	}
	if (opc & LP_MARCOS) {
		if (o->tipo == LO_TEXTO && !o->con_relleno && o->grosor <= 0) {
			lz_punteada_h(l, x, y, an, 0x9AA4B2);
			lz_punteada_h(l, x, y + al - 1, an, 0x9AA4B2);
			lz_punteada_v(l, x, y, al, 0x9AA4B2);
			lz_punteada_v(l, x + an - 1, y, al, 0x9AA4B2);
		}
		if (o->desborda) {
			/* lo que no cabe: un cuadrito con «+» abajo a la derecha (una forma, no solo un color) */
			int t = 14;

			lz_rect(l, x + an - t - 2, y + al - t - 2, t, t, 0xFFFFFF);
			lz_marco_grueso(l, x + an - t - 2, y + al - t - 2, t, t, 2, 0xC8102E);
			lz_rect(l, x + an - t + 1, y + al - 2 - t / 2 - 1, t - 6, 2, 0xC8102E);
			lz_rect(l, x + an - 2 - t / 2 - 1, y + al - t + 1, 2, t - 6, 0xC8102E);
		}
		if (o->sigue) {
			/* sigue en otro marco: «▸» abajo a la derecha */
			int t = 12, k;

			for (k = 0; k < t / 2; k++)
				lz_raya_v(l, x + an - t + k, y + al - t + k / 2 - 2, t - k, 0x1F5FC4);
		}
	}
}

void lam_pinta(const lam_doc *d, int pag, lienzo *l, int x0, int y0, double esc, int opc)
{
	const lam_pag *p;
	int an = (int)(d->an * esc + 0.5), al = (int)(d->al * esc + 0.5), i;
	int rx0 = l->rx0, ry0 = l->ry0, rx1 = l->rx1, ry1 = l->ry1;

	if (pag < 0 || pag >= d->np)
		return;
	p = &d->p[pag];
	/* (solo dentro de la página) */
	{
		int ax = x0 > rx0 ? x0 : rx0, ay = y0 > ry0 ? y0 : ry0;
		int bx = x0 + an < rx1 ? x0 + an : rx1, by = y0 + al < ry1 ? y0 + al : ry1;

		if (bx <= ax || by <= ay)
			return;
		l->rx0 = ax;
		l->ry0 = ay;
		l->rx1 = bx;
		l->ry1 = by;
	}
	if (!(opc & LP_SIN_FONDO)) {
		if (p->degradado)
			lz_degradado(l, x0, y0, an, al, p->fondo, p->fondo2);
		else
			lz_rect(l, x0, y0, an, al, p->fondo);
		if (p->img_fondo >= 0)
			pinta_img(d, p->img_fondo, l, x0, y0, an, al);
	}
	if (opc & LP_GUIAS) {
		if (d->margen > 0) {
			int m = (int)(d->margen * esc + 0.5);

			lz_punteada_h(l, x0 + m, y0 + m, an - 2 * m, 0x1F5FC4);
			lz_punteada_h(l, x0 + m, y0 + al - m, an - 2 * m, 0x1F5FC4);
			lz_punteada_v(l, x0 + m, y0 + m, al - 2 * m, 0x1F5FC4);
			lz_punteada_v(l, x0 + an - m, y0 + m, al - 2 * m, 0x1F5FC4);
		}
		for (i = 0; i < d->pliegues; i++) {
			/* los pliegues: una raya de trazos largos (otra forma que las guías) */
			int px = x0 + (int)(d->an * (i + 1) / (d->pliegues + 1) * esc + 0.5), yy;

			for (yy = 0; yy < al; yy += 14)
				lz_raya_v(l, px, y0 + yy, 8 < al - yy ? 8 : al - yy, 0x8B5CF6);
		}
		for (i = 0; i < d->ngx; i++)
			lz_punteada_v(l, x0 + (int)(d->guia_x[i] * esc + 0.5), y0, al, 0x0E9F6E);
		for (i = 0; i < d->ngy; i++)
			lz_punteada_h(l, x0, y0 + (int)(d->guia_y[i] * esc + 0.5), an, 0x0E9F6E);
	}
	for (i = 0; i < p->n; i++)
		lam_pinta_obj(d, &p->o[i], l, x0, y0, esc, opc);
	l->rx0 = rx0;
	l->ry0 = ry0;
	l->rx1 = rx1;
	l->ry1 = ry1;
}

/* ---- el PDF ---- */
static void pdf_texto_obj(pdfsal *s, const lam_obj *o, double ox, double oy, double esc)
{
	lam_linea ln[400];
	int n = lam_lineas(o, ln, 400), i, falsas, cara = lam_cara(o, &falsas);
	const char *src = o->src ? o->src : o->texto ? o->texto : "";
	u32 t[512];
	double xs[512];

	for (i = 0; i < n; i++) {
		lam_linea *L = &ln[i];
		double x = L->x;
		u32 p = L->ini, k = 0;

		if (L->vineta) {
			const char *v = vineta_de(L->nivel);
			u32 c;
			double vx = ox + (x - L->tam * 1.1) * esc;

			utf8_lee((const u8 *)v, (u32)strlen(v), &c);
			pdf_texto(s, cara, falsas, L->tam * esc, o->color, &c, 1, &vx, oy + L->y * esc);
		}
		while (p < L->fin) {
			u32 c;
			int b = utf8_lee((const u8 *)src + p, L->fin - p, &c);

			if (c == '\t')
				c = ' ';
			if (k < 512) {
				t[k] = c;
				xs[k] = ox + x * esc;
				k++;
			}
			x += lam_avance(cara, L->tam, c) + (c == ' ' ? L->hueco : 0);
			p += b;
		}
		if (k)
			pdf_texto(s, cara, falsas, L->tam * esc, o->color, t, k, xs, oy + L->y * esc);
		if (o->subrayado && k)
			pdf_rect(s, ox + L->x * esc, oy + (L->y + L->tam * 0.12) * esc, (x - L->x) * esc, L->tam * 0.06 * esc, o->color);
	}
}

static void pdf_obj(pdfsal *s, const lam_doc *d, const lam_obj *o, double ox, double oy, double esc, int *imgs)
{
	double xy[200];
	int n, i;

	if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
		pdf_raya(s, ox + o->x * esc, oy + o->y * esc, ox + (o->x + o->an) * esc, oy + (o->y + o->al) * esc, o->grosor * esc, o->borde);
		return;
	}
	if (o->tipo == LO_IMAGEN) {
		if (o->img >= 0 && o->img < d->nimg) {
			if (imgs[o->img] < -1)
				imgs[o->img] = pdf_imagen(s, d->img[o->img].datos, d->img[o->img].n);
			if (imgs[o->img] >= 0)
				pdf_pon_imagen(s, imgs[o->img], ox + o->x * esc, oy + o->y * esc, o->an * esc, o->al * esc);
		}
		if (o->grosor > 0) {
			double g = o->grosor * esc, x = ox + o->x * esc, y = oy + o->y * esc, a = o->an * esc, b = o->al * esc;

			pdf_rect(s, x, y, a, g, o->borde);
			pdf_rect(s, x, y + b - g, a, g, o->borde);
			pdf_rect(s, x, y, g, b, o->borde);
			pdf_rect(s, x + a - g, y, g, b, o->borde);
		}
	} else if (o->con_relleno || o->grosor > 0) {
		n = forma_puntos(o->forma, o->x, o->y, o->an, o->al, xy, 100);
		for (i = 0; i < n; i++) {
			xy[2 * i] = ox + xy[2 * i] * esc;
			xy[2 * i + 1] = oy + xy[2 * i + 1] * esc;
		}
		if (o->con_relleno)
			pdf_poligono(s, xy, n, o->relleno);
		if (o->grosor > 0)
			for (i = 0; i < n; i++) {
				int j = (i + 1) % n;

				pdf_raya(s, xy[2 * i], xy[2 * i + 1], xy[2 * j], xy[2 * j + 1], o->grosor * esc, o->borde);
			}
	}
	if (con_texto(o))
		pdf_texto_obj(s, o, ox, oy, esc);
}

static void pdf_fondo(pdfsal *s, const lam_doc *d, const lam_pag *p, double ox, double oy, double esc, int *imgs)
{
	double an = d->an * esc, al = d->al * esc;

	if (p->degradado) {
		int k, pasos = 64;

		for (k = 0; k < pasos; k++) {
			u32 a = p->fondo, b = p->fondo2;
			int t = k * 255 / (pasos - 1);
			u32 c = (((((a >> 16) & 255) * (255 - t) + ((b >> 16) & 255) * t) / 255) << 16) |
				(((((a >> 8) & 255) * (255 - t) + ((b >> 8) & 255) * t) / 255) << 8) |
				(((a & 255) * (255 - t) + (b & 255) * t) / 255);

			pdf_rect(s, ox, oy + al * k / pasos, an, al / pasos + 0.6, c);
		}
	} else if (p->fondo != 0xFFFFFF)
		pdf_rect(s, ox, oy, an, al, p->fondo);
	if (p->img_fondo >= 0 && p->img_fondo < d->nimg) {
		if (imgs[p->img_fondo] < -1)
			imgs[p->img_fondo] = pdf_imagen(s, d->img[p->img_fondo].datos, d->img[p->img_fondo].n);
		if (imgs[p->img_fondo] >= 0)
			pdf_pon_imagen(s, imgs[p->img_fondo], ox, oy, an, al);
	}
}

int *lam_pdf_imgs(const lam_doc *d)
{
	int i, *imgs = malloc(sizeof(int) * (d->nimg + 1));

	if (imgs)
		for (i = 0; i < d->nimg; i++)
			imgs[i] = -2;
	return imgs;
}

void lam_pdf_en(const lam_doc *d, pdfsal *s, int pag, double ox, double oy, double esc, int *imgs)
{
	const lam_pag *p;
	int i;

	if (pag < 0 || pag >= d->np)
		return;
	p = &d->p[pag];
	pdf_guarda(s);
	pdf_recorta_rect(s, ox, oy, d->an * esc, d->al * esc);
	pdf_fondo(s, d, p, ox, oy, esc, imgs);
	for (i = 0; i < p->n; i++)
		pdf_obj(s, d, &p->o[i], ox, oy, esc, imgs);
	pdf_restaura(s);
}

int lam_pdf(const lam_doc *d, pdfsal *s, int a, int b, int notas)
{
	int k, i, npdf, *imgs = malloc(sizeof(int) * (d->nimg + 1));

	if (!imgs)
		return -1;
	for (i = 0; i < d->nimg; i++)
		imgs[i] = -2;
	if (b < 0 || b >= d->np)
		b = d->np - 1;
	if (a < 0)
		a = 0;
	pdf_datos(s, d->titulo[0] ? d->titulo : NULL, d->autor[0] ? d->autor : NULL, NULL);
	for (k = a; k <= b; k++) {
		const lam_pag *p = &d->p[k];

		if (notas) {
			/* A4 de pie: la diapositiva arriba, con su marco; las notas debajo */
			double W = 595.3, H = 841.9, m = 56, esc = (W - 2 * m) / d->an;
			lam_obj no;

			pdf_pagina(s, W, H);
			pdf_fondo(s, d, p, m, m, esc, imgs);
			for (i = 0; i < p->n; i++)
				pdf_obj(s, d, &p->o[i], m, m, esc, imgs);
			pdf_rect(s, m, m, W - 2 * m, 0.7, 0x767F8C);
			pdf_rect(s, m, m + d->al * esc, W - 2 * m, 0.7, 0x767F8C);
			pdf_rect(s, m, m, 0.7, d->al * esc, 0x767F8C);
			pdf_rect(s, W - m, m, 0.7, d->al * esc, 0x767F8C);
			memset(&no, 0, sizeof no);
			no.tipo = LO_TEXTO;
			no.x = m;
			no.y = m + d->al * esc + 24;
			no.an = W - 2 * m;
			no.al = H - no.y - m;
			copia(no.familia, FAM_SANS, sizeof no.familia);
			no.tam = 12;
			no.color = 0x1A212B;
			no.interlinea = 1.15;
			no.texto = p->notas && p->notas[0] ? p->notas : "(sin notas)";
			no.src = no.texto;
			no.vf = (u32)strlen(no.texto);
			no.esc = 1;
			{
				char pie[64];
				u32 tt[64];
				double xs[64], x = m;
				int nn = 0, cara = letra_cara(FAM_SANS, 0, 0, NULL);
				const char *q;

				snprintf(pie, sizeof pie, "Diapositiva %d de %d", k + 1, d->np);
				for (q = pie; *q && nn < 64;) {
					u32 c;

					q += utf8_lee((const u8 *)q, (u32)strlen(q), &c);
					tt[nn] = c;
					xs[nn++] = x;
					x += lam_avance(cara, 9, c);
				}
				pdf_texto(s, cara, 0, 9, 0x5D6876, tt, nn, xs, H - m / 2);
			}
			pdf_texto_obj(s, &no, 0, 0, 1);
			continue;
		}
		if (p->oculta && d->clase == LAM_PRESENTA)
			continue;
		npdf = pdf_pagina(s, d->an, d->al);
		pdf_fondo(s, d, p, 0, 0, 1, imgs);
		for (i = 0; i < p->n; i++)
			pdf_obj(s, d, &p->o[i], 0, 0, 1, imgs);
		if (d->clase == LAM_PRESENTA) {
			/* un marcador por diapositiva, con su título */
			char t[120] = "";
			int j;

			for (j = 0; j < p->n; j++)
				if (p->o[j].papel == LR_TITULO && p->o[j].texto && p->o[j].texto[0]) {
					const char *x = p->o[j].texto;
					u32 q = 0;

					while (x[q] && x[q] != '\n' && q < sizeof t - 1) {
						t[q] = x[q];
						q++;
					}
					t[q] = 0;
					break;
				}
			if (!t[0])
				snprintf(t, sizeof t, "Diapositiva %d", k + 1);
			pdf_marcador(s, t, 1, npdf, 0);
		}
	}
	free(imgs);
	return 0;
}
