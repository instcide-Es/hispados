/* ventana64.c - REPRODUC, el Reproductor de Hispa-64: la ventana, con la
 * biblioteca de la oficina (oficina/comun: el tema claro u oscuro de la
 * Oficina 64, la letra a la escala de la pantalla, los iconos de una tinta,
 * los cuadros de diálogo) y el motor de Hispa-Pentium por puente.h.
 *
 *   REPRODUC [--oscuro|--claro] [archivo|carpeta|lista|vídeo ...]
 *
 * Arriba, una barra sencilla (sin pestañas: Abrir, Carpeta, Guardar la
 * lista, el aspecto y «Más»); a la izquierda, las secciones: Sonando (la
 * carátula grande y el espectro), Lista, Biblioteca (los discos por
 * carátulas), Radio, Podcasts y Vídeo; abajo, lo de tocar (anterior,
 * tocar/pausa, parar, siguiente, la posición, aleatorio, repetir y el
 * volumen). Nada se distingue solo por el color (Carlos es daltónico): la
 * sección elegida va en negrita con una raya gruesa a su izquierda; lo que
 * suena, en negrita y con el triángulo de «tocar»; lo encendido (aleatorio,
 * repetir) con su borde, la raya de abajo y su texto («Repetir: todo»).
 * Sigue sonando con la ventana minimizada (el bucle no depende de ella).
 * Las teclas: Espacio (tocar o pausa), N y P (siguiente y anterior), S
 * (parar), las flechas izquierda y derecha (5 s; con Mayús, 30 s), + y -
 * (el volumen), Ctrl+O (abrir), Ctrl+S (guardar la lista), Tab (la
 * sección siguiente), F1 (la ayuda), Supr (quitar de la lista), Intro (tocar
 * lo elegido).
 * Lo que pasa, por so_dice («reproduc: ...»), para las pruebas.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "so.h"
#include "ui.h"
#include "tema.h"
#include "lienzo.h"
#include "letras.h"
#include "texto.h"
#include "hoy.h"
#include "cinta.h"
#include "puente.h"
#include "car.h"
#include "../../comun64/acerca64.h"	/* [h64-acerca-de] */

const char ofi_programa[] = "REPRODUC";

enum { S_SONANDO, S_LISTA, S_BIBLIO, S_RADIO, S_PODCAST, S_VIDEO, S_N };
static const char *const secciones[S_N] = { "Sonando", "Lista", "Biblioteca", "Radio", "Podcasts", "Vídeo" };

/* los botones de las barras */
enum {
	B_ABRIR = 1, B_CARPETA, B_GUARDAR, B_TEMA, B_MAS, B_AYUDA,
	B_L_ANADIR, B_L_CARPETA, B_L_GUARDAR, B_L_VACIAR, B_L_QUITAR,
	B_B_CAMBIA, B_B_OTRA_VEZ,
	B_R_TOCAR, B_R_ANADIR, B_R_QUITAR,
	B_P_SUSCRIBE, B_P_ACTUALIZA, B_P_QUITA, B_P_ESCUCHA, B_P_BAJA, B_P_MARCA,
	B_V_ABRIR,
	B_ALEATORIO, B_REPETIR
};
#define B(i, ic, ay, ro) { .id = (i), .tipo = UB_BOTON, .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define C(i, ic, ay, ro) { .id = (i), .tipo = UB_CONMUTA, .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
static ui_boton barra[] = {
	B(B_ABRIR, IC_ABRIR, "Abrir canciones, listas o un vídeo (Ctrl+O)", "Abrir"),
	B(B_CARPETA, IC_NUEVO, "Añadir una carpeta entera a la lista", "Carpeta"),
	B(B_GUARDAR, IC_GUARDAR, "Guardar la lista (Ctrl+S): .M3U o .PLS", "Guardar la lista"),
};
static ui_boton barra_der[] = {
	C(B_TEMA, IC_TEMA, "El aspecto oscuro (encendido) o claro, para todos los programas", "Oscuro"),
	B(B_AYUDA, IC_AYUDA, "Ayuda (F1)", NULL),
	{ .id = B_MAS, .tipo = UB_MENU, .ayuda = "Más: el ecualizador, la letra, el CD de música, Acerca de", .rotulo = "Más" },
};
static ui_boton b_lista[] = {
	B(B_L_ANADIR, IC_ABRIR, "Añadir canciones o listas", "Añadir"),
	B(B_L_CARPETA, IC_NUEVO, "Añadir una carpeta entera", "Carpeta"),
	B(B_L_GUARDAR, IC_GUARDAR, "Guardar la lista", "Guardar"),
	{ .tipo = UB_SEPARA },
	B(B_L_QUITAR, IC_NADA, "Quitar la elegida de la lista (Supr)", "Quitar"),
	B(B_L_VACIAR, IC_NADA, "Vaciar la lista", "Vaciar"),
};
static ui_boton b_bib[] = {
	B(B_B_CAMBIA, IC_ABRIR, "Elegir la carpeta de la música", "Elegir la carpeta"),
	B(B_B_OTRA_VEZ, IC_NADA, "Mirar otra vez la carpeta (si ha cambiado)", "Volver a mirar"),
};
static ui_boton b_radio[] = {
	B(B_R_TOCAR, IC_NADA, "Escuchar la emisora elegida (Intro)", "Escuchar"),
	B(B_R_ANADIR, IC_NUEVO, "Añadir una emisora: su nombre y su dirección (http o https)", "Añadir emisora"),
	B(B_R_QUITAR, IC_NADA, "Quitar la emisora elegida", "Quitar"),
};
static ui_boton b_pod[] = {
	B(B_P_SUSCRIBE, IC_NUEVO, "Suscribirse a un podcast: la dirección de su RSS", "Suscribirse"),
	B(B_P_ACTUALIZA, IC_NADA, "Bajar otra vez los RSS (episodios nuevos)", "Actualizar"),
	B(B_P_QUITA, IC_NADA, "Dejar el podcast elegido", "Quitar"),
	{ .tipo = UB_SEPARA },
	B(B_P_ESCUCHA, IC_NADA, "Escuchar el episodio elegido (el bajado, o en directo)", "Escuchar"),
	B(B_P_BAJA, IC_GUARDAR, "Bajar el episodio a Podcasts (para ir adelante y atrás, y sin red)", "Bajar"),
	B(B_P_MARCA, IC_NADA, "Marcar el episodio como escuchado, o no", "Escuchado"),
};
static ui_boton b_video[] = {
	B(B_V_ABRIR, IC_ABRIR, "Abrir un vídeo MPEG-1 (.mpg, .mpeg)", "Abrir un vídeo"),
};
static ui_boton b_modos[] = {
	C(B_ALEATORIO, IC_NADA, "Aleatorio: la lista en otro orden", "Aleatorio"),
	C(B_REPETIR, IC_NADA, "Repetir: no, toda la lista o una canción", "Repetir: no"),
};
#undef B
#undef C
#define NB(a) ((int)(sizeof a / sizeof a[0]))

/* ---- el estado de la ventana ---- */
typedef struct { int x, y, an, al; } rect;
static struct {
	int v;
	lienzo l;
	int sale, sucio, dicho;
	int sec;
	int encima, pulsado;		/* los botones (su id) */
	int sel[S_N], primera[S_N];	/* lo elegido y lo primero que se ve de cada lista */
	int pod_sel, pod_primera;	/* (Podcasts: el de la izquierda) */
	int encima_fila, encima_sec;
	/* la geometría */
	int y_cuerpo, x_main, an_main, y_trans, al_trans, y_estado, an_nav, fila;
	rect r_ant, r_toca, r_parar, r_sig, r_pos, r_vol, r_car, r_lista, r_lista2, r_rejilla;
	int tesela, por_fila;
	ui_desp desp;
	int arrastra;			/* 1 la posición, 2 el volumen, 3 la barra de la lista */
	i32 desp_pos0;
	int desp_de;
	/* el aviso de la barra de estado */
	char aviso[200];
	u32 aviso_t;
	/* el cuadro abierto */
	ui_cuadro *cuadro;
	int dlg;
	u32 t_pintado;
	int car_version;
	u32 *car;			/* la carátula de lo que suena (cuadrada) */
	int car_lado;
	int vid_version;
	int ultimo_estado, ultima_fuente;
	char ultimo_titulo[256];
	int letra_titulo;
} G;

static void aviso(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	vfmt(G.aviso, sizeof G.aviso, f, a);
	va_end(a);
	G.aviso_t = so_tics();
	G.sucio = 1;
	dice("reproduc: aviso: %s", G.aviso);
}

/* ---- las carátulas ya hechas (las de la biblioteca), unas cuantas ---- */
#define N_CACHE 96
static struct { int clave, lado; u32 *px; u32 uso; } cache[N_CACHE];
static u32 reloj_cache;
static int cache_bib = -1;

static void cache_vacia(void)
{
	int i;

	for (i = 0; i < N_CACHE; i++) {
		free(cache[i].px);
		cache[i].px = NULL;
		cache[i].clave = -1;
	}
}

/* la carátula del disco i a lado x lado (NULL si no tiene); px = 1 si se ha
 * mirado y no hay */
static const u32 *cache_disco(int i, int lado, int *sin)
{
	int k, peor = 0;
	const u8 *d;
	u32 n;

	*sin = 0;
	if (cache_bib != rpx_bib_cambios() && !rpx_bib_trabajando()) {
		cache_vacia();
		cache_bib = rpx_bib_cambios();
	}
	for (k = 0; k < N_CACHE; k++)
		if (cache[k].clave == i && cache[k].lado == lado && (cache[k].px || cache[k].uso)) {
			cache[k].uso = ++reloj_cache;
			*sin = cache[k].px == NULL;
			return cache[k].px;
		}
	for (k = 1; k < N_CACHE; k++)
		if (cache[k].uso < cache[peor].uso)
			peor = k;
	free(cache[peor].px);
	d = rpx_bib_caratula(i, &n);
	cache[peor].px = d ? car_lee(d, n, lado) : NULL;
	cache[peor].clave = i;
	cache[peor].lado = lado;
	cache[peor].uso = ++reloj_cache;
	*sin = cache[peor].px == NULL;
	return cache[peor].px;
}

/* ---- dibujar ---- */
static int dentro(const rect *r, int x, int y) { return x >= r->x && y >= r->y && x < r->x + r->an && y < r->y + r->al; }

/* el texto recortado con «…» para que quepa en «an» */
static void recorta(char *t, int an, int negrita)
{
	int n = (int)largo(t);

	if ((negrita ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t)) <= an)
		return;
	while (n > 0) {
		n--;
		while (n > 0 && ((u8)t[n] & 0xC0) == 0x80)
			n--;
		t[n] = 0;
		{
			char p[600];

			fmt(p, sizeof p, "%s…", t);
			if ((negrita ? lz_ui_ancho_negrita(p) : lz_ui_ancho(p)) <= an) {
				copia(t, p, 600);
				return;
			}
		}
	}
}

static void texto(int x, int y, int an, const char *s, u32 c, int negrita)
{
	char t[600];

	copia(t, s, sizeof t);
	recorta(t, an, negrita);
	if (negrita)
		lz_ui_negrita(&G.l, x, y, t, c);
	else
		lz_ui(&G.l, x, y, t, c);
}

static int cara_grande(void)
{
	int f;

	letras_inicia();
	return letra_cara("DejaVu Sans", 1, 0, &f);
}

/* un texto grande (en negrita), recortado */
static void texto_grande(int x, int y, int an, const char *s, int tam, u32 c)
{
	char t[600], p[600];
	int cara = cara_grande(), n;

	copia(t, s, sizeof t);
	if (lz_ancho(cara, tam, 0, t) > an) {
		n = (int)largo(t);
		while (n > 0) {
			n--;
			while (n > 0 && ((u8)t[n] & 0xC0) == 0x80)
				n--;
			t[n] = 0;
			fmt(p, sizeof p, "%s…", t);
			if (lz_ancho(cara, tam, 0, p) <= an)
				break;
		}
		copia(t, p, sizeof t);
	}
	lz_texto(&G.l, cara, tam, 0, x, y, t, c);
}

/* los dibujos de una tinta (en dieciseisavos de punto con lz_poligono) */
static void triangulo(int cx, int cy, int r, u32 c, int izquierda)
{
	int p[6];

	if (izquierda) {
		p[0] = (cx + r * 6 / 10) * 16; p[1] = (cy - r) * 16;
		p[2] = (cx + r * 6 / 10) * 16; p[3] = (cy + r) * 16;
		p[4] = (cx - r) * 16; p[5] = cy * 16;
	} else {
		p[0] = (cx - r * 6 / 10) * 16; p[1] = (cy - r) * 16;
		p[2] = (cx - r * 6 / 10) * 16; p[3] = (cy + r) * 16;
		p[4] = (cx + r) * 16; p[5] = cy * 16;
	}
	lz_poligono(&G.l, p, 3, c);
}

enum { D_TOCAR, D_PAUSA, D_PARAR, D_ANT, D_SIG, D_NOTA, D_LISTA, D_DISCO, D_RADIO, D_MICRO, D_VIDEO, D_ALTAVOZ };

static void dibujo(int que, int cx, int cy, int r, u32 c)
{
	int g = r / 3 > 1 ? r / 3 : 2;

	switch (que) {
	case D_TOCAR:
		triangulo(cx + r / 8, cy, r, c, 0);
		break;
	case D_PAUSA:
		lz_redondeado(&G.l, cx - r * 7 / 10, cy - r, g + 1, 2 * r, 1, c);
		lz_redondeado(&G.l, cx + r * 7 / 10 - g, cy - r, g + 1, 2 * r, 1, c);
		break;
	case D_PARAR:
		lz_redondeado(&G.l, cx - r * 8 / 10, cy - r * 8 / 10, r * 16 / 10, r * 16 / 10, 2, c);
		break;
	case D_ANT:
		lz_rect(&G.l, cx - r, cy - r * 8 / 10, g, r * 16 / 10, c);
		triangulo(cx + r / 4, cy, r * 8 / 10, c, 1);
		break;
	case D_SIG:
		triangulo(cx - r / 4, cy, r * 8 / 10, c, 0);
		lz_rect(&G.l, cx + r - g, cy - r * 8 / 10, g, r * 16 / 10, c);
		break;
	case D_NOTA:
		lz_circulo(&G.l, (cx - r / 3) * 16, (cy + r / 2) * 16, r * 16 * 4 / 10, c);
		lz_rect(&G.l, cx - r / 3 + r * 3 / 10, cy - r, 2, r * 3 / 2, c);
		lz_linea(&G.l, (cx - r / 3 + r * 3 / 10) * 16, (cy - r) * 16, (cx + r * 7 / 10) * 16, (cy - r / 2) * 16, 32, c);
		break;
	case D_LISTA: {
		int i;

		for (i = 0; i < 3; i++) {
			lz_rect(&G.l, cx - r, cy - r * 7 / 10 + i * r * 7 / 10, 2, 2, c);
			lz_rect(&G.l, cx - r / 2, cy - r * 7 / 10 + i * r * 7 / 10, r * 3 / 2, 2, c);
		}
		break;
	}
	case D_DISCO:
		lz_circulo(&G.l, cx * 16, cy * 16, r * 16, c);
		lz_circulo(&G.l, cx * 16, cy * 16, r * 16 * 3 / 10, ui_t->fondo);
		break;
	case D_RADIO:
		lz_redondeado(&G.l, cx - r, cy - r / 3, 2 * r, r * 4 / 3, 2, c);
		lz_circulo(&G.l, (cx + r / 2) * 16, (cy + r / 3) * 16, r * 16 / 3, ui_t->fondo);
		lz_linea(&G.l, (cx - r / 2) * 16, (cy - r / 3) * 16, (cx + r / 2) * 16, (cy - r) * 16, 24, c);
		break;
	case D_MICRO:
		lz_redondeado(&G.l, cx - r * 4 / 10, cy - r, r * 8 / 10, r * 13 / 10, r * 4 / 10, c);
		lz_rect(&G.l, cx - 1, cy + r / 3, 2, r * 6 / 10, c);
		lz_rect(&G.l, cx - r / 2, cy + r * 9 / 10, r, 2, c);
		break;
	case D_VIDEO:
		lz_marco_grueso(&G.l, cx - r, cy - r * 3 / 4, 2 * r, r * 3 / 2, 2, c);
		triangulo(cx + r / 8, cy, r / 2, c, 0);
		break;
	case D_ALTAVOZ: {
		int p[8] = { (cx - r / 3) * 16, (cy - r / 3) * 16, (cx + r / 4) * 16, (cy - r) * 16, (cx + r / 4) * 16, (cy + r) * 16, (cx - r / 3) * 16, (cy + r / 3) * 16 };

		lz_rect(&G.l, cx - r, cy - r / 3, r * 2 / 3 + 1, r * 2 / 3, c);
		lz_poligono(&G.l, p, 4, c);
		lz_linea(&G.l, (cx + r / 2) * 16, (cy - r / 3) * 16, (cx + r / 2) * 16, (cy + r / 3) * 16, 24, c);
		lz_linea(&G.l, (cx + r * 8 / 10) * 16, (cy - r * 6 / 10) * 16, (cx + r * 8 / 10) * 16, (cy + r * 6 / 10) * 16, 24, c);
		break;
	}
	}
}

static const int dibujo_sec[S_N] = { D_NOTA, D_LISTA, D_DISCO, D_RADIO, D_MICRO, D_VIDEO };

/* ---- la geometría ---- */
static void coloca(void)
{
	int an = G.l.an, al = G.l.al;

	G.fila = lz_ui_alto() + ui_esc(12);
	G.y_cuerpo = ui_alto_barra();
	G.al_trans = ui_esc(100);
	G.y_estado = al - ui_alto_estado();
	G.y_trans = G.y_estado - G.al_trans;
	G.an_nav = ui_esc(176);
	if (G.an_nav > an / 4)
		G.an_nav = an / 4;
	G.x_main = G.an_nav;
	G.an_main = an - G.an_nav;
}

static void pinta_barra_arriba(void)
{
	int an_der = 0, i, y = 0;

	ui_boton_id(barra_der, NB(barra_der), B_TEMA)->activo = ui_t->oscuro;
	/* lo de la derecha: primero lo que mide (pintado fuera y vuelto a pintar) */
	ui_barra(&G.l, 0, y, G.l.an, barra, NB(barra), G.encima, G.pulsado);
	for (i = 0; i < NB(barra_der); i++)
		an_der += ui_boton_hoy(NULL, &barra_der[i], 0, 0, ui_alto_barra() - 6, 0, 0);
	{
		int x = G.l.an - an_der - ui_esc(12), lado = ui_alto_barra() - 6;

		for (i = 0; i < NB(barra_der); i++) {
			ui_boton *p = &barra_der[i];
			int w = ui_boton_hoy(NULL, p, 0, 0, lado, 0, 0);

			p->x = x;
			p->y = y + 3;
			p->an = w;
			p->al = lado;
			ui_boton_hoy(&G.l, p, x, y + 3, lado, G.encima == p->id, G.pulsado == p->id);
			x += w;
		}
	}
}

static void pinta_nav(void)
{
	int i, y = G.y_cuerpo + ui_esc(10), h = G.fila + ui_esc(6);
	char t[300] = "";

	lz_rect(&G.l, 0, G.y_cuerpo, G.an_nav, G.y_trans - G.y_cuerpo, UI_FONDO);
	lz_raya_v(&G.l, G.an_nav - 1, G.y_cuerpo, G.y_trans - G.y_cuerpo, UI_RAYA);
	for (i = 0; i < S_N; i++) {
		int elegida = i == G.sec, cy = y + h / 2, r = ui_esc(8);
		u32 c = UI_TINTA;

		if (elegida) {
			lz_redondeado(&G.l, ui_esc(8), y, G.an_nav - ui_esc(16), h, ui_esc(6), UI_PULSADO);
			/* la raya gruesa a la izquierda: la forma, no el color */
			lz_redondeado(&G.l, ui_esc(8), y + ui_esc(6), ui_esc(4), h - ui_esc(12), 2, UI_ACENTO);
		} else if (G.encima_sec == i)
			lz_redondeado(&G.l, ui_esc(8), y, G.an_nav - ui_esc(16), h, ui_esc(6), UI_ENCIMA);
		dibujo(dibujo_sec[i], ui_esc(32), cy, r, elegida ? UI_ACENTO : c);
		if (elegida)
			lz_ui_negrita(&G.l, ui_esc(52), cy - lz_ui_alto() / 2 + lz_ui_base(), secciones[i], c);
		else
			lz_ui(&G.l, ui_esc(52), cy - lz_ui_alto() / 2 + lz_ui_base(), secciones[i], c);
		{
			char p[40];

			fmt(p, sizeof p, "%s%s=%d,%d", i ? "; " : "", secciones[i], G.an_nav / 2, cy);
			anade(t, p, sizeof t);
		}
		y += h + ui_esc(2);
	}
	if (!G.dicho) {
		dice("reproduc: secciones: %s", t);
		G.dicho = 1;
	}
}

static void tiempo(u32 ms, char *d, int cabe)
{
	u32 s = ms / 1000;

	if (s >= 3600)
		fmt(d, cabe, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
	else
		fmt(d, cabe, "%u:%02u", s / 60, s % 60);
}

static void boton_redondo(const rect *r, int que, int principal, int id)
{
	int cx = r->x + r->an / 2, cy = r->y + r->al / 2, rad = r->an / 2;
	int encima = G.encima == id, pulsado = G.pulsado == id;

	if (principal) {
		lz_circulo(&G.l, cx * 16, cy * 16, rad * 16, pulsado ? ui_t->principal_pulsado : UI_ACENTO);
		if (encima)
			lz_circulo(&G.l, cx * 16, cy * 16, (rad - 2) * 16, ui_mezcla(UI_ACENTO, ui_t->sobre_acento, 40));
		dibujo(que, cx, cy, rad * 4 / 10, ui_t->sobre_acento);
	} else {
		if (encima || pulsado)
			lz_circulo(&G.l, cx * 16, cy * 16, rad * 16, pulsado ? UI_PULSADO : UI_ENCIMA);
		dibujo(que, cx, cy, rad * 4 / 10, UI_TINTA);
	}
}

static void pinta_trans(void)
{
	rpx_info in;
	int hay = rpx_info_de(&in), st = rpx_estado(), y = G.y_trans, an = G.l.an;
	int lado = ui_esc(64), b = ui_esc(40), bp = ui_esc(52), cx = an / 2, cy = y + ui_esc(36);
	u32 pos = rpx_pos_ms(), tot = rpx_total_ms();
	char t[64], t2[64];

	lz_rect(&G.l, 0, y, an, G.al_trans, UI_FONDO);
	lz_raya_h(&G.l, 0, y, an, UI_RAYA);
	/* la carátula pequeña y lo que suena */
	G.r_car = (rect){ ui_esc(14), y + (G.al_trans - lado) / 2, lado, lado };
	if (G.car)
		lz_imagen(&G.l, G.car, G.car_lado, G.car_lado, G.r_car.x, G.r_car.y, lado, lado, 0);
	else {
		lz_redondeado(&G.l, G.r_car.x, G.r_car.y, lado, lado, ui_esc(6), UI_FONDO2);
		lz_marco_redondeado(&G.l, G.r_car.x, G.r_car.y, lado, lado, ui_esc(6), UI_RAYA);
		dibujo(in.fuente == RPX_F_RADIO ? D_RADIO : in.fuente == RPX_F_VIDEO ? D_VIDEO : in.fuente == RPX_F_PODCAST ? D_MICRO : D_NOTA,
		       G.r_car.x + lado / 2, G.r_car.y + lado / 2, lado / 4, UI_TINTA_GRIS);
	}
	{
		int x = G.r_car.x + lado + ui_esc(12), w = cx - bp / 2 - 2 * b - ui_esc(30) - x;

		if (hay) {
			texto(x, y + G.al_trans / 2 - ui_esc(4), w, in.titulo, UI_TINTA, 1);
			texto(x, y + G.al_trans / 2 - ui_esc(4) + lz_ui_alto() + ui_esc(2), w, in.artista[0] ? in.artista : in.album, UI_TINTA_GRIS, 0);
		} else
			texto(x, y + G.al_trans / 2 + lz_ui_base() / 2, w, rpx_n() ? "Elija qué tocar" : "Abra canciones o una carpeta", UI_TINTA_GRIS, 0);
	}
	/* los botones: anterior, tocar o pausa (el grande), parar, siguiente */
	G.r_toca = (rect){ cx - bp / 2, cy - bp / 2, bp, bp };
	G.r_ant = (rect){ cx - bp / 2 - ui_esc(10) - b, cy - b / 2, b, b };
	G.r_parar = (rect){ cx + bp / 2 + ui_esc(10), cy - b / 2, b, b };
	G.r_sig = (rect){ cx + bp / 2 + ui_esc(20) + b, cy - b / 2, b, b };
	boton_redondo(&G.r_ant, D_ANT, 0, 1001);
	boton_redondo(&G.r_toca, st == RPX_SONANDO ? D_PAUSA : D_TOCAR, 1, 1002);
	boton_redondo(&G.r_parar, D_PARAR, 0, 1003);
	boton_redondo(&G.r_sig, D_SIG, 0, 1004);
	/* la posición */
	{
		int bw = ui_esc(420), bx, by = y + G.al_trans - ui_esc(22), tw;

		if (bw > an - 2 * ui_esc(300))
			bw = an - 2 * ui_esc(300);
		if (bw < ui_esc(120))
			bw = ui_esc(120);
		bx = cx - bw / 2;
		tiempo(pos, t, sizeof t);
		if (tot)
			tiempo(tot, t2, sizeof t2);
		else
			copia(t2, in.fuente == RPX_F_RADIO || in.fuente == RPX_F_PODCAST ? "en directo" : "--:--", sizeof t2);
		tw = lz_ui_ancho(t);
		lz_ui(&G.l, bx - tw - ui_esc(10), by + lz_ui_base() / 2, t, UI_TINTA);
		lz_ui(&G.l, bx + bw + ui_esc(10), by + lz_ui_base() / 2, t2, UI_TINTA);
		G.r_pos = (rect){ bx, by - ui_esc(8), bw, ui_esc(16) };
		lz_redondeado(&G.l, bx, by - ui_esc(2), bw, ui_esc(4), 2, UI_RAYA_FUERTE);
		if (tot) {
			int px = (int)((u64)bw * (pos > tot ? tot : pos) / tot);

			lz_redondeado(&G.l, bx, by - ui_esc(2), px, ui_esc(4), 2, UI_ACENTO);
			lz_circulo(&G.l, (bx + px) * 16, by * 16, ui_esc(7) * 16, UI_ACENTO);
			lz_circulo(&G.l, (bx + px) * 16, by * 16, ui_esc(3) * 16, ui_t->sobre_acento);
		}
	}
	/* aleatorio, repetir y el volumen */
	{
		static const char *const rep[] = { "Repetir: no", "Repetir: todo", "Repetir: una" };
		int vw = ui_esc(110), vx = an - vw - ui_esc(56), vy = cy, bx, wb = 0, i, lado2 = ui_alto_barra() - 6;
		int v = rpx_volumen_de();

		ui_boton_id(b_modos, NB(b_modos), B_ALEATORIO)->activo = rpx_aleatorio_de();
		ui_boton_id(b_modos, NB(b_modos), B_REPETIR)->activo = rpx_repetir_de() != 0;
		ui_boton_id(b_modos, NB(b_modos), B_REPETIR)->rotulo = rep[rpx_repetir_de()];
		for (i = 0; i < NB(b_modos); i++)
			wb += ui_boton_hoy(NULL, &b_modos[i], 0, 0, lado2, 0, 0);
		bx = vx - ui_esc(40) - wb;
		if (bx < G.r_sig.x + G.r_sig.an + ui_esc(16))
			bx = -10000;	/* (no caben: a «Más») */
		for (i = 0; i < NB(b_modos); i++) {
			ui_boton *p = &b_modos[i];
			int w = ui_boton_hoy(NULL, p, 0, 0, lado2, 0, 0);

			p->x = bx;
			p->y = cy - lado2 / 2;
			p->an = w;
			p->al = lado2;
			if (bx > 0)
				ui_boton_hoy(&G.l, p, bx, cy - lado2 / 2, lado2, G.encima == p->id, G.pulsado == p->id);
			bx += w;
		}
		dibujo(D_ALTAVOZ, vx - ui_esc(20), vy, ui_esc(9), UI_TINTA);
		G.r_vol = (rect){ vx, vy - ui_esc(10), vw, ui_esc(20) };
		lz_redondeado(&G.l, vx, vy - ui_esc(2), vw, ui_esc(4), 2, UI_RAYA_FUERTE);
		lz_redondeado(&G.l, vx, vy - ui_esc(2), vw * v / 100, ui_esc(4), 2, UI_ACENTO);
		lz_circulo(&G.l, (vx + vw * v / 100) * 16, vy * 16, ui_esc(7) * 16, UI_ACENTO);
		fmt(t, sizeof t, "%d", v);
		lz_ui(&G.l, vx + vw + ui_esc(12), vy + lz_ui_base() / 2 - ui_esc(1), t, UI_TINTA);
	}
}

static void pinta_estado(void)
{
	char t[400], d[32];
	int sin = 0;
	u32 s = rpx_duracion_lista(&sin);
	const char *e = rpx_error();

	tiempo(s * 1000, d, sizeof d);
	if (G.aviso[0] && so_tics() - G.aviso_t < 5 * so_hz())
		fmt(t, sizeof t, "%s|%d en la lista, %s%s", G.aviso, rpx_n(), d, sin ? " o más" : "");
	else if (e && e[0])
		fmt(t, sizeof t, "%s|%d en la lista, %s%s", e, rpx_n(), d, sin ? " o más" : "");
	else
		fmt(t, sizeof t, "%d en la lista, %s%s|%s", rpx_n(), d, sin ? " o más" : "", rpx_sin_tarjeta() ? "Sin tarjeta de sonido" : "Listo");
	ui_estado(&G.l, 0, G.y_estado, G.l.an, t);
}

/* la cabecera de una sección: su título grande y su barra de botones */
static int cabecera(const char *titulo, ui_boton *b, int n)
{
	int x = G.x_main, y = G.y_cuerpo, tam = hoy_letra_actual() * 4 * 15 / 10;

	lz_rect(&G.l, x, y, G.an_main, G.y_trans - y, UI_BLANCO);
	texto_grande(x + ui_esc(20), y + ui_esc(14) + tam / 4, G.an_main - ui_esc(40), titulo, tam, UI_TINTA);
	y += ui_esc(22) + tam / 4;
	if (b) {
		lz_recorte(&G.l, x + ui_esc(12), y, G.an_main - ui_esc(24), ui_alto_barra());
		ui_barra(&G.l, x + ui_esc(12), y, G.an_main - ui_esc(24), b, n, G.encima, G.pulsado);
		lz_sin_recorte(&G.l);
		/* (ui_barra pinta su fondo: el de la sección, otra vez alrededor) */
		y += ui_alto_barra() + ui_esc(6);
	}
	return y;
}

/* una lista con filas: el fondo de cada fila según esté elegida o con el ratón */
static void fila_fondo(int x, int y, int an, int elegida, int encima, int suena)
{
	if (elegida) {
		lz_rect(&G.l, x, y, an, G.fila, UI_PULSADO);
		lz_marco(&G.l, x, y, an, G.fila, UI_ACENTO);
	} else if (encima)
		lz_rect(&G.l, x, y, an, G.fila, UI_ENCIMA);
	if (suena) {
		lz_rect(&G.l, x, y + 2, ui_esc(4), G.fila - 4, UI_ACENTO);
		triangulo(x + ui_esc(16), y + G.fila / 2, ui_esc(6), UI_TINTA, 0);
	}
}

static void barra_desp(const rect *r, int total, int vistas, int primera)
{
	G.desp = (ui_desp){ r->x + r->an - UI_DESP, r->y, UI_DESP, r->al, total, vistas, primera };
	if (total > vistas)
		ui_desp_pinta(&G.l, &G.desp, 0);
}

static int filas_que_caben(const rect *r) { return r->al / G.fila; }

static void pinta_lista(void)
{
	int y = cabecera("Lista", b_lista, NB(b_lista)), i, n = rpx_n(), act = rpx_actual();
	int x = G.x_main + ui_esc(16), an = G.an_main - ui_esc(32), caben, wdur = ui_esc(70), wart = an / 3;

	lz_ui(&G.l, x + ui_esc(32), y + lz_ui_base() + 2, "Título", UI_TINTA_GRIS);
	lz_ui(&G.l, x + an - wdur - wart, y + lz_ui_base() + 2, "Artista", UI_TINTA_GRIS);
	lz_ui(&G.l, x + an - wdur, y + lz_ui_base() + 2, "Duración", UI_TINTA_GRIS);
	y += lz_ui_alto() + ui_esc(6);
	lz_raya_h(&G.l, x, y - 2, an, UI_RAYA);
	G.r_lista = (rect){ x, y, an, G.y_trans - y - ui_esc(8) };
	caben = filas_que_caben(&G.r_lista);
	if (G.sel[S_LISTA] >= n)
		G.sel[S_LISTA] = n - 1;
	if (G.primera[S_LISTA] > n - caben)
		G.primera[S_LISTA] = n - caben;
	if (G.primera[S_LISTA] < 0)
		G.primera[S_LISTA] = 0;
	if (!n)
		texto(x + ui_esc(32), y + G.fila, an, "La lista está vacía: «Abrir» o «Carpeta» (arriba), o un disco de la Biblioteca.", UI_TINTA_GRIS, 0);
	lz_recorte(&G.l, x, y, an, G.r_lista.al);
	for (i = G.primera[S_LISTA]; i < n && i < G.primera[S_LISTA] + caben; i++) {
		int fy = y + (i - G.primera[S_LISTA]) * G.fila, fb = fy + (G.fila - lz_ui_alto()) / 2 + lz_ui_base(), mal = 0;
		char tit[200], art[160], d[32];
		u32 seg = 0;

		rpx_cancion(i, tit, sizeof tit, art, sizeof art, &seg, &mal);
		fila_fondo(x, fy, an - UI_DESP, i == G.sel[S_LISTA], i == G.encima_fila, i == act);
		if (mal) {
			char m[220];

			fmt(m, sizeof m, "%s (no se puede tocar)", tit);
			copia(tit, m, sizeof tit);
		}
		texto(x + ui_esc(32), fb, an - wdur - wart - ui_esc(44), tit, mal && i != G.sel[S_LISTA] ? UI_TINTA_GRIS : UI_TINTA, i == act);
		texto(x + an - wdur - wart, fb, wart - ui_esc(10), art, UI_TINTA, 0);
		if (seg) {
			tiempo(seg * 1000, d, sizeof d);
			lz_ui(&G.l, x + an - wdur, fb, d, UI_TINTA);
		}
	}
	lz_sin_recorte(&G.l);
	barra_desp(&G.r_lista, n, caben, G.primera[S_LISTA]);
}

static void pinta_sonando(void)
{
	rpx_info in;
	int y = cabecera("Sonando", NULL, 0), hay = rpx_info_de(&in);
	int x = G.x_main + ui_esc(28), alto = G.y_trans - y - ui_esc(24), lado = alto, an_t;
	int tam = hoy_letra_actual() * 4 * 2;

	if (in.fuente == RPX_F_VIDEO) {
		int an, al, ve;
		const u32 *px = rpx_video_cuadro(&an, &al, &ve);

		if (px) {
			int w = G.an_main - ui_esc(56), h = alto, dw = w, dh = (int)((long)w * al / an);

			if (dh > h) {
				dh = h;
				dw = (int)((long)h * an / al);
			}
			lz_rect(&G.l, x, y, w, h, 0x000000);
			lz_imagen(&G.l, px, an, al, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, 0);
			return;
		}
	}
	if (lado > ui_esc(380))
		lado = ui_esc(380);
	if (lado > G.an_main / 2)
		lado = G.an_main / 2;
	if (G.car)
		lz_imagen(&G.l, G.car, G.car_lado, G.car_lado, x, y, lado, lado, 0);
	else {
		lz_redondeado(&G.l, x, y, lado, lado, ui_esc(10), UI_FONDO);
		lz_marco_redondeado(&G.l, x, y, lado, lado, ui_esc(10), UI_RAYA);
		dibujo(in.fuente == RPX_F_RADIO ? D_RADIO : in.fuente == RPX_F_PODCAST ? D_MICRO : D_NOTA, x + lado / 2, y + lado / 2, lado / 5, UI_TINTA_GRIS);
	}
	x += lado + ui_esc(32);
	an_t = G.x_main + G.an_main - x - ui_esc(24);
	if (!hay) {
		texto_grande(x, y + tam / 4, an_t, "Nada sonando", tam, UI_TINTA);
		texto(x, y + tam / 4 + ui_esc(36), an_t, "Elija una canción de la Lista, un disco de la Biblioteca, una emisora de la Radio o un episodio de un podcast.", UI_TINTA, 0);
		return;
	}
	texto_grande(x, y + tam / 4, an_t, in.titulo, tam, UI_TINTA);
	y += tam / 4 + ui_esc(16);
	if (in.artista[0]) {
		y += lz_ui_alto() + ui_esc(4);
		texto(x, y, an_t, in.artista, UI_TINTA, 0);
	}
	if (in.album[0]) {
		y += lz_ui_alto() + ui_esc(4);
		texto(x, y, an_t, in.album, UI_TINTA, 0);
	}
	{
		char f[200], m[200];

		fmt(f, sizeof f, "%s", in.formato);
		if (in.hz) {
			fmt(m, sizeof m, "%s%s%u Hz", f, f[0] ? ", " : "", in.hz);
			copia(f, m, sizeof f);
		}
		if (in.kbps) {
			fmt(m, sizeof m, "%s, %u kbps", f, in.kbps);
			copia(f, m, sizeof f);
		}
		if (in.canales) {
			fmt(m, sizeof m, "%s, %s", f, in.canales == 1 ? "mono" : "estéreo");
			copia(f, m, sizeof f);
		}
		if (in.fuente == RPX_F_RADIO || in.fuente == RPX_F_PODCAST) {
			char e[160];

			rpx_radio_estado(e, sizeof e);
			fmt(m, sizeof m, "%s — %s", f, e);
			copia(f, m, sizeof f);
		}
		y += lz_ui_alto() + ui_esc(10);
		texto(x, y, an_t, f, UI_TINTA_GRIS, 0);
	}
	/* el espectro: 32 barras (adorno: lo mismo dicen las cifras de arriba) */
	{
		float bd[32];
		int i, bw, h = ui_esc(110), by = G.y_trans - ui_esc(24), w = an_t;

		rpx_espectro(bd);
		bw = w / 32;
		if (bw < 3 || by - h < y + ui_esc(20))
			return;
		lz_raya_h(&G.l, x, by, bw * 32, UI_RAYA);
		for (i = 0; i < 32; i++) {
			int bh = (int)(bd[i] * (float)h);

			if (bh > 0)
				lz_redondeado(&G.l, x + i * bw + 1, by - bh, bw - 3, bh, 2, UI_ACENTO);
		}
	}
}

static void pinta_biblio(void)
{
	int y = cabecera("Biblioteca", b_bib, NB(b_bib)), n = rpx_bib_n(), i;
	int x = G.x_main + ui_esc(16), an = G.an_main - ui_esc(32) - UI_DESP;
	int tes = ui_esc(150), gap = ui_esc(18), alto_t, filas, por;
	char t[400];

	if (rpx_bib_trabajando())
		fmt(t, sizeof t, "Mirando %s… (%d discos por ahora)", rpx_bib_carpeta(), n);
	else
		fmt(t, sizeof t, "%d discos en %s", n, rpx_bib_carpeta());
	texto(x, y + lz_ui_base(), an, t, UI_TINTA, 0);
	y += lz_ui_alto() + ui_esc(10);
	por = (an + gap) / (tes + gap);
	if (por < 1)
		por = 1;
	tes = (an + gap) / por - gap;
	alto_t = tes + 2 * lz_ui_alto() + ui_esc(16);
	G.tesela = tes;
	G.por_fila = por;
	G.r_rejilla = (rect){ x, y, an + UI_DESP, G.y_trans - y - ui_esc(8) };
	filas = (n + por - 1) / por;
	if (G.primera[S_BIBLIO] > filas - G.r_rejilla.al / alto_t)
		G.primera[S_BIBLIO] = filas - G.r_rejilla.al / alto_t;
	if (G.primera[S_BIBLIO] < 0)
		G.primera[S_BIBLIO] = 0;
	lz_recorte(&G.l, x, y, an + UI_DESP, G.r_rejilla.al);
	for (i = G.primera[S_BIBLIO] * por; i < n; i++) {
		int f = i / por - G.primera[S_BIBLIO], c = i % por, tx = x + c * (tes + gap), ty = y + f * alto_t, sin, can = 0;
		const u32 *px;
		char ti[160], ar[160], m[200];
		u32 seg = 0;

		if (ty > G.y_trans)
			break;
		if (i == G.sel[S_BIBLIO] || i == G.encima_fila)
			lz_redondeado(&G.l, tx - ui_esc(6), ty - ui_esc(6), tes + ui_esc(12), alto_t, ui_esc(8), i == G.sel[S_BIBLIO] ? UI_PULSADO : UI_ENCIMA);
		if (i == G.sel[S_BIBLIO])
			lz_marco_grueso(&G.l, tx - ui_esc(6), ty - ui_esc(6), tes + ui_esc(12), alto_t, 2, UI_ACENTO);
		px = cache_disco(i, tes, &sin);
		if (px)
			lz_imagen(&G.l, px, tes, tes, tx, ty, tes, tes, 0);
		else {
			lz_redondeado(&G.l, tx, ty, tes, tes, ui_esc(6), UI_FONDO);
			lz_marco_redondeado(&G.l, tx, ty, tes, tes, ui_esc(6), UI_RAYA);
			dibujo(D_DISCO, tx + tes / 2, ty + tes / 2, tes / 4, UI_TINTA_GRIS);
		}
		rpx_bib_disco(i, ti, sizeof ti, ar, sizeof ar, &can, &seg);
		texto(tx, ty + tes + ui_esc(6) + lz_ui_base(), tes, ti, UI_TINTA, 1);
		{
			char d[32];

			tiempo(seg * 1000, d, sizeof d);
			fmt(m, sizeof m, "%s%s%d %s, %s", ar, ar[0] ? " · " : "", can, can == 1 ? "canción" : "canciones", d);
		}
		texto(tx, ty + tes + ui_esc(8) + lz_ui_alto() + lz_ui_base(), tes, m, i == G.sel[S_BIBLIO] || i == G.encima_fila ? UI_TINTA : UI_TINTA_GRIS, 0);
	}
	lz_sin_recorte(&G.l);
	{
		rect r = G.r_rejilla;

		barra_desp(&r, filas, r.al / alto_t, G.primera[S_BIBLIO]);
	}
	if (!n && !rpx_bib_trabajando())
		texto(x, y + G.fila, an, "No hay canciones en esa carpeta: «Elegir la carpeta» (arriba).", UI_TINTA_GRIS, 0);
}

static void pinta_radio(void)
{
	int y = cabecera("Radio por Internet", b_radio, NB(b_radio)), n = rpx_radio_n(), i, act = rpx_radio_actual();
	int x = G.x_main + ui_esc(16), an = G.an_main - ui_esc(32), caben;
	char e[200], t[256], m[500];
	int st = rpx_radio_estado(e, sizeof e);

	if (st != RPX_R_NADA) {
		rpx_radio_titulo(t, sizeof t);
		fmt(m, sizeof m, "%s%s%s", e, t[0] ? ": " : "", t);
	} else
		copia(m, "Elija una emisora y «Escuchar» (o dos clics). MP3 y Ogg Vorbis; las listas .PLS y .M3U también.", sizeof m);
	texto(x, y + lz_ui_base(), an, m, st == RPX_R_ERROR ? UI_TINTA : UI_TINTA, st == RPX_R_ERROR);
	y += lz_ui_alto() + ui_esc(10);
	lz_raya_h(&G.l, x, y - 2, an, UI_RAYA);
	G.r_lista = (rect){ x, y, an, G.y_trans - y - ui_esc(8) };
	caben = filas_que_caben(&G.r_lista);
	if (G.primera[S_RADIO] > n - caben)
		G.primera[S_RADIO] = n - caben;
	if (G.primera[S_RADIO] < 0)
		G.primera[S_RADIO] = 0;
	lz_recorte(&G.l, x, y, an, G.r_lista.al);
	for (i = G.primera[S_RADIO]; i < n && i < G.primera[S_RADIO] + caben; i++) {
		int fy = y + (i - G.primera[S_RADIO]) * G.fila, fb = fy + (G.fila - lz_ui_alto()) / 2 + lz_ui_base();
		char no[100], ur[520];

		rpx_radio_emisora(i, no, sizeof no, ur, sizeof ur);
		fila_fondo(x, fy, an - UI_DESP, i == G.sel[S_RADIO], i == G.encima_fila, i == act);
		texto(x + ui_esc(32), fb, an / 2 - ui_esc(40), no, UI_TINTA, i == act);
		texto(x + an / 2, fb, an / 2 - UI_DESP - ui_esc(8), ur, i == G.sel[S_RADIO] ? UI_TINTA : UI_TINTA_GRIS, 0);
	}
	lz_sin_recorte(&G.l);
	barra_desp(&G.r_lista, n, caben, G.primera[S_RADIO]);
}

static void pinta_podcast(void)
{
	int y = cabecera("Podcasts", b_pod, NB(b_pod)), n = rpx_pod_n(), i, ne;
	int x = G.x_main + ui_esc(16), an = G.an_main - ui_esc(32), w1 = an * 3 / 10, caben;
	char t[300], m[200];

	if (G.pod_sel >= n)
		G.pod_sel = n - 1;
	if (G.pod_sel < 0 && n)
		G.pod_sel = 0;
	G.r_lista2 = (rect){ x, y, w1, G.y_trans - y - ui_esc(8) };
	G.r_lista = (rect){ x + w1 + ui_esc(12), y, an - w1 - ui_esc(12), G.y_trans - y - ui_esc(8) };
	lz_raya_v(&G.l, x + w1 + ui_esc(5), y, G.r_lista.al, UI_RAYA);
	if (!n)
		texto(x, y + G.fila, an, "Sin podcasts: «Suscribirse» y la dirección de su RSS.", UI_TINTA_GRIS, 0);
	for (i = 0; i < n && i < filas_que_caben(&G.r_lista2) / 2; i++) {
		int fy = y + i * G.fila * 2;

		rpx_pod_nombre(i, t, sizeof t);
		if (i == G.pod_sel) {
			lz_rect(&G.l, x, fy, w1, 2 * G.fila, UI_PULSADO);
			lz_rect(&G.l, x, fy + 2, ui_esc(4), 2 * G.fila - 4, UI_ACENTO);
		}
		texto(x + ui_esc(12), fy + G.fila / 2 + lz_ui_base() / 2 + 2, w1 - ui_esc(16), t, UI_TINTA, i == G.pod_sel);
		rpx_pod_estado(i, m, sizeof m);
		texto(x + ui_esc(12), fy + G.fila + G.fila / 2 + lz_ui_base() / 2, w1 - ui_esc(16), m, i == G.pod_sel ? UI_TINTA : UI_TINTA_GRIS, 0);
	}
	if (G.pod_sel < 0)
		return;
	ne = rpx_pod_episodios(G.pod_sel);
	caben = filas_que_caben(&G.r_lista);
	if (G.sel[S_PODCAST] >= ne)
		G.sel[S_PODCAST] = ne - 1;
	if (G.primera[S_PODCAST] > ne - caben)
		G.primera[S_PODCAST] = ne - caben;
	if (G.primera[S_PODCAST] < 0)
		G.primera[S_PODCAST] = 0;
	lz_recorte(&G.l, G.r_lista.x, G.r_lista.y, G.r_lista.an, G.r_lista.al);
	for (i = G.primera[S_PODCAST]; i < ne && i < G.primera[S_PODCAST] + caben; i++) {
		rect *r = &G.r_lista;
		int fy = r->y + (i - G.primera[S_PODCAST]) * G.fila, fb = fy + (G.fila - lz_ui_alto()) / 2 + lz_ui_base(), oido = 0, baj = 0, wd = ui_esc(250);
		char ti[220], fe[32], d[32], est[120];
		u32 seg = 0, oct = 0;

		rpx_pod_episodio(G.pod_sel, i, ti, sizeof ti, fe, sizeof fe, &seg, &oido, &baj);
		fila_fondo(r->x, fy, r->an - UI_DESP, i == G.sel[S_PODCAST], i == G.encima_fila, 0);
		texto(r->x + ui_esc(10), fb, r->an - wd - ui_esc(20), ti, UI_TINTA, !oido);
		d[0] = 0;
		if (seg)
			tiempo(seg * 1000, d, sizeof d);
		if (rpx_pod_bajando(G.pod_sel, i, &oct))
			fmt(est, sizeof est, "%s  %s  bajando %u MB", fe, d, oct >> 20);
		else
			fmt(est, sizeof est, "%s  %s%s%s", fe, d, baj ? "  bajado" : "", oido ? "  escuchado" : "  nuevo");
		texto(r->x + r->an - wd, fb, wd - UI_DESP - ui_esc(6), est, oido && i != G.sel[S_PODCAST] ? UI_TINTA_GRIS : UI_TINTA, 0);
	}
	lz_sin_recorte(&G.l);
	barra_desp(&G.r_lista, ne, caben, G.primera[S_PODCAST]);
}

static void pinta_video(void)
{
	int y = cabecera("Vídeo", b_video, NB(b_video)), an, al, ve;
	int x = G.x_main + ui_esc(16), w = G.an_main - ui_esc(32), h = G.y_trans - y - ui_esc(12);
	const u32 *px = rpx_video_cuadro(&an, &al, &ve);

	lz_rect(&G.l, x, y, w, h, 0x000000);
	G.r_lista = (rect){ x, y, w, h };
	if (px) {
		int dw = w, dh = (int)((long)w * al / an);

		if (dh > h) {
			dh = h;
			dw = (int)((long)h * an / al);
		}
		lz_imagen(&G.l, px, an, al, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, 0);
	} else {
		const char *t = "Abra un vídeo MPEG-1 (.mpg, .mpeg): «Abrir un vídeo», arriba.";

		lz_ui(&G.l, x + (w - lz_ui_ancho(t)) / 2, y + h / 2, t, 0xFFFFFF);
	}
}

static void pinta(void)
{
	coloca();
	if (G.car_version != -1) {
		u32 n;
		int ver;
		const u8 *d = rpx_caratula(&n, &ver);

		if (ver != G.car_version) {
			free(G.car);
			G.car_lado = ui_esc(380);
			G.car = d ? car_lee(d, n, G.car_lado) : NULL;
			G.car_version = ver;
		}
	}
	pinta_barra_arriba();
	pinta_nav();
	switch (G.sec) {
	case S_SONANDO: pinta_sonando(); break;
	case S_LISTA: pinta_lista(); break;
	case S_BIBLIO: pinta_biblio(); break;
	case S_RADIO: pinta_radio(); break;
	case S_PODCAST: pinta_podcast(); break;
	case S_VIDEO: pinta_video(); break;
	}
	pinta_trans();
	pinta_estado();
	if (G.cuadro)
		ui_cuadro_pinta(&G.l, G.cuadro);
	so_mapa(G.v, 0, 0, G.l.an, G.l.al, G.l.p, G.l.paso);
	G.sucio = 0;
	G.t_pintado = so_tics();
}

/* ---- los cuadros de diálogo ---- */
enum { DLG_NADA, DLG_ABRIR, DLG_CARPETA, DLG_GUARDAR, DLG_EMISORA, DLG_SUSCRIBE, DLG_VIDEO, DLG_BIB, DLG_ACERCA };
static ui_control CC[16];
static ui_cuadro Q;
static char carpeta_dlg[1024];
static char *opciones_dlg;
static char **nombres_dlg;
static int n_nombres;

static void cuadro_abre(const char *titulo, int an, int al, int dlg)
{
	int i;

	Q.titulo = titulo;
	Q.an = an;
	Q.al = al;
	Q.c = CC;
	Q.cerrado = -9999;
	Q.pulsado = -1;
	Q.menu_de = -1;
	Q.arrastra = -1;
	Q.foco = 0;
	for (i = 0; i < Q.n; i++)
		if (!CC[i].apagado && CC[i].tipo != UC_ROTULO && CC[i].tipo != UC_TEXTO) {
			Q.foco = i;
			break;
		}
	if (CC[Q.foco].tipo == UC_CAMPO)
		CC[Q.foco].cursor = CC[Q.foco].ancla = (int)utf8_cuenta(CC[Q.foco].valor, largo(CC[Q.foco].valor));
	G.cuadro = &Q;
	G.dlg = dlg;
	G.sucio = 1;
	dice("reproduc: cuadro «%s»", titulo);
}

static ui_control *control(int tipo, int id, int x, int y, int an, const char *rot)
{
	ui_control *c = &CC[Q.n++];

	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = rot;
	return c;
}

/* ¿es de los que se abren en esta caja? */
static int vale_en(int dlg, const char *n)
{
	if (dlg == DLG_VIDEO)
		return rpx_es_video(n);
	if (dlg == DLG_CARPETA || dlg == DLG_BIB)
		return 0;
	return rpx_es_sonido(n) || rpx_es_video(n);
}

static int compara_nombres(const void *a, const void *b)
{
	const char *x = *(char *const *)a, *y = *(char *const *)b;
	int cx = x[largo(x) - 1] == '/', cy = y[largo(y) - 1] == '/';

	if (cx != cy)
		return cy - cx;
	return iguales_sin_caja(x, y) ? 0 : strcasecmp(x, y);
}

static void lee_carpeta_dlg(int dlg)
{
	void *c = so_abre_carpeta(carpeta_dlg);
	so_entrada e;
	u32 tam = 0;
	int i;

	for (i = 0; i < n_nombres; i++)
		free(nombres_dlg[i]);
	n_nombres = 0;
	free(opciones_dlg);
	opciones_dlg = NULL;
	if (c) {
		while (so_lee_carpeta(c, &e)) {
			char t[300];
			char **nn;

			if (e.nombre[0] == '.' || strchr(e.nombre, '|'))
				continue;
			if (!e.carpeta && !vale_en(dlg, e.nombre))
				continue;
			fmt(t, sizeof t, "%s%s", e.nombre, e.carpeta ? "/" : "");
			nn = realloc(nombres_dlg, (size_t)(n_nombres + 1) * sizeof *nn);
			if (!nn)
				break;
			nombres_dlg = nn;
			nombres_dlg[n_nombres++] = duplica(t);
			tam += largo(t) + 1;
		}
		so_cierra_carpeta(c);
	}
	qsort(nombres_dlg, (size_t)n_nombres, sizeof *nombres_dlg, compara_nombres);
	opciones_dlg = malloc(tam + 2);
	if (opciones_dlg) {
		opciones_dlg[0] = 0;
		for (i = 0; i < n_nombres; i++) {
			if (i)
				strcat(opciones_dlg, "|");
			strcat(opciones_dlg, nombres_dlg[i]);
		}
	}
}

static void dlg_archivo(int dlg)
{
	static const char *const titulos[] = { "", "Abrir canciones, listas o un vídeo", "Añadir una carpeta", "", "", "", "Abrir un vídeo", "La carpeta de la música" };
	int an = ui_esc(560), U = lz_ui_alto(), H = ui_alto_control(), y = ui_esc(14), alto_lista = ui_esc(300);
	ui_control *c;

	if (!carpeta_dlg[0]) {
		const char *h = getenv("HOME");

		copia(carpeta_dlg, h && h[0] ? h : "/", sizeof carpeta_dlg);
	}
	lee_carpeta_dlg(dlg);
	memset(CC, 0, sizeof CC);
	Q.n = 0;
	control(UC_ROTULO, 1, ui_esc(16), y, an - ui_esc(32), carpeta_dlg);
	y += U + ui_esc(8);
	c = control(UC_LISTA, 2, ui_esc(16), y, an - ui_esc(32), NULL);
	c->al = alto_lista;
	c->opciones = opciones_dlg ? opciones_dlg : "";
	c->elegida = n_nombres ? 0 : -1;
	y += alto_lista + ui_esc(12);
	c = control(UC_BOTON, 10, ui_esc(16), y, ui_esc(110), dlg == DLG_CARPETA || dlg == DLG_BIB ? "&Entrar" : "&Abrir");
	c->principal = 1;
	control(UC_BOTON, 11, ui_esc(136), y, ui_esc(100), "&Subir");
	if (dlg != DLG_VIDEO)
		control(UC_BOTON, 12, ui_esc(246), y, ui_esc(170), dlg == DLG_BIB ? "&Usar esta carpeta" : "&Toda la carpeta");
	c = control(UC_BOTON, 13, an - ui_esc(126), y, ui_esc(110), "Cancelar");
	c->cancela = 1;
	cuadro_abre(titulos[dlg], an, y + H + ui_esc(14), dlg);
	Q.foco = 1;
}

static void dlg_campos(int dlg, const char *titulo, const char *r1, const char *r2, const char *v2)
{
	int an = ui_esc(520), U = lz_ui_alto(), H = ui_alto_control(), y = ui_esc(14);
	ui_control *c;

	memset(CC, 0, sizeof CC);
	Q.n = 0;
	if (r1) {
		control(UC_ROTULO, 1, ui_esc(16), y, an - ui_esc(32), r1);
		y += U + ui_esc(4);
		control(UC_CAMPO, 2, ui_esc(16), y, an - ui_esc(32), NULL);
		y += H + ui_esc(10);
	}
	control(UC_ROTULO, 3, ui_esc(16), y, an - ui_esc(32), r2);
	y += U + ui_esc(4);
	c = control(UC_CAMPO, 4, ui_esc(16), y, an - ui_esc(32), NULL);
	copia(c->valor, v2 ? v2 : "", sizeof c->valor);
	y += H + ui_esc(16);
	c = control(UC_BOTON, 10, an - ui_esc(252), y, ui_esc(110), "&Aceptar");
	c->principal = 1;
	c = control(UC_BOTON, 13, an - ui_esc(126), y, ui_esc(110), "Cancelar");
	c->cancela = 1;
	cuadro_abre(titulo, an, y + H + ui_esc(14), dlg);
}

/* [h64-acerca-de] «Acerca del Reproductor»: un cuadro con «Aceptar» (antes,
 * solo el aviso de abajo), con la línea de los derechos de todos */
static void dlg_acerca(void)
{
	static char t[700];
	int an = ui_esc(600), y = ui_esc(16), n = 1;
	const char *p;
	ui_control *c;

	h64_acerca_texto(t, sizeof t, "Reproductor",
			 "Música (MP3, OGG, FLAC, WAV y módulos), la radio, los podcasts,\n"
			 "los CD de música y el vídeo MPEG-1.", NULL);
	for (p = t; *p; p++)
		n += *p == '\n';
	memset(CC, 0, sizeof CC);
	Q.n = 0;
	c = control(UC_TEXTO, 1, ui_esc(16), y, an - ui_esc(32), t);
	c->al = n * lz_ui_alto();
	y += c->al + ui_esc(16);
	c = control(UC_BOTON, 13, an - ui_esc(126), y, ui_esc(110), "&Aceptar");
	c->principal = 1;
	c->cancela = 1;
	cuadro_abre("Acerca del Reproductor", an, y + ui_alto_control() + ui_esc(14), DLG_ACERCA);
	dice("reproduc: %s", H64_COPYRIGHT);
}

static void abre_ruta(const char *r)
{
	int n;

	if (rpx_es_video(r)) {
		if (rpx_video_abre(r) == 0) {
			G.sec = S_VIDEO;
			dice("reproduc: vídeo: %s", sin_carpeta(r));
		} else
			aviso("%s", rpx_error());
		return;
	}
	n = rpx_anade(r);
	if (n <= 0) {
		aviso("No se puede abrir «%s»", sin_carpeta(r));
		return;
	}
	aviso("%d añadidas a la lista", n);
	dice("reproduc: añadidas %d (%s)", n, sin_carpeta(r));
	if (rpx_estado() == RPX_PARADO) {
		rpx_toca(rpx_n() - n);
		G.sel[S_LISTA] = rpx_n() - n;
	}
}

static void sube_carpeta(void)
{
	int n = (int)largo(carpeta_dlg);

	while (n > 1 && carpeta_dlg[n - 1] == '/')
		carpeta_dlg[--n] = 0;
	while (n > 1 && carpeta_dlg[n - 1] != '/')
		carpeta_dlg[--n] = 0;
	if (n > 1)
		carpeta_dlg[--n] = 0;
}

static void cuadro_cerrado(void)
{
	int id = Q.cerrado, dlg = G.dlg;
	ui_control *c;

	G.cuadro = NULL;
	G.dlg = DLG_NADA;
	G.sucio = 1;
	if (id == 13 || id < 0)
		return;
	switch (dlg) {
	case DLG_ABRIR: case DLG_CARPETA: case DLG_VIDEO: case DLG_BIB: {
		int k = ui_control_id(&Q, 2)->elegida;
		char r[1400];

		if (id == 11) {
			sube_carpeta();
			dlg_archivo(dlg);
			return;
		}
		if (id == 12) {
			if (dlg == DLG_BIB) {
				rpx_bib_mira(carpeta_dlg);
				aviso("La música, en %s", carpeta_dlg);
			} else
				abre_ruta(carpeta_dlg);
			return;
		}
		if (k < 0 || k >= n_nombres)
			return;
		fmt(r, sizeof r, "%s%s%s", carpeta_dlg, carpeta_dlg[largo(carpeta_dlg) - 1] == '/' ? "" : "/", nombres_dlg[k]);
		if (r[largo(r) - 1] == '/') {
			r[largo(r) - 1] = 0;
			copia(carpeta_dlg, r, sizeof carpeta_dlg);
			dlg_archivo(dlg);
			return;
		}
		abre_ruta(r);
		return;
	}
	case DLG_GUARDAR:
		c = ui_control_id(&Q, 4);
		if (c->valor[0]) {
			char r[1400];

			if (c->valor[0] == '/')
				copia(r, c->valor, sizeof r);
			else
				fmt(r, sizeof r, "%s/%s", getenv("HOME") ? getenv("HOME") : "/tmp", c->valor);
			if (!busca(sin_carpeta(r), "."))
				anade(r, ".m3u", sizeof r);
			if (rpx_guarda_lista(r) == 0)
				aviso("Lista guardada en %s", r);
			else
				aviso("No se ha podido guardar %s", r);
		}
		return;
	case DLG_EMISORA: {
		const char *no = ui_control_id(&Q, 2)->valor, *u = ui_control_id(&Q, 4)->valor;
		int i = rpx_radio_anade(no, u);

		if (i < 0)
			aviso("La dirección tiene que empezar por http:// o https://");
		else {
			G.sel[S_RADIO] = i;
			aviso("Emisora añadida: %s", no[0] ? no : u);
		}
		return;
	}
	case DLG_SUSCRIBE: {
		int i = rpx_pod_suscribe(ui_control_id(&Q, 4)->valor);

		if (i < 0)
			aviso("La dirección del RSS tiene que empezar por http:// o https://");
		else {
			G.pod_sel = i;
			aviso("Suscrito: bajando el RSS…");
		}
		return;
	}
	}
}

/* ---- las órdenes ---- */
static void cambia_tema(void)
{
	hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO);
	cache_vacia();
	G.sucio = 1;
	dice("reproduc: tema %s, letra %d", ui_t->nombre, hoy_letra_actual());
}

static void abre_menu_mas(void)
{
	ui_boton *b = ui_boton_id(barra_der, NB(barra_der), B_MAS);
	char t[300];
	char lec[8];

	fmt(t, sizeof t, "Ecualizador: %s…|-|Letra más grande|Letra más pequeña|%s|-|CD de música%s|-|Acerca del Reproductor|Salir",
	    rpx_eq_nombre(rpx_eq_de()), ui_t->oscuro ? "Aspecto claro" : "Aspecto oscuro", rpx_cd_lectores(lec, sizeof lec) ? "" : " (no hay lectores)");
	so_menu(G.v, b->x, b->y + b->al, t, rpx_cd_lectores(lec, sizeof lec) ? 0 : 1u << 6, 0x7001);
}

static void abre_menu_eq(void)
{
	char t[1200] = "Apagado";
	int i;

	for (i = 0; i < rpx_eq_n(); i++) {
		anade(t, "|", sizeof t);
		anade(t, rpx_eq_nombre(i), sizeof t);
	}
	so_menu(G.v, G.l.an - ui_esc(260), G.y_cuerpo, t, 0, 0x7002);
}

static void ayuda(void)
{
	aviso("Espacio: tocar o pausa · N y P: siguiente y anterior · flechas: 5 s · + y -: volumen · Ctrl+O: abrir · Tab: otra sección");
}

static void orden(int id)
{
	dice("reproduc: orden %d", id);
	switch (id) {
	case B_ABRIR: case B_L_ANADIR: dlg_archivo(DLG_ABRIR); break;
	case B_CARPETA: case B_L_CARPETA: dlg_archivo(DLG_CARPETA); break;
	case B_GUARDAR: case B_L_GUARDAR: dlg_campos(DLG_GUARDAR, "Guardar la lista", NULL, "El nombre (en su carpeta; .m3u o .pls):", "Mi lista.m3u"); break;
	case B_TEMA: cambia_tema(); break;
	case B_MAS: abre_menu_mas(); break;
	case B_AYUDA: ayuda(); break;
	case B_L_VACIAR: rpx_vacia(); aviso("Lista vacía"); break;
	case B_L_QUITAR: rpx_quita(G.sel[S_LISTA]); break;
	case B_B_CAMBIA: copia(carpeta_dlg, rpx_bib_carpeta(), sizeof carpeta_dlg); dlg_archivo(DLG_BIB); break;
	case B_B_OTRA_VEZ: rpx_bib_mira(rpx_bib_carpeta()); break;
	case B_R_TOCAR: rpx_radio_toca(G.sel[S_RADIO]); dice("reproduc: radio: emisora %d", G.sel[S_RADIO]); break;
	case B_R_ANADIR: dlg_campos(DLG_EMISORA, "Añadir una emisora", "El nombre:", "La dirección (http:// o https://; también .pls o .m3u):", ""); break;
	case B_R_QUITAR: rpx_radio_quita(G.sel[S_RADIO]); break;
	case B_P_SUSCRIBE: dlg_campos(DLG_SUSCRIBE, "Suscribirse a un podcast", NULL, "La dirección de su RSS (http:// o https://):", ""); break;
	case B_P_ACTUALIZA: rpx_pod_actualiza(-1); aviso("Bajando los RSS…"); break;
	case B_P_QUITA: rpx_pod_quita(G.pod_sel); break;
	case B_P_ESCUCHA:
		if (rpx_pod_escucha(G.pod_sel, G.sel[S_PODCAST]) == 0)
			dice("reproduc: podcast: escucha %d de %d", G.sel[S_PODCAST], G.pod_sel);
		break;
	case B_P_BAJA:
		if (rpx_pod_descarga(G.pod_sel, G.sel[S_PODCAST]) == 0)
			aviso("Bajando el episodio…");
		break;
	case B_P_MARCA: {
		int o = 0;

		rpx_pod_episodio(G.pod_sel, G.sel[S_PODCAST], NULL, 0, NULL, 0, NULL, &o, NULL);
		rpx_pod_marca(G.pod_sel, G.sel[S_PODCAST], !o);
		break;
	}
	case B_V_ABRIR: dlg_archivo(DLG_VIDEO); break;
	case B_ALEATORIO: rpx_aleatorio(!rpx_aleatorio_de()); aviso(rpx_aleatorio_de() ? "Aleatorio" : "En orden"); break;
	case B_REPETIR: rpx_repetir((rpx_repetir_de() + 1) % 3); break;
	case 1001: rpx_anterior(); break;
	case 1002: rpx_pausa(); break;
	case 1003: rpx_para(); break;
	case 1004: rpx_siguiente(); break;
	}
	G.sucio = 1;
}

static void menu_elegido(const so_suceso *s)
{
	if (s->etiqueta == 0x7001) {
		switch (s->opcion) {
		case 0: abre_menu_eq(); break;
		case 2: hoy_pon_letra(hoy_letra_actual() + 2 > 26 ? 26 : hoy_letra_actual() + 2); break;
		case 3: hoy_pon_letra(hoy_letra_actual() - 2 < 12 ? 12 : hoy_letra_actual() - 2); break;
		case 4: cambia_tema(); break;
		case 6: {
			char lec[8];

			if (rpx_cd_lectores(lec, sizeof lec) && rpx_cd_anade(lec[0]) > 0)
				aviso("El CD de música, a la lista");
			else
				aviso("%s", rpx_error()[0] ? rpx_error() : "No hay un CD de música");
			break;
		}
		case 8: dlg_acerca(); break;
		case 9: G.sale = 1; break;
		}
	} else if (s->etiqueta == 0x7002 && s->opcion >= 0) {
		rpx_eq_pon(s->opcion - 1);
		aviso("Ecualizador: %s", rpx_eq_nombre(rpx_eq_de()));
	}
	G.sucio = 1;
}

/* ---- el ratón ---- */
static int boton_en(int x, int y)
{
	ui_boton *listas[] = { barra, barra_der, b_modos, NULL };
	int nl[] = { NB(barra), NB(barra_der), NB(b_modos) }, k, i, fl;

	for (k = 0; listas[k]; k++) {
		i = ui_boton_en(listas[k], nl[k], x, y, &fl);
		if (i >= 0 && listas[k][i].tipo != UB_SEPARA && !(listas[k] == b_modos && listas[k][i].x < 0))
			return listas[k][i].id;
	}
	{
		ui_boton *b = NULL;
		int n = 0;

		switch (G.sec) {
		case S_LISTA: b = b_lista; n = NB(b_lista); break;
		case S_BIBLIO: b = b_bib; n = NB(b_bib); break;
		case S_RADIO: b = b_radio; n = NB(b_radio); break;
		case S_PODCAST: b = b_pod; n = NB(b_pod); break;
		case S_VIDEO: b = b_video; n = NB(b_video); break;
		}
		if (b) {
			i = ui_boton_en(b, n, x, y, &fl);
			if (i >= 0 && b[i].tipo != UB_SEPARA)
				return b[i].id;
		}
	}
	if (dentro(&G.r_ant, x, y)) return 1001;
	if (dentro(&G.r_toca, x, y)) return 1002;
	if (dentro(&G.r_parar, x, y)) return 1003;
	if (dentro(&G.r_sig, x, y)) return 1004;
	return 0;
}

static int sec_en(int x, int y)
{
	int i, yy = G.y_cuerpo + ui_esc(10), h = G.fila + ui_esc(6);

	if (x >= G.an_nav || y < G.y_cuerpo || y >= G.y_trans)
		return -1;
	for (i = 0; i < S_N; i++, yy += h + ui_esc(2))
		if (y >= yy && y < yy + h)
			return i;
	return -1;
}

/* la fila (o el disco) en (x, y) de la sección; -1 ninguna */
static int fila_en(int x, int y)
{
	if (G.sec == S_BIBLIO) {
		int alto_t = G.tesela + 2 * lz_ui_alto() + ui_esc(16), gap = ui_esc(18), c, f, i;

		if (!dentro(&G.r_rejilla, x, y) || x >= G.r_rejilla.x + G.r_rejilla.an - UI_DESP)
			return -1;
		c = (x - G.r_rejilla.x) / (G.tesela + gap);
		f = (y - G.r_rejilla.y) / alto_t + G.primera[S_BIBLIO];
		if (c >= G.por_fila)
			return -1;
		i = f * G.por_fila + c;
		return i < rpx_bib_n() ? i : -1;
	}
	if (G.sec == S_LISTA || G.sec == S_RADIO || G.sec == S_PODCAST) {
		int i, n = G.sec == S_LISTA ? rpx_n() : G.sec == S_RADIO ? rpx_radio_n() : rpx_pod_episodios(G.pod_sel);

		if (!dentro(&G.r_lista, x, y) || x >= G.r_lista.x + G.r_lista.an - UI_DESP)
			return -1;
		i = (y - G.r_lista.y) / G.fila + G.primera[G.sec];
		return i < n ? i : -1;
	}
	return -1;
}

static void toca_fila(int i)
{
	switch (G.sec) {
	case S_LISTA: rpx_toca(i); break;
	case S_RADIO: rpx_radio_toca(i); dice("reproduc: radio: emisora %d", i); break;
	case S_PODCAST: G.sel[S_PODCAST] = i; orden(B_P_ESCUCHA); break;
	case S_BIBLIO: rpx_bib_toca(i, 0); dice("reproduc: biblioteca: toca el disco %d", i); break;
	}
}

static void baja(const so_suceso *s)
{
	int id, k;

	G.pulsado = 0;
	if (s->botones & SO_BOTON_DER) {
		k = fila_en(s->x, s->y);
		if (G.sec == S_BIBLIO && k >= 0) {
			G.sel[S_BIBLIO] = k;
			so_menu(G.v, s->x, s->y, "Tocar el disco|Añadirlo a la lista", 0, 0x7003);
		}
		return;
	}
	if ((k = sec_en(s->x, s->y)) >= 0) {
		G.sec = k;
		G.encima_fila = -1;
		dice("reproduc: sección %s", secciones[k]);
		G.sucio = 1;
		return;
	}
	if ((id = boton_en(s->x, s->y)) != 0) {
		G.pulsado = id;
		G.sucio = 1;
		return;
	}
	if (dentro(&G.r_pos, s->x, s->y) && rpx_total_ms()) {
		G.arrastra = 1;
		rpx_busca_ms((u32)((u64)rpx_total_ms() * (u32)(s->x - G.r_pos.x) / (u32)G.r_pos.an));
		G.sucio = 1;
		return;
	}
	if (dentro(&G.r_vol, s->x, s->y)) {
		G.arrastra = 2;
		rpx_volumen((s->x - G.r_vol.x) * 100 / G.r_vol.an);
		G.sucio = 1;
		return;
	}
	if (G.desp.total > G.desp.visto && (k = ui_desp_en(&G.desp, s->x, s->y)) != 0) {
		i32 *p = G.sec == S_BIBLIO ? &G.primera[S_BIBLIO] : &G.primera[G.sec];

		if (k == 5) {
			G.arrastra = 3;
			G.desp_pos0 = *p;
			G.desp_de = G.desp.al > G.desp.an ? s->y : s->x;
		} else
			*p += k == 1 ? -1 : k == 2 ? 1 : k == 3 ? -G.desp.visto : G.desp.visto;
		G.sucio = 1;
		return;
	}
	if (G.sec == S_PODCAST && dentro(&G.r_lista2, s->x, s->y)) {
		k = (s->y - G.r_lista2.y) / (2 * G.fila);
		if (k < rpx_pod_n()) {
			G.pod_sel = k;
			G.sel[S_PODCAST] = 0;
			G.primera[S_PODCAST] = 0;
		}
		G.sucio = 1;
		return;
	}
	if (G.sec == S_VIDEO && dentro(&G.r_lista, s->x, s->y) && rpx_video_hay()) {
		rpx_pausa();
		G.sucio = 1;
		return;
	}
	k = fila_en(s->x, s->y);
	if (k >= 0) {
		G.sel[G.sec] = k;
		if (s->veces >= 2)
			toca_fila(k);
		G.sucio = 1;
	}
}

static void sube(const so_suceso *s)
{
	int id = G.pulsado;

	G.arrastra = 0;
	G.pulsado = 0;
	if (id && boton_en(s->x, s->y) == id)
		orden(id);
	G.sucio = 1;
}

static void mueve(const so_suceso *s)
{
	int e = boton_en(s->x, s->y), sec = sec_en(s->x, s->y), f = fila_en(s->x, s->y);

	if (G.arrastra == 1 && rpx_total_ms()) {
		int x = s->x < G.r_pos.x ? G.r_pos.x : s->x > G.r_pos.x + G.r_pos.an ? G.r_pos.x + G.r_pos.an : s->x;

		rpx_busca_ms((u32)((u64)rpx_total_ms() * (u32)(x - G.r_pos.x) / (u32)G.r_pos.an));
		G.sucio = 1;
	} else if (G.arrastra == 2) {
		int v = (s->x - G.r_vol.x) * 100 / G.r_vol.an;

		rpx_volumen(v < 0 ? 0 : v > 100 ? 100 : v);
		G.sucio = 1;
	} else if (G.arrastra == 3) {
		i32 *p = &G.primera[G.sec];

		*p = ui_desp_arrastra(&G.desp, G.desp_pos0, G.desp_de, G.desp.al > G.desp.an ? s->y : s->x);
		G.sucio = 1;
	}
	if (e != G.encima || sec != G.encima_sec || f != G.encima_fila) {
		G.encima = e;
		G.encima_sec = sec;
		G.encima_fila = f;
		G.sucio = 1;
	}
}

static void rueda(const so_suceso *s)
{
	if (dentro(&G.r_vol, s->x, s->y) || (s->y >= G.y_trans && s->x > G.l.an * 2 / 3)) {
		rpx_volumen(rpx_volumen_de() + 5 * s->pasos);
	} else if (s->y >= G.y_trans) {
		u32 p = rpx_pos_ms();

		rpx_busca_ms(s->pasos > 0 ? p + 5000 : p > 5000 ? p - 5000 : 0);
	} else
		G.primera[G.sec] -= s->pasos * (G.sec == S_BIBLIO ? 1 : 3);
	G.sucio = 1;
}

static void tecla(const so_suceso *s)
{
	u32 k = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0, mayus = (s->mods & SO_CON_MAYUS) != 0, n;
	int *sel = &G.sel[G.sec];

	if (ctrl && k == 15) {			/* Ctrl+O */
		orden(B_ABRIR);
		return;
	}
	if (ctrl && k == 19) {			/* Ctrl+S */
		orden(B_GUARDAR);
		return;
	}
	if (ctrl && k == 17) {			/* Ctrl+Q */
		G.sale = 1;
		return;
	}
	n = G.sec == S_LISTA ? rpx_n() : G.sec == S_RADIO ? rpx_radio_n() : G.sec == S_PODCAST ? rpx_pod_episodios(G.pod_sel) : G.sec == S_BIBLIO ? rpx_bib_n() : 0;
	switch (k) {
	case ' ': rpx_pausa(); break;
	case 'n': case 'N': rpx_siguiente(); break;
	case 'p': case 'P': rpx_anterior(); break;
	case 's': case 'S': rpx_para(); break;
	case '+': rpx_volumen(rpx_volumen_de() + 5); break;
	case '-': rpx_volumen(rpx_volumen_de() - 5); break;
	case SO_TAB: G.sec = (G.sec + 1) % S_N; dice("reproduc: sección %s", secciones[G.sec]); break;
	case SO_T_MAYUS_TAB: G.sec = (G.sec + S_N - 1) % S_N; break;
	case SO_T_F1: ayuda(); break;
	case SO_T_IZQUIERDA: case SO_T_DERECHA: {
		u32 p = rpx_pos_ms(), d = mayus ? 30000 : 5000;

		rpx_busca_ms(k == SO_T_DERECHA ? p + d : p > d ? p - d : 0);
		break;
	}
	case SO_T_ARRIBA: if (*sel > 0) (*sel) -= G.sec == S_BIBLIO ? G.por_fila : 1; break;
	case SO_T_ABAJO: if (*sel < n - 1) (*sel) += G.sec == S_BIBLIO ? G.por_fila : 1; break;
	case SO_T_INICIO: *sel = 0; break;
	case SO_T_FIN: *sel = n - 1; break;
	case SO_INTRO: if (*sel >= 0 && *sel < n) toca_fila(*sel); break;
	case SO_T_SUPR: if (G.sec == S_LISTA) rpx_quita(*sel); else if (G.sec == S_RADIO) rpx_radio_quita(*sel); break;
	case SO_ESC: if (G.sec == S_VIDEO) G.sec = S_SONANDO; break;
	}
	if (*sel >= n)
		*sel = n - 1;
	if (*sel < 0 && n)
		*sel = 0;
	/* lo elegido, a la vista */
	if (G.sec != S_BIBLIO && G.sec != S_SONANDO && G.sec != S_VIDEO && G.fila) {
		int caben = G.r_lista.al / G.fila;

		if (*sel < G.primera[G.sec])
			G.primera[G.sec] = *sel;
		if (caben > 0 && *sel >= G.primera[G.sec] + caben)
			G.primera[G.sec] = *sel - caben + 1;
	}
	G.sucio = 1;
}

static void suceso(const so_suceso *s)
{
	if (G.cuadro) {
		if (s->clase == SO_TAMANO)
			goto tamano;
		if (s->clase == SO_CERRAR) {
			G.cuadro = NULL;
			G.sucio = 1;
			return;
		}
		if (ui_cuadro_suceso(G.cuadro, G.v, s))
			G.sucio = 1;
		if (G.cuadro && G.cuadro->cerrado != -9999)
			cuadro_cerrado();
		return;
	}
	switch (s->clase) {
	case SO_TECLA: tecla(s); break;
	case SO_BAJA: baja(s); break;
	case SO_SUBE: sube(s); break;
	case SO_MUEVE: mueve(s); break;
	case SO_RUEDA: rueda(s); break;
	case SO_SALE: G.encima = 0; G.encima_sec = G.encima_fila = -1; G.sucio = 1; break;
	case SO_MENU:
		if (s->etiqueta == 0x7003) {
			if (s->opcion == 0 || s->opcion == 1)
				rpx_bib_toca(G.sel[S_BIBLIO], s->opcion);
			G.sucio = 1;
		} else
			menu_elegido(s);
		break;
	case SO_CERRAR: G.sale = 1; break;
	case SO_FOCO: G.sucio = 1; break;
	case SO_TAMANO:
	tamano:
		if (s->x >= 320 && s->y >= 240 && (s->x != G.l.an || s->y != G.l.al)) {
			lz_suelta(&G.l);
			if (!lz_nuevo(&G.l, s->x, s->y))
				lz_nuevo(&G.l, 640, 480);
			G.dicho = 0;
		}
		G.sucio = 1;
		break;
	}
}

/* ---- lo que dice de lo que suena (las pruebas) y el título de la ventana ---- */
static void mira_cambios(void)
{
	rpx_info in;
	int st = rpx_estado();
	char t[300];

	rpx_info_de(&in);
	fmt(t, sizeof t, "%s|%s", in.titulo, in.formato);
	if (st != G.ultimo_estado || in.fuente != G.ultima_fuente || strcmp(t, G.ultimo_titulo)) {
		char ti[200];

		if (st == RPX_PARADO)
			dice("reproduc: parado");
		else
			dice("reproduc: %s «%s» (%s)%s", in.fuente == RPX_F_RADIO ? "radio" : in.fuente == RPX_F_PODCAST ? "podcast" : in.fuente == RPX_F_VIDEO ? "vídeo" : "suena",
			     in.titulo, in.formato, st == RPX_PAUSA ? " en pausa" : "");
		if (st != RPX_PARADO && in.titulo[0])
			fmt(ti, sizeof ti, "%s — Reproductor", in.titulo);
		else
			copia(ti, "Reproductor", sizeof ti);
		so_titulo(G.v, ti);
		G.ultimo_estado = st;
		G.ultima_fuente = in.fuente;
		copia(G.ultimo_titulo, t, sizeof G.ultimo_titulo);
		G.sucio = 1;
	}
}

/* ---- el principio ---- */
static const char *arg(const char *s, char *d, u32 cabe)
{
	u32 k = 0;

	while (*s == ' ')
		s++;
	if (*s == '"') {
		s++;
		while (*s && *s != '"') {
			if (k + 1 < cabe)
				d[k++] = *s;
			s++;
		}
		if (*s == '"')
			s++;
	} else
		while (*s && *s != ' ') {
			if (k + 1 < cabe)
				d[k++] = *s;
			s++;
		}
	d[k] = 0;
	return s;
}

int ofi_principal(const char *args)
{
	char a[1024];
	const char *p = args;
	int an, al, con_archivos = 0, primero = 1;
	so_suceso s;
	u32 ult_dicho = 0;

	memset(&G, 0, sizeof G);
	G.encima_fila = G.encima_sec = -1;
	G.car_version = -2;
	G.pod_sel = 0;
	/* --contraste: los pares de colores que usa la ventana, medidos (WCAG) en
	 * el claro y el oscuro: texto 4,5:1; lo que se pulsa y los bordes 3:1 */
	arg(args, a, sizeof a);
	if (iguales_sin_caja(a, "--contraste")) {
		static const int temas[2] = { TEMA_HOY_CLARO, TEMA_HOY_OSCURO };
		int k, mal = 0;

		for (k = 0; k < 2; k++) {
			struct { const char *que; u32 a, b; int min; } pares[] = {
				{ "texto sobre la sección", 0, 0, 450 }, { "texto gris sobre la sección", 0, 0, 450 },
				{ "texto sobre las barras", 0, 0, 450 }, { "texto gris sobre las barras", 0, 0, 450 },
				{ "texto sobre lo elegido", 0, 0, 450 }, { "texto sobre el ratón encima", 0, 0, 450 },
				{ "texto de lo elegido (sin gris) sobre lo elegido", 0, 0, 450 },
				{ "el triángulo de tocar sobre el acento", 0, 0, 300 }, { "el acento sobre la sección", 0, 0, 300 },
				{ "el acento sobre las barras", 0, 0, 300 }, { "el acento sobre lo elegido", 0, 0, 300 },
				{ "la barra de la posición sobre las barras", 0, 0, 300 }, { "texto gris sobre el ratón encima", 0, 0, 450 },
			};
			int i;

			ui_tema_pon(temas[k]);
			pares[0].a = UI_TINTA, pares[0].b = UI_BLANCO;
			pares[1].a = UI_TINTA_GRIS, pares[1].b = UI_BLANCO;
			pares[2].a = UI_TINTA, pares[2].b = UI_FONDO;
			pares[3].a = UI_TINTA_GRIS, pares[3].b = UI_FONDO;
			pares[4].a = UI_TINTA, pares[4].b = UI_PULSADO;
			pares[5].a = UI_TINTA, pares[5].b = UI_ENCIMA;
			pares[6].a = UI_TINTA, pares[6].b = UI_PULSADO;	/* (sobre lo elegido nunca va el gris) */
			pares[7].a = ui_t->sobre_acento, pares[7].b = UI_ACENTO;
			pares[8].a = UI_ACENTO, pares[8].b = UI_BLANCO;
			pares[9].a = UI_ACENTO, pares[9].b = UI_FONDO;
			pares[10].a = UI_ACENTO, pares[10].b = UI_PULSADO;
			pares[11].a = UI_RAYA_FUERTE, pares[11].b = UI_FONDO;
			pares[12].a = UI_TINTA_GRIS, pares[12].b = UI_ENCIMA;
			for (i = 0; i < (int)(sizeof pares / sizeof pares[0]); i++) {
				int c = ui_contraste(pares[i].a, pares[i].b);

				dice("reproduc: contraste %s: %s %d,%02d:1 (%s %d,%02d:1)", ui_t->nombre, pares[i].que, c / 100, c % 100,
				     c >= pares[i].min ? "bien, al menos" : "MAL, menos de", pares[i].min / 100, pares[i].min % 100);
				mal += c < pares[i].min;
			}
		}
		dice("reproduc: contraste: %d mal", mal);
		return mal != 0;
	}
	/* --oscuro y --claro (VENTANAS REPRODUC=--oscuro=archivo) */
	while (*(p = arg(p, a, sizeof a), a)) {
		if (iguales_sin_caja(a, "--oscuro") || iguales_sin_caja(a, "--claro")) {
			extern int setenv(const char *, const char *, int);

			setenv("OFI_TEMA", a + 2, 1);
		} else
			con_archivos = 1;
		if (!*p)
			break;
	}
	hoy_inicia("reproduc");
	if (rpx_inicia(!con_archivos)) {
		dice("reproduc: no hay memoria");
		return 1;
	}
	so_pantalla(&an, &al);
	G.v = so_ventana("Reproductor", an * 9 / 10, al * 9 / 10);
	if (!G.v || !lz_nuevo(&G.l, an * 9 / 10, al * 9 / 10)) {
		dice("reproduc: no se puede abrir la ventana");
		return 1;
	}
	so_maximiza(G.v);
	rpx_bib_mira(NULL);
	G.sec = S_SONANDO;
	for (p = args; *(p = arg(p, a, sizeof a), a); ) {
		if (a[0] != '-')
			abre_ruta(a);
		if (!*p)
			break;
	}
	if (rpx_n() && G.sec == S_SONANDO && rpx_estado() == RPX_PARADO)
		G.sec = S_LISTA;
	G.sucio = 1;
	while (!G.sale) {
		int vivo = rpx_estado() == RPX_SONANDO, espera = vivo ? 15 : rpx_bib_trabajando() ? 20 : 200;
		u32 ahora;

		if (so_lee_suceso_plazo(G.v, &s, (u32)espera)) {
			suceso(&s);
			while (!G.sale && so_lee_suceso(G.v, &s, 0))
				suceso(&s);
		}
		if (rpx_ciclo(10))
			G.sucio = 1;
		mira_cambios();
		ahora = so_tics();
		/* lo que se mueve (la posición, el espectro, el vídeo) a unos 15 por segundo; el vídeo, a su paso */
		if (rpx_estado() == RPX_SONANDO && ahora - G.t_pintado >= so_hz() / (G.sec == S_SONANDO ? 20 : 4))
			G.sucio = 1;
		{
			int vw, vh, ve;

			if (rpx_video_cuadro(&vw, &vh, &ve) && ve != G.vid_version && (G.sec == S_VIDEO || G.sec == S_SONANDO)) {
				G.vid_version = ve;
				G.sucio = 1;
			}
		}
		if (G.sucio) {
			pinta();
			if (primero) {
				dice("reproduc: lista (%dx%d)", G.l.an, G.l.al);
				dice("reproduc: tema %s, letra %d", ui_t->nombre, hoy_letra_actual());
				dice("reproduc: botones: tocar=%d,%d; anterior=%d,%d; siguiente=%d,%d; parar=%d,%d; posición=%d,%d,%d; volumen=%d,%d,%d",
				     G.r_toca.x + G.r_toca.an / 2, G.r_toca.y + G.r_toca.al / 2, G.r_ant.x + G.r_ant.an / 2, G.r_ant.y + G.r_ant.al / 2,
				     G.r_sig.x + G.r_sig.an / 2, G.r_sig.y + G.r_sig.al / 2, G.r_parar.x + G.r_parar.an / 2, G.r_parar.y + G.r_parar.al / 2,
				     G.r_pos.x, G.r_pos.y + G.r_pos.al / 2, G.r_pos.an, G.r_vol.x, G.r_vol.y + G.r_vol.al / 2, G.r_vol.an);
				primero = 0;
			}
		}
		if (ahora - ult_dicho > 5 * so_hz() && rpx_estado() == RPX_SONANDO) {
			int c, t, pe;

			rpx_video_mide(&c, &t, &pe);
			dice("reproduc: va por %u ms de %u; cola %d ms%s", rpx_pos_ms(), rpx_total_ms(), rpx_cola_ms(), "");
			if (rpx_video_hay())
				dice("reproduc: vídeo: %d cuadros, %d tarde, %d saltados", c, t, pe);
			ult_dicho = ahora;
		}
	}
	rpx_cierra();
	{
		int c, t, pe;

		rpx_video_mide(&c, &t, &pe);
		dice("reproduc: fin (%u tramas dadas; vídeo: %d cuadros, %d tarde, %d saltados)", (u32)rpx_tramas_dadas(), c, t, pe);
	}
	return 0;
}
