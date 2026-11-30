/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/vcard64.c - Agenda 64: los contactos en
 * vCard (2.1, 3.0 y 4.0 al leer: RFC 2426 y 6350; 3.0 al escribir, en
 * UTF-8, CR LF, renglones de 75 octetos). Se entiende UID, FN, N, EMAIL,
 * TEL (con sus TYPE, guardados), ADR, ORG, BDAY, NOTE y REV; lo demás
 * (PHOTO, URL, X-..., los grupos «item1.») se guarda tal cual y se vuelve a
 * escribir: lo que trae el móvil no se pierde al sincronizar. El
 * QUOTED-PRINTABLE de la 2.1, también. Lo hostil, con topes. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "agenda.h"

#define MAX_RENGLON 262144	/* (una PHOTO en base 64 puede ser grande) */
#define MAX_OTRAS (512 * 1024)

void contacto_limpia(Contacto *c)
{
	free(c->notas);
	free(c->otras);
	c->notas = c->otras = NULL;
}

static int renglon(const char *d, size_t n, size_t *i, char *l)
{
	size_t k = 0;

	if (*i >= n)
		return 0;
	while (*i < n) {
		char c = d[(*i)++];

		if (c == '\r')
			continue;
		if (c == '\n') {
			if (*i < n && (d[*i] == ' ' || d[*i] == '\t')) {
				(*i)++;
				continue;
			}
			break;
		}
		if (!c)
			c = ' ';
		if (k + 1 < MAX_RENGLON)
			l[k++] = c;
	}
	l[k] = 0;
	return 1;
}

static void sin_escapes(const char *v, char *d, size_t cabe)
{
	size_t k = 0;

	for (; *v && k + 1 < cabe; v++) {
		if (*v == '\\' && v[1]) {
			v++;
			d[k++] = (*v == 'n' || *v == 'N') ? '\n' : *v;
		} else
			d[k++] = *v;
	}
	while (k && k == cabe - 1 && ((unsigned char)d[k - 1] & 0xC0) == 0x80)
		k--;
	d[k] = 0;
}

static int hexv(char c)
{
	return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* QUOTED-PRINTABLE (en su sitio) */
static void qp(char *v)
{
	char *o = v;

	for (; *v; v++) {
		if (*v == '=' && hexv(v[1]) >= 0 && hexv(v[2]) >= 0) {
			*o++ = (char)(hexv(v[1]) * 16 + hexv(v[2]));
			v += 2;
		} else if (*v == '=' && !v[1])
			break;
		else
			*o++ = *v;
	}
	*o = 0;
}

/* el trozo k (desde 0) de un valor con «;» (sin escapes) */
static void trozo(const char *v, int k, char *d, size_t cabe)
{
	char t[600];
	size_t n = 0;

	while (k && *v) {
		if (*v == '\\' && v[1])
			v++;
		else if (*v == ';')
			k--;
		v++;
	}
	while (*v && *v != ';' && n + 2 < sizeof t) {
		if (*v == '\\' && v[1])
			t[n++] = *v++;
		t[n++] = *v++;
	}
	t[n] = 0;
	sin_escapes(t, d, cabe);
}

static void anade(char **o, const char *l)
{
	size_t a = *o ? strlen(*o) : 0, b = strlen(l);
	char *q;

	if (a + b + 2 > MAX_OTRAS)
		return;
	q = realloc(*o, a + b + 2);
	if (!q)
		return;
	memcpy(q + a, l, b);
	q[a + b] = '\n';
	q[a + b + 1] = 0;
	*o = q;
}

static void lee_bday(Contacto *c, const char *v)
{
	int a = 0, m = 0, d = 0;
	char t[16];
	size_t k = 0;

	for (; *v && k < sizeof t - 1; v++)
		if (*v != '-')
			t[k++] = *v;
		else if (k == 0 && v[1] == '-') {
			/* «--MMDD»: sin año */
			v++;
			t[k++] = '0';
			t[k++] = '0';
			t[k++] = '0';
			t[k++] = '0';
		}
	t[k] = 0;
	if (k >= 8 && sscanf(t, "%4d%2d%2d", &a, &m, &d) == 3 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
		c->cumple_a = a;
		c->cumple_m = m;
		c->cumple_d = d;
	}
}

static void direccion_de(const char *crudo, char *d, size_t cabe)
{
	int k;
	char t[200];

	d[0] = 0;
	for (k = 0; k < 7; k++) {
		trozo(crudo, k, t, sizeof t);
		if (!t[0])
			continue;
		if (d[0])
			strncat(d, ", ", cabe - strlen(d) - 1);
		strncat(d, t, cabe - strlen(d) - 1);
	}
	for (char *p = d; *p; p++)
		if (*p == '\n')
			*p = ' ';
}

int vcard_lee64(const char *d, size_t n, Contacto **out)
{
	char *l = malloc(MAX_RENGLON);
	size_t i = 0;
	int nv = 0, cabe = 0, dentro = 0;
	Contacto *v = NULL, *c = NULL;

	*out = NULL;
	if (!l)
		return -1;
	while (renglon(d, n, &i, l)) {
		char nombre[64], par[300], *s = l, *val, *pn;
		size_t k = 0, kp = 0;
		int com = 0, es_qp = 0;

		if (!l[0])
			continue;
		while (*s && *s != ';' && *s != ':' && k + 1 < sizeof nombre)
			nombre[k++] = (char)toupper((unsigned char)*s++);
		nombre[k] = 0;
		while (*s && (com || *s != ':')) {
			if (*s == '"')
				com = !com;
			if (kp + 1 < sizeof par)
				par[kp++] = *s;
			s++;
		}
		par[kp] = 0;
		if (*s != ':')
			continue;
		val = s + 1;
		pn = strrchr(nombre, '.');	/* (el grupo «item1.») */
		pn = pn ? pn + 1 : nombre;
		if (!strcmp(pn, "BEGIN") && !strcasecmp(val, "VCARD")) {
			Contacto *q;

			if (nv >= 50000)
				break;
			if (nv == cabe) {
				cabe = cabe ? cabe * 2 : 8;
				q = realloc(v, (size_t)cabe * sizeof *v);
				if (!q)
					break;
				v = q;
			}
			c = &v[nv++];
			memset(c, 0, sizeof *c);
			dentro = 1;
			continue;
		}
		if (!dentro)
			continue;
		if (!strcmp(pn, "END")) {
			dentro = 0;
			if (!c->uid[0])
				uid_nuevo(c->uid, sizeof c->uid);
			if (!c->nombre[0]) {
				snprintf(c->nombre, sizeof c->nombre, "%s%s%s", c->nombre_pila, c->nombre_pila[0] && c->apellidos[0] ? " " : "",
					 c->apellidos);
				if (!c->nombre[0] && c->correo[0][0])
					snprintf(c->nombre, sizeof c->nombre, "%s", c->correo[0]);
			}
			continue;
		}
		if (strcasestr(par, "QUOTED-PRINTABLE")) {
			qp(val);
			es_qp = 1;
		}
		(void)es_qp;
		if (pn != nombre)
			anade(&c->otras, l);	/* (lo de los grupos, tal cual) */
		else if (!strcmp(pn, "VERSION") || !strcmp(pn, "PRODID"))
			;
		else if (!strcmp(pn, "UID"))
			snprintf(c->uid, sizeof c->uid, "%s", val);
		else if (!strcmp(pn, "FN"))
			sin_escapes(val, c->nombre, sizeof c->nombre);
		else if (!strcmp(pn, "N")) {
			trozo(val, 0, c->apellidos, sizeof c->apellidos);
			trozo(val, 1, c->nombre_pila, sizeof c->nombre_pila);
		} else if (!strcmp(pn, "EMAIL")) {
			for (k = 0; k < VC_MAX && c->correo[k][0]; k++)
				;
			if (k < VC_MAX) {
				sin_escapes(val, c->correo[k], sizeof c->correo[k]);
				snprintf(c->correo_par[k], sizeof c->correo_par[k], "%s", par);
			} else
				anade(&c->otras, l);
		} else if (!strcmp(pn, "TEL")) {
			for (k = 0; k < VC_MAX && c->telefono[k][0]; k++)
				;
			if (k < VC_MAX) {
				sin_escapes(!strncasecmp(val, "tel:", 4) ? val + 4 : val, c->telefono[k], sizeof c->telefono[k]);
				snprintf(c->telefono_par[k], sizeof c->telefono_par[k], "%s", par);
			} else
				anade(&c->otras, l);
		} else if (!strcmp(pn, "ADR") && !c->adr_crudo[0]) {
			snprintf(c->adr_crudo, sizeof c->adr_crudo, "%s", val);
			snprintf(c->adr_par, sizeof c->adr_par, "%s", par);
			direccion_de(val, c->direccion, sizeof c->direccion);
		} else if (!strcmp(pn, "ORG"))
			trozo(val, 0, c->organizacion, sizeof c->organizacion);
		else if (!strcmp(pn, "BDAY"))
			lee_bday(c, val);
		else if (!strcmp(pn, "NOTE")) {
			size_t m = strlen(val) + 1;

			free(c->notas);
			c->notas = malloc(m);
			if (c->notas)
				sin_escapes(val, c->notas, m);
		} else if (!strcmp(pn, "REV"))
			c->modificado = 0;	/* (se rehace al escribir) */
		else
			anade(&c->otras, l);
	}
	free(l);
	*out = v;
	return nv;
}

/* ---- escribir ---- */
typedef struct {
	char *d;
	size_t n, cabe;
} Sal;

static void pon(Sal *s, const char *t, size_t n)
{
	if (s->n + n + 1 > s->cabe) {
		size_t c = (s->cabe + n + 1) * 2;
		char *q = realloc(s->d, c);

		if (!q)
			return;
		s->d = q;
		s->cabe = c;
	}
	memcpy(s->d + s->n, t, n);
	s->n += n;
	s->d[s->n] = 0;
}

static void renglon_sal(Sal *s, const char *t)
{
	size_t n = strlen(t), i = 0, max = 75;

	while (n - i > max) {
		size_t k = max;

		while (k > 1 && ((unsigned char)t[i + k] & 0xC0) == 0x80)
			k--;
		pon(s, t + i, k);
		pon(s, "\r\n ", 3);
		i += k;
		max = 74;
	}
	pon(s, t + i, n - i);
	pon(s, "\r\n", 2);
}

static void con_escapes(const char *v, char *d, size_t cabe, int coma)
{
	size_t k = 0;

	for (; v && *v && k + 3 < cabe; v++) {
		if (*v == '\\' || *v == ';' || (coma && *v == ',')) {
			d[k++] = '\\';
			d[k++] = *v;
		} else if (*v == '\n') {
			d[k++] = '\\';
			d[k++] = 'n';
		} else if (*v != '\r')
			d[k++] = *v;
	}
	d[k] = 0;
}

/* los parámetros de la 2.1 («;INTERNET;HOME», sin «=») a los de la 3.0 («;TYPE=INTERNET,HOME») */
static const char *par30(const char *par, char *d, size_t cabe)
{
	char t[128], tipos[128] = "", otros[128] = "", *q, *sv;

	snprintf(t, sizeof t, "%s", par);
	for (q = strtok_r(t, ";", &sv); q; q = strtok_r(NULL, ";", &sv)) {
		char *dst = strchr(q, '=') ? otros : tipos;

		if (strncasecmp(q, "CHARSET=", 8) == 0 || strncasecmp(q, "ENCODING=", 9) == 0)
			continue;
		if (dst == tipos && tipos[0])
			strncat(tipos, ",", sizeof tipos - strlen(tipos) - 1);
		else if (dst == otros)
			strncat(otros, ";", sizeof otros - strlen(otros) - 1);
		strncat(dst, q, (dst == tipos ? sizeof tipos : sizeof otros) - strlen(dst) - 1);
	}
	snprintf(d, cabe, "%s%s%s", tipos[0] ? ";TYPE=" : "", tipos, otros);
	return d;
}

static void prop(Sal *s, const char *nombre, const char *par, const char *v, int escapa)
{
	size_t m = strlen(v) * 2 + strlen(nombre) + strlen(par) + 8;
	char *t = malloc(m), *e;

	if (!t)
		return;
	e = t + sprintf(t, "%s%s:", nombre, par);
	if (escapa)
		con_escapes(v, e, m - (size_t)(e - t), 1);
	else
		snprintf(e, m - (size_t)(e - t), "%s", v);
	renglon_sal(s, t);
	free(t);
}

char *vcard_escribe64(const Contacto *c, size_t *largo)
{
	Sal s = { 0, 0, 0 };
	char t[700], a[300], b[300];
	int k;

	pon(&s, "BEGIN:VCARD\r\nVERSION:3.0\r\nPRODID:-//Hispa-64//Agenda//ES\r\n", 58);
	prop(&s, "UID", "", c->uid, 0);
	prop(&s, "FN", "", c->nombre[0] ? c->nombre : (c->correo[0][0] ? c->correo[0] : "(sin nombre)"), 1);
	con_escapes(c->apellidos, a, sizeof a, 1);
	con_escapes(c->nombre_pila, b, sizeof b, 1);
	if (!a[0] && !b[0]) {
		/* (sin N: del nombre, lo último son los apellidos... no se sabe: todo de nombre) */
		con_escapes(c->nombre, b, sizeof b, 1);
	}
	snprintf(t, sizeof t, "N:%s;%s;;;", a, b);
	renglon_sal(&s, t);
	for (k = 0; k < VC_MAX; k++)
		if (c->correo[k][0])
			prop(&s, "EMAIL", c->correo_par[k][0] ? par30(c->correo_par[k], a, sizeof a) : ";TYPE=INTERNET", c->correo[k], 1);
	for (k = 0; k < VC_MAX; k++)
		if (c->telefono[k][0])
			prop(&s, "TEL", par30(c->telefono_par[k], a, sizeof a), c->telefono[k], 1);
	if (c->direccion[0]) {
		char ahora_[256];

		direccion_de(c->adr_crudo, ahora_, sizeof ahora_);
		if (c->adr_crudo[0] && !strcmp(ahora_, c->direccion)) {
			snprintf(t, sizeof t, "ADR%s:%s", c->adr_par, c->adr_crudo);
			renglon_sal(&s, t);
		} else {
			con_escapes(c->direccion, a, sizeof a, 1);
			snprintf(t, sizeof t, "ADR:;;%s;;;;", a);
			renglon_sal(&s, t);
		}
	}
	if (c->organizacion[0])
		prop(&s, "ORG", "", c->organizacion, 1);
	if (c->cumple_m) {
		if (c->cumple_a)
			snprintf(t, sizeof t, "BDAY:%04d-%02d-%02d", c->cumple_a, c->cumple_m, c->cumple_d);
		else
			snprintf(t, sizeof t, "BDAY:--%02d%02d", c->cumple_m, c->cumple_d);
		renglon_sal(&s, t);
	}
	if (c->notas && c->notas[0])
		prop(&s, "NOTE", "", c->notas, 1);
	if (c->otras) {
		const char *p = c->otras;

		while (*p) {
			const char *e = strchr(p, '\n');
			size_t k2 = e ? (size_t)(e - p) : strlen(p);
			char *r = malloc(k2 + 1);

			if (r) {
				memcpy(r, p, k2);
				r[k2] = 0;
				renglon_sal(&s, r);
				free(r);
			}
			p += k2 + (e != NULL);
		}
	}
	{
		i64 t0 = c->modificado ? c->modificado : ahora();
		int a2, m2, d2;
		i64 se = t0 % 86400;

		de_numero((int)((t0 - se) / 86400), &d2, &m2, &a2);
		snprintf(t, sizeof t, "REV:%04d%02d%02dT%02d%02d%02dZ", a2, m2, d2, (int)(se / 3600), (int)(se / 60 % 60), (int)(se % 60));
		renglon_sal(&s, t);
	}
	pon(&s, "END:VCARD\r\n", 11);
	*largo = s.n;
	return s.d;
}
