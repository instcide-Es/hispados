/* nvidiad.c - Hispa-64, etapa 14 (docs/64/HISPA-64.md, sección 48):
 * NVIDIAD, el servicio de la tarjeta gráfica NVIDIA (de Turing en adelante).
 * En esta primera tanda es la sonda (nv_sonda.c): la busca en el PCI, la
 * toma (la llamada 620: nvidia64.cas), ve sus registros (la BAR0) y dice
 * quién es, cómo está, su VBIOS (y FWSEC) y si está el firmware GSP; todo
 * leyendo (solo el bit de la sombra de la ROM, y como estaba). Lo arranca el
 * núcleo si hay una NVIDIA (y lo espera: tarda uno o dos segundos).
 *   NVIDIAD                    la sonda, a la pantalla
 *   NVIDIAD --prueba           y NVIDIA.TXT y NVBIOS.ROM (la VBIOS entera, 1 MB)
 *                              en la memoria USB, al lado de ARRANQUE.TXT,
 *                              guardados antes y después de cada paso (si el
 *                              equipo se queda colgado, el archivo dice dónde)
 *   NVIDIAD --simula[,prueba]  contra la GA106 de mentira (nv_sim.c): las pruebas
 *   NVIDIAD --edu              la llamada 620 con el aparato «edu» de QEMU
 * Con musl, estático.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "nv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <time.h>
#include <sys/stat.h>

#define VERSION "0.1 (Hispa-64, etapa 14: la sonda)"

static long nv620(long op, long a, long b, long c, long d)
{
	long r;
	register long r10 __asm__("r10") = c;
	register long r8 __asm__("r8") = d;
	__asm__ __volatile__("syscall" : "=a"(r) : "a"(620L), "D"(op), "S"(a), "d"(b), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
	return r;
}

/* ---- el registro: a la pantalla («nvidia: ...») y a NVIDIA.TXT (UTF-8, CRLF) ---- */
static char *txt;
static size_t txt_n, txt_cabe;
static int con_prueba;

static void apunta(const char *s, size_t n)
{
	if (txt_n + n + 1 > txt_cabe) {
		size_t c = txt_cabe ? txt_cabe * 2 : 65536;
		char *t;
		while (c < txt_n + n + 1)
			c *= 2;
		t = realloc(txt, c);
		if (!t)
			return;
		txt = t;
		txt_cabe = c;
	}
	memcpy(txt + txt_n, s, n);
	txt_n += n;
}

static void dice(const char *l)
{
	char b[600];
	int n = snprintf(b, sizeof b, "nvidia: %s\n", l);
	if (n > (int)sizeof b - 1)
		n = sizeof b - 1;
	(void)!write(1, b, (size_t)n);
	apunta(l, strlen(l));
	apunta("\r\n", 2);
}

/* NVIDIA.TXT y ARRANQUE.TXT, a la memoria (con --prueba) */
static void guarda(const char *por)
{
	long r;
	if (!con_prueba)
		return;
	r = nv620(8, (long)"NVIDIA.TXT", (long)txt, (long)txt_n, 0);
	if (r < 0 && r != -19)
		printf("nvidia: (NVIDIA.TXT no se ha podido guardar: %ld)\n", r);
	nv620(8, 0, 0, 0, 0);
	(void)por;
}

static void paso_empieza(int paso, const char *que)
{
	(void)paso;
	guarda(que);
}

static uint8_t *rom;

static void paso_hecho(int paso, nv_sonda *s)
{
	if (paso == 3 && con_prueba && s->bios.n) {
		long r = nv620(8, (long)"NVBIOS.ROM", (long)rom, (long)s->bios.n, 0);
		if (r == (long)s->bios.n)
			nv_log("La VBIOS entera (%u KB), guardada en NVBIOS.ROM (al lado de este archivo)", s->bios.n >> 10);
		else if (r != -19)
			nv_log("(NVBIOS.ROM no se ha podido guardar: %ld)", r);
	}
	guarda("hecho");
}

/* ---- los archivos (el firmware) ---- */
static long lee(const char *ruta, uint8_t **d)
{
	int f = open(ruta, O_RDONLY);
	struct stat st;
	long t = 0, n;

	if (f < 0)
		return -1;
	if (fstat(f, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > (256l << 20)) {
		close(f);
		return -1;
	}
	*d = malloc((size_t)st.st_size);
	if (!*d) {
		close(f);
		nv_log("No cabe %s (%ld octetos) en la memoria", ruta, (long)st.st_size);
		return -1;
	}
	while (t < st.st_size && (n = read(f, *d + t, (size_t)(st.st_size - t))) > 0)
		t += n;
	close(f);
	if (t != st.st_size) {
		free(*d);
		return -1;
	}
	return t;
}

static void suelta(uint8_t *d)
{
	free(d);
}

/* las carpetas del firmware, como las de WIFID: /casa/firmware, /sistema/firmware,
 * «firmware» y «EFI/HISPA64/firmware» de cada partición (la memoria USB) y la
 * unidad; con cuentas de usuario, solo las dos primeras y la unidad */
#define MAX_CARP 24
static char carp_b[MAX_CARP][64];
static const char *carp[MAX_CARP];
static int n_carp;

static void pon(const char *c)
{
	if (n_carp < MAX_CARP) {
		snprintf(carp_b[n_carp], sizeof carp_b[0], "%s", c);
		carp[n_carp] = carp_b[n_carp];
		n_carp++;
	}
}

static void haz_carpetas(void)
{
	DIR *d;
	struct dirent *e;
	char c[300];

	pon("/casa/firmware");
	pon("/sistema/firmware");
	if (access("/casa/.hispa/usuarios", F_OK) == 0) {
		pon("");
		return;
	}
	d = opendir("/");
	if (d) {
		while ((e = readdir(d))) {
			if (e->d_type != DT_DIR || e->d_name[0] == '.' || !strcmp(e->d_name, "casa") || !strcmp(e->d_name, "sistema") ||
			    !strcmp(e->d_name, "proc") || !strcmp(e->d_name, "dev") || !strcmp(e->d_name, "tmp") || !strcmp(e->d_name, "etc") ||
			    !strcmp(e->d_name, "lib") || !strcmp(e->d_name, "sys") || strlen(e->d_name) > 32)
				continue;
			snprintf(c, sizeof c, "/%s/firmware", e->d_name);
			pon(c);
			snprintf(c, sizeof c, "/%s/EFI/HISPA64/firmware", e->d_name);
			pon(c);
		}
		closedir(d);
	}
	pon("/firmware");
	pon("");
}

/* ---- la BAR0 de verdad ---- */
typedef struct { volatile uint8_t *base; uint64_t largo; } bar0;

static uint32_t rd_bar(void *c, uint32_t off)
{
	bar0 *b = c;
	if ((uint64_t)off + 4 > b->largo)
		return 0xffffffff;
	return *(volatile uint32_t *)(b->base + off);
}

static void wr_bar(void *c, uint32_t off, uint32_t v)
{
	bar0 *b = c;
	if ((uint64_t)off + 4 <= b->largo)
		*(volatile uint32_t *)(b->base + off) = v;
}

static uint32_t cfg(int bus, int df, int r)
{
	return (uint32_t)nv620(2, bus, df, r, 0);
}

static int capacidad(int bus, int df, int id)
{
	int p, n = 0;
	if (!((cfg(bus, df, 4) >> 16) & 0x10))
		return 0;
	p = cfg(bus, df, 0x34) & 0xfc;
	while (p >= 0x40 && n++ < 48) {
		uint32_t v = cfg(bus, df, p);
		if ((v & 0xff) == (uint32_t)id)
			return p;
		p = (v >> 8) & 0xfc;
	}
	return 0;
}

static const char *vel(int g)
{
	static const char *v[] = { "?", "2,5 GT/s (Gen1)", "5 GT/s (Gen2)", "8 GT/s (Gen3)", "16 GT/s (Gen4)", "32 GT/s (Gen5)" };
	return g >= 1 && g <= 5 ? v[g] : v[0];
}

/* lo de la configuración PCI que dice algo */
static void dice_pci(int bus, int df)
{
	uint32_t id = cfg(bus, df, 0), cl = cfg(bus, df, 8), ss = cfg(bus, df, 0x2c), om = cfg(bus, df, 4), rom_bar = cfg(bus, df, 0x30);
	int pm = capacidad(bus, df, 0x01), ex = capacidad(bus, df, 0x10);

	nv_log("PCI %02x:%02x.%d: %04X:%04X (subsistema %04X:%04X), clase %06X rev %02X; la orden %04X, el estado %04X; la ROM (0x30) %08X",
	       bus, df >> 3, df & 7, id & 0xffff, id >> 16, ss & 0xffff, ss >> 16, cl >> 8, cl & 0xff, om & 0xffff, om >> 16, rom_bar);
	if (pm)
		nv_log("PCI: energía en D%u", cfg(bus, df, pm + 4) & 3);
	if (ex) {
		uint32_t lc = cfg(bus, df, ex + 0x0c), ls = cfg(bus, df, ex + 0x10) >> 16;
		nv_log("PCIe: el enlace a %s x%u (puede %s x%u)", vel(ls & 0xf), (ls >> 4) & 0x3f, vel(lc & 0xf), (lc >> 4) & 0x3f);
	}
}

static int prueba_edu(void);

int main(int argc, char **argv)
{
	static nv_sonda s;
	static nv_sim sim;
	nv_hw hw;
	bar0 b0 = { 0, 0 };
	nv_entorno e;
	int simula = 0, k, bus = -1, df = -1, r, elegida = -1;
	uint64_t fb[4] = { 0 }, bars[6][2];
	long l;
	const char *modo = argc > 1 ? argv[1] : "";

	setvbuf(stdout, NULL, _IOLBF, 0);
	apunta("\xEF\xBB\xBF", 3);	/* UTF-8, como ARRANQUE.TXT */
	nv_dice = dice;
	simula = strstr(modo, "simula") != NULL;
	con_prueba = strstr(modo, "prueba") != NULL;
	if (strstr(modo, "edu"))
		return prueba_edu();
	rom = malloc(NV_PROM_MAX);
	if (!rom)
		return 2;
	{
		time_t t = time(NULL);
		struct tm *m = gmtime(&t);
		char f[40] = "?";
		if (m)
			strftime(f, sizeof f, "%d/%m/%Y %H:%M:%S UTC", m);
		nv_log("NVIDIAD %s: la sonda de la tarjeta NVIDIA%s, %s", VERSION, simula ? " (la GA106 DE MENTIRA: las pruebas)" : "", f);
	}
	l = nv620(1, 0, 0, 0, 0);
	if (l < 0) {
		nv_log("No se puede apuntar como el servicio de la NVIDIA (la llamada 620: %ld)", l);
		return 1;
	}
	nv620(10, (long)fb, 0, 0, 0);
	if (fb[0])
		nv_log("La pantalla del firmware (el GOP): en %llX, %llu x %llu (salto %llu)", (unsigned long long)fb[0],
		       (unsigned long long)fb[1], (unsigned long long)fb[2], (unsigned long long)fb[3]);
	if (simula) {
		nv_sim_prepara(&sim, NV_SIM_GA106);
		hw.rd32 = nv_sim_rd32;
		hw.wr32 = nv_sim_wr32;
		hw.c = &sim;
	} else {
		/* las NVIDIA del PCI; si hay varias, la que tiene la pantalla del firmware */
		for (k = 0; (l = nv620(4, k, 0, 0, 0)) >= 0; k++) {
			int bb = (int)(l >> 8), dd = (int)(l & 0xff);
			nv_log("NVIDIA %d: PCI %02x:%02x.%d", k + 1, bb, dd >> 3, dd & 7);
			if (elegida < 0) {
				elegida = k;
				bus = bb;
				df = dd;
			}
			/* (la de la pantalla: su BAR1 o BAR3, prefetch, la contiene) */
			if (fb[0] && nv620(5, bb, dd, 0, 0) == 0) {
				int j;
				for (j = 0; j < 6; j++)
					if (nv620(7, j, (long)bars[j], 0, 0) == 0 && bars[j][0] && fb[0] >= bars[j][0] && fb[0] < bars[j][0] + bars[j][1]) {
						elegida = k;
						bus = bb;
						df = dd;
					}
			}
		}
		if (elegida < 0) {
			nv_log("No hay ninguna tarjeta de NVIDIA (de la clase 03) en el PCI.");
			guarda("nada");
			return 1;
		}
		dice_pci(bus, df);
		l = nv620(5, bus, df, 0, 0);
		if (l < 0) {
			nv_log("El núcleo no deja tomarla: %ld", l);
			guarda("nada");
			return 1;
		}
		for (k = 0; k < 6; k++) {
			bars[k][0] = bars[k][1] = 0;
			nv620(7, k, (long)bars[k], 0, 0);
			if (bars[k][0])
				nv_log("BAR%d: %llX, %llu MB%s", k, (unsigned long long)bars[k][0], (unsigned long long)(bars[k][1] >> 20),
				       fb[0] && fb[0] >= bars[k][0] && fb[0] < bars[k][0] + bars[k][1] ? " (con la pantalla del firmware dentro)" : "");
		}
		if (!bars[0][0] || bars[0][1] < 0x400000) {
			nv_log("La BAR0 (los registros) no está o es pequeña (%llu octetos): no se sigue", (unsigned long long)bars[0][1]);
			guarda("nada");
			return 1;
		}
		b0.largo = bars[0][1] > 0x1000000 ? 0x1000000 : bars[0][1];
		l = nv620(6, (long)bars[0][0], (long)b0.largo, 0, 0);
		if (l < 0) {
			nv_log("El núcleo no deja ver la BAR0: %ld", l);
			guarda("nada");
			return 1;
		}
		b0.base = (volatile uint8_t *)l;
		nv_log("BAR0: %llu MB de registros, a la vista", (unsigned long long)(b0.largo >> 20));
		hw.rd32 = rd_bar;
		hw.wr32 = wr_bar;
		hw.c = &b0;
	}
	haz_carpetas();
	memset(&e, 0, sizeof e);
	e.hw = &hw;
	e.carpetas = carp;
	e.n_carpetas = n_carp;
	e.lee = lee;
	e.suelta = suelta;
	e.rom = rom;
	e.paso_hecho = paso_hecho;
	e.paso_empieza = paso_empieza;
	r = nv_sonda_entera(&e, &s);
	if (simula)
		nv_log("SIMULADA: %u escrituras en la tarjeta, %u fuera de la sombra de la ROM; la sombra, %s; la PROM leída %u veces con la sombra puesta",
		       sim.escrituras, sim.escrituras_malas, sim.sombra == 1 ? "como estaba" : "CAMBIADA", sim.lecturas_prom_con_sombra);
	nv_log("NVIDIAD: la sonda acaba (hasta el paso %d de 6, %d fallo(s)).", s.paso, s.fallos);
	guarda("fin");
	return r < 0 ? 1 : 0;
}

/* ---- la llamada 620 con el aparato «edu» de QEMU (1234:11E8, nvidia=edu) ---- */
static int prueba_edu(void)
{
	long l, a;
	int bus, df, mal = 0;
	uint64_t b[2];
	uint32_t id, orden;

	l = nv620(1, 0, 0, 0, 0);
	printf("edu: apuntarse: %ld\n", l);
	l = nv620(4, 0, 0, 0, 0);
	if (l < 0) {
		printf("edu: MAL: no se encuentra el aparato (%ld)\n", l);
		return 1;
	}
	bus = (int)(l >> 8);
	df = (int)(l & 0xff);
	printf("edu: el aparato en %02x:%02x.%d (%08X)\n", bus, df >> 3, df & 7, cfg(bus, df, 0));
	if (nv620(4, 1, 0, 0, 0) != -19) {
		printf("edu: MAL: hay un segundo\n");
		mal++;
	}
	orden = cfg(bus, df, 4) & 0xffff;
	l = nv620(5, bus, df, 0, 0);
	printf("edu: tomarlo: %ld (la orden PCI antes %04X, ahora %04X)\n", l, orden, cfg(bus, df, 4) & 0xffff);
	if (l < 0 || !(cfg(bus, df, 4) & 2))
		mal++;
	if (nv620(5, 0, 0, 0, 0) != -1 && nv620(5, 0, 0, 0, 0) != -19) {
		printf("edu: MAL: deja tomar el puente 00:00.0\n");
		mal++;
	}
	nv620(7, 0, (long)b, 0, 0);
	printf("edu: BAR0 %llX, %llu KB\n", (unsigned long long)b[0], (unsigned long long)(b[1] >> 10));
	a = nv620(6, (long)b[0], (long)b[1], 0, 0);
	if (a < 0) {
		printf("edu: MAL: no deja ver la BAR0 (%ld)\n", a);
		return 1;
	}
	id = *(volatile uint32_t *)a;
	printf("edu: la identidad del aparato (registro 0): %08X\n", id);
	if (id != 0x010000ed)
		mal++;
	l = nv620(6, (long)(b[0] + b[1]), 4096, 0, 0);
	printf("edu: los registros de fuera de su BAR: %ld\n", l);
	if (l != -1)
		mal++;
	l = nv620(3, 0x10, 0, 0, 0);
	printf("edu: mover su BAR0: %ld\n", l);
	if (l != -1)
		mal++;
	l = nv620(3, 4, 0, 0, 0);
	printf("edu: la orden a 0: %ld, y queda %04X (con la memoria)\n", l, cfg(bus, df, 4) & 0xffff);
	if (!(cfg(bus, df, 4) & 2))
		mal++;
	l = nv620(8, (long)"nv.txt", (long)"x", 1, 0);
	printf("edu: guardar «nv.txt»: %ld\n", l);
	if (l != -22)
		mal++;
	l = nv620(8, (long)"NVEDU.TXT", (long)"hola\r\n", 6, 0);
	printf("edu: guardar NVEDU.TXT: %ld\n", l);
	if (l != 6 && l != -19)
		mal++;
	printf("edu: %s\n", mal ? "MAL" : "todo bien");
	return mal ? 1 : 0;
}
