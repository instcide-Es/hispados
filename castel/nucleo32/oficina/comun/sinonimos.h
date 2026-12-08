/* sinonimos.h - [Oficina 64] los sinónimos en español (el diccionario de
 * LibreOffice, terceros/sinonimos, pasado a UTF-8: /SINONIM.DAT), para
 * «Sinónimos» de Pluma (docs/64/HISPA-64.md, «Las letras del sistema y la
 * oficina de hoy, 2.ª tanda»). Se lee la primera vez que hace falta.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef OFI_SINONIMOS_H
#define OFI_SINONIMOS_H
#include "so.h"

/* ¿hay diccionario? (lo carga, si no lo estaba) */
int sin_hay(void);
/* los significados de la palabra (UTF-8, de n octetos): cada uno, sus
 * sinónimos separados por «|», y los significados por «\n», en «sal».
 * Cuántos (0: la palabra no está). Si no está tal cual, se prueba sin la
 * mayúscula y sin el plural (-s, -es) */
int sin_busca(const char *palabra, u32 n, char *sal, u32 cabe);

#endif
