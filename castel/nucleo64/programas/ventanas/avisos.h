/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/avisos.h - Hispa-64: el protocolo de las
 * notificaciones (los avisos de abajo a la derecha: «Correo nuevo de Ana»,
 * «Dentro de 15 minutos: reunión»), entre los programas (comun64/avisa.c) y
 * el escritorio (VENTANAS, ventanas/avisos_v.c), como hv.h: por memoria
 * compartida (/dev/shm/hispa-avisos, que hace VENTANAS al arrancar) con un
 * cerrojo y un contador de cambios; para despertar a VENTANAS, el futex
 * «aviso» de hv_control.
 *
 * Cada aviso lleva un icono (de una tinta: el sobre, el calendario, la
 * campana, el escudo; se ve por la forma, no por el color), el título, el
 * texto, hasta dos botones y lo que se hace con cada uno y con un clic en
 * el aviso: una orden que VENTANAS lanza como el usuario («/AGENDA=--pospon=
 * UID=10»), así el botón vale aunque el programa que avisó ya no esté.
 * Un aviso «fijo» (las citas) se queda hasta que se pulsa; los otros se van
 * solos a los 8 segundos. Los de hoy quedan en la lista (el icono de la
 * campana de la barra) hasta que se borran.
 */
#ifndef AVISOS_H
#define AVISOS_H
#include <stdint.h>

#define AV_NOMBRE "/hispa-avisos"
#define AV_MAGIA 0x31415648u		/* «HVA1» */
#define AV_MAX 24			/* los de hoy (los más viejos se van) */

enum { AV_LIBRE, AV_NUEVO, AV_VISTO, AV_QUITADO };
enum { AV_IC_CAMPANA, AV_IC_SOBRE, AV_IC_CALENDARIO, AV_IC_ESCUDO, AV_IC_INFO, AV_IC_N };

typedef struct {
	uint32_t estado;		/* AV_* */
	uint32_t id;			/* (sube; 0 no es ninguno) */
	int32_t pid;			/* quien lo ha pedido */
	uint32_t uid;			/* de quién es (solo se le enseña a él) */
	uint32_t icono;			/* AV_IC_* */
	uint32_t fijo;			/* no se va solo */
	int64_t cuando;			/* time() de cuando llegó */
	char programa[32];		/* «Correo», «Agenda» */
	char clave[64];			/* (si no está vacía) uno nuevo con la misma clave sustituye al de antes */
	char titulo[96];
	char texto[240];
	char boton[2][32];		/* «Posponer 10 min», «Abrir» («» si no hay) */
	char orden[3][200];		/* la de cada botón y la del clic en el aviso («» nada) */
} av_aviso;

typedef struct {
	uint32_t magia, version;
	volatile uint32_t cerrojo;	/* (hv_toma y hv_suelta) */
	volatile uint32_t cambio;	/* sube con cada cambio */
	uint32_t siguiente;		/* el id del siguiente */
	uint32_t no_molestar;		/* 1: no salen (quedan en la lista) */
	av_aviso a[AV_MAX];
} av_zona;
#endif
