/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/almacen.c - Agenda 64: dónde se guarda todo.
 *
 *   $HOME/.config/agenda/            (0700; sin casa, /tmp/agenda-UID;
 *                                     $AGENDA_DATOS/agenda en las pruebas)
 *     ajustes.txt                    comunidad=, municipio=, vista=
 *     FESTIVOS.TXT                   los festivos propios (como en Pentium)
 *     cuenta.txt                     (0600) el servidor CalDAV/CardDAV
 *     avisos.txt                     lo pospuesto y lo hecho (el vigía)
 *     conflictos.txt                 lo que la sincronización ha tenido que decidir
 *     <calendario>/calendario.txt    nombre=, color=, simbolo=, href=, ctag=
 *     <calendario>/<uid>.ics         una cita (y sus veces cambiadas) por archivo
 *     <calendario>/.etags            archivo|href|etag|mtime (lo de la sincronización)
 *   $HOME/.config/contactos/<uid>.vcf   un contacto por archivo (vCard 3.0;
 *                                     el Correo los lee para completar)
 *     .etags                         como los de los calendarios
 * Es un «vdir» (como el de vdirsyncer): cada cosa, su archivo; lo que se
 * cambia aquí se nota por su fecha y lo que se borra, porque falta. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "agenda.h"

Calendario cals[MAX_CALENDARIOS];
int n_cals;
Cita *citas;
int n_citas;
static int cabe_citas;
Contacto *contactos;
int n_contactos;
static int cabe_contactos;
int vista_guardada = 2;

static char dir_ag[400], dir_co[400];

static const char *base(const char *nombre, char *d, size_t cabe)
{
	const char *e = getenv("AGENDA_DATOS"), *h = getenv("HOME");
	char c[400];

	if (e && e[0]) {
		mkdir(e, 0700);
		snprintf(d, cabe, "%s/%s", e, nombre);
	} else if (h && h[0] && strcmp(h, "/") && access(h, W_OK) == 0) {
		snprintf(c, sizeof c, "%s/.config", h);
		mkdir(c, 0700);
		snprintf(d, cabe, "%s/%s", c, nombre);
	} else
		snprintf(d, cabe, "/tmp/%s-%u", nombre, (unsigned)getuid());
	mkdir(d, 0700);
	return d;
}

const char *carpeta_agenda(void)
{
	return dir_ag[0] ? dir_ag : base("agenda", dir_ag, sizeof dir_ag);
}

const char *carpeta_contactos(void)
{
	return dir_co[0] ? dir_co : base("contactos", dir_co, sizeof dir_co);
}

char *lee_archivo(const char *ruta, size_t *n)
{
	FILE *f = fopen(ruta, "rb");
	char *d;
	long l;

	*n = 0;
	if (!f)
		return NULL;
	if (fseek(f, 0, SEEK_END) || (l = ftell(f)) < 0 || l > 64L * 1024 * 1024) {
		fclose(f);
		return NULL;
	}
	rewind(f);
	d = malloc((size_t)l + 1);
	if (d && fread(d, 1, (size_t)l, f) != (size_t)l) {
		free(d);
		d = NULL;
	}
	fclose(f);
	if (!d)
		return NULL;
	d[l] = 0;
	*n = (size_t)l;
	return d;
}

int escribe_archivo(const char *ruta, const char *d, size_t n)
{
	char t[600];
	int fd;
	size_t k = 0;

	snprintf(t, sizeof t, "%s.nuevo", ruta);
	fd = open(t, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0)
		return -1;
	while (k < n) {
		ssize_t r = write(fd, d + k, n - k);

		if (r <= 0) {
			close(fd);
			unlink(t);
			return -1;
		}
		k += (size_t)r;
	}
	fsync(fd);
	if (close(fd) || rename(t, ruta)) {
		unlink(t);
		return -1;
	}
	return 0;
}

/* un nombre de archivo de un uid (lo raro, «_»; si es largo, cortado con su resumen) */
static void archivo_de(const char *uid, const char *ext, char *d, size_t cabe)
{
	char t[100];
	size_t k = 0;
	unsigned h = 5381;
	const char *p;

	for (p = uid; *p; p++) {
		h = h * 33 + (unsigned char)*p;
		if (k < 64) {
			int bien = (isalnum((unsigned char)*p) || *p == '-' || *p == '_' || *p == '@' || *p == '.') && !(k == 0 && *p == '.');

			t[k++] = bien ? *p : '_';
		}
	}
	t[k] = 0;
	if (strlen(uid) > 64)
		snprintf(d, cabe, "%s-%08x%s", t, h, ext);
	else
		snprintf(d, cabe, "%s%s", t[0] ? t : "sin-uid", ext);
}

static void valor(const char *t, const char *k, char *d, size_t cabe)
{
	size_t n = strlen(k);
	const char *p = t;

	d[0] = 0;
	while (p && *p) {
		if (!strncmp(p, k, n) && p[n] == '=') {
			size_t j = 0;

			p += n + 1;
			while (*p && *p != '\n' && *p != '\r' && j + 1 < cabe)
				d[j++] = *p++;
			d[j] = 0;
			return;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
}

/* ---- los calendarios ---- */
static const uint32_t colores[] = { 0x1F5FC4, 0xB3261E, 0x2E7D32, 0x8E24AA, 0xC25E00, 0x00796B, 0x5D4037, 0x37474F };
static const char *const simbolos[] = { "●", "■", "▲", "◆", "▼", "◉", "▣", "◎" };

int almacen_cal(const char *carpeta)
{
	int i;

	for (i = 0; i < n_cals; i++)
		if (!strcmp(cals[i].carpeta, carpeta))
			return i;
	return -1;
}

int almacen_guarda_cal(int k)
{
	char r[600], t[1200];
	Calendario *c = &cals[k];

	snprintf(r, sizeof r, "%s/%s/calendario.txt", carpeta_agenda(), c->carpeta);
	snprintf(t, sizeof t, "nombre=%s\ncolor=%06X\nsimbolo=%s\nhref=%s\nctag=%s\nvisible=%d\n", c->nombre, c->color, c->simbolo, c->href,
		 c->ctag, c->visible);
	return escribe_archivo(r, t, strlen(t));
}

int almacen_nuevo_cal(const char *carpeta, const char *nombre)
{
	char r[600];
	Calendario *c;
	int k = almacen_cal(carpeta);

	if (k >= 0)
		return k;
	if (n_cals >= MAX_CALENDARIOS)
		return -1;
	snprintf(r, sizeof r, "%s/%s", carpeta_agenda(), carpeta);
	if (mkdir(r, 0700) && errno != EEXIST)
		return -1;
	c = &cals[n_cals];
	memset(c, 0, sizeof *c);
	snprintf(c->carpeta, sizeof c->carpeta, "%s", carpeta);
	snprintf(c->nombre, sizeof c->nombre, "%s", nombre);
	c->color = colores[n_cals % 8];
	snprintf(c->simbolo, sizeof c->simbolo, "%s", simbolos[n_cals % 8]);
	c->visible = 1;
	n_cals++;
	almacen_guarda_cal(n_cals - 1);
	return n_cals - 1;
}

static Cita *hueco_cita(void)
{
	if (n_citas == cabe_citas) {
		int c = cabe_citas ? cabe_citas * 2 : 64;
		Cita *q = realloc(citas, (size_t)c * sizeof *q);

		if (!q)
			return NULL;
		citas = q;
		cabe_citas = c;
	}
	memset(&citas[n_citas], 0, sizeof citas[0]);
	return &citas[n_citas++];
}

static void lee_cal(const char *carpeta)
{
	char r[600], *t;
	size_t n;
	DIR *d;
	struct dirent *e;
	Calendario *c;
	char col[16];

	if (n_cals >= MAX_CALENDARIOS)
		return;
	c = &cals[n_cals];
	memset(c, 0, sizeof *c);
	snprintf(c->carpeta, sizeof c->carpeta, "%s", carpeta);
	snprintf(r, sizeof r, "%s/%s/calendario.txt", carpeta_agenda(), carpeta);
	t = lee_archivo(r, &n);
	snprintf(c->nombre, sizeof c->nombre, "%s", carpeta);
	c->color = colores[n_cals % 8];
	snprintf(c->simbolo, sizeof c->simbolo, "%s", simbolos[n_cals % 8]);
	c->visible = 1;
	if (t) {
		char v[400];

		valor(t, "nombre", v, sizeof v);
		if (v[0])
			snprintf(c->nombre, sizeof c->nombre, "%s", v);
		valor(t, "color", col, sizeof col);
		if (col[0])
			c->color = (uint32_t)strtoul(col, NULL, 16) & 0xFFFFFF;
		valor(t, "simbolo", v, sizeof v);
		if (v[0])
			snprintf(c->simbolo, sizeof c->simbolo, "%s", v);
		valor(t, "href", c->href, sizeof c->href);
		valor(t, "ctag", c->ctag, sizeof c->ctag);
		valor(t, "visible", v, sizeof v);
		if (v[0])
			c->visible = atoi(v);
		free(t);
	}
	n_cals++;
	snprintf(r, sizeof r, "%s/%s", carpeta_agenda(), carpeta);
	d = opendir(r);
	if (!d)
		return;
	while ((e = readdir(d))) {
		size_t l = strlen(e->d_name);
		char rr[900], *dat;
		Cita *v;
		int k, i;

		if (l < 5 || strcasecmp(e->d_name + l - 4, ".ics") || e->d_name[0] == '.')
			continue;
		snprintf(rr, sizeof rr, "%s/%s", r, e->d_name);
		dat = lee_archivo(rr, &n);
		if (!dat)
			continue;
		k = ical_lee(dat, n, &v);
		free(dat);
		for (i = 0; i < k; i++) {
			Cita *x = hueco_cita();

			if (!x) {
				cita_limpia(&v[i]);
				continue;
			}
			*x = v[i];
			snprintf(x->calendario, sizeof x->calendario, "%s", carpeta);
			snprintf(x->archivo, sizeof x->archivo, "%s", e->d_name);
		}
		free(v);
	}
	closedir(d);
}

static Contacto *hueco_contacto(void)
{
	if (n_contactos == cabe_contactos) {
		int c = cabe_contactos ? cabe_contactos * 2 : 64;
		Contacto *q = realloc(contactos, (size_t)c * sizeof *q);

		if (!q)
			return NULL;
		contactos = q;
		cabe_contactos = c;
	}
	memset(&contactos[n_contactos], 0, sizeof contactos[0]);
	return &contactos[n_contactos++];
}

static int cmp_contacto(const void *a, const void *b)
{
	return strcasecmp(((const Contacto *)a)->nombre, ((const Contacto *)b)->nombre);
}

static void lee_contactos(void)
{
	DIR *d = opendir(carpeta_contactos());
	struct dirent *e;

	if (!d)
		return;
	while ((e = readdir(d))) {
		size_t l = strlen(e->d_name), n;
		char r[900], *dat;
		Contacto *v;
		int k, i;

		if (l < 5 || strcasecmp(e->d_name + l - 4, ".vcf") || e->d_name[0] == '.')
			continue;
		snprintf(r, sizeof r, "%s/%s", carpeta_contactos(), e->d_name);
		dat = lee_archivo(r, &n);
		if (!dat)
			continue;
		k = vcard_lee64(dat, n, &v);
		free(dat);
		for (i = 0; i < k; i++) {
			Contacto *x = hueco_contacto();

			if (!x) {
				contacto_limpia(&v[i]);
				continue;
			}
			*x = v[i];
			snprintf(x->archivo, sizeof x->archivo, "%s", k == 1 ? e->d_name : "");
		}
		free(v);
		if (k > 1) {
			/* (varios en un archivo, de importar: uno por archivo) */
			for (i = n_contactos - k; i < n_contactos; i++) {
				char *d2;
				size_t l2;
				char r2[900];

				archivo_de(contactos[i].uid, ".vcf", contactos[i].archivo, sizeof contactos[i].archivo);
				d2 = vcard_escribe64(&contactos[i], &l2);
				snprintf(r2, sizeof r2, "%s/%s", carpeta_contactos(), contactos[i].archivo);
				if (d2)
					escribe_archivo(r2, d2, l2);
				free(d2);
			}
			for (i = n_contactos - k; i < n_contactos && strcmp(contactos[i].archivo, e->d_name); i++)
				;
			if (i == n_contactos)
				unlink(r);
		}
	}
	closedir(d);
	if (n_contactos > 1)
		qsort(contactos, (size_t)n_contactos, sizeof *contactos, cmp_contacto);
}

void almacen_suelta(void)
{
	int i;

	for (i = 0; i < n_citas; i++)
		cita_limpia(&citas[i]);
	for (i = 0; i < n_contactos; i++)
		contacto_limpia(&contactos[i]);
	free(citas);
	free(contactos);
	citas = NULL;
	contactos = NULL;
	n_citas = cabe_citas = n_contactos = cabe_contactos = n_cals = 0;
}

static void lee_ajustes(void)
{
	char r[600], v[64], *t;
	size_t n;
	int c, m;

	festivos_cual(&c, &m);
	snprintf(r, sizeof r, "%s/ajustes.txt", carpeta_agenda());
	t = lee_archivo(r, &n);
	if (t) {
		valor(t, "comunidad", v, sizeof v);
		if (v[0])
			c = atoi(v);
		valor(t, "municipio", v, sizeof v);
		if (v[0])
			m = atoi(v);
		valor(t, "vista", v, sizeof v);
		if (v[0])
			vista_guardada = atoi(v);
		free(t);
	}
	festivos_elige(c, m);
	snprintf(r, sizeof r, "%s/FESTIVOS.TXT", carpeta_agenda());
	t = lee_archivo(r, &n);
	festivos_propios(t);
	free(t);
}

void ajustes_agenda_guarda(void)
{
	char r[600], t[200];
	int c, m;

	festivos_cual(&c, &m);
	snprintf(r, sizeof r, "%s/ajustes.txt", carpeta_agenda());
	snprintf(t, sizeof t, "comunidad=%d\nmunicipio=%d\nvista=%d\n", c, m, vista_guardada);
	escribe_archivo(r, t, strlen(t));
}

static int cmp_cal(const void *a, const void *b)
{
	return strcmp(((const Calendario *)a)->carpeta, ((const Calendario *)b)->carpeta);
}

int almacen_lee(void)
{
	DIR *d;
	struct dirent *e;
	char nombres[MAX_CALENDARIOS][64];
	int n = 0, i;

	almacen_suelta();
	lee_ajustes();
	d = opendir(carpeta_agenda());
	if (d) {
		while ((e = readdir(d)) && n < MAX_CALENDARIOS) {
			char r[700];
			struct stat st;

			if (e->d_name[0] == '.' || strlen(e->d_name) >= 64)
				continue;
			snprintf(r, sizeof r, "%s/%s", carpeta_agenda(), e->d_name);
			if (!stat(r, &st) && S_ISDIR(st.st_mode))
				snprintf(nombres[n++], 64, "%s", e->d_name);
		}
		closedir(d);
	}
	qsort(nombres, (size_t)n, sizeof nombres[0], (int (*)(const void *, const void *))strcmp);
	for (i = 0; i < n; i++)
		lee_cal(nombres[i]);
	if (!n_cals)
		almacen_nuevo_cal("personal", "Personal");
	(void)cmp_cal;
	lee_contactos();
	almacen_cumples();
	return 0;
}

void almacen_cumples(void)
{
	int i, j;

	/* (fuera los de antes) */
	for (i = j = 0; i < n_citas; i++)
		if (citas[i].cumple)
			cita_limpia(&citas[i]);
		else
			citas[j++] = citas[i];
	n_citas = j;
	for (i = 0; i < n_contactos; i++) {
		Contacto *k = &contactos[i];
		Cita *c;

		if (!k->cumple_m || !k->cumple_d)
			continue;
		c = hueco_cita();
		if (!c)
			return;
		c->cumple = 1;
		c->aviso = -1;
		c->todo_dia = 1;
		c->dia_ini = numero_de_dia(k->cumple_d > dias_del_mes(k->cumple_m, 2000) ? 1 : k->cumple_d, k->cumple_m,
					   k->cumple_a > 1900 ? k->cumple_a : 2000);
		c->dia_fin = c->dia_ini + 1;
		snprintf(c->rrule, sizeof c->rrule, "FREQ=YEARLY");
		snprintf(c->uid, sizeof c->uid, "cumple-%s", k->uid);
		snprintf(c->titulo, sizeof c->titulo, "Cumpleaños de %s", k->nombre);
	}
}

/* ---- guardar y borrar citas ---- */
static int escribe_uid(const char *uid, const char *cal, const char *archivo)
{
	Cita *v;
	int n = 0, i, r;
	char ruta[900];
	char *d;
	size_t l;

	v = malloc((size_t)(n_citas + 1) * sizeof *v);
	if (!v)
		return -1;
	for (i = 0; i < n_citas; i++)
		if (!citas[i].cumple && !strcmp(citas[i].uid, uid) && !strcmp(citas[i].calendario, cal))
			v[n++] = citas[i];
	snprintf(ruta, sizeof ruta, "%s/%s/%s", carpeta_agenda(), cal, archivo);
	if (!n) {
		free(v);
		return unlink(ruta) && errno != ENOENT ? -1 : 0;
	}
	d = ical_escribe(v, n, &l);
	free(v);
	if (!d)
		return -1;
	r = escribe_archivo(ruta, d, l);
	free(d);
	return r;
}

int almacen_guarda_cita(const Cita *c)
{
	int i, k = -1;
	char archivo[200];
	Cita nueva;

	if (almacen_cal(c->calendario) < 0)
		return -1;
	archivo[0] = 0;
	for (i = 0; i < n_citas; i++)
		if (!strcmp(citas[i].uid, c->uid) && !strcmp(citas[i].calendario, c->calendario)) {
			if (!archivo[0])
				snprintf(archivo, sizeof archivo, "%s", citas[i].archivo);
			if (citas[i].recur_id == c->recur_id)
				k = i;
		}
	if (!archivo[0])
		archivo_de(c->uid, ".ics", archivo, sizeof archivo);
	cita_copia(&nueva, c);
	snprintf(nueva.archivo, sizeof nueva.archivo, "%s", archivo);
	nueva.modificado = ahora();
	if (k >= 0) {
		cita_limpia(&citas[k]);
		citas[k] = nueva;
	} else {
		Cita *x = hueco_cita();

		if (!x) {
			cita_limpia(&nueva);
			return -1;
		}
		*x = nueva;
	}
	return escribe_uid(c->uid, c->calendario, archivo);
}

int almacen_borra_cita(const char *uid, const char *cal)
{
	int i, j;
	char archivo[200] = "", u[160], c[64];

	snprintf(u, sizeof u, "%s", uid);
	snprintf(c, sizeof c, "%s", cal);
	for (i = j = 0; i < n_citas; i++)
		if (!strcmp(citas[i].uid, u) && !strcmp(citas[i].calendario, c)) {
			snprintf(archivo, sizeof archivo, "%s", citas[i].archivo);
			cita_limpia(&citas[i]);
		} else
			citas[j++] = citas[i];
	n_citas = j;
	if (!archivo[0])
		return -1;
	return escribe_uid(u, c, archivo);
}

int almacen_quita_vez(const char *uid, const char *cal, i64 id_vez)
{
	int i;

	for (i = 0; i < n_citas; i++)
		if (!strcmp(citas[i].uid, uid) && !strcmp(citas[i].calendario, cal) && !citas[i].recur_id) {
			Cita c;
			int r;

			cita_copia(&c, &citas[i]);
			if (c.n_ex < MAX_EX)
				c.ex[c.n_ex++] = id_vez;
			r = almacen_guarda_cita(&c);
			cita_limpia(&c);
			return r;
		}
	return -1;
}

/* ---- los contactos ---- */
int almacen_guarda_contacto(const Contacto *c)
{
	int i, k = -1, r;
	char ruta[700], *d;
	size_t l;
	Contacto n;

	for (i = 0; i < n_contactos; i++)
		if (!strcmp(contactos[i].uid, c->uid))
			k = i;
	n = *c;
	n.notas = c->notas ? strdup(c->notas) : NULL;
	n.otras = c->otras ? strdup(c->otras) : NULL;
	n.modificado = ahora();
	if (k >= 0 && contactos[k].archivo[0])
		snprintf(n.archivo, sizeof n.archivo, "%s", contactos[k].archivo);
	if (!n.archivo[0])
		archivo_de(n.uid, ".vcf", n.archivo, sizeof n.archivo);
	d = vcard_escribe64(&n, &l);
	if (!d) {
		contacto_limpia(&n);
		return -1;
	}
	snprintf(ruta, sizeof ruta, "%s/%s", carpeta_contactos(), n.archivo);
	r = escribe_archivo(ruta, d, l);
	free(d);
	if (k >= 0) {
		contacto_limpia(&contactos[k]);
		contactos[k] = n;
	} else {
		Contacto *x = hueco_contacto();

		if (x)
			*x = n;
		else
			contacto_limpia(&n);
	}
	if (n_contactos > 1)
		qsort(contactos, (size_t)n_contactos, sizeof *contactos, cmp_contacto);
	almacen_cumples();
	return r;
}

int almacen_borra_contacto(const char *uid)
{
	int i, j, r = -1;
	char u[160];

	snprintf(u, sizeof u, "%s", uid);
	for (i = j = 0; i < n_contactos; i++)
		if (!strcmp(contactos[i].uid, u)) {
			char ruta[700];

			snprintf(ruta, sizeof ruta, "%s/%s", carpeta_contactos(), contactos[i].archivo);
			r = unlink(ruta);
			contacto_limpia(&contactos[i]);
		} else
			contactos[j++] = contactos[i];
	n_contactos = j;
	almacen_cumples();
	return r;
}
