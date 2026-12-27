/* miniat.h - (FONDOS) lo que comparten miniat.c y tapiz.c dentro de
 * MINIAT.BIN: las llamadas al núcleo, la memoria (que crece hacia delante,
 * con su tope) y stb_image (que está en miniat.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef MINIAT_H
#define MINIAT_H

/* las llamadas al núcleo que usa tapiz.c, con sus tipos (así se prueba en el
 * anfitrión, prueba/prueba_tapiz.c, con otras de mentira) */
unsigned int mt_abrir(const char *ruta);                 /* la 7, para leer: el manejador o un error */
unsigned int mt_leer(unsigned int m, void *d, unsigned int n);
unsigned int mt_largo(unsigned int m);
void mt_cerrar(unsigned int m);
unsigned int mt_dato(unsigned int n);                    /* la 15 */
void mt_escribe(const char *t, unsigned int n);          /* la 1: a la pantalla */
void mt_serie(const char *t, unsigned int n);            /* la 61: al puerto serie */
unsigned int mt_pon_tapiz(unsigned int an, unsigned int al, const unsigned int *puntos);   /* la 172, a = 1 */
unsigned int mt_origen_tapiz(const char *ruta);          /* la 172, a = 2 */
/* hasta dónde llega ahora la memoria del programa */
unsigned int mt_fin_memoria(void);
/* hasta dónde puede llegar (0: sin tope): pasado, malloc da NULL */
void mt_tope(unsigned int tope);
void mt_vuelve(unsigned int marca);                       /* la memoria, otra vez hasta ahí */
/* 1 si algún malloc no ha podido (para decir «no hay memoria» y no «imagen mala») */
int mt_sin_memoria(void);
unsigned char *mt_descodifica(const unsigned char *d, unsigned int n, int *an, int *al, int *comp, int pide);
int mt_info(const unsigned char *d, unsigned int n, int *an, int *al, int *comp);

/* MINIAT /TAPIZ RUTA (tapiz.c): da el código de salida */
int tapiz(const char *args);

#endif
