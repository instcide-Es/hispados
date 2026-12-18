/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/latencia_v.h - Hispa-64: lo que mide VENTANAS
 * de cada vuelta del escritorio, para «ESCRITORIO LATENCIA» (latencia_v.c;
 * docs/64/HISPA-64.md, sección 85). */
#ifndef LATENCIA_V_H
#define LATENCIA_V_H

/* las partes de una vuelta (las marcas con nombre) */
enum {
	LAT_COLA,		/* esperando el procesador (lo dice el núcleo: la llamada 680) */
	LAT_LEER,		/* el teclado, el ratón y los programas */
	LAT_HUECOS,		/* las ventanas de los programas de antes */
	LAT_CONFIRMA,		/* las contraseñas que piden los de administrador */
	LAT_AVISOS,		/* las notificaciones */
	LAT_CAMARA,		/* la cámara */
	LAT_GRABAR,		/* grabar discos */
	LAT_FONDO,		/* los programas de fondo de la sesión */
	LAT_CAPTURA,		/* la captura de pantalla */
	LAT_BARRA,		/* la batería, el Wi-Fi y el reloj */
	LAT_ESCRITORIO,		/* pintar el tapiz, la barra, los menús y el puntero */
	LAT_VENTANAS,		/* pintar las ventanas de los programas (y cuál, aparte) */
	LAT_VOLCAR,		/* copiar a la pantalla (FBIO_HISPA_COPIA) */
	LAT_N
};

void lat_inicia(void (*di)(const char *, ...));
void lat_empieza(void);			/* VENTANAS se despierta: empieza la vuelta */
void lat_marca(int parte);		/* lo que va desde la marca anterior, a «parte» */
void lat_programa(const char *titulo, int pid);	/* lo de la marca anterior: pintar su ventana */
/* la última tecla o clic y quién la recibe. [L-1] «que» es «una tecla» o «un
 * clic»: nunca qué tecla. Con «secreta» (la pantalla de entrada: las
 * contraseñas, «como administrador», bloquear), ni la ventana ni el proceso */
void lat_entrada(const char *que, const char *ventana, int pid, int secreta);
void lat_acaba(void);
/* [revisión de Claude 1] con 1 (ventanas=titulos, depuración), el informe del
 * registro lleva los títulos; si no, va sin ellos (lo que se le contesta a
 * uid 0 sí los lleva) */
void lat_titulos(int si);			/* se acaba la vuelta */
int lat_fd(void);			/* el socket de las consultas (para poll), o -1 */
void lat_mira(void);			/* contesta a ESCRITORIO LATENCIA */
/* el informe, en una línea larga. [L-1] Con «completo» (uid 0 o el propio
 * escritorio), los títulos de las ventanas y los procesos; sin él (0), ni
 * títulos ni quién tenía el procesador (pueden ser de otro usuario); con 2,
 * los procesos sin los títulos (el registro, fuera de la depuración) */
int lat_informe(char *d, int cabe, int completo);

#endif
