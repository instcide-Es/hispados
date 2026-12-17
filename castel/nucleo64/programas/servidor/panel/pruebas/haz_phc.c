/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * haz_phc.c CLAVE - la contraseña en Argon2id (PHC), como la guarda USUARIOS:
 * para las cuentas de las pruebas del panel. */
#include <stdio.h>
#include "cuentas.h"
int main(int c, char **v)
{
	char p[200];
	if (c < 2 || cu_hash(v[1], p, sizeof p))
		return 1;
	puts(p);
	return 0;
}
