/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/prueba_cuentas.c - Hispa-64, etapa 13: la prueba
 * de cu_puede_poner en el anfitrión (pruebas.sh; la revisión de seguridad, U5). */
#include <stdio.h>
#include <string.h>
#include "cuentas.h"
int main(void)
{
	cu_usuario u[3];
	int b = 0;
	memset(u, 0, sizeof u);
	u[0].admin = 1; u[1].admin = 1; u[2].admin = 0;
	b += cu_puede_poner(u, 3, 0) == 1;		/* el primero, sin ningún otro con contraseña */
	strcpy(u[1].clave, "$argon2id$x");
	b += cu_puede_poner(u, 3, 0) == 0;		/* administrador sin ella, otro con ella: no */
	b += cu_puede_poner(u, 3, 2) == 1;		/* uno normal: sí */
	b += cu_puede_poner(u, 3, 1) == 0;		/* ya la tiene */
	printf("cu_puede_poner: %d de 4\n", b);
	return b == 4 ? 0 : 1;
}
