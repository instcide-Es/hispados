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
 *   MTERMO lectura   la prueba de lectura de los discos (lectura.c), con un
 *                    lector de guion (sin discos: en Linux y en Hispa-64): el
 *                    disco sano, un atasco, el del MSI GT80 (16,9 s por
 *                    lectura: cortada, y sin esperar de verdad), los trozos
 *                    que no se leen, el reintento, el minuto, los sectores de
 *                    4 K, el disco pequeño, la pausa por la prueba de esfuerzo,
 *                    parar a mano y el juicio de disco.c con lo leído
 *   MTERMO lee [N]   (Hispa-64, el administrador) la prueba de lectura de
 *                    verdad, con la llamada 602, en los N discos; y que a quien
 *                    no es el administrador no se le deja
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
#include "lectura.h"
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

/* ---- la prueba de lectura, con un lector de guion ---- */
struct guion {
	uint64_t sectores;	/* los del disco */
	unsigned sector;
	uint64_t us;		/* lo que «tarda» cada lectura */
	long atasco_desde, atasco_n;	/* las lecturas (por su número) que se atascan... */
	uint64_t atasco_us;	/* ...y lo que tardan */
	long mb_malo[2];	/* los MB que no se leen nunca (-1: ninguno) */
	long mb_duro;		/* el MB que se lee a la segunda (-1) */
	int duerme_us;		/* lo que tarda de verdad cada una (la pausa y parar) */
	/* lo que se cuenta */
	long lecturas, fuera, mal_n, duro_visto;
	uint64_t ultima_lba;
};

static int lector_guion(void *ctx, int clase, int k, uint64_t lba, unsigned n, unsigned char *d, uint64_t *us_falso)
{
	struct guion *g = ctx;
	long mb = (long)(lba * g->sector / 1048576u), num = g->lecturas++;

	if (lba + n > g->sectores || n * g->sector != LE_OCTETOS)
		g->fuera++;
	if ((uint64_t)n * g->sector != LE_OCTETOS)
		g->mal_n++;
	g->ultima_lba = lba;
	memset(d, 0x5A, LE_OCTETOS);	/* (que se pueda escribir entero: ASan) */
	if (g->duerme_us)
		usleep((useconds_t)g->duerme_us);
	*us_falso = g->us;
	if (num >= g->atasco_desde && num < g->atasco_desde + g->atasco_n)
		*us_falso = g->atasco_us;
	if (mb == g->mb_malo[0] || mb == g->mb_malo[1])
		return -1;
	if (mb == g->mb_duro && !g->duro_visto) {
		g->duro_visto = 1;
		return -1;
	}
	return 0;
}

static void guion_nuevo(struct guion *g, uint64_t mb, unsigned sector, uint64_t us)
{
	memset(g, 0, sizeof *g);
	g->sectores = mb * (1048576u / sector);
	g->sector = sector;
	g->us = us;
	g->atasco_desde = -1;
	g->mb_malo[0] = g->mb_malo[1] = g->mb_duro = -1;
	le_pon_lector(lector_guion, g);
}

static uint64_t ms_ya(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static int lectura(void)
{
	struct guion g;
	struct di_lectura l;
	struct di_disco d;
	char inf[4000];
	uint64_t t0;

	/* 1. un disco sano de 1 GB: 256 MB a saltos y 256 seguidos, de punta a punta */
	guion_nuevo(&g, 1024, 512, 300);
	t0 = ms_ya();
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	if (!l.hecha || l.mb_saltos != 256 || l.mb_seguido != 256 || l.lecturas != 8192 || l.errores || l.reintentos || l.lentas || l.cortada || g.fuera || g.lecturas != 8192)
		MAL("sano: hecha %d, %d+%d MB, %d lecturas, %d errores, %d reintentos, %d atascos, cortada %d, %ld fuera del disco", l.hecha, l.mb_saltos, l.mb_seguido, l.lecturas,
		    l.errores, l.reintentos, l.lentas, l.cortada, g.fuera);
	if (l.media_us != 300 || l.p99_us != 300 || l.max_us != 300 || l.us_saltos < 4096u * 300 || l.us_saltos > 4096u * 300 + 2000000u)
		MAL("sano: media %u, p99 %u, la peor %u us; a saltos %u us", l.media_us, l.p99_us, l.max_us, l.us_saltos);
	di_empieza(&d, DI_SATA, 2097152, 512, 0, "DISCO DE GUION");
	d.smart = 1;
	d.lee = l;
	di_juzga(&d);
	if (d.salud != DI_BIEN || !strstr(d.porque, "se lee entero sin errores ni atascos"))
		MAL("sano: el juicio es %s: %s", di_salud_texto(d.salud), d.porque);
	apunta("sano: 256 + 256 MB, 8.192 lecturas, BIEN");
	/* 2. un atasco de 0,8 s: ATENCIÓN, y se lee entero */
	guion_nuevo(&g, 1024, 512, 300);
	g.atasco_desde = 100;
	g.atasco_n = 1;
	g.atasco_us = 800000;
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	d.lee = l;
	di_juzga(&d);
	if (l.lentas != 1 || l.cortada || l.mb_saltos != 256 || l.mb_seguido != 256 || l.max_us != 800000 || d.salud != DI_ATENCION)
		MAL("un atasco: %d atascos, cortada %d, %d+%d MB, la peor %u us, %s", l.lentas, l.cortada, l.mb_saltos, l.mb_seguido, l.max_us, di_salud_texto(d.salud));
	apunta("un atasco de 0,8 s: con aviso");
	/* 3. el MSI GT80: desde la lectura 50, 16,9 s cada una. A la tercera ya es
	 * MAL y van más de 10 s de atascos: se deja (cortada 2), sin esperar de
	 * verdad los 50 s (el reloj de la prueba se adelanta) */
	guion_nuevo(&g, 1024, 512, 300);
	g.atasco_desde = 50;
	g.atasco_n = 1000000;
	g.atasco_us = 16900000;
	t0 = ms_ya();
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	d.lee = l;
	di_juzga(&d);
	if (l.lentas != 3 || l.cortada != 2 || g.lecturas != 53 || l.mb_seguido != 0 || d.salud != DI_MAL || !strstr(d.porque, "se ha atascado 3 veces"))
		MAL("GT80: %d atascos, cortada %d, %ld lecturas, %d MB seguidos, %s: %s", l.lentas, l.cortada, g.lecturas, l.mb_seguido, di_salud_texto(d.salud), d.porque);
	if (ms_ya() - t0 > 5000)
		MAL("GT80: la prueba ha esperado de verdad (%llu ms)", (unsigned long long)(ms_ya() - t0));
	di_informe(&d, 1, 0, inf, (int)sizeof inf);
	if (!strstr(inf, "cortada antes de acabar (el disco se atascaba"))
		MAL("GT80: el informe no dice que se cortó por atascarse: %.300s", inf);
	if (di_veredicto(&d, 1, 1, inf, (int)sizeof inf) <= 0 || !strstr(inf, "DISCO MAL") || !strstr(inf, "puede ser la causa de los parones"))
		MAL("GT80: el veredicto: %.300s", inf);
	apunta("GT80 (16,9 s por lectura): MAL a la 3.ª, cortada sin esperar (%llu ms de verdad)", (unsigned long long)(ms_ya() - t0));
	/* 3 b. una sola lectura de 16,9 s y luego bien: ATENCIÓN, no se corta por atascos */
	guion_nuevo(&g, 1024, 512, 300);
	g.atasco_desde = 50;
	g.atasco_n = 1;
	g.atasco_us = 16900000;
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	if (l.lentas != 1 || l.cortada == 2 || l.mb_saltos != 256)
		MAL("un atasco de 16,9 s: %d atascos, cortada %d, %d MB a saltos", l.lentas, l.cortada, l.mb_saltos);
	/* 4. dos MB que no se leen (ni reintentando) y uno que se lee a la segunda */
	guion_nuevo(&g, 1024, 512, 300);
	g.mb_malo[0] = 0;	/* (el primero: a saltos y seguido) */
	g.mb_malo[1] = 1023;	/* (el último: a saltos) */
	g.mb_duro = 100;
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	d.lee = l;
	di_juzga(&d);
	if (l.errores != 3 || l.reintentos != 1 || l.err_mb[0] != 0 || l.err_mb[1] != 1023 || l.err_mb[2] != 0 || l.cortada || d.salud != DI_MAL || !strstr(d.porque, "3 trozos no se han podido leer"))
		MAL("ilegibles: %d errores (MB %u, %u, %u), %d reintentos, cortada %d, %s: %s", l.errores, l.err_mb[0], l.err_mb[1], l.err_mb[2], l.reintentos, l.cortada,
		    di_salud_texto(d.salud), d.porque);
	/* (del MB malo solo se pide la primera lectura, dos veces: no se queda en lo malo) */
	if (l.lecturas != 8192 - 3 * 15)
		MAL("ilegibles: %d lecturas, no %d", l.lecturas, 8192 - 3 * 15);
	apunta("trozos que no se leen: 3 errores (MB 0, 1023 y 0), 1 reintento, MAL");
	/* 4 b. ilegible y además lento (10 s cada intento): se deja el disco */
	guion_nuevo(&g, 1024, 512, 300);
	g.mb_malo[0] = 0;
	g.atasco_desde = 0;
	g.atasco_n = 2;
	g.atasco_us = 6000000;
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	if (l.errores != 1 || l.cortada != 2 || g.lecturas != 2)
		MAL("ilegible y lento: %d errores, cortada %d, %ld lecturas", l.errores, l.cortada, g.lecturas);
	/* 5. un disco lento sin atascos (20 ms por lectura): a saltos, dos tercios
	 * del minuto; seguido, lo que queda; cortada al minuto */
	guion_nuevo(&g, 1024, 512, 20000);
	t0 = ms_ya();
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	d.lee = l;
	di_juzga(&d);
	if (l.cortada != 1 || l.lentas || l.mb_saltos < 120 || l.mb_saltos > 130 || l.mb_seguido < 55 || l.mb_seguido > 66 || d.salud != DI_BIEN || !strstr(d.porque, "se acabó el minuto"))
		MAL("el minuto: cortada %d, %d + %d MB, %s: %s", l.cortada, l.mb_saltos, l.mb_seguido, di_salud_texto(d.salud), d.porque);
	if (ms_ya() - t0 > 5000)
		MAL("el minuto: ha esperado de verdad (%llu ms)", (unsigned long long)(ms_ya() - t0));
	apunta("lento (20 ms por lectura): cortada al minuto con %d + %d MB", l.mb_saltos, l.mb_seguido);
	/* 6. sectores de 4 K (16 por lectura) y un disco de más de 2 TB (3 TB): no se sale */
	guion_nuevo(&g, 3u * 1024 * 1024, 4096, 200);
	le_mide(2, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	if (!l.hecha || l.mb_saltos != 256 || l.mb_seguido != 256 || g.fuera || g.mal_n || l.errores)
		MAL("4 K y 3 TB: hecha %d, %d + %d MB, %ld fuera, %ld de otro tamaño", l.hecha, l.mb_saltos, l.mb_seguido, g.fuera, g.mal_n);
	apunta("4 K y 3 TB: bien, sin salirse");
	/* 7. un disco de 64 MB (los de QEMU): 64 + 64; y uno de 1 MB, sin prueba */
	guion_nuevo(&g, 64, 512, 200);
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	if (!l.hecha || l.mb_saltos != 64 || l.mb_seguido != 64 || g.fuera)
		MAL("64 MB: hecha %d, %d + %d MB, %ld fuera", l.hecha, l.mb_saltos, l.mb_seguido, g.fuera);
	guion_nuevo(&g, 1, 512, 200);
	le_mide(1, 0, g.sectores, g.sector, LE_TOPE_S, &l);
	if (l.hecha || g.lecturas)
		MAL("1 MB: se ha probado (%ld lecturas)", g.lecturas);
	le_mide(1, 0, 2097152, 0, LE_TOPE_S, &l);
	if (l.hecha)
		MAL("sector de 0 octetos: se ha probado");
	apunta("64 MB: 64 + 64; 1 MB: sin prueba");
	/* 8. con el hilo (como TERMO): la simulación de sensores.c tiene un NVMe;
	 * la pausa por la prueba de esfuerzo, y el juicio al releer los discos */
	tm_empieza(1);
	guion_nuevo(&g, 1024, 512, 300);
	g.sectores = TM.d[0].sectores;	/* (el disco de la simulación: 477 GB) */
	le_pausa(1);
	if (!le_empieza() || !LE.activa)
		MAL("el hilo no empieza");
	else {
		int i;
		long antes;

		if (le_empieza())
			MAL("empieza dos veces a la vez");
		for (i = 0; i < 100 && !strstr(le_dice(inf, sizeof inf), "En pausa"); i++)
			usleep(50000);
		antes = g.lecturas;
		usleep(300000);
		if (!strstr(le_dice(inf, sizeof inf), "En pausa") || g.lecturas != antes)
			MAL("la pausa: «%s», %ld lecturas mientras", inf, g.lecturas - antes);
		le_pausa(0);
		for (i = 0; i < 600 && LE.activa; i++)
			usleep(50000);
		le_para(1);
		tm_discos();
		if (g.fuera)
			MAL("con el hilo: %ld lecturas fuera del disco", g.fuera);
		if (LE.activa || LE.vez != 1 || !TM.d[0].d.lee.hecha || !TM.d[0].d.lee.con_carga || TM.d[0].d.lee.mb_seguido != 256 || TM.d[0].d.salud != DI_BIEN
		    || !strstr(TM.d[0].d.porque, "se lee entero"))
			MAL("con el hilo: activa %d, vez %ld, hecha %d, con carga %d, %d MB seguidos, %s: %s («%s»)", LE.activa, LE.vez, TM.d[0].d.lee.hecha, TM.d[0].d.lee.con_carga,
			    TM.d[0].d.lee.mb_seguido, di_salud_texto(TM.d[0].d.salud), TM.d[0].d.porque, le_dice(inf, sizeof inf));
		/* (lo esperado no cuenta en los MB/s: 4.096 lecturas de 300 us) */
		if (TM.d[0].d.lee.us_saltos > 4096u * 300 + 3000000u)
			MAL("la pausa cuenta en los MB/s (%u us a saltos)", TM.d[0].d.lee.us_saltos);
		apunta("con el hilo y la pausa de la prueba de esfuerzo: «%s»", le_dice(inf, sizeof inf));
	}
	/* 9. parar a mano: lo del disco a medias no cuenta y lo de antes se queda */
	guion_nuevo(&g, 1024, 512, 300);
	g.sectores = TM.d[0].sectores;
	g.duerme_us = 2000;
	g.atasco_desde = 0;
	g.atasco_n = 1;
	g.atasco_us = 800000;	/* (si contara, sería ATENCIÓN) */
	if (!le_empieza())
		MAL("el hilo no empieza otra vez");
	else {
		usleep(200000);
		le_para(1);
		tm_discos();
		if (LE.activa || !LE.parada || LE.vez != 2 || TM.d[0].d.lee.lentas || TM.d[0].d.salud != DI_BIEN || !strstr(le_dice(inf, sizeof inf), "Parada a mano"))
			MAL("parar: activa %d, parada %d, vez %ld, %d atascos, %s («%s»)", LE.activa, LE.parada, LE.vez, TM.d[0].d.lee.lentas, di_salud_texto(TM.d[0].d.salud), le_dice(inf, sizeof inf));
		apunta("parar a mano: lo de antes se queda");
	}
	/* 10. un disco que se estropea entre dos pruebas: la segunda manda */
	guion_nuevo(&g, 1024, 512, 300);
	g.sectores = TM.d[0].sectores;
	g.mb_malo[0] = 10;	/* (de los 256 MB seguidos del principio) */
	if (le_empieza()) {
		int i;

		for (i = 0; i < 600 && LE.activa; i++)
			usleep(50000);
		le_para(1);
		tm_discos();
		if (TM.d[0].d.salud != DI_MAL || TM.d[0].d.lee.errores < 1 || !strstr(le_dice(inf, sizeof inf), "1 con atascos o trozos que no se leen"))
			MAL("la segunda prueba: %s, %d errores («%s»)", di_salud_texto(TM.d[0].d.salud), TM.d[0].d.lee.errores, le_dice(inf, sizeof inf));
	} else
		MAL("el hilo no empieza la tercera vez");
	le_pon_lector(NULL, NULL);
	le_olvida();
	if (mal)
		return 1;
	printf("MTERMO lectura: todo bien (%s)\n", hecho);
	return 0;
}

/* (Hispa-64) la de verdad: la llamada 602 LEE en los discos que haya */
static int lee(int discos)
{
	const char *no = NULL;
	char v1[900];
	int i;
	pid_t h;
	int st;

	v1[0] = 0;
	tm_empieza(0);
	if (discos >= 0 && TM.n_disco != discos)
		MAL("%d discos, no %d", TM.n_disco, discos);
	if (!le_puede(&no))
		MAL("no se puede: %s", no ? no : "?");
	for (i = 0; i < TM.n_disco && !mal; i++) {
		struct di_lectura l;
		uint64_t mb = TM.d[i].sectores / (1048576u / (TM.d[i].sector ? TM.d[i].sector : 512));
		int esperado = mb < 256 ? (int)mb : 256;

		le_mide(TM.d[i].clase, TM.d[i].k, TM.d[i].sectores, TM.d[i].sector, LE_TOPE_S, &l);
		printf("disco %s (%llu MB, sectores de %u): %d + %d MB, %d lecturas, a saltos %u us, seguido %u us, media %u us, p99 %u us, la peor %u us, %d errores, %d reintentos, %d atascos, cortada %d\n",
		       TM.d[i].nombre, (unsigned long long)mb, TM.d[i].sector, l.mb_saltos, l.mb_seguido, l.lecturas, l.us_saltos, l.us_seguido, l.media_us, l.p99_us, l.max_us, l.errores,
		       l.reintentos, l.lentas, l.cortada);
		if (!l.hecha || l.errores || l.mb_saltos != esperado || l.mb_seguido != esperado || l.lecturas != esperado * 32 || !l.us_seguido || !l.max_us)
			MAL("%s: hecha %d, %d + %d MB (se esperaban %d), %d errores", TM.d[i].nombre, l.hecha, l.mb_saltos, l.mb_seguido, esperado, l.errores);
	}
	/* fuera del disco: el núcleo no lo deja (y aquí cuenta como un trozo que no se lee) */
	if (TM.n_disco && !mal) {
		struct di_lectura l;

		le_mide(TM.d[0].clase, TM.d[0].k, TM.d[0].sectores * 2, TM.d[0].sector, LE_TOPE_S, &l);
		if (!l.errores)
			MAL("leer más allá del final del disco no da error");
	}
	/* con el hilo, y los discos juzgados con lo leído */
	if (!mal && TM.n_disco) {
		if (!le_empieza())
			MAL("el hilo no empieza");
		for (i = 0; i < 1500 && LE.activa; i++)
			usleep(100000);
		le_para(1);
		tm_discos();
		for (i = 0; i < TM.n_disco; i++)
			if (!TM.d[i].d.lee.hecha || TM.d[i].d.lee.errores || !strstr(TM.d[i].d.porque, "sin errores ni atascos"))
				MAL("%s, con el hilo: hecha %d, %d errores, %s: %s", TM.d[i].nombre, TM.d[i].d.lee.hecha, TM.d[i].d.lee.errores, di_salud_texto(TM.d[i].d.salud), TM.d[i].d.porque);
		printf("%s\n", le_dice(v1, sizeof v1));
	}
	/* quien no es el administrador: ni puede, ni el núcleo le deja */
	h = fork();
	if (h == 0) {
		struct di_lectura l;
		int r = 0;

		if (setresgid(1000, 1000, 1000) || setresuid(1000, 1000, 1000))
			_exit(10);
		if (le_puede(NULL))
			r |= 1;
		if (TM.n_disco) {
			le_mide(TM.d[0].clase, TM.d[0].k, TM.d[0].sectores, TM.d[0].sector, 5, &l);
			/* (el núcleo no le deja ni una: todas las lecturas, errores) */
			if (!l.errores || l.errores != l.lecturas)
				r |= 2;
		}
		_exit(r);
	}
	if (h < 0 || waitpid(h, &st, 0) != h || !WIFEXITED(st) || WEXITSTATUS(st))
		MAL("como uid 1000: %d", h < 0 ? -1 : WIFEXITED(st) ? WEXITSTATUS(st) : -2);
	if (mal)
		return 1;
	printf("MTERMO lee: todo bien (%d discos leídos con la llamada 602, sin errores; más allá del final, error; con el hilo: «%s»; a uid 1000 no se le deja)\n", TM.n_disco, v1);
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
	if (!strcmp(q, "lectura"))
		return lectura();
	if (!strcmp(q, "lee"))
		return lee(argc > 2 ? atoi(argv[2]) : -1);
	fprintf(stderr, "uso: MTERMO nucleo [SATA NVME] | sensores | simula | memoria | carga | lectura | lee [N]\n");
	return 2;
}
