/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/sonar.c - Hispa-64, la mezcla del sonido
 * (docs/64/HISPA-64.md, sección 28): SONAR, que hace sonar un .WAV por
 * /dev/dsp (los sonidos del sistema: INICIO.WAV, APAGAR.WAV, AVISO.WAV y
 * ERROR.WAV, los de Hispa-Pentium, de nucleo32/sonido/hazwav.py). Con la
 * mezcla del núcleo suena a la vez que lo de los demás programas.
 *   SONAR ARCHIVO.WAV [VOLUMEN]     (VOLUMEN, de 0 a 100; si no, 100)
 * PCM de 8 o 16 bits, mono o estéreo, de 8000 a 96000 Hz. Acaba con 0 si ha
 * sonado entero; 1 si el archivo no vale; 2 si no hay sonido. Estático. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#define AFMT_S16_LE 0x10
#define SNDCTL_DSP_SYNC 0x5001
#define SNDCTL_DSP_SPEED 0xC0045002
#define SNDCTL_DSP_SETFMT 0xC0045005
#define SNDCTL_DSP_CHANNELS 0xC0045006
#define SNDCTL_DSP_SETPLAYVOL 0xC0045018

static unsigned le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static unsigned le16(const unsigned char *p) { return p[0] | p[1] << 8; }

int main(int argc, char **argv)
{
	unsigned char *d = 0, *datos = 0;
	unsigned largo = 0, can = 0, hz = 0, bits = 0, pos, tam;
	long n = 0, k;
	int f, fd, x, vol = argc > 2 ? atoi(argv[2]) : 100;
	FILE *a;

	if (argc < 2) {
		fprintf(stderr, "uso: SONAR ARCHIVO.WAV [VOLUMEN]\n");
		return 1;
	}
	a = fopen(argv[1], "rb");
	if (!a) {
		fprintf(stderr, "SONAR: no se puede abrir %s\n", argv[1]);
		return 1;
	}
	fseek(a, 0, SEEK_END);
	n = ftell(a);
	fseek(a, 0, SEEK_SET);
	d = malloc(n > 0 ? n : 1);
	if (!d || n < 44 || fread(d, 1, n, a) != (size_t)n || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) {
		fprintf(stderr, "SONAR: %s no es un .WAV\n", argv[1]);
		return 1;
	}
	fclose(a);
	/* los trozos: «fmt » y «data» */
	for (pos = 12; pos + 8 <= (unsigned)n; pos += 8 + tam + (tam & 1)) {
		tam = le32(d + pos + 4);
		if (pos + 8 + tam > (unsigned)n)
			tam = n - pos - 8;
		if (!memcmp(d + pos, "fmt ", 4) && tam >= 16) {
			if (le16(d + pos + 8) != 1) {
				fprintf(stderr, "SONAR: %s no es PCM\n", argv[1]);
				return 1;
			}
			can = le16(d + pos + 10);
			hz = le32(d + pos + 12);
			bits = le16(d + pos + 22);
		} else if (!memcmp(d + pos, "data", 4)) {
			datos = d + pos + 8;
			largo = tam;
		}
	}
	if (!datos || (can != 1 && can != 2) || (bits != 8 && bits != 16) || hz < 8000 || hz > 96000) {
		fprintf(stderr, "SONAR: %s: formato que no sé (%u canales, %u bits, %u Hz)\n", argv[1], can, bits, hz);
		return 1;
	}
	if (bits == 8) {
		/* (de 8 bits sin signo a 16 con signo) */
		short *s = malloc(largo * 2 + 2);

		if (!s)
			return 1;
		for (k = 0; k < (long)largo; k++)
			s[k] = (short)((datos[k] - 128) << 8);
		datos = (unsigned char *)s;
		largo *= 2;
	}
	largo -= largo % (can * 2);
	fd = open("/dev/dsp", O_WRONLY);
	if (fd < 0) {
		fprintf(stderr, "SONAR: sin sonido (/dev/dsp)\n");
		return 2;
	}
	x = AFMT_S16_LE;
	ioctl(fd, SNDCTL_DSP_SETFMT, &x);
	x = can;
	ioctl(fd, SNDCTL_DSP_CHANNELS, &x);
	x = hz;
	ioctl(fd, SNDCTL_DSP_SPEED, &x);
	if (vol < 0)
		vol = 0;
	if (vol > 100)
		vol = 100;
	x = vol | vol << 8;
	ioctl(fd, SNDCTL_DSP_SETPLAYVOL, &x);
	for (pos = 0; pos < largo; pos += f) {
		f = write(fd, datos + pos, largo - pos > 16384 ? 16384 : largo - pos);
		if (f <= 0)
			return 2;
	}
	ioctl(fd, SNDCTL_DSP_SYNC, 0);
	close(fd);
	return 0;
}
