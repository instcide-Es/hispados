/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina_ed.h - el editor de las láminas, el
 * mismo para Presentaciones y Publicaciones: la página en la mesa (a la
 * medida de la ventana o con zoom), elegir un objeto (con su marco grueso y
 * sus ocho tiradores: una forma, no solo un color), moverlo y cambiarle el
 * tamaño con el ratón o las flechas, que se pegue a los bordes y al centro
 * de la página, a las guías y a los demás objetos (con la raya que lo
 * enseña), escribir dentro (el cursor, elegir con el ratón y con Mayús,
 * Intro, Tab y Mayús+Tab para el nivel), cortar, copiar y pegar, deshacer
 * sin límite (las fotos de o64_pila) y la versión para el guardado
 * automático. */
#ifndef LAMINA_ED_H
#define LAMINA_ED_H
#include "o64.h"
#include "lamina.h"

typedef struct {
	lam_doc *d;
	int pag;		/* la página que se ve */
	int sel;		/* el objeto elegido (-1 ninguno) */
	int edita;		/* escribiendo en él */
	u32 cur, ancla;		/* el cursor y el otro extremo de lo elegido (en el texto de la cadena) */
	double cur_x;		/* (arriba y abajo: la x que se busca) */
	/* la vista */
	int vx, vy, van, val;
	double esc;
	int ox, oy;
	int zoom;		/* 0: la página entera; si no, en % */
	int desp_y;		/* (con zoom) lo desplazado */
	int opc;		/* LP_GUIAS | LP_MARCOS */
	/* arrastrar */
	int arrastra;		/* 0 nada, 1 mover, 2-9 un tirador, 10 elegir texto, 11 una guía */
	int mx0, my0;
	lam_obj orig;
	int guia;		/* (11) cuál: 0..15 las x, 16..31 las y */
	int pega_v, pega_h;	/* la raya de lo que se pega (-1 ninguna), en la pantalla */
	int encima_tirador;
	/* deshacer y la versión */
	o64_pila pila;
	u32 version;
	int foto_pendiente;
	u32 t_cambio;
	/* qué dice al cambiar (para el programa: la cinta, el título) */
	void (*al_cambiar)(void);
} lam_ed;

void led_inicia(lam_ed *e, lam_doc *d);
/* otro documento (el de antes se suelta fuera); la pila, de cero */
void led_pon_doc(lam_ed *e, lam_doc *d);
void led_vista(lam_ed *e, int x, int y, int an, int al);
void led_pinta(lam_ed *e, lienzo *l);
/* el ratón en la vista: 1 si era suyo */
int led_raton(lam_ed *e, const so_suceso *s);
/* una tecla: 1 si la ha usado */
int led_tecla(lam_ed *e, const so_suceso *s);
/* lo de cambiar el documento: después de cada cambio (la versión, el
 * reparto del texto y la foto de deshacer: al momento, o «luego» si se está
 * escribiendo) */
void led_cambio(lam_ed *e, int luego);
/* la foto pendiente (al dejar de escribir) */
void led_foto(lam_ed *e);
int led_deshacer(lam_ed *e);
int led_rehacer(lam_ed *e);
lam_obj *led_obj(lam_ed *e);
void led_elige(lam_ed *e, int i);
void led_ir(lam_ed *e, int pag);
/* añadir un objeto en el centro de la página (elegido; un cuadro de texto,
 * escribiendo); con la imagen, a lo que quepa con sus proporciones */
lam_obj *led_anade(lam_ed *e, int tipo, int forma);
int led_anade_imagen(lam_ed *e, const char *ruta);
void led_borra(lam_ed *e);
void led_copia(lam_ed *e, int cortar);
void led_pega(lam_ed *e);
void led_duplica(lam_ed *e);
/* el texto elegido (o el objeto entero si no se escribe): el estilo */
void led_estilo(lam_ed *e, int que, int valor);
enum { LE_NEGRITA, LE_CURSIVA, LE_SUBRAYADO, LE_ALIN, LE_VALIN, LE_VINETAS, LE_NIVEL, LE_TAM, LE_COLOR, LE_RELLENO, LE_BORDE, LE_GROSOR,
       LE_AL_FRENTE, LE_AL_FONDO, LE_SIN_RELLENO };
void led_familia(lam_ed *e, const char *f);
/* para las pruebas: lo que dice del elegido */
void led_dice(lam_ed *e, const char *prog);
/* ¿está escribiendo? */
static inline int led_escribiendo(const lam_ed *e)
{
	return e->edita && e->sel >= 0;
}
#endif
