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
	{
		/* como lo manda el driver de NVIDIA: el cuarto argumento, un «paquete» (tipo 3) de largo 4 con 4 octetos sueltos */
		static unsigned char dsm3[sizeof dsm];
		unsigned k;

		for (k = 0; k < sizeof dsm; k++)
			dsm3[k] = dsm[k];
		dsm3[36] = 3;
		pide(WA_METODO, NULL, "_DSM", 4, dsm3, sizeof dsm3, 0, cadena);
		vuelca("_DSM con el cuarto argumento como lo manda el driver (tipo 3, 4 octetos sueltos)");
		/* y los demás identificadores que pidió en el Asus, función 0 (qué funciones hay) */
		{
			static const unsigned char ids[9][16] = {
				{ 0xA6, 0x69, 0x86, 0x99, 0xE9, 0x8B, 0xFB, 0x49, 0xBD, 0xDB, 0x51, 0xA1, 0xEF, 0xE1, 0x9C, 0x3D },
				{ 0xA0, 0xA0, 0x95, 0x9D, 0x60, 0x00, 0x48, 0x4D, 0xB3, 0x4D, 0x7E, 0x5F, 0xEA, 0x12, 0x9F, 0xD4 },
				{ 0x00, 0xA4, 0x04, 0x40, 0x7D, 0x91, 0xF2, 0x4C, 0xB8, 0x9C, 0x79, 0xB6, 0x2F, 0xD5, 0x56, 0x65 },
				{ 0x75, 0x0B, 0xA5, 0xD4, 0xC7, 0x65, 0xF7, 0x46, 0xBF, 0xB7, 0x41, 0x51, 0x4C, 0xEA, 0x02, 0x44 },
				{ 0xF8, 0xD8, 0x86, 0xA4, 0xDA, 0x0B, 0x1B, 0x47, 0xA7, 0x2B, 0x60, 0x42, 0xA6, 0xB5, 0xBE, 0xE0 },
				{ 0x7D, 0x14, 0xC6, 0x81, 0x5F, 0x73, 0xD9, 0x42, 0x9E, 0x41, 0xB0, 0x02, 0xCB, 0xC6, 0x57, 0x1D },
				{ 0x01, 0x2D, 0x13, 0xA3, 0xDA, 0x8C, 0xBA, 0x49, 0xA5, 0x2E, 0xBC, 0x9D, 0x46, 0xDF, 0x6B, 0x81 },
				{ 0x51, 0xA3, 0xEC, 0xCB, 0x7B, 0x06, 0x24, 0x49, 0x9C, 0xBD, 0xB4, 0x6B, 0x00, 0xB8, 0x6F, 0x34 },
				{ 0xD0, 0x37, 0xC9, 0xE5, 0x53, 0x35, 0x7A, 0x4D, 0x91, 0x17, 0xEA, 0x4D, 0x19, 0xC3, 0x43, 0x4D },
			};
			static const unsigned revs[9] = { 0x101, 0x102, 0x300, 0x102, 0x100, 0x100, 0x200, 0x103, 0x2 };
			unsigned j;

			for (j = 0; j < 9; j++) {
				char que[40] = "_DSM del driver, identificador 0";

				for (k = 0; k < 16; k++)
					dsm3[4 + k] = ids[j][k];
				dsm3[24] = (unsigned char)revs[j];
				dsm3[25] = (unsigned char)(revs[j] >> 8);
				que[31] = (char)('1' + j);
				pide(WA_METODO, NULL, "_DSM", 4, dsm3, sizeof dsm3, 0, cadena);
				vuelca(que);
			}
		}
	}
	{
		/* el _DSM A3132D01 como lo manda el driver: el cuarto argumento, tipo 3 con OCHO octetos sueltos (01 00 00 80 00 00 00 00),
		 * y otra vez con 8 que por casualidad parecen un entero bien hecho (00 00 04 00 ...): los dos, un búfer de 8 */
		static const unsigned char gps[] = {
			2, 0, 16, 0, 0x01, 0x2D, 0x13, 0xA3, 0xDA, 0x8C, 0xBA, 0x49, 0xA5, 0x2E, 0xBC, 0x9D, 0x46, 0xDF, 0x6B, 0x81,
			0, 0, 4, 0, 0x00, 0x02, 0, 0,
			0, 0, 4, 0, 0, 0, 0, 0,
			3, 0, 8, 0, 0x01, 0, 0, 0x80, 0, 0, 0, 0,
		};
		static unsigned char g2[sizeof gps];
		unsigned k;

		pide(WA_METODO, NULL, "_DSM", 4, gps, sizeof gps, 0, cadena);
		vuelca("_DSM A3132D01 con 8 octetos sueltos");
		for (k = 0; k < sizeof gps; k++)
			g2[k] = gps[k];
		g2[40] = 0; g2[41] = 0; g2[42] = 4; g2[43] = 0;
		pide(WA_METODO, NULL, "_DSM", 4, g2, sizeof g2, 0, cadena);
		vuelca("_DSM A3132D01 con 8 octetos que parecen un entero");
	}
	pide(WA_METODO, NULL, "_ROM", 2, rom, sizeof rom, 0, cadena);
	vuelca("_ROM");
	pide(WA_METODO, "DD01", "_DCS", 0, NULL, 0, 0, cadena);
	vuelca("_DCS del hijo DD01");
}
