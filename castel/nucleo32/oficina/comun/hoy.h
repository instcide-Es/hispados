/* hoy.h - la Oficina 64 (la oficina «de hoy» de Hispa-64): lo común de los
 * programas que no es de pintar: los ajustes de cada usuario (el tema claro
 * u oscuro y el tamaño de la letra de la interfaz, en su carpeta), el
 * guardado automático con la recuperación tras un cierre, y dónde están el
 * diccionario y las palabras propias (las mismas para Pluma y Cuentas).
 * Solo con OFI_HOY (Hispa-64 y el anfitrión de Linux): usa POSIX.
 *
 * La carpeta: $HOME/.config/oficina (0700); sin una casa de escribir,
 * /tmp/oficina-UID. Dentro: ajustes.txt, propias.txt y recupera/.
 *
 * El guardado automático no toca nunca el documento: cada programa deja
 * una copia en recupera/PROGRAMA-PID.EXT (en su formato propio, el que no
 * pierde nada) y, al lado, PROGRAMA-PID.inf (de dónde era, su formato y
 * cuándo). Se hace 5 s después del último cambio, o al minuto de cambios
 * seguidos (lo que llegue antes). Se borra al guardar, y al salir sin
 * guardar porque se ha dicho «No». Si el programa se cierra de golpe (un
 * fallo, se va la luz), la copia queda; la próxima vez que se abre el
 * programa (y ya no vive el que la dejó), la ofrece.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_HOY_H
#define OFI_HOY_H
#include "so.h"

/* lo primero del programa: el tema y la letra de los ajustes (o, con
 * OFI_TEMA=claro|oscuro|clasico en el entorno, ese), a la escala de la
 * pantalla. En el anfitrión de Linux, sin OFI_TEMA, el clásico (las pruebas
 * de Hispa-Pentium); con OFI_TEMA=hoy, el de los ajustes. «programa»: «pluma», «cuentas» (para las copias) */
void hoy_inicia(const char *programa);
const char *hoy_programa(void);
/* la carpeta de la oficina («/casa/.config/oficina»), ya hecha */
const char *hoy_carpeta(void);
/* el tema (TEMA_HOY_CLARO u OSCURO) y la letra (puntos; 0: la de la
 * pantalla): ponerlos y guardarlos */
void hoy_pon_tema(int tema);
void hoy_pon_letra(int puntos);
int hoy_letra(void);
int hoy_letra_actual(void);	/* la que se usa ahora (puntos) */

/* el diccionario de español: el primero que haya de los sitios de Hispa-64
 * (/DICCIO.DAT, el de la unidad; /sistema/oficina/DICCIO.DAT) o del
 * anfitrión ($PLUMA_DICCIO); y el archivo de las palabras propias */
int hoy_carga_diccionario(void);
const char *hoy_propias(void);
/* lee las propias (orto_propias_poner) y guarda una nueva (orto_propia + el archivo) */
void hoy_lee_propias(void);
int hoy_anade_propia(const u32 *pal, u32 n);

/* ---- el guardado automático ---- */
/* dónde se deja la copia de este programa (recupera/pluma-123.PLU) */
const char *rec_copia(const char *ext);
/* apunta de qué es la copia que se acaba de dejar (el documento: «» si es
 * nuevo) y lo da por hecho para esa versión */
void rec_apunta(const char *original, int formato, const char *titulo, u32 version);
/* borra la copia de este programa (al guardar, o al salir sin guardar) */
void rec_quita(void);
/* cuánto falta para la copia siguiente, en milésimas: 0 ya; 0xFFFFFFFF
 * nada que copiar (sin cambios, o lo de ahora ya está guardado o copiado).
 * «version» la del documento; «guardada» la de la última vez que se guardó */
u32 rec_plazo(u32 version, u32 guardada);

/* una copia que quedó de otra vez (de un proceso que ya no está) */
typedef struct {
	char copia[600];	/* el archivo de la copia */
	char inf[600];
	char original[600];	/* de dónde era («» si era nuevo) */
	char titulo[200];
	char cuando[40];	/* «hoy a las 11:32», «el 28/11 a las 9:05» */
	int formato;
} rec_pendiente;
/* la primera que haya de este programa; 1 si hay */
int rec_busca(rec_pendiente *r);
/* quedarse con ella (pasa a ser la copia de este programa: si se vuelve a
 * cerrar de golpe, no se pierde) */
void rec_toma(rec_pendiente *r, const char *ext);
/* tirarla */
void rec_descarta(const rec_pendiente *r);

#endif
