/* prueba_ttf.c - (AUDITORÍA 0.8.28, T2) las letras TrueType de la oficina con
 * una .TTF hecha a mala idea: letras_mete y lo que hace un programa con ella
 * (el glifo de cada letra, su dibujo a varios tamaños y el de cada glifo que
 * dice que vale). Se enlaza con los objetos de Pluma en Linux (con ASan y
 * UBSan: anfitrion.sh) y la llama pruebas_pluma.sh: con cada archivo, «bien»
 * si acaba sin quejas (ASan y UBSan paran el programa si algo va mal).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "letras.h"
#include "so.h"

int ofi_principal(const char *a) { (void)a; return 0; }

int main(int argc, char **argv)
{
	int k;

	letras_inicia();
	for (k = 1; k < argc; k++) {
		FILE *f = fopen(argv[k], "rb");
		static u8 d[4u << 20];
		size_t n;
		int c, real;
		u32 cp, g, i, ng;

		if (!f) {
			printf("MAL %s: no se abre\n", argv[k]);
			return 1;
		}
		n = fread(d, 1, sizeof d, f);
		fclose(f);
		c = letras_mete(d, (u32)n, 1);
		if (c < 0) {
			printf("bien %s: no se admite\n", argv[k]);
			continue;
		}
		for (cp = 0x20; cp < 0x180; cp++) {
			g = letra_glifo(c, cp, &real);
			if (real == c) {
				letra_dibujo(c, g, 4 * 14, cp % 3, cp & 3);
				letra_dibujo(c, g, 4 * 96, 0, 0);
			}
		}
		ng = letra_ttf(c)->n_glifos;
		for (i = 0; i < ng && i < 600; i++)
			letra_dibujo(c, i, 4 * 20, 1, 0);	/* (el que no vale: el 0, o un hueco) */
		printf("bien %s: %u glifos, dibujados sin salirse\n", argv[k], ng);
	}
	return 0;
}
