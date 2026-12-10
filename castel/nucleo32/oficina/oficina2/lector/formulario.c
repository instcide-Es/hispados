/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/lector/formulario.c - los formularios de los PDF
 * (formulario.h). */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "formulario.h"

/* un búfer que crece (lo de la actualización) */
typedef struct {
	u8 *d;
	u32 n, cabe;
	int mal;
} bufer;

static void buf_pon(bufer *b, const void *d, u32 n)
{
	if (b->mal)
		return;
	if (b->n + n + 1 > b->cabe) {
		u32 c = b->cabe ? b->cabe : 4096;
		u8 *x;

		while (c < b->n + n + 1)
			c *= 2;
		x = realloc(b->d, c);
		if (!x) {
			b->mal = 1;
			return;
		}
		b->d = x;
		b->cabe = c;
	}
	memcpy(b->d + b->n, d, n);
	b->n += n;
}

static void buf_txt(bufer *b, const char *s)
{
	buf_pon(b, s, (u32)strlen(s));
}

static void buf_c(bufer *b, u8 c)
{
	buf_pon(b, &c, 1);
}

static void buf_fmt(bufer *b, const char *f, ...)
{
	char t[600];
	va_list a;
	int k;

	va_start(a, f);
	k = vsnprintf(t, sizeof t, f, a);
	va_end(a);
	if (k > 0)
		buf_pon(b, t, (u32)(k < (int)sizeof t ? k : (int)sizeof t - 1));
}

static void buf_suelta(bufer *b)
{
	free(b->d);
	b->d = NULL;
	b->n = b->cabe = 0;
}

#define MAX_CAMPOS 600

/* ---- los textos del PDF (PDFDocEncoding o UTF-16BE con su BOM) a UTF-8 ---- */
static void texto_pdf(pobj *o, char *d, u32 cabe)
{
	u32 i, k = 0;

	d[0] = 0;
	if (!o || o->t != O_CADENA)
		return;
	if (o->n >= 2 && o->u.s[0] == 0xFE && o->u.s[1] == 0xFF) {
		for (i = 2; i + 1 < o->n && k + 5 < cabe; i += 2) {
			u32 c = (u32)o->u.s[i] << 8 | o->u.s[i + 1];
			u8 *p = (u8 *)d + k;

			if (c >= 0xD800 && c < 0xDC00 && i + 3 < o->n) {
				u32 c2 = (u32)o->u.s[i + 2] << 8 | o->u.s[i + 3];

				c = 0x10000 + ((c - 0xD800) << 10) + (c2 - 0xDC00);
				i += 2;
			}
			a_utf8(c, &p);
			k = (u32)(p - (u8 *)d);
		}
	} else
		for (i = 0; i < o->n && k + 5 < cabe; i++) {
			u8 *p = (u8 *)d + k;

			a_utf8(o->u.s[i], &p);	/* (PDFDocEncoding: como Latin-1 en lo de uso) */
			k = (u32)(p - (u8 *)d);
		}
	d[k] = 0;
}

static pobj *hereda(pdoc *d, pobj *f, const char *clave)
{
	int k;

	for (k = 0; f && k < 32; k++) {
		pobj *v = dic_r(d, f, clave);

		if (v)
			return v;
		f = dic_r(d, f, "Parent");
	}
	return NULL;
}

static int pagina_de(pdoc *d, u32 num)
{
	u32 i, j;

	for (i = 0; i < d->n_paginas; i++) {
		pobj *an = dic_r(d, d->paginas[i], "Annots");

		if (!an || an->t != O_ARREGLO)
			continue;
		for (j = 0; j < an->n; j++)
			if (an->u.v[j]->t == O_REF && an->u.v[j]->u.ref.num == num)
				return (int)i;
	}
	return -1;
}

/* el «sí» de una casilla: la clave de /AP /N que no es /Off */
static void nombre_si(pdoc *d, pobj *w, char *on, u32 cabe)
{
	pobj *ap = dic_r(d, w, "AP"), *n = ap ? dic_r(d, ap, "N") : NULL;
	u32 i;

	on[0] = 0;
	if (!n)
		n = ap ? dic_r(d, ap, "D") : NULL;
	if (n && n->t == O_DICC)
		for (i = 0; i < n->n; i++) {
			pobj *k = n->u.v[2 * i];

			if (k->t == O_NOMBRE && strcmp((char *)k->u.s, "Off")) {
				u32 m = k->n < cabe - 1 ? k->n : cabe - 1;

				memcpy(on, k->u.s, m);
				on[m] = 0;
				return;
			}
		}
	if (!on[0])
		snprintf(on, cabe, "Yes");
}

static void apunta(pdoc *d, campo_pdf *c, int *n, pobj *campo, u32 cnum, u32 cgen, pobj *w, u32 wnum, u32 wgen, const char *nombre)
{
	campo_pdf *x;
	pobj *ft, *ff, *v, *r, *da;
	int flags;

	if (*n >= MAX_CAMPOS)
		return;
	x = &c[*n];
	memset(x, 0, sizeof *x);
	x->num = cnum;
	x->gen = cgen;
	x->wnum = wnum;
	x->wgen = wgen;
	snprintf(x->nombre, sizeof x->nombre, "%s", nombre);
	ft = hereda(d, campo, "FT");
	ff = hereda(d, campo, "Ff");
	flags = ff ? (int)o_num(ff, 0) : 0;
	r = dic_r(d, w, "Rect");
	if (!r || r->t != O_ARREGLO || r->n < 4)
		return;
	x->rect[0] = o_num(resuelve(d, r->u.v[0]), 0);
	x->rect[1] = o_num(resuelve(d, r->u.v[1]), 0);
	x->rect[2] = o_num(resuelve(d, r->u.v[2]), 0);
	x->rect[3] = o_num(resuelve(d, r->u.v[3]), 0);
	{
		/* (revisión 10/12/2026) «Rect [0 0 1e300 ...]»: en la pantalla se
		 * pasa a int, y eso con 1e300 es indefinido. Una página de PDF no
		 * pasa de 14.400 puntos: se deja en ±100.000 */
		int k;

		for (k = 0; k < 4; k++)
			if (!(x->rect[k] >= -100000.0))
				x->rect[k] = -100000.0;
			else if (x->rect[k] > 100000.0)
				x->rect[k] = 100000.0;
	}
	if (x->rect[0] > x->rect[2]) {
		double t = x->rect[0];

		x->rect[0] = x->rect[2];
		x->rect[2] = t;
	}
	if (x->rect[1] > x->rect[3]) {
		double t = x->rect[1];

		x->rect[1] = x->rect[3];
		x->rect[3] = t;
	}
	x->pagina = pagina_de(d, wnum);
	x->solo_leer = flags & 1;
	v = hereda(d, campo, "V");
	if (ft && o_es_nombre(ft, "Tx")) {
		x->tipo = CAMPO_TEXTO;
		x->multilinea = (flags >> 12) & 1;
		texto_pdf(v, x->valor, sizeof x->valor);
		da = hereda(d, campo, "DA");
		if (da && da->t == O_CADENA) {
			/* «/Helv 10 Tf 0 g»: el número de delante de Tf */
			const char *s = (const char *)da->u.s, *tf = strstr(s, "Tf");

			if (tf) {
				const char *p = tf;

				while (p > s && p[-1] == ' ')
					p--;
				while (p > s && ((p[-1] >= '0' && p[-1] <= '9') || p[-1] == '.'))
					p--;
				{
					/* (revisión 10/12/2026) «dec» era un int que se
					 * multiplicaba por 10 en cada cifra de después del
					 * punto: con 20 cifras se salía (UBSan). Ahora es
					 * double y solo cuentan 6 cifras; y una letra de más
					 * de 1000 puntos no es una letra */
					double t = 0, fr = 0, dec = 0;

					for (; p < tf && *p != ' '; p++)
						if (*p == '.')
							dec = 1;
						else if (dec) {
							if (dec < 1e6)
								fr = fr * 10 + (*p - '0'), dec *= 10;
						} else if (t < 1e6)
							t = t * 10 + (*p - '0');
					x->tam = t + (dec > 1 ? fr / dec : 0);
					if (x->tam > 1000)
						x->tam = 0;
				}
			}
		}
	} else if (ft && o_es_nombre(ft, "Btn") && !(flags & (1 << 16))) {
		x->tipo = (flags & (1 << 15)) ? CAMPO_OPCION : CAMPO_CASILLA;
		nombre_si(d, w, x->on, sizeof x->on);
		if (v && v->t == O_NOMBRE)
			x->marcado = !strcmp((char *)v->u.s, x->on);
		else {
			pobj *as = dic_r(d, w, "AS");

			x->marcado = as && as->t == O_NOMBRE && !strcmp((char *)as->u.s, x->on);
		}
	} else
		x->tipo = CAMPO_OTRO;
	(*n)++;
}

int form_lee(pdoc *d, campo_pdf **sal, int *n)
{
	pobj *af = dic_r(d, d->raiz, "AcroForm"), *fs;
	campo_pdf *c;
	struct {
		pobj *a;	/* el arreglo de los hijos */
		u32 k;
		u32 num;	/* (el campo del que son hijos: 0 los de /Fields) */
		char nombre[160];
	} pila[16];
	int np = 0, vistos = 0;

	*n = 0;
	*sal = NULL;
	if (!af || !(fs = dic_r(d, af, "Fields")) || fs->t != O_ARREGLO || !fs->n)
		return 0;
	c = pide(sizeof *c * MAX_CAMPOS);
	/* (revisión 10/12/2026) ya es de quien llama (y la suelta él con
	 * so_suelta), aunque un objeto roto corte la lectura a medias */
	*sal = c;
	pila[0].a = fs;
	pila[0].k = 0;
	pila[0].num = 0;
	pila[0].nombre[0] = 0;
	np = 1;
	/* (revisión 10/12/2026) un campo que es hijo de sí mismo (o de uno de los
	 * de arriba) no se vuelve a bajar, y como mucho se miran 20.000: con
	 * /Kids repetidos (el mismo campo tres veces en cada nivel, 16 niveles)
	 * eran 3^16 vueltas y el Lector se quedaba colgado */
	while (np > 0 && vistos++ < 20000) {
		pobj *ref, *f, *kids, *t;
		char nom[160], parte[120];
		int j, ciclo = 0;

		if (pila[np - 1].k >= pila[np - 1].a->n) {
			np--;
			continue;
		}
		ref = pila[np - 1].a->u.v[pila[np - 1].k++];
		if (ref->t != O_REF)
			continue;
		f = resuelve(d, ref);
		if (!f || f->t != O_DICC)
			continue;
		t = dic_r(d, f, "T");
		texto_pdf(t, parte, sizeof parte);
		if (pila[np - 1].nombre[0] && parte[0])
			snprintf(nom, sizeof nom, "%s.%s", pila[np - 1].nombre, parte);
		else
			snprintf(nom, sizeof nom, "%s", parte[0] ? parte : pila[np - 1].nombre);
		kids = dic_r(d, f, "Kids");
		if (kids && kids->t == O_ARREGLO && kids->n) {
			/* ¿los hijos son campos (con /T) o los widgets de este? */
			pobj *k0 = resuelve(d, kids->u.v[0]);

			for (j = 1; j < np; j++)
				if (pila[j].num == ref->u.ref.num)
					ciclo = 1;
			if (ciclo)
				continue;
			if (k0 && k0->t == O_DICC && dic_r(d, k0, "T") && np < 16) {
				pila[np].a = kids;
				pila[np].k = 0;
				pila[np].num = ref->u.ref.num;
				snprintf(pila[np].nombre, sizeof pila[np].nombre, "%s", nom);
				np++;
			} else {
				u32 i;

				for (i = 0; i < kids->n; i++) {
					pobj *wr = kids->u.v[i], *w = resuelve(d, wr);

					if (w && w->t == O_DICC && wr->t == O_REF)
						apunta(d, c, n, f, ref->u.ref.num, ref->u.ref.gen, w, wr->u.ref.num, wr->u.ref.gen, nom);
				}
			}
		} else
			apunta(d, c, n, f, ref->u.ref.num, ref->u.ref.gen, f, ref->u.ref.num, ref->u.ref.gen, nom);
	}
	*sal = c;
	return *n > 0;
}

/* ---- escribir ---- */
static void sale_nombre(bufer *b, const u8 *s, u32 n)
{
	u32 i;

	buf_c(b, '/');
	for (i = 0; i < n; i++) {
		u8 c = s[i];

		if (c < 33 || c > 126 || c == '#' || c == '/' || c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' || c == '{' || c == '}' || c == '%')
			buf_fmt(b, "#%02X", c);
		else
			buf_c(b, c);
	}
}

static void sale_cadena(bufer *b, const u8 *s, u32 n)
{
	u32 i;

	buf_c(b, '<');
	for (i = 0; i < n; i++)
		buf_fmt(b, "%02X", s[i]);
	buf_c(b, '>');
}

static void sale_valor(bufer *b, pobj *o, int hondo)
{
	u32 i;

	if (!o || hondo > 32) {
		buf_txt(b, "null");
		return;
	}
	switch (o->t) {
	case O_NULO: buf_txt(b, "null"); break;
	case O_BOOL: buf_txt(b, o->u.b ? "true" : "false"); break;
	case O_ENT: buf_fmt(b, "%d", o->u.i); break;
	case O_REAL: {
		char t[40];
		int k;

		snprintf(t, sizeof t, "%.5f", o->u.r);
		k = (int)strlen(t);
		while (k > 1 && t[k - 1] == '0')
			t[--k] = 0;
		if (k && t[k - 1] == '.')
			t[--k] = 0;
		buf_txt(b, t);
		break;
	}
	case O_NOMBRE: sale_nombre(b, o->u.s, o->n); break;
	case O_CADENA: sale_cadena(b, o->u.s, o->n); break;
	case O_REF: buf_fmt(b, "%u %u R", o->u.ref.num, o->u.ref.gen); break;
	case O_ARREGLO:
		buf_c(b, '[');
		for (i = 0; i < o->n; i++) {
			if (i)
				buf_c(b, ' ');
			sale_valor(b, o->u.v[i], hondo + 1);
		}
		buf_c(b, ']');
		break;
	case O_DICC:
		buf_txt(b, "<<");
		for (i = 0; i < o->n; i++) {
			pobj *k = o->u.v[2 * i];

			if (k->t != O_NOMBRE)
				continue;
			sale_nombre(b, k->u.s, k->n);
			buf_c(b, ' ');
			sale_valor(b, o->u.v[2 * i + 1], hondo + 1);
			buf_c(b, ' ');
		}
		buf_txt(b, ">>");
		break;
	default:
		buf_txt(b, "null");
	}
}

/* lo nuevo: los objetos y dónde empieza cada uno */
#define MAX_NUEVOS (3 * MAX_CAMPOS + 8)
typedef struct {
	bufer b;
	u32 base;		/* lo que medía el archivo (las posiciones, desde ahí) */
	u32 num[MAX_NUEVOS], gen[MAX_NUEVOS], pos[MAX_NUEVOS];
	int n;
	u32 siguiente;		/* el número del próximo objeto nuevo */
} actualiza;

static void obj_ini(actualiza *a, u32 num, u32 gen)
{
	int i;

	for (i = 0; i < a->n; i++)
		if (a->num[i] == num)
			return;	/* (ya va: uno solo por número) */
	if (a->n >= MAX_NUEVOS)
		return;
	a->num[a->n] = num;
	a->gen[a->n] = gen;
	a->pos[a->n] = a->base + a->b.n;
	a->n++;
	buf_fmt(&a->b, "%u %u obj\n", num, gen);
}

static void obj_dicc(actualiza *a, u32 num, u32 gen, pobj *dicc)
{
	obj_ini(a, num, gen);
	sale_valor(&a->b, dicc, 0);
	buf_txt(&a->b, "\nendobj\n");
}

/* de UTF-8 a WinAnsi (lo que no está, «?»), con los ( ) \ escapados */
static void winansi(bufer *b, const char *s, u32 n)
{
	static const u16 cp[32] = {
		0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
		0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178
	};
	u32 i = 0;

	while (i < n) {
		u32 c = (u8)s[i];
		int k = 1, j;

		if (c >= 0x80) {
			int m = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;

			c &= 0x3F >> m;
			for (j = 1; j <= m && i + (u32)j < n; j++)
				c = c << 6 | ((u8)s[i + j] & 0x3F);
			k = m + 1;
		}
		i += (u32)k;
		if (c >= 0x100 || (c >= 0x80 && c < 0xA0)) {
			u32 x = '?';

			for (j = 0; j < 32; j++)
				if (cp[j] == c)
					x = 0x80 + (u32)j;
			c = x;
		}
		if (c == '(' || c == ')' || c == '\\')
			buf_c(b, '\\');
		if (c < 32 || c > 126)
			buf_fmt(b, "\\%03o", c);
		else
			buf_c(b, (u8)c);
	}
}

/* la cadena del valor: en PDFDocEncoding si es ASCII; si no, UTF-16BE con su BOM */
static pobj *cadena_valor(pdoc *d, const char *s)
{
	u32 n = (u32)strlen(s), i, k = 0;
	int ascii = 1;
	u8 *t;

	for (i = 0; i < n; i++)
		if ((u8)s[i] >= 0x80)
			ascii = 0;
	if (ascii)
		return o_cadena(d, (const u8 *)s, n);
	t = ar_pide(d, 2 * n + 4);
	t[k++] = 0xFE;
	t[k++] = 0xFF;
	for (i = 0; i < n;) {
		u32 c = (u8)s[i];
		int m = 0, j;

		if (c >= 0x80) {
			m = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
			c &= 0x3F >> m;
			for (j = 1; j <= m && i + (u32)j < n; j++)
				c = c << 6 | ((u8)s[i + j] & 0x3F);
		}
		i += (u32)m + 1;
		if (c >= 0x10000) {
			c -= 0x10000;
			t[k++] = (u8)(0xD8 | (c >> 18));
			t[k++] = (u8)(c >> 10);
			t[k++] = (u8)(0xDC | ((c >> 8) & 3));
			t[k++] = (u8)c;
		} else {
			t[k++] = (u8)(c >> 8);
			t[k++] = (u8)c;
		}
	}
	return o_cadena(d, t, k);
}

/* el aspecto de un campo de texto: un flujo nuevo (su número) */
static u32 aspecto_texto(actualiza *a, campo_pdf *c)
{
	bufer s = { 0 };
	double w = c->rect[2] - c->rect[0], h = c->rect[3] - c->rect[1], t = c->tam;
	u32 num = a->siguiente++;
	const char *p = c->valor;
	int lineas = 1, i;

	for (i = 0; c->valor[i]; i++)
		lineas += c->valor[i] == '\n';
	if (t <= 0) {
		t = c->multilinea ? 10 : h * 0.62;
		if (t > 12)
			t = 12;
		if (t < 4)
			t = 4;
	}
	buf_txt(&s, "/Tx BMC\nq\n");
	buf_fmt(&s, "1 1 %d %d re W n\nBT\n/HeT %d Tf\n0 g\n", (int)(w - 2 > 1 ? w - 2 : 1), (int)(h - 2 > 1 ? h - 2 : 1), (int)(t + 0.5));
	if (c->multilinea)
		buf_fmt(&s, "2 %d Td\n%d TL\n", (int)(h - 2 - t), (int)(t * 1.15 + 0.5));
	else
		buf_fmt(&s, "2 %d Td\n", (int)((h - t * 0.72) / 2 + 0.5));
	for (i = 0; i < lineas; i++) {
		const char *e = strchr(p, '\n');
		u32 k = e ? (u32)(e - p) : (u32)strlen(p);

		if (i)
			buf_txt(&s, "T*\n");
		buf_c(&s, '(');
		winansi(&s, p, k);
		buf_txt(&s, ") Tj\n");
		p = e ? e + 1 : p + k;
	}
	buf_txt(&s, "ET\nQ\nEMC\n");
	obj_ini(a, num, 0);
	buf_fmt(&a->b, "<</Type/XObject/Subtype/Form/BBox[0 0 %d %d]/Resources<</Font<</HeT<</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>>>>>/Length %u>>\nstream\n",
		(int)(w + 0.5), (int)(h + 0.5), s.n);
	buf_pon(&a->b, s.d, s.n);
	buf_txt(&a->b, "\nendstream\nendobj\n");
	buf_suelta(&s);
	return num;
}

/* el último «startxref» del archivo: lo de la tabla de antes */
static long xref_de_antes(const u8 *d, u32 n)
{
	u32 i = n > 1024 ? n - 1024 : 0, k;
	long r = -1;

	for (k = n; k > i + 9; k--)
		if (!memcmp(d + k - 9, "startxref", 9)) {
			const u8 *p = d + k;

			while (p < d + n && (*p == ' ' || *p == '\r' || *p == '\n'))
				p++;
			r = 0;
			while (p < d + n && *p >= '0' && *p <= '9')
				r = r * 10 + (*p++ - '0');
			break;
		}
	return r;
}

int form_guarda(pdoc *d, campo_pdf *c, int n, const char *ruta, const char **error)
{
	actualiza *a;
	long prev = xref_de_antes(d->datos, d->largo);
	pobj *af_ref, *af;
	int i, j;
	void *f;
	u32 xref_pos, maxnum = 0;

	if (d->cifrado) {
		*error = "el PDF tiene contraseña: no se puede guardar el formulario aquí (sin ella sí: PDF DESCIFRA)";
		return -1;
	}
	if (prev < 0) {
		*error = "no se encuentra la tabla de los objetos (el PDF está dañado)";
		return -1;
	}
	a = pide(sizeof *a);
	memset(a, 0, sizeof *a);
	a->base = d->largo;
	/* (empieza en otra línea) */
	buf_txt(&a->b, "\n");
	{
		pobj *sz = o_dic_clave(d->trailer, "Size");

		double v = sz ? o_num(resuelve(d, sz), (double)d->n) : (double)d->n;

		/* (revisión 10/12/2026) un /Size de 4294967295 (o 1e20: pasarlo a
		 * u32 es indefinido) daba números de objeto que se salían; el PDF
		 * no admite más de 8.388.607 objetos */
		a->siguiente = v >= (double)d->n && v <= 8388607.0 ? (u32)v : d->n;
	}
	/* primero, los cambios en los diccionarios (los de un grupo de opciones, todos); luego, cada objeto una vez */
	for (i = 0; i < n; i++) {
		campo_pdf *x = &c[i];
		pobj *fd, *wd;

		if (!x->cambiado || x->solo_leer || x->tipo == CAMPO_OTRO)
			continue;
		fd = objeto(d, x->num);
		wd = objeto(d, x->wnum);
		if (!fd || fd->t != O_DICC || !wd || wd->t != O_DICC)
			continue;
		if (x->tipo == CAMPO_TEXTO) {
			u32 ap = aspecto_texto(a, x);
			pobj *apd = o_dicc(d);

			o_pon(d, fd, "V", cadena_valor(d, x->valor));
			o_pon(d, apd, "N", o_ref(d, ap, 0));
			o_pon(d, wd, "AP", apd);
		} else if (x->tipo == CAMPO_CASILLA) {
			pobj *nm = o_nombre(d, x->marcado ? x->on : "Off");

			o_pon(d, fd, "V", nm);
			o_pon(d, wd, "AS", nm);
		} else {
			/* (opción) su /AS; y el padre, la elegida */
			o_pon(d, wd, "AS", o_nombre(d, x->marcado ? x->on : "Off"));
			if (x->marcado)
				o_pon(d, fd, "V", o_nombre(d, x->on));
			else {
				int hay = 0;

				for (j = 0; j < n; j++)
					hay |= c[j].num == x->num && c[j].marcado;
				if (!hay)
					o_pon(d, fd, "V", o_nombre(d, "Off"));
			}
		}
	}
	for (i = 0; i < n; i++) {
		campo_pdf *x = &c[i];
		pobj *fd = NULL, *wd = NULL;

		if (!x->cambiado || x->solo_leer || x->tipo == CAMPO_OTRO)
			continue;
		fd = objeto(d, x->num);
		wd = objeto(d, x->wnum);
		if (!fd || fd->t != O_DICC || !wd || wd->t != O_DICC)
			continue;
		if (x->wnum != x->num)
			obj_dicc(a, x->wnum, x->wgen, wd);
		obj_dicc(a, x->num, x->gen, fd);
	}
	/* /NeedAppearances: que los demás lectores rehagan el aspecto con su letra */
	af_ref = o_dic_clave(d->raiz, "AcroForm");
	af = dic_r(d, d->raiz, "AcroForm");
	if (af && af->t == O_DICC) {
		o_pon(d, af, "NeedAppearances", NULL);
		{
			pobj *v = o_nuevo(d, O_BOOL);

			v->u.b = 1;
			o_pon(d, af, "NeedAppearances", v);
		}
		if (af_ref && af_ref->t == O_REF)
			obj_dicc(a, af_ref->u.ref.num, af_ref->u.ref.gen, af);
		else {
			pobj *rr = o_dic_clave(d->trailer, "Root");

			if (rr && rr->t == O_REF)
				obj_dicc(a, rr->u.ref.num, rr->u.ref.gen, d->raiz);
		}
	}
	/* la tabla nueva: una subsección por objeto (en orden) */
	xref_pos = a->base + a->b.n;
	buf_txt(&a->b, "xref\n");
	for (i = 0; i < a->n; i++) {
		buf_fmt(&a->b, "%u 1\n%010u %05u n\r\n", a->num[i], a->pos[i], a->gen[i]);
		if (a->num[i] >= maxnum)
			maxnum = a->num[i] + 1;
	}
	if (a->siguiente > maxnum)
		maxnum = a->siguiente;
	buf_txt(&a->b, "trailer\n<<");
	buf_fmt(&a->b, "/Size %u", maxnum);
	{
		pobj *rr = o_dic_clave(d->trailer, "Root"), *in = o_dic_clave(d->trailer, "Info"), *id = o_dic_clave(d->trailer, "ID");

		if (rr) {
			buf_txt(&a->b, "/Root ");
			sale_valor(&a->b, rr, 0);
		}
		if (in && in->t == O_REF) {
			buf_txt(&a->b, "/Info ");
			sale_valor(&a->b, in, 0);
		}
		if (id) {
			buf_txt(&a->b, "/ID ");
			sale_valor(&a->b, resuelve(d, id), 0);
		}
	}
	buf_fmt(&a->b, "/Prev %ld>>\nstartxref\n%u\n%%%%EOF\n", prev, xref_pos);
	if (a->b.mal) {
		buf_suelta(&a->b);
		so_suelta(a);
		*error = "no queda memoria";
		return -1;
	}
	f = so_crea(ruta, error);
	if (!f) {
		buf_suelta(&a->b);
		so_suelta(a);
		return -1;
	}
	if (so_escribe(f, d->datos, d->largo) || so_escribe(f, a->b.d, a->b.n) || so_cierra(f)) {
		*error = "no se ha podido escribir";
		buf_suelta(&a->b);
		so_suelta(a);
		return -1;
	}
	dice("lector: formulario guardado en %s (%d objetos nuevos, %u octetos detrás)\n", ruta, a->n, a->b.n);
	buf_suelta(&a->b);
	so_suelta(a);
	return 0;
}
