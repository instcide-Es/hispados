/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/vigia.c - Agenda 64: AGENDA --vigia, los
 * avisos de las citas aunque la Agenda esté cerrada (lo lanza el escritorio
 * al entrar: «/AGENDA=--vigia»; se acaba con la sesión). Cada aviso es una
 * notificación del escritorio (oficina/comun/avisa.h) que se queda hasta que se
 * pulsa, con «Posponer 10 min» y «Hecho»: lo hacen otros AGENDA de corta
 * vida (--pospon, --hecho) que lo apuntan en avisos.txt; el vigía lo ve.
 * Al arrancar, dice lo que se pasó con el equipo apagado (desde la última
 * vez que miró: vigia.txt), como el AGVIGIA de Hispa-Pentium.
 * AGENDA_VIGIA_VUELTAS=n (las pruebas): n vueltas y fuera. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include "agenda.h"
#include "avisa.h"

#define MAX_ANTES 10080		/* (un aviso de como mucho 7 días antes) */

typedef struct {
	char que;		/* 'p' pospuesto, 'h' hecho */
	char uid[160];
	i64 vez, hasta;
} Apunte;

static Apunte *ap;
static int n_ap;

static void lee_apuntes(void)
{
	char r[600], *t, *p;
	size_t n;

	free(ap);
	ap = NULL;
	n_ap = 0;
	snprintf(r, sizeof r, "%s/avisos.txt", carpeta_agenda());
	t = lee_archivo(r, &n);
	for (p = t; p && *p;) {
		char *e = strchr(p, '\n'), *c[4];
		int k = 0;

		if (e)
			*e = 0;
		c[0] = p;
		for (char *q = p; *q && k < 3; q++)
			if (*q == '|') {
				*q = 0;
				c[++k] = q + 1;
			}
		if (k >= 2) {
			Apunte *q = realloc(ap, (size_t)(n_ap + 1) * sizeof *ap);

			if (q) {
				ap = q;
				memset(&ap[n_ap], 0, sizeof ap[0]);
				ap[n_ap].que = c[0][0] == 'p' ? 'p' : 'h';
				snprintf(ap[n_ap].uid, sizeof ap[0].uid, "%s", c[1]);
				ap[n_ap].vez = strtoll(c[2], NULL, 10);
				ap[n_ap].hasta = k >= 3 ? strtoll(c[3], NULL, 10) : 0;
				n_ap++;
			}
		}
		p = e ? e + 1 : NULL;
	}
	free(t);
}

static int apunta(const char *linea)
{
	char r[600];
	FILE *f;

	snprintf(r, sizeof r, "%s/avisos.txt", carpeta_agenda());
	f = fopen(r, "a");
	if (!f)
		return -1;
	fprintf(f, "%s\n", linea);
	return fclose(f);
}

static void quita_aviso(const char *uid, const char *vez)
{
	char k[256];

	snprintf(k, sizeof k, "agenda-%s-%s", uid, vez);
	avisa_quita_clave(k);
}

int pospon(const char *uid, const char *vez, int minutos)
{
	char l[400];

	if (minutos < 1 || minutos > 7 * 1440)
		minutos = 10;
	snprintf(l, sizeof l, "pospon|%s|%s|%lld", uid, vez, (long long)(ahora() + minutos * 60));
	quita_aviso(uid, vez);
	return apunta(l);
}

int hecho(const char *uid, const char *vez)
{
	char l[400];

	snprintf(l, sizeof l, "hecho|%s|%s", uid, vez);
	quita_aviso(uid, vez);
	return apunta(l);
}

static int esta_hecho(const char *uid, i64 vez)
{
	int i;

	for (i = 0; i < n_ap; i++)
		if (ap[i].que == 'h' && ap[i].vez == vez && !strcmp(ap[i].uid, uid))
			return 1;
	return 0;
}

/* lo último de un pospuesto de esa vez (0 si no) */
static i64 pospuesto(const char *uid, i64 vez)
{
	int i;
	i64 h = 0;

	for (i = 0; i < n_ap; i++)
		if (ap[i].que == 'p' && ap[i].vez == vez && !strcmp(ap[i].uid, uid) && ap[i].hasta > h)
			h = ap[i].hasta;
	return h;
}

static void cuando_texto(const Vez *v, i64 ya, char *d, size_t cabe)
{
	int h, mi, hoy = dia_local(ya), dia = v->c->todo_dia ? v->dia_ini : dia_local(v->ini);
	char dd[80];

	utc_a_local(v->ini, NULL, NULL, NULL, &h, &mi, NULL);
	if (dia == hoy)
		snprintf(dd, sizeof dd, "Hoy");
	else if (dia == hoy + 1)
		snprintf(dd, sizeof dd, "Mañana");
	else
		fecha_larga(dia, dd, sizeof dd);
	if (v->c->todo_dia)
		snprintf(d, cabe, "%s, todo el día", dd);
	else if (v->ini <= ya && v->fin > ya)
		snprintf(d, cabe, "Ahora (empezó a las %02d:%02d)", h, mi);
	else
		snprintf(d, cabe, "%s a las %02d:%02d", dd, h, mi);
}

static void avisa_vez(const Vez *v, i64 ya, int pasado)
{
	char tit[256], tex[300], cu[120], clave[256], o0[220], o1[220], vez[32];
	avisa_dato d;

	snprintf(vez, sizeof vez, "%lld", (long long)v->id_vez);
	cuando_texto(v, ya, cu, sizeof cu);
	snprintf(tit, sizeof tit, "%s", v->c->titulo[0] ? v->c->titulo : "(sin título)");
	snprintf(tex, sizeof tex, "%s%s%s%s", cu, v->c->lugar[0] ? " · " : "", v->c->lugar, pasado ? " (se pasó con el equipo apagado)" : "");
	snprintf(clave, sizeof clave, "agenda-%s-%s", v->c->uid, vez);
	snprintf(o0, sizeof o0, "/AGENDA=--pospon=%s=%s=10", v->c->uid, vez);
	snprintf(o1, sizeof o1, "/AGENDA=--hecho=%s=%s", v->c->uid, vez);
	memset(&d, 0, sizeof d);
	d.programa = "Agenda";
	d.clave = clave;
	d.titulo = tit;
	d.texto = tex;
	d.icono = AV_CALENDARIO;
	d.fijo = 1;
	d.boton[0] = "Posponer 10 min";
	d.boton[1] = "Hecho";
	d.orden[0] = o0;
	d.orden[1] = o1;
	d.orden[2] = "/AGENDA";
	avisa_envia(&d, 0);
	fprintf(stderr, "agenda: vigía: aviso «%s» (%s)\n", tit, tex);
}

/* una firma de lo guardado (si cambia, se vuelve a leer) */
static long firma(void)
{
	long f = 0;
	DIR *d = opendir(carpeta_agenda());
	struct dirent *e;
	struct stat st;
	char r[900];

	while (d && (e = readdir(d))) {
		if (e->d_name[0] == '.')
			continue;
		snprintf(r, sizeof r, "%s/%s", carpeta_agenda(), e->d_name);
		if (!stat(r, &st))
			f = f * 31 + (long)st.st_mtime + (long)st.st_size;
	}
	if (d)
		closedir(d);
	if (!stat(carpeta_contactos(), &st))
		f = f * 31 + (long)st.st_mtime;
	return f;
}

static void guarda_ultimo(i64 t)
{
	char r[600], l[64];

	snprintf(r, sizeof r, "%s/.vigia", carpeta_agenda());
	snprintf(l, sizeof l, "%lld\n", (long long)t);
	escribe_archivo(r, l, strlen(l));
}

static i64 lee_ultimo(void)
{
	char r[600], *t;
	size_t n;
	i64 v = 0;

	snprintf(r, sizeof r, "%s/.vigia", carpeta_agenda());
	t = lee_archivo(r, &n);
	if (t)
		v = strtoll(t, NULL, 10);
	free(t);
	return v;
}

int vigia(void)
{
	int vueltas = getenv("AGENDA_VIGIA_VUELTAS") ? atoi(getenv("AGENDA_VIGIA_VUELTAS")) : -1;
	i64 ultimo = lee_ultimo(), ya = ahora(), arranque = ya;
	long fi = 0;

	if (!ultimo || ultimo > ya)
		ultimo = ya - 60;
	/* (lo de hace más de 7 días ya no se dice) */
	if (ya - ultimo > 7 * 86400)
		ultimo = ya - 7 * 86400;
	fprintf(stderr, "agenda: vigía en marcha (desde hace %lld s)\n", (long long)(ya - ultimo));
	for (;;) {
		Vez *v;
		int n, i;
		i64 siguiente = ya + 30;

		if (firma() != fi) {
			fi = firma();
			almacen_lee();
		}
		lee_apuntes();
		n = veces_entre(citas, n_citas, ultimo - 86400, ya + (i64)MAX_ANTES * 60 + 86400, &v);
		for (i = 0; i < n; i++) {
			const Vez *z = &v[i];
			i64 al, po;

			if (z->c->aviso < 0 || z->c->cumple)
				continue;
			al = z->ini - (i64)z->c->aviso * 60;
			if (esta_hecho(z->c->uid, z->id_vez))
				continue;
			po = pospuesto(z->c->uid, z->id_vez);
			if (po) {
				if (po > ultimo && po <= ya)
					avisa_vez(z, ya, 0);
				else if (po > ya && po < siguiente)
					siguiente = po;
				continue;
			}
			if (al > ultimo && al <= ya)
				avisa_vez(z, ya, ultimo < arranque - 90 && al < arranque - 60);
			else if (al > ya && al < siguiente)
				siguiente = al;
		}
		free(v);
		ultimo = ya;
		guarda_ultimo(ultimo);
		if (vueltas > 0 && !--vueltas)
			break;
		if (getenv("AGENDA_AHORA")) {
			/* (las pruebas: el reloj, a mano: avanza lo que diga AGENDA_PASO) */
			char t[32];

			ya += getenv("AGENDA_PASO") ? atoll(getenv("AGENDA_PASO")) : 60;
			snprintf(t, sizeof t, "%lld", (long long)ya);
			setenv("AGENDA_AHORA", t, 1);
			continue;
		}
		{
			i64 espera = siguiente - ahora();

			if (espera > 30)
				espera = 30;
			if (espera > 0)
				sleep((unsigned)espera);
		}
		ya = ahora();
	}
	return 0;
}
