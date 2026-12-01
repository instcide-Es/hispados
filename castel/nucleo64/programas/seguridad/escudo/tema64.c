/* tema64.c - Escudo de Hispa-64: los dos temas de hoy (tema64.h) y el
 * contraste de las WCAG (como ui_contraste de la Oficina 64).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tema64.h"

const tema64 temas64[2] = {
	{ "claro", 0, 0xFBFCFD, 0xFFFFFF, 0xDCE1E8, 0x767F8C, 0x1A212B, 0x5D6876, 0x1F5FC4, 0xE8EEF7, 0xD5E2F6, 0xFFFFFF, 0xFFF3D1, 0xFFFFFF,
	  0x1B6B33, 0x8A5300, 0xB3261E },
	{ "oscuro", 1, 0x1F2329, 0x262B32, 0x363C45, 0x8B95A3, 0xE6EAF0, 0x9AA4B2, 0x74AAFF, 0x2D343E, 0x2A4060, 0x16191D, 0x3B3322, 0x0C1424,
	  0x7DD891, 0xF0C04A, 0xFF8F87 },
};
const tema64 *T = &temas64[0];

static int dice_oscuro(const char *ruta)
{
	char l[200];
	int r = -1;
	FILE *f = fopen(ruta, "r");
	if (!f)
		return -1;
	while (fgets(l, sizeof l, f))
		if (!strncmp(l, "tema=", 5))
			r = !strncmp(l + 5, "oscuro", 6);
	fclose(f);
	return r;
}

void tema64_elige(void)
{
	const char *e = getenv("OFI_TEMA"), *h = getenv("HOME");
	char r[1024];
	int o = -1;
	if (e && *e)
		o = !strcmp(e, "oscuro");
	if (o < 0 && h) {
		snprintf(r, sizeof r, "%s/.config/aspecto.txt", h);
		o = dice_oscuro(r);
		if (o < 0) {
			snprintf(r, sizeof r, "%s/.config/oficina/ajustes.txt", h);
			o = dice_oscuro(r);
		}
	}
	T = &temas64[o > 0];
}

int tema64_letra(int an, int al)
{
	(void)an;
	return al >= 1800 ? 24 : al >= 1300 ? 20 : al >= 1000 ? 16 : 14;
}

static int lineal(int c)
{
	static const int t[33] = { 0, 243, 518, 913, 1444, 2122, 2956, 3955, 5127, 6480, 8022, 9759, 11697, 13843, 16203, 18782,
		21586, 24620, 27889, 31399, 35153, 39157, 43415, 47932, 52712, 57758, 63076, 68669, 74540, 80695, 87137, 93869, 100000 };
	int i = c / 8, r = c % 8;
	if (c >= 255)
		return 100000;
	if (i == 31)
		return t[31] + (t[32] - t[31]) * r / 7;
	return t[i] + (t[i + 1] - t[i]) * r / 8;
}

static int luz(u32 c)
{
	return (int)(((long long)2126 * lineal(c >> 16 & 255) + (long long)7152 * lineal(c >> 8 & 255) + (long long)722 * lineal(c & 255)) / 10000);
}

int tema64_contraste(u32 a, u32 b)
{
	int la = luz(a), lb = luz(b);
	if (la < lb) {
		int t = la;
		la = lb;
		lb = t;
	}
	return (int)((long long)(la + 5000) * 100 / (lb + 5000));
}
