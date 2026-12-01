/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/ical.c - Agenda 64: leer y escribir
 * iCalendar (RFC 5545) y sacar las veces de las citas que se repiten.
 *
 * Lee: las VEVENT (UID, SUMMARY, LOCATION, DESCRIPTION, DTSTART, DTEND,
 * DURATION, RRULE, EXDATE, RECURRENCE-ID, STATUS, LAST-MODIFIED, DTSTAMP)
 * con su primer VALARM (TRIGGER antes del principio, o a una hora); las
 * horas en UTC («Z»), con TZID (las de Europe/Madrid y las de la zona del
 * equipo, con su cambio de hora; UTC) o flotantes (del equipo); los
 * renglones doblados; los «\,» «\;» «\n» «\\». Lo que no entiende de cada
 * VEVENT lo guarda tal cual (otras) y lo vuelve a escribir: así no se pierde
 * lo que pone el móvil (CATEGORIES, ATTENDEE, X-...). Lo hostil, con topes.
 * Escribe: VCALENDAR 2.0 con la VTIMEZONE de Europe/Madrid, DTSTART;TZID=
 * Europe/Madrid (todo el día: VALUE=DATE), RRULE, EXDATE, RECURRENCE-ID,
 * VALARM (ACTION:DISPLAY); renglones de 75 octetos como mucho, en UTF-8 sin
 * partir una letra, con CR LF.
 * Las repeticiones: FREQ (DAILY, WEEKLY, MONTHLY, YEARLY), INTERVAL, COUNT,
 * UNTIL, BYDAY (con número en las mensuales y anuales: 1MO, -1FR),
 * BYMONTHDAY (también negativos), BYMONTH, WKST=MO; las EXDATE y las veces
 * cambiadas (RECURRENCE-ID) se quitan de la serie. BYSETPOS, BYWEEKNO,
 * BYYEARDAY y las de menos de un día (HOURLY...) no: esas citas salen solo
 * la primera vez. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include "agenda.h"

#define MAX_RENGLON 65536
#define MAX_OTRAS (64 * 1024)

void cita_limpia(Cita *c)
{
	free(c->notas);
	free(c->otras);
	c->notas = c->otras = NULL;
}

void cita_copia(Cita *d, const Cita *o)
{
	*d = *o;
	d->notas = o->notas ? strdup(o->notas) : NULL;
	d->otras = o->otras ? strdup(o->otras) : NULL;
}

void uid_nuevo(char *d, int cabe)
{
	unsigned char b[16];
	FILE *f = fopen("/dev/urandom", "rb");
	size_t i;

	if (!f || fread(b, 1, sizeof b, f) != sizeof b) {
		unsigned x = (unsigned)time(NULL) ^ (unsigned)clock();

		for (i = 0; i < sizeof b; i++)
			b[i] = (unsigned char)((x = x * 1103515245u + 12345u) >> 16);
	}
	if (f)
		fclose(f);
	b[6] = (unsigned char)((b[6] & 0x0F) | 0x40);
	b[8] = (unsigned char)((b[8] & 0x3F) | 0x80);
	snprintf(d, (size_t)cabe, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x-hispa64", b[0], b[1], b[2], b[3],
		 b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
}

/* ---- leer ---- */

/* el renglón siguiente ya desdoblado, en «l» (cabe MAX_RENGLON); 0 al acabar */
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

/* el texto con sus escapes, a «d» */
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
	/* (cortado: sin dejar una letra de UTF-8 a medias) */
	if (*v && k) {
		size_t j = k;
		unsigned char c;
		size_t largo_;

		while (j && ((unsigned char)d[j - 1] & 0xC0) == 0x80)
			j--;
		if (j) {
			c = (unsigned char)d[j - 1];
			largo_ = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
			if (k - (j - 1) < largo_)
				k = j - 1;
		}
	}
	d[k] = 0;
}

static int dig(const char *p, int n)
{
	int v = 0, i;

	for (i = 0; i < n; i++) {
		if (p[i] < '0' || p[i] > '9')
			return -1;
		v = v * 10 + p[i] - '0';
	}
	return v;
}

static i64 utc_de(int a, int m, int d, int h, int mi, int s)
{
	return (i64)numero_de_dia(d, m, a) * 86400 + h * 3600 + mi * 60 + s;
}

/* una fecha u hora: 1 con hora (*t, UTC), 2 de todo el día (*t = el número de día), 0 mal */
static int lee_cuando(const char *v, const char *tzid, int es_fecha, i64 *t)
{
	int a, m, d, h, mi, s;

	while (*v == ' ')
		v++;
	a = dig(v, 4);
	m = dig(v + 4, 2);
	d = dig(v + 6, 2);
	if (a < 1 || m < 1 || m > 12 || d < 1 || d > dias_del_mes(m, a))
		return 0;
	if (es_fecha || v[8] != 'T') {
		*t = numero_de_dia(d, m, a);
		return 2;
	}
	h = dig(v + 9, 2);
	mi = dig(v + 11, 2);
	s = dig(v + 13, 2);
	if (h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 60)
		return 0;
	if (v[15] == 'Z' || (tzid && (!strcasecmp(tzid, "UTC") || !strcasecmp(tzid, "Etc/UTC") || !strcasecmp(tzid, "GMT") ||
				      !strcasecmp(tzid, "Z"))))
		*t = utc_de(a, m, d, h, mi, s);
	else
		*t = local_a_utc(a, m, d, h, mi, s);
	return 1;
}

/* una duración («-PT15M», «P1D», «PT1H30M», «P1W») en segundos (con signo) */
static i64 lee_duracion(const char *v, int *bien)
{
	i64 t = 0, n = 0;
	int signo = 1, en_t = 0;

	*bien = 0;
	if (*v == '-' || *v == '+')
		signo = *v++ == '-' ? -1 : 1;
	if (*v++ != 'P')
		return 0;
	for (; *v; v++) {
		if (*v >= '0' && *v <= '9') {
			n = n * 10 + *v - '0';
			continue;
		}
		switch (*v) {
		case 'T': en_t = 1; break;
		case 'W': t += n * 7 * 86400; break;
		case 'D': t += n * 86400; break;
		case 'H': t += n * 3600; break;
		case 'M': t += en_t ? n * 60 : 0; break;
		case 'S': t += n; break;
		default: return 0;
		}
		n = 0;
	}
	*bien = 1;
	return signo * t;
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

/* parte un renglón: nombre (en mayúsculas), los parámetros que interesan y el valor */
typedef struct {
	char nombre[64];
	char tzid[80], valor_t[24], related[12];
	const char *v;
} Partes;

static int parte(char *l, Partes *p)
{
	char *s = l;
	size_t k = 0;
	int com = 0;

	memset(p, 0, sizeof *p);
	while (*s && *s != ';' && *s != ':') {
		if (k + 1 < sizeof p->nombre)
			p->nombre[k++] = (char)toupper((unsigned char)*s);
		s++;
	}
	p->nombre[k] = 0;
	while (*s == ';') {
		char pn[32], pv[96];
		size_t a = 0, b = 0;

		s++;
		while (*s && *s != '=' && *s != ';' && *s != ':') {
			if (a + 1 < sizeof pn)
				pn[a++] = (char)toupper((unsigned char)*s);
			s++;
		}
		pn[a] = 0;
		if (*s == '=') {
			s++;
			com = 0;
			while (*s && (com || (*s != ';' && *s != ':'))) {
				if (*s == '"')
					com = !com;
				else if (b + 1 < sizeof pv)
					pv[b++] = *s;
				s++;
			}
		}
		pv[b] = 0;
		if (!strcmp(pn, "TZID"))
			snprintf(p->tzid, sizeof p->tzid, "%s", pv);
		else if (!strcmp(pn, "VALUE"))
			snprintf(p->valor_t, sizeof p->valor_t, "%s", pv);
		else if (!strcmp(pn, "RELATED"))
			snprintf(p->related, sizeof p->related, "%s", pv);
	}
	if (*s != ':')
		return 0;
	p->v = s + 1;
	return 1;
}

int ical_lee(const char *d, size_t n, Cita **out)
{
	char *l = malloc(MAX_RENGLON);
	size_t i = 0;
	int nv = 0, cabe = 0, en_cal = 0, en_ev = 0, en_alarma = 0, otro = 0, hay_fin, hay_dur, visto_cal = 0;
	Cita *v = NULL, *c = NULL;
	i64 dur = 0, trig = 0, trig_abs = 0;
	int trig_hay = 0, alarma_hecha = 0;

	*out = NULL;
	if (!l)
		return -1;
	hay_fin = hay_dur = 0;
	while (renglon(d, n, &i, l)) {
		Partes p;

		if (!l[0])
			continue;
		if (!parte(l, &p))
			continue;
		if (!strcmp(p.nombre, "BEGIN")) {
			if (!strcasecmp(p.v, "VCALENDAR")) {
				en_cal = visto_cal = 1;
			} else if (en_cal && !en_ev && !otro && !strcasecmp(p.v, "VEVENT")) {
				Cita *q;

				if (nv >= 100000)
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
				c->aviso = -1;
				en_ev = 1;
				hay_fin = hay_dur = 0;
				alarma_hecha = 0;
			} else if (en_ev && !strcasecmp(p.v, "VALARM")) {
				en_alarma = 1;
				trig_hay = 0;
			} else
				otro++;	/* (VTIMEZONE, VTODO, VJOURNAL...: se saltan) */
			continue;
		}
		if (!strcmp(p.nombre, "END")) {
			if (en_alarma && !strcasecmp(p.v, "VALARM")) {
				en_alarma = 0;
				if (trig_hay && !alarma_hecha) {
					alarma_hecha = 1;
					if (trig_hay == 2)
						c->aviso = (int)((c->ini - trig_abs) / 60);
					else
						c->aviso = trig <= 0 ? (int)(-trig / 60) : 0;
					if (c->aviso < 0)
						c->aviso = 0;
				}
			} else if (en_ev && !strcasecmp(p.v, "VEVENT")) {
				en_ev = 0;
				if (!c->todo_dia && !c->ini) {
					/* sin DTSTART: no vale */
					cita_limpia(c);
					nv--;
					continue;
				}
				if (hay_dur) {
					if (c->todo_dia)
						c->dia_fin = c->dia_ini + (int)(dur / 86400 > 0 ? dur / 86400 : 1);
					else
						c->fin = c->ini + dur;
				} else if (!hay_fin) {
					if (c->todo_dia)
						c->dia_fin = c->dia_ini + 1;
					else
						c->fin = c->ini;
				}
				if (c->todo_dia && c->dia_fin <= c->dia_ini)
					c->dia_fin = c->dia_ini + 1;
				if (!c->todo_dia && c->fin < c->ini)
					c->fin = c->ini;
				if (!c->uid[0])
					uid_nuevo(c->uid, sizeof c->uid);
			} else if (!strcasecmp(p.v, "VCALENDAR"))
				en_cal = 0;
			else if (otro)
				otro--;
			continue;
		}
		if (!en_ev || otro)
			continue;
		if (en_alarma) {
			if (!strcmp(p.nombre, "TRIGGER")) {
				int bien;

				if (!strcasecmp(p.valor_t, "DATE-TIME")) {
					if (lee_cuando(p.v, NULL, 0, &trig_abs) == 1)
						trig_hay = 2;
				} else {
					trig = lee_duracion(p.v, &bien);
					if (bien)
						trig_hay = 1;
				}
			}
			continue;
		}
		if (!strcmp(p.nombre, "UID"))
			snprintf(c->uid, sizeof c->uid, "%s", p.v);
		else if (!strcmp(p.nombre, "SUMMARY"))
			sin_escapes(p.v, c->titulo, sizeof c->titulo);
		else if (!strcmp(p.nombre, "LOCATION"))
			sin_escapes(p.v, c->lugar, sizeof c->lugar);
		else if (!strcmp(p.nombre, "DESCRIPTION")) {
			size_t m = strlen(p.v) + 1;

			free(c->notas);
			c->notas = malloc(m);
			if (c->notas)
				sin_escapes(p.v, c->notas, m);
		} else if (!strcmp(p.nombre, "DTSTART")) {
			i64 t;
			int r = lee_cuando(p.v, p.tzid, !strcasecmp(p.valor_t, "DATE"), &t);

			if (r == 2) {
				c->todo_dia = 1;
				c->dia_ini = (int)t;
			} else if (r == 1) {
				c->ini = t;
				c->en_utc = strchr(p.v, 'Z') != NULL || !strcasecmp(p.tzid, "UTC") || !strcasecmp(p.tzid, "Etc/UTC");
			}
		} else if (!strcmp(p.nombre, "DTEND")) {
			i64 t;
			int r = lee_cuando(p.v, p.tzid, !strcasecmp(p.valor_t, "DATE"), &t);

			if (r == 2) {
				c->dia_fin = (int)t;
				hay_fin = 1;
			} else if (r == 1) {
				c->fin = t;
				hay_fin = 1;
			}
		} else if (!strcmp(p.nombre, "DURATION")) {
			int bien;

			dur = lee_duracion(p.v, &bien);
			hay_dur = bien && dur >= 0;
		} else if (!strcmp(p.nombre, "RRULE"))
			snprintf(c->rrule, sizeof c->rrule, "%s", p.v);
		else if (!strcmp(p.nombre, "EXDATE")) {
			/* (varias, separadas por comas) */
			const char *s = p.v;

			while (*s && c->n_ex < MAX_EX) {
				i64 t;
				int r = lee_cuando(s, p.tzid, !strcasecmp(p.valor_t, "DATE"), &t);

				if (r)
					c->ex[c->n_ex++] = t;
				s = strchr(s, ',');
				if (!s)
					break;
				s++;
			}
		} else if (!strcmp(p.nombre, "RECURRENCE-ID")) {
			i64 t;

			if (lee_cuando(p.v, p.tzid, !strcasecmp(p.valor_t, "DATE"), &t))
				c->recur_id = t;
		} else if (!strcmp(p.nombre, "STATUS"))
			snprintf(c->estado, sizeof c->estado, "%s", p.v);
		else if (!strcmp(p.nombre, "LAST-MODIFIED")) {
			i64 t;

			if (lee_cuando(p.v, NULL, 0, &t) == 1)
				c->modificado = t;
		} else if (!strcmp(p.nombre, "DTSTAMP")) {
			i64 t;

			if (!c->modificado && lee_cuando(p.v, NULL, 0, &t) == 1)
				c->modificado = t;
		} else if (!strcmp(p.nombre, "CREATED") || !strcmp(p.nombre, "SEQUENCE") || p.nombre[0] == 0)
			;	/* (se rehacen o no hacen falta) */
		else
			anade(&c->otras, l);
	}
	free(l);
	if (!visto_cal) {
		free(v);
		return -1;
	}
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

/* un renglón lógico, doblado a 75 octetos sin partir una letra, con CR LF */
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

static void con_escapes(const char *v, char *d, size_t cabe)
{
	size_t k = 0;

	for (; v && *v && k + 3 < cabe; v++) {
		if (*v == '\\' || *v == ';' || *v == ',') {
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

static void prop_texto(Sal *s, const char *nombre, const char *v)
{
	size_t m = strlen(v) * 2 + 64;
	char *t = malloc(m + strlen(nombre) + 2), *e;

	if (!t)
		return;
	e = t + sprintf(t, "%s:", nombre);
	con_escapes(v, e, m);
	renglon_sal(s, t);
	free(t);
}

static void hora_local(i64 t, char *d)
{
	int a, m, dd, h, mi, se;

	utc_a_local(t, &a, &m, &dd, &h, &mi, &se);
	sprintf(d, "%04d%02d%02dT%02d%02d%02d", a, m, dd, h, mi, se);
}

static void hora_utc(i64 t, char *d)
{
	int a, m, dd;
	i64 s = t % 86400;

	if (s < 0)
		s += 86400;
	de_numero((int)((t - s) / 86400), &dd, &m, &a);
	sprintf(d, "%04d%02d%02dT%02d%02d%02dZ", a, m, dd, (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
}

static void fecha(int n, char *d)
{
	int a, m, dd;

	de_numero(n, &dd, &m, &a);
	sprintf(d, "%04d%02d%02d", a, m, dd);
}

static const char *const VTZ =
	"BEGIN:VTIMEZONE\r\nTZID:Europe/Madrid\r\n"
	"BEGIN:DAYLIGHT\r\nTZOFFSETFROM:+0100\r\nTZOFFSETTO:+0200\r\nTZNAME:CEST\r\nDTSTART:19700329T020000\r\n"
	"RRULE:FREQ=YEARLY;BYMONTH=3;BYDAY=-1SU\r\nEND:DAYLIGHT\r\n"
	"BEGIN:STANDARD\r\nTZOFFSETFROM:+0200\r\nTZOFFSETTO:+0100\r\nTZNAME:CET\r\nDTSTART:19701025T030000\r\n"
	"RRULE:FREQ=YEARLY;BYMONTH=10;BYDAY=-1SU\r\nEND:STANDARD\r\nEND:VTIMEZONE\r\n";

char *ical_escribe(const Cita *v, int n, size_t *largo)
{
	Sal s = { 0, 0, 0 };
	char t[600], a[40];
	int i, j;

	{
		static const char *const cab = "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Hispa-64//Agenda " AGENDA_VERSION "//ES\r\nCALSCALE:GREGORIAN\r\n";

		pon(&s, cab, strlen(cab));
	}
	{
		int hay_hora = 0;

		for (i = 0; i < n; i++)
			hay_hora |= !v[i].todo_dia;
		if (hay_hora)
			pon(&s, VTZ, strlen(VTZ));
	}
	for (i = 0; i < n; i++) {
		const Cita *c = &v[i];

		pon(&s, "BEGIN:VEVENT\r\n", 14);
		snprintf(t, sizeof t, "UID:%s", c->uid);
		renglon_sal(&s, t);
		hora_utc(c->modificado ? c->modificado : ahora(), a);
		snprintf(t, sizeof t, "DTSTAMP:%s", a);
		renglon_sal(&s, t);
		snprintf(t, sizeof t, "LAST-MODIFIED:%s", a);
		renglon_sal(&s, t);
		if (c->todo_dia) {
			fecha(c->dia_ini, a);
			snprintf(t, sizeof t, "DTSTART;VALUE=DATE:%s", a);
			renglon_sal(&s, t);
			fecha(c->dia_fin > c->dia_ini ? c->dia_fin : c->dia_ini + 1, a);
			snprintf(t, sizeof t, "DTEND;VALUE=DATE:%s", a);
			renglon_sal(&s, t);
		} else if (c->en_utc) {
			hora_utc(c->ini, a);
			snprintf(t, sizeof t, "DTSTART:%s", a);
			renglon_sal(&s, t);
			if (c->fin > c->ini) {
				hora_utc(c->fin, a);
				snprintf(t, sizeof t, "DTEND:%s", a);
				renglon_sal(&s, t);
			}
		} else {
			hora_local(c->ini, a);
			snprintf(t, sizeof t, "DTSTART;TZID=Europe/Madrid:%s", a);
			renglon_sal(&s, t);
			if (c->fin > c->ini) {	/* (sin duración: sin DTEND, que debe ser después) */
				hora_local(c->fin, a);
				snprintf(t, sizeof t, "DTEND;TZID=Europe/Madrid:%s", a);
				renglon_sal(&s, t);
			}
		}
		if (c->recur_id) {
			if (c->todo_dia) {
				fecha((int)c->recur_id, a);
				snprintf(t, sizeof t, "RECURRENCE-ID;VALUE=DATE:%s", a);
			} else {
				hora_local(c->recur_id, a);
				snprintf(t, sizeof t, "RECURRENCE-ID;TZID=Europe/Madrid:%s", a);
			}
			renglon_sal(&s, t);
		}
		if (c->titulo[0])
			prop_texto(&s, "SUMMARY", c->titulo);
		if (c->lugar[0])
			prop_texto(&s, "LOCATION", c->lugar);
		if (c->notas && c->notas[0])
			prop_texto(&s, "DESCRIPTION", c->notas);
		if (c->estado[0]) {
			snprintf(t, sizeof t, "STATUS:%s", c->estado);
			renglon_sal(&s, t);
		}
		if (c->rrule[0]) {
			snprintf(t, sizeof t, "RRULE:%s", c->rrule);
			renglon_sal(&s, t);
		}
		for (j = 0; j < c->n_ex; j++) {
			if (c->todo_dia) {
				fecha((int)c->ex[j], a);
				snprintf(t, sizeof t, "EXDATE;VALUE=DATE:%s", a);
			} else {
				hora_local(c->ex[j], a);
				snprintf(t, sizeof t, "EXDATE;TZID=Europe/Madrid:%s", a);
			}
			renglon_sal(&s, t);
		}
		if (c->otras) {
			const char *p = c->otras;

			while (*p) {
				const char *e = strchr(p, '\n');
				size_t k = e ? (size_t)(e - p) : strlen(p);
				char *r = malloc(k + 1);

				if (r) {
					memcpy(r, p, k);
					r[k] = 0;
					renglon_sal(&s, r);
					free(r);
				}
				p += k + (e != NULL);
			}
		}
		if (c->aviso >= 0) {
			pon(&s, "BEGIN:VALARM\r\nACTION:DISPLAY\r\n", 30);
			prop_texto(&s, "DESCRIPTION", c->titulo[0] ? c->titulo : "Aviso");
			if (c->aviso % 1440 == 0 && c->aviso)
				snprintf(t, sizeof t, "TRIGGER:-P%dD", c->aviso / 1440);
			else
				snprintf(t, sizeof t, "TRIGGER:-PT%dM", c->aviso);
			renglon_sal(&s, t);
			pon(&s, "END:VALARM\r\n", 12);
		}
		pon(&s, "END:VEVENT\r\n", 12);
	}
	pon(&s, "END:VCALENDAR\r\n", 15);
	*largo = s.n;
	return s.d;
}

/* ---- las repeticiones ---- */
typedef struct {
	int freq;		/* 0 nada, 1 diaria, 2 semanal, 3 mensual, 4 anual */
	int intervalo, cuenta;
	int hay_hasta;
	i64 hasta;		/* (UTC; o el día si hasta_dia) */
	int hasta_dia;
	int byday[32][2], n_byday;	/* (orden, día de la semana 0=lunes) */
	int bymd[32], n_bymd;
	int bymes[12], n_bymes;
	int raro;		/* algo que no se sabe: solo la primera vez */
} Regla;

static int dia_sem(const char *s)
{
	static const char *const n[7] = { "MO", "TU", "WE", "TH", "FR", "SA", "SU" };
	int i;

	for (i = 0; i < 7; i++)
		if (!strncasecmp(s, n[i], 2))
			return i;
	return -1;
}

static void lee_regla(const char *r, Regla *g)
{
	char t[256], *p, *sv;

	memset(g, 0, sizeof *g);
	g->intervalo = 1;
	snprintf(t, sizeof t, "%s", r);
	for (p = strtok_r(t, ";", &sv); p; p = strtok_r(NULL, ";", &sv)) {
		char *v = strchr(p, '=');

		if (!v)
			continue;
		*v++ = 0;
		if (!strcasecmp(p, "FREQ")) {
			g->freq = !strcasecmp(v, "DAILY") ? 1 : !strcasecmp(v, "WEEKLY") ? 2 : !strcasecmp(v, "MONTHLY") ? 3 :
				  !strcasecmp(v, "YEARLY") ? 4 : 0;
			if (!g->freq)
				g->raro = 1;
		} else if (!strcasecmp(p, "INTERVAL")) {
			g->intervalo = atoi(v);
			if (g->intervalo < 1 || g->intervalo > 1000)
				g->intervalo = 1;
		} else if (!strcasecmp(p, "COUNT")) {
			g->cuenta = atoi(v);
			if (g->cuenta < 1)
				g->cuenta = 1;
		} else if (!strcasecmp(p, "UNTIL")) {
			int k = lee_cuando(v, NULL, 0, &g->hasta);

			g->hay_hasta = k != 0;
			g->hasta_dia = k == 2;
		} else if (!strcasecmp(p, "BYDAY")) {
			char *q, *s2;

			for (q = strtok_r(v, ",", &s2); q && g->n_byday < 32; q = strtok_r(NULL, ",", &s2)) {
				int o = 0, sg = 1, w;

				if (*q == '-' || *q == '+')
					sg = *q++ == '-' ? -1 : 1;
				while (*q >= '0' && *q <= '9')
					o = o * 10 + *q++ - '0';
				w = dia_sem(q);
				if (w < 0 || o > 53)
					continue;
				g->byday[g->n_byday][0] = sg * o;
				g->byday[g->n_byday][1] = w;
				g->n_byday++;
			}
		} else if (!strcasecmp(p, "BYMONTHDAY")) {
			char *q, *s2;

			for (q = strtok_r(v, ",", &s2); q && g->n_bymd < 32; q = strtok_r(NULL, ",", &s2)) {
				int d = atoi(q);

				if (d && d >= -31 && d <= 31)
					g->bymd[g->n_bymd++] = d;
			}
		} else if (!strcasecmp(p, "BYMONTH")) {
			char *q, *s2;

			for (q = strtok_r(v, ",", &s2); q && g->n_bymes < 12; q = strtok_r(NULL, ",", &s2)) {
				int m = atoi(q);

				if (m >= 1 && m <= 12)
					g->bymes[g->n_bymes++] = m;
			}
		} else if (!strcasecmp(p, "WKST") || !strcasecmp(p, "RSCALE"))
			;
		else
			g->raro = 1;	/* BYSETPOS, BYWEEKNO, BYYEARDAY, BYHOUR... */
	}
}

static int en_meses(const Regla *g, int m)
{
	int i;

	if (!g->n_bymes)
		return 1;
	for (i = 0; i < g->n_bymes; i++)
		if (g->bymes[i] == m)
			return 1;
	return 0;
}

static int cmp_int(const void *a, const void *b)
{
	return *(const int *)a - *(const int *)b;
}

/* los días de un mes que casan con BYMONTHDAY/BYDAY (o el día «d0»): cuántos */
static int dias_mes(const Regla *g, int m, int a, int d0, int *v, int cabe)
{
	int n = 0, dm = dias_del_mes(m, a), i, d, primero = numero_de_dia(1, m, a);

	if (g->n_bymd) {
		for (i = 0; i < g->n_bymd; i++) {
			d = g->bymd[i] > 0 ? g->bymd[i] : dm + 1 + g->bymd[i];
			if (d >= 1 && d <= dm)
				if (n < cabe) v[n++] = primero + d - 1;
		}
		if (g->n_byday) {	/* (las dos: los que casan con las dos) */
			int k = 0, j;

			for (i = 0; i < n; i++)
				for (j = 0; j < g->n_byday; j++)
					if (dsem(v[i]) == g->byday[j][1]) {
						v[k++] = v[i];
						break;
					}
			n = k;
		}
	} else if (g->n_byday) {
		for (i = 0; i < g->n_byday; i++) {
			int o = g->byday[i][0], w = g->byday[i][1];
			int pri = primero + (w - dsem(primero) + 7) % 7;	/* el primer «w» del mes */

			if (o == 0) {
				for (d = pri; d < primero + dm; d += 7)
					if (n < cabe) v[n++] = d;
			} else if (o > 0) {
				d = pri + 7 * (o - 1);
				if (d < primero + dm)
					if (n < cabe) v[n++] = d;
			} else {
				int ult = pri + 7 * ((primero + dm - 1 - pri) / 7);

				d = ult + 7 * (o + 1);
				if (d >= primero)
					if (n < cabe) v[n++] = d;
			}
		}
	} else if (d0 <= dm)
		if (n < cabe) v[n++] = primero + d0 - 1;
	qsort(v, (size_t)n, sizeof *v, cmp_int);
	return n;
}

typedef struct {
	Vez *v;
	int n, cabe;
} Lista;

static void mete(Lista *l, const Vez *z)
{
	if (l->n == l->cabe) {
		int c = l->cabe ? l->cabe * 2 : 64;
		Vez *q = realloc(l->v, (size_t)c * sizeof *q);

		if (!q)
			return;
		l->v = q;
		l->cabe = c;
	}
	l->v[l->n++] = *z;
}

/* ¿tiene esa vez una cita que la cambia (otra con el mismo uid y ese RECURRENCE-ID)? */
static int cambiada(const Cita *todas, int n, const Cita *c, i64 id)
{
	int i;

	for (i = 0; i < n; i++)
		if (todas[i].recur_id == id && &todas[i] != c && !strcmp(todas[i].uid, c->uid) &&
		    !strcmp(todas[i].calendario, c->calendario))
			return 1;
	return 0;
}

static int excluida(const Cita *c, i64 id)
{
	int i;

	for (i = 0; i < c->n_ex; i++)
		if (c->ex[i] == id)
			return 1;
	return 0;
}

static void vez_de(const Cita *c, int dia, Vez *z)
{
	memset(z, 0, sizeof *z);
	z->c = c;
	if (c->todo_dia) {
		z->dia_ini = dia;
		z->dia_fin = dia + (c->dia_fin - c->dia_ini);
		z->ini = inicio_dia(z->dia_ini);
		z->fin = inicio_dia(z->dia_fin);
		z->id_vez = dia;
	} else if (c->en_utc) {
		i64 seg = c->ini % 86400;

		if (seg < 0)
			seg += 86400;
		z->ini = (i64)dia * 86400 + seg;
		z->fin = z->ini + (c->fin - c->ini);
		z->id_vez = z->ini;
		z->dia_ini = dia_local(z->ini);
	} else {
		int a, m, d, h, mi, s;
		int ad, md, dd;

		utc_a_local(c->ini, &a, &m, &d, &h, &mi, &s);
		de_numero(dia, &dd, &md, &ad);
		z->ini = local_a_utc(ad, md, dd, h, mi, s);
		z->fin = z->ini + (c->fin - c->ini);
		z->id_vez = z->ini;
		z->dia_ini = dia;
	}
}

static void expande(const Cita *todas, int n, const Cita *c, i64 desde, i64 hasta, Lista *l)
{
	Regla g;
	int s0, d0, m0, a0, k, hechas = 0, fin = 0, dur_dias;
	int cand[400], nc, i;
	int hasta_dia = dia_local(hasta) + 1;

	lee_regla(c->rrule, &g);
	s0 = c->todo_dia ? c->dia_ini : c->en_utc ? (int)((c->ini - ((c->ini % 86400) + 86400) % 86400) / 86400) : dia_local(c->ini);
	de_numero(s0, &d0, &m0, &a0);
	dur_dias = c->todo_dia ? c->dia_fin - c->dia_ini : (int)((c->fin - c->ini) / 86400) + 1;
	if (g.raro || !g.freq) {
		Vez z;

		vez_de(c, s0, &z);
		if (z.ini < hasta && (z.fin > desde || (z.fin == z.ini && z.ini >= desde)))
			mete(l, &z);
		return;
	}
	for (k = 0; !fin && k < 400000; k++) {
		int inicio_periodo;

		nc = 0;
		switch (g.freq) {
		case 1: {
			int d = s0 + k * g.intervalo, dd, mm, aa;

			inicio_periodo = d;
			de_numero(d, &dd, &mm, &aa);
			if (!en_meses(&g, mm))
				break;
			if (g.n_bymd) {
				int ok = 0;

				for (i = 0; i < g.n_bymd; i++)
					ok |= g.bymd[i] == dd || dias_del_mes(mm, aa) + 1 + g.bymd[i] == dd;
				if (!ok)
					break;
			}
			if (g.n_byday) {
				int ok = 0;

				for (i = 0; i < g.n_byday; i++)
					ok |= g.byday[i][1] == dsem(d);
				if (!ok)
					break;
			}
			cand[nc++] = d;
			break;
		}
		case 2: {
			int semana = s0 - dsem(s0) + 7 * k * g.intervalo;

			inicio_periodo = semana;
			if (g.n_byday)
				for (i = 0; i < g.n_byday; i++)
					cand[nc++] = semana + g.byday[i][1];
			else
				cand[nc++] = semana + dsem(s0);
			qsort(cand, (size_t)nc, sizeof cand[0], cmp_int);
			if (g.n_bymes) {
				int j = 0, dd, mm, aa;

				for (i = 0; i < nc; i++) {
					de_numero(cand[i], &dd, &mm, &aa);
					if (en_meses(&g, mm))
						cand[j++] = cand[i];
				}
				nc = j;
			}
			break;
		}
		case 3: {
			int mm = m0 - 1 + k * g.intervalo, aa = a0 + mm / 12;

			mm = mm % 12 + 1;
			inicio_periodo = numero_de_dia(1, mm, aa);
			if (en_meses(&g, mm))
				nc = dias_mes(&g, mm, aa, d0, cand, 400);
			break;
		}
		default: {
			int aa = a0 + k * g.intervalo, mm;

			inicio_periodo = numero_de_dia(1, 1, aa);
			for (mm = 1; mm <= 12; mm++) {
				if (g.n_bymes ? !en_meses(&g, mm) : mm != m0)
					continue;
				if (!g.n_bymd && !g.n_byday && mm == 2 && d0 == 29 && !bisiesto(aa))
					continue;
				nc += dias_mes(&g, mm, aa, d0, cand + nc, 400 - nc);
				if (nc > 360)
					break;
			}
			break;
		}
		}
		if (inicio_periodo > hasta_dia && !g.cuenta)
			break;
		for (i = 0; i < nc; i++) {
			Vez z;

			if (cand[i] < s0)
				continue;
			vez_de(c, cand[i], &z);
			if (g.hay_hasta && (g.hasta_dia ? cand[i] > (int)g.hasta : z.ini > g.hasta)) {
				fin = 1;
				break;
			}
			if (g.cuenta && hechas >= g.cuenta) {
				fin = 1;
				break;
			}
			hechas++;
			if (cand[i] > hasta_dia) {
				fin = 1;
				break;
			}
			if (cand[i] + dur_dias < dia_local(desde) - 1)
				continue;
			if (excluida(c, z.id_vez) || cambiada(todas, n, c, z.id_vez))
				continue;
			if (z.ini < hasta && (z.fin > desde || (z.fin == z.ini && z.ini >= desde)))
				mete(l, &z);
		}
	}
}

static int cmp_vez(const void *a, const void *b)
{
	const Vez *x = a, *y = b;

	int dx = x->c->todo_dia ? x->dia_ini : dia_local(x->ini), dy = y->c->todo_dia ? y->dia_ini : dia_local(y->ini);

	if (dx != dy)
		return dx < dy ? -1 : 1;
	if (x->c->todo_dia != y->c->todo_dia)
		return x->c->todo_dia ? -1 : 1;
	return x->ini < y->ini ? -1 : x->ini > y->ini ? 1 : strcmp(x->c->titulo, y->c->titulo);
}

int veces_entre(const Cita *c, int n, i64 desde, i64 hasta, Vez **v)
{
	Lista l = { 0, 0, 0 };
	int i;

	for (i = 0; i < n; i++) {
		const Cita *x = &c[i];

		if (!strcasecmp(x->estado, "CANCELLED"))
			continue;
		if (x->rrule[0] && !x->recur_id)
			expande(c, n, x, desde, hasta, &l);
		else {
			Vez z;

			memset(&z, 0, sizeof z);
			z.c = x;
			if (x->todo_dia) {
				z.dia_ini = x->dia_ini;
				z.dia_fin = x->dia_fin;
				z.ini = inicio_dia(x->dia_ini);
				z.fin = inicio_dia(x->dia_fin);
				z.id_vez = x->recur_id ? x->recur_id : x->dia_ini;
			} else {
				z.ini = x->ini;
				z.fin = x->fin;
				z.dia_ini = dia_local(x->ini);
				z.id_vez = x->recur_id ? x->recur_id : x->ini;
			}
			if (z.ini < hasta && (z.fin > desde || (z.fin == z.ini && z.ini >= desde)))
				mete(&l, &z);
		}
	}
	if (l.n)
		qsort(l.v, (size_t)l.n, sizeof *l.v, cmp_vez);
	*v = l.v;
	return l.n;
}
