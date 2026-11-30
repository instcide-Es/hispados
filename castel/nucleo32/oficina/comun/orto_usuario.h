/* orto_usuario.h - la oficina de 32 bits: el corrector (orto.h) con lo del
 * sistema y lo del usuario, para todos los que lo usan (Pluma 2 y el
 * teclado en pantalla, TECLADO.BIN): el diccionario DICCIO.DAT (el del
 * paquete pluma, el de la oficina o el de la raíz) y las palabras que el
 * usuario ha dado por buenas, \DOCUMENT\PROPIAS.TXT (las mismas en Pluma y
 * en el teclado: lo que se aprende en uno vale en el otro).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_ORTO_USUARIO_H
#define OFI_ORTO_USUARIO_H
#include "so.h"

/* busca y carga el diccionario y las palabras del usuario («quien»: para lo
 * que se dice, «pluma», «teclado»); 1 si hay diccionario */
int orto_inicia_sistema(const char *quien);
/* las palabras del usuario, otra vez (si el archivo ha cambiado: otro
 * programa ha aprendido una); 1 si se han vuelto a leer */
int orto_relee_propias(void);
/* aprender una palabra (la da por buena y la guarda en PROPIAS.TXT): 0 si
 * va bien o ya valía; -1 si no se ha podido (en *error, por qué) */
int orto_aprende(const u32 *p, u32 n, const char **error);
const char *orto_ruta_propias(void);

#endif
