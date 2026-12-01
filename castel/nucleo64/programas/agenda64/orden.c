/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/orden.c - Agenda 64: las órdenes sin ventana
 * (la consola y las pruebas):
 *   AGENDA --orden proximos [DÍAS]          lo de los próximos días (60), con los festivos
 *   AGENDA --orden lista dd/mm/aaaa [dd/mm/aaaa]
 *   AGENDA --orden importa ARCHIVO.ics|.vcf [CALENDARIO]
 *   AGENDA --orden exporta ARCHIVO.ics      (todas las citas, en un VCALENDAR)
 *   AGENDA --orden festivos aaaa
 *   AGENDA --orden cuenta URL USUARIO CLAVE (el servidor CalDAV/CardDAV)
 *   AGENDA --orden sincroniza
 *   AGENDA --orden contactos
 *   AGENDA --orden nueva "TÍTULO" dd/mm/aaaa [hh:mm [MINUTOS [AVISO]]]
 *   AGENDA --orden calendarios
 * Acaban con 0 si va bien. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "agenda.h"
#include "tls64.h"

static void una_vez(const Vez *z)
{
	int d, m, a, h, mi, h2, m2;
	int k = almacen_cal(z->c->calendario);
	char fe[16];

	if (z->c->todo_dia) {
		de_numero(z->dia_ini, &d, &m, &a);
		snprintf(fe, sizeof fe, "%02d/%02d/%04d", d, m, a);
		printf("%s todo el día   ", fe);
	} else {
		utc_a_local(z->ini, &a, &m, &d, &h, &mi, NULL);
		utc_a_local(z->fin, NULL, NULL, NULL, &h2, &m2, NULL);
		printf("%02d/%02d/%04d %02d:%02d-%02d:%02d ", d, m, a, h, mi, h2, m2);
	}
	printf("[%s] %s", z->c->cumple ? "Cumpleaños" : k >= 0 ? cals[k].nombre : z->c->calendario, z->c->titulo);
	if (z->c->lugar[0])
		printf(" (%s)", z->c->lugar);
	if (z->c->aviso >= 0)
		printf(" [aviso %d min]", z->c->aviso);
	if (z->c->rrule[0])
		printf(" [se repite]");
	printf("\n");
}

static int lista(int d0, int d1, int con_festivos)
{
	Vez *v;
	int n = veces_entre(citas, n_citas, inicio_dia(d0), inicio_dia(d1 + 1), &v), i, dia, k = 0;

	for (dia = d0; dia <= d1; dia++) {
		int cl;
		const char *f = con_festivos ? festivo(dia, &cl) : NULL;

		if (f) {
			int d, m, a;

			de_numero(dia, &d, &m, &a);
			printf("%02d/%02d/%04d festivo        %s (%s)\n", d, m, a, f,
			       cl == F_NACIONAL ? "nacional" : cl == F_COMUNIDAD ? "de la comunidad" : "local");
		}
		for (; k < n; k++) {
			int dz = v[k].c->todo_dia ? v[k].dia_ini : dia_local(v[k].ini);

			if (dz > dia)
				break;
			una_vez(&v[k]);
		}
	}
	for (i = k; i < n; i++)
		una_vez(&v[i]);
	free(v);
	return 0;
}

static int importa(const char *ruta, const char *cal)
{
	size_t n;
	char *d = lee_archivo(ruta, &n);
	int k, i, bien = 0;

	if (!d) {
		printf("No se puede leer %s.\n", ruta);
		return 1;
	}
	if (n > 4 && strcasestr(d, "BEGIN:VCARD")) {
		Contacto *v;

		k = vcard_lee64(d, n, &v);
		for (i = 0; i < k; i++) {
			if (!almacen_guarda_contacto(&v[i]))
				bien++;
			contacto_limpia(&v[i]);
		}
		free(v);
		free(d);
		printf("Importados %d contactos de %d.\n", bien, k);
		return bien == k ? 0 : 1;
	} else {
		Cita *v;

		k = ical_lee(d, n, &v);
		free(d);
		if (k < 0) {
			printf("%s no es un calendario (.ics).\n", ruta);
			return 1;
		}
		if (almacen_cal(cal) < 0)
			almacen_nuevo_cal(cal, cal);
		for (i = 0; i < k; i++) {
			snprintf(v[i].calendario, sizeof v[i].calendario, "%s", cal);
			if (!almacen_guarda_cita(&v[i]))
				bien++;
			cita_limpia(&v[i]);
		}
		free(v);
		printf("Importadas %d citas de %d en «%s».\n", bien, k, cal);
		return bien == k ? 0 : 1;
	}
}

static int exporta(const char *ruta)
{
	Cita *v = malloc((size_t)(n_citas + 1) * sizeof *v);
	int n = 0, i, r;
	char *d;
	size_t l;

	if (!v)
		return 1;
	for (i = 0; i < n_citas; i++)
		if (!citas[i].cumple)
			v[n++] = citas[i];
	d = ical_escribe(v, n, &l);
	free(v);
	r = d ? escribe_archivo(ruta, d, l) : -1;
	free(d);
	if (r)
		printf("No se puede escribir %s.\n", ruta);
	else
		printf("Exportadas %d citas a %s.\n", n, ruta);
	return r ? 1 : 0;
}

static void dice_consola(const char *t)
{
	printf("  %s\n", t);
}

int agenda_orden(int n, char **v)
{
	if (!n) {
		printf("uso: AGENDA --orden proximos|lista|importa|exporta|festivos|cuenta|sincroniza|contactos|nueva|calendarios ...\n");
		return 2;
	}
	if (!strcmp(v[0], "proximos")) {
		int dias = n > 1 ? atoi(v[1]) : 60, hoy = dia_local(ahora());

		return lista(hoy, hoy + (dias > 0 ? dias : 60), 1);
	}
	if (!strcmp(v[0], "lista") && n >= 2) {
		int a = lee_fecha(v[1]), b = n > 2 ? lee_fecha(v[2]) : a;

		if (a < 0 || b < a) {
			printf("Fecha mal escrita (dd/mm/aaaa).\n");
			return 2;
		}
		return lista(a, b, 1);
	}
	if (!strcmp(v[0], "importa") && n >= 2)
		return importa(v[1], n > 2 ? v[2] : cals[0].carpeta);
	if (!strcmp(v[0], "exporta") && n >= 2)
		return exporta(v[1]);
	if (!strcmp(v[0], "festivos") && n >= 2) {
		int a = atoi(v[1]), d;

		if (a < 1900 || a > 2200)
			return 2;
		for (d = numero_de_dia(1, 1, a); d < numero_de_dia(1, 1, a + 1); d++) {
			int cl, dd, mm, aa;
			const char *f = festivo(d, &cl);

			if (!f)
				continue;
			de_numero(d, &dd, &mm, &aa);
			printf("%02d/%02d/%04d %s %s\n", dd, mm, aa, cl == F_NACIONAL ? "N" : cl == F_COMUNIDAD ? "C" : "L", f);
		}
		return 0;
	}
	if (!strcmp(v[0], "cuenta") && n >= 4) {
		cuenta_lee();
		memset(&cuenta, 0, sizeof cuenta);
		snprintf(cuenta.url, sizeof cuenta.url, "%s", v[1]);
		snprintf(cuenta.usuario, sizeof cuenta.usuario, "%s", v[2]);
		snprintf(cuenta.clave, sizeof cuenta.clave, "%s", v[3]);
		if (cuenta_guarda()) {
			printf("No se puede guardar la cuenta.\n");
			return 1;
		}
		printf("Cuenta guardada: %s como %s.\n", cuenta.url, cuenta.usuario);
		return 0;
	}
	if (!strcmp(v[0], "sincroniza")) {
		char r[600];
		int e;

		dav_dice = dice_consola;
		e = dav_sincroniza(r, sizeof r);
		printf("%s\n", r);
		if (e && dav_cert_desconocido) {
			char h[120], s[120];

			if (tls64_rechazado(h, sizeof h, s, sizeof s))
				printf("El certificado de «%s» (%s) no es de una autoridad conocida. Huella SHA-256: %s\n", cuenta.cert_dudoso, s, h);
		}
		return e ? 1 : 0;
	}
	if (!strcmp(v[0], "contactos")) {
		int i, k;

		for (i = 0; i < n_contactos; i++) {
			Contacto *c = &contactos[i];

			printf("%s", c->nombre);
			for (k = 0; k < VC_MAX; k++)
				if (c->correo[k][0])
					printf(" <%s>", c->correo[k]);
			for (k = 0; k < VC_MAX; k++)
				if (c->telefono[k][0])
					printf(" tel. %s", c->telefono[k]);
			if (c->cumple_m)
				printf(" cumple %02d/%02d", c->cumple_d, c->cumple_m);
			printf("\n");
		}
		printf("%d contactos.\n", n_contactos);
		return 0;
	}
	if (!strcmp(v[0], "calendarios")) {
		int i;

		for (i = 0; i < n_cals; i++)
			printf("%s «%s» %s color #%06X%s%s\n", cals[i].carpeta, cals[i].nombre, cals[i].simbolo, cals[i].color,
			       cals[i].href[0] ? " " : "", cals[i].href);
		return 0;
	}
	if (!strcmp(v[0], "nueva") && n >= 3) {
		Cita c;
		int dia = lee_fecha(v[2]), r;

		if (dia < 0)
			return 2;
		memset(&c, 0, sizeof c);
		uid_nuevo(c.uid, sizeof c.uid);
		snprintf(c.titulo, sizeof c.titulo, "%s", v[1]);
		snprintf(c.calendario, sizeof c.calendario, "%s", cals[0].carpeta);
		c.aviso = n > 5 ? atoi(v[5]) : -1;
		if (n > 3) {
			int m = lee_hora(v[3]), dd, mm, aa;

			if (m < 0)
				return 2;
			de_numero(dia, &dd, &mm, &aa);
			c.ini = local_a_utc(aa, mm, dd, m / 60, m % 60, 0);
			c.fin = c.ini + (n > 4 ? atoi(v[4]) : 60) * 60;
		} else {
			c.todo_dia = 1;
			c.dia_ini = dia;
			c.dia_fin = dia + 1;
		}
		r = almacen_guarda_cita(&c);
		printf(r ? "No se puede guardar.\n" : "Guardada: %s\n", c.uid);
		return r ? 1 : 0;
	}
	printf("Orden desconocida: %s\n", v[0]);
	return 2;
}
