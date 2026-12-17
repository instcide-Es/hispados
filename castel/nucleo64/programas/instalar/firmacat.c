/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/firmacat.c - la doble firma del catálogo de
 * ACTUALIZAR: CATALOGO.FIR trae dos líneas (en este orden, con \r\n o \n):
 *     ed25519 <128 cifras>       Ed25519 (RFC 8032; monocypher)
 *     mldsa65 <6618 cifras>      ML-DSA-65 (FIPS 204, puro, con el contexto
 *                                «hispa64-catalogo-v1», MLDSA65_CTX_CATALOGO;
 *                                castel/nucleo32/ssh/mldsa65.c)
 * las dos del mismo CATALOGO.TXT, entero. Solo vale si LAS DOS son buenas:
 * si falta una, está mal hecha o es mala, no vale nada. De cada una puede
 * haber hasta MAX_LIN líneas (para cambiar de clave: el catálogo, firmado
 * con la vieja y con la nueva; vale la que case con la clave de aquí). Las líneas de
 * otra cosa (un algoritmo que venga después) no cuentan, ni para bien ni
 * para mal. La Ed25519 va primero: el ACTUALIZAR de antes (que solo mira
 * la primera línea) sigue aceptando un CATALOGO.FIR con las dos.
 * Y firmacat_vigente(): el catálogo tiene que traer «caduca=» (firmada) y no
 * haber pasado de ella (con 7 días de margen; y avisa cuando le quedan menos
 * de 30): uno viejo, aunque esté bien
 * firmado, no sirve para siempre (contra el catálogo «congelado»).
 * Lo usa ACTUALIZAR (actualizar.c) y lo prueba pruebas_servidor.sh (la
 * parte «firma»), en el anfitrión, con este mismo archivo. */
#include <stdio.h>
#include <string.h>
#include "firmacat.h"
#include "keccak.h"
#include "monocypher-ed25519.h"

#define MAX_FIR FIRMACAT_MAX_FIR
#define MAX_LIN FIRMACAT_MAX_LIN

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

/* los días desde el 1-1-1970 de una fecha (del calendario gregoriano) */
static int64_t dias_de(int64_t a, int m, int d)
{
	int64_t era, ae, de, ce;

	a -= m <= 2;
	era = (a >= 0 ? a : a - 399) / 400;
	ae = a - era * 400;
	de = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	ce = ae * 365 + ae / 4 - ae / 100 + de;
	return era * 146097 + ce - 719468;
}

/* «AAAA-MM-DDThh:mm:ssZ» (20 caracteres, justos) a segundos desde 1970; -1 si no lo es */
static int64_t fecha_de(const uint8_t *t, size_t n)
{
	static const char forma[] = "0000-00-00T00:00:00Z";
	static const uint8_t dias_mes[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	int v[6] = { 0 }, k = 0;
	size_t i;

	if (n != sizeof forma - 1)
		return -1;
	for (i = 0; i < n; i++) {
		if (forma[i] == '0') {
			if (t[i] < '0' || t[i] > '9')
				return -1;
			v[k] = v[k] * 10 + (t[i] - '0');
		} else if (t[i] != (uint8_t)forma[i]) {
			return -1;
		} else if (k < 5) {
			k++;
		}
	}
	if (v[0] < 1970 || v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > dias_mes[v[1] - 1] || v[3] > 23 || v[4] > 59 || v[5] > 59)
		return -1;
	if (v[1] == 2 && v[2] == 29 && !(v[0] % 4 == 0 && (v[0] % 100 || v[0] % 400 == 0)))
		return -1;
	return dias_de(v[0], v[1], v[2]) * 86400 + v[3] * 3600 + v[4] * 60 + v[5];
}

int firmacat_vigente(const uint8_t *cat, size_t n, int64_t ahora, int64_t *caduca, char *por, size_t cabe, char *corto,
		     size_t cabe_corto)
{
	size_t i = 0;
	int64_t c = -1;
	int vistas = 0;

	if (caduca)
		*caduca = 0;
	while (i < n) {
		size_t f = i, largo;

		while (f < n && cat[f] != '\n')
			f++;
		largo = f - i;
		if (largo && cat[i + largo - 1] == '\r')
			largo--;
		if (largo >= 7 && !memcmp(cat + i, "caduca=", 7)) {
			vistas++;
			c = fecha_de(cat + i + 7, largo - 7);
		}
		i = f + 1;
	}
	if (vistas != 1 || c < 0) {
		snprintf(por, cabe, "El catálogo %s: no se usa (sin esa fecha, cualquiera podría servir uno viejo, bien firmado, y esconder las actualizaciones de después).",
			 !vistas ? "no dice hasta cuándo vale (le falta «caduca=»)" : vistas > 1 ? "trae más de una fecha de caducidad («caduca=»)" :
			 "trae la fecha de caducidad («caduca=») mal escrita");
		snprintf(corto, cabe_corto, "el catálogo %s", !vistas ? "no trae caduca=" : vistas > 1 ? "trae caduca= repetida" : "trae caduca= mal escrita");
		return -1;
	}
	if (caduca)
		*caduca = c;
	if (ahora > c + FIRMACAT_MARGEN) {
		int64_t d = (ahora - c) / 86400;

		snprintf(por, cabe, "El catálogo caducó hace %lld día%s (vale hasta la fecha que trae firmada): no se usa. O el servidor aún no tiene uno nuevo, o alguien sirve uno viejo para que este equipo no vea las actualizaciones. Si la fecha de este equipo está mal, arréglala y prueba otra vez.",
			 (long long)d, d == 1 ? "" : "s");
		snprintf(corto, cabe_corto, "el catálogo caducó hace %lld días", (long long)d);
		return -1;
	}
	if (ahora > c) {
		snprintf(por, cabe, "El catálogo ya ha caducado (hace menos de %d días): se usa por si el reloj de este equipo va adelantado, pero el servidor tendría que tener ya uno nuevo.",
			 FIRMACAT_MARGEN / 86400);
		snprintf(corto, cabe_corto, "el catálogo ha caducado hace menos de %d días (se usa)", FIRMACAT_MARGEN / 86400);
		return 1;
	}
	if (c - ahora < FIRMACAT_AVISO) {
		int64_t d = (c - ahora + 86399) / 86400;

		snprintf(por, cabe, "El catálogo caduca dentro de %lld día%s: quien lo publica tiene que volver a firmarlo (catalogo64.py firma) antes de esa fecha, o este equipo dejará de actualizarse.",
			 (long long)d, d == 1 ? "" : "s");
		snprintf(corto, cabe_corto, "el catálogo caduca dentro de %lld días (se usa)", (long long)d);
		return 2;
	}
	por[0] = corto[0] = 0;
	return 0;
}
