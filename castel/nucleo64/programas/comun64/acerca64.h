/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/comun64/acerca64.h - Hispa-64: lo común de los
 * «Acerca de» (docs/64/HISPA-64.md, sección 75).
 *
 * Todos los «Acerca de» de los programas de Hispa-64 llevan la misma línea
 * de los derechos, tal cual (H64_COPYRIGHT), y dicen de qué sistema y de
 * qué versión son: h64_acerca_texto() hace el texto entero
 *
 *     NOMBRE, de Hispa-64 0.16.4.
 *     LO QUE HACE
 *
 *     Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 *
 *     LO DE MÁS (las bibliotecas que lleva...; si lo hay)
 *
 * El «Acerca de Hispa-64» del sistema (con el emblema, la versión, el
 * equipo y «Aceptar») es un programa aparte: ACERCA (accesorios/acerca.c),
 * que se abre desde el menú Inicio (Ayuda › Acerca de Hispa-64), desde
 * Ajustes › Acerca de este equipo y con la orden «acerca» (o «winver»).
 *
 * Solo cabecera (static inline): se incluye con su ruta («../comun64/
 * acerca64.h») y no cambia cómo se compila nadie. */
#ifndef HISPA64_ACERCA64_H
#define HISPA64_ACERCA64_H
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>

/* la línea de los derechos: igual en todas partes (la pide Carlos así) */
#define H64_COPYRIGHT "Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior."

/* la versión de esta compilación, si no se dice al compilar (la de verdad,
 * la de uname: VERSIÓN del núcleo, hispa64.cas) */
#ifndef H64_VERSION
#define H64_VERSION "0.16.4"
#endif

/* la versión del sistema: la de uname si es Hispa-64; si no (las pruebas en
 * Linux), la de la compilación */
static inline const char *h64_version(char *d, unsigned cabe)
{
	struct utsname u;

	if (uname(&u) == 0 && !strcmp(u.sysname, "Hispa-64") && u.release[0])
		snprintf(d, cabe, "%s", u.release);
	else
		snprintf(d, cabe, "%s", H64_VERSION);
	return d;
}

/* el texto de «Acerca de» de un programa (ver arriba); «extra» puede ser
 * NULL o «» */
static inline void h64_acerca_texto(char *d, unsigned cabe, const char *nombre, const char *que_hace, const char *extra)
{
	char v[65];

	snprintf(d, cabe, "%s, de Hispa-64 %s.\n%s%s" H64_COPYRIGHT "%s%s", nombre, h64_version(v, sizeof v),
		 que_hace && que_hace[0] ? que_hace : "", que_hace && que_hace[0] ? "\n\n" : "\n",
		 extra && extra[0] ? "\n\n" : "", extra ? extra : "");
}

#endif
