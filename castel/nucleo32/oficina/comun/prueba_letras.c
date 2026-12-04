/* prueba_letras.c - [Oficina 64] las letras del sistema (comun/letras.c con
 * OFI_HOY y OFI_LETRAS=la carpeta de LETRAS.TAR y LETRAS2.TAR): que se
 * apuntan todas sin leerlas, que el índice dice lo mismo que la letra (al
 * leerla), que cada una tiene las letras del español y del catalán, la
 * sustitución por medidas (Calibri -> Carlito...) y que una letra de
 * documento que no está va con la Liberation de su clase. Dice «bien»/«MAL»
 * de cada cosa y acaba con «== letras: N bien, M mal».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include "letras.h"
#include "texto.h"

static int nb, nm;

static void mira(int cond, const char *que)
{
	printf("  %s %s\n", cond ? "bien:" : "MAL: ", que);
	if (cond)
		nb++;
	else
		nm++;
}

int ofi_principal(const char *args)
{
	const char *fam[LETRAS_MAX];
	int n, i, f, sis;
	char t[300];
	static const struct {
		const char *doc, *ve;
	} sust[] = {
		{ "Calibri", "Carlito" }, { "Cambria", "Caladea" }, { "Arial", "Liberation Sans" }, { "Helvetica", "Liberation Sans" },
		{ "Times New Roman", "Liberation Serif" }, { "Courier New", "Liberation Mono" }, { "Comic Sans MS", "Comic Neue" },
		{ "Consolas", "JetBrains Mono" }, { "Garamond", "EB Garamond" }, { "Georgia", "Noto Serif" },
		{ "Fuente Inventada Serif", "Liberation Serif" }, { "Otra Inventada", "Liberation Sans" }, { "Inventada Mono", "Liberation Mono" },
	};
	static const u32 letras[] = { 0xF1, 0xD1, 0xBF, 0xA1, 0x20AC, 0xB7, 0xE7, 0xE0, 0xE8, 0xF2, 0xEF, 0xFC, 0xE1, 0xE9, 0xED, 0xF3, 0xFA };
	int basico = args && !strcmp(args, "basico");

	letras_inicia();
	sis = letras_del_sistema();
	n = letras_familias(fam, LETRAS_MAX);
	snprintf(t, sizeof t, "%d letras del sistema apuntadas, %d familias en la lista (con las DejaVu)", sis, n);
	mira(basico ? sis == 7 : sis == 100, t);
	/* cada familia: se lee, el índice dice lo mismo que la letra, y tiene las letras */
	for (i = 0; i < n; i++) {
		int c = letra_cara(fam[i], 0, 0, &f), k, falta = 0;
		ttf *tt = letra_ttf(c);
		char lee[64];

		copia(lee, tt->familia, sizeof lee);
		for (k = 0; k < (int)(sizeof letras / sizeof letras[0]); k++) {
			int real;
			u32 g = letra_glifo(c, letras[k], &real);

			if (!g || real != c)
				falta++;
		}
		snprintf(t, sizeof t, "%s: se lee (%u glifos, em %u), es «%s» y tiene ñ ¿ ¡ € · ç à è ò ï ü (le faltan %d)", fam[i], tt->n_glifos, tt->em, fam[i], falta);
		mira(tt->n_glifos > 100 && !falta && iguales_sin_caja(letra_familia(c), fam[i]), t);
	}
	/* la negrita y la cursiva de verdad (no hechas a mano) donde las hay */
	{
		static const char *const cuatro[] = { "Liberation Sans", "Liberation Serif", "Carlito", "Caladea", "Noto Sans", "Lato", "JetBrains Mono", "Source Sans 3", "Comic Neue", 0 };

		for (i = 0; cuatro[i]; i++) {
			int a, b, c2;

			if (basico && i > 1)
				break;
			a = letra_cara(cuatro[i], 1, 0, &f);
			b = letra_cara(cuatro[i], 0, 1, &c2);
			if (basico) {
				snprintf(t, sizeof t, "%s negrita: la de verdad (falsas %d)", cuatro[i], f);
				mira(!f && letra_ttf(a)->negrita, t);
				continue;
			}
			snprintf(t, sizeof t, "%s negrita y cursiva: las de verdad (falsas %d y %d)", cuatro[i], f, c2);
			mira(!f && !c2 && letra_ttf(a)->negrita && letra_ttf(b)->cursiva, t);
		}
	}
	/* la sustitución por medidas (y lo que no está: la Liberation de su clase) */
	for (i = 0; i < (int)(sizeof sust / sizeof sust[0]); i++) {
		int c;

		if (basico && (i >= 6 && i < 10))
			continue;
		c = letra_cara(sust[i].doc, 0, 0, &f);
		snprintf(t, sizeof t, "«%s» se ve con «%s» (%s)", sust[i].doc, letra_familia(c), sust[i].ve);
		mira(iguales_sin_caja(letra_familia(c), sust[i].ve), t);
	}
	{
		const char *s = letra_sustituta("Calibri");

		mira(s && iguales(s, "Carlito"), "letra_sustituta(«Calibri») = «Carlito» (para decirlo en los cuadros)");
		mira(!letra_sustituta("Carlito"), "letra_sustituta(«Carlito») = NULL (está)");
		mira(letra_clase("Patrick Hand") == LC_MANO || basico, "Patrick Hand es «de mano» (el filtro del selector)");
		mira(letra_clase("Liberation Mono") == LC_MONO && letra_clase("Caladea") == LC_SERIF, "las clases del índice (mono, serif)");
		mira(basico || (letra_clase("Lobster") == LC_DECO && letra_clase("Bebas Neue") == LC_DECO && letra_clase("UnifrakturMaguntia") == LC_ANTIGUA &&
				letra_clase("Pinyon Script") == LC_ANTIGUA && letra_clase("Caveat") == LC_MANO),
		     "las clases nuevas del índice: decorativas (Lobster, Bebas Neue), caligrafía antigua (UnifrakturMaguntia, Pinyon Script), manuscritas (Caveat)");
	}
	/* las Carlito y Calibri, las mismas medidas: lo que avanza «Hola» */
	{
		int a = letra_cara("Carlito", 0, 0, &f), b = letra_cara("Calibri", 0, 0, &f);

		snprintf(t, sizeof t, "«Calibri» y «Carlito», la misma cara (%d y %d): mismas medidas", a, b);
		mira(a == b, t);
	}
	printf("== letras: %d bien, %d mal\n", nb, nm);
	return nm ? 1 : 0;
}
