/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/eq.h - Hispa-64, ARCHIVOS (EQUIPO): lo que
 * comparten la ventana (equipo.c), el dibujo (eq_pinta.c) y lo que se hace
 * (eq_hace.c). Ver equipo.c para lo que hace el programa. */
#ifndef EQ_H
#define EQ_H
#include "so.h"
#include "lienzo.h"
#include "letras.h"
#include "texto.h"
#include "ui.h"
#include "tema.h"
#include "hoy.h"
#include "piezas.h"
#include "ops.h"

#define MAX_PEST 12
#define MAX_HIST 32
#define MAX_VOL 32
#define MAX_TR 8
#define MAX_DESHACER 24

/* dónde está una pestaña */
enum { L_CARPETA, L_EQUIPO, L_PAPELERA, L_BUSCAR };
enum { V_ICONOS, V_LISTA, V_DETALLES };

typedef struct {
	int lugar;
	char ruta[RUTA];		/* (L_CARPETA; y L_BUSCAR: dónde se busca) */
	char hist[MAX_HIST][RUTA];	/* las de antes («Atrás») */
	int lug_hist[MAX_HIST];
	int n_hist, pos_hist;		/* pos_hist: la de ahora en hist */
	lista l;			/* lo que hay */
	int *vis, n_vis;		/* lo que se ve (filtrado y ordenado): índices de l */
	char filtro[256];		/* lo escrito en Buscar (en la carpeta) */
	int vista, orden, desc;
	int desp;			/* lo corrido hacia abajo (puntos) */
	int foco, ancla;		/* (en vis) */
	int error;			/* el errno de leerla (0 bien) */
	u64 firma;			/* para ver si ha cambiado */
	busqueda *bu;			/* (L_BUSCAR) */
	int bu_visto;
} pestana;

/* lo que se puede deshacer */
enum { D_MOVER, D_PAPELERA, D_COPIAR, D_CARPETA_NUEVA, D_RENOMBRAR };
typedef struct {
	int clase;
	int n;
	char **de, **a;
} deshacer;

/* las zonas del foco del teclado */
enum { Z_LISTA, Z_BUSCA, Z_RUTA, Z_RENOMBRA };

/* lo que hay donde está el ratón (para encima, pulsar y soltar) */
enum {
	EN_NADA, EN_PESTANA, EN_PESTANA_CERRAR, EN_PESTANA_NUEVA, EN_BOTON, EN_MIGA, EN_RUTA, EN_BUSCA,
	EN_LATERAL, EN_LATERAL_EXPULSAR, EN_ENTRADA, EN_VACIO, EN_CABECERA, EN_VOLUMEN, EN_VOLUMEN_EXPULSAR,
	EN_TRABAJO_CANCELAR, EN_AVISO_CERRAR, EN_DESP, EN_PREVIA, EN_AVISO_BOTON
};
typedef struct {
	int que, cual;
} sitio;

/* los botones de la barra */
enum { B_ATRAS, B_ADELANTE, B_SUBIR, B_REFRESCAR, B_ICONOS, B_LISTA, B_DETALLES, B_PREVIA, B_MENU, B_N };

/* los sitios de la barra lateral */
enum { S_CASA, S_DOCUMENTOS, S_DESCARGAS, S_IMAGENES, S_MUSICA, S_VIDEOS, S_PAPELERA, S_EQUIPO, S_N };

typedef struct {
	int v;				/* la ventana */
	lienzo L;
	int an, al;
	int sucio;
	pestana *P[MAX_PEST];
	int np, pa;
	volumen vol[MAX_VOL];
	int nvol;
	trabajo *tr[MAX_TR];
	int ntr;
	u32 tr_t0[MAX_TR];
	deshacer dh[MAX_DESHACER];
	int ndh;
	campo busca, ruta, renombra;
	int zona;
	int renombra_i;			/* (en vis) */
	int previa;			/* el panel de la vista previa */
	sitio encima, pulsado;
	int raton_x, raton_y, botones;
	int pulsado_x, pulsado_y, pulsado_mods;
	int arrastra;			/* 1: arrastrando archivos; 2: el recuadro; 3: el tirador */
	int banda_x0, banda_y0;		/* (el recuadro, en coordenadas de la lista con lo corrido) */
	int desp0;
	sitio soltar;			/* dónde se soltaría */
	/* el aviso de arriba (con forma: icono y texto, no solo color) */
	char aviso[400];
	int aviso_ic;
	u32 aviso_hasta;
	char aviso_boton[64];
	int aviso_accion;
	/* la papelera, ¿con algo? */
	int papelera_llena;
	/* el cuadro abierto */
	ui_cuadro *cuadro;
	void (*al_cerrar)(int id);
	trabajo *preguntando;
	/* las medidas (eq_pinta.c) */
	int h_pest, h_barra, h_aviso, w_lat, h_est, w_prev, h_cab;
	int lx, ly, lan, lal;		/* la lista */
	int celda_an, celda_al, columnas;
	/* lo de las pruebas */
	int dice_sitios;
	/* el menú contextual: lo elegido al abrirlo */
	int menu_i;
	char menu_ruta[RUTA];
	int menu_vol;
	/* la vista previa */
	char previa_ruta[RUTA];
	u32 *previa_px;
	int previa_an, previa_al;
	char *previa_txt;
} equipo;

extern equipo E;

#define PA (E.P[E.pa])

/* eq_pinta.c */
void eq_mide(void);
void eq_pinta(void);
sitio eq_que_hay(int x, int y);
int eq_entrada_en(int x, int y);	/* (en vis) o -1 */
void eq_rect_entrada(int i, int *x, int *y, int *an, int *al);	/* (en la ventana) */
int eq_alto_total(void);
void eq_ve_foco(void);
const char *eq_titulo_lugar(const pestana *p, char *d, u32 cabe);
int eq_icono_sitio(int s);
const char *eq_nombre_sitio(int s);
int eq_sitio_ruta(int s, char *d);	/* la ruta de un sitio de la barra lateral; 0 si no hay */
void eq_dice_sitios(void);

/* eq_hace.c */
void eq_ve(pestana *p, int lugar, const char *ruta, int a_historia);
void eq_recarga(pestana *p);
void eq_filtra(pestana *p);
void eq_abre_entrada(int i, int otra_pestana);
void eq_abre_con(int i);
int eq_elegidos(char ***rutas);		/* las rutas de lo elegido (malloc); cuántas */
void eq_suelta_rutas(char **r, int n);
void eq_copia(int cortar);
void eq_pega(const char *destino);
void eq_papelera(int del_todo);
void eq_renombra_empieza(int i);
void eq_renombra_acaba(int vale);
void eq_carpeta_nueva(int archivo);
void eq_propiedades(int i);
void eq_deshace(void);
void eq_suelta_en(sitio s, int copiar);
void eq_expulsa(int vol);
void eq_restaura(void);
void eq_vacia_papelera(void);
void eq_trabajos(void);			/* mira cómo van (y sus preguntas) */
void eq_lanza(const char *prog, const char *archivo);
void eq_avisa(int icono, const char *t);
void eq_avisa_boton(int icono, const char *t, const char *boton, int accion);
void eq_aviso_accion(int a);
void eq_cuadro(ui_cuadro *q, void (*f)(int id));
void eq_lee_volumenes(void);
void eq_menu_contexto(int x, int y, int i);
void eq_menu_eleccion(u32 etiqueta, int op);
void eq_previa_pon(void);
int eq_dentro_de(const char *a, const char *b);
void eq_pestana_nueva(int lugar, const char *ruta);
void eq_pestana_cierra(int k);
void eq_elige_todo(int si);
void eq_mueve_foco(int nuevo, int mayus, int ctrl);

/* las etiquetas de los menús */
enum { M_ENTRADA = 0x4501, M_VACIO, M_VOLUMEN, M_PRINCIPAL, M_ORDEN, M_PAPELERA, M_PESTANA };

#endif
