/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/principal.c - Agenda 64: la entrada (la llama
 * el main de la oficina, so_hispa64.c o so_anfitrion.c, con los argumentos
 * en una línea; desde VENTANAS llegan separados por «=»).
 *   AGENDA                         la ventana
 *   AGENDA ARCHIVO.ics|.vcf        la ventana, importando ese archivo
 *   AGENDA --contactos             la ventana, en los contactos
 *   AGENDA --vigia                 los avisos, sin ventana (vigia.c)
 *   AGENDA --pospon UID VEZ MIN    (de un botón de un aviso) y se acaba
 *   AGENDA --hecho UID VEZ
 *   AGENDA --orden ...             las órdenes (orden.c)
 *   --ca=ARCHIVO.pem               (delante) autoridades de más (las pruebas)
 *   --oscuro, --claro              el tema, para esta vez */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "agenda.h"
#include "tls64.h"

const char ofi_programa[] = "AGENDA";

static int trocea(char *t, char **v, int max)
{
	int n = 0;

	while (*t && n < max) {
		while (*t == ' ')
			t++;
		if (!*t)
			break;
		if (*t == '"') {
			v[n++] = ++t;
			while (*t && *t != '"')
				t++;
		} else {
			v[n++] = t;
			while (*t && *t != ' ')
				t++;
		}
		if (*t)
			*t++ = 0;
	}
	v[n] = NULL;
	return n;
}

int ofi_principal(const char *linea)
{
	static char copia[4000];
	static char *v[64];
	int n;

	snprintf(copia, sizeof copia, "%s", linea ? linea : "");
	n = trocea(copia, v, 62);
	/* («--ca=X», o «--ca X» si viene de VENTANAS, que parte por «=») */
	while (n && (!strncmp(v[0], "--ca=", 5) || (!strcmp(v[0], "--ca") && n > 1))) {
		int q = v[0][4] == '=' ? 1 : 2;

		tls64_autoridades(q == 1 ? v[0] + 5 : v[1]);
		memmove(v, v + q, (size_t)(n - q + 1) * sizeof *v);
		n -= q;
	}
	if (n && !strcmp(v[0], "--pospon") && n >= 3)
		return pospon(v[1], v[2], n > 3 ? atoi(v[3]) : 10) ? 1 : 0;
	if (n && !strcmp(v[0], "--hecho") && n >= 3)
		return hecho(v[1], v[2]) ? 1 : 0;
	almacen_lee();
	if (n && !strcmp(v[0], "--vigia"))
		return vigia();
	if (n && !strcmp(v[0], "--orden"))
		return agenda_orden(n - 1, v + 1);
	return agenda_ventana(n, v);
}
