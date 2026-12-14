/* prueba_rutas.c - (0.8.29) la carpeta de trabajo del Navegador en el
 * anfitrión: GetCurrentDirectoryA y GetFullPathNameA de navega/sistema.c,
 * sacados de él (sed, en la parte «navegador» de castel/pruebas.sh) a
 * «rutas.inc» y compilados aquí con un núcleo de mentira: la unidad de
 * TRABAJO es D: (la 42 con 0), la carpeta de trabajo \DOCS (la 26) y la
 * unidad del SISTEMA, C: (unidad_sistema(), la 43).
 * (COMPROBACIÓN 0.8.28 de Claude 1) Con la 0.8.28, GetCurrentDirectoryA
 * ponía la letra del SISTEMA delante de la carpeta de TRABAJO («C:\DOCS»):
 * una ruta relativa con el trabajo en D: se resolvía en C:. Dice «BIEN ...»
 * o «MAL ...» por cada cosa, y acaba con 1 si algo está mal.
 *   gcc -m32 -I<carpeta de rutas.inc> prueba_rutas.c -o prueba_rutas
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

typedef uint32_t u32;
typedef uint8_t u8;
#define WINAPI
#define SC_CARPETA 26
#define SC_UNIDAD 42
#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFF0u)

static u32 sc(u32 n, u32 a, u32 b, u32 c)
{
	(void)c;
	if (n == SC_UNIDAD && a == 0)
		return 'D';			/* la de trabajo */
	if (n == SC_CARPETA) {			/* «\DOCS» (la raíz sería «») */
		static const char t[] = "\\DOCS";
		if (b < sizeof t)
			return 0xFFFFFFF5u;
		memcpy((char *)a, t, sizeof t);
		return (u32)(sizeof t - 1);
	}
	return 0xFFFFFFF1u;
}
static char unidad_sistema(void) { return 'C'; }	/* la del sistema */

#include "rutas.inc"

static int malos;
static void mira(const char *que, const char *sale, const char *debe)
{
	if (!strcmp(sale, debe))
		printf("BIEN %s: %s\n", que, sale);
	else {
		printf("MAL %s: %s (tenía que ser %s)\n", que, sale, debe);
		malos++;
	}
}

int main(void)
{
	char d[300];

	(void)unidad_sistema;
	GetCurrentDirectoryA(sizeof d, d);
	mira("GetCurrentDirectoryA con el trabajo en D:\\DOCS", d, "D:\\DOCS");
	GetFullPathNameA("NOTA.TXT", sizeof d, d, NULL);
	mira("GetFullPathNameA de una ruta relativa", d, "D:\\DOCS\\NOTA.TXT");
	GetFullPathNameA("\\OTRA\\NOTA.TXT", sizeof d, d, NULL);
	mira("GetFullPathNameA de «\\OTRA\\NOTA.TXT» (sin letra: la de trabajo)", d, "D:\\OTRA\\NOTA.TXT");
	GetFullPathNameA("E:\\X.TXT", sizeof d, d, NULL);
	mira("GetFullPathNameA con su letra, igual", d, "E:\\X.TXT");
	return malos != 0;
}
