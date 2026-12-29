/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mlineas.c - Hispa-64 (docs/64/HISPA-64.md, sección
 * 77): MLINEAS, las líneas de la consola, enteras. Tres hilos escriben líneas
 * cortas por la salida (un write por línea, cada 0,3 ms) durante 3 segundos
 * mientras el núcleo (PRMUSL, que lo sabe por el nombre) saca desde otro
 * procesador líneas que tardan 50 ms cada una, a medio escribir. Ni una línea
 * del núcleo puede salir con la de un programa en medio, ni al revés: lo mira
 * pruebas.sh en lo que sale por la serie (aquí no se puede ver). Con
 * «prueba=consolavieja» (lo de un programa espera la línea del núcleo solo
 * 200.000 vueltas, como antes), las del núcleo salen partidas.
 * «MLINEAS trozos»: cada hilo hace su línea con tres write (sin salto de línea
 * hasta el último, con 0,1 ms entre uno y otro) y el núcleo hace las suyas con
 * cuatro «escribir»: la línea tiene dueño hasta su salto, así que tampoco
 * puede salir ninguna con otra en medio. Con «prueba=lineavieja» (la línea se
 * suelta al acabar cada escribir y cada write, como antes), salen mezcladas.
 * «MLINEAS eterna»: un hilo escribe un punto cada 2 ms, sin salto de línea,
 * los 3 segundos: una línea que no acaba nunca. El núcleo, mientras, saca
 * líneas enteras cada 2 ms y cuenta cuántas ha podido: la línea eterna no
 * puede hacerle esperar su plazo entero en cada una (con «prueba=lineaeterna»,
 * sin los frenos, sí).
 * Hace falta más de un procesador. Acaba con «MLINEAS: N lineas escritas». */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define HILOS 3
#define SEGUNDOS 3

static long hechas[HILOS];
static struct timespec t0;

static double pasado(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_nsec - t0.tv_nsec) / 1e9;
}

static int trozos;

/* 0,1 ms sin soltar el procesador (por el reloj) */
static void un_poco(void)
{
	double t = pasado();
	while (pasado() - t < 0.0001) ;
}

static void *hilo_trozos(void *a)
{
	int h = (int)(long)a;
	char l[96];
	while (pasado() < SEGUNDOS) {
		int n = snprintf(l, sizeof l, "MTROZOS: hilo %d, ", h), bien = write(1, l, n) == n;
		un_poco();
		n = snprintf(l, sizeof l, "[linea %ld] ", hechas[h]); bien = bien && write(1, l, n) == n;
		un_poco();
		bien = bien && write(1, "[hecha a trozos] fin\n", 21) == 21;
		if (bien) hechas[h]++;
		usleep(300);
	}
	return NULL;
}

static void *hilo_eterna(void *a)
{
	(void)a;
	while (pasado() < SEGUNDOS) {
		if (write(1, ".", 1) == 1) hechas[0]++;
		usleep(2000);
	}
	write(1, "\n", 1);
	return NULL;
}

static void *hilo(void *a)
{
	int h = (int)(long)a;
	char l[96];
	while (pasado() < SEGUNDOS) {
		int n = snprintf(l, sizeof l, "MLINEAS: hilo %d, linea %ld, entera de principio a fin\n", h, hechas[h]);
		if (write(1, l, n) == n) hechas[h]++;
		usleep(300);
	}
	return NULL;
}

int main(int argc, char **argv)
{
	pthread_t t[HILOS];
	long total = 0;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	trozos = argc > 1 && !strcmp(argv[1], "trozos");
	int eterna = argc > 1 && !strcmp(argv[1], "eterna"), hilos = eterna ? 1 : HILOS;
	for (long i = 0; i < hilos; i++) pthread_create(&t[i], NULL, eterna ? hilo_eterna : trozos ? hilo_trozos : hilo, (void *)i);
	for (int i = 0; i < hilos; i++) { pthread_join(t[i], NULL); total += hechas[i]; }
	char l[96];
	int n = snprintf(l, sizeof l, "MLINEAS: %ld lineas escritas\n", total);
	write(1, l, n);
	return 0;
}
