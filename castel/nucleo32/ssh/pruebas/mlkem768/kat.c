/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/pruebas/mlkem768/kat.c - ML-KEM-768 (mlkem768.c)
 * contra los vectores oficiales de NIST ACVP (acvp.txt.gz, LEEME.TXT) y la
 * prueba propia. En el anfitrión:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -I castel/nucleo32/ssh -o kat kat.c castel/nucleo32/ssh/mlkem768.c
 *   gzip -dc acvp.txt.gz | ./kat
 * Las líneas (hexadecimal):
 *   k ID D Z EK DK            keyGen: de d y z, ek y dk
 *   e ID EK M C K             encapsular con m: c y la clave
 *   d ID BUENA DK C K         desencapsular: la clave (con BUENA 0, el texto
 *                             cifrado está cambiado: K es la del rechazo implícito)
 *   ce ID BUENA EK            comprobar ek (7.2: coeficientes < q)
 *   cd ID BUENA DK            comprobar dk (7.3: el H(ek) de dentro)
 * Dice cada fallo y, al final, «N de N bien» (0 si todo bien). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mlkem768.h"

static int bien, total, vistos[5];

static void mira(int ok, const char *que, const char *id)
{
	total++;
	if (ok)
		bien++;
	else
		printf("MAL: %s %s\n", que, id);
}

/* el campo siguiente de la línea, en hexadecimal, de exactamente n octetos: 0 bien */
static int campo(char **p, uint8_t *o, size_t n)
{
	char *t = strtok_r(NULL, " \n", p);
	size_t i;

	if (!t || strlen(t) != 2 * n)
		return -1;
	for (i = 0; i < n; i++) {
		unsigned v;

		if (sscanf(t + 2 * i, "%2x", &v) != 1)
			return -1;
		o[i] = (uint8_t)v;
	}
	return 0;
}

int main(void)
{
	static char l[16384];
	static uint8_t d[32], z[32], m[32], k[32], k2[32], ek[MLKEM_EK], ek2[MLKEM_EK], dk[MLKEM_DK], dk2[MLKEM_DK],
		c[MLKEM_CT], c2[MLKEM_CT];
	int lineas = 0;

	mira(mlkem_prueba() == 0, "la prueba propia (mlkem_prueba)", "-");
	while (fgets(l, sizeof l, stdin)) {
		char *p, *tipo = strtok_r(l, " \n", &p), *id = tipo ? strtok_r(NULL, " \n", &p) : NULL, *b;

		if (!tipo || !id)
			continue;
		lineas++;
		if (!strcmp(tipo, "k")) {
			if (campo(&p, d, 32) || campo(&p, z, 32) || campo(&p, ek, MLKEM_EK) || campo(&p, dk, MLKEM_DK)) {
				mira(0, "línea mal hecha", id);
				continue;
			}
			mlkem_claves_de(d, z, ek2, dk2);
			mira(!memcmp(ek, ek2, MLKEM_EK) && !memcmp(dk, dk2, MLKEM_DK), "keyGen", id);
			vistos[0]++;
		} else if (!strcmp(tipo, "e")) {
			if (campo(&p, ek, MLKEM_EK) || campo(&p, m, 32) || campo(&p, c, MLKEM_CT) || campo(&p, k, 32)) {
				mira(0, "línea mal hecha", id);
				continue;
			}
			mira(mlkem_encapsula_de(ek, m, c2, k2) == 0 && !memcmp(c, c2, MLKEM_CT) && !memcmp(k, k2, 32), "encapsular", id);
			vistos[1]++;
		} else if (!strcmp(tipo, "d")) {
			b = strtok_r(NULL, " \n", &p);
			if (!b || campo(&p, dk, MLKEM_DK) || campo(&p, c, MLKEM_CT) || campo(&p, k, 32)) {
				mira(0, "línea mal hecha", id);
				continue;
			}
			mlkem_desencapsula(dk, c, k2);
			mira(!memcmp(k, k2, 32), *b == '1' ? "desencapsular" : "desencapsular (el rechazo implícito)", id);
			vistos[2]++;
		} else if (!strcmp(tipo, "ce")) {
			b = strtok_r(NULL, " \n", &p);
			if (!b || campo(&p, ek, MLKEM_EK)) {
				mira(0, "línea mal hecha", id);
				continue;
			}
			mira(mlkem_ek_vale(ek) == (*b == '1'), "comprobar ek", id);
			vistos[3]++;
		} else if (!strcmp(tipo, "cd")) {
			b = strtok_r(NULL, " \n", &p);
			if (!b || campo(&p, dk, MLKEM_DK)) {
				mira(0, "línea mal hecha", id);
				continue;
			}
			mira(mlkem_dk_vale(dk) == (*b == '1'), "comprobar dk", id);
			vistos[4]++;
		} else
			mira(0, "línea de tipo desconocido", id);
	}
	printf("vectores de ACVP: %d de keyGen, %d de encapsular, %d de desencapsular, %d de comprobar ek y %d de comprobar dk\n",
	       vistos[0], vistos[1], vistos[2], vistos[3], vistos[4]);
	printf("%d de %d bien\n", bien, total);
	return bien == total && lineas ? 0 : 1;
}
