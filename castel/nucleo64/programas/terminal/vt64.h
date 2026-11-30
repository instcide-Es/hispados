/* vt64.h - Hispa-64, el TERMINAL: el emulador de xterm-256color de cada
 * pestaña (vt64.c). Sale del de SSH.BIN de Hispa-Pentium 0.8.16
 * (castel/nucleo32/ssh/vt.c: lo que se entiende es lo mismo: lo que piden
 * Ink —la interfaz de Claude Code—, htop, vim, less, mc y tmux), con lo que
 * pide un terminal de hoy con pestañas:
 *  - una estructura por pestaña (sin nada estático) y de cualquier tamaño;
 *  - lo que sube por arriba se guarda (el desplazamiento largo: 10.000
 *    líneas, cada una sin los blancos del final) y se ve, se busca y se
 *    copia; cada línea sabe si sigue en la de abajo (la envolvió el ancho)
 *    para copiarla entera;
 *  - el dibujo lo hace el TERMINAL con la letra del sistema a escala
 *    (terminal.c); aquí, solo las celdas y los colores (dos paletas: la del
 *    tema claro y la del oscuro, con el contraste medido);
 *  - el ratón de los programas (1000, 1002, 1003 y 1006) se manda.
 * C portable, sin llamadas al sistema: lo prueba el anfitrión
 * (pruebas_terminal.sh, con vt64_prueba.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef VT64_H
#define VT64_H
#include <stdint.h>

#define VT_MAX_COLS 1000
#define VT_MAX_FILAS 500
#define VT_HISTORIA 10000	/* las líneas que se guardan de lo que sube */

/* los colores de una celda: VT_DEF (el de siempre), un índice (0-255) con
 * VT_IDX, o un RGB con VT_RGB */
#define VT_DEF 0
#define VT_IDX 0x01000000u
#define VT_RGB 0x02000000u

#define VT_NEGRITA 1
#define VT_TENUE 2
#define VT_CURSIVA 4
#define VT_SUBRAYA 8
#define VT_PARPADEO 16
#define VT_INVERSO 32
#define VT_OCULTO 64
#define VT_TACHADO 128
#define VT_ANCHA 256		/* la primera mitad de una letra ancha */
#define VT_SEGUNDA 512		/* la segunda mitad (no se pinta sola) */

struct vt_celda { uint32_t c, fg, bg; uint16_t at; };

/* una línea de lo que ha subido: n celdas (sin los blancos del final) */
struct vt_linea {
	struct vt_celda *c;
	uint16_t n;
	uint8_t sigue;		/* la envolvió el ancho: sigue en la de abajo */
};

struct vt {
	int cols, filas;
	struct vt_celda *p, *alt;	/* la pantalla y la otra (cols * filas) */
	uint8_t *sigue, *sigue_alt;	/* (por fila) la envolvió el ancho */
	uint8_t *sucia;			/* (por fila) hay que pintarla */
	uint8_t *tabs;			/* (por columna) */
	int cx, cy, envolver, arriba, abajo;
	uint32_t fg, bg;
	uint16_t at;
	int s_cx, s_cy, s_envolver; uint32_t s_fg, s_bg; uint16_t s_at; int s_g0;	/* DECSC */
	int cursor_visible, forma_cursor;	/* 0-6 de DECSCUSR */
	int teclas_app, teclado_app, autoenvolver, origen, insertar, alterna;
	int pegado, foco, sincro, raton, raton_sgr;	/* 2004, 1004, 2026, 1000/1002/1003, 1006 */
	int g0_lineas;			/* ESC ( 0 */
	/* lo que se está leyendo */
	int estado, npar, par[24], sub[24], privado, inter;
	uint32_t utf_v; int utf_falta;
	char osc[512]; int nosc;
	uint32_t ultima;		/* la última letra (REP) */
	/* lo que hay que contestar (lo manda el programa) */
	char resp[256]; int nresp;
	char titulo[128]; int titulo_nuevo;
	uint32_t campana;
	/* los colores: los de siempre y los 16 (los del tema) */
	uint32_t tinta, fondo;
	const uint32_t *paleta;		/* 16 colores */
	int celda_an, celda_al;		/* (lo que mide una celda en puntos: CSI 14/16 t) */
	/* lo que ha subido: un anillo de hist_max líneas */
	struct vt_linea *hist;
	int hist_max, hist_ini, hist_n;
	uint64_t quitadas;		/* las que se han tirado del principio (para numerar las líneas) */
	uint32_t cambios;		/* sube con cada cambio (para la búsqueda) */
};

int vt_inicia(struct vt *t, int cols, int filas, int historia);	/* 0, o -1 sin memoria */
int vt_tamano(struct vt *t, int cols, int filas);	/* 0, o -1 sin memoria (se queda como estaba) */
void vt_entra(struct vt *t, const uint8_t *d, uint32_t n);
void vt_libre(struct vt *t);
void vt_borra_historia(struct vt *t);
uint32_t vt_rgb(const struct vt *t, uint32_t c, int es_fondo);
int vt_ancho(uint32_t c);		/* 0, 1 o 2 columnas */

/* las líneas, numeradas desde la primera que se guardó (las que se han
 * tirado cuentan: así el número de una línea no cambia al subir): la
 * primera que hay es vt_primera, y la fila y de la pantalla es
 * vt_primera + hist_n + y. vt_linea_de da sus celdas (y cuántas, y si
 * sigue en la de abajo); NULL si no está */
uint64_t vt_primera(const struct vt *t);
uint64_t vt_total(const struct vt *t);		/* la siguiente a la última */
const struct vt_celda *vt_linea_de(const struct vt *t, uint64_t l, int *n, int *sigue);
/* el texto (UTF-8) de [l0, c0) a [l1, c1) (c1 sin incluir), con «\n» entre
 * líneas que no siguen y sin los blancos del final de cada una; da los
 * octetos (sin el 0), y si no cabe, lo que quepa */
int vt_texto(const struct vt *t, uint64_t l0, int c0, uint64_t l1, int c1, char *d, int cabe);

/* una tecla a lo que manda un xterm: «c» es la letra (Unicode) o una de
 * VT_T_*; «mods» VT_M_*; da los octetos en o (caben 16) */
#define VT_M_MAYUS 1
#define VT_M_ALT 2
#define VT_M_CTRL 4
enum { VT_T_ARRIBA = 0x110000, VT_T_ABAJO, VT_T_DERECHA, VT_T_IZQUIERDA, VT_T_INICIO, VT_T_FIN, VT_T_INSERT, VT_T_SUPR,
       VT_T_REPAG, VT_T_AVPAG, VT_T_F1, VT_T_TAB_ATRAS = VT_T_F1 + 12, VT_T_INTRO, VT_T_RETROCESO, VT_T_ESC, VT_T_TAB };
int vt_tecla(const struct vt *t, uint32_t c, int mods, char *o);
/* lo pegado (UTF-8), con los corchetes si el programa los ha pedido: a o
 * (caben n + 12); los saltos de línea, como Intro (\r) */
int vt_pega(const struct vt *t, const char *d, int n, char *o);
/* el ratón para el programa (si lo ha pedido: t->raton): boton 0 izquierdo,
 * 1 central, 2 derecho, 64/65 la rueda arriba/abajo, 32 + b moviendo;
 * suelta: 1 al soltar; col y fila desde 0. Da los octetos en o (caben 32),
 * o 0 si no hay que mandar nada */
int vt_raton(const struct vt *t, int boton, int suelta, int col, int fila, int mods, char *o);
#endif
