/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/dk_hispa64.c - Hispa-64, h64-discos: lo de dk.h
 * con la llamada 602 del núcleo (Partes64). */
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/vfs.h>
#include "dk.h"

enum { P_INFO = 1, P_TOMA, P_PERMITE, P_ESCRIBE, P_CEROS, P_LEE, P_SUELTA, P_ESTADO };

int dk_negadas;

static long pd(long op, long a, long b, long c, long d)
{
	long r;
	register long r10 __asm__("r10") = c;
	register long r8 __asm__("r8") = d;

	__asm__ volatile("syscall" : "=a"(r) : "a"(602L), "D"(op), "S"(a), "d"(b), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
	return r;
}

static int vale(long r)
{
	if (r < 0) {
		errno = (int)-r;
		return -1;
	}
	return 0;
}

int dk_info(dk_ficha *f, int cabe)
{
	long r = pd(P_INFO, (long)f, (long)cabe * (long)sizeof *f, 0, 0);

	if (vale(r))
		return -1;
	/* (NTFS, h64-discos, sección 50) por qué es de solo leer: el motivo de
	 * statfs, en f_spare[0] (Ntfs64.texto_motivo) */
	{
		int i;

		for (i = 0; i < (int)r; i++) {
			struct statfs st;
			long m;
			const char *t = NULL;

			if (strcmp(f[i].fs, "NTFS") || !f[i].ruta[0] || statfs(f[i].ruta, &st))
				continue;
			m = ((long *)&st)[11];	/* (el octeto 88: f_spare[0]) */
			switch (m) {
			case 1: t = "algo que Hispa-64 no entiende"; break;
			case 4: t = "no se cerró bien (sucio): que lo revise Windows"; break;
			case 5: t = "Windows está en hibernación o con el inicio rápido"; break;
			case 6: t = "el diario de Windows tiene cambios sin pasar"; break;
			case 9: t = "una versión o forma de NTFS que no se escribe"; break;
			case 10: t = "demasiado troceado"; break;
			case 12: t = "el disco no es de escribir"; break;
			}
			if (t)
				snprintf(f[i].motivo, sizeof f[i].motivo, "%s", t);
		}
	}
	return (int)r;
}

int dk_admin(void)
{
	return geteuid() == 0;
}

const char *dk_carpeta(const dk_ficha *f)
{
	return f->ruta[0] ? f->ruta : NULL;
}

static void nombre16(char *t, const char *n)
{
	size_t l = strlen(n);

	memset(t, 0, 16);
	memcpy(t, n, l > 15 ? 15 : l);
}

int dk_toma(const char *disco)
{
	char t[16];

	nombre16(t, disco);
	return vale(pd(P_TOMA, (long)t, 0, 0, 0));
}

int dk_permite(uint64_t ini, uint64_t n)
{
	return vale(pd(P_PERMITE, (long)ini, (long)n, 0, 0));
}

int dk_suelta(void)
{
	return vale(pd(P_SUELTA, 0, 0, 0, 0));
}

static int lee(const char *disco, uint64_t lba, uint32_t n, void *d)
{
	char t[16];
	long r;

	nombre16(t, disco);
	r = pd(P_LEE, (long)t, (long)lba, n, (long)d);
	if (r != (long)n) {
		errno = r < 0 ? (int)-r : EIO;
		return -1;
	}
	return 0;
}

static int escribe(uint64_t lba, uint32_t n, const void *d)
{
	long r = pd(P_ESCRIBE, (long)lba, n, (long)d, 0);

	if (r != (long)n) {
		if (r == -EPERM)
			dk_negadas++;
		errno = r < 0 ? (int)-r : EIO;
		return -1;
	}
	return 0;
}

static int ceros(uint64_t lba, uint64_t n)
{
	long r = pd(P_CEROS, (long)lba, (long)n, 0, 0);

	if (r != (long)n) {
		if (r == -EPERM)
			dk_negadas++;
		errno = r < 0 ? (int)-r : EIO;
		return -1;
	}
	return 0;
}

const h_es dk_es = { lee, escribe, ceros };
