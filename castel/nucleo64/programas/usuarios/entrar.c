/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/entrar.c - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): ENTRAR, la entrada en la consola (sin
 * el escritorio). La arranca ORDENES cuando corre como uid 0 y hay cuentas:
 * pide el usuario y la contraseña (sin eco; Argon2id) y, si valen, el
 * proceso pasa a ser ese usuario (setgroups, setresgid y setresuid; HOME y
 * la carpeta, su casa) y ejecuta ORDENES otra vez, ya como él. El que aún
 * no tiene contraseña (el primero de una casa de antes) la pone ahí, dos
 * veces. Tras una mala, 2 s (y más con cada una seguida); sin decir si lo
 * malo es el usuario o la contraseña. Al acabarse la entrada (Ctrl+D), se
 * acaba con 1. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cuentas.h"

extern char **environ;

int main(void)
{
	cu_usuario U[CU_MAX];
	int n, k, malas = 0;
	char nom[64], c[200], c2[200];

	for (;;) {
		n = cu_lee(U, CU_MAX);
		if (n < 1) {
			/* (sin cuentas: la casa de un solo usuario; que siga el intérprete de siempre) */
			char *a[] = { "/ORDENES", NULL };

			setenv("HISPA_SIN_ENTRADA", "1", 1);
			execve("/ORDENES", a, environ);
			return 1;
		}
		printf("\nHispa-64: entrar. Cuentas:");
		for (k = 0; k < n; k++)
			printf(" %s", U[k].nombre);
		printf("\n");
		if (cu_lee_linea("Usuario: ", nom, sizeof nom))
			return 1;
		if (!nom[0])
			continue;
		k = cu_busca(U, n, nom);
		if (k >= 0 && !U[k].clave[0] && !cu_puede_poner(U, n, k)) {
			/* [etapa 13, U5] un administrador sin contraseña habiendo otro con ella */
			printf("«%s» es administrador y aún no tiene contraseña: que se la ponga otro administrador (USUARIOS clave %s).\n", U[k].visible, U[k].nombre);
			printf("ENTRAR: «%s», sin contraseña y administrador: no\n", U[k].nombre);
			sleep(2);
			continue;
		}
		if (k >= 0 && !U[k].clave[0]) {
			/* la primera vez: que la ponga */
			printf("«%s» aún no tiene contraseña: póngala ahora (dos veces).\n", U[k].visible);
			if (cu_lee_clave("Contraseña nueva: ", c, sizeof c) || cu_lee_clave("Otra vez: ", c2, sizeof c2))
				return 1;
			if (!c[0] || strcmp(c, c2)) {
				printf("%s\n", c[0] ? "No son iguales." : "No puede estar vacía.");
				cu_borra(c, sizeof c);
				cu_borra(c2, sizeof c2);
				continue;
			}
			if (cu_hash(c, U[k].clave, sizeof U[k].clave) || cu_escribe(U, n)) {
				printf("No se puede guardar la contraseña.\n");
				continue;
			}
			printf("ENTRAR: la contraseña de «%s», puesta\n", U[k].nombre);
		} else {
			int r = -1;

			if (cu_lee_clave("Contraseña: ", c, sizeof c))
				return 1;
			if (k >= 0)
				r = cu_comprueba(c, U[k].clave);
			if (r != 1) {
				malas++;
				cu_borra(c, sizeof c);
				sleep((unsigned)(malas < 5 ? 2 * malas : 10));
				printf("ENTRAR: usuario o contraseña mala (%d seguida%s)\n", malas, malas == 1 ? "" : "s");
				continue;
			}
		}
		cu_borra(c, sizeof c);
		cu_borra(c2, sizeof c2);
		if (cu_entra(&U[k])) {
			printf("ENTRAR: no se puede ser «%s»\n", U[k].nombre);
			return 1;
		}
		printf("ENTRAR: entra «%s» (uid %u%s), su casa /casa/%s\n", U[k].nombre, U[k].uid, U[k].admin ? ", administrador" : "", U[k].nombre);
		fflush(stdout);
		{
			char *a[] = { "/ORDENES", NULL };

			execve("/ORDENES", a, environ);
		}
		return 1;
	}
}
