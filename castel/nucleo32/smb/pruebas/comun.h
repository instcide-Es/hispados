/* comun.h - lo común de las pruebas en el anfitrión de SMB.BIN.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef SMB_PRUEBAS_COMUN_H
#define SMB_PRUEBAS_COMUN_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int bien, mal;

static inline int hex_a(const char *h, unsigned char *d, int cabe)
{
	int n = 0, a = -1;

	for (; *h; h++) {
		int v;
		if (*h >= '0' && *h <= '9')
			v = *h - '0';
		else if (*h >= 'a' && *h <= 'f')
			v = *h - 'a' + 10;
		else if (*h >= 'A' && *h <= 'F')
			v = *h - 'A' + 10;
		else
			continue;
		if (a < 0)
			a = v;
		else {
			if (n >= cabe)
				return -1;
			d[n++] = (unsigned char)(a << 4 | v);
			a = -1;
		}
	}
	return n;
}

static inline void compara(const char *que, const void *hecho, const char *esperado_hex)
{
	unsigned char e[4096];
	int n = hex_a(esperado_hex, e, sizeof e), i;

	if (n > 0 && !memcmp(hecho, e, n)) {
		printf("  OK   %s\n", que);
		bien++;
	} else {
		printf("  FAIL %s\n        sale:   ", que);
		for (i = 0; i < n; i++)
			printf("%02x", ((const unsigned char *)hecho)[i]);
		printf("\n        espera: %s\n", esperado_hex);
		mal++;
	}
}

static inline void cierto(const char *que, int c)
{
	if (c) {
		printf("  OK   %s\n", que);
		bien++;
	} else {
		printf("  FAIL %s\n", que);
		mal++;
	}
}
#endif
