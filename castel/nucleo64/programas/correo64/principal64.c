/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/principal64.c - Correo 64: la entrada (la
 * llama el main de la oficina, so_hispa64.c o so_anfitrion.c, con los
 * argumentos en una línea).
 *
 *   CORREO                     la ventana (ventana64.c)
 *   CORREO ARCHIVO.eml         la ventana con ese mensaje abierto
 *   CORREO mailto:...          la ventana, escribiendo a esa dirección
 *   CORREO --orden ORDEN ...   las órdenes del motor (orden.c: cuenta,
 *                              carpetas, al-dia, lista, lee, envia, busca...)
 *   CORREO --bandeja           sin ventana: mira cada poco si hay correo
 *                              nuevo y avisa (lo lanza el escritorio al
 *                              entrar)
 *   --ca=ARCHIVO.pem           (delante de lo demás) autoridades de más,
 *                              para esta vez (las pruebas)
 *   CORREO --importa-autoridad ARCHIVO.pem   las autoridades de ese PEM,
 *                              de confianza desde ahora (un servidor de
 *                              casa o de la empresa)
 *   --oscuro, --claro          el tema, para esta vez
 * Se compila con renombra.h (lo del sistema del Correo, cso_*).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "correo.h"
#include "correo64.h"
#include "tls64.h"

const char ofi_programa[] = "CORREO";

/* trocea la línea (con comillas) */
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
	static char args[2400], copia[2400];
	static char *v[64];
	int n, i, k = 0;

	snprintf(copia, sizeof copia, "%s", linea ? linea : "");
	snprintf(args, sizeof args, "%s", copia);
	c64_args = args;
	n = trocea(copia, v, 62);
	while (n && (!strncmp(v[0], "--ca=", 5) || (!strcmp(v[0], "--ca") && n > 1))) {
		const char *r = v[0][4] == '=' ? v[0] + 5 : v[1];
		int a = tls64_autoridades(r), q = v[0][4] == '=' ? 1 : 2;

		so_apunta("%d autoridades de más, de %s", a, r);
		memmove(v, v + q, (size_t)(n - q + 1) * sizeof *v);
		n -= q;
	}
	if (n == 2 && !strcmp(v[0], "--importa-autoridad")) {
		int a = tls64_importa(v[1]);

		if (a < 0) {
			printf("Correo: en %s no hay ningún certificado (PEM).\n", v[1]);
			return 1;
		}
		printf("Correo: %d autoridades de %s, ya de confianza (para el Correo y la Agenda).\n", a, v[1]);
		return 0;
	}
	if (so_carpeta_datos(dir_datos, sizeof dir_datos)) {
		so_apunta("no se puede usar la carpeta del correo (%s)", dir_datos);
		fprintf(stderr, "Correo: no se puede usar la carpeta del correo.\n");
		return 3;
	}
	ajustes_lee();
	cuentas_lee();
	libreta_lee();
	so_apunta("%s: %d cuentas, la carpeta %s", CORREO64_PROGRAMA, n_cuentas, dir_datos);
	if (n && (!strcmp(v[0], "--orden") || !strcmp(v[0], "/ORDEN") || !strcmp(v[0], "/orden"))) {
		static char l[2400];

		for (i = 1; i < n; i++)
			k += snprintf(l + k, sizeof l - (size_t)k, strchr(v[i], ' ') ? "%s\"%s\"" : "%s%s", i > 1 ? " " : "", v[i]);
		return correo_orden(l);
	}
	if (n && (!strcmp(v[0], "--bandeja") || !strcmp(v[0], "/BANDEJA")))
		return c64_bandeja();
	return c64_ventana(n, v);
}
