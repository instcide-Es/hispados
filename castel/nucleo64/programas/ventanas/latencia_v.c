/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/latencia_v.c - Hispa-64: «ESCRITORIO
 * LATENCIA» (docs/64/HISPA-64.md, sección 85; las ideas 806 a 812 de SOMA,
 * escritas de nuevo): qué tecla, clic o programa ha causado un parón del
 * escritorio.
 *
 * Cada vuelta de VENTANAS (despertarse, leer lo que llega, mirar lo suyo,
 * componer y volcar) se mide por partes, con marcas con nombre (cuestan una
 * lectura del reloj y unas sumas): lo que va de una marca a la siguiente es
 * de la parte que dice la segunda. Pintar las ventanas va aparte por
 * programa. Lo que el hilo ha esperado en la cola del núcleo, listo pero sin
 * procesador, lo da el núcleo (la llamada 680, op 2: el tiempo en la cola y
 * la espera más larga, con el proceso que tenía el procesador): «quién usó
 * el procesador mientras el escritorio esperaba». La vuelta cuenta desde que
 * el núcleo la despierta (la espera de antes de empezar, más lo que tarda).
 * Se guardan: la peor vuelta con su desglose, la última tecla o clic y quién
 * la recibió, y un histograma (p95, de más de 16 y de más de 50 ms).
 * Lo piden (un datagrama «HLAT1» al socket abstracto «\0hispa-latencia»)
 * ESCRITORIO LATENCIA (escritorio_orden.c) y la prueba; «HLAT1 BORRA»
 * empieza de cero después de contestar. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/syscall.h>
#include "latencia_v.h"

#define LAT_NOMBRE "hispa-latencia"
#define N_PROG 8
#define N_MS 201		/* el histograma: de 0 a 199 ms, y 200 o más */

static const char *nombre_parte[LAT_N] = {
	"esperando el procesador", "leer el teclado, el ratón y los programas", "las ventanas de antes",
	"las contraseñas de administrador", "las notificaciones", "la cámara", "grabar discos",
	"los programas de fondo", "la captura", "la batería, el Wi-Fi y el reloj",
	"pintar el escritorio", "pintar las ventanas", "volcar a la pantalla"
};

typedef struct {
	char titulo[64];
	int pid;
	long long us;
} prog;

typedef struct {
	long long total, parte[LAT_N];
	prog p[N_PROG];
	int np;
	long long cola_antes, cola_medio;
	int culpa_pid;
	char culpa[16];
	long long culpa_us;
	char entrada[200];	/* la última tecla o clic antes de acabar la vuelta */
	long long entrada_hace;	/* cuánto antes de empezar la vuelta (us; <0: durante) */
} vuelta;

static void (*di_)(const char *, ...);
static int fd = -1;
static vuelta v, peor;
static long long t_marca, t_ini, cola0, cola_ant = -1;
static unsigned long long n_vueltas, mas16, mas50, hist[N_MS];
static char ult_entrada[200];
static long long ult_entrada_t;
static int hay_kernel = 1;

static long long us_ahora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

/* lo del núcleo (la 680, op 2): {t_cola, peor_cola, peor_pid, esperas_16, esperas_50, nombre[16]} */
static int del_nucleo(unsigned long long d[7])
{
	if (!hay_kernel)
		return -1;
	memset(d, 0, 7 * sizeof d[0]);
	if (syscall(680, 2, d)) {
		hay_kernel = 0;
		return -1;
	}
	return 0;
}

static void culpa_de(const unsigned long long d[7])
{
	long long us = (long long)(d[1] / 1000);

	if (us > v.culpa_us) {
		v.culpa_us = us;
		v.culpa_pid = (int)d[2];
		memcpy(v.culpa, &d[5], 15);
		v.culpa[15] = 0;
	}
}

void lat_inicia(void (*di)(const char *, ...))
{
	struct sockaddr_un a;

	di_ = di;
	fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return;
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	memcpy(a.sun_path + 1, LAT_NOMBRE, strlen(LAT_NOMBRE));
	if (bind(fd, (struct sockaddr *)&a, (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(LAT_NOMBRE)))) {
		di_("latencia: no se puede escuchar en «\\0%s» (%s)", LAT_NOMBRE, strerror(errno));
		close(fd);
		fd = -1;
		return;
	}
	di_("latencia: escuchando en «\\0%s»", LAT_NOMBRE);
}

void lat_empieza(void)
{
	unsigned long long d[7];

	memset(&v, 0, sizeof v);
	t_ini = t_marca = us_ahora();
	if (del_nucleo(d) == 0) {
		cola0 = (long long)(d[0] / 1000);
		if (cola_ant >= 0 && cola0 >= cola_ant)
			v.cola_antes = cola0 - cola_ant;
		culpa_de(d);
	}
}

void lat_marca(int parte)
{
	long long t = us_ahora();

	if (parte >= 0 && parte < LAT_N && t_ini)
		v.parte[parte] += t - t_marca;
	t_marca = t;
}

void lat_programa(const char *titulo, int pid)
{
	long long t = us_ahora(), us = t - t_marca;
	int k;

	t_marca = t;
	if (!t_ini)
		return;
	v.parte[LAT_VENTANAS] += us;
	for (k = 0; k < v.np; k++)
		if (v.p[k].pid == pid && !strcmp(v.p[k].titulo, titulo))
			break;
	if (k == v.np) {
		if (v.np == N_PROG)
			return;
		v.np++;
		snprintf(v.p[k].titulo, sizeof v.p[k].titulo, "%s", titulo);
		v.p[k].pid = pid;
		v.p[k].us = 0;
	}
	v.p[k].us += us;
}

void lat_entrada(const char *que, const char *ventana, int pid)
{
	if (pid > 0)
		snprintf(ult_entrada, sizeof ult_entrada, "%s en «%s» (proceso %d)", que, ventana, pid);
	else
		snprintf(ult_entrada, sizeof ult_entrada, "%s en %s", que, ventana);
	ult_entrada_t = us_ahora();
}

void lat_acaba(void)
{
	unsigned long long d[7];
	long long t = us_ahora(), ms;

	if (!t_ini)
		return;
	if (del_nucleo(d) == 0) {
		long long c = (long long)(d[0] / 1000);

		if (c >= cola0)
			v.cola_medio = c - cola0;
		cola_ant = c;
		culpa_de(d);
	}
	v.parte[LAT_COLA] = v.cola_antes + v.cola_medio;
	v.total = (t - t_ini) + v.cola_antes;
	if (ult_entrada[0]) {
		snprintf(v.entrada, sizeof v.entrada, "%s", ult_entrada);
		v.entrada_hace = t_ini - ult_entrada_t;
	}
	n_vueltas++;
	ms = v.total / 1000;
	hist[ms < N_MS - 1 ? ms : N_MS - 1]++;
	if (v.total > 16000)
		mas16++;
	if (v.total > 50000)
		mas50++;
	if (v.total > peor.total)
		peor = v;
	t_ini = 0;
}

int lat_fd(void)
{
	return fd;
}

static int p95(void)
{
	unsigned long long n = 0, lim = (n_vueltas * 95 + 99) / 100;
	int k;

	for (k = 0; k < N_MS; k++) {
		n += hist[k];
		if (n >= lim && n)
			return k;
	}
	return 0;
}

#define MS(x) (int)((x) / 1000), (int)(((x) / 100) % 10)

int lat_informe(char *d, int cabe)
{
	int n = 0, k, orden[LAT_N], i, j, dichas = 0;

#define PON(...) do { if (n < cabe) n += snprintf(d + n, (size_t)(cabe - n), __VA_ARGS__); } while (0)
	if (!n_vueltas) {
		PON("ESCRITORIO LATENCIA: aún no hay vueltas medidas");
		return n;
	}
	PON("ESCRITORIO LATENCIA: %llu vueltas; p95 %d ms; de más de 16 ms: %llu; de más de 50 ms: %llu.", n_vueltas, p95(), mas16, mas50);
	PON(" La más larga (%d,%d ms):", MS(peor.total));
	/* las partes, de más a menos (solo las de 0,1 ms o más) */
	for (k = 0; k < LAT_N; k++)
		orden[k] = k;
	for (i = 0; i < LAT_N; i++)
		for (j = i + 1; j < LAT_N; j++)
			if (peor.parte[orden[j]] > peor.parte[orden[i]]) {
				int x = orden[i];

				orden[i] = orden[j];
				orden[j] = x;
			}
	for (i = 0; i < LAT_N; i++) {
		k = orden[i];
		if (peor.parte[k] < 100)
			break;
		PON("%s %s %d,%d ms", dichas++ ? ";" : "", nombre_parte[k], MS(peor.parte[k]));
		if (k == LAT_COLA) {
			if (peor.culpa_pid > 0)
				PON(" (lo tenía %s, proceso %d)", peor.culpa[0] ? peor.culpa : "?", peor.culpa_pid);
			else if (peor.culpa[0])
				PON(" (lo tenía «%s», del núcleo)", peor.culpa);
		}
		if (k == LAT_VENTANAS && peor.np) {
			int m = 0;

			for (j = 1; j < peor.np; j++)
				if (peor.p[j].us > peor.p[m].us)
					m = j;
			PON(" (sobre todo «%s», proceso %d: %d,%d ms)", peor.p[m].titulo, peor.p[m].pid, MS(peor.p[m].us));
		}
	}
	if (!dichas)
		PON(" nada que pase de 0,1 ms");
	if (peor.entrada[0]) {
		if (peor.entrada_hace < 0)
			PON("; durante la vuelta llegó %s", peor.entrada);
		else
			PON("; lo último que llegó antes: %s, %d,%d ms antes", peor.entrada, MS(peor.entrada_hace));
	}
	PON(".");
	return n;
}

void lat_mira(void)
{
	char m[64], r[2048];
	struct sockaddr_un de;
	socklen_t dl;
	int n;

	if (fd < 0)
		return;
	for (;;) {
		dl = sizeof de;
		n = (int)recvfrom(fd, m, sizeof m - 1, 0, (struct sockaddr *)&de, &dl);
		if (n <= 0)
			return;
		m[n] = 0;
		if (strncmp(m, "HLAT1", 5))
			continue;
		lat_informe(r, sizeof r);
		di_("latencia: %s", r);
		if (dl > offsetof(struct sockaddr_un, sun_path))
			sendto(fd, r, strlen(r), 0, (struct sockaddr *)&de, dl);
		if (strstr(m, "BORRA")) {
			memset(&peor, 0, sizeof peor);
			n_vueltas = mas16 = mas50 = 0;
			memset(hist, 0, sizeof hist);
			di_("latencia: de cero");
		}
	}
}
