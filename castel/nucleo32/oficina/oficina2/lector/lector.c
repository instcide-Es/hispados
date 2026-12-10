/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/lector/lector.c - LECTOR, el Lector de PDF de
 * Hispa-64 (docs/64/HISPA-64.md, «Los accesorios de Hispa-64»): hasta ahora
 * Hispa-64 solo tenía la orden PDF (unir, separar, a imágenes...) y el
 * Navegador no lee PDF. Con el motor de Hispa-PDF (castel/nucleo32/pdf, tal
 * cual: su pintor, su texto, su cifrado) y la cara de la Oficina 64:
 *
 *   - las páginas una detrás de otra, con la rueda, las flechas, RePág y
 *     AvPág, Inicio y Fin; el zoom (Ctrl+rueda, Ctrl++ y Ctrl+−, «al ancho»,
 *     «página entera», de 25 % a 400 %); girar la vista;
 *   - a la izquierda, las miniaturas (la de la página de ahora, con marco
 *     grueso) o los marcadores del documento (/Outlines: se pulsa y va);
 *   - buscar en todo el documento (Ctrl+F): «3 de 15», lo encontrado
 *     recuadrado y subrayado en la página (la forma, no solo el color), F3
 *     el siguiente;
 *   - imprimir (por IPP, con IMPRIMIR: el PDF tal cual a la impresora de
 *     siempre);
 *   - rellenar los formularios sencillos (los campos de texto, las casillas
 *     y los botones de opción del /AcroForm) y guardarlos: una
 *     actualización incremental, con el aspecto de cada campo hecho aquí
 *     (formulario.c), que se ve en cualquier lector;
 *   - copiar el texto de la página; los PDF con contraseña (la pide).
 *
 *   LECTOR [ARCHIVO.PDF] [--pagina N]
 *   LECTOR --campos A.PDF               (sin ventana: los campos del formulario)
 *   LECTOR --rellena A.PDF B.PDF CAMPO=VALOR...   (sin ventana: rellenar y guardar)
 *   LECTOR --marcadores A.PDF           (sin ventana: el índice)
 *   LECTOR --busca A.PDF TEXTO          (sin ventana: dónde está)
 */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* (el motor de Hispa-PDF tiene sus fmt, dice...: con otro nombre, como al compilarlo) */
#define fmt hpdf_fmt
#define vfmt hpdf_vfmt
#define dice hpdf_dice
#define utf8_a_437 hpdf_utf8_a_437
#define de_437 hpdf_de_437
#define a_utf8 hpdf_a_utf8
#include "hpdf.h"
#include "pinta.h"
#include "formulario.h"
#undef fmt
#undef vfmt
#undef dice
#undef utf8_a_437
#undef de_437
#undef a_utf8
#include "ap.h"
#include "archivo_hoy.h"

const char ofi_programa[] = "LECTOR";
void hpdf_fuentes(void);
void recorre_texto(pdoc *d, u32 i, pletra_fn letra, void *u);

/* ---- el documento ---- */
static pdoc *doc;
static char ruta[900], titulo[300], clave[128];
static int n_pag;
static double *pw, *ph;			/* lo que mide cada página (en puntos, ya girada) */
static double (*caja)[4];		/* su CropBox */
static int *giro_pag;
static campo_pdf *campos;
static int n_campos, form_cambiado;
static char error_doc[300];

/* ---- la vista ---- */
enum { Z_ANCHO, Z_PAGINA, Z_FIJO };
static int zoom_modo = Z_ANCHO, zoom = 100;
static double esc = 1;			/* puntos de pantalla por punto del PDF */
static int giro_vista;			/* 0, 90, 180 o 270 (la vista: el PDF no cambia) */
static long desp_y, desp_x;		/* lo corrido (puntos de pantalla) */
static long *pag_y;			/* dónde empieza cada página en la tira */
static long alto_total, ancho_max;
static int vx, vy, vw, vh;		/* lo de ver las páginas */
static int lado_x, lado_w;		/* el panel de la izquierda */
static int panel = 1;			/* 0 nada, 1 miniaturas, 2 marcadores */
static int pagina;			/* la de ahora (la que más se ve) */
#define HUECO 16
#define MAX_CACHE 8
static struct {
	int pag;
	double esc;
	int giro;
	pimagen *im;
	u32 uso;
} cache[MAX_CACHE];
static u32 uso_n;
static pimagen **mini;			/* las miniaturas */
static int lado_mini, mini_primera;
static ui_desp desp_v, desp_h;
static int arrastra_desp, arr_de;
static i32 arr_pos0;
static int arrastra_mano, mano_x, mano_y;
static long mano_dx, mano_dy;
static int encima = -1, pulsado = -1;
static int rellenar = 1;			/* los campos, recuadrados */

/* ---- los marcadores ---- */
#define MAX_MARC 2000
static struct {
	int nivel, pag;
	char t[160];
} marc[MAX_MARC];
static int n_marc, marc_primera;

/* ---- buscar ---- */
static int buscando, foco_bus;
static char q[200];
static int q_cur;
typedef struct {
	char *t;		/* el texto (UTF-8) */
	u32 n;
	float *caja;		/* por letra (cada una, su octeto de inicio en «ini»): x0 y0 x1 y1 */
	u32 *ini;
	u32 n_letras;
	int hecho;
} texto_pag;
static texto_pag *tp;
#define MAX_HALL 5000
static struct {
	int pag;
	u32 a, b;		/* los octetos */
} hall[MAX_HALL];
static int n_hall, hall_n = -1;

/* ---- editar un campo ---- */
static int editando = -1;
static char ed_txt[600];
static int ed_cur;

/* ---- las zonas que se pulsan ---- */
#define MAX_ZN 64
static struct { int id, x, y, an, al; } zn[MAX_ZN];
static int n_zn;
enum { Z_B_CAMPO = 1, Z_B_ANT, Z_B_SIG, Z_B_CIERRA, Z_PANEL_MINI, Z_PANEL_MARC, Z_MINI = 1000, Z_MARC = 4000, Z_CAMPO = 8000 };

enum {
	O_ABRIR = 1, O_IMPRIMIR, O_GUARDAR, O_GUARDAR_COMO, O_COPIAR_TEXTO, O_PROPIEDADES,
	O_ZOOM, O_ANCHO, O_PAGINA, O_MAS, O_MENOS, O_GIRAR, O_PANEL, O_MINIATURAS, O_MARCADORES,
	O_BUSCAR, O_SIG, O_ANT, O_RELLENAR, O_DESHACER_FORM, O_PRIMERA, O_ULTIMA, O_PAG_ANT, O_PAG_SIG
};

static void avisa(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	vfmt(A.aviso, sizeof A.aviso, f, a);
	va_end(a);
	dice("lector: aviso: %s", A.aviso);
	A.sucio = 1;
}

/* lo del motor, con su red: un PDF malo no tumba el programa */
#define PROTEGIDO(si, no)                                       \
	do {                                                    \
		so_salto s_;                                    \
		so_salto *antes_ = hpdf_salto;                  \
		hpdf_salto = &s_;                               \
		if (so_marca(s_)) {                             \
			hpdf_salto = antes_;                    \
			no;                                     \
		} else {                                        \
			si;                                     \
			hpdf_salto = antes_;                    \
		}                                               \
	} while (0)

/* ---- abrir y cerrar ---- */
static void suelta_cache(void)
{
	int i;

	for (i = 0; i < MAX_CACHE; i++) {
		if (cache[i].im)
			imagen_suelta(cache[i].im);
		cache[i].im = NULL;
	}
	if (mini) {
		for (i = 0; i < n_pag; i++)
			if (mini[i])
				imagen_suelta(mini[i]);
		so_suelta(mini);
		mini = NULL;
	}
	if (tp) {
		for (i = 0; i < n_pag; i++) {
			so_suelta(tp[i].t);
			so_suelta(tp[i].caja);
			so_suelta(tp[i].ini);
		}
		so_suelta(tp);
		tp = NULL;
	}
}

static void cierra_doc(void)
{
	suelta_cache();
	if (doc)
		PROTEGIDO(pdf_cierra(doc), (void)0);
	doc = NULL;
	so_suelta(pw);
	so_suelta(ph);
	so_suelta(caja);
	so_suelta(giro_pag);
	so_suelta(pag_y);
	pw = ph = NULL;
	caja = NULL;
	giro_pag = NULL;
	pag_y = NULL;
	/* (revisión 10/12/2026) los campos (form_lee, de so_pide): antes no se
	 * soltaban y cada PDF con formulario dejaba ~540 KB perdidos */
	so_suelta(campos);
	campos = NULL;
	n_campos = n_pag = 0;
	n_marc = 0;
	n_hall = 0;
	hall_n = -1;
	form_cambiado = 0;
	editando = -1;
}

/* el texto de un PDF (PDFDocEncoding o UTF-16) a UTF-8 */
static void texto_obj(pobj *o, char *d, u32 cabe)
{
	u32 i, k = 0;

	d[0] = 0;
	if (!o || o->t != O_CADENA)
		return;
	if (o->n >= 2 && o->u.s[0] == 0xFE && o->u.s[1] == 0xFF) {
		for (i = 2; i + 1 < o->n && k + 5 < cabe; i += 2) {
			u32 c = (u32)o->u.s[i] << 8 | o->u.s[i + 1];

			if (c >= 0xD800 && c < 0xDC00 && i + 3 < o->n) {
				c = 0x10000 + ((c - 0xD800) << 10) + (((u32)o->u.s[i + 2] << 8 | o->u.s[i + 3]) - 0xDC00);
				i += 2;
			}
			k += (u32)utf8_pon(c, d + k);
		}
	} else
		for (i = 0; i < o->n && k + 5 < cabe; i++)
			k += (u32)utf8_pon(o->u.s[i], d + k);
	d[k] = 0;
}

/* la página de un destino («[página /XYZ ...]», un nombre o una cadena) */
static int pagina_de_destino(pobj *dest, int hondo);

static pobj *busca_nombre(pobj *arbol, const char *nombre, u32 n)
{
	/* el árbol de nombres (/Names /Dests): sin recursión, con pila.
	 * (revisión 10/12/2026) Con tope de nodos: un nodo hijo de sí mismo (o
	 * dos que se tienen de hijos) daba vueltas sin fin y el Lector se
	 * quedaba colgado al abrir el PDF */
	pobj *pila[32];
	int np = 0, vistos = 0;

	if (!arbol)
		return NULL;
	pila[np++] = arbol;
	while (np > 0 && vistos++ < 20000) {
		pobj *nd = pila[--np], *ns = dic_r(doc, nd, "Names"), *ks = dic_r(doc, nd, "Kids");
		u32 i;

		if (ns && ns->t == O_ARREGLO)
			for (i = 0; i + 1 < ns->n; i += 2) {
				pobj *k = resuelve(doc, ns->u.v[i]);

				if (k && k->t == O_CADENA && k->n == n && !memcmp(k->u.s, nombre, n))
					return resuelve(doc, ns->u.v[i + 1]);
			}
		if (ks && ks->t == O_ARREGLO)
			for (i = 0; i < ks->n && np < 32; i++) {
				pobj *k = resuelve(doc, ks->u.v[i]);

				if (k && k->t == O_DICC && k != nd)
					pila[np++] = k;
			}
	}
	return NULL;
}

static int pagina_de_destino(pobj *dest, int hondo)
{
	dest = resuelve(doc, dest);
	if (!dest || hondo > 4)
		return -1;
	if (dest->t == O_DICC)	/* (un destino con nombre puede ser «<< /D [...] >>») */
		return pagina_de_destino(o_dic_clave(dest, "D"), hondo + 1);
	if (dest->t == O_ARREGLO && dest->n > 0) {
		pobj *p = dest->u.v[0];
		u32 i;

		if (p->t == O_REF) {
			for (i = 0; i < doc->n_paginas; i++)
				if (doc->num_pagina[i] == p->u.ref.num)
					return (int)i;
		} else if (p->t == O_ENT)
			return p->u.i >= 0 && p->u.i < (i32)doc->n_paginas ? p->u.i : -1;
		return -1;
	}
	if (dest->t == O_CADENA || dest->t == O_NOMBRE) {
		pobj *nm = dic_r(doc, doc->raiz, "Names"), *r = NULL;

		if (dest->t == O_CADENA && nm)
			r = busca_nombre(dic_r(doc, nm, "Dests"), (const char *)dest->u.s, dest->n);
		if (!r) {
			pobj *ds = dic_r(doc, doc->raiz, "Dests");

			if (ds)
				r = dic_r(doc, ds, (const char *)dest->u.s);
		}
		return r ? pagina_de_destino(r, hondo + 1) : -1;
	}
	return -1;
}

static void lee_marcadores(void)
{
	pobj *o = dic_r(doc, doc->raiz, "Outlines"), *it;
	struct {
		pobj *nodo;
		int nivel;
	} pila[64];
	int np = 0, vueltas = 0;

	n_marc = 0;
	if (!o)
		return;
	it = dic_r(doc, o, "First");
	if (it)
		pila[np++] = (typeof(pila[0])){ it, 0 };
	while (np > 0 && n_marc < MAX_MARC && vueltas++ < 20000) {
		pobj *nd = pila[--np].nodo, *t, *dd, *a, *sig, *hijo;
		int nivel = pila[np].nivel;

		if (!nd || nd->t != O_DICC)
			continue;
		t = dic_r(doc, nd, "Title");
		texto_obj(t, marc[n_marc].t, sizeof marc[0].t);
		dd = o_dic_clave(nd, "Dest");
		a = dic_r(doc, nd, "A");
		if (!dd && a && a->t == O_DICC)
			dd = o_dic_clave(a, "D");
		marc[n_marc].pag = dd ? pagina_de_destino(dd, 0) : -1;
		marc[n_marc].nivel = nivel;
		n_marc++;
		/* el siguiente hermano, debajo en la pila; el primer hijo, encima */
		sig = dic_r(doc, nd, "Next");
		hijo = dic_r(doc, nd, "First");
		if (sig && np < 64)
			pila[np++] = (typeof(pila[0])){ sig, nivel };
		if (hijo && np < 64 && nivel < 12)
			pila[np++] = (typeof(pila[0])){ hijo, nivel + 1 };
	}
}

static void coloca_paginas(void);

static int abre_doc(const char *r, const char *cl, int *necesita)
{
	pdoc *d = NULL;
	const char *err = NULL;
	int ok = 0;
	volatile int i;

	*necesita = 0;
	PROTEGIDO(d = pdf_abre_archivo(r, cl && cl[0] ? cl : NULL, necesita, &err), d = NULL);
	if (!d) {
		fmt(error_doc, sizeof error_doc, "No se puede abrir %s: %s", sin_carpeta(r), *necesita == 1 ? "lleva contraseña" : err ? err : hpdf_mensaje);
		return 0;
	}
	PROTEGIDO(ok = pdf_paginas(d) >= 0, ok = 0);
	if (!ok || !d->n_paginas) {
		fmt(error_doc, sizeof error_doc, "%s no tiene páginas que se puedan leer", sin_carpeta(r));
		PROTEGIDO(pdf_cierra(d), (void)0);
		return 0;
	}
	cierra_doc();
	doc = d;
	n_pag = (int)d->n_paginas;
	pw = so_pide(sizeof *pw * (size_t)n_pag);
	ph = so_pide(sizeof *ph * (size_t)n_pag);
	caja = so_pide(sizeof *caja * (size_t)n_pag);
	giro_pag = so_pide(sizeof *giro_pag * (size_t)n_pag);
	pag_y = so_pide(sizeof *pag_y * (size_t)(n_pag + 1));
	mini = so_pide(sizeof *mini * (size_t)n_pag);
	tp = so_pide(sizeof *tp * (size_t)n_pag);
	if (!pw || !ph || !caja || !giro_pag || !pag_y || !mini || !tp) {
		copia(error_doc, "No hay memoria para el documento", sizeof error_doc);
		cierra_doc();
		return 0;
	}
	memset(mini, 0, sizeof *mini * (size_t)n_pag);
	memset(tp, 0, sizeof *tp * (size_t)n_pag);
	for (i = 0; i < n_pag; i++) {
		double c[4] = { 0, 0, 595, 842 };
		volatile int g = 0;

		PROTEGIDO((pagina_caja(d, (u32)i, c), g = pagina_giro(d, (u32)i)), (void)0);
		memcpy(caja[i], c, sizeof c);
		giro_pag[i] = g;
		pw[i] = c[2] - c[0];
		ph[i] = c[3] - c[1];
		if (pw[i] < 1)
			pw[i] = 1;
		if (ph[i] < 1)
			ph[i] = 1;
		if (g == 90 || g == 270) {
			double t = pw[i];

			pw[i] = ph[i];
			ph[i] = t;
		}
	}
	copia(ruta, r, sizeof ruta);
	{
		pobj *volatile info = NULL, *volatile t = NULL;

		PROTEGIDO((info = dic_r(d, d->trailer, "Info"), t = info ? dic_r(d, info, "Title") : NULL), (void)0);
		texto_obj(t, titulo, sizeof titulo);
		if (!titulo[0])
			copia(titulo, sin_carpeta(r), sizeof titulo);
	}
	PROTEGIDO(lee_marcadores(), n_marc = 0);
	PROTEGIDO(form_lee(d, &campos, &n_campos), n_campos = 0);
	pagina = 0;
	desp_y = desp_x = 0;
	panel = panel ? (n_marc ? 2 : 1) : 0;
	{
		char tt[400];

		fmt(tt, sizeof tt, "%s \xe2\x80\x94 Lector de PDF", titulo);
		so_titulo(A.v, tt);
	}
	dice("lector: abierto %s (%d páginas, %d marcadores, %d campos%s)", r, n_pag, n_marc, n_campos, d->cifrado ? ", con contraseña" : "");
	A.sucio = 1;
	return 1;
}

/* ---- la pregunta de la contraseña ---- */
static ui_control cl_c[4];
static ui_cuadro cl_q;
static char cl_ruta[900];

static void al_clave(int id)
{
	int nec;

	if (id != 1)
		return;
	copia(clave, cl_c[1].valor, sizeof clave);
	if (!abre_doc(cl_ruta, clave, &nec))
		avisa("%s", nec == 1 ? "La contraseña no vale" : error_doc);
}

static void pide_clave(const char *r)
{
	int H = ui_alto_control(), U = lz_ui_alto(), an = ui_esc(420);

	copia(cl_ruta, r, sizeof cl_ruta);
	memset(cl_c, 0, sizeof cl_c);
	memset(&cl_q, 0, sizeof cl_q);
	cl_c[0].tipo = UC_ROTULO;
	cl_c[0].x = ui_esc(16);
	cl_c[0].y = ui_esc(14) + (H - U) / 2;
	cl_c[0].rotulo = "&Contraseña:";
	cl_c[1].tipo = UC_CAMPO;
	cl_c[1].id = 2;
	cl_c[1].x = ui_esc(130);
	cl_c[1].y = ui_esc(14);
	cl_c[1].an = an - ui_esc(146);
	cl_c[2].tipo = UC_BOTON;
	cl_c[2].id = 1;
	cl_c[2].x = an - ui_esc(16) - 2 * ui_esc(110) - ui_esc(10);
	cl_c[2].y = ui_esc(26) + H;
	cl_c[2].an = ui_esc(110);
	cl_c[2].rotulo = "&Abrir";
	cl_c[2].principal = 1;
	cl_c[3].tipo = UC_BOTON;
	cl_c[3].id = 0;
	cl_c[3].x = an - ui_esc(16) - ui_esc(110);
	cl_c[3].y = ui_esc(26) + H;
	cl_c[3].an = ui_esc(110);
	cl_c[3].rotulo = "Cancelar";
	cl_c[3].cancela = 1;
	cl_q.titulo = "Este PDF lleva contraseña";
	cl_q.an = an;
	cl_q.al = ui_esc(40) + 2 * H;
	cl_q.c = cl_c;
	cl_q.n = 4;
	ap_cuadro_abre(&cl_q, al_clave);
}

static void abre(const char *r)
{
	int nec;

	clave[0] = 0;
	if (abre_doc(r, NULL, &nec))
		return;
	if (nec == 1)
		pide_clave(r);
	else
		avisa("%s", error_doc);
}

/* ---- la geometría ---- */
static void pon_esc(void)
{
	int i;
	double mw = 0;

	if (!doc)
		return;
	for (i = 0; i < n_pag; i++) {
		double w = giro_vista % 180 ? ph[i] : pw[i];

		if (w > mw)
			mw = w;
	}
	if (zoom_modo == Z_ANCHO)
		esc = (vw - 2 * HUECO) / mw;
	else if (zoom_modo == Z_PAGINA) {
		double h = giro_vista % 180 ? pw[pagina] : ph[pagina], w = giro_vista % 180 ? ph[pagina] : pw[pagina];
		double e1 = (vw - 2 * HUECO) / w, e2 = (vh - 2 * HUECO) / h;

		esc = e1 < e2 ? e1 : e2;
	} else
		esc = zoom * 96.0 / 72.0 / 100.0;
	if (esc < 0.05)
		esc = 0.05;
	if (esc > 8)
		esc = 8;
	zoom = (int)(esc * 72.0 / 96.0 * 100.0 + 0.5);
}

static void coloca_paginas(void)
{
	long y = HUECO;
	int i;

	ancho_max = 0;
	for (i = 0; i < n_pag; i++) {
		double w = giro_vista % 180 ? ph[i] : pw[i], h = giro_vista % 180 ? pw[i] : ph[i];

		pag_y[i] = y;
		y += (long)(h * esc + 0.5) + HUECO;
		if ((long)(w * esc) > ancho_max)
			ancho_max = (long)(w * esc);
	}
	pag_y[n_pag] = y;
	alto_total = y;
}

static int ancho_pag(int i)
{
	return (int)((giro_vista % 180 ? ph[i] : pw[i]) * esc + 0.5);
}

static int alto_pag(int i)
{
	return (int)((giro_vista % 180 ? pw[i] : ph[i]) * esc + 0.5);
}

static int x_pag(int i)
{
	long total = ancho_max + 2 * HUECO;

	if (total <= vw)
		return vx + (vw - ancho_pag(i)) / 2;
	return vx + HUECO + (int)(ancho_max - ancho_pag(i)) / 2 - (int)desp_x;
}

static void limita(void)
{
	long max_y = alto_total - vh, max_x = ancho_max + 2 * HUECO - vw;

	if (desp_y > max_y)
		desp_y = max_y;
	if (desp_y < 0)
		desp_y = 0;
	if (desp_x > max_x)
		desp_x = max_x;
	if (desp_x < 0)
		desp_x = 0;
}

static void ve_pagina(int i)
{
	if (i < 0)
		i = 0;
	if (i >= n_pag)
		i = n_pag - 1;
	pagina = i;
	desp_y = pag_y[i] - HUECO;
	limita();
	A.sucio = 1;
	dice("lector: página %d", i + 1);
}

/* la página que más se ve */
static void pagina_de_ahora(void)
{
	int i, mejor = 0;
	long mv = -1;

	for (i = 0; i < n_pag; i++) {
		long a = pag_y[i] - desp_y, b = a + alto_pag(i), v;

		if (b < 0)
			continue;
		if (a > vh)
			break;
		v = (b < vh ? b : vh) - (a > 0 ? a : 0);
		if (v > mv) {
			mv = v;
			mejor = i;
		}
	}
	pagina = mejor;
}

/* ---- pintar las páginas ---- */
static pimagen *imagen_pag(int i)
{
	int k;
	volatile int libre = 0;
	u32 menos = 0xFFFFFFFF;
	pimagen *im = NULL;
	double e = esc;

	for (k = 0; k < MAX_CACHE; k++)
		if (cache[k].im && cache[k].pag == i && cache[k].esc == e && cache[k].giro == giro_vista) {
			cache[k].uso = ++uso_n;
			return cache[k].im;
		}
	for (k = 0; k < MAX_CACHE; k++)
		if (!cache[k].im) {
			libre = k;
			menos = 0;
			break;
		} else if (cache[k].uso < menos) {
			menos = cache[k].uso;
			libre = k;
		}
	if (cache[libre].im)
		imagen_suelta(cache[libre].im);
	cache[libre].im = NULL;
	PROTEGIDO(im = pinta_pagina(doc, (u32)i, e * 72.0, 0), im = NULL);
	if (im && giro_vista) {
		/* la vista girada: los puntos, girados aquí */
		pimagen *g = so_pide(sizeof *g);
		int x, y;

		if (g) {
			g->an = giro_vista % 180 ? im->al : im->an;
			g->al = giro_vista % 180 ? im->an : im->al;
			g->px = so_pide(sizeof(u32) * (size_t)g->an * (size_t)g->al);
			if (g->px) {
				for (y = 0; y < im->al; y++)
					for (x = 0; x < im->an; x++) {
						u32 c = im->px[(size_t)y * im->an + x];
						int nx = x, ny = y;

						if (giro_vista == 90) {
							nx = im->al - 1 - y;
							ny = x;
						} else if (giro_vista == 180) {
							nx = im->an - 1 - x;
							ny = im->al - 1 - y;
						} else if (giro_vista == 270) {
							nx = y;
							ny = im->an - 1 - x;
						}
						g->px[(size_t)ny * g->an + nx] = c;
					}
				imagen_suelta(im);
				im = g;
			} else
				so_suelta(g);
		}
	}
	cache[libre].im = im;
	cache[libre].pag = i;
	cache[libre].esc = e;
	cache[libre].giro = giro_vista;
	cache[libre].uso = ++uso_n;
	return im;
}

/* de los puntos del PDF (y hacia arriba) a la pantalla, en la página i */
static void a_pantalla(int i, double px_, double py_, int *sx, int *sy)
{
	double x = (px_ - caja[i][0]) * esc, y = (caja[i][3] - py_) * esc;
	int w = ancho_pag(i), h = alto_pag(i);

	switch (giro_vista) {
	case 90: *sx = (int)(w - y); *sy = (int)x; break;
	case 180: *sx = (int)(w - x); *sy = (int)(h - y); break;
	case 270: *sx = (int)y; *sy = (int)(h - x); break;
	default: *sx = (int)x; *sy = (int)y; break;
	}
	*sx += x_pag(i);
	*sy += (int)(vy + pag_y[i] - desp_y);
}

/* un rectángulo del PDF (x0 y0 x1 y1, y hacia arriba) a la pantalla */
static void rect_pantalla(int i, const double r[4], int *x, int *y, int *an, int *al)
{
	int ax, ay, bx, by;

	a_pantalla(i, r[0], r[1], &ax, &ay);
	a_pantalla(i, r[2], r[3], &bx, &by);
	*x = ax < bx ? ax : bx;
	*y = ay < by ? ay : by;
	*an = abs(bx - ax);
	*al = abs(by - ay);
}

static void texto_de(int i);

static void pinta_paginas(void)
{
	lienzo *l = &A.l;
	int i;

	lz_rect(l, vx, vy, vw, vh, ui_t->mesa);
	if (!doc) {
		const char *t = error_doc[0] ? error_doc : "Abra un PDF: Ctrl+O, o «Abrir»";

		lz_ui(l, vx + (vw - lz_ui_ancho(t)) / 2, vy + vh / 2, t, UI_TINTA_GRIS);
		return;
	}
	lz_recorte(l, vx, vy, vw, vh);
	for (i = 0; i < n_pag; i++) {
		long y = vy + pag_y[i] - desp_y;
		int x = x_pag(i), w = ancho_pag(i), h = alto_pag(i), k;
		pimagen *im;

		if (y + h < vy)
			continue;
		if (y > vy + vh)
			break;
		/* la sombra suave y la página */
		for (k = 4; k >= 1; k--)
			lz_rect_a(l, x - k + 2, (int)y - k + 3, w + 2 * k - 2, h + 2 * k - 2, 0x000000, ui_t->oscuro ? 30 : 12);
		im = imagen_pag(i);
		if (im)
			lz_imagen(l, im->px, im->an, im->al, x, (int)y, w, h, 0);
		else {
			lz_rect(l, x, (int)y, w, h, 0xFFFFFF);
			lz_ui(l, x + ui_esc(16), (int)y + ui_esc(30), "Esta página no se puede pintar", 0x5D6876);
		}
		if (i == pagina)
			lz_marco(l, x - 1, (int)y - 1, w + 2, h + 2, UI_RAYA_FUERTE);
		/* lo encontrado: recuadrado y subrayado */
		if (buscando && n_hall && q[0]) {
			int hcount;

			texto_de(i);
			for (hcount = 0; hcount < n_hall; hcount++) {
				u32 j;
				int act = hcount == hall_n;

				if (hall[hcount].pag != i)
					continue;
				for (j = 0; j < tp[i].n_letras; j++)
					if (tp[i].ini[j] >= hall[hcount].a && tp[i].ini[j] < hall[hcount].b) {
						double r[4] = { tp[i].caja[4 * j], tp[i].caja[4 * j + 1], tp[i].caja[4 * j + 2], tp[i].caja[4 * j + 3] };
						int bx, by, bw, bh;

						/* (la caja del texto va con la y hacia abajo, desde arriba) */
						r[1] = caja[i][3] - tp[i].caja[4 * j + 3];
						r[3] = caja[i][3] - tp[i].caja[4 * j + 1];
						r[0] += caja[i][0];
						r[2] += caja[i][0];
						rect_pantalla(i, r, &bx, &by, &bw, &bh);
						lz_rect_a(l, bx, by, bw + 1, bh, act ? 0xF0A000 : 0xFFD200, act ? 120 : 90);
						lz_rect(l, bx, by + bh - 2, bw + 1, 2, act ? 0xB04000 : 0x8A6A00);
						if (act) {
							lz_raya_h(l, bx, by, bw + 1, 0xB04000);
						}
					}
			}
		}
		/* los campos del formulario */
		if (rellenar && n_campos) {
			int c;

			for (c = 0; c < n_campos; c++) {
				campo_pdf *f = &campos[c];
				int bx, by, bw, bh;

				if (f->pagina != i || f->tipo == CAMPO_OTRO)
					continue;
				rect_pantalla(i, f->rect, &bx, &by, &bw, &bh);
				if (f->cambiado || c == editando) {
					/* lo escrito aquí (el aspecto del PDF, tapado) */
					lz_rect(l, bx, by, bw, bh, c == editando ? 0xFFFFFF : 0xF4F8FF);
					if (f->tipo == CAMPO_TEXTO) {
						const char *t = c == editando ? ed_txt : f->valor;
						int tam = f->tam > 0 ? (int)(f->tam * esc) : (int)(bh * 0.62);
						int w;

						if (tam > (int)(12 * esc) && f->tam <= 0)
							tam = (int)(12 * esc);
						if (tam < 6)
							tam = 6;
						lz_recorte(l, bx + 1, by, bw - 2, bh);
						w = lz_texto(l, ap_cara_sans(0), tam * 4, 0, bx + (int)(2 * esc), by + (bh + tam * 7 / 10) / 2, t, 0x000000);
						if (c == editando) {
							char a[600];

							copia(a, ed_txt, (u32)ed_cur + 1);
							w = lz_ancho(ap_cara_sans(0), tam * 4, 0, a);
							lz_rect(l, bx + (int)(2 * esc) + w, by + 2, 2, bh - 4, 0x000000);
						}
						(void)w;
						lz_recorte(l, vx, vy, vw, vh);
					} else if (f->marcado) {
						/* la marca ✓ (o el punto de la opción) */
						if (f->tipo == CAMPO_OPCION)
							lz_circulo(l, (bx + bw / 2) * 16, (by + bh / 2) * 16, (bw < bh ? bw : bh) * 4, 0x000000);
						else {
							lz_linea(l, (bx + bw / 5) * 16, (by + bh / 2) * 16, (bx + bw * 2 / 5) * 16, (by + bh * 4 / 5) * 16, 40, 0x000000);
							lz_linea(l, (bx + bw * 2 / 5) * 16, (by + bh * 4 / 5) * 16, (bx + bw * 4 / 5) * 16, (by + bh / 5) * 16, 40, 0x000000);
						}
					}
				}
				/* el borde del campo: de raya y punto (una forma) */
				if (!f->solo_leer) {
					u32 b = c == editando ? 0x1F5FC4 : encima == Z_CAMPO + c ? 0x1F5FC4 : 0x6A8FD0;

					lz_punteada_h(l, bx, by, bw, b);
					lz_punteada_h(l, bx, by + bh - 1, bw, b);
					lz_punteada_v(l, bx, by, bh, b);
					lz_punteada_v(l, bx + bw - 1, by, bh, b);
					if (c == editando)
						lz_marco_grueso(l, bx - 2, by - 2, bw + 4, bh + 4, 2, 0x1F5FC4);
				}
				if (n_zn < MAX_ZN || 1) {
					/* (las zonas de los campos, aparte: puede haber muchas) */
				}
			}
		}
	}
	lz_sin_recorte(l);
	/* las barras */
	desp_v.x = vx + vw;
	desp_v.y = vy;
	desp_v.an = UI_DESP;
	desp_v.al = vh;
	desp_v.total = alto_total;
	desp_v.visto = vh;
	desp_v.pos = desp_y;
	ui_desp_pinta(l, &desp_v, encima == 900);
	desp_h.x = vx;
	desp_h.y = vy + vh;
	desp_h.an = vw;
	desp_h.al = UI_DESP;
	desp_h.total = ancho_max + 2 * HUECO > vw ? ancho_max + 2 * HUECO : vw;
	desp_h.visto = vw;
	desp_h.pos = desp_x;
	ui_desp_pinta(l, &desp_h, encima == 901);
}

static void zona(int id, int x, int y, int an, int al)
{
	if (n_zn < MAX_ZN) {
		zn[n_zn].id = id;
		zn[n_zn].x = x;
		zn[n_zn].y = y;
		zn[n_zn].an = an;
		zn[n_zn].al = al;
		n_zn++;
	}
}

static void pinta_panel(void)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), x = lado_x, w = lado_w, y = vy, h = vh + UI_DESP, i, th = U + ui_esc(14);

	if (!panel || w <= 0)
		return;
	lz_rect(l, x, y, w, h, UI_FONDO);
	lz_raya_v(l, x + w - 1, y, h, UI_RAYA);
	/* las dos pestañas del panel */
	{
		const char *t1 = "Páginas", *t2 = "Índice";
		int w1 = (w - ui_esc(12)) / 2;

		for (i = 0; i < 2; i++) {
			int bx = x + ui_esc(6) + i * w1, act = panel == i + 1;
			const char *t = i ? t2 : t1;

			if (act) {
				lz_redondeado(l, bx, y + ui_esc(4), w1 - ui_esc(2), th - ui_esc(6), ui_esc(6), UI_PULSADO);
				lz_rect(l, bx + ui_esc(10), y + th - ui_esc(5), w1 - ui_esc(22), ui_esc(3), UI_ACENTO);
				ap_centrado(l, bx + w1 / 2, y + (th - U) / 2 + lz_ui_base(), t, i == 1 && !n_marc ? UI_TINTA_GRIS : UI_TINTA, 1);
			} else
				ap_centrado(l, bx + w1 / 2, y + (th - U) / 2 + lz_ui_base(), t, i == 1 && !n_marc ? UI_TINTA_GRIS : UI_TINTA, 0);
			zona(i ? Z_PANEL_MARC : Z_PANEL_MINI, bx, y, w1, th);
		}
	}
	y += th + ui_esc(6);
	h -= th + ui_esc(6);
	lz_recorte(l, x, y, w - 1, h);
	if (panel == 1 && doc) {
		int celda = lado_mini + U + ui_esc(20), vis = h / celda + 1;

		if (mini_primera > n_pag - h / celda)
			mini_primera = n_pag - h / celda;
		if (mini_primera < 0)
			mini_primera = 0;
		for (i = mini_primera; i < n_pag && i < mini_primera + vis; i++) {
			int cy = y + (i - mini_primera) * celda + ui_esc(6), mw, mh;
			double s = lado_mini / (pw[i] > ph[i] ? pw[i] : ph[i]);
			char n[16];

			if (!mini[i])
				PROTEGIDO(mini[i] = pinta_pagina(doc, (u32)i, 0, lado_mini), mini[i] = NULL);
			mw = (int)(pw[i] * s);
			mh = (int)(ph[i] * s);
			if (mini[i])
				lz_imagen(l, mini[i]->px, mini[i]->an, mini[i]->al, x + (w - mw) / 2, cy, mw, mh, 0);
			else
				lz_rect(l, x + (w - mw) / 2, cy, mw, mh, 0xFFFFFF);
			if (i == pagina)
				lz_marco_grueso(l, x + (w - mw) / 2 - 3, cy - 3, mw + 6, mh + 6, ui_esc(3), UI_ACENTO);
			else
				lz_marco(l, x + (w - mw) / 2, cy, mw, mh, encima == Z_MINI + i ? UI_ACENTO : UI_RAYA_FUERTE);
			fmt(n, sizeof n, "%d", i + 1);
			ap_centrado(l, x + w / 2, cy + mh + ui_esc(4) + lz_ui_base(), n, UI_TINTA, i == pagina);
			zona(Z_MINI + i, x, cy, w, celda - ui_esc(6));
		}
	} else if (panel == 2) {
		int fila = U + ui_esc(10), vis = h / fila;

		if (!n_marc)
			lz_ui(l, x + ui_esc(12), y + ui_esc(8) + lz_ui_base(), "Este PDF no tiene índice", UI_TINTA_GRIS);
		if (marc_primera > n_marc - vis)
			marc_primera = n_marc - vis;
		if (marc_primera < 0)
			marc_primera = 0;
		for (i = marc_primera; i < n_marc && i < marc_primera + vis; i++) {
			int ry = y + (i - marc_primera) * fila, sangria = ui_esc(10) + marc[i].nivel * ui_esc(14);
			int act = marc[i].pag == pagina;

			if (encima == Z_MARC + i)
				lz_redondeado(l, x + ui_esc(4), ry, w - ui_esc(8), fila - 2, ui_esc(6), UI_ENCIMA);
			if (act)
				lz_rect(l, x + ui_esc(4), ry + ui_esc(4), ui_esc(3), fila - ui_esc(10), UI_ACENTO);
			lz_recorte(l, x + sangria, ry, w - sangria - ui_esc(8), fila);
			if (act || !marc[i].nivel)
				lz_ui_negrita(l, x + sangria, ry + (fila - U) / 2 + lz_ui_base(), marc[i].t, UI_TINTA);
			else
				lz_ui(l, x + sangria, ry + (fila - U) / 2 + lz_ui_base(), marc[i].t, UI_TINTA);
			lz_recorte(l, x, y, w - 1, h);
			zona(Z_MARC + i, x, ry, w, fila);
		}
	}
	lz_sin_recorte(l);
}

/* ---- buscar ---- */
typedef struct {
	texto_pag *t;
	u32 cabe, cabe_l;
	int hay, blanco, espacio;
	double x_fin, y, tam;
} recoge;

static void mete(recoge *r, const char *s, u32 n)
{
	texto_pag *t = r->t;

	if (t->n + n + 8 > r->cabe) {
		u32 c = r->cabe ? r->cabe * 2 : 4096;
		char *x;

		while (c < t->n + n + 8)
			c *= 2;
		if (c > 32u * 1024 * 1024)
			return;
		x = so_repide(t->t, c);
		if (!x)
			return;
		t->t = x;
		r->cabe = c;
	}
	memcpy(t->t + t->n, s, n);
	t->n += n;
	t->t[t->n] = 0;
}

static void caja_letra(recoge *r, double x0, double y0, double x1, double y1)
{
	texto_pag *t = r->t;

	if (t->n_letras + 1 > r->cabe_l) {
		u32 c = r->cabe_l ? r->cabe_l * 2 : 1024;
		float *a = so_repide(t->caja, sizeof(float) * 4 * c);
		u32 *b;

		if (!a)
			return;
		t->caja = a;
		b = so_repide(t->ini, sizeof(u32) * c);
		if (!b)
			return;
		t->ini = b;
		r->cabe_l = c;
	}
	t->caja[4 * t->n_letras] = (float)x0;
	t->caja[4 * t->n_letras + 1] = (float)y0;
	t->caja[4 * t->n_letras + 2] = (float)x1;
	t->caja[4 * t->n_letras + 3] = (float)y1;
	t->ini[t->n_letras] = t->n;
	t->n_letras++;
}

static void letra_cb(void *u, pfuente *f, u32 codigo, const u32 *uni, int n_uni, double x, double y, double ancho, double tam, double ex, double ey)
{
	recoge *r = u;
	int k;
	char b[48];
	u32 nb = 0;

	(void)f;
	if (codigo == 0xFFFFFFFF) {
		r->espacio = 1;
		return;
	}
	if (tam <= 0)
		tam = 1;
	if (r->hay) {
		double dx = x - r->x_fin, dy = y - r->y, ref = tam < r->tam ? tam : r->tam;

		if (dy > 0.6 * ref || dy < -0.6 * ref || dx < -3 * ref) {
			mete(r, "\n", 1);
			r->blanco = 1;
		} else if ((dx > 0.18 * ref || r->espacio) && !r->blanco) {
			mete(r, " ", 1);
			r->blanco = 1;
		}
	}
	r->espacio = 0;
	for (k = 0; k < n_uni && k < 8; k++) {
		u32 c = uni[k];

		if (c == 0 || (c < 32 && c != '\t') || (c >= 0xD800 && c < 0xE000) || c > 0x10FFFF)
			continue;
		if (c == 0xA0 || c == '\t')
			c = ' ';
		if (c == ' ') {
			if (r->blanco)
				continue;
			r->blanco = 1;
		} else
			r->blanco = 0;
		nb += (u32)utf8_pon(c, b + nb);
	}
	if (nb) {
		caja_letra(r, x, y - tam * 0.8, x + ancho * (ex ? ex : 1), y + tam * 0.22);
		mete(r, b, nb);
	}
	r->hay = 1;
	r->x_fin = x + ancho * ex;
	r->y = y + ancho * ey;
	r->tam = tam;
}

static void texto_de(int i)
{
	recoge r;

	if (tp[i].hecho)
		return;
	memset(&r, 0, sizeof r);
	r.t = &tp[i];
	tp[i].hecho = 1;
	PROTEGIDO(recorre_texto(doc, (u32)i, letra_cb, &r), (void)0);
	if (!tp[i].t)
		mete(&r, "", 0);
}

/* lo de «q» en s, sin mirar mayúsculas ni tildes: dónde empieza y acaba */
static int busca_en(const char *s, u32 n, u32 desde, u32 *a, u32 *b)
{
	u32 i, k = largo(q);

	for (i = desde; i < n; i++) {
		u32 x = i, y = 0;
		int si = 1;

		if (((u8)s[i] & 0xC0) == 0x80)
			continue;
		while (y < k) {
			u32 c1, c2;

			if (x >= n) {
				si = 0;
				break;
			}
			x += (u32)utf8_lee((const u8 *)s + x, n - x, &c1);
			y += (u32)utf8_lee((const u8 *)q + y, k - y, &c2);
			if (minuscula(sin_tilde(c1)) != minuscula(sin_tilde(c2))) {
				si = 0;
				break;
			}
		}
		if (si) {
			*a = i;
			*b = x;
			return 1;
		}
	}
	return 0;
}

static void busca_todo(void)
{
	int i;

	n_hall = 0;
	hall_n = -1;
	if (!doc || !q[0])
		return;
	for (i = 0; i < n_pag && n_hall < MAX_HALL; i++) {
		u32 desde = 0, a, b;

		texto_de(i);
		while (n_hall < MAX_HALL && busca_en(tp[i].t, tp[i].n, desde, &a, &b)) {
			hall[n_hall].pag = i;
			hall[n_hall].a = a;
			hall[n_hall].b = b;
			n_hall++;
			desde = b > a ? b : a + 1;
		}
	}
	/* el primero desde la página de ahora */
	for (i = 0; i < n_hall; i++)
		if (hall[i].pag >= pagina) {
			hall_n = i;
			break;
		}
	if (hall_n < 0 && n_hall)
		hall_n = 0;
	dice("lector: «%s»: %d", q, n_hall);
}

static void ve_hallado(void)
{
	int i = hall_n, p;
	u32 j;

	if (i < 0 || i >= n_hall)
		return;
	p = hall[i].pag;
	texto_de(p);
	for (j = 0; j < tp[p].n_letras; j++)
		if (tp[p].ini[j] >= hall[i].a) {
			double r[4] = { caja[p][0] + tp[p].caja[4 * j], caja[p][3] - tp[p].caja[4 * j + 3], caja[p][0] + tp[p].caja[4 * j + 2], caja[p][3] - tp[p].caja[4 * j + 1] };
			int x, y, w, h;

			rect_pantalla(p, r, &x, &y, &w, &h);
			if (y < vy + vh / 6 || y + h > vy + vh * 5 / 6) {
				desp_y += y - (vy + vh / 3);
				limita();
			}
			break;
		}
	if (j >= tp[p].n_letras)
		ve_pagina(p);
	pagina_de_ahora();
	A.sucio = 1;
}

static void sig_hallado(int atras)
{
	if (!n_hall) {
		busca_todo();
		if (!n_hall) {
			avisa("No está «%s»", q);
			return;
		}
	} else
		hall_n = (hall_n + (atras ? n_hall - 1 : 1)) % n_hall;
	ve_hallado();
}

static void campo_txt(int id, int x, int y, int an, int al, const char *et, const char *t, int foco, int cur)
{
	lienzo *l = &A.l;
	int U = lz_ui_alto(), ew = lz_ui_ancho(et) + ui_esc(10);
	char a[256];

	lz_ui(l, x, y + (al - U) / 2 + lz_ui_base(), et, UI_TINTA);
	x += ew;
	an -= ew;
	lz_redondeado(l, x, y, an, al, ui_esc(6), ui_t->campo);
	lz_marco_redondeado(l, x, y, an, al, ui_esc(6), foco ? UI_ACENTO : UI_RAYA_FUERTE);
	if (foco)
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, ui_esc(5), UI_ACENTO);
	lz_recorte(l, x + ui_esc(6), y, an - ui_esc(12), al);
	lz_ui(l, x + ui_esc(8), y + (al - U) / 2 + lz_ui_base(), t, UI_TINTA);
	if (foco) {
		copia(a, t, (u32)cur + 1 < sizeof a ? (u32)cur + 1 : sizeof a);
		lz_rect(l, x + ui_esc(8) + lz_ui_ancho(a), y + ui_esc(4), 2, al - ui_esc(8), UI_TINTA);
	}
	lz_sin_recorte(l);
	zona(id, x, y, an, al);
}

static void pinta_buscar(int y, int al)
{
	lienzo *l = &A.l;
	int h = ui_alto_control(), x = ui_esc(12), bw = ui_esc(44), w1 = l->an * 40 / 100;
	char t[80];

	lz_rect(l, 0, y, l->an, al, UI_FONDO);
	lz_raya_h(l, 0, y, l->an, UI_RAYA);
	y += (al - h) / 2;
	campo_txt(Z_B_CAMPO, x, y, w1, h, "Buscar", q, foco_bus, q_cur);
	x += w1 + ui_esc(8);
	ap_boton(l, x, y, bw, h, "\xe2\x80\xb9", AB_NORMAL, encima == Z_B_ANT, pulsado == Z_B_ANT, 0, 0);
	zona(Z_B_ANT, x, y, bw, h);
	ap_boton(l, x + bw + ui_esc(6), y, bw, h, "\xe2\x80\xba", AB_NORMAL, encima == Z_B_SIG, pulsado == Z_B_SIG, 0, 0);
	zona(Z_B_SIG, x + bw + ui_esc(6), y, bw, h);
	x += 2 * bw + ui_esc(18);
	if (!q[0])
		t[0] = 0;
	else if (!n_hall)
		copia(t, "Ninguno (Intro: buscar)", sizeof t);
	else
		fmt(t, sizeof t, "%d de %d  \xc2\xb7  página %d", hall_n + 1, n_hall, hall[hall_n >= 0 ? hall_n : 0].pag + 1);
	lz_ui(l, x, y + (h - lz_ui_alto()) / 2 + lz_ui_base(), t, UI_TINTA_GRIS);
	ap_boton(l, l->an - bw - ui_esc(12), y, bw, h, "\xc3\x97", AB_NORMAL, encima == Z_B_CIERRA, 0, 0, 0);
	zona(Z_B_CIERRA, l->an - bw - ui_esc(12), y, bw, h);
}

/* ---- la cinta ---- */
#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define S { .tipo = UB_SEPARA }
#ifdef OFI_CLASICA
/* (la cara clásica de Hispa-Pentium, ap_clasica.c: los menús desplegables
 * como los de Pluma 2, con sus atajos, y debajo una barra de herramientas) */
#define M(i, t, ro) { .id = (i), .tipo = (t), .rotulo = (ro) }
static ui_boton m_archivo[] = {
	M(O_ABRIR, UB_BOTON, "Abrir... (Ctrl+A)"), M(O_IMPRIMIR, UB_BOTON, "Imprimir... (Ctrl+P)"), S,
	M(O_GUARDAR, UB_BOTON, "Guardar el formulario (Ctrl+G)"), M(O_GUARDAR_COMO, UB_BOTON, "Guardar el formulario como..."), S,
	M(O_PROPIEDADES, UB_BOTON, "Propiedades..."), S, M(AP_SALIR, UB_BOTON, "Salir"),
};
static ui_boton m_edicion[] = {
	M(O_COPIAR_TEXTO, UB_BOTON, "Copiar el texto de la página (Ctrl+C)"), S, M(O_BUSCAR, UB_BOTON, "Buscar... (Ctrl+B)"),
	M(O_SIG, UB_BOTON, "Buscar el siguiente (F3)"), M(O_ANT, UB_BOTON, "Buscar el anterior (Mayús+F3)"),
};
static ui_boton m_ver[] = {
	M(O_ZOOM, UB_LISTA, "Zoom..."), M(O_ANCHO, UB_CONMUTA, "Al ancho de la ventana (Ctrl+0)"), M(O_PAGINA, UB_CONMUTA, "La página entera"),
	M(O_MAS, UB_BOTON, "Acercar (Ctrl++)"), M(O_MENOS, UB_BOTON, "Alejar (Ctrl+\xe2\x88\x92)"), S,
	M(O_GIRAR, UB_BOTON, "Girar la vista (Ctrl+R)"), S, M(O_MINIATURAS, UB_CONMUTA, "Las páginas en pequeño"),
	M(O_MARCADORES, UB_CONMUTA, "El índice (los marcadores)"),
};
static ui_boton m_ir[] = {
	M(O_PRIMERA, UB_BOTON, "La primera página (Inicio)"), M(O_PAG_ANT, UB_BOTON, "La página anterior (Re Pág)"),
	M(O_PAG_SIG, UB_BOTON, "La página siguiente (Av Pág)"), M(O_ULTIMA, UB_BOTON, "La última página (Fin)"),
};
static ui_boton m_form[] = {
	M(O_RELLENAR, UB_CONMUTA, "Ver los campos para rellenarlos"), S, M(O_GUARDAR, UB_BOTON, "Guardar el formulario (Ctrl+G)"),
	M(O_GUARDAR_COMO, UB_BOTON, "Guardar el formulario como..."), M(O_DESHACER_FORM, UB_BOTON, "Dejar los campos como estaban"),
};
static ui_boton m_ayuda[] = {
	M(AP_AYUDA, UB_BOTON, "Ayuda: las teclas (F1)"), S, M(AP_OPCION + 0, UB_BOTON, "Acerca del Lector de PDF"),
};
#undef M
/* la barra de herramientas */
static ui_boton rapidos[] = {
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir un PDF (Ctrl+A)", NULL),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P): el PDF a la impresora de siempre", NULL), S,
	B(O_COPIAR_TEXTO, UB_BOTON, IC_COPIAR, "El texto de esta página, al portapapeles (Ctrl+C)", NULL),
	B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar en todo el documento (Ctrl+B)", NULL), S,
	{ .id = O_ZOOM, .tipo = UB_LISTA, .ayuda = "El zoom (Ctrl+rueda)", .ancho = 80 },
	B(O_MENOS, UB_BOTON, IC_NADA, "Más pequeño (Ctrl+\xe2\x88\x92)", "\xe2\x88\x92"),
	B(O_MAS, UB_BOTON, IC_NADA, "Más grande (Ctrl++)", "+"),
	B(O_ANCHO, UB_CONMUTA, IC_NADA, "Las páginas, al ancho de la ventana (Ctrl+0)", "Al ancho"),
	B(O_PAGINA, UB_CONMUTA, IC_NADA, "La página entera a la vista", "Página entera"), S,
	B(O_PAG_ANT, UB_BOTON, IC_NADA, "La página de antes (Re Pág)", "\xe2\x97\x80"),
	B(O_PAG_SIG, UB_BOTON, IC_NADA, "La página siguiente (Av Pág)", "\xe2\x96\xb6"), S,
	B(O_MINIATURAS, UB_CONMUTA, IC_NADA, "Las páginas en pequeño, a la izquierda", "Páginas"),
	B(O_MARCADORES, UB_CONMUTA, IC_NADA, "El índice del documento (sus marcadores)", "Índice"),
};
#undef B
#undef S
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Archivo", m_archivo, NP(m_archivo) }, { "&Edición", m_edicion, NP(m_edicion) }, { "&Ver", m_ver, NP(m_ver) },
	{ "&Ir", m_ir, NP(m_ir) }, { "&Formulario", m_form, NP(m_form) }, { "&?", m_ayuda, NP(m_ayuda) },
};
#else
static ui_boton c_doc[] = {
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir un PDF (Ctrl+O)", "Abrir"),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P): el PDF a la impresora de siempre", "Imprimir"),
	S,
	B(O_COPIAR_TEXTO, UB_BOTON, IC_COPIAR, "El texto de esta página, al portapapeles", "Copiar el texto"),
	B(O_PROPIEDADES, UB_BOTON, IC_NADA, "El título, el autor, las páginas, la contraseña...", "Propiedades"),
};
static ui_boton c_ver[] = {
	{ .id = O_ZOOM, .tipo = UB_LISTA, .ayuda = "El zoom (Ctrl+rueda)", .ancho = 96 },
	B(O_ANCHO, UB_CONMUTA, IC_NADA, "Las páginas, al ancho de la ventana", "Al ancho"),
	B(O_PAGINA, UB_CONMUTA, IC_NADA, "La página entera a la vista", "Página entera"),
	B(O_MENOS, UB_BOTON, IC_NADA, "Más pequeño (Ctrl+−)", "\xe2\x88\x92"),
	B(O_MAS, UB_BOTON, IC_ZOOM, "Más grande (Ctrl++)", "+"),
	S,
	B(O_GIRAR, UB_BOTON, IC_NADA, "Girar la vista 90° (Ctrl+R): el PDF no cambia", "Girar"),
	S,
	B(O_MINIATURAS, UB_CONMUTA, IC_NADA, "Las páginas en pequeño, a la izquierda", "Páginas"),
	B(O_MARCADORES, UB_CONMUTA, IC_NADA, "El índice del documento (sus marcadores)", "Índice"),
};
static ui_boton c_buscar[] = {
	B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar en todo el documento (Ctrl+F)", "Buscar"),
	B(O_ANT, UB_BOTON, IC_NADA, "El anterior (Mayús+F3)", "Anterior"),
	B(O_SIG, UB_BOTON, IC_NADA, "El siguiente (F3)", "Siguiente"),
	S,
	B(O_PRIMERA, UB_BOTON, IC_NADA, "La primera página (Inicio)", "Primera"),
	B(O_PAG_ANT, UB_BOTON, IC_NADA, "La página de antes (RePág)", "Anterior"),
	B(O_PAG_SIG, UB_BOTON, IC_NADA, "La página siguiente (AvPág)", "Siguiente"),
	B(O_ULTIMA, UB_BOTON, IC_NADA, "La última (Fin)", "Última"),
};
static ui_boton c_form[] = {
	B(O_RELLENAR, UB_CONMUTA, IC_NADA, "Ver los campos del formulario (recuadrados) para rellenarlos", "Ver los campos"),
	S,
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar el formulario relleno, en el mismo PDF (Ctrl+G)", "Guardar"),
	B(O_GUARDAR_COMO, UB_BOTON, IC_NADA, "Guardar el formulario relleno en otro PDF", "Guardar como"),
	B(O_DESHACER_FORM, UB_BOTON, IC_DESHACER, "Dejar los campos como estaban", "Como estaba"),
};
static ui_boton rapidos[12] = {
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir (Ctrl+O)", NULL),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P)", NULL),
	B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar (Ctrl+F)", NULL),
};
#undef B
#undef S
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Documento", c_doc, NP(c_doc) }, { "&Ver", c_ver, NP(c_ver) }, { "&Buscar", c_buscar, NP(c_buscar) }, { "&Formulario", c_form, NP(c_form) },
};

#endif
static void estado_cinta(void)
{
	int k, i;

	for (k = -1; k < A.cinta.n; k++) {
		ui_boton *d = k < 0 ? A.cinta.rapidos : A.cinta.p[k].b;
		int nd = k < 0 ? A.cinta.n_rapidos : A.cinta.p[k].n;

		for (i = 0; i < nd; i++) {
			int id = d[i].id;

			if (d[i].tipo == UB_SEPARA || id >= 0x7F00)
				continue;
			d[i].apagado = !doc && id != O_ABRIR;
			switch (id) {
			case O_ZOOM: fmt(d[i].texto, sizeof d[i].texto, "%d %%", zoom); break;
			case O_ANCHO: d[i].activo = zoom_modo == Z_ANCHO; break;
			case O_PAGINA: d[i].activo = zoom_modo == Z_PAGINA; break;
			case O_MINIATURAS: d[i].activo = panel == 1; break;
			case O_MARCADORES: d[i].activo = panel == 2; d[i].apagado = !n_marc; break;
			case O_RELLENAR: d[i].activo = rellenar; d[i].apagado = !n_campos; break;
			case O_GUARDAR:
			case O_DESHACER_FORM: d[i].apagado = !form_cambiado; break;
			case O_GUARDAR_COMO: d[i].apagado = !n_campos; break;
			}
		}
	}
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int y0, al_bus = buscando ? ui_alto_control() + ui_esc(14) : 0;
	char est[300];

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo2);
	n_zn = 0;
	estado_cinta();
	y0 = ap_cinta_pinta();
	lado_x = 0;
	lado_w = panel && doc ? ui_esc(190) : 0;
	lado_mini = ui_esc(130);
	vx = lado_w;
	vy = y0;
	vw = l->an - lado_w - UI_DESP;
	vh = l->al - ap_estado_alto() - al_bus - y0 - UI_DESP;
	if (doc) {
		pon_esc();
		coloca_paginas();
		limita();
	}
	pinta_paginas();
	pinta_panel();
	if (buscando)
		pinta_buscar(l->al - ap_estado_alto() - al_bus, al_bus);
	if (doc)
		fmt(est, sizeof est, "Página %d de %d|%d %%  \xc2\xb7  %s%s%s", pagina + 1, n_pag, zoom, titulo, n_campos ? "  \xc2\xb7  formulario" : "",
		    form_cambiado ? " (con cambios)" : "");
	else
		copia(est, "Sin documento|Lector de PDF", sizeof est);
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- los cuadros ---- */
static ah_dialogo dlg;
static const char *const EXT_PDF[] = { "PDF", "" };
static int dlg_modo;		/* 0 abrir, 1 guardar como */

static void dlg_abre(void);

static void guarda_form(const char *r)
{
	const char *err = NULL;
	int ok = -1;
	char tmp[1000];

	if (!doc)
		return;
	/* a otro y luego el nombre (el de antes, si es el mismo, se lee de la memoria) */
	fmt(tmp, sizeof tmp, "%s.guardando", r);
	PROTEGIDO(ok = form_guarda(doc, campos, n_campos, tmp, &err), (ok = -1, err = hpdf_mensaje));
	if (ok) {
		avisa("No se ha podido guardar: %s", err ? err : "?");
		so_borra(tmp);
		return;
	}
	if (so_renombra(tmp, r)) {
		so_borra(r);
		if (so_renombra(tmp, r)) {
			/* (revisión 10/12/2026) lo guardado no se pierde: se dice
			 * dónde está (antes solo «no se ha podido», y el .guardando
			 * se quedaba sin que nadie lo supiera) */
			avisa("No se ha podido poner el nombre %s. Lo guardado está en %s: cámbiele el nombre", sin_carpeta(r), tmp);
			dice("lector: no se puede renombrar %s a %s: se queda", tmp, r);
			return;
		}
	}
	{
		int pag = pagina, nec;
		long dy = desp_y;

		if (abre_doc(r, clave, &nec)) {
			pagina = pag;
			desp_y = dy;
		}
	}
	avisa("Guardado el formulario: %s", sin_carpeta(r));
}

static void al_dlg(int id)
{
	int r = ah_cerrado(&dlg, id);

	if (r == 2) {
		dlg_abre();
		return;
	}
	if (r != 1)
		return;
	if (dlg_modo == 0)
		abre(dlg.ruta);
	else
		guarda_form(dlg.ruta);
}

static void al_cambiar_dlg(void)
{
	if (ah_cambia(&dlg))
		A.sucio = 1;
}

static void dlg_abre(void)
{
	ap_cuadro_abre(ah_cuadro(&dlg), al_dlg);
	A.al_cambiar = al_cambiar_dlg;
	if (dlg.guardar)
		{
			/* el foco, en el nombre, todo elegido: lo que se escribe lo sustituye */
			int k;

			for (k = 0; k < dlg.q.n; k++)
				if (dlg.q.c[k].tipo == UC_CAMPO) {
					dlg.q.foco = k;
					dlg.q.c[k].ancla = 0;
					dlg.q.c[k].cursor = (int)utf8_cuenta(dlg.q.c[k].valor, largo(dlg.q.c[k].valor));
				}
		}
}

static void pide_archivo(int modo)
{
	memset(&dlg, 0, sizeof dlg);
	dlg_modo = modo;
	dlg.guardar = modo == 1;
	dlg.titulo = modo ? "Guardar el formulario como" : "Abrir un PDF";
	dlg.tipos = "Documentos PDF|Todos los archivos";
	dlg.exts = EXT_PDF;
	if (ruta[0]) {
		const char *s = sin_carpeta(ruta);

		copia(dlg.carpeta, ruta, sizeof dlg.carpeta);
		if (s > ruta)
			dlg.carpeta[s - ruta - 1] = 0;
		if (modo)
			copia(dlg.nombre, s, sizeof dlg.nombre);
	}
	dlg_abre();
}

static void imprime(void)
{
	char imp[300], msj[300];

	if (!doc)
		return;
	if (form_cambiado) {
		ap_aviso_cuadro("Imprimir", "El formulario tiene cambios sin guardar: guárdelo antes, para que salgan en el papel.");
		return;
	}
	if (!so_impresora(imp, sizeof imp)) {
		ap_aviso_cuadro("Imprimir", "No hay ninguna impresora puesta. Póngala con la orden IMPRIMIR («IMPRIMIR PON ipp://...») o desde Pluma (Imprimir).");
		return;
	}
	if (so_imprime(ruta, titulo, msj, sizeof msj))
		avisa("No se ha podido imprimir: %s", msj);
	else
		avisa("A la impresora: %s", msj[0] ? msj : imp);
}

static void propiedades(void)
{
	char t[1500], v[300];
	pobj *volatile info = NULL;
	static const char *const claves[] = { "Title", "Author", "Subject", "Creator", "Producer", NULL };
	static const char *const nombres[] = { "Título", "Autor", "Asunto", "Hecho con", "Programa" };
	volatile int i;

	if (!doc)
		return;
	fmt(t, sizeof t, "Archivo: %s\nPáginas: %d  \xc2\xb7  PDF %d.%d%s%s\n", sin_carpeta(ruta), n_pag, doc->version / 10, doc->version % 10, doc->cifrado ? "  \xc2\xb7  con contraseña" : "",
	    n_campos ? "  \xc2\xb7  con formulario" : "");
	PROTEGIDO(info = dic_r(doc, doc->trailer, "Info"), info = NULL);
	for (i = 0; claves[i] && info; i++) {
		pobj *o = NULL;

		PROTEGIDO(o = dic_r(doc, info, claves[i]), o = NULL);
		texto_obj(o, v, sizeof v);
		if (v[0]) {
			char x[400];

			fmt(x, sizeof x, "%s: %s\n", nombres[i], v);
			anade(t, x, sizeof t);
		}
	}
	fmt(v, sizeof v, "La primera página: %.0f × %.0f mm", pw[0] * 25.4 / 72, ph[0] * 25.4 / 72);
	anade(t, v, sizeof t);
	ap_aviso_cuadro("Propiedades del PDF", t);
}

/* ---- las órdenes ---- */
static void zoom_a(int z)
{
	zoom_modo = Z_FIJO;
	if (z < 25)
		z = 25;
	if (z > 400)
		z = 400;
	{
		/* (lo que se ve sigue en su sitio) */
		double antes = esc;

		zoom = z;
		esc = zoom * 96.0 / 72.0 / 100.0;
		desp_y = (long)((desp_y + vh / 2) * esc / antes) - vh / 2;
		desp_x = (long)((desp_x + vw / 2) * esc / antes) - vw / 2;
	}
	A.sucio = 1;
}

static void orden(int o)
{
	switch (o) {
	case O_ABRIR: pide_archivo(0); break;
	case O_IMPRIMIR: imprime(); break;
	case O_GUARDAR:
		if (form_cambiado)
			guarda_form(ruta);
		break;
	case O_GUARDAR_COMO: pide_archivo(1); break;
	case O_COPIAR_TEXTO:
		if (doc) {
			texto_de(pagina);
			if (tp[pagina].n) {
				so_al_portapapeles(tp[pagina].t, tp[pagina].n);
				avisa("El texto de la página %d, copiado", pagina + 1);
			} else
				avisa("La página %d no tiene texto (¿es una imagen escaneada?)", pagina + 1);
		}
		break;
	case O_PROPIEDADES: propiedades(); break;
	case O_ZOOM: {
		ui_boton *b = ui_cinta_boton(&A.cinta, O_ZOOM);

		so_menu(A.v, b && b->an ? b->x : ui_esc(20), b && b->an ? b->y + b->al : ui_esc(60), "Al ancho|Página entera|-|50 %|75 %|100 %|125 %|150 %|200 %|300 %|400 %", 0, 0x6500);
		break;
	}
	case O_ANCHO: zoom_modo = Z_ANCHO; break;
	case O_PAGINA: zoom_modo = Z_PAGINA; ve_pagina(pagina); break;
	case O_MAS: zoom_a(zoom < 100 ? zoom + 25 : zoom + 50); break;
	case O_MENOS: zoom_a(zoom <= 100 ? zoom - 25 : zoom - 50); break;
	case O_GIRAR:
		giro_vista = (giro_vista + 90) % 360;
		avisa("La vista, girada %d°", giro_vista);
		break;
	case O_MINIATURAS: panel = panel == 1 ? 0 : 1; break;
	case O_MARCADORES: panel = panel == 2 ? 0 : 2; break;
	case O_BUSCAR:
		buscando = 1;
		foco_bus = 1;
		q_cur = (int)largo(q);
		break;
	case O_SIG: sig_hallado(0); break;
	case O_ANT: sig_hallado(1); break;
	case O_PRIMERA: ve_pagina(0); break;
	case O_ULTIMA: ve_pagina(n_pag - 1); break;
	case O_PAG_ANT: ve_pagina(pagina - 1); break;
	case O_PAG_SIG: ve_pagina(pagina + 1); break;
	case O_RELLENAR: rellenar = !rellenar; break;
	case O_DESHACER_FORM: {
		int nec, pag = pagina;
		long dy = desp_y;

		if (abre_doc(ruta, clave, &nec)) {
			pagina = pag;
			desp_y = dy;
			avisa("Los campos, como estaban");
		}
		break;
	}
	default:
		ap_orden_comun(o);
	}
	A.sucio = 1;
}

/* ---- editar un campo ---- */
static void acaba_edicion(int guardar)
{
	if (editando < 0)
		return;
	if (guardar && strcmp(campos[editando].valor, ed_txt)) {
		copia(campos[editando].valor, ed_txt, sizeof campos[0].valor);
		campos[editando].cambiado = 1;
		form_cambiado = 1;
		dice("lector: campo «%s» = «%s»", campos[editando].nombre, ed_txt);
	}
	editando = -1;
	A.sucio = 1;
}

static void empieza_edicion(int c)
{
	acaba_edicion(1);
	editando = c;
	copia(ed_txt, campos[c].valor, sizeof ed_txt);
	ed_cur = (int)largo(ed_txt);
	avisa("Escriba en «%s» (Intro: listo; Tab: el siguiente; Esc: como estaba)", campos[c].nombre);
}

static void pulsa_campo(int c)
{
	campo_pdf *f = &campos[c];

	if (f->solo_leer) {
		avisa("El campo «%s» es solo para leer", f->nombre);
		return;
	}
	if (f->tipo == CAMPO_TEXTO)
		empieza_edicion(c);
	else if (f->tipo == CAMPO_CASILLA) {
		acaba_edicion(1);
		f->marcado = !f->marcado;
		f->cambiado = 1;
		form_cambiado = 1;
		dice("lector: casilla «%s» %s", f->nombre, f->marcado ? "marcada" : "sin marcar");
	} else if (f->tipo == CAMPO_OPCION) {
		int j;

		acaba_edicion(1);
		for (j = 0; j < n_campos; j++)
			if (campos[j].num == f->num && campos[j].tipo == CAMPO_OPCION) {
				campos[j].marcado = j == c;
				campos[j].cambiado = 1;
			}
		form_cambiado = 1;
		dice("lector: opción «%s» = %s", f->nombre, f->on);
	}
	A.sucio = 1;
}

static int campo_en(int x, int y)
{
	int c;

	if (!rellenar)
		return -1;
	for (c = 0; c < n_campos; c++) {
		int bx, by, bw, bh;

		if (campos[c].tipo == CAMPO_OTRO || campos[c].pagina < 0)
			continue;
		rect_pantalla(campos[c].pagina, campos[c].rect, &bx, &by, &bw, &bh);
		if (ap_en(x, y, bx, by, bw, bh))
			return c;
	}
	return -1;
}

static void sig_campo(int atras)
{
	int c, k;

	for (k = 1; k <= n_campos; k++) {
		c = (editando + (atras ? -k : k) + n_campos * 2) % n_campos;
		if (campos[c].tipo == CAMPO_TEXTO && !campos[c].solo_leer) {
			empieza_edicion(c);
			if (campos[c].pagina >= 0 && campos[c].pagina != pagina)
				ve_pagina(campos[c].pagina);
			return;
		}
	}
}

static int tecla_texto(char *t, int *cur, u32 cabe, u32 k)
{
	int n = (int)largo(t);

	if (k == SO_RETROCESO) {
		if (*cur > 0) {
			int a = *cur - 1;

			while (a > 0 && ((u8)t[a] & 0xC0) == 0x80)
				a--;
			memmove(t + a, t + *cur, (size_t)(n - *cur + 1));
			*cur = a;
		}
	} else if (k == SO_T_SUPR) {
		if (*cur < n) {
			int b = *cur + 1;

			while (b < n && ((u8)t[b] & 0xC0) == 0x80)
				b++;
			memmove(t + *cur, t + b, (size_t)(n - b + 1));
		}
	} else if (k == SO_T_IZQUIERDA) {
		while (*cur > 0 && ((u8)t[--*cur] & 0xC0) == 0x80)
			;
	} else if (k == SO_T_DERECHA) {
		if (*cur < n)
			for ((*cur)++; *cur < n && ((u8)t[*cur] & 0xC0) == 0x80; (*cur)++)
				;
	} else if (k == SO_T_INICIO)
		*cur = 0;
	else if (k == SO_T_FIN)
		*cur = n;
	else if (k >= 0x20 && k < SO_T_BASE) {
		char b[8];
		int m = utf8_pon(k, b);

		if ((u32)(n + m) + 1 < cabe) {
			memmove(t + *cur + m, t + *cur, (size_t)(n - *cur + 1));
			memcpy(t + *cur, b, (size_t)m);
			*cur += m;
		}
	} else
		return 0;
	return 1;
}

/* ---- el ratón ---- */
static int zona_en(int x, int y)
{
	int i;

	for (i = n_zn - 1; i >= 0; i--)
		if (ap_en(x, y, zn[i].x, zn[i].y, zn[i].an, zn[i].al))
			return zn[i].id;
	if (ap_en(x, y, desp_v.x, desp_v.y, desp_v.an, desp_v.al))
		return 900;
	if (ap_en(x, y, desp_h.x, desp_h.y, desp_h.an, desp_h.al))
		return 901;
	if (ap_en(x, y, vx, vy, vw, vh)) {
		int c = campo_en(x, y);

		return c >= 0 ? Z_CAMPO + c : 902;
	}
	return -1;
}

static void pulsa_zona(int z)
{
	if (z >= Z_MINI && z < Z_MINI + n_pag)
		ve_pagina(z - Z_MINI);
	else if (z >= Z_MARC && z < Z_MARC + n_marc) {
		if (marc[z - Z_MARC].pag >= 0)
			ve_pagina(marc[z - Z_MARC].pag);
		else
			avisa("Ese marcador no lleva a ninguna página");
	} else if (z >= Z_CAMPO && z < Z_CAMPO + n_campos)
		pulsa_campo(z - Z_CAMPO);
	else
		switch (z) {
		case Z_PANEL_MINI: panel = 1; break;
		case Z_PANEL_MARC: panel = 2; break;
		case Z_B_ANT: sig_hallado(1); break;
		case Z_B_SIG: sig_hallado(0); break;
		case Z_B_CIERRA: buscando = 0; foco_bus = 0; break;
		case Z_B_CAMPO: foco_bus = 1; break;
		}
	A.sucio = 1;
}

static void raton(const so_suceso *s)
{
	int id, z;

	if (arrastra_desp) {
		if (s->clase == SO_MUEVE && (s->botones & SO_BOTON_IZQ)) {
			if (arrastra_desp == 1)
				desp_y = ui_desp_arrastra(&desp_v, arr_pos0, arr_de, s->y);
			else
				desp_x = ui_desp_arrastra(&desp_h, arr_pos0, arr_de, s->x);
			limita();
			pagina_de_ahora();
			A.sucio = 1;
		} else if (s->clase == SO_SUBE)
			arrastra_desp = 0;
		return;
	}
	if (arrastra_mano) {
		if (s->clase == SO_MUEVE && (s->botones & SO_BOTON_IZQ)) {
			desp_y = mano_dy - (s->y - mano_y);
			desp_x = mano_dx - (s->x - mano_x);
			limita();
			pagina_de_ahora();
			A.sucio = 1;
		} else if (s->clase == SO_SUBE)
			arrastra_mano = 0;
		return;
	}
	if (ap_raton_cinta(s, &id)) {
		if (id == AP_AYUDA)
			ap_aviso_cuadro("Las teclas del Lector de PDF", "Ctrl+O abrir, Ctrl+P imprimir, Ctrl+F buscar (F3 el siguiente), Ctrl+G guardar el formulario.\nLas flechas, la rueda, RePág y AvPág, Inicio y Fin: moverse. Ctrl+rueda, Ctrl++ y Ctrl+−: el zoom; Ctrl+0: al ancho; Ctrl+R: girar la vista.\nLos campos del formulario: se pulsan y se escribe (Tab, el siguiente; Intro, listo).\nArrastrar con el ratón: mover la página.");
		else if (id >= 0)
			orden(id);
		return;
	}
	z = zona_en(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (z != encima) {
			encima = z;
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_BAJA && (s->botones & SO_BOTON_IZQ)) {
		if (z == 900 || z == 901) {
			ui_desp *d = z == 900 ? &desp_v : &desp_h;
			int qd = ui_desp_en(d, s->x, s->y);
			long *pos = z == 900 ? &desp_y : &desp_x;

			if (qd == 5) {
				arrastra_desp = z == 900 ? 1 : 2;
				arr_de = z == 900 ? s->y : s->x;
				arr_pos0 = (i32)*pos;
			} else if (qd == 1 || qd == 3)
				*pos -= qd == 1 ? 40 : d->visto;
			else if (qd == 2 || qd == 4)
				*pos += qd == 2 ? 40 : d->visto;
			limita();
			pagina_de_ahora();
			A.sucio = 1;
			return;
		}
		if (z == 902) {
			acaba_edicion(1);
			arrastra_mano = 1;
			mano_x = s->x;
			mano_y = s->y;
			mano_dx = desp_x;
			mano_dy = desp_y;
			return;
		}
		pulsado = z;
		if (z >= Z_CAMPO || z == Z_B_CAMPO)
			pulsa_zona(z);
		A.sucio = 1;
		return;
	}
	if (s->clase == SO_SUBE) {
		if (pulsado >= 0 && pulsado == z && z < Z_CAMPO && z != Z_B_CAMPO)
			pulsa_zona(z);
		pulsado = -1;
		A.sucio = 1;
	}
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0, ext = (s->mods & SO_CON_MAYUS) != 0;

	if (ap_tecla_cinta(s))
		return;
	if (editando >= 0) {
		if (t == SO_INTRO && !(campos[editando].multilinea && ctrl)) {
			if (campos[editando].multilinea && !ctrl && 0)
				return;
			acaba_edicion(1);
			return;
		}
		if (t == SO_ESC) {
			acaba_edicion(0);
			return;
		}
		if (t == SO_TAB || t == SO_T_MAYUS_TAB) {
			sig_campo(t == SO_T_MAYUS_TAB || ext);
			return;
		}
		if (!ctrl && tecla_texto(ed_txt, &ed_cur, sizeof ed_txt, t)) {
			A.sucio = 1;
			return;
		}
	}
	if (buscando && foco_bus && !ctrl) {
		if (t == SO_INTRO) {
			if (n_hall)
				sig_hallado(ext);
			else {
				busca_todo();
				if (n_hall)
					ve_hallado();
				else
					avisa("No está «%s»", q);
			}
			A.sucio = 1;
			return;
		}
		if (t == SO_ESC) {
			buscando = 0;
			A.sucio = 1;
			return;
		}
		if (tecla_texto(q, &q_cur, sizeof q, t)) {
			n_hall = 0;
			hall_n = -1;
			A.sucio = 1;
			return;
		}
	}
	if (t == SO_T_F1) {
		so_suceso x = { .clase = SO_SUBE };
		int id;

		(void)x;
		(void)id;
#ifdef OFI_CLASICA
		/* (los atajos de Pluma: Ctrl+A abrir, Ctrl+B buscar; los de antes siguen) */
		ap_aviso_cuadro("Las teclas del Lector de PDF", "Ctrl+A abrir, Ctrl+P imprimir, Ctrl+B buscar (F3 el siguiente), Ctrl+G guardar el formulario, Ctrl+C copiar el texto de la página.\nLas flechas, la rueda, RePág y AvPág, Inicio y Fin: moverse. Ctrl+rueda, Ctrl++ y Ctrl+−: el zoom; Ctrl+0: al ancho; Ctrl+R: girar la vista.\nLos campos del formulario: se pulsan y se escribe (Tab, el siguiente; Intro, listo). Alt y la letra subrayada, o F10: los menús.");
#else
		ap_aviso_cuadro("Las teclas del Lector de PDF", "Ctrl+O abrir, Ctrl+P imprimir, Ctrl+F buscar (F3 el siguiente), Ctrl+G guardar el formulario.\nLas flechas, la rueda, RePág y AvPág, Inicio y Fin: moverse. Ctrl+rueda, Ctrl++ y Ctrl+−: el zoom; Ctrl+0: al ancho; Ctrl+R: girar la vista.\nLos campos del formulario: se pulsan y se escribe (Tab, el siguiente; Intro, listo).");
#endif
		return;
	}
	if (t == SO_T_F3) {
		sig_hallado(ext);
		return;
	}
	if (ctrl && t < 32) {
		switch (t + 'a' - 1) {
		case 'o': case 'a': orden(O_ABRIR); return;
		case 'p': orden(O_IMPRIMIR); return;
		case 'f': case 'b': orden(O_BUSCAR); return;
		case 'g': case 's': orden(O_GUARDAR); return;
		case 'r': orden(O_GIRAR); return;
		case 'c': orden(O_COPIAR_TEXTO); return;
		}
	}
	if (ctrl && (t == '+' || t == '='))
		orden(O_MAS);
	else if (ctrl && t == '-')
		orden(O_MENOS);
	else if (ctrl && t == '0')
		orden(O_ANCHO);
	else if (t == SO_T_ABAJO || t == SO_T_ARRIBA) {
		desp_y += t == SO_T_ABAJO ? ui_esc(40) : -ui_esc(40);
		limita();
		pagina_de_ahora();
	} else if (t == SO_T_DERECHA || t == SO_T_IZQUIERDA) {
		if (ancho_max + 2 * HUECO > vw) {
			desp_x += t == SO_T_DERECHA ? ui_esc(40) : -ui_esc(40);
			limita();
		} else
			ve_pagina(pagina + (t == SO_T_DERECHA ? 1 : -1));
	} else if (t == SO_T_AV_PAG || t == ' ')
		ve_pagina(pagina + 1);
	else if (t == SO_T_RE_PAG)
		ve_pagina(pagina - 1);
	else if (t == SO_T_INICIO)
		ve_pagina(0);
	else if (t == SO_T_FIN)
		ve_pagina(n_pag - 1);
	else if (t == SO_TAB && n_campos)
		sig_campo(ext);
	else if (t == SO_ESC && buscando)
		buscando = 0;
	A.sucio = 1;
}

static void menu_elegido(const so_suceso *s)
{
	if (s->opcion < 0)
		return;
	if (s->etiqueta == 0x6500) {
		static const int z[] = { 0, 0, 0, 50, 75, 100, 125, 150, 200, 300, 400 };

		if (s->opcion == 0)
			zoom_modo = Z_ANCHO;
		else if (s->opcion == 1)
			zoom_modo = Z_PAGINA;
		else if (s->opcion >= 3 && s->opcion < 11)
			zoom_a(z[s->opcion]);
	} else if (s->etiqueta == AP_ETIQ_FUERA) {
		ui_pestana *pe = &A.cinta.p[A.cinta.activa];
		int k = A.fuera_orden[s->opcion];

		if (k >= 0 && k < pe->n)
			orden(pe->b[k].id);
	} else if (s->etiqueta == AP_ETIQ_MENU && s->opcion == 0)
		ap_acerca("Leer los PDF: las miniaturas, el índice, el zoom, buscar en todo el documento, imprimir y rellenar los formularios sencillos. Con el motor de Hispa-PDF.");
	A.sucio = 1;
}

/* ---- sin ventana ---- */
static int sin_ventana_abre(const char *r)
{
	int nec;

	letras_inicia();
	if (!abre_doc(r, NULL, &nec)) {
		printf("%s\n", error_doc);
		return 0;
	}
	return 1;
}

static int por_campos(const char *r)
{
	int i;

	if (!sin_ventana_abre(r))
		return 2;
	for (i = 0; i < n_campos; i++) {
		campo_pdf *c = &campos[i];

		printf("%s: %s, página %d, %s\n", c->nombre, c->tipo == CAMPO_TEXTO ? "texto" : c->tipo == CAMPO_CASILLA ? "casilla" : c->tipo == CAMPO_OPCION ? "opción" : "otro",
		       c->pagina + 1, c->tipo == CAMPO_TEXTO ? c->valor : c->marcado ? c->on : "Off");
	}
	printf("(%d campos)\n", n_campos);
	return 0;
}

static int por_rellena(char **w, int nw)
{
	int i, k;
	const char *err = NULL;

	if (nw < 3 || !sin_ventana_abre(w[1]))
		return 2;
	for (k = 3; k < nw; k++) {
		char *ig = strchr(w[k], '=');

		if (!ig)
			continue;
		*ig = 0;
		for (i = 0; i < n_campos; i++)
			if (iguales(campos[i].nombre, w[k])) {
				campo_pdf *c = &campos[i];

				if (c->tipo == CAMPO_TEXTO)
					copia(c->valor, ig + 1, sizeof c->valor);
				else if (c->tipo == CAMPO_CASILLA)
					c->marcado = iguales(ig + 1, "si") || iguales(ig + 1, "sí") || iguales(ig + 1, c->on);
				else if (c->tipo == CAMPO_OPCION) {
					int j;

					if (!iguales(ig + 1, c->on))
						continue;
					for (j = 0; j < n_campos; j++)
						if (campos[j].num == c->num)
							campos[j].marcado = j == i, campos[j].cambiado = 1;
				}
				c->cambiado = 1;
			}
	}
	{
		int ok = -1;

		PROTEGIDO(ok = form_guarda(doc, campos, n_campos, w[2], &err), (ok = -1, err = hpdf_mensaje));
		if (ok) {
			printf("no se ha podido: %s\n", err ? err : "?");
			return 1;
		}
	}
	printf("guardado %s\n", w[2]);
	return 0;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[2000], *w[24];
	int nw = 0, n, i, ir_a = -1;

	ap_mira_args(args);

	copia(a, args ? args : "", sizeof a);
	{
		char *p = a;

		while (*p && nw < 24) {
			while (*p == ' ')
				p++;
			if (!*p)
				break;
			if (*p == '"') {
				w[nw++] = ++p;
				while (*p && *p != '"')
					p++;
			} else {
				w[nw++] = p;
				while (*p && *p != ' ')
					p++;
			}
			if (*p)
				*p++ = 0;
		}
	}
	A.prog = "lector";
	hpdf_fuentes();
	if (nw == 2 && iguales(w[0], "--campos"))
		return por_campos(w[1]);
	if (nw >= 3 && iguales(w[0], "--rellena"))
		return por_rellena(w, nw);
	if (nw == 2 && iguales(w[0], "--marcadores")) {
		if (!sin_ventana_abre(w[1]))
			return 2;
		for (i = 0; i < n_marc; i++)
			printf("%*s%s (página %d)\n", marc[i].nivel * 2, "", marc[i].t, marc[i].pag + 1);
		printf("(%d marcadores)\n", n_marc);
		return 0;
	}
	if (nw >= 3 && iguales(w[0], "--busca")) {
		if (!sin_ventana_abre(w[1]))
			return 2;
		copia(q, w[2], sizeof q);
		for (i = 3; i < nw; i++) {
			anade(q, " ", sizeof q);
			anade(q, w[i], sizeof q);
		}
		busca_todo();
		for (i = 0; i < n_hall && i < 50; i++)
			printf("página %d: «%.*s»\n", hall[i].pag + 1, (int)(hall[i].b - hall[i].a), tp[hall[i].pag].t + hall[i].a);
		printf("(%d)\n", n_hall);
		return 0;
	}
#ifdef OFI_CLASICA
	n = ap_rapidos(rapidos, NP(rapidos));
#else
	memset(&rapidos[3], 0, sizeof rapidos - 3 * sizeof rapidos[0]);
	n = ap_rapidos(rapidos, 3);
#endif
	if (!ap_inicia("lector", "Lector de PDF", 1100, 760))
		return 1;
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = NP(pestanas);
	A.cinta.activa = 0;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.menu = "Acerca del Lector de PDF";
	foco_bus = 0;
	for (i = 0; i < nw; i++)
		if (iguales(w[i], "--pagina") && i + 1 < nw)
			ir_a = atoi(w[++i]) - 1;
		else if (w[i][0] != '-')
			abre(w[i]);
	dice("lector: lista (%dx%d), tema %s%s", A.l.an, A.l.al, ui_t->nombre, doc ? "" : ", sin documento");
	if (ir_a >= 0 && doc) {
		pinta();
		ve_pagina(ir_a);
	}
	while (!A.sale) {
		if (!ap_espera(&s, 0)) {
			if (A.sucio)
				pinta();
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
#ifdef OFI_CLASICA
		if (ap_menu_suceso(&s))
			continue;
#endif
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_RUEDA:
			if (so_control() || (s.mods & SO_CON_CONTROL))
				zoom_a(zoom + (s.pasos > 0 ? 10 : -10));
			else if (panel && s.x < lado_w) {
				if (panel == 1)
					mini_primera -= s.pasos;
				else
					marc_primera -= s.pasos * 3;
			} else {
				desp_y -= s.pasos * ui_esc(60);
				limita();
				pagina_de_ahora();
			}
			A.sucio = 1;
			break;
		case SO_MENU: menu_elegido(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			encima = -1;
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR:
			if (form_cambiado) {
				form_cambiado = 0;
				ap_aviso_cuadro("Lector de PDF", "El formulario tenía cambios sin guardar. Si quiere guardarlos, «Guardar» antes de cerrar; si no, cierre otra vez.");
			} else
				A.sale = 1;
			break;
		}
	}
	dice("lector: adiós");
	cierra_doc();
	ap_fin();
	return 0;
}
