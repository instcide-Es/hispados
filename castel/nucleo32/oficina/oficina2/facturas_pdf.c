/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/facturas_pdf.c - Facturas: el PDF de una
 * factura (A4, con pdfsal de la oficina): el logotipo y los datos de la
 * empresa, a quién se factura, las líneas (con las descripciones largas en
 * varios renglones y las páginas que hagan falta), el desglose del IVA por
 * tipos, el recargo de equivalencia, la retención de IRPF, el total, la
 * forma de pago con el IBAN y el pie legal. Siempre en papel blanco. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "facturas.h"
#include "ofi_sistema.h"
#include "pdfsal.h"
#include "letras.h"
#include "imagen.h"

#define AN 595.28
#define AL 841.89
#define M 48.0
#define TINTA 0x1A212Bu
#define GRIS 0x5D6876u
#define RAYA 0xC3C9D1u
#define ACENTO 0x1F5FC4u
#define FONDO_CAB 0xE9EDF2u

static pdfsal *S;
static int cara_n, cara_b, falsa_n, falsa_b;
static int pagina;
static const fa_factura *F;

enum { IZQ, DCHA, CENTRO };

static double ancho(int neg, double tam, const char *t)
{
	const u8 *p = (const u8 *)t;
	u32 n = largo(t), c;
	double a = 0;

	while (n) {
		int k = utf8_lee(p, n, &c);

		a += letra_milesimas(neg ? cara_b : cara_n, c);
		p += k;
		n -= (u32)k;
	}
	return a * tam / 1000.0;
}

static double txt(double x, double y, const char *t, double tam, int neg, u32 color, int alin)
{
	u32 n = 0, *u = u32_de_utf8(t, largo(t), &n), i;
	double *xs, w = ancho(neg, tam, t), cx;
	int cara = neg ? cara_b : cara_n;

	if (!u)
		return 0;
	xs = malloc((n ? n : 1) * sizeof *xs);
	if (!xs) {
		so_suelta(u);
		return 0;
	}
	cx = alin == DCHA ? x - w : alin == CENTRO ? x - w / 2 : x;
	for (i = 0; i < n; i++) {
		xs[i] = cx;
		cx += letra_milesimas(cara, u[i]) * tam / 1000.0;
	}
	if (n)
		pdf_texto(S, cara, neg ? falsa_b : falsa_n, tam, color, u, n, xs, y);
	free(xs);
	so_suelta(u);
	return w;
}

/* el texto partido en renglones de «an» como mucho; da cuántos. Con
 * «pinta», los pinta desde (x, y) bajando «paso» */
static int parte(double x, double y, double an, const char *t, double tam, int neg, u32 color, double paso, int pinta)
{
	char lin[600], pal[300];
	const char *p = t;
	int n = 0;

	lin[0] = 0;
	while (*p) {
		u32 k = 0;
		char prueba[900];

		while (*p == ' ')
			p++;
		if (*p == '\n') {
			if (pinta)
				txt(x, y + n * paso, lin, tam, neg, color, IZQ);
			n++;
			lin[0] = 0;
			p++;
			continue;
		}
		while (*p && *p != ' ' && *p != '\n' && k + 1 < sizeof pal)
			pal[k++] = *p++;
		pal[k] = 0;
		if (!k)
			continue;
		snprintf(prueba, sizeof prueba, "%s%s%s", lin, lin[0] ? " " : "", pal);
		if (lin[0] && ancho(neg, tam, prueba) > an) {
			if (pinta)
				txt(x, y + n * paso, lin, tam, neg, color, IZQ);
			n++;
			copia(lin, pal, sizeof lin);
		} else
			copia(lin, prueba, sizeof lin);
	}
	if (lin[0] || !n) {
		if (pinta && lin[0])
			txt(x, y + n * paso, lin, tam, neg, color, IZQ);
		n++;
	}
	return n;
}

/* las columnas de la tabla (los bordes derechos de las de números) */
#define C_DESC (M + 6)
#define C_CANT 335.0
#define C_PRECIO 405.0
#define C_DTO 447.0
#define C_IVA 490.0
#define C_IMP (AN - M - 6)

static void cabecera_tabla(double y)
{
	pdf_rect(S, M, y, AN - 2 * M, 20, FONDO_CAB);
	pdf_raya(S, M, y + 20, AN - M, y + 20, 0.8, GRIS);
	txt(C_DESC, y + 14, "Descripción", 8.5, 1, TINTA, IZQ);
	txt(C_CANT, y + 14, "Cantidad", 8.5, 1, TINTA, DCHA);
	txt(C_PRECIO, y + 14, "Precio", 8.5, 1, TINTA, DCHA);
	txt(C_DTO, y + 14, "Dto.", 8.5, 1, TINTA, DCHA);
	txt(C_IVA, y + 14, "IVA", 8.5, 1, TINTA, DCHA);
	txt(C_IMP, y + 14, "Importe", 8.5, 1, TINTA, DCHA);
}

/* (auditoría 06/12/2026) el borrador: arriba, en cada página, una banda bien
 * visible (en la ventana se puede ver cómo queda antes de emitirla, pero ese
 * papel no vale como factura) */
#define BORRADOR "BORRADOR — sin validez como factura"
static void banda_borrador(void)
{
	if (F->emitida)
		return;
	pdf_rect(S, M, 8, AN - 2 * M, 22, 0xFFE9A8u);
	pdf_raya(S, M, 30, AN - M, 30, 1.2, TINTA);
	txt(AN / 2, 24, BORRADOR, 13, 1, TINTA, CENTRO);
}

static void pie_pagina(const fa_libro *b)
{
	char t[80];

	if (b->e.pie[0])
		parte(M, AL - 46, AN - 2 * M, b->e.pie, 7, 0, GRIS, 9, 1);
	snprintf(t, sizeof t, "%s · página %d", F->emitida ? F->numero : BORRADOR, pagina);
	txt(AN - M, AL - 22, t, 7.5, 0, GRIS, DCHA);
}

static double pagina_nueva(const fa_libro *b)
{
	char t[200];

	pdf_pagina(S, AN, AL);
	pagina++;
	banda_borrador();
	snprintf(t, sizeof t, "%s %s (sigue)", F->rectifica[0] ? "Factura rectificativa" : "Factura", F->emitida ? F->numero : "(borrador, sin número)");
	txt(M, 50, t, 11, 1, TINTA, IZQ);
	cabecera_tabla(66);
	return 66 + 20;
}

static u8 *logo_d;

static void logotipo(const char *ruta, double x, double y, double an_max, double al_max)
{
	u32 n;
	const char *e;
	u8 *d;
	int w, h, img;

	if (!ruta[0])
		return;
	d = so_lee_archivo(ruta, &n, 16u << 20, &e);
	if (!d)
		return;
	if (imagen_mide(d, n, &w, &h) && w > 0 && h > 0 && (img = pdf_imagen(S, d, n)) >= 0) {
		double k = an_max / w;

		if (h * k > al_max)
			k = al_max / h;
		pdf_pon_imagen(S, img, x, y, w * k, h * k);
	}
	/* (pdf_imagen se queda con los datos hasta acabar: se sueltan luego) */
	logo_d = d;
}

int fa_pdf(const fa_libro *b, int i, bufer *sal)
{
	const fa_empresa *e = &b->e;
	fa_totales tt;
	char t[400], a[48], c[48];
	double y, yd;
	int k, j, r;

	if (i < 0 || i >= b->nf)
		return -1;
	F = &b->f[i];
	fa_totales_de(F, &tt);
	letras_inicia();
	cara_n = letra_cara(FAM_SANS, 0, 0, &falsa_n);
	cara_b = letra_cara(FAM_SANS, 1, 0, &falsa_b);
	S = pdf_nuevo();
	if (!S)
		return -1;
	snprintf(t, sizeof t, "%s %s", F->emitida ? "Factura" : "Borrador de factura", F->numero);
	pdf_datos(S, t, e->nombre, F->c_nombre);
	pdf_productor(S, "" OFI_SISTEMA ", Facturas (" OFI_OFICINA ")");
	pdf_pagina(S, AN, AL);
	pagina = 1;
	banda_borrador();
	/* arriba: el logotipo a la izquierda y la empresa a la derecha */
	logotipo(e->logo, M, 36, 160, 72);
	y = 46;
	txt(AN - M, y, e->nombre[0] ? e->nombre : "(los datos de la empresa, en la pestaña Empresa)", 13, 1, TINTA, DCHA);
	y += 15;
	if (e->nif[0]) {
		snprintf(t, sizeof t, "NIF %s", e->nif);
		txt(AN - M, y, t, 9, 0, TINTA, DCHA);
		y += 12;
	}
	if (e->direccion[0]) {
		txt(AN - M, y, e->direccion, 9, 0, TINTA, DCHA);
		y += 12;
	}
	if (e->poblacion[0]) {
		txt(AN - M, y, e->poblacion, 9, 0, TINTA, DCHA);
		y += 12;
	}
	if (e->telefono[0] || e->correo[0]) {
		snprintf(t, sizeof t, "%s%s%s", e->telefono, e->telefono[0] && e->correo[0] ? " · " : "", e->correo);
		txt(AN - M, y, t, 9, 0, TINTA, DCHA);
		y += 12;
	}
	/* el título, el número y la fecha */
	y = y < 128 ? 128 : y + 12;
	txt(M, y + 14, F->emitida ? (F->rectifica[0] ? "FACTURA RECTIFICATIVA" : "FACTURA") : (F->rectifica[0] ? "BORRADOR DE RECTIFICATIVA" : "BORRADOR"), 20, 1, TINTA, IZQ);
	pdf_rect(S, M, y + 22, 60, 3, ACENTO);
	snprintf(t, sizeof t, "Número: %s", F->emitida ? F->numero : "sin número (borrador)");
	txt(AN - M, y + 4, t, 10.5, 1, TINTA, DCHA);
	/* (auditoría 06/12/2026) la de expedición (la del borrador, aún no: es
	 * la del día en que se emita); y la de la operación si es otra (art. 6.1.n) */
	fa_fecha_txt(F->fecha, a, sizeof a);
	if (F->emitida)
		snprintf(t, sizeof t, "Fecha: %s", a);
	else
		snprintf(t, sizeof t, "Fecha: la del día en que se emita");
	txt(AN - M, y + 19, t, 10.5, 0, TINTA, DCHA);
	if (F->operacion[0] && (!F->emitida || !iguales(F->operacion, F->fecha))) {
		fa_fecha_txt(F->operacion, a, sizeof a);
		snprintf(t, sizeof t, "Fecha de la operación: %s", a);
		txt(AN - M, y + 34, t, 10.5, 0, TINTA, DCHA);
		y += 15;
	}
	y += 40;
	if (F->rectifica[0]) {
		int o = fa_factura_num(b, F->rectifica);

		if (o >= 0)
			fa_fecha_txt(b->f[o].fecha, a, sizeof a);
		else
			a[0] = 0;
		snprintf(t, sizeof t, "Rectifica la factura %s%s%s.%s%s", F->rectifica, a[0] ? " del " : "", a, F->motivo[0] ? " Motivo: " : "", F->motivo);
		y += 12 * parte(M, y + 4, AN - 2 * M, t, 9.5, 0, TINTA, 12, 1) + 6;
	}
	/* a quién */
	{
		double y0 = y, al;
		int nl = 2 + (F->c_direccion[0] != 0) + (F->c_poblacion[0] != 0);

		al = 26 + nl * 12;
		pdf_rect(S, M, y0, 3, al, ACENTO);
		pdf_raya(S, M, y0, M + 290, y0, 0.6, RAYA);
		pdf_raya(S, M, y0 + al, M + 290, y0 + al, 0.6, RAYA);
		pdf_raya(S, M + 290, y0, M + 290, y0 + al, 0.6, RAYA);
		txt(M + 12, y0 + 14, "FACTURAR A", 7.5, 1, GRIS, IZQ);
		yd = y0 + 29;
		txt(M + 12, yd, F->c_nombre[0] ? F->c_nombre : "(sin cliente)", 11, 1, TINTA, IZQ);
		yd += 13;
		if (F->c_nif[0]) {
			snprintf(t, sizeof t, "NIF %s", F->c_nif);
			txt(M + 12, yd, t, 9, 0, TINTA, IZQ);
			yd += 12;
		}
		if (F->c_direccion[0]) {
			txt(M + 12, yd, F->c_direccion, 9, 0, TINTA, IZQ);
			yd += 12;
		}
		if (F->c_poblacion[0])
			txt(M + 12, yd, F->c_poblacion, 9, 0, TINTA, IZQ);
		y = y0 + al + 18;
	}
	/* las líneas */
	cabecera_tabla(y);
	y += 20;
	for (k = 0; k < F->nl; k++) {
		const fa_linea *l = &F->l[k];
		int nr = parte(C_DESC, 0, C_CANT - 60 - C_DESC, l->desc[0] ? l->desc : "—", 9, 0, TINTA, 11.5, 0);
		double alto = nr * 11.5 + 8;

		if (y + alto > AL - 90) {
			pie_pagina(b);
			y = pagina_nueva(b);
		}
		parte(C_DESC, y + 13, C_CANT - 60 - C_DESC, l->desc[0] ? l->desc : "—", 9, 0, TINTA, 11.5, 1);
		fa_cant(l->cant, a, sizeof a);
		txt(C_CANT, y + 13, a, 9, 0, TINTA, DCHA);
		fa_importe(l->precio, a, sizeof a, 1);
		txt(C_PRECIO, y + 13, a, 9, 0, TINTA, DCHA);
		if (l->dto) {
			fa_pct(l->dto, a, sizeof a);
			anade(a, " %", sizeof a);
			txt(C_DTO, y + 13, a, 9, 0, TINTA, DCHA);
		}
		fa_pct(l->iva, a, sizeof a);
		anade(a, " %", sizeof a);
		txt(C_IVA, y + 13, a, 9, 0, TINTA, DCHA);
		fa_importe(fa_linea_importe(l), a, sizeof a, 1);
		txt(C_IMP, y + 13, a, 9, 0, TINTA, DCHA);
		y += alto;
		pdf_raya(S, M, y, AN - M, y, 0.4, RAYA);
	}
	/* los totales, a la derecha (y que quepan en la página) */
	r = tt.nt * (2 + (F->recargo != 0)) + (F->irpf != 0) + 3;
	if (y + 24 + r * 14 + 60 > AL - 60) {
		pie_pagina(b);
		pdf_pagina(S, AN, AL);
		pagina++;
		banda_borrador();
		y = 50;
	}
	y += 22;
	{
		double xl = 330, xr = AN - M - 6, yt = y;

		for (j = 0; j < tt.nt; j++) {
			const fa_tramo *q = &tt.t[j];

			fa_pct(q->iva, c, sizeof c);
			snprintf(t, sizeof t, "Base imponible al %s %%", c);
			txt(xl, yt, t, 9.5, 0, TINTA, IZQ);
			fa_importe(q->base, a, sizeof a, 1);
			anade(a, " €", sizeof a);
			txt(xr, yt, a, 9.5, 0, TINTA, DCHA);
			yt += 14;
			snprintf(t, sizeof t, q->iva ? "IVA %s %%" : "IVA %s %% (exento)", c);
			txt(xl, yt, t, 9.5, 0, TINTA, IZQ);
			fa_importe(q->cuota, a, sizeof a, 1);
			anade(a, " €", sizeof a);
			txt(xr, yt, a, 9.5, 0, TINTA, DCHA);
			yt += 14;
			if (F->recargo) {
				fa_pct(q->rrec, c, sizeof c);
				snprintf(t, sizeof t, "Recargo de equivalencia %s %%", c);
				txt(xl, yt, t, 9.5, 0, TINTA, IZQ);
				fa_importe(q->recargo, a, sizeof a, 1);
				anade(a, " €", sizeof a);
				txt(xr, yt, a, 9.5, 0, TINTA, DCHA);
				yt += 14;
			}
			if (j + 1 < tt.nt)
				yt += 4;
		}
		if (F->irpf) {
			fa_pct(F->irpf, c, sizeof c);
			snprintf(t, sizeof t, "Retención de IRPF %s %%", c);
			txt(xl, yt, t, 9.5, 0, TINTA, IZQ);
			fa_importe(-tt.irpf, a, sizeof a, 1);
			anade(a, " €", sizeof a);
			txt(xr, yt, a, 9.5, 0, TINTA, DCHA);
			yt += 14;
		}
		pdf_raya(S, xl, yt - 4, xr + 6, yt - 4, 1.2, TINTA);
		txt(xl, yt + 14, "TOTAL", 13, 1, TINTA, IZQ);
		fa_importe(tt.total, a, sizeof a, 1);
		anade(a, " €", sizeof a);
		txt(xr, yt + 14, a, 13, 1, TINTA, DCHA);
		yt += 24;
		/* a la izquierda: las exenciones, la forma de pago y la nota */
		yd = y;
		for (k = 0; k < F->nl; k++) {
			const fa_linea *l = &F->l[k];
			int vista = 0;

			if (l->iva || !l->exento[0])
				continue;
			for (j = 0; j < k; j++)
				if (!F->l[j].iva && iguales(F->l[j].exento, l->exento))
					vista = 1;
			if (vista)
				continue;
			snprintf(t, sizeof t, "IVA 0 %%: %s", l->exento);
			yd += 11 * parte(M, yd, xl - M - 20, t, 8.5, 0, TINTA, 11, 1) + 4;
		}
		if (F->pago[0]) {
			txt(M, yd, "Forma de pago", 8, 1, GRIS, IZQ);
			yd += 12;
			yd += 11 * parte(M, yd, xl - M - 20, F->pago, 9, 0, TINTA, 11, 1);
			if (e->iban[0]) {
				snprintf(t, sizeof t, "IBAN: %s", e->iban);
				txt(M, yd, t, 9, 1, TINTA, IZQ);
				yd += 12;
			}
			yd += 4;
		}
		/* (las gamas de antes: las de Facturas de Hispa-386 con los precios con el IVA dentro) */
		if (F->iva_incluido)
			yd += 11 * parte(M, yd, xl - M - 20, "Los precios y los importes de las líneas llevan el IVA incluido.", 8.5, 0, TINTA, 11, 1);
		if (F->nota[0])
			yd += 11 * parte(M, yd, xl - M - 20, F->nota, 8.5, 0, TINTA, 11, 1);
		(void)yt;
	}
	pie_pagina(b);
	r = pdf_acaba(S, sal);
	pdf_suelta(S);
	S = NULL;
	if (logo_d) {
		so_suelta(logo_d);
		logo_d = NULL;
	}
	return r || sal->mal ? -1 : 0;
}
