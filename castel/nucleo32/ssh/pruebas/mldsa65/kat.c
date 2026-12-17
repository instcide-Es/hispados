/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * castel/nucleo32/ssh/pruebas/mldsa65/kat.c - ML-DSA-65 (mldsa65.c) contra
 * los vectores oficiales de NIST ACVP (acvp.txt.gz, LEEME.TXT) y unas
 * pruebas propias. En el anfitrión:
 *   gcc -std=gnu11 -O2 -Wall -Wextra -I castel/nucleo32/ssh -o kat kat.c castel/nucleo32/ssh/mldsa65.c
 *   gzip -dc acvp.txt.gz | ./kat
 * Las líneas (hexadecimal; «-», vacío):
 *   k ID SEMILLA PK SK                         keyGen: de ξ, pk y sk
 *   s ID MODO RND CTX MENSAJE SK FIRMA         sigGen (RND «-»: la determinista)
 *   v ID MODO BUENA CTX MENSAJE PK FIRMA       sigVer (BUENA 1 o 0)
 * MODO: ext (ML-DSA.Sign/Verify, con el contexto), int (Sign_internal con M'
 * tal cual) o mu (con μ ya hecho: MENSAJE es μ).
 * Dice cada fallo y, al final, «N de N bien» (0 si todo bien). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mldsa65.h"
#include "keccak.h"

static int bien, total;

static void mira(int ok, const char *que, const char *id)
{
	total++;
	if (ok)
		bien++;
	else
		printf("MAL: %s %s\n", que, id);
}

/* hexadecimal a octetos (malloc); «-» es vacío; -1 si no vale */
static long de_hex(const char *h, unsigned char **o)
{
	size_t n = strlen(h), i;

	*o = malloc(n / 2 + 1);
	if (!strcmp(h, "-"))
		return 0;
	if (n % 2)
		return -1;
	for (i = 0; i < n / 2; i++) {
		unsigned v;

		if (sscanf(h + 2 * i, "%2x", &v) != 1)
			return -1;
		(*o)[i] = (unsigned char)v;
	}
	return (long)(n / 2);
}

static void propias(void)
{
	static const unsigned char s256[8] = { 0x46, 0xb9, 0xdd, 0x2b, 0x0b, 0xa8, 0x8d, 0x13 };
	static const unsigned char s128[8] = { 0x7f, 0x9c, 0x2b, 0xa4, 0xe8, 0x8f, 0x82, 0x7d };
	unsigned char s[8], xi[32], pk[MLDSA65_PK], sk[MLDSA65_SK], sig[MLDSA65_SIG], sig2[MLDSA65_SIG], rnd[32], ctx[256];
	const unsigned char m[] = "HISPA64-CATALOGO 1\r\nserie=1\r\n";
	esponja e;
	int r, i;

	/* SHAKE256("") y SHAKE128("") (FIPS 202): el Keccak de keccak.h */
	esp_inicia(&e, 136);
	esp_cierra(&e, 0x1f);
	esp_exprime(&e, s, 8);
	mira(!memcmp(s, s256, 8), "SHAKE256 de nada", "");
	esp_inicia(&e, 168);
	esp_cierra(&e, 0x1f);
	esp_exprime(&e, s, 8);
	mira(!memcmp(s, s128, 8), "SHAKE128 de nada", "");
	r = mldsa65_autoprueba();
	if (r)
		printf("autoprueba: %d\n", r);
	mira(r == 0, "la autoprueba (constantes, NTT, Decompose y Power2Round con todo [0, q))", "");
	/* una vuelta con contexto y con la «hedged»: dos firmas distintas, las dos buenas */
	for (i = 0; i < 32; i++)
		xi[i] = (unsigned char)(i * 7 + 1), rnd[i] = (unsigned char)(i + 100);
	for (i = 0; i < 256; i++)
		ctx[i] = (unsigned char)i;
	mldsa65_claves_de(xi, pk, sk);
	mira(mldsa65_firma(sk, m, sizeof m - 1, NULL, 0, rnd, sig) == 0 && mldsa65_comprueba(pk, m, sizeof m - 1, NULL, 0, sig) == 0,
	     "firma «hedged» sin contexto, buena", "");
	rnd[0] ^= 1;
	mldsa65_firma(sk, m, sizeof m - 1, NULL, 0, rnd, sig2);
	mira(memcmp(sig, sig2, MLDSA65_SIG) && mldsa65_comprueba(pk, m, sizeof m - 1, NULL, 0, sig2) == 0,
	     "otra «hedged» (otro rnd): otra firma, también buena", "");
	mldsa65_firma(sk, m, sizeof m - 1, NULL, 0, NULL, sig);
	mldsa65_firma(sk, m, sizeof m - 1, NULL, 0, NULL, sig2);
	mira(!memcmp(sig, sig2, MLDSA65_SIG), "la determinista: la misma firma dos veces", "");
	mira(mldsa65_comprueba(pk, m, sizeof m - 2, NULL, 0, sig) != 0, "con el mensaje cortado, mala", "");
	mira(mldsa65_comprueba(pk, m, sizeof m - 1, ctx, 1, sig) != 0, "con otro contexto, mala", "");
	mira(mldsa65_firma(sk, m, sizeof m - 1, ctx, 255, rnd, sig) == 0 && mldsa65_comprueba(pk, m, sizeof m - 1, ctx, 255, sig) == 0,
	     "con un contexto de 255 octetos, buena", "");
	mira(mldsa65_firma(sk, m, sizeof m - 1, ctx, 256, rnd, sig) == -1 && mldsa65_comprueba(pk, m, sizeof m - 1, ctx, 256, sig) == -1,
	     "con un contexto de 256 octetos: no se puede", "");
	for (i = 0; i < 8 * MLDSA65_SIG; i += 997) {
		mldsa65_firma(sk, m, sizeof m - 1, NULL, 0, NULL, sig);
		sig[i / 8] ^= (unsigned char)(1 << (i % 8));
		if (mldsa65_comprueba(pk, m, sizeof m - 1, NULL, 0, sig) == 0)
			break;
	}
	mira(i >= 8 * MLDSA65_SIG, "un bit cambiado en la firma (27 sitios): mala", "");
	mldsa65_firma(sk, m, sizeof m - 1, NULL, 0, NULL, sig);
	pk[100] ^= 4;
	mira(mldsa65_comprueba(pk, m, sizeof m - 1, NULL, 0, sig) != 0, "un bit cambiado en la clave pública: mala", "");
}

int main(void)
{
	char *lin = NULL, *c[9];
	size_t cabe = 0;
	ssize_t nl;
	int vk = 0, vs = 0, vv = 0;

	propias();
	while ((nl = getline(&lin, &cabe, stdin)) > 0) {
		unsigned char *x[6] = { 0 };
		long n[6];
		int nc = 0, i;
		char *p = strtok(lin, " \r\n");

		while (p && nc < 9) {
			c[nc++] = p;
			p = strtok(NULL, " \r\n");
		}
		if (nc < 2)
			continue;
		if (!strcmp(c[0], "k") && nc == 5) {
			unsigned char pk[MLDSA65_PK], sk[MLDSA65_SK];

			for (i = 0; i < 3; i++)
				n[i] = de_hex(c[2 + i], &x[i]);
			if (n[0] == 32 && n[1] == MLDSA65_PK && n[2] == MLDSA65_SK) {
				mldsa65_claves_de(x[0], pk, sk);
				mira(!memcmp(pk, x[1], MLDSA65_PK) && !memcmp(sk, x[2], MLDSA65_SK), "keyGen", c[1]);
			} else
				mira(0, "keyGen (la línea)", c[1]);
			vk++;
		} else if (!strcmp(c[0], "s") && nc == 8) {
			unsigned char sig[MLDSA65_SIG];

			for (i = 0; i < 5; i++)
				n[i] = de_hex(c[3 + i], &x[i]);
			if ((n[0] != 0 && n[0] != 32) || n[3] != MLDSA65_SK || n[4] != MLDSA65_SIG) {
				mira(0, "sigGen (la línea)", c[1]);
			} else {
				const unsigned char *rnd = n[0] ? x[0] : NULL;

				if (!strcmp(c[2], "ext"))
					mldsa65_firma(x[3], x[2], (size_t)n[2], x[1], (size_t)n[1], rnd, sig);
				else if (!strcmp(c[2], "int"))
					mldsa65_firma_interna(x[3], x[2], (size_t)n[2], NULL, rnd, sig);
				else
					mldsa65_firma_interna(x[3], NULL, 0, x[2], rnd, sig);
				mira(!memcmp(sig, x[4], MLDSA65_SIG), "sigGen", c[1]);
			}
			vs++;
		} else if (!strcmp(c[0], "v") && nc == 8) {
			int r;

			for (i = 0; i < 4; i++)
				n[i] = de_hex(c[4 + i], &x[i]);
			if (n[2] != MLDSA65_PK || n[3] != MLDSA65_SIG)
				r = -1;	/* (de otro tamaño: mala) */
			else if (!strcmp(c[2], "ext"))
				r = mldsa65_comprueba(x[2], x[1], (size_t)n[1], x[0], (size_t)n[0], x[3]);
			else if (!strcmp(c[2], "int"))
				r = mldsa65_comprueba_interna(x[2], x[1], (size_t)n[1], NULL, x[3]);
			else
				r = mldsa65_comprueba_interna(x[2], NULL, 0, x[1], x[3]);
			mira((r == 0) == (c[3][0] == '1'), "sigVer", c[1]);
			vv++;
		}
		for (i = 0; i < 6; i++)
			free(x[i]);
	}
	free(lin);
	printf("vectores de ACVP: %d de keyGen, %d de sigGen y %d de sigVer\n", vk, vs, vv);
	printf("%d de %d bien\n", bien, total);
	return bien == total && vk + vs + vv > 0 ? 0 : 1;
}
