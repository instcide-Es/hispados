/* gpu.c - Hispa-64, WDDM (docs/64/HISPA-64.md, sección 75): GPU. Dice el
 * estado que publica el servicio de los drivers de gráficos del fabricante
 * (WDDMD): la tarjeta, su memoria y lo que el propio driver cuenta de ella
 * (la temperatura, el ventilador...). Lo lee del núcleo (la llamada 660,
 * operación 24): cualquier programa puede.
 * [W10] «GPU MODO ANCHOxALTO» pide otro modo de pantalla al driver (la
 * operación 17, lo mismo que «Resolución» en Ajustes, pero sin volver solo
 * al de antes): dice si se ha puesto o por qué no.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sis.h"

/* «ANCHOxALTO» -> 0 si no vale */
static int lee_modo(const char *s, i64 *an, i64 *al)
{
	i64 a = 0, b = 0;
	while (*s >= '0' && *s <= '9') a = a * 10 + (*s++ - '0');
	if (*s != 'x' && *s != 'X') return 0;
	s++;
	while (*s >= '0' && *s <= '9') b = b * 10 + (*s++ - '0');
	if (*s || a <= 0 || b <= 0 || a > 8192 || b > 8192) return 0;
	*an = a;
	*al = b;
	return 1;
}

static int es(const char *a, const char *b)
{
	while (*a && (*a | 32) == (*b | 32)) { a++; b++; }
	return !*a && !*b;
}

int principal(i64 *sp)
{
	static char t[513];
	char **argv = (char **)(sp + 1);
	i64 r, an, al;

	if (sp[0] > 1 && es(argv[1], "modo")) {
		if (sp[0] < 3 || !lee_modo(argv[2], &an, &al)) { pon("uso: GPU MODO ANCHOxALTO (por ejemplo, GPU MODO 1024x768)\n"); return 2; }
		r = sis6(660, 17, an, al, 0, 0, 0);
		pon("GPU: el modo ");
		pon_n(an);
		pon("x");
		pon_n(al);
		if (r == 0) pon(": puesto\n");
		else if (r == -19) pon(": no hay ningún driver de gráficos del fabricante con la pantalla\n");
		else if (r == -22) pon(": no lo ofrece el driver, o no ha podido ponerlo\n");
		else if (r == -1) pon(": no se deja (programa enjaulado)\n");
		else { pon(": no se ha podido ("); pon_n(r); pon(")\n"); }
		return r == 0 ? 0 : 1;
	}
	r = sis6(660, 24, (i64)t, 0, 0, 0, 0);
	if (r < 0) { pon("GPU: este núcleo no da el estado del driver de gráficos\n"); return 1; }
	t[512] = 0;
	if (!t[0]) { pon("GPU: no hay ningún driver de gráficos del fabricante en marcha (o aún no ha dicho nada)\n"); return 1; }
	pon(t);
	pon("\n");
	return 0;
}
