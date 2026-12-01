/* iconos_bt.h - los iconos de la ventana BLUETOOTH (iconos_bt.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef HISPA64_ICONOS_BT_H
#define HISPA64_ICONOS_BT_H
#include "lienzo.h"
enum { BI_OTRO, BI_RUNA, BI_TECLADO, BI_RATON, BI_MANDO, BI_AURICULARES, BI_TELEFONO, BI_ORDENADOR };
/* el icono en (x, y), de lado t, con la tinta c */
void bt_icono(lienzo *l, int ic, int x, int y, int t, u32 c);
#endif
