/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mmezcla.c - Hispa-64, la mezcla del sonido
 * (docs/64/HISPA-64.md, sección 28): varios /dev/dsp abiertos a la vez,
 * cada uno con su formato y su volumen, sumados con saturación en el núcleo
 * (Hda64). Lo que suena lo graba QEMU (-audiodev wav) y pruebas.sh lo mira
 * (oyemezcla.py):
 *   1. dos programas y un sonido del sistema a la vez: este, un la (440 Hz)
 *      de 2 s a 48 kHz en estéreo; un hijo (otro proceso, otro /dev/dsp),
 *      desde los 0,5 s, 1 s de 1000 Hz a 22.050 Hz en mono con el volumen al
 *      80 %; y desde los 0,7 s, SONAR con AVISO.WAV (880 y 698 Hz, 22.050
 *      Hz, mono), el sonido de aviso del sistema;
 *   2. la saturación: dos voces con una onda cuadrada de 25.000 (5 Hz) a la
 *      vez: donde coinciden, 32.767 (y -32.768), nunca la vuelta (-15.536).
 * Y lo de OSS: los 8 a la vez (el noveno, EBUSY), SETPLAYVOL y GETPLAYVOL,
 * SPEED de 22.050, y que GETODELAY y GETOPTR digan lo que sale de verdad
 * por la tarjeta: lo tocado más lo pendiente es lo escrito, y en 150 ms sin
 * escribir lo pendiente baja lo que suenan 150 ms (±20 %). Estático. */
#include "comun.h"
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <time.h>
#include <spawn.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
/* (lo de <linux/soundcard.h> que hace falta) */
#define AFMT_S16_LE 0x10
#define SNDCTL_DSP_SYNC 0x5001
#define SNDCTL_DSP_SPEED 0xC0045002
#define SNDCTL_DSP_SETFMT 0xC0045005
#define SNDCTL_DSP_CHANNELS 0xC0045006
#define SNDCTL_DSP_GETODELAY 0x80045017
#define SNDCTL_DSP_GETOPTR 0x800C5012
#define SNDCTL_DSP_SETPLAYVOL 0xC0045018
#define SNDCTL_DSP_GETPLAYVOL 0x80045018
typedef struct { int bytes, blocks, ptr; } count_info;
extern char **environ;

static short b[2 * 4800];
static long escritos;

static long ms_ahora(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int abre(int hz, int can)
{
	int fd = open("/dev/dsp", O_WRONLY), x;

	if (fd < 0)
		return -1;
	x = AFMT_S16_LE;
	ioctl(fd, SNDCTL_DSP_SETFMT, &x);
	x = can;
	ioctl(fd, SNDCTL_DSP_CHANNELS, &x);
	x = hz;
	ioctl(fd, SNDCTL_DSP_SPEED, &x);
	return fd;
}

/* «ms» de un tono de «hz» (seno de amplitud «amp»; con cuadrada, una onda
 * cuadrada) a «fs» muestras por segundo con «can» canales */
static int toca(int fd, double hz, int fs, int can, int ms, int amp, int cuadrada)
{
	long n = (long)fs * ms / 1000, i = 0, k, j;
	double fase = 0, paso = 2 * M_PI * hz / fs;

	while (i < n) {
		k = n - i > 4800 ? 4800 : n - i;
		for (j = 0; j < k; j++) {
			double s = sin(fase);
			short v = cuadrada ? (short)(s >= 0 ? amp : -amp) : (short)(amp * s);

			fase += paso;
			if (can == 2) {
				b[2 * j] = v;
				b[2 * j + 1] = v;
			} else
				b[j] = v;
		}
		if (write(fd, b, k * can * 2) != k * can * 2)
			return 0;
		escritos += k * can * 2;
		i += k;
	}
	return 1;
}

/* el hijo: espera «antes» ms y toca */
static pid_t hijo(int antes, double hz, int fs, int can, int ms, int amp, int cuadrada, int vol, int listo)
{
	pid_t p = fork();

	if (p == 0) {
		int fd = abre(fs, can), x = vol | vol << 8, r = 1;
		char c = 1;

		if (fd < 0)
			_exit(3);
		if (vol != 100 && (ioctl(fd, SNDCTL_DSP_SETPLAYVOL, &x) != 0 || x != (vol | vol << 8)))
			r = 0;
		if (listo >= 0) {
			/* (las dos voces de la cuadrada, a la vez: avisa y empieza) */
			if (write(listo, &c, 1) != 1)
				r = 0;
		}
		if (antes)
			usleep(antes * 1000);
		if (!toca(fd, hz, fs, can, ms, amp, cuadrada))
			r = 0;
		close(fd);
		_exit(r ? 0 : 2);
	}
	return p;
}

int main(void)
{
	int fd, fds[9], i, x, n, est, tub[2];
	long t0, w0, d1, d2, esperado;
	count_info ci;
	pid_t h, son = 0;
	char c;

	printf("MMEZCLA: varios /dev/dsp a la vez (la mezcla del núcleo); %s\n", cómo());
	fd = open("/dev/dsp", O_WRONLY);
	if (fd < 0) {
		MIRA(errno == ENXIO, "sin tarjeta de sonido, /dev/dsp da ENXIO");
		printf("  /dev/dsp: sin tarjeta de sonido (ENXIO)\n");
		return acaba("MMEZCLA");
	}
	/* 8 a la vez; el noveno, EBUSY */
	fds[0] = fd;
	for (n = 1; n < 9; n++) {
		fds[n] = open("/dev/dsp", O_WRONLY);
		if (fds[n] < 0)
			break;
	}
	MIRA(n == 8 && errno == EBUSY, "8 /dev/dsp a la vez; el noveno, EBUSY");
	for (i = 1; i < n; i++)
		close(fds[i]);
	x = 70 | 60 << 8;
	MIRA(ioctl(fd, SNDCTL_DSP_SETPLAYVOL, &x) == 0 && x == (70 | 60 << 8), "SNDCTL_DSP_SETPLAYVOL: 70 y 60");
	x = 0;
	MIRA(ioctl(fd, SNDCTL_DSP_GETPLAYVOL, &x) == 0 && x == (70 | 60 << 8), "SNDCTL_DSP_GETPLAYVOL: 70 y 60");
	x = 100 | 100 << 8;
	ioctl(fd, SNDCTL_DSP_SETPLAYVOL, &x);
	x = 22050;
	MIRA(ioctl(fd, SNDCTL_DSP_SPEED, &x) == 0 && x == 22050, "SNDCTL_DSP_SPEED: 22050 (la mezcla la pasa a 48 kHz)");
	close(fd);

	/* 1. dos programas y el sonido del sistema a la vez (tras 0,6 s de
	 * silencio: lo de antes, MSONIDO, es otra ráfaga) */
	usleep(600000);
	fd = abre(48000, 2);
	MIRA(fd >= 0, "abierto: 48 kHz, estéreo");
	h = hijo(500, 1000, 22050, 1, 1000, 9000, 0, 80, -1);
	MIRA(h > 0, "el hijo (otro proceso, otro /dev/dsp): 1000 Hz a 22.050 Hz, mono, al 80 %");
	t0 = ms_ahora();
	escritos = 0;
	MIRA(toca(fd, 440, 48000, 2, 700, 9000, 0), "440 Hz, los primeros 0,7 s");
	if (access("/SONAR", X_OK) == 0 && access("/AVISO.WAV", R_OK) == 0) {
		char *argv[] = { "SONAR", "/AVISO.WAV", 0 };

		MIRA(posix_spawn(&son, "/SONAR", 0, 0, argv, environ) == 0, "SONAR /AVISO.WAV (el sonido de aviso del sistema), a la vez");
	} else
		printf("  (sin SONAR o sin AVISO.WAV: sin el sonido del sistema)\n");
	MIRA(toca(fd, 440, 48000, 2, 1300, 9000, 0), "440 Hz, hasta los 2 s, con el hijo y SONAR sonando");
	/* GETODELAY y GETOPTR: lo de la tarjeta */
	d1 = -1;
	ci.bytes = -1;
	MIRA(ioctl(fd, SNDCTL_DSP_GETODELAY, &x) == 0 && ioctl(fd, SNDCTL_DSP_GETOPTR, &ci) == 0, "GETODELAY y GETOPTR");
	d1 = x;
	w0 = ms_ahora();
	MIRA(d1 > 9600 && d1 < 65536, "GETODELAY: lo que queda en el anillo (más de 50 ms)");
	MIRA(labs((long)ci.bytes + d1 - escritos) <= 4096, "GETOPTR + GETODELAY = lo escrito (lo que avance la tarjeta entre las dos)");
	usleep(150000);
	MIRA(ioctl(fd, SNDCTL_DSP_GETODELAY, &x) == 0, "GETODELAY otra vez");
	d2 = x;
	esperado = (ms_ahora() - w0) * 192;     /* 48 kHz, estéreo, 16 bits: 192 octetos por ms */
	printf("  GETODELAY: %ld y, %ld ms después, %ld (baja %ld; en ese tiempo suenan %ld)\n", d1, ms_ahora() - w0, d2, d1 - d2, esperado);
	if (d2 > 0)
		MIRA(d1 - d2 > esperado * 8 / 10 && d1 - d2 < esperado * 12 / 10, "GETODELAY baja lo que suena (la posición de la tarjeta, ±20 %)");
	else
		MIRA(0, "GETODELAY: se ha vaciado antes de tiempo");
	MIRA(ioctl(fd, SNDCTL_DSP_SYNC, 0) == 0, "SYNC");
	MIRA(ms_ahora() - t0 >= 1900, "SYNC: vuelve cuando han sonado los 2 s");
	x = -1;
	MIRA(ioctl(fd, SNDCTL_DSP_GETODELAY, &x) == 0 && x == 0, "GETODELAY: 0 después de SYNC");
	MIRA(waitpid(h, &est, 0) == h && WIFEXITED(est) && WEXITSTATUS(est) == 0, "el hijo ha tocado lo suyo");
	if (son > 0)
		MIRA(waitpid(son, &est, 0) == son && WIFEXITED(est) && WEXITSTATUS(est) == 0, "SONAR ha tocado AVISO.WAV");
	close(fd);
	usleep(600000);

	/* 2. la saturación: dos cuadradas de 25.000 a la vez */
	MIRA(pipe(tub) == 0, "pipe");
	fd = abre(48000, 2);
	h = hijo(0, 5, 48000, 2, 400, 25000, 1, 100, tub[1]);
	MIRA(read(tub[0], &c, 1) == 1, "el hijo, listo");
	MIRA(toca(fd, 5, 48000, 2, 400, 25000, 1), "la cuadrada de 25.000, con la del hijo");
	MIRA(ioctl(fd, SNDCTL_DSP_SYNC, 0) == 0, "SYNC");
	MIRA(waitpid(h, &est, 0) == h && WIFEXITED(est) && WEXITSTATUS(est) == 0, "el hijo ha tocado la suya");
	close(fd);
	close(tub[0]);
	close(tub[1]);
	printf("  /dev/dsp: 440 Hz (2 s), 1000 Hz (1 s, al 80 %%) y AVISO.WAV a la vez; dos cuadradas de 25.000 a la vez\n");
	return acaba("MMEZCLA");
}
