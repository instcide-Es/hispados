/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/firmacat.c - la doble firma del catálogo de
 * ACTUALIZAR: CATALOGO.FIR trae dos líneas (en este orden, con \r\n o \n):
 *     ed25519 <128 cifras>       Ed25519 (RFC 8032; monocypher)
 *     mldsa65 <6618 cifras>      ML-DSA-65 (FIPS 204, puro, contexto vacío;
 *                                castel/nucleo32/ssh/mldsa65.c)
 * las dos del mismo CATALOGO.TXT, entero. Solo vale si LAS DOS son buenas:
 * si falta una, está mal hecha o es mala, no vale nada. De cada una puede
 * haber hasta MAX_LIN líneas (para cambiar de clave: el catálogo, firmado
 * con la vieja y con la nueva; vale la que case con la clave de aquí). Las líneas de
 * otra cosa (un algoritmo que venga después) no cuentan, ni para bien ni
 * para mal. La Ed25519 va primero: el ACTUALIZAR de antes (que solo mira
 * la primera línea) sigue aceptando un CATALOGO.FIR con las dos.
 * Lo usa ACTUALIZAR (actualizar.c) y lo prueba pruebas_servidor.sh (la
 * parte «firma»), en el anfitrión, con este mismo archivo. */
#include <stdio.h>
#include <string.h>
#include "firmacat.h"
#include "keccak.h"
#include "monocypher-ed25519.h"

#define MAX_FIR 32768
#define MAX_LIN 3

int firmacat_hex(const char *t, uint8_t *d, size_t n)
{
	size_t i;

	for (i = 0; i < 2 * n; i++) {
		char c = t[i];
		int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;

		if (v < 0)
			return -1;
		if (i & 1)
			d[i / 2] = (uint8_t)(d[i / 2] | v);
		else
			d[i / 2] = (uint8_t)(v << 4);
	}
	return 0;
}

void firmacat_huella_pq(const uint8_t pk[MLDSA65_PK], char huella[17])
{
	esponja e;
	uint8_t h[8];
	int i;

	esp_inicia(&e, 136);	/* SHA3-256 */
	esp_absorbe(&e, pk, MLDSA65_PK);
	esp_cierra(&e, 0x06);
	esp_exprime(&e, h, 8);
	for (i = 0; i < 8; i++)
		snprintf(huella + 2 * i, 3, "%02x", h[i]);
}

/* las líneas «nombre <cifras>» (cada una de exactamente «octetos»
 * octetos), hasta MAX_LIN, a d (d[k·octetos]): cuántas hay (0 si ninguna);
 * -1 si alguna está mal hecha o hay más de MAX_LIN */
static int busca(const uint8_t *fir, size_t nf, const char *nombre, uint8_t *d, size_t octetos)
{
	size_t i = 0, ln = strlen(nombre);
	int vistas = 0;

	while (i < nf) {
		size_t f = i, largo;

		while (f < nf && fir[f] != '\n')
			f++;
		largo = f - i;
		if (largo && fir[i + largo - 1] == '\r')
			largo--;
		if (largo > ln && !memcmp(fir + i, nombre, ln) && fir[i + ln] == ' ') {
			if (vistas == MAX_LIN || largo != ln + 1 + 2 * octetos ||
			    firmacat_hex((const char *)fir + i + ln + 1, d + (size_t)vistas * octetos, octetos))
				return -1;
			vistas++;
		}
		i = f + 1;
	}
	return vistas;
}

int firmacat_comprueba(const uint8_t *cat, size_t n, const uint8_t *fir, size_t nf, const uint8_t ed[32],
		       const uint8_t *pq, char *por, size_t cabe, char *corto, size_t cabe_corto)
{
	static uint8_t fpq[MAX_LIN * MLDSA65_SIG];
	uint8_t fed[MAX_LIN * 64];
	int hay_ed, hay_pq, mal_ed = 1, mal_pq = 1, k;

	if (!pq) {
		snprintf(por, cabe, "Este ACTUALIZAR no lleva la clave poscuántica (ML-DSA-65) de la familia: no puede comprobar ningún catálogo, y no se usa nada.");
		snprintf(corto, cabe_corto, "sin la clave ML-DSA-65 de la familia");
		return -1;
	}
	if (nf > MAX_FIR) {
		snprintf(por, cabe, "La firma del catálogo (CATALOGO.FIR) es demasiado grande: no se usa nada de él.");
		snprintf(corto, cabe_corto, "CATALOGO.FIR demasiado grande (%zu octetos)", nf);
		return -1;
	}
	hay_ed = busca(fir, nf, "ed25519", fed, 64);
	hay_pq = busca(fir, nf, "mldsa65", fpq, MLDSA65_SIG);
	if (hay_ed < 0 || hay_pq < 0) {
		snprintf(por, cabe, "La firma del catálogo (CATALOGO.FIR) está mal hecha%s (o trae más de 3 de una): no se usa nada de él.",
			 hay_ed < 0 && hay_pq < 0 ? " (las dos líneas)" : hay_ed < 0 ? " (la línea Ed25519)" : " (la línea ML-DSA-65)");
		snprintf(corto, cabe_corto, "CATALOGO.FIR mal hecho (%s)", hay_ed < 0 && hay_pq < 0 ? "ed25519 y mldsa65" : hay_ed < 0 ? "ed25519" : "mldsa65");
		return -1;
	}
	if (!hay_ed || !hay_pq) {
		snprintf(por, cabe, "El catálogo no trae %s (en CATALOGO.FIR): hacen falta las dos, la Ed25519 y la poscuántica (ML-DSA-65). No se usa nada de él.",
			 !hay_ed && !hay_pq ? "ninguna de sus dos firmas" : !hay_ed ? "su firma Ed25519" : "su firma poscuántica (ML-DSA-65)");
		snprintf(corto, cabe_corto, "al catálogo le falta %s", !hay_ed && !hay_pq ? "la firma (las dos)" : !hay_ed ? "la firma Ed25519" : "la firma ML-DSA-65");
		return -1;
	}
	/* las dos se miran siempre (para decir cuál falla); de cada una, vale
	 * la línea que case con la clave de aquí */
	for (k = 0; k < hay_ed; k++)
		mal_ed &= crypto_ed25519_check(fed + 64 * k, ed, cat, n) != 0;
	for (k = 0; k < hay_pq; k++)
		mal_pq &= mldsa65_comprueba(pq, cat, n, (const uint8_t *)MLDSA65_CTX_CATALOGO, sizeof MLDSA65_CTX_CATALOGO - 1, fpq + (size_t)MLDSA65_SIG * k) != 0;
	if (mal_ed || mal_pq) {
		snprintf(por, cabe, "La firma del catálogo no es buena (%s): o no es de la familia, o el catálogo se ha cambiado por el camino. No se usa nada de él.",
			 mal_ed && mal_pq ? "ni la Ed25519 ni la ML-DSA-65" : mal_ed ? "la Ed25519" : "la poscuántica, ML-DSA-65");
		snprintf(corto, cabe_corto, "la firma del catálogo no es buena (%s)", mal_ed && mal_pq ? "ni Ed25519 ni ML-DSA-65" : mal_ed ? "Ed25519" : "ML-DSA-65");
		return -1;
	}
	por[0] = corto[0] = 0;
	return 0;
}
