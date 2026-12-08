/* hispa/modulo.h - (CAPA-BSD) la ficha de un MÓDULO DE CONTROLADOR (.HBD):
 * un controlador traído de BSD, compilado sin tocar, que el servicio de su
 * clase (SONIDO.BIN para el sonido) carga cuando encuentra uno de sus
 * aparatos. El formato, en bsd/LEEME.md.
 *
 * Un .HBD es un ELF de 32 bits reubicable (lo que deja «ld -r»): el
 * controlador y esta ficha, en la sección «.hispa.modulo». La capa lee la
 * ficha SIN cargar el módulo (los identificadores no llevan reubicaciones)
 * para emparejarlo con lo que hay en el PCI.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_MODULO_H_
#define _HISPA_MODULO_H_
#include <sys/types.h>
#include <sys/device.h>

#define HBD_MAGIA 0x44534248u		/* «HBSD» */
#define HBD_ABI 1			/* cambia si la capa deja de valer para los módulos de antes */
#define HBD_SONIDO 1
#define HBD_RED 2
#define HBD_WIFI 3
#define HBD_MAX_IDS 40
#define HBD_CUALQUIERA 0xFFFF		/* en «producto»: todos los de ese fabricante */

/* lo que se sabe del controlador (ficha.banderas) */
#define HBD_AVISOS_EXACTOS 1		/* (sonido) avisa una vez por cada bloque acabado, sin perder ninguno aunque se le sondee tarde */

struct hbd_id { u_int16_t fabricante, producto; };
struct hbd_ficha {
	u_int32_t magia, abi, clase, n_ids;
	char nombre[16];		/* «autri» */
	char origen[80];		/* de dónde viene: sistema, versión y archivo */
	char licencia[24];		/* «BSD-2-Clause» */
	char firmware[64];		/* los archivos que pide a \\HISPA\\FIRMWARE, o vacío */
	struct hbd_id ids[HBD_MAX_IDS];
	u_int32_t banderas;
	struct cfdriver *cd;		/* (estos tres, ya con el módulo cargado) */
	const struct cfattach *ca;
	/* (sonido, opcional: lo pone la ficha, no el controlador) por dónde va
	 * la tarjeta, en octetos desde el principio del anillo, leído del
	 * aparato; 0 si no hay: entonces la capa lo calcula (bsd/audio.c) */
	u_int32_t (*posicion)(void *);
};

#define HISPA_MODULO_BSD(nombre_, clase_, origen_, licencia_, firmware_, banderas_, cd_, ca_, posicion_, ...)	\
	const struct hbd_ficha hispa_modulo_ficha __attribute__((section(".hispa.modulo"), used)) = {	\
		.magia = HBD_MAGIA, .abi = HBD_ABI, .clase = (clase_),					\
		.n_ids = sizeof((struct hbd_id[]){__VA_ARGS__}) / sizeof(struct hbd_id),		\
		.nombre = nombre_, .origen = origen_, .licencia = licencia_, .firmware = firmware_,	\
		.ids = {__VA_ARGS__}, .banderas = (banderas_), .cd = (cd_), .ca = (ca_),		\
		.posicion = (posicion_) }
#endif
