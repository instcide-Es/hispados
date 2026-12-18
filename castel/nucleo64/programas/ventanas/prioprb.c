/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/prioprb.c - Hispa-64: PRIOPRB, la prueba de
 * la prioridad del escritorio y del foco (docs/64/HISPA-64.md, sección 85;
 * pruebas_foco64.sh). Desde VENTANAS («PRIOPRB=modo=...»):
 *   acapara N S      N hilos que gastan el procesador sin parar durante S
 *                    segundos (un programa que acapara la CPU); antes,
 *                    «ESCRITORIO LATENCIA BORRA», y al acabar, «ESCRITORIO
 *                    LATENCIA» (lo que ha medido el escritorio mientras)
 *   ritmo S [tarde]  una ventana que quiere 60 cuadros por segundo, como las
 *                    consolas (duerme hasta 11 ms antes y cede el resto), S
 *                    segundos: cuántos cuadros llegan más de 8 ms tarde. Con
 *                    «tarde», empieza a contar cuando pierde el foco
 *   quieta           (1,5 s después) una ventana que no hace nada: se queda
 *                    con el foco
 *   paron MS         una ventana; con un clic en ella (o a los 4 s), tantos
 *                    hilos de tiempo real como procesadores gastan MS
 *                    milésimas sin parar (es uid 0): el escritorio se queda
 *                    sin procesador; luego «ESCRITORIO LATENCIA», que tiene
 *                    que decir que lo tenía PRIOPRB
 *   permisos         (en la consola, como uid 0) setpriority y
 *                    sched_setscheduler: como uid 0, todo; como «nadie»
 *                    (65534), solo bajar
 * Lo que pasa, por la salida («prioprb: ...»). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sched.h>
#include <pthread.h>
#include <spawn.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <sys/resource.h>
#include <errno.h>
#include "so.h"

extern char **environ;

/* (musl no hace sched_setscheduler: da ENOSYS a propósito; la llamada, a pelo) */
static int pon_politica(int pid, int pol, const struct sched_param *sp)
{
	return (int)syscall(144, (long)pid, (long)pol, sp);
}
static volatile int para;
static volatile long long hasta_us;

static long long us(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static void orden(const char *a1, const char *a2)
{
	char *argv[] = { "/ESCRITORIO", (char *)a1, (char *)a2, NULL };
	pid_t h;
	int st;

	if (posix_spawn(&h, argv[0], NULL, NULL, argv, environ) == 0)
		waitpid(h, &st, 0);
	else
		printf("prioprb: no se puede arrancar /ESCRITORIO\n");
	fflush(stdout);
}

static void *gasta(void *x)
{
	volatile unsigned long long n = 0;

	(void)x;
	while (!para)
		n++;
	return NULL;
}

static int acapara(int n, int s)
{
	pthread_t h[16];
	int k;

	if (n > 16)
		n = 16;
	orden("LATENCIA", "BORRA");
	printf("prioprb: acapara: %d hilos que gastan el procesador, %d s\n", n, s);
	fflush(stdout);
	for (k = 0; k < n; k++)
		pthread_create(&h[k], NULL, gasta, NULL);
	sleep((unsigned)s);
	para = 1;
	for (k = 0; k < n; k++)
		pthread_join(h[k], NULL);
	printf("prioprb: acapara: fin\n");
	fflush(stdout);
	orden("LATENCIA", NULL);
	return 0;
}

static u32 px[160 * 100];

static void pinta(int v, u32 c)
{
	int k;

	for (k = 0; k < 160 * 100; k++)
		px[k] = c;
	so_mapa(v, 0, 0, 160, 100, px, 160);
}

/* lo que llega a la ventana, sin esperar; el foco */
static int foco = -1;
static void lee(int v)
{
	so_suceso s;

	while (so_lee_suceso(v, &s, 0))
		if (s.clase == SO_FOCO)
			foco = s.foco;
}

static int ritmo(int s, int tarde)
{
	int v = so_ventana(tarde ? "Ritmo (sin foco)" : "Ritmo", 160, 100);
	long long t0, sig, ahora, peor = 0, cuadro = 16667, lim;
	int n = 0, n_tarde = 0, foco_al_empezar;
	long pr;

	if (!v) {
		printf("prioprb: ritmo: sin ventana\n");
		return 1;
	}
	pinta(v, 0x3060A0);
	if (tarde) {
		lim = us() + 15000000;
		while (foco != 0 && us() < lim) {
			lee(v);
			so_duerme(20);
		}
	} else {
		lim = us() + 3000000;
		while (foco != 1 && us() < lim) {
			lee(v);
			so_duerme(20);
		}
	}
	so_duerme(300);
	lee(v);
	foco_al_empezar = foco;
	printf("prioprb: ritmo: empieza (%s el foco), %d s\n", foco == 1 ? "con" : "sin", s);
	fflush(stdout);
	t0 = us();
	sig = t0 + cuadro;
	while (us() - t0 < (long long)s * 1000000) {
		/* como jg_espera_hasta de las consolas: dormir mientras quedan más
		 * de 11 ms; el resto, cediendo el procesador */
		for (;;) {
			ahora = us();
			if (sig - ahora > 11000)
				so_duerme(1);
			else if (ahora < sig)
				sched_yield();
			else
				break;
		}
		ahora = us();
		if (ahora - sig > 8000)
			n_tarde++;
		if (ahora - sig > peor)
			peor = ahora - sig;
		n++;
		lee(v);
		pinta(v, 0x3060A0 + (u32)(n & 0x3F));
		sig += cuadro;
		if (ahora > sig + 100000)	/* (muy tarde: se vuelve a la hora, como las consolas) */
			sig = ahora + cuadro;
	}
	pr = syscall(680, 3, (long)getpid());
	printf("prioprb: ritmo: %d cuadros, %d más de 8 ms tarde (%d,%d %%), el peor %lld ms; %s el foco; prioridad %ld\n", n, n_tarde,
	       n ? n_tarde * 100 / n : 0, n ? (n_tarde * 1000 / n) % 10 : 0, peor / 1000, foco_al_empezar == 1 ? "con" : "sin", pr);
	fflush(stdout);
	so_cierra_ventana(v);
	return 0;
}

static int quieta(void)
{
	int v;
	so_suceso s;

	so_duerme(1500);
	v = so_ventana("Quieta", 160, 100);
	if (!v)
		return 1;
	pinta(v, 0xA0A0A0);
	printf("prioprb: quieta: lista\n");
	fflush(stdout);
	while (so_lee_suceso(v, &s, 1))
		if (s.clase == SO_CERRAR)
			break;
	return 0;
}

static void *gasta_rt(void *x)
{
	struct sched_param sp = { .sched_priority = 50 };
	int r = pon_politica(0, SCHED_FIFO, &sp);

	(void)x;
	if (r)
		printf("prioprb: parón: sin tiempo real (%d)\n", r);
	while (us() < hasta_us)
		;
	return NULL;
}

static int paron(int ms)
{
	int v = so_ventana("Parón", 160, 100), n = (int)sysconf(_SC_NPROCESSORS_ONLN), k;
	long long lim;
	pthread_t h[16];
	so_suceso s;

	if (!v) {
		printf("prioprb: parón: sin ventana\n");
		return 1;
	}
	if (n < 1)
		n = 1;
	if (n > 16)
		n = 16;
	pinta(v, 0xA03030);
	orden("LATENCIA", "BORRA");
	printf("prioprb: parón: lista (un clic, o a los 4 s)\n");
	fflush(stdout);
	lim = us() + 4000000;
	while (us() < lim) {
		if (so_lee_suceso_plazo(v, &s, 50) && s.clase == SO_BAJA)
			break;
	}
	so_duerme(100);
	printf("prioprb: parón: %d ms con %d hilos de tiempo real\n", ms, n);
	fflush(stdout);
	hasta_us = us() + (long long)ms * 1000;
	for (k = 1; k < n; k++)
		pthread_create(&h[k], NULL, gasta_rt, NULL);
	{
		struct sched_param sp = { .sched_priority = 50 };
		long long t = 0;

		if (pon_politica(0, SCHED_FIFO, &sp))
			printf("prioprb: parón: sin tiempo real\n");
		/* (mientras, se le pinta la ventana: el escritorio quiere
		 * componerla y no tiene procesador) */
		while (us() < hasta_us)
			if (us() - t > 10000) {
				t = us();
				pinta(v, 0xA03030 + (u32)((t / 10000) & 0x1F));
			}
		sp.sched_priority = 0;
		pon_politica(0, SCHED_OTHER, &sp);
	}
	for (k = 1; k < n; k++)
		pthread_join(h[k], NULL);
	printf("prioprb: parón: hecho\n");
	fflush(stdout);
	so_duerme(500);
	orden("LATENCIA", NULL);
	so_cierra_ventana(v);
	return 0;
}

static int bien_, mal_;
static void mira(int c, const char *que)
{
	if (c)
		bien_++;
	else
		mal_++;
	printf("prioprb: permisos: %s %s\n", c ? "bien" : "MAL ", que);
}

static int permisos(void)
{
	struct sched_param sp = { .sched_priority = 10 };
	int r;

	errno = 0;
	mira(getpriority(PRIO_PROCESS, 0) == 0 && errno == 0, "getpriority: 0 al empezar");
	mira(setpriority(PRIO_PROCESS, 0, -5) == 0 && getpriority(PRIO_PROCESS, 0) == -5, "uid 0: nice -5 (sube)");
	mira(syscall(680, 3, (long)getpid()) == 1, "uid 0: con nice -5, interactiva");
	mira(pon_politica(0, SCHED_FIFO, &sp) == 0 && (int)syscall(145, 0) == SCHED_FIFO && syscall(680, 3, (long)getpid()) == 0, "uid 0: SCHED_FIFO, tiempo real");
	sp.sched_priority = 0;
	mira(pon_politica(0, SCHED_OTHER, &sp) == 0 && setpriority(PRIO_PROCESS, 0, 0) == 0 && syscall(680, 3, (long)getpid()) == 2, "uid 0: otra vez normal");
	if (setresgid(65534, 65534, 65534) || setresuid(65534, 65534, 65534)) {
		mira(0, "no se puede pasar a «nadie»");
		return 1;
	}
	errno = 0;
	r = setpriority(PRIO_PROCESS, 0, -1);
	mira(r == -1 && errno == EACCES, "nadie: nice -1 no (EACCES)");
	mira(setpriority(PRIO_PROCESS, 0, 12) == 0 && getpriority(PRIO_PROCESS, 0) == 12 && syscall(680, 3, (long)getpid()) == 3, "nadie: nice 12 (baja): de fondo");
	errno = 0;
	r = setpriority(PRIO_PROCESS, 0, 5);
	mira(r == -1 && errno == EACCES, "nadie: de 12 a 5 no (solo bajar)");
	sp.sched_priority = 10;
	errno = 0;
	r = pon_politica(0, SCHED_FIFO, &sp);
	mira(r == -1 && errno == EPERM, "nadie: SCHED_FIFO no (EPERM)");
	errno = 0;
	r = setpriority(PRIO_PROCESS, 1, 19);
	mira(r == -1 && (errno == EPERM || errno == ESRCH), "nadie: a otro proceso (el 1) no");
	errno = 0;
	r = (int)syscall(680, 1, (long)getpid());
	mira(r == -1 && errno == EPERM, "nadie: «el foco» (la 680) solo lo da el escritorio");
	printf("prioprb: permisos: %d bien, %d mal\n", bien_, mal_);
	return mal_ != 0;
}

int ofi_principal(const char *args)
{
	char a[256], *m, *x, *y;

	snprintf(a, sizeof a, "%s", args ? args : "");
	m = strtok(a, " ");
	x = strtok(NULL, " ");
	y = strtok(NULL, " ");
	if (m && !strcmp(m, "acapara"))
		return acapara(x ? atoi(x) : 4, y ? atoi(y) : 5);
	if (m && !strcmp(m, "ritmo"))
		return ritmo(x ? atoi(x) : 5, y && !strcmp(y, "tarde"));
	if (m && !strcmp(m, "quieta"))
		return quieta();
	if (m && !strcmp(m, "paron"))
		return paron(x ? atoi(x) : 100);
	if (m && !strcmp(m, "permisos"))
		return permisos();
	printf("uso: PRIOPRB acapara N S | ritmo S [tarde] | quieta | paron MS | permisos\n");
	return 2;
}
