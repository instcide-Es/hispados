/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/mtermo.c - MTERMO, la prueba del Termómetro 64
 * sin ventana (docs/64/HISPA-64.md, sección 54):
 *   MTERMO nucleo [SATA NVME]  lo del núcleo (Termo64): /dev/termo (de todos),
 *                    /dev/cpu/N/msr (solo uid 0, solo leer, la lista cerrada,
 *                    el MSR que el procesador no tiene: EIO sin pararse, en
 *                    cada procesador y 1.000 seguidas), los ioctl de la salud
 *                    de los discos (IDENTIFY, SMART y el registro de los NVMe;
 *                    las órdenes que no son de leer, no), el SMN y el PCI de
 *                    la lista; y lo mismo como uid 1000 (EACCES). SATA y NVME:
 *                    cuántos discos de cada uno se esperan
 *   MTERMO sensores [N]  sensores.c de verdad: el procesador, la batería, los
 *                    discos (N: cuántos, con su SMART o su salud leídos)
 *   MTERMO simula    sensores.c con la simulación (lo de las capturas)
 *   MTERMO memoria   la prueba de la memoria (64 MB): sin fallos; y con un
 *                    fallo de mentira (RA_SIMULA), el diagnóstico
 *   MTERMO carga     la carga de la prueba de esfuerzo en todos los procesadores
 * Cada una dice «MTERMO X: todo bien (...)» o sus «MAL:», y acaba con 0 o 1. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "sensores.h"
#include "carga.h"
#include "ram_alg.h"

#define TERMO_MSR_LISTA 0x544D0001
#define TERMO_SALUD 0x544D0002
#define TERMO_SMN 0x544D0003
#define TERMO_PCI 0x544D0004

static int mal;
static char hecho[2000];

static void MAL(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void MAL(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	printf("MAL: ");
	vprintf(f, a);
	printf("\n");
	va_end(a);
	mal++;
}

static void apunta(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void apunta(const char *f, ...)
{
	va_list a;
	size_t n = strlen(hecho);

	va_start(a, f);
	if (n && n < sizeof hecho - 2) {
		strcat(hecho, "; ");
		n += 2;
	}
	vsnprintf(hecho + n, sizeof hecho - n, f, a);
	va_end(a);
}

/* RA_SIMULA: un bit que se queda a 1 en una palabra (la de ...12340 de cada MB) */
static int fallo_simulado;
ra_u32 ra_simula_lee(volatile ra_u32 *p)
{
	ra_u32 v = *p;

	if (fallo_simulado && ((uintptr_t)p & 0xFFFFF) == 0x12340)
		v |= 1u << 5;
	return v;
}

void ra_simula_escribe(volatile ra_u32 *p, ra_u32 v)
{
	*p = v;
}

struct pedido {
	uint32_t n, bien;
	uint32_t msr[16];
	uint64_t val[16];
	uint32_t donde, nada;
};

struct salud {
	uint32_t clase, disco, que, registro;
	unsigned char d[512];
};

static long long valor(const char *t, const char *clave)
{
	char c[40];
	const char *p;

	snprintf(c, sizeof c, "%s=", clave);
	p = strstr(t, c);
	return p ? strtoll(p + strlen(c), NULL, 10) : -1;
}

static int lee_termo(char *t, size_t cabe)
{
	int fd = open("/dev/termo", O_RDONLY | O_CLOEXEC);
	ssize_t n;

	if (fd < 0)
		return -errno;
	n = read(fd, t, cabe - 1);
	t[n > 0 ? n : 0] = 0;
	if (read(fd, t + (n > 0 ? n : 0), 16) != 0)
		MAL("/dev/termo: la segunda lectura no da el fin del archivo");
	close(fd);
	return (int)n;
}

/* lo que no puede hacer uno que no es el administrador (en un hijo) */
static int como_usuario(void)
{
	pid_t h = fork();
	int st;

	if (h == 0) {
		char t[8192];
		int fd, r = 0;
		struct salud s;

		if (setresgid(1000, 1000, 1000) || setresuid(1000, 1000, 1000))
			_exit(10);
		fd = open("/dev/cpu/0/msr", O_RDONLY);
		if (fd >= 0 || errno != EACCES)
			r |= 1;
		if (lee_termo(t, sizeof t) <= 0 || !strstr(t, "cpus="))
			r |= 2;
		fd = open("/dev/termo", O_RDONLY);
		memset(&s, 0, sizeof s);
		s.clase = 1;
		s.que = 0xEC;
		if (fd < 0 || ioctl(fd, TERMO_SALUD, &s) == 0 || errno != EACCES)
			r |= 4;
		if (fd >= 0)
			close(fd);
		_exit(r);
	}
	if (h < 0 || waitpid(h, &st, 0) != h || !WIFEXITED(st))
		return -1;
	return WEXITSTATUS(st);
}

static int nucleo(int n_sata, int n_nvme)
{
	char t[8192];
	int fd, n, k, cpus, r;
	uint64_t v, mcg = 0;
	struct pedido q;
	long long antes, despues;

	n = lee_termo(t, sizeof t);
	cpus = (int)valor(t, "cpus");
	if (n <= 0 || !strstr(t, "termo=1") || cpus <= 0)
		MAL("/dev/termo no dice lo que debe (%d): %.200s", n, t);
	else {
		for (k = 0; k < cpus; k++) {
			char c[16];

			snprintf(c, sizeof c, "\ncpu=%d ", k);
			if (!strstr(t, c))
				MAL("/dev/termo no tiene la línea del procesador %d", k);
		}
		apunta("/dev/termo: %d procesadores, %lld SATA y %lld NVMe, la batería («bateria=%lld»)", cpus, valor(t, "discos sata"), valor(t, "nvme"), valor(t, "bateria"));
	}
	/* solo leer */
	fd = open("/dev/cpu/0/msr", O_RDWR);
	if (fd >= 0 || errno != EPERM)
		MAL("/dev/cpu/0/msr se abre para escribir (%d, %s)", fd, strerror(errno));
	fd = open("/dev/cpu/0/msr", O_RDONLY);
	if (fd < 0) {
		MAL("/dev/cpu/0/msr no se abre: %s", strerror(errno));
		return 1;
	}
	if (pread(fd, &mcg, 8, 0x179) != 8)
		MAL("MCG_CAP (179h) no se lee: %s", strerror(errno));
	if (pread(fd, &v, 8, 0x10) >= 0 || errno != EPERM)
		MAL("el TSC (10h, fuera de la lista) se deja leer (%s)", strerror(errno));
	if (pread(fd, &v, 4, 0x179) >= 0 || errno != EINVAL)
		MAL("leer 4 octetos no da EINVAL (%s)", strerror(errno));
	if (read(fd, &v, 8) >= 0 || errno != EINVAL)
		MAL("read sin posición no da EINVAL (%s)", strerror(errno));
	/* uno de la lista que el procesador no tiene: la excepción 13 recogida */
	r = (int)pread(fd, &v, 8, 0x64F);
	if (r == 8)
		apunta("64Fh se lee (el procesador lo tiene)");
	else if (errno != EIO)
		MAL("64Fh (que la máquina virtual no tiene) no da EIO: %s", strerror(errno));
	else
		apunta("MCG_CAP = %llXh; 64Fh, que no tiene: EIO (la excepción 13, recogida)", (unsigned long long)mcg);
	close(fd);
	/* en cada procesador, con la lista */
	for (k = 0; k < cpus; k++) {
		char ruta[40];

		snprintf(ruta, sizeof ruta, "/dev/cpu/%d/msr", k);
		fd = open(ruta, O_RDONLY);
		if (fd < 0) {
			MAL("%s no se abre: %s", ruta, strerror(errno));
			continue;
		}
		memset(&q, 0, sizeof q);
		q.n = 3;
		q.msr[0] = 0x179;
		q.msr[1] = 0x17A;
		q.msr[2] = 0x64F;
		if (ioctl(fd, TERMO_MSR_LISTA, &q) != 0)
			MAL("la lista en el procesador %d: %s", k, strerror(errno));
		else if (!(q.bien & 1) || q.val[0] != mcg || q.donde != (uint32_t)k)
			MAL("la lista en el procesador %d: bien %x, MCG_CAP %llX, corrió en %u", k, q.bien, (unsigned long long)q.val[0], q.donde);
		q.msr[1] = 0x10;
		if (ioctl(fd, TERMO_MSR_LISTA, &q) == 0 || errno != EPERM)
			MAL("una lista con uno de fuera (10h) no da EPERM");
		close(fd);
	}
	if (!mal)
		apunta("la lista (179h, 17Ah, 64Fh) en los %d procesadores, cada una en el suyo", cpus);
	fd = open("/dev/cpu/999/msr", O_RDONLY);
	if (fd >= 0 || errno != ENXIO)
		MAL("/dev/cpu/999/msr no da ENXIO (%s)", strerror(errno));
	/* 1.000 seguidas en el último (un hilo fijo en él cada vez): nada se pierde */
	lee_termo(t, sizeof t);
	antes = valor(t, "msr lecturas");
	{
		char ruta[40];
		struct timespec a, b;

		snprintf(ruta, sizeof ruta, "/dev/cpu/%d/msr", cpus - 1);
		fd = open(ruta, O_RDONLY);
		clock_gettime(CLOCK_MONOTONIC, &a);
		for (k = 0; k < 1000 && fd >= 0; k++)
			if (pread(fd, &v, 8, 0x179) != 8 || v != mcg) {
				MAL("la lectura %d en el procesador %d: %s", k, cpus - 1, strerror(errno));
				break;
			}
		clock_gettime(CLOCK_MONOTONIC, &b);
		if (fd >= 0)
			close(fd);
		lee_termo(t, sizeof t);
		despues = valor(t, "msr lecturas");
		if (despues - antes != 1000)
			MAL("el núcleo cuenta %lld lecturas, no 1000", despues - antes);
		else
			apunta("1.000 seguidas en el procesador %d en %ld ms", cpus - 1, (long)((b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000));
	}
	/* la salud de los discos */
	fd = open("/dev/termo", O_RDONLY);
	for (k = 0; k < n_sata; k++) {
		struct salud s;
		char m[48];
		int i;

		memset(&s, 0, sizeof s);
		s.clase = 1;
		s.disco = (uint32_t)k;
		s.que = 0xEC;
		if (ioctl(fd, TERMO_SALUD, &s) != 0) {
			MAL("IDENTIFY del SATA %d: %s", k, strerror(errno));
			continue;
		}
		for (i = 0; i < 20; i++) {
			m[2 * i] = (char)s.d[54 + 2 * i + 1];
			m[2 * i + 1] = (char)s.d[54 + 2 * i];
		}
		m[40] = 0;
		for (i = 39; i >= 0 && m[i] == ' '; i--)
			m[i] = 0;
		s.que = 0xD0;
		if (ioctl(fd, TERMO_SALUD, &s) != 0)
			MAL("SMART READ DATA del SATA %d: %s", k, strerror(errno));
		else
			apunta("SATA %d «%s»: IDENTIFY y SMART (la versión %u, el primer atributo %u)", k, m, s.d[0] | s.d[1] << 8, s.d[2]);
	}
	for (k = 0; k < n_nvme; k++) {
		struct salud s;

		memset(&s, 0, sizeof s);
		s.clase = 2;
		s.disco = (uint32_t)k;
		s.que = 2;
		if (ioctl(fd, TERMO_SALUD, &s) != 0)
			MAL("el registro de salud del NVMe %d: %s", k, strerror(errno));
		else
			apunta("NVMe %d: el registro de salud (%d °C, %u %% gastado)", k, (int)(s.d[1] | s.d[2] << 8) - 273, s.d[5]);
	}
	{
		struct salud s;
		uint32_t c[2];

		memset(&s, 0, sizeof s);
		s.clase = 1;
		s.que = 0xD8;	/* SMART ENABLE OPERATIONS: escribe, no vale */
		if (n_sata && (ioctl(fd, TERMO_SALUD, &s) == 0 || errno != EPERM))
			MAL("SMART ENABLE (D8h) no da EPERM");
		s.clase = 2;
		s.que = 3;
		if (n_nvme && (ioctl(fd, TERMO_SALUD, &s) == 0 || errno != EPERM))
			MAL("una orden NVMe que no es de leer no da EPERM");
		s.clase = 1;
		s.disco = 50;
		s.que = 0xEC;
		if (ioctl(fd, TERMO_SALUD, &s) == 0 || errno != ENOENT)
			MAL("el SATA 50 no da ENOENT");
		c[0] = 0x59800;
		if (ioctl(fd, TERMO_SMN, c) == 0)
			apunta("SMN: %08Xh", c[1]);
		else if (errno != ENXIO)
			MAL("el SMN en un procesador que no es AMD no da ENXIO (%s)", strerror(errno));
		c[0] = 0x12345;
		if (ioctl(fd, TERMO_SMN, c) == 0 || errno != EPERM)
			MAL("un SMN de fuera de la lista no da EPERM");
		c[0] = 0;
		if (ioctl(fd, TERMO_PCI, c) != 0 || c[1] == 0 || c[1] == 0xFFFFFFFFu)
			MAL("el PCI 0:0.0 (quién es el puente) no se lee");
		else
			apunta("el puente 0:0.0 es %04X:%04X", c[1] & 0xFFFF, c[1] >> 16);
		c[0] = 0x10;
		if (ioctl(fd, TERMO_PCI, c) == 0 || errno != EPERM)
			MAL("un registro PCI de fuera de la lista no da EPERM");
	}
	close(fd);
	r = como_usuario();
	if (r != 0)
		MAL("como uid 1000: %d (1: el MSR se abre; 2: /dev/termo no se lee; 4: la salud no da EACCES; 10: no cambia de uid)", r);
	else
		apunta("como uid 1000: /dev/termo sí, el MSR y la salud de los discos no (EACCES)");
	if (mal)
		return 1;
	printf("MTERMO nucleo: todo bien (%s)\n", hecho);
	return 0;
}

static int sensores(int simula, int discos)
{
	char g[24], h[24];
	int i;

	tm_empieza(simula);
	sleep(1);
	tm_lee();
	tm_lee();
	printf("procesador: %s; %d procesadores; TjMax %d; MSR %d; %s\n", TM.marca, TM.n_cpus, TM.tjmax, TM.msr, TM.no_hay);
	for (i = 0; i < TM.n_cpus; i++)
		printf("  núcleo %d %c: %s, %d MHz, %d %%\n", i, TM.c[i].tipo, tm_grados(g, TM.c[i].temp), TM.c[i].mhz, TM.c[i].ocupado);
	printf("batería: %d (%d %%, salud %d %%, %d ciclos)\n", TM.bat, TM.bat_pct, tm_bat_salud(), TM.bat_ciclos);
	for (i = 0; i < TM.n_disco; i++)
		printf("disco %s: %s, %s, %s\n", TM.d[i].nombre, TM.d[i].leido ? "leído" : "sin leer", di_salud_texto(TM.d[i].d.salud), tm_grados(h, TM.d[i].temp));
	for (i = 0; i < TM.n_gpu; i++)
		printf("gráfica %s: %s %s\n", TM.g[i].nombre, tm_grados(g, TM.g[i].temp), TM.g[i].porque);
	if (TM.n_cpus <= 0)
		MAL("no hay procesadores");
	if (simula && (TM.t_max == TM_NO || TM.n_disco != 1 || tm_bat_salud() != 87))
		MAL("la simulación no da lo de siempre");
	if (discos >= 0) {
		int leidos = 0;

		for (i = 0; i < TM.n_disco; i++)
			leidos += TM.d[i].leido;
		if (TM.n_disco != discos || leidos != discos)
			MAL("%d discos (%d leídos), no %d", TM.n_disco, leidos, discos);
	}
	if (mal)
		return 1;
	printf("MTERMO %s: todo bien (%d procesadores, %d discos, lo más caliente %s)\n", simula ? "simula" : "sensores", TM.n_cpus, TM.n_disco, tm_grados(g, TM.t_max));
	return 0;
}

static int memoria(void)
{
	uint64_t f = ca_memoria_ya(64);

	if (f || strncmp(CM.resultado, "BIEN", 4))
		MAL("64 MB sin fallo de mentira: %llu fallos: %s", (unsigned long long)f, CM.resultado);
	fallo_simulado = 1;
	f = ca_memoria_ya(64);
	fallo_simulado = 0;
	if (!f || strncmp(CM.resultado, "MAL", 3))
		MAL("con el fallo de mentira no se ve: %s", CM.resultado);
	if (mal)
		return 1;
	printf("MTERMO memoria: todo bien (64 MB sin fallos; con el bit 5 a 1 de mentira: %llu fallos y «%.160s»)\n", (unsigned long long)f, CM.resultado);
	return 0;
}

static int carga(void)
{
	long n = sysconf(_SC_NPROCESSORS_ONLN);
	uint64_t a;

	if (!ca_enciende(0))
		MAL("no se enciende la carga");
	sleep(2);
	a = ca_vueltas();
	if (ca_hilos() != (n > 64 ? 64 : n) || a == 0)
		MAL("la carga: %d hilos de %ld, %llu vueltas", ca_hilos(), n, (unsigned long long)a);
	ca_apaga();
	if (ca_hilos() != 0)
		MAL("la carga no se apaga");
	if (mal)
		return 1;
	printf("MTERMO carga: todo bien (%ld hilos, %llu vueltas en 2 s, apagada)\n", n, (unsigned long long)a);
	return 0;
}

int main(int argc, char **argv)
{
	const char *q = argc > 1 ? argv[1] : "";

	setvbuf(stdout, NULL, _IONBF, 0);
	if (!strcmp(q, "nucleo"))
		return nucleo(argc > 2 ? atoi(argv[2]) : 0, argc > 3 ? atoi(argv[3]) : 0);
	if (!strcmp(q, "sensores"))
		return sensores(0, argc > 2 ? atoi(argv[2]) : -1);
	if (!strcmp(q, "simula"))
		return sensores(1, -1);
	if (!strcmp(q, "memoria"))
		return memoria();
	if (!strcmp(q, "carga"))
		return carga();
	fprintf(stderr, "uso: MTERMO nucleo [SATA NVME] | sensores | simula | memoria | carga\n");
	return 2;
}
