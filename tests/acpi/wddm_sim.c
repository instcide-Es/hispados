/* wddm_sim.c - (WDDM, W2) acpi_sim -wddm ADR_PUENTE ADR_TARJETA (o -wddm
 * ADR_TARJETA FFFFFFFF si está en el bus 0): lo de
 * acpi/hispa64/wddm_acpi.c (el ACPI de la tarjeta de gráficos para el driver
 * del fabricante) contra las tablas de un equipo de verdad: el aparato, sus
 * hijos, _DOD, un método que no se deja, uno que no está, _DSM (con el
 * identificador de las funciones de NVIDIA para portátiles con dos
 * gráficas, función 0: cuáles hay) y los primeros 4 KB de _ROM.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "acpi.h"
#include "accommon.h"
#include "nucleo.h"
#include "sim.h"
#include "../../acpi/hispa64/wddm_acpi.h"

void di(const char *f, ...);

static union {
	struct wa_pedido p;
	unsigned char todo[16384];
} b;

static void pide(unsigned que, const char *ruta, const char *metodo, unsigned n_args, const void *args, unsigned n_ent, unsigned marcas,
		 const unsigned *cadena)
{
	unsigned i;

	memset(&b.p, 0, sizeof b.p);
	b.p.que = que;
	b.p.n_cadena = cadena[1] == 0xFFFFFFFFu ? 1 : 2;
	b.p.cadena[0] = cadena[0];
	b.p.cadena[1] = cadena[1];
	for (i = 0; ruta && ruta[i] && i < sizeof b.p.ruta - 1; i++)
		b.p.ruta[i] = ruta[i];
	if (metodo)
		memcpy(b.p.metodo, metodo, 4);
	b.p.n_args = n_args;
	b.p.n_ent = n_ent;
	b.p.marcas = marcas;
	if (n_ent)
		memcpy(&b.p + 1, args, n_ent);
	wddm_acpi(&b.p, sizeof b);
}

static void vuelca(const char *que)
{
	const unsigned char *d = (const unsigned char *)(&b.p + 1);
	unsigned i, suma = 0;

	di("WDDM %s: estado=%u cuenta=%u octetos=%u", que, b.p.estado, b.p.cuenta, b.p.n_sal);
	if (b.p.estado == 0 && b.p.n_sal) {
		for (i = 0; i < b.p.n_sal; i++)
			suma = suma * 31 + d[i];
		di(" tipo=%u largo=%u suma=%08X:", d[0] | d[1] << 8, d[2] | d[3] << 8, suma);
		for (i = 0; i < b.p.n_sal && i < 24; i++)
			di(" %02X", d[i]);
	}
	di("\n");
}

void wddm_sim(unsigned puente, unsigned tarjeta)
{
	unsigned cadena[2] = { puente, tarjeta }, pos, i;
	const unsigned char *d = (const unsigned char *)(&b.p + 1);
	/* _DSM: el identificador (búfer de 16), la revisión, la función y un búfer de 4 */
	static const unsigned char dsm[] = {
		2, 0, 16, 0, 0x75, 0x0B, 0xA5, 0xD4, 0xC7, 0x65, 0xF7, 0x46, 0xBF, 0xB7, 0x41, 0x51, 0x4C, 0xEA, 0x02, 0x44,
		0, 0, 4, 0, 0x02, 0x01, 0, 0,
		0, 0, 4, 0, 0, 0, 0, 0,
		2, 0, 4, 0, 0, 0, 0, 0,
	};
	static const unsigned char rom[] = { 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0x10, 0, 0 };
	static const unsigned char malo[] = { 3, 0, 0xFF, 0xFF, 0, 0, 0, 0 };

	pide(WA_INFO, NULL, NULL, 0, NULL, 0, 0, cadena);
	di("WDDM aparato: estado=%u [%s]\n", b.p.estado, b.p.estado == 0 ? (const char *)d : "");
	if (b.p.estado)
		return;
	pide(WA_HIJOS, NULL, NULL, 0, NULL, 0, WA_H_INMEDIATOS, cadena);
	di("WDDM hijos: estado=%u cuenta=%u octetos=%u\n", b.p.estado, b.p.cuenta, b.p.n_sal);
	for (pos = 0, i = 0; b.p.estado == 0 && i < b.p.cuenta; i++) {
		unsigned l = d[pos + 4] | d[pos + 5] << 8;

		di("WDDM hijo %u: marcas=%u [%s]\n", i, d[pos], (const char *)d + pos + 8);
		pos += 8 + l;
	}
	pide(WA_HIJOS, NULL, "_DSM", 0, NULL, 0, WA_H_TODOS | WA_H_FILTRO, cadena);
	di("WDDM objetos _DSM: estado=%u cuenta=%u [%s]\n", b.p.estado, b.p.cuenta, b.p.cuenta ? (const char *)d + 8 : "");
	pide(WA_METODO, NULL, "_ADR", 0, NULL, 0, 0, cadena);
	vuelca("_ADR");
	pide(WA_METODO, NULL, "_DOD", 0, NULL, 0, 0, cadena);
	vuelca("_DOD");
	pide(WA_METODO, NULL, "_INI", 0, NULL, 0, 0, cadena);
	vuelca("_INI (no se deja)");
	pide(WA_METODO, NULL, "_BCL", 0, NULL, 0, 0, cadena);
	vuelca("_BCL");
	pide(WA_METODO, "^^.LPCB", "_STA", 0, NULL, 0, 0, cadena);
	vuelca("_STA de fuera (no está)");
	pide(WA_METODO, NULL, "_DSM", 4, malo, sizeof malo, 0, cadena);
	vuelca("_DSM mal hecho");
	pide(WA_METODO, NULL, "_DSM", 4, dsm, sizeof dsm, 0, cadena);
	vuelca("_DSM");
	pide(WA_METODO, NULL, "_ROM", 2, rom, sizeof rom, 0, cadena);
	vuelca("_ROM");
	pide(WA_METODO, "DD01", "_DCS", 0, NULL, 0, 0, cadena);
	vuelca("_DCS del hijo DD01");
}
