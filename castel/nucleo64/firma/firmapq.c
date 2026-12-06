/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/firma/firmapq.c - FIRMAPQ: la firma poscuántica ML-DSA-65 (FIPS
 * 204; castel/nucleo32/ssh/mldsa65.c) en el anfitrión, para firmar el
 * catálogo de las actualizaciones de Hispa-64 (catalogo64.py la usa; la otra
 * firma, Ed25519, la hace catalogo64.py). ML-DSA puro, con el contexto
 * «hispa64-catalogo-v1» (MLDSA65_CTX_CATALOGO; con --contexto-vacio, sin él:
 * solo para la prueba de que una firma sin contexto no vale).
 *
 *   FIRMAPQ clave PRIVADA          una clave nueva: la semilla ξ (32 octetos
 *                                  del azar del sistema) a PRIVADA (600; no
 *                                  se pisa), «ML-DSA-65 <64 cifras>»; dice
 *                                  la pública (3904 cifras) y, por la salida
 *                                  de errores, su huella
 *   FIRMAPQ publica CLAVE          la pública (3904 cifras)
 *   FIRMAPQ huella CLAVE           su huella (las 16 primeras cifras de la
 *                                  SHA3-256 de la pública)
 *   FIRMAPQ cabecera CLAVE         firma/clave_mldsa65.h con esa pública
 *   FIRMAPQ firma PRIVADA ARCHIVO [--determinista]
 *                                  la firma de ARCHIVO (6618 cifras): la
 *                                  «hedged» (con 32 octetos del azar), o la
 *                                  determinista; antes de darla, la comprueba
 *   FIRMAPQ comprueba CLAVE ARCHIVO FIRMA
 *                                  0 si FIRMA (un archivo con las 6618
 *                                  cifras, o un CATALOGO.FIR: su línea
 *                                  «mldsa65 ») es buena para ARCHIVO
 * CLAVE: la privada (el archivo de «clave»), o la pública (sus 3904 cifras,
 * o un archivo que las tenga: un .pub o una clave_mldsa65.h).
 * Se compila con: gcc -std=gnu11 -O2 -I castel/nucleo32/ssh -I
 * castel/nucleo64/programas/instalar -I terceros/monocypher -o FIRMAPQ
 * firmapq.c mldsa65.c (catalogo64.py lo hace solo, en build/firmapq). */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "mldsa65.h"
#include "keccak.h"

static void falla(const char *t, const char *x)
{
	fprintf(stderr, "FIRMAPQ: %s%s%s\n", t, x ? ": " : "", x ? x : "");
	exit(1);
}

static void borra(void *p, size_t n)
{
	volatile unsigned char *v = p;

	while (n--)
		*v++ = 0;
}

static unsigned char *lee(const char *ruta, size_t *n)
{
	FILE *f = fopen(ruta, "rb");
	unsigned char *d = NULL;
	size_t cabe = 0, k;

	*n = 0;
	if (!f)
		return NULL;
	do {
		if (*n + 65536 + 1 > cabe) {
			cabe = 2 * cabe + 65536 + 1;
			d = realloc(d, cabe);
			if (!d)
				falla("sin memoria", NULL);
		}
		k = fread(d + *n, 1, cabe - *n - 1, f);
		*n += k;
	} while (k);
	fclose(f);
	d[*n] = 0;
	return d;
}

static int hexv(int c)
{
	return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* la primera tira de exactamente 2·n cifras hexadecimales de t (tras «tras»,
 * si no es NULL) a d: 0 bien */
static int saca_hex(const char *t, const char *tras, unsigned char *d, size_t n)
{
	const char *p = t;

	if (tras) {
		p = strstr(t, tras);
		if (!p)
			return -1;
		p += strlen(tras);
	}
	for (; *p; p++) {
		size_t k = 0, i;

		while (hexv((unsigned char)p[k]) >= 0)
			k++;
		if (k == 2 * n && (p == t || hexv((unsigned char)p[-1]) < 0)) {
			for (i = 0; i < n; i++)
				d[i] = (unsigned char)(hexv((unsigned char)p[2 * i]) << 4 | hexv((unsigned char)p[2 * i + 1]));
			return 0;
		}
		if (k)
			p += k - 1;
		if (tras)
			return -1;
	}
	return -1;
}

static void azar(unsigned char *d, size_t n)
{
	int fd = open("/dev/urandom", O_RDONLY);
	size_t h = 0;

	if (fd < 0)
		falla("no se puede leer /dev/urandom", strerror(errno));
	while (h < n) {
		ssize_t k = read(fd, d + h, n - h);

		if (k <= 0)
			falla("no se puede leer /dev/urandom", strerror(errno));
		h += (size_t)k;
	}
	close(fd);
}

/* la privada: «ML-DSA-65 <64 cifras>» -> ξ; -1 si no lo es */
static int lee_privada(const char *ruta, unsigned char xi[32])
{
	size_t n;
	unsigned char *d = lee(ruta, &n);
	int r;

	if (!d)
		return -1;
	r = strncmp((char *)d, "ML-DSA-65 ", 10) ? -1 : saca_hex((char *)d, "ML-DSA-65 ", xi, 32);
	borra(d, n);
	free(d);
	return r;
}

/* CLAVE: la privada (-> pk y sk) o la pública; 1 si era la privada */
static int lee_clave(const char *x, unsigned char pk[MLDSA65_PK], unsigned char sk[MLDSA65_SK])
{
	unsigned char xi[32];
	size_t n;
	unsigned char *d;

	if (!lee_privada(x, xi)) {
		mldsa65_claves_de(xi, pk, sk);
		borra(xi, sizeof xi);
		return 1;
	}
	d = lee(x, &n);
	/* una clave_mldsa65.h: lo de entre comillas tras «#define CLAVE_PQ_FAMILIA_HEX», junto */
	if (d && strstr((char *)d, "#define CLAVE_PQ_FAMILIA_HEX")) {
		char *p = strstr((char *)d, "#define CLAVE_PQ_FAMILIA_HEX") + 28, *q = (char *)d;
		int dentro = 0;

		for (; *p; p++)
			if (*p == '"')
				dentro = !dentro;
			else if (dentro)
				*q++ = *p;
		*q = 0;
	}
	if (!saca_hex(d ? (char *)d : x, NULL, pk, MLDSA65_PK)) {
		free(d);
		return 0;
	}
	falla("no es una clave ML-DSA-65 (ni la privada, «ML-DSA-65 <64 cifras>», ni la pública, 3904 cifras)", x);
	return -1;
}

static void di_hex(FILE *f, const unsigned char *d, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		fprintf(f, "%02x", d[i]);
	fputc('\n', f);
}

static void huella(const unsigned char pk[MLDSA65_PK], char h[17])
{
	esponja e;
	unsigned char x[8];
	int i;

	esp_inicia(&e, 136);	/* SHA3-256 (las 16 primeras cifras) */
	esp_absorbe(&e, pk, MLDSA65_PK);
	esp_cierra(&e, 0x06);
	esp_exprime(&e, x, 8);
	for (i = 0; i < 8; i++)
		snprintf(h + 2 * i, 3, "%02x", x[i]);
}

int main(int argc, char **argv)
{
	static unsigned char pk[MLDSA65_PK], sk[MLDSA65_SK], sig[MLDSA65_SIG];
	char h[17];
	const char *o = argc > 1 ? argv[1] : "";
	int r = 0;

	if (!strcmp(o, "clave") && argc == 3) {
		unsigned char xi[32];
		char t[80];
		int fd, i;

		fd = open(argv[2], O_WRONLY | O_CREAT | O_EXCL, 0600);
		if (fd < 0)
			falla(errno == EEXIST ? "ya existe: no se pisa una clave" : strerror(errno), argv[2]);
		azar(xi, 32);
		memcpy(t, "ML-DSA-65 ", 10);
		for (i = 0; i < 32; i++)
			snprintf(t + 10 + 2 * i, 3, "%02x", xi[i]);
		t[74] = '\n';
		if (write(fd, t, 75) != 75 || fsync(fd) || close(fd))
			falla("no se puede escribir", argv[2]);
		borra(t, sizeof t);
		mldsa65_claves_de(xi, pk, sk);
		borra(xi, sizeof xi);
		di_hex(stdout, pk, MLDSA65_PK);
		huella(pk, h);
		fprintf(stderr, "FIRMAPQ: clave ML-DSA-65 nueva en %s (la privada: guárdela fuera de línea); su huella, %s\n", argv[2], h);
	} else if ((!strcmp(o, "publica") || !strcmp(o, "huella") || !strcmp(o, "cabecera")) && argc == 3) {
		lee_clave(argv[2], pk, sk);
		huella(pk, h);
		if (!strcmp(o, "publica"))
			di_hex(stdout, pk, MLDSA65_PK);
		else if (!strcmp(o, "huella"))
			printf("%s\n", h);
		else {
			int i;

			printf("/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.\n"
			       " * nucleo64/firma/clave_mldsa65.h - la clave PÚBLICA ML-DSA-65 (FIPS 204) de\n"
			       " * la familia, la segunda firma (la poscuántica) del catálogo de las\n"
			       " * actualizaciones de Hispa-64 (ACTUALIZAR; la primera, Ed25519, es la de\n"
			       " * castel/nucleo32/clave.cas). La hace «firmapq cabecera PRIVADA» (LEEME.TXT,\n"
			       " * apartado 8); la privada NO está en el repositorio. */\n"
			       "#ifndef CLAVE_MLDSA65_H\n#define CLAVE_MLDSA65_H\n"
			       "#define CLAVE_PQ_FAMILIA_HUELLA \"%s\"\n#define CLAVE_PQ_FAMILIA_HEX \\\n", h);
			for (i = 0; i < MLDSA65_PK; i += 32) {
				int j;

				printf("\t\"");
				for (j = i; j < i + 32 && j < MLDSA65_PK; j++)
					printf("%02x", pk[j]);
				printf("\"%s\n", i + 32 < MLDSA65_PK ? " \\" : "");
			}
			printf("#endif\n");
		}
	} else if (!strcmp(o, "firma") && (argc == 4 || (argc == 5 && (!strcmp(argv[4], "--determinista") || !strcmp(argv[4], "--contexto-vacio"))))) {
		unsigned char xi[32], rnd[32];
		size_t n;
		unsigned char *m;
		int vacio = argc == 5 && !strcmp(argv[4], "--contexto-vacio");
		const unsigned char *cx = vacio ? NULL : (const unsigned char *)MLDSA65_CTX_CATALOGO;
		size_t ncx = vacio ? 0 : sizeof MLDSA65_CTX_CATALOGO - 1;

		if (lee_privada(argv[2], xi))
			falla("no es una clave privada ML-DSA-65 («ML-DSA-65 <64 cifras>»)", argv[2]);
		m = lee(argv[3], &n);
		if (!m)
			falla("no se puede leer", argv[3]);
		mldsa65_claves_de(xi, pk, sk);
		borra(xi, sizeof xi);
		azar(rnd, 32);
		mldsa65_firma(sk, m, n, cx, ncx, argc == 5 && !vacio ? NULL : rnd, sig);
		borra(sk, sizeof sk);
		borra(rnd, sizeof rnd);
		if (mldsa65_comprueba(pk, m, n, cx, ncx, sig))
			falla("la firma recién hecha no se comprueba bien (¡no se usa!)", argv[3]);
		di_hex(stdout, sig, MLDSA65_SIG);
		free(m);
	} else if (!strcmp(o, "comprueba") && argc == 5) {
		size_t n, nf;
		unsigned char *m, *f;

		lee_clave(argv[2], pk, sk);
		borra(sk, sizeof sk);
		m = lee(argv[3], &n);
		f = lee(argv[4], &nf);
		if (!m || !f)
			falla("no se puede leer", !m ? argv[3] : argv[4]);
		if (saca_hex((char *)f, strstr((char *)f, "mldsa65 ") ? "mldsa65 " : NULL, sig, MLDSA65_SIG))
			falla("no trae una firma ML-DSA-65 (6618 cifras)", argv[4]);
		r = mldsa65_comprueba(pk, m, n, (const unsigned char *)MLDSA65_CTX_CATALOGO, sizeof MLDSA65_CTX_CATALOGO - 1, sig) ? 1 : 0;
		huella(pk, h);
		printf("%s (ML-DSA-65, con la clave %s)\n", r ? "la firma NO es buena" : "la firma es buena", h);
		free(m);
		free(f);
	} else {
		fprintf(stderr, "uso: FIRMAPQ clave PRIVADA | publica CLAVE | huella CLAVE | cabecera CLAVE\n"
				"      | firma PRIVADA ARCHIVO [--determinista|--contexto-vacio] | comprueba CLAVE ARCHIVO FIRMA\n");
		return 2;
	}
	return r;
}
