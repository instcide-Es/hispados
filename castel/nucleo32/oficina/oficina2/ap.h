/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/ap.h - los accesorios de Hispa-64
 * (docs/64/HISPA-64.md, «Los accesorios de Hispa-64»): lo común de la
 * Calculadora, el Reloj, el Mapa de caracteres, el Bloc de notas y el Lector
 * de PDF, encima de la biblioteca de la Oficina 64 (oficina/comun: el tema
 * claro u oscuro, la cinta, la letra a la escala, los cuadros):
 *
 *   - la ventana y su lienzo, el tema y la letra de los ajustes de la
 *     oficina (hoy_inicia: los mismos para todos los programas);
 *   - la cinta (con pestañas y botones, o «sencilla»: solo las pestañas y
 *     los rápidos, plegada), el ratón en ella y las órdenes de todos: claro
 *     u oscuro, A− y A+, el menú «☰» y la ayuda;
 *   - un cuadro (ui_cuadro) a la vez, encima de la ventana, con lo que hay
 *     que hacer al cerrarlo; y el aviso y la pregunta de siempre;
 *   - la barra de estado con el aviso de ahora;
 *   - la hora de ahora (la de los tics: en las pruebas del anfitrión, «pasa
 *     N» del guion la adelanta; con OFI_FECHA_FIJA, la del 22/11/2026);
 *   - botones grandes y planos (las teclas de la Calculadora, los del Reloj).
 * Nada se distingue solo por el color: lo elegido va con raya y en negrita,
 * el foco con borde grueso, lo apagado con la letra aclarada.
 */
#ifndef AP_H
#define AP_H
#include <time.h>
#include "so.h"
#include "ui.h"
#include "cinta.h"
#include "hoy.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"

/* las órdenes de todos (los rápidos) */
#define AP_TEMA 0x7F01
#define AP_LETRA_MAS 0x7F02
#define AP_LETRA_MENOS 0x7F03
#define AP_MENU 0x7F04		/* «☰»: el menú del programa */
#define AP_AYUDA 0x7F05
#define AP_PESTANA 0x7F06	/* (ap_raton_cinta: se ha cambiado de pestaña) */
#define AP_ETIQ_MENU 0x7F00	/* la etiqueta de los menús emergentes de «☰» */
#define AP_ETIQ_FUERA 0x7F10	/* la del menú de «»» */
#ifdef OFI_CLASICA
/* (la cara clásica de Hispa-Pentium, ap_clasica.c: las pestañas son los
 * menús desplegables de una barra de menús, como en Pluma 2, y los rápidos
 * la barra de herramientas de debajo) */
#define AP_SALIR 0x7F07		/* «Salir»: como cerrar la ventana */
#define AP_FILA 0x7F08		/* (en los rápidos, con UB_SEPARA: aquí empieza la segunda barra) */
#define AP_OPCION 0x7F20	/* + i: la opción i de A.menu (llega como AP_ETIQ_MENU) */
#define AP_ETIQ_DESPLEGABLE 0x7E40	/* + el número del menú */
#define AP_ETIQ_BARRA_FUERA 0x7F11	/* lo que no cabe en la barra */
/* lo elegido en los menús (SO_MENU): 1 si ya está hecho; si no, el suceso
 * queda como lo espera el programa: AP_ETIQ_FUERA (la pestaña activa y
 * A.fuera_orden), AP_ETIQ_MENU (AP_OPCION), F1 (AP_AYUDA) o SO_CERRAR
 * (AP_SALIR). Va antes que lo demás de SO_MENU */
int ap_menu_suceso(so_suceso *s);
#endif

typedef struct {
	const char *prog;	/* «reloj» (para lo que dice y las copias) */
	const char *nombre;	/* «Reloj» (el título) */
	int v;			/* la ventana */
	lienzo l;
	int sucio;		/* hay que pintar */
	int sale;
	ui_cinta cinta;
	int con_cinta;
	int c_encima, c_pulsado, c_encima_p, c_encima_r, c_pulsado_r;
	int fuera_orden[64];
	const char *ayuda_encima;	/* lo que dice la barra de estado con el ratón encima */
	ui_cuadro *cuadro;		/* el abierto (o NULL) */
	void (*al_cerrar)(int id);	/* lo que se hace al cerrarlo */
	void (*al_cambiar)(void);	/* (cada suceso del cuadro: las listas que mandan) */
	char aviso[300];
	const char *menu;	/* las opciones de «☰» («Acerca de|...») */
} ap_estado;
extern ap_estado A;

/* «--oscuro» o «--claro» en los argumentos: ese tema esta vez (OFI_TEMA) */
void ap_mira_args(const char *args);
/* lo primero: el tema y la letra, la ventana (an x al, a la escala de la
 * letra) y su lienzo. 0 si no se puede */
int ap_inicia(const char *prog, const char *nombre, int an, int al);
void ap_fin(void);
/* la ventana ha cambiado de tamaño */
void ap_tamano(int an, int al);
/* lo pintado, a la pantalla */
void ap_muestra(void);
/* el suceso siguiente: espera sin plazo si no hay nada que pintar, o hasta
 * «ms» milésimas (0: sin plazo). 1 si hay suceso */
int ap_espera(so_suceso *s, u32 ms);

/* ---- la cinta ---- */
/* los rápidos de todos (A−, A+, oscuro, ☰ y la ayuda), al final de r[]: da
 * cuántos hay ahora en r (de «n» antes) */
int ap_rapidos(ui_boton *r, int n);
int ap_cinta_alto(void);
int ap_cinta_pinta(void);	/* da lo alto */
/* el ratón en la cinta: 1 si era suyo; en *id, la orden (o -1; AP_PESTANA
 * si se ha cambiado de pestaña) */
int ap_raton_cinta(const so_suceso *s, int *id);
/* las órdenes de todos: 1 si era una de ellas (AP_TEMA...) */
int ap_orden_comun(int id);
/* el estado de los botones de la cinta (oscuro: encendido) */
void ap_cinta_estado(void);
/* Ctrl+Tab y Ctrl+Mayús+Tab, Alt+letra: la pestaña siguiente. 1 si era */
int ap_tecla_cinta(const so_suceso *s);

/* ---- la barra de estado ---- */
int ap_estado_alto(void);
/* los trozos («a|b|c»: el último, a la derecha); con el ratón encima de
 * un botón, su ayuda */
void ap_estado_pinta(const char *trozos);
void ap_avisa(const char *f, ...);

/* ---- los cuadros ---- */
void ap_cuadro_abre(ui_cuadro *q, void (*f)(int id));
/* el suceso, para el cuadro si hay uno: 1 si era suyo */
int ap_cuadro_suceso(const so_suceso *s);
void ap_cuadro_pinta(void);
/* un aviso con «Aceptar» */
void ap_aviso_cuadro(const char *titulo, const char *texto);
/* una pregunta con dos o tres botones («&Guardar|&No guardar|Cancelar»):
 * f recibe 0, 1 o 2 (o -1: Esc) */
void ap_pregunta(const char *titulo, const char *texto, const char *botones, void (*f)(int));
/* «Acerca de» (el nombre, lo que hace y la licencia) */
void ap_acerca(const char *que_hace);

/* ---- la hora ---- */
/* los segundos de ahora (UTC, como time()); en el anfitrión, con los «pasa»
 * del guion; con OFI_FECHA_FIJA, desde el 22/11/2026 a las 12:00 (UTC) */
i64 ap_ahora(void);
/* la hora de ahora sin ventana (el vigía del Reloj): empezar a contar; y
 * adelantar el reloj de ap_ahora (las pruebas del vigía) */
void ap_reloj_inicia(void);
void ap_adelanta(i64 segundos);
/* las milésimas de ahora (para el cronómetro) */
u64 ap_ms(void);
/* la hora local (la zona del sistema: TZ) */
void ap_local(i64 t, struct tm *m);
/* la zona del sistema: cuánto va de la hora local a UTC (segundos) */
int ap_desfase(i64 t);

/* ---- los ajustes de cada programa ---- */
/* su carpeta: $HOME/.config/PROG (0700; con OFI_CARPETA, OFI_CARPETA/PROG; sin
 * casa, /tmp/PROG-UID), ya hecha */
const char *ap_carpeta(void);
/* un archivo de su carpeta, entero (de so_pide, acabado en 0; NULL si no hay) */
char *ap_lee(const char *nombre);
/* escribirlo de una vez (a otro y renombrar: nunca a medias). 0 si va bien */
int ap_guarda(const char *nombre, const char *texto, u32 n);
/* el valor de «clave=» de un texto de ajustes (en d; 0 si no está) */
int ap_valor(const char *texto, const char *clave, char *d, u32 cabe);

/* ---- piezas de pintar ---- */
enum { AB_NORMAL, AB_FUERTE, AB_PRINCIPAL, AB_SUAVE };
/* un botón plano y redondeado con su texto (centrado; en negrita si es
 * principal o fuerte): «estilo» AB_*, y lo de ahora */
void ap_boton(lienzo *l, int x, int y, int an, int al, const char *t, int estilo, int encima, int pulsado, int foco, int activo);
/* un texto centrado en (cx), con su línea de base en y */
void ap_centrado(lienzo *l, int cx, int y, const char *t, u32 c, int negrita);
/* texto grande (la cara y el tamaño en puntos); da lo ancho */
int ap_texto_grande(lienzo *l, int x, int y, const char *t, int puntos, u32 c, int negrita);
int ap_ancho_grande(const char *t, int puntos, int negrita);
/* la cara de la DejaVu Sans y la Sans Mono */
int ap_cara_sans(int negrita);
int ap_cara_mono(int negrita);
/* ¿está (x, y) en el rectángulo? */
static inline int ap_en(int x, int y, int rx, int ry, int ran, int ral)
{
	return x >= rx && x < rx + ran && y >= ry && y < ry + ral;
}

#endif
