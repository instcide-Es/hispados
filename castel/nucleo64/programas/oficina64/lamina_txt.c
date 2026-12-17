/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina_txt.c - las láminas en su formato
 * propio (.HPRE de Presentaciones, .HPUB de Publicaciones): un ZIP con
 * «lamina.txt» (una orden por línea: «clave valor», los textos con «\n»,
 * «\t» y «\\») y las imágenes tal cual llegaron (imagenes/N.ext). Las
 * fotos de deshacer son solo lamina.txt (las imágenes siguen en el almacén).
 * Se lee sin fiarse: con topes y sin dar nada por supuesto. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lamina.h"
#include "zip.h"
#include "imagen.h"

#define FIRMA "HISPA-LAMINA 1"

static void esc_txt(bufer *b, const char *s)
{
	for (; s && *s; s++) {
		if (*s == '\\')
			buf_txt(b, "\\\\");
		else if (*s == '\n')
			buf_txt(b, "\\n");
		else if (*s == '\t')
			buf_txt(b, "\\t");
		else if (*s != '\r')
			buf_c(b, (u8)*s);
	}
}

static void num(bufer *b, double v)
{
	char t[40];

	snprintf(t, sizeof t, " %.3f", v);
	/* (sin los ceros de sobra) */
	{
		char *p = t + strlen(t) - 1;

		while (*p == '0')
			*p-- = 0;
		if (*p == '.')
			*p = 0;
	}
	buf_txt(b, t);
}

static void color(bufer *b, u32 c)
{
	buf_fmt(b, " #%02X%02X%02X", (c >> 16) & 255, (c >> 8) & 255, c & 255);
}

static void texto_doc(const lam_doc *d, bufer *b)
{
	int k, j;

	buf_txt(b, FIRMA "\n");
	buf_fmt(b, "clase %d\nmedida", d->clase);
	num(b, d->an);
	num(b, d->al);
	buf_fmt(b, "\ntema %d\ntitulo ", d->tema);
	esc_txt(b, d->titulo);
	buf_txt(b, "\nautor ");
	esc_txt(b, d->autor);
	buf_txt(b, "\nmargen");
	num(b, d->margen);
	buf_fmt(b, "\npliegues %d\nporhoja %d\nsigid %d\n", d->pliegues, d->por_hoja, d->sig_id);
	for (k = 0; k < d->ngx; k++) {
		buf_txt(b, "guiax");
		num(b, d->guia_x[k]);
		buf_c(b, '\n');
	}
	for (k = 0; k < d->ngy; k++) {
		buf_txt(b, "guiay");
		num(b, d->guia_y[k]);
		buf_c(b, '\n');
	}
	for (k = 0; k < d->nimg; k++)
		buf_fmt(b, "imagen %d %s\n", k, d->img[k].ext);
	for (k = 0; k < d->np; k++) {
		const lam_pag *p = &d->p[k];

		buf_txt(b, "pagina\nfondo");
		color(b, p->fondo);
		color(b, p->fondo2);
		buf_fmt(b, " %d\nimgfondo %d\ntrans %d\noculta %d\nnotas ", p->degradado, p->img_fondo, p->transicion, p->oculta);
		esc_txt(b, p->notas);
		buf_c(b, '\n');
		for (j = 0; j < p->n; j++) {
			const lam_obj *o = &p->o[j];

			buf_fmt(b, "objeto %d %d\nforma %d\npapel %d\ncaja", o->id, o->tipo, o->forma, o->papel);
			num(b, o->x);
			num(b, o->y);
			num(b, o->an);
			num(b, o->al);
			buf_fmt(b, "\nrelleno %d", o->con_relleno);
			color(b, o->relleno);
			buf_txt(b, "\nborde");
			num(b, o->grosor);
			color(b, o->borde);
			buf_txt(b, "\nletra ");
			esc_txt(b, o->familia);
			buf_txt(b, "\ntam");
			num(b, o->tam);
			buf_fmt(b, "\nestilo %d %d %d\ncolor", o->negrita, o->cursiva, o->subrayado);
			color(b, o->color);
			buf_fmt(b, "\nalin %d %d\nvinetas %d\najusta %d\ninterlinea", o->alin, o->valin, o->vinetas, o->ajusta);
			num(b, o->interlinea);
			buf_txt(b, "\nmargenint");
			num(b, o->margen);
			buf_fmt(b, "\ncolumnas %d\nimg %d\nsigue %d\ntexto ", o->columnas, o->img, o->sigue);
			esc_txt(b, o->texto);
			buf_txt(b, "\nfin\n");
		}
	}
}

int lam_escribe(const lam_doc *d, bufer *b, int foto)
{
	bufer t = { 0 };
	zip_escritor *z;
	int k;

	texto_doc(d, &t);
	if (t.mal) {
		buf_suelta(&t);
		return -1;
	}
	if (foto) {
		buf_pon(b, t.d, t.n);
		buf_suelta(&t);
		return b->mal ? -1 : 0;
	}
	z = zip_nuevo();
	if (!z) {
		buf_suelta(&t);
		return -1;
	}
	zip_mete(z, "mimetype", d->clase == LAM_PRESENTA ? "application/x-hispa-presentacion" : "application/x-hispa-publicacion",
		 d->clase == LAM_PRESENTA ? 32 : 31, 1);
	zip_mete(z, "lamina.txt", t.d, t.n, 0);
	buf_suelta(&t);
	for (k = 0; k < d->nimg; k++) {
		char n[64];

		snprintf(n, sizeof n, "imagenes/%d.%s", k, d->img[k].ext);
		/* (las imágenes ya van comprimidas: tal cual) */
		zip_mete(z, n, d->img[k].datos, d->img[k].n, 1);
	}
	return zip_acaba(z, b);
}

/* ---- leer ---- */
static void desesc(char *s)
{
	char *d = s;

	for (; *s; s++) {
		if (*s == '\\' && s[1]) {
			s++;
			*d++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : *s;
		} else
			*d++ = *s;
	}
	*d = 0;
}

/* «#RRGGBB» (con espacios delante); en *fin, lo de después */
static u32 o64c(char *s, char **fin)
{
	u32 v = 0;
	int i;

	while (*s == ' ')
		s++;
	if (*s == '#')
		s++;
	for (i = 0; i < 6 && *s; i++, s++) {
		char c = *s;

		v = v << 4 | (u32)(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
	}
	if (fin)
		*fin = s;
	return v;
}

static double lim(double v, double a, double b)
{
	return v != v ? a : v < a ? a : v > b ? b : v;
}

/* lee lamina.txt en d (que ya tiene sus imágenes si es una foto); 0 si va bien */
static int lee_txt(lam_doc *d, char *t, int *n_img_dichas, char ext_img[][8], int max_img, const char **error)
{
	char *lin = t, *sig;
	lam_pag *p = NULL;
	lam_obj *o = NULL;
	int pag = -1;

	if (strncmp(t, FIRMA, strlen(FIRMA))) {
		*error = "no es un documento de Presentaciones ni de Publicaciones";
		return -1;
	}
	for (; lin && *lin; lin = sig) {
		char *v;

		sig = strchr(lin, '\n');
		if (sig)
			*sig++ = 0;
		v = strchr(lin, ' ');
		if (v)
			*v++ = 0;
		else
			v = lin + strlen(lin);
		if (!strcmp(lin, "clase"))
			d->clase = atoi(v) == LAM_PUBLICA ? LAM_PUBLICA : LAM_PRESENTA;
		else if (!strcmp(lin, "medida")) {
			char *e;

			d->an = lim(strtod(v, &e), 36, 14400);
			d->al = lim(strtod(e, NULL), 36, 14400);
		} else if (!strcmp(lin, "tema"))
			d->tema = (int)lim(atoi(v), 0, lam_n_temas - 1);
		else if (!strcmp(lin, "titulo")) {
			desesc(v);
			copia(d->titulo, v, sizeof d->titulo);
		} else if (!strcmp(lin, "autor")) {
			desesc(v);
			copia(d->autor, v, sizeof d->autor);
		} else if (!strcmp(lin, "margen"))
			d->margen = lim(strtod(v, NULL), 0, 1000);
		else if (!strcmp(lin, "pliegues"))
			d->pliegues = (int)lim(atoi(v), 0, 3);
		else if (!strcmp(lin, "porhoja"))
			d->por_hoja = (int)lim(atoi(v), 0, 40);
		else if (!strcmp(lin, "sigid"))
			d->sig_id = (int)lim(atoi(v), 1, 1 << 30);
		else if (!strcmp(lin, "guiax") && d->ngx < 16)
			d->guia_x[d->ngx++] = lim(strtod(v, NULL), 0, 14400);
		else if (!strcmp(lin, "guiay") && d->ngy < 16)
			d->guia_y[d->ngy++] = lim(strtod(v, NULL), 0, 14400);
		else if (!strcmp(lin, "imagen")) {
			int i = atoi(v);
			char *e = strchr(v, ' ');

			if (n_img_dichas && i >= 0 && i < max_img && e) {
				copia(ext_img[i], e + 1, 8);
				if (i + 1 > *n_img_dichas)
					*n_img_dichas = i + 1;
			}
		} else if (!strcmp(lin, "pagina")) {
			if (d->np >= 2000)
				break;
			pag = lam_pag_nueva(d, -1);
			if (pag < 0) {
				*error = "no hay memoria";
				return -1;
			}
			p = &d->p[pag];
			o = NULL;
		} else if (p && !o && !strcmp(lin, "fondo")) {
			char *e;

			p->fondo = o64c(v, &e);
			p->fondo2 = o64c(e, &e);
			p->degradado = atoi(e) != 0;
		} else if (p && !o && !strcmp(lin, "imgfondo"))
			p->img_fondo = atoi(v);
		else if (p && !o && !strcmp(lin, "trans"))
			p->transicion = (int)lim(atoi(v), 0, LT_N - 1);
		else if (p && !o && !strcmp(lin, "oculta"))
			p->oculta = atoi(v) != 0;
		else if (p && !o && !strcmp(lin, "notas")) {
			desesc(v);
			free(p->notas);
			p->notas = v[0] ? strdup(v) : NULL;
		} else if (p && !strcmp(lin, "objeto")) {
			char *e;
			int id = (int)strtol(v, &e, 10), tipo = atoi(e);

			if (p->n >= 4000)
				continue;
			o = lam_obj_nuevo(d, pag, tipo >= 0 && tipo <= LO_FORMA ? tipo : LO_TEXTO);
			p = &d->p[pag];
			if (!o) {
				*error = "no hay memoria";
				return -1;
			}
			o->id = id > 0 ? id : o->id;
			o->con_relleno = 0;
			o->grosor = 0;
		} else if (o) {
			if (!strcmp(lin, "forma"))
				o->forma = (int)lim(atoi(v), 0, LF_N - 1);
			else if (!strcmp(lin, "papel"))
				o->papel = (int)lim(atoi(v), 0, LR_ADORNO);
			else if (!strcmp(lin, "caja")) {
				char *e;

				o->x = lim(strtod(v, &e), -14400, 14400);
				o->y = lim(strtod(e, &e), -14400, 14400);
				o->an = lim(strtod(e, &e), 1, 14400);
				o->al = lim(strtod(e, NULL), 1, 14400);
			} else if (!strcmp(lin, "relleno")) {
				char *e;

				o->con_relleno = (int)strtol(v, &e, 10) != 0;
				o->relleno = o64c(e, NULL);
			} else if (!strcmp(lin, "borde")) {
				char *e;

				o->grosor = lim(strtod(v, &e), 0, 200);
				o->borde = o64c(e, NULL);
			} else if (!strcmp(lin, "letra")) {
				desesc(v);
				copia(o->familia, v, sizeof o->familia);
			} else if (!strcmp(lin, "tam"))
				o->tam = lim(strtod(v, NULL), 2, 600);
			else if (!strcmp(lin, "estilo")) {
				int a = 0, b = 0, c = 0;

				sscanf(v, "%d %d %d", &a, &b, &c);
				o->negrita = a != 0;
				o->cursiva = b != 0;
				o->subrayado = c != 0;
			} else if (!strcmp(lin, "color"))
				o->color = o64c(v, NULL);
			else if (!strcmp(lin, "alin")) {
				int a = 0, b = 0;

				sscanf(v, "%d %d", &a, &b);
				o->alin = (int)lim(a, 0, LA_JUST);
				o->valin = (int)lim(b, 0, LV_ABAJO);
			} else if (!strcmp(lin, "vinetas"))
				o->vinetas = atoi(v) != 0;
			else if (!strcmp(lin, "ajusta"))
				o->ajusta = atoi(v) != 0;
			else if (!strcmp(lin, "interlinea"))
				o->interlinea = lim(strtod(v, NULL), 0.5, 4);
			else if (!strcmp(lin, "margenint"))
				o->margen = lim(strtod(v, NULL), 0, 200);
			else if (!strcmp(lin, "columnas"))
				o->columnas = (int)lim(atoi(v), 1, 6);
			else if (!strcmp(lin, "img"))
				o->img = atoi(v);
			else if (!strcmp(lin, "sigue"))
				o->sigue = atoi(v);
			else if (!strcmp(lin, "texto")) {
				desesc(v);
				lam_obj_pon_texto(o, v);
			} else if (!strcmp(lin, "fin"))
				o = NULL;
		}
	}
	/* los ids, sin repetir; sig_id por encima de todos */
	{
		int k, j;

		for (k = 0; k < d->np; k++)
			for (j = 0; j < d->p[k].n; j++)
				if (d->p[k].o[j].id >= d->sig_id)
					d->sig_id = d->p[k].o[j].id + 1;
	}
	return 0;
}

/* (las imágenes que se citan y no están: ninguna) */
static void repasa_imagenes(lam_doc *d)
{
	int k, j;

	for (k = 0; k < d->np; k++) {
		if (d->p[k].img_fondo >= d->nimg || d->p[k].img_fondo < -1)
			d->p[k].img_fondo = -1;
		for (j = 0; j < d->p[k].n; j++)
			if (d->p[k].o[j].img >= d->nimg || d->p[k].o[j].img < -1)
				d->p[k].o[j].img = -1;
	}
}

lam_doc *lam_lee(const u8 *datos, u32 n, const char **error)
{
	lam_doc *d = lam_nuevo(LAM_PRESENTA, 960, 540);
	zip_lector *z;
	char *t;
	u32 tn;
	int nimg = 0, i;
	static char ext[512][8];
	int *mapa;

	if (!d) {
		*error = "no hay memoria";
		return NULL;
	}
	z = zip_abre(datos, n);
	if (!z) {
		/* (una foto: el texto solo) */
		t = malloc(n + 1);
		if (!t) {
			lam_suelta(d);
			*error = "no hay memoria";
			return NULL;
		}
		memcpy(t, datos, n);
		t[n] = 0;
		if (lee_txt(d, t, NULL, NULL, 0, error)) {
			free(t);
			lam_suelta(d);
			return NULL;
		}
		free(t);
		repasa_imagenes(d);
		lam_sanea(d);
		return d;
	}
	t = (char *)zip_saca(z, "lamina.txt", &tn);
	if (!t) {
		zip_cierra(z);
		lam_suelta(d);
		*error = "le falta lamina.txt: no es un documento de la Oficina 64";
		return NULL;
	}
	if (lee_txt(d, t, &nimg, ext, 512, error)) {
		so_suelta(t);
		zip_cierra(z);
		lam_suelta(d);
		return NULL;
	}
	so_suelta(t);
	/* las imágenes, en su orden (las que no se lean, fuera) */
	mapa = malloc(sizeof(int) * (nimg + 1));
	for (i = 0; i < nimg && mapa; i++) {
		char nom[64];
		u8 *im;
		u32 imn;

		snprintf(nom, sizeof nom, "imagenes/%d.%.7s", i, ext[i]);
		im = zip_saca(z, nom, &imn);
		mapa[i] = im ? lam_img_mete(d, im, imn, ext[i]) : -1;
		so_suelta(im);
	}
	if (mapa) {
		int k, j;

		for (k = 0; k < d->np; k++) {
			lam_pag *p = &d->p[k];

			p->img_fondo = p->img_fondo >= 0 && p->img_fondo < nimg ? mapa[p->img_fondo] : -1;
			for (j = 0; j < p->n; j++)
				p->o[j].img = p->o[j].img >= 0 && p->o[j].img < nimg ? mapa[p->o[j].img] : -1;
		}
		free(mapa);
	}
	zip_cierra(z);
	repasa_imagenes(d);
	lam_sanea(d);
	return d;
}

int lam_de_foto(lam_doc *d, const u8 *foto, u32 n)
{
	const char *e;
	lam_doc *f = lam_lee(foto, n, &e);
	lam_doc t;

	if (!f)
		return -1;
	/* lo de la foto, con las imágenes de ahora (el almacén solo crece) */
	t = *d;
	*d = *f;
	d->img = t.img;
	d->nimg = t.nimg;
	d->cabe_img = t.cabe_img;
	t.img = NULL;
	t.nimg = t.cabe_img = 0;
	*f = t;
	lam_suelta(f);
	repasa_imagenes(d);
	return 0;
}

int lam_formato(const char *ruta, const u8 *d, u32 n)
{
	char ext[8];

	extension(ruta ? ruta : "", ext);
	if (n >= 4 && !memcmp(d, "%PDF", 4))
		return LFMT_PDF;
	if (lam_es_386(d, n))
		return LFMT_386;
	if (n > 4 && d[0] == 'P' && d[1] == 'K') {
		zip_lector *z = zip_abre(d, n);
		int f = -1;

		if (z) {
			if (zip_busca(z, "lamina.txt") >= 0)
				f = LFMT_PROPIO;
			else if (zip_busca(z, "ppt/presentation.xml") >= 0)
				f = LFMT_PPTX;
			else if (zip_busca(z, "content.xml") >= 0)
				f = LFMT_ODP;
			zip_cierra(z);
		}
		if (f >= 0)
			return f;
	}
	if (iguales(ext, "ODP"))
		return LFMT_ODP;
	if (iguales(ext, "PPTX"))
		return LFMT_PPTX;
	return LFMT_PROPIO;
}

lam_doc *lam_abre(const u8 *datos, u32 n, const char *ruta, const char **error)
{
	switch (lam_formato(ruta, datos, n)) {
	case LFMT_ODP: return lam_lee_odp(datos, n, error);
	case LFMT_PPTX: return lam_lee_pptx(datos, n, error);
	case LFMT_PDF: *error = "es un PDF: se abre con el Lector de PDF"; return NULL;
	case LFMT_386: return lam_lee_386(datos, n, error);
	default: return lam_lee(datos, n, error);
	}
}

void lam_vuelca(const lam_doc *d, bufer *b)
{
	int k, j;
	static const char *const tipos[] = { "texto", "imagen", "forma" };

	buf_fmt(b, "documento: %s, %d páginas, %d imágenes, tema %s\n", d->clase == LAM_PRESENTA ? "presentación" : "publicación",
		d->np, d->nimg, d->clase == LAM_PRESENTA ? lam_temas[d->tema].nombre : "-");
	for (k = 0; k < d->np; k++) {
		const lam_pag *p = &d->p[k];

		buf_fmt(b, "pagina %d: %d objetos, transicion %s%s\n", k + 1, p->n, lam_nombre_trans[p->transicion], p->oculta ? ", oculta" : "");
		if (p->notas && p->notas[0]) {
			buf_txt(b, "  notas: ");
			esc_txt(b, p->notas);
			buf_c(b, '\n');
		}
		for (j = 0; j < p->n; j++) {
			const lam_obj *o = &p->o[j];

			buf_fmt(b, "  %s %d", tipos[o->tipo], o->id);
			if (o->tipo == LO_FORMA)
				buf_fmt(b, " (%s)", lam_nombre_forma[o->forma]);
			buf_txt(b, " caja");
			num(b, o->x);
			num(b, o->y);
			num(b, o->an);
			num(b, o->al);
			if (o->sigue)
				buf_fmt(b, " sigue %d", o->sigue);
			if (o->desborda)
				buf_txt(b, " DESBORDA");
			if (o->texto && o->texto[0]) {
				buf_txt(b, ": ");
				esc_txt(b, o->texto);
			}
			if (o->src && o->vf > o->vi && o->es_cola) {
				char t[200];
				u32 m = o->vf - o->vi < 199 ? o->vf - o->vi : 199;

				memcpy(t, o->src + o->vi, m);
				t[m] = 0;
				buf_txt(b, " [ve: ");
				esc_txt(b, t);
				buf_txt(b, "]");
			}
			buf_c(b, '\n');
		}
	}
}
