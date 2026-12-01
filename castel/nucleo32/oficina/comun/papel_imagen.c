/* papel_imagen.c - Hispa-64: el portapapeles de las imágenes (papel_imagen.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "papel_imagen.h"

#define MAGIA 0x31495048u	/* «HPI1» */
#define LADO_MAX 16384

int papel_imagen_pon(const u32 *px, int an, int al)
{
	size_t l;
	u32 *m;
	int fd;
	long long t = (long long)time(NULL);

	if (an < 1 || al < 1 || an > LADO_MAX || al > LADO_MAX)
		return -1;
	l = 24 + (size_t)an * (size_t)al * 4;
	/* (otra nueva cada vez: quien esté leyendo la de antes no la ve cambiar) */
	shm_unlink(PAPEL_IMAGEN);
	fd = shm_open(PAPEL_IMAGEN, O_CREAT | O_RDWR, 0644);
	if (fd < 0)
		return -1;
	if (ftruncate(fd, (off_t)l)) {
		close(fd);
		return -1;
	}
	m = mmap(0, l, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (m == MAP_FAILED)
		return -1;
	m[1] = (u32)an;
	m[2] = (u32)al;
	memcpy(m + 3, &t, 8);
	m[5] = 0;
	memcpy(m + 6, px, (size_t)an * (size_t)al * 4);
	__sync_synchronize();
	m[0] = MAGIA;
	munmap(m, l);
	return 0;
}

u32 *papel_imagen_toma(int *an, int *al, long long *cuando)
{
	struct stat st;
	u32 *m, *d = NULL;
	int fd = shm_open(PAPEL_IMAGEN, O_RDONLY, 0);

	if (fd < 0)
		return NULL;
	if (fstat(fd, &st) || st.st_size < 24) {
		close(fd);
		return NULL;
	}
	m = mmap(0, (size_t)st.st_size, PROT_READ, MAP_SHARED, fd, 0);
	close(fd);
	if (m == MAP_FAILED)
		return NULL;
	if (m[0] == MAGIA && m[1] >= 1 && m[2] >= 1 && m[1] <= LADO_MAX && m[2] <= LADO_MAX &&
	    24 + (size_t)m[1] * m[2] * 4 <= (size_t)st.st_size) {
		size_t n = (size_t)m[1] * m[2];

		d = malloc(n * 4);
		if (d) {
			memcpy(d, m + 6, n * 4);
			*an = (int)m[1];
			*al = (int)m[2];
			if (cuando)
				memcpy(cuando, m + 3, 8);
		}
	}
	munmap(m, (size_t)st.st_size);
	return d;
}
