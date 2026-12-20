/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/sensores.c - el Termómetro 64: leer lo que se mide
 * (sensores.h). Solo lee: ningún MSR, ningún disco, ninguna NVIDIA se
 * escribe desde aquí (las órdenes a los discos son IDENTIFY, SMART READ y
 * Get Log Page; a la NVIDIA solo se le leen registros). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include "sensores.h"
#include "potencia.h"
#include "veredicto.h"
#include "nvidia.h"
#include "lectura.h"

tm_estado TM;

#define TERMO_MSR_LISTA 0x544D0001
#define TERMO_SALUD 0x544D0002
#define TERMO_SMN 0x544D0003
#define TERMO_PCI 0x544D0004
#define LLAMADA_NVIDIA 630

struct pedido {
	uint32_t n, bien;
	uint32_t msr[16];
	uint64_t val[16];
	uint32_t donde, nada;
};

static int fd_msr[TM_CPUS];
static int sin_lista;		/* el ioctl de la lista no está (Linux): pread de uno en uno */
static char texto_sis[8192];
static double sim_calor = 41.0, sim_carga;	/* la simulación */
static int fase_po;
static int po_empezado;
static volatile uint32_t *nv_regs;	/* la BAR0 de la NVIDIA, a la vista (o NULL) */
static int nv_chip_n;

static void cpuid(uint32_t h, uint32_t sub, uint32_t r[4])
{
	__asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(h), "c"(sub));
}

static uint64_t rdtsc(void)
{
	uint32_t a, d;

	__asm__ volatile("rdtsc" : "=a"(a), "=d"(d));
	return ((uint64_t)d << 32) | a;
}

static int abre_msr(int k)
{
	char r[40];

	if (k < 0 || k >= TM_CPUS)
		return -1;
	if (fd_msr[k] > 0)
		return fd_msr[k];
	if (fd_msr[k] < 0)
		return -1;
	snprintf(r, sizeof r, "/dev/cpu/%d/msr", k);
	fd_msr[k] = open(r, O_RDONLY | O_CLOEXEC);
	if (fd_msr[k] < 0) {
		if (k == 0)
			TM.msr = errno == EACCES || errno == EPERM ? 0 : -1;
		fd_msr[k] = -1;
		return -1;
	}
	return fd_msr[k];
}

int tm_msr(int k, uint32_t msr, uint64_t *v)
{
	int fd = abre_msr(k);

	if (fd < 0)
		return 0;
	return pread(fd, v, 8, (off_t)msr) == 8;
}

/* varios MSR del procesador k de una vez: los bits de los leídos */
static uint32_t msr_lista(int k, const uint32_t *m, int n, uint64_t *v)
{
	struct pedido q;
	uint32_t bien = 0;
	int i, fd = abre_msr(k);

	if (fd < 0 || n <= 0 || n > 16)
		return 0;
	if (!sin_lista) {
		memset(&q, 0, sizeof q);
		q.n = (uint32_t)n;
		memcpy(q.msr, m, (size_t)n * 4);
		if (ioctl(fd, TERMO_MSR_LISTA, &q) == 0) {
			memcpy(v, q.val, (size_t)n * 8);
			return q.bien;
		}
		if (errno == ENOTTY || errno == EINVAL)
			sin_lista = 1;
		else
			return 0;
	}
	for (i = 0; i < n; i++)
		if (pread(fd, &v[i], 8, (off_t)m[i]) == 8)
			bien |= 1u << i;
	return bien;
}

/* potencia.c lee los del procesador 0 */
static int po_lee(uint32_t msr, uint32_t *lo, uint32_t *hi)
{
	uint64_t v;

	if (!tm_msr(0, msr, &v))
		return 0;
	*lo = (uint32_t)v;
	*hi = (uint32_t)(v >> 32);
	return 1;
}

static const struct po_lector lector = { po_lee, NULL, NULL, NULL };

/* ---- /dev/termo ---- */
static int lee_texto_sistema(void)
{
	int fd = open("/dev/termo", O_RDONLY | O_CLOEXEC);
	ssize_t n;

	texto_sis[0] = 0;
	if (fd < 0)
		return 0;
	n = read(fd, texto_sis, sizeof texto_sis - 1);
	close(fd);
	if (n <= 0)
		return 0;
	texto_sis[n] = 0;
	return 1;
}

const char *tm_texto_sistema(void)
{
	return texto_sis;
}

/* el número de «clave=» en la línea l (que acaba en \n o en 0) */
static long long valor(const char *l, const char *clave, long long si_no)
{
	char c[40];
	const char *p = l, *fin = strchr(l, '\n');
	size_t n;

	snprintf(c, sizeof c, "%s=", clave);
	n = strlen(c);
	if (!fin)
		fin = l + strlen(l);
	while (p && p < fin) {
		if ((p == l || p[-1] == ' ') && !strncmp(p, c, n))
			return strtoll(p + n, NULL, 10);
		p = strchr(p + 1, ' ');
		if (p)
			p++;
	}
	return si_no;
}

static void texto_de(const char *l, const char *clave, char *d, size_t cabe)
{
	char c[40];
	const char *p, *fin = strchr(l, '\n');
	size_t n, i = 0;

	d[0] = 0;
	snprintf(c, sizeof c, " %s=", clave);
	if (!fin)
		fin = l + strlen(l);
	p = strstr(l, c);
	if (!p || p > fin)
		return;
	p += strlen(c);
	n = (size_t)(fin - p);
	while (i < n && i + 1 < cabe) {
		d[i] = p[i];
		i++;
	}
	d[i] = 0;
}

/* la línea que empieza por «pre» (o NULL) */
static const char *linea(const char *pre, int k)
{
	const char *p = texto_sis;
	size_t n = strlen(pre);

	while (p && *p) {
		if (!strncmp(p, pre, n) && (k < 0 || atoi(p + n) == k))
			return p;
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	return NULL;
}

/* ---- el procesador ---- */
static void mira_procesador(void)
{
	uint32_t r[4];
	uint64_t v;
	int i;

	cpuid(0, 0, r);
	memcpy(TM.fab, &r[1], 4);
	memcpy(TM.fab + 4, &r[3], 4);
	memcpy(TM.fab + 8, &r[2], 4);
	TM.fab[12] = 0;
	TM.intel = !strcmp(TM.fab, "GenuineIntel");
	TM.amd = !strcmp(TM.fab, "AuthenticAMD");
	{
		uint32_t max = r[0];

		cpuid(1, 0, r);
		TM.fam = (int)((r[0] >> 8) & 15);
		TM.modelo = (int)((r[0] >> 4) & 15);
		TM.pasos = (int)(r[0] & 15);
		if (TM.fam == 15)
			TM.fam += (int)((r[0] >> 20) & 0xFF);
		if (TM.fam == 6 || TM.fam >= 15)
			TM.modelo |= (int)((r[0] >> 12) & 0xF0);
		if (max >= 6) {
			cpuid(6, 0, r);
			TM.dts = r[0] & 1;
			TM.ptm = (r[0] >> 6) & 1;
			TM.aperf = r[2] & 1;
		}
		if (max >= 7) {
			cpuid(7, 0, r);
			TM.hibrido = (r[3] >> 15) & 1;
		}
	}
	cpuid(0x80000000u, 0, r);
	if (r[0] >= 0x80000004u) {
		char m[49];

		for (i = 0; i < 3; i++) {
			cpuid(0x80000002u + (uint32_t)i, 0, r);
			memcpy(m + i * 16, r, 16);
		}
		m[48] = 0;
		for (i = 0; m[i] == ' '; i++)
			;
		snprintf(TM.marca, sizeof TM.marca, "%s", m + i);
	} else
		snprintf(TM.marca, sizeof TM.marca, "%s, familia %Xh, modelo %Xh", TM.fab, TM.fam, TM.modelo);
	if (abre_msr(0) < 0) {
		if (TM.msr == 0)
			snprintf(TM.no_hay, sizeof TM.no_hay, "Las temperaturas del procesador solo las da el sistema al administrador: «Abrir como administrador» (en el menú ☰).");
		else
			snprintf(TM.no_hay, sizeof TM.no_hay, "Este sistema no deja leer los registros del procesador (/dev/cpu/0/msr).");
		return;
	}
	TM.msr = 1;
	if (TM.intel) {
		int ee = 0;

		if (!TM.dts) {
			snprintf(TM.no_hay, sizeof TM.no_hay, "Este procesador Intel no dice tener sensor de temperatura (CPUID 6). En una máquina virtual es lo normal.");
			return;
		}
		if ((TM.modelo == 0x0F || TM.modelo == 0x16 || TM.modelo == 0x17) && tm_msr(0, 0xEE, &v))
			ee = (v >> 30) & 1;
		TM.tjmax = ve_tjmax_intel(TM.fam, TM.modelo, TM.pasos, TM.marca, ee);
		if (TM.fam == 6 && TM.modelo > 0x0E && TM.modelo != 0x1C && tm_msr(0, 0x1A2, &v) && ((v >> 16) & 0xFF) >= 70 &&
		    ((v >> 16) & 0xFF) <= 130) {
			TM.tjmax = (int)((v >> 16) & 0xFF);
			TM.tj_de_msr = 1;
		}
		if (!tm_msr(0, 0x19C, &v))
			snprintf(TM.no_hay, sizeof TM.no_hay, "El procesador dice tener sensor, pero no deja leerlo (MSR 19Ch). En una máquina virtual es lo normal.");
	} else if (TM.amd) {
		uint32_t c[2] = { 0, 0 };
		int fd = open("/dev/termo", O_RDONLY | O_CLOEXEC);

		if (fd >= 0) {
			c[0] = (0x18u << 11) | (3u << 8);
			if (TM.fam == 0x0F && ioctl(fd, TERMO_PCI, c) == 0 && (c[1] & 0xFFFF) == 0x1022)
				TM.amd_metodo = 1;
			else if (TM.fam >= 0x10 && TM.fam <= 0x16) {
				uint32_t s[2] = { 0xD8200CA4u, 0 };

				if (TM.fam == 0x15 && (TM.modelo & 0xF0) >= 0x60 && (TM.modelo & 0xF0) <= 0x70 && ioctl(fd, TERMO_SMN, s) == 0)
					TM.amd_metodo = 3;
				else if (ioctl(fd, TERMO_PCI, c) == 0 && (c[1] & 0xFFFF) == 0x1022)
					TM.amd_metodo = 2;
			} else if (TM.fam >= 0x17) {
				uint32_t s[2] = { 0x59800u, 0 };

				if (ioctl(fd, TERMO_SMN, s) == 0)
					TM.amd_metodo = 4;
			}
			close(fd);
		}
		TM.tjmax = !TM.amd_metodo ? 0 : TM.amd_metodo == 1 || TM.amd_metodo == 4 ? 95 : 90;
		if (!TM.amd_metodo)
			snprintf(TM.no_hay, sizeof TM.no_hay, "No se encuentra el sensor de este AMD (ni en PCI 0:18.3 ni por el SMN). En una máquina virtual es lo normal.");
	} else
		snprintf(TM.no_hay, sizeof TM.no_hay, "No es un procesador Intel ni AMD: no se sabe leer su temperatura.");
}

static int amd_temp(void)
{
	uint32_t c[2] = { 0, 0 };
	int fd = open("/dev/termo", O_RDONLY | O_CLOEXEC), t = TM_NO;

	if (fd < 0)
		return TM_NO;
	switch (TM.amd_metodo) {
	case 1:
		c[0] = (0x18u << 11) | (3u << 8) | 0xE4;
		if (ioctl(fd, TERMO_PCI, c) == 0)
			t = TM.modelo >= 0x40 ? (int)((c[1] >> 14) & 0x3FF) * 10 / 4 - 490 : ((int)((c[1] >> 16) & 0xFF) - 49) * 10;
		break;
	case 2:
		c[0] = (0x18u << 11) | (3u << 8) | 0xA4;
		if (ioctl(fd, TERMO_PCI, c) == 0)
			t = (int)(c[1] >> 21) * 5 / 4;
		break;
	case 3:
		c[0] = 0xD8200CA4u;
		if (ioctl(fd, TERMO_SMN, c) == 0)
			t = (int)(c[1] >> 21) * 5 / 4;
		break;
	case 4:
		c[0] = 0x59800u;
		if (ioctl(fd, TERMO_SMN, c) == 0)
			t = (int)(c[1] >> 21) * 5 / 4 - ((c[1] & 0x80000u) ? 490 : 0);
		break;
	}
	close(fd);
	return t;
}

/* ---- la NVIDIA (la llamada 630: solo leer) ---- */
static long nv630(long op, long a, long b, long c)
{
	return syscall(LLAMADA_NVIDIA, op, a, b, c, 0L);
}

static void mira_nvidia(void)
{
	long bdf, r;
	unsigned bus, df, id, orden, boot;
	uint64_t bar[2];

	TM.n_gpu = 0;
	TM.gpu_no_hay[0] = 0;
	if (nv630(1, 0, 0, 0) < 0) {
		if (errno == EBUSY)
			snprintf(TM.gpu_no_hay, sizeof TM.gpu_no_hay, "La NVIDIA la tiene ahora su servicio (NVIDIAD).");
		else if (errno == EPERM)
			snprintf(TM.gpu_no_hay, sizeof TM.gpu_no_hay, "La temperatura de la NVIDIA solo la da el sistema al administrador.");
		return;
	}
	bdf = nv630(4, 0, 0, 0);
	if (bdf < 0)
		return;		/* (ninguna NVIDIA) */
	bus = (unsigned)(bdf >> 8) & 0xFF;
	df = (unsigned)bdf & 0xFF;
	id = (unsigned)nv630(2, bus, df, 0);
	orden = (unsigned)nv630(2, bus, df, 4);
	TM.n_gpu = 1;
	snprintf(TM.g[0].nombre, sizeof TM.g[0].nombre, "NVIDIA %s", nv_modelo(id) && nv_modelo(id)[0] ? nv_modelo(id) : "(gráfica)");
	TM.g[0].temp = TM_NO;
	if (!(orden & 2)) {
		/* sin la memoria activada: tomarla la encendería (una escritura): no se toca */
		snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "Está apagada (sin la memoria activada, como la deja Optimus): no se toca.");
		return;
	}
	if (nv630(5, bus, df, 0) < 0 || nv630(7, 0, (long)bar, 0) < 0 || !bar[0]) {
		snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "No se puede ver su BAR0 (%s).", strerror(errno));
		return;
	}
	r = nv630(6, (long)bar[0], 0x22000, 0);
	if (r < 0 && r > -4096) {
		snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "No se pueden ver sus registros (%s).", strerror(errno));
		return;
	}
	nv_regs = (volatile uint32_t *)r;
	boot = nv_regs[0];
	nv_chip_n = (int)((boot >> 20) & 0x1FF);
	if (nv_chip(boot) && nv_chip(boot)[0]) {
		char t[64];

		snprintf(t, sizeof t, "%s (%s)", TM.g[0].nombre, nv_chip(boot));
		snprintf(TM.g[0].nombre, sizeof TM.g[0].nombre, "%s", t);
	}
}

static void lee_nvidia(void)
{
	uint32_t boot, v, crudo, fusible;

	if (!nv_regs)
		return;
	boot = nv_regs[0];
	TM.g[0].temp = TM_NO;
	if (boot == 0xFFFFFFFFu) {
		snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "No contesta (dormida o apagada).");
		return;
	}
	if (nv_chip_n >= 0x130) {	/* Pascal y de Turing en adelante: gp100_temp_get */
		v = nv_regs[0x20460 / 4];
		if (v == 0xFFFFFFFFu || (v & 0xFFFF0000u) == 0xBADF0000u)
			snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "El sensor no contesta.");
		else if (!(v & 0x20000000u))
			snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "El sensor está apagado (no se enciende: solo se lee).");
		else {
			TM.g[0].temp = (int)((v & 0x1FFF8u) >> 8) * 10;
			TM.g[0].porque[0] = 0;
		}
		return;
	}
	if (nv_chip_n >= 0x117 && nv_chip_n <= 0x126) {	/* Maxwell: g84_temp_get */
		fusible = nv_regs[0x212A8 / 4];
		crudo = nv_regs[0x20008 / 4];
		if (fusible != 1)
			snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "El fusible dice que no tiene sensor.");
		else if (!(crudo & 0x80000000u) || (crudo & 0x8000u))
			snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "El sensor está apagado (no se enciende: solo se lee).");
		else {
			TM.g[0].temp = (int)(nv_regs[0x20400 / 4] & 0xFF) * 10;
			TM.g[0].porque[0] = 0;
		}
		return;
	}
	snprintf(TM.g[0].porque, sizeof TM.g[0].porque, "No se sabe leer la temperatura de este chip.");
}

/* ---- los discos ---- */
struct salud {
	uint32_t clase, disco, que, registro;
	unsigned char d[512];
};

static int salud(int fd, int clase, int k, int que, int reg, unsigned char *d)
{
	struct salud s;

	memset(&s, 0, sizeof s);
	s.clase = (uint32_t)clase;
	s.disco = (uint32_t)k;
	s.que = (uint32_t)que;
	s.registro = (uint32_t)reg;
	if (ioctl(fd, TERMO_SALUD, &s) != 0)
		return 0;
	memcpy(d, s.d, 512);
	return 1;
}

static void sim_discos(void)
{
	tm_disco *x = &TM.d[0];
	unsigned char id[512], reg[512];

	TM.n_disco = 1;
	memset(x, 0, sizeof *x);
	x->clase = 2;
	snprintf(x->nombre, sizeof x->nombre, "nvme0: SAMSUNG MZVL2512HCJQ (simulado)");
	di_empieza(&x->d, DI_NVME, 1000215216u, 512, 0, "SAMSUNG MZVL2512HCJQ (simulado)");
	memset(id, 0, sizeof id);
	memset(reg, 0, sizeof reg);
	memcpy(id + 24, "SAMSUNG MZVL2512HCJQ                    ", 40);
	memcpy(id + 4, "S000000000000000    ", 20);
	memcpy(id + 64, "GXA7801Q", 8);
	di_identify_nvme(&x->d, id);
	reg[1] = (unsigned char)((273 + 38) & 0xFF);
	reg[2] = (unsigned char)((273 + 38) >> 8);
	reg[3] = 100;
	reg[4] = 10;
	reg[5] = 3;
	reg[32] = 0x40; reg[33] = 0x1F;	/* las unidades leídas y escritas */
	reg[48] = 0x20; reg[49] = 0x0D;
	reg[112] = 0x2C; reg[113] = 0x06;	/* 1580 encendidos */
	reg[128] = 0xA2; reg[129] = 0x06;	/* 1698 horas */
	reg[144] = 41;			/* apagados de golpe */
	di_salud_nvme(&x->d, reg);
	x->sectores = 1000215216u;
	x->sector = 512;
	le_resultado(x->clase, x->k, &x->d.lee);
	di_juzga(&x->d);
	x->leido = 1;
	x->temp = x->d.temp > 0 ? x->d.temp * 10 : TM_NO;
}

void tm_discos(void)
{
	int fd, i;
	unsigned char a[512], b[512];

	if (TM.simula) {
		sim_discos();
		return;
	}
	lee_texto_sistema();
	fd = open("/dev/termo", O_RDONLY | O_CLOEXEC);
	TM.n_disco = 0;
	for (i = 0; i < 2 * TM_DISCOS && TM.n_disco < TM_DISCOS; i++) {
		const char *l;
		tm_disco *x = &TM.d[TM.n_disco];
		int clase = i < TM_DISCOS ? 1 : 2, k = i % TM_DISCOS;
		long long sect;
		char mod[48];

		l = linea(clase == 1 ? "disco=sata" : "disco=nvme", k);
		if (!l)
			continue;
		memset(x, 0, sizeof *x);
		x->clase = clase;
		x->k = k;
		x->temp = TM_NO;
		texto_de(l, "modelo", mod, sizeof mod);
		snprintf(x->nombre, sizeof x->nombre, "%s%d: %s", clase == 1 ? "sata" : "nvme", k, mod[0] ? mod : "(sin nombre)");
		x->sectores = (uint64_t)valor(l, "sectores", 0);
		x->sector = (unsigned)valor(l, "sector", 512);
		sect = valor(l, "sectores", 0) * (valor(l, "sector", 512) / 512);
		di_empieza(&x->d, clase == 1 ? DI_SATA : DI_NVME, sect > 0xFFFFFFFFll ? 0xFFFFFFFFu : (unsigned)sect, (unsigned)valor(l, "sector", 512), 0, mod);
		if (fd >= 0) {
			if (clase == 1) {
				if (salud(fd, 1, k, 0xEC, 0, a)) {
					di_identify_ata(&x->d, a);
					if (salud(fd, 1, k, 0xD0, 0, a) && salud(fd, 1, k, 0xD1, 0, b)) {
						const struct di_atrib *t;

						di_smart_ata(&x->d, a, b);
						x->leido = 1;
						if (salud(fd, 1, k, 0xD5, 1, a))
							di_errores_ata(&x->d, a);
						t = di_atributo(&x->d, 194);
						if (!t)
							t = di_atributo(&x->d, 190);
						if (t && (t->crudo & 0xFF) > 0 && (t->crudo & 0xFF) < 100)
							x->temp = (int)(t->crudo & 0xFF) * 10;
					}
				}
			} else if (salud(fd, 2, k, 1, 0, a)) {
				di_identify_nvme(&x->d, a);
				if (salud(fd, 2, k, 2, 0, a)) {
					di_salud_nvme(&x->d, a);
					x->leido = 1;
					if (x->d.temp > 0 && x->d.temp < 120)
						x->temp = x->d.temp * 10;
				}
			}
		}
		/* lo de la prueba de lectura (lectura.c), si se ha hecho: cuenta en el juicio */
		le_resultado(clase, k, &x->d.lee);
		di_juzga(&x->d);
		TM.n_disco++;
	}
	if (fd >= 0)
		close(fd);
}

/* ---- todo ---- */
void tm_empieza(int simula)
{
	int i;

	memset(&TM, 0, sizeof TM);
	memset(fd_msr, 0, sizeof fd_msr);
	TM.simula = simula;
	TM.t_paquete = TM.t_max = TM_NO;
	for (i = 0; i < TM_CPUS; i++) {
		TM.c[i].temp = TM_NO;
		TM.c[i].ocupado = -1;
		TM.c[i].tipo = '-';
	}
	if (simula) {
		/* el ThinkPad E14 de Carlos (12 hilos: 2 núcleos P con dos hilos y 8 E) */
		snprintf(TM.fab, sizeof TM.fab, "GenuineIntel");
		snprintf(TM.marca, sizeof TM.marca, "12th Gen Intel(R) Core(TM) i5-1235U (simulado)");
		TM.intel = 1;
		TM.fam = 6;
		TM.modelo = 0x9A;
		TM.dts = TM.ptm = TM.aperf = TM.hibrido = 1;
		TM.tjmax = 100;
		TM.tj_de_msr = 1;
		TM.msr = 1;
		TM.n_cpus = 12;
		for (i = 0; i < 12; i++) {
			TM.c[i].marcha = 1;
			TM.c[i].tipo = i < 4 ? 'P' : 'E';
		}
		TM.bat = 1;
		TM.bat_unidad = 0;
		TM.bat_diseno = 45000;
		TM.bat_llena = 39150;
		TM.bat_ciclos = 212;
		TM.bat_voltaje = 12340;
		snprintf(TM.bat_modelo, sizeof TM.bat_modelo, "5B10W51867");
		TM.n_gpu = 1;
		snprintf(TM.g[0].nombre, sizeof TM.g[0].nombre, "NVIDIA GTX 1050 (GP107, Pascal) (simulada)");
		TM.hay_rapl = 1;
		sim_discos();
		tm_lee();
		return;
	}
	lee_texto_sistema();
	TM.n_cpus = (int)valor(texto_sis, "cpus", 0);
	if (TM.n_cpus <= 0) {
		long n = sysconf(_SC_NPROCESSORS_ONLN);

		TM.n_cpus = n > 0 ? (int)n : 1;
	}
	if (TM.n_cpus > TM_CPUS)
		TM.n_cpus = TM_CPUS;
	mira_procesador();
	if (TM.msr == 1 && !po_empezado) {
		po_empieza(&lector, TM.intel, TM.amd, TM.fam, TM.modelo);
		po_empezado = 1;
		TM.hay_rapl = po_hay_rapl();
	}
	mira_nvidia();
	tm_discos();
	tm_lee();
}

void tm_fase(int f)
{
	fase_po = f;
}

void tm_simula_carga(int pct)
{
	sim_carga = pct;
}

static void simula_paso(void)
{
	double objetivo = 41.0 + sim_carga * 0.40, t;
	int i, suma = 0, n = 0;

	sim_calor += (objetivo - sim_calor) * 0.07;
	TM.t_max = TM_NO;
	for (i = 0; i < TM.n_cpus; i++) {
		t = sim_calor + (TM.c[i].tipo == 'P' ? 3.5 : 0) + (i % 3) * 0.8 + (double)(rand() % 10) / 10.0;
		TM.c[i].temp = (int)(t * 10);
		TM.c[i].ocupado = sim_carga > 0 ? (int)sim_carga : 3 + rand() % 9;
		TM.c[i].mhz = sim_carga > 0 ? (TM.c[i].tipo == 'P' ? 3900 : 3200) - (int)(sim_calor > 90 ? 900 : 0) : 900 + rand() % 400;
		TM.c[i].frena = sim_calor > 95;
		if (TM.t_max == TM_NO || TM.c[i].temp > TM.t_max)
			TM.t_max = TM.c[i].temp;
		suma += TM.c[i].mhz;
		n++;
	}
	TM.t_paquete = TM.t_max + 5;
	TM.t_max = TM.t_paquete;
	TM.mhz_media = n ? suma / n : 0;
	TM.ocupado_medio = TM.c[0].ocupado;
	TM.frenado = sim_calor > 95;
	TM.bat_pct = 87;
	TM.bat_cable = 1;
	TM.bat_estado = 2;
	TM.bat_min = -1;
	TM.bat_queda = 34060;
	TM.bat_ritmo = 0;
	TM.g[0].temp = (int)((sim_calor - 6) * 10);
	if (TM.n_disco)
		TM.d[0].temp = (int)((36 + sim_carga * 0.08) * 10);
	snprintf(TM.potencia, sizeof TM.potencia, "paquete %.1f W (PL1 15 W, PL2 55 W)", 2.4 + sim_carga * 0.4);
}

void tm_lee(void)
{
	static const uint32_t lista_intel[] = { 0x19C, 0xE7, 0xE8 };
	uint64_t v[16], tsc;
	int i, n, suma_mhz = 0, n_mhz = 0, suma_oc = 0, n_oc = 0;
	const char *l;

	TM.lecturas++;
	if (TM.simula) {
		simula_paso();
		return;
	}
	lee_texto_sistema();
	tsc = rdtsc();
	/* lo ocupado de cada uno y si es P o E (/dev/termo) */
	{
		long long tsc_k = valor(texto_sis, "tsc", 0);
		static long long tsc_k_antes;

		for (i = 0; i < TM.n_cpus; i++) {
			l = linea("cpu=", i);
			if (!l)
				continue;
			TM.c[i].marcha = (int)valor(l, "marcha", 0);
			{
				char t[4];

				texto_de(l, "tipo", t, sizeof t);
				TM.c[i].tipo = t[0] ? t[0] : '-';
			}
			{
				uint64_t oc = (uint64_t)valor(l, "ocioso", 0);

				if (tsc_k_antes && tsc_k > tsc_k_antes && TM.c[i].ocioso && oc >= TM.c[i].ocioso) {
					long long p = 100 - (long long)(oc - TM.c[i].ocioso) * 100 / (tsc_k - tsc_k_antes);

					TM.c[i].ocupado = p < 0 ? 0 : p > 100 ? 100 : (int)p;
					suma_oc += TM.c[i].ocupado;
					n_oc++;
				}
				TM.c[i].ocioso = oc;
			}
		}
		tsc_k_antes = tsc_k;
	}
	/* la batería */
	l = linea("bateria=", -1);
	TM.bat = l ? (int)valor(l, "bateria", 0) : 0;
	if (TM.bat > 0) {
		TM.bat_pct = (int)valor(l, "pct", -1);
		TM.bat_cable = (int)valor(l, "cable", -1);
		TM.bat_estado = (int)valor(l, "estado", 0);
		TM.bat_min = (int)valor(l, "minutos", -1);
		TM.bat_unidad = (int)valor(l, "unidad", 0);
		TM.bat_diseno = (int)valor(l, "diseno", 0);
		TM.bat_llena = (int)valor(l, "llena", 0);
		TM.bat_queda = (int)valor(l, "queda", 0);
		TM.bat_ritmo = (int)valor(l, "ritmo", 0);
		TM.bat_voltaje = (int)valor(l, "voltaje", 0);
		TM.bat_ciclos = (int)valor(l, "ciclos", 0);
		texto_de(l, "modelo", TM.bat_modelo, sizeof TM.bat_modelo);
	}
	/* el procesador */
	TM.t_max = TM.t_paquete = TM_NO;
	TM.frenado = 0;
	if (TM.msr == 1 && TM.intel && TM.dts) {
		for (i = 0; i < TM.n_cpus; i++) {
			tm_cpu *c = &TM.c[i];
			uint32_t b;

			if (!c->marcha) {
				c->temp = TM_NO;
				continue;
			}
			n = TM.aperf ? 3 : 1;
			b = msr_lista(i, lista_intel, n, v);
			c->temp = TM_NO;
			if ((b & 1) && (v[0] & 0x80000000u)) {
				c->temp = (TM.tjmax - (int)((v[0] >> 16) & 0x7F)) * 10;
				c->frena = (v[0] & 1) || (v[0] & 4);
				if (c->frena)
					TM.frenado = 1;
			}
			if ((b & 6) == 6) {
				if (c->aperf && v[2] > c->aperf && v[1] > c->mperf && TM.tsc_antes) {
					/* la de verdad: la del TSC por APERF/MPERF (en C0) */
					double base = 0;
					uint64_t hz = (uint64_t)valor(texto_sis, "tsc_hz", 0);

					base = hz ? (double)hz / 1e6 : 0;
					if (base > 0)
						c->mhz = (int)(base * (double)(v[2] - c->aperf) / (double)(v[1] - c->mperf));
					if (c->mhz > 0) {
						suma_mhz += c->mhz;
						n_mhz++;
					}
				}
				c->aperf = v[2];
				c->mperf = v[1];
			}
			if (c->temp != TM_NO && (TM.t_max == TM_NO || c->temp > TM.t_max))
				TM.t_max = c->temp;
		}
		if (TM.ptm && tm_msr(0, 0x1B1, &v[0]) && (v[0] & 0x80000000u)) {
			TM.t_paquete = (TM.tjmax - (int)((v[0] >> 16) & 0x7F)) * 10;
			if (TM.t_max == TM_NO || TM.t_paquete > TM.t_max)
				TM.t_max = TM.t_paquete;
		}
	} else if (TM.amd_metodo) {
		TM.t_paquete = amd_temp();
		TM.t_max = TM.t_paquete;
		if (TM.aperf && TM.msr == 1) {
			static const uint32_t l2[] = { 0xE7, 0xE8 };

			for (i = 0; i < TM.n_cpus; i++) {
				tm_cpu *c = &TM.c[i];

				if (c->marcha && msr_lista(i, l2, 2, v) == 3) {
					uint64_t hz = (uint64_t)valor(texto_sis, "tsc_hz", 0);

					if (c->aperf && v[1] > c->aperf && v[0] > c->mperf && hz) {
						c->mhz = (int)((double)hz / 1e6 * (double)(v[1] - c->aperf) / (double)(v[0] - c->mperf));
						suma_mhz += c->mhz;
						n_mhz++;
					}
					c->aperf = v[1];
					c->mperf = v[0];
				}
			}
		}
	}
	TM.mhz_media = n_mhz ? suma_mhz / n_mhz : 0;
	TM.ocupado_medio = n_oc ? suma_oc / n_oc : -1;
	TM.tsc_antes = tsc;
	if (po_empezado) {
		uint64_t hz = (uint64_t)valor(texto_sis, "tsc_hz", 0);
		char d[400], *p;

		po_mide(fase_po, tsc, hz, TM.bat > 0 ? TM.bat_cable : -1, TM.t_max == TM_NO ? -100000 : TM.t_max, TM.tjmax ? TM.tjmax * 10 : -100000);
		po_datos(d, sizeof d);
		p = d;
		while (*p == ' ' || *p == '|')
			p++;
		snprintf(TM.potencia, sizeof TM.potencia, "%s", p);
	}
	lee_nvidia();
}

char *tm_grados(char *d, int t)
{
	if (t == TM_NO)
		snprintf(d, 24, "—");
	else
		snprintf(d, 24, "%d,%d °C", t / 10, (t < 0 ? -t : t) % 10);
	return d;
}

int tm_bat_salud(void)
{
	if (TM.bat <= 0 || TM.bat_diseno <= 0 || TM.bat_llena <= 0)
		return -1;
	return (int)((long long)TM.bat_llena * 100 / TM.bat_diseno);
}
