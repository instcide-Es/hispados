/* avisa.h - la Oficina 64 (y los accesorios de Hispa-64): las
 * notificaciones. Hasta que el protocolo de VENTANAS las sepa pintar él
 * (un globo abajo a la derecha, la lista de las de hoy en la barra, «No
 * molestar»: docs/64/HISPA-64.md, plan de los programas, sección 3), una
 * notificación es una ventana pequeña y propia, centrada: un icono (de una
 * forma: la campana, el reloj de arena, la exclamación), el título en
 * negrita, el texto y hasta dos botones; suena (SONAR con AVISO.WAV, y otra
 * vez cada pocos segundos si se pide) y el título de la ventana lo dice
 * también, para quien no la oiga. Vale para un programa con su ventana
 * abierta y para uno sin ella (el vigía de las alarmas del Reloj).
 * Solo con OFI_HOY (Hispa-64 y el anfitrión): el tema de hoy, ya puesto.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_AVISA_H
#define OFI_AVISA_H
#include "so.h"
#include "lienzo.h"

enum { AVISO_CAMPANA, AVISO_ARENA, AVISO_EXCLAMA };

/* la notificación: espera hasta que se pulse un botón (0 o 1), se cierre
 * (-1) o pasen «segundos» (-2; 0: sin plazo). Con «insiste», el sonido otra
 * vez cada 5 s (hasta 12 veces). b2 puede ser NULL */
int avisa(int icono, const char *titulo, const char *texto, const char *b1, const char *b2, int segundos, int insiste);

/* los iconos, para quien los quiera en su ventana (lado: puntos) */
void avisa_icono(lienzo *l, int icono, int x, int y, int lado, u32 tinta, u32 fondo);

/* el sonido del aviso, una vez */
void avisa_suena(void);

#endif
