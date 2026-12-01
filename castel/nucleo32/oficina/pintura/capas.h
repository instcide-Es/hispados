/* capas.h - Pintura 64 (la Pintura de hoy de Hispa-64, con OFI_HOY): las
 * capas. La imagen es una pila de láminas del mismo tamaño, de abajo
 * arriba, cada una con su nombre, si se ve y su opacidad; se pinta en la
 * activa, y lo que se ve (y lo que se guarda en PNG, JPG, WebP...) es la
 * suma de las visibles. La lámina de la capa activa es P.img (así las
 * herramientas de Pintura 2 no cambian): la de las demás, en la pila.
 *
 * El deshacer (historia.h) cubre las capas: cada paso de los puntos
 * recuerda en qué capa fue (his_capa), y lo de las capas (nueva, borrar,
 * subir, la opacidad...) y lo que cambia el tamaño de todas va en pasos
 * «del documento» (his_documento), con todo lo de las capas comprimido.
 *
 * Se guardan con su capas en OpenRaster (.ORA: un ZIP con un PNG por capa,
 * stack.xml y mergedimage.png; lo leen GIMP, Krita y MyPaint), que es
 * también el formato de la copia de recuperación.
 * Solo con OFI_HOY (Hispa-64 y el anfitrión de Linux).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef PIN_CAPAS_H
#define PIN_CAPAS_H
#include "lamina.h"
#include "texto.h"

#define CAPAS_MAX 32

typedef struct {
	lamina img;		/* (la activa: vacía; la suya es P.img) */
	char nombre[64];
	int visible;
	int opacidad;		/* 0-255 */
	u32 id;			/* (para el deshacer de las que solo cambian de sitio) */
} capa_t;

/* una sola capa, «Fondo», con la P.img de ahora (al empezar, al abrir una
 * imagen de una capa, «Nuevo»): las demás, fuera */
void capas_inicia(void);
void capas_suelta(void);
int capas_n(void);
int capas_activa(void);
const capa_t *capas_capa(int i);
/* la lámina de la capa i (la activa: &P.img) */
lamina *capas_lamina(int i);
/* ¿lo que se ve es P.img tal cual? (una capa visible del todo) */
int capas_simple(void);
/* el punto (x, y) de lo que se ve (todas las visibles, con su opacidad) */
u32 capas_punto(int x, int y);
/* lo que se ve, en una lámina nueva (para guardar, el PDF, el fondo) */
int capas_plana(lamina *d);
/* pasar a otra capa (lo pendiente de las herramientas, ya fijado) */
void capas_elige(int i);

/* lo de las capas (cada una, un paso que se deshace); 1 si se ha hecho */
int capas_nueva(void);
int capas_duplica(void);
int capas_borra(void);
int capas_sube(void);
int capas_baja(void);
int capas_combina_abajo(void);
int capas_aplana(void);
int capas_visible(int i, int si);
int capas_opacidad(int i, int op);
int capas_nombre(int i, const char *n);

/* lo que cambia el tamaño o la forma de la imagen entera, en todas las
 * capas a la vez (girar, voltear, cambiar el tamaño, inclinar, el lienzo,
 * recortar): los A_* de pintura.h; un paso. 1 si se ha hecho */
int capas_aplica_todas(int que, int a, int b, double g, const char *nombre);
/* el lienzo de an x al (lo nuevo: en la de abajo, «fondo»; en las demás,
 * transparente) */
int capas_lienzo(int an, int al, u32 fondo, const char *nombre);

/* OpenRaster: guardar todas las capas en b; leerlas de d (0 si va bien;
 * si no, -1 y el porqué en err). Y una lámina sola como .ORA de una capa */
int capas_ora_escribe(bufer *b);
int capas_ora_lee(const u8 *d, u32 n, char *err, u32 cabe);
int capas_ora_una(bufer *b, const u32 *px, int an, int al);
/* ¿es un OpenRaster? (un ZIP con «mimetype» = image/openraster) */
int capas_es_ora(const u8 *d, u32 n);
/* la imagen de un .ORA ya sumada (mergedimage.png; o las capas sumadas) */
u32 *capas_ora_plana(const u8 *d, u32 n, int *an, int *al, char *err, u32 cabe);

/* la miniatura de la capa i (de lado «t», con cuadros detrás) en l */
void capas_miniatura(void *lienzo_, int i, int x, int y, int t);

#endif
