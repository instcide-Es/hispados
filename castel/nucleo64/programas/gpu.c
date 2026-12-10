/* gpu.c - Hispa-64, WDDM (docs/64/HISPA-64.md, sección 75): GPU. Dice el
 * estado que publica el servicio de los drivers de gráficos del fabricante
 * (WDDMD): la tarjeta, su memoria y lo que el propio driver cuenta de ella
 * (la temperatura, el ventilador...). Lo lee del núcleo (la llamada 640,
 * operación 24): cualquier programa puede.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "sis.h"

int principal(i64 *sp)
{
	static char t[513];
	i64 r;
	(void)sp;

	r = sis6(640, 24, (i64)t, 0, 0, 0, 0);
	if (r < 0) { pon("GPU: este núcleo no da el estado del driver de gráficos\n"); return 1; }
	t[512] = 0;
	if (!t[0]) { pon("GPU: no hay ningún driver de gráficos del fabricante en marcha (o aún no ha dicho nada)\n"); return 1; }
	pon(t);
	pon("\n");
	return 0;
}
