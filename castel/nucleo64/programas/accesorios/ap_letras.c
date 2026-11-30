/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/ap_letras.c - las letras de los accesorios
 * de Hispa-64: las DejaVu de la oficina (recortadas a Europa occidental:
 * oficina/comun/haz_letras.py) y, delante, la DejaVu Sans entera de la
 * unidad (/DEJAVU.TTF: unas 5.900 letras), si está. Así se ven √, π, ☰, ⌫,
 * las flechas, el griego, el cirílico y los símbolos (el Mapa de caracteres
 * las enseña todas) sin meter 750 KB en cada programa: la recortada queda de
 * respaldo (si no hay /DEJAVU.TTF, todo sigue, con menos letras).
 * Dónde se busca: $OFI_DEJAVU (el anfitrión), /DEJAVU.TTF, /boot/prog/DEJAVU.TTF
 * y /sistema/DEJAVU.TTF. */
#include <stdlib.h>
#include <stdio.h>
#define letras_dejavu letras_dejavu_recortadas
#include "letras_dejavu.c"
#undef letras_dejavu

static unsigned char *amplia;
static unsigned amplia_n;
int ap_letra_amplia = -1;	/* la cara de la DejaVu Sans entera (o -1) */

static int lee(const char *r)
{
	FILE *f = fopen(r, "rb");
	long n;

	if (!f)
		return 0;
	if (fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 || n > 4 * 1024 * 1024 || fseek(f, 0, SEEK_SET)) {
		fclose(f);
		return 0;
	}
	amplia = malloc((size_t)n);
	if (amplia && fread(amplia, 1, (size_t)n, f) == (size_t)n)
		amplia_n = (unsigned)n;
	else {
		free(amplia);
		amplia = NULL;
	}
	fclose(f);
	return amplia != NULL;
}

void letras_dejavu(void)
{
	static const char *const sitios[] = { "/DEJAVU.TTF", "/boot/prog/DEJAVU.TTF", "/sistema/DEJAVU.TTF", NULL };
	int i;

	if (getenv("OFI_DEJAVU"))
		lee(getenv("OFI_DEJAVU"));
	for (i = 0; sitios[i] && !amplia; i++)
		lee(sitios[i]);
	if (amplia)
		ap_letra_amplia = letras_mete(amplia, amplia_n, 0);
	letras_dejavu_recortadas();
}
