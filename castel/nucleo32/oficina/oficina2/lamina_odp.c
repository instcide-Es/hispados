/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina_odp.c - las presentaciones .ODP
 * (OpenDocument, ISO/IEC 26300; lo de LibreOffice Impress) en las láminas:
 * leer lo básico (las diapositivas y su tamaño, los cuadros de texto con su
 * letra, tamaño, color, negrita, cursiva, alineación y listas; las formas
 * de siempre con su relleno y su borde; las imágenes; el fondo; las notas;
 * la transición) y escribirlo. Escrito desde la norma (OASIS ODF 1.2),
 * sin código de LibreOffice. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lamina.h"
#include "ofi_sistema.h"
#include "zip.h"
#include "xml.h"

/* ---- medidas: «2.5cm», «10mm», «1in», «72pt», «0.5pc» a puntos ---- */
static double medida(const char *s, double si_no)
{
	char *e;
	double v;

	if (!s)
		return si_no;
	v = strtod(s, &e);
	if (e == s)
		return si_no;
	if (!strncmp(e, "cm", 2))
		return v * 72 / 2.54;
	if (!strncmp(e, "mm", 2))
		return v * 72 / 25.4;
	if (!strncmp(e, "in", 2))
		return v * 72;
	if (!strncmp(e, "pc", 2))
		return v * 12;
	if (!strncmp(e, "px", 2))
		return v * 0.75;
	return v;
}

static u32 color_xml(const char *s, u32 si_no)
{
	u32 v = 0;
	int i;

	if (!s || s[0] != '#')
		return si_no;
	for (i = 1; i <= 6; i++) {
		char c = s[i];

		v = v << 4 | (u32)(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
	}
	return v;
}

/* ---- leer ---- */
typedef struct {
	xml_nodo *auto_c, *auto_s, *estilos_s;	/* los automáticos de content.xml y styles.xml, y los comunes */
} odp_estilos;

static xml_nodo *busca_estilo(const odp_estilos *E, const char *nombre, const char *familia)
{
	xml_nodo *raices[3] = { E->auto_c, E->auto_s, E->estilos_s }, *n;
	int i;

	if (!nombre)
		return NULL;
	for (i = 0; i < 3; i++)
		if (raices[i])
			for (n = xml_primero(raices[i]); n; n = xml_sig(n, NULL))
				if (xml_es(n, "style:style") || xml_es(n, "text:list-style")) {
					const char *nm = xml_atr(n, "style:name"), *fa = xml_atr(n, "style:family");

					if (nm && !strcmp(nm, nombre) && (!familia || !fa || !strcmp(fa, familia)))
						return n;
				}
	return NULL;
}

/* un degradado de office:styles por su nombre */
static xml_nodo *busca_degradado(const odp_estilos *E, const char *nombre)
{
	xml_nodo *n;

	if (!nombre || !E->estilos_s)
		return NULL;
	for (n = xml_primero(E->estilos_s); n; n = xml_sig(n, NULL))
		if (xml_es(n, "draw:gradient") && xml_atr(n, "draw:name") && !strcmp(xml_atr(n, "draw:name"), nombre))
			return n;
	return NULL;
}

/* lo del estilo (y de los padres) a un objeto: el gráfico y el texto */
static void aplica_estilo(const odp_estilos *E, const char *nombre, const char *familia, lam_obj *o, int vueltas)
{
	xml_nodo *s = busca_estilo(E, nombre, familia), *g, *t, *p;
	const char *v;

	if (!s || vueltas > 8)
		return;
	if ((v = xml_atr(s, "style:parent-style-name")))
		aplica_estilo(E, v, familia, o, vueltas + 1);
	if ((g = xml_hijo(s, "style:graphic-properties"))) {
		if ((v = xml_atr(g, "draw:fill"))) {
			o->con_relleno = !strcmp(v, "solid");
		}
		if ((v = xml_atr(g, "draw:fill-color"))) {
			o->relleno = color_xml(v, o->relleno);
			if (!xml_atr(g, "draw:fill"))
				o->con_relleno = 1;
		}
		if ((v = xml_atr(g, "draw:stroke")))
			o->grosor = !strcmp(v, "none") ? 0 : o->grosor > 0 ? o->grosor : 1;
		if ((v = xml_atr(g, "svg:stroke-color")))
			o->borde = color_xml(v, o->borde);
		if ((v = xml_atr(g, "svg:stroke-width")) && o->grosor > 0) {
			double w = medida(v, 1);

			o->grosor = w < 0.5 ? 0.75 : w;
		}
		if ((v = xml_atr(g, "draw:textarea-vertical-align")))
			o->valin = !strcmp(v, "middle") ? LV_MEDIO : !strcmp(v, "bottom") ? LV_ABAJO : LV_ARRIBA;
		if ((v = xml_atr(g, "fo:padding-left")))
			o->margen = medida(v, o->margen);
	}
	if ((p = xml_hijo(s, "style:paragraph-properties")) && (v = xml_atr(p, "fo:text-align")))
		o->alin = !strcmp(v, "center") ? LA_CENTRO : !strcmp(v, "end") || !strcmp(v, "right") ? LA_DCHA : !strcmp(v, "justify") ? LA_JUST : LA_IZQ;
	if ((t = xml_hijo(s, "style:text-properties"))) {
		if ((v = xml_atr(t, "fo:font-size")) && strchr(v, '%') == NULL)
			o->tam = medida(v, o->tam);
		if ((v = xml_atr(t, "fo:color")))
			o->color = color_xml(v, o->color);
		if ((v = xml_atr(t, "fo:font-weight")))
			o->negrita = !strcmp(v, "bold") || atoi(v) >= 600;
		if ((v = xml_atr(t, "fo:font-style")))
			o->cursiva = !strcmp(v, "italic") || !strcmp(v, "oblique");
		if ((v = xml_atr(t, "style:text-underline-style")))
			o->subrayado = strcmp(v, "none") != 0;
		if ((v = xml_atr(t, "fo:font-family")) || (v = xml_atr(t, "style:font-name"))) {
			char f[48];

			copia(f, v[0] == '\'' ? v + 1 : v, sizeof f);
			if (strchr(f, '\''))
				*strchr(f, '\'') = 0;
			copia(o->familia, f, sizeof o->familia);
		}
	}
}

/* el texto de los párrafos (con las listas: el nivel con «\t»); y el estilo
 * del primer párrafo y del primer trozo, al objeto */
static void lee_parrafos(const odp_estilos *E, xml_nodo *caja, lam_obj *o, bufer *b, int nivel, int *primero)
{
	xml_nodo *n;

	for (n = xml_primero(caja); n; n = xml_sig(n, NULL)) {
		if (xml_es(n, "text:p") || xml_es(n, "text:h")) {
			xml_nodo *h;
			int k;

			if (b->n)
				buf_c(b, '\n');
			for (k = 0; k < nivel - 1 && k < 4; k++)
				buf_c(b, '\t');
			if (*primero) {
				aplica_estilo(E, xml_atr(n, "text:style-name"), "paragraph", o, 0);
				for (h = xml_primero(n); h; h = xml_sig(h, NULL))
					if (xml_es(h, "text:span")) {
						aplica_estilo(E, xml_atr(h, "text:style-name"), "text", o, 0);
						break;
					}
				*primero = 0;
			}
			/* el texto, con los espacios y los saltos de ODF */
			for (h = n->hijo; h; h = h->sig) {
				if (!h->nombre)
					buf_pon(b, h->texto, h->largo);
				else if (xml_es(h, "text:s")) {
					int c = xml_atr(h, "text:c") ? atoi(xml_atr(h, "text:c")) : 1;

					while (c-- > 0 && c < 100)
						buf_c(b, ' ');
				} else if (xml_es(h, "text:tab"))
					buf_c(b, ' ');
				else if (xml_es(h, "text:line-break"))
					buf_c(b, ' ');
				else {
					bufer t = { 0 };

					xml_texto(h, &t);
					buf_pon(b, t.d, t.n);
					buf_suelta(&t);
				}
			}
		} else if (xml_es(n, "text:list")) {
			o->vinetas = 1;
			lee_parrafos(E, n, o, b, nivel + 1, primero);
		} else if (xml_es(n, "text:list-item") || xml_es(n, "text:list-header"))
			lee_parrafos(E, n, o, b, nivel, primero);
	}
}

static int tipo_forma(const char *t)
{
	if (!t)
		return LF_RECT;
	if (!strcmp(t, "ellipse") || !strcmp(t, "circle"))
		return LF_ELIPSE;
	if (!strcmp(t, "round-rectangle") || !strcmp(t, "round-square"))
		return LF_REDONDO;
	if (strstr(t, "triangle"))
		return LF_TRIANGULO;
	if (!strcmp(t, "diamond"))
		return LF_ROMBO;
	if (strstr(t, "right-arrow"))
		return LF_FLECHA;
	if (!strncmp(t, "star", 4))
		return LF_ESTRELLA;
	return LF_RECT;
}

static void caja_de(xml_nodo *n, lam_obj *o)
{
	o->x = medida(xml_atr(n, "svg:x"), 0);
	o->y = medida(xml_atr(n, "svg:y"), 0);
	o->an = medida(xml_atr(n, "svg:width"), 100);
	o->al = medida(xml_atr(n, "svg:height"), 50);
	if (o->an < 1)
		o->an = 1;
	if (o->al < 1)
		o->al = 1;
}

static void lee_imagen(lam_doc *d, zip_lector *z, xml_nodo *im, lam_obj *o)
{
	const char *h = xml_atr(im, "xlink:href");
	u8 *dt;
	u32 n;

	if (!h)
		return;
	if (!strncmp(h, "./", 2))
		h += 2;
	dt = zip_saca(z, h, &n);
	if (dt) {
		char ext[8];

		extension(h, ext);
		{
			char *p;

			for (p = ext; *p; p++)
				if (*p >= 'A' && *p <= 'Z')
					*p += 32;
		}
		o->img = lam_img_mete(d, dt, n, ext);
		so_suelta(dt);
	}
}

static void lee_pagina(lam_doc *d, const odp_estilos *E, zip_lector *z, xml_nodo *pg, int k)
{
	xml_nodo *n;
	lam_pag *p = &d->p[k];
	xml_nodo *s = busca_estilo(E, xml_atr(pg, "draw:style-name"), "drawing-page");

	p->fondo = p->fondo2 = 0xFFFFFF;
	p->degradado = 0;
	if (s && (n = xml_hijo(s, "style:drawing-page-properties"))) {
		const char *v;

		if ((v = xml_atr(n, "draw:fill-color")))
			p->fondo = p->fondo2 = color_xml(v, 0xFFFFFF);
		if ((v = xml_atr(n, "draw:fill")) && !strcmp(v, "gradient")) {
			xml_nodo *g = busca_degradado(E, xml_atr(n, "draw:fill-gradient-name"));

			if (g) {
				p->fondo = color_xml(xml_atr(g, "draw:start-color"), p->fondo);
				p->fondo2 = color_xml(xml_atr(g, "draw:end-color"), p->fondo);
				p->degradado = 1;
			}
		}
		if ((v = xml_atr(n, "smil:type")) || (v = xml_atr(n, "presentation:transition-style"))) {
			p->transicion = strstr(v, "fade") ? LT_FUNDIDO : strstr(v, "slide") || strstr(v, "push") || strstr(v, "move") ? LT_DESLIZA
				: strstr(v, "Wipe") || strstr(v, "wipe") || strstr(v, "uncover") ? LT_CORTINA : strstr(v, "iris") || strstr(v, "zoom") ? LT_ZOOM : LT_FUNDIDO;
		}
	}
	for (n = xml_primero(pg); n; n = xml_sig(n, NULL)) {
		lam_obj *o;
		const char *cls = xml_atr(n, "presentation:class");

		if (xml_es(n, "presentation:notes")) {
			xml_nodo *f, *t;

			for (f = xml_primero(n); f; f = xml_sig(f, NULL))
				if (xml_es(f, "draw:frame") && (t = xml_hijo(f, "draw:text-box"))) {
					bufer b = { 0 };
					lam_obj tmp;
					int pr = 1;

					memset(&tmp, 0, sizeof tmp);
					lee_parrafos(E, t, &tmp, &b, 0, &pr);
					buf_c(&b, 0);
					if (!b.mal && b.d && b.d[0]) {
						free(p->notas);
						p->notas = strdup((char *)b.d);
					}
					buf_suelta(&b);
				}
			continue;
		}
		if (xml_es(n, "draw:frame")) {
			xml_nodo *t = xml_hijo(n, "draw:text-box"), *im = xml_hijo(n, "draw:image");

			if (cls && (!strcmp(cls, "page-number") || !strcmp(cls, "date-time") || !strcmp(cls, "footer")))
				continue;
			if (im && !t) {
				o = lam_obj_nuevo(d, k, LO_IMAGEN);
				if (!o)
					return;
				caja_de(n, o);
				lee_imagen(d, z, im, o);
				p = &d->p[k];
				continue;
			}
			if (!t)
				continue;
			o = lam_obj_nuevo(d, k, LO_TEXTO);
			if (!o)
				return;
			caja_de(n, o);
			o->papel = cls && !strcmp(cls, "title") ? LR_TITULO : cls && !strcmp(cls, "subtitle") ? LR_SUBTITULO : cls && !strcmp(cls, "outline") ? LR_CUERPO : LR_LIBRE;
			o->tam = o->papel == LR_TITULO ? 44 : o->papel == LR_CUERPO ? 32 : 18;
			o->color = 0;
			o->margen = 7.2;
			if (o->papel == LR_TITULO)
				o->alin = LA_CENTRO, o->valin = LV_MEDIO;
			aplica_estilo(E, xml_atr(n, "presentation:style-name"), NULL, o, 0);
			aplica_estilo(E, xml_atr(n, "draw:style-name"), "graphic", o, 0);
			if (o->papel == LR_CUERPO)
				o->vinetas = 1;
			{
				bufer b = { 0 };
				int pr = 1;

				lee_parrafos(E, t, o, &b, 0, &pr);
				buf_c(&b, 0);
				if (!b.mal)
					lam_obj_pon_texto(o, (char *)b.d);
				buf_suelta(&b);
			}
			p = &d->p[k];
			continue;
		}
		if (xml_es(n, "draw:custom-shape") || xml_es(n, "draw:rect") || xml_es(n, "draw:ellipse") || xml_es(n, "draw:circle")) {
			xml_nodo *g = xml_hijo(n, "draw:enhanced-geometry");
			bufer b = { 0 };
			int pr = 1;

			o = lam_obj_nuevo(d, k, LO_FORMA);
			if (!o)
				return;
			caja_de(n, o);
			o->forma = xml_es(n, "draw:rect") ? LF_RECT : xml_es(n, "draw:ellipse") || xml_es(n, "draw:circle") ? LF_ELIPSE : tipo_forma(g ? xml_atr(g, "draw:type") : NULL);
			o->con_relleno = 1;
			o->relleno = 0x729FCF;	/* (lo de LibreOffice si no dice) */
			o->grosor = 1;
			o->borde = 0x3465A4;
			o->color = 0;
			o->tam = 18;
			aplica_estilo(E, xml_atr(n, "draw:style-name"), "graphic", o, 0);
			lee_parrafos(E, n, o, &b, 0, &pr);
			buf_c(&b, 0);
			if (!b.mal && b.d && b.d[0])
				lam_obj_pon_texto(o, (char *)b.d);
			buf_suelta(&b);
			p = &d->p[k];
			continue;
		}
		if (xml_es(n, "draw:line")) {
			double x1 = medida(xml_atr(n, "svg:x1"), 0), y1 = medida(xml_atr(n, "svg:y1"), 0);
			double x2 = medida(xml_atr(n, "svg:x2"), 0), y2 = medida(xml_atr(n, "svg:y2"), 0);

			o = lam_obj_nuevo(d, k, LO_FORMA);
			if (!o)
				return;
			o->forma = LF_LINEA;
			o->x = x1;
			o->y = y1;
			o->an = x2 - x1;
			o->al = y2 - y1;
			o->grosor = 1;
			o->borde = 0x3465A4;
			o->con_relleno = 0;
			aplica_estilo(E, xml_atr(n, "draw:style-name"), "graphic", o, 0);
			if (o->grosor <= 0)
				o->grosor = 1;
			p = &d->p[k];
		}
	}
}

lam_doc *lam_lee_odp(const u8 *datos, u32 n, const char **error)
{
	zip_lector *z = zip_abre(datos, n);
	u8 *c, *s;
	u32 cn, sn;
	xml_doc *xc, *xs = NULL;
	xml_nodo *pres, *pg;
	odp_estilos E;
	lam_doc *d;

	if (!z) {
		*error = "no es un .ODP (no es un ZIP)";
		return NULL;
	}
	c = zip_saca(z, "content.xml", &cn);
	if (!c) {
		zip_cierra(z);
		*error = "no es un .ODP (le falta content.xml)";
		return NULL;
	}
	xc = xml_lee((char *)c, cn);
	so_suelta(c);
	if (!xc) {
		zip_cierra(z);
		*error = "el .ODP está roto (content.xml)";
		return NULL;
	}
	pres = xml_camino(xml_raiz(xc), "office:body/office:presentation");
	if (!pres) {
		xml_suelta(xc);
		zip_cierra(z);
		*error = "no es una presentación (¿un texto o una hoja?)";
		return NULL;
	}
	d = lam_nuevo(LAM_PRESENTA, 960, 540);
	if (!d) {
		xml_suelta(xc);
		zip_cierra(z);
		*error = "no hay memoria";
		return NULL;
	}
	memset(&E, 0, sizeof E);
	E.auto_c = xml_hijo(xml_raiz(xc), "office:automatic-styles");
	s = zip_saca(z, "styles.xml", &sn);
	if (s) {
		xs = xml_lee((char *)s, sn);
		so_suelta(s);
	}
	if (xs) {
		xml_nodo *r = xml_raiz(xs), *a, *l;

		E.auto_s = xml_hijo(r, "office:automatic-styles");
		E.estilos_s = xml_hijo(r, "office:styles");
		/* el tamaño de la página: el de la disposición de página de la
		 * primera página maestra (la de las notas o los folletos es otra) */
		{
			xml_nodo *ms = xml_hijo(r, "office:master-styles"), *mp = ms ? xml_hijo(ms, "style:master-page") : NULL;
			const char *pl = mp ? xml_atr(mp, "style:page-layout-name") : NULL;

			if (E.auto_s)
				for (a = xml_primero(E.auto_s); a; a = xml_sig(a, NULL))
					if (xml_es(a, "style:page-layout") && (!pl || (xml_atr(a, "style:name") && !strcmp(xml_atr(a, "style:name"), pl)))
					    && (l = xml_hijo(a, "style:page-layout-properties"))) {
						double w = medida(xml_atr(l, "fo:page-width"), 0), h = medida(xml_atr(l, "fo:page-height"), 0);

						if (w > 36 && h > 36 && w < 14400 && h < 14400) {
							d->an = w;
							d->al = h;
						}
						break;
					}
		}
	}
	d->tema = 0;
	for (pg = xml_primero(pres); pg; pg = xml_sig(pg, NULL))
		if (xml_es(pg, "draw:page")) {
			int k = lam_pag_nueva(d, -1);

			if (k < 0 || d->np > 2000)
				break;
			lee_pagina(d, &E, z, pg, k);
		}
	if (xs)
		xml_suelta(xs);
	xml_suelta(xc);
	zip_cierra(z);
	lam_sanea(d);
	return d;
}

/* ---- escribir ---- */
static void pt(bufer *b, const char *atr, double v)
{
	char t[48];

	snprintf(t, sizeof t, "%.3fpt", v);
	xml_pon_atr(b, atr, t);
}

static void col(bufer *b, const char *atr, u32 c)
{
	char t[8];

	snprintf(t, sizeof t, "#%02x%02x%02x", (c >> 16) & 255, (c >> 8) & 255, c & 255);
	xml_pon_atr(b, atr, t);
}

static const char *forma_odf(int f)
{
	static const char *const t[LF_N] = { "rectangle", "round-rectangle", "ellipse", "isosceles-triangle", "diamond", "right-arrow", "star5", "rectangle" };

	return t[f >= 0 && f < LF_N ? f : 0];
}

static const char *trans_odf(int t, const char **sub)
{
	switch (t) {
	case LT_FUNDIDO: *sub = "crossfade"; return "fade";
	case LT_DESLIZA: *sub = "fromRight"; return "slideWipe";
	case LT_CORTINA: *sub = "leftToRight"; return "barWipe";
	case LT_ZOOM: *sub = "rectangle"; return "irisWipe";
	}
	*sub = NULL;
	return NULL;
}

/* los párrafos de un texto (con las listas si lleva viñetas) */
static void escribe_parrafos(bufer *b, const lam_obj *o, int k, int j)
{
	const char *t = o->texto ? o->texto : "";
	int nivel_abierto = 0;

	while (1) {
		const char *f = strchr(t, '\n');
		u32 n = f ? (u32)(f - t) : (u32)strlen(t);
		int nivel = 0, i;

		while (nivel < n && t[nivel] == '\t' && nivel < 4)
			nivel++;
		if (o->vinetas) {
			/* abrir o cerrar las listas hasta el nivel de este párrafo (+1) */
			while (nivel_abierto < nivel + 1) {
				buf_txt(b, nivel_abierto ? "<text:list-item><text:list>" : "<text:list text:style-name=\"L1\">");
				nivel_abierto++;
			}
			while (nivel_abierto > nivel + 1) {
				buf_txt(b, "</text:list></text:list-item>");
				nivel_abierto--;
			}
			buf_txt(b, "<text:list-item>");
		}
		buf_fmt(b, "<text:p text:style-name=\"P%d_%d\"><text:span text:style-name=\"T%d_%d\">", k, j, k, j);
		/* los espacios seguidos, con text:s */
		for (i = nivel; i < (int)n; i++) {
			if (t[i] == ' ' && i + 1 < (int)n && t[i + 1] == ' ') {
				int c = 0;

				buf_c(b, ' ');
				while (i + 1 < (int)n && t[i + 1] == ' ') {
					c++;
					i++;
				}
				buf_fmt(b, "<text:s text:c=\"%d\"/>", c);
			} else if (t[i] == '\t')
				buf_txt(b, "<text:tab/>");
			else
				buf_xml(b, t + i, 1);
		}
		buf_txt(b, "</text:span></text:p>");
		if (o->vinetas)
			buf_txt(b, "</text:list-item>");
		if (!f)
			break;
		t = f + 1;
	}
	while (nivel_abierto > 0) {
		buf_txt(b, nivel_abierto > 1 ? "</text:list></text:list-item>" : "</text:list>");
		nivel_abierto--;
	}
}

static void estilo_texto(bufer *b, const lam_obj *o, int k, int j)
{
	buf_fmt(b, "<style:style style:name=\"P%d_%d\" style:family=\"paragraph\"><style:paragraph-properties", k, j);
	xml_pon_atr(b, "fo:text-align", o->alin == LA_CENTRO ? "center" : o->alin == LA_DCHA ? "end" : o->alin == LA_JUST ? "justify" : "start");
	buf_txt(b, "/></style:style>");
	buf_fmt(b, "<style:style style:name=\"T%d_%d\" style:family=\"text\"><style:text-properties", k, j);
	xml_pon_atr(b, "fo:font-family", o->familia);
	pt(b, "fo:font-size", o->tam);
	col(b, "fo:color", o->color);
	xml_pon_atr(b, "fo:font-weight", o->negrita ? "bold" : "normal");
	xml_pon_atr(b, "fo:font-style", o->cursiva ? "italic" : "normal");
	if (o->subrayado) {
		xml_pon_atr(b, "style:text-underline-style", "solid");
		xml_pon_atr(b, "style:text-underline-width", "auto");
		xml_pon_atr(b, "style:text-underline-color", "font-color");
	}
	buf_txt(b, "/></style:style>");
}

static void estilo_grafico(bufer *b, const lam_obj *o, int k, int j)
{
	buf_fmt(b, "<style:style style:name=\"gr%d_%d\" style:family=\"graphic\"><style:graphic-properties", k, j);
	xml_pon_atr(b, "draw:fill", o->con_relleno ? "solid" : "none");
	if (o->con_relleno)
		col(b, "draw:fill-color", o->relleno);
	xml_pon_atr(b, "draw:stroke", o->grosor > 0 ? "solid" : "none");
	if (o->grosor > 0) {
		col(b, "svg:stroke-color", o->borde);
		pt(b, "svg:stroke-width", o->grosor);
	}
	xml_pon_atr(b, "draw:textarea-vertical-align", o->valin == LV_MEDIO ? "middle" : o->valin == LV_ABAJO ? "bottom" : "top");
	xml_pon_atr(b, "draw:auto-grow-height", "false");
	pt(b, "fo:padding-left", o->margen);
	pt(b, "fo:padding-right", o->margen);
	pt(b, "fo:padding-top", o->margen);
	pt(b, "fo:padding-bottom", o->margen);
	buf_txt(b, "/></style:style>");
}

static void caja(bufer *b, const lam_obj *o)
{
	pt(b, "svg:x", o->x);
	pt(b, "svg:y", o->y);
	pt(b, "svg:width", o->an);
	pt(b, "svg:height", o->al);
}

static const char *mime_img(const char *ext)
{
	if (!strcmp(ext, "jpg") || !strcmp(ext, "jpeg"))
		return "image/jpeg";
	if (!strcmp(ext, "gif"))
		return "image/gif";
	if (!strcmp(ext, "bmp"))
		return "image/bmp";
	return "image/png";
}

int lam_escribe_odp(const lam_doc *d, bufer *out)
{
	bufer c = { 0 }, s = { 0 }, m = { 0 };
	zip_escritor *z;
	int k, j;
	static const char NS[] = " xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\""
		" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:xlink=\"http://www.w3.org/1999/xlink\""
		" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:presentation=\"urn:oasis:names:tc:opendocument:xmlns:presentation:1.0\""
		" xmlns:smil=\"urn:oasis:names:tc:opendocument:xmlns:smil-compatible:1.0\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\""
		" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\" office:version=\"1.2\"";

	/* styles.xml: el tamaño de la página y la página maestra */
	buf_fmt(&s, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-styles%s><office:styles>"
		"<style:style style:name=\"standard\" style:family=\"graphic\"><style:graphic-properties draw:stroke=\"none\" draw:fill=\"none\"/></style:style>"
		"</office:styles><office:automatic-styles><style:page-layout style:name=\"PM1\"><style:page-layout-properties", NS);
	pt(&s, "fo:page-width", d->an);
	pt(&s, "fo:page-height", d->al);
	buf_txt(&s, " fo:margin-top=\"0pt\" fo:margin-bottom=\"0pt\" fo:margin-left=\"0pt\" fo:margin-right=\"0pt\" style:print-orientation=\"landscape\"/></style:page-layout>"
		"<style:style style:name=\"Mdp1\" style:family=\"drawing-page\"><style:drawing-page-properties draw:fill=\"none\"/></style:style>"
		"</office:automatic-styles><office:master-styles><style:master-page style:name=\"Normal\" style:page-layout-name=\"PM1\" draw:style-name=\"Mdp1\"/>"
		"</office:master-styles></office:document-styles>");
	/* content.xml */
	buf_fmt(&c, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content%s><office:automatic-styles>", NS);
	buf_txt(&c, "<text:list-style style:name=\"L1\">");
	for (k = 1; k <= 5; k++)
		buf_fmt(&c, "<text:list-level-style-bullet text:level=\"%d\" text:bullet-char=\"%s\"><style:list-level-properties text:space-before=\"%dpt\" text:min-label-width=\"18pt\"/></text:list-level-style-bullet>",
			k, k == 1 ? "\xe2\x80\xa2" : k == 2 ? "\xe2\x80\x93" : "\xe2\x96\xaa", (k - 1) * 24);
	buf_txt(&c, "</text:list-style>");
	for (k = 0; k < d->np; k++) {
		const lam_pag *p = &d->p[k];
		const char *sub, *tt = trans_odf(p->transicion, &sub);

		buf_fmt(&c, "<style:style style:name=\"dp%d\" style:family=\"drawing-page\"><style:drawing-page-properties", k);
		if (p->degradado && p->fondo != p->fondo2) {
			xml_pon_atr(&c, "draw:fill", "gradient");
			buf_fmt(&c, " draw:fill-gradient-name=\"deg%d\"", k);
		} else {
			xml_pon_atr(&c, "draw:fill", "solid");
		}
		col(&c, "draw:fill-color", p->fondo);
		xml_pon_atr(&c, "presentation:background-visible", "true");
		if (tt) {
			xml_pon_atr(&c, "smil:type", tt);
			xml_pon_atr(&c, "smil:subtype", sub);
			xml_pon_atr(&c, "presentation:transition-speed", "medium");
		}
		if (p->oculta)
			xml_pon_atr(&c, "presentation:visibility", "hidden");
		buf_txt(&c, "/></style:style>");
		for (j = 0; j < p->n; j++) {
			estilo_grafico(&c, &p->o[j], k, j);
			estilo_texto(&c, &p->o[j], k, j);
		}
	}
	buf_txt(&c, "</office:automatic-styles><office:body><office:presentation>");
	for (k = 0; k < d->np; k++) {
		const lam_pag *p = &d->p[k];

		buf_fmt(&c, "<draw:page draw:name=\"page%d\" draw:style-name=\"dp%d\" draw:master-page-name=\"Normal\">", k + 1, k);
		for (j = 0; j < p->n; j++) {
			const lam_obj *o = &p->o[j];

			if (o->tipo == LO_IMAGEN) {
				buf_fmt(&c, "<draw:frame draw:style-name=\"gr%d_%d\"", k, j);
				caja(&c, o);
				if (o->img >= 0 && o->img < d->nimg)
					buf_fmt(&c, "><draw:image xlink:href=\"Pictures/%d.%s\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/></draw:frame>", o->img, d->img[o->img].ext);
				else
					buf_txt(&c, "/>");
			} else if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
				buf_fmt(&c, "<draw:line draw:style-name=\"gr%d_%d\"", k, j);
				pt(&c, "svg:x1", o->x);
				pt(&c, "svg:y1", o->y);
				pt(&c, "svg:x2", o->x + o->an);
				pt(&c, "svg:y2", o->y + o->al);
				buf_txt(&c, "/>");
			} else if (o->tipo == LO_FORMA) {
				buf_fmt(&c, "<draw:custom-shape draw:style-name=\"gr%d_%d\"", k, j);
				caja(&c, o);
				buf_txt(&c, ">");
				if (o->texto && o->texto[0])
					escribe_parrafos(&c, o, k, j);
				buf_fmt(&c, "<draw:enhanced-geometry svg:viewBox=\"0 0 21600 21600\" draw:type=\"%s\"/></draw:custom-shape>", forma_odf(o->forma));
			} else {
				const char *cls = o->papel == LR_TITULO ? "title" : o->papel == LR_SUBTITULO ? "subtitle" : o->papel == LR_CUERPO ? "outline" : NULL;

				buf_fmt(&c, "<draw:frame draw:style-name=\"gr%d_%d\"", k, j);
				if (cls)
					xml_pon_atr(&c, "presentation:class", cls);
				if (cls)
					xml_pon_atr(&c, "presentation:user-transformed", "true");
				caja(&c, o);
				buf_txt(&c, "><draw:text-box>");
				escribe_parrafos(&c, o, k, j);
				buf_txt(&c, "</draw:text-box></draw:frame>");
			}
		}
		if (p->notas && p->notas[0]) {
			const char *t = p->notas;

			buf_txt(&c, "<presentation:notes><draw:frame presentation:class=\"notes\" svg:x=\"2cm\" svg:y=\"14cm\" svg:width=\"17cm\" svg:height=\"12cm\"><draw:text-box>");
			for (;;) {
				const char *f = strchr(t, '\n');

				buf_txt(&c, "<text:p>");
				buf_xml(&c, t, f ? (u32)(f - t) : (u32)strlen(t));
				buf_txt(&c, "</text:p>");
				if (!f)
					break;
				t = f + 1;
			}
			buf_txt(&c, "</draw:text-box></draw:frame></presentation:notes>");
		}
		buf_txt(&c, "</draw:page>");
	}
	buf_txt(&c, "</office:presentation></office:body></office:document-content>");
	/* los degradados (en styles.xml, office:styles: se meten delante) */
	{
		bufer g = { 0 };
		int hay = 0;

		for (k = 0; k < d->np; k++)
			if (d->p[k].degradado && d->p[k].fondo != d->p[k].fondo2) {
				buf_fmt(&g, "<draw:gradient draw:name=\"deg%d\" draw:style=\"linear\" draw:angle=\"0\" draw:border=\"0%%\"", k);
				col(&g, "draw:start-color", d->p[k].fondo);
				col(&g, "draw:end-color", d->p[k].fondo2);
				buf_txt(&g, " draw:start-intensity=\"100%\" draw:end-intensity=\"100%\"/>");
				hay = 1;
			}
		if (hay && !g.mal && !s.mal) {
			bufer s2 = { 0 };
			const char *at = strstr((char *)s.d, "<office:styles>");

			if (at) {
				u32 pos = (u32)(at - (char *)s.d) + 15;

				buf_pon(&s2, s.d, pos);
				buf_pon(&s2, g.d, g.n);
				buf_pon(&s2, s.d + pos, s.n - pos);
				buf_suelta(&s);
				s = s2;
			}
		}
		buf_suelta(&g);
	}
	/* el manifiesto */
	buf_txt(&m, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
		"<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" manifest:media-type=\"application/vnd.oasis.opendocument.presentation\"/>"
		"<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>"
		"<manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>"
		"<manifest:file-entry manifest:full-path=\"meta.xml\" manifest:media-type=\"text/xml\"/>");
	for (k = 0; k < d->nimg; k++)
		buf_fmt(&m, "<manifest:file-entry manifest:full-path=\"Pictures/%d.%s\" manifest:media-type=\"%s\"/>", k, d->img[k].ext, mime_img(d->img[k].ext));
	buf_txt(&m, "</manifest:manifest>");
	if (c.mal || s.mal || m.mal) {
		buf_suelta(&c);
		buf_suelta(&s);
		buf_suelta(&m);
		return -1;
	}
	z = zip_nuevo();
	if (!z) {
		buf_suelta(&c);
		buf_suelta(&s);
		buf_suelta(&m);
		return -1;
	}
	zip_mete(z, "mimetype", "application/vnd.oasis.opendocument.presentation", 47, 1);
	zip_mete(z, "content.xml", c.d, c.n, 0);
	zip_mete(z, "styles.xml", s.d, s.n, 0);
	{
		bufer me = { 0 };

		buf_fmt(&me, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-meta%s><office:meta><meta:generator>" OFI_SISTEMA " Presentaciones</meta:generator>", NS);
		if (d->titulo[0])
			xml_pon_elem(&me, "dc:title", d->titulo);
		buf_txt(&me, "</office:meta></office:document-meta>");
		zip_mete(z, "meta.xml", me.d, me.n, 0);
		buf_suelta(&me);
	}
	zip_mete(z, "META-INF/manifest.xml", m.d, m.n, 0);
	for (k = 0; k < d->nimg; k++) {
		char n[64];

		snprintf(n, sizeof n, "Pictures/%d.%s", k, d->img[k].ext);
		zip_mete(z, n, d->img[k].datos, d->img[k].n, 1);
	}
	buf_suelta(&c);
	buf_suelta(&s);
	buf_suelta(&m);
	return zip_acaba(z, out);
}
