/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/facturas_libro.c - Facturas: el libro, sus
 * cuentas en céntimos, el archivo .FAC, el NIF y el CSV (facturas.h). Sin
 * ventana: lo usan la ventana, las órdenes sin ventana y las pruebas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "facturas.h"
#include "ofi_sistema.h"

#define CP(d, s) copia((d), (s), sizeof(d))

/* ---- el libro ---- */
void fa_libro_nuevo(fa_libro *b, int ano)
{
	memset(b, 0, sizeof *b);
	snprintf(b->s[0].prefijo, sizeof b->s[0].prefijo, "%d-", ano);
	snprintf(b->s[0].nombre, sizeof b->s[0].nombre, "Facturas de %d", ano);
	snprintf(b->s[1].prefijo, sizeof b->s[1].prefijo, "R%d-", ano);
	snprintf(b->s[1].nombre, sizeof b->s[1].nombre, "Rectificativas de %d", ano);
	b->s[1].rectificativa = 1;
	b->ns = 2;
	CP(b->e.pago, "Transferencia bancaria");
}

void fa_libro_suelta(fa_libro *b)
{
	int i;

	for (i = 0; i < b->nf; i++)
		free(b->f[i].l);
	for (i = 0; i < b->nr; i++)
		free(b->r[i].l);
	free(b->f);
	free(b->r);
	free(b->c);
	free(b->p);
	memset(b, 0, sizeof *b);
}

/* ---- los números del archivo: con punto decimal, sin millares ---- */
static void dec_pon(char *d, u32 cabe, long long v, int dec)
{
	long long p = 1, a = v < 0 ? -v : v;
	int i;

	for (i = 0; i < dec; i++)
		p *= 10;
	if (!dec || a % p == 0)
		snprintf(d, cabe, "%s%lld", v < 0 ? "-" : "", a / p);
	else {
		char f[8];
		int n;

		snprintf(f, sizeof f, "%0*lld", dec, a % p);
		for (n = dec; n > 1 && f[n - 1] == '0'; n--)
			f[n - 1] = 0;
		snprintf(d, cabe, "%s%lld.%s", v < 0 ? "-" : "", a / p, f);
	}
}

/* lee «-12.345» con «dec» decimales (los de más se redondean); 0 si vale */
static int dec_lee(const char *s, int dec, char punto, long long *v)
{
	long long e = 0, f = 0, p = 1;
	int neg = 0, nf = 0, dig = 0, redondeo = 0;

	while (*s == ' ')
		s++;
	if (*s == '-' || *s == '+')
		neg = *s++ == '-';
	for (; *s >= '0' && *s <= '9'; s++, dig++) {
		if (e > 100000000000000LL)
			return -1;
		e = e * 10 + (*s - '0');
	}
	if (*s == punto) {
		for (s++; *s >= '0' && *s <= '9'; s++, dig++) {
			if (nf < dec) {
				f = f * 10 + (*s - '0');
				nf++;
			} else if (nf == dec) {
				redondeo = *s >= '5';
				nf++;
			}
		}
	}
	while (*s == ' ')
		s++;
	if (*s || !dig)
		return -1;
	for (; nf < dec; nf++)
		f *= 10;
	for (nf = 0; nf < dec; nf++)
		p *= 10;
	*v = e * p + f + redondeo;
	if (neg)
		*v = -*v;
	return 0;
}

/* ---- el archivo ---- */
static void pon_esc(bufer *b, const char *s)
{
	for (; *s; s++) {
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

static void kv(bufer *b, const char *k, const char *v)
{
	buf_txt(b, k);
	buf_c(b, '=');
	pon_esc(b, v);
	buf_c(b, '\n');
}

static void kvn(bufer *b, const char *k, long long v, int dec)
{
	char t[40];

	dec_pon(t, sizeof t, v, dec);
	kv(b, k, t);
}

u32 fa_escribe(const fa_libro *b, char **t)
{
	bufer o = { 0 };
	int i, k;

	/* (auditoría 06/12/2026) la versión 2: el estado y la fecha de la operación */
	/* (las gamas de antes) la 3, solo si lleva lo que la 2 no sabe */
	{
		int ver = b->nr ? FA_VERSION_MAX : FA_VERSION;

		for (i = 0; i < b->ns; i++)
			if (b->s[i].historica || (b->s[i].cifras && b->s[i].cifras != 4))
				ver = FA_VERSION_MAX;
		for (i = 0; i < b->nf; i++)
			if (b->f[i].iva_incluido)
				ver = FA_VERSION_MAX;
		buf_fmt(&o, "HISPA-FACTURAS %d\n", ver);
	}
	buf_txt(&o, "# Facturas de " OFI_SISTEMA " (" OFI_OFICINA "). Texto UTF-8: «clave=valor» por secciones;\n"
		"# los importes, en euros con punto decimal; los porcentajes, en %; las cantidades, con punto.\n"
		"# Cada factura, «estado=borrador» (sin número) o «estado=emitida» (sin estado: emitida);\n"
		"# «fecha», la de expedición (la del día en que se emitió); «operacion», si es otra, la de la operación.\n");
	buf_txt(&o, "\n[empresa]\n");
	kv(&o, "nombre", b->e.nombre);
	kv(&o, "nif", b->e.nif);
	kv(&o, "direccion", b->e.direccion);
	kv(&o, "poblacion", b->e.poblacion);
	kv(&o, "telefono", b->e.telefono);
	kv(&o, "correo", b->e.correo);
	kv(&o, "iban", b->e.iban);
	kv(&o, "pago", b->e.pago);
	kv(&o, "pie", b->e.pie);
	kv(&o, "logo", b->e.logo);
	kvn(&o, "irpf", b->e.irpf, 2);
	for (i = 0; i < b->ns; i++) {
		buf_txt(&o, "\n[serie]\n");
		kv(&o, "prefijo", b->s[i].prefijo);
		kv(&o, "nombre", b->s[i].nombre);
		kvn(&o, "rectificativa", b->s[i].rectificativa, 0);
		if (b->s[i].cifras && b->s[i].cifras != 4)
			kvn(&o, "cifras", b->s[i].cifras, 0);
		if (b->s[i].historica)
			kvn(&o, "historica", 1, 0);
	}
	for (i = 0; i < b->nc; i++) {
		const fa_cliente *c = &b->c[i];

		buf_txt(&o, "\n[cliente]\n");
		kvn(&o, "id", c->id, 0);
		kv(&o, "nombre", c->nombre);
		kv(&o, "nif", c->nif);
		kv(&o, "direccion", c->direccion);
		kv(&o, "poblacion", c->poblacion);
		kv(&o, "correo", c->correo);
		kvn(&o, "recargo", c->recargo, 0);
	}
	for (i = 0; i < b->np; i++) {
		const fa_producto *p = &b->p[i];

		buf_txt(&o, "\n[producto]\n");
		kvn(&o, "id", p->id, 0);
		kv(&o, "nombre", p->nombre);
		kvn(&o, "precio", p->precio, 2);
		kvn(&o, "iva", p->iva, 2);
	}
	for (i = 0; i < b->nf + b->nr; i++) {
		const fa_factura *f = i < b->nf ? &b->f[i] : &b->r[i - b->nf];

		if (i >= b->nf) {
			/* (las gamas de antes) una recibida: su número es el de quien la mandó */
			buf_txt(&o, "\n[recibida]\n");
			kv(&o, "numero", f->numero);
		} else {
		buf_txt(&o, "\n[factura]\n");
		/* (auditoría 06/12/2026) el estado; el borrador, sin número */
		kv(&o, "estado", f->emitida ? "emitida" : "borrador");
		if (f->emitida)
			kv(&o, "numero", f->numero);
		kv(&o, "serie", b->s[f->serie].prefijo);
		if (f->emitida)
			kvn(&o, "num", f->num, 0);
		}
		if (f->iva_incluido)
			kvn(&o, "iva_incluido", 1, 0);
		kv(&o, "fecha", f->fecha);
		if (f->operacion[0])
			kv(&o, "operacion", f->operacion);
		kvn(&o, "cliente", f->cliente, 0);
		kv(&o, "c_nombre", f->c_nombre);
		kv(&o, "c_nif", f->c_nif);
		kv(&o, "c_direccion", f->c_direccion);
		kv(&o, "c_poblacion", f->c_poblacion);
		kvn(&o, "recargo", f->recargo, 0);
		kvn(&o, "irpf", f->irpf, 2);
		if (f->rectifica[0]) {
			kv(&o, "rectifica", f->rectifica);
			kv(&o, "motivo", f->motivo);
		}
		kvn(&o, "cobrada", f->cobrada, 0);
		if (f->cobro[0])
			kv(&o, "cobro", f->cobro);
		kv(&o, "pago", f->pago);
		if (f->nota[0])
			kv(&o, "nota", f->nota);
		for (k = 0; k < f->nl; k++) {
			const fa_linea *l = &f->l[k];
			char a[40];

			buf_txt(&o, "linea=");
			pon_esc(&o, l->desc);
			dec_pon(a, sizeof a, l->cant, 3);
			buf_fmt(&o, "\t%s", a);
			dec_pon(a, sizeof a, l->precio, 2);
			buf_fmt(&o, "\t%s", a);
			dec_pon(a, sizeof a, l->dto, 2);
			buf_fmt(&o, "\t%s", a);
			dec_pon(a, sizeof a, l->iva, 2);
			buf_fmt(&o, "\t%s\t", a);
			pon_esc(&o, l->exento);
			buf_c(&o, '\n');
		}
	}
	buf_c(&o, 0);
	if (o.mal) {
		buf_suelta(&o);
		*t = NULL;
		return 0;
	}
	{
		u32 n = o.n;

		*t = malloc(n);
		if (*t)
			memcpy(*t, o.d, n);
		buf_suelta(&o);
		return *t ? n - 1 : 0;
	}
}

/* el valor, sin los escapes (en d) */
static void sin_esc(const char *s, u32 n, char *d, u32 cabe)
{
	u32 i, k = 0;

	for (i = 0; i < n && k + 1 < cabe; i++) {
		char c = s[i];

		if (c == '\\' && i + 1 < n) {
			c = s[++i];
			c = c == 'n' ? '\n' : c == 't' ? '\t' : c;
		}
		d[k++] = c;
	}
	/* (sin cortar una letra por la mitad) */
	if (k + 1 >= cabe)
		while (k > 0 && ((u8)d[k - 1] & 0xC0) == 0x80)
			k--;
	if (k > 0 && k + 1 >= cabe && ((u8)d[k - 1] & 0xC0) == 0xC0)
		k--;
	d[k] = 0;
}

/* (auditoría 06/12/2026) la serie de ese prefijo, o -1: ya no se crea a
 * ciegas (una factura que cita una serie que no está es un error al abrir) */
static int serie_de(const fa_libro *b, const char *pre)
{
	int i;

	for (i = 0; i < b->ns; i++)
		if (iguales(b->s[i].prefijo, pre))
			return i;
	return -1;
}

/* una línea más (sin mirar el estado: para leer el archivo) */
static fa_linea *linea_mas(fa_factura *f)
{
	fa_linea *l = realloc(f->l, (size_t)(f->nl + 1) * sizeof *l);

	if (!l)
		return NULL;
	f->l = l;
	l = &f->l[f->nl++];
	memset(l, 0, sizeof *l);
	l->cant = 1000;
	l->iva = 2100;
	return l;
}

void fa_numero_de(const fa_libro *b, int serie, int num, char *d, u32 cabe)
{
	int c = serie >= 0 && serie < b->ns ? b->s[serie].cifras : 0;

	if (c < 1 || c > 9)
		c = 4;
	snprintf(d, cabe, "%s%0*d", serie >= 0 && serie < b->ns ? b->s[serie].prefijo : "", c, num);
}

fa_factura *fa_recibida_nueva(fa_libro *b)
{
	fa_factura *f = realloc(b->r, (size_t)(b->nr + 1) * sizeof *f);

	if (!f)
		return NULL;
	b->r = f;
	f = &b->r[b->nr++];
	memset(f, 0, sizeof *f);
	return f;
}

static int cmp_numero(const void *a, const void *b)
{
	const fa_factura *x = *(fa_factura *const *)a, *y = *(fa_factura *const *)b;

	return strcmp(x->numero, y->numero);
}

/* (auditoría 06/12/2026) lo leído, ¿vale? 0 si sí; si no, en m (de cabe) por
 * qué. No se arregla nada: el libro no se abre */
static int libro_valido(const fa_libro *b, char *m, u32 cabe)
{
	const fa_factura **v;
	int i, k, n = 0;

	for (i = 0; i < b->ns; i++)
		for (k = i + 1; k < b->ns; k++)
			if (iguales(b->s[i].prefijo, b->s[k].prefijo)) {
				snprintf(m, cabe, "hay dos series con el mismo principio de número, «%s»: el libro está mal y no se abre (no se sabría de qué serie es cada factura)", b->s[i].prefijo);
				return -1;
			}
	for (i = 0; i < b->nf; i++) {
		const fa_factura *f = &b->f[i];
		char d[64];

		if (f->serie < 0 || f->serie >= b->ns) {
			snprintf(m, cabe, "la factura %d del archivo no dice de qué serie es, o es de una serie que no está en el libro", i + 1);
			return -1;
		}
		/* (auditoría 06/12/2026) la fecha de la operación: una fecha, y en
		 * la emitida, no posterior a la de expedición */
		if (f->operacion[0] && (fa_fecha_lee(f->operacion, d) || !iguales(d, f->operacion))) {
			snprintf(m, cabe, "la factura %d del archivo tiene una fecha de la operación que no vale («%.20s»): no se abre", i + 1, f->operacion);
			return -1;
		}
		if (f->emitida && f->operacion[0] && strcmp(f->operacion, f->fecha) > 0) {
			snprintf(m, cabe, "la factura %s tiene la fecha de la operación posterior a la de la factura: el libro está mal y no se abre", f->numero);
			return -1;
		}
		if (!f->emitida) {
			if (f->numero[0] || f->num) {
				snprintf(m, cabe, "el borrador %d del archivo tiene número (%s): los borradores no tienen número; el libro está mal y no se abre", i + 1, f->numero[0] ? f->numero : "sin el texto");
				return -1;
			}
			continue;
		}
		/* (las gamas de antes) en una serie histórica el número es el de
		 * entonces, tal cual: solo se pide que lo tenga */
		if (b->s[f->serie].historica) {
			if (f->num < 1 || !f->numero[0]) {
				snprintf(m, cabe, "la factura %d del archivo, de la serie de las facturas de antes, no tiene número: el libro está mal y no se abre", i + 1);
				return -1;
			}
			continue;
		}
		fa_numero_de(b, f->serie, f->num, d, sizeof d);
		if (f->num < 1 || !iguales(d, f->numero)) {
			snprintf(m, cabe, "la factura emitida «%s» no casa con su serie «%s» y su número %d (tendría que ser «%s»): el libro está mal y no se abre", f->numero, b->s[f->serie].prefijo, f->num, d);
			return -1;
		}
	}
	v = malloc((size_t)(b->nf ? b->nf : 1) * sizeof *v);
	if (!v) {
		snprintf(m, cabe, "no hay memoria");
		return -1;
	}
	/* (las de una serie histórica pueden repetir número: así venían) */
	for (i = 0; i < b->nf; i++)
		if (b->f[i].emitida && !b->s[b->f[i].serie].historica)
			v[n++] = &b->f[i];
	qsort(v, (size_t)n, sizeof *v, cmp_numero);
	for (i = 1; i < n; i++)
		if (iguales(v[i]->numero, v[i - 1]->numero)) {
			snprintf(m, cabe, "hay dos facturas emitidas con el mismo número, %s: el libro está mal y no se abre", v[i]->numero);
			free(v);
			return -1;
		}
	free(v);
	return 0;
}

int fa_lee(fa_libro *b, const char *t, u32 n, const char **error)
{
	enum { NADA, EMP, SER, CLI, PRO, FAC } sec = NADA;
	fa_factura *fac = NULL;	/* la factura (o la recibida) que se está leyendo */
	static char por[400];
	u32 i = 0;
	char v[700];
	long long x;
	int linea = 0, primera = 1;

	memset(b, 0, sizeof *b);
	while (i < n) {
		u32 a = i, fin, k;
		const char *p;

		while (i < n && t[i] != '\n')
			i++;
		fin = i;
		i++;
		linea++;
		if (fin > a && t[fin - 1] == '\r')
			fin--;
		p = t + a;
		if (primera) {
			primera = 0;
			if (fin - a < 14 || memcmp(p, "HISPA-FACTURAS", 14)) {
				*error = "no es un libro de facturas de " OFI_SISTEMA " (si es de Facturas de Hispa-386, se abre con aquel programa) (falta «HISPA-FACTURAS» al principio)";
				fa_libro_suelta(b);
				return -1;
			}
			/* (auditoría 06/12/2026) la versión: 1 (o sin número) y 2 se
			 * leen; una más nueva, no (no se sabe qué trae) */
			{
				char ver[24];
				u32 k = 0, q;

				for (q = a + 14; q < fin && t[q] == ' '; q++)
					;
				for (; q < fin && k + 1 < sizeof ver; q++)
					ver[k++] = t[q];
				ver[k] = 0;
				if (ver[0] && (dec_lee(ver, 0, '.', &x) || x < 1)) {
					*error = "no es un libro de facturas de " OFI_SISTEMA " (si es de Facturas de Hispa-386, se abre con aquel programa) (la versión de la primera línea no se entiende)";
					fa_libro_suelta(b);
					return -1;
				}
				if (ver[0] && x > FA_VERSION_MAX) {
					*error = "Este archivo es de una versión más nueva de Facturas; no se puede abrir con esta";
					fa_libro_suelta(b);
					return -1;
				}
			}
			continue;
		}
		if (fin == a || *p == '#')
			continue;
		if (*p == '[') {
			if (fin - a >= 9 && !memcmp(p, "[empresa]", 9))
				sec = EMP;
			else if (fin - a >= 7 && !memcmp(p, "[serie]", 7)) {
				sec = SER;
				if (b->ns >= FA_SERIES) {
					*error = "demasiadas series";
					fa_libro_suelta(b);
					return -1;
				}
				memset(&b->s[b->ns++], 0, sizeof b->s[0]);
			} else if (fin - a >= 9 && !memcmp(p, "[cliente]", 9)) {
				sec = CLI;
				if (!fa_cliente_nuevo(b))
					goto sin_memoria;
				b->c[b->nc - 1].id = 0;
			} else if (fin - a >= 10 && !memcmp(p, "[producto]", 10)) {
				sec = PRO;
				if (!fa_producto_nuevo(b))
					goto sin_memoria;
				b->p[b->np - 1].id = 0;
			} else if (fin - a >= 9 && !memcmp(p, "[factura]", 9)) {
				fa_factura *f = realloc(b->f, (size_t)(b->nf + 1) * sizeof *f);

				if (!f)
					goto sin_memoria;
				b->f = f;
				memset(&b->f[b->nf++], 0, sizeof *f);
				/* (sin «estado=»: un .FAC de antes; emitida, al final) */
				b->f[b->nf - 1].emitida = -1;
				b->f[b->nf - 1].serie = -1;
				fac = &b->f[b->nf - 1];
				sec = FAC;
			} else if (fin - a >= 10 && !memcmp(p, "[recibida]", 10)) {
				/* (las gamas de antes) una factura recibida */
				fac = fa_recibida_nueva(b);
				if (!fac)
					goto sin_memoria;
				sec = FAC;
			} else
				sec = NADA;
			continue;
		}
		for (k = a; k < fin && t[k] != '='; k++)
			;
		if (k == fin)
			continue;
		{
			char clave[24];
			u32 lc = k - a < sizeof clave - 1 ? k - a : sizeof clave - 1;

			memcpy(clave, p, lc);
			clave[lc] = 0;
			if (sec == FAC && iguales(clave, "linea")) {
				fa_factura *f = fac;
				fa_linea *l = linea_mas(f);
				u32 c0 = k + 1, c;
				int campo = 0;

				if (!l)
					goto sin_memoria;
				for (c = c0; c <= fin; c++) {
					if (c < fin && t[c] != '\t')
						continue;
					sin_esc(t + c0, c - c0, v, sizeof v);
					switch (campo++) {
					case 0: CP(l->desc, v); break;
					case 1: if (!dec_lee(v, 3, '.', &x)) l->cant = x; break;
					case 2: if (!dec_lee(v, 2, '.', &x)) l->precio = x; break;
					case 3: if (!dec_lee(v, 2, '.', &x)) l->dto = (int)x; break;
					case 4: if (!dec_lee(v, 2, '.', &x)) l->iva = (int)x; break;
					case 5: CP(l->exento, v); break;
					}
					c0 = c + 1;
				}
				continue;
			}
			sin_esc(t + k + 1, fin - k - 1, v, sizeof v);
#define ES(s) iguales(clave, s)
#define NUM(dec, dest) do { if (!dec_lee(v, dec, '.', &x)) dest = x; } while (0)
			if (sec == EMP) {
				fa_empresa *e = &b->e;

				if (ES("nombre")) CP(e->nombre, v);
				else if (ES("nif")) CP(e->nif, v);
				else if (ES("direccion")) CP(e->direccion, v);
				else if (ES("poblacion")) CP(e->poblacion, v);
				else if (ES("telefono")) CP(e->telefono, v);
				else if (ES("correo")) CP(e->correo, v);
				else if (ES("iban")) CP(e->iban, v);
				else if (ES("pago")) CP(e->pago, v);
				else if (ES("pie")) CP(e->pie, v);
				else if (ES("logo")) CP(e->logo, v);
				else if (ES("irpf")) { NUM(2, e->irpf); if (e->irpf < 0 || e->irpf > 10000) e->irpf = 0; }
			} else if (sec == SER) {
				fa_serie *s = &b->s[b->ns - 1];

				if (ES("prefijo")) CP(s->prefijo, v);
				else if (ES("nombre")) CP(s->nombre, v);
				else if (ES("rectificativa")) NUM(0, s->rectificativa);
				else if (ES("cifras")) NUM(0, s->cifras);
				else if (ES("historica")) NUM(0, s->historica);
			} else if (sec == CLI) {
				fa_cliente *c = &b->c[b->nc - 1];

				if (ES("id")) NUM(0, c->id);
				else if (ES("nombre")) CP(c->nombre, v);
				else if (ES("nif")) CP(c->nif, v);
				else if (ES("direccion")) CP(c->direccion, v);
				else if (ES("poblacion")) CP(c->poblacion, v);
				else if (ES("correo")) CP(c->correo, v);
				else if (ES("recargo")) NUM(0, c->recargo);
			} else if (sec == PRO) {
				fa_producto *q = &b->p[b->np - 1];

				if (ES("id")) NUM(0, q->id);
				else if (ES("nombre")) CP(q->nombre, v);
				else if (ES("precio")) NUM(2, q->precio);
				else if (ES("iva")) NUM(2, q->iva);
			} else if (sec == FAC) {
				fa_factura *f = fac;
				int recibida = b->nr && f == &b->r[b->nr - 1];

				if (ES("numero")) CP(f->numero, v);
				else if (ES("iva_incluido")) NUM(0, f->iva_incluido);
				else if (recibida && (ES("estado") || ES("serie") || ES("num")))
					;	/* (una recibida no tiene ni estado ni serie) */
				else if (ES("estado")) {
					/* (auditoría 06/12/2026) */
					if (iguales(v, "emitida"))
						f->emitida = 1;
					else if (iguales(v, "borrador"))
						f->emitida = 0;
					else {
						snprintf(por, sizeof por, "la factura %d del archivo tiene un estado que no se entiende («%.80s»; vale «borrador» o «emitida»): no se abre", b->nf, v);
						*error = por;
						fa_libro_suelta(b);
						return -1;
					}
				} else if (ES("serie")) {
					/* (auditoría 06/12/2026) sin crear series a ciegas */
					f->serie = serie_de(b, v);
					if (f->serie < 0) {
						snprintf(por, sizeof por, "la factura %s%sdice que es de la serie «%.40s», que no está en el libro: el libro está mal y no se abre", f->numero, f->numero[0] ? " " : "", v);
						*error = por;
						fa_libro_suelta(b);
						return -1;
					}
				} else if (ES("num")) NUM(0, f->num);
				else if (ES("fecha")) CP(f->fecha, v);
				else if (ES("operacion")) CP(f->operacion, v);
				else if (ES("cliente")) NUM(0, f->cliente);
				else if (ES("c_nombre")) CP(f->c_nombre, v);
				else if (ES("c_nif")) CP(f->c_nif, v);
				else if (ES("c_direccion")) CP(f->c_direccion, v);
				else if (ES("c_poblacion")) CP(f->c_poblacion, v);
				else if (ES("recargo")) NUM(0, f->recargo);
				else if (ES("irpf")) NUM(2, f->irpf);
				else if (ES("rectifica")) CP(f->rectifica, v);
				else if (ES("motivo")) CP(f->motivo, v);
				else if (ES("cobrada")) NUM(0, f->cobrada);
				else if (ES("cobro")) CP(f->cobro, v);
				else if (ES("pago")) CP(f->pago, v);
				else if (ES("nota")) CP(f->nota, v);
			}
#undef ES
#undef NUM
		}
	}
	if (primera) {
		*error = "el archivo está vacío";
		return -1;
	}
	if (!b->ns) {
		b->ns = 1;
		CP(b->s[0].prefijo, "F-");
		CP(b->s[0].nombre, "Facturas");
	}
	/* (auditoría 06/12/2026) sin «estado=», emitida (un .FAC de antes); sin
	 * «serie=», la primera (como antes); y que todo case */
	{
		int k;

		for (k = 0; k < b->nf; k++) {
			if (b->f[k].emitida < 0)
				b->f[k].emitida = 1;
			if (b->f[k].serie < 0)
				b->f[k].serie = 0;
		}
	}
	if (libro_valido(b, por, sizeof por)) {
		*error = por;
		fa_libro_suelta(b);
		return -1;
	}
	return 0;
sin_memoria:
	*error = "no hay memoria";
	fa_libro_suelta(b);
	return -1;
}

int fa_lee_archivo(fa_libro *b, const char *ruta, const char **error)
{
	u32 n;
	u8 *d = so_lee_archivo(ruta, &n, 64u << 20, error);
	int r;

	if (!d)
		return -1;
	r = fa_lee(b, (const char *)d, n, error);
	so_suelta(d);
	return r;
}

/* ---- lo de dentro ---- */
fa_cliente *fa_cliente_id(fa_libro *b, int id)
{
	int i;

	for (i = 0; i < b->nc; i++)
		if (b->c[i].id == id)
			return &b->c[i];
	return NULL;
}

fa_producto *fa_producto_id(fa_libro *b, int id)
{
	int i;

	for (i = 0; i < b->np; i++)
		if (b->p[i].id == id)
			return &b->p[i];
	return NULL;
}

int fa_factura_num(const fa_libro *b, const char *num)
{
	int i;

	for (i = 0; i < b->nf; i++)
		if (b->f[i].emitida && iguales(b->f[i].numero, num))
			return i;
	return -1;
}

fa_cliente *fa_cliente_nuevo(fa_libro *b)
{
	fa_cliente *c = realloc(b->c, (size_t)(b->nc + 1) * sizeof *c);
	int i, id = 0;

	if (!c)
		return NULL;
	b->c = c;
	for (i = 0; i < b->nc; i++)
		if (c[i].id > id)
			id = c[i].id;
	c = &b->c[b->nc++];
	memset(c, 0, sizeof *c);
	c->id = id + 1;
	return c;
}

fa_producto *fa_producto_nuevo(fa_libro *b)
{
	fa_producto *p = realloc(b->p, (size_t)(b->np + 1) * sizeof *p);
	int i, id = 0;

	if (!p)
		return NULL;
	b->p = p;
	for (i = 0; i < b->np; i++)
		if (p[i].id > id)
			id = p[i].id;
	p = &b->p[b->np++];
	memset(p, 0, sizeof *p);
	p->id = id + 1;
	p->iva = 2100;
	return p;
}

fa_linea *fa_linea_nueva(fa_factura *f)
{
	/* (auditoría 06/12/2026) a una emitida, no */
	return fa_editable(f) ? linea_mas(f) : NULL;
}

void fa_linea_quita(fa_factura *f, int k)
{
	if (k < 0 || k >= f->nl || !fa_editable(f))
		return;
	memmove(&f->l[k], &f->l[k + 1], (size_t)(f->nl - k - 1) * sizeof *f->l);
	f->nl--;
}

void fa_factura_cliente(fa_libro *b, fa_factura *f, int cliente)
{
	fa_cliente *c = fa_cliente_id(b, cliente);

	if (!fa_editable(f))
		return;
	f->cliente = cliente;
	if (!c)
		return;
	CP(f->c_nombre, c->nombre);
	CP(f->c_nif, c->nif);
	CP(f->c_direccion, c->direccion);
	CP(f->c_poblacion, c->poblacion);
	f->recargo = c->recargo;
}

/* (auditoría 06/12/2026) la última EMITIDA de la serie (la de número más
 * alto); -1 si no hay. Los borradores no cuentan */
int fa_ultima_emitida(const fa_libro *b, int serie)
{
	int i, u = -1;

	for (i = 0; i < b->nf; i++)
		if (b->f[i].emitida && b->f[i].serie == serie && (u < 0 || b->f[i].num > b->f[u].num))
			u = i;
	return u;
}

int fa_siguiente(const fa_libro *b, int serie)
{
	int u = fa_ultima_emitida(b, serie);

	/* (revisión 10/12/2026) un .FAC ajeno con «num=2147483647»: +1 se salía
	 * del int. Como mucho 999.999.999 (nueve cifras); después, -1 (no hay
	 * siguiente: fa_emite lo dice) */
	if (u >= 0 && (b->f[u].num < 0 || b->f[u].num >= 999999999))
		return -1;
	return u >= 0 ? b->f[u].num + 1 : 1;
}

int fa_factura_nueva(fa_libro *b, int serie, const char *fecha, int cliente)
{
	fa_factura *f;

	if (serie < 0 || serie >= b->ns)
		return -1;
	f = realloc(b->f, (size_t)(b->nf + 1) * sizeof *f);
	if (!f)
		return -1;
	b->f = f;
	f = &b->f[b->nf];
	memset(f, 0, sizeof *f);
	/* (auditoría 06/12/2026) en borrador: sin número (se lo pone fa_emite) */
	f->serie = serie;
	CP(f->fecha, fecha);
	f->irpf = b->e.irpf;
	CP(f->pago, b->e.pago);
	fa_factura_cliente(b, f, cliente);
	return b->nf++;
}

int fa_emite(fa_libro *b, int i, const char *hoy, const char **por)
{
	static char m[400];
	fa_factura *f;
	char iso[11], a[16], c[16];
	int u, n;

	*por = m;
	/* (auditoría 06/12/2026) la fecha de expedición es la de hoy: la de la
	 * operación, si la hay, no puede ser posterior */
	if (!hoy || fa_fecha_lee(hoy, iso) || !iguales(iso, hoy)) {
		snprintf(m, sizeof m, "la fecha de hoy del equipo no vale: póngalo en hora");
		return -1;
	}

	*por = m;
	if (i < 0 || i >= b->nf) {
		snprintf(m, sizeof m, "no hay esa factura");
		return -1;
	}
	f = &b->f[i];
	if (f->emitida) {
		snprintf(m, sizeof m, "la factura %s ya está emitida", f->numero);
		return -1;
	}
	if (f->serie < 0 || f->serie >= b->ns) {
		snprintf(m, sizeof m, "el borrador no tiene serie");
		return -1;
	}
	if (f->operacion[0] && (fa_fecha_lee(f->operacion, iso) || !iguales(iso, f->operacion))) {
		snprintf(m, sizeof m, "la fecha de la operación no vale: escríbala como 22/11/2026, o déjela vacía");
		return -1;
	}
	if (f->operacion[0] && strcmp(f->operacion, hoy) > 0) {
		fa_fecha_txt(f->operacion, a, sizeof a);
		fa_fecha_txt(hoy, c, sizeof c);
		snprintf(m, sizeof m, "la fecha de la operación, %s, es posterior a hoy (%s): no puede ser posterior a la fecha de la factura", a, c);
		return -1;
	}
	{
		fa_totales tt;

		fa_totales_de(f, &tt);
		if (tt.mal & 2) {
			snprintf(m, sizeof m, "el borrador tiene más de %d tipos de IVA distintos: así las cuotas no salen bien; repártalo en dos facturas", FA_TRAMOS);
			return -1;
		}
		if (tt.mal) {
			snprintf(m, sizeof m, "el borrador tiene una línea con una cantidad, un precio, un descuento o un IVA fuera de lo que se puede facturar: revíselo");
			return -1;
		}
	}
	if (!f->nl) {
		snprintf(m, sizeof m, "el borrador no tiene líneas: añada lo que se factura antes de emitirlo");
		return -1;
	}
	if (b->s[f->serie].rectificativa && !f->rectifica[0]) {
		snprintf(m, sizeof m, "es de la serie de rectificativas «%s», pero no dice qué factura rectifica: hágala con «Rectificar» desde la factura que se corrige", b->s[f->serie].prefijo);
		return -1;
	}
	if (f->rectifica[0]) {
		int o = fa_factura_num(b, f->rectifica);

		if (!b->s[f->serie].rectificativa) {
			snprintf(m, sizeof m, "una rectificativa tiene que ir en una serie de rectificativas, y «%s» no lo es", b->s[f->serie].prefijo);
			return -1;
		}
		if (o < 0) {
			snprintf(m, sizeof m, "la factura que rectifica, %s, no está emitida en el libro", f->rectifica);
			return -1;
		}
		if (!f->motivo[0]) {
			snprintf(m, sizeof m, "falta el motivo de la rectificación (lo pide la ley)");
			return -1;
		}
		if (strcmp(hoy, b->f[o].fecha) < 0) {
			fa_fecha_txt(hoy, a, sizeof a);
			fa_fecha_txt(b->f[o].fecha, c, sizeof c);
			snprintf(m, sizeof m, "hoy, según el reloj del equipo, es %s, antes que la factura que rectifica (%s, del %s): ¿el reloj va atrasado? Póngalo en hora y vuelva a emitirla", a, f->rectifica, c);
			return -1;
		}
	}
	/* correlativa también en las fechas: hoy, no antes que la última emitida
	 * (solo pasa con el reloj del equipo atrasado) */
	u = fa_ultima_emitida(b, f->serie);
	if (u >= 0 && strcmp(hoy, b->f[u].fecha) < 0) {
		fa_fecha_txt(hoy, a, sizeof a);
		fa_fecha_txt(b->f[u].fecha, c, sizeof c);
		snprintf(m, sizeof m, "hoy, según el reloj del equipo, es %s, y la última factura emitida de la serie (%s) es del %s; las facturas tienen que ir en orden de fecha. ¿El reloj va atrasado? Póngalo en hora y vuelva a emitirla", a, b->f[u].numero, c);
		return -1;
	}
	/* (las gamas de antes) en la serie de las facturas de antes no entra ninguna nueva */
	if (b->s[f->serie].historica) {
		snprintf(m, sizeof m, "la serie «%s» es la de las facturas de antes (las de Hispa-386, con su número de entonces): no admite facturas nuevas; elija otra serie", b->s[f->serie].nombre);
		return -1;
	}
	n = fa_siguiente(b, f->serie);
	if (n < 0) {
		snprintf(m, sizeof m, "la serie «%s» ha llegado a su último número (999.999.999): elija otra serie", b->s[f->serie].nombre);
		return -1;
	}
	{
		char d[64];

		fa_numero_de(b, f->serie, n, d, sizeof d);
		if (largo(d) >= sizeof f->numero || fa_factura_num(b, d) >= 0) {
			snprintf(m, sizeof m, "el número %s ya lo tiene otra factura del libro", d);
			return -1;
		}
		CP(f->numero, d);
	}
	f->num = n;
	CP(f->fecha, hoy);
	/* (la de la operación, si es la misma, no hace falta) */
	if (iguales(f->operacion, f->fecha))
		f->operacion[0] = 0;
	f->emitida = 1;
	*por = NULL;
	return 0;
}

int fa_rectificativa(fa_libro *b, int i, const char *fecha, const char *motivo)
{
	int s, k, r;
	fa_factura *o, *f;
	char p[24];

	/* (auditoría 06/12/2026) solo de una emitida */
	if (i < 0 || i >= b->nf || !b->f[i].emitida)
		return -1;
	/* la serie: «R» + la de la original, si la hay y es de rectificativas;
	 * si no, la primera de rectificativas; si no hay, se hace «R» + la de
	 * la original */
	snprintf(p, sizeof p, "R%s", b->s[b->f[i].serie].prefijo);
	s = serie_de(b, p);
	if (s < 0 || !b->s[s].rectificativa)
		for (s = 0; s < b->ns && !b->s[s].rectificativa; s++)
			;
	if (s == b->ns) {
		if (b->ns >= FA_SERIES || serie_de(b, p) >= 0)
			return -1;
		s = b->ns++;
		memset(&b->s[s], 0, sizeof b->s[s]);
		CP(b->s[s].prefijo, p);
		/* (el nombre: «Rectificativas» + el prefijo de la original, que es
		 * p sin la «R»: sin leer y escribir en b a la vez) */
		snprintf(b->s[s].nombre, sizeof b->s[s].nombre, "Rectificativas %s", p + 1);
		b->s[s].rectificativa = 1;
	}
	r = fa_factura_nueva(b, s, fecha, b->f[i].cliente);
	if (r < 0)
		return -1;
	o = &b->f[i];
	f = &b->f[r];
	/* los datos del cliente, los de la original (es a quien se rectifica) */
	CP(f->c_nombre, o->c_nombre);
	CP(f->c_nif, o->c_nif);
	CP(f->c_direccion, o->c_direccion);
	CP(f->c_poblacion, o->c_poblacion);
	f->recargo = o->recargo;
	f->irpf = o->irpf;
	/* (revisión 10/12/2026) y los precios con el IVA dentro, si la original
	 * los llevaba (una de Hispa-386): si no, la de 121,00 se rectificaba con
	 * −146,41 (el IVA otra vez encima) */
	f->iva_incluido = o->iva_incluido;
	CP(f->pago, o->pago);
	CP(f->rectifica, o->numero);
	CP(f->motivo, motivo ? motivo : "");
	f->l = malloc((size_t)(o->nl ? o->nl : 1) * sizeof *f->l);
	if (!f->l)
		return r;
	for (k = 0; k < o->nl; k++) {
		f->l[k] = o->l[k];
		f->l[k].cant = -o->l[k].cant;
	}
	f->nl = o->nl;
	return r;
}

int fa_factura_quita(fa_libro *b, int i)
{
	/* (auditoría 06/12/2026) solo un borrador: una emitida, nunca */
	if (i < 0 || i >= b->nf || b->f[i].emitida)
		return -1;
	free(b->f[i].l);
	memmove(&b->f[i], &b->f[i + 1], (size_t)(b->nf - i - 1) * sizeof *b->f);
	b->nf--;
	return 0;
}

static int cmp_num(const void *a, const void *b)
{
	const fa_factura *x = *(fa_factura *const *)a, *y = *(fa_factura *const *)b;

	return x->num - y->num;
}

int fa_comprueba(const fa_libro *b, char *d, u32 cabe)
{
	int s, i, n, mal = 0;
	const fa_factura **v = malloc((size_t)(b->nf ? b->nf : 1) * sizeof *v);

	d[0] = 0;
	if (!v)
		return -1;
	for (s = 0; s < b->ns; s++) {
		if (b->s[s].historica)
			continue;	/* (las de antes: con su número de entonces, sin orden que pedirles) */
		/* (auditoría 06/12/2026) solo las emitidas: los borradores no tienen número */
		for (n = i = 0; i < b->nf; i++)
			if (b->f[i].emitida && b->f[i].serie == s)
				v[n++] = &b->f[i];
		qsort(v, (size_t)n, sizeof *v, cmp_num);
		for (i = 0; i < n; i++) {
			char t[200];

			t[0] = 0;
			/* (revisión 10/12/2026: en 64 bits, por si es 2147483647) */
			if (v[i]->num != i + 1 && (i == 0 || (long long)v[i]->num != (long long)v[i - 1]->num + 1))
				snprintf(t, sizeof t, "Serie «%s»: falta el número %lld (hay un hueco antes de %s). ", b->s[s].prefijo, i ? (long long)v[i - 1]->num + 1 : 1LL, v[i]->numero);
			else if (i && v[i]->num == v[i - 1]->num)
				snprintf(t, sizeof t, "Serie «%s»: el número %s está repetido. ", b->s[s].prefijo, v[i]->numero);
			else if (i && strcmp(v[i]->fecha, v[i - 1]->fecha) < 0)
				snprintf(t, sizeof t, "Serie «%s»: %s tiene fecha anterior a %s. ", b->s[s].prefijo, v[i]->numero, v[i - 1]->numero);
			if (t[0]) {
				mal++;
				anade(d, t, cabe);
			}
		}
	}
	free(v);
	return mal;
}

/* ---- las cuentas ---- */
/* a × b × c / den, redondeado al más cercano (los medios, hacia fuera),
 * exacto: el producto no cabe en 64 bits (cantidad en milésimas × precio en
 * céntimos × el descuento), y en 32 bits no hay __int128 (Hispa-Pentium):
 * se hace con trozos de 32 bits (160 en total). «c» y «den», de 1 a 2^30 */
fa_cent fa_muldiv(long long a, long long b, long long c, long long den)
{
	unsigned long long ua = a < 0 ? -(unsigned long long)a : (unsigned long long)a;
	unsigned long long ub = b < 0 ? -(unsigned long long)b : (unsigned long long)b;
	unsigned long long uc = c < 0 ? -(unsigned long long)c : (unsigned long long)c;
	unsigned long long ud = den < 0 ? -(unsigned long long)den : (unsigned long long)den;
	int neg = ((a < 0) != (b < 0)) != ((c < 0) != (den < 0));
	unsigned int n[6] = { 0 }, x[2] = { (unsigned int)ua, (unsigned int)(ua >> 32) }, y[2] = { (unsigned int)ub, (unsigned int)(ub >> 32) };
	unsigned long long t, r, q;
	int i, k;

	if (!ud || uc > 0x40000000u || ud > 0x40000000u)
		return 0;
	/* n = ua × ub (128 bits) */
	for (i = 0; i < 2; i++) {
		t = 0;
		for (k = 0; k < 2; k++) {
			t += (unsigned long long)x[i] * y[k] + n[i + k];
			n[i + k] = (unsigned int)t;
			t >>= 32;
		}
		n[i + 2] = (unsigned int)t;
	}
	/* n = n × uc × 2 + ud (el redondeo: (2 n + d) / (2 d)) */
	t = 0;
	for (i = 0; i < 6; i++) {
		t += (unsigned long long)n[i] * (uc * 2);
		n[i] = (unsigned int)t;
		t >>= 32;
	}
	t = ud;
	for (i = 0; i < 6 && t; i++) {
		t += n[i];
		n[i] = (unsigned int)t;
		t >>= 32;
	}
	/* n = n / (2 ud) */
	r = 0;
	for (i = 5; i >= 0; i--) {
		t = (r << 32) | n[i];
		n[i] = (unsigned int)(t / (ud * 2));
		r = t % (ud * 2);
	}
	q = ((unsigned long long)n[1] << 32) | n[0];
	return (fa_cent)(neg ? -(long long)q : (long long)q);
}

int fa_linea_cabe(const fa_linea *l)
{
	return l->cant >= -FA_CANT_MAX && l->cant <= FA_CANT_MAX
	       && l->precio >= -FA_PRECIO_MAX && l->precio <= FA_PRECIO_MAX
	       && l->dto >= 0 && l->dto <= 10000 && l->iva >= 0 && l->iva <= 10000;
}

fa_cent fa_linea_importe(const fa_linea *l)
{
	/* cantidad (milésimas) × precio (céntimos) × (100 % − descuento) */
	/* (auditoría 06/12/2026) fuera de los topes (de un .FAC de fuera o
	 * escrito así), 0: el producto podía salirse incluso de 128 bits */
	if (!fa_linea_cabe(l))
		return 0;
	return fa_muldiv(l->cant, l->precio, 10000 - l->dto, 1000 * 10000);
}

int fa_recargo_de(int iva)
{
	switch (iva) {
	case 2100: return 520;
	case 1000: return 140;
	case 500: return 62;
	case 400: return 50;
	}
	return 0;
}

void fa_totales_de(const fa_factura *f, fa_totales *t)
{
	int k, j, irpf = f->irpf;

	memset(t, 0, sizeof *t);
	/* (revisión 10/12/2026) la retención, de 0 a 100 % (lo que deja poner
	 * Facturas): con la de un .FAC ajeno («irpf=21474836.47») las cuentas se
	 * salían de 64 bits; fuera de eso, sin retención y la factura «mal» */
	if (irpf < 0 || irpf > 10000) {
		irpf = 0;
		t->mal |= 1;
	}
	for (k = 0; k < f->nl; k++) {
		const fa_linea *l = &f->l[k];
		fa_cent im = fa_linea_importe(l);

		if (!fa_linea_cabe(l))
			t->mal |= 1;
		for (j = 0; j < t->nt && t->t[j].iva != l->iva; j++)
			;
		if (j == t->nt) {
			if (t->nt == FA_TRAMOS) {
				j = FA_TRAMOS - 1;
				t->mal |= 2;
			}
			else {
				t->t[j].iva = l->iva;
				t->t[j].rrec = f->recargo ? fa_recargo_de(l->iva) : 0;
				t->nt++;
			}
		}
		if ((t->base > 0 && im > FA_BASE_MAX - t->base) || (t->base < 0 && im < -FA_BASE_MAX - t->base)) {
			t->mal |= 1;	/* (no se suma: la base no pasa del tope) */
			continue;
		}
		t->t[j].base += im;
		t->base += im;
	}
	/* (los tramos, del tipo más alto al más bajo) */
	for (k = 1; k < t->nt; k++)
		for (j = k; j > 0 && t->t[j].iva > t->t[j - 1].iva; j--) {
			fa_tramo x = t->t[j];

			t->t[j] = t->t[j - 1];
			t->t[j - 1] = x;
		}
	/* (las gamas de antes) los precios con el IVA dentro: lo sumado de cada
	 * tipo es lo que se paga; su base, eso entre (1 + tipo), y la cuota, lo
	 * que falta (las cuentas de Facturas de Hispa-386, al céntimo) */
	if (f->iva_incluido) {
		t->base = 0;
		for (j = 0; j < t->nt; j++) {
			fa_cent con = t->t[j].base;

			t->t[j].base = fa_muldiv(con, 10000, 1, 10000 + t->t[j].iva);
			t->t[j].cuota = con - t->t[j].base;
			t->t[j].recargo = fa_muldiv(t->t[j].base, t->t[j].rrec, 1, 10000);
			t->base += t->t[j].base;
			t->iva += t->t[j].cuota;
			t->recargo += t->t[j].recargo;
		}
		t->irpf = fa_muldiv(t->base, irpf, 1, 10000);
		t->total = t->base + t->iva + t->recargo - t->irpf;
		return;
	}
	for (j = 0; j < t->nt; j++) {
		t->t[j].cuota = fa_muldiv(t->t[j].base, t->t[j].iva, 1, 10000);
		t->t[j].recargo = fa_muldiv(t->t[j].base, t->t[j].rrec, 1, 10000);
		t->iva += t->t[j].cuota;
		t->recargo += t->t[j].recargo;
	}
	t->irpf = fa_muldiv(t->base, irpf, 1, 10000);
	t->total = t->base + t->iva + t->recargo - t->irpf;
}

void fa_importe(fa_cent c, char *d, u32 cabe, int miles)
{
	char e[32], o[48];
	long long a = c < 0 ? -c : c;
	int n, i, k = 0;

	snprintf(e, sizeof e, "%lld", a / 100);
	n = (int)strlen(e);
	if (c < 0)
		o[k++] = '-';
	for (i = 0; i < n; i++) {
		if (miles && i && (n - i) % 3 == 0)
			o[k++] = '.';
		o[k++] = e[i];
	}
	snprintf(o + k, sizeof o - k, ",%02lld", a % 100);
	copia(d, o, cabe);
}

void fa_pct(int c, char *d, u32 cabe)
{
	char t[32], *p;

	dec_pon(t, sizeof t, c, 2);
	p = strchr(t, '.');
	if (p)
		*p = ',';
	copia(d, t, cabe);
}

void fa_cant(long long m, char *d, u32 cabe)
{
	char t[40], *p;

	dec_pon(t, sizeof t, m, 3);
	p = strchr(t, '.');
	if (p)
		*p = ',';
	copia(d, t, cabe);
}

/* lo escrito por el usuario, a la española: sin «€», «%» ni espacios; con
 * coma decimal y los puntos de los millares; o con punto decimal si no hay
 * coma y lo de detrás del punto no son tres cifras */
static int lee_es(const char *s, int dec, long long *v)
{
	char t[64];
	u32 k = 0;
	const char *p, *pt = NULL;
	int coma = strchr(s, ',') != NULL;

	for (p = s; *p; p++)
		if (*p == '.')
			pt = p;
	for (p = s; *p && k + 1 < sizeof t; p++) {
		unsigned char c = (unsigned char)*p;

		if (c == ' ' || c == '%')
			continue;
		if (c == 0xE2 && (u8)p[1] == 0x82 && (u8)p[2] == 0xAC) {	/* € */
			p += 2;
			continue;
		}
		if (c == '.') {
			if (!coma && p == pt) {
				int n = 0;
				const char *q;

				for (q = p + 1; *q >= '0' && *q <= '9'; q++)
					n++;
				if (n != 3 || strchr(s, '.') != pt) {
					t[k++] = ',';
					continue;
				}
			}
			continue;	/* los millares */
		}
		t[k++] = (char)c;
	}
	t[k] = 0;
	return dec_lee(t, dec, ',', v);
}

int fa_lee_importe(const char *s, fa_cent *c)
{
	return lee_es(s, 2, c);
}

int fa_lee_pct(const char *s, int *c)
{
	long long v;

	if (lee_es(s, 2, &v) || v < -1000000 || v > 1000000)
		return -1;
	*c = (int)v;
	return 0;
}

int fa_lee_cant(const char *s, long long *m)
{
	return lee_es(s, 3, m);
}

static int dias_mes(int a, int m)
{
	static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	return m == 2 && ((a % 4 == 0 && a % 100) || a % 400 == 0) ? 29 : d[m - 1];
}

int fa_fecha_lee(const char *s, char *iso)
{
	int d = 0, m = 0, a = 0;

	if (sscanf(s, "%d-%d-%d", &a, &m, &d) == 3 && a > 999)
		;
	else if (sscanf(s, "%d/%d/%d", &d, &m, &a) != 3)
		return -1;
	if (a < 100)
		a += 2000;
	if (a < 1900 || a > 2999 || m < 1 || m > 12 || d < 1 || d > dias_mes(a, m))
		return -1;
	{
		char t[32];

		snprintf(t, sizeof t, "%04d-%02d-%02d", a, m, d);
		copia(iso, t, 11);
	}
	return 0;
}

void fa_fecha_txt(const char *iso, char *d, u32 cabe)
{
	if (largo(iso) == 10)
		snprintf(d, cabe, "%.2s/%.2s/%.4s", iso + 8, iso + 5, iso);
	else
		copia(d, iso, cabe);
}

/* ---- el NIF ---- */
int fa_nif_valido(const char *nif, const char **por)
{
	static const char letras[] = "TRWAGMYFPDXBNJZSQVHLCKE";
	char t[24];
	u32 k = 0;
	const char *p;
	int i;

	for (p = nif; *p && k + 1 < sizeof t; p++)
		if (*p != ' ' && *p != '-' && *p != '.')
			t[k++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
	t[k] = 0;
	p = t;
	if (k == 11 && p[0] == 'E' && p[1] == 'S') {
		p += 2;
		k -= 2;
	}
	if (k != 9) {
		*por = "tiene que tener 9 letras y cifras (como 12345678Z, X1234567L o B12345674)";
		return -1;
	}
	if ((p[0] >= '0' && p[0] <= '9') || p[0] == 'X' || p[0] == 'Y' || p[0] == 'Z' || p[0] == 'K' || p[0] == 'L' || p[0] == 'M') {
		long n = 0;

		for (i = (p[0] >= '0' && p[0] <= '9') ? 0 : 1; i < 8; i++) {
			if (p[i] < '0' || p[i] > '9') {
				*por = "las cifras del DNI o del NIE no están bien";
				return -1;
			}
			n = n * 10 + (p[i] - '0');
		}
		if (p[0] == 'Y')
			n += 10000000;
		else if (p[0] == 'Z')
			n += 20000000;
		if (p[8] != letras[n % 23]) {
			*por = "la letra no cuadra con las cifras";
			return -1;
		}
		return 0;
	}
	if (strchr("ABCDEFGHJNPQRSUVW", p[0])) {
		int suma = 0, c;
		char dig, let;

		for (i = 1; i < 8; i++) {
			int d = p[i] - '0';

			if (d < 0 || d > 9) {
				*por = "las cifras del CIF no están bien";
				return -1;
			}
			if (i % 2) {
				d *= 2;
				suma += d / 10 + d % 10;
			} else
				suma += d;
		}
		c = (10 - suma % 10) % 10;
		dig = (char)('0' + c);
		let = "JABCDEFGHI"[c];
		if (strchr("PQRSNW", p[0]) ? p[8] == let : strchr("ABEH", p[0]) ? p[8] == dig : (p[8] == dig || p[8] == let))
			return 0;
		*por = "el carácter de control del CIF no cuadra";
		return -1;
	}
	*por = "no empieza como un DNI, un NIE ni un CIF";
	return -1;
}

/* ---- el CSV ---- */
void fa_csv_campo(bufer *b, const char *s)
{
	/* (auditoría 06/12/2026) textos (número, nombre, NIF): lo que empieza por
	 * = + - @, tabulador o retorno, con un apóstrofo delante (si no, la hoja
	 * de cálculo de la gestoría lo ejecuta como fórmula); y el retorno, entre
	 * comillas */
	if (s[0] && strchr("=+-@\t\r", s[0]))
		buf_c(b, '\'');
	if (strpbrk(s, ";\"\n\r")) {
		buf_c(b, '"');
		for (; *s; s++) {
			if (*s == '"')
				buf_c(b, '"');
			buf_c(b, (u8)*s);
		}
		buf_c(b, '"');
	} else
		buf_txt(b, s);
}

static int cmp_fecha(const void *a, const void *b)
{
	const fa_factura *x = *(fa_factura *const *)a, *y = *(fa_factura *const *)b;
	int c = strcmp(x->fecha, y->fecha);

	return c ? c : strcmp(x->numero, y->numero);
}

u32 fa_csv(const fa_libro *b, int ano, char **t)
{
	bufer o = { 0 };
	const fa_factura **v = malloc((size_t)(b->nf ? b->nf : 1) * sizeof *v);
	int i, n = 0;

	*t = NULL;
	if (!v)
		return 0;
	/* (auditoría 06/12/2026) solo las emitidas: un borrador no es una factura */
	for (i = 0; i < b->nf; i++)
		if (b->f[i].emitida && (!ano || atoi(b->f[i].fecha) == ano))
			v[n++] = &b->f[i];
	qsort(v, (size_t)n, sizeof *v, cmp_fecha);
	/* (06/12/2026, decisión de Claude 2) la fecha de la operación, detrás de
	 * la de expedición: vacía si es la misma (el libro registro la pide
	 * cuando es otra) */
	buf_txt(&o, "Fecha;Fecha de la operación;Número;Rectifica a;Cliente;NIF;Base imponible;Cuota de IVA;Recargo de equivalencia;Retención de IRPF;Total;Estado\n");
	for (i = 0; i < n; i++) {
		const fa_factura *f = v[i];
		fa_totales tt;
		char a[48];

		fa_totales_de(f, &tt);
		/* (revisión 10/12/2026) las fechas y el cobro también con
		 * fa_csv_campo: vienen del .FAC tal cual («fecha==1+1») */
		fa_fecha_txt(f->fecha, a, sizeof a);
		fa_csv_campo(&o, a);
		buf_c(&o, ';');
		if (f->operacion[0] && strcmp(f->operacion, f->fecha)) {
			fa_fecha_txt(f->operacion, a, sizeof a);
			fa_csv_campo(&o, a);
		}
		buf_c(&o, ';');
		fa_csv_campo(&o, f->numero);
		buf_c(&o, ';');
		fa_csv_campo(&o, f->rectifica);
		buf_c(&o, ';');
		fa_csv_campo(&o, f->c_nombre);
		buf_c(&o, ';');
		fa_csv_campo(&o, f->c_nif);
		fa_importe(tt.base, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.iva, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.recargo, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.irpf, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.total, a, sizeof a, 0);
		buf_fmt(&o, ";%s;", a);
		if (f->cobrada) {
			char c[16], e[40];

			fa_fecha_txt(f->cobro, c, sizeof c);
			snprintf(e, sizeof e, "Cobrada %s", c);
			fa_csv_campo(&o, e);
			buf_c(&o, '\n');
		} else
			buf_txt(&o, "Pendiente\n");
	}
	free(v);
	buf_c(&o, 0);
	if (o.mal) {
		buf_suelta(&o);
		return 0;
	}
	{
		u32 n = o.n;

		*t = malloc(n);
		if (*t)
			memcpy(*t, o.d, n);
		buf_suelta(&o);
		return *t ? n - 1 : 0;
	}
}
