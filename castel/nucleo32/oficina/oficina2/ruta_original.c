/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/ruta_original.c - ¿vale el «original=» de una copia de
 * recuperación? (hoy_clasica.c). Es donde Ctrl+G guardará el documento
 * recuperado sin preguntar: solo vale una ruta entera, con su unidad, sin
 * «..», sin letras de control, con cada trozo un nombre de verdad (ni vacío,
 * ni «.», ni acabado en punto o espacio, que FAT quita), fuera de \HISPA (el
 * sistema) y, con usuarios, fuera de las carpetas de los demás.
 *
 * pentium: en Hispa-Pentium «/» también separa (libc_pentium.c, fat.cas):
 * se cambia por «\» ANTES de mirar nada (vuelta de Claude 1, 10/12/2026:
 * «/HISPA/NUCLEO.BIN», «C:\HISPA/NUCLEO.BIN» o «C:\.\HISPA» pasaban). Fuera
 * de Hispa-Pentium (el anfitrión, las pruebas), una ruta de Linux («/...» o
 * relativa) vale si no lleva «..».
 * mia: la carpeta del usuario («C:\USUARIOS\ANA», sin «\» al final), o NULL
 * sin usuarios. Solo C de cadenas: se prueba sola (prueba_original.c). */
#include <string.h>
#include "ruta_original.h"

static char mayus(char x)
{
	return x >= 'a' && x <= 'z' ? (char)(x - 32) : x;
}

static int empieza(const char *a, const char *b)
{
	for (; *b; a++, b++)
		if (mayus(*a) != mayus(*b))
			return 0;
	return 1;
}

int ruta_original_vale(const char *o0, int pentium, const char *mia)
{
	char c[600];
	const char *q, *resto;
	size_t i, n = strlen(o0);

	if (!n || n >= sizeof c)
		return 0;
	memcpy(c, o0, n + 1);
	for (i = 0; c[i]; i++) {
		if ((unsigned char)c[i] < 32)
			return 0;
		if (pentium && c[i] == '/')
			c[i] = '\\';
	}
	for (q = c; *q; q++)
		if (q[0] == '.' && q[1] == '.' && (q == c || q[-1] == '\\' || q[-1] == '/') && (!q[2] || q[2] == '\\' || q[2] == '/'))
			return 0;
	if (!pentium && (c[0] == '/' || (c[0] != '\\' && !strchr(c, ':'))))
		return 1;	/* (el anfitrión: las pruebas) */
	if (!((c[0] >= 'A' && c[0] <= 'Z') || (c[0] >= 'a' && c[0] <= 'z')) || c[1] != ':' || c[2] != '\\')
		return 0;
	for (q = c + 2; *q; q++)
		if (*q == '\\') {
			const char *f = q + 1;

			while (*f && *f != '\\')
				f++;
			if (f == q + 1 || f[-1] == '.' || f[-1] == ' ')
				return 0;
		}
	resto = c + 2;
	if (empieza(resto, "\\HISPA\\") || (empieza(resto, "\\HISPA") && !resto[6]))
		return 0;
	if (empieza(resto, "\\USUARIOS\\")) {
		size_t k;

		if (!mia || !mia[0])
			return 0;
		k = strlen(mia);
		if (!empieza(c, mia) || c[k] != '\\')
			return 0;
	}
	return 1;
}
