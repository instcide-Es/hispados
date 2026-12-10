/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/datos_informe.c - Datos: los informes en PDF
 * (datos.h): el título, de qué es (la tabla, los filtros, la fecha), las
 * columnas a su medida (los números a la derecha), la cabecera repetida en
 * cada página, los grupos (con su cabecera y su subtotal) y los totales de
 * los números y las monedas; abajo, «Página 2 de 5». Se hace dos veces:
 * la primera solo cuenta las páginas. El papel, siempre blanco. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "texto.h"
#include "ofi_sistema.h"
#include "letras.h"
#include "o64.h"
#include "datos_int.h"

#define TINTA 0x1A212Bu
#define GRIS 0x5D6876u
#define RAYA 0xC9D0D8u
#define CABECERA 0xE8ECF1u

typedef struct {
	pdfsal *s;
	int dibuja;
	int pagina, paginas;
	double an, al, m, y;
	int cara, cara_n, falsas, falsas_n;
	/* las columnas */
	int nc;
	double x[DM_MAX_CAMPOS], w[DM_MAX_CAMPOS];
	int dcha[DM_MAX_CAMPOS];
	const dm_tabla *t;
	const char *titulo, *sub;
} inf_t;

static double ancho(int cara, double tam, const char *s)
{
	double w = 0;
	u32 n = largo(s), i = 0;

	while (i < n) {
		u32 c;

		i += utf8_lee((const u8 *)s + i, n - i, &c);
		w += letra_milesimas(cara, c) * tam / 1000.0;
	}
	return w;
}

/* el texto con la línea de base en y; si pasa de «max» (>0), cortado con «…» */
static double texto(inf_t *f, int negrita, double tam, u32 color, double x, double y, const char *s, double max)
{
	u32 b[400], n = 0, i = 0, l = largo(s);
	double xs[400], w = 0, pm;
	int cara = negrita ? f->cara_n : f->cara, fa = negrita ? f->falsas_n : f->falsas;

	pm = letra_milesimas(cara, 0x2026) * tam / 1000.0;
	while (i < l && n < 398) {
		u32 c;
		double a;

		i += utf8_lee((const u8 *)s + i, l - i, &c);
		if (c == '\n' || c == '\r' || c == '\t')
			c = ' ';
		a = letra_milesimas(cara, c) * tam / 1000.0;
		if (max > 0 && w + a > max) {
			/* (no cabe: lo que quepa con el «…») */
			while (n > 0 && w + pm > max) {
				n--;
				w = xs[n] - x;
			}
			b[n] = 0x2026;
			xs[n] = x + w;
			n++;
			w += pm;
			break;
		}
		b[n] = c;
		xs[n] = x + w;
		n++;
		w += a;
	}
	if (f->dibuja && n)
		pdf_texto(f->s, cara, fa, tam, color, b, n, xs, y);
	return w;
}

static void pie(inf_t *f)
{
	char t[80];
	double w;

	if (!f->dibuja)
		return;
	fmt(t, sizeof t, "Página %d de %d", f->pagina, f->paginas);
	w = ancho(f->cara, 8, t);
	pdf_raya(f->s, f->m, f->al - f->m + 6, f->an - f->m, f->al - f->m + 6, 0.5, RAYA);
	texto(f, 0, 8, GRIS, f->an - f->m - w, f->al - f->m + 18, t, 0);
	texto(f, 0, 8, GRIS, f->m, f->al - f->m + 18, f->titulo, f->an / 2);
}

static void cabecera_columnas(inf_t *f)
{
	int i;
	double h = 17;

	if (f->dibuja) {
		pdf_rect(f->s, f->m, f->y, f->an - 2 * f->m, h, CABECERA);
		pdf_raya(f->s, f->m, f->y + h, f->an - f->m, f->y + h, 1, TINTA);
	}
	for (i = 0; i < f->nc; i++) {
		const char *n = f->t->c[i].nombre;
		double w = ancho(f->cara_n, 9, n);
		double x = f->dcha[i] && w < f->w[i] - 6 ? f->x[i] + f->w[i] - 3 - w : f->x[i] + 3;

		texto(f, 1, 9, TINTA, x, f->y + 12, n, f->w[i] - 6);
	}
	f->y += h + 2;
}

static void nueva_pagina(inf_t *f)
{
	if (f->pagina)
		pie(f);
	f->pagina++;
	if (f->dibuja)
		pdf_pagina(f->s, f->an, f->al);
	f->y = f->m;
	if (f->pagina == 1) {
		texto(f, 1, 18, TINTA, f->m, f->y + 18, f->titulo, f->an - 2 * f->m);
		f->y += 26;
		texto(f, 0, 9, GRIS, f->m, f->y + 10, f->sub, f->an - 2 * f->m);
		f->y += 20;
	}
	cabecera_columnas(f);
}

static void hace_falta(inf_t *f, double h)
{
	if (f->y + h > f->al - f->m - 4)
		nueva_pagina(f);
}

static void fila(inf_t *f, const char *const *v, int negrita, double raya)
{
	int i;
	double h = 14;

	hace_falta(f, h);
	if (f->dibuja && raya > 0)
		pdf_raya(f->s, f->m, f->y, f->an - f->m, f->y, raya, TINTA);
	for (i = 0; i < f->nc; i++) {
		const char *s = v[i] ? v[i] : "";
		double w = ancho(negrita ? f->cara_n : f->cara, 9, s);
		double x = f->dcha[i] && w < f->w[i] - 6 ? f->x[i] + f->w[i] - 3 - w : f->x[i] + 3;

		if (*s)
			texto(f, negrita, 9, TINTA, x, f->y + 10, s, f->w[i] - 6);
	}
	f->y += h;
	if (f->dibuja && !negrita)
		pdf_raya(f->s, f->m, f->y - 1.5, f->an - f->m, f->y - 1.5, 0.3, RAYA);
}

/* ---- el orden de los grupos ---- */
static const dm_resultado *orden_r;
static int orden_c, orden_num;

static int compara_grupo(const void *a, const void *b)
{
	int i = *(const int *)a, j = *(const int *)b, r;
	const char *x = dm_celda(orden_r, i, orden_c), *y = dm_celda(orden_r, j, orden_c);

	if (orden_num) {
		double u = 0, v = 0;
		int hu = dm_celda_numero(orden_r, i, orden_c, &u), hv = dm_celda_numero(orden_r, j, orden_c, &v);

		r = hu != hv ? hv - hu : u < v ? -1 : u > v;
	} else {
		/* (sin mirar mayúsculas ni tildes) */
		u32 n1 = largo(x), n2 = largo(y), p = 0, q = 0;

		r = 0;
		while (!r && p < n1 && q < n2) {
			u32 c1, c2;

			p += utf8_lee((const u8 *)x + p, n1 - p, &c1);
			q += utf8_lee((const u8 *)y + q, n2 - q, &c2);
			c1 = minuscula(c1) == 0xF1 ? 'n' * 2 + 1 : sin_tilde(minuscula(c1)) * 2;
			c2 = minuscula(c2) == 0xF1 ? 'n' * 2 + 1 : sin_tilde(minuscula(c2)) * 2;
			r = c1 < c2 ? -1 : c1 > c2;
		}
		if (!r)
			r = (p < n1) - (q < n2);
	}
	return r ? r : i - j;	/* (estable) */
}

static void suma_txt(const dm_tabla *t, int c, double v, char *d, u32 cabe)
{
	dm_formatea_numero(v, t->c[c].tipo == TC_MONEDA ? 2 : -1, d, cabe);
	if (t->c[c].tipo == TC_MONEDA)
		anade(d, " €", cabe);
}

static void totales(inf_t *f, const dm_resultado *r, const int *idx, int de, int a, const char *rotulo, int fuerte)
{
	char txt[DM_MAX_CAMPOS][64];
	const char *v[DM_MAX_CAMPOS];
	int i, k;

	for (i = 0; i < f->nc; i++) {
		txt[i][0] = 0;
		v[i] = txt[i];
		if (f->t->c[i].tipo == TC_NUMERO || f->t->c[i].tipo == TC_MONEDA) {
			double s = 0, x;

			for (k = de; k < a; k++)
				if (dm_celda_numero(r, idx[k], i, &x))	/* (revisión 10/12/2026: el valor, no «1.234» leído otra vez) */
					s += x;
			suma_txt(f->t, i, s, txt[i], sizeof txt[i]);
		}
	}
	/* el rótulo: desde la primera columna hasta la primera de números */
	hace_falta(f, 14);
	{
		double hasta = f->an - f->m;

		for (i = 0; i < f->nc; i++)
			if (txt[i][0]) {
				hasta = f->x[i];
				break;
			}
		if (hasta - f->m > 20)
			texto(f, 1, 9, TINTA, f->m + 3, f->y + 10, rotulo, hasta - f->m - 6);
	}
	fila(f, v, 1, fuerte ? 1.2 : 0.6);
	f->y += fuerte ? 2 : 6;
}

int dm_informe_pdf(const dm_consulta *q, const dm_informe *inf, const char *ruta, int *paginas, const char **error)
{
	static char err[300];
	dm_resultado r = { 0 };
	inf_t f;
	int *idx = NULL, i, k, grupo = -1, pasada;
	char sub[700], desc[500], titulo[140];
	int a, me, d, h, mi, se;

	*error = err;
	*paginas = 0;
	if (dm_ejecuta(q, &r)) {
		fmt(err, sizeof err, "%s", dm_error());
		return -1;
	}
	memset(&f, 0, sizeof f);
	f.t = &r.t;
	f.nc = r.t.n;
	if (inf->agrupa[0]) {
		for (i = 0; i < r.t.n; i++)
			if (iguales(r.t.c[i].nombre, inf->agrupa))
				grupo = i;
		if (grupo < 0) {
			fmt(err, sizeof err, "No hay ningún campo «%s» para agrupar", inf->agrupa);
			dm_suelta(&r);
			return -1;
		}
	}
	idx = malloc(((size_t)r.n + 1) * sizeof *idx);
	if (!idx) {
		dm_suelta(&r);
		fmt(err, sizeof err, "No hay memoria");
		return -1;
	}
	for (i = 0; i < r.n; i++)
		idx[i] = i;
	if (grupo >= 0) {
		orden_r = &r;
		orden_c = grupo;
		orden_num = r.t.c[grupo].tipo == TC_NUMERO || r.t.c[grupo].tipo == TC_MONEDA;
		qsort(idx, (size_t)r.n, sizeof *idx, compara_grupo);
	}
	/* el papel y las letras */
	f.an = inf->apaisado ? 841.89 : 595.28;
	f.al = inf->apaisado ? 595.28 : 841.89;
	f.m = 40;
	f.cara = letra_cara(FAM_SANS, 0, 0, &f.falsas);
	f.cara_n = letra_cara(FAM_SANS, 1, 0, &f.falsas_n);
	copia(titulo, inf->titulo[0] ? inf->titulo : q->nombre[0] ? q->nombre : q->tabla, sizeof titulo);
	f.titulo = titulo;
	so_ahora(&a, &me, &d, &h, &mi, &se);
	dm_describe(q, desc, sizeof desc);
	fmt(sub, sizeof sub, "%s «%s»: %s · %d registro%s · %02d/%02d/%04d a las %02d:%02d", q->nombre[0] ? "Consulta" : "Tabla",
	    q->nombre[0] ? q->nombre : q->tabla, desc, r.n, r.n == 1 ? "" : "s", d, me, a, h, mi);
	f.sub = sub;
	/* las columnas: lo que mide lo más ancho (hasta un tope) y, si no
	 * caben, todas a escala */
	{
		double total = 0, cabe = f.an - 2 * f.m, tope = cabe * 0.4;
		int muestra = r.n < 400 ? r.n : 400;

		for (i = 0; i < f.nc; i++) {
			double w = ancho(f.cara_n, 9, r.t.c[i].nombre) + 8;

			for (k = 0; k < muestra; k++) {
				double x = ancho(f.cara, 9, dm_celda(&r, k, i)) + 8;

				if (x > w)
					w = x;
			}
			if (inf->totales && (r.t.c[i].tipo == TC_NUMERO || r.t.c[i].tipo == TC_MONEDA))
				w += 14;	/* (los totales son más largos) */
			if (w > tope)
				w = tope;
			if (w < 30)
				w = 30;
			f.w[i] = w;
			f.dcha[i] = r.t.c[i].tipo == TC_NUMERO || r.t.c[i].tipo == TC_MONEDA;
			total += w;
		}
		for (i = 0; i < f.nc; i++) {
			if (total > cabe)
				f.w[i] *= cabe / total;
			f.x[i] = i ? f.x[i - 1] + f.w[i - 1] : f.m;
		}
	}
	for (pasada = 0; pasada < 2; pasada++) {
		f.dibuja = pasada;
		if (pasada) {
			f.s = pdf_nuevo();
			if (!f.s)
				break;
			pdf_datos(f.s, titulo, "", "Informe de Datos");
		}
		f.pagina = 0;
		nueva_pagina(&f);
		k = 0;
		while (k < r.n || (k == 0 && r.n == 0)) {
			int fin = r.n, j;
			const char *v[DM_MAX_CAMPOS];

			if (r.n == 0) {
				texto(&f, 0, 10, GRIS, f.m + 3, f.y + 14, "(Ningún registro cumple lo pedido)", 0);
				f.y += 20;
				break;
			}
			if (grupo >= 0) {
				char t[300];
				const char *g = dm_celda(&r, idx[k], grupo);

				for (fin = k + 1; fin < r.n && iguales(dm_celda(&r, idx[fin], grupo), g); fin++)
					;
				hace_falta(&f, 14 * 3 + 10);
				f.y += 4;
				fmt(t, sizeof t, "%s: %s (%d)", r.t.c[grupo].nombre, g[0] ? g : "(vacío)", fin - k);
				if (f.dibuja)
					pdf_rect(f.s, f.m, f.y + 1, 3, 13, TINTA);
				texto(&f, 1, 10.5, TINTA, f.m + 8, f.y + 11, t, f.an - 2 * f.m - 8);
				f.y += 17;
			}
			for (j = k; j < fin; j++) {
				for (i = 0; i < f.nc; i++)
					v[i] = dm_celda(&r, idx[j], i);
				fila(&f, v, 0, 0);
			}
			if (grupo >= 0 && inf->totales) {
				char t[200];

				fmt(t, sizeof t, "Subtotal de %s", dm_celda(&r, idx[k], grupo)[0] ? dm_celda(&r, idx[k], grupo) : "(vacío)");
				totales(&f, &r, idx, k, fin, t, 0);
			}
			k = fin;
		}
		if (inf->totales && r.n) {
			char t[80];

			fmt(t, sizeof t, "Total (%d registro%s)", r.n, r.n == 1 ? "" : "s");
			f.y += 4;
			totales(&f, &r, idx, 0, r.n, t, 1);
		}
		pie(&f);
		f.paginas = f.pagina;
	}
	*paginas = f.paginas;
	free(idx);
	dm_suelta(&r);
	if (!f.s) {
		fmt(err, sizeof err, "No hay memoria para el PDF");
		return -1;
	}
	{
		bufer b = { 0 };
		const char *e = NULL;
		int res;

		pdf_productor(f.s, "" OFI_SISTEMA ", Datos (" OFI_OFICINA ")");
		if (pdf_acaba(f.s, &b) || b.mal) {
			pdf_suelta(f.s);
			buf_suelta(&b);
			fmt(err, sizeof err, "No hay memoria para el PDF");
			return -1;
		}
		pdf_suelta(f.s);
		res = o64_escribe(ruta, b.d, b.n, &e);
		if (res)
			fmt(err, sizeof err, "No se ha podido escribir «%s»: %s", sin_carpeta(ruta), e);
		buf_suelta(&b);
		return res;
	}
}
