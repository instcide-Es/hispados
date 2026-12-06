/* tp.h - (TABLETA) el teclado en pantalla de Hispa-Pentium (TECLADO.BIN):
 * lo que pide al núcleo (tecladop.cas, las llamadas 260 a 263, y la 174 de
 * los ajustes). tp_pentium.c lo hace con int 0x80; tp_anfitrion.c, en
 * Linux, para las pruebas (prueba.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef TP_H
#define TP_H
#include "so.h"

/* el estado (la 261): d[24] (tecladop.cas, estado()) */
enum {
	TP_VERSION, TP_CAMPO, TP_CX, TP_CY, TP_CAN, TP_CAL, TP_PAN, TP_PAL, TP_TABLETA, TP_FISICO,
	TP_FORZADO, TP_OCULTAR, TP_CAMPOS, TP_LETRA, TP_ABAJO, TP_GIRO, TP_VISIBLE, TP_TECLAS_FISICAS,
	TP_VENTANA_CAMPO, TP_DEDO, TP_N = 24
};
int tp_estado(int d[TP_N]);
/* una tecla al programa del campo: la letra en la 437 de Hispa o una TECLA_
 * del núcleo (0x100 y más) */
int tp_teclea(u32 k);
/* la ventana del teclado: hacerla (su número), enseñarla o no, otro alto */
int tp_ventana_nueva(int alto);
void tp_ventana_ve(int si);
void tp_ventana_alto(int alto);
/* un ajuste del Panel de control (la 174, solo leer) */
u32 tp_ajuste(u32 k);

/* las teclas del núcleo (consola.cas) */
#define TP_RETROCESO 8
#define TP_INTRO 10
#define TP_TAB 9
#define TP_MAYUS_TAB 0x10F	/* (TAB, 0.8.19) TECLA_MAYÚS_TAB */
#define TP_IZQUIERDA 0x14B
#define TP_DERECHA 0x14D

/* los ajustes (preferencias.cas) */
#define TP_AJ_LETRA 34
#define TP_AJ_CORRECTOR 35
#define TP_AJ_AUTOCORRIGE 36

#endif
