/* =============================================================================
 *  gestdesc/gestdesc.c - (GESTOR, 22/12/2026) GESTDESC.BIN, «Descargas»: el
 *  gestor de descargas por dirección web de Hispa-Pentium (docs/PENTIUM.md,
 *  «El gestor de descargas»). Carlos: «Necesitamos en Hispa-Pentium un
 *  gestor de descargas por dirección web. Algo parecido a JDownloader».
 *
 *  La ventana: pegar una o varias direcciones (una por línea, con su huella
 *  SHA-256 detrás si se quiere), como paquete con nombre si son varias, y
 *  la carpeta; la lista (nombre, tamaño, avance con su barra y el %,
 *  velocidad, lo que falta, el estado EN TEXTO y la carpeta); pausar,
 *  reanudar, cancelar, reintentar, quitar, abrir la carpeta, subir y bajar
 *  en la cola; cuántas a la vez (1 a 4) y el límite de velocidad; vigilar el
 *  portapapeles. La lista (cola.c) sobrevive a cerrar y a reiniciar. Quien
 *  baja es el motor común (DESCARGA.BIN). Nada de lo bajado se ejecuta.
 *
 *  GESTDESC /COLA dirección [carpeta]: lo que hace la orden DESCARGA de la
 *  consola (uordenes.cas): la deja en la lista (una .ENT, como el Navegador)
 *  y abre el gestor si no está abierto.
 *
 *  La ventana y la biblioteca de C son las de Comprimidos y el Mirador
 *  (../comprim/ui.c y base.c); sus textos, en la 437 del núcleo: los de aquí
 *  van en UTF-8 y se pasan al pintarlos.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * ============================================================================= */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "pentium.h"
#include "ui.h"
#include "cola.h"
#include "../hispac/letra_sistema.h"

#define SC_CERROJO 239
#define T_INSERT 0x152
#define MOD_CONTROL 2
#define ALTO_FILA 22
#define SIN_ELEGIR_I (-1)

/* los botones (y lo que tiene foco con el tabulador) */
enum {
	B_NADA = 0, B_ANADIR, B_PAUSAR, B_REANUDAR, B_CANCELAR, B_REINTENTAR, B_QUITAR, B_CARPETA, B_SUBIR, B_BAJAR,
	B_MENOS, B_MAS, B_LIMITE, B_VIGILA, B_OPCIONES, B_PP_SI, B_PP_NO, B_SC_ARRIBA, B_SC_ABAJO, B_ULTIMO
};
#define M_LIMITE 1
#define M_OPCIONES 2
#define M_FILA 3

static char carpeta_def[DSC_RUTA];	/* Mis documentos\Descargas (o C:\DESCARGA) */
static char carpeta_motor[DSC_RUTA];

/* ---- lo que da el gestor a cola.c ---- */
unsigned gd_tics(void) { return ui_tics(); }
unsigned gd_hz(void) { return ui_hz(); }
void gd_duerme(void) { sc(SC_DORMIR, 5, 0, 0); }
int gd_abre_leer(const char *ruta8)
{
	char r[DSC_RUTA + 8];
	uint32_t m;
	dsc_utf8_a_437(ruta8, r, sizeof r);
	m = sc(SC_ABRIR, (uint32_t)r, PARA_LEER, 0);
	return ES_ERROR(m) ? -1 : (int)m;
}
int gd_lee(int m, void *d, int n)
{
	uint32_t r = sc(SC_LEER, (uint32_t)m, (uint32_t)d, (uint32_t)n);
	return ES_ERROR(r) ? -1 : (int)r;
}
void gd_cierra_archivo(int m) { sc(SC_CERRAR, (uint32_t)m, 0, 0); }
/* Escudo, con la ruta entre comillas (puede llevar espacios) */
int gd_escudo_lanza(const char *ruta8)
{
	char p[40], a[DSC_RUTA + 24], r[DSC_RUTA + 8];
	uint32_t t;
	int k;
	for (k = 0; k < 2; k++) {
		snprintf(p, sizeof p, "%c:%s", hl_letra_sistema(), k ? "\\ESCUDO.BIN" : "\\HISPA\\ESCUDO.BIN");
		if (dsc_existe(p)) break;
	}
	if (k == 2) return -1;
	if (strchr(ruta8, '"')) return -2;
	dsc_utf8_a_437(ruta8, r, sizeof r);
	if ((int)strlen(r) + 14 >= (int)sizeof a) return -2;
	snprintf(a, sizeof a, "/DESCARGA \"%s\"", r);
	t = sc(SC_LANZAR, (uint32_t)p, (uint32_t)a, 0);
	if (ES_ERROR(t) || !t) return -2;
	return (int)t;
}
int gd_escudo_acabado(int tarea)
{
	uint32_t r = sc(SC_ESPERAR, (uint32_t)tarea, 1, 0);
	if (r == 0xFFFFFF00u) return -1;	/* (SIGUE) */
	return ES_ERROR(r) ? 2 : (int)(r & 0xFF);
}
void gd_serie(const char *t8)
{
	char t[DSC_URL + 600];
	int n = dsc_utf8_a_437(t8, t, (int)sizeof t - 3);
	t[n++] = '\r';
	t[n++] = '\n';
	t[n] = 0;
	ui_serie(t);
}

/* ---- los textos: de UTF-8 a la 437 para pintarlos ---- */
static const char *L(const char *t8)
{
	static char b[6][512];
	static int k;
	k = (k + 1) % 6;
	dsc_utf8_a_437(t8, b[k], sizeof b[k]);
	return b[k];
}
static void tx(int x, int y, const char *t8, int max, uint32_t c) { ui_texto(x, y, L(t8), max, c); }
static void txn(int x, int y, const char *t8, int max, uint32_t c) { ui_negrita(x, y, L(t8), max, c); }
/* lo último de un texto largo (una carpeta: «...\Descargas») */
static void tx_fin(int x, int y, const char *t8, int max, uint32_t c)
{
	const char *t = L(t8);
	int n = (int)strlen(t);
	char d[300];
	if (max < 4) return;
	if (n <= max) { ui_texto(x, y, t, max, c); return; }
	snprintf(d, sizeof d, "...%s", t + n - (max - 3));
	ui_texto(x, y, d, max, c);
}
static int pregunta(const char *tit, const char *t, const char *b1, const char *b2, const char *b3)
{
	char a[200], b[1200], c1[60], c2[60], c3[60];
	dsc_utf8_a_437(tit, a, sizeof a);
	dsc_utf8_a_437(t, b, sizeof b);
	if (b1) dsc_utf8_a_437(b1, c1, sizeof c1);
	if (b2) dsc_utf8_a_437(b2, c2, sizeof c2);
	if (b3) dsc_utf8_a_437(b3, c3, sizeof c3);
	return ui_pregunta(a, b, b1 ? c1 : NULL, b2 ? c2 : NULL, b3 ? c3 : NULL);
}

/* =============================================================================
 *  Las filas de la lista: un paquete (su cabecera) o una descarga
 * ============================================================================= */
typedef struct { int paq; int i; } fila;	/* paq > 0: la cabecera del paquete; si no, la descarga i */
static fila filas[GD_MAX + GD_PAQ];
static int n_filas, sel = -1, arriba_lista;	/* la elegida y la primera que se ve */
static int foco;				/* 0: la lista; si no, el botón */
static int pp_hay;				/* (el portapapeles: una dirección copiada) */
static char pp_url[DSC_URL], pp_todo[8192];
static uint32_t pp_firma;
static char aviso_txt[300];			/* lo de la barra de abajo, un rato */
static uint32_t aviso_t;

static void haz_filas(void)
{
	int i, p, k, sel_paq = 0, sel_i = -1;
	if (sel >= 0 && sel < n_filas) { sel_paq = filas[sel].paq; sel_i = filas[sel].paq ? -1 : filas[sel].i; }
	n_filas = 0;
	for (i = 0; i < gd_n; i++) {
		p = gd[i]->paq;
		if (p) {
			/* la cabecera, delante de la primera suya */
			if (i == 0 || gd[i - 1]->paq != p) { filas[n_filas].paq = p; filas[n_filas].i = i; n_filas++; }
			if (!gd_paq[p].abierto) continue;
		}
		filas[n_filas].paq = 0;
		filas[n_filas].i = i;
		n_filas++;
	}
	/* la elegida, la misma de antes si sigue */
	k = -1;
	for (i = 0; i < n_filas; i++) {
		if (sel_paq && filas[i].paq == sel_paq) k = i;
		if (!sel_paq && sel_i >= 0 && !filas[i].paq && filas[i].i == sel_i) k = i;
	}
	if (k >= 0) sel = k;
	if (sel >= n_filas) sel = n_filas - 1;
	if (sel < 0 && n_filas) sel = 0;
}
/* lo elegido: la descarga (o -1) y el paquete (o 0) */
static int sel_item(void) { return sel >= 0 && sel < n_filas && !filas[sel].paq ? filas[sel].i : -1; }
static int sel_paq(void) { return sel >= 0 && sel < n_filas ? filas[sel].paq : 0; }
/* ¿se puede con lo elegido? (con un paquete: con alguna de las suyas) */
static int puede(int que)
{
	int i, p = sel_paq();
	if (!p) return gd_se_puede(sel_item(), que);
	for (i = 0; i < gd_n; i++) if (gd[i]->paq == p && gd_se_puede(i, que)) return 1;
	return 0;
}
static void a_todas(int (*f)(int), int que)
{
	int i, p = sel_paq();
	if (!p) { f(sel_item()); return; }
	for (i = 0; i < gd_n; i++) if (gd[i]->paq == p && gd_se_puede(i, que)) f(i);
}

/* =============================================================================
 *  Pintar
 * ============================================================================= */
static struct { int x, y, an; } rb[B_ULTIMO];	/* dónde está cada botón (para el foco) */
static int apagado[B_ULTIMO];
static int lista_y, lista_al, cols_x[8], ancho_lista;	/* la lista y sus columnas */
static int vis_filas;

static void foco_en(int id)
{
	if (foco != id || !rb[id].an) return;
	ui_marco(rb[id].x - 3, rb[id].y - 3, rb[id].an + 6, ALTO_BOTON + 6, C_TINTA);
	ui_marco(rb[id].x - 2, rb[id].y - 2, rb[id].an + 4, ALTO_BOTON + 4, C_TINTA);
}
static void boton(int id, int *x, int *y, const char *t8, int principal)
{
	const char *t = L(t8);
	int an = ui_ancho_boton(t);
	if (*x + an > ui_an - 8) { *x = 8; *y += ALTO_BOTON + 8; }
	rb[id].x = *x; rb[id].y = *y; rb[id].an = an;
	ui_boton(id, *x, *y, an, t, principal, apagado[id]);
	foco_en(id);
	*x += an + 6;
}
static void etiqueta(int *x, int *y, const char *t8, int siguiente)
{
	int an = (int)strlen(L(t8)) * ANCHO_LETRA + 6;
	if (*x + an + siguiente > ui_an - 8) { *x = 8; *y += ALTO_BOTON + 8; }
	tx(*x, *y + 6, t8, 80, C_TINTA);
	*x += an;
}

static void texto_limite(char *d, int cabe)
{
	if (!gd_limite) snprintf(d, (size_t)cabe, "Sin límite");
	else if (gd_limite >= 1024 && gd_limite % 1024 == 0) snprintf(d, (size_t)cabe, "%u MB/s", gd_limite / 1024);
	else snprintf(d, (size_t)cabe, "%u KB/s", gd_limite);
}

static void pinta_barras(void)
{
	int x = 8, y = 8, k;
	char t[40];
	for (k = 0; k < B_ULTIMO; k++) rb[k].an = 0;
	apagado[B_PAUSAR] = !puede('p');
	apagado[B_REANUDAR] = !puede('r');
	apagado[B_CANCELAR] = !puede('c');
	apagado[B_REINTENTAR] = !puede('i');
	apagado[B_QUITAR] = sel < 0;
	apagado[B_SUBIR] = apagado[B_BAJAR] = sel < 0;
	apagado[B_MENOS] = gd_simultaneas <= 1;
	apagado[B_MAS] = gd_simultaneas >= 4;
	boton(B_ANADIR, &x, &y, "Añadir enlaces", 1);
	boton(B_PAUSAR, &x, &y, "Pausar", 0);
	boton(B_REANUDAR, &x, &y, "Reanudar", 0);
	boton(B_CANCELAR, &x, &y, "Cancelar", 0);
	boton(B_REINTENTAR, &x, &y, "Reintentar", 0);
	boton(B_QUITAR, &x, &y, "Quitar", 0);
	boton(B_CARPETA, &x, &y, "Abrir la carpeta", 0);
	boton(B_SUBIR, &x, &y, "Subir", 0);
	boton(B_BAJAR, &x, &y, "Bajar", 0);
	/* la segunda fila: cuántas a la vez, el límite, el portapapeles, más */
	x = 8;
	y += ALTO_BOTON + 8;
	etiqueta(&x, &y, "A la vez:", 100);
	boton(B_MENOS, &x, &y, "-", 0);
	snprintf(t, sizeof t, "%d", gd_simultaneas);
	txn(x, y + 6, t, 4, C_TINTA);
	x += 16;
	boton(B_MAS, &x, &y, "+", 0);
	x += 12;
	etiqueta(&x, &y, "Límite de velocidad:", 120);
	texto_limite(t, sizeof t);
	boton(B_LIMITE, &x, &y, t, 0);
	x += 12;
	boton(B_VIGILA, &x, &y, gd_vigila ? "[X] Vigilar el portapapeles" : "[  ] Vigilar el portapapeles", 0);
	boton(B_OPCIONES, &x, &y, "Más...", 0);
	lista_y = y + ALTO_BOTON + 10;
}

static void columnas(void)
{
	/* nombre | tamaño | avance | velocidad | falta | estado | carpeta */
	int fijo = 84 + 128 + 92 + 92, resto, an = ancho_lista;
	resto = an - fijo - 12;
	if (resto < 300) resto = 300;
	cols_x[0] = 4;					/* nombre */
	cols_x[1] = cols_x[0] + resto * 30 / 100;	/* tamaño */
	cols_x[2] = cols_x[1] + 84;			/* avance */
	cols_x[3] = cols_x[2] + 128;			/* velocidad */
	cols_x[4] = cols_x[3] + 92;			/* falta */
	cols_x[5] = cols_x[4] + 92;			/* estado */
	cols_x[6] = cols_x[5] + resto * 45 / 100;	/* carpeta */
	cols_x[7] = an;
}
static int letras(int c) { int n = (cols_x[c + 1] - cols_x[c] - 8) / ANCHO_LETRA; return n < 1 ? 1 : n; }

static uint32_t color_estado(const gd_item *it)
{
	switch (it->est) {
	case GD_HECHA: return C_VERDE;
	case GD_FALLIDA: return C_ROJO;
	case GD_PAUSA: return C_NARANJA;
	case GD_CANCELADA: return C_SUAVE;
	default: return C_TINTA;
	}
}

static void barra_avance(int x, int y, unsigned hecho, unsigned total, int hecha)
{
	char t[16];
	int an = 72;
	if (hecha && !total) total = hecho ? hecho : 1, hecho = total;
	ui_barra(x, y + 3, an, total ? hecho : 0, total ? total : 1);
	if (total) snprintf(t, sizeof t, "%u %%", (unsigned)((unsigned long long)hecho * 100 / total));
	else snprintf(t, sizeof t, hecho ? "?" : "-");
	tx(x + an + 6, y + 2, t, 6, C_TINTA);
}

static void pinta_fila_en(int f, int y, int x0);
static void pinta_lista(void)
{
	int f, y, alto_bajo = 46, hay_barra;
	/* el aviso del portapapeles, encima de la lista */
	ancho_lista = ui_an - 16;
	if (pp_hay) {
		int bx;
		ui_rect(0, lista_y, ui_an, 34, C_NARANJA_CLARO);
		ui_rect(0, lista_y + 33, ui_an, 1, C_NARANJA);
		txn(8, lista_y + 9, "Se ha copiado una dirección:", 40, C_TINTA);
		bx = ui_an - 8 - ui_ancho_boton("No") - 6 - ui_ancho_boton(L("Añadirla"));
		tx(8 + 29 * ANCHO_LETRA, lista_y + 9, pp_url, (bx - 16 - 29 * ANCHO_LETRA) / ANCHO_LETRA, C_TINTA);
		rb[B_PP_SI].x = bx; rb[B_PP_SI].y = lista_y + 3; rb[B_PP_SI].an = ui_ancho_boton(L("Añadirla"));
		ui_boton(B_PP_SI, bx, lista_y + 3, 0, L("Añadirla"), 1, 0);
		foco_en(B_PP_SI);
		bx += rb[B_PP_SI].an + 6;
		rb[B_PP_NO].x = bx; rb[B_PP_NO].y = lista_y + 3; rb[B_PP_NO].an = ui_ancho_boton("No");
		ui_boton(B_PP_NO, bx, lista_y + 3, 0, "No", 0, 0);
		foco_en(B_PP_NO);
		y = lista_y + 38;
	} else y = lista_y;
	columnas();
	/* la cabecera de las columnas */
	ui_rect(8, y, ancho_lista, ALTO_FILA, C_GRIS);
	{
		static const char *const c[7] = { "Nombre", "Tamaño", "Avance", "Velocidad", "Falta", "Estado", "Carpeta" };
		int k;
		for (k = 0; k < 7; k++) txn(8 + cols_x[k] + (k ? 4 : 6), y + 3, c[k], letras(k), C_TINTA);
	}
	y += ALTO_FILA;
	lista_al = ui_al - y - alto_bajo - 4;
	vis_filas = lista_al / ALTO_FILA;
	if (vis_filas < 1) vis_filas = 1;
	hay_barra = n_filas > vis_filas;
	if (hay_barra) { ancho_lista -= 14; columnas(); }
	if (sel >= 0) {
		if (sel < arriba_lista) arriba_lista = sel;
		if (sel >= arriba_lista + vis_filas) arriba_lista = sel - vis_filas + 1;
	}
	if (arriba_lista > n_filas - vis_filas) arriba_lista = n_filas - vis_filas;
	if (arriba_lista < 0) arriba_lista = 0;
	/* (el sitio de la lista: desde x = 8) */
	ui_rect(8, y, ancho_lista + (hay_barra ? 14 : 0), lista_al, C_PAPEL);
	ui_marco(7, y - ALTO_FILA - 1, ancho_lista + (hay_barra ? 14 : 0) + 2, lista_al + ALTO_FILA + 2, C_BORDE);
	{
		/* (las columnas, con la x de la lista: desde 8) */
		int k;
		for (k = 0; k < 8; k++) cols_x[k] += 8;
		for (f = arriba_lista; f < n_filas && f < arriba_lista + vis_filas; f++) pinta_fila_en(f, y + (f - arriba_lista) * ALTO_FILA, 8);
		for (k = 0; k < 8; k++) cols_x[k] -= 8;
	}
	if (!n_filas) {
		tx(24, y + 16, "No hay descargas. Pulse «Añadir enlaces» (o Ctrl+V con una dirección copiada).", (ui_an - 48) / ANCHO_LETRA, C_SUAVE);
		tx(24, y + 38, "Detrás de cada dirección puede ir su huella SHA-256: se comprueba al acabar.", (ui_an - 48) / ANCHO_LETRA, C_SUAVE);
	}
	/* la barra de desplazamiento */
	if (hay_barra) {
		int bx = 8 + ancho_lista, pista = lista_al - 28, alto_p, py;
		ui_rect(bx, y, 14, lista_al, C_BARRA);
		ui_rect(bx, y, 14, 14, C_GRIS);
		ui_texto(bx + 3, y - 1, "\x1E", 1, C_TINTA);
		ui_zona(B_SC_ARRIBA, bx, y, 14, 14);
		ui_rect(bx, y + lista_al - 14, 14, 14, C_GRIS);
		ui_texto(bx + 3, y + lista_al - 15, "\x1F", 1, C_TINTA);
		ui_zona(B_SC_ABAJO, bx, y + lista_al - 14, 14, 14);
		alto_p = pista * vis_filas / n_filas;
		if (alto_p < 12) alto_p = 12;
		py = y + 14 + (pista - alto_p) * arriba_lista / (n_filas - vis_filas > 0 ? n_filas - vis_filas : 1);
		ui_rect(bx + 2, py, 10, alto_p, C_BORDE);
	}
	/* abajo: lo elegido, entero, y la cuenta */
	y = ui_al - alto_bajo;
	ui_rect(0, y, ui_an, alto_bajo, C_BARRA);
	ui_rect(0, y, ui_an, 1, C_GRIS);
	{
		char l1[DSC_URL + 400], e[300];
		int i = sel_item(), p = sel_paq(), k, baj = 0, col = 0, hechas = 0, mal = 0;
		unsigned vel = 0;
		if (aviso_txt[0] && ui_tics() - aviso_t < 8 * ui_hz()) snprintf(l1, sizeof l1, "%s", aviso_txt);
		else if (i >= 0) {
			gd_texto_estado(gd[i], e, sizeof e);
			snprintf(l1, sizeof l1, "%s  |  %s", e, gd[i]->url);
			if (gd[i]->est == GD_HECHA && gd[i]->escudo == GD_E_SIN) snprintf(l1, sizeof l1, "%s (Escudo no está instalado: no se ha revisado)  |  %s", e, gd[i]->url);
			if (gd[i]->est == GD_HECHA && gd[i]->escudo == GD_E_NO_REVISADO) snprintf(l1, sizeof l1, "%s (Escudo NO ha podido revisarlo: ábralo con cuidado)  |  %s", e, gd[i]->destino);
			if (gd[i]->est == GD_HECHA && gd[i]->escudo == GD_E_APAGADO) snprintf(l1, sizeof l1, "%s (Escudo tiene apagado revisar las descargas: no se ha revisado)  |  %s", e, gd[i]->destino);
			if (gd[i]->est == GD_HECHA && gd[i]->escudo == GD_E_LIMPIO) snprintf(l1, sizeof l1, "%s (Escudo: limpio)  |  %s", e, gd[i]->destino);
			if (gd[i]->res == GD_R_HUELLA_MAL || gd[i]->res == GD_R_TAMANO_MAL) snprintf(l1, sizeof l1, "¡Atención! %s", gd[i]->error);
		} else if (p) snprintf(l1, sizeof l1, "Paquete «%s»: Espacio lo pausa o lo sigue; Izquierda y Derecha lo cierran y lo abren", gd_paq[p].nombre);
		else snprintf(l1, sizeof l1, "Las descargas van a %s", carpeta_def);
		tx(8, y + 5, l1, (ui_an - 16) / ANCHO_LETRA, C_TINTA);
		for (k = 0; k < gd_n; k++) {
			int s = gd[k]->est;
			vel += gd[k]->vel;
			if (s == GD_BAJANDO || s == GD_COMPRUEBA || s == GD_ESCUDO) baj++;
			else if (s == GD_COLA || s == GD_PAUSA) col++;
			else if (s == GD_HECHA && (gd[k]->res == GD_R_BIEN || gd[k]->res == GD_R_HUELLA_BIEN)) hechas++;
			else mal++;
		}
		gd_texto_tamano(vel, e, sizeof e);
		snprintf(l1, sizeof l1, "%d descargas: %d bajando, %d en cola o en pausa, %d hechas, %d con problemas  |  %s/s  |  Espacio: pausar o seguir · Supr: quitar · Intro: abrir la carpeta",
			 gd_n, baj, col, hechas, mal, e);
		tx(8, y + 25, l1, (ui_an - 16) / ANCHO_LETRA, C_SUAVE);
	}
}

static void pinta_fila_en(int f, int y, int x0)
{
	/* las columnas ya llevan x0 sumado: el fondo y el marco, también */
	char t[300], u[60];
	int elegida = f == sel;
	uint32_t fondo = elegida ? C_AZUL_CLARO : (f & 1 ? 0xF8FAFC : C_PAPEL);
	ui_rect(x0, y, ancho_lista, ALTO_FILA, fondo);
	if (elegida) {
		ui_rect(x0, y, 4, ALTO_FILA, C_AZUL);
		ui_marco(x0, y, ancho_lista, ALTO_FILA, foco == 0 ? C_TINTA : C_AZUL);
		if (foco == 0) ui_marco(x0 + 1, y + 1, ancho_lista - 2, ALTO_FILA - 2, C_TINTA);
	}
	if (filas[f].paq) {
		int p = filas[f].paq, n, baj, col, hechas, mal;
		unsigned hecho, total, vel;
		gd_suma_paquete(p, &n, &hecho, &total, &vel, &baj, &col, &hechas, &mal);
		{	/* el triángulo, pintado: ▼ abierto, ► cerrado */
			int k, tx0 = cols_x[0] + 6, ty0 = y + (ALTO_FILA - 9) / 2;
			for (k = 0; k < 5; k++) {
				if (gd_paq[p].abierto) ui_rect(tx0 + k, ty0 + 2 + k, 9 - 2 * k, 1, C_AZUL);
				else ui_rect(tx0 + 2 + k, ty0 + k, 1, 9 - 2 * k, C_AZUL);
			}
		}
		snprintf(t, sizeof t, "%s (%d)", gd_paq[p].nombre, n);
		txn(cols_x[0] + 20, y + 3, t, letras(0) - 2, C_TINTA);
		gd_texto_tamano(total, u, sizeof u);
		tx(cols_x[1] + 4, y + 3, total ? u : "?", letras(1), C_TINTA);
		barra_avance(cols_x[2] + 4, y + 1, hecho, total, n == hechas);
		if (vel) {
			gd_texto_tamano(vel, u, sizeof u);
			strcat(u, "/s");
			tx(cols_x[3] + 4, y + 3, u, letras(3), C_TINTA);
			if (total > hecho) { gd_texto_tiempo((total - hecho) / vel, u, sizeof u); tx(cols_x[4] + 4, y + 3, u, letras(4), C_TINTA); }
		}
		snprintf(t, sizeof t, "%d de %d hechas", hechas, n);
		if (baj) snprintf(t + strlen(t), sizeof t - strlen(t), ", %d bajando", baj);
		if (col) snprintf(t + strlen(t), sizeof t - strlen(t), ", %d en cola", col);
		if (mal) snprintf(t + strlen(t), sizeof t - strlen(t), ", %d con problemas", mal);
		txn(cols_x[5] + 4, y + 3, t, letras(5), mal ? C_ROJO : C_TINTA);
		gd_carpeta_de(gd[filas[f].i], t, sizeof t);
		tx_fin(cols_x[6] + 4, y + 3, t, letras(6), C_SUAVE);
		return;
	}
	{
		gd_item *it = gd[filas[f].i];
		int ind = it->paq ? 20 : 6;
		gd_texto_estado(it, t, sizeof t);
		tx(cols_x[0] + ind, y + 3, gd_nombre(it), letras(0) - (ind - 6) / 8, C_TINTA);
		if (it->total) gd_texto_tamano(it->total, u, sizeof u);
		else if (it->hecho) { gd_texto_tamano(it->hecho, u, sizeof u); strcat(u, "+"); }
		else strcpy(u, "?");
		tx(cols_x[1] + 4, y + 3, u, letras(1), C_TINTA);
		barra_avance(cols_x[2] + 4, y + 1, it->est == GD_COMPRUEBA ? it->c_hecho : it->hecho, it->total,
			     it->est == GD_HECHA || it->est == GD_ESCUDO);
		if (it->est == GD_BAJANDO && it->vel) {
			gd_texto_tamano(it->vel, u, sizeof u);
			strcat(u, "/s");
			tx(cols_x[3] + 4, y + 3, u, letras(3), C_TINTA);
			if (it->total > it->hecho) { gd_texto_tiempo((it->total - it->hecho) / it->vel, u, sizeof u); tx(cols_x[4] + 4, y + 3, u, letras(4), C_TINTA); }
		}
		if (it->est == GD_HECHA || it->est == GD_FALLIDA) txn(cols_x[5] + 4, y + 3, t, letras(5), color_estado(it));
		else tx(cols_x[5] + 4, y + 3, t, letras(5), color_estado(it));
		gd_carpeta_de(it, t, sizeof t);
		tx_fin(cols_x[6] + 4, y + 3, t, letras(6), C_SUAVE);
	}
}

static unsigned titulo_pc = 1000;
static void pinta_titulo(void)
{
	unsigned hecho = 0, total = 0, pc;
	int k, baj = 0;
	char t[80];
	for (k = 0; k < gd_n; k++) if (gd[k]->est == GD_BAJANDO) { baj++; hecho += gd[k]->hecho / 1024; total += gd[k]->total / 1024; }
	pc = baj && total ? (unsigned)((unsigned long long)hecho * 100 / total) : 1000;
	if (pc == titulo_pc) return;
	titulo_pc = pc;
	if (pc == 1000) snprintf(t, sizeof t, "Descargas");
	else snprintf(t, sizeof t, "Descargas (%u %%)", pc);
	ui_titulo(t);
}

static void pinta(void)
{
	haz_filas();
	ui_olvida_zonas();
	ui_rect(0, 0, ui_an, ui_al, C_FONDO);
	pinta_barras();
	pinta_lista();
	pinta_titulo();
}

/* =============================================================================
 *  Pedir un texto de una línea, una carpeta y los enlaces
 * ============================================================================= */
/* un campo de una línea (en la 437): las teclas; 1 si ha cambiado */
static int campo_tecla(char *t, int cabe, int *cur, uint32_t k)
{
	int n = (int)strlen(t);
	if (*cur > n) *cur = n;
	if (k == T_BORRAR && *cur > 0) { memmove(t + *cur - 1, t + *cur, (size_t)(n - *cur + 1)); (*cur)--; return 1; }
	if (k == T_SUPR && *cur < n) { memmove(t + *cur, t + *cur + 1, (size_t)(n - *cur)); return 1; }
	if (k == T_IZQUIERDA && *cur > 0) { (*cur)--; return 1; }
	if (k == T_DERECHA && *cur < n) { (*cur)++; return 1; }
	if (k == T_INICIO) { *cur = 0; return 1; }
	if (k == T_FIN) { *cur = n; return 1; }
	if (k == 22) {	/* Ctrl+V: la primera línea del portapapeles */
		static char pp[600];
		uint32_t m = sc(SC_PORTAPAPELES, 1, (uint32_t)pp, sizeof pp - 1);
		int i, j;
		if (ES_ERROR(m)) return 0;
		pp[m < sizeof pp ? m : sizeof pp - 1] = 0;
		for (i = 0; pp[i] && pp[i] != '\r' && pp[i] != '\n'; i++) ;
		pp[i] = 0;
		for (j = 0; pp[j] && n + 1 < cabe; j++) {
			if ((unsigned char)pp[j] < ' ') continue;
			memmove(t + *cur + 1, t + *cur, (size_t)(n - *cur + 1));
			t[(*cur)++] = pp[j];
			n++;
		}
		return 1;
	}
	if (k >= 32 && k < 256 && k != 127 && n + 1 < cabe) {
		memmove(t + *cur + 1, t + *cur, (size_t)(n - *cur + 1));
		t[(*cur)++] = (char)k;
		return 1;
	}
	return 0;
}
static void pinta_campo(int x, int y, int an, const char *t, int cur, int con_foco)
{
	int vis = (an - 12) / ANCHO_LETRA, desde = cur > vis ? cur - vis : 0, n;
	char v[300];
	ui_rect(x, y, an, 24, con_foco ? C_TINTA : C_BORDE);
	if (con_foco) ui_rect(x + 1, y + 1, an - 2, 22, C_TINTA);
	ui_rect(x + 2, y + 2, an - 4, 20, C_PAPEL);
	n = (int)strlen(t) - desde;
	if (n > vis) n = vis;
	if (n < 0) n = 0;
	if (n > 299) n = 299;
	memcpy(v, t + desde, (size_t)n);
	v[n] = 0;
	ui_texto(x + 6, y + 4, v, vis, C_TINTA);
	if (con_foco) ui_rect(x + 6 + (cur - desde) * ANCHO_LETRA, y + 4, 2, 16, C_TINTA);
}
static void caja(int x, int y, int an, int al, const char *tit8)
{
	ui_rect(x + 4, y + 4, an, al, 0x9CA3AF);
	ui_rect(x, y, an, al, C_BORDE);
	ui_rect(x + 1, y + 1, an - 2, al - 2, C_FONDO);
	ui_degradado(x + 1, y + 1, an - 2, 26, 0x2563EB, 0x1D4ED8);
	txn(x + 10, y + 6, tit8, (an - 20) / ANCHO_LETRA, C_PAPEL);
}
static int boton_en(int id, int x, int y, const char *t8, int principal, int con_foco)
{
	const char *t = L(t8);
	int an = ui_ancho_boton(t);
	ui_boton(id, x, y, an, t, principal, 0);
	if (con_foco) {
		ui_marco(x - 3, y - 3, an + 6, ALTO_BOTON + 6, C_TINTA);
		ui_marco(x - 2, y - 2, an + 4, ALTO_BOTON + 4, C_TINTA);
	}
	return an;
}

/* ¿es una carpeta que existe? (ruta en la 437) */
static int es_carpeta437(const char *r)
{
	uint32_t m = sc(SC_ABRIR, (uint32_t)r, PARA_LEER, 0);
	struct entrada e;
	uint32_t k;
	if (ES_ERROR(m)) return 0;
	/* (un archivo también se abre: una carpeta da entradas de carpeta) */
	k = sc(SC_ENTRADA, m, (uint32_t)&e, 0);
	sc(SC_CERRAR, m, 0, 0);
	return !ES_ERROR(k) && (r[3] == 0 || k == 1 || k == 0);
}

/* ---- elegir una carpeta ---- */
typedef struct { char n[MAX_LARGO]; } nombre_c;
static nombre_c *subs;
static int n_subs;
static int compara_sin_caja(const char *a, const char *b)
{
	for (;; a++, b++) {
		int x = (unsigned char)*a, y = (unsigned char)*b;
		if (x >= 'a' && x <= 'z') x -= 32;
		if (y >= 'a' && y <= 'z') y -= 32;
		if (x != y || !x) return x - y;
	}
}
static void lee_subcarpetas(const char *c437)
{
	uint32_t m, r;
	struct entrada e;
	char largo[MAX_LARGO];
	n_subs = 0;
	if (!subs) subs = malloc(256 * sizeof *subs);
	if (!subs) return;
	m = sc(SC_ABRIR, (uint32_t)c437, PARA_LEER, 0);
	if (ES_ERROR(m)) return;
	while (n_subs < 256) {
		memset(largo, 0, sizeof largo);
		r = sc(SC_ENTRADA_LARGA, m, (uint32_t)&e, (uint32_t)largo);
		if (ES_ERROR(r) || r == 0) break;
		e.nombre[12] = 0;
		if (!(e.atributos & 0x10) || (e.atributos & 0x0A) || e.nombre[0] == '.') continue;
		largo[MAX_LARGO - 1] = 0;
		strcpy(subs[n_subs].n, largo[0] ? largo : e.nombre);
		n_subs++;
	}
	sc(SC_CERRAR, m, 0, 0);
	/* por orden (inserción: son pocas) */
	{
		int i, j;
		nombre_c t;
		for (i = 1; i < n_subs; i++) {
			t = subs[i];
			for (j = i; j > 0 && compara_sin_caja(subs[j - 1].n, t.n) > 0; j--) subs[j] = subs[j - 1];
			subs[j] = t;
		}
	}
}
/* c: la carpeta (en la 437; también la elegida). 1 si se elige */
static int elige_carpeta(char *c, int cabe)
{
	char ac[DSC_RUTA];
	int an = 560, al = 420, x, y, s = 0, arriba = 0, vis, f = 0, i, id;
	struct suceso e;
	snprintf(ac, sizeof ac, "%s", c);
	if (!es_carpeta437(ac)) dsc_utf8_a_437(carpeta_def, ac, sizeof ac);
	lee_subcarpetas(ac);
	for (;;) {
		int bx, by;
		if (an > ui_an - 8) an = ui_an - 8;
		if (al > ui_al - 8) al = ui_al - 8;
		x = (ui_an - an) / 2;
		y = (ui_al - al) / 2;
		vis = (al - 26 - 40 - 50 - 10) / 20;
		if (s >= n_subs) s = n_subs - 1;
		if (s < 0) s = 0;
		if (s < arriba) arriba = s;
		if (s >= arriba + vis) arriba = s - vis + 1;
		pinta();
		ui_olvida_zonas();
		caja(x, y, an, al, "Elegir la carpeta");
		ui_texto(x + 16, y + 36, ac, (an - 32) / ANCHO_LETRA, C_TINTA);
		ui_rect(x + 16, y + 60, an - 32, vis * 20 + 4, f == 0 ? C_TINTA : C_BORDE);
		ui_rect(x + 18, y + 62, an - 36, vis * 20, C_PAPEL);
		for (i = arriba; i < n_subs && i < arriba + vis; i++) {
			int yy = y + 62 + (i - arriba) * 20;
			if (i == s) { ui_rect(x + 18, yy, an - 36, 20, C_AZUL_CLARO); ui_rect(x + 18, yy, 4, 20, C_AZUL); }
			{ int k; for (k = 0; k < 5; k++) ui_rect(x + 28 + k, yy + 5 + k, 1, 9 - 2 * k, C_SUAVE); }	/* (►, pintado: es una carpeta) */
			ui_texto(x + 40, yy + 2, subs[i].n, (an - 64) / ANCHO_LETRA, C_TINTA);
			ui_zona(200 + i, x + 18, yy, an - 36, 20);
		}
		if (!n_subs) tx(x + 26, y + 64, "(no tiene carpetas dentro)", 40, C_SUAVE);
		by = y + al - ALTO_BOTON - 14;
		bx = x + 16;
		bx += boton_en(1, bx, by, "Subir", 0, f == 1) + 8;
		bx += boton_en(2, bx, by, "Descargas", 0, f == 2) + 8;
		bx = x + an - 16 - ui_ancho_boton("Cancelar") - 8 - ui_ancho_boton("Usar esta carpeta");
		bx += boton_en(3, bx, by, "Usar esta carpeta", 1, f == 3) + 8;
		boton_en(4, bx, by, "Cancelar", 0, f == 4);
		if (!ui_suceso(&e, 1) || e.clase == EV_CERRAR) return 0;
		id = 0;
		if (e.clase == EV_TAMANO) { ui_an = (int)e.a; ui_al = (int)e.b; continue; }
		if (e.clase == EV_RUEDA) { arriba -= (int8_t)(e.c & 0xFF) * 3; if (arriba < 0) arriba = 0; if (s < arriba) s = arriba; continue; }
		if (e.clase == EV_RATON_BAJA) {
			id = ui_en_zona((int)e.a, (int)e.b);
			if (id >= 200) {
				s = id - 200;
				f = 0;
				if ((e.c >> 16) >= 2) id = 5;	/* dos clics: entrar */
				else continue;
			}
		}
		if (e.clase == EV_TECLA) {
			uint32_t k = e.a;
			if (k == T_ESC) return 0;
			if (k == T_TAB) { f = (f + 1) % 5; continue; }
			if (k == T_MAYUS_TAB) { f = (f + 4) % 5; continue; }
			if (k == T_BORRAR) id = 1;
			else if (f == 0 && k == T_ARRIBA) { s--; continue; }
			else if (f == 0 && k == T_ABAJO) { s++; continue; }
			else if (f == 0 && k == T_INICIO) { s = 0; continue; }
			else if (f == 0 && k == T_FIN) { s = n_subs - 1; continue; }
			else if (f == 0 && ES_INTRO(k)) id = 5;
			else if (f > 0 && (ES_INTRO(k) || k == ' ')) id = f;
			else continue;
		}
		switch (id) {
		case 1: {	/* subir */
			int n = (int)strlen(ac);
			while (n > 3 && ac[n - 1] != '\\') n--;
			if (n > 3) n--;
			ac[n] = 0;
			if (n == 2) strcat(ac, "\\");
			lee_subcarpetas(ac);
			s = arriba = 0;
			break;
		}
		case 2:
			dsc_utf8_a_437(carpeta_def, ac, sizeof ac);
			lee_subcarpetas(ac);
			s = arriba = 0;
			break;
		case 3:
			snprintf(c, (size_t)cabe, "%s", ac);
			return 1;
		case 4: return 0;
		case 5:
			if (s < n_subs && strlen(ac) + strlen(subs[s].n) + 2 < sizeof ac) {
				if (ac[strlen(ac) - 1] != '\\') strcat(ac, "\\");
				strcat(ac, subs[s].n);
				lee_subcarpetas(ac);
				s = arriba = 0;
			}
			break;
		}
	}
}

/* ---- «Añadir enlaces»: varias líneas, el paquete y la carpeta ---- */
#define TA_CABE 16384
static char ta[TA_CABE];		/* lo pegado (en la 437) */
static int ta_cur, ta_arriba;

/* el principio de la línea del cursor, su número y cuántas hay */
static int ta_linea_de(int pos, int *ini)
{
	int i, l = 0, s = 0;
	for (i = 0; i < pos && ta[i]; i++) if (ta[i] == '\n') { l++; s = i + 1; }
	*ini = s;
	return l;
}
static int ta_inicio_linea(int l)
{
	int i = 0, k = 0;
	while (k < l && ta[i]) { if (ta[i] == '\n') k++; i++; }
	return i;
}
static int ta_largo_linea(int ini) { int i = ini; while (ta[i] && ta[i] != '\n') i++; return i - ini; }
static int ta_lineas(void) { int i, n = 1; for (i = 0; ta[i]; i++) if (ta[i] == '\n') n++; return n; }
static void ta_inserta(const char *t)
{
	int n = (int)strlen(ta);
	for (; *t; t++) {
		char c = *t;
		if (c == '\r') continue;
		if (c == '\t') c = ' ';
		if ((unsigned char)c < ' ' && c != '\n') continue;
		if (n + 1 >= TA_CABE) break;
		memmove(ta + ta_cur + 1, ta + ta_cur, (size_t)(n - ta_cur + 1));
		ta[ta_cur++] = c;
		n++;
	}
}
static int ta_tecla(uint32_t k, uint32_t mods)
{
	int n = (int)strlen(ta), ini, l = ta_linea_de(ta_cur, &ini), col = ta_cur - ini;
	(void)mods;
	if (k == 22) {
		static char pp[TA_CABE];
		uint32_t m = sc(SC_PORTAPAPELES, 1, (uint32_t)pp, sizeof pp - 1);
		if (ES_ERROR(m)) return 0;
		pp[m < sizeof pp ? m : sizeof pp - 1] = 0;
		ta_inserta(pp);
		return 1;
	}
	if (ES_INTRO(k)) { ta_inserta("\n"); return 1; }
	if (k == T_BORRAR && ta_cur > 0) { memmove(ta + ta_cur - 1, ta + ta_cur, (size_t)(n - ta_cur + 1)); ta_cur--; return 1; }
	if (k == T_SUPR && ta_cur < n) { memmove(ta + ta_cur, ta + ta_cur + 1, (size_t)(n - ta_cur)); return 1; }
	if (k == T_IZQUIERDA && ta_cur > 0) { ta_cur--; return 1; }
	if (k == T_DERECHA && ta_cur < n) { ta_cur++; return 1; }
	if (k == T_INICIO) { ta_cur = ini; return 1; }
	if (k == T_FIN) { ta_cur = ini + ta_largo_linea(ini); return 1; }
	if (k == T_ARRIBA || k == T_ABAJO) {
		int nl = l + (k == T_ARRIBA ? -1 : 1), s;
		if (nl < 0 || nl >= ta_lineas()) return 0;
		s = ta_inicio_linea(nl);
		ta_cur = s + (col < ta_largo_linea(s) ? col : ta_largo_linea(s));
		return 1;
	}
	if (k >= 32 && k < 256 && k != 127) { char c[2] = { (char)k, 0 }; ta_inserta(c); return 1; }
	return 0;
}
static void pinta_ta(int x, int y, int an, int nl, int con_foco)
{
	int vis = (an - 12) / ANCHO_LETRA, ini, l = ta_linea_de(ta_cur, &ini), k, s;
	char v[300];
	if (l < ta_arriba) ta_arriba = l;
	if (l >= ta_arriba + nl) ta_arriba = l - nl + 1;
	ui_rect(x, y, an, nl * 18 + 8, con_foco ? C_TINTA : C_BORDE);
	if (con_foco) ui_rect(x + 1, y + 1, an - 2, nl * 18 + 6, C_TINTA);
	ui_rect(x + 2, y + 2, an - 4, nl * 18 + 4, C_PAPEL);
	for (k = 0; k < nl; k++) {
		int linea = ta_arriba + k, n, desde = 0;
		if (linea >= ta_lineas()) break;
		s = ta_inicio_linea(linea);
		n = ta_largo_linea(s);
		/* (la del cursor se desplaza para que se vea; las demás, cortadas) */
		if (linea == l && ta_cur - s > vis - 1) desde = ta_cur - s - vis + 1;
		n -= desde;
		if (n > 299) n = 299;
		memcpy(v, ta + s + desde, (size_t)(n > 0 ? n : 0));
		v[n > 0 ? n : 0] = 0;
		ui_texto(x + 6, y + 5 + k * 18, v, vis, C_TINTA);
		if (linea == l && con_foco) ui_rect(x + 6 + (ta_cur - s - desde) * ANCHO_LETRA, y + 5 + k * 18, 2, 16, C_TINTA);
	}
}
/* cuenta las direcciones; si una línea no vale, err (UTF-8) */
static int cuenta_enlaces(char *err, int cabe, int *con_huella)
{
	char l8[DSC_URL * 2], url[DSC_URL], sha[80];
	int i = 0, n = 0, linea = 0, r;
	*con_huella = 0;
	err[0] = 0;
	while (ta[i]) {
		int j = i, k;
		char l4[DSC_URL];
		while (ta[j] && ta[j] != '\n') j++;
		k = j - i < (int)sizeof l4 - 1 ? j - i : (int)sizeof l4 - 1;
		memcpy(l4, ta + i, (size_t)k);
		l4[k] = 0;
		linea++;
		dsc_437_a_utf8(l4, l8, sizeof l8);
		r = gd_linea(l8, url, sizeof url, sha);
		if (r == 1) { n++; if (sha[0]) (*con_huella)++; }
		else if (r == -1 && !err[0]) snprintf(err, (size_t)cabe, "La línea %d no es una dirección http:// o https://.", linea);
		else if (r == -2 && !err[0]) snprintf(err, (size_t)cabe, "En la línea %d, lo de detrás de la dirección no es una huella SHA-256 (64 cifras hexadecimales).", linea);
		i = ta[j] ? j + 1 : j;
	}
	return n;
}
/* añade lo pegado: 1 si se ha añadido algo */
static int anade_lo_pegado(const char *paq437, const char *carpeta437, char *err, int cabe)
{
	char l8[DSC_URL * 2], url[DSC_URL], sha[80], c8[DSC_RUTA], p8[200];
	int i = 0, n, h, p = 0, puestas = 0;
	n = cuenta_enlaces(err, cabe, &h);
	if (err[0]) return 0;
	if (!n) { snprintf(err, (size_t)cabe, "No hay ninguna dirección: pegue una o varias, una por línea."); return 0; }
	dsc_437_a_utf8(carpeta437, c8, sizeof c8);
	dsc_437_a_utf8(paq437, p8, sizeof p8);
	if (n > 1 || p8[0]) {
		if (!p8[0]) {
			/* «Paquete del 22/12 a las 10:30» */
			uint32_t f = sc(SC_DATO, DATO_FECHA, 0, 0), hr = f & 0xFFFF;
			f >>= 16;
			snprintf(p8, sizeof p8, "Paquete del %02u/%02u a las %02u:%02u", f & 31, (f >> 5) & 15, hr >> 11, (hr >> 5) & 63);
		}
		p = gd_paquete_nuevo(p8);
		if (!p) { snprintf(err, (size_t)cabe, "%s", gd_error); return 0; }
	}
	while (ta[i]) {
		int j = i, k;
		char l4[DSC_URL];
		while (ta[j] && ta[j] != '\n') j++;
		k = j - i < (int)sizeof l4 - 1 ? j - i : (int)sizeof l4 - 1;
		memcpy(l4, ta + i, (size_t)k);
		l4[k] = 0;
		dsc_437_a_utf8(l4, l8, sizeof l8);
		if (gd_linea(l8, url, sizeof url, sha) == 1) {
			if (gd_anade(url, c8, NULL, sha, NULL, 0, p) < 0) { snprintf(err, (size_t)cabe, "%s", gd_error); break; }
			puestas++;
		}
		i = ta[j] ? j + 1 : j;
	}
	if (p && !puestas) gd_paq[p].usado = 0;
	if (puestas) {
		char a[120];
		snprintf(a, sizeof a, "%d", puestas);
		gd_serie(p ? "gestdesc: paquete añadido" : "gestdesc: enlace añadido");
		snprintf(aviso_txt, sizeof aviso_txt, "%s %s en la cola%s%s.", a, puestas == 1 ? "descarga puesta" : "descargas puestas",
			 p ? ", en el paquete " : "", p ? gd_paq[p].nombre : "");
		aviso_t = ui_tics();
		/* (lo añadido, elegido) */
		haz_filas();
		for (i = 0; i < n_filas; i++) if (p ? filas[i].paq == p : (!filas[i].paq && filas[i].i == gd_n - 1)) sel = i;
	}
	return puestas > 0 && !err[0];
}
static int dialogo_anadir(const char *inicial437)
{
	static char paq[100], carp[DSC_RUTA];
	int an = 680, al, x, y, f = 0, cur_p = 0, cur_c, nl = 8, id, n, h;
	char err[300], info[200];
	struct suceso e;
	ta[0] = 0;
	ta_cur = ta_arriba = 0;
	if (inicial437) { ta_inserta(inicial437); if (ta_cur && ta[ta_cur - 1] != '\n') ta_inserta("\n"); }
	paq[0] = 0;
	dsc_utf8_a_437(carpeta_def, carp, sizeof carp);
	cur_c = (int)strlen(carp);
	err[0] = 0;
	for (;;) {
		int yy, bx, by;
		if (an > ui_an - 8) an = ui_an - 8;
		nl = ui_al < 560 ? 5 : 8;
		al = 26 + 12 + 36 + nl * 18 + 8 + 26 + 22 + 26 + 8 + 22 + 26 + 8 + 26 + ALTO_BOTON + 22;
		if (al > ui_al - 8) al = ui_al - 8;
		x = (ui_an - an) / 2;
		y = (ui_al - al) / 2;
		if (y < 0) y = 0;
		pinta();
		ui_olvida_zonas();
		caja(x, y, an, al, "Añadir enlaces");
		yy = y + 26 + 10;
		tx(x + 16, yy, "Pegue una o varias direcciones (una por línea; Ctrl+V pega). Detrás de cada una", (an - 32) / 8, C_TINTA);
		tx(x + 16, yy + 18, "puede ir su huella SHA-256: «http://servidor/archivo.zip  9f86d0...»", (an - 32) / 8, C_TINTA);
		yy += 40;
		pinta_ta(x + 16, yy, an - 32, nl, f == 0);
		ui_zona(10, x + 16, yy, an - 32, nl * 18 + 8);
		yy += nl * 18 + 12;
		n = cuenta_enlaces(info, sizeof info, &h);
		if (!info[0]) {
			if (!n) snprintf(info, sizeof info, "Aún no hay ninguna dirección.");
			else snprintf(info, sizeof info, "%d %s%s%s.", n, n == 1 ? "dirección" : "direcciones",
				      h ? (h == 1 ? ", 1 con huella SHA-256" : ", con huellas SHA-256") : "",
				      n > 1 ? " (irán juntas, en un paquete)" : "");
			tx(x + 16, yy, info, (an - 32) / 8, C_SUAVE);
		} else txn(x + 16, yy, info, (an - 32) / 8, C_ROJO);
		yy += 26;
		tx(x + 16, yy + 4, n > 1 ? "Nombre del paquete:" : "Nombre del paquete (si quiere):", 40, C_TINTA);
		pinta_campo(x + 16 + 32 * 8, yy, an - 32 - 32 * 8, paq, cur_p, f == 1);
		ui_zona(11, x + 16 + 32 * 8, yy, an - 32 - 32 * 8, 24);
		yy += 34;
		tx(x + 16, yy + 4, "Carpeta:", 20, C_TINTA);
		bx = x + an - 16 - ui_ancho_boton(L("Elegir..."));
		pinta_campo(x + 16 + 10 * 8, yy, bx - 8 - (x + 16 + 10 * 8), carp, cur_c, f == 2);
		ui_zona(12, x + 16 + 10 * 8, yy, bx - 8 - (x + 16 + 10 * 8), 24);
		boton_en(3, bx, yy - 2, "Elegir...", 0, f == 3);
		yy += 34;
		if (err[0]) txn(x + 16, yy, err, (an - 32) / 8, C_ROJO);
		by = y + al - ALTO_BOTON - 14;
		bx = x + an - 16 - ui_ancho_boton("Cancelar") - 8 - ui_ancho_boton(L("Añadir"));
		bx += boton_en(4, bx, by, "Añadir", 1, f == 4) + 8;
		boton_en(5, bx, by, "Cancelar", 0, f == 5);
		/* (mientras, las descargas siguen) */
		for (;;) {
			if (ui_suceso(&e, 0)) break;
			gd_atiende();
			sc(SC_DORMIR, 3, 0, 0);
		}
		if (e.clase == EV_CERRAR) return 0;
		if (e.clase == EV_TAMANO) { ui_an = (int)e.a; ui_al = (int)e.b; continue; }
		id = 0;
		if (e.clase == EV_RATON_BAJA) {
			id = ui_en_zona((int)e.a, (int)e.b);
			if (id == 10) { f = 0; continue; }
			if (id == 11) { f = 1; continue; }
			if (id == 12) { f = 2; continue; }
		}
		if (e.clase == EV_TECLA) {
			uint32_t k = e.a;
			err[0] = 0;
			if (k == T_ESC) return 0;
			if (k == T_TAB) { f = (f + 1) % 6; continue; }
			if (k == T_MAYUS_TAB) { f = (f + 5) % 6; continue; }
			if (f == 0) { ta_tecla(k, e.c); continue; }
			if (f == 1) { if (ES_INTRO(k)) id = 4; else { campo_tecla(paq, sizeof paq, &cur_p, k); continue; } }
			else if (f == 2) { if (ES_INTRO(k)) id = 4; else { campo_tecla(carp, sizeof carp, &cur_c, k); continue; } }
			else if (ES_INTRO(k) || k == ' ') id = f;
			else continue;
		}
		if (id == 3) {
			if (elige_carpeta(carp, sizeof carp)) cur_c = (int)strlen(carp);
			f = 2;
		}
		if (id == 5) return 0;
		if (id == 4) {
			int l = (int)strlen(carp);
			while (l > 3 && carp[l - 1] == '\\') carp[--l] = 0;
			if (l < 2 || carp[1] != ':') { snprintf(err, sizeof err, "La carpeta tiene que ir con su unidad (por ejemplo C:\\DESCARGA)."); f = 2; continue; }
			if (l == 2) { strcat(carp, "\\"); cur_c = 3; }
			if (!es_carpeta437(carp)) {
				char c8[DSC_RUTA], q[DSC_RUTA + 100];
				dsc_437_a_utf8(carp, c8, sizeof c8);
				snprintf(q, sizeof q, "La carpeta %s no existe. ¿Hacerla?", c8);
				if (pregunta("Añadir enlaces", q, "Hacerla", "No", NULL) != 0) continue;
				if (!dsc_haz_carpeta(c8)) { snprintf(err, sizeof err, "No se puede hacer la carpeta (¿existe la de encima?)."); continue; }
			}
			if (anade_lo_pegado(paq, carp, err, sizeof err)) return 1;
		}
	}
}

/* =============================================================================
 *  Lo que llega: las .ENT (el Navegador, la consola) y el portapapeles
 * ============================================================================= */
static void mira_entradas(void)
{
	char c437[DSC_RUTA], r[DSC_RUTA + 20], *t;
	uint32_t m, k;
	struct entrada e;
	static char nombres[16][13];
	int n = 0, i;
	dsc_utf8_a_437(carpeta_motor, c437, sizeof c437);
	m = sc(SC_ABRIR, (uint32_t)c437, PARA_LEER, 0);
	if (ES_ERROR(m)) return;
	while (n < 16) {
		k = sc(SC_ENTRADA, m, (uint32_t)&e, 0);
		if (ES_ERROR(k) || k != 1) break;
		e.nombre[12] = 0;
		{
			int l = (int)strlen(e.nombre);
			if (l > 4 && e.nombre[0] == 'G' && !strcmp(e.nombre + l - 4, ".ENT")) strcpy(nombres[n++], e.nombre);
		}
	}
	sc(SC_CERRAR, m, 0, 0);
	if (!n) return;
	t = malloc(DSC_URL * 3 + 2000);
	if (!t) return;
	for (i = 0; i < n; i++) {
		snprintf(r, sizeof r, "%s\\%s", carpeta_motor, nombres[i]);
		/* (GD-7) una entrada mayor que el búfer no se lee cortada (sería otra
		 * dirección u otra ruta): se rechaza, y se dice */
		int largo = dsc_largo(r);
		if (largo >= DSC_URL * 3 + 2000 - 1) {
			snprintf(aviso_txt, sizeof aviso_txt, "No se ha podido poner en la cola lo que han mandado: la entrada es demasiado grande");
			aviso_t = ui_tics();
			gd_serie("gestdesc: una entrada (.ENT) demasiado grande: rechazada, no se lee cortada");
		} else if (largo > 0 && dsc_lee_todo(r, t, DSC_URL * 3 + 2000) > 0) {
			int k = gd_entrada(t);
			if (k >= 0) snprintf(aviso_txt, sizeof aviso_txt, "Nueva descarga en la cola: %s", gd_nombre(gd[k]));
			else snprintf(aviso_txt, sizeof aviso_txt, "No se ha podido poner en la cola lo que han mandado: %s", gd_error);
			aviso_t = ui_tics();
		}
		dsc_borra(r);
	}
	free(t);
}

static uint32_t firma(const char *t)
{
	uint32_t h = 2166136261u;
	for (; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u;
	return h;
}
static int ya_en_lista(const char *url)
{
	int i;
	for (i = 0; i < gd_n; i++) if (!strcmp(gd[i]->url, url)) return 1;
	return 0;
}
/* ¿se ha copiado una dirección? (cada segundo, si se vigila) */
static int mira_portapapeles(int solo_firma)
{
	uint32_t n = sc(SC_PORTAPAPELES, 2, 0, 0), h;
	char l8[DSC_URL * 2], url[DSC_URL], sha[80];
	int i;
	if (ES_ERROR(n) || n == 0 || n >= sizeof pp_todo) return 0;
	n = sc(SC_PORTAPAPELES, 1, (uint32_t)pp_todo, sizeof pp_todo - 1);
	if (ES_ERROR(n)) return 0;
	pp_todo[n] = 0;
	h = firma(pp_todo);
	if (h == pp_firma) return 0;
	pp_firma = h;
	if (solo_firma) return 0;
	/* la primera línea que sea una dirección y no esté ya */
	i = 0;
	while (pp_todo[i]) {
		int j = i, k;
		char l4[DSC_URL];
		while (pp_todo[j] && pp_todo[j] != '\n' && pp_todo[j] != '\r') j++;
		k = j - i < (int)sizeof l4 - 1 ? j - i : (int)sizeof l4 - 1;
		memcpy(l4, pp_todo + i, (size_t)k);
		l4[k] = 0;
		dsc_437_a_utf8(l4, l8, sizeof l8);
		if (gd_linea(l8, url, sizeof url, sha) == 1 && !ya_en_lista(url)) {
			snprintf(pp_url, sizeof pp_url, "%s", url);
			pp_hay = 1;
			gd_serie("gestdesc: portapapeles: se ofrece una dirección");
			return 1;
		}
		i = pp_todo[j] ? j + 1 : j;
	}
	return 0;
}

/* =============================================================================
 *  Lo que se hace (botones, teclas, el menú)
 * ============================================================================= */
static void abre_carpeta(void)
{
	char c[DSC_RUTA], c4[DSC_RUTA];
	int i = sel_item(), p = sel_paq(), k;
	if (i >= 0) gd_carpeta_de(gd[i], c, sizeof c);
	else if (p) { for (k = 0; k < gd_n && gd[k]->paq != p; k++) ; if (k < gd_n) gd_carpeta_de(gd[k], c, sizeof c); else snprintf(c, sizeof c, "%s", carpeta_def); }
	else snprintf(c, sizeof c, "%s", carpeta_def);
	dsc_utf8_a_437(c, c4, sizeof c4);
	if (ES_ERROR(sc(SC_LANZAR_SUELTO, (uint32_t)"\\EQUIPO.BIN", (uint32_t)c4, 0))) snprintf(aviso_txt, sizeof aviso_txt, "No se puede abrir Mi equipo en %s.", c);
	else snprintf(aviso_txt, sizeof aviso_txt, "Abierta la carpeta %s (en Mi equipo).", c);
	aviso_t = ui_tics();
	gd_serie("gestdesc: abre la carpeta");
}
static void quitar(void)
{
	int i = sel_item(), p = sel_paq(), k, medias = 0;
	char q[400];
	if (p) {
		int n = 0;
		for (k = 0; k < gd_n; k++) if (gd[k]->paq == p) { n++; if (gd[k]->est != GD_HECHA) medias++; }
		snprintf(q, sizeof q, "¿Quitar de la lista el paquete «%s» (%d %s)?%s", gd_paq[p].nombre, n, n == 1 ? "descarga" : "descargas",
			 medias ? " Lo acabado se queda en el disco; lo bajado a medias se borra." : " Los archivos se quedan en el disco.");
		if (pregunta("Quitar", q, "Quitar", "No", NULL) != 0) return;
		gd_quita_paquete(p);
		return;
	}
	if (i < 0) return;
	if (gd[i]->est != GD_HECHA && gd[i]->est != GD_CANCELADA) {
		snprintf(q, sizeof q, "¿Quitar «%s» de la lista? Lo bajado a medias se borra.", gd_nombre(gd[i]));
		if (pregunta("Quitar", q, "Quitar", "No", NULL) != 0) return;
	}
	gd_quita(i);
}
static void espacio(void)
{
	if (puede('p')) a_todas(gd_pausa, 'p');
	else if (puede('r')) a_todas(gd_reanuda, 'r');
	else if (puede('i')) a_todas(gd_reintenta, 'i');
}
static void mueve(int arriba_)
{
	int p = sel_paq(), i = sel_item(), k;
	gd_item *it = i >= 0 ? gd[i] : 0;
	if (!gd_mueve(i, p, arriba_)) return;
	/* (la elegida sigue siendo la misma: ahora está en otro sitio) */
	haz_filas();
	for (k = 0; k < n_filas; k++)
		if ((p && filas[k].paq == p) || (!p && !filas[k].paq && gd[filas[k].i] == it)) sel = k;
	gd_serie(arriba_ ? "gestdesc: sube en la cola" : "gestdesc: baja en la cola");
}
static const unsigned limites[] = { 0, 64, 128, 256, 512, 1024, 2048, 5120, 10240 };
static void menu_limite(void)
{
	ui_menu(rb[B_LIMITE].x, rb[B_LIMITE].y + ALTO_BOTON, L("Sin límite|64 KB/s|128 KB/s|256 KB/s|512 KB/s|1 MB/s|2 MB/s|5 MB/s|10 MB/s"), 0, M_LIMITE);
}
static void menu_opciones(void)
{
	ui_menu(rb[B_OPCIONES].x, rb[B_OPCIONES].y + ALTO_BOTON, L("Pausar todo|Reanudar todo|-|Quitar las acabadas de la lista|-|Abrir la carpeta de las descargas"), 0, M_OPCIONES);
}
static void menu_fila(int x, int y)
{
	uint32_t g = 0;
	if (!puede('p')) g |= 1;
	if (!puede('r')) g |= 2;
	if (!puede('c')) g |= 4;
	if (!puede('i')) g |= 8;
	if (sel_item() < 0) g |= 64;
	ui_menu(x, y, L("Pausar|Reanudar|Cancelar|Reintentar|-|Abrir la carpeta|Copiar la dirección|-|Subir en la cola|Bajar en la cola|-|Quitar de la lista"), g, M_FILA);
}
static void haz(int id)
{
	switch (id) {
	case B_ANADIR: dialogo_anadir(NULL); break;
	case B_PAUSAR: a_todas(gd_pausa, 'p'); break;
	case B_REANUDAR: a_todas(gd_reanuda, 'r'); break;
	case B_CANCELAR: a_todas(gd_cancela, 'c'); break;
	case B_REINTENTAR: a_todas(gd_reintenta, 'i'); break;
	case B_QUITAR: quitar(); break;
	case B_CARPETA: abre_carpeta(); break;
	case B_SUBIR: mueve(1); break;
	case B_BAJAR: mueve(0); break;
	case B_MENOS: if (gd_simultaneas > 1) { gd_simultaneas--; gd_sucio = 1; } break;
	case B_MAS: if (gd_simultaneas < 4) { gd_simultaneas++; gd_sucio = 1; } break;
	case B_LIMITE: menu_limite(); break;
	case B_VIGILA:
		gd_vigila = !gd_vigila;
		gd_sucio = 1;
		if (!gd_vigila) pp_hay = 0;
		else mira_portapapeles(1);	/* (lo que ya estaba copiado no se ofrece) */
		break;
	case B_OPCIONES: menu_opciones(); break;
	case B_PP_SI:
		if (pp_hay) {
			int k = 0, n = 0;
			/* con varias direcciones copiadas, el cuadro (como paquete); con una, a la cola */
			for (k = 0; pp_todo[k]; k++) if (pp_todo[k] == '\n') n++;
			pp_hay = 0;
			if (n >= 1 && strchr(pp_todo, '\n') && strchr(pp_todo, '\n')[1]) dialogo_anadir(pp_todo);
			else if (gd_anade(pp_url, carpeta_def, NULL, NULL, NULL, 0, 0) < 0) { snprintf(aviso_txt, sizeof aviso_txt, "%s", gd_error); aviso_t = ui_tics(); }
			else { snprintf(aviso_txt, sizeof aviso_txt, "Puesta en la cola: %s", pp_url); aviso_t = ui_tics(); haz_filas(); sel = n_filas - 1; }
		}
		break;
	case B_PP_NO: pp_hay = 0; break;
	case B_SC_ARRIBA: arriba_lista -= 3; if (arriba_lista < 0) arriba_lista = 0; if (sel >= arriba_lista + vis_filas) sel = arriba_lista + vis_filas - 1; break;
	case B_SC_ABAJO: arriba_lista += 3; if (sel < arriba_lista) sel = arriba_lista < n_filas ? arriba_lista : n_filas - 1; break;
	}
}
static void elegido_menu(uint32_t et, uint32_t op)
{
	int k;
	if (op == SIN_ELEGIR) return;
	if (et == M_LIMITE && op < sizeof limites / sizeof limites[0]) {
		gd_limite = limites[op];
		gd_sucio = 1;
		{
			char t[60];
			texto_limite(t, sizeof t);
			snprintf(aviso_txt, sizeof aviso_txt, "Límite de velocidad: %s (entre todas las que bajan a la vez).", t);
			aviso_t = ui_tics();
			snprintf(t, sizeof t, "gestdesc: límite %u KB/s", gd_limite);
			gd_serie(t);
		}
	}
	if (et == M_OPCIONES) {
		switch (op) {
		case 0: for (k = 0; k < gd_n; k++) if (gd_se_puede(k, 'p')) gd_pausa(k); break;
		case 1: for (k = 0; k < gd_n; k++) if (gd_se_puede(k, 'r')) gd_reanuda(k); break;
		case 3: for (k = gd_n; k-- > 0;) if (gd[k]->est == GD_HECHA || gd[k]->est == GD_CANCELADA) gd_quita(k); break;
		case 5: sel = -1; abre_carpeta(); break;
		}
	}
	if (et == M_FILA) {
		switch (op) {
		case 0: haz(B_PAUSAR); break;
		case 1: haz(B_REANUDAR); break;
		case 2: haz(B_CANCELAR); break;
		case 3: haz(B_REINTENTAR); break;
		case 5: haz(B_CARPETA); break;
		case 6:
			if (sel_item() >= 0) {
				char u4[DSC_URL];
				int n = dsc_utf8_a_437(gd[sel_item()]->url, u4, sizeof u4);
				sc(SC_PORTAPAPELES, 0, (uint32_t)u4, (uint32_t)n);
				mira_portapapeles(1);	/* (no se ofrece lo que se copia aquí) */
				snprintf(aviso_txt, sizeof aviso_txt, "Dirección copiada.");
				aviso_t = ui_tics();
			}
			break;
		case 8: haz(B_SUBIR); break;
		case 9: haz(B_BAJAR); break;
		case 11: haz(B_QUITAR); break;
		}
	}
}

/* el orden del tabulador: la lista y los botones que se pueden pulsar */
static void tabula(int adelante)
{
	static const int orden[] = { 0, B_ANADIR, B_PAUSAR, B_REANUDAR, B_CANCELAR, B_REINTENTAR, B_QUITAR, B_CARPETA, B_SUBIR, B_BAJAR,
				     B_MENOS, B_MAS, B_LIMITE, B_VIGILA, B_OPCIONES, B_PP_SI, B_PP_NO };
	int n = (int)(sizeof orden / sizeof orden[0]), k, j;
	for (k = 0; k < n && orden[k] != foco; k++) ;
	if (k == n) k = 0;
	for (j = 0; j < n; j++) {
		k = (k + (adelante ? 1 : n - 1)) % n;
		if (orden[k] == 0) break;
		if ((orden[k] == B_PP_SI || orden[k] == B_PP_NO) && !pp_hay) continue;
		if (!apagado[orden[k]]) break;
	}
	foco = orden[k];
}

static void tecla(uint32_t k, uint32_t mods)
{
	if (k == T_TAB) { tabula(1); return; }
	if (k == T_MAYUS_TAB) { tabula(0); return; }
	if (k == 22) { mira_portapapeles(1); dialogo_anadir(pp_todo[0] ? pp_todo : NULL); return; }	/* Ctrl+V */
	if (k == 14 || k == T_INSERT) { dialogo_anadir(NULL); return; }	/* Ctrl+N, Insert */
	if (k == T_ESC) { if (pp_hay) pp_hay = 0; else foco = 0; return; }
	if (foco) {
		if (ES_INTRO(k) || k == ' ') { int f = foco; haz(f); if (f >= B_PP_SI && f <= B_PP_NO) foco = 0; }
		else if (k == T_DERECHA) tabula(1);
		else if (k == T_IZQUIERDA) tabula(0);
		else if (k == T_ABAJO || k == T_ARRIBA) foco = 0;
		return;
	}
	/* en la lista */
	if (k == T_ARRIBA && (mods & MOD_CONTROL)) { mueve(1); return; }
	if (k == T_ABAJO && (mods & MOD_CONTROL)) { mueve(0); return; }
	if (k == T_ARRIBA && sel > 0) sel--;
	else if (k == T_ABAJO && sel < n_filas - 1) sel++;
	else if (k == T_RE_PAG) { sel -= vis_filas; if (sel < 0) sel = 0; }
	else if (k == T_AV_PAG) { sel += vis_filas; if (sel >= n_filas) sel = n_filas - 1; }
	else if (k == T_INICIO) sel = n_filas ? 0 : -1;
	else if (k == T_FIN) sel = n_filas - 1;
	else if (k == ' ') espacio();
	else if (k == T_SUPR) quitar();
	else if (ES_INTRO(k)) { if (sel_paq()) { gd_paq[sel_paq()].abierto = !gd_paq[sel_paq()].abierto; gd_sucio = 1; } else if (sel_item() >= 0) abre_carpeta(); }
	else if ((k == T_IZQUIERDA || k == T_DERECHA) && sel_paq()) { gd_paq[sel_paq()].abierto = k == T_DERECHA; gd_sucio = 1; }
	else if (k == T_IZQUIERDA && sel_item() >= 0 && gd[sel_item()]->paq) {
		/* (en una del paquete, Izquierda va a su cabecera) */
		int p = gd[sel_item()]->paq, f;
		for (f = 0; f < n_filas; f++) if (filas[f].paq == p) sel = f;
	}
}

/* el ratón en la lista: la fila (o -1) */
static int fila_en(int x, int y)
{
	int y0 = lista_y + (pp_hay ? 38 : 0) + ALTO_FILA, f;
	if (x < 8 || x >= 8 + ancho_lista || y < y0 || y >= y0 + vis_filas * ALTO_FILA) return -1;
	f = arriba_lista + (y - y0) / ALTO_FILA;
	return f < n_filas ? f : -1;
}

/* =============================================================================
 *  GESTDESC /COLA dirección [carpeta] (la orden DESCARGA de la consola)
 * ============================================================================= */
static void escribe(const char *t8)
{
	char t[DSC_URL + 600];
	int n = dsc_utf8_a_437(t8, t, sizeof t);
	sc(SC_ESCRIBIR, (uint32_t)t, (uint32_t)n, 0);
}
static int modo_cola(char *a)
{
	char url4[DSC_URL], url8[DSC_URL * 2], c4[DSC_RUTA], c8[DSC_RUTA], t[DSC_URL + DSC_RUTA + 300], u[DSC_URL], sha[80];
	char *p = a, *q;
	int n, r;
	while (*p == ' ') p++;
	for (q = p; *q && *q != ' '; q++) ;
	n = (int)(q - p);
	/* (nada se recorta en silencio: una dirección cortada sería otra) */
	if (n >= (int)sizeof url4 - 1) { escribe("DESCARGA: la dirección es demasiado larga.\n"); return 1; }
	memcpy(url4, p, (size_t)n);
	url4[n] = 0;
	dsc_437_a_utf8(url4, url8, sizeof url8);
	if (gd_linea(url8, u, sizeof u, sha) != 1) {
		escribe("Uso: DESCARGA http[s]://servidor/camino [carpeta]\n  La pone en la cola del gestor de descargas (Descargas). Sin carpeta, a la de las descargas.\n  (DESCARGAR dirección [archivo] la baja aquí, sin el gestor.)\n");
		return 1;
	}
	/* la carpeta: entre comillas o lo que quede; sin unidad, la de trabajo */
	while (*q == ' ') q++;
	c4[0] = 0;
	if (*q) {
		char *f;
		if (*q == '"') { q++; f = strchr(q, '"'); if (f) *f = 0; }
		n = (int)strlen(q);
		while (n > 0 && q[n - 1] == ' ') q[--n] = 0;
		if (q[0] && q[1] == ':') snprintf(c4, sizeof c4, "%s", q);
		else {
			uint32_t un = sc(SC_UNIDAD, 0, 0, 0);
			char cw[DSC_RUTA];
			if (q[0] == '\\') snprintf(c4, sizeof c4, "%c:%s", (char)un, q);
			else {
				uint32_t l = sc(SC_CARPETA, (uint32_t)cw, sizeof cw - 1, 0);
				if (ES_ERROR(l)) l = 0;
				cw[l < sizeof cw ? l : sizeof cw - 1] = 0;
				snprintf(c4, sizeof c4, "%c:%s%s%s", (char)un, cw[0] ? cw : "\\", cw[0] && cw[strlen(cw) - 1] != '\\' ? "\\" : "", q);
			}
		}
		n = (int)strlen(c4);
		if (n >= (int)sizeof c4 - 2) { escribe("DESCARGA: la carpeta es demasiado larga.\n"); return 1; }
		while (n > 3 && c4[n - 1] == '\\') c4[--n] = 0;
		if (c4[0] >= 'a' && c4[0] <= 'z') c4[0] = (char)(c4[0] - 32);	/* (la unidad, en mayúscula: «C:\otra») */
		if (!es_carpeta437(c4)) {
			dsc_437_a_utf8(c4, c8, sizeof c8);
			snprintf(t, sizeof t, "DESCARGA: la carpeta %s no existe.\n", c8);
			escribe(t);
			return 1;
		}
		dsc_437_a_utf8(c4, c8, sizeof c8);
	} else if (dsc_carpeta_descargas(c8, sizeof c8)) {
		escribe("DESCARGA: no se puede hacer la carpeta de las descargas.\n");
		return 1;
	}
	r = dsc_al_gestor(u, NULL, c8, 0, NULL, sha[0] ? sha : NULL, NULL);
	if (r < 0) {
		snprintf(t, sizeof t, "DESCARGA: no se ha podido poner en la cola: %s.\n", dsc_ultimo_error());
		escribe(t);
		return 1;
	}
	snprintf(t, sizeof t, "Puesta en la cola del gestor de descargas: %s\n  -> %s\n", u, c8);
	escribe(t);
	if (r == 1) escribe("(El gestor no está abierto: la bajará cuando se abra Descargas en el escritorio.)\n");
	gd_serie("gestdesc: /COLA hecho");
	return 0;
}

/* =============================================================================
 *  El principio
 * ============================================================================= */
int principal(void)
{
	static char args[DSC_URL + DSC_RUTA + 40];
	struct suceso s;
	uint32_t n, alto = sc(SC_DATO, DATO_ALTO_LIBRE, 0, 0), ancho = sc(SC_DATO, DATO_ANCHO_PANTALLA, 0, 0);
	uint32_t t_atiende = 0, t_mira = 0, t_guarda = 0;
	int an, al, pintar = 1;

	n = sc(SC_ARGUMENTOS, (uint32_t)args, sizeof(args) - 1, 0);
	if (ES_ERROR(n)) n = 0;
	args[n < sizeof(args) ? n : sizeof(args) - 1] = 0;
	if (!strncmp(args, "/COLA", 5) || !strncmp(args, "/cola", 5)) return modo_cola(args + 5);

	/* uno solo a la vez (el cerrojo del núcleo: se suelta solo al acabar) */
	n = sc(SC_CERROJO, 0, (uint32_t)DSC_CERROJO_GESTOR, 0);
	if (!ES_ERROR(n) && n != 0) {
		gd_serie("gestdesc: ya hay otro abierto (lo que llegue lo recoge él)");
		return 0;
	}
	if (gd_inicia() || dsc_carpeta(carpeta_motor, sizeof carpeta_motor)) {
		static const char m[] = "gestdesc: no se puede hacer la carpeta de las descargas del usuario\r\n";
		sc(SC_ESCRIBIR, (uint32_t)m, sizeof(m) - 1, 0);
		return 1;
	}
	if (dsc_carpeta_descargas(carpeta_def, sizeof carpeta_def)) snprintf(carpeta_def, sizeof carpeta_def, "%c:\\", hl_letra_sistema());
	gd_carga();

	an = 1180;
	al = 660;
	if (ancho && !ES_ERROR(ancho) && (int)ancho - 40 < an) an = (int)ancho - 40;
	if (alto && !ES_ERROR(alto) && (int)alto - 40 < al) al = (int)alto - 40;
	if (an < 600) an = 600;
	if (al < 400) al = 400;
	if (ui_ventana("Descargas", an, al)) {
		static const char m[] = "gestdesc: no hay escritorio (o no hay memoria para la ventana)\r\n";
		sc(SC_ESCRIBIR, (uint32_t)m, sizeof(m) - 1, 0);
		return 1;
	}
	sc(SC_COLOCAR, ui_v, 0xFFFFFFFFu, 0);
	ui_al_repintar(pinta);
	mira_portapapeles(1);	/* (lo que ya estaba copiado no se ofrece) */
	mira_entradas();
	{
		char t[80];
		snprintf(t, sizeof t, "gestdesc: lista (%d x %d)", an, al);
		gd_serie(t);
	}
	for (;;) {
		int hay, comprobando = 0, k;
		uint32_t ahora, hz;
		if (pintar) pinta();
		pintar = 0;
		hay = ui_suceso(&s, 0);
		ahora = ui_tics();
		hz = ui_hz();
		if (!hay) {
			for (k = 0; k < gd_n; k++) if (gd[k]->est == GD_COMPRUEBA) comprobando = 1;
			if (comprobando || ahora - t_atiende >= hz / 4) {
				t_atiende = ahora;
				if (gd_atiende()) pintar = 1;
			}
			if (ahora - t_mira >= hz) {
				int antes = gd_n;
				t_mira = ahora;
				mira_entradas();
				if (gd_n != antes) pintar = 1;
				if (gd_vigila && !pp_hay && mira_portapapeles(0)) pintar = 1;
				if (aviso_txt[0] && ahora - aviso_t >= 8 * hz) { aviso_txt[0] = 0; pintar = 1; }
			}
			if (gd_sucio && ahora - t_guarda >= 2 * hz) { t_guarda = ahora; gd_guarda(); }
			if (!pintar) sc(SC_DORMIR, comprobando ? 0 : 2, 0, 0);
			continue;
		}
		pintar = 1;
		switch (s.clase) {
		case EV_CERRAR: {
			int baj = 0;
			for (k = 0; k < gd_n; k++) if (gd[k]->est == GD_BAJANDO) baj++;
			if (baj) {
				snprintf(aviso_txt, sizeof aviso_txt, "Parando las descargas (seguirán donde iban al abrir Descargas otra vez)...");
				aviso_t = ui_tics();
				pinta();
			}
			gd_cierra();
			gd_serie("gestdesc: adiós");
			return 0;
		}
		case EV_TAMANO:
			ui_an = (int)s.a;
			ui_al = (int)s.b;
			break;
		case EV_TECLA:
			tecla(s.a, s.c);
			break;
		case EV_RUEDA:
			arriba_lista -= (int8_t)(s.c & 0xFF) * 3;
			if (arriba_lista < 0) arriba_lista = 0;
			if (arriba_lista > n_filas - vis_filas) arriba_lista = n_filas - vis_filas > 0 ? n_filas - vis_filas : 0;
			if (sel < arriba_lista) sel = arriba_lista;
			if (sel >= arriba_lista + vis_filas) sel = arriba_lista + vis_filas - 1;
			break;
		case EV_RATON_BAJA: {
			int x = (int)(int32_t)s.a, y = (int)(int32_t)s.b, id = ui_en_zona(x, y), f;
			if (id) {
				if (id != B_SC_ARRIBA && id != B_SC_ABAJO) foco = 0;
				haz(id);
				break;
			}
			f = fila_en(x, y);
			if (f < 0) break;
			sel = f;
			foco = 0;
			if (s.c & BOTON_DERECHO) { pinta(); menu_fila(x, y); break; }
			if (filas[f].paq && (x < 8 + 24 || (s.c >> 16) >= 2)) { gd_paq[filas[f].paq].abierto = !gd_paq[filas[f].paq].abierto; gd_sucio = 1; break; }
			if (!filas[f].paq && (s.c >> 16) >= 2) abre_carpeta();
			break;
		}
		case EV_MENU:
			elegido_menu(s.b, s.a);
			break;
		default:
			pintar = 0;	/* (el ratón que pasa no cambia nada) */
			break;
		}
	}
}
