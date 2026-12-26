/* pruebas_firma.c - prueba en el PC la firma de la carga por red de Hispa-ARM
 * (firma.c: SHA-512 y Ed25519), compilada con -fsanitize=address,undefined,
 * y la COMPARA caso por caso con el utils/firma/cripto16.c de la familia (del
 * que sale). Lee líneas de un fichero (o de la entrada, con «-»):
 *
 *   sha <datos hex | -> <SHA-512 hex> [trozo]
 *   ed <clave pública> <firma> <mensaje hex | -> <0|1> [estricta]
 *
 * «estricta»: un caso en el que firma.c es más estricta que cripto16.c a
 * propósito (la clave pública sin su codificación canónica): cripto16 puede
 * decir otra cosa. En todos los demás, los dos tienen que decir lo mismo.
 * Cada firma se comprueba con el mensaje entero y partido en tres trozos.
 *
 *   make pruebas-anfitrion
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "firma.h"

/* el de cripto16.c (compilado aparte, con -DCRIPTO_ANFITRION) */
int cr_firma(const u8 *firma, const u8 *pre, u32 npre, const u8 *msj, u32 n, const u8 *clave);

static int hex(const char *s, u8 *o, int max)
{
	int n = 0;
	if (!strcmp(s, "-"))
		return 0;
	while (s[0] && s[1] && n < max) {
		unsigned v;
		if (sscanf(s, "%2x", &v) != 1)
			return -1;
		o[n++] = (u8)v;
		s += 2;
	}
	return n;
}

int main(int narg, char **arg)
{
	static char lin[2200000];	/* la línea más larga: el millón de «a», en hex */
	FILE *f = narg > 1 && strcmp(arg[1], "-") ? fopen(arg[1], "r") : stdin;
	int ok = 0, mal = 0, num = 0, n_sha = 0, n_ed = 0, n_estrictas = 0, n_buenas = 0;
	if (!f) {
		perror(arg[1]);
		return 2;
	}
	if (firma_autoprueba(0) == 1)
		ok++;
	else {
		mal++;
		printf("MAL: la autocomprobación (K-9) no sale\n");
	}
	while (fgets(lin, sizeof lin, f)) {
		char *t[8];
		int nt = 0;
		char *p = strtok(lin, " \r\n");
		while (p && nt < 8) {
			t[nt++] = p;
			p = strtok(NULL, " \r\n");
		}
		num++;
		if (nt == 0 || t[0][0] == '#')
			continue;
		if (!strcmp(t[0], "sha") && nt >= 3) {
			/* justo del tamaño: si se lee de más, ASan lo dice */
			int largo_hex = (int)strlen(t[1]) / 2;
			u8 *dat = malloc(largo_hex ? (size_t)largo_hex : 1), r[64], e[64];
			int n = hex(t[1], dat, largo_hex), trozo = nt > 3 ? atoi(t[3]) : n;
			Sha512 s;
			hex(t[2], e, 64);
			if (trozo < 1)
				trozo = 1;
			sha512_inicia(&s);
			for (int i = 0; i < n; i += trozo)
				sha512_mas(&s, dat + i, (usize)(n - i < trozo ? n - i : trozo));
			sha512_fin(&s, r);
			n_sha++;
			if (!memcmp(r, e, 64))
				ok++;
			else {
				mal++;
				printf("MAL: sha, línea %d (%d octetos, trozos de %d)\n", num, n, trozo);
			}
			free(dat);
		} else if (!strcmp(t[0], "ed") && nt >= 5) {
			u8 k[32], fi[64];
			int largo_hex = !strcmp(t[3], "-") ? 0 : (int)strlen(t[3]) / 2;
			u8 *dat = malloc(largo_hex ? (size_t)largo_hex : 1);
			int quiere = atoi(t[4]), estricta = nt > 5 && !strcmp(t[5], "estricta");
			if (hex(t[1], k, 32) != 32 || hex(t[2], fi, 64) != 64) {
				mal++;
				printf("MAL: línea %d mal escrita\n", num);
				free(dat);
				continue;
			}
			int n = hex(t[3], dat, largo_hex);
			FirmaTrozo uno = { dat, (usize)n };
			int da = ed25519_comprueba(fi, k, &uno, 1);
			/* partido en tres (como etiqueta + cabecera + imagen) */
			int a = n / 3, b = n - n / 2;
			if (b < a)
				b = a;
			FirmaTrozo tres[3] = { { dat, (usize)a }, { dat + a, (usize)(b - a) }, { dat + b, (usize)(n - b) } };
			int da3 = ed25519_comprueba(fi, k, tres, 3);
			int ref = cr_firma(fi, dat, 0, dat, (u32)n, k);
			n_ed++;
			n_buenas += quiere;
			n_estrictas += estricta;
			if (da != quiere || da3 != quiere) {
				mal++;
				printf("MAL: ed, línea %d: da %d (en trozos, %d) y tiene que dar %d\n", num, da, da3, quiere);
			} else if (!estricta && ref != da) {
				mal++;
				printf("MAL: ed, línea %d: firma.c dice %d y cripto16.c dice %d\n", num, da, ref);
			} else
				ok++;
			free(dat);
		} else {
			mal++;
			printf("MAL: línea %d no entendida\n", num);
		}
	}
	printf("== firma.c en el anfitrión: %d SHA-512 y %d firmas (%d buenas, %d malas; %d casos «estrictos»): %d bien, %d mal ==\n",
	       n_sha, n_ed, n_buenas, n_ed - n_buenas, n_estrictas, ok, mal);
	return mal != 0;
}
