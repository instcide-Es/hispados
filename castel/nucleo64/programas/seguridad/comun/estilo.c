/* estilo.c - Hispa-64, tanda 7: los colores de hoy (estilo.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "estilo.h"

/* (los de ui_temas de h64-oficina, «claro» y «oscuro»; bien y mal, de aquí) */
const estilo_t estilos[2] = {
	{ "claro", 0, 0xFBFCFD, 0xFFFFFF, 0xDCE1E8, 0x767F8C, 0x1A212B, 0x5D6876, 0x1F5FC4, 0xE8EEF7, 0xD5E2F6, 0xFFFFFF, 0xFFF3D1, 0xFFFFFF,
	  0x1E7A3C, 0xA5461A },
	{ "oscuro", 1, 0x1F2329, 0x262B32, 0x363C45, 0x8B95A3, 0xE6EAF0, 0x9AA4B2, 0x74AAFF, 0x2D343E, 0x2A4060, 0x16191D, 0x3B3322, 0x0C1424,
	  0x6FD08C, 0xFFB27A },
};
const estilo_t *es = &estilos[0];

static int tema_de(const char *ruta)
{
	FILE *f = fopen(ruta, "r");
	char l[200];
	int r = -1;
	if (!f)
		return -1;
	while (fgets(l, sizeof l, f))
		if (!strncmp(l, "tema=", 5)) {
			if (!strncmp(l + 5, "oscuro", 6))
				r = 1;
			else if (!strncmp(l + 5, "claro", 5) || !strncmp(l + 5, "clasico", 7))
				r = 0;
		}
	fclose(f);
	return r;
}

void estilo_elige(void)
{
	const char *t = getenv("OFI_TEMA"), *h = getenv("HOME");
	char r[400];
	int k = -1;
	if (t)
		k = !strcmp(t, "oscuro");
	if (k < 0 && h) {
		snprintf(r, sizeof r, "%s/.config/aspecto.txt", h);
		k = tema_de(r);
		if (k < 0) {
			snprintf(r, sizeof r, "%s/.config/oficina/ajustes.txt", h);
			k = tema_de(r);
		}
	}
	es = &estilos[k == 1];
}

static double lineal(int c)
{
	double v = c / 255.0;
	return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

static double luz(uint32_t c)
{
	return 0.2126 * lineal(c >> 16 & 255) + 0.7152 * lineal(c >> 8 & 255) + 0.0722 * lineal(c & 255);
}

int estilo_contraste(uint32_t a, uint32_t b)
{
	double la = luz(a), lb = luz(b), t;
	if (la < lb)
		t = la, la = lb, lb = t;
	return (int)((la + 0.05) / (lb + 0.05) * 100);
}
