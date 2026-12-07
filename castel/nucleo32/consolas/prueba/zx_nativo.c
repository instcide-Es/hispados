/* zx_nativo.c - (CONSOLAS) Hispa-Spectrum (zx.c) como programa de Linux,
 * para las pruebas en el anfitrión (como nes_nativo y sms_nativo).
 * uso: zx_nativo ARCHIVO CUADROS IMAGEN.pgm [GUION|-] [MEMORIA|-]
 *   las ROM, de las variables ZX_ROM48, ZX_ROM0 y ZX_ROM1 (archivos de 16 KB:
 *   en las pruebas, las FALSAS hechas aquí; nunca las de verdad);
 *   GUION: un octeto por cuadro: bits 0-3 la cruceta (CB_ARRIBA, CB_ABAJO,
 *   CB_IZQ, CB_DER), bit 4 el fuego del mando, bit 5 la tecla P, bit 6 la O,
 *   bit 7 Espacio; MEMORIA: los ocho bancos de 16 KB;
 *   ZX_PPM=archivo (la imagen en color), ZX_WAV=archivo (las muestras, 16
 *   bits, crudas), ZX_HZ (44100), ZX_JOY (0 Kempston, 1 Sinclair, 2 cursores),
 *   ZX_MODELO (48 o 128: para las cintas y sin archivo), ZX_FORMATO (Z80,
 *   SNA, TAP, TZX; si no, por la extensión), ZX_CONTENCION (0: sin la
 *   contención de la ULA, para comparar).
 * Dice por la salida de errores la suma (CRC32) de los puntos y la velocidad.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../zx.h"

static unsigned char *lee(const char *n, long *largo)
{
	FILE *f = fopen(n, "rb");
	unsigned char *d;

	if (!f)
		return 0;
	fseek(f, 0, SEEK_END);
	*largo = ftell(f);
	fseek(f, 0, SEEK_SET);
	d = malloc((size_t)*largo + 1);
	if (!d || fread(d, 1, (size_t)*largo, f) != (size_t)*largo) {
		fclose(f);
		free(d);
		return 0;
	}
	fclose(f);
	return d;
}

static unsigned crc32(const unsigned char *d, size_t n)
{
	unsigned c = 0xFFFFFFFFu, k;
	size_t i;

	for (i = 0; i < n; i++) {
		c ^= d[i];
		for (k = 0; k < 8; k++)
			c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
	}
	return c ^ 0xFFFFFFFFu;
}

static const unsigned char *rom(const char *var)
{
	long n;
	const char *r = getenv(var);
	unsigned char *d;

	if (!r || !*r)
		return 0;
	d = lee(r, &n);
	if (!d || n < 16384) {
		fprintf(stderr, "zx_nativo: la ROM %s no vale\n", r);
		exit(2);
	}
	return d;
}

int main(int argc, char **argv)
{
	const struct consola *c = &consola_zx;
	unsigned char *archivo = 0, *guion = 0;
	long n = 0, ng = 0, i, cuadros;
	char error[200];
	const char *e;
	FILE *son = 0, *f;
	static c_i16 m[16384];
	clock_t t0;
	double s;
	const unsigned char *r48, *r0, *r1;

	if (argc < 4) {
		fprintf(stderr, "uso: zx_nativo ARCHIVO|- CUADROS IMAGEN.pgm [GUION|-] [MEMORIA|-]\n");
		return 2;
	}
	r48 = rom("ZX_ROM48");
	r0 = rom("ZX_ROM0");
	r1 = rom("ZX_ROM1");
	zx_pon_roms(r48, r0, r1);	/* (se copian) */
	free((void *)r48);
	free((void *)r0);
	free((void *)r1);
	if ((e = getenv("ZX_JOY")))
		c->opcion("joystick", atoi(e));
	if ((e = getenv("ZX_CONTENCION")))
		c->opcion("contencion", atoi(e));
	if ((e = getenv("ZX_MODELO")))
		c->opcion("modelo", atoi(e));
	c->sonido_hz((e = getenv("ZX_HZ")) ? (c_u32)atoi(e) : 44100);
	if (strcmp(argv[1], "-")) {
		const char *x = strrchr(argv[1], '.');

		archivo = lee(argv[1], &n);
		if (!archivo) {
			fprintf(stderr, "zx_nativo: no se puede leer %s\n", argv[1]);
			return 1;
		}
		zx_formato((e = getenv("ZX_FORMATO")) ? e : x ? x + 1 : 0);
		if (c->cargar(archivo, (c_u32)n, error, sizeof error)) {
			fprintf(stderr, "zx_nativo: %s\n", error);
			free(archivo);
			if (!getenv("ZX_TRAS_ERROR"))
				return 3;
			/* (auditoría 02/12/2026) como frontal.c: suelta el archivo y
			 * sigue (el «reset» y los cuadros, sin lo que no ha cargado) */
			archivo = 0;
			c->reiniciar();
		}
	} else
		c->reiniciar();
	cuadros = atol(argv[2]);
	if (argc > 4 && strcmp(argv[4], "-"))
		guion = lee(argv[4], &ng);
	if ((e = getenv("ZX_WAV")))
		son = fopen(e, "wb");
	t0 = clock();
	for (i = 0; i < cuadros; i++) {
		unsigned b = guion && i < ng ? guion[i] : 0, cb = b & 0x0F;
		c_u8 filas[8] = { 0 };
		int k;

		if (b & 0x10)
			cb |= CB_A;
		if (b & 0x20)
			filas[5] |= 1;	/* P */
		if (b & 0x40)
			filas[5] |= 2;	/* O */
		if (b & 0x80)
			filas[7] |= 1;	/* Espacio */
		zx_teclas(filas);
		c->cuadro(cb, 0);
		k = c->sonido(m, 16384);
		if (son && k > 0)
			fwrite(m, 2, (size_t)k, son);
	}
	s = (double)(clock() - t0) / CLOCKS_PER_SEC;
	if (son)
		fclose(son);
	fprintf(stderr, "zx_nativo: %s; suma_puntos=%08X cuadros=%ld (%.0f cuadros por segundo)\n", c->descripcion(),
		crc32(c->puntos(), (size_t)(c->an * c->al)), cuadros, s > 0 ? cuadros / s : 0.0);
	if ((f = fopen(argv[3], "wb"))) {
		fprintf(f, "P5\n%d %d\n15\n", c->an, c->al);
		fwrite(c->puntos(), 1, (size_t)(c->an * c->al), f);
		fclose(f);
	}
	if ((e = getenv("ZX_PPM")) && (f = fopen(e, "wb"))) {
		const c_u32 *p = c->imagen();

		fprintf(f, "P6\n%d %d\n255\n", c->an, c->al);
		for (i = 0; i < c->an * c->al; i++) {
			fputc((int)(p[i] >> 16) & 255, f);
			fputc((int)(p[i] >> 8) & 255, f);
			fputc((int)p[i] & 255, f);
		}
		fclose(f);
	}
	if (argc > 5 && strcmp(argv[5], "-") && (f = fopen(argv[5], "wb"))) {
		for (i = 0; i < 8; i++)
			fwrite(zx_banco((int)i), 1, 16384, f);
		fclose(f);
	}
	free(archivo);
	free(guion);
	return 0;
}
