/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/bloc/lenguajes.c - los lenguajes del Bloc de notas
 * (lenguajes.h). */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lenguajes.h"

extern const int len_n_dentro;
extern const char *const len_dentro[];

lenguaje lenguajes[LEN_MAX];
int n_lenguajes;

static void minus(char *s)
{
	for (; *s; s++)
		if (*s >= 'A' && *s <= 'Z')
			*s = (char)(*s - 'A' + 'a');
}

static void mayus(char *s)
{
	for (; *s; s++)
		if (*s >= 'a' && *s <= 'z')
			*s = (char)(*s - 'a' + 'A');
}

/* « a b » + lo de v (las palabras, separadas por espacios) */
static void lista(char **l, const char *v)
{
	size_t a = *l ? strlen(*l) : 0, b = strlen(v);
	char *x = realloc(*l, a + b + 3);

	if (!x)
		return;
	if (!a)
		x[a++] = ' ';
	memcpy(x + a, v, b);
	x[a + b] = ' ';
	x[a + b + 1] = 0;
	*l = x;
}

static void palabras(char (*d)[8], int *n, int max, const char *v)
{
	char t[200], *p, *sv = NULL;

	snprintf(t, sizeof t, "%s", v);
	for (p = strtok_r(t, " ", &sv); p && *n < max; p = strtok_r(NULL, " ", &sv))
		snprintf(d[(*n)++], 8, "%s", p);
}

static void lee(const char *texto)
{
	lenguaje *L;
	const char *p = texto;

	if (n_lenguajes >= LEN_MAX)
		return;
	L = &lenguajes[n_lenguajes];
	memset(L, 0, sizeof *L);
	L->distingue = 1;
	while (*p) {
		char l[600], *v;
		size_t k = strcspn(p, "\r\n");

		if (k >= sizeof l)
			k = sizeof l - 1;
		memcpy(l, p, k);
		l[k] = 0;
		p += strcspn(p, "\n");
		if (*p)
			p++;
		if (l[0] == ';' || !(v = strchr(l, '=')))
			continue;
		*v++ = 0;
		while (*v == ' ')
			v++;
		if (!strcmp(l, "nombre"))
			snprintf(L->nombre, sizeof L->nombre, "%s", v);
		else if (!strcmp(l, "extensiones")) {
			char t[160];

			snprintf(t, sizeof t, " %s ", v);
			mayus(t);
			snprintf(L->ext, sizeof L->ext, "%s", t);
		} else if (!strcmp(l, "archivos")) {
			char t[160];

			snprintf(t, sizeof t, " %s ", v);
			mayus(t);
			snprintf(L->archivos, sizeof L->archivos, "%s", t);
		} else if (!strcmp(l, "distingue"))
			L->distingue = !strcmp(v, "si");
		else if (!strcmp(l, "al_principio"))
			L->al_principio = !strcmp(v, "si");
		else if (!strcmp(l, "anida"))
			L->anida = !strcmp(v, "si");
		else if (!strcmp(l, "numeros"))
			L->numeros = !strcmp(v, "si");
		else if (!strcmp(l, "modo"))
			L->modo = !strcmp(v, "html") ? M_HTML : !strcmp(v, "css") ? M_CSS : !strcmp(v, "ini") ? M_INI : M_NADA;
		else if (!strcmp(l, "comentario"))
			palabras(L->coment, &L->n_coment, 4, v);
		else if (!strcmp(l, "comentario_palabra")) {
			char t[200], *q, *sv = NULL;

			snprintf(t, sizeof t, "%s", v);
			for (q = strtok_r(t, " ", &sv); q && L->n_coment_pal < 4; q = strtok_r(NULL, " ", &sv))
				snprintf(L->coment_pal[L->n_coment_pal++], 16, "%s", q);
		} else if (!strcmp(l, "bloque"))
			sscanf(v, "%7s %7s", L->bloque_a, L->bloque_c);
		else if (!strcmp(l, "comillas")) {
			int i = 0;

			for (; *v && i < 7; v++)
				if (*v != ' ')
					L->comillas[i++] = *v;
		} else if (!strcmp(l, "largas"))
			palabras(L->largas, &L->n_largas, 4, v);
		else if (!strcmp(l, "escape"))
			L->escape = v[0];
		else if (!strcmp(l, "claves"))
			lista(&L->claves, v);
		else if (!strcmp(l, "tipos"))
			lista(&L->tipos, v);
		else if (!strcmp(l, "propias"))
			lista(&L->propias, v);
		else if (!strcmp(l, "letras"))
			snprintf(L->letras, sizeof L->letras, "%s", v);
		else if (!strcmp(l, "inicio"))
			snprintf(L->inicio, sizeof L->inicio, "%s", v);
		else if (!strcmp(l, "prefijos"))
			snprintf(L->prefijos, sizeof L->prefijos, " %s ", v);
		else if (!strcmp(l, "directiva"))
			snprintf(L->directiva, sizeof L->directiva, "%s", v);
		else if (!strcmp(l, "directiva_palabra"))
			snprintf(L->directiva_pal, sizeof L->directiva_pal, "%s", v);
		else if (!strcmp(l, "variables"))
			snprintf(L->variables, sizeof L->variables, "%s", v);
		else if (!strcmp(l, "etiquetas")) {
			L->etq_dospuntos = strstr(v, "dospuntos") != NULL;
			L->etq_delante = strstr(v, "delante") != NULL;
			L->etq_numeros = strstr(v, "numeros") != NULL;
			L->etq_secciones = strstr(v, "secciones") != NULL;
		}
	}
	if (!L->nombre[0])
		return;
	if (!L->distingue) {
		if (L->claves)
			minus(L->claves);
		if (L->tipos)
			minus(L->tipos);
		if (L->propias)
			minus(L->propias);
	}
	n_lenguajes++;
}

int len_carga(const char *carpeta)
{
	int i;
	DIR *d;
	struct dirent *e;

	n_lenguajes = 0;
	for (i = 0; i < len_n_dentro; i++)
		lee(len_dentro[i]);
	d = carpeta ? opendir(carpeta) : NULL;
	if (d) {
		while ((e = readdir(d))) {
			char r[700];
			FILE *f;
			size_t n = strlen(e->d_name);

			if (n < 5 || strcasecmp(e->d_name + n - 4, ".LEN"))
				continue;
			snprintf(r, sizeof r, "%s/%s", carpeta, e->d_name);
			f = fopen(r, "r");
			if (f) {
				static char t[65536];
				size_t k = fread(t, 1, sizeof t - 1, f);

				t[k] = 0;
				fclose(f);
				lee(t);
			}
		}
		closedir(d);
	}
	return n_lenguajes;
}

int len_de_archivo(const char *ruta)
{
	const char *n = ruta, *p;
	char ext[24], nom[200];
	int i;

	for (p = ruta; *p; p++)
		if (*p == '/' || *p == '\\')
			n = p + 1;
	snprintf(nom, sizeof nom, " %s ", n);
	mayus(nom);
	p = strrchr(n, '.');
	ext[0] = 0;
	if (p && strlen(p + 1) < 16) {
		snprintf(ext, sizeof ext, " %s ", p + 1);
		mayus(ext);
	}
	for (i = 0; i < n_lenguajes; i++) {
		if (lenguajes[i].archivos[0] && strstr(lenguajes[i].archivos, nom))
			return i;
		if (ext[0] && strstr(lenguajes[i].ext, ext))
			return i;
	}
	return -1;
}

/* ---- colorear ---- */
static int es_letra(const lenguaje *L, unsigned char c)
{
	return isalnum(c) || c == '_' || c >= 0x80 || (c && strchr(L->letras, c));
}

static int empieza_pal(const lenguaje *L, unsigned char c)
{
	return isalpha(c) || c == '_' || c >= 0x80 || (c && strchr(L->inicio, c));
}

static int en_lista(const char *l, const char *s, int n, int distingue)
{
	char t[80];
	int i;

	if (!l || n <= 0 || n > 70)
		return 0;
	t[0] = ' ';
	for (i = 0; i < n; i++)
		t[i + 1] = distingue ? s[i] : (char)tolower((unsigned char)s[i]);
	t[n + 1] = ' ';
	t[n + 2] = 0;
	return strstr(l, t) != NULL;
}

static int pon(tramo *tr, int max, int *n, int a, int b, int c)
{
	if (b <= a)
		return 0;
	if (*n > 0 && tr[*n - 1].clase == c && tr[*n - 1].fin == a) {
		tr[*n - 1].fin = b;
		return 1;
	}
	if (*n >= max)
		return 0;
	tr[*n].ini = a;
	tr[*n].fin = b;
	tr[*n].clase = c;
	(*n)++;
	return 1;
}

static int empieza_en(const char *s, int n, int i, const char *p, int sin_caja)
{
	int k = (int)strlen(p);

	if (!k || i + k > n)
		return 0;
	return sin_caja ? !strncasecmp(s + i, p, (size_t)k) : !strncmp(s + i, p, (size_t)k);
}

/* el final de un comentario de bloque desde i (con los anidados); -1 si no acaba */
static int fin_bloque(const lenguaje *L, const char *s, int n, int i, int *hondo)
{
	int ka = (int)strlen(L->bloque_a), kc = (int)strlen(L->bloque_c);

	while (i < n) {
		if (L->anida && empieza_en(s, n, i, L->bloque_a, 0)) {
			(*hondo)++;
			i += ka;
		} else if (empieza_en(s, n, i, L->bloque_c, 0)) {
			i += kc;
			if (--*hondo <= 0)
				return i;
		} else
			i++;
	}
	return -1;
}

int len_colorea(const lenguaje *L, const char *s, int n, int e, tramo *tr, int max, int *n_tr)
{
	int i = 0, primero = 1, en_etiqueta = 0;

	*n_tr = 0;
	if (!L)
		return 0;
	/* lo que viene de antes */
	if ((e & 0xFF) == 1) {
		int hondo = e >> 8, f;

		if (hondo < 1)
			hondo = 1;
		f = fin_bloque(L, s, n, 0, &hondo);
		if (f < 0) {
			pon(tr, max, n_tr, 0, n, C_COMENT);
			return 1 | hondo << 8;
		}
		pon(tr, max, n_tr, 0, f, C_COMENT);
		i = f;
	} else if ((e & 0xFF) >= 2 && (e & 0xFF) < 2 + L->n_largas) {
		const char *c = L->largas[(e & 0xFF) - 2];
		const char *f = NULL;
		int k;

		for (k = 0; k + (int)strlen(c) <= n; k++)
			if (empieza_en(s, n, k, c, 0)) {
				f = s + k;
				break;
			}
		if (!f) {
			pon(tr, max, n_tr, 0, n, C_CADENA);
			return e;
		}
		i = (int)(f - s) + (int)strlen(c);
		pon(tr, max, n_tr, 0, i, C_CADENA);
	} else if (e == 10)
		en_etiqueta = 1;	/* (HTML) dentro de una etiqueta que sigue */
	while (i < n) {
		unsigned char c = (unsigned char)s[i];
		int j, k;

		if (c == ' ' || c == '\t') {
			i++;
			continue;
		}
		/* los comentarios de línea */
		if (!L->al_principio || primero)
			for (j = 0; j < L->n_coment; j++)
				if (empieza_en(s, n, i, L->coment[j], 0)) {
					pon(tr, max, n_tr, i, n, C_COMENT);
					return 0;
				}
		/* el de bloque */
		if (L->bloque_a[0] && empieza_en(s, n, i, L->bloque_a, 0)) {
			int hondo = 1, f = fin_bloque(L, s, n, i + (int)strlen(L->bloque_a), &hondo);

			if (f < 0) {
				pon(tr, max, n_tr, i, n, C_COMENT);
				return 1 | hondo << 8;
			}
			pon(tr, max, n_tr, i, f, C_COMENT);
			i = f;
			primero = 0;
			continue;
		}
		/* las cadenas largas */
		for (j = 0; j < L->n_largas; j++)
			if (empieza_en(s, n, i, L->largas[j], 0)) {
				int a = i, kl = (int)strlen(L->largas[j]);

				for (k = i + kl; k + kl <= n; k++)
					if (empieza_en(s, n, k, L->largas[j], 0))
						break;
				if (k + kl > n) {
					pon(tr, max, n_tr, a, n, C_CADENA);
					return 2 + j;
				}
				pon(tr, max, n_tr, a, k + kl, C_CADENA);
				i = k + kl;
				break;
			}
		if (j < L->n_largas)
			continue;
		/* las de una línea */
		if ((c && strchr(L->comillas, c)) || ((L->modo == M_HTML && en_etiqueta) && (c == '"' || c == '\''))) {
			int a = i;

			for (k = i + 1; k < n; k++) {
				if (L->escape && s[k] == L->escape) {
					k++;
					continue;
				}
				if ((unsigned char)s[k] == c)
					break;
			}
			i = k < n ? k + 1 : n;
			pon(tr, max, n_tr, a, i, C_CADENA);
			primero = 0;
			continue;
		}
		/* HTML: las etiquetas y las entidades */
		if (L->modo == M_HTML) {
			if (c == '<') {
				int a = i;

				i++;
				if (i < n && (s[i] == '/' || s[i] == '!' || s[i] == '?'))
					i++;
				while (i < n && es_letra(L, (unsigned char)s[i]))
					i++;
				pon(tr, max, n_tr, a, i, C_CLAVE);
				en_etiqueta = 1;
				continue;
			}
			if (c == '>' || (c == '/' && i + 1 < n && s[i + 1] == '>')) {
				int a = i;

				i += c == '/' ? 2 : 1;
				pon(tr, max, n_tr, a, i, C_CLAVE);
				en_etiqueta = 0;
				continue;
			}
			if (c == '&') {
				int a = i;

				for (k = i + 1; k < n && k < i + 12 && s[k] != ';' && s[k] != ' '; k++)
					;
				if (k < n && s[k] == ';') {
					pon(tr, max, n_tr, a, k + 1, C_NUMERO);
					i = k + 1;
					continue;
				}
			}
			if (en_etiqueta && es_letra(L, c)) {
				int a = i;

				while (i < n && es_letra(L, (unsigned char)s[i]))
					i++;
				pon(tr, max, n_tr, a, i, C_PROPIA);
				continue;
			}
			i++;
			continue;
		}
		/* INI: [sección] y clave= */
		if (L->modo == M_INI || L->etq_secciones) {
			if (primero && c == '[') {
				pon(tr, max, n_tr, i, n, C_ETIQUETA);
				return 0;
			}
			if (L->modo == M_INI && primero) {
				const char *ig = memchr(s + i, '=', (size_t)(n - i));

				if (ig) {
					pon(tr, max, n_tr, i, (int)(ig - s), C_CLAVE);
					i = (int)(ig - s) + 1;
					primero = 0;
					continue;
				}
			}
		}
		/* la directiva de toda la línea (# de C, % de NASM) */
		if (primero && L->directiva[0] && empieza_en(s, n, i, L->directiva, 0)) {
			int a = i;

			/* (hasta un comentario de línea, si lo hay) */
			for (k = i; k < n; k++) {
				for (j = 0; j < L->n_coment; j++)
					if (empieza_en(s, n, k, L->coment[j], 0))
						break;
				if (j < L->n_coment || (L->bloque_a[0] && empieza_en(s, n, k, L->bloque_a, 0)))
					break;
				if (strchr(L->comillas, s[k]) && s[k]) {
					/* («#include "x.h"»: la cadena, aparte) */
					break;
				}
			}
			pon(tr, max, n_tr, a, k, C_DIRECTIVA);
			i = k;
			primero = 0;
			continue;
		}
		/* la directiva de una palabra (@ de Python) */
		if (L->directiva_pal[0] && empieza_en(s, n, i, L->directiva_pal, 0)) {
			int a = i;

			i += (int)strlen(L->directiva_pal);
			while (i < n && (es_letra(L, (unsigned char)s[i]) || s[i] == '.'))
				i++;
			pon(tr, max, n_tr, a, i, C_DIRECTIVA);
			primero = 0;
			continue;
		}
		/* las variables (%PATH%, %1) */
		if (L->variables[0] && empieza_en(s, n, i, L->variables, 0)) {
			int a = i;

			i++;
			if (i < n && isdigit((unsigned char)s[i]))
				i++;
			else {
				while (i < n && s[i] != L->variables[0] && es_letra(L, (unsigned char)s[i]))
					i++;
				if (i < n && s[i] == L->variables[0])
					i++;
			}
			pon(tr, max, n_tr, a, i, C_DIRECTIVA);
			primero = 0;
			continue;
		}
		/* los números (y sus prefijos: &H, 0x) */
		if (L->numeros) {
			int pre = 0;

			if (L->prefijos[0] && c == '&' && i + 1 < n) {
				char p[4] = { ' ', '&', (char)toupper((unsigned char)s[i + 1]), 0 };

				if (strstr(L->prefijos, p))
					pre = 2;
			}
			if (pre || isdigit(c) || (c == '.' && i + 1 < n && isdigit((unsigned char)s[i + 1]) && (i == 0 || !es_letra(L, (unsigned char)s[i - 1])))) {
				int a = i;

				i += pre;
				while (i < n && (isalnum((unsigned char)s[i]) || s[i] == '.' || s[i] == '_'))
					i++;
				if (primero && L->etq_numeros)
					pon(tr, max, n_tr, a, i, C_ETIQUETA);
				else
					pon(tr, max, n_tr, a, i, C_NUMERO);
				primero = 0;
				continue;
			}
		}
		/* las palabras */
		if (empieza_pal(L, c)) {
			int a = i, b;

			i++;
			while (i < n && es_letra(L, (unsigned char)s[i]))
				i++;
			b = i;
			for (j = 0; j < L->n_coment_pal; j++)
				if ((int)strlen(L->coment_pal[j]) == b - a && !strncasecmp(s + a, L->coment_pal[j], (size_t)(b - a))) {
					pon(tr, max, n_tr, a, n, C_COMENT);
					return 0;
				}
			if (primero && L->etq_dospuntos && i < n && s[i] == ':' && (i + 1 >= n || s[i + 1] != '=')) {
				pon(tr, max, n_tr, a, i + 1, C_ETIQUETA);
				i++;
			} else if (en_lista(L->claves, s + a, b - a, L->distingue))
				pon(tr, max, n_tr, a, b, C_CLAVE);
			else if (en_lista(L->tipos, s + a, b - a, L->distingue))
				pon(tr, max, n_tr, a, b, C_TIPO);
			else if (en_lista(L->propias, s + a, b - a, L->distingue))
				pon(tr, max, n_tr, a, b, C_PROPIA);
			primero = 0;
			continue;
		}
		if (L->etq_delante && c == ':' && primero && i + 1 < n && empieza_pal(L, (unsigned char)s[i + 1])) {
			int a = i;

			i++;
			while (i < n && es_letra(L, (unsigned char)s[i]))
				i++;
			pon(tr, max, n_tr, a, i, C_ETIQUETA);
			primero = 0;
			continue;
		}
		i++;
		primero = 0;
	}
	return L->modo == M_HTML && en_etiqueta ? 10 : 0;
}
