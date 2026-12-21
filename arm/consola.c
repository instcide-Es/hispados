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
 * Desde la 0.0.3 hay VARIAS consolas con la misma edición: la de la serie
 * (con la pantalla) y la remota por la red (remoto.c), cada una con su línea,
 * su historial y su salida. Lo que escriben las órdenes va a la consola que
 * las está ejecutando (con_letra/con_texto/con_dice).
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "hispa.h"

Consola con_serie;		/* la del cable (y la pantalla) */
Consola *con_actual = &con_serie;	/* a la que van con_letra()... */
u64 consola_ultima_tecla;
#define C con_actual

void con_letra(char c)
{
	if (C == &con_serie && diario_captura)
		diario_letra(c);
	if (C->sal)
		C->sal(c);
}

void con_texto(const char *s)
{
	while (*s) {
		if (*s == '\n')
			con_letra('\r');
		con_letra(*s++);
	}
}

void con_dice(const char *f, ...)
{
	char b[256];
	va_list a;
	__builtin_va_start(a, f);
	formato_v(b, sizeof b, f, a);
	__builtin_va_end(a);
	con_texto(b);
	con_texto("\n");
}

static void pon_unicode(u32 u)
{
	char b[4];
	if (u < 0x80) {
		con_letra((char)u);
		return;
	}
	if (u < 0x800) {
		b[0] = (char)(0xC0 | (u >> 6));
		b[1] = (char)(0x80 | (u & 63));
		con_letra(b[0]); con_letra(b[1]);
		return;
	}
	if (u < 0x10000) {
		con_letra((char)(0xE0 | (u >> 12)));
		con_letra((char)(0x80 | ((u >> 6) & 63)));
		con_letra((char)(0x80 | (u & 63)));
		return;
	}
	con_letra((char)(0xF0 | (u >> 18)));
	con_letra((char)(0x80 | ((u >> 12) & 63)));
	con_letra((char)(0x80 | ((u >> 6) & 63)));
	con_letra((char)(0x80 | (u & 63)));
}

static void escribe_desde(int i)
{
	for (; i < C->n; i++)
		pon_unicode(C->lin[i]);
}

static void atras(int k)
{
	if (k <= 0)
		return;
	if (k == 1) {
		con_texto("\x1b[D");
		return;
	}
	char b[16];
	formato(b, sizeof b, "\x1b[%dD", k);
	con_texto(b);
}

static void indicador(void)
{
	con_texto(CONSOLA_INDICADOR);
}

/* vuelve a escribir la línea entera (tras un aviso o Ctrl+L) */
static void reescribe(void)
{
	indicador();
	escribe_desde(0);
	atras(C->n - C->pos);
}

static void reemplaza(const u32 *nueva, int nn)
{
	atras(C->pos);
	con_texto("\x1b[K");
	for (int i = 0; i < nn; i++)
		C->lin[i] = nueva[i];
	C->n = C->pos = nn;
	escribe_desde(0);
}

static void inserta(u32 u)
{
	if (C->n >= CONSOLA_MAXL) {
		con_letra('\a');	/* llena: la campana */
		return;
	}
	for (int i = C->n; i > C->pos; i--)
		C->lin[i] = C->lin[i - 1];
	C->lin[C->pos] = u;
	C->n++;
	escribe_desde(C->pos);
	C->pos++;
	atras(C->n - C->pos);
}

static void borra_atras(void)
{
	if (C->pos == 0)
		return;
	for (int i = C->pos - 1; i < C->n - 1; i++)
		C->lin[i] = C->lin[i + 1];
	C->pos--;
	C->n--;
	con_letra('\b');
	escribe_desde(C->pos);
	con_letra(' ');
	atras(C->n - C->pos + 1);
}

static void suprime(void)
{
	if (C->pos == C->n)
		return;
	for (int i = C->pos; i < C->n - 1; i++)
		C->lin[i] = C->lin[i + 1];
	C->n--;
	escribe_desde(C->pos);
	con_letra(' ');
	atras(C->n - C->pos + 1);
}

static void historial(int arriba)
{
	if (arriba) {
		if (C->hb == 0)
			return;
		if (C->hb == C->nh) {		/* lo que se estaba escribiendo, se guarda */
			for (int i = 0; i < C->n; i++)
				C->borrador[i] = C->lin[i];
			C->nborrador = C->n;
		}
		C->hb--;
		reemplaza(C->hist[C->hb], C->hist_n[C->hb]);
	} else {
		if (C->hb >= C->nh)
			return;
		C->hb++;
		if (C->hb == C->nh)
			reemplaza(C->borrador, C->nborrador);
		else
			reemplaza(C->hist[C->hb], C->hist_n[C->hb]);
	}
}

static int a_utf8(char *b, int tam)
{
	int k = 0;
	for (int i = 0; i < C->n; i++) {
		u32 u = C->lin[i];
		if (k + 4 > tam - 1)	/* sitio para la letra más larga (4) y el cero final */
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
	char b[CONSOLA_MAXL * 4 + 1];
	con_texto("\n");
	a_utf8(b, sizeof b);
	/* al historial, si no está vacía ni es igual que la última */
	int vacia = 1;
	for (int i = 0; i < C->n; i++)
		if (C->lin[i] != ' ')
			vacia = 0;
	if (!vacia) {
		int igual = C->nh > 0 && C->hist_n[C->nh - 1] == C->n;
		for (int i = 0; igual && i < C->n; i++)
			if (C->hist[C->nh - 1][i] != C->lin[i])
				igual = 0;
		if (!igual) {
			if (C->nh == CONSOLA_NHIST) {
				for (int k = 1; k < CONSOLA_NHIST; k++) {
					memcpy(C->hist[k - 1], C->hist[k], sizeof C->hist[0]);
					C->hist_n[k - 1] = C->hist_n[k];
				}
				C->nh--;
			}
			memcpy(C->hist[C->nh], C->lin, sizeof C->lin);
			C->hist_n[C->nh] = C->n;
			C->nh++;
		}
	}
	C->hb = C->nh;
	C->n = C->pos = 0;
	if (!vacia) {
		/* la de la pantalla: lo escrito y lo contestado, al diario */
		int pantalla = C == &con_serie;
		if (pantalla) {
			char d[CONSOLA_MAXL * 4 + 16];
			formato(d, sizeof d, "%s%s", CONSOLA_INDICADOR, b);
			diario_apunta(d);
			memset(d, 0, sizeof d);
			diario_captura = 1;
		}
		ordenes_ejecuta(b);
		if (pantalla) {
			diario_captura = 0;
			diario_fin();
		}
	}
	memset(b, 0, sizeof b);
	indicador();
}

static void completa(void)
{
	if (C->pos != C->n)
		return;
	char b[CONSOLA_MAXL * 4 + 1];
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
		con_texto("\n");
		ordenes_completa(b, 0);	/* las escribe */
		con_texto("\n");
		reescribe();
	} else
		con_letra('\a');
}

static void ansi_final(u8 c)
{
	switch (c) {
	case 'A': historial(1); break;
	case 'B': historial(0); break;
	case 'C': if (C->pos < C->n) { C->pos++; con_texto("\x1b[C"); } break;
	case 'D': if (C->pos > 0) { C->pos--; con_texto("\x1b[D"); } break;
	case 'H': atras(C->pos); C->pos = 0; break;
	case 'F': escribe_desde(C->pos); C->pos = C->n; break;
	case '~':
		if (C->ansi_num == 1 || C->ansi_num == 7) { atras(C->pos); C->pos = 0; }
		else if (C->ansi_num == 4 || C->ansi_num == 8) { escribe_desde(C->pos); C->pos = C->n; }
		else if (C->ansi_num == 3) suprime();
		break;
	default: break;
	}
}

static void octeto(int b);

/* un octeto llegado a la consola k (de la serie o de la red) */
void consola_octeto(Consola *k, int b)
{
	Consola *antes = con_actual;
	con_actual = k;
	k->ultima = segundos_encendido();
	if (k == &con_serie)
		consola_ultima_tecla = k->ultima;
	octeto(b);
	con_actual = antes;
}

static void octeto(int b)
{
	if (C->ansi == 1) {
		C->ansi = 0;
		if (b == '[') { C->ansi = 2; C->ansi_num = 0; }
		else if (b == 'O') C->ss3 = 1;
		return;
	}
	if (C->ss3) {		/* ESC O x: las flechas en modo «aplicación» */
		C->ss3 = 0;
		C->ansi_num = 0;
		ansi_final((u8)b);
		return;
	}
	if (C->ansi == 2) {
		if (b >= '0' && b <= '9') {
			C->ansi_num = C->ansi_num * 10 + (b - '0');
			if (C->ansi_num > 999) C->ansi_num = 999;
			return;
		}
		if (b == ';')
			return;
		C->ansi = 0;
		ansi_final((u8)b);
		return;
	}
	if (C->faltan) {
		if ((b & 0xC0) == 0x80) {
			C->cp = (C->cp << 6) | (b & 63);
			if (--C->faltan == 0) {
				/* sin formas largas ni suplentes ni de más */
				if (C->cp >= C->minimo && !(C->cp >= 0xD800 && C->cp <= 0xDFFF) && C->cp <= 0x10FFFF)
					inserta(C->cp);
			}
			return;
		}
		C->faltan = 0;	/* mal formada: se olvida, y se mira este octeto */
	}
	int cr = C->tras_cr;
	C->tras_cr = 0;
	if (b >= 0xC2 && b <= 0xF4) {
		C->faltan = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1;
		C->cp = (u32)b & (b >= 0xF0 ? 7 : b >= 0xE0 ? 15 : 31);
		C->minimo = C->faltan == 1 ? 0x80 : C->faltan == 2 ? 0x800 : 0x10000;
		return;
	}
	switch (b) {
	case 0x1B: C->ansi = 1; break;
	case '\r': C->tras_cr = 1; intro(); break;
	case '\n': if (!cr) intro(); break;
	case 0x7F: case 0x08: borra_atras(); break;
	case 0x01: atras(C->pos); C->pos = 0; break;			/* Ctrl+A */
	case 0x05: escribe_desde(C->pos); C->pos = C->n; break;		/* Ctrl+E */
	case 0x15: atras(C->pos); con_texto("\x1b[K"); C->n = C->pos = 0; break;  /* Ctrl+U */
	case 0x04:						/* Ctrl+D */
		if (C->n == 0 && C->ctrl_d)
			C->ctrl_d();
		break;
	case 0x03:						/* Ctrl+C */
		con_texto("^C\n");
		C->n = C->pos = 0;
		C->hb = C->nh;
		indicador();
		break;
	case 0x0C:						/* Ctrl+L */
		con_texto("\x1b[2J\x1b[H");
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
	return con_serie.n == 0 && segundos_encendido() >= consola_ultima_tecla + segundos;
}

/* un aviso en la consola k sin romper la línea que se está escribiendo */
void consola_aviso_crudo(Consola *k, const char *s)
{
	Consola *antes = con_actual;
	int cap = diario_captura;
	diario_captura = 0;	/* el aviso no es parte de lo que contesta una orden */
	con_actual = k;
	con_texto("\r\x1b[K");
	con_texto(s);
	con_texto("\n");
	reescribe();
	con_actual = antes;
	diario_captura = cap;
}

/* lo mismo y, si es la de la pantalla, también al diario */
void consola_aviso_en(Consola *k, const char *s)
{
	consola_aviso_crudo(k, s);
	if (k == &con_serie)
		diario_apunta(s);
}

void consola_aviso(const char *s)
{
	consola_aviso_en(&con_serie, s);
}

/* empieza (o vuelve a empezar) la consola k, que escribe con sal() */
void consola_inicia(Consola *k, void (*sal)(char c))
{
	Consola *antes = con_actual;
	memset(k, 0, sizeof *k);
	k->sal = sal;
	k->ultima = segundos_encendido();
	if (k == &con_serie)
		consola_ultima_tecla = k->ultima;
	con_actual = k;
	indicador();
	con_actual = antes;
}
