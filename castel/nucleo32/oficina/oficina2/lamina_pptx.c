/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina_pptx.c - las presentaciones .PPTX
 * (Office Open XML, ECMA-376 / ISO/IEC 29500, PresentationML) en las
 * láminas: leer lo básico (el tamaño, las diapositivas en su orden, las
 * formas con su caja, su geometría, su relleno y su borde; el texto con su
 * tamaño, color, negrita, cursiva, alineación, viñetas y nivel; las
 * imágenes; los marcadores de posición que toman la caja de su diseño; el
 * fondo; las notas; la transición) y escribirlo (un paquete mínimo y válido:
 * patrón, diseño, tema y patrón de notas). Escrito desde la norma ECMA-376,
 * sin código de nadie. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lamina.h"
#include "ofi_sistema.h"
#include "zip.h"
#include "xml.h"

#define EMU 12700.0	/* por punto */

static u32 hex6(const char *s, u32 si_no)
{
	u32 v = 0;
	int i;

	if (!s || strlen(s) < 6)
		return si_no;
	for (i = 0; i < 6; i++) {
		char c = s[i];

		v = v << 4 | (u32)(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
	}
	return v;
}

/* el color de un a:solidFill (srgbClr; schemeClr con los del tema de siempre) */
static int color_de(xml_nodo *f, u32 *c)
{
	xml_nodo *k;

	if (!f)
		return 0;
	if ((k = xml_hijo(f, "a:srgbClr"))) {
		*c = hex6(xml_atr(k, "val"), *c);
		return 1;
	}
	if ((k = xml_hijo(f, "a:schemeClr"))) {
		const char *v = xml_atr(k, "val");

		/* (sin leer el tema: los del tema de Office de siempre) */
		*c = !v ? *c : !strcmp(v, "tx1") || !strcmp(v, "dk1") ? 0x000000 : !strcmp(v, "bg1") || !strcmp(v, "lt1") ? 0xFFFFFF
			: !strcmp(v, "tx2") || !strcmp(v, "dk2") ? 0x44546A : !strcmp(v, "bg2") || !strcmp(v, "lt2") ? 0xE7E6E6
			: !strcmp(v, "accent1") ? 0x4472C4 : !strcmp(v, "accent2") ? 0xED7D31 : !strcmp(v, "accent3") ? 0xA5A5A5
			: !strcmp(v, "accent4") ? 0xFFC000 : !strcmp(v, "accent5") ? 0x5B9BD5 : !strcmp(v, "accent6") ? 0x70AD47 : *c;
		return 1;
	}
	return 0;
}

/* las relaciones de una parte («ppt/slides/slide1.xml» → «ppt/slides/_rels/slide1.xml.rels») */
typedef struct {
	char id[128][32];
	char dest[128][200];
	char tipo[128][40];
	int n;
} rels;

static void ruta_junta(const char *base, const char *rel, char *d, u32 cabe)
{
	/* base: la carpeta de la parte («ppt/slides/»); rel: «../media/image1.png» */
	char t[400];
	char *p;

	if (rel[0] == '/') {
		copia(d, rel + 1, cabe);
		return;
	}
	copia(t, base, sizeof t);
	while (!strncmp(rel, "../", 3)) {
		u32 n = largo(t);

		if (n && t[n - 1] == '/')
			t[--n] = 0;
		p = strrchr(t, '/');
		if (p)
			p[1] = 0;
		else
			t[0] = 0;
		rel += 3;
	}
	anade(t, rel, sizeof t);
	copia(d, t, cabe);
}

static void lee_rels(zip_lector *z, const char *parte, rels *r)
{
	char base[300], ruta[400];
	const char *b = sin_carpeta(parte);
	u8 *x;
	u32 n;
	xml_doc *xd;
	xml_nodo *e;

	r->n = 0;
	copia(base, parte, sizeof base);
	base[b - parte] = 0;
	snprintf(ruta, sizeof ruta, "%s_rels/%s.rels", base, b);
	x = zip_saca(z, ruta, &n);
	if (!x)
		return;
	xd = xml_lee((char *)x, n);
	so_suelta(x);
	if (!xd)
		return;
	for (e = xml_primero(xml_raiz(xd)); e && r->n < 128; e = xml_sig(e, NULL)) {
		const char *id = xml_atr(e, "Id"), *t = xml_atr(e, "Target"), *ty = xml_atr(e, "Type");

		if (!id || !t)
			continue;
		copia(r->id[r->n], id, 32);
		ruta_junta(base, t, r->dest[r->n], 200);
		copia(r->tipo[r->n], ty ? sin_carpeta(ty) : "", 40);
		r->n++;
	}
	xml_suelta(xd);
}

static const char *rel_dest(const rels *r, const char *id)
{
	int i;

	for (i = 0; id && i < r->n; i++)
		if (!strcmp(r->id[i], id))
			return r->dest[i];
	return NULL;
}

static const char *rel_tipo(const rels *r, const char *tipo)
{
	int i;

	for (i = 0; i < r->n; i++)
		if (!strcmp(r->tipo[i], tipo))
			return r->dest[i];
	return NULL;
}

static xml_doc *lee_parte(zip_lector *z, const char *p)
{
	u32 n;
	u8 *x = zip_saca(z, p, &n);
	xml_doc *d;

	if (!x)
		return NULL;
	d = xml_lee((char *)x, n);
	so_suelta(x);
	return d;
}

/* la caja de un marcador de posición en el diseño o el patrón (el mismo tipo o idx) */
static int caja_ph(xml_doc *dx, const char *tipo, const char *idx, double *xywh)
{
	xml_nodo *t, *s;

	if (!dx)
		return 0;
	t = xml_camino(xml_raiz(dx), "p:cSld/p:spTree");
	if (!t)
		return 0;
	for (s = xml_primero(t); s; s = xml_sig(s, NULL)) {
		xml_nodo *ph = xml_camino(s, "p:nvSpPr/p:nvPr/p:ph"), *x;
		const char *ty, *ix;

		if (!ph)
			continue;
		ty = xml_atr(ph, "type");
		ix = xml_atr(ph, "idx");
		if (!ty)
			ty = "body";
		if (!((tipo && !strcmp(ty, tipo)) || (idx && ix && !strcmp(idx, ix)) || (tipo && !strcmp(tipo, "ctrTitle") && !strcmp(ty, "title"))))
			continue;
		x = xml_camino(s, "p:spPr/a:xfrm");
		if (x && xml_hijo(x, "a:off") && xml_hijo(x, "a:ext")) {
			xywh[0] = atof(xml_atr(xml_hijo(x, "a:off"), "x") ? xml_atr(xml_hijo(x, "a:off"), "x") : "0") / EMU;
			xywh[1] = atof(xml_atr(xml_hijo(x, "a:off"), "y") ? xml_atr(xml_hijo(x, "a:off"), "y") : "0") / EMU;
			xywh[2] = atof(xml_atr(xml_hijo(x, "a:ext"), "cx") ? xml_atr(xml_hijo(x, "a:ext"), "cx") : "0") / EMU;
			xywh[3] = atof(xml_atr(xml_hijo(x, "a:ext"), "cy") ? xml_atr(xml_hijo(x, "a:ext"), "cy") : "0") / EMU;
			return 1;
		}
	}
	return 0;
}

typedef struct {
	lam_doc *d;
	zip_lector *z;
	rels r;
	xml_doc *diseno, *patron;
	int k;
	/* la transformación de los grupos */
	double gx, gy, gsx, gsy;
} pptx_ctx;

static int lee_xfrm(xml_nodo *x, double *xywh)
{
	xml_nodo *o, *e;

	if (!x || !(o = xml_hijo(x, "a:off")) || !(e = xml_hijo(x, "a:ext")))
		return 0;
	xywh[0] = atof(xml_atr(o, "x") ? xml_atr(o, "x") : "0") / EMU;
	xywh[1] = atof(xml_atr(o, "y") ? xml_atr(o, "y") : "0") / EMU;
	xywh[2] = atof(xml_atr(e, "cx") ? xml_atr(e, "cx") : "0") / EMU;
	xywh[3] = atof(xml_atr(e, "cy") ? xml_atr(e, "cy") : "0") / EMU;
	return 1;
}

static void pon_caja(pptx_ctx *C, lam_obj *o, const double *v)
{
	o->x = C->gx + v[0] * C->gsx;
	o->y = C->gy + v[1] * C->gsy;
	o->an = v[2] * C->gsx;
	o->al = v[3] * C->gsy;
	if (o->an < 1)
		o->an = 1;
	if (o->al < 1)
		o->al = 1;
}

static void lee_relleno_borde(xml_nodo *sppr, lam_obj *o)
{
	xml_nodo *f, *ln;

	if (!sppr)
		return;
	if ((f = xml_hijo(sppr, "a:solidFill"))) {
		o->con_relleno = 1;
		color_de(f, &o->relleno);
	} else if (xml_hijo(sppr, "a:noFill"))
		o->con_relleno = 0;
	else if ((f = xml_hijo(sppr, "a:gradFill"))) {
		/* (un degradado: su primer color) */
		xml_nodo *gs = xml_camino(f, "a:gsLst/a:gs");

		if (gs) {
			o->con_relleno = 1;
			color_de(gs, &o->relleno);
		}
	}
	if ((ln = xml_hijo(sppr, "a:ln"))) {
		const char *w = xml_atr(ln, "w");

		if (xml_hijo(ln, "a:noFill"))
			o->grosor = 0;
		else {
			if ((f = xml_hijo(ln, "a:solidFill"))) {
				color_de(f, &o->borde);
				if (o->grosor <= 0)
					o->grosor = 0.75;
			}
			if (w && atof(w) > 0)
				o->grosor = atof(w) / EMU;
		}
	}
}

static int geom(const char *p)
{
	if (!p)
		return LF_RECT;
	if (!strcmp(p, "ellipse"))
		return LF_ELIPSE;
	if (!strcmp(p, "roundRect"))
		return LF_REDONDO;
	if (!strcmp(p, "triangle"))
		return LF_TRIANGULO;
	if (!strcmp(p, "diamond"))
		return LF_ROMBO;
	if (!strcmp(p, "rightArrow"))
		return LF_FLECHA;
	if (!strncmp(p, "star", 4))
		return LF_ESTRELLA;
	if (!strcmp(p, "line") || !strcmp(p, "straightConnector1"))
		return LF_LINEA;
	return LF_RECT;
}

/* el texto de un p:txBody (o de las notas) */
static void lee_txbody(xml_nodo *tx, lam_obj *o, bufer *b)
{
	xml_nodo *p, *bp;
	int primero = 1;

	if (!tx)
		return;
	if ((bp = xml_hijo(tx, "a:bodyPr")) && o) {
		const char *a = xml_atr(bp, "anchor"), *v;

		if (a)
			o->valin = !strcmp(a, "ctr") ? LV_MEDIO : !strcmp(a, "b") ? LV_ABAJO : LV_ARRIBA;
		if ((v = xml_atr(bp, "lIns")))
			o->margen = atof(v) / EMU;
		if (xml_hijo(bp, "a:normAutofit"))
			o->ajusta = 1;
	}
	for (p = xml_primero(tx); p; p = xml_sig(p, NULL)) {
		xml_nodo *pp, *r;
		int lvl = 0, k;

		if (!xml_es(p, "a:p"))
			continue;
		pp = xml_hijo(p, "a:pPr");
		if (pp && xml_atr(pp, "lvl"))
			lvl = atoi(xml_atr(pp, "lvl"));
		if (b->n)
			buf_c(b, '\n');
		for (k = 0; k < lvl && k < 4; k++)
			buf_c(b, '\t');
		if (o && pp) {
			const char *al = xml_atr(pp, "algn");

			if (primero && al)
				o->alin = !strcmp(al, "ctr") ? LA_CENTRO : !strcmp(al, "r") ? LA_DCHA : !strcmp(al, "just") ? LA_JUST : LA_IZQ;
			if (xml_hijo(pp, "a:buChar") || xml_hijo(pp, "a:buAutoNum"))
				o->vinetas = 1;
			if (xml_hijo(pp, "a:buNone") && primero)
				o->vinetas = 0;
		}
		for (r = xml_primero(p); r; r = xml_sig(r, NULL)) {
			if (xml_es(r, "a:r") || xml_es(r, "a:fld")) {
				xml_nodo *rp = xml_hijo(r, "a:rPr"), *t = xml_hijo(r, "a:t");

				if (o && primero && rp) {
					const char *v;
					xml_nodo *f;

					if ((v = xml_atr(rp, "sz")))
						o->tam = atoi(v) / 100.0;
					if ((v = xml_atr(rp, "b")))
						o->negrita = !strcmp(v, "1") || !strcmp(v, "true");
					if ((v = xml_atr(rp, "i")))
						o->cursiva = !strcmp(v, "1") || !strcmp(v, "true");
					if ((v = xml_atr(rp, "u")))
						o->subrayado = strcmp(v, "none") != 0;
					if ((f = xml_hijo(rp, "a:solidFill")))
						color_de(f, &o->color);
					if ((f = xml_hijo(rp, "a:latin")) && (v = xml_atr(f, "typeface")) && v[0] != '+')
						copia(o->familia, v, sizeof o->familia);
					primero = 0;
				}
				if (t)
					xml_texto(t, b);
			} else if (xml_es(r, "a:br"))
				buf_c(b, ' ');
		}
	}
}

static void lee_arbol(pptx_ctx *C, xml_nodo *arbol, int hondo);

static void lee_sp(pptx_ctx *C, xml_nodo *s)
{
	lam_doc *d = C->d;
	xml_nodo *ph = xml_camino(s, "p:nvSpPr/p:nvPr/p:ph"), *sppr = xml_hijo(s, "p:spPr"), *g, *tx = xml_hijo(s, "p:txBody");
	double v[4];
	const char *tipo = ph ? (xml_atr(ph, "type") ? xml_atr(ph, "type") : "body") : NULL;
	lam_obj *o;
	int es_texto, f = LF_RECT;

	if (tipo && (!strcmp(tipo, "sldNum") || !strcmp(tipo, "dt") || !strcmp(tipo, "ftr")))
		return;
	if (!lee_xfrm(sppr ? xml_hijo(sppr, "a:xfrm") : NULL, v)) {
		if (!ph || !(caja_ph(C->diseno, tipo, xml_atr(ph, "idx"), v) || caja_ph(C->patron, tipo, xml_atr(ph, "idx"), v)))
			return;
	}
	g = sppr ? xml_hijo(sppr, "a:prstGeom") : NULL;
	if (g)
		f = geom(xml_atr(g, "prst"));
	es_texto = ph || (xml_atr(xml_camino(s, "p:nvSpPr/p:cNvSpPr"), "txBox") != NULL);
	o = lam_obj_nuevo(d, C->k, es_texto ? LO_TEXTO : LO_FORMA);
	if (!o)
		return;
	pon_caja(C, o, v);
	o->forma = f;
	o->con_relleno = 0;
	o->grosor = 0;
	o->color = 0;
	o->margen = 7.2;
	o->tam = 18;
	if (tipo) {
		o->papel = !strcmp(tipo, "title") || !strcmp(tipo, "ctrTitle") ? LR_TITULO : !strcmp(tipo, "subTitle") ? LR_SUBTITULO : LR_CUERPO;
		o->tam = o->papel == LR_TITULO ? 44 : 28;
		if (o->papel == LR_CUERPO)
			o->vinetas = 1;
		if (o->papel == LR_TITULO && !strcmp(tipo, "ctrTitle"))
			o->alin = LA_CENTRO;
		if (o->papel == LR_SUBTITULO)
			o->alin = LA_CENTRO;
	}
	if (!es_texto) {
		/* (una forma sin decir nada: la del estilo de siempre) */
		if (xml_hijo(s, "p:style")) {
			o->con_relleno = 1;
			o->relleno = 0x4472C4;
			o->grosor = 1;
			o->borde = 0x2F528F;
			o->color = 0xFFFFFF;
		}
		o->alin = LA_CENTRO;
		o->valin = LV_MEDIO;
	}
	lee_relleno_borde(sppr, o);
	if (f == LF_LINEA) {
		o->con_relleno = 0;
		if (o->grosor <= 0)
			o->grosor = 1;
		if (sppr && xml_hijo(sppr, "a:xfrm")) {
			xml_nodo *x = xml_hijo(sppr, "a:xfrm");

			if (xml_atr(x, "flipH"))
				o->x += o->an, o->an = -o->an;
			if (xml_atr(x, "flipV"))
				o->y += o->al, o->al = -o->al;
		}
	}
	if (tx) {
		bufer b = { 0 };

		lee_txbody(tx, o, &b);
		buf_c(&b, 0);
		if (!b.mal && (es_texto || (b.d && b.d[0])))
			lam_obj_pon_texto(o, (char *)b.d);
		buf_suelta(&b);
	}
}

static void lee_pic(pptx_ctx *C, xml_nodo *s)
{
	xml_nodo *bl = xml_camino(s, "p:blipFill/a:blip");
	double v[4];
	lam_obj *o;
	const char *dest;

	if (!lee_xfrm(xml_camino(s, "p:spPr/a:xfrm"), v))
		return;
	o = lam_obj_nuevo(C->d, C->k, LO_IMAGEN);
	if (!o)
		return;
	pon_caja(C, o, v);
	dest = bl ? rel_dest(&C->r, xml_atr(bl, "r:embed")) : NULL;
	if (dest) {
		u32 n;
		u8 *dt = zip_saca(C->z, dest, &n);

		if (dt) {
			char ext[8], *p;

			extension(dest, ext);
			for (p = ext; *p; p++)
				if (*p >= 'A' && *p <= 'Z')
					*p += 32;
			o->img = lam_img_mete(C->d, dt, n, ext);
			so_suelta(dt);
		}
	}
	o = NULL;
}

static void lee_arbol(pptx_ctx *C, xml_nodo *arbol, int hondo)
{
	xml_nodo *s;

	if (hondo > 8)
		return;
	for (s = xml_primero(arbol); s; s = xml_sig(s, NULL)) {
		if (xml_es(s, "p:sp") || xml_es(s, "p:cxnSp"))
			lee_sp(C, s);
		else if (xml_es(s, "p:pic"))
			lee_pic(C, s);
		else if (xml_es(s, "p:grpSp")) {
			xml_nodo *x = xml_camino(s, "p:grpSpPr/a:xfrm"), *co, *ce;
			double v[4], gx = C->gx, gy = C->gy, sx = C->gsx, sy = C->gsy;

			if (lee_xfrm(x, v) && (co = xml_hijo(x, "a:chOff")) && (ce = xml_hijo(x, "a:chExt"))) {
				double cx = atof(xml_atr(co, "x") ? xml_atr(co, "x") : "0") / EMU, cy = atof(xml_atr(co, "y") ? xml_atr(co, "y") : "0") / EMU;
				double cw = atof(xml_atr(ce, "cx") ? xml_atr(ce, "cx") : "1") / EMU, ch = atof(xml_atr(ce, "cy") ? xml_atr(ce, "cy") : "1") / EMU;
				double ex = cw > 0 ? v[2] / cw : 1, ey = ch > 0 ? v[3] / ch : 1;

				/* lo de dentro: (x - chOff) * esc + off, y luego lo de fuera */
				C->gx = gx + (v[0] - cx * ex) * sx;
				C->gy = gy + (v[1] - cy * ey) * sy;
				C->gsx = sx * ex;
				C->gsy = sy * ey;
			}
			lee_arbol(C, s, hondo + 1);
			C->gx = gx;
			C->gy = gy;
			C->gsx = sx;
			C->gsy = sy;
		}
	}
}

static void lee_diapositiva(pptx_ctx *C, const char *parte)
{
	xml_doc *x = lee_parte(C->z, parte);
	xml_nodo *raiz, *arbol, *bg, *tr;
	lam_pag *p;
	const char *ds, *np;

	if (!x)
		return;
	C->k = lam_pag_nueva(C->d, -1);
	if (C->k < 0) {
		xml_suelta(x);
		return;
	}
	p = &C->d->p[C->k];
	p->fondo = p->fondo2 = 0xFFFFFF;
	p->degradado = 0;
	raiz = xml_raiz(x);
	if (xml_atr(raiz, "show") && !strcmp(xml_atr(raiz, "show"), "0"))
		p->oculta = 1;
	lee_rels(C->z, parte, &C->r);
	ds = rel_tipo(&C->r, "slideLayout");
	C->diseno = ds ? lee_parte(C->z, ds) : NULL;
	C->patron = NULL;
	if (ds) {
		rels r2;
		const char *pt;

		lee_rels(C->z, ds, &r2);
		pt = rel_tipo(&r2, "slideMaster");
		C->patron = pt ? lee_parte(C->z, pt) : NULL;
	}
	if ((bg = xml_camino(raiz, "p:cSld/p:bg/p:bgPr"))) {
		xml_nodo *f = xml_hijo(bg, "a:solidFill"), *g = xml_hijo(bg, "a:gradFill");

		if (f)
			color_de(f, &p->fondo), p->fondo2 = p->fondo;
		else if (g) {
			xml_nodo *gs = xml_camino(g, "a:gsLst/a:gs"), *g2 = gs ? xml_sig(gs, "a:gs") : NULL;

			if (gs)
				color_de(gs, &p->fondo);
			p->fondo2 = p->fondo;
			if (g2)
				color_de(g2, &p->fondo2);
			p->degradado = 1;
		}
	}
	if ((tr = xml_hijo(raiz, "p:transition")) || (tr = xml_camino(raiz, "mc:AlternateContent/mc:Fallback/p:transition"))) {
		xml_nodo *t = xml_primero(tr);

		p->transicion = !t ? LT_NINGUNA : xml_es(t, "p:fade") || xml_es(t, "p:dissolve") ? LT_FUNDIDO : xml_es(t, "p:push") || xml_es(t, "p:cover") || xml_es(t, "p:pull") ? LT_DESLIZA
			: xml_es(t, "p:wipe") || xml_es(t, "p:blinds") || xml_es(t, "p:split") ? LT_CORTINA : xml_es(t, "p:zoom") || xml_es(t, "p:circle") ? LT_ZOOM : LT_FUNDIDO;
	}
	arbol = xml_camino(raiz, "p:cSld/p:spTree");
	C->gx = C->gy = 0;
	C->gsx = C->gsy = 1;
	if (arbol)
		lee_arbol(C, arbol, 0);
	/* las notas */
	np = rel_tipo(&C->r, "notesSlide");
	if (np) {
		xml_doc *nx = lee_parte(C->z, np);
		xml_nodo *a = nx ? xml_camino(xml_raiz(nx), "p:cSld/p:spTree") : NULL, *s;

		for (s = a ? xml_primero(a) : NULL; s; s = xml_sig(s, NULL)) {
			xml_nodo *ph = xml_camino(s, "p:nvSpPr/p:nvPr/p:ph");

			const char *ty = ph ? xml_atr(ph, "type") : NULL;

			/* el cuerpo de las notas (o, sin marcador, el primer cuadro con texto:
			 * así lo deja LibreOffice a veces) */
			if (xml_hijo(s, "p:txBody") && ((ty && !strcmp(ty, "body")) || (!ph && !(p->notas && p->notas[0])))) {
				bufer b = { 0 };

				lee_txbody(xml_hijo(s, "p:txBody"), NULL, &b);
				buf_c(&b, 0);
				if (!b.mal && b.d[0]) {
					p = &C->d->p[C->k];
					free(p->notas);
					p->notas = strdup((char *)b.d);
				}
				buf_suelta(&b);
			}
		}
		if (nx)
			xml_suelta(nx);
	}
	if (C->diseno)
		xml_suelta(C->diseno);
	if (C->patron)
		xml_suelta(C->patron);
	C->diseno = C->patron = NULL;
	xml_suelta(x);
}

lam_doc *lam_lee_pptx(const u8 *datos, u32 n, const char **error)
{
	pptx_ctx C;
	xml_doc *pr;
	xml_nodo *raiz, *sz, *lst, *id;
	rels r;

	memset(&C, 0, sizeof C);
	C.z = zip_abre(datos, n);
	if (!C.z) {
		*error = "no es un .PPTX (no es un ZIP)";
		return NULL;
	}
	pr = lee_parte(C.z, "ppt/presentation.xml");
	if (!pr) {
		zip_cierra(C.z);
		*error = "no es un .PPTX (le falta ppt/presentation.xml)";
		return NULL;
	}
	C.d = lam_nuevo(LAM_PRESENTA, 960, 540);
	if (!C.d) {
		xml_suelta(pr);
		zip_cierra(C.z);
		*error = "no hay memoria";
		return NULL;
	}
	raiz = xml_raiz(pr);
	if ((sz = xml_hijo(raiz, "p:sldSz"))) {
		double w = atof(xml_atr(sz, "cx") ? xml_atr(sz, "cx") : "0") / EMU, h = atof(xml_atr(sz, "cy") ? xml_atr(sz, "cy") : "0") / EMU;

		if (w > 36 && h > 36 && w < 14400 && h < 14400) {
			C.d->an = w;
			C.d->al = h;
		}
	}
	lee_rels(C.z, "ppt/presentation.xml", &r);
	/* (hasta 16 relaciones en lee_rels: con muchas diapositivas, se leen
	 * las relaciones otra vez, a lo largo) */
	lst = xml_hijo(raiz, "p:sldIdLst");
	for (id = lst ? xml_primero(lst) : NULL; id; id = xml_sig(id, NULL)) {
		const char *rid = xml_atr(id, "r:id"), *dest = rel_dest(&r, rid);
		char ruta[200];

		if (!dest && rid) {
			/* la busca en el .rels entero */
			u32 rn;
			u8 *rx = zip_saca(C.z, "ppt/_rels/presentation.xml.rels", &rn);
			xml_doc *rd = rx ? xml_lee((char *)rx, rn) : NULL;
			xml_nodo *e;

			so_suelta(rx);
			for (e = rd ? xml_primero(xml_raiz(rd)) : NULL; e; e = xml_sig(e, NULL))
				if (xml_atr(e, "Id") && !strcmp(xml_atr(e, "Id"), rid) && xml_atr(e, "Target")) {
					ruta_junta("ppt/", xml_atr(e, "Target"), ruta, sizeof ruta);
					dest = ruta;
					break;
				}
			if (rd) {
				if (dest == ruta)
					lee_diapositiva(&C, ruta);
				xml_suelta(rd);
			}
			continue;
		}
		if (dest)
			lee_diapositiva(&C, dest);
		if (C.d->np > 2000)
			break;
	}
	xml_suelta(pr);
	zip_cierra(C.z);
	lam_sanea(C.d);
	return C.d;
}

/* ---- escribir ---- */
static void rgb(bufer *b, u32 c)
{
	buf_fmt(b, "<a:srgbClr val=\"%02X%02X%02X\"/>", (c >> 16) & 255, (c >> 8) & 255, c & 255);
}

static long emu(double pt)
{
	return (long)(pt * EMU + (pt >= 0 ? 0.5 : -0.5));
}

static const char *prst(int f)
{
	static const char *const t[LF_N] = { "rect", "roundRect", "ellipse", "triangle", "diamond", "rightArrow", "star5", "line" };

	return t[f >= 0 && f < LF_N ? f : 0];
}

static void txbody(bufer *b, const lam_obj *o, const char *etq)
{
	const char *t = o->texto ? o->texto : "";

	buf_fmt(b, "<%s><a:bodyPr wrap=\"square\" lIns=\"%ld\" tIns=\"%ld\" rIns=\"%ld\" bIns=\"%ld\" anchor=\"%s\"%s>%s</a:bodyPr><a:lstStyle/>", etq,
		emu(o->margen), emu(o->margen), emu(o->margen), emu(o->margen),
		o->valin == LV_MEDIO ? "ctr" : o->valin == LV_ABAJO ? "b" : "t", o->columnas > 1 ? "" : "", o->ajusta ? "<a:normAutofit/>" : "<a:noAutofit/>");
	for (;;) {
		const char *f = strchr(t, '\n');
		u32 n = f ? (u32)(f - t) : (u32)strlen(t);
		int nivel = 0;

		while (nivel < (int)n && t[nivel] == '\t' && nivel < 4)
			nivel++;
		buf_fmt(b, "<a:p><a:pPr algn=\"%s\"%s", o->alin == LA_CENTRO ? "ctr" : o->alin == LA_DCHA ? "r" : o->alin == LA_JUST ? "just" : "l", "");
		if (nivel)
			buf_fmt(b, " lvl=\"%d\"", nivel);
		if (o->vinetas)
			buf_fmt(b, " marL=\"%ld\" indent=\"%ld\"><a:buFont typeface=\"Arial\"/><a:buChar char=\"%s\"/></a:pPr>",
				emu(o->tam * (1.1 + nivel * 1.4)), -emu(o->tam * 1.1), nivel == 0 ? "\xe2\x80\xa2" : nivel == 1 ? "\xe2\x80\x93" : "\xe2\x96\xaa");
		else
			buf_txt(b, "><a:buNone/></a:pPr>");
		buf_fmt(b, "<a:r><a:rPr lang=\"es-ES\" sz=\"%d\" b=\"%d\" i=\"%d\"%s dirty=\"0\"><a:solidFill>", (int)(o->tam * 100 + 0.5), o->negrita, o->cursiva,
			o->subrayado ? " u=\"sng\"" : "");
		rgb(b, o->color);
		buf_txt(b, "</a:solidFill><a:latin typeface=\"");
		buf_xml(b, o->familia, (u32)strlen(o->familia));
		buf_txt(b, "\"/></a:rPr><a:t>");
		buf_xml(b, t + nivel, n - nivel);
		buf_txt(b, "</a:t></a:r></a:p>");
		if (!f)
			break;
		t = f + 1;
	}
	buf_fmt(b, "</%s>", etq);
}

static const char NS_P[] = " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
	" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
	" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"";
#define REL_NS "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
#define XML_DECL "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
#define ARBOL_VACIO "<p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>"

static const char TEMA[] = XML_DECL "<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"Hispa\"><a:themeElements>"
	"<a:clrScheme name=\"Hispa\"><a:dk1><a:srgbClr val=\"000000\"/></a:dk1><a:lt1><a:srgbClr val=\"FFFFFF\"/></a:lt1><a:dk2><a:srgbClr val=\"1A212B\"/></a:dk2>"
	"<a:lt2><a:srgbClr val=\"EEF1F5\"/></a:lt2><a:accent1><a:srgbClr val=\"1F5FC4\"/></a:accent1><a:accent2><a:srgbClr val=\"C8102E\"/></a:accent2>"
	"<a:accent3><a:srgbClr val=\"2F7D46\"/></a:accent3><a:accent4><a:srgbClr val=\"B5651D\"/></a:accent4><a:accent5><a:srgbClr val=\"5D6876\"/></a:accent5>"
	"<a:accent6><a:srgbClr val=\"8B5CF6\"/></a:accent6><a:hlink><a:srgbClr val=\"1F5FC4\"/></a:hlink><a:folHlink><a:srgbClr val=\"5D3FA8\"/></a:folHlink></a:clrScheme>"
	"<a:fontScheme name=\"Hispa\"><a:majorFont><a:latin typeface=\"DejaVu Sans\"/><a:ea typeface=\"\"/><a:cs typeface=\"\"/></a:majorFont>"
	"<a:minorFont><a:latin typeface=\"DejaVu Sans\"/><a:ea typeface=\"\"/><a:cs typeface=\"\"/></a:minorFont></a:fontScheme>"
	"<a:fmtScheme name=\"Hispa\"><a:fillStyleLst><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill>"
	"<a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:fillStyleLst><a:lnStyleLst><a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:ln>"
	"<a:ln w=\"25400\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:ln><a:ln w=\"38100\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:ln></a:lnStyleLst>"
	"<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>"
	"<a:bgFillStyleLst><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:bgFillStyleLst>"
	"</a:fmtScheme></a:themeElements><a:objectDefaults/><a:extraClrSchemeLst/></a:theme>";

static const char *ext_mime(const char *e)
{
	return !strcmp(e, "jpg") || !strcmp(e, "jpeg") ? "image/jpeg" : !strcmp(e, "gif") ? "image/gif" : !strcmp(e, "bmp") ? "image/bmp" : "image/png";
}

static void mete(zip_escritor *z, const char *n, bufer *b)
{
	zip_mete(z, n, b->d, b->n, 0);
	buf_suelta(b);
}

int lam_escribe_pptx(const lam_doc *d, bufer *out)
{
	zip_escritor *z = zip_nuevo();
	bufer b = { 0 };
	int k, j, hay_notas = 0;
	char n[80];

	if (!z)
		return -1;
	for (k = 0; k < d->np; k++)
		if (d->p[k].notas && d->p[k].notas[0])
			hay_notas = 1;
	/* [Content_Types].xml */
	buf_txt(&b, XML_DECL "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Default Extension=\"png\" ContentType=\"image/png\"/><Default Extension=\"jpg\" ContentType=\"image/jpeg\"/>"
		"<Default Extension=\"jpeg\" ContentType=\"image/jpeg\"/><Default Extension=\"gif\" ContentType=\"image/gif\"/><Default Extension=\"bmp\" ContentType=\"image/bmp\"/>"
		"<Override PartName=\"/ppt/presentation.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml\"/>"
		"<Override PartName=\"/ppt/slideMasters/slideMaster1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml\"/>"
		"<Override PartName=\"/ppt/slideLayouts/slideLayout1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml\"/>"
		"<Override PartName=\"/ppt/theme/theme1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.theme+xml\"/>"
		"<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
		"<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>");
	if (hay_notas)
		buf_txt(&b, "<Override PartName=\"/ppt/notesMasters/notesMaster1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.notesMaster+xml\"/>"
			"<Override PartName=\"/ppt/theme/theme2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.theme+xml\"/>");
	for (k = 0; k < d->np; k++) {
		buf_fmt(&b, "<Override PartName=\"/ppt/slides/slide%d.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slide+xml\"/>", k + 1);
		if (d->p[k].notas && d->p[k].notas[0])
			buf_fmt(&b, "<Override PartName=\"/ppt/notesSlides/notesSlide%d.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml\"/>", k + 1);
	}
	buf_txt(&b, "</Types>");
	mete(z, "[Content_Types].xml", &b);
	buf_txt(&b, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"" REL_NS "/officeDocument\" Target=\"ppt/presentation.xml\"/>"
		"<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
		"<Relationship Id=\"rId3\" Type=\"" REL_NS "/extended-properties\" Target=\"docProps/app.xml\"/></Relationships>");
	mete(z, "_rels/.rels", &b);
	buf_txt(&b, XML_DECL "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\">");
	if (d->titulo[0])
		xml_pon_elem(&b, "dc:title", d->titulo);
	if (d->autor[0])
		xml_pon_elem(&b, "dc:creator", d->autor);
	buf_txt(&b, "</cp:coreProperties>");
	mete(z, "docProps/core.xml", &b);
	buf_fmt(&b, XML_DECL "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\"><Application>" OFI_SISTEMA " Presentaciones</Application><Slides>%d</Slides></Properties>", d->np);
	mete(z, "docProps/app.xml", &b);
	/* la presentación */
	buf_fmt(&b, XML_DECL "<p:presentation%s saveSubsetFonts=\"1\"><p:sldMasterIdLst><p:sldMasterId id=\"2147483648\" r:id=\"rId1\"/></p:sldMasterIdLst>", NS_P);
	if (hay_notas)
		buf_txt(&b, "<p:notesMasterIdLst><p:notesMasterId r:id=\"rId3\"/></p:notesMasterIdLst>");
	buf_txt(&b, "<p:sldIdLst>");
	for (k = 0; k < d->np; k++)
		buf_fmt(&b, "<p:sldId id=\"%d\" r:id=\"rId%d\"/>", 256 + k, 10 + k);
	buf_fmt(&b, "</p:sldIdLst><p:sldSz cx=\"%ld\" cy=\"%ld\"/><p:notesSz cx=\"6858000\" cy=\"9144000\"/></p:presentation>", emu(d->an), emu(d->al));
	mete(z, "ppt/presentation.xml", &b);
	buf_txt(&b, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"" REL_NS "/slideMaster\" Target=\"slideMasters/slideMaster1.xml\"/>"
		"<Relationship Id=\"rId2\" Type=\"" REL_NS "/theme\" Target=\"theme/theme1.xml\"/>");
	if (hay_notas)
		buf_txt(&b, "<Relationship Id=\"rId3\" Type=\"" REL_NS "/notesMaster\" Target=\"notesMasters/notesMaster1.xml\"/>");
	for (k = 0; k < d->np; k++)
		buf_fmt(&b, "<Relationship Id=\"rId%d\" Type=\"" REL_NS "/slide\" Target=\"slides/slide%d.xml\"/>", 10 + k, k + 1);
	buf_txt(&b, "</Relationships>");
	mete(z, "ppt/_rels/presentation.xml.rels", &b);
	/* el patrón, el diseño (en blanco) y el tema */
	buf_fmt(&b, XML_DECL "<p:sldMaster%s><p:cSld><p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill><a:effectLst/></p:bgPr></p:bg><p:spTree>" ARBOL_VACIO "</p:spTree></p:cSld>"
		"<p:clrMap bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/>"
		"<p:sldLayoutIdLst><p:sldLayoutId id=\"2147483649\" r:id=\"rId1\"/></p:sldLayoutIdLst></p:sldMaster>", NS_P);
	mete(z, "ppt/slideMasters/slideMaster1.xml", &b);
	buf_txt(&b, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"" REL_NS "/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/>"
		"<Relationship Id=\"rId2\" Type=\"" REL_NS "/theme\" Target=\"../theme/theme1.xml\"/></Relationships>");
	mete(z, "ppt/slideMasters/_rels/slideMaster1.xml.rels", &b);
	buf_fmt(&b, XML_DECL "<p:sldLayout%s type=\"blank\" preserve=\"1\"><p:cSld name=\"En blanco\"><p:spTree>" ARBOL_VACIO "</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sldLayout>", NS_P);
	mete(z, "ppt/slideLayouts/slideLayout1.xml", &b);
	buf_txt(&b, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"" REL_NS "/slideMaster\" Target=\"../slideMasters/slideMaster1.xml\"/></Relationships>");
	mete(z, "ppt/slideLayouts/_rels/slideLayout1.xml.rels", &b);
	zip_mete(z, "ppt/theme/theme1.xml", TEMA, (u32)strlen(TEMA), 0);
	if (hay_notas) {
		zip_mete(z, "ppt/theme/theme2.xml", TEMA, (u32)strlen(TEMA), 0);
		buf_fmt(&b, XML_DECL "<p:notesMaster%s><p:cSld><p:spTree>" ARBOL_VACIO "</p:spTree></p:cSld>"
			"<p:clrMap bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/></p:notesMaster>", NS_P);
		mete(z, "ppt/notesMasters/notesMaster1.xml", &b);
		buf_txt(&b, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
			"<Relationship Id=\"rId1\" Type=\"" REL_NS "/theme\" Target=\"../theme/theme2.xml\"/></Relationships>");
		mete(z, "ppt/notesMasters/_rels/notesMaster1.xml.rels", &b);
	}
	/* las imágenes */
	for (k = 0; k < d->nimg; k++) {
		snprintf(n, sizeof n, "ppt/media/imagen%d.%s", k, d->img[k].ext);
		zip_mete(z, n, d->img[k].datos, d->img[k].n, 1);
	}
	(void)ext_mime;
	/* las diapositivas */
	for (k = 0; k < d->np; k++) {
		const lam_pag *p = &d->p[k];
		bufer r = { 0 };
		int nid = 2;

		buf_fmt(&b, XML_DECL "<p:sld%s%s><p:cSld><p:bg><p:bgPr>", NS_P, p->oculta ? " show=\"0\"" : "");
		if (p->degradado && p->fondo != p->fondo2) {
			buf_txt(&b, "<a:gradFill rotWithShape=\"1\"><a:gsLst><a:gs pos=\"0\">");
			rgb(&b, p->fondo);
			buf_txt(&b, "</a:gs><a:gs pos=\"100000\">");
			rgb(&b, p->fondo2);
			buf_txt(&b, "</a:gs></a:gsLst><a:lin ang=\"5400000\" scaled=\"0\"/></a:gradFill>");
		} else {
			buf_txt(&b, "<a:solidFill>");
			rgb(&b, p->fondo);
			buf_txt(&b, "</a:solidFill>");
		}
		buf_txt(&b, "<a:effectLst/></p:bgPr></p:bg><p:spTree>" ARBOL_VACIO);
		buf_txt(&r, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
			"<Relationship Id=\"rId1\" Type=\"" REL_NS "/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/>");
		if (p->notas && p->notas[0])
			buf_fmt(&r, "<Relationship Id=\"rId2\" Type=\"" REL_NS "/notesSlide\" Target=\"../notesSlides/notesSlide%d.xml\"/>", k + 1);
		for (j = 0; j < p->n; j++) {
			const lam_obj *o = &p->o[j];
			double x = o->x, y = o->y, an = o->an, al = o->al;
			int fh = 0, fv = 0;

			if (an < 0)
				x += an, an = -an, fh = 1;
			if (al < 0)
				y += al, al = -al, fv = 1;
			if (o->tipo == LO_IMAGEN) {
				if (o->img < 0 || o->img >= d->nimg)
					continue;
				buf_fmt(&r, "<Relationship Id=\"rIdI%d\" Type=\"" REL_NS "/image\" Target=\"../media/imagen%d.%s\"/>", j, o->img, d->img[o->img].ext);
				buf_fmt(&b, "<p:pic><p:nvPicPr><p:cNvPr id=\"%d\" name=\"Imagen %d\"/><p:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></p:cNvPicPr><p:nvPr/></p:nvPicPr>"
					"<p:blipFill><a:blip r:embed=\"rIdI%d\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>"
					"<p:spPr><a:xfrm><a:off x=\"%ld\" y=\"%ld\"/><a:ext cx=\"%ld\" cy=\"%ld\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>",
					nid, nid, j, emu(x), emu(y), emu(an), emu(al));
				nid++;
				if (o->grosor > 0) {
					buf_fmt(&b, "<a:ln w=\"%ld\"><a:solidFill>", emu(o->grosor));
					rgb(&b, o->borde);
					buf_txt(&b, "</a:solidFill></a:ln>");
				}
				buf_txt(&b, "</p:spPr></p:pic>");
				continue;
			}
			if (o->tipo == LO_FORMA && o->forma == LF_LINEA) {
				buf_fmt(&b, "<p:cxnSp><p:nvCxnSpPr><p:cNvPr id=\"%d\" name=\"Línea %d\"/><p:cNvCxnSpPr/><p:nvPr/></p:nvCxnSpPr>"
					"<p:spPr><a:xfrm%s%s><a:off x=\"%ld\" y=\"%ld\"/><a:ext cx=\"%ld\" cy=\"%ld\"/></a:xfrm><a:prstGeom prst=\"line\"><a:avLst/></a:prstGeom>"
					"<a:ln w=\"%ld\"><a:solidFill>", nid, nid, fh ? " flipH=\"1\"" : "", fv ? " flipV=\"1\"" : "", emu(x), emu(y), emu(an), emu(al), emu(o->grosor));
				rgb(&b, o->borde);
				buf_txt(&b, "</a:solidFill></a:ln></p:spPr></p:cxnSp>");
				nid++;
				continue;
			}
			buf_fmt(&b, "<p:sp><p:nvSpPr><p:cNvPr id=\"%d\" name=\"%s %d\"/><p:cNvSpPr%s/><p:nvPr", nid,
				o->tipo == LO_TEXTO ? "Texto" : "Forma", nid, o->tipo == LO_TEXTO && o->papel == LR_LIBRE ? " txBox=\"1\"" : "");
			if (o->tipo == LO_TEXTO && o->papel != LR_LIBRE)
				buf_fmt(&b, "><p:ph type=\"%s\"%s/></p:nvPr></p:nvSpPr>", o->papel == LR_TITULO ? "title" : o->papel == LR_SUBTITULO ? "subTitle" : "body",
					o->papel == LR_TITULO ? "" : " idx=\"1\"");
			else
				buf_txt(&b, "/></p:nvSpPr>");
			buf_fmt(&b, "<p:spPr><a:xfrm><a:off x=\"%ld\" y=\"%ld\"/><a:ext cx=\"%ld\" cy=\"%ld\"/></a:xfrm><a:prstGeom prst=\"%s\"><a:avLst/></a:prstGeom>",
				emu(x), emu(y), emu(an), emu(al), o->tipo == LO_TEXTO ? "rect" : prst(o->forma));
			if (o->con_relleno) {
				buf_txt(&b, "<a:solidFill>");
				rgb(&b, o->relleno);
				buf_txt(&b, "</a:solidFill>");
			} else
				buf_txt(&b, "<a:noFill/>");
			if (o->grosor > 0) {
				buf_fmt(&b, "<a:ln w=\"%ld\"><a:solidFill>", emu(o->grosor));
				rgb(&b, o->borde);
				buf_txt(&b, "</a:solidFill></a:ln>");
			} else
				buf_txt(&b, "<a:ln><a:noFill/></a:ln>");
			buf_txt(&b, "</p:spPr>");
			txbody(&b, o, "p:txBody");
			buf_txt(&b, "</p:sp>");
			nid++;
		}
		buf_txt(&b, "</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>");
		switch (p->transicion) {
		case LT_FUNDIDO: buf_txt(&b, "<p:transition spd=\"med\"><p:fade/></p:transition>"); break;
		case LT_DESLIZA: buf_txt(&b, "<p:transition spd=\"med\"><p:push dir=\"l\"/></p:transition>"); break;
		case LT_CORTINA: buf_txt(&b, "<p:transition spd=\"med\"><p:wipe dir=\"r\"/></p:transition>"); break;
		case LT_ZOOM: buf_txt(&b, "<p:transition spd=\"med\"><p:zoom/></p:transition>"); break;
		}
		buf_txt(&b, "</p:sld>");
		snprintf(n, sizeof n, "ppt/slides/slide%d.xml", k + 1);
		mete(z, n, &b);
		buf_txt(&r, "</Relationships>");
		snprintf(n, sizeof n, "ppt/slides/_rels/slide%d.xml.rels", k + 1);
		mete(z, n, &r);
		if (p->notas && p->notas[0]) {
			lam_obj no;

			memset(&no, 0, sizeof no);
			no.texto = p->notas;
			no.tam = 12;
			copia(no.familia, "DejaVu Sans", sizeof no.familia);
			no.margen = 7.2;
			buf_fmt(&b, XML_DECL "<p:notes%s><p:cSld><p:spTree>" ARBOL_VACIO
				"<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"Notas\"/><p:cNvSpPr><a:spLocks noGrp=\"1\"/></p:cNvSpPr><p:nvPr><p:ph type=\"body\" idx=\"1\"/></p:nvPr></p:nvSpPr>"
				"<p:spPr><a:xfrm><a:off x=\"685800\" y=\"4400550\"/><a:ext cx=\"5486400\" cy=\"3600450\"/></a:xfrm></p:spPr>", NS_P);
			txbody(&b, &no, "p:txBody");
			buf_txt(&b, "</p:sp></p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:notes>");
			snprintf(n, sizeof n, "ppt/notesSlides/notesSlide%d.xml", k + 1);
			mete(z, n, &b);
			buf_fmt(&b, XML_DECL "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
				"<Relationship Id=\"rId1\" Type=\"" REL_NS "/notesMaster\" Target=\"../notesMasters/notesMaster1.xml\"/>"
				"<Relationship Id=\"rId2\" Type=\"" REL_NS "/slide\" Target=\"../slides/slide%d.xml\"/></Relationships>", k + 1);
			snprintf(n, sizeof n, "ppt/notesSlides/_rels/notesSlide%d.xml.rels", k + 1);
			mete(z, n, &b);
		}
	}
	return zip_acaba(z, out);
}
