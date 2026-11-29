/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/ui.h - Hispa-64, etapa 12: lo que ven INSTALAR
 * y ACTUALIZAR, igual en el intérprete (texto: la consola, las opciones con
 * su número) que en el escritorio (una ventana, con las flechas e Intro o
 * el ratón): una pantalla con su título y sus párrafos, elegir una opción,
 * escribir una respuesta, la barra de lo hecho. Lo que pasa, también por la
 * salida (el puerto serie), con «PROGRAMA: ...»: lo miran las pruebas. */
#ifndef UI_H
#define UI_H

void ui_inicia(const char *programa, const char *titulo, int ventana);	/* ventana: 1 en el escritorio */
void ui_pantalla(const char *titulo);		/* una pantalla nueva */
void ui_texto(const char *f, ...);		/* un párrafo */
void ui_aviso(const char *f, ...);		/* un párrafo destacado (lo que se pierde) */
int ui_elige(const char *pregunta, const char **opciones, int n);	/* la elegida (desde 0) o -1 */
int ui_pide(const char *pregunta, char *d, int cabe);	/* 0, o -1 si se deja */
int ui_pide_clave(const char *pregunta, char *d, int cabe);	/* [etapa 13] lo mismo, sin verse (una contraseña) */
void ui_progreso(int tanto, const char *f, ...);	/* de 0 a 100 */
void ui_espera(const char *f, ...);		/* hasta Intro (o un clic en «Aceptar») */
void ui_dice(const char *f, ...);		/* solo por la salida («PROGRAMA: ...») */
void ui_fin(void);
/* [0.13.0, U2] con HISPA_CONFIRMA (arrancado como uid 0 por VENTANAS): pide a
 * VENTANAS la contraseña de un administrador para QUÉ («borrar todo el disco
 * nvme0»); 1 sí, 0 no; -1 si no lo ha arrancado así (no se pregunta) */
int ui_confirma_admin(const char *que);
#endif
