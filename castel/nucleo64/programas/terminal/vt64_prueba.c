/* vt64_prueba.c - Hispa-64, el TERMINAL: la prueba del emulador (vt64.c) y
 * de los colores (paletas.h) en el anfitrión, con ASan y UBSan
 * (pruebas_terminal.sh): lo que se escribe y dónde queda, lo que envuelve
 * el ancho (y sigue en la línea de abajo al copiar), lo guardado (10.000
 * líneas: las de más se tiran, sin perder la numeración), ED 3, la otra
 * pantalla (que no guarda), cambiar de tamaño (lo de arriba, a lo
 * guardado), los colores de 256 y de 24 bits, UTF-8 con ñ y las letras
 * anchas, las preguntas (DA1, DSR), las teclas, el pegado entre corchetes,
 * el ratón de los programas; y el contraste de las WCAG de los 16 colores
 * de cada tema contra su fondo.
 * Dice «bien»/«MAL» de cada cosa y acaba con «vt64: N bien, M mal».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "vt64.h"
#include "paletas.h"

static int bien, mal;
#define MIRA(c, d) do { if (c) { bien++; printf("  bien: %s\n", d); } else { mal++; printf("  MAL:  %s (línea %d)\n", d, __LINE__); } } while (0)

static void entra(struct vt *t, const char *s)
{
	vt_entra(t, (const uint8_t *)s, (uint32_t)strlen(s));
}

/* el texto de la fila y de la pantalla */
static const char *fila(struct vt *t, int y)
{
	static char d[4096];
	uint64_t l = vt_primera(t) + (uint64_t)t->hist_n + (uint64_t)y;
	int n = vt_texto(t, l, 0, l, t->cols, d, sizeof d - 1);

	d[n] = 0;
	return d;
}

static double lum(uint32_t c)
{
	double v[3];
	int i;

	for (i = 0; i < 3; i++) {
		double x = ((c >> (16 - 8 * i)) & 255) / 255.0;

		v[i] = x <= 0.03928 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
	}
	return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
}

static double contraste(uint32_t a, uint32_t b)
{
	double x = lum(a), y = lum(b);

	return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

int main(void)
{
	struct vt t;
	char d[65536], o[64];
	int i, n, sigue = 0;
	uint64_t l;

	printf("== vt64: el emulador del Terminal ==\n");
	MIRA(vt_inicia(&t, 20, 5, VT_HISTORIA) == 0, "vt_inicia (20 x 5, con 10.000 líneas guardadas)");
	entra(&t, "hola\r\nadiós ñandú");
	MIRA(!strcmp(fila(&t, 0), "hola") && !strcmp(fila(&t, 1), "adiós ñandú") && t.cx == 11 && t.cy == 1, "el texto y el cursor (UTF-8 con ñ y tildes)");
	entra(&t, "\r\n0123456789abcdefghijKLMN");
	MIRA(!strcmp(fila(&t, 2), "0123456789abcdefghij") && !strcmp(fila(&t, 3), "KLMN"), "envolver al llegar al borde");
	vt_linea_de(&t, vt_primera(&t) + 2, &n, &sigue);
	MIRA(sigue == 1, "la línea envuelta «sigue» en la de abajo");
	l = vt_primera(&t) + 2;
	n = vt_texto(&t, l, 0, l + 1, 20, d, sizeof d);
	d[n] = 0;
	MIRA(!strcmp(d, "0123456789abcdefghijKLMN"), "copiarla: entera, sin salto");
	/* lo que sube */
	for (i = 0; i < 30000; i++) {
		char b[32];

		snprintf(b, sizeof b, "\r\nlínea %d", i);
		entra(&t, b);
	}
	MIRA(t.hist_n == VT_HISTORIA, "10.000 líneas guardadas, ni una más");
	MIRA(vt_total(&t) - vt_primera(&t) == (uint64_t)VT_HISTORIA + 5, "la numeración: lo guardado y la pantalla");
	{
		const struct vt_celda *c = vt_linea_de(&t, vt_primera(&t) + (uint64_t)t.hist_n - 1, &n, NULL);
		char b[32];

		for (i = 0; c && i < n && i < 31; i++)
			b[i] = c[i].c < 128 ? (char)c[i].c : '?';
		b[i] = 0;
		MIRA(!strcmp(b, "l?nea 29994"), "la última guardada es la de justo encima de la pantalla");
	}
	MIRA(!strcmp(fila(&t, 4), "línea 29999"), "la de abajo de la pantalla, la última");
	entra(&t, "\x1b[3J");
	MIRA(t.hist_n == 0, "ED 3 borra lo guardado");
	/* la otra pantalla no guarda */
	entra(&t, "\x1b[?1049h");
	for (i = 0; i < 20; i++)
		entra(&t, "x\r\n");
	MIRA(t.hist_n == 0 && t.alterna, "la otra pantalla (1049) no guarda lo que sube");
	entra(&t, "\x1b[?1049l");
	MIRA(!t.alterna && !strcmp(fila(&t, 4), "línea 29999"), "volver de la otra pantalla: lo de antes, intacto");
	/* el tamaño */
	MIRA(vt_tamano(&t, 30, 3) == 0 && t.cols == 30 && t.filas == 3, "cambiar de tamaño (30 x 3)");
	MIRA(t.hist_n == 2 && !strcmp(fila(&t, 2), "línea 29999"), "al encoger, lo de arriba a lo guardado; el cursor, con su línea");
	MIRA(vt_tamano(&t, 300, 100) == 0 && t.cols == 300 && t.filas == 100, "y grande (300 x 100)");
	vt_libre(&t);
	/* los colores y las letras */
	vt_inicia(&t, 80, 24, 100);
	entra(&t, "\x1b[38;5;196mR\x1b[48;2;1;2;3mF\x1b[1;4mN\x1b[0m");
	MIRA(t.p[0].fg == (VT_IDX | 196) && t.p[1].bg == (VT_RGB | 0x010203) && (t.p[2].at & (VT_NEGRITA | VT_SUBRAYA)) == (VT_NEGRITA | VT_SUBRAYA),
	     "SGR: 256 colores, 24 bits, negrita y subrayado");
	MIRA(vt_rgb(&t, VT_IDX | 196, 0) == 0xFF0000 && vt_rgb(&t, VT_IDX | 244, 0) == 0x808080, "la paleta de 256 (el cubo y los grises)");
	t.paleta = pal_claro;
	MIRA(vt_rgb(&t, VT_IDX | 1, 0) == pal_claro[1], "los 16 de la paleta del tema");
	entra(&t, "\r\n漢字ñ");
	MIRA((t.p[80].at & VT_ANCHA) && (t.p[81].at & VT_SEGUNDA) && t.p[84].c == 0xF1 && t.cx == 5, "las letras anchas: dos columnas");
	/* las preguntas */
	t.nresp = 0;
	entra(&t, "\x1b[c\x1b[6n");
	MIRA(t.nresp > 0 && strstr(t.resp, "\x1b[?62;22c") && strstr(t.resp, "\x1b[2;6R"), "DA1 y DSR (la posición del cursor)");
	entra(&t, "\x1b]0;mi título\x07");
	MIRA(t.titulo_nuevo && !strcmp(t.titulo, "mi título"), "el título (OSC 0)");
	/* las teclas */
	n = vt_tecla(&t, VT_T_ARRIBA, 0, o);
	MIRA(n == 3 && !memcmp(o, "\x1b[A", 3), "la flecha arriba");
	entra(&t, "\x1b[?1h");
	n = vt_tecla(&t, VT_T_ARRIBA, 0, o);
	MIRA(n == 3 && !memcmp(o, "\x1bOA", 3), "la flecha arriba, en el modo de aplicación");
	n = vt_tecla(&t, VT_T_DERECHA, VT_M_CTRL, o);
	MIRA(n == 6 && !memcmp(o, "\x1b[1;5C", 6), "Ctrl+flecha");
	n = vt_tecla(&t, 0xF1, 0, o);
	MIRA(n == 2 && !memcmp(o, "\xc3\xb1", 2), "la ñ, en UTF-8");
	n = vt_tecla(&t, 'c', VT_M_CTRL, o);
	MIRA(n == 1 && o[0] == 3, "Ctrl+C");
	/* el pegado */
	entra(&t, "\x1b[?2004h");
	n = vt_pega(&t, "a\nb\x1b", 4, d);
	d[n] = 0;
	MIRA(!strcmp(d, "\x1b[200~a\rb\x1b[201~"), "el pegado entre corchetes (sin ESC dentro)");
	/* el ratón */
	MIRA(vt_raton(&t, 0, 0, 1, 1, 0, o) == 0, "sin pedirlo, el ratón no se manda");
	entra(&t, "\x1b[?1000h\x1b[?1006h");
	n = vt_raton(&t, 0, 0, 9, 4, 0, o);
	o[n] = 0;
	MIRA(!strcmp(o, "\x1b[<0;10;5M"), "el ratón (1000 y 1006): pulsar");
	n = vt_raton(&t, 0, 1, 9, 4, 0, o);
	o[n] = 0;
	MIRA(!strcmp(o, "\x1b[<0;10;5m"), "el ratón: soltar");
	MIRA(vt_raton(&t, 32, 0, 3, 3, 0, o) == 0, "el ratón: mover pulsado no va con 1000");
	vt_libre(&t);
	/* el contraste de los colores (WCAG) */
	{
		int k, bueno = 1;
		double peor = 99;

		for (k = 0; k < 16; k++) {
			double c = contraste(pal_claro[k], FONDO_CLARO);

			if (c < 4.5)
				bueno = 0, printf("    (claro, %d: %.2f:1)\n", k, c);
			if (c < peor)
				peor = c;
		}
		snprintf(d, sizeof d, "el tema claro: los 16 con 4,5:1 o más contra el blanco (el peor, %.2f:1); la tinta, %.2f:1", peor,
			 contraste(TINTA_CLARO, FONDO_CLARO));
		MIRA(bueno && contraste(TINTA_CLARO, FONDO_CLARO) >= 7, d);
		bueno = 1;
		peor = 99;
		for (k = 1; k < 16; k++) {
			double c = contraste(pal_oscuro[k], FONDO_OSCURO);

			if (c < 4.5)
				bueno = 0, printf("    (oscuro, %d: %.2f:1)\n", k, c);
			if (c < peor)
				peor = c;
		}
		snprintf(d, sizeof d, "el tema oscuro: del 1 al 15 con 4,5:1 o más contra su fondo (el peor, %.2f:1); la tinta, %.2f:1", peor,
			 contraste(TINTA_OSCURO, FONDO_OSCURO));
		MIRA(bueno && contraste(TINTA_OSCURO, FONDO_OSCURO) >= 7, d);
	}
	printf("vt64: %d bien, %d mal\n", bien, mal);
	return mal != 0;
}
