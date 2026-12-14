/* prueba_ttf.c - (AUDITORÍA 0.8.28, T2; 0.8.29, T1, T3 y T4) las letras
 * TrueType de la oficina con una .TTF hecha a mala idea: letras_mete y lo que
 * hace un programa con ella (el glifo de cada letra, su ancho, su dibujo a
 * varios tamaños, el de cada glifo que dice que vale y el subconjunto que se
 * mete en un PDF al exportar). Lo mismo que el arnés de mutaciones de
 * Claude 1 (analizadores/ttf/arnes_ttf.c). Se enlaza con los objetos de Pluma
 * en Linux (con ASan y UBSan: anfitrion.sh) y la llama pruebas_pluma.sh: con
 * cada archivo, «bien» si acaba sin quejas (ASan y UBSan paran el programa si
 * algo va mal) y en menos de 5 s (las bombas de compuestos de T4 tardaban
 * minutos: «MAL ... tarda»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "letras.h"
#include "so.h"

int ofi_principal(const char *a) { (void)a; return 0; }

int main(int argc, char **argv)
{
	static const u32 sueltas[] = { 0x2022, 0x20AC, 0x2026, 0x2014, 0xFFFD, 0x1F600, 0x1F601, 0xFFFF, 0x10000, 0x10FFFF, 0x3042, 0x4E2D, 0x0416, 0x03A9, 0x05D0, 0xE000 };
	int k, mal = 0;

	letras_inicia();
	for (k = 1; k < argc; k++) {
		FILE *f = fopen(argv[k], "rb");
		static u8 d[4u << 20];
		size_t n;
		int c, real, dib = 0;
		u32 cp, g, i, ng, ns = 0;
		u8 *us, *sub;
		ttf *t;
		clock_t t0 = clock();
		double s;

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
		t = letra_ttf(c);
		ng = t->n_glifos;
		for (cp = 0x20; cp < 0x180 + sizeof sueltas / sizeof sueltas[0]; cp++) {
			u32 u = cp < 0x180 ? cp : sueltas[cp - 0x180];

			g = letra_glifo(c, u, &real);
			letra_milesimas(c, u);
			if (real == c && dib < 120) {
				dib++;
				letra_dibujo(c, g, 4 * 14, cp % 3, cp & 3);
				if ((cp & 15) == 0)
					letra_dibujo(c, g, 4 * 96, 0, 0);
			}
		}
		for (i = 0; i < ng && i < 600; i++) {
			u32 gi = i < 400 ? i : ng - 1 - (i - 400);

			letra_avance(c, gi);
			ttf_avance(t, gi);
			ttf_glifo_vale(t, gi);
			letra_dibujo(c, gi, 4 * 20, 1, 0);	/* (el que no vale: el 0, o un hueco) */
		}
		/* el subconjunto (exportar a PDF) con todos los glifos */
		us = so_pide(ng / 8 + 1);
		if (us) {
			memset(us, 0xFF, ng / 8 + 1);
			sub = ttf_subconjunto(t, us, &ns);
			if (sub) {
				volatile unsigned v = 0;

				for (i = 0; i < ns; i++)
					v += sub[i];
				so_suelta(sub);
			}
			so_suelta(us);
		}
		s = (double)(clock() - t0) / CLOCKS_PER_SEC;
		if (s > 5) {
			printf("MAL %s: tarda %.1f s\n", argv[k], s);
			mal = 1;
		} else
			printf("bien %s: %u glifos, dibujados y recortados sin salirse (%.2f s)\n", argv[k], ng, s);
	}
	return mal;
}
