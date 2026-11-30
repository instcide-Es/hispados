/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/musl/mexpulsa.c - Hispa-64, [h64-archivos]: la prueba
 * de las memorias USB enchufadas en marcha, expulsar (umount2) y la
 * etiqueta (FS_IOC_GETFSLABEL), con pruebas.sh enchufando y quitando
 * memorias por el monitor de QEMU (device_add y device_del) cuando lo pide:
 *
 *   MEXPULSA ETIQUETA1 ETIQUETA2
 *
 *  1. espera una memoria nueva en «/» (la de ETIQUETA1, FAT32): la lee, mira
 *     su etiqueta, escribe NUEVO.TXT; umount2 con un archivo abierto y con
 *     su raíz abierta (EBUSY), cerrado (0: ya no está en «/»), otra vez
 *     (EINVAL); umount2 de «/» (EINVAL) y de /tmp (EBUSY). «expulsada»;
 *  2. espera otra (ETIQUETA2): abre LEEME.TXT y pide que la quiten sin
 *     expulsar; al irse de «/», lo abierto da EIO y se cierra bien;
 *  3. espera la primera otra vez (en otro hueco): NUEVO.TXT sigue ahí; la
 *     expulsa.
 * Lo que pide a pruebas.sh, por la salida: «MEXPULSA: pida N» (N = 1, 2, 3:
 * enchufar), «MEXPULSA: quite» (device_del). */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include "comun.h"

#ifndef FS_IOC_GETFSLABEL
#define FS_IOC_GETFSLABEL 0x81009431
#endif

static char vistos[64][64];
static int n_vistos;

static void duerme_ms(int ms)
{
	struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };

	nanosleep(&t, NULL);
}

static int visto(const char *n)
{
	int i;

	for (i = 0; i < n_vistos; i++)
		if (!strcmp(vistos[i], n))
			return 1;
	return 0;
}

/* los de «/» que empiezan por «usb», apuntados; en d, uno que no estaba (1) */
static int nuevo_usb(char *d, int apunta)
{
	DIR *r = opendir("/");
	struct dirent *e;
	int hay = 0;

	if (!r)
		return 0;
	while ((e = readdir(r))) {
		if (strncmp(e->d_name, "usb", 3))
			continue;
		if (!visto(e->d_name)) {
			if (!hay) {
				snprintf(d, 72, "/%s", e->d_name);
				hay = 1;
			}
			if (apunta && n_vistos < 64)
				snprintf(vistos[n_vistos++], 64, "%s", e->d_name);
		}
	}
	closedir(r);
	return hay;
}

static int en_raiz(const char *ruta)
{
	DIR *r = opendir("/");
	struct dirent *e;
	int hay = 0;

	if (!r)
		return 0;
	while ((e = readdir(r)))
		if (!strcmp(e->d_name, ruta + 1))
			hay = 1;
	closedir(r);
	return hay;
}

static int espera_usb(char *d, int segundos)
{
	int i;

	for (i = 0; i < segundos * 10; i++) {
		if (nuevo_usb(d, 1))
			return 1;
		duerme_ms(100);
	}
	return 0;
}

static int lee_todo(const char *ruta, char *t, int cabe)
{
	int fd = open(ruta, O_RDONLY), n;

	if (fd < 0)
		return -1;
	n = read(fd, t, cabe - 1);
	close(fd);
	if (n >= 0)
		t[n] = 0;
	return n;
}

static int etiqueta(const char *ruta, char *e)
{
	int fd = open(ruta, O_RDONLY | O_DIRECTORY), r;

	if (fd < 0)
		return -1;
	memset(e, 0x55, 256);
	r = ioctl(fd, FS_IOC_GETFSLABEL, e);
	close(fd);
	return r;
}

int main(int argc, char **argv)
{
	char m1[80], m2[80], m3[80], r[200], t[300], e[256];
	const char *et1 = argc > 1 ? argv[1] : "USBFAT", *et2 = argc > 2 ? argv[2] : "USBEXFAT";
	const char *txt = "Escrito con la memoria enchufada en marcha: ñandú y pingüino.\n";
	struct stat sr, sm;
	struct statfs sf;
	int fd, fd2, n;

	printf("MEXPULSA: las memorias USB en marcha (%s)\n", cómo());
	/* (de paso, /dev/mixer: el volumen general; pruebas.sh pone una tarjeta HDA) */
	{
		int mx = open("/dev/mixer", O_RDWR), v = 0, w;

		if (mx < 0) {
			MIRA(errno == ENODEV, "/dev/mixer sin tarjeta: ENODEV");
			printf("  /dev/mixer: no hay tarjeta de sonido\n");
		} else {
			MIRA(ioctl(mx, 0x80044D00, &v) == 0 && v == (100 | 100 << 8), "/dev/mixer: el volumen general, al 100 %");
			w = 50 | 80 << 8;
			MIRA(ioctl(mx, 0xC0044D00, &w) == 0 && w == (50 | 80 << 8), "/dev/mixer: ponerlo a 50 y 80");
			MIRA(ioctl(mx, 0x80044D00, &v) == 0 && v == (50 | 80 << 8), "/dev/mixer: leerlo");
			w = 150 | 0 << 8;
			MIRA(ioctl(mx, 0xC0044D00, &w) == 0 && w == 100, "/dev/mixer: 150 se queda en 100");
			MIRA(ioctl(mx, 0x80044DFE, &v) == 0 && v == 1, "/dev/mixer: DEVMASK, solo el volumen");
			MIRA(ioctl(mx, 0x12345678, &v) < 0 && errno == EINVAL, "/dev/mixer: lo que no es, EINVAL");
			w = 100 | 100 << 8;
			ioctl(mx, 0xC0044D00, &w);
			close(mx);
			printf("  /dev/mixer: el volumen general, bien\n");
		}
	}
	nuevo_usb(m1, 1);	/* (las de antes, apuntadas: no cuentan) */
	/* ---- 1 ---- */
	printf("MEXPULSA: pida 1\n");
	fflush(stdout);
	if (!espera_usb(m1, 60)) {
		printf("  MAL: no aparece ninguna memoria en «/» en 60 s\n");
		return 1;
	}
	printf("MEXPULSA: ha aparecido %s\n", m1);
	MIRA(stat("/", &sr) == 0 && stat(m1, &sm) == 0 && sr.st_dev != sm.st_dev, "la memoria, otro st_dev que «/»");
	MIRA(statfs(m1, &sf) == 0 && sf.f_type == 0x4D44 && !(sf.f_flags & 1), "statfs: FAT, de escribir (la de en marcha)");
	snprintf(r, sizeof r, "%s/LEEME.TXT", m1);
	MIRA(lee_todo(r, t, sizeof t) > 0 && strstr(t, "Hola desde el anfitri"), "LEEME.TXT de la memoria");
	MIRA(etiqueta(m1, e) == 0 && !strcmp(e, et1), "FS_IOC_GETFSLABEL: la etiqueta");
	printf("  la etiqueta: «%s»\n", e);
	snprintf(r, sizeof r, "%s/LEEME.TXT", m1);
	fd = open(r, O_RDONLY);
	MIRA(fd >= 0 && ioctl(fd, FS_IOC_GETFSLABEL, e) == 0 && !strcmp(e, et1), "FS_IOC_GETFSLABEL de un archivo del volumen");
	if (fd >= 0)
		close(fd);
	fd = open("/MEXPULSA", O_RDONLY);
	MIRA(fd >= 0 && ioctl(fd, FS_IOC_GETFSLABEL, e) < 0 && errno == ENOTTY, "FS_IOC_GETFSLABEL de la unidad en memoria: ENOTTY");
	if (fd >= 0)
		close(fd);
	snprintf(r, sizeof r, "%s/NUEVO.TXT", m1);
	fd = open(r, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	MIRA(fd >= 0 && write(fd, txt, strlen(txt)) == (ssize_t)strlen(txt), "escribir NUEVO.TXT");
	MIRA(umount2(m1, 0) < 0 && errno == EBUSY, "umount2 con un archivo abierto: EBUSY");
	if (fd >= 0)
		close(fd);
	fd2 = open(m1, O_RDONLY | O_DIRECTORY);
	MIRA(fd2 >= 0 && umount2(m1, 0) < 0 && errno == EBUSY, "umount2 con la raíz abierta: EBUSY");
	if (fd2 >= 0)
		close(fd2);
	MIRA(umount2("/", 0) < 0 && errno == EINVAL, "umount2 de «/»: EINVAL");
	MIRA(umount2("/tmp", 0) < 0 && errno == EBUSY, "umount2 de /tmp: EBUSY");
	snprintf(r, sizeof r, "%s/LEEME.TXT", m1);
	MIRA(umount2(r, 0) < 0 && errno == EINVAL, "umount2 de un archivo de dentro: EINVAL");
	MIRA(umount2(m1, 0x100) < 0 && errno == EINVAL, "umount2 con marcas que no son: EINVAL");
	sync();
	MIRA(umount2(m1, 0) == 0, "umount2 de la memoria: expulsada");
	MIRA(!en_raiz(m1), "ya no está en «/»");
	MIRA(stat(m1, &sm) < 0 && errno == ENOENT, "stat de lo expulsado: ENOENT");
	MIRA(umount2(m1, 0) < 0 && errno == EINVAL, "umount2 otra vez: EINVAL");
	printf("MEXPULSA: expulsada; quite\n");
	fflush(stdout);
	/* ---- 2 ---- */
	duerme_ms(1500);
	printf("MEXPULSA: pida 2\n");
	fflush(stdout);
	if (!espera_usb(m2, 60)) {
		printf("  MAL: no aparece la segunda memoria en «/» en 60 s\n");
		return acaba("MEXPULSA");
	}
	printf("MEXPULSA: ha aparecido %s\n", m2);
	MIRA(statfs(m2, &sf) == 0 && sf.f_type == 0x2011BAB0, "statfs: exFAT");
	MIRA(etiqueta(m2, e) == 0 && !strcmp(e, et2), "FS_IOC_GETFSLABEL de la exFAT");
	snprintf(r, sizeof r, "%s/LEEME.TXT", m2);
	fd = open(r, O_RDONLY);
	MIRA(fd >= 0 && read(fd, t, 4) == 4, "abrir y leer algo de LEEME.TXT");
	printf("MEXPULSA: abierto; quite\n");
	fflush(stdout);
	for (n = 0; n < 300 && en_raiz(m2); n++)
		duerme_ms(100);
	MIRA(!en_raiz(m2), "quitada sin expulsar: ya no está en «/»");
	MIRA(lseek(fd, 0, SEEK_SET) == 0, "lseek de lo abierto");
	{
		/* (lo que estuviera en la caché ya no está: lo que se lea, EIO) */
		char b[4096];
		ssize_t k = read(fd, b, sizeof b);

		MIRA(k < 0 && errno == EIO, "leer lo abierto de la quitada: EIO");
		printf("  leer lo abierto: %zd (%s)\n", k, k < 0 ? strerror(errno) : "");
	}
	MIRA(close(fd) == 0, "cerrarlo");
	MIRA(stat(r, &sm) < 0 && errno == ENOENT, "stat de la quitada: ENOENT");
	printf("MEXPULSA: quitada sin expulsar\n");
	fflush(stdout);
	/* ---- 3 ---- */
	duerme_ms(500);
	printf("MEXPULSA: pida 3\n");
	fflush(stdout);
	if (!espera_usb(m3, 60)) {
		printf("  MAL: no aparece la tercera memoria en «/» en 60 s\n");
		return acaba("MEXPULSA");
	}
	printf("MEXPULSA: ha aparecido %s\n", m3);
	snprintf(r, sizeof r, "%s/NUEVO.TXT", m3);
	MIRA(lee_todo(r, t, sizeof t) == (int)strlen(txt) && !strcmp(t, txt), "NUEVO.TXT, escrito antes de expulsar, sigue ahí");
	MIRA(etiqueta(m3, e) == 0 && !strcmp(e, et1), "la etiqueta, otra vez");
	MIRA(umount2(m3, 0) == 0, "expulsarla otra vez");
	MIRA(!en_raiz(m3), "y ya no está en «/»");
	printf("MEXPULSA: expulsada; quite\n");
	fflush(stdout);
	return acaba("MEXPULSA");
}
