/* perdidos.h - SMB.BIN: (SM-17) abrir por un nombre de la página 437 lo que
 * en el servidor lleva letras que no están en ella (perdidos.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA_SMB_PERDIDOS_H
#define HISPA_SMB_PERDIDOS_H
#include "smb2.h"

/* los modos de crea() (servicio.c): los que crean, los que solo leen; el
 * resto toca lo que ya está (escribir, borrar, cambiar de nombre, atributos) */
#define MODO_CREA(m) ((m) == 2 || (m) == 3 || (m) == 4 || (m) == 0x14)
#define MODO_LEE(m) ((m) == 0 || (m) == 0x15)

/* abre (CREATE) la ruta (437, desde la raíz del recurso) según el modo: 0
 * leer, 1 abrir para escribir, 2 sobrescribir o crear, 3 abrir o crear, 4
 * crear; 0x10 y 0x11 para borrar (archivo, carpeta), 0x12 para cambiar de
 * nombre, 0x13 los atributos, 0x14 crear una carpeta, 0x15 solo mirar.
 * Lo que da smb_crear, o SMB_E_AMBIGUO / SMB_E_NO_MIRADA */
int smb_abre_modo(struct smb_conex *c, const char *ruta, u32 modo, struct smb_info *inf, u8 fid[16]);
/* el nombre nuevo de un cambio de nombre: 0 y *n octetos en u; 1: úsese tal
 * cual; SMB_E_AMBIGUO; otro SMB_E_...: la conexión se ha caído */
int smb_destino_437(struct smb_conex *c, const char *ruta, u8 *u, u32 cabe, u32 *n);
#endif
