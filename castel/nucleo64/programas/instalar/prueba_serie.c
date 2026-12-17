/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/prueba_serie.c - Hispa-64: la prueba de
 * serie.c en el anfitrión (con SIS=una carpeta de prueba; ASan y UBSan): la
 * serie vista no baja aunque se vaya la luz a mitad de renombrar (falta
 * ACTUALIZA.SER y está ACTUALIZA.SNU). Uso: prueba_serie CARPETA
 *   gcc -fsanitize=address,undefined -DSIS='"CARPETA"' prueba_serie.c serie.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "actualizar.h"

static int bien, mal;
#define MIRA(c, d) do { if (c) { bien++; printf("  bien: %s\n", d); } else { mal++; printf("  MAL:  %s (línea %d)\n", d, __LINE__); } } while (0)

static void pon(const char *n, const char *t)
{
	char r[400];
	FILE *f;

	snprintf(r, sizeof r, "%s/%s", SIS, n);
	if (!t) {
		unlink(r);
		return;
	}
	f = fopen(r, "w");
	fputs(t, f);
	fclose(f);
}

static int esta(const char *n)
{
	char r[400];

	snprintf(r, sizeof r, "%s/%s", SIS, n);
	return access(r, F_OK) == 0;
}

int main(void)
{
	printf("== la serie vista (serie.c) ==\n");
	pon("ACTUALIZA.SER", NULL);
	pon("ACTUALIZA.SNU", NULL);
	MIRA(lee_serie() == 0, "sin nada: 0");
	MIRA(escribe_serie(100) == 0 && lee_serie() == 100 && esta("ACTUALIZA.SER") && !esta("ACTUALIZA.SNU"), "escribir 100: .SER y sin .SNU");
	/* la luz se va entre borrar el destino y renombrar (como Vfs64) */
	pon("ACTUALIZA.SNU", "102\n");
	pon("ACTUALIZA.SER", NULL);
	MIRA(lee_serie() == 102, "falta .SER y está .SNU (102): la serie es 102, no 0");
	MIRA(escribe_serie(101) == 0 && lee_serie() == 102, "escribir una menor (101) con ese .SNU: se queda 102");
	/* la luz se va a mitad de escribir .SNU (se escribe antes de borrar): .SER sigue */
	pon("ACTUALIZA.SER", "102\n");
	pon("ACTUALIZA.SNU", "");
	MIRA(lee_serie() == 102, ".SNU vacío (cortado al escribirlo): sigue la de .SER");
	pon("ACTUALIZA.SNU", "basura");
	MIRA(lee_serie() == 102, ".SNU con algo que no es un número: sigue la de .SER");
	pon("ACTUALIZA.SNU", "90\n");
	MIRA(lee_serie() == 102, ".SNU menor (90) que .SER: 102");
	MIRA(escribe_serie(103) == 0 && lee_serie() == 103 && !esta("ACTUALIZA.SNU"), "escribir 103: sube, y el .SNU de antes se va");
	printf("serie: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
