/* icono_pe.h - el icono de un programa de Windows (.EXE, .DLL, .SCR, .CPL),
 * de sus recursos (RT_GROUP_ICON y RT_ICON), o de un .ICO, para el
 * explorador de archivos de Hispa-Pentium (MINIAT /ICONOS: miniat.c).
 *
 * Los archivos pueden venir rotos o hechos a mala idea: todo se lee por
 * trozos acotados (nunca el archivo entero), cada desplazamiento se mira
 * contra lo que mide el archivo restando (sin sumas que den la vuelta), el
 * árbol de recursos se recorre a tres niveles fijos (sin seguir ciclos) y
 * las imágenes, como mucho de 256 x 256.
 *
 * C portable: lo usan MINIAT.BIN (anillo 3 de Hispa-Pentium) y la prueba
 * del anfitrión (prueba_icono.c, con ASan y el «fuzz»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef ICONO_PE_H
#define ICONO_PE_H

/* lo que es el archivo (y lo que se enseña) */
#define ICP_ICONO   0   /* trae su icono: en p32 y p16 */
#define ICP_WINDOWS 1   /* un programa de Windows (PE) sin icono (o con uno que no se lee) */
#define ICP_DOS     2   /* un programa de DOS (MZ sin PE) */
#define ICP_WIN16   3   /* uno de Windows 3.x (NE): el de Windows, sin su icono */
#define ICP_NADA    4   /* no es un programa (o está roto del todo): el de siempre */

/* leer «n» octetos desde «pos» a «b»: los leídos (menos si se acaba) */
typedef unsigned int (*Lee_fn)(void *ctx, unsigned int pos, void *b, unsigned int n);

typedef struct {
	Lee_fn lee;
	void *ctx;
	unsigned int largo;     /* lo que mide el archivo */
} Fuente;

/* el icono del archivo: es_ico, un .ICO (si no, un ejecutable). En p32 (32 x
 * 32) y p16 (16 x 16), los puntos 0xAARRGGBB (A = 0: transparente). Da una
 * de las ICP_... */
int icono_de_archivo(const Fuente *f, int es_ico, unsigned int *p32, unsigned int *p16);

/* lo pide el decodificador de PNG (stb_image en MINIAT, también en la prueba):
 * RGBA de 8 bits, an x al, o NULL */
unsigned char *icono_png(const unsigned char *d, unsigned int n, int *an, int *al);

#endif
