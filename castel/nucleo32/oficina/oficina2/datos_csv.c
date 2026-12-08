/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/datos_csv.c - Datos: importar y exportar CSV
 * (datos.h). Al importar: UTF-8 (con o sin BOM) o, si no lo es, Latin-1 (el
 * de las hojas de cálculo de antes); el separador se adivina (punto y coma,
 * coma o tabulador) por la primera fila; las comillas dobles como siempre
 * (con saltos de línea dentro); y el tipo de cada campo, por lo que trae
 * (fechas, sí/no, cantidades con «€», números; un «03001» es texto: el cero
 * de delante cuenta). Al exportar: con «;» la coma decimal y el BOM (como lo
 * abre la hoja de cálculo en España); con «,» el punto y las fechas ISO. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "texto.h"
#include "o64.h"
#include "datos_int.h"

#define CSV_MAX (64u * 1024 * 1024)

/* ¿es UTF-8 de verdad? */
static int es_utf8(const u8 *s, u32 n)
{
	u32 i = 0;

	while (i < n) {
		u8 c = s[i];
		int k = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;

		if (k < 0 || (k == 1 && c < 0xC2))
			return 0;
		if (i + k >= n + (k ? 0 : 1))
			return 0;
		for (i++; k > 0; k--, i++)
			if ((s[i] & 0xC0) != 0x80)
				return 0;
	}
	return 1;
}

static char *de_latin1(const u8 *s, u32 n)
{
	char *d = malloc((size_t)n * 3 + 1);	/* (auditoría 06/12/2026: el 0x80 da «€», 3 octetos; con 2 se desbordaba) */
	u32 i, k = 0;

	if (!d)
		return NULL;
	for (i = 0; i < n; i++)
		k += utf8_pon(s[i] == 0x80 ? 0x20AC : s[i], d + k);	/* (el 0x80 de Windows es el €) */
	d[k] = 0;
	return d;
}

/* ---- leer: los campos de cada fila ---- */
typedef struct {
	char **c;
	int n, cabe;
} fila_t;

typedef struct {
	fila_t *f;
	int n, cabe;
	int com_fila;	/* la fila (desde 1) de unas comillas sin cerrar; 0 si no */
} csv_t;

static void csv_suelta(csv_t *t)
{
	int i, j;

	for (i = 0; i < t->n; i++) {
		for (j = 0; j < t->f[i].n; j++)
			free(t->f[i].c[j]);
		free(t->f[i].c);
	}
	free(t->f);
	memset(t, 0, sizeof *t);
}

static int mete_campo(fila_t *f, const char *s, u32 n)
{
	char *c;

	if (f->n == f->cabe) {
		int nc = f->cabe ? f->cabe * 2 : 16;
		char **x;

		if (nc > 4096)
			return -1;
		x = realloc(f->c, (size_t)nc * sizeof *x);
		if (!x)
			return -1;
		f->c = x;
		f->cabe = nc;
	}
	c = malloc(n + 1);
	if (!c)
		return -1;
	memcpy(c, s, n);
	c[n] = 0;
	f->c[f->n++] = c;
	return 0;
}

static char adivina_sep(const char *s)
{
	int pc = 0, co = 0, ta = 0, com = 0;

	for (; *s; s++) {
		if (*s == '"')
			com = !com;
		else if (!com && (*s == '\n' || *s == '\r'))
			break;
		else if (!com && *s == ';')
			pc++;
		else if (!com && *s == ',')
			co++;
		else if (!com && *s == '\t')
			ta++;
	}
	if (ta > pc && ta > co)
		return '\t';
	if (pc >= co && pc > 0)
		return ';';
	return ',';
}

static int lee_csv(const char *s, char sep, csv_t *t)
{
	bufer b = { 0 };
	fila_t f = { 0 };
	int com = 0, hay = 0;

	for (;; s++) {
		char c = *s;

		if (com) {
			/* (auditoría 06/12/2026) unas comillas sin cerrar hasta el final:
			 * antes se salía sin más y se perdía en silencio todo lo que
			 * venía detrás de ellas; ahora no se importa nada y se dice */
			if (!c) {
				t->com_fila = t->n + 1;
				goto mal;
			}
			if (c == '"') {
				if (s[1] == '"') {
					buf_c(&b, '"');
					s++;
				} else
					com = 0;
			} else
				buf_c(&b, (u8)c);
			continue;
		}
		if (c == '"') {
			com = 1;
			hay = 1;
			continue;
		}
		if (c == sep) {
			if (mete_campo(&f, b.n ? (const char *)b.d : "", b.n))
				goto mal;
			b.n = 0;
			hay = 1;
			continue;
		}
		if (c == '\r' && s[1] == '\n')
			continue;
		if (c == '\n' || c == '\r' || !c) {
			if (hay || b.n) {
				if (mete_campo(&f, b.n ? (const char *)b.d : "", b.n))
					goto mal;
				if (t->n == t->cabe) {
					int nc = t->cabe ? t->cabe * 2 : 256;
					fila_t *x = realloc(t->f, (size_t)nc * sizeof *x);

					if (!x)
						goto mal;
					t->f = x;
					t->cabe = nc;
				}
				t->f[t->n++] = f;
				memset(&f, 0, sizeof f);
			}
			b.n = 0;
			hay = 0;
			if (!c)
				break;
			continue;
		}
		buf_c(&b, (u8)c);
		hay = 1;
	}
	buf_suelta(&b);
	if (f.c) {
		int j;

		for (j = 0; j < f.n; j++)
			free(f.c[j]);
		free(f.c);
	}
	return b.mal ? -1 : 0;
mal:
	buf_suelta(&b);
	if (f.c) {
		int j;

		for (j = 0; j < f.n; j++)
			free(f.c[j]);
		free(f.c);
	}
	return -1;
}

/* ---- adivinar el tipo de cada columna ---- */
static int parece_numero(const char *s, int *euro)
{
	double v;
	const char *p;

	if (strstr(s, "€"))
		*euro = 1;
	/* (un cero delante de otra cifra, sin decimales: un código, un CP) */
	p = s;
	while (*p == ' ' || *p == '-' || *p == '+')
		p++;
	if (p[0] == '0' && p[1] >= '0' && p[1] <= '9' && !strchr(p, ',') && !strchr(p, '.'))
		return 0;
	/* (cifras separadas por espacios: un teléfono) */
	for (p = s; *p; p++)
		if (*p == ' ' && p > s && p[-1] >= '0' && p[-1] <= '9' && p[1] >= '0' && p[1] <= '9')
			return 0;
	return dm_lee_numero(s, &v);
}

static int tipo_columna(const csv_t *t, int col)
{
	int i, todos_fecha = 1, todos_sino = 1, todos_num = 1, euro = 0, alguno = 0;

	for (i = 1; i < t->n; i++) {
		const char *s;
		char iso[11];
		int b;

		if (col >= t->f[i].n)
			continue;
		s = t->f[i].c[col];
		while (*s == ' ')
			s++;
		if (!*s)
			continue;
		alguno = 1;
		if (todos_fecha && !dm_lee_fecha(s, iso))
			todos_fecha = 0;
		if (todos_sino && (!dm_lee_sino(s, &b) || iguales(s, "0") || iguales(s, "1")))
			todos_sino = 0;
		if (todos_num && !parece_numero(s, &euro))
			todos_num = 0;
	}
	if (!alguno)
		return TC_TEXTO;
	if (todos_fecha)
		return TC_FECHA;
	if (todos_sino)
		return TC_SINO;
	if (todos_num)
		return euro ? TC_MONEDA : TC_NUMERO;
	return TC_TEXTO;
}

/* un nombre de campo que valga, sin repetir */
static void nombre_campo(const char *s, int i, const dm_tabla *t, char *d)
{
	char b[DM_NOMBRE];
	u32 k = 0;
	int j, otra = 1;

	while (*s == ' ')
		s++;
	for (; *s && k + 1 < sizeof b; s++)
		if (*s != '"' && (u8)*s >= 32)
			b[k++] = *s;
	while (k && b[k - 1] == ' ')
		k--;
	b[k] = 0;
	if (!b[0] || !dm_nombre_valido(b))
		fmt(b, sizeof b, "Campo %d", i + 1);
	copia(d, b, DM_NOMBRE);
	/* (auditoría 06/12/2026) con sitio para « N»: si no, con un nombre de 63
	 * el número se cortaba, salía otra vez el mismo y el bucle no acababa */
	if (strlen(b) > DM_NOMBRE - 8) {
		int k = DM_NOMBRE - 8;

		while (k > 0 && ((u8)b[k] & 0xC0) == 0x80)	/* (sin partir una letra) */
			k--;
		b[k] = 0;
	}
	for (;;) {
		int rep = 0;

		for (j = 0; j < i; j++)
			if (iguales_sin_caja(t->c[j].nombre, d))
				rep = 1;
		if (!rep)
			break;
		fmt(d, DM_NOMBRE, "%s %d", b, ++otra);
	}
}

int dm_importa_csv(const char *ruta, const char *tabla, int *filas, const char **error)
{
	static char err[300];
	u32 n;
	u8 *d = o64_lee(ruta, &n, CSV_MAX);
	char *txt, sep, *lat = NULL;
	csv_t t = { 0 };
	dm_tabla tb;
	sqlite3_stmt *st = NULL;
	bufer b = { 0 };
	char q[150];
	int i, j, r = -1, cols = 0;

	*filas = 0;
	*error = err;
	if (!d) {
		fmt(err, sizeof err, "No se puede leer «%s»", sin_carpeta(ruta));
		return -1;
	}
	txt = (char *)d;
	if (n >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF)
		txt += 3, n -= 3;
	if (!es_utf8((const u8 *)txt, n)) {
		lat = de_latin1((const u8 *)txt, n);
		if (!lat) {
			so_suelta(d);
			fmt(err, sizeof err, "No hay memoria");
			return -1;
		}
		txt = lat;
	}
	sep = adivina_sep(txt);
	if (lee_csv(txt, sep, &t) || t.n < 1) {
		if (t.com_fila)
			fmt(err, sizeof err, "«%s» tiene unas comillas sin cerrar (en la fila %d): no se ha importado nada", sin_carpeta(ruta), t.com_fila);
		else
			fmt(err, sizeof err, "«%s» está vacío o no se entiende", sin_carpeta(ruta));
		goto fin;
	}
	for (i = 0; i < t.n; i++)
		if (t.f[i].n > cols)
			cols = t.f[i].n;
	if (cols > DM_MAX_CAMPOS) {
		fmt(err, sizeof err, "Tiene %d columnas: como mucho, %d", cols, DM_MAX_CAMPOS);
		goto fin;
	}
	memset(&tb, 0, sizeof tb);
	copia(tb.nombre, tabla, sizeof tb.nombre);
	for (i = 0; i < cols; i++) {
		nombre_campo(i < t.f[0].n ? t.f[0].c[i] : "", i, &tb, tb.c[i].nombre);
		tb.c[i].tipo = tipo_columna(&t, i);
		tb.n++;
	}
	if (dm_crea_tabla(&tb)) {
		fmt(err, sizeof err, "%s", dm_error());
		goto fin;
	}
	dm_cita(q, sizeof q, tabla);
	buf_fmt(&b, "INSERT INTO %s VALUES (?", q);
	for (i = 1; i < cols; i++)
		buf_txt(&b, ", ?");
	buf_txt(&b, ")");
	buf_c(&b, 0);
	if (b.mal || sqlite3_prepare_v2(dm_sqlite(), (const char *)b.d, -1, &st, NULL) != SQLITE_OK) {
#ifdef OFI_PENTIUM
		fmt(err, sizeof err, "No se ha podido meter: %s", dm_traduce(sqlite3_errmsg(dm_sqlite())));
#else
		fmt(err, sizeof err, "No se ha podido meter: %s", sqlite3_errmsg(dm_sqlite()));
#endif
		goto fin;
	}
	dm_sql("BEGIN");
	for (i = 1; i < t.n; i++) {
		sqlite3_reset(st);
		sqlite3_clear_bindings(st);
		for (j = 0; j < cols; j++) {
			const char *s = j < t.f[i].n ? t.f[i].c[j] : "";
			double v;
			char iso[11];
			int bo;

			while (*s == ' ')
				s++;
			if (!*s) {
				if (tb.c[j].tipo == TC_TEXTO)
					sqlite3_bind_text(st, j + 1, "", 0, SQLITE_STATIC);
				continue;
			}
			switch (tb.c[j].tipo) {
			case TC_NUMERO:
			case TC_MONEDA:
				if (dm_lee_numero(s, &v)) {
					sqlite3_bind_double(st, j + 1, v);
					continue;
				}
				break;
			case TC_FECHA:
				if (dm_lee_fecha(s, iso)) {
					sqlite3_bind_text(st, j + 1, iso, -1, SQLITE_TRANSIENT);
					continue;
				}
				break;
			case TC_SINO:
				if (dm_lee_sino(s, &bo)) {
					sqlite3_bind_int(st, j + 1, bo);
					continue;
				}
				break;
			}
			sqlite3_bind_text(st, j + 1, s, -1, SQLITE_TRANSIENT);
		}
		if (sqlite3_step(st) != SQLITE_DONE) {
#ifdef OFI_PENTIUM
			fmt(err, sizeof err, "La fila %d no se ha podido meter: %s", i + 1, dm_traduce(sqlite3_errmsg(dm_sqlite())));
#else
			fmt(err, sizeof err, "La fila %d no se ha podido meter: %s", i + 1, sqlite3_errmsg(dm_sqlite()));
#endif
			dm_sql("ROLLBACK");
			goto fin;
		}
		(*filas)++;
	}
	if (dm_sql("COMMIT") || dm_guarda()) {
		fmt(err, sizeof err, "No se ha podido guardar: %s", dm_error());
		goto fin;
	}
	r = 0;
fin:
	if (st)
		sqlite3_finalize(st);
	buf_suelta(&b);
	csv_suelta(&t);
	so_suelta(d);
	free(lat);
	if (r && dm_abierta()) {
		/* (si no ha ido bien, la tabla a medias, fuera) */
		dm_tabla x;

		if (*filas == 0 && !dm_lee_tabla(tabla, &x) && dm_cuenta(tabla) == 0 && !strstr(err, "ya hay"))
			dm_borra_tabla(tabla);
	}
	return r;
}

/* ---- exportar ---- */
/* (auditoría 06/12/2026) ¿un número sin más (con su signo)? */
static int numero_plano(const char *s)
{
	int d = 0;

	if (*s == '-' || *s == '+')
		s++;
	for (; *s; s++) {
		if (*s >= '0' && *s <= '9')
			d = 1;
		else if (*s != '.' && *s != ',')
			return 0;
	}
	return d;
}

static void pon_campo(bufer *b, const char *s, char sep)
{
	/* (auditoría 06/12/2026) lo que empieza por = + - @, tabulador o retorno
	 * y no es un número, con un apóstrofo delante: si no, la hoja de cálculo
	 * lo ejecuta como fórmula (=HYPERLINK(...), =cmd|...) */
	if (strchr("=+-@\t\r", s[0]) && s[0] && !numero_plano(s))
		buf_c(b, '\'');
	if (strchr(s, sep) || strchr(s, '"') || strchr(s, '\n') || strchr(s, '\r') || s[0] == ' ') {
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

int dm_exporta_csv(const dm_consulta *q, const char *ruta, char sep, int *filas, const char **error)
{
	static char err[300];
	dm_tabla t;
	sqlite3_stmt *st;
	bufer b = { 0 };
	int i, r;

	*filas = 0;
	*error = err;
	if (dm_lee_tabla(q->tabla, &t)) {
		fmt(err, sizeof err, "%s", dm_error());
		return -1;
	}
	st = dm_prepara(q, &t);
	if (!st) {
		fmt(err, sizeof err, "%s", dm_error());
		return -1;
	}
	if (sep == ';')
		buf_txt(&b, "\xEF\xBB\xBF");
	for (i = 0; i < t.n; i++) {
		if (i)
			buf_c(&b, (u8)sep);
		pon_campo(&b, t.c[i].nombre, sep);
	}
	buf_txt(&b, "\r\n");
	while (sqlite3_step(st) == SQLITE_ROW) {
		for (i = 0; i < t.n; i++) {
			int ty = sqlite3_column_type(st, i + 1);
			char v[100];

			if (i)
				buf_c(&b, (u8)sep);
			if (ty == SQLITE_NULL)
				continue;
			switch (t.c[i].tipo) {
			case TC_NUMERO:
			case TC_MONEDA:
				if (ty == SQLITE_INTEGER || ty == SQLITE_FLOAT) {
					double d = sqlite3_column_double(st, i + 1);
					char *p;

					if (t.c[i].tipo == TC_MONEDA)
						snprintf(v, sizeof v, "%.2f", d);
					else {
						snprintf(v, sizeof v, "%.10g", d);
					}
					if (sep == ';' && (p = strchr(v, '.')))
						*p = ',';
					/* (con «;», la cantidad con su «€», como la escribe la hoja de cálculo en España) */
					if (sep == ';' && t.c[i].tipo == TC_MONEDA)
						anade(v, " €", sizeof v);
					buf_txt(&b, v);
					continue;
				}
				break;
			case TC_FECHA:
				if (sep == ';' && ty == SQLITE_TEXT) {
					const char *s = (const char *)sqlite3_column_text(st, i + 1);

					if (largo(s) == 10 && s[4] == '-' && s[7] == '-') {
						fmt(v, sizeof v, "%c%c/%c%c/%c%c%c%c", s[8], s[9], s[5], s[6], s[0], s[1], s[2], s[3]);
						buf_txt(&b, v);
						continue;
					}
				}
				break;
			case TC_SINO:
				if (ty == SQLITE_INTEGER || ty == SQLITE_FLOAT) {
					buf_txt(&b, sqlite3_column_double(st, i + 1) != 0 ? "Sí" : "No");
					continue;
				}
				break;
			}
			{
				const char *s = (const char *)sqlite3_column_text(st, i + 1);

				pon_campo(&b, s ? s : "", sep);
			}
		}
		buf_txt(&b, "\r\n");
		(*filas)++;
	}
	sqlite3_finalize(st);
	if (b.mal) {
		buf_suelta(&b);
		fmt(err, sizeof err, "No hay memoria");
		return -1;
	}
	{
		const char *e = NULL;

		r = o64_escribe(ruta, b.d, b.n, &e);
		if (r)
			fmt(err, sizeof err, "No se ha podido escribir «%s»: %s", sin_carpeta(ruta), e);
	}
	buf_suelta(&b);
	return r;
}
