/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/captura/captura.c - Hispa-64: CAPTURA, lo que guarda
 * la captura de pantalla (docs/64/HISPA-64.md, «La captura de pantalla»).
 * VENTANAS (ventanas/captura_v.c) deja lo capturado en una memoria
 * compartida y lo arranca como el usuario que ha entrado:
 *   CAPTURA NOMBRE        (hispa-captura-N: «HCA1», ancho, alto y los puntos)
 * y CAPTURA
 *  - hace el PNG (miniz) y lo guarda en $HOME/Imágenes (la crea si no
 *    está; sin casa, /casa/Imágenes) como «Captura de pantalla
 *    AAAA-MM-DD a las HH.MM.SS.png» (sin pisar ninguna: «(2)»...);
 *  - lo pone en el portapapeles de las imágenes (oficina/comun/papel_imagen.c);
 *  - y avisa con una notificación (oficina/comun/avisa.c): el nombre, lo
 *    que mide y que está en el portapapeles.
 * También: CAPTURA --archivo IMAGEN.PPM (lo mismo con un PPM: las pruebas).
 * Lo que hace lo dice por la salida («captura: guardada ...»). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "so.h"
#include "miniz_cfg.h"
#include "avisa.h"
#include "papel_imagen.h"

#define MAGIA_CAPTURA 0x31414348u

static void dice(const char *f, const char *a, const char *b)
{
	printf("captura: ");
	printf(f, a, b);
	printf("\n");
	fflush(stdout);
}

/* lo de VENTANAS: los puntos (de malloc) */
static u32 *de_memoria(const char *nombre, int *an, int *al)
{
	char n[80];
	struct stat st;
	u32 *m, *d = NULL;
	int fd;

	snprintf(n, sizeof n, "/%s", nombre);
	fd = shm_open(n, O_RDONLY, 0);
	if (fd < 0 || fstat(fd, &st) || st.st_size < 16) {
		if (fd >= 0)
			close(fd);
		return NULL;
	}
	m = mmap(0, (size_t)st.st_size, PROT_READ, MAP_SHARED, fd, 0);
	close(fd);
	if (m == MAP_FAILED)
		return NULL;
	if (m[0] == MAGIA_CAPTURA && m[1] && m[2] && m[1] <= 16384 && m[2] <= 16384 && 16 + (size_t)m[1] * m[2] * 4 <= (size_t)st.st_size) {
		d = malloc((size_t)m[1] * m[2] * 4);
		if (d) {
			memcpy(d, m + 4, (size_t)m[1] * m[2] * 4);
			*an = (int)m[1];
			*al = (int)m[2];
		}
	}
	munmap(m, (size_t)st.st_size);
	shm_unlink(n);		/* (ya está leída; si no se puede, la suelta VENTANAS) */
	return d;
}

/* un PPM (P6, 255) */
static u32 *de_ppm(const char *ruta, int *an, int *al)
{
	FILE *f = fopen(ruta, "rb");
	int w, h, mx, i;
	u32 *d;

	if (!f || fscanf(f, "P6 %d %d %d", &w, &h, &mx) != 3 || mx != 255 || w < 1 || h < 1 || w > 16384 || h > 16384) {
		if (f)
			fclose(f);
		return NULL;
	}
	fgetc(f);
	d = malloc((size_t)w * h * 4);
	for (i = 0; d && i < w * h; i++) {
		int r = fgetc(f), g = fgetc(f), b = fgetc(f);

		d[i] = (u32)(r & 255) << 16 | (u32)(g & 255) << 8 | (u32)(b & 255);
	}
	fclose(f);
	*an = w;
	*al = h;
	return d;
}

static void hazla(const char *r)
{
	char t[600];
	size_t i;

	snprintf(t, sizeof t, "%s", r);
	for (i = 1; t[i]; i++)
		if (t[i] == '/') {
			t[i] = 0;
			mkdir(t, 0755);
			t[i] = '/';
		}
	mkdir(t, 0755);
}

int main(int argc, char **argv)
{
	int an = 0, al = 0, i, k;
	u32 *px;
	u8 *rgb;
	void *png;
	size_t largo = 0;
	char carpeta[400], ruta[800], nombre[200], texto[600], medida[40];
	const char *casa = getenv("HOME");
	time_t s = time(NULL);
	struct tm t;
	FILE *f;

	if (argc == 3 && !strcmp(argv[1], "--archivo"))
		px = de_ppm(argv[2], &an, &al);
	else if (argc == 2)
		px = de_memoria(argv[1], &an, &al);
	else {
		fprintf(stderr, "uso: CAPTURA NOMBRE  (lo arranca VENTANAS con Impr Pant)\n       CAPTURA --archivo IMAGEN.PPM\n");
		return 2;
	}
	if (!px) {
		dice("no hay nada que guardar (%s%s)", argc == 2 ? argv[1] : argv[2], "");
		avisa("Captura de pantalla", AV_ERROR, "No se ha podido hacer la captura", "No ha llegado la imagen.");
		return 1;
	}
	/* de 0x00RRGGBB a RGB, y el PNG */
	rgb = malloc((size_t)an * al * 3);
	if (!rgb)
		return 1;
	for (i = 0, k = 0; i < an * al; i++) {
		rgb[k++] = (u8)(px[i] >> 16);
		rgb[k++] = (u8)(px[i] >> 8);
		rgb[k++] = (u8)px[i];
	}
	png = tdefl_write_image_to_png_file_in_memory_ex(rgb, an, al, 3, &largo, 6, MZ_FALSE);
	free(rgb);
	if (!png) {
		dice("no se puede hacer el PNG%s%s", "", "");
		return 1;
	}
	/* dónde: $HOME/Imágenes */
	if (!casa || casa[0] != '/' || !strcmp(casa, "/"))
		casa = "/casa";
	snprintf(carpeta, sizeof carpeta, "%s/Imágenes", casa);
	hazla(carpeta);
	localtime_r(&s, &t);
	snprintf(nombre, sizeof nombre, "Captura de pantalla %04d-%02d-%02d a las %02d.%02d.%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
		 t.tm_hour, t.tm_min, t.tm_sec);
	snprintf(ruta, sizeof ruta, "%s/%s.png", carpeta, nombre);
	for (i = 2; access(ruta, F_OK) == 0 && i < 100; i++)
		snprintf(ruta, sizeof ruta, "%s/%s (%d).png", carpeta, nombre, i);
	f = fopen(ruta, "wb");
	if (!f || fwrite(png, 1, largo, f) != largo || fclose(f)) {
		dice("no se puede guardar %s (%s)", ruta, strerror(errno));
		snprintf(texto, sizeof texto, "No se puede escribir en %s.", carpeta);
		avisa("Captura de pantalla", AV_ERROR, "No se ha podido guardar la captura", texto);
		return 1;
	}
	mz_free(png);
	/* el portapapeles de las imágenes */
	k = papel_imagen_pon(px, an, al) == 0;
	snprintf(medida, sizeof medida, "%d × %d", an, al);
	printf("captura: guardada %s (%dx%d, %zu octetos)%s\n", ruta, an, al, largo, k ? "; en el portapapeles" : "");
	fflush(stdout);
	snprintf(texto, sizeof texto, "En Imágenes: «%s». %s%s", strrchr(ruta, '/') + 1, medida, k ? "; copiada al portapapeles." : ".");
	if (avisa("Captura de pantalla", AV_CAPTURA, "Captura guardada", texto))
		printf("captura: (sin VENTANAS no hay aviso)\n");
	free(px);
	return 0;
}
