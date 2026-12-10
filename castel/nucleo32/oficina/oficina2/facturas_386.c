/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * facturas_386.c - Facturas: el archivo de Facturas de Hispa-386 y Hispa-486
 * (FACTURAS.DAT: programas/facturas.asm) leído en un libro de hoy
 * (facturas.h): cada gama abre lo de las anteriores (comun/retro.h). El
 * mismo fuente para Facturas 2 de Hispa-Pentium y para la Oficina 64.
 *
 * SON FACTURAS: NADA SE PIERDE NI SE RENUMERA. Cada factura emitida conserva
 * su número tal cual, su fecha, su cliente, sus líneas y sus importes al
 * céntimo (se comprueban uno a uno contra las cuentas del programa de
 * entonces, que van aquí copiadas a la letra: cuentas_386).
 *
 * EL ARCHIVO de entonces (los números, con el octeto bajo delante):
 *   cabecera (256): «HFAC», dd versión (1 o 2), dd cuántas facturas, 4 a
 *   cero, y mis datos: nombre (40), NIF (16), dirección (56), código postal
 *   y población (56) y el pie (56);
 *   cada factura (720 octetos en la versión 1, 780 en la 2): db tipo (0
 *   emitida, 1 recibida), db pagada, db cuántas líneas (hasta 12), db «los
 *   precios llevan el IVA incluido», dd IVA y dd retención (centésimas de
 *   %), dd fecha (aaaammdd), el número (16), el cliente o el proveedor (40),
 *   su NIF (16) y su dirección (56), y doce líneas de 48: el concepto (36),
 *   dd cantidad (milésimas) y dd precio (céntimos); y en la versión 2: db
 *   estado (0 borrador, 1 emitida), db rectificativa, db «repetida (v1)», dd
 *   fecha de la operación, el número de la que rectifica (16) y el motivo (36).
 *   Los textos, en la página 437.
 * CÓMO SE PASA:
 *   - las emitidas con número de serie («2026-001», «R2026-001»: prefijo y
 *     cifras) van a una serie con ese prefijo y ESAS cifras (fa_serie.cifras:
 *     la siguiente será «2026-004», no «2026-0004»);
 *   - las que llevan un número puesto a mano (los archivos de la versión 1),
 *     repetido o sin cifras al final, van a una serie HISTÓRICA
 *     (fa_serie.historica): se conservan con su número de entonces y esa
 *     serie no admite facturas nuevas;
 *   - los borradores (sin número) siguen de borradores, en la serie del año;
 *   - las recibidas (los gastos) van a las recibidas del libro (fa_libro.r);
 *   - el IVA de la factura pasa a cada una de sus líneas; «los precios
 *     llevan el IVA incluido», a fa_factura.iva_incluido; la retención, al
 *     IRPF; «pagada», a cobrada (sin fecha de cobro: no la había);
 *   - de los clientes de las emitidas se hace la lista de clientes.
 * Se lee sin fiarse: con topes, y un archivo cortado o que no cuadra no se
 * abre (y se dice por qué). El FACTURAS.DAT no se toca nunca: solo se lee. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "facturas.h"
#include "retro.h"

#define V_CAB 256
#define V_TAM1 720
#define V_TAM2 780
#define V_LIN 12
#define V_MAX 100000		/* (el programa de entonces: 200) */
#define V_IMP_MAX 99999999	/* el importe más alto de una línea: 999.999,99 */
#define V_PCT_MAX 5000

#define CP(d, s) copia(d, s, sizeof(d))

int fa_es_386(const u8 *d, u32 n)
{
	return retro_clase(d, n) == RETRO_FAC386;
}

/* un texto de entonces (437, de «cabe» octetos, acabado en 0) */
static void txt(const u8 *s, u32 cabe, char *d, u32 cabe_d)
{
	u32 l = 0;

	while (l < cabe && s[l])
		l++;
	retro_a_utf8(s, l, 437, d, cabe_d);
	while (d[0] && d[strlen(d) - 1] == ' ')
		d[strlen(d) - 1] = 0;
}

static void fecha_de(u32 v, char *iso, u32 cabe)
{
	u32 a = v / 10000, m = v / 100 % 100, d = v % 100;

	char t[16];

	if (!v || a < 1 || a > 9999 || m < 1 || m > 12 || d < 1 || d > 31) {
		iso[0] = 0;
		return;
	}
	snprintf(iso, cabe, "%04u-%02u-%02u", (unsigned)a, (unsigned)m, (unsigned)d);
	/* (revisión 10/12/2026) y que sea un día de verdad: un 31 de febrero
	 * pasaba y el .FAC convertido luego no se abría («una fecha de la
	 * operación que no vale»). La misma regla que al leer el .FAC */
	if (fa_fecha_lee(iso, t) || strcmp(t, iso))
		iso[0] = 0;
}

/* ---- las cuentas de Facturas de Hispa-386, a la letra (facturas.asm:
 * importe_linea, por_ciento, quita_iva y totales): enteros, y el medio
 * céntimo lejos del cero ---- */
static long long redondea(long long num, long long den)
{
	int neg = num < 0;
	long long r;

	if (neg)
		num = -num;
	r = (num + den / 2) / den;
	return neg ? -r : r;
}

static void cuentas_386(const u8 *f, long long *base, long long *iva, long long *ret, long long *total)
{
	long long suma = 0, pct_iva = retro_32(f + 4), pct_ret = retro_32(f + 8);
	int k, nl = f[2] > V_LIN ? V_LIN : f[2];

	if (pct_iva > V_PCT_MAX)
		pct_iva = 0;
	if (pct_ret > V_PCT_MAX)
		pct_ret = 0;
	for (k = 0; k < nl; k++) {
		const u8 *l = f + 144 + k * 48;
		long long im = redondea((long long)(i32)retro_32(l + 36) * (i32)retro_32(l + 40), 1000);

		/* (la línea que se sale de 999.999,99 valía 0) */
		if (im > V_IMP_MAX || im < -(long long)V_IMP_MAX)
			im = 0;
		suma += im;
	}
	if (f[3] & 1) {
		*base = redondea(suma * 10000, 10000 + pct_iva);
		*iva = suma - *base;
	} else {
		*base = suma;
		*iva = redondea(suma * pct_iva, 10000);
	}
	*ret = redondea(*base * pct_ret, 10000);
	*total = *base + *iva - *ret;
}

/* lo de la factura de entonces que es igual en las emitidas y las recibidas */
static int comun(fa_factura *g, const u8 *f)
{
	int k, nl = f[2] > V_LIN ? V_LIN : f[2];
	u32 iva = retro_32(f + 4), ret = retro_32(f + 8);

	if (iva > V_PCT_MAX)
		iva = 0;
	if (ret > V_PCT_MAX)
		ret = 0;
	fecha_de(retro_32(f + 12), g->fecha, sizeof g->fecha);
	txt(f + 32, 40, g->c_nombre, sizeof g->c_nombre);
	txt(f + 72, 16, g->c_nif, sizeof g->c_nif);
	txt(f + 88, 56, g->c_direccion, sizeof g->c_direccion);
	g->irpf = (int)ret;
	g->cobrada = f[1] != 0;
	g->iva_incluido = f[3] & 1;
	if (nl) {
		g->l = calloc((size_t)nl, sizeof *g->l);
		if (!g->l)
			return -1;
	}
	for (k = 0; k < nl; k++) {
		const u8 *l = f + 144 + k * 48;

		txt(l, 36, g->l[k].desc, sizeof g->l[k].desc);
		g->l[k].cant = (i32)retro_32(l + 36);
		g->l[k].precio = (i32)retro_32(l + 40);
		g->l[k].iva = (int)iva;
	}
	g->nl = nl;
	return 0;
}

/* ¿salen las mismas cuentas con el libro de hoy? Si no (una línea de más de
 * 999.999,99, que entonces valía 0), se apuntan las de entonces en la nota */
static int comprueba(fa_factura *g, const u8 *f)
{
	long long base, iva, ret, total;
	fa_totales t;

	cuentas_386(f, &base, &iva, &ret, &total);
	fa_totales_de(g, &t);
	if (t.base == base && t.iva == iva && t.irpf == ret && t.total == total && !t.recargo && !t.mal)
		return 0;
	{
		char a[40], b2[40], c[40], d[40];

		fa_importe(base, a, sizeof a, 1);
		fa_importe(iva, b2, sizeof b2, 1);
		fa_importe(ret, c, sizeof c, 1);
		fa_importe(total, d, sizeof d, 1);
		fmt(g->nota, sizeof g->nota, "Importes en Facturas de Hispa-386: base %s, IVA %s, retención %s, total %s (una línea pasaba de 999.999,99 y allí contaba 0).", a, b2, c, d);
	}
	return 1;
}

typedef struct {
	char prefijo[24];
	int cifras, rect, n, mal;
} grupo;

/* el número «2026-001»: su prefijo, sus cifras y su valor; 0 si no acaba en cifras */
static int parte(const char *num, char *pre, u32 cabe, int *cifras, long *valor)
{
	u32 l = (u32)strlen(num), k = l;

	while (k > 0 && num[k - 1] >= '0' && num[k - 1] <= '9')
		k--;
	if (k == l || l - k > 9 || k >= cabe)
		return 0;
	memcpy(pre, num, k);
	pre[k] = 0;
	*cifras = (int)(l - k);
	*valor = atol(num + k);
	return *valor >= 1;
}

static int digitos(long v)
{
	int n = 1;

	while (v >= 10) {
		v /= 10;
		n++;
	}
	return n;
}

static int serie_de(const fa_libro *b, const char *pre)
{
	int i;

	for (i = 0; i < b->ns; i++)
		if (!b->s[i].historica && iguales(b->s[i].prefijo, pre))
			return i;
	return -1;
}

static int serie_mas(fa_libro *b, const char *pre, const char *nombre, int rect, int cifras, int historica)
{
	fa_serie *s;

	if (b->ns >= FA_SERIES)
		return -1;
	s = &b->s[b->ns];
	memset(s, 0, sizeof *s);
	CP(s->prefijo, pre);
	CP(s->nombre, nombre);
	s->rectificativa = rect;
	s->cifras = cifras == 4 ? 0 : cifras;
	s->historica = historica;
	return b->ns++;
}

static int ano_de(const char *pre)
{
	const char *p = pre[0] == 'R' ? pre + 1 : pre;

	if (strlen(p) == 5 && p[4] == '-' && atoi(p) >= 1900 && atoi(p) <= 9999)
		return atoi(p);
	return 0;
}

int fa_lee_386(fa_libro *b, const u8 *d, u32 n, int ano, char *resumen, u32 cabe, const char **error)
{
	static char por[300];
	u32 ver, nf, tam, i;
	grupo *g = NULL;
	int ng = 0, k, historica = -1, s_ano = -1, s_rano = -1;
	int n_emi = 0, n_bor = 0, n_hist = 0, n_dif = 0;
	char pre[24];
	int cifras;
	long valor;

	memset(b, 0, sizeof *b);
	if (resumen && cabe)
		resumen[0] = 0;
	*error = por;
	if (!fa_es_386(d, n)) {
		CP(por, "no es el archivo de Facturas de Hispa-386 (FACTURAS.DAT)");
		return -1;
	}
	if (n < V_CAB) {
		CP(por, "el archivo de las facturas de Hispa-386 está cortado (no llega ni a su cabecera)");
		return -1;
	}
	ver = retro_32(d + 4);
	nf = retro_32(d + 8);
	if (ver > 2) {
		snprintf(por, sizeof por, "el archivo es de una versión más nueva (%u) de Facturas de Hispa-386 que la que se sabe leer: no se abre", (unsigned)ver);
		return -1;
	}
	tam = ver == 2 ? V_TAM2 : V_TAM1;
	if (nf > V_MAX || (u64)V_CAB + (u64)nf * tam > n) {
		snprintf(por, sizeof por, "el archivo de las facturas de Hispa-386 está cortado o estropeado: dice que tiene %u facturas y no le caben (no se abre: no se va a dar por buena una parte)", (unsigned)nf);
		return -1;
	}
	CP(por, "no hay memoria");
	txt(d + 16, 40, b->e.nombre, sizeof b->e.nombre);
	txt(d + 56, 16, b->e.nif, sizeof b->e.nif);
	txt(d + 72, 56, b->e.direccion, sizeof b->e.direccion);
	txt(d + 128, 56, b->e.poblacion, sizeof b->e.poblacion);
	txt(d + 184, 56, b->e.pie, sizeof b->e.pie);
	/* ---- las series: los números de las emitidas, por su prefijo ---- */
	if (nf) {
		g = calloc(nf, sizeof *g);
		if (!g)
			return -1;
	}
#define EMITIDA(f) (!((f)[0] & 1) && (ver < 2 || ((f)[tam - 60] & 1)))
#define RECT(f) (ver == 2 && !((f)[0] & 1) && ((f)[tam - 59] & 1))
#define REPE(f) (ver == 2 && ((f)[tam - 58] & 1))
	for (i = 0; i < nf; i++) {
		const u8 *f = d + V_CAB + i * tam;
		char num[64];

		if (!EMITIDA(f))
			continue;
		txt(f + 16, 16, num, sizeof num);
		if (REPE(f) || !parte(num, pre, sizeof pre, &cifras, &valor))
			continue;
		for (k = 0; k < ng && !iguales(g[k].prefijo, pre); k++)
			;
		if (k == ng) {
			CP(g[k].prefijo, pre);
			g[k].cifras = cifras;
			g[k].rect = RECT(f);
			ng++;
		}
		if (cifras < g[k].cifras)
			g[k].cifras = cifras;
		if (g[k].rect != RECT(f))
			g[k].mal = 1;
		g[k].n++;
	}
	/* cada grupo vale de serie si todos sus números son el prefijo y el
	 * valor con esas cifras, y no se repite ninguno */
	for (k = 0; k < ng; k++) {
		u32 j;

		for (i = 0; i < nf && !g[k].mal; i++) {
			const u8 *f = d + V_CAB + i * tam;
			char num[64], otro[64];
			long v2;
			int c2;

			if (!EMITIDA(f) || REPE(f))
				continue;
			txt(f + 16, 16, num, sizeof num);
			if (!parte(num, pre, sizeof pre, &cifras, &valor) || !iguales(pre, g[k].prefijo))
				continue;
			if (cifras != (digitos(valor) > g[k].cifras ? digitos(valor) : g[k].cifras))
				g[k].mal = 1;
			for (j = i + 1; j < nf && !g[k].mal; j++) {
				const u8 *f2 = d + V_CAB + j * tam;

				if (!EMITIDA(f2))
					continue;
				txt(f2 + 16, 16, otro, sizeof otro);
				if (parte(otro, pre, sizeof pre, &c2, &v2) && iguales(pre, g[k].prefijo) && v2 == valor)
					g[k].mal = 1;
			}
		}
	}
	for (k = 0; k < ng; k++) {
		char nombre[80];
		int a = ano_de(g[k].prefijo);

		/* (se dejan tres sitios: la de las de antes y las dos del año) */
		if (g[k].mal || b->ns >= FA_SERIES - 3) {
			g[k].mal = 1;
			continue;
		}
		if (a && g[k].rect)
			snprintf(nombre, sizeof nombre, "Rectificativas de %d", a);
		else if (a)
			snprintf(nombre, sizeof nombre, "Facturas de %d", a);
		else
			snprintf(nombre, sizeof nombre, "Serie «%s» (de Hispa-386)", g[k].prefijo);
		serie_mas(b, g[k].prefijo, nombre, g[k].rect, g[k].cifras, 0);
	}
	/* las del año, si no han salido ya (para los borradores y las nuevas) */
	snprintf(pre, sizeof pre, "%d-", ano);
	s_ano = serie_de(b, pre);
	if (s_ano >= 0 && b->s[s_ano].rectificativa)
		s_ano = -1;
	if (s_ano < 0) {
		char nombre[80];

		snprintf(nombre, sizeof nombre, "Facturas de %d", ano);
		if (serie_de(b, pre) >= 0)
			snprintf(pre, sizeof pre, "F%d-", ano);
		s_ano = serie_mas(b, pre, nombre, 0, 4, 0);
	}
	snprintf(pre, sizeof pre, "R%d-", ano);
	s_rano = serie_de(b, pre);
	if (s_rano >= 0 && !b->s[s_rano].rectificativa)
		s_rano = -1;
	if (s_rano < 0) {
		char nombre[80];

		snprintf(nombre, sizeof nombre, "Rectificativas de %d", ano);
		if (serie_de(b, pre) >= 0)
			snprintf(pre, sizeof pre, "RR%d-", ano);
		s_rano = serie_mas(b, pre, nombre, 1, 4, 0);
	}
	if (s_ano < 0 || s_rano < 0) {
		CP(por, "el archivo de Hispa-386 tiene demasiadas series de facturas");
		goto mal;
	}
	/* ---- las facturas, en su orden ---- */
	for (i = 0; i < nf; i++) {
		const u8 *f = d + V_CAB + i * tam;
		fa_factura *x;
		char num[64];

		txt(f + 16, 16, num, sizeof num);
		if (f[0] & 1) {
			/* una recibida */
			x = fa_recibida_nueva(b);
			if (!x || comun(x, f))
				goto mal;
			CP(x->numero, num);
			n_dif += comprueba(x, f);
			continue;
		}
		x = realloc(b->f, (size_t)(b->nf + 1) * sizeof *x);
		if (!x)
			goto mal;
		b->f = x;
		x = &b->f[b->nf++];
		memset(x, 0, sizeof *x);
		if (comun(x, f))
			goto mal;
		if (ver == 2) {
			char op[11];

			fecha_de(retro_32(f + V_TAM1 + 4), op, sizeof op);
			if (op[0] && x->fecha[0] && strcmp(op, x->fecha) < 0)
				CP(x->operacion, op);
			else if (op[0] && strcmp(op, x->fecha) > 0)
				snprintf(x->nota, sizeof x->nota, "Fecha de la operación en Facturas de Hispa-386: %.2s/%.2s/%.4s.", op + 8, op + 5, op);
			txt(f + V_TAM1 + 8, 16, x->rectifica, sizeof x->rectifica);
			txt(f + V_TAM1 + 24, 36, x->motivo, sizeof x->motivo);
			if (!RECT(f)) {
				x->rectifica[0] = 0;
				x->motivo[0] = 0;
			}
		}
		if (!EMITIDA(f)) {
			/* un borrador: sin número, en la serie del año */
			x->serie = RECT(f) ? s_rano : s_ano;
			n_bor++;
			n_dif += comprueba(x, f);
			continue;
		}
		x->emitida = 1;
		k = -1;
		if (!REPE(f) && parte(num, pre, sizeof pre, &cifras, &valor)) {
			for (k = 0; k < ng && !(iguales(g[k].prefijo, pre) && !g[k].mal); k++)
				;
			if (k == ng)
				k = -1;
		}
		if (k >= 0) {
			x->serie = serie_de(b, g[k].prefijo);
			x->num = (int)valor;
			CP(x->numero, num);
		} else {
			/* con el número de entonces, tal cual, en la serie histórica */
			if (historica < 0) {
				char p2[24] = "ANT-";
				int v = 2;

				while (serie_de(b, p2) >= 0)
					snprintf(p2, sizeof p2, "ANT%d-", v++);
				historica = serie_mas(b, p2, "Facturas de antes (Hispa-386), con su número de entonces", 0, 4, 1);
				if (historica < 0) {
					CP(por, "el archivo de Hispa-386 tiene demasiadas series de facturas");
					goto mal;
				}
			}
			x->serie = historica;
			x->num = ++n_hist;
			CP(x->numero, num[0] ? num : "(sin número)");
		}
		n_emi++;
		n_dif += comprueba(x, f);
	}
	/* ---- los clientes de las emitidas ---- */
	for (k = 0; k < b->nf; k++) {
		fa_factura *x = &b->f[k];
		int j;

		if (!x->c_nombre[0])
			continue;
		for (j = 0; j < b->nc; j++)
			if (iguales(b->c[j].nombre, x->c_nombre) && iguales(b->c[j].nif, x->c_nif))
				break;
		if (j == b->nc) {
			fa_cliente *c = fa_cliente_nuevo(b);

			if (!c)
				goto mal;
			CP(c->nombre, x->c_nombre);
			CP(c->nif, x->c_nif);
			CP(c->direccion, x->c_direccion);
		}
		x->cliente = b->c[j].id;
	}
	free(g);
	if (resumen && cabe) {
		snprintf(resumen, cabe, "%d emitidas%s, %d borradores y %d recibidas%s", n_emi,
			 n_hist ? " (algunas, con su número de entonces, en la serie de las de antes)" : "", n_bor, b->nr,
			 n_dif ? "; OJO: hay facturas cuyas cuentas no salen como entonces (lo dice su nota)" : "");
	}
	*error = NULL;
	return 0;
mal:
	free(g);
	fa_libro_suelta(b);
	return -1;
}

/* ---- las recibidas, en CSV ---- */
/* (revisión 10/12/2026) los textos, con fa_csv_campo (como el de las
 * emitidas): antes iban tal cual, y un proveedor «=1+2» o «@SUM(...)» la hoja
 * de cálculo de la gestoría lo tomaba por una fórmula */
u32 fa_csv_recibidas(const fa_libro *b, int ano, char **t)
{
	bufer o = { 0 };
	int i;

	*t = NULL;
	buf_txt(&o, "Fecha;Número;Proveedor;NIF;Base imponible;Cuota de IVA;Retención de IRPF;Total;Estado\n");
	for (i = 0; i < b->nr; i++) {
		const fa_factura *f = &b->r[i];
		fa_totales tt;
		char a[48];

		if (ano && atoi(f->fecha) != ano)
			continue;
		fa_totales_de(f, &tt);
		fa_fecha_txt(f->fecha, a, sizeof a);
		fa_csv_campo(&o, a);
		buf_c(&o, ';');
		fa_csv_campo(&o, f->numero);
		buf_c(&o, ';');
		fa_csv_campo(&o, f->c_nombre);
		buf_c(&o, ';');
		fa_csv_campo(&o, f->c_nif);
		fa_importe(tt.base, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.iva, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.irpf, a, sizeof a, 0);
		buf_fmt(&o, ";%s", a);
		fa_importe(tt.total, a, sizeof a, 0);
		buf_fmt(&o, ";%s;%s\n", a, f->cobrada ? "Pagada" : "Pendiente");
	}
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
