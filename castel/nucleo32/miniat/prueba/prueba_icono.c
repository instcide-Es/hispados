/* prueba_icono.c - icono_pe.c en el anfitrión (con ASan y UBSan), para
 * las pruebas de ICONOS-EXE (prueba.sh):
 *
 *   prueba_icono ARCHIVO...        «NOMBRE estado [RRGGBB]» (el centro del de 32)
 *   prueba_icono -ppm SALIDA ARCHIVO   el de 32 y el de 16, juntos, sobre blanco y sobre negro (PPM)
 *   prueba_icono -fuzz N SEMILLA ARCHIVO...   N cambios al azar de cada uno
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../icono_pe.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_MAX_DIMENSIONS 8192
#include "stb_image.h"

unsigned char *icono_png(const unsigned char *d, unsigned int n, int *an, int *al)
{
	int comp;

	return stbi_load_from_memory(d, (int)n, an, al, &comp, 4);
}

typedef struct {
	unsigned char *d;
	unsigned int n;
} Mem;

static unsigned int lee_mem(void *ctx, unsigned int pos, void *b, unsigned int n)
{
	Mem *m = ctx;

	if (pos >= m->n)
		return 0;
	if (n > m->n - pos)
		n = m->n - pos;
	memcpy(b, m->d + pos, n);
	return n;
}

static int carga(const char *r, Mem *m)
{
	FILE *f = fopen(r, "rb");
	long n;

	if (!f)
		return 0;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	m->d = malloc(n ? n : 1);
	m->n = (unsigned int)n;
	if (n && fread(m->d, 1, n, f) != (size_t)n) {
		fclose(f);
		return 0;
	}
	fclose(f);
	return 1;
}

static int es_ico(const char *r)
{
	size_t n = strlen(r);

	return n > 4 && (!strcmp(r + n - 4, ".ICO") || !strcmp(r + n - 4, ".ico"));
}

static const char *base(const char *r)
{
	const char *b = strrchr(r, '/');

	return b ? b + 1 : r;
}

int main(int argc, char **argv)
{
	static unsigned int p32[1024], p16[256];
	Mem m;
	Fuente f;
	int i, e;

	if (argc > 3 && !strcmp(argv[1], "-ppm")) {
		/* 32 sobre blanco, 32 sobre negro, 16 sobre blanco, 16 sobre negro, a 4x */
		FILE *o;
		int x, y;

		if (!carga(argv[3], &m))
			return 1;
		f.lee = lee_mem; f.ctx = &m; f.largo = m.n;
		e = icono_de_archivo(&f, es_ico(argv[3]), p32, p16);
		o = fopen(argv[2], "wb");
		fprintf(o, "P6\n%d %d\n255\n", 4 * (32 + 32 + 16 + 16 + 8), 4 * 32);
		for (y = 0; y < 4 * 32; y++)
			for (x = 0; x < 4 * 104; x++) {
				int px = x / 4, py = y / 4, fondo, a;
				unsigned int c = 0;

				if (px < 32) { fondo = 0xFFFFFF; c = p32[py * 32 + px]; }
				else if (px < 64) { fondo = 0; c = p32[py * 32 + px - 32]; }
				else if (px < 72) { fondo = 0x808080; c = 0; }
				else if (px < 88) { fondo = 0xFFFFFF; c = py < 16 ? p16[py * 16 + px - 72] : 0; }
				else { fondo = 0; c = py < 16 ? p16[py * 16 + px - 88] : 0; }
				if (e != ICP_ICONO)
					c = 0;
				a = c >> 24;
				for (int k = 16; k >= 0; k -= 8) {
					int v = ((c >> k & 255) * a + (fondo >> k & 255) * (255 - a)) / 255;
					fputc(v, o);
				}
			}
		fclose(o);
		return 0;
	}
	if (argc > 3 && !strcmp(argv[1], "-fuzz")) {
		int n = atoi(argv[2]), k, j;
		unsigned int s = (unsigned int)atoi(argv[3]), cuenta[5] = { 0 };

		for (i = 4; i < argc; i++) {
			Mem orig;

			if (!carga(argv[i], &orig))
				continue;
			if (orig.n == 0) {
				free(orig.d);
				continue;
			}
			for (k = 0; k < n; k++) {
				Mem c;
				int cambios;

				c.n = orig.n;
				s = s * 1103515245u + 12345u;
				if ((s >> 16) % 8 == 0)         /* a veces, cortado */
					c.n = (s >> 3) % orig.n + 1;
				c.d = malloc(c.n);
				memcpy(c.d, orig.d, c.n);
				s = s * 1103515245u + 12345u;
				cambios = 1 + (s >> 16) % 8;
				for (j = 0; j < cambios; j++) {
					unsigned int pos, v;

					s = s * 1103515245u + 12345u;
					pos = (s >> 8) % c.n;
					s = s * 1103515245u + 12345u;
					v = s >> 16;
					switch (v % 4) {
					case 0: c.d[pos] = (unsigned char)(v >> 4); break;
					case 1: c.d[pos] ^= (unsigned char)(1u << (v >> 4 & 7)); break;
					case 2: if (pos + 4 <= c.n) memset(c.d + pos, 0xFF, 4); break;
					default: if (pos + 4 <= c.n) { c.d[pos] = 0xF0; c.d[pos + 1] = 0xFF; c.d[pos + 2] = 0xFF; c.d[pos + 3] = 0x7F; } break;
					}
				}
				f.lee = lee_mem; f.ctx = &c; f.largo = c.n;
				e = icono_de_archivo(&f, es_ico(argv[i]), p32, p16);
				if (e >= 0 && e <= 4)
					cuenta[e]++;
				free(c.d);
			}
			free(orig.d);
		}
		printf("fuzz: %u con icono, %u Windows, %u DOS, %u Win16, %u nada\n", cuenta[0], cuenta[1], cuenta[2], cuenta[3], cuenta[4]);
		return 0;
	}
	for (i = 1; i < argc; i++) {
		if (!carga(argv[i], &m))
			continue;
		f.lee = lee_mem; f.ctx = &m; f.largo = m.n;
		memset(p32, 0, sizeof p32);
		e = icono_de_archivo(&f, es_ico(argv[i]), p32, p16);
		if (e == ICP_ICONO)
			printf("%s %d %06X %02X\n", base(argv[i]), e, p32[16 * 32 + 16] & 0xFFFFFF, p32[16 * 32 + 16] >> 24);
		else
			printf("%s %d\n", base(argv[i]), e);
		free(m.d);
	}
	return 0;
}
