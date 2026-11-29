/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/ui.c - Hispa-64, etapa 12: lo que ven INSTALAR
 * y ACTUALIZAR (ui.h), en texto o en una ventana del escritorio (con la capa
 * «so» de la oficina: oficina/comun/so.h y so_hispa64.c, y su lienzo). */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <termios.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "ui.h"

#define MAX_LINEAS 40
#define MAX_OP 16

static int con_ventana, v;
static char prog[32], titulo_[160], tit_pant[200];
static char lineas[MAX_LINEAS][400];
static int destacada[MAX_LINEAS], n_lineas;
static lienzo L;
static int AN = 720, AL = 520;

/* ---- lo que se dice por la salida ---- */
void ui_dice(const char *f, ...)
{
	char t[600];
	va_list a;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	if (con_ventana) {
		dice("%s: %s", prog, t);
	} else {
		/* (en texto, por la salida de error: la consola también lo ve, pero
		 * como una línea aparte, para las pruebas) */
		fprintf(stderr, "%s: %s\n", prog, t);
	}
}

/* ---- la ventana ---- */
static void pinta_parrafos(int *y)
{
	int k;

	for (k = 0; k < n_lineas; k++) {
		const char *p = lineas[k];
		char renglon[400];
		u32 col = destacada[k] ? 0xA01818 : 0x1A1E24;

		/* (partido por palabras al ancho de la ventana) */
		while (*p) {
			int n = 0, ultimo = -1;

			while (p[n]) {
				memcpy(renglon, p, (size_t)n + 1);
				renglon[n + 1] = 0;
				if (lz_ui_ancho(renglon) > AN - 48)
					break;
				if (p[n] == ' ')
					ultimo = n;
				n++;
			}
			if (p[n] && ultimo > 0)
				n = ultimo;
			memcpy(renglon, p, (size_t)n);
			renglon[n] = 0;
			if (destacada[k])
				lz_ui_negrita(&L, 24, *y, renglon, col);
			else
				lz_ui(&L, 24, *y, renglon, col);
			*y += lz_ui_alto() + 2;
			p += n;
			while (*p == ' ')
				p++;
		}
		*y += 8;
	}
}

/* un texto partido por palabras al ancho de la ventana (pinta: 0 solo lo mide); la y de después */
static int envuelve(const char *p, int negrita, u32 col, int pinta, int y)
{
	char renglon[400];

	while (*p) {
		int n = 0, ultimo = -1;

		while (p[n]) {
			memcpy(renglon, p, (size_t)n + 1);
			renglon[n + 1] = 0;
			if ((negrita ? lz_ui_ancho_negrita(renglon) : lz_ui_ancho(renglon)) > AN - 48)
				break;
			if (p[n] == ' ')
				ultimo = n;
			n++;
		}
		if (p[n] && ultimo > 0)
			n = ultimo;
		memcpy(renglon, p, (size_t)n);
		renglon[n] = 0;
		if (pinta) {
			if (negrita)
				lz_ui_negrita(&L, 24, y, renglon, col);
			else
				lz_ui(&L, 24, y, renglon, col);
		}
		y += lz_ui_alto() + 2;
		p += n;
		while (*p == ' ')
			p++;
	}
	return y;
}

static void pinta_base(void)
{
	int y;

	lz_sin_recorte(&L);
	lz_rect(&L, 0, 0, L.an, L.al, 0xF4F5F7);
	lz_rect(&L, 0, 0, L.an, 52, 0x23527C);
	lz_ui_negrita(&L, 24, 33, tit_pant, 0xFFFFFF);
	y = 84;
	pinta_parrafos(&y);
	(void)y;
}

static int y_tras_parrafos(void)
{
	int y = 84;
	lienzo guarda = L;

	/* (lo mismo que pinta_parrafos, sin pintar: sobre un lienzo de mentira) */
	(void)guarda;
	{
		int k;

		for (k = 0; k < n_lineas; k++) {
			const char *p = lineas[k];
			char renglon[400];

			while (*p) {
				int n = 0, ultimo = -1;

				while (p[n]) {
					memcpy(renglon, p, (size_t)n + 1);
					renglon[n + 1] = 0;
					if (lz_ui_ancho(renglon) > AN - 48)
						break;
					if (p[n] == ' ')
						ultimo = n;
					n++;
				}
				if (p[n] && ultimo > 0)
					n = ultimo;
				y += lz_ui_alto() + 2;
				p += n;
				while (*p == ' ')
					p++;
			}
			y += 8;
		}
	}
	return y;
}

static void muestra(void)
{
	so_mapa(v, 0, 0, L.an, L.al, L.p, L.paso);
}

/* espera un suceso; 0 si se cierra la ventana */
static int suceso(so_suceso *s)
{
	for (;;) {
		if (!so_lee_suceso(v, s, 1))
			continue;
		if (s->clase == SO_CERRAR || s->clase == SO_SALE)
			return 0;
		if (s->clase == SO_TAMANO && s->x > 200 && s->y > 160) {
			lz_suelta(&L);
			AN = s->x;
			AL = s->y;
			lz_nuevo(&L, AN, AL);
			s->clase = SO_FOCO;	/* (que se pinte otra vez) */
		}
		return 1;
	}
}

/* ---- lo común ---- */
void ui_inicia(const char *programa, const char *titulo, int ventana)
{
	snprintf(prog, sizeof prog, "%s", programa);
	snprintf(titulo_, sizeof titulo_, "%s", titulo);
	con_ventana = ventana;
	if (ventana) {
		int an, al;

		letras_inicia();
		so_pantalla(&an, &al);
		if (an < AN + 40)
			AN = an - 40;
		if (al < AL + 80)
			AL = al - 80;
		v = so_ventana(titulo, AN, AL);
		if (!v || !lz_nuevo(&L, AN, AL)) {
			con_ventana = 0;
			return;
		}
		so_centra(v);
		ui_dice("la ventana, abierta (%dx%d)", AN, AL);
	} else {
		printf("\n== %s ==\n", titulo);
	}
}

void ui_pantalla(const char *titulo)
{
	n_lineas = 0;
	snprintf(tit_pant, sizeof tit_pant, "%s", titulo);
	ui_dice("pantalla: %s", titulo);
	if (!con_ventana)
		printf("\n-- %s --\n", titulo);
}

static void parrafo(int dest, const char *f, va_list a)
{
	char t[400];

	vsnprintf(t, sizeof t, f, a);
	if (n_lineas < MAX_LINEAS) {
		snprintf(lineas[n_lineas], sizeof lineas[0], "%s", t);
		destacada[n_lineas++] = dest;
	}
	if (!con_ventana)
		printf(dest ? "  ¡%s\n" : "  %s\n", t);
}

void ui_texto(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	parrafo(0, f, a);
	va_end(a);
}

void ui_aviso(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	parrafo(1, f, a);
	va_end(a);
}

/* (en texto) una línea de la entrada, sin el salto; -1 al acabarse */
static int linea(char *d, int cabe)
{
	size_t l;

	fflush(stdout);
	if (!fgets(d, cabe, stdin))
		return -1;
	l = strlen(d);
	while (l && (d[l - 1] == '\n' || d[l - 1] == '\r'))
		d[--l] = 0;
	return 0;
}

int ui_elige(const char *pregunta, const char **op, int n)
{
	int sel = 0, k;

	ui_dice("elegir: %s (%d opciones)", pregunta, n);
	if (!con_ventana) {
		char t[64];

		printf("  %s\n", pregunta);
		for (k = 0; k < n; k++)
			printf("    %d) %s\n", k + 1, op[k]);
		for (;;) {
			printf("  Escriba el número (Intro sin nada: salir): ");
			if (linea(t, sizeof t) || !t[0]) {
				ui_dice("elegido: nada (salir)");
				return -1;
			}
			k = atoi(t);
			if (k >= 1 && k <= n) {
				ui_dice("elegido: %d (%s)", k, op[k - 1]);
				return k - 1;
			}
			printf("  (de 1 a %d)\n", n);
		}
	}
	for (;;) {
		so_suceso s;
		int y, y0;

		pinta_base();
		y = y_tras_parrafos();
		y0 = y = envuelve(pregunta, 1, 0x1A1E24, 1, y + 4) + 2;
		for (k = 0; k < n; k++) {
			char t[300];

			snprintf(t, sizeof t, "%d.  %s", k + 1, op[k]);
			if (k == sel) {
				lz_redondeado(&L, 20, y, AN - 40, 30, 6, 0x23527C);
				lz_ui_negrita(&L, 34, y + 20, t, 0xFFFFFF);
			} else {
				lz_marco_redondeado(&L, 20, y, AN - 40, 30, 6, 0xA0A6AE);
				lz_ui(&L, 34, y + 20, t, 0x1A1E24);
			}
			y += 36;
		}
		lz_ui(&L, 24, AL - 14, "Las flechas y Intro (o un clic); Esc: salir", 0x5A6470);
		muestra();
		if (!suceso(&s))
			return -1;
		if (s.clase == SO_TECLA) {
			if (s.tecla == SO_T_ARRIBA && sel > 0)
				sel--;
			else if (s.tecla == SO_T_ABAJO && sel < n - 1)
				sel++;
			else if (s.tecla >= '1' && s.tecla < '1' + (u32)n)
				sel = (int)(s.tecla - '1');
			else if (s.tecla == SO_INTRO || s.tecla == 13) {
				ui_dice("elegido: %d (%s)", sel + 1, op[sel]);
				return sel;
			} else if (s.tecla == SO_ESC) {
				ui_dice("elegido: nada (salir)");
				return -1;
			}
		} else if (s.clase == SO_BAJA && s.y >= y0 && s.y < y0 + 36 * n && s.x >= 20 && s.x < AN - 20) {
			sel = (s.y - y0) / 36;
			ui_dice("elegido: %d (%s)", sel + 1, op[sel]);
			return sel;
		}
	}
}

/* [etapa 13] (oculta: una contraseña: sin eco en texto, puntos en la
 * ventana, y no se dice por la salida) */
static int pide_(const char *pregunta, char *d, int cabe, int oculta)
{
	int n;

	ui_dice("pregunta: %s", pregunta);
	if (!con_ventana) {
		struct termios t, sin;
		int tty = oculta && tcgetattr(0, &t) == 0, r;

		printf("  %s ", pregunta);
		if (tty) {
			sin = t;
			sin.c_lflag &= ~(tcflag_t)ECHO;
			tcsetattr(0, TCSANOW, &sin);
		}
		r = linea(d, cabe);
		if (tty) {
			tcsetattr(0, TCSANOW, &t);
			printf("\n");
		}
		if (r) {
			ui_dice("respuesta: (nada: fin de la entrada)");
			return -1;
		}
		if (oculta)
			ui_dice("respuesta: (la contraseña, %d octetos)", (int)strlen(d));
		else
			ui_dice("respuesta: «%s»", d);
		return 0;
	}
	d[0] = 0;
	n = 0;
	for (;;) {
		so_suceso s;
		int y;

		pinta_base();
		y = y_tras_parrafos();
		y = envuelve(pregunta, 1, 0x1A1E24, 1, y + 4) - 4;
		lz_rect(&L, 22, y, AN - 44, 32, 0xFFFFFF);
		lz_marco(&L, 22, y, AN - 44, 32, 0x23527C);
		if (oculta) {
			char pt[200];
			int k, m = 0;

			/* (un punto por letra: las de UTF-8, una) */
			for (k = 0; d[k] && m + 4 < (int)sizeof pt; k++)
				if ((d[k] & 0xC0) != 0x80) {
					memcpy(pt + m, "\xe2\x80\xa2", 3);
					m += 3;
				}
			pt[m] = 0;
			lz_ui(&L, 32, y + 21, pt, 0x1A1E24);
			lz_rect(&L, 32 + lz_ui_ancho(pt) + 1, y + 7, 2, 18, 0x1A1E24);
		} else {
			lz_ui(&L, 32, y + 21, d, 0x1A1E24);
			lz_rect(&L, 32 + lz_ui_ancho(d) + 1, y + 7, 2, 18, 0x1A1E24);
		}
		lz_ui(&L, 24, AL - 14, "Escriba y pulse Intro; Esc: salir", 0x5A6470);
		muestra();
		if (!suceso(&s))
			return -1;
		if (s.clase != SO_TECLA)
			continue;
		if (s.tecla == SO_INTRO || s.tecla == 13) {
			if (oculta)
				ui_dice("respuesta: (la contraseña, %d octetos)", (int)strlen(d));
			else
				ui_dice("respuesta: «%s»", d);
			return 0;
		}
		if (s.tecla == SO_ESC) {
			ui_dice("respuesta: (Esc: salir)");
			return -1;
		}
		if (s.tecla == SO_RETROCESO || s.tecla == 127) {
			while (n > 0 && (d[n - 1] & 0xC0) == 0x80)
				n--;
			if (n > 0)
				n--;
			d[n] = 0;
		} else if (s.tecla >= 32 && s.tecla < SO_T_BASE && !(s.mods & SO_CON_CONTROL) && n + 4 < cabe) {
			u32 t = s.tecla;

			if (t < 0x80) {
				d[n++] = (char)t;
			} else if (t < 0x800) {
				d[n++] = (char)(0xC0 | (t >> 6));
				d[n++] = (char)(0x80 | (t & 63));
			} else {
				d[n++] = (char)(0xE0 | (t >> 12));
				d[n++] = (char)(0x80 | ((t >> 6) & 63));
				d[n++] = (char)(0x80 | (t & 63));
			}
			d[n] = 0;
		}
	}
}

int ui_confirma_admin(const char *que)
{
	const char *e = getenv("HISPA_CONFIRMA");
	char t[200], r = 0;
	int a, b, n;

	if (!e || sscanf(e, "%d,%d", &a, &b) != 2 || a < 3 || b < 3)
		return -1;
	ui_texto("Falta la contraseña de un administrador: la pide Hispa-64 en su pantalla (no en esta ventana).");
	ui_dice("pide la contraseña de un administrador a VENTANAS: %s", que);
	n = snprintf(t, sizeof t, "%s\n", que);
	if (n <= 0 || n >= (int)sizeof t || write(a, t, (size_t)n) != n)
		return 0;
	while ((n = (int)read(b, &r, 1)) < 0 && errno == EINTR)
		;
	ui_dice("la contraseña de un administrador: %s", n == 1 && r == 'S' ? "bien" : "no");
	return n == 1 && r == 'S';
}

int ui_pide(const char *pregunta, char *d, int cabe)
{
	return pide_(pregunta, d, cabe, 0);
}

int ui_pide_clave(const char *pregunta, char *d, int cabe)
{
	return pide_(pregunta, d, cabe, 1);
}

void ui_progreso(int tanto, const char *f, ...)
{
	char t[300];
	va_list a;
	static int dicho = -1;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	if (tanto < 0)
		tanto = 0;
	if (tanto > 100)
		tanto = 100;
	if (tanto / 10 != dicho / 10 || tanto == 100 || tanto == 0) {
		ui_dice("%d %%: %s", tanto, t);
		dicho = tanto;
	}
	if (!con_ventana) {
		static int visto = -1;

		/* (en texto, una línea cada vez que cambia el tanto por ciento) */
		if (tanto != visto)
			printf("  [%3d %%] %s\n", tanto, t);
		visto = tanto;
		fflush(stdout);
		return;
	}
	{
		int y;

		pinta_base();
		y = y_tras_parrafos() + 10;
		lz_rect(&L, 24, y, AN - 48, 22, 0xFFFFFF);
		lz_marco(&L, 24, y, AN - 48, 22, 0x5A6470);
		lz_rect(&L, 26, y + 2, (AN - 52) * tanto / 100, 18, 0x2E8B3E);
		lz_ui(&L, 24, y + 46, t, 0x1A1E24);
		muestra();
	}
}

void ui_espera(const char *f, ...)
{
	char t[300];
	va_list a;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	ui_dice("espera: %s", t);
	if (!con_ventana) {
		char x[16];

		printf("  %s ", t);
		linea(x, sizeof x);
		return;
	}
	for (;;) {
		so_suceso s;
		int y;

		pinta_base();
		y = y_tras_parrafos() + 6;
		envuelve(t, 0, 0x1A1E24, 1, y + 4);
		lz_redondeado(&L, AN - 160, AL - 52, 136, 34, 6, 0x23527C);
		lz_ui_negrita(&L, AN - 160 + 68 - lz_ui_ancho_negrita("Aceptar") / 2, AL - 29, "Aceptar", 0xFFFFFF);
		muestra();
		if (!suceso(&s))
			return;
		if (s.clase == SO_TECLA && (s.tecla == SO_INTRO || s.tecla == 13 || s.tecla == SO_ESC))
			return;
		if (s.clase == SO_BAJA && s.x >= AN - 160 && s.y >= AL - 52)
			return;
	}
}

void ui_fin(void)
{
	if (con_ventana && v)
		so_cierra_ventana(v);
	ui_dice("fin");
}
