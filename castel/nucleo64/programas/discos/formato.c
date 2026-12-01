/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/formato.c - Hispa-64, h64-discos: dar formato a
 * un volumen (formato.h). FAT32 con formatea_fat32 de INSTALAR (disco.c), con
 * el tamaño de cúmulo de Windows; exFAT escrito aquí según «exFAT file system
 * specification» (Microsoft, 2019): la zona de arranque y su copia con la
 * suma, la FAT, el mapa de bits, la tabla de mayúsculas (hazmayus.py) y la
 * raíz con la etiqueta. Todo por escribe_sectores y ceros_sectores (disco.c):
 * en Hispa-64, la llamada 602, que solo deja escribir donde se ha dicho. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <sys/random.h>
#include "formato.h"
#include "mayus_exfat.h"

static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v & 0xFFFF); p16(p + 2, v >> 16); }
static void p64(uint8_t *p, uint64_t v) { p32(p, (uint32_t)v); p32(p + 4, (uint32_t)(v >> 32)); }

static uint32_t serie_azar(void)
{
	uint32_t s = 0;

	if (getrandom(&s, sizeof s, 0) != (ssize_t)sizeof s)
		s = (uint32_t)time(NULL) * 2654435761u;
	return s ? s : 0x48495350;
}

const char *fmt_nombre(int fs)
{
	return fs == FMT_EXFAT ? "exFAT" : fs == FMT_FAT32 ? "FAT32" : "sin formato";
}

/* lo mínimo de cada uno (en sectores de 512) */
uint64_t fmt_minimo(int fs)
{
	return fs == FMT_FAT32 ? 66600 : 2048;	/* FAT32: 65.525 cúmulos de 512 y lo suyo; exFAT: 1 MB */
}

int fmt_cabe(int fs, uint64_t n)
{
	if (fs == FMT_FAT32)
		return n >= fmt_minimo(fs) && n <= 0xFFFFFFFFull;
	if (fs == FMT_EXFAT)
		return n >= fmt_minimo(fs);
	return 1;
}

/* lo que Windows pone: el cúmulo de FAT32 por el tamaño (en sectores de 512) */
static int spc_fat32(uint64_t n)
{
	if (n <= 532480)		/* 260 MB */
		return 1;
	if (n <= 16777216)		/* 8 GB */
		return 8;
	if (n <= 33554432)		/* 16 GB */
		return 16;
	if (n <= 67108864)		/* 32 GB */
		return 32;
	return 64;
}

/* y el de exFAT (en sectores): 4 KB hasta 256 MB, 32 KB hasta 32 GB, 128 KB más */
static int spc_exfat(uint64_t n)
{
	if (n <= 524288)
		return 8;
	if (n <= 67108864)
		return 64;
	return 256;
}

static int fat32(uint64_t ini, uint64_t n, const char *etiqueta, char *msj, int cabe)
{
	int spc = spc_fat32(n);
	uint64_t cum;

	/* (que salgan 65.525 cúmulos o más: si no, uno más pequeño) */
	while (spc > 1 && (n - 32) / (uint64_t)spc < 65600)
		spc /= 2;
	cum = (n - 32) / (uint64_t)spc;
	if (cum < 65525) {
		snprintf(msj, cabe, "es pequeña para FAT32 (hacen falta 33 MB): use exFAT");
		errno = EINVAL;
		return -1;
	}
	if (formatea_fat32(ini, n, spc, 32, 0, etiqueta && etiqueta[0] ? etiqueta : "NO NAME", serie_azar(), 0)) {
		snprintf(msj, cabe, "no se ha podido escribir el formato (%s)", strerror(errno));
		return -1;
	}
	return 0;
}

static uint32_t suma32(uint32_t s, const uint8_t *d, size_t n, int arranque)
{
	size_t i;

	for (i = 0; i < n; i++) {
		if (arranque && (i == 106 || i == 107 || i == 112))
			continue;
		s = ((s & 1) ? 0x80000000u : 0) + (s >> 1) + d[i];
	}
	return s;
}

static int exfat(uint64_t ini, uint64_t n, const char *etiqueta, char *msj, int cabe)
{
	uint32_t spc = (uint32_t)spc_exfat(n), fat_ini, fat_n, heap, cum, mapa_oct, c_mapa, n_mapa, c_tabla, n_tabla, c_raiz, usados, i, s;
	uint64_t oct_cum;
	uint8_t *zona = NULL, *b, sec[512], suma_sec[512];
	uint8_t *buf = NULL;
	size_t tabla_oct = sizeof MAYUS_EXFAT;
	int r = -1, k;

	/* (cúmulos más pequeños si el volumen es muy pequeño para los de su tamaño) */
	while (spc > 1 && n / spc < 64)
		spc /= 2;
	oct_cum = (uint64_t)spc * 512;
	fat_ini = n >= 131072 ? 2048 : 128;	/* (1 MB, como Windows, si cabe) */
	cum = (uint32_t)((n - fat_ini) / spc);
	for (k = 0; k < 4; k++) {
		fat_n = (uint32_t)(((uint64_t)cum + 2) * 4 + 511) / 512;
		heap = fat_ini + fat_n;
		heap = (heap + spc - 1) / spc * spc;
		if (heap >= n) {
			snprintf(msj, cabe, "es demasiado pequeña para exFAT");
			errno = EINVAL;
			return -1;
		}
		cum = (uint32_t)((n - heap) / spc);
	}
	if ((uint64_t)cum > 0xFFFFFFF5ull) {
		snprintf(msj, cabe, "es demasiado grande");
		errno = EINVAL;
		return -1;
	}
	mapa_oct = (cum + 7) / 8;
	n_mapa = (uint32_t)((mapa_oct + oct_cum - 1) / oct_cum);
	n_tabla = (uint32_t)((tabla_oct + oct_cum - 1) / oct_cum);
	c_mapa = 2;
	c_tabla = c_mapa + n_mapa;
	c_raiz = c_tabla + n_tabla;
	usados = n_mapa + n_tabla + 1;
	if (usados >= cum) {
		snprintf(msj, cabe, "es demasiado pequeña para exFAT");
		errno = EINVAL;
		return -1;
	}
	zona = calloc(12, 512);
	buf = calloc(1, oct_cum > 65536 ? oct_cum : 65536);
	if (!zona || !buf) {
		snprintf(msj, cabe, "sin memoria");
		goto fuera;
	}
	/* la zona de arranque: el sector 0, los 8 de más, el de OEM y el reservado */
	b = zona;
	b[0] = 0xEB;
	b[1] = 0x76;
	b[2] = 0x90;
	memcpy(b + 3, "EXFAT   ", 8);
	p64(b + 64, ini);
	p64(b + 72, n);
	p32(b + 80, fat_ini);
	p32(b + 84, fat_n);
	p32(b + 88, heap);
	p32(b + 92, cum);
	p32(b + 96, c_raiz);
	p32(b + 100, serie_azar());
	p16(b + 104, 0x0100);
	p16(b + 106, 0);
	b[108] = 9;
	for (k = 0; (1u << k) < spc; k++)
		;
	b[109] = (uint8_t)k;
	b[110] = 1;
	b[111] = 0x80;
	b[112] = (uint8_t)((uint64_t)usados * 100 / cum);
	for (i = 120; i < 510; i++)
		b[i] = 0xF4;	/* (el código de arranque: hlt) */
	b[510] = 0x55;
	b[511] = 0xAA;
	for (i = 1; i <= 8; i++) {
		zona[i * 512 + 510] = 0x55;
		zona[i * 512 + 511] = 0xAA;
	}
	s = suma32(0, zona, 512, 1);
	s = suma32(s, zona + 512, 10 * 512, 0);
	for (i = 0; i < 128; i++)
		p32(suma_sec + i * 4, s);
	/* lo primero, a cero: las dos zonas de arranque, lo de antes de la FAT y la FAT */
	if (ceros_sectores(ini, heap))
		goto mal;
	/* la FAT: los dos primeros y las cadenas del mapa, la tabla y la raíz */
	{
		uint32_t total = 2 + usados, e, f;

		memset(buf, 0, 512);
		for (e = 0; e < total; e++) {
			uint32_t v;

			if (e == 0)
				v = 0xFFFFFFF8;
			else if (e == 1)
				v = 0xFFFFFFFF;
			else if (e == c_mapa + n_mapa - 1 || e == c_tabla + n_tabla - 1 || e == c_raiz)
				v = 0xFFFFFFFF;
			else
				v = e + 1;
			p32(buf + (e % 128) * 4, v);
			if (e % 128 == 127 || e == total - 1) {
				f = e / 128;
				if (escribe_sectores(ini + fat_ini + f, 1, buf))
					goto mal;
				memset(buf, 0, 512);
			}
		}
	}
	/* el mapa de bits (los usados) */
	{
		uint64_t pos;

		if (ceros_sectores(ini + heap + (uint64_t)(c_mapa - 2) * spc, (uint64_t)n_mapa * spc))
			goto mal;
		for (pos = 0; pos < (uint64_t)n_mapa * oct_cum && pos * 8 < usados; pos += 512) {
			memset(sec, 0, 512);
			for (i = 0; i < 512 * 8; i++) {
				uint64_t c = pos * 8 + i;

				if (c < usados)
					sec[i / 8] |= (uint8_t)(1 << (i % 8));
			}
			if (escribe_sectores(ini + heap + (uint64_t)(c_mapa - 2) * spc + pos / 512, 1, sec))
				goto mal;
		}
	}
	/* la tabla de mayúsculas */
	{
		uint64_t m = (uint64_t)n_tabla * oct_cum;
		uint8_t *t = calloc(1, m);
		uint32_t j;

		if (!t)
			goto mal;
		for (j = 0; j < tabla_oct / 2; j++)
			p16(t + j * 2, MAYUS_EXFAT[j]);
		if (escribe_sectores(ini + heap + (uint64_t)(c_tabla - 2) * spc, (uint32_t)(m / 512), t)) {
			free(t);
			goto mal;
		}
		free(t);
	}
	/* la raíz: la etiqueta, el mapa y la tabla */
	{
		uint8_t *d = buf;
		size_t q = 0;
		uint32_t ts = suma32(0, NULL, 0, 0);
		const uint8_t *tb = (const uint8_t *)MAYUS_EXFAT;
		int j, nl = 0;

		memset(d, 0, oct_cum);
		/* (la suma de la tabla, sobre sus octetos tal cual en el disco: en
		 * orden de poco peso, como los guarda p16) */
		for (j = 0; j < (int)(tabla_oct / 2); j++) {
			uint8_t x[2];

			p16(x, MAYUS_EXFAT[j]);
			ts = suma32(ts, x, 2, 0);
		}
		(void)tb;
		d[q] = 0x83;
		for (j = 0; etiqueta && etiqueta[j] && nl < 11;) {
			uint32_t c = (uint8_t)etiqueta[j];

			if (c < 0x80) {
				j++;
			} else if ((c & 0xE0) == 0xC0 && etiqueta[j + 1]) {
				c = (c & 31) << 6 | ((uint8_t)etiqueta[j + 1] & 63);
				j += 2;
			} else if ((c & 0xF0) == 0xE0 && etiqueta[j + 1] && etiqueta[j + 2]) {
				c = (c & 15) << 12 | ((uint8_t)etiqueta[j + 1] & 63) << 6 | ((uint8_t)etiqueta[j + 2] & 63);
				j += 3;
			} else {
				j++;
				continue;
			}
			p16(d + q + 2 + nl * 2, c);
			nl++;
		}
		if (nl == 0)
			d[q] = 0x03;	/* (sin etiqueta: la entrada, sin usar) */
		d[q + 1] = (uint8_t)nl;
		q += 32;
		d[q] = 0x81;
		p32(d + q + 20, c_mapa);
		p64(d + q + 24, mapa_oct);
		q += 32;
		d[q] = 0x82;
		p32(d + q + 4, ts);
		p32(d + q + 20, c_tabla);
		p64(d + q + 24, tabla_oct);
		if (escribe_sectores(ini + heap + (uint64_t)(c_raiz - 2) * spc, spc, d))
			goto mal;
	}
	/* la zona de arranque y su copia, lo último (hasta aquí, no es un volumen) */
	for (k = 0; k < 2; k++) {
		if (escribe_sectores(ini + (uint64_t)k * 12, 11, zona) || escribe_sectores(ini + (uint64_t)k * 12 + 11, 1, suma_sec))
			goto mal;
	}
	r = 0;
	goto fuera;
mal:
	snprintf(msj, cabe, "no se ha podido escribir el formato (%s)", strerror(errno));
fuera:
	free(zona);
	free(buf);
	return r;
}

int fmt_formatea(int fs, uint64_t ini, uint64_t n, const char *etiqueta, char *msj, int cabe)
{
	msj[0] = 0;
	if (fs == FMT_FAT32)
		return fat32(ini, n, etiqueta, msj, cabe);
	if (fs == FMT_EXFAT)
		return exfat(ini, n, etiqueta, msj, cabe);
	return 0;
}

/* la etiqueta, como la quiere cada uno: FAT32, 11 letras de ASCII en
 * mayúsculas (sin las que no valen); exFAT, 11 letras de Unicode */
void fmt_etiqueta(int fs, const char *e, char *d, int cabe)
{
	int i, q = 0, letras = 0;

	for (i = 0; e[i] && q < cabe - 4 && letras < 11; i++) {
		unsigned char c = (unsigned char)e[i];

		if (fs == FMT_FAT32) {
			if (c >= 0x80) {
				/* (las de UTF-8: á é í ó ú ñ ü, a su letra sin acento; las demás, «_») */
				unsigned char c2 = (unsigned char)e[i + 1];

				if (c == 0xC3 && c2) {
					const char *de = "\xa1\xa9\xad\xb3\xba\xb1\xbc\x81\x89\x8d\x93\x9a\x91\x9c";
					const char *a = "AEIOUNUAEIOUNU";
					const char *x = strchr(de, c2);

					d[q++] = x ? a[x - de] : '_';
					i++;
				} else {
					d[q++] = '_';
					while ((e[i + 1] & 0xC0) == 0x80)
						i++;
				}
				letras++;
				continue;
			}
			if (c < 0x20 || strchr("\"*+,./:;<=>?[\\]|", c))
				c = '_';
			if (c >= 'a' && c <= 'z')
				c = (unsigned char)(c - 32);
			d[q++] = (char)c;
			letras++;
		} else {
			if (c < 0x20 || strchr("\"*/:<>?\\|", c))
				continue;
			d[q++] = (char)c;
			if ((c & 0xC0) != 0x80)
				letras++;
		}
	}
	/* (no cortar una letra de UTF-8 a medias) */
	while (q > 0 && ((unsigned char)d[q - 1] & 0xC0) == 0xC0)
		q--;
	d[q] = 0;
	while (q > 0 && d[q - 1] == ' ')
		d[--q] = 0;
}
