/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/correo64/correo64.h - Correo 64: lo que comparten las
 * piezas de Hispa-64 del Correo (so_correo64.c, principal64.c y la ventana
 * de hoy), sin nada de so.h (vale con los dos so.h: el del Correo y el de la
 * oficina). */
#ifndef CORREO64_H
#define CORREO64_H
#include <stdint.h>

#define CORREO64_VERSION "1.1.0"
#define CORREO64_PROGRAMA "Correo 1.1.0 (Hispa-64)"

/* $HOME/.config/NOMBRE (0700, hecha), o /tmp/NOMBRE-UID sin casa: 0 si va */
int c64_carpeta_config(const char *nombre, char *d, int cabe);
/* los argumentos de antes (para el motor) */
extern char *c64_args;
/* la última conexión no se hizo por un certificado de una autoridad que no
 * se conoce (se puede ofrecer «Confiar en este certificado») */
extern int c64_cert_desconocido;
/* el portapapeles de VENTANAS (lo pone la ventana; sin ventana, nada) */
int c64_al_portapapeles(const char *t, uint32_t n);
char *c64_del_portapapeles(uint32_t *n);

/* las partes del programa */
int correo_orden(char *linea);			/* orden.c del motor */
int c64_bandeja(void);				/* bandeja64.c: mirar sin ventana y avisar */
int c64_ventana(int argc, char **argv);		/* ventana64.c: la ventana de hoy */
#endif
