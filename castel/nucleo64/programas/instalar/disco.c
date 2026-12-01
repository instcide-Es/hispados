/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/instalar/disco.c - Hispa-64, etapa 12: lo común de
 * INSTALAR y ACTUALIZAR (disco.h; docs/64/HISPA-64.md, sección 29). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/random.h>
#include "disco.h"

/* ---- la llamada 600 ---- */
long hi(long op, long a, long b, long c, long d)
{
	long r;
	register long r10 __asm__("r10") = c;
	register long r8 __asm__("r8") = d;

	__asm__ volatile("syscall" : "=a"(r) : "a"(600L), "D"(op), "S"(a), "d"(b), "r"(r10), "r"(r8) : "rcx", "r11", "memory");
	return r;
}

int lista_discos(h_disco *d, int cabe)
{
	long n = hi(H_DISCOS, (long)d, (long)cabe * (long)sizeof *d, 0, 0);

	return n < 0 ? -1 : (int)n;
}

static void nombre16(char *t, const char *n)
{
	size_t l = strlen(n);

	memset(t, 0, 16);
	memcpy(t, n, l > 15 ? 15 : l);
}

/* [h64-discos] quién lee y escribe los sectores (DISCOS pone los suyos: la
 * llamada 602, o imágenes en el anfitrión); NULL, la 600 */
const h_es *disco_es;

int lee_sectores(const char *disco, uint64_t lba, uint32_t n, void *d)
{
	char t[16];

	if (disco_es)
		return disco_es->lee(disco, lba, n, d);
	nombre16(t, disco);
	return hi(H_LEE, (long)t, (long)lba, n, (long)d) == (long)n ? 0 : -1;
}

int escribe_sectores(uint64_t lba, uint32_t n, const void *d)
{
	long r;

	if (disco_es)
		return disco_es->escribe(lba, n, d);
	r = hi(H_ESCRIBE, (long)lba, n, (long)d, 0);

	if (r != (long)n) {
		errno = r < 0 ? (int)-r : EIO;
		return -1;
	}
	return 0;
}

int ceros_sectores(uint64_t lba, uint64_t n)
{
	long r;

	if (disco_es)
		return disco_es->ceros(lba, n);
	r = hi(H_CEROS, (long)lba, (long)n, 0, 0);

	if (r != (long)n) {
		errno = r < 0 ? (int)-r : EIO;
		return -1;
	}
	return 0;
}

int estado_de(const char *clave, char *d, int cabe)
{
	char t[512], *p;
	long n = hi(H_ESTADO, (long)t, sizeof t - 1, 0, 0);
	size_t l = strlen(clave);

	d[0] = 0;
	if (n < 0)
		return -1;
	t[n] = 0;
	for (p = t; *p; p++) {
		if ((p == t || p[-1] == ' ') && !strncmp(p, clave, l) && p[l] == '=') {
			int k = 0;

			p += l + 1;
			while (*p && *p != ' ' && *p != '\n' && k < cabe - 1)
				d[k++] = *p++;
			d[k] = 0;
			return 0;
		}
	}
	return -1;
}

/* ---- CRC32 y los GUID ---- */
uint32_t crc32_(const void *d, size_t n)
{
	static uint32_t tabla[256];
	const uint8_t *p = d;
	uint32_t c = 0xFFFFFFFF;
	size_t i;

	if (!tabla[1]) {
		for (i = 0; i < 256; i++) {
			uint32_t x = (uint32_t)i;
			int k;

			for (k = 0; k < 8; k++)
				x = x & 1 ? (x >> 1) ^ 0xEDB88320 : x >> 1;
			tabla[i] = x;
		}
	}
	for (i = 0; i < n; i++)
		c = tabla[(c ^ p[i]) & 0xFF] ^ (c >> 8);
	return c ^ 0xFFFFFFFF;
}

/* (en la tabla, los tres primeros trozos al revés: como los guarda GPT) */
const uint8_t TIPO_EFI[16] = { 0x28, 0x73, 0x2A, 0xC1, 0x1F, 0xF8, 0xD2, 0x11, 0xBA, 0x4B, 0x00, 0xA0, 0xC9, 0x3E, 0xC9, 0x3B };
const uint8_t TIPO_DATOS[16] = { 0xA2, 0xA0, 0xD0, 0xEB, 0xE5, 0xB9, 0x33, 0x44, 0x87, 0xC0, 0x68, 0xB6, 0xB7, 0x26, 0x99, 0xC7 };
const uint8_t TIPO_BIOS[16] = { 0x48, 0x61, 0x68, 0x21, 0x49, 0x64, 0x6F, 0x6E, 0x74, 0x4E, 0x65, 0x65, 0x64, 0x45, 0x46, 0x49 };
static const uint8_t TIPO_MSR[16] = { 0x16, 0xE3, 0xC9, 0xE3, 0x5C, 0x0B, 0xB8, 0x4D, 0x81, 0x7D, 0xF9, 0x2D, 0xF0, 0x02, 0x15, 0xAE };
static const uint8_t TIPO_RECUPERA[16] = { 0xA4, 0xBB, 0x94, 0xDE, 0xD1, 0x06, 0x40, 0x4D, 0xA1, 0x6A, 0xBF, 0xD5, 0x01, 0x79, 0xD6, 0xAC };
static const uint8_t TIPO_LINUX[16] = { 0xAF, 0x3D, 0xC6, 0x0F, 0x83, 0x84, 0x72, 0x47, 0x8E, 0x79, 0x3D, 0x69, 0xD8, 0x47, 0x7D, 0xE4 };

void guid_azar(uint8_t g[16])
{
	if (getrandom(g, 16, 0) != 16) {
		int i;

		for (i = 0; i < 16; i++)
			g[i] = (uint8_t)(rand() ^ (i * 37));
	}
	g[7] = (g[7] & 0x0F) | 0x40;	/* versión 4 */
	g[8] = (g[8] & 0x3F) | 0x80;
}

void guid_texto(const uint8_t g[16], char *d)
{
	sprintf(d, "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X", g[3], g[2], g[1], g[0], g[5], g[4],
		g[7], g[6], g[8], g[9], g[10], g[11], g[12], g[13], g[14], g[15]);
}

static uint32_t l32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t l64(const uint8_t *p) { return l32(p) | (uint64_t)l32(p + 4) << 32; }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v & 0xFFFF); p16(p + 2, v >> 16); }
static void p64(uint8_t *p, uint64_t v) { p32(p, (uint32_t)v); p32(p + 4, (uint32_t)(v >> 32)); }

void tam_legible(uint64_t o, char *d, int cabe)
{
	const char *u[] = { "octetos", "KB", "MB", "GB", "TB" };
	int k = 0;
	uint64_t ent = o, dec = 0;

	while (ent >= 1024 && k < 4) {
		dec = (ent % 1024) * 10 / 1024;
		ent /= 1024;
		k++;
	}
	if (k == 0)
		snprintf(d, cabe, "%llu octetos", (unsigned long long)o);
	else
		snprintf(d, cabe, "%llu,%llu %s", (unsigned long long)ent, (unsigned long long)dec, u[k]);
}

/* ---- las tablas ---- */
static void que_es(const char *disco, uint32_t sector, h_parte *p)
{
	uint8_t s[4096];

	p->que[0] = 0;
	if (sector <= sizeof s && lee_sectores(disco, p->ini, 1, s) == 0) {
		if (!memcmp(s + 3, "NTFS    ", 8))
			p->es_ntfs = 1;
		else if (!memcmp(s + 82, "FAT32   ", 8) || !memcmp(s + 54, "FAT16   ", 8) || !memcmp(s + 54, "FAT12   ", 8))
			p->es_fat = 1;
		else if (!memcmp(s + 3, "EXFAT   ", 8))
			strcpy(p->que, "exFAT");
	}
	if (p->es_efi)
		strcpy(p->que, "EFI (arranque)");
	else if (!memcmp(p->tipo, TIPO_MSR, 16))
		strcpy(p->que, "reservada de Microsoft"), p->es_windows = 1;
	else if (!memcmp(p->tipo, TIPO_RECUPERA, 16))
		strcpy(p->que, "recuperación de Windows"), p->es_windows = 1;
	else if (!memcmp(p->tipo, TIPO_BIOS, 16))
		strcpy(p->que, "arranque de la BIOS (GRUB)");
	else if (!memcmp(p->tipo, TIPO_LINUX, 16) || p->tipo_mbr == 0x83)
		strcpy(p->que, "Linux");
	else if (p->extendida)
		strcpy(p->que, "extendida");
	if (p->es_ntfs) {
		strcpy(p->que, "NTFS (Windows)");
		p->es_windows = 1;
	} else if (p->es_fat && !p->que[0]) {
		strcpy(p->que, "FAT");
	}
	if (!p->que[0])
		strcpy(p->que, "otra");
}

static void hueco(h_tabla *t, uint64_t a, uint64_t b)	/* [a, b] libres: el más grande, alineado a 1 MB */
{
	uint64_t al = 2048 * (512 / (t->sector ? t->sector : 512)), ia, fb;

	if (b < a)
		return;
	ia = (a + al - 1) / al * al;
	fb = (b + 1) / al * al;
	if (fb > ia && fb - ia > t->libre_n) {
		t->libre_ini = ia;
		t->libre_n = fb - ia;
	}
}

static int por_inicio(const void *a, const void *b)
{
	const h_parte *x = a, *y = b;

	return x->ini < y->ini ? -1 : x->ini > y->ini;
}

int lee_tabla(const char *disco, uint64_t sectores, uint32_t sector, h_tabla *t)
{
	uint8_t s0[4096], h[4096];
	static uint8_t ent[128 * 1024];
	int i, gpt = 0;

	memset(t, 0, sizeof *t);
	strncpy(t->disco, disco, 15);
	t->sectores = sectores;
	t->sector = sector;
	if (sector < 512 || sector > 4096 || lee_sectores(disco, 0, 1, s0))
		return -1;
	if (s0[510] == 0x55 && s0[511] == 0xAA)
		for (i = 0; i < 4; i++)
			if (s0[446 + i * 16 + 4] == 0xEE)
				gpt = 1;
	if (gpt) {
		uint64_t lba = 1;
		int k;

		for (k = 0; k < 2; k++, lba = sectores - 1) {
			uint32_t hs, crc, n, esz;

			if (lee_sectores(disco, lba, 1, h) || memcmp(h, "EFI PART", 8))
				continue;
			hs = l32(h + 12);
			crc = l32(h + 16);
			if (hs < 92 || hs > sector)
				continue;
			p32(h + 16, 0);
			if (crc32_(h, hs) != crc)
				continue;
			p32(h + 16, crc);
			n = l32(h + 80);
			esz = l32(h + 84);
			if (esz < 128 || n * esz > sizeof ent || n > MAX_PARTES)
				continue;
			if (lee_sectores(disco, l64(h + 72), (n * esz + sector - 1) / sector, ent) || crc32_(ent, (size_t)n * esz) != l32(h + 88))
				continue;
			t->tabla = 2;
			memcpy(t->guid, h + 56, 16);
			t->primero = l64(h + 40);
			t->ultimo = l64(h + 48);
			t->entradas_libres = 0;
			for (i = 0; i < (int)n; i++) {
				const uint8_t *e = ent + (size_t)i * esz;
				static const uint8_t cero[16];
				h_parte *p;
				int j, q = 0;

				if (!memcmp(e, cero, 16)) {
					t->entradas_libres++;
					continue;
				}
				p = &t->p[t->n++];
				p->num = i + 1;
				memcpy(p->crudo, e, 128);
				p->con_crudo = 1;
				memcpy(p->tipo, e, 16);
				memcpy(p->unica, e + 16, 16);
				p->ini = l64(e + 32);
				p->n = l64(e + 40) - p->ini + 1;
				p->es_efi = !memcmp(p->tipo, TIPO_EFI, 16);
				for (j = 0; j < 36; j++) {
					uint32_t c = e[56 + j * 2] | e[57 + j * 2] << 8;

					if (!c)
						break;
					if (c < 0x80) {
						p->nombre[q++] = (char)c;
					} else if (c < 0x800) {
						p->nombre[q++] = (char)(0xC0 | c >> 6);
						p->nombre[q++] = (char)(0x80 | (c & 63));
					} else {
						p->nombre[q++] = (char)(0xE0 | c >> 12);
						p->nombre[q++] = (char)(0x80 | ((c >> 6) & 63));
						p->nombre[q++] = (char)(0x80 | (c & 63));
					}
				}
				p->nombre[q] = 0;
				que_es(disco, sector, p);
			}
			break;
		}
		if (t->tabla != 2)
			return -1;
		qsort(t->p, t->n, sizeof t->p[0], por_inicio);
		{
			uint64_t a = t->primero;

			for (i = 0; i < t->n; i++) {
				if (t->p[i].ini > a)
					hueco(t, a, t->p[i].ini - 1);
				if (t->p[i].ini + t->p[i].n > a)
					a = t->p[i].ini + t->p[i].n;
			}
			hueco(t, a, t->ultimo);
		}
	} else if (s0[510] == 0x55 && s0[511] == 0xAA && !(!memcmp(s0 + 82, "FAT32   ", 8) || !memcmp(s0 + 3, "NTFS    ", 8) || !memcmp(s0 + 3, "EXFAT   ", 8))) {
		uint64_t a, primera = sectores;

		t->tabla = 1;
		for (i = 0; i < 4; i++) {
			const uint8_t *e = s0 + 446 + i * 16;
			h_parte *p;

			if (!e[4] || !l32(e + 12)) {
				t->entradas_libres++;
				continue;
			}
			p = &t->p[t->n++];
			p->num = i + 1;
			p->tipo_mbr = e[4];
			p->activa = e[0] == 0x80;
			p->ini = l32(e + 8);
			p->n = l32(e + 12);
			p->es_efi = e[4] == 0xEF;
			p->extendida = e[4] == 0x05 || e[4] == 0x0F || e[4] == 0x85;
			if (p->ini < primera)
				primera = p->ini;
			que_es(disco, sector, p);
		}
		t->hueco_mbr = primera > 1 ? primera - 1 : 0;
		qsort(t->p, t->n, sizeof t->p[0], por_inicio);
		a = 1;
		for (i = 0; i < t->n; i++) {
			if (t->p[i].ini > a)
				hueco(t, a, t->p[i].ini - 1);
			if (t->p[i].ini + t->p[i].n > a)
				a = t->p[i].ini + t->p[i].n;
		}
		hueco(t, a, sectores - 1);
	} else {
		/* sin tabla (vacío o un volumen entero) */
		t->tabla = 0;
		t->primero = 34;
		t->ultimo = sectores - 34;
		if (s0[510] == 0x55 && s0[511] == 0xAA && (!memcmp(s0 + 82, "FAT32   ", 8) || !memcmp(s0 + 3, "NTFS    ", 8) || !memcmp(s0 + 3, "EXFAT   ", 8))) {
			h_parte *p = &t->p[t->n++];

			p->num = 0;
			p->ini = 0;
			p->n = sectores;
			que_es(disco, sector, p);
			strcat(p->que, " (el disco entero, sin tabla)");
		} else {
			hueco(t, 2048, sectores - 34);
		}
	}
	for (i = 0; i < t->n; i++)
		if (t->p[i].es_windows)
			t->con_windows = 1;
	return 0;
}

/* ---- escribir las tablas ---- */
int escribe_gpt(h_tabla *t, const uint8_t *mbr_codigo)
{
	static uint8_t ent[128 * 128];
	uint8_t h[4096], m[4096];
	uint32_t s = t->sector;
	uint64_t ult = t->sectores - 1, nent = (sizeof ent + s - 1) / s;
	int i;

	memset(ent, 0, sizeof ent);
	for (i = 0; i < t->n; i++) {
		h_parte *p = &t->p[i];
		uint8_t *e;
		int j;

		if (p->num < 1 || p->num > 128)
			return -1;
		e = ent + (p->num - 1) * 128;
		if (p->con_crudo) {
			memcpy(e, p->crudo, 128);
			continue;
		}
		memcpy(e, p->tipo, 16);
		memcpy(e + 16, p->unica, 16);
		p64(e + 32, p->ini);
		p64(e + 40, p->ini + p->n - 1);
		for (j = 0; j < 36 && p->nombre[j]; j++)
			p16(e + 56 + j * 2, (uint8_t)p->nombre[j]);
	}
	if (!t->primero)
		t->primero = 2 + nent;
	t->ultimo = ult - nent - 1;
	memset(h, 0, sizeof h);
	memcpy(h, "EFI PART", 8);
	p32(h + 8, 0x00010000);
	p32(h + 12, 92);
	p64(h + 24, 1);
	p64(h + 32, ult);
	p64(h + 40, t->primero);
	p64(h + 48, t->ultimo);
	memcpy(h + 56, t->guid, 16);
	p64(h + 72, 2);
	p32(h + 80, 128);
	p32(h + 84, 128);
	p32(h + 88, crc32_(ent, sizeof ent));
	p32(h + 16, crc32_(h, 92));
	/* la copia: las entradas delante de la última, la cabecera en la última */
	{
		uint8_t c[4096];

		memcpy(c, h, s);
		p64(c + 24, ult);
		p64(c + 32, 1);
		p64(c + 72, ult - nent);
		p32(c + 16, 0);
		p32(c + 16, crc32_(c, 92));
		if (escribe_sectores(ult - nent, (uint32_t)nent, ent) || escribe_sectores(ult, 1, c))
			return -1;
	}
	if (escribe_sectores(2, (uint32_t)nent, ent) || escribe_sectores(1, 1, h))
		return -1;
	/* la MBR protectora (solo en una tabla nueva: con mbr_codigo) */
	if (mbr_codigo) {
		memset(m, 0, sizeof m);
		memcpy(m, mbr_codigo, 440);
		memset(m + 3, 0, 0x5A - 3);
		m[446 + 1] = 0x00;
		m[446 + 2] = 0x02;
		m[446 + 4] = 0xEE;
		m[446 + 5] = 0xFF;
		m[446 + 6] = 0xFF;
		m[446 + 7] = 0xFF;
		p32(m + 446 + 8, 1);
		p32(m + 446 + 12, ult > 0xFFFFFFFFull ? 0xFFFFFFFF : (uint32_t)ult);
		m[510] = 0x55;
		m[511] = 0xAA;
		if (escribe_sectores(0, 1, m))
			return -1;
	}
	return 0;
}

int escribe_mbr(h_tabla *t, const uint8_t *mbr_codigo)
{
	uint8_t m[4096];
	int i;

	if (lee_sectores(t->disco, 0, 1, m))
		return -1;
	for (i = 0; i < t->n; i++) {
		h_parte *p = &t->p[i];
		uint8_t *e;

		if (!p->tipo_mbr || p->num < 1 || p->num > 4 || !p->nombre[0])
			continue;
		/* (solo las nuevas: las que traen nombre) */
		e = m + 446 + (p->num - 1) * 16;
		memset(e, 0, 16);
		e[1] = 0xFE;
		e[2] = 0xFF;
		e[3] = 0xFF;
		e[4] = (uint8_t)p->tipo_mbr;
		e[5] = 0xFE;
		e[6] = 0xFF;
		e[7] = 0xFF;
		p32(e + 8, (uint32_t)p->ini);
		p32(e + 12, (uint32_t)p->n);
	}
	if (mbr_codigo)
		memcpy(m + 0x5A, mbr_codigo + 0x5A, 440 - 0x5A), memcpy(m, mbr_codigo, 3);
	m[510] = 0x55;
	m[511] = 0xAA;
	return escribe_sectores(0, 1, m);
}

/* ---- FAT32 ---- */
int formatea_fat32(uint64_t ini, uint64_t n, int spc, int res, uint64_t hasta_cum, const char *etiqueta, uint32_t serie, int casa)
{
	uint8_t b[512], fi[512], z[512];
	static uint8_t raiz[64 * 512];
	uint64_t fsz, cum, cab;
	char et[12];
	int k;

	if (n > 0xFFFFFFFFull || spc < 1 || spc > 64)
		return -1;
	cab = hasta_cum;
	fsz = 1;
	for (;;) {
		cum = (n - res - 2 * fsz) / spc;
		if (cab < cum)
			cab = cum;
		if (fsz * 128 >= cab + 2)
			break;
		fsz = (cab + 2 + 127) / 128;
	}
	if (cum < 65525 || cum > 0x0FFFFFF0) {
		errno = EINVAL;
		return -1;
	}
	snprintf(et, sizeof et, "%-11.11s", etiqueta);
	memset(b, 0, sizeof b);
	b[0] = 0xEB;
	b[1] = 0x58;
	b[2] = 0x90;
	memcpy(b + 3, "HISPA64 ", 8);
	p16(b + 11, 512);
	b[13] = (uint8_t)spc;
	p16(b + 14, res);
	b[16] = 2;
	b[21] = 0xF8;
	p16(b + 24, 32);
	p16(b + 26, 64);
	p32(b + 28, (uint32_t)ini);
	p32(b + 32, (uint32_t)n);
	p32(b + 36, (uint32_t)fsz);
	p32(b + 44, 2);
	p16(b + 48, 1);
	p16(b + 50, 6);
	b[64] = 0x80;
	b[66] = 0x29;
	p32(b + 67, serie);
	memcpy(b + 71, et, 11);
	memcpy(b + 82, "FAT32   ", 8);
	b[510] = 0x55;
	b[511] = 0xAA;
	memset(fi, 0, sizeof fi);
	p32(fi, 0x41615252);
	p32(fi + 484, 0x61417272);
	p32(fi + 488, (uint32_t)(cum - 1));
	p32(fi + 492, 3);
	p32(fi + 508, 0xAA550000);
	memset(z, 0, sizeof z);
	z[510] = 0x55;
	z[511] = 0xAA;
	/* lo reservado (con el diario de la casa) y las dos FAT, a cero */
	if (ceros_sectores(ini, res + 2 * fsz))
		return -1;
	for (k = 0; k <= 6; k += 6)
		if (escribe_sectores(ini + k, 1, b) || escribe_sectores(ini + k + 1, 1, fi) || escribe_sectores(ini + k + 2, 1, z))
			return -1;
	{
		uint8_t f[512];

		memset(f, 0, sizeof f);
		p32(f, 0x0FFFFFF8);
		p32(f + 4, 0x0FFFFFFF);
		p32(f + 8, 0x0FFFFFFF);
		if (escribe_sectores(ini + res, 1, f) || escribe_sectores(ini + res + fsz, 1, f))
			return -1;
	}
	memset(raiz, 0, (size_t)spc * 512);
	memcpy(raiz, et, 11);
	raiz[11] = 0x08;
	if (escribe_sectores(ini + res + 2 * fsz, (uint32_t)spc, raiz))
		return -1;
	if (casa) {
		uint8_t c[512];

		/* la marca de Casa64 (como hazcasa.py): el diario en 64, 32.768 sectores */
		memset(c, 0, sizeof c);
		memcpy(c, "HISPA64 CASA", 12);
		p32(c + 16, 1);
		p32(c + 20, 64);
		p32(c + 24, 32768);
		p32(c + 508, crc32_(c, 508));
		if (res < 64 + 32768 || escribe_sectores(ini + 32, 1, c))
			return -1;
	}
	return 0;
}

/* ---- el tar ---- */
static uint64_t octal(const uint8_t *p, int n)
{
	uint64_t v = 0;
	int i;

	for (i = 0; i < n && p[i]; i++)
		if (p[i] >= '0' && p[i] <= '7')
			v = v * 8 + (uint64_t)(p[i] - '0');
	return v;
}

int tar_lista(const uint8_t *d, size_t n, h_tar *t, int cabe)
{
	size_t pos = 0;
	int k = 0;

	while (pos + 512 <= n && d[pos] && k < cabe) {
		const uint8_t *h = d + pos;
		uint64_t tam = octal(h + 124, 12);

		memset(&t[k], 0, sizeof t[k]);
		memcpy(t[k].nombre, h, 100);
		t[k].tam = tam;
		t[k].pos = pos + 512;
		if (t[k].pos + tam > n)
			break;
		if (h[156] == '0' || h[156] == 0)
			k++;
		pos += 512 + (tam + 511) / 512 * 512;
	}
	return k;
}

const uint8_t *tar_busca(const uint8_t *d, size_t n, const char *nombre, uint64_t *tam)
{
	/* ([etapa 13] FIRMAS.TAR lleva una firma por archivo: cientos) */
	static h_tar t[1024];
	int k = tar_lista(d, n, t, 1024), i;

	for (i = 0; i < k; i++)
		if (!strcmp(t[i].nombre, nombre)) {
			*tam = t[i].tam;
			return d + t[i].pos;
		}
	return NULL;
}

/* ---- archivos ---- */
uint8_t *lee_todo(const char *ruta, size_t *n)
{
	int fd = open(ruta, O_RDONLY);
	struct stat st;
	uint8_t *d;
	size_t h = 0;

	if (fd < 0)
		return NULL;
	if (fstat(fd, &st) || !(d = malloc((size_t)st.st_size + 1))) {
		close(fd);
		return NULL;
	}
	while (h < (size_t)st.st_size) {
		ssize_t r = read(fd, d + h, (size_t)st.st_size - h);

		if (r <= 0)
			break;
		h += (size_t)r;
	}
	close(fd);
	if (h != (size_t)st.st_size) {
		free(d);
		return NULL;
	}
	d[h] = 0;
	*n = h;
	return d;
}

int escribe_todo(const char *ruta, const void *d, size_t n)
{
	int fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	size_t h = 0;

	if (fd < 0)
		return -1;
	while (h < n) {
		ssize_t r = write(fd, (const char *)d + h, n - h);

		if (r <= 0) {
			close(fd);
			return -1;
		}
		h += (size_t)r;
	}
	if (fsync(fd)) {
		close(fd);
		return -1;
	}
	return close(fd);
}

int haz_carpetas(const char *ruta)
{
	char t[600];
	size_t i;

	snprintf(t, sizeof t, "%s", ruta);
	for (i = 1; t[i]; i++) {
		if (t[i] == '/') {
			t[i] = 0;
			if (mkdir(t, 0755) && errno != EEXIST)
				return -1;
			t[i] = '/';
		}
	}
	if (mkdir(t, 0755) && errno != EEXIST)
		return -1;
	return 0;
}

int copia_archivo(const char *de, const char *a, uint64_t *hecho)
{
	static uint8_t b[1 << 20];
	int f = open(de, O_RDONLY), g;
	ssize_t r;

	if (f < 0)
		return -1;
	g = open(a, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (g < 0) {
		close(f);
		return -1;
	}
	while ((r = read(f, b, sizeof b)) > 0) {
		ssize_t h = 0;

		while (h < r) {
			ssize_t w = write(g, b + h, (size_t)(r - h));

			if (w <= 0) {
				close(f);
				close(g);
				return -1;
			}
			h += w;
		}
		if (hecho)
			*hecho += (uint64_t)r;
	}
	close(f);
	if (r < 0 || fsync(g)) {
		close(g);
		return -1;
	}
	return close(g);
}

int borra_arbol(const char *ruta)
{
	DIR *d = opendir(ruta);
	struct dirent *e;
	int mal = 0;

	if (!d)
		return unlink(ruta) && errno != ENOENT ? -1 : 0;
	while ((e = readdir(d))) {
		char t[700];
		struct stat st;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		snprintf(t, sizeof t, "%s/%s", ruta, e->d_name);
		if (!stat(t, &st) && S_ISDIR(st.st_mode))
			mal |= borra_arbol(t);
		else if (unlink(t))
			mal = -1;
	}
	closedir(d);
	if (rmdir(ruta))
		mal = -1;
	return mal;
}

/* ---- el grubenv ---- */
int grubenv_lee(const char *ruta, const char *clave, char *d, int cabe)
{
	size_t n;
	uint8_t *t = lee_todo(ruta, &n);
	char *p, *q;
	size_t l = strlen(clave);

	d[0] = 0;
	if (!t)
		return -1;
	for (p = (char *)t; p && *p; p = q) {
		q = strchr(p, '\n');
		if (q)
			*q++ = 0;
		if (!strncmp(p, clave, l) && p[l] == '=') {
			snprintf(d, cabe, "%s", p + l + 1);
			free(t);
			return 0;
		}
	}
	free(t);
	return -1;
}

int grubenv_pon(const char *ruta, const char **claves, const char **valores, int n)
{
	char t[1024];
	int fd, k, l;

	l = snprintf(t, sizeof t, "# GRUB Environment Block\n");
	for (k = 0; k < n; k++)
		l += snprintf(t + l, sizeof t - l, "%s=%s\n", claves[k], valores[k]);
	if (l >= (int)sizeof t)
		return -1;
	memset(t + l, '#', sizeof t - l);
	/* en su sitio (GRUB escribe sus sectores tal cual: el archivo no se mueve) */
	fd = open(ruta, O_WRONLY | O_CREAT, 0644);
	if (fd < 0)
		return -1;
	if (pwrite(fd, t, sizeof t, 0) != (ssize_t)sizeof t || fsync(fd)) {
		close(fd);
		return -1;
	}
	return close(fd);
}

/* ---- UEFI ---- */
static int var_lee(const char *nombre, uint8_t *d, int cabe)
{
	char t[40];

	memset(t, 0, sizeof t);
	snprintf(t, sizeof t, "%s", nombre);
	return (int)hi(H_VAR_LEE, (long)t, (long)d, cabe, 0);
}

static int var_escribe(const char *nombre, const uint8_t *d, int n)
{
	char t[40];

	memset(t, 0, sizeof t);
	snprintf(t, sizeof t, "%s", nombre);
	return (int)hi(H_VAR_ESCRIBE, (long)t, (long)d, n, 0);
}

int entrada_uefi(const h_parte *p, const char *descripcion, const char *ruta, char *msj, int cabe)
{
	uint8_t op[1024], orden[512], b[1024];
	char nombre[16];
	int no = var_lee("BootOrder", orden, sizeof orden), n = 0, k, num = -1, l, dl, rl, i;

	msj[0] = 0;
	if (no < 0 && no != -ENOENT) {
		snprintf(msj, cabe, "no se pueden leer las variables de UEFI (%s)", strerror(-no));
		return -1;
	}
	if (no < 0)
		no = 0;
	no /= 2;
	/* ¿ya hay una «Hispa-64»? (de otra vez) esa misma */
	for (k = 0; k < no && num < 0; k++) {
		int x = orden[k * 2] | orden[k * 2 + 1] << 8, r;

		snprintf(nombre, sizeof nombre, "Boot%04X", x);
		r = var_lee(nombre, b, sizeof b);
		if (r > 6) {
			char d[80];
			int j, q = 0;

			for (j = 6; j + 1 < r && (b[j] || b[j + 1]) && q < 79; j += 2)
				d[q++] = (char)b[j];
			d[q] = 0;
			if (!strcmp(d, descripcion))
				num = x;
		}
	}
	for (k = 0; num < 0 && k < 0x100; k++) {
		snprintf(nombre, sizeof nombre, "Boot%04X", k);
		if (var_lee(nombre, b, sizeof b) == -ENOENT)
			num = k;
	}
	if (num < 0) {
		snprintf(msj, cabe, "no queda sitio para otra entrada de arranque");
		return -1;
	}
	/* EFI_LOAD_OPTION: atributos, largo de la ruta, la descripción, la ruta */
	memset(op, 0, sizeof op);
	p32(op, 1);			/* LOAD_OPTION_ACTIVE */
	l = 6;
	for (i = 0; descripcion[i]; i++, l += 2)
		p16(op + l, (uint8_t)descripcion[i]);
	l += 2;
	dl = l;
	/* HD(): el número, el inicio, los sectores, el GUID de la partición, GPT */
	op[l] = 4;
	op[l + 1] = 1;
	p16(op + l + 2, 42);
	p32(op + l + 4, (uint32_t)p->num);
	p64(op + l + 8, p->ini);
	p64(op + l + 16, p->n);
	memcpy(op + l + 24, p->unica, 16);
	op[l + 40] = 2;
	op[l + 41] = 2;
	l += 42;
	/* File(): la ruta */
	rl = 4 + 2 * ((int)strlen(ruta) + 1);
	op[l] = 4;
	op[l + 1] = 4;
	p16(op + l + 2, (uint32_t)rl);
	for (i = 0; ruta[i]; i++)
		p16(op + l + 4 + i * 2, (uint8_t)ruta[i]);
	l += rl;
	op[l] = 0x7F;
	op[l + 1] = 0xFF;
	p16(op + l + 2, 4);
	l += 4;
	p16(op + 4, (uint32_t)(l - dl));
	snprintf(nombre, sizeof nombre, "Boot%04X", num);
	k = var_escribe(nombre, op, l);
	if (k < 0) {
		snprintf(msj, cabe, "el firmware no deja escribir %s (%s)", nombre, strerror(-k));
		return -1;
	}
	/* el orden: la nuestra, la primera */
	p16(b, (uint32_t)num);
	n = 1;
	for (k = 0; k < no; k++) {
		int x = orden[k * 2] | orden[k * 2 + 1] << 8;

		if (x != num && n < 255) {
			p16(b + n * 2, (uint32_t)x);
			n++;
		}
	}
	k = var_escribe("BootOrder", b, n * 2);
	if (k < 0) {
		snprintf(msj, cabe, "%s escrita, pero el firmware no deja cambiar BootOrder (%s)", nombre, strerror(-k));
		return -1;
	}
	snprintf(msj, cabe, "%s («%s»), la primera de las %d del orden de arranque", nombre, descripcion, n);
	return num;
}
