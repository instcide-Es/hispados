/* f_cta.c - Cuentas 2: las hojas de Cuentas de Hispa-8086 (.CTA, su formato
 * propio, y .DIF, el de VisiCalc, que también escribe: h8086/programas/
 * cuentas, docs/8086/CUENTAS.md): cada gama abre lo de las anteriores
 * (comun/retro.h). Solo se leen: al guardar, Cuentas 2 escribe su .HOJ (o lo
 * que se elija), sin tocar el original.
 *
 * EL .CTA: «HCTA», la versión (1), cuántas columnas tienen otro ancho, y la
 * columna y el ancho (en letras; el de siempre es 10) de cada una. Después,
 * las celdas por orden: la fila (dos octetos), la columna, el tipo (0 texto,
 * 1 número, 2 fórmula) y el formato (los 4 bits altos: 0 general, 1
 * decimales fijos, 2 euros, 3 pesetas, 4 tanto por ciento, 5 fecha; los 4
 * bajos, los decimales). Un número lleva sus 8 octetos (un entero con signo
 * que cuenta cienmillonésimas: 0,1 es 10.000.000); un texto o una fórmula,
 * el largo y las letras (en la página 437). Acaba en FFFFh. Los valores de
 * las fórmulas no se guardan: se calculan al abrir.
 * LAS FÓRMULAS se escribían de dos maneras: la de hoy, «=SUMA(A1:A10;B3)*1,21»,
 * que es la de Cuentas 2 (solo se ponen al día los nombres: MEDIA, SUM,
 * AVG, COUNT, IF, ROUND, INT, TODAY), y la de VisiCalc y 1-2-3, «+A1*2»,
 * «@SUM(A1...A10)», «@SUM(A1..A10,B3)» (punto decimal y «,» entre
 * argumentos), que se pasa a la de hoy. Una comparación suelta («=C1=0,3»)
 * valía allí 1 o 0, un número: se deja «=(C1=0,3)*1». La que Cuentas 2 no
 * entienda se queda como texto, con su «=»: no se pierde.
 * LO QUE SE CONSERVA: todas las celdas (textos, números con todos sus
 * decimales, fórmulas), el formato de cada una (decimales, euros, pesetas,
 * tanto por ciento, fecha) y el ancho de las columnas.
 * Se lee sin fiarse; un .CTA cortado no se abre (y se dice).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "archivo.h"
#include "numeros.h"
#include "retro.h"

/* el texto de una celda (437; la letra EEh era el euro dibujado) */
static void texto437(const u8 *s, u32 n, char *d, u32 cabe)
{
	u32 i, k = 0;

	for (i = 0; i < n; i++) {
		u32 c = s[i] == 0xEE ? 0x20AC : de437(s[i]);
		char t[8];
		u32 m;

		if (s[i] < 32)
			continue;
		m = (u32)utf8_pon(c, t);
		if (k + m + 1 > cabe)
			break;
		memcpy(d + k, t, m);
		k += m;
	}
	d[k] = 0;
}

static int letra(char c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static int cifra(char c)
{
	return c >= '0' && c <= '9';
}

/* una fórmula de Cuentas de Hispa-8086 (en UTF-8), como se escribe en Cuentas 2 */
static void formula_de(const char *s, char *d, u32 cabe)
{
	static const char *const N[][2] = {
		{ "SUM", "SUMA" }, { "MEDIA", "PROMEDIO" }, { "AVERAGE", "PROMEDIO" }, { "AVG", "PROMEDIO" }, { "COUNT", "CONTAR" },
		{ "IF", "SI" }, { "ROUND", "REDONDEAR" }, { "INT", "ENTERO" }, { "TODAY", "HOY" }, { 0, 0 }
	};
	int clasica = s[0] != '=';	/* la de VisiCalc: punto decimal, «,» entre argumentos */
	u32 k = 0;
	int comillas = 0;

#define PON(c) do { if (k + 1 < cabe) d[k++] = (c); } while (0)
	if (!clasica)
		s++;
	PON('=');
	if (clasica && *s == '+')
		s++;
	while (*s) {
		if (*s == '"') {
			comillas = !comillas;
			PON(*s++);
			continue;
		}
		if (comillas) {
			PON(*s++);
			continue;
		}
		if (*s == '@') {
			s++;
			continue;
		}
		if (letra(*s)) {
			/* un nombre (de función, si le sigue un paréntesis) o una celda */
			char nom[24];
			u32 m = 0, j;
			const char *p = s;
			int es = 0;

			while ((letra(*p) || cifra(*p)) && m + 1 < sizeof nom)
				nom[m++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p), p++;
			nom[m] = 0;
			if (!letra(*p) && !cifra(*p)) {
				for (j = 0; N[j][0]; j++)
					if (!strcmp(nom, N[j][0])) {
						const char *q;

						for (q = N[j][1]; *q; q++)
							PON(*q);
						es = 1;
						break;
					}
				if (!es)
					for (j = 0; j < m; j++)
						PON(nom[j]);
				/* (HOY y TODAY, sin paréntesis: con ellos) */
				if ((!strcmp(nom, "HOY") || !strcmp(nom, "TODAY")) && *p != '(') {
					PON('(');
					PON(')');
				}
				s = p;
				continue;
			}
		}
		if (*s == '.' && s[1] == '.') {
			/* A1..A10 y A1...A10: un rango */
			while (*s == '.')
				s++;
			PON(':');
			continue;
		}
		if (clasica && *s == ',') {
			PON(';');
			s++;
			continue;
		}
		if (clasica && *s == '.') {
			PON(',');
			s++;
			continue;
		}
		PON(*s++);
	}
#undef PON
	d[k] = 0;
	/* una comparación suelta («=C1=0,3»): en aquel Cuentas valía 1 o 0, un
	 * número como otro (se suma, se cuenta); aquí sería VERDADERO o FALSO.
	 * Se deja como número: «=(C1=0,3)*1» */
	{
		int hondo = 0, com = 0, hay = 0;
		u32 i;

		for (i = 1; d[i]; i++) {
			if (d[i] == '"')
				com = !com;
			else if (com)
				continue;
			else if (d[i] == '(')
				hondo++;
			else if (d[i] == ')')
				hondo--;
			else if (!hondo && (d[i] == '=' || d[i] == '<' || d[i] == '>'))
				hay = 1;
		}
		if (hay && k + 5 < cabe) {
			memmove(d + 2, d + 1, k);	/* (con su 0) */
			d[1] = '(';
			k++;
			d[k++] = ')';
			d[k++] = '*';
			d[k++] = '1';
			d[k] = 0;
		}
	}
}

static void pon_formato(libro *l, hoja *h, u32 f, u32 c, u8 fm)
{
	int clase = fm >> 4, dec = fm & 15, j;
	char cod[64], d[16];
	const celda *x;
	estilo e;

	if (!clase)
		return;
	if (dec > 8)
		dec = 8;
	d[0] = 0;
	if (dec) {
		d[0] = '.';
		for (j = 0; j < dec; j++)
			d[1 + j] = '0';
		d[1 + dec] = 0;
	}
	/* (como los pintaba aquel Cuentas: los fijos, con el punto de los miles
	 * y sus decimales; los euros, siempre con dos; las pesetas, sin ninguno) */
	switch (clase) {
	case 1: fmt(cod, sizeof cod, "#,##0%s", d); break;
	case 2: copia(cod, "#,##0.00 \"\xe2\x82\xac\"", sizeof cod); break;
	case 3: copia(cod, "#,##0 \"pts\"", sizeof cod); break;
	case 4: fmt(cod, sizeof cod, "0%s%%", d); break;
	case 5: copia(cod, "dd/mm/yyyy", sizeof cod); break;
	default: return;
	}
	x = hj_celda(h, f, c);
	e = *lib_estilo(l, x ? x->estilo : 0);
	e.numfmt = lib_fmt_id(l, cod);
	lib_pon_estilo(l, h, f, c, lib_estilo_id(l, &e));
}

libro *cta_lee(const u8 *d, u32 n, char *err, u32 cabe)
{
	libro *l;
	hoja *h;
	u32 o, i, na;

	if (retro_clase(d, n) != RETRO_CTA86) {
		copia(err, "No es una hoja de Cuentas de Hispa-8086.", cabe);
		return NULL;
	}
	if (d[4] != 1) {
		fmt(err, cabe, "Es una hoja de Cuentas de Hispa-8086 de una versión más nueva (%u) que la que se sabe leer.", (unsigned)d[4]);
		return NULL;
	}
	if (n < 6 || 6 + 2 * (u32)d[5] > n) {
		copia(err, "La hoja de Cuentas de Hispa-8086 está cortada.", cabe);
		return NULL;
	}
	l = lib_nuevo(1);
	h = l ? lib_hoja(l, 0) : NULL;
	if (!h) {
		if (l)
			lib_suelta(l);
		copia(err, "No hay memoria para abrirla.", cabe);
		return NULL;
	}
	na = d[5];
	for (i = 0; i < na; i++) {
		u32 col = d[6 + 2 * i], an = d[7 + 2 * i];

		if (col < CU_COLS && an >= 1 && an <= 80)
			hj_pon_ancho(h, col, an * CU_ANCHO / 10);
	}
	o = 6 + 2 * na;
	for (;;) {
		u32 f, c, tipo;
		u8 fm;
		char e[200];

		if (o + 2 > n)
			goto cortada;
		f = retro_16(d + o);
		if (f == 0xFFFF)
			break;
		if (o + 5 > n)
			goto cortada;
		c = d[o + 2];
		tipo = d[o + 3] & 3;
		fm = d[o + 4];
		o += 5;
		if (tipo == 1) {
			i64 v;

			if (o + 8 > n)
				goto cortada;
			v = (i64)((u64)retro_32(d + o) | (u64)retro_32(d + o + 4) << 32);
			o += 8;
			/* (cienmillonésimas: la parte entera y la decimal, cada una exacta) */
			lib_pon_numero(l, h, f, c, (double)(v / 100000000) + (double)(v % 100000000) / 100000000.0);
		} else if (tipo == 0 || tipo == 2) {
			char t[1024], fo[1100];
			u32 lg;

			if (o + 1 > n)
				goto cortada;
			lg = d[o];
			if (o + 1 + lg > n)
				goto cortada;
			texto437(d + o + 1, lg, t, sizeof t);
			o += 1 + lg;
			if (tipo == 2) {
				formula_de(t, fo, sizeof fo);
				if (lib_pon_entrada(l, h, f, c, fo, e, sizeof e)) {
					/* la que no se entiende, como texto: no se pierde */
					lib_pon_texto(l, h, f, c, fo);
				}
			} else
				lib_pon_texto(l, h, f, c, t);
		} else
			goto cortada;
		pon_formato(l, h, f, c, fm);
	}
	return l;
cortada:
	lib_suelta(l);
	copia(err, "La hoja de Cuentas de Hispa-8086 está cortada o estropeada: no se abre (no se va a dar por buena una parte).", cabe);
	return NULL;
}

/* ---- el DIF de VisiCalc: valores (no fórmulas), con punto decimal ----
 * «TABLE», «VECTORS», «TUPLES» y «DATA», cada uno con dos líneas detrás; y
 * los datos, de dos líneas cada uno: «-1,0» y «BOT» (otra fila) o «EOD» (el
 * final); «0,número» y «V» (o NA, ERROR, TRUE, FALSE); «1,0» y el texto
 * entre comillas. */
static u32 linea(const u8 *d, u32 n, u32 *o, char *t, u32 cabe)
{
	u32 k = 0;

	if (*o >= n)
		return 0;
	while (*o < n && d[*o] != '\n') {
		if (d[*o] != '\r' && k + 1 < cabe)
			t[k++] = (char)d[*o];
		(*o)++;
	}
	if (*o < n)
		(*o)++;
	t[k] = 0;
	return 1;
}

libro *dif_lee(const u8 *d, u32 n, char *err, u32 cabe)
{
	libro *l;
	hoja *h;
	u32 o = 0;
	int f = -1, c = 0, en_datos = 0, fin = 0;
	char a[1200], b[1200];

	if (retro_clase(d, n) != RETRO_DIF) {
		copia(err, "No es una hoja en el formato DIF.", cabe);
		return NULL;
	}
	l = lib_nuevo(1);
	h = l ? lib_hoja(l, 0) : NULL;
	if (!h) {
		if (l)
			lib_suelta(l);
		copia(err, "No hay memoria para abrirla.", cabe);
		return NULL;
	}
	while (!fin && linea(d, n, &o, a, sizeof a)) {
		if (!en_datos) {
			/* la cabecera: el nombre, y dos líneas que no hacen falta */
			if (!strcmp(a, "DATA"))
				en_datos = 1;
			linea(d, n, &o, b, sizeof b);
			linea(d, n, &o, b, sizeof b);
			continue;
		}
		if (!linea(d, n, &o, b, sizeof b))
			break;
		if (a[0] == '-' && a[1] == '1') {
			if (!strcmp(b, "EOD"))
				fin = 1;
			else {
				f++;
				c = 0;
			}
			continue;
		}
		if (f < 0)
			f = 0;
		if ((u32)f < CU_FILAS && (u32)c < CU_COLS) {
			if (a[0] == '0' && a[1] == ',') {
				if (!strcmp(b, "V"))
					lib_pon_numero(l, h, (u32)f, (u32)c, num_de_texto_c(a + 2));
				else if (!strcmp(b, "TRUE") || !strcmp(b, "FALSE")) {
					char e[100];

					lib_pon_entrada(l, h, (u32)f, (u32)c, b[0] == 'T' ? "VERDADERO" : "FALSO", e, sizeof e);
				} else if (strcmp(b, "NA"))
					lib_pon_texto(l, h, (u32)f, (u32)c, !strcmp(b, "ERROR") ? "#ERROR" : b);
			} else if (a[0] == '1' && a[1] == ',') {
				char t[1200];
				u32 lg = (u32)strlen(b), k = 0, i;
				u8 s[1200];

				/* sin las comillas de los extremos (y las de dentro, dobles: una) */
				for (i = 0; i < lg; i++) {
					if (b[i] == '"') {
						if (i == 0 || i == lg - 1)
							continue;
						if (b[i + 1] == '"')
							i++;
					}
					s[k++] = (u8)b[i];
				}
				texto437(s, k, t, sizeof t);
				if (t[0])
					lib_pon_texto(l, h, (u32)f, (u32)c, t);
			}
		}
		c++;
	}
	return l;
}
