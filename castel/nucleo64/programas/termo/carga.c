/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/carga.c - el Termómetro 64: la prueba de esfuerzo
 * y la de la memoria (carga.h). */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <time.h>
#include <unistd.h>
#include "carga.h"
#include "ram_alg.h"

/* ---- la prueba de esfuerzo ---- */
#define CA_MAX 64
static pthread_t hilos[CA_MAX];
static int n_hilos;
static atomic_int sigue;
static atomic_ullong vueltas;
static volatile double sumidero;	/* (que el compilador no se salte las cuentas) */

/* lo que calienta: coma flotante en vectores (el compilador usa SSE2/AVX si
 * puede) y enteros a la vez, sin tocar apenas la memoria */
static void *carga_hilo(void *a)
{
	double x[16], y[16];
	uint64_t h = (uint64_t)(uintptr_t)a * 0x9E3779B97F4A7C15ull + 1;
	int i, k;

	for (i = 0; i < 16; i++) {
		x[i] = 1.0 + i * 0.001;
		y[i] = 0.999999 - i * 0.0000001;
	}
	while (atomic_load_explicit(&sigue, memory_order_relaxed)) {
		for (k = 0; k < 20000; k++) {
			for (i = 0; i < 16; i++)
				x[i] = x[i] * y[i] + 0.0000001;
			h ^= h << 13;
			h ^= h >> 7;
			h ^= h << 17;
		}
		for (i = 0; i < 16; i++)
			if (x[i] < 0.5 || x[i] > 2.0)
				x[i] = 1.0;
		sumidero = x[h & 15] + (double)(h & 1);
		atomic_fetch_add_explicit(&vueltas, 1, memory_order_relaxed);
	}
	return NULL;
}

int ca_enciende(int n)
{
	int i;

	if (n_hilos)
		return 1;
	if (n <= 0) {
		long c = sysconf(_SC_NPROCESSORS_ONLN);

		n = c > 0 ? (int)c : 1;
	}
	if (n > CA_MAX)
		n = CA_MAX;
	atomic_store(&sigue, 1);
	for (i = 0; i < n; i++) {
		pthread_attr_t at;

		pthread_attr_init(&at);
		pthread_attr_setstacksize(&at, 65536);
		if (pthread_create(&hilos[i], &at, carga_hilo, (void *)(uintptr_t)(i + 1))) {
			pthread_attr_destroy(&at);
			break;
		}
		pthread_attr_destroy(&at);
	}
	n_hilos = i;
	if (!n_hilos)
		atomic_store(&sigue, 0);
	return n_hilos > 0;
}

void ca_apaga(void)
{
	int i;

	if (!n_hilos)
		return;
	atomic_store(&sigue, 0);
	for (i = 0; i < n_hilos; i++)
		pthread_join(hilos[i], NULL);
	n_hilos = 0;
}

int ca_hilos(void)
{
	return n_hilos;
}

uint64_t ca_vueltas(void)
{
	return atomic_load(&vueltas);
}

/* ---- la memoria ---- */
ca_memoria CM;
static pthread_t hilo_mem;
static int hay_hilo_mem;
static atomic_int para_mem;
static struct ra_fallos F;

static void al_fallo(void *ctx, volatile ra_u32 *dir, ra_u32 esperado, ra_u32 leido, int prueba)
{
	ra_apunta(&F, (ra_u64)(uintptr_t)dir, 0, esperado, leido, prueba, 0);
	CM.fallos = F.total;
}

static int hay_que_parar(void *ctx)
{
	return atomic_load(&para_mem);
}

/* un trozo con todas las pruebas; «hecho» y «total», para el %; 0 si se para */
static int prueba_trozo(volatile ra_u32 *p, ra_u32 n, int pasada)
{
	struct ra_ctx c;

	memset(&c, 0, sizeof c);
	c.fallo = al_fallo;
	c.parar = hay_que_parar;
#define PASO(k, x) do { CM.prueba = (k); x; if (c.parado || atomic_load(&para_mem)) return 0; } while (0)
	PASO(RA_LINEAS, ra_lineas(&c, p, n));
	PASO(RA_DIRECCION, ra_direccion(&c, p, n));
	PASO(RA_ANDANTES, ra_andantes(&c, p, n, pasada, 1));
	PASO(RA_ANDANTES, ra_andantes(&c, p, n, pasada, 0));
	PASO(RA_PATRON, ra_patron(&c, p, n, 0x55555555u));
	PASO(RA_PATRON, ra_patron(&c, p, n, 0xAAAAAAAAu));
	if (CM.completa) {
		PASO(RA_PATRON, ra_patron(&c, p, n, 0x00000000u));
		PASO(RA_PATRON, ra_patron(&c, p, n, 0xFFFFFFFFu));
		PASO(RA_PATRON, ra_patron(&c, p, n, 0x33333333u));
		PASO(RA_PATRON, ra_patron(&c, p, n, 0xCCCCCCCCu));
	}
	PASO(RA_INVERSIONES, ra_inversiones(&c, p, n, 0x9E3779B9u * (ra_u32)(pasada + 1) + (ra_u32)(uintptr_t)p));
#undef PASO
	return 1;
}

#define TROZO (64u << 20)

static void *memoria_hilo(void *a)
{
	unsigned char *b;
	uint64_t hecho = 0, total;
	struct timespec t0, t1;
	int pasada, ok = 1;

	clock_gettime(CLOCK_MONOTONIC, &t0);
	b = mmap(NULL, CM.octetos, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (b == MAP_FAILED) {
		snprintf(CM.resultado, sizeof CM.resultado, "No se puede apartar la memoria para la prueba (%llu MB).", (unsigned long long)(CM.octetos >> 20));
		CM.activa = 0;
		CM.acabada = 1;
		return NULL;
	}
	total = CM.octetos * (uint64_t)CM.pasadas;
	for (pasada = 0; pasada < CM.pasadas && ok; pasada++) {
		uint64_t o;

		CM.pasada = pasada + 1;
		for (o = 0; o < CM.octetos && ok; o += TROZO) {
			uint64_t n = CM.octetos - o < TROZO ? CM.octetos - o : TROZO;

			ok = prueba_trozo((volatile ra_u32 *)(b + o), (ra_u32)(n / 4), pasada);
			hecho += n;
			CM.pct = (int)(hecho * 100 / total);
		}
	}
	munmap(b, CM.octetos);
	clock_gettime(CLOCK_MONOTONIC, &t1);
	CM.segundos = (int)(t1.tv_sec - t0.tv_sec);
	if (!ok) {
		CM.cancelada = 1;
		snprintf(CM.resultado, sizeof CM.resultado, "Parada a mano (al %d %%): %llu fallos hasta entonces.", CM.pct, (unsigned long long)F.total);
	} else {
		struct ra_diag d;
		char t[700];

		ra_diagnostica(&F, &d);
		if (!F.total)
			snprintf(CM.resultado, sizeof CM.resultado, "BIEN: %llu MB probados %s(%d pasada%s), sin ningún fallo, en %d min %d s.",
				 (unsigned long long)(CM.octetos >> 20), CM.completa ? "a fondo " : "", CM.pasadas, CM.pasadas > 1 ? "s" : "", CM.segundos / 60, CM.segundos % 60);
		else {
			ra_diag_texto(&F, &d, t, sizeof t);
			snprintf(CM.resultado, sizeof CM.resultado, "MAL: %llu fallos en %llu MB. %s", (unsigned long long)F.total, (unsigned long long)(CM.octetos >> 20), t);
		}
	}
	CM.activa = 0;
	CM.acabada = 1;
	return NULL;
}

int ca_memoria_empieza(int completa)
{
	struct sysinfo si;
	uint64_t libre, quiero;

	if (CM.activa)
		return 1;
	if (hay_hilo_mem) {
		pthread_join(hilo_mem, NULL);
		hay_hilo_mem = 0;
	}
	memset(&CM, 0, sizeof CM);
	ra_fallos_empieza(&F);
	atomic_store(&para_mem, 0);
	if (sysinfo(&si) != 0) {
		snprintf(CM.resultado, sizeof CM.resultado, "No se sabe cuánta memoria hay libre.");
		CM.acabada = 1;
		return 0;
	}
	libre = (uint64_t)si.freeram * si.mem_unit;
	/* la rápida, una cuarta parte de la libre (hasta 1 GB); la completa, la
	 * mitad (hasta 4 GB), con más patrones y dos pasadas: lo demás sigue
	 * libre para el sistema */
	quiero = completa ? libre / 2 : libre / 4;
	if (quiero > (completa ? (4ull << 30) : (1ull << 30)))
		quiero = completa ? (4ull << 30) : (1ull << 30);
	quiero &= ~(uint64_t)(TROZO - 1);
	if (quiero < TROZO) {
		snprintf(CM.resultado, sizeof CM.resultado, "Queda muy poca memoria libre (%llu MB) para probarla.", (unsigned long long)(libre >> 20));
		CM.acabada = 1;
		return 0;
	}
	CM.completa = completa;
	CM.octetos = quiero;
	CM.pasadas = completa ? 2 : 1;
	CM.activa = 1;
	if (pthread_create(&hilo_mem, NULL, memoria_hilo, NULL)) {
		CM.activa = 0;
		snprintf(CM.resultado, sizeof CM.resultado, "No se puede empezar la prueba.");
		CM.acabada = 1;
		return 0;
	}
	hay_hilo_mem = 1;
	return 1;
}

void ca_memoria_para(void)
{
	atomic_store(&para_mem, 1);
	if (hay_hilo_mem) {
		pthread_join(hilo_mem, NULL);
		hay_hilo_mem = 0;
	}
}

uint64_t ca_memoria_ya(int mb)
{
	memset(&CM, 0, sizeof CM);
	ra_fallos_empieza(&F);
	atomic_store(&para_mem, 0);
	CM.octetos = (uint64_t)mb << 20;
	CM.pasadas = 1;
	CM.activa = 1;
	memoria_hilo(NULL);
	return F.total;
}
