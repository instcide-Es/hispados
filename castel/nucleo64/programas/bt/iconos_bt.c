/* iconos_bt.c - El Bluetooth de Hispa-64 (sección 37): los iconos de la
 * ventana BLUETOOTH, de una tinta como los de la oficina de hoy
 * (oficina/comun/iconos.c): la runa de Bluetooth, un teclado, un ratón, un
 * mando, unos auriculares, un teléfono, un ordenador y uno cualquiera. Cada
 * uno, por su forma (Carlos es daltónico: nada solo por el color). Van aquí,
 * aparte, para no tocar iconos.c (de h64-oficina); al juntar, pueden pasar a
 * él como IC_BLUETOOTH, IC_TECLADO...
 * Las medidas, en dieciseisavos del lado «t».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "ui.h"
#include "iconos_bt.h"

static int X0, Y0, T;
#define PX(v) (X0 + (v) * T / 16)
#define PY(v) (Y0 + (v) * T / 16)
#define G(g) ((g) * T / 16 > 1 ? (g) * T / 16 : 1)

/* (lz_linea: los extremos y el grosor, en dieciseisavos de punto) */
static void raya(lienzo *l, int x0, int y0, int x1, int y1, int g, u32 c) { lz_linea(l, X0 * 16 + x0 * T, Y0 * 16 + y0 * T, X0 * 16 + x1 * T, Y0 * 16 + y1 * T, g * T > 20 ? g * T : 20, c); }

static void marco(lienzo *l, int x0, int y0, int x1, int y1, int g, u32 c)
{
	raya(l, x0, y0, x1, y0, g, c);
	raya(l, x1, y0, x1, y1, g, c);
	raya(l, x1, y1, x0, y1, g, c);
	raya(l, x0, y1, x0, y0, g, c);
}

void bt_icono(lienzo *l, int ic, int x, int y, int t, u32 c)
{
	int i, j;

	X0 = x, Y0 = y, T = t;
	switch (ic) {
	case BI_RUNA:
		/* la runa: la raya del centro y las dos puntas */
		raya(l, 8, 1, 8, 15, 2, c);
		raya(l, 8, 1, 12, 5, 2, c);
		raya(l, 12, 5, 4, 12, 2, c);
		raya(l, 8, 15, 12, 11, 2, c);
		raya(l, 12, 11, 4, 4, 2, c);
		break;
	case BI_TECLADO:
		marco(l, 1, 4, 15, 13, 1, c);
		for (j = 0; j < 2; j++)
			for (i = 0; i < 5; i++)
				lz_rect(l, PX(3 + 2 * i + j), PY(6 + 2 * j), G(1) + 1, G(1) + 1, c);
		raya(l, 5, 11, 11, 11, 1, c);
		break;
	case BI_RATON:
		lz_marco_redondeado(l, PX(4), PY(1), PX(12) - PX(4), PY(15) - PY(1), T / 4, c);
		lz_marco_redondeado(l, PX(4) + 1, PY(1) + 1, PX(12) - PX(4) - 2, PY(15) - PY(1) - 2, T / 4, c);
		raya(l, 4, 7, 12, 7, 1, c);
		raya(l, 8, 1, 8, 7, 1, c);
		break;
	case BI_MANDO:
		lz_marco_redondeado(l, PX(1), PY(4), PX(15) - PX(1), PY(13) - PY(4), T / 4, c);
		lz_marco_redondeado(l, PX(1) + 1, PY(4) + 1, PX(15) - PX(1) - 2, PY(13) - PY(4) - 2, T / 4, c);
		raya(l, 3, 8, 7, 8, 2, c);
		raya(l, 5, 6, 5, 10, 2, c);
		lz_circulo(l, PX(11) * 16, PY(7) * 16, G(1) * 16 + 8, c);
		lz_circulo(l, PX(13) * 16, PY(9) * 16, G(1) * 16 + 8, c);
		break;
	case BI_AURICULARES:
		raya(l, 3, 10, 3, 7, 2, c);
		raya(l, 3, 7, 5, 3, 2, c);
		raya(l, 5, 3, 11, 3, 2, c);
		raya(l, 11, 3, 13, 7, 2, c);
		raya(l, 13, 7, 13, 10, 2, c);
		lz_rect(l, PX(2), PY(9), PX(6) - PX(2), PY(15) - PY(9), c);
		lz_rect(l, PX(10), PY(9), PX(14) - PX(10), PY(15) - PY(9), c);
		break;
	case BI_TELEFONO:
		lz_marco_redondeado(l, PX(4), PY(1), PX(12) - PX(4), PY(15) - PY(1), T / 8 + 1, c);
		lz_marco_redondeado(l, PX(4) + 1, PY(1) + 1, PX(12) - PX(4) - 2, PY(15) - PY(1) - 2, T / 8 + 1, c);
		raya(l, 7, 13, 9, 13, 1, c);
		break;
	case BI_ORDENADOR:
		marco(l, 2, 2, 14, 11, 1, c);
		raya(l, 8, 11, 8, 14, 2, c);
		raya(l, 5, 14, 11, 14, 2, c);
		break;
	default:
		/* uno cualquiera: la runa pequeña en un círculo */
		lz_circulo(l, PX(8) * 16, PY(8) * 16, T * 7, c);
		lz_circulo(l, PX(8) * 16, PY(8) * 16, T * 6, ui_t->campo);
		X0 = x + t / 4, Y0 = y + t / 4, T = t / 2;
		raya(l, 8, 1, 8, 15, 2, c);
		raya(l, 8, 1, 12, 5, 2, c);
		raya(l, 12, 5, 4, 12, 2, c);
		raya(l, 8, 15, 12, 11, 2, c);
		raya(l, 12, 11, 4, 4, 2, c);
	}
}
