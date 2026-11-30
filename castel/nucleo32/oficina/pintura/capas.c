/* capas.c - Pintura 64: las capas (capas.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "pintura.h"
#include "capas.h"
#include "formatos.h"
#include "operaciones.h"
#include "zip.h"
#include "xml.h"

static capa_t C[CAPAS_MAX];
static int n_capas, activa;
static u32 siguiente_id = 1;

/* ---- lo básico ---- */
lamina *capas_lamina(int i)
{
	if (i == activa)
		return &P.img;
	return i >= 0 && i < n_capas ? &C[i].img : NULL;
}

int capas_n(void)
{
	return n_capas ? n_capas : 1;
}

int capas_activa(void)
{
	return activa;
}

const capa_t *capas_capa(int i)
{
	return i >= 0 && i < n_capas ? &C[i] : NULL;
}

int capas_simple(void)
{
	return n_capas <= 1 && (!n_capas || (C[0].visible && C[0].opacidad == 255));
}

/* la activa, a la pila (P.img queda vacía) y al revés */
static void aparca(void)
{
	C[activa].img = P.img;
	memset(&P.img, 0, sizeof P.img);
}

static void saca(void)
{
	P.img = C[activa].img;
	memset(&C[activa].img, 0, sizeof C[activa].img);
	his_lamina(&P.img, 0);
	his_capa(activa);
}

static u8 *serializa(int completo, u32 *n);
static int restaura(const u8 *d, u32 n, int completo);

static void pon_capa(capa_t *c, const char *nombre)
{
	copia(c->nombre, nombre, sizeof c->nombre);
	c->visible = 1;
	c->opacidad = 255;
	c->id = siguiente_id++;
}

void capas_inicia(void)
{
	int i;

	for (i = 0; i < n_capas; i++)
		if (i != activa)
			lam_suelta(&C[i].img);
	memset(C, 0, sizeof C);
	n_capas = 1;
	activa = 0;
	pon_capa(&C[0], "Fondo");
	his_capa(0);
	his_documento_funciones(serializa, restaura);
}

void capas_suelta(void)
{
	int i;

	for (i = 0; i < n_capas; i++)
		if (i != activa)
			lam_suelta(&C[i].img);
	n_capas = 0;
	activa = 0;
}

u32 capas_punto(int x, int y)
{
	u32 r = 0;
	int i;

	for (i = 0; i < n_capas; i++) {
		const lamina *l;

		if (!C[i].visible || !C[i].opacidad)
			continue;
		l = capas_lamina(i);
		if (!l->p || x >= l->an || y >= l->al)
			continue;
		r = lam_sobre(r, l->p[(size_t)y * l->an + x], C[i].opacidad);
	}
	return r;
}

int capas_plana(lamina *d)
{
	int x, y;

	if (!lam_nueva(d, P.img.an, P.img.al, 0))
		return 0;
	if (capas_simple() || !n_capas) {
		memcpy(d->p, P.img.p, (size_t)P.img.an * P.img.al * 4);
		return 1;
	}
	for (y = 0; y < d->al; y++)
		for (x = 0; x < d->an; x++)
			d->p[(size_t)y * d->an + x] = capas_punto(x, y);
	return 1;
}

void capas_elige(int i)
{
	if (i < 0 || i >= n_capas || i == activa)
		return;
	herr_fija();
	sel_nada();
	aparca();
	activa = i;
	saca();
	dice("pintura: capa activa %d («%s»)", i + 1, C[i].nombre);
	pin_aviso("Capa activa: %s", C[i].nombre);
	pin_repinta_todo();
}

/* ---- lo de deshacer: todo lo de las capas, en un bloque ----
 * «HCP1», n, activa, an, al, completo; por capa: id, visible, opacidad, el
 * nombre (64); y, con «completo», sus puntos */
#define CAB 24
#define POR (4 + 1 + 1 + 64)

static void pon32(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
	p[2] = (u8)(v >> 16);
	p[3] = (u8)(v >> 24);
}

static u32 lee32(const u8 *p)
{
	return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static u8 *serializa(int completo, u32 *n)
{
	u32 px = (u32)P.img.an * (u32)P.img.al * 4, t = CAB + (u32)n_capas * POR + (completo ? (u32)n_capas * px : 0), k;
	u8 *d = so_pide(t), *q;
	int i;

	if (!d)
		return NULL;
	memcpy(d, "HCP1", 4);
	pon32(d + 4, (u32)n_capas);
	pon32(d + 8, (u32)activa);
	pon32(d + 12, (u32)P.img.an);
	pon32(d + 16, (u32)P.img.al);
	pon32(d + 20, (u32)completo);
	q = d + CAB;
	for (i = 0; i < n_capas; i++) {
		pon32(q, C[i].id);
		q[4] = (u8)C[i].visible;
		q[5] = (u8)C[i].opacidad;
		memcpy(q + 6, C[i].nombre, 64);
		q += POR;
	}
	if (completo)
		for (i = 0; i < n_capas; i++) {
			const lamina *l = capas_lamina(i);

			memcpy(q, l->p, px);
			q += px;
		}
	k = (u32)(q - d);
	*n = k;
	return d;
}

static int restaura(const u8 *d, u32 n, int completo)
{
	int nn, na, an, al, i, j;
	const u8 *q;
	u32 px;

	if (n < CAB || memcmp(d, "HCP1", 4))
		return 0;
	nn = (int)lee32(d + 4);
	na = (int)lee32(d + 8);
	an = (int)lee32(d + 12);
	al = (int)lee32(d + 16);
	if (nn < 1 || nn > CAPAS_MAX || na < 0 || na >= nn || an < 1 || al < 1)
		return 0;
	px = (u32)an * (u32)al * 4;
	if (n < CAB + (u32)nn * POR + (completo ? (u32)nn * px : 0))
		return 0;
	q = d + CAB;
	if (completo) {
		capa_t N[CAPAS_MAX];

		memset(N, 0, sizeof N);
		for (i = 0; i < nn; i++) {
			if (!lam_nueva(&N[i].img, an, al, 0)) {
				for (j = 0; j < i; j++)
					lam_suelta(&N[j].img);
				return 0;
			}
			N[i].id = lee32(q + (u32)i * POR);
			N[i].visible = q[(u32)i * POR + 4];
			N[i].opacidad = q[(u32)i * POR + 5];
			memcpy(N[i].nombre, q + (u32)i * POR + 6, 64);
			N[i].nombre[63] = 0;
			memcpy(N[i].img.p, q + (u32)nn * POR + (u32)i * px, px);
		}
		aparca();
		for (i = 0; i < n_capas; i++)
			lam_suelta(&C[i].img);
		memcpy(C, N, sizeof C);
		n_capas = nn;
		activa = na;
		saca();
		return 1;
	}
	/* solo lo de cada capa y su orden (las mismas, por su id) */
	if (nn != n_capas)
		return 0;
	{
		capa_t N[CAPAS_MAX];

		aparca();
		for (i = 0; i < nn; i++) {
			u32 id = lee32(q + (u32)i * POR);

			for (j = 0; j < n_capas; j++)
				if (C[j].id == id)
					break;
			if (j == n_capas) {
				saca();
				return 0;
			}
			N[i] = C[j];
			N[i].visible = q[(u32)i * POR + 4];
			N[i].opacidad = q[(u32)i * POR + 5];
			memcpy(N[i].nombre, q + (u32)i * POR + 6, 64);
			N[i].nombre[63] = 0;
		}
		memcpy(C, N, sizeof N[0] * (size_t)nn);
		activa = na;
		saca();
	}
	return 1;
}

/* antes de cambiar lo de las capas: lo pendiente, fijado; y el paso */
static int antes(const char *nombre, int completo)
{
	herr_fija();
	sel_nada();
	if (!his_documento(nombre, completo))
		dice("pintura: «%s» no se podrá deshacer (no hay memoria)", nombre);
	return 1;
}

static void despues(const char *que)
{
	P.cambiado = 1;
	pin_titulo();
	pin_aviso("%s", que);
	dice("pintura: capas: %s (%d capas; la activa, %d «%s»)", que, n_capas, activa + 1, C[activa].nombre);
	pin_repinta_todo();
}

static void nombre_libre(char *d, u32 cabe)
{
	int k, i, usado;

	for (k = n_capas + 1; k < 1000; k++) {
		fmt(d, cabe, "Capa %d", k);
		usado = 0;
		for (i = 0; i < n_capas; i++)
			if (iguales(C[i].nombre, d))
				usado = 1;
		if (!usado)
			return;
	}
}

/* mete «l» encima de la activa y la hace activa */
static void mete_encima(lamina *l, const char *nombre)
{
	int i;

	aparca();
	for (i = n_capas; i > activa + 1; i--)
		C[i] = C[i - 1];
	memset(&C[activa + 1], 0, sizeof C[0]);
	pon_capa(&C[activa + 1], nombre);
	C[activa + 1].img = *l;
	n_capas++;
	activa++;
	saca();
}

int capas_nueva(void)
{
	lamina l;
	char n[64];

	if (n_capas >= CAPAS_MAX) {
		pin_aviso("Ya hay %d capas: no caben más", CAPAS_MAX);
		return 0;
	}
	if (!lam_nueva(&l, P.img.an, P.img.al, 0)) {
		pin_aviso("No hay memoria para otra capa");
		return 0;
	}
	antes("Capa nueva", 1);
	nombre_libre(n, sizeof n);
	mete_encima(&l, n);
	despues("Capa nueva (transparente), encima de la de antes");
	return 1;
}

int capas_duplica(void)
{
	lamina l;
	char n[64];
	int op, vis;

	if (n_capas >= CAPAS_MAX) {
		pin_aviso("Ya hay %d capas: no caben más", CAPAS_MAX);
		return 0;
	}
	herr_fija();
	if (!lam_nueva(&l, P.img.an, P.img.al, 0)) {
		pin_aviso("No hay memoria para duplicar la capa");
		return 0;
	}
	memcpy(l.p, P.img.p, (size_t)P.img.an * P.img.al * 4);
	antes("Duplicar la capa", 1);
	fmt(n, sizeof n, "%s (copia)", C[activa].nombre);
	op = C[activa].opacidad;
	vis = C[activa].visible;
	mete_encima(&l, n);
	C[activa].opacidad = op;
	C[activa].visible = vis;
	despues("Capa duplicada");
	return 1;
}

int capas_borra(void)
{
	int i;

	if (n_capas <= 1) {
		pin_aviso("Es la única capa: no se puede borrar");
		return 0;
	}
	antes("Borrar la capa", 1);
	lam_suelta(&P.img);
	for (i = activa; i < n_capas - 1; i++)
		C[i] = C[i + 1];
	memset(&C[n_capas - 1], 0, sizeof C[0]);
	n_capas--;
	if (activa >= n_capas)
		activa = n_capas - 1;
	saca();
	despues("Capa borrada");
	return 1;
}

static int mueve(int a)
{
	capa_t t;
	int sube = a > activa;

	if (a < 0 || a >= n_capas)
		return 0;
	antes(sube ? "Subir la capa" : "Bajar la capa", 0);
	aparca();
	t = C[a];
	C[a] = C[activa];
	C[activa] = t;
	activa = a;
	saca();
	despues(sube ? "Capa subida" : "Capa bajada");
	return 1;
}

int capas_sube(void)
{
	if (activa >= n_capas - 1) {
		pin_aviso("Ya es la de arriba del todo");
		return 0;
	}
	return mueve(activa + 1);
}

int capas_baja(void)
{
	if (activa <= 0) {
		pin_aviso("Ya es la de abajo del todo");
		return 0;
	}
	return mueve(activa - 1);
}

int capas_combina_abajo(void)
{
	lamina *ab;
	u32 i, np;
	int k;

	if (activa <= 0) {
		pin_aviso("No hay ninguna capa debajo con que combinarla");
		return 0;
	}
	antes("Combinar hacia abajo", 1);
	ab = &C[activa - 1].img;
	np = (u32)P.img.an * (u32)P.img.al;
	if (C[activa].visible)
		for (i = 0; i < np; i++)
			ab->p[i] = lam_sobre(ab->p[i], P.img.p[i], C[activa].opacidad);
	lam_suelta(&P.img);
	for (k = activa; k < n_capas - 1; k++)
		C[k] = C[k + 1];
	memset(&C[n_capas - 1], 0, sizeof C[0]);
	n_capas--;
	activa--;
	saca();
	despues("Capa combinada con la de debajo");
	return 1;
}

int capas_aplana(void)
{
	lamina l;
	int i;

	if (n_capas <= 1 && capas_simple()) {
		pin_aviso("La imagen ya tiene una sola capa");
		return 0;
	}
	herr_fija();
	if (!capas_plana(&l)) {
		pin_aviso("No hay memoria para aplanar la imagen");
		return 0;
	}
	antes("Aplanar la imagen", 1);
	aparca();
	for (i = 0; i < n_capas; i++)
		lam_suelta(&C[i].img);
	memset(C, 0, sizeof C);
	n_capas = 1;
	activa = 0;
	pon_capa(&C[0], "Fondo");
	C[0].img = l;
	saca();
	despues("Imagen aplanada: una sola capa");
	return 1;
}

int capas_visible(int i, int si)
{
	if (i < 0 || i >= n_capas || C[i].visible == !!si)
		return 0;
	antes(si ? "Enseñar la capa" : "Ocultar la capa", 0);
	C[i].visible = !!si;
	despues(si ? "Capa visible" : "Capa oculta (no se ve ni se guarda en PNG, JPG ni WebP)");
	return 1;
}

int capas_opacidad(int i, int op)
{
	char t[64];

	if (op < 0)
		op = 0;
	if (op > 255)
		op = 255;
	if (i < 0 || i >= n_capas || C[i].opacidad == op)
		return 0;
	antes("Opacidad de la capa", 0);
	C[i].opacidad = op;
	fmt(t, sizeof t, "Opacidad de la capa: %d %%", (op * 100 + 127) / 255);
	despues(t);
	return 1;
}

int capas_nombre(int i, const char *n)
{
	if (i < 0 || i >= n_capas || !n[0] || iguales(C[i].nombre, n))
		return 0;
	antes("Nombre de la capa", 0);
	copia(C[i].nombre, n, sizeof C[i].nombre);
	despues("Nombre de la capa cambiado");
	return 1;
}

/* ---- lo de la imagen entera, en todas ---- */
static int una(int que, const lamina *o, lamina *d, int a, int b, double g, u32 fondo)
{
	switch (que) {
	case A_GIRA90: return op_gira90(o, d, a);
	case A_GIRA: return op_gira(o, d, g, fondo);
	case A_ESCALA: return op_escala(o, d, a, b);
	case A_INCLINA: return op_inclina(o, d, a, b, fondo);
	case A_LIENZO: return op_lienzo(o, d, a, b, fondo);
	case A_RECORTA: return lam_trozo(d, o, P.sel.x, P.sel.y, P.sel.an, P.sel.al);
	case A_VOLTEA:
		if (!lam_nueva(d, o->an, o->al, 0))
			return 0;
		memcpy(d->p, o->p, (size_t)o->an * o->al * 4);
		op_voltea(d, a);
		return 1;
	}
	return 0;
}

int capas_aplica_todas(int que, int a, int b, double g, const char *nombre)
{
	lamina N[CAPAS_MAX];
	int i, j;

	herr_fija();
	aparca();
	for (i = 0; i < n_capas; i++)
		if (!una(que, &C[i].img, &N[i], a, b, g, i == 0 ? P.c2 : 0)) {
			for (j = 0; j < i; j++)
				lam_suelta(&N[j]);
			saca();
			return 0;
		}
	saca();
	antes(nombre, 1);
	aparca();
	for (i = 0; i < n_capas; i++) {
		lam_suelta(&C[i].img);
		C[i].img = N[i];
	}
	saca();
	P.cambiado = 1;
	dice("pintura: %s, en las %d capas: %d x %d", nombre, n_capas, P.img.an, P.img.al);
	return 1;
}

int capas_lienzo(int an, int al, u32 fondo, const char *nombre)
{
	lamina N[CAPAS_MAX];
	int i, j;

	aparca();
	for (i = 0; i < n_capas; i++)
		if (!op_lienzo(&C[i].img, &N[i], an, al, i == 0 ? fondo : 0)) {
			for (j = 0; j < i; j++)
				lam_suelta(&N[j]);
			saca();
			return 0;
		}
	saca();
	if (!his_documento(nombre, 1))
		dice("pintura: «%s» no se podrá deshacer (no hay memoria)", nombre);
	aparca();
	for (i = 0; i < n_capas; i++) {
		lam_suelta(&C[i].img);
		C[i].img = N[i];
	}
	saca();
	P.cambiado = 1;
	return 1;
}

/* ---- OpenRaster ---- */
static const char MIME[] = "image/openraster";

int capas_es_ora(const u8 *d, u32 n)
{
	/* (la primera entrada, «mimetype», sin comprimir: el nombre en 30, su contenido detrás) */
	return n > 54 && d[0] == 'P' && d[1] == 'K' && d[2] == 3 && d[3] == 4 && !memcmp(d + 30, "mimetype", 8) && !memcmp(d + 38, MIME, sizeof MIME - 1);
}

static int mete_png(zip_escritor *z, const char *nombre, const u32 *px, int an, int al)
{
	bufer b = { 0 };
	char err[100];
	int r;

	if (fi_escribe(&b, px, an, al, FI_PNG, 0, err, sizeof err) || b.mal) {
		buf_suelta(&b);
		return -1;
	}
	/* (el PNG ya va comprimido: tal cual) */
	r = zip_mete(z, nombre, b.d, b.n, 1);
	buf_suelta(&b);
	return r;
}

static int ora_acaba(zip_escritor *z, bufer *b, const lamina *plana)
{
	lamina mini;
	int an = plana->an, al = plana->al;

	if (mete_png(z, "mergedimage.png", plana->p, plana->an, plana->al))
		return -1;
	/* la miniatura: hasta 256 de lado */
	if (an > 256 || al > 256) {
		if (an >= al) {
			al = (int)((i64)al * 256 / an);
			an = 256;
		} else {
			an = (int)((i64)an * 256 / al);
			al = 256;
		}
	}
	if (an < 1)
		an = 1;
	if (al < 1)
		al = 1;
	if (!op_escala(plana, &mini, an, al))
		return -1;
	if (mete_png(z, "Thumbnails/thumbnail.png", mini.p, mini.an, mini.al)) {
		lam_suelta(&mini);
		return -1;
	}
	lam_suelta(&mini);
	return zip_acaba(z, b);
}

int capas_ora_escribe(bufer *b)
{
	zip_escritor *z = zip_nuevo();
	bufer x = { 0 };
	char nom[64], op[16];
	lamina plana;
	int i;

	if (!z)
		return -1;
	zip_mete(z, "mimetype", MIME, sizeof MIME - 1, 1);
	buf_txt(&x, "<?xml version='1.0' encoding='UTF-8'?>\n<image version=\"0.0.3\"");
	xml_pon_atr_num(&x, "w", P.img.an);
	xml_pon_atr_num(&x, "h", P.img.al);
	buf_txt(&x, ">\n <stack>\n");
	for (i = n_capas - 1; i >= 0; i--) {
		const lamina *l = capas_lamina(i);

		fmt(nom, sizeof nom, "data/capa%d.png", i + 1);
		if (mete_png(z, nom, l->p, l->an, l->al)) {
			zip_deja(z);
			buf_suelta(&x);
			return -1;
		}
		buf_txt(&x, "  <layer");
		xml_pon_atr(&x, "name", C[i].nombre);
		xml_pon_atr(&x, "src", nom);
		buf_txt(&x, " x=\"0\" y=\"0\"");
		fmt(op, sizeof op, "%d.%03d", C[i].opacidad / 255, (C[i].opacidad % 255) * 1000 / 255);
		xml_pon_atr(&x, "opacity", op);
		xml_pon_atr(&x, "visibility", C[i].visible ? "visible" : "hidden");
		if (i == activa)
			xml_pon_atr(&x, "selected", "true");
		buf_txt(&x, "/>\n");
	}
	buf_txt(&x, " </stack>\n</image>\n");
	if (x.mal || zip_mete(z, "stack.xml", x.d, x.n, 0)) {
		zip_deja(z);
		buf_suelta(&x);
		return -1;
	}
	buf_suelta(&x);
	if (!capas_plana(&plana)) {
		zip_deja(z);
		return -1;
	}
	i = ora_acaba(z, b, &plana);
	lam_suelta(&plana);
	return i;
}

int capas_ora_una(bufer *b, const u32 *px, int an, int al)
{
	zip_escritor *z = zip_nuevo();
	bufer x = { 0 };
	lamina l;
	int r;

	if (!z)
		return -1;
	zip_mete(z, "mimetype", MIME, sizeof MIME - 1, 1);
	if (mete_png(z, "data/capa1.png", px, an, al)) {
		zip_deja(z);
		return -1;
	}
	buf_txt(&x, "<?xml version='1.0' encoding='UTF-8'?>\n<image version=\"0.0.3\"");
	xml_pon_atr_num(&x, "w", an);
	xml_pon_atr_num(&x, "h", al);
	buf_txt(&x, ">\n <stack>\n  <layer name=\"Fondo\" src=\"data/capa1.png\" x=\"0\" y=\"0\" opacity=\"1.000\" visibility=\"visible\"/>\n </stack>\n</image>\n");
	if (x.mal || zip_mete(z, "stack.xml", x.d, x.n, 0)) {
		zip_deja(z);
		buf_suelta(&x);
		return -1;
	}
	buf_suelta(&x);
	l.p = (u32 *)px;
	l.an = an;
	l.al = al;
	r = ora_acaba(z, b, &l);
	return r;
}

/* las capas de stack.xml, en el orden del archivo (de arriba abajo; las de
 * las pilas de dentro, en su sitio) */
static int junta_capas(xml_nodo *n, xml_nodo **v, int k, int max)
{
	xml_nodo *h;

	for (h = xml_primero(n); h && k < max; h = xml_sig(h, NULL)) {
		if (xml_es(h, "layer"))
			v[k++] = h;
		else if (xml_es(h, "stack"))
			k = junta_capas(h, v, k, max);
	}
	return k;
}

/* una capa del ORA a una lámina de an x al (en su x, y) */
static int lee_capa(zip_lector *z, xml_nodo *n, int an, int al, lamina *d, char *err, u32 cabe)
{
	const char *src = xml_atr(n, "src"), *sx = xml_atr(n, "x"), *sy = xml_atr(n, "y");
	u8 *png;
	u32 k;
	int pa, pb, x0 = sx ? (int)numero(sx, NULL) : 0, y0 = sy ? (int)numero(sy, NULL) : 0, y;
	u32 *px;

	if (!src || !(png = zip_saca(z, src, &k))) {
		fmt(err, cabe, "al .ORA le falta la imagen de una capa (%s)", src ? src : "sin nombre");
		return 0;
	}
	px = fi_lee(png, k, FI_PNG, &pa, &pb, err, cabe);
	so_suelta(png);
	if (!px)
		return 0;
	if (!lam_nueva(d, an, al, 0)) {
		so_suelta(px);
		fmt(err, cabe, "no hay memoria para las capas");
		return 0;
	}
	for (y = 0; y < pb; y++) {
		int yy = y + y0, x;

		if (yy < 0 || yy >= al)
			continue;
		for (x = 0; x < pa; x++) {
			int xx = x + x0;

			if (xx >= 0 && xx < an)
				d->p[(size_t)yy * an + xx] = px[(size_t)y * pa + x];
		}
	}
	so_suelta(px);
	return 1;
}

static int abre_ora(const u8 *d, u32 n, zip_lector **z, xml_doc **x, int *an, int *al, char *err, u32 cabe)
{
	u8 *s;
	u32 k;
	xml_nodo *r;

	*z = zip_abre(d, n);
	if (!*z) {
		fmt(err, cabe, "el .ORA está roto (no es un ZIP)");
		return 0;
	}
	s = zip_saca(*z, "stack.xml", &k);
	*x = s ? xml_lee((const char *)s, k) : NULL;
	so_suelta(s);
	r = *x ? xml_raiz(*x) : NULL;
	if (!r || !xml_es(r, "image")) {
		fmt(err, cabe, "al .ORA le falta stack.xml");
		if (*x)
			xml_suelta(*x);
		zip_cierra(*z);
		return 0;
	}
	*an = xml_atr(r, "w") ? (int)numero(xml_atr(r, "w"), NULL) : 0;
	*al = xml_atr(r, "h") ? (int)numero(xml_atr(r, "h"), NULL) : 0;
	if (*an < 1 || *al < 1 || *an > LAM_MAX_LADO || *al > LAM_MAX_LADO) {
		fmt(err, cabe, "el .ORA mide %d x %d (como mucho, %d x %d)", *an, *al, LAM_MAX_LADO, LAM_MAX_LADO);
		xml_suelta(*x);
		zip_cierra(*z);
		return 0;
	}
	return 1;
}

static int opacidad_de(const char *s)
{
	double v = s ? numero_real(s, NULL) : 1;

	if (v < 0)
		v = 0;
	if (v > 1)
		v = 1;
	return (int)(v * 255 + 0.5);
}

int capas_ora_lee(const u8 *d, u32 n, char *err, u32 cabe)
{
	zip_lector *z;
	xml_doc *x;
	xml_nodo *v[CAPAS_MAX];
	capa_t N[CAPAS_MAX];
	int an, al, k, i, j, sel = 0;

	if (!abre_ora(d, n, &z, &x, &an, &al, err, cabe))
		return -1;
	k = junta_capas(xml_raiz(x), v, 0, CAPAS_MAX);
	if (!k) {
		fmt(err, cabe, "el .ORA no tiene ninguna capa");
		xml_suelta(x);
		zip_cierra(z);
		return -1;
	}
	memset(N, 0, sizeof N);
	/* (en el archivo, de arriba abajo; aquí, de abajo arriba) */
	for (i = 0; i < k; i++) {
		xml_nodo *c = v[k - 1 - i];
		const char *nm = xml_atr(c, "name"), *vi = xml_atr(c, "visibility"), *se = xml_atr(c, "selected");

		if (!lee_capa(z, c, an, al, &N[i].img, err, cabe)) {
			for (j = 0; j < i; j++)
				lam_suelta(&N[j].img);
			xml_suelta(x);
			zip_cierra(z);
			return -1;
		}
		copia(N[i].nombre, nm && nm[0] ? nm : "Capa", sizeof N[i].nombre);
		N[i].visible = !(vi && iguales(vi, "hidden"));
		N[i].opacidad = opacidad_de(xml_atr(c, "opacity"));
		N[i].id = siguiente_id++;
		if (se && iguales(se, "true"))
			sel = i;
	}
	xml_suelta(x);
	zip_cierra(z);
	/* (todo bien: fuera lo de antes) */
	aparca();
	for (i = 0; i < n_capas; i++)
		lam_suelta(&C[i].img);
	memcpy(C, N, sizeof C);
	n_capas = k;
	activa = sel;
	saca();
	his_lamina(&P.img, 1);
	his_capa(activa);
	return 0;
}

u32 *capas_ora_plana(const u8 *d, u32 n, int *an, int *al, char *err, u32 cabe)
{
	zip_lector *z = zip_abre(d, n);
	u8 *png;
	u32 k, *px = NULL;

	if (!z) {
		fmt(err, cabe, "el .ORA está roto (no es un ZIP)");
		return NULL;
	}
	png = zip_saca(z, "mergedimage.png", &k);
	if (png) {
		px = fi_lee(png, k, FI_PNG, an, al, err, cabe);
		so_suelta(png);
	}
	zip_cierra(z);
	if (!px) {
		/* (sin mergedimage.png: las capas, sumadas) */
		xml_doc *x;
		xml_nodo *v[CAPAS_MAX];
		int a, b, c, i;
		lamina l, t;

		if (!abre_ora(d, n, &z, &x, &a, &b, err, cabe))
			return NULL;
		c = junta_capas(xml_raiz(x), v, 0, CAPAS_MAX);
		if (!lam_nueva(&l, a, b, 0)) {
			xml_suelta(x);
			zip_cierra(z);
			return NULL;
		}
		for (i = c - 1; i >= 0; i--) {
			u32 j;
			const char *vi = xml_atr(v[i], "visibility");
			int op = opacidad_de(xml_atr(v[i], "opacity"));

			if (vi && iguales(vi, "hidden"))
				continue;
			if (!lee_capa(z, v[i], a, b, &t, err, cabe))
				continue;
			for (j = 0; j < (u32)a * (u32)b; j++)
				l.p[j] = lam_sobre(l.p[j], t.p[j], op);
			lam_suelta(&t);
		}
		xml_suelta(x);
		zip_cierra(z);
		*an = a;
		*al = b;
		px = l.p;
		if (err && cabe)
			err[0] = 0;
	}
	return px;
}

/* ---- la miniatura ---- */
void capas_miniatura(void *lienzo_, int i, int x, int y, int t)
{
	lienzo *L = lienzo_;
	const lamina *l = capas_lamina(i);
	int an, al, ox, oy, a, b;

	if (!l || !l->p)
		return;
	if (l->an >= l->al) {
		an = t;
		al = (int)((i64)l->al * t / l->an);
	} else {
		al = t;
		an = (int)((i64)l->an * t / l->al);
	}
	if (an < 1)
		an = 1;
	if (al < 1)
		al = 1;
	ox = x + (t - an) / 2;
	oy = y + (t - al) / 2;
	for (b = 0; b < al; b++)
		for (a = 0; a < an; a++) {
			int sx = (int)((i64)a * l->an / an), sy = (int)((i64)b * l->al / al);
			u32 c = l->p[(size_t)sy * l->an + sx];
			u32 f = (((a >> 2) ^ (b >> 2)) & 1) ? 0xCDCDCD : 0xFFFFFF;

			lz_punto(L, ox + a, oy + b, lam_sobre_opaco(f, c) & 0xFFFFFF);
		}
	lz_marco(L, ox - 1, oy - 1, an + 2, al + 2, UI_RAYA_FUERTE);
}
