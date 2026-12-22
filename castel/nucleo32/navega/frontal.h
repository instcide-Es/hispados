/* frontal.h - NAVEGA.BIN, el Navegador de Hispa-Pentium: lo que se dicen el
 * frontal (frontal.c) y las descargas (descarga.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef FRONTAL_H
#define FRONTAL_H
#include <stdint.h>

struct gui_download_table;
extern struct gui_download_table *frontal_tabla_descargas;
/* la línea de estado (UTF-8): mientras baja una descarga, lo que lleva */
void frontal_aviso_estado(const char *t);
/* la carpeta de las descargas (C:\DESCARGA) */
extern char frontal_descargas[260];
/* (MENÚ-IMAGEN) la próxima descarga viene de «Guardar enlace como...»: se
 * pregunta dónde (con el nombre que dé el servidor). Vale 30 s */
extern int frontal_pregunta;
extern unsigned frontal_pregunta_t;
/* lo guardado, a Escudo (el del sistema); 1 si se le ha dado */
int frontal_escudo(const char *ruta437);
/* (MOTOR) desde cuántos octetos una descarga se deja al motor de las
 * descargas (NAVEGA.INI, «MotorDesde=» en MB; 0: nunca) */
extern unsigned frontal_motor_desde;
/* el cuadro de «Guardar como» del Navegador: el nombre que se propone
 * (UTF-8); en ruta (437) lo elegido. 1 si se ha elegido */
int frontal_guardar_como(const char *titulo8, const char *nombre8, char *ruta, int cabe);
/* de la página 437 (el núcleo: el portapapeles, el teclado) a UTF-8 y al revés */
int frontal_437_a_utf8(const char *t, int n, char *d, int cabe);
int frontal_utf8_a_437(const char *t, int n, char *d, int cabe);
#endif
