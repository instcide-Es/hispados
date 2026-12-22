/* nombres.h - SMB.BIN: los nombres de la página 437 de Hispa (la de los
 * programas de Hispa-Pentium) en UTF-16 (la de SMB2, [MS-SMB2] 2.2.13 y
 * [MS-FSCC] 2.1.5) y al revés, y el nombre corto 8+3 de un nombre largo.
 * Es lo mismo que hace el núcleo en nombres.cas (la misma tabla, la de
 * tools/hispa437.py, y la misma regla del nombre corto), pasado a C.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_NOMBRES_H
#define HISPA_SMB_NOMBRES_H
#include "cripto.h"

u16 de_437(u8 c);
u8 a_437(u32 u);			/* '_' si no está */
u8 mayus_437(u8 c);
/* t (de la 437, acabado en 0) en UTF-16 (sin el 0): da cuántas letras, o -1 si no cabe */
int a_utf16(const char *t, u16 *d, int cabe);
/* lo mismo, en octetos (UTF-16LE), con '\' en vez de '/' y sin la barra del principio */
int ruta_utf16(const char *t, u8 *d, int cabe);
/* UTF-16LE (n octetos) a la 437, en d (caben «cabe» con el 0) */
void utf16_a_437(const u8 *u, int n, char *d, int cabe);
/* UTF-8 a la 437 (para lo que llega de mDNS) */
void utf8_a_437(const u8 *u, int n, char *d, int cabe);
/* el nombre corto 8+3 de t (caben 13), como hazcorto de nombres.cas */
void hazcorto(const char *t, char *corto);
int iguales_437(const char *a, const char *b);
/* ¿se puede dar a los programas este nombre de una entrada que da el servidor
 * (UTF-16LE, n octetos)? 0: lleva \ / : * ? " < > |, letras de control, es
 * «.» o «..», está vacío, es demasiado largo o acaba en espacio o punto */
int nombre_vale(const u8 *u, u32 n);
/* (SM-17) ¿lleva alguna letra sin sitio en la 437 (se enseña como «_» sin serlo)? */
int nombre_perdido(const u8 *u, u32 n);
/* (SM-17) lo que hay en una carpeta que se enseña como un nombre dado */
struct casa {
	int literal;		/* hay una entrada que se llama así de verdad */
	int perdidos;		/* cuántas se enseñan así sin llamarse así */
	u32 n_real;		/* el nombre de verdad (UTF-16LE) de la primera de esas */
	u8 real[2 * 255];
};
int casa_lista(const u8 *b, u32 n, const char *comp, struct casa *k);
/* mayúsculas de Unicode para lo de NTOWFv2 (el ASCII y el Latín-1) */
u16 mayus_utf16(u16 c);
#endif
