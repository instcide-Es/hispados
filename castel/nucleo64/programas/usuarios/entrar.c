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
 * acaba con 1.
 * [servidor] En la edición servidor (/etc/hispa-edicion), sin cuentas no hay
 * consola de uid 0: pide crear la primera cuenta (administrador, con su
 * contraseña dos veces, de 8 letras o más); la casa de antes pasa a ser suya
 * (como «USUARIOS crea»). Sin casa en el disco no se pueden guardar cuentas:
 * la consola se queda cerrada (se apaga con el botón). */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cuentas.h"

extern char **environ;

static int es_servidor(void)
{
	char t[16];
	FILE *f = fopen("/etc/hispa-edicion", "re");
	size_t n;
	if (!f)
		return 0;
	n = fread(t, 1, sizeof t - 1, f);
	fclose(f);
	return n >= 8 && !strncmp(t, "servidor", 8);
}

/* [servidor] la primera cuenta; 0 si se ha creado */
static int primera_cuenta(void)
{
	cu_usuario U[CU_MAX];
	char vis[64], nom[24], c[200], c2[200];
	int n;
	printf("\nHispa-Servidor: aún no hay ninguna cuenta. Para entrar en la consola, cree antes la del administrador.\n");
	if (cu_lee_linea("Nombre (por ejemplo, Carlos): ", vis, sizeof vis))
		return -1;
	cu_cuenta_de(vis, nom);
	if (!cu_nombre_valido(nom)) {
		printf("«%s» no vale para una cuenta (letras sin acentos, cifras, «-» y «_»; hasta 20; empieza por una letra).\n", vis);
		return 1;
	}
	if (cu_lee_clave("Contraseña nueva (8 o más): ", c, sizeof c) || cu_lee_clave("Otra vez: ", c2, sizeof c2))
		return -1;
	if (strlen(c) < 8 || strcmp(c, c2)) {
		printf("%s\n", strlen(c) < 8 ? "Tiene que tener 8 letras o más." : "No son iguales.");
		cu_borra(c, sizeof c);
		cu_borra(c2, sizeof c2);
		return 1;
	}
	if (cu_nucleo(2, nom)) {
		printf("No se puede crear la cuenta (%s).\n", strerror(errno));
		return 1;
	}
	n = cu_lee(U, CU_MAX);
	if (n < 1 || cu_hash(c, U[0].clave, sizeof U[0].clave)) {
		printf("No se puede leer la cuenta nueva.\n");
		return 1;
	}
	U[0].admin = 1;
	snprintf(U[0].visible, sizeof U[0].visible, "%s", vis);
	cu_borra(c, sizeof c);
	cu_borra(c2, sizeof c2);
	if (cu_escribe(U, n)) {
		printf("No se puede guardar la contraseña.\n");
		return 1;
	}
	printf("ENTRAR: la primera cuenta, «%s» (administrador), creada; la casa de antes es ahora /casa/%s\n", U[0].nombre, U[0].nombre);
	return 0;
}

int main(void)
{
	cu_usuario U[CU_MAX];
	int n, k, malas = 0;
	char nom[64], c[200], c2[200];

	for (;;) {
		n = cu_lee(U, CU_MAX);
		if (n < 1 && es_servidor()) {
			/* [servidor] sin cuentas: crear la primera; sin casa, nada */
			if (cu_nucleo(3, NULL) < 0) {
				printf("\nHispa-Servidor: no hay casa en el disco, y sin ella no se pueden guardar cuentas.\n"
				       "La consola se queda cerrada (se entra por SSH con llave, si la hay; se apaga con el botón).\n");
				fflush(stdout);
				for (;;)
					pause();
			}
			if (primera_cuenta() < 0)
				return 1;
			continue;
		}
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
