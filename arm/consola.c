/* consola.c - la línea de órdenes por la serie, con edición: lo que llega de
 * la UART (por interrupción, a la cola de serie.c) se lee aquí octeto a
 * octeto, se junta en UTF-8 (tildes, ñ, ¿, ¡, € del teclado español del PC)
 * y se edita:
 *
 *   retroceso (0x7F o 0x08)     borra la letra de la izquierda
 *   Supr (ESC [ 3 ~)            borra la letra del cursor
 *   flechas izquierda/derecha   mueven el cursor por la línea
 *   flechas arriba/abajo        el historial (las 16 últimas órdenes)
 *   Inicio/Fin, Ctrl+A/Ctrl+E   al principio / al final
 *   Ctrl+U                      borra la línea; Ctrl+C la deja sin hacer
 *   Ctrl+L                      limpia la pantalla
 *   Tab                         completa el nombre de la orden
 *   Intro (\r, \n o \r\n)       la ejecuta (ordenes.c)
 *
 * Se contesta con lo que entiende cualquier terminal (PuTTY, minicom,
 * screen): las letras en UTF-8, \b y ESC [ n D / C / K. La línea cabe en 80
 * columnas con el indicador delante, para que el cursor no salte de fila.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

#define MAXL  66		/* «Hispa-ARM> » (11) + 66 + cursor < 80 */
#define NHIST 16

static u32 lin[MAXL], borrador[MAXL];
static int n, pos, nborrador;
static u32 hist[NHIST][MAXL];
static int hist_n[NHIST], nh, hb;
static int ansi, ansi_num, ss3;	/* las secuencias de escape a medias */
static u32 cp, minimo;
static int faltan, tras_cr;
u64 consola_ultima_tecla;

static void pon_unicode(u32 u)
{
	char b[4];
	if (u < 0x80) {
		serie_letra((char)u);
		return;
	}
	if (u < 0x800) {
		b[0] = (char)(0xC0 | (u >> 6));
		b[1] = (char)(0x80 | (u & 63));
		serie_letra(b[0]); serie_letra(b[1]);
		return;
	}
	if (u < 0x10000) {
		serie_letra((char)(0xE0 | (u >> 12)));
		serie_letra((char)(0x80 | ((u >> 6) & 63)));
		serie_letra((char)(0x80 | (u & 63)));
		return;
	}
	serie_letra((char)(0xF0 | (u >> 18)));
	serie_letra((char)(0x80 | ((u >> 12) & 63)));
	serie_letra((char)(0x80 | ((u >> 6) & 63)));
	serie_letra((char)(0x80 | (u & 63)));
}

static void escribe_desde(int i)
{
	for (; i < n; i++)
		pon_unicode(lin[i]);
}

static void atras(int k)
{
	if (k <= 0)
		return;
	if (k == 1) {
		serie_texto("\x1b[D");
		return;
	}
	char b[16];
	formato(b, sizeof b, "\x1b[%dD", k);
	serie_texto(b);
}

static void indicador(void)
{
	serie_texto(CONSOLA_INDICADOR);
}

/* vuelve a escribir la línea entera (tras un aviso o Ctrl+L) */
static void reescribe(void)
{
	indicador();
	escribe_desde(0);
	atras(n - pos);
}

static void reemplaza(const u32 *nueva, int nn)
{
	atras(pos);
	serie_texto("\x1b[K");
	for (int i = 0; i < nn; i++)
		lin[i] = nueva[i];
	n = pos = nn;
	escribe_desde(0);
}

static void inserta(u32 u)
{
	if (n >= MAXL) {
		serie_letra('\a');	/* llena: la campana */
		return;
	}
	for (int i = n; i > pos; i--)
		lin[i] = lin[i - 1];
	lin[pos] = u;
	n++;
	escribe_desde(pos);
	pos++;
	atras(n - pos);
}

static void borra_atras(void)
{
	if (pos == 0)
		return;
	for (int i = pos - 1; i < n - 1; i++)
		lin[i] = lin[i + 1];
	pos--;
	n--;
	serie_letra('\b');
	escribe_desde(pos);
	serie_letra(' ');
	atras(n - pos + 1);
}

static void suprime(void)
{
	if (pos == n)
		return;
	for (int i = pos; i < n - 1; i++)
		lin[i] = lin[i + 1];
	n--;
	escribe_desde(pos);
	serie_letra(' ');
	atras(n - pos + 1);
}

static void historial(int arriba)
{
	if (arriba) {
		if (hb == 0)
			return;
		if (hb == nh) {		/* lo que se estaba escribiendo, se guarda */
			for (int i = 0; i < n; i++)
				borrador[i] = lin[i];
			nborrador = n;
		}
		hb--;
		reemplaza(hist[hb], hist_n[hb]);
	} else {
		if (hb >= nh)
			return;
		hb++;
		if (hb == nh)
			reemplaza(borrador, nborrador);
		else
			reemplaza(hist[hb], hist_n[hb]);
	}
}

static int a_utf8(char *b, int tam)
{
	int k = 0;
	for (int i = 0; i < n; i++) {
		u32 u = lin[i];
		if (k + 4 >= tam)
			break;
		if (u < 0x80) b[k++] = (char)u;
		else if (u < 0x800) {
			b[k++] = (char)(0xC0 | (u >> 6));
			b[k++] = (char)(0x80 | (u & 63));
		} else if (u < 0x10000) {
			b[k++] = (char)(0xE0 | (u >> 12));
			b[k++] = (char)(0x80 | ((u >> 6) & 63));
			b[k++] = (char)(0x80 | (u & 63));
		} else {
			b[k++] = (char)(0xF0 | (u >> 18));
			b[k++] = (char)(0x80 | ((u >> 12) & 63));
			b[k++] = (char)(0x80 | ((u >> 6) & 63));
			b[k++] = (char)(0x80 | (u & 63));
		}
	}
	b[k] = 0;
	return k;
}

static void intro(void)
{
	char b[MAXL * 4 + 1];
	serie_texto("\n");
	a_utf8(b, sizeof b);
	/* al historial, si no está vacía ni es igual que la última */
	int vacia = 1;
	for (int i = 0; i < n; i++)
		if (lin[i] != ' ')
			vacia = 0;
	if (!vacia) {
		int igual = nh > 0 && hist_n[nh - 1] == n;
		for (int i = 0; igual && i < n; i++)
			if (hist[nh - 1][i] != lin[i])
				igual = 0;
		if (!igual) {
			if (nh == NHIST) {
				for (int k = 1; k < NHIST; k++) {
					memcpy(hist[k - 1], hist[k], sizeof hist[0]);
					hist_n[k - 1] = hist_n[k];
				}
				nh--;
			}
			memcpy(hist[nh], lin, sizeof lin);
			hist_n[nh] = n;
			nh++;
		}
	}
	hb = nh;
	n = pos = 0;
	if (!vacia)
		ordenes_ejecuta(b);
	indicador();
}

static void completa(void)
{
	if (pos != n)
		return;
	char b[MAXL * 4 + 1];
	a_utf8(b, sizeof b);
	for (char *p = b; *p; p++)
		if (*p == ' ')
			return;		/* solo el nombre de la orden */
	const char *unica = 0;
	int k = ordenes_completa(b, &unica);
	if (k == 1 && unica) {
		for (const char *p = unica + largo(b); *p; p++)
			inserta((u8)*p);
		inserta(' ');
	} else if (k > 1) {
		serie_texto("\n");
		ordenes_completa(b, 0);	/* las escribe */
		serie_texto("\n");
		reescribe();
	} else
		serie_letra('\a');
}

static void ansi_final(u8 c)
{
	switch (c) {
	case 'A': historial(1); break;
	case 'B': historial(0); break;
	case 'C': if (pos < n) { pos++; serie_texto("\x1b[C"); } break;
	case 'D': if (pos > 0) { pos--; serie_texto("\x1b[D"); } break;
	case 'H': atras(pos); pos = 0; break;
	case 'F': escribe_desde(pos); pos = n; break;
	case '~':
		if (ansi_num == 1 || ansi_num == 7) { atras(pos); pos = 0; }
		else if (ansi_num == 4 || ansi_num == 8) { escribe_desde(pos); pos = n; }
		else if (ansi_num == 3) suprime();
		break;
	default: break;
	}
}

void consola_octeto(int b)
{
	consola_ultima_tecla = segundos_encendido();
	if (ansi == 1) {
		ansi = 0;
		if (b == '[') { ansi = 2; ansi_num = 0; }
		else if (b == 'O') ss3 = 1;
		return;
	}
	if (ss3) {		/* ESC O x: las flechas en modo «aplicación» */
		ss3 = 0;
		ansi_num = 0;
		ansi_final((u8)b);
		return;
	}
	if (ansi == 2) {
		if (b >= '0' && b <= '9') {
			ansi_num = ansi_num * 10 + (b - '0');
			if (ansi_num > 999) ansi_num = 999;
			return;
		}
		if (b == ';')
			return;
		ansi = 0;
		ansi_final((u8)b);
		return;
	}
	if (faltan) {
		if ((b & 0xC0) == 0x80) {
			cp = (cp << 6) | (b & 63);
			if (--faltan == 0) {
				/* sin formas largas ni suplentes ni de más */
				if (cp >= minimo && !(cp >= 0xD800 && cp <= 0xDFFF) && cp <= 0x10FFFF)
					inserta(cp);
			}
			return;
		}
		faltan = 0;	/* mal formada: se olvida, y se mira este octeto */
	}
	int cr = tras_cr;
	tras_cr = 0;
	if (b >= 0xC2 && b <= 0xF4) {
		faltan = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1;
		cp = (u32)b & (b >= 0xF0 ? 7 : b >= 0xE0 ? 15 : 31);
		minimo = faltan == 1 ? 0x80 : faltan == 2 ? 0x800 : 0x10000;
		return;
	}
	switch (b) {
	case 0x1B: ansi = 1; break;
	case '\r': tras_cr = 1; intro(); break;
	case '\n': if (!cr) intro(); break;
	case 0x7F: case 0x08: borra_atras(); break;
	case 0x01: atras(pos); pos = 0; break;			/* Ctrl+A */
	case 0x05: escribe_desde(pos); pos = n; break;		/* Ctrl+E */
	case 0x15: atras(pos); serie_texto("\x1b[K"); n = pos = 0; break;  /* Ctrl+U */
	case 0x03:						/* Ctrl+C */
		serie_texto("^C\n");
		n = pos = 0;
		hb = nh;
		indicador();
		break;
	case 0x0C:						/* Ctrl+L */
		serie_texto("\x1b[2J\x1b[H");
		reescribe();
		break;
	case '\t': completa(); break;
	default:
		if (b >= 0x20 && b < 0x7F)
			inserta((u32)b);
		break;		/* lo demás (otros controles, 0x80-0xC1, F5-FF), fuera */
	}
}

int consola_ociosa(u64 segundos)
{
	return n == 0 && segundos_encendido() >= consola_ultima_tecla + segundos;
}

void consola_aviso(const char *s)
{
	serie_texto("\r\x1b[K");
	serie_texto(s);
	serie_texto("\n");
	reescribe();
}

void consola_inicia(void)
{
	n = pos = nh = hb = 0;
	consola_ultima_tecla = segundos_encendido();
	indicador();
}
