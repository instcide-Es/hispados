/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/prueba_original.c - ruta_original.c a solas, en el
 * anfitrión (pruebas_presenta.sh): las rutas de un «original=» que valen y
 * las que no, en Hispa-Pentium (con «/» como separador) y fuera. Dice «bien»
 * o «MAL» de cada una y acaba con «N bien, M mal». */
#include <stdio.h>
#include "ruta_original.h"

static int nok, nmal;

static void mira(const char *r, int pentium, const char *mia, int espera)
{
	int v = ruta_original_vale(r, pentium, mia);

	if (v == espera)
		nok++;
	else {
		nmal++;
		printf("MAL: «%s» (%s, %s): %s y tenía que %s\n", r, pentium ? "Pentium" : "anfitrión", mia ? mia : "sin usuarios",
		       v ? "vale" : "no vale", espera ? "valer" : "no valer");
	}
}

int main(void)
{
	const char *ana = "C:\\USUARIOS\\ANA";

	/* en Hispa-Pentium: valen */
	mira("C:\\DOCUMENT\\OFICINA\\FIESTA.HPRE", 1, NULL, 1);
	mira("C:\\USUARIOS\\ANA\\DOCUMENT\\X.HPRE", 1, ana, 1);
	mira("c:\\usuarios\\ana\\document\\x.hpre", 1, ana, 1);
	mira("D:\\MEMORIA\\CARTEL.HPUB", 1, ana, 1);
	mira("C:/DOCUMENT/X.HPRE", 1, NULL, 1);
	mira("C:\\HISPANIA\\X.HPRE", 1, NULL, 1);
	/* en Hispa-Pentium: no valen (la vuelta del 10/12/2026: «/» separa) */
	mira("/HISPA/NUCLEO.BIN", 1, NULL, 0);
	mira("/USUARIOS/BEA/DOCUMENT/X.HPRE", 1, ana, 0);
	mira("C:\\HISPA/NUCLEO.BIN", 1, NULL, 0);
	mira("C:/HISPA/NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\USUARIOS/BEA/X.HPRE", 1, ana, 0);
	mira("C:\\\\HISPA\\NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\.\\HISPA\\NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\HISPA.\\NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\HISPA \\NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\hispa", 1, NULL, 0);
	mira("C:\\DOCUMENT\\..\\HISPA\\NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\DOCUMENT/../HISPA/NUCLEO.BIN", 1, NULL, 0);
	mira("C:\\USUARIOS\\ANABEL\\X.HPRE", 1, ana, 0);
	mira("C:\\USUARIOS\\BEA\\X.HPRE", 1, ana, 0);
	mira("C:\\USUARIOS\\ANA\\X.HPRE", 1, NULL, 0);
	mira("X.HPRE", 1, NULL, 0);
	mira("\\DOCUMENT\\X.HPRE", 1, NULL, 0);
	mira("C:\\DOCUMENT\\X\x01.HPRE", 1, NULL, 0);
	mira("", 1, NULL, 0);
	/* fuera de Hispa-Pentium (las pruebas): rutas de Linux sin «..» */
	mira("/tmp/prueba/rec.hpre", 0, NULL, 1);
	mira("rec.hpre", 0, NULL, 1);
	mira("../rec.hpre", 0, NULL, 0);
	mira("/tmp/../etc/x", 0, NULL, 0);
	mira("C:\\HISPA\\NUCLEO.BIN", 0, NULL, 0);
	printf("%d bien, %d mal\n", nok, nmal);
	return nmal != 0;
}
