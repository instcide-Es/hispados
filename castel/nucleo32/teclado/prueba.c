/* prueba.c - (TABLETA) las pruebas del teclado en pantalla en Linux
 * (pruebas.sh: «teclado»): las órdenes, una por argumento:
 *   t:NOMBRE  tocar la tecla (los nombres de teclado.c: a, enye, esp, borra,
 *             mayus, num, abc, sim, arroba, barra, coma, punto, intro...)
 *   m:NOMBRE  mantenerla (las variantes)
 *   v:K       tocar la variante K
 *   p:K       tocar la propuesta K (3: Ocultar)
 *   n         un campo nuevo
 *   c:0|1     el corrector (y la corrección automática) apagado o encendido
 *   pinta:R   el teclado, a la imagen R (PPM)
 * Y dice, tras cada una, lo que hay en el campo y las propuestas:
 *   campo: «...»   propone: a|b|c
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "orto.h"
#include "orto_usuario.h"
#include "tp.h"
#include "teclado.h"

extern u32 tp_campo[];
extern u32 tp_n;

static void pon_ppm(lienzo *l, const char *r)
{
	FILE *f = fopen(r, "wb");
	int i;

	if (!f)
		return;
	fprintf(f, "P6\n%d %d\n255\n", l->an, l->al);
	for (i = 0; i < l->an * l->al; i++) {
		u32 c = l->p[i];

		fputc(c >> 16 & 255, f);
		fputc(c >> 8 & 255, f);
		fputc(c & 255, f);
	}
	fclose(f);
}

int main(int argc, char **argv)
{
	lienzo L;
	int i, x, y, an = 800, al = 600, letra = 0, corr = 1;
	char p[400];

	if (getenv("TECLADO_PANTALLA"))
		sscanf(getenv("TECLADO_PANTALLA"), "%dx%d", &an, &al);
	if (getenv("TECLADO_LETRA"))
		letra = atoi(getenv("TECLADO_LETRA"));
	orto_inicia_sistema("teclado");
	tk_prepara(an, al, letra);
	lz_nuevo(&L, an, tk_alto_ventana());
	tk_ajustes(1, 1);
	tk_campo_nuevo();
	for (i = 1; i < argc; i++) {
		const char *a = argv[i];
		int ok = 1;

		if (!strncmp(a, "t:", 2) || !strncmp(a, "m:", 2)) {
			ok = tk_donde(a + 2, 0, &x, &y);
			if (ok)
				tk_toque(x, y, a[0] == 'm');
		} else if (!strncmp(a, "v:", 2)) {
			ok = tk_donde("variante", atoi(a + 2), &x, &y);
			if (ok)
				tk_toque(x, y, 0);
		} else if (!strncmp(a, "p:", 2)) {
			ok = tk_donde("propuesta", atoi(a + 2), &x, &y);
			if (ok)
				tk_toque(x, y, 0);
		} else if (!strcmp(a, "n")) {
			tp_n = 0;
			tp_campo[0] = 0;
			tk_campo_nuevo();
		} else if (!strncmp(a, "c:", 2)) {
			corr = atoi(a + 2);
			tk_ajustes(corr, corr);
			tk_campo_nuevo();
		} else if (!strncmp(a, "pinta:", 6)) {
			tk_pinta(&L);
			pon_ppm(&L, a + 6);
		}
		if (!ok)
			printf("no está: %s\n", a);
	}
	{
		char *t = utf8_de_u32(tp_campo, tp_n);

		printf("campo: «%s»\n", t ? t : "");
		so_suelta(t);
	}
	tk_propuestas(p, sizeof p);
	printf("propone: %s\n", p);
	printf("página: %d\n", tk_pagina());
	return 0;
}

/* (so_anfitrion.c llama a ofi_principal desde su main, que aquí no se usa) */
int ofi_principal(const char *args)
{
	(void)args;
	return 0;
}
