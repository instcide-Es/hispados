/* prueba_cuentas.c - (AUDITORÍA 0.8.28, CO2 bis) guardar CUENTAS.INI y
 * volverlo a leer con todo a tope: las tres carpetas de 199 letras que puede
 * dar el servidor, la firma de 599 letras con renglones (cada «\n» son dos
 * octetos en el archivo) y la contraseña guardada (con «\» y algún «=»).
 * Hasta la 0.8.28 la línea de la cuenta iba a un búfer de 1.400 octetos y
 * snprintf la cortaba sin decirlo: «firma=» se quedaba sin su CR/LF y, al
 * releer, «clave=...» acababa dentro de la firma (se perdía la contraseña y
 * salía en los correos que se mandan).
 * Se enlaza con los objetos de Correo en Linux (anfitrion.sh, con ASan y
 * UBSan) en lugar de principal.o (esta es su correo_principal), y la llama
 * pruebas_correo.sh. Dice «bien ...» o «MAL ...».
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <string.h>
#include "correo.h"
#include "so.h"

static void llena(char *d, size_t cabe, char c)
{
	memset(d, c, cabe - 1);
	d[cabe - 1] = 0;
}

static int mal(const char *que)
{
	printf("MAL %s\n", que);
	return 1;
}

int correo_principal(void)
{
	static Cuenta nueva;
	Cuenta *c, guardada;
	char firma[600], clave[128];
	size_t i;
	int k;

	if (so_carpeta_datos(dir_datos, sizeof dir_datos))
		return mal("no se puede usar la carpeta (CORREO_DATOS)");
	n_cuentas = 0;
	if (cuenta_nueva(&nueva) < 0)
		return mal("cuenta_nueva");
	c = &cuentas[n_cuentas - 1];
	llena(c->nombre, sizeof c->nombre, 'n');
	llena(c->correo, sizeof c->correo, 'c');
	llena(c->visible, sizeof c->visible, 'v');
	llena(c->usuario, sizeof c->usuario, 'u');
	llena(c->entrada, sizeof c->entrada, 'e');
	llena(c->salida, sizeof c->salida, 's');
	llena(c->enviados, sizeof c->enviados, 'E');
	llena(c->borradores, sizeof c->borradores, 'B');
	llena(c->papelera, sizeof c->papelera, 'P');
	/* la firma: 599 letras, una de cada tres un salto de renglón */
	for (i = 0; i + 1 < sizeof firma; i++)
		firma[i] = i % 3 == 2 ? '\n' : (char)('a' + i % 26);
	firma[i] = 0;
	memcpy(c->firma, firma, sizeof firma);
	/* la clave: 127 letras, con «\», «=» y algún «#» */
	for (i = 0; i + 1 < sizeof clave; i++)
		clave[i] = "x\\=#k"[i % 5];
	clave[i] = 0;
	memcpy(c->clave, clave, sizeof clave);
	c->guardar_clave = 1;
	c->puerto_entrada = 993;
	c->puerto_salida = 465;
	guardada = *c;
	if (cuentas_guarda() < 0)
		return mal("cuentas_guarda no ha guardado una cuenta que cabe");
	memset(cuentas, 0, sizeof cuentas);
	n_cuentas = 0;
	k = cuentas_lee();
	if (k != 1)
		return mal("al releer CUENTAS.INI no sale una cuenta");
	c = &cuentas[0];
	if (strcmp(c->clave, clave))
		return mal("la contraseña guardada no vuelve (se ha perdido)");
	if (strcmp(c->firma, firma))
		return mal("la firma no vuelve igual (¿lleva dentro la contraseña?)");
	if (strstr(c->firma, "clave="))
		return mal("la contraseña está dentro de la firma");
	if (strcmp(c->enviados, guardada.enviados) || strcmp(c->borradores, guardada.borradores) || strcmp(c->papelera, guardada.papelera)
	    || strcmp(c->entrada, guardada.entrada) || strcmp(c->usuario, guardada.usuario) || strcmp(c->nombre, guardada.nombre))
		return mal("algún campo no vuelve igual");
	printf("bien: CUENTAS.INI con todo a tope (carpetas de 199, firma de 599 con renglones, clave de 127): de ida y vuelta, igual\n");
	return 0;
}
