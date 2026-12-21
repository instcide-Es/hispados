/* avisos.c - (TERMO) el bloque de AVISOS IMPORTANTES (avisos.h). Puro: solo
 * da forma al texto; quien llama (termo.c) reúne los avisos de cada prueba.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifdef DI_ANFITRION
#include <stdio.h>
#include <string.h>
#else
#include "juego.h"	/* snprintf, strlen... (la biblioteca de C de Comprimidos) */
#endif
#include "avisos.h"

int aviso_pon(struct aviso *av, int n, int nivel, const char *txt)
{
	if (n < 0)
		return 0;
	if (n >= AV_MAX || !txt || !txt[0])
		return n;
	av[n].nivel = nivel == AV_MAL ? AV_MAL : AV_ATENCION;
	snprintf(av[n].txt, sizeof av[n].txt, "%s", txt);
	return n + 1;
}

/* un aviso, en una sola línea («  texto\r\n»): lo que llega puede traer saltos
 * o espacios dobles (el texto de otra prueba); se limpian */
static int una_linea(char *d, int cabe, int k, const char *t)
{
	int i;

	if (k < cabe - 3)
		d[k++] = ' ', d[k++] = ' ';
	for (i = 0; t[i] && k < cabe - 3; i++) {
		if (t[i] == '\r' || t[i] == '\n' || t[i] == ' ') {
			if (k && d[k - 1] != ' ')
				d[k++] = ' ';
		} else
			d[k++] = t[i];
	}
	while (k && d[k - 1] == ' ')
		k--;
	d[k++] = '\r';
	d[k++] = '\n';
	d[k] = 0;
	return k;
}

int avisos_bloque(char *d, int cabe, const struct aviso *av, int n)
{
	int k = 0, nivel, i;

	if (cabe < 64) {
		if (cabe > 0)
			d[0] = 0;
		return 0;
	}
	k += snprintf(d, (size_t)cabe, "*** AVISOS IMPORTANTES ***\r\n");
	if (n <= 0) {
		k += snprintf(d + k, (size_t)(cabe - k), "  Sin avisos importantes: nada ha salido MAL ni de ATENCIÓN.\r\n");
		return k;
	}
	/* primero lo grave (MAL), luego lo de ATENCIÓN; el texto de cada prueba ya
	 * dice cuál es (DISCO MAL / DISCO CON AVISOS, FALLADO, PARADA DE SEGURIDAD) */
	for (nivel = AV_MAL; nivel >= AV_ATENCION; nivel--)
		for (i = 0; i < n && k < cabe - 4; i++)
			if (av[i].nivel == nivel)
				k = una_linea(d, cabe, k, av[i].txt);
	return k;
}

int avisos_peor(const struct aviso *av, int n)
{
	int i, p = 0;

	for (i = 0; i < n; i++)
		if (av[i].nivel > p)
			p = av[i].nivel;
	return p;
}
