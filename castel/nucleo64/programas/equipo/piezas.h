/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/piezas.h - Hispa-64: las piezas comunes de
 * ARCHIVOS (EQUIPO) y AJUSTES, encima de la biblioteca de la oficina
 * (oficina/comun: lienzo, letras, ui y el tema de hoy, tema.h):
 *
 *   - los iconos del sistema, de una tinta y un acento (carpeta, cada clase
 *     de archivo con su dibujo y, en grande, su extensión escrita; los
 *     discos, la memoria USB, la tarjeta, la casa, la Papelera...), que en
 *     el oscuro se dan la vuelta solos;
 *   - un campo de una línea (UTF-8, con la ñ, @ y \ del teclado español,
 *     elegir con Mayús y el ratón, copiar y pegar);
 *   - un botón, un interruptor (con «Sí»/«No» escrito: no solo el color),
 *     un deslizador (con su número), una barra de progreso (con el tanto
 *     por ciento escrito) y la fila de la barra lateral (lo elegido, en
 *     negrita y con una raya del acento a la izquierda).
 *
 * Nada se distingue solo por el color (Carlos es daltónico): lo elegido
 * lleva forma (raya, negrita, borde grueso) y lo de cada icono, su dibujo.
 * Todo se mide con la letra de la interfaz (ui_esc): crece con la escala.
 */
#ifndef PIEZAS_H
#define PIEZAS_H
#include "so.h"
#include "lienzo.h"
#include "ui.h"

/* ---- los iconos del sistema ---- */
enum {
	PI_CARPETA, PI_CARPETA_ABIERTA, PI_ARCHIVO, PI_TEXTO, PI_DOCUMENTO, PI_HOJA, PI_PDF, PI_IMAGEN,
	PI_MUSICA, PI_VIDEO, PI_COMPRIMIDO, PI_PROGRAMA, PI_WEB, PI_CODIGO,
	PI_CASA, PI_DOCUMENTOS, PI_DESCARGAS, PI_IMAGENES, PI_MUSICA_C, PI_VIDEOS, PI_PAPELERA, PI_PAPELERA_LLENA,
	PI_EQUIPO, PI_DISCO, PI_USB, PI_TARJETA, PI_SISTEMA, PI_EXPULSAR, PI_BUSCAR,
	PI_ATRAS, PI_ADELANTE, PI_SUBIR, PI_REFRESCAR, PI_VISTA_ICONOS, PI_VISTA_LISTA, PI_VISTA_DETALLES,
	PI_MENU, PI_MAS, PI_CERRAR, PI_ORDEN_ARRIBA, PI_ORDEN_ABAJO,
	/* (AJUSTES) las secciones */
	PI_PANTALLA, PI_RED, PI_WIFI, PI_SONIDO, PI_RELOJ, PI_TECLADO, PI_USUARIOS, PI_ENERGIA, PI_ACTUALIZA, PI_ACERCA,
	PI_ASPECTO, PI_RATON, PI_N
};
/* el icono en (x, y), de lado t; apagado: más claro. «ext» (o NULL): la
 * extensión que se escribe en la hoja de los archivos (si cabe: t >= 40) */
void pi_icono(lienzo *l, int icono, int x, int y, int t, int apagado, const char *ext);

/* ---- un campo de una línea ---- */
typedef struct {
	char t[1024];
	int cur, ancla;		/* en octetos */
	int desp;		/* lo que se ha corrido a la izquierda (puntos) */
	int foco;
	const char *pista;	/* lo que se lee en gris si está vacío («Buscar») */
	int secreto;		/* (las contraseñas) se ve un punto por letra */
	int x, y, an, al;	/* (lo pone cm_pinta) */
} campo;
void cm_pon(campo *c, const char *t);	/* el texto, todo elegido */
void cm_pinta(lienzo *l, campo *c, int x, int y, int an, int al);
/* una tecla para el campo: 1 si ha cambiado el texto, 2 si solo el cursor,
 * 0 si no es para él (Intro, Esc, Tab, arriba y abajo no lo son) */
int cm_tecla(campo *c, const so_suceso *s);
/* el ratón: pulsar (y doble clic: la palabra; triple: todo) y arrastrar */
void cm_raton(campo *c, int x, int veces, int arrastra);
int cm_dentro(const campo *c, int x, int y);

/* ---- los botones y lo demás (dan lo que miden de ancho) ---- */
/* un botón con texto (y un icono PI_*, o -1); principal: el del acento;
 * en *rx (si no es NULL), su rectángulo */
int pz_boton(lienzo *l, int x, int y, int al, int icono, const char *t, int principal, int encima, int apagado);
int pz_boton_ancho(int icono, const char *t, int al);
/* un botón cuadrado, solo con el icono */
void pz_boton_icono(lienzo *l, int x, int y, int lado, int icono, int encima, int apagado, int activo);
/* el interruptor, con «Sí» o «No» escrito al lado */
int pz_interruptor(lienzo *l, int x, int y, int encendido, int foco, int apagado);
int pz_interruptor_ancho(void);
/* el deslizador (de 0 a max) con el número a la derecha («70 %») */
void pz_deslizador(lienzo *l, int x, int y, int an, int v, int max, const char *unidad, int foco);
/* el valor del deslizador con el ratón en xr (dentro de x, an) */
int pz_deslizador_valor(int x, int an, int xr, int max);
/* la barra de progreso (de 0 a 1000), con el texto encima a la derecha */
void pz_progreso(lienzo *l, int x, int y, int an, int al, int milesimas);
/* una fila de la barra lateral: elegida (negrita y la raya), encima; da lo alto */
int pz_lateral(lienzo *l, int x, int y, int an, int icono, const char *t, int elegida, int encima, int sangria);
int pz_alto_lateral(void);
/* el texto recortado con «…» a lo que cabe (en d) */
void pz_recorta(const char *t, char *d, u32 cabe, int an, int negrita);
/* la tarjeta (un rectángulo redondeado con borde) */
void pz_tarjeta(lienzo *l, int x, int y, int an, int al, int elegida, int encima);

/* el recorte (x, y, an, al) dentro del que ya hay (en g, el de antes, para volver) */
void pz_recorta_zona(lienzo *l, int x, int y, int an, int al, int *g);
void pz_recorte_vuelve(lienzo *l, const int *g);

/* ---- tamaños y fechas, en español ---- */
void pz_tamano(u64 n, char *d, u32 cabe);		/* «1,2 MB», «340 octetos» */
void pz_fecha(i64 t, char *d, u32 cabe);		/* «hoy, 11:32», «ayer, 9:05», «28/11/2026 9:05» */

#endif
