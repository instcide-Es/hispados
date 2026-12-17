/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/ventana64.c - Correo 64: la ventana de hoy.
 *
 *   ┌ Correo  Ver  Cuentas                       [⟳] [✉] [☾] ? ┐  la cinta
 *   │ [⟳ Recibir] [✉ Escribir] [Responder] ... [Borrar] [Mover ▾] │
 *   ├──────────────┬─────────────────────┬──────────────────────────┤
 *   │ ana@...      │ [🔍 Buscar en el correo]                        │
 *   │  Entrada (3) │ • Marta Gil   12:05 │ Asunto en grande          │
 *   │  Enviados    │   Reunión del lunes │ De, Para, Fecha           │
 *   │  Borradores  │   Luis      ayer    │ [!] avisos                │
 *   │  Papelera    │   Re: cuotas        │ [📎 adjuntos]  el texto    │
 *   ├──────────────┴─────────────────────┴──────────────────────────┤
 *   │ Conectado con imap.ejemplo.es (TLS 1.2, ...) · 3 sin leer      │
 *
 * Las carpetas de todas las cuentas a la izquierda (con lo no leído en
 * negrita y su número en una pastilla); la lista en dos renglones (lo no
 * leído con un punto delante y en negrita: la forma, no el color); por
 * conversaciones si se quiere (una fila por hilo, con cuántos lleva); la
 * búsqueda al momento en todas las carpetas de la cuenta (en lo guardado:
 * vale sin red); el mensaje a la derecha (vista64.c). Lo guardado se ve
 * nada más abrir, sin red; «Recibir» (F5) conecta y pone al día; con IDLE
 * lo nuevo llega solo mientras la ventana está abierta. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <dirent.h>
#include "c64ui.h"
#include "tls64.h"
#include "../comun64/acerca64.h"	/* [h64-acerca-de] */

Correo64 G;

/* (las rayas y los polígonos del lienzo van en dieciseisavos de punto) */
static void ln(lienzo *l, int x0, int y0, int x1, int y1, int g, u32 c)
{
	lz_linea(l, x0 * 16 + 8, y0 * 16 + 8, x1 * 16 + 8, y1 * 16 + 8, g * 16, c);
}

static void pol(lienzo *l, const int *xy, int n, u32 c)
{
	int v[40], i;

	for (i = 0; i < 2 * n && i < 40; i++)
		v[i] = xy[i] * 16 + 8;
	lz_poligono(l, v, n, c);
}

/* ---- el texto ---- */
static int tam_ui(void)
{
	int t = hoy_letra_actual();

	return t < 9 ? 13 : t;
}

static int cara_de(int estilo, int *falsas)
{
	*falsas = 0;
	return letra_cara(estilo & TX_MONO ? FAM_MONO : FAM_SANS, (estilo & TX_NEGRITA) != 0, (estilo & TX_CURSIVA) != 0, falsas);
}

int c64_texto(lienzo *l, int x, int base, const char *t, u32 c, int estilo, int tam)
{
	int f, cara = cara_de(estilo, &f), w;

	if (!tam)
		tam = tam_ui();
	w = lz_texto(l, cara, tam * 4, f, x, base, t, c);
	if ((estilo & TX_SUBRAYA) && l)
		lz_raya_h(l, x, base + 2, w, c);
	return w;
}

int c64_ancho(const char *t, int estilo, int tam)
{
	int f, cara = cara_de(estilo, &f);

	return lz_ancho(cara, (tam ? tam : tam_ui()) * 4, f, t);
}

int c64_texto_corta(lienzo *l, int x, int base, const char *t, int an, u32 c, int estilo, int tam)
{
	char b[600];
	u32 n;

	if (an <= 0)
		return 0;
	if (c64_ancho(t, estilo, tam) <= an)
		return c64_texto(l, x, base, t, c, estilo, tam);
	copia(b, t, sizeof b - 4);
	n = largo(b);
	while (n > 0) {
		n--;
		while (n > 0 && ((u8)b[n] & 0xC0) == 0x80)
			n--;
		memcpy(b + n, "…", 4);
		if (c64_ancho(b, estilo, tam) <= an)
			break;
	}
	return c64_texto(l, x, base, b, c, estilo, tam);
}

void c64_normaliza(const char *t, char *d, int cabe)
{
	u32 n = largo(t), i = 0, c;
	int k = 0;

	while (i < n && k + 5 < cabe) {
		i += (u32)utf8_lee((const u8 *)t + i, n - i, &c);
		c = sin_tilde(minuscula(c));
		k += utf8_pon(c, d + k);
	}
	d[k] = 0;
}

/* ---- los iconos (de una tinta: la forma dice qué es) ---- */
void c64_icono(lienzo *l, int cual, int x, int y, int t, u32 c)
{
	int g = t >= 18 ? 2 : 1;

	switch (cual) {
	case CI_SOBRE:
	case CI_ENTRADA:
		lz_marco_grueso(l, x, y + t / 5, t, t * 3 / 5 + 1, g, c);
		ln(l, x, y + t / 5, x + t / 2, y + t / 2 + 1, g, c);
		ln(l, x + t - 1, y + t / 5, x + t / 2, y + t / 2 + 1, g, c);
		if (cual == CI_ENTRADA)
			lz_rect(l, x + t / 2 - g, y + t * 4 / 5 + 1, 2 * g, t / 5, c);
		break;
	case CI_SOBRE_ABIERTO:
		lz_marco_grueso(l, x, y + t * 2 / 5, t, t * 3 / 5, g, c);
		ln(l, x, y + t * 2 / 5, x + t / 2, y + t / 8, g, c);
		ln(l, x + t - 1, y + t * 2 / 5, x + t / 2, y + t / 8, g, c);
		break;
	case CI_ESTRELLA:
	case CI_ESTRELLA_VACIA: {
		int p[20], i;
		double r1 = t / 2.0, r2 = t / 4.6;

		for (i = 0; i < 10; i++) {
			double a = -1.5707963 + i * 0.6283185, r = i & 1 ? r2 : r1;
			double cs = 1, sn = 0, a2 = a * a;

			/* (seno y coseno sin libm: Taylor, que basta para un icono) */
			cs = 1 - a2 / 2 + a2 * a2 / 24 - a2 * a2 * a2 / 720 + a2 * a2 * a2 * a2 / 40320;
			sn = a - a * a2 / 6 + a * a2 * a2 / 120 - a * a2 * a2 * a2 / 5040 + a * a2 * a2 * a2 * a2 / 362880;
			p[2 * i] = x + t / 2 + (int)(r * cs);
			p[2 * i + 1] = y + t / 2 + (int)(r * sn) + 1;
		}
		if (cual == CI_ESTRELLA)
			pol(l, p, 10, c);
		else
			for (i = 0; i < 10; i++)
				ln(l, p[2 * i], p[2 * i + 1], p[(2 * i + 2) % 20], p[(2 * i + 3) % 20], 1, c);
		break;
	}
	case CI_CLIP:
		ln(l, x + t / 3, y + t - 2, x + t / 3, y + t / 4, g, c);
		ln(l, x + t / 3, y + t / 4, x + t / 2, y + 1, g, c);
		ln(l, x + t / 2, y + 1, x + t * 2 / 3, y + t / 4, g, c);
		ln(l, x + t * 2 / 3, y + t / 4, x + t * 2 / 3, y + t * 3 / 4, g, c);
		ln(l, x + t * 2 / 3, y + t * 3 / 4, x + t / 2, y + t - 2, g, c);
		ln(l, x + t / 2, y + t - 2, x + t / 2, y + t / 3, g, c);
		break;
	case CI_RESPONDIDO:
		ln(l, x + 1, y + t / 2, x + t / 2, y + t / 6, g, c);
		ln(l, x + 1, y + t / 2, x + t / 2, y + t * 5 / 6, g, c);
		ln(l, x + 1, y + t / 2, x + t - 1, y + t / 2, g, c);
		ln(l, x + t - 1, y + t / 2, x + t - 1, y + t - 1, g, c);
		break;
	case CI_AVISO: {
		int p[] = { x + t / 2, y, x + t, y + t, x, y + t };

		pol(l, p, 3, c);
		lz_rect(l, x + t / 2 - 1, y + t / 3, 2, t / 3, ui_t->campo);
		lz_rect(l, x + t / 2 - 1, y + t * 4 / 5 - 1, 2, 2, ui_t->campo);
		break;
	}
	case CI_CANDADO:
		lz_rect(l, x + t / 6, y + t / 2, t * 2 / 3, t / 2, c);
		lz_marco_grueso(l, x + t / 3 - 1, y + t / 8, t / 3 + 3, t / 2, g, c);
		break;
	case CI_ENVIADOS: {
		int p[] = { x, y + t / 2, x + t, y + 1, x + t * 2 / 3, y + t - 1 };

		ln(l, p[0], p[1], p[2], p[3], g, c);
		ln(l, p[2], p[3], p[4], p[5], g, c);
		ln(l, p[4], p[5], x + t / 3, y + t * 2 / 3, g, c);
		ln(l, x + t / 3, y + t * 2 / 3, p[0], p[1], g, c);
		ln(l, x + t / 3, y + t * 2 / 3, p[2], p[3], g, c);
		break;
	}
	case CI_BORRADORES:
		lz_marco_grueso(l, x + 1, y + 1, t * 3 / 4, t - 2, g, c);
		ln(l, x + t / 3, y + t - 2, x + t - 1, y + t / 3, g + 1, c);
		break;
	case CI_PAPELERA:
		lz_rect(l, x + 1, y + t / 6, t - 2, g + 1, c);
		lz_rect(l, x + t / 3, y, t / 3, t / 6, c);
		lz_marco_grueso(l, x + t / 6, y + t / 4, t * 2 / 3, t * 3 / 4, g, c);
		lz_raya_v(l, x + t / 2, y + t / 3, t / 2, c);
		break;
	case CI_BASURA:
		lz_circulo(l, (x + t / 2) * 16, (y + t / 2) * 16, (t / 2) * 16, c);
		ln(l, x + t / 4, y + t / 4, x + t * 3 / 4, y + t * 3 / 4, g + 1, ui_t->campo);
		break;
	case CI_ARCHIVO:
		lz_marco_grueso(l, x, y + 1, t, t / 4 + 1, g, c);
		lz_marco_grueso(l, x + 1, y + t / 4 + 1, t - 2, t * 3 / 4 - 2, g, c);
		lz_rect(l, x + t / 3, y + t / 2, t / 3, g, c);
		break;
	case CI_HILO:
		lz_redondeado(l, x, y + 1, t * 3 / 4, t / 2, 3, c);
		lz_marco_redondeado(l, x + t / 4, y + t / 2 - 1, t * 3 / 4, t / 2, 3, c);
		break;
	case CI_LUPA:
		lz_circulo(l, (x + t * 2 / 5) * 16, (y + t * 2 / 5) * 16, (t * 2 / 5) * 16, c);
		lz_circulo(l, (x + t * 2 / 5) * 16, (y + t * 2 / 5) * 16, (t * 2 / 5 - g - 1) * 16, ui_t->campo);
		ln(l, x + t * 2 / 3, y + t * 2 / 3, x + t - 1, y + t - 1, g + 1, c);
		break;
	case CI_IMAGEN:
		lz_marco_grueso(l, x, y + t / 6, t, t * 2 / 3, g, c);
		ln(l, x + 2, y + t * 2 / 3, x + t / 3, y + t / 3, g, c);
		ln(l, x + t / 3, y + t / 3, x + t - 2, y + t * 2 / 3, g, c);
		break;
	case CI_PERSONA:
		lz_circulo(l, (x + t / 2) * 16, (y + t / 3) * 16, (t / 4) * 16, c);
		lz_redondeado(l, x + t / 8, y + t * 3 / 5, t * 3 / 4, t * 2 / 5, t / 5, c);
		break;
	default:	/* la carpeta */
		lz_marco_grueso(l, x, y + t / 4, t, t * 3 / 4 - 1, g, c);
		lz_rect(l, x, y + t / 8, t / 2, t / 6, c);
	}
}

/* ---- la cinta ---- */
enum {
	BT_RECIBIR = 100, BT_ESCRIBIR, BT_RESPONDER, BT_TODOS, BT_REENVIAR, BT_BORRAR, BT_MOVER, BT_LEIDO, BT_DESTACAR, BT_BUSCAR,
	BT_HILOS, BT_IMAGENES, BT_HTML, BT_TEMA, BT_LETRA_MENOS, BT_LETRA_MAS, BT_CUENTA_NUEVA, BT_CUENTA_CAMBIA, BT_CUENTA_QUITA,
	BT_CONTACTOS, BT_AJUSTES, BT_AYUDA, BT_ARCHIVAR
};
#define BB(id, tipo, ic, ay, rot) { id, tipo, ic, ay, 0, 0, 0, "", 0, 0, 0, 0, 0, rot }
#define SEP { 0, UB_SEPARA, 0, NULL, 0, 0, 0, "", 0, 0, 0, 0, 0, NULL }
static ui_boton c_correo[] = {
	BB(BT_RECIBIR, UB_BOTON, IC_ABRIR, "Recibir: poner al día la carpeta y mandar lo pendiente (F5)", "Recibir"),
	BB(BT_ESCRIBIR, UB_BOTON, IC_NUEVO, "Escribir un mensaje nuevo (Ctrl+N)", "Escribir"),
	SEP,
	BB(BT_RESPONDER, UB_BOTON, IC_DESHACER, "Responder al remitente (Ctrl+R)", "Responder"),
	BB(BT_TODOS, UB_BOTON, IC_NADA, "Responder a todos (Ctrl+T)", "A todos"),
	BB(BT_REENVIAR, UB_BOTON, IC_REHACER, "Reenviar a otro (Ctrl+L)", "Reenviar"),
	SEP,
	BB(BT_BORRAR, UB_BOTON, IC_NADA, "A la papelera (Supr)", "Borrar"),
	BB(BT_ARCHIVAR, UB_BOTON, IC_NADA, "Al archivo de la cuenta (A)", "Archivar"),
	BB(BT_MOVER, UB_MENU, IC_NADA, "Mover a otra carpeta (Ctrl+M)", "Mover"),
	SEP,
	BB(BT_LEIDO, UB_BOTON, IC_NADA, "Leído o no leído (M)", "Leído"),
	BB(BT_DESTACAR, UB_BOTON, IC_NADA, "Destacar con la estrella (S)", "Destacar"),
	BB(BT_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar en todo el correo de la cuenta (Ctrl+B)", "Buscar"),
};
static ui_boton c_ver[] = {
	BB(BT_HILOS, UB_CONMUTA, IC_NADA, "La lista por conversaciones (encendido: con la raya)", "Conversaciones"),
	BB(BT_HTML, UB_CONMUTA, IC_NADA, "Enseñar el HTML de los mensajes (apagado: solo el texto)", "Con formato"),
	BB(BT_IMAGENES, UB_BOTON, IC_IMAGEN, "Cargar las imágenes de fuera de este mensaje (avisan al remitente de que se ha leído)", "Imágenes"),
	SEP,
	BB(BT_TEMA, UB_CONMUTA, IC_TEMA, "El aspecto oscuro (encendido) o claro: para todos los programas", "Oscuro"),
	BB(BT_LETRA_MENOS, UB_BOTON, IC_NADA, "La letra, más pequeña", "A\xe2\x88\x92"),
	BB(BT_LETRA_MAS, UB_BOTON, IC_NADA, "La letra, más grande", "A+"),
};
static ui_boton c_cuentas[] = {
	BB(BT_CUENTA_NUEVA, UB_BOTON, IC_NUEVO, "Añadir una cuenta de correo (los servidores se buscan solos)", "Añadir cuenta"),
	BB(BT_CUENTA_CAMBIA, UB_BOTON, IC_NADA, "Cambiar la cuenta de ahora: servidores, firma, contraseña", "Cambiar"),
	BB(BT_CUENTA_QUITA, UB_BOTON, IC_NADA, "Quitar la cuenta de ahora de este equipo (el correo sigue en el servidor)", "Quitar"),
	SEP,
	BB(BT_CONTACTOS, UB_BOTON, IC_NADA, "Los contactos (en la Agenda: los mismos para el Correo)", "Contactos"),
	BB(BT_AJUSTES, UB_BOTON, IC_NADA, "Los ajustes del Correo", "Ajustes"),
};
static ui_boton c_rapidos[] = {
	BB(BT_RECIBIR, UB_BOTON, IC_ABRIR, "Recibir (F5)", NULL),
	BB(BT_ESCRIBIR, UB_BOTON, IC_NUEVO, "Escribir (Ctrl+N)", NULL),
	BB(BT_TEMA, UB_CONMUTA, IC_TEMA, "Oscuro o claro", NULL),
	BB(BT_AYUDA, UB_BOTON, IC_AYUDA, "Ayuda y «Acerca del Correo»", NULL),
};
#define NB(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "Correo", c_correo, NB(c_correo) },
	{ "Ver", c_ver, NB(c_ver) },
	{ "Cuentas", c_cuentas, NB(c_cuentas) },
};
static ui_cinta cinta = { pestanas, NB(pestanas), 0, c_rapidos, NB(c_rapidos) };
static int c_encima = -1, c_pulsado = -1, c_encima_p = -1, c_encima_r = -1, c_pulsado_r = -1;
static const char *ayuda_encima;
#define ETIQ_MOVER 0x6301
#define ETIQ_FUERA 0x6302
#define ETIQ_CTX 0x6303
#define ETIQ_CARP 0x6304
static int fuera_orden[64];
static int mover_a[MAX_CARPETAS];

/* ---- las sesiones ---- */
Sesion *c64_ses(void)
{
	if (G.cuenta < 0 || G.cuenta >= n_cuentas)
		return NULL;
	if (!G.ses[G.cuenta]) {
		G.ses[G.cuenta] = calloc(1, sizeof(Sesion));
		if (!G.ses[G.cuenta])
			return NULL;
		motor_abre(G.ses[G.cuenta], G.cuenta);
	}
	return G.ses[G.cuenta];
}

static Sesion *ses_de(int k)
{
	int c = G.cuenta;
	Sesion *s;

	G.cuenta = k;
	s = c64_ses();
	G.cuenta = c;
	return s;
}

void c64_estado(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	vfmt(G.estado, sizeof G.estado, f, a);
	va_end(a);
	G.sucio = 1;
}

/* ---- la geometría ---- */
static int alto_busca(void)
{
	return G.u + ui_esc(16);
}

static void coloca(void)
{
	int an = G.l.an, y0 = ui_cinta_alto(&cinta);

	G.u = lz_ui_alto();
	G.fila_al = 2 * G.u + ui_esc(14);
	G.y_estado = G.l.al - ui_alto_estado();
	G.y_cuerpo = y0;
	G.al_cuerpo = G.y_estado - y0;
	G.an_carpetas = an * 18 / 100;
	if (G.an_carpetas < ui_esc(170))
		G.an_carpetas = ui_esc(170);
	if (G.an_carpetas > ui_esc(260))
		G.an_carpetas = ui_esc(260);
	G.x_lista = G.an_carpetas + 1;
	G.an_lista = an * 31 / 100;
	if (G.an_lista < ui_esc(280))
		G.an_lista = ui_esc(280);
	if (G.an_lista > ui_esc(480))
		G.an_lista = ui_esc(480);
	G.x_vista = G.x_lista + G.an_lista + 1;
	G.an_vista = an - G.x_vista;
	if (G.an_vista < ui_esc(200)) {
		/* (estrecha: la vista encima de la lista) */
		G.an_vista = 0;
		G.an_lista = an - G.x_lista;
	}
}

/* ---- el árbol de las carpetas ---- */
void c64_rehaz_arbol(void)
{
	int i, k;

	G.n_arbol = 0;
	for (i = 0; i < n_cuentas; i++) {
		Sesion *s = ses_de(i);

		G.arbol[G.n_arbol].cuenta = i;
		G.arbol[G.n_arbol++].car = -1;
		if (!s)
			continue;
		for (k = 0; k < s->n_car; k++) {
			G.arbol[G.n_arbol].cuenta = i;
			G.arbol[G.n_arbol++].car = k;
		}
	}
	G.sucio = 1;
}

static int icono_carpeta(const Carpeta *c)
{
	if (c->marcas & CM_ENTRADA)
		return CI_ENTRADA;
	if (c->marcas & CM_ENVIADOS)
		return CI_ENVIADOS;
	if (c->marcas & CM_BORRADORES)
		return CI_BORRADORES;
	if (c->marcas & CM_PAPELERA)
		return CI_PAPELERA;
	if (c->marcas & CM_BASURA)
		return CI_BASURA;
	if (c->marcas & CM_ARCHIVO)
		return CI_ARCHIVO;
	if (c->marcas & CM_DESTACADOS)
		return CI_ESTRELLA;
	return CI_CARPETA;
}

static const char *nombre_carpeta(const Carpeta *c)
{
	const char *n = c->nombre, *b = strrchr(n, c->delim ? c->delim : '/');

	if (c->marcas & CM_ENTRADA)
		return "Entrada";
	if (c->nivel == 0) {
		/* las especiales, en español (el servidor las llama Sent, Drafts...) */
		if (c->marcas & CM_ENVIADOS)
			return "Enviados";
		if (c->marcas & CM_BORRADORES)
			return "Borradores";
		if (c->marcas & CM_PAPELERA)
			return "Papelera";
		if (c->marcas & CM_BASURA)
			return "No deseado";
		if (c->marcas & CM_ARCHIVO)
			return "Archivo";
		if (c->marcas & CM_DESTACADOS)
			return "Destacados";
		if (c->marcas & CM_TODOS)
			return "Todo el correo";
	}
	return b && b[1] ? b + 1 : n;
}

static void pinta_arbol(lienzo *l)
{
	int x = 0, y = G.y_cuerpo, an = G.an_carpetas, al = G.al_cuerpo, fh = G.u + ui_esc(12), i, t = ui_esc(16);

	lz_rect(l, x, y, an, al, UI_FONDO);
	lz_raya_v(l, an, y, al, UI_RAYA);
	lz_recorte(l, x, y, an, al);
	y += ui_esc(6);
	for (i = G.arbol_primera; i < G.n_arbol && y < G.y_cuerpo + al; i++) {
		int cu = G.arbol[i].cuenta, k = G.arbol[i].car;
		Sesion *s = ses_de(cu);
		int base = y + (fh - G.u) / 2 + lz_ui_base();

		if (k < 0) {
			/* la cuenta: su nombre en negrita, con la persona; y si está conectada, el candado */
			c64_icono(l, CI_PERSONA, x + ui_esc(10), y + (fh - t) / 2, t, UI_TINTA_GRIS);
			c64_texto_corta(l, x + ui_esc(10) + t + ui_esc(8), base, cuentas[cu].nombre, an - t - ui_esc(46), UI_TINTA, TX_NEGRITA, 0);
			if (s && s->conectada)
				c64_icono(l, CI_CANDADO, x + an - ui_esc(24), y + (fh - ui_esc(12)) / 2, ui_esc(12), UI_TINTA_GRIS);
		} else if (s) {
			Carpeta *c = &s->car[k];
			int elegida = cu == G.cuenta && s->sel == k && !G.buscando, ind = ui_esc(18) + c->nivel * ui_esc(12);
			int neg = c->no_leidos > 0 ? TX_NEGRITA : 0, w = 0;
			char n[16];

			if (elegida) {
				lz_rect(l, x + ui_esc(4), y, an - ui_esc(8), fh, UI_PULSADO);
				lz_rect(l, x + ui_esc(4), y + 3, 3, fh - 6, UI_ACENTO);
			}
			c64_icono(l, icono_carpeta(c), x + ind, y + (fh - t) / 2, t, c->marcas & CM_NOSELECT ? UI_TINTA_GRIS : UI_TINTA);
			if (c->no_leidos) {
				/* el número, en una pastilla con borde (se ve por la forma) */
				fmt(n, sizeof n, "%u", (unsigned)c->no_leidos);
				w = c64_ancho(n, TX_NEGRITA, 0) + ui_esc(12);
				lz_marco_redondeado(l, x + an - w - ui_esc(10), y + ui_esc(3), w, fh - ui_esc(6), (fh - ui_esc(6)) / 2, UI_RAYA_FUERTE);
				c64_texto(l, x + an - w - ui_esc(10) + ui_esc(6), base, n, UI_TINTA, TX_NEGRITA, 0);
				w += ui_esc(14);
			}
			c64_texto_corta(l, x + ind + t + ui_esc(8), base, nombre_carpeta(c), an - ind - t - ui_esc(14) - w,
					c->marcas & CM_NOSELECT ? UI_TINTA_GRIS : UI_TINTA, neg, 0);
		}
		y += fh;
		if (k < 0)
			y += ui_esc(2);
	}
	lz_sin_recorte(l);
}

static int arbol_en(int px, int py)
{
	int y = G.y_cuerpo + ui_esc(6), fh = G.u + ui_esc(12), i;

	(void)px;
	for (i = G.arbol_primera; i < G.n_arbol; i++) {
		int h = fh + (G.arbol[i].car < 0 ? ui_esc(2) : 0);

		if (py >= y && py < y + fh)
			return i;
		y += h;
	}
	return -1;
}

/* ---- la lista ---- */
static int compara_fecha(const void *a, const void *b)
{
	const Fila *x = a, *y = b;

	if (x->f.fecha != y->f.fecha)
		return x->f.fecha < y->f.fecha ? 1 : -1;
	return x->f.uid < y->f.uid ? 1 : x->f.uid > y->f.uid ? -1 : 0;
}

static int pon_fila(const Ficha *f, int car)
{
	Fila *n;

	if (G.n_filas >= C64_MAX_FILAS)
		return -1;
	if (!G.filas) {
		G.filas = malloc(C64_MAX_FILAS * sizeof(Fila));
		if (!G.filas)
			return -1;
	}
	n = &G.filas[G.n_filas++];
	memset(n, 0, sizeof *n);
	n->f = *f;
	n->car = car;
	return 0;
}

static int casa(const Ficha *f, const char *norm)
{
	char t[400];

	fmt(t, sizeof t, "%s %s %s", f->de, f->dir, f->asunto);
	c64_normaliza(t, t, sizeof t);
	return strstr(t, norm) != NULL;
}

/* por conversaciones: cada una, junta y ordenada por la más nueva; la
 * primera fila lleva cuántas son */
static void agrupa_hilos(void)
{
	int i, j, n = G.n_filas;
	u32 *raiz;
	Fila *orden;
	int k = 0;

	if (n < 2)
		return;
	raiz = malloc((size_t)n * sizeof *raiz);
	orden = malloc((size_t)n * sizeof *orden);
	if (!raiz || !orden) {
		free(raiz);
		free(orden);
		return;
	}
	/* la raíz: subir por «padre» mientras se encuentre (en lo que hay) */
	for (i = 0; i < n; i++) {
		u32 h = G.filas[i].f.hilo, p = G.filas[i].f.padre;
		int vueltas = 0;

		while (p && vueltas++ < 40) {
			for (j = 0; j < n; j++)
				if (G.filas[j].f.hilo == p)
					break;
			if (j == n) {
				h = p;	/* (el padre no está: la conversación es la suya) */
				break;
			}
			h = G.filas[j].f.hilo;
			p = G.filas[j].f.padre;
		}
		raiz[i] = h ? h : 0x80000000u | G.filas[i].f.uid;
		G.filas[i].raiz = raiz[i];
	}
	/* (ya van de más nueva a más vieja: la primera de cada raíz es la más nueva) */
	for (i = 0; i < n; i++) {
		int ya = 0, cuantos = 0, primero = k;

		for (j = 0; j < i; j++)
			if (raiz[j] == raiz[i]) {
				ya = 1;
				break;
			}
		if (ya)
			continue;
		for (j = i; j < n; j++)
			if (raiz[j] == raiz[i]) {
				orden[k] = G.filas[j];
				orden[k].nivel = cuantos ? 1 : 0;
				k++;
				cuantos++;
			}
		orden[primero].hilo_n = cuantos;
	}
	memcpy(G.filas, orden, (size_t)k * sizeof *orden);
	G.n_filas = k;
	free(raiz);
	free(orden);
}

void c64_rehaz_lista(void)
{
	Sesion *s = c64_ses();
	u32 uid_sel = G.sel >= 0 && G.sel < G.n_filas ? G.filas[G.sel].f.uid : 0;
	int car_sel = G.sel >= 0 && G.sel < G.n_filas ? G.filas[G.sel].car : -1;
	char norm[200];
	u32 i;
	int k;

	G.n_filas = 0;
	G.buscando = G.busca[0] != 0;
	if (!s) {
		G.sel = -1;
		G.sucio = 1;
		return;
	}
	c64_normaliza(G.busca, norm, sizeof norm);
	if (G.buscando) {
		/* en todas las carpetas de la cuenta (lo guardado) */
		for (k = 0; k < s->n_car; k++) {
			Buzon b;

			if (s->car[k].marcas & CM_NOSELECT)
				continue;
			if (k == s->sel && s->buz_abierto) {
				for (i = 0; i < s->buz.n; i++)
					if (!(s->buz.f[i].banderas & B_BORRADO) && casa(&s->buz.f[i], norm))
						pon_fila(&s->buz.f[i], k);
				continue;
			}
			if (buzon_abre(&b, s->c->num, s->car[k].num) < 0)
				continue;
			for (i = 0; i < b.n; i++)
				if (!(b.f[i].banderas & B_BORRADO) && casa(&b.f[i], norm))
					pon_fila(&b.f[i], k);
			buzon_cierra(&b);
		}
	} else if (s->buz_abierto) {
		for (i = 0; i < s->buz.n; i++)
			if (!(s->buz.f[i].banderas & B_BORRADO))
				pon_fila(&s->buz.f[i], s->sel);
	}
	qsort(G.filas, (size_t)G.n_filas, sizeof(Fila), compara_fecha);
	if (G.hilos && !G.buscando)
		agrupa_hilos();
	G.sel = -1;
	for (k = 0; k < G.n_filas; k++)
		if (G.filas[k].f.uid == uid_sel && G.filas[k].car == car_sel) {
			G.sel = k;
			break;
		}
	if (G.primera > G.n_filas - 1)
		G.primera = G.n_filas > 0 ? G.n_filas - 1 : 0;
	G.sucio = 1;
}

static void fecha_corta(u32 f, char *d, int cabe)
{
	mime_fecha_corta((i64)f, cso_zona((i64)f), cso_ahora(), d, cabe);
}

static int filas_vistas(void)
{
	int al = G.al_cuerpo - alto_busca();

	return al / G.fila_al;
}

static void pinta_busca(lienzo *l, int x, int y, int an)
{
	int h = alto_busca(), cx = x + ui_esc(10), cy = y + ui_esc(6), ch = h - ui_esc(12), t = ui_esc(14);
	int base = cy + (ch - G.u) / 2 + lz_ui_base();

	lz_rect(l, x, y, an, h, UI_FONDO);
	lz_redondeado(l, cx, cy, an - ui_esc(20), ch, ch / 2, UI_BLANCO);
	if (G.foco == FOCO_BUSCAR)
		lz_marco_grueso(l, cx, cy, an - ui_esc(20), ch, 2, UI_ACENTO);
	else
		lz_marco_redondeado(l, cx, cy, an - ui_esc(20), ch, ch / 2, UI_RAYA_FUERTE);
	c64_icono(l, CI_LUPA, cx + ui_esc(10), cy + (ch - t) / 2, t, UI_TINTA_GRIS);
	if (G.busca[0]) {
		int w = c64_texto_corta(l, cx + ui_esc(10) + t + ui_esc(8), base, G.busca, an - ui_esc(80), UI_TINTA, 0, 0);

		if (G.foco == FOCO_BUSCAR) {
			char b[200];
			u32 i = 0, n = largo(G.busca), c;
			int j = 0;

			while (i < n && j < G.busca_cur) {
				i += (u32)utf8_lee((const u8 *)G.busca + i, n - i, &c);
				j++;
			}
			copia(b, G.busca, i + 1 < sizeof b ? i + 1 : sizeof b);
			w = c64_ancho(b, 0, 0);
			lz_rect(l, cx + ui_esc(10) + t + ui_esc(8) + w, cy + 4, 2, ch - 8, UI_TINTA);
		}
		/* la «×» para borrar */
		ln(l, cx + an - ui_esc(46), cy + ch / 2 - 4, cx + an - ui_esc(38), cy + ch / 2 + 4, 2, UI_TINTA_GRIS);
		ln(l, cx + an - ui_esc(38), cy + ch / 2 - 4, cx + an - ui_esc(46), cy + ch / 2 + 4, 2, UI_TINTA_GRIS);
	} else {
		c64_texto(l, cx + ui_esc(10) + t + ui_esc(8), base, "Buscar en el correo (Ctrl+B)", UI_TINTA_GRIS, 0, 0);
		if (G.foco == FOCO_BUSCAR)
			lz_rect(l, cx + ui_esc(10) + t + ui_esc(8), cy + 4, 2, ch - 8, UI_TINTA);
	}
}

static void pinta_lista(lienzo *l)
{
	int x = G.x_lista, an = G.an_lista, y = G.y_cuerpo, hb = alto_busca(), i, fh = G.fila_al, t = ui_esc(14);
	Sesion *s = c64_ses();

	pinta_busca(l, x, y, an);
	y += hb;
	lz_rect(l, x, y, an, G.al_cuerpo - hb, UI_BLANCO);
	lz_raya_v(l, x + an, G.y_cuerpo, G.al_cuerpo, UI_RAYA);
	lz_recorte(l, x, y, an, G.al_cuerpo - hb);
	if (!G.n_filas) {
		const char *t1 = !n_cuentas ? "Aún no hay ninguna cuenta." : G.buscando ? "Nada coincide con lo buscado." :
				 s && s->sel < 0 ? "Elija una carpeta." : "La carpeta está vacía.";
		const char *t2 = !n_cuentas ? "Cuentas › Añadir cuenta" : G.buscando ? "(se busca en lo guardado de la cuenta)" : "";

		c64_texto(l, x + (an - c64_ancho(t1, 0, 0)) / 2, y + ui_esc(40), t1, UI_TINTA_GRIS, 0, 0);
		c64_texto(l, x + (an - c64_ancho(t2, 0, 0)) / 2, y + ui_esc(40) + G.u + 4, t2, UI_TINTA_GRIS, 0, 0);
	}
	for (i = G.primera; i < G.n_filas && y < G.y_cuerpo + G.al_cuerpo; i++) {
		Fila *r = &G.filas[i];
		Ficha *f = &r->f;
		int no_leido = !(f->banderas & B_LEIDO), neg = no_leido ? TX_NEGRITA : 0, xi = x + ui_esc(22) + r->nivel * ui_esc(18);
		int b1 = y + ui_esc(6) + lz_ui_base(), b2 = b1 + G.u + ui_esc(2), wf, ix;
		char fe[40], de[120];

		if (i == G.sel) {
			lz_rect(l, x, y, an, fh, UI_PULSADO);
			lz_rect(l, x, y + 2, 4, fh - 4, UI_ACENTO);
		}
		if (no_leido)	/* el punto: lo no leído se ve por la forma */
			lz_circulo(l, (x + ui_esc(11)) * 16, (b1 - G.u / 3) * 16, ui_esc(4) * 16, UI_ACENTO);
		fecha_corta(f->fecha, fe, sizeof fe);
		wf = c64_ancho(fe, neg, 0);
		c64_texto(l, x + an - wf - ui_esc(12) - UI_DESP, b1, fe, no_leido ? UI_TINTA : UI_TINTA_GRIS, neg, 0);
		fmt(de, sizeof de, "%s", f->de[0] ? f->de : f->dir[0] ? f->dir : "(sin remitente)");
		if (r->hilo_n > 1) {
			char n[16];
			int w;

			fmt(n, sizeof n, "%d", r->hilo_n);
			w = c64_ancho(n, 0, 0) + ui_esc(10);
			lz_marco_redondeado(l, x + an - wf - ui_esc(22) - UI_DESP - w, b1 - G.u + ui_esc(3), w, G.u, G.u / 2, UI_RAYA_FUERTE);
			c64_texto(l, x + an - wf - ui_esc(17) - UI_DESP - w, b1, n, UI_TINTA, 0, 0);
			wf += w + ui_esc(10);
		}
		c64_texto_corta(l, xi, b1, de, an - (xi - x) - wf - ui_esc(24) - UI_DESP, UI_TINTA, neg, 0);
		/* el segundo renglón: los iconos y el asunto (o la carpeta, al buscar) */
		ix = xi;
		if (f->banderas & B_SUPLANTA) {
			c64_icono(l, CI_AVISO, ix, b2 - t + 2, t, UI_TINTA);
			ix += t + ui_esc(4);
		}
		if (f->banderas & B_DESTACADO) {
			c64_icono(l, CI_ESTRELLA, ix, b2 - t + 2, t, UI_TINTA);
			ix += t + ui_esc(4);
		}
		if (f->banderas & B_ADJUNTO) {
			c64_icono(l, CI_CLIP, ix, b2 - t + 2, t, UI_TINTA_GRIS);
			ix += t + ui_esc(2);
		}
		if (f->banderas & B_RESPONDIDO) {
			c64_icono(l, CI_RESPONDIDO, ix, b2 - t + 2, t, UI_TINTA_GRIS);
			ix += t + ui_esc(4);
		}
		if (G.buscando && s && r->car >= 0 && r->car < s->n_car) {
			char c[120];

			fmt(c, sizeof c, "%s · ", nombre_carpeta(&s->car[r->car]));
			ix += c64_texto(l, ix, b2, c, UI_TINTA_GRIS, 0, 0);
		}
		c64_texto_corta(l, ix, b2, f->asunto[0] ? f->asunto : "(sin asunto)", an - (ix - x) - ui_esc(12) - UI_DESP, no_leido ? UI_TINTA : UI_TINTA_GRIS, 0, 0);
		lz_raya_h(l, x + ui_esc(12), y + fh - 1, an - ui_esc(24), UI_RAYA);
		y += fh;
	}
	lz_sin_recorte(l);
	{
		ui_desp d = { x + an - UI_DESP, G.y_cuerpo + hb, UI_DESP, G.al_cuerpo - hb, G.n_filas, filas_vistas(), G.primera };

		if (G.n_filas > filas_vistas())
			ui_desp_pinta(l, &d, 0);
	}
}

static void pinta_estado(lienzo *l)
{
	char t[600], d[120] = "";
	Sesion *s = c64_ses();

	if (s && s->sel >= 0 && s->sel < s->n_car && !G.buscando)
		fmt(d, sizeof d, "%u mensajes · %u sin leer", (unsigned)s->car[s->sel].total, (unsigned)s->car[s->sel].no_leidos);
	else if (G.buscando)
		fmt(d, sizeof d, "%d encontrados", G.n_filas);
	fmt(t, sizeof t, "%s|%s", ayuda_encima ? ayuda_encima : G.estado[0] ? G.estado : s && s->estado[0] ? s->estado : "Listo", d);
	ui_estado(l, 0, G.y_estado, l->an, t);
}

void c64_pinta(void)
{
	lienzo *l = &G.l;

	coloca();
	lz_rect(l, 0, 0, l->an, l->al, UI_FONDO);
	if (G.redactando) {
		redacta_pinta(l);
	} else {
		ui_boton *b = ui_cinta_boton(&cinta, BT_HILOS);

		if (b)
			b->activo = G.hilos;
		if ((b = ui_cinta_boton(&cinta, BT_HTML)))
			b->activo = ajustes.html;
		{
			int k;

			for (k = 0; k < cinta.n; k++) {
				int j;

				for (j = 0; j < cinta.p[k].n; j++)
					if (cinta.p[k].b[j].id == BT_TEMA)
						cinta.p[k].b[j].activo = ui_t->oscuro;
			}
			for (k = 0; k < cinta.n_rapidos; k++)
				if (cinta.rapidos[k].id == BT_TEMA)
					cinta.rapidos[k].activo = ui_t->oscuro;
		}
		ui_cinta_pinta(l, 0, 0, l->an, &cinta, c_encima, c_pulsado, c_encima_p, c_encima_r, c_pulsado_r);
		ui_cinta_dice(&cinta, "correo");
		pinta_arbol(l);
		pinta_lista(l);
		if (G.an_vista > 0)
			vista_pinta(l, G.x_vista, G.y_cuerpo, G.an_vista, G.al_cuerpo);
		pinta_estado(l);
	}
	if (G.cuadro)
		ui_cuadro_pinta(l, G.cuadro);
	so_mapa(G.v, 0, 0, l->an, l->al, l->p, l->paso);
	G.sucio = 0;
	G.ult_pinta = so_tics();
}

/* ---- la red ---- */
int c64_espera_red(void *u)
{
	so_suceso s;

	(void)u;
	/* lo que pide la ventana mientras: Esc cancela; lo demás se deja */
	while (so_lee_suceso(G.v, &s, 0))
		if (s.clase == SO_TECLA && s.tecla == SO_ESC)
			G.cancelado = 1;
		else if (s.clase == SO_TAMANO) {
			lz_suelta(&G.l);
			lz_nuevo(&G.l, s.x, s.y);
		}
	if ((u32)(so_tics() - G.ult_pinta) > so_hz() / 8)
		c64_pinta();
	return G.cancelado;
}

static void avance(void *u, u32 hecho, u32 total, const char *que)
{
	(void)u;
	if (total)
		c64_estado("%s %u de %u… (Esc para dejarlo)", que ? que : "Trayendo", (unsigned)hecho, (unsigned)total);
	c64_espera_red(NULL);
}

int c64_conecta(Sesion *s)
{
	int vez;

	if (s->conectada)
		return 0;
	for (vez = 0; vez < 3; vez++) {
		if (!s->clave[0] && s->c->tipo == CT_IMAP) {
			char t[300];

			fmt(t, sizeof t, "La contraseña de %s:", s->c->correo);
			if (!pide_clave("Contraseña", t, s->clave, sizeof s->clave))
				return -1;
		}
		G.cancelado = 0;
		red_espera = c64_espera_red;
		s->avance = avance;
		c64_estado("Conectando con %s… (Esc para dejarlo)", s->c->entrada);
		c64_pinta();
		if (motor_conecta(s) == 0) {
			c64_estado("%s", s->estado);
			return 0;
		}
		if (c64_cert_desconocido) {
			if (cuadro_confia(s->c->entrada))
				continue;
			c64_estado("Sin conectar: el certificado de %s no es de confianza.", s->c->entrada);
			return -1;
		}
		if (strstr(s->error, "ontrase") || strstr(s->error, "AUTHENTICATIONFAILED") || strstr(s->error, "LOGIN")) {
			s->clave[0] = 0;
			aviso("No se ha podido entrar", s->error);
			continue;
		}
		c64_estado("Sin conexión: %s (se ve lo guardado)", s->error);
		return -1;
	}
	return -1;
}

static void recibe(void)
{
	Sesion *s = c64_ses();

	if (!s) {
		cuadro_cuenta(-1);
		return;
	}
	if (s->c->tipo == CT_POP3) {
		G.cancelado = 0;
		red_espera = c64_espera_red;
		c64_estado("Bajando lo nuevo de %s…", s->c->entrada);
		c64_pinta();
		if (motor_pop3(s) < 0)
			c64_estado("Sin conexión: %s", s->error);
		else
			c64_estado("%s", s->estado);
		motor_elige(s, s->sel >= 0 ? s->sel : 0, 0);
		c64_rehaz_lista();
		return;
	}
	if (c64_conecta(s))
		return;
	motor_carpetas(s);
	c64_rehaz_arbol();
	if (s->sel < 0) {
		int k;

		for (k = 0; k < s->n_car; k++)
			if (s->car[k].marcas & CM_ENTRADA)
				break;
		s->sel = -1;
		motor_elige(s, k < s->n_car ? k : 0, 1);
	} else
		motor_al_dia(s);
	c64_estado("%s", s->estado[0] ? s->estado : "Al día.");
	c64_rehaz_lista();
}

void c64_elige_carpeta(int cuenta, int car)
{
	Sesion *s;

	G.cuenta = cuenta;
	s = c64_ses();
	if (!s || car < 0 || car >= s->n_car || (s->car[car].marcas & CM_NOSELECT))
		return;
	G.busca[0] = 0;
	G.busca_cur = 0;
	G.sel = -1;
	G.primera = 0;
	vista_cierra();
	motor_elige(s, car, 0);
	c64_rehaz_lista();
	if (s->conectada) {
		G.cancelado = 0;
		red_espera = c64_espera_red;
		motor_al_dia(s);
		c64_rehaz_lista();
	}
	c64_rehaz_arbol();
}

/* ---- lo elegido ---- */
static Ficha *ficha_viva(int i)
{
	Sesion *s = c64_ses();

	if (!s || i < 0 || i >= G.n_filas)
		return NULL;
	if (G.filas[i].car != s->sel)
		motor_elige(s, G.filas[i].car, 0);
	return buzon_busca(&s->buz, G.filas[i].f.uid);
}

static void abre_fila(int i)
{
	Sesion *s = c64_ses();

	if (i < 0 || i >= G.n_filas || !s)
		return;
	G.sel = i;
	if (G.filas[i].car != s->sel)
		motor_elige(s, G.filas[i].car, 0);
	G.cancelado = 0;
	red_espera = c64_espera_red;
	vista_abre_fila(&G.filas[i]);
	/* leído (lo hace motor_mensaje si lo baja; si ya estaba, aquí) */
	{
		Ficha *f = buzon_busca(&s->buz, G.filas[i].f.uid);

		if (f && !(f->banderas & B_LEIDO))
			motor_marca(s, &f, 1, B_LEIDO, 1);
		if (f)
			G.filas[i].f.banderas = f->banderas;
	}
	G.sucio = 1;
}

static void marca(u32 bandera)
{
	Ficha *f = ficha_viva(G.sel);
	Sesion *s = c64_ses();

	if (!f)
		return;
	red_espera = c64_espera_red;
	motor_marca(s, &f, 1, bandera, !(f->banderas & bandera));
	G.filas[G.sel].f.banderas = f->banderas;
	c64_estado(bandera == B_LEIDO ? (f->banderas & B_LEIDO ? "Leído." : "No leído.") :
		   (f->banderas & B_DESTACADO ? "Destacado." : "Sin destacar."));
}

static void borra(void)
{
	Ficha *f = ficha_viva(G.sel);
	Sesion *s = c64_ses();
	int sel = G.sel;

	if (!f)
		return;
	red_espera = c64_espera_red;
	if (motor_borra(s, &f, 1) < 0) {
		aviso("Borrar", s->error);
		return;
	}
	vista_cierra();
	c64_rehaz_lista();
	G.sel = sel < G.n_filas ? sel : G.n_filas - 1;
	c64_estado("A la papelera.");
	if (G.sel >= 0)
		abre_fila(G.sel);
}

static void mueve_a(int destino)
{
	Ficha *f = ficha_viva(G.sel);
	Sesion *s = c64_ses();

	if (!f || destino < 0)
		return;
	red_espera = c64_espera_red;
	if (motor_mueve(s, &f, 1, destino) < 0) {
		aviso("Mover", s->error);
		return;
	}
	vista_cierra();
	c64_rehaz_lista();
	c64_estado("Movido a «%s».", nombre_carpeta(&s->car[destino]));
}

static void menu_mover(int x, int y)
{
	Sesion *s = c64_ses();
	char t[1100] = "";
	int k, n = 0;

	if (!s || G.sel < 0)
		return;
	for (k = 0; k < s->n_car && n < 40; k++) {
		if ((s->car[k].marcas & CM_NOSELECT) || k == G.filas[G.sel].car)
			continue;
		if (largo(t) + largo(s->car[k].nombre) + 4 >= sizeof t)
			break;
		if (n)
			anade(t, "|", sizeof t);
		anade(t, s->car[k].marcas & CM_ENTRADA ? "Entrada" : s->car[k].nombre, sizeof t);
		mover_a[n++] = k;
	}
	if (n)
		so_menu(G.v, x, y, t, 0, ETIQ_MOVER);
}

/* ---- las órdenes ---- */
static void ayuda(void)
{
	/* [h64-acerca-de] la línea de los derechos de todos (comun64/acerca64.h) */
	aviso("Acerca del Correo",
	      CORREO64_PROGRAMA "\n"
	      H64_COPYRIGHT "\n\n"
	      "F5 recibir · Ctrl+N escribir · Ctrl+R responder · Ctrl+T a todos\n"
	      "Ctrl+L reenviar · Supr borrar · A archivar · Ctrl+M mover\n"
	      "M leído · S destacar · Ctrl+B buscar · Tab de un panel a otro\n\n"
	      "Siempre cifrado (TLS); las imágenes de fuera, solo si se piden;\n"
	      "avisa de los remitentes que no cuadran y de los enlaces engañosos.");
}

static void orden(int id, int x, int y)
{
	Sesion *s = c64_ses();

	switch (id) {
	case BT_RECIBIR: recibe(); break;
	case BT_ESCRIBIR: if (!n_cuentas) cuadro_cuenta(-1); else redacta_abre(RD_NUEVO, NULL); break;
	case BT_RESPONDER: if (vista_hay()) redacta_abre(RD_RESPONDER, NULL); break;
	case BT_TODOS: if (vista_hay()) redacta_abre(RD_TODOS, NULL); break;
	case BT_REENVIAR: if (vista_hay()) redacta_abre(RD_REENVIAR, NULL); break;
	case BT_BORRAR: borra(); break;
	case BT_ARCHIVAR: {
		int k = s ? motor_carpeta_especial(s, CM_ARCHIVO) : -1;

		if (k < 0)
			c64_estado("La cuenta no tiene carpeta de archivo.");
		else
			mueve_a(k);
		break;
	}
	case BT_MOVER: menu_mover(x, y); break;
	case BT_LEIDO: marca(B_LEIDO); break;
	case BT_DESTACAR: marca(B_DESTACADO); break;
	case BT_BUSCAR: G.foco = FOCO_BUSCAR; break;
	case BT_HILOS: G.hilos = !G.hilos; ajustes.hilos = G.hilos; ajustes_guarda(); c64_rehaz_lista(); break;
	case BT_HTML: ajustes.html = !ajustes.html; ajustes_guarda(); if (G.sel >= 0) abre_fila(G.sel); break;
	case BT_IMAGENES: { so_suceso e = { 0 }; e.clase = SO_TECLA; e.tecla = 'I'; vista_tecla(&e); break; }
	case BT_TEMA: hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO); break;
	case BT_LETRA_MENOS: hoy_pon_letra(hoy_letra_actual() > 11 ? hoy_letra_actual() - 1 : 11); break;
	case BT_LETRA_MAS: hoy_pon_letra(hoy_letra_actual() < 24 ? hoy_letra_actual() + 1 : 24); break;
	case BT_CUENTA_NUEVA: cuadro_cuenta(-1); break;
	case BT_CUENTA_CAMBIA: if (n_cuentas) cuadro_cuenta(G.cuenta); break;
	case BT_CUENTA_QUITA:
		if (n_cuentas && pregunta("Quitar la cuenta", "¿Quitar la cuenta de este equipo? Lo guardado aquí se borra; el correo sigue en el servidor.",
					  "Quitarla", "No", NULL) == 0) {
			int c = G.cuenta;

			if (G.ses[c]) {
				motor_cierra(G.ses[c]);
				free(G.ses[c]);
			}
			memmove(G.ses + c, G.ses + c + 1, (size_t)(MAX_CUENTAS - c - 1) * sizeof G.ses[0]);
			G.ses[MAX_CUENTAS - 1] = NULL;
			cuenta_quita(c);
			G.cuenta = 0;
			vista_cierra();
			c64_rehaz_arbol();
			c64_rehaz_lista();
		}
		break;
	case BT_CONTACTOS: so_lanza("/AGENDA", "--contactos"); c64_estado("Los contactos se abren en la Agenda."); break;
	case BT_AJUSTES: cuadro_ajustes(); break;
	case BT_AYUDA: ayuda(); break;
	}
	G.sucio = 1;
}

/* ---- el ratón ---- */
static void raton_cinta(const so_suceso *s)
{
	int cual, flecha, que = ui_cinta_en(&cinta, s->x, s->y, &cual, &flecha);
	int e = que == CINTA_BOTON ? cual : que == CINTA_FUERA ? -2 : -1, ep = que == CINTA_PESTANA ? cual : -1, er = que == CINTA_RAPIDO ? cual : -1;
	ui_pestana *pe = &cinta.p[cinta.activa];

	if (s->clase == SO_MUEVE) {
		if (e != c_encima || ep != c_encima_p || er != c_encima_r) {
			c_encima = e;
			c_encima_p = ep;
			c_encima_r = er;
			ayuda_encima = e >= 0 ? pe->b[e].ayuda : er >= 0 ? cinta.rapidos[er].ayuda : NULL;
			G.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_BAJA) {
		if (que == CINTA_PESTANA) {
			if (cual == cinta.activa)
				cinta.plegada = !cinta.plegada;
			else {
				cinta.activa = cual;
				cinta.plegada = 0;
			}
			c_encima = -1;
		} else if (que == CINTA_BOTON && !pe->b[cual].apagado) {
			c_pulsado = cual;
			if (pe->b[cual].tipo == UB_MENU)
				orden(pe->b[cual].id, pe->b[cual].x, pe->b[cual].y + pe->b[cual].al);
		} else if (que == CINTA_RAPIDO && !cinta.rapidos[cual].apagado)
			c_pulsado_r = cual;
		else if (que == CINTA_FUERA) {
			char t[1100];
			int n = ui_cinta_menu_fuera(&cinta, t, sizeof t, fuera_orden, 64);

			if (n)
				so_menu(G.v, cinta.x_fuera, cinta.y_fuera + cinta.al_botones, t, 0, ETIQ_FUERA);
		}
		G.sucio = 1;
		return;
	}
	if (s->clase == SO_SUBE) {
		int p = c_pulsado, pr = c_pulsado_r;

		c_pulsado = c_pulsado_r = -1;
		G.sucio = 1;
		if (p >= 0 && que == CINTA_BOTON && p == cual && pe->b[p].tipo != UB_MENU)
			orden(pe->b[p].id, pe->b[p].x, pe->b[p].y + pe->b[p].al);
		else if (pr >= 0 && que == CINTA_RAPIDO && pr == cual)
			orden(cinta.rapidos[pr].id, cinta.rapidos[pr].x, cinta.rapidos[pr].y + cinta.rapidos[pr].al);
	}
}

static void raton(const so_suceso *s)
{
	if (G.cuadro) {
		if (ui_cuadro_suceso(G.cuadro, G.v, s))
			G.sucio = 1;
		return;
	}
	if (G.redactando) {
		redacta_suceso(s);
		return;
	}
	if (s->y < G.y_cuerpo || c_pulsado >= 0 || c_pulsado_r >= 0) {
		raton_cinta(s);
		return;
	}
	if (c_encima != -1 || c_encima_p >= 0 || c_encima_r >= 0) {
		c_encima = c_encima_p = c_encima_r = -1;
		ayuda_encima = NULL;
		G.sucio = 1;
	}
	if (s->clase == SO_RUEDA) {
		if (s->x < G.an_carpetas) {
			G.arbol_primera -= s->pasos * 2;
			if (G.arbol_primera > G.n_arbol - 3)
				G.arbol_primera = G.n_arbol - 3;
			if (G.arbol_primera < 0)
				G.arbol_primera = 0;
		} else if (s->x < G.x_vista || !G.an_vista) {
			G.primera -= s->pasos * 3;
			if (G.primera > G.n_filas - filas_vistas())
				G.primera = G.n_filas - filas_vistas();
			if (G.primera < 0)
				G.primera = 0;
		} else
			vista_rueda(s->pasos);
		G.sucio = 1;
		return;
	}
	if (s->clase != SO_BAJA) {
		if (s->x >= G.x_vista && G.an_vista)
			vista_raton(s, G.x_vista, G.y_cuerpo);
		return;
	}
	if (s->y >= G.y_estado)
		return;
	if (s->x < G.an_carpetas) {
		int i = arbol_en(s->x, s->y);

		G.foco = FOCO_CARPETAS;
		if (i >= 0 && G.arbol[i].car >= 0)
			c64_elige_carpeta(G.arbol[i].cuenta, G.arbol[i].car);
		else if (i >= 0) {
			G.cuenta = G.arbol[i].cuenta;
			c64_rehaz_lista();
		}
		G.sucio = 1;
		return;
	}
	if (s->x < G.x_lista + G.an_lista || !G.an_vista) {
		if (s->y < G.y_cuerpo + alto_busca()) {
			/* la búsqueda (o la «×» para borrarla) */
			if (G.busca[0] && s->x > G.x_lista + G.an_lista - ui_esc(40)) {
				G.busca[0] = 0;
				G.busca_cur = 0;
				c64_rehaz_lista();
			}
			G.foco = FOCO_BUSCAR;
			G.sucio = 1;
			return;
		}
		G.foco = FOCO_LISTA;
		{
			int i = G.primera + (s->y - G.y_cuerpo - alto_busca()) / G.fila_al;

			if (s->x > G.x_lista + G.an_lista - UI_DESP && G.n_filas > filas_vistas()) {
				int vis = filas_vistas();

				G.primera = (int)((long)(s->y - G.y_cuerpo - alto_busca()) * G.n_filas / (G.al_cuerpo - alto_busca())) - vis / 2;
				if (G.primera > G.n_filas - vis)
					G.primera = G.n_filas - vis;
				if (G.primera < 0)
					G.primera = 0;
			} else if (i >= 0 && i < G.n_filas) {
				if (s->botones & SO_BOTON_DER) {
					G.sel = i;
					abre_fila(i);
					so_menu(G.v, s->x, s->y, "Responder|Responder a todos|Reenviar|-|Leído o no leído|Destacar|-|Mover a…|Archivar|Borrar", 0, ETIQ_CTX);
				} else if (i != G.sel || s->veces == 2)
					abre_fila(i);
			}
		}
		G.sucio = 1;
		return;
	}
	G.foco = FOCO_VISTA;
	vista_raton(s, G.x_vista, G.y_cuerpo);
	G.sucio = 1;
}

/* ---- el teclado ---- */
static void tecla_busca(const so_suceso *s)
{
	u32 t = s->tecla;
	u32 n = largo(G.busca), i = 0, c;
	int j = 0;

	/* (de la posición del cursor, en letras, a octetos) */
	while (i < n && j < G.busca_cur) {
		i += (u32)utf8_lee((const u8 *)G.busca + i, n - i, &c);
		j++;
	}
	if (t == SO_ESC) {
		G.busca[0] = 0;
		G.busca_cur = 0;
		G.foco = FOCO_LISTA;
		c64_rehaz_lista();
		return;
	}
	if (t == SO_INTRO || t == SO_T_ABAJO) {
		G.foco = FOCO_LISTA;
		if (G.n_filas && G.sel < 0)
			abre_fila(0);
		return;
	}
	if (t == SO_RETROCESO) {
		if (i > 0) {
			u32 k = i - 1;

			while (k > 0 && ((u8)G.busca[k] & 0xC0) == 0x80)
				k--;
			memmove(G.busca + k, G.busca + i, n - i + 1);
			G.busca_cur--;
			c64_rehaz_lista();
		}
		return;
	}
	if (t == SO_T_SUPR) {
		if (i < n) {
			u32 k = i + (u32)utf8_lee((const u8 *)G.busca + i, n - i, &c);

			memmove(G.busca + i, G.busca + k, n - k + 1);
			c64_rehaz_lista();
		}
		return;
	}
	if (t == SO_T_IZQUIERDA && G.busca_cur > 0) {
		G.busca_cur--;
		return;
	}
	if (t == SO_T_DERECHA && i < n) {
		G.busca_cur++;
		return;
	}
	if (t == SO_T_INICIO) {
		G.busca_cur = 0;
		return;
	}
	if (t == SO_T_FIN) {
		G.busca_cur = (int)utf8_cuenta(G.busca, n);
		return;
	}
	if (t >= 32 && t < SO_T_BASE && !(s->mods & SO_CON_CONTROL)) {
		char u[8];
		int k = utf8_pon(t, u);

		if (n + (u32)k + 1 < sizeof G.busca) {
			memmove(G.busca + i + k, G.busca + i, n - i + 1);
			memcpy(G.busca + i, u, (size_t)k);
			G.busca_cur++;
			c64_rehaz_lista();
		}
	}
}

static void mueve_sel(int d)
{
	int i = G.sel < 0 ? 0 : G.sel + d, vis = filas_vistas();

	if (i < 0)
		i = 0;
	if (i >= G.n_filas)
		i = G.n_filas - 1;
	if (i < 0)
		return;
	if (i < G.primera)
		G.primera = i;
	if (i >= G.primera + vis)
		G.primera = i - vis + 1;
	abre_fila(i);
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0;

	if (G.cuadro) {
		if (ui_cuadro_suceso(G.cuadro, G.v, s))
			G.sucio = 1;
		return;
	}
	if (G.redactando) {
		redacta_suceso(s);
		return;
	}
	G.sucio = 1;
	/* los de todos los paneles */
	if (t == SO_T_F5) {
		recibe();
		return;
	}
	if (ctrl && t == 14) {		/* Ctrl+N */
		orden(BT_ESCRIBIR, 0, 0);
		return;
	}
	if (ctrl && t == 2) {		/* Ctrl+B */
		G.foco = FOCO_BUSCAR;
		return;
	}
	if (ctrl && t == 17) {		/* Ctrl+Q */
		G.sale = 1;
		return;
	}
	if (t == SO_TAB || t == SO_T_MAYUS_TAB) {
		int atras = t == SO_T_MAYUS_TAB || (s->mods & SO_CON_MAYUS);

		G.foco = (G.foco + (atras ? 3 : 1)) % 4;
		return;
	}
	if (G.foco == FOCO_BUSCAR) {
		tecla_busca(s);
		return;
	}
	if (ctrl && t == 18) {		/* Ctrl+R */
		orden(BT_RESPONDER, 0, 0);
		return;
	}
	if (ctrl && t == 20) {		/* Ctrl+T */
		orden(BT_TODOS, 0, 0);
		return;
	}
	if (ctrl && t == 12) {		/* Ctrl+L */
		orden(BT_REENVIAR, 0, 0);
		return;
	}
	if (ctrl && t == 13 && G.sel >= 0) {	/* Ctrl+M */
		menu_mover(G.x_lista + ui_esc(40), G.y_cuerpo + alto_busca() + (G.sel - G.primera + 1) * G.fila_al);
		return;
	}
	if (G.foco == FOCO_VISTA && vista_tecla(s))
		return;
	if (G.foco == FOCO_CARPETAS) {
		int i, k = -1;

		for (i = 0; i < G.n_arbol; i++)
			if (G.arbol[i].cuenta == G.cuenta && G.arbol[i].car >= 0 && G.ses[G.cuenta] && G.ses[G.cuenta]->sel == G.arbol[i].car)
				k = i;
		if (t == SO_T_ARRIBA || t == SO_T_ABAJO) {
			int d = t == SO_T_ARRIBA ? -1 : 1;

			for (i = k + d; i >= 0 && i < G.n_arbol; i += d)
				if (G.arbol[i].car >= 0) {
					c64_elige_carpeta(G.arbol[i].cuenta, G.arbol[i].car);
					break;
				}
			return;
		}
		if (t == SO_INTRO || t == SO_T_DERECHA) {
			G.foco = FOCO_LISTA;
			return;
		}
	}
	switch (t) {
	case SO_T_ARRIBA: mueve_sel(-1); break;
	case SO_T_ABAJO: mueve_sel(1); break;
	case SO_T_RE_PAG: mueve_sel(-filas_vistas()); break;
	case SO_T_AV_PAG: mueve_sel(filas_vistas()); break;
	case SO_T_INICIO: mueve_sel(-G.n_filas); break;
	case SO_T_FIN: mueve_sel(G.n_filas); break;
	case SO_T_SUPR: borra(); break;
	case SO_INTRO: G.foco = FOCO_VISTA; break;
	case SO_T_IZQUIERDA: G.foco = FOCO_CARPETAS; break;
	case 'm': case 'M': marca(B_LEIDO); break;
	case 's': case 'S': marca(B_DESTACADO); break;
	case 'a': case 'A': orden(BT_ARCHIVAR, 0, 0); break;
	case SO_T_F1: ayuda(); break;
	}
}

static void menu_elegido(const so_suceso *s)
{
	if (s->etiqueta == UI_ETIQUETA_MENU && G.cuadro) {
		ui_cuadro_suceso(G.cuadro, G.v, s);
		return;
	}
	if (G.redactando) {
		redacta_suceso(s);
		return;
	}
	if (s->opcion < 0)
		return;
	if (s->etiqueta == ETIQ_MOVER)
		mueve_a(mover_a[s->opcion]);
	else if (s->etiqueta == ETIQ_FUERA) {
		ui_pestana *pe = &cinta.p[cinta.activa];
		int k = fuera_orden[s->opcion];

		if (k >= 0 && k < pe->n)
			orden(pe->b[k].id, cinta.x_fuera, cinta.y_fuera);
	} else if (s->etiqueta == ETIQ_CTX) {
		static const int o[] = { BT_RESPONDER, BT_TODOS, BT_REENVIAR, -1, BT_LEIDO, BT_DESTACAR, -1, BT_MOVER, BT_ARCHIVAR, BT_BORRAR };

		if (s->opcion < (int)(sizeof o / sizeof o[0]) && o[s->opcion] >= 0)
			orden(o[s->opcion], G.x_lista + ui_esc(40), G.y_cuerpo + alto_busca() + (G.sel - G.primera + 1) * G.fila_al);
	} else
		vista_raton(s, G.x_vista, G.y_cuerpo);
	G.sucio = 1;
}

/* ---- el portapapeles para el motor ---- */
int c64_al_portapapeles(const char *t, u32 n)
{
	if (G.v)
		so_al_portapapeles(t, n);
	return 0;
}

char *c64_del_portapapeles(u32 *n)
{
	char *p = G.v ? so_del_portapapeles(n) : NULL, *q;

	if (!p) {
		*n = 0;
		return NULL;
	}
	/* (de la oficina a la memoria del motor) */
	q = cso_pide(*n + 1);
	if (q) {
		memcpy(q, p, *n);
		q[*n] = 0;
	}
	so_suelta(p);
	return q;
}

/* ---- autocompletar: la libreta del Correo y los contactos de la Agenda ---- */
int c64_completa(const char *escrito, char sug[][200], int max)
{
	char norm[200], c[400], r[600];
	int n = 0, v[16], k, i;
	DIR *d;
	struct dirent *e;

	c64_normaliza(escrito, norm, sizeof norm);
	if (!norm[0])
		return 0;
	k = libreta_completa(escrito, v, 16);
	for (i = 0; i < k && n < max; i++) {
		Contacto *x = &libreta[v[i]];

		if (x->nombre[0])
			fmt(sug[n++], 200, "%s <%s>", x->nombre, x->correo[0]);
		else
			fmt(sug[n++], 200, "%s", x->correo[0]);
	}
	if (c64_carpeta_config("contactos", c, sizeof c) || !(d = opendir(c)))
		return n;
	while ((e = readdir(d)) && n < max) {
		FILE *f;
		char l[400], fn[200] = "", mail[4][200];
		int nm = 0;

		if (!strstr(e->d_name, ".vcf"))
			continue;
		fmt(r, sizeof r, "%s/%s", c, e->d_name);
		if (!(f = fopen(r, "r")))
			continue;
		while (fgets(l, sizeof l, f)) {
			char *p = strchr(l, ':'), *q;

			l[strcspn(l, "\r\n")] = 0;
			if (!p)
				continue;
			if (!strncasecmp(l, "FN", 2) && (l[2] == ':' || l[2] == ';'))
				copia(fn, p + 1, sizeof fn);
			else if (!strncasecmp(l, "EMAIL", 5) && (l[5] == ':' || l[5] == ';') && nm < 4 && (q = p + 1)[0])
				copia(mail[nm++], q, sizeof mail[0]);
		}
		fclose(f);
		for (i = 0; i < nm && n < max; i++) {
			char t[400];
			int j, ya = 0;

			fmt(t, sizeof t, "%s %s", fn, mail[i]);
			c64_normaliza(t, t, sizeof t);
			if (!strstr(t, norm))
				continue;
			for (j = 0; j < n; j++)
				if (strstr(sug[j], mail[i]))
					ya = 1;
			if (ya)
				continue;
			if (fn[0])
				fmt(sug[n++], 200, "%s <%s>", fn, mail[i]);
			else
				fmt(sug[n++], 200, "%s", mail[i]);
		}
	}
	closedir(d);
	return n;
}

/* ---- el principio ---- */
int c64_ventana(int argc, char **argv)
{
	so_suceso s;
	int an, al;
	u32 ult_mira = so_tics();

	memset(&G, 0, sizeof G);
	G.sel = -1;
	G.foco = FOCO_LISTA;
	hoy_inicia("correo");
	for (int i = 0; i < argc; i++) {
		if (!strcmp(argv[i], "--oscuro"))
			hoy_pon_tema(TEMA_HOY_OSCURO);
		else if (!strcmp(argv[i], "--claro"))
			hoy_pon_tema(TEMA_HOY_CLARO);
	}
	G.hilos = ajustes.hilos;
	so_pantalla(&an, &al);
	G.v = so_ventana("Correo", an * 9 / 10, al * 9 / 10);
	if (!G.v) {
		dice("correo: no se puede abrir la ventana");
		return 1;
	}
	so_maximiza(G.v);
	if (!lz_nuevo(&G.l, an * 9 / 10, al * 9 / 10)) {
		dice("correo: no hay memoria");
		return 1;
	}
	coloca();
	c64_rehaz_arbol();
	/* la entrada de la primera cuenta, de lo guardado (sin red: se ve ya) */
	if (n_cuentas) {
		Sesion *se = c64_ses();
		int k;

		for (k = 0; se && k < se->n_car; k++)
			if (se->car[k].marcas & CM_ENTRADA) {
				motor_elige(se, k, 0);
				break;
			}
		c64_rehaz_lista();
	}
	c64_estado(n_cuentas ? "Lo guardado; F5 para recibir." : "Bienvenido: añada su cuenta de correo.");
	dice("correo: lista (%dx%d), tema %s, letra %d, %d cuentas", G.l.an, G.l.al, ui_t->nombre, hoy_letra_actual(), n_cuentas);
	c64_pinta();
	redacta_recupera();
	/* lo de la línea: un .eml, un mailto: o «--recibir» */
	for (int i = 0; i < argc; i++) {
		if (!strncmp(argv[i], "mailto:", 7))
			redacta_abre(RD_NUEVO, argv[i] + 7);
		else if (!strcmp(argv[i], "--recibir"))
			recibe();
		else if (!strcmp(argv[i], "--escribir"))
			redacta_abre(RD_NUEVO, NULL);
		else if (!strncmp(argv[i], "--abre=", 7)) {
			int k = atoi(argv[i] + 7);

			if (k >= 0 && k < G.n_filas)
				abre_fila(k);
		} else if (strstr(argv[i], ".eml") || strstr(argv[i], ".EML"))
			vista_abre_eml(argv[i]);
		else if (!strcmp(argv[i], "--cuenta-nueva"))
			cuadro_cuenta(-1);
	}
	if (!n_cuentas && !G.cuadro)
		cuadro_cuenta(-1);
	while (!G.sale) {
		int hay;
		u32 ms = 60000;

		if (G.redactando) {
			u32 p = (u32)redacta_plazo();

			if (p == 0) {
				redacta_copia();
				continue;
			}
			if (p < ms)
				ms = p;
		}
		if (G.sucio)
			c64_pinta();
		hay = so_lee_suceso_plazo(G.v, &s, ms);
		if (!hay) {
			/* cada minuto: con IDLE, si el servidor ha avisado de algo */
			Sesion *se = G.cuenta < n_cuentas ? G.ses[G.cuenta] : NULL;

			if (se && se->conectada && (u32)(so_tics() - ult_mira) >= 50u * so_hz() && !G.redactando && !G.cuadro) {
				ult_mira = so_tics();
				red_espera = c64_espera_red;
				if (motor_mira(se, 200)) {
					c64_rehaz_lista();
					c64_rehaz_arbol();
					c64_estado("Ha llegado correo.");
				}
			}
			continue;
		}
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA: case SO_SUBE: case SO_MUEVE: case SO_RUEDA: raton(&s); break;
		case SO_MENU: menu_elegido(&s); break;
		case SO_TAMANO:
			if (s.x > 200 && s.y > 140 && (s.x != G.l.an || s.y != G.l.al)) {
				lz_suelta(&G.l);
				if (!lz_nuevo(&G.l, s.x, s.y))
					lz_nuevo(&G.l, 320, 200);
			}
			G.sucio = 1;
			break;
		case SO_CERRAR:
			if (G.redactando && !redacta_cierra_pregunta())
				break;
			G.sale = 1;
			break;
		}
		if (G.cuadro && G.cuadro->cerrado != -9999) {
			ui_cuadro *q = G.cuadro;
			void (*f)(int) = G.al_cerrar;

			G.cuadro = NULL;
			G.al_cerrar = NULL;
			if (f)
				f(q->cerrado);
			G.sucio = 1;
		}
	}
	for (int i = 0; i < MAX_CUENTAS; i++)
		if (G.ses[i]) {
			motor_cierra(G.ses[i]);
			free(G.ses[i]);
		}
	so_cierra_ventana(G.v);
	dice("correo: fuera");
	return 0;
}
