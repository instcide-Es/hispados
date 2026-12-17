/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/serie.c - Hispa-64: la serie vista del
 * catálogo (el suelo contra la vuelta atrás), de ACTUALIZAR y de su vigía
 * (docs/64/HISPA-64.md, sección 77).
 *
 * [B5, 2.ª vuelta de la revisión] En Hispa-64, renombrar encima de un
 * archivo que ya está NO es atómico: Vfs64 borra primero el destino y luego
 * renombra (fat_renombra espera el destino ya borrado). Si se va la luz entre
 * los dos, ACTUALIZA.SER no está y queda ACTUALIZA.SNU (entero: se escribe
 * con fsync antes de renombrar). Por eso, al leer, la mayor de las dos; y al
 * escribir, nunca menos que lo que haya en cualquiera de ellas. (El renombrar
 * atómico de verdad, en vfs64.cas y fat64.cas, queda pendiente.)
 * Sin la red ni lo que se ve: se prueba en el anfitrión (prueba_serie.c,
 * con SIS=otra carpeta). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "actualizar.h"

#define SER SIS "/ACTUALIZA.SER"
#define SNU SIS "/ACTUALIZA.SNU"
/* [0.17, de Hispa-Servidor] la de la unidad: la serie del catálogo de cuando
 * se hizo la imagen (la pone imagen.sh; de solo leer). Recién instalado,
 * tampoco vale un catálogo de antes */
#ifndef SER_UNIDAD
#define SER_UNIDAD "/ACTUALIZA.SER"
#endif

/* el número de un archivo (0 si no está o no es un número) */
static uint64_t numero_de(const char *ruta, int *hay)
{
	char t[40];
	int fd = open(ruta, O_RDONLY | O_CLOEXEC);
	ssize_t n;

	*hay = 0;
	if (fd < 0)
		return 0;
	n = read(fd, t, sizeof t - 1);
	close(fd);
	if (n <= 0 || t[0] < '0' || t[0] > '9')
		return 0;
	t[n] = 0;
	*hay = 1;
	return strtoull(t, NULL, 10);
}

uint64_t lee_serie(void)
{
	int h1, h2, h3;
	uint64_t a = numero_de(SER, &h1), b = numero_de(SNU, &h2), c = numero_de(SER_UNIDAD, &h3);

	if (b > a)
		a = b;
	return c > a ? c : a;
}

static int escribe_(const char *ruta, const char *t, size_t n)
{
	int fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);

	if (fd < 0)
		return -1;
	if (write(fd, t, n) != (ssize_t)n || fsync(fd)) {
		close(fd);
		return -1;
	}
	return close(fd);
}

/* la serie s (o la que ya haya, si es mayor): ACTUALIZA.SNU con fsync,
 * renombrar, sync y leído otra vez. 0 bien */
int escribe_serie(uint64_t s)
{
	char t[32];
	uint64_t ya = lee_serie();
	int h;

	if (ya > s)
		s = ya;		/* (un .SNU de antes, mayor: no se baja) */
	snprintf(t, sizeof t, "%llu\n", (unsigned long long)s);
	if (escribe_(SNU, t, strlen(t)) || rename(SNU, SER))
		return -1;
	sync();
	if (numero_de(SER, &h) != s || !h) {
		errno = EIO;
		return -1;
	}
	return 0;
}
