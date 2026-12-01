/* nes_nativo.c - (CONSOLAS) el núcleo de Hispa-Nes en C (nes.c) como
 * programa de Linux, para las pruebas en el anfitrión. Lo mismo que
 * tests/hispanes/nesnativo.asm (el de Hispa-386), por la interfaz de
 * consola.h:
 *
 *   nes_nativo ROM CUADROS IMAGEN.pgm [GUION|-] [MEMORIA|-] [PC en hex]
 *     GUION    un octeto por cuadro: los botones del mando 1, como los de
 *              tests/tools/hispanes_guion.py (bit 0 A, 1 B, 2 Select,
 *              3 Start, 4 arriba, 5 abajo, 6 izquierda, 7 derecha)
 *     MEMORIA  la RAM (2 KB) y la del cartucho (8 KB), tal cual
 *     PC       empieza ahí en vez de en el vector de «reset»
 *   NES_WAV=archivo.wav: el sonido (mono, 16 bits, a NES_HZ, 44.100 si no)
 *   NES_RGB=archivo.ppm: la última imagen en color (0x00RRGGBB, la de imagen())
 *   Por la salida de errores: «suma_puntos=XXXXXXXX suma_rgb=XXXXXXXX» (CRC-32
 *   de los 61.440 números de color y de los puntos en RGB, 3 octetos cada uno)
 *   y lo que ha tardado.
 * Con -DNES_TRAZA escribe por la salida normal 12 octetos por instrucción:
 * PC (2), A, X, Y, P, S, 0 y el tiempo en puntos de imagen (4), como
 * nesnativo_t (lo lee tests/hispanes/nestest.py).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../nes.h"

static unsigned crc32(const unsigned char *d, size_t n)
{
	unsigned c = 0xFFFFFFFFu, k;
	size_t i;

	for (i = 0; i < n; i++) {
		c ^= d[i];
		for (k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xEDB88320u & -(c & 1));
	}
	return ~c;
}

#ifdef NES_TRAZA
static unsigned char tr_buf[12 * 4096];
static size_t tr_n;
static void traza(c_u16 pc, c_u8 a, c_u8 x, c_u8 y, c_u8 p, c_u8 s, c_u32 tiempo)
{
	unsigned char *b = tr_buf + tr_n;

	b[0] = (unsigned char)pc;
	b[1] = (unsigned char)(pc >> 8);
	b[2] = a;
	b[3] = x;
	b[4] = y;
	b[5] = p;
	b[6] = s;
	b[7] = 0;
	memcpy(b + 8, &tiempo, 4);
	tr_n += 12;
	if (tr_n == sizeof tr_buf) {
		fwrite(tr_buf, 1, tr_n, stdout);
		tr_n = 0;
	}
}
#endif

static void wav_cabecera(FILE *f, unsigned hz, unsigned datos)
{
	unsigned char h[44];
	unsigned v;

	memcpy(h, "RIFF", 4);
	v = 36 + datos;
	memcpy(h + 4, &v, 4);
	memcpy(h + 8, "WAVEfmt ", 8);
	v = 16;
	memcpy(h + 16, &v, 4);
	h[20] = 1, h[21] = 0, h[22] = 1, h[23] = 0;
	memcpy(h + 24, &hz, 4);
	v = hz * 2;
	memcpy(h + 28, &v, 4);
	h[32] = 2, h[33] = 0, h[34] = 16, h[35] = 0;
	memcpy(h + 36, "data", 4);
	memcpy(h + 40, &datos, 4);
	fwrite(h, 1, 44, f);
}

int main(int argc, char **argv)
{
	static unsigned char guion[1 << 20];
	static c_i16 son[16384];
	unsigned char *rom;
	long largo;
	size_t nguion = 0;
	unsigned n, i, hz = 44100, datos = 0;
	char error[160];
	FILE *f, *wav = 0;
	const char *w = getenv("NES_WAV"), *h = getenv("NES_HZ"), *rgbf = getenv("NES_RGB");
	clock_t t0;

	if (argc < 4) {
		fprintf(stderr, "uso: nes_nativo ROM CUADROS IMAGEN.pgm [GUION|-] [MEMORIA|-] [PC]\n");
		return 2;
	}
	f = fopen(argv[1], "rb");
	if (!f)
		return 1;
	fseek(f, 0, SEEK_END);
	largo = ftell(f);
	fseek(f, 0, SEEK_SET);
	rom = malloc((size_t)largo + 1);
	if (!rom || fread(rom, 1, (size_t)largo, f) != (size_t)largo)
		return 1;
	fclose(f);
	if (consola_nes.cargar(rom, (c_u32)largo, error, sizeof error)) {
		fprintf(stderr, "nes_nativo: %s\n", error);
		return 1;
	}
	n = (unsigned)strtoul(argv[2], 0, 10);
	if (argc > 4 && strcmp(argv[4], "-")) {
		f = fopen(argv[4], "rb");
		if (f) {
			nguion = fread(guion, 1, sizeof guion, f);
			fclose(f);
		}
	}
	if (argc > 6)
		nes_pon_pc((c_u16)strtoul(argv[6], 0, 16));
	if (h)
		hz = (unsigned)atoi(h);
	consola_nes.sonido_hz(hz);
	if (w) {
		wav = fopen(w, "wb");
		if (wav)
			wav_cabecera(wav, hz, 0);
	}
#ifdef NES_TRAZA
	nes_traza = traza;
#endif
	t0 = clock();
	for (i = 0; i < n; i++) {
		unsigned b = i < nguion ? guion[i] : 0, m = 0;
		int k;

		if (b & 1) m |= CB_A;
		if (b & 2) m |= CB_B;
		if (b & 4) m |= CB_SELECT;
		if (b & 8) m |= CB_START;
		if (b & 16) m |= CB_ARRIBA;
		if (b & 32) m |= CB_ABAJO;
		if (b & 64) m |= CB_IZQ;
		if (b & 128) m |= CB_DER;
		consola_nes.cuadro(m, 0);
		k = consola_nes.sonido(son, (int)(sizeof son / sizeof son[0]));
		if (wav && k > 0) {
			fwrite(son, 2, (size_t)k, wav);
			datos += (unsigned)k * 2;
		}
	}
	{
		double s = (double)(clock() - t0) / CLOCKS_PER_SEC;
		const c_u8 *p = consola_nes.puntos();
		const c_u32 *c = consola_nes.imagen();
		static unsigned char rgb[256 * 240 * 3];

		for (i = 0; i < 256 * 240; i++) {
			rgb[i * 3] = (unsigned char)(c[i] >> 16);
			rgb[i * 3 + 1] = (unsigned char)(c[i] >> 8);
			rgb[i * 3 + 2] = (unsigned char)c[i];
		}
		fprintf(stderr, "suma_puntos=%08X suma_rgb=%08X cuadros=%u segundos=%.3f (%.0f cuadros por segundo)\n",
			crc32(p, 256 * 240), crc32(rgb, sizeof rgb), n, s, s > 0 ? n / s : 0.0);
		if (rgbf && (f = fopen(rgbf, "wb"))) {
			fprintf(f, "P6\n256 240\n255\n");
			fwrite(rgb, 1, sizeof rgb, f);
			fclose(f);
		}
		f = fopen(argv[3], "wb");
		if (!f)
			return 1;
		fprintf(f, "P5\n256 240\n255\n");
		fwrite(p, 1, 256 * 240, f);
		fclose(f);
	}
#ifdef NES_TRAZA
	fwrite(tr_buf, 1, tr_n, stdout);
#endif
	if (wav) {
		fseek(wav, 0, SEEK_SET);
		wav_cabecera(wav, hz, datos);
		fclose(wav);
	}
	if (argc > 5 && strcmp(argv[5], "-")) {
		f = fopen(argv[5], "wb");
		if (!f)
			return 1;
		fwrite(nes_ram_entera(), 1, 0x800, f);
		fwrite(nes_sram(), 1, 0x2000, f);
		fclose(f);
	}
	free(rom);
	return 0;
}
