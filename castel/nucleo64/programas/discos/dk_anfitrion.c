/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/discos/dk_anfitrion.c - Hispa-64, h64-discos: lo de dk.h
 * en Linux, sobre imágenes de disco (las pruebas y las capturas):
 *
 *   HDISCOS="usb0=/ruta/memoria.img,usb;sata0=/ruta/disco.img,sata,sistema;..."
 *
 * (la clase: nvme, sata o usb; «sistema»: el del arranque, que no se deja
 * tomar; «abierto»: con archivos abiertos). HDISCOS_VER_<parte>=carpeta: lo
 * que se enseña de lo que hay dentro. Las reglas, las del núcleo (Partes64):
 * lo de las particiones de antes, protegido salvo la que se permite. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "dk.h"

#define MAXD 8
static struct {
	char nombre[16], ruta[400];
	int clase, sistema, abierto;
	uint64_t sectores;
} D[MAXD];
static int nd = -1;
int dk_negadas;

static int tomado = -1;
static int nprot;
static uint64_t pini[64], pfin[64];
static int pok[64];

static void carga(void)
{
	char t[2000], *s, *e;
	const char *h = getenv("HDISCOS");

	if (nd >= 0)
		return;
	nd = 0;
	if (!h)
		return;
	snprintf(t, sizeof t, "%s", h);
	for (s = strtok_r(t, ";", &e); s && nd < MAXD; s = strtok_r(NULL, ";", &e)) {
		char *ig = strchr(s, '='), *c, *k;
		struct stat st;

		if (!ig)
			continue;
		*ig = 0;
		snprintf(D[nd].nombre, sizeof D[nd].nombre, "%s", s);
		c = ig + 1;
		k = strchr(c, ',');
		if (k)
			*k++ = 0;
		snprintf(D[nd].ruta, sizeof D[nd].ruta, "%s", c);
		D[nd].clase = DK_CLASE_SATA;
		while (k && *k) {
			char *sig = strchr(k, ',');

			if (sig)
				*sig++ = 0;
			if (!strcmp(k, "usb"))
				D[nd].clase = DK_CLASE_USB;
			else if (!strcmp(k, "nvme"))
				D[nd].clase = DK_CLASE_NVME;
			else if (!strcmp(k, "virtio"))
				D[nd].clase = DK_CLASE_VIRTIO;
			else if (!strcmp(k, "sistema"))
				D[nd].sistema = 1;
			else if (!strcmp(k, "abierto"))
				D[nd].abierto = 1;
			k = sig;
		}
		if (stat(D[nd].ruta, &st))
			continue;
		D[nd].sectores = (uint64_t)st.st_size / 512;
		nd++;
	}
}

static int busca(const char *n)
{
	int i;

	carga();
	for (i = 0; i < nd; i++)
		if (!strcmp(D[i].nombre, n))
			return i;
	return -1;
}

static int lee_img(int i, uint64_t lba, uint32_t n, void *d)
{
	int f = open(D[i].ruta, O_RDONLY);
	ssize_t r;

	if (f < 0)
		return -1;
	r = pread(f, d, (size_t)n * 512, (off_t)(lba * 512));
	close(f);
	if (r != (ssize_t)n * 512) {
		errno = EIO;
		return -1;
	}
	return 0;
}

static int lee(const char *disco, uint64_t lba, uint32_t n, void *d)
{
	int i = busca(disco);

	if (i < 0) {
		errno = ENOENT;
		return -1;
	}
	if (lba + n > D[i].sectores) {
		errno = EINVAL;
		return -1;
	}
	return lee_img(i, lba, n, d);
}

static int se_deja(uint64_t lba, uint64_t n)
{
	int i;

	if (tomado < 0 || lba + n > D[tomado].sectores)
		return 0;
	for (i = 0; i < nprot; i++)
		if (!pok[i] && lba < pfin[i] && lba + n > pini[i])
			return 0;
	return 1;
}

static int escribe_img(uint64_t lba, uint64_t n, const void *d)
{
	int f;
	uint64_t k;
	static const uint8_t cero[512];

	if (!se_deja(lba, n)) {
		fprintf(stderr, "discos (anfitrión): ¡se quería escribir en lo de una partición de antes (sectores %llu a %llu)! No se deja.\n",
			(unsigned long long)lba, (unsigned long long)(lba + n - 1));
		dk_negadas++;
		errno = EPERM;
		return -1;
	}
	f = open(D[tomado].ruta, O_WRONLY);
	if (f < 0)
		return -1;
	for (k = 0; k < n; k++)
		if (pwrite(f, d ? (const uint8_t *)d + k * 512 : cero, 512, (off_t)((lba + k) * 512)) != 512) {
			close(f);
			errno = EIO;
			return -1;
		}
	close(f);
	return 0;
}

static int escribe(uint64_t lba, uint32_t n, const void *d)
{
	return escribe_img(lba, n, d);
}

static int ceros(uint64_t lba, uint64_t n)
{
	return escribe_img(lba, n, NULL);
}

const h_es dk_es = { lee, escribe, ceros };

static uint32_t l32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t l16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* lo que hay en el volumen que empieza en «ini» (el sector de arranque) */
static void mira_fs(int i, uint64_t ini, uint64_t n, dk_ficha *f)
{
	uint8_t s[512];
	int k;

	if (lee_img(i, ini, 1, s) || s[510] != 0x55 || s[511] != 0xAA)
		return;
	f->libres = 0xFFFFFFFF;
	if (!memcmp(s + 82, "FAT32   ", 8)) {
		uint8_t fi[512];

		strcpy(f->fs, "FAT32");
		memcpy(f->etiqueta, s + 71, 11);
		f->oct_cum = (uint64_t)l16(s + 11) * s[13];
		f->cumulos = (l32(s + 32) - l16(s + 14) - (uint64_t)s[16] * l32(s + 36)) / (s[13] ? s[13] : 1);
		if (!lee_img(i, ini + l16(s + 48), 1, fi) && l32(fi) == 0x41615252 && l32(fi + 488) != 0xFFFFFFFF)
			f->libres = l32(fi + 488);
	} else if (!memcmp(s + 54, "FAT16   ", 8) || !memcmp(s + 54, "FAT12   ", 8)) {
		memcpy(f->fs, s + 54, 5);
		memcpy(f->etiqueta, s + 43, 11);
		f->oct_cum = (uint64_t)l16(s + 11) * s[13];
	} else if (!memcmp(s + 3, "EXFAT   ", 8)) {
		uint64_t heap = l32(s + 88), cs = 1ull << s[109], raiz = l32(s + 96);
		uint8_t r[4096];

		strcpy(f->fs, "exFAT");
		f->oct_cum = 512 * cs;
		f->cumulos = l32(s + 92);
		if (cs * 512 <= sizeof r && !lee_img(i, ini + heap + (raiz - 2) * cs, (uint32_t)cs, r)) {
			for (k = 0; k < (int)(cs * 512) / 32; k++)
				if (r[k * 32] == 0x83) {
					int j, q = 0, m = r[k * 32 + 1];

					for (j = 0; j < m && j < 11; j++) {
						uint32_t c = l16(r + k * 32 + 2 + j * 2);

						if (c < 0x80)
							f->etiqueta[q++] = (char)c;
						else if (c < 0x800 && q < 13)
							f->etiqueta[q++] = (char)(0xC0 | c >> 6), f->etiqueta[q++] = (char)(0x80 | (c & 63));
					}
					break;
				}
		}
		f->libres = f->cumulos - f->cumulos * s[112] / 100;
	} else if (!memcmp(s + 3, "NTFS    ", 8)) {
		strcpy(f->fs, "NTFS");
	}
	for (k = 10; k >= 0 && (f->etiqueta[k] == ' ' || f->etiqueta[k] == 0); k--)
		f->etiqueta[k] = 0;
	if (!strcmp(f->etiqueta, "NO NAME"))
		f->etiqueta[0] = 0;
	(void)n;
}

int dk_info(dk_ficha *f, int cabe)
{
	int i, j, n = 0;
	const h_es *antes = disco_es;

	carga();
	disco_es = &dk_es;
	for (i = 0; i < nd && n < cabe; i++) {
		h_tabla *t = malloc(sizeof *t);
		dk_ficha *x = &f[n];
		int fd = n;

		if (!t)
			break;
		memset(x, 0, sizeof *x);
		snprintf(x->nombre, sizeof x->nombre, "%s", D[i].nombre);
		snprintf(x->modelo, sizeof x->modelo, "Imagen %s", strrchr(D[i].ruta, '/') ? strrchr(D[i].ruta, '/') + 1 : D[i].ruta);
		x->sectores = D[i].sectores;
		x->sector = 512;
		x->clase = (uint32_t)D[i].clase;
		x->padre = (uint32_t)fd;
		x->marcas = (D[i].sistema ? DM_ARRANQUE : 0) | (D[i].abierto ? DM_OCUPADO : 0) | (tomado == i ? DM_ABIERTO : 0);
		x->escribible = 1;
		if (lee_tabla(D[i].nombre, D[i].sectores, 512, t)) {
			free(t);
			n++;
			continue;
		}
		x->tabla = (uint32_t)t->tabla;
		n++;
		if (t->tabla == 0 && t->n == 1) {
			x->tabla = 3;
			snprintf(x->ruta, sizeof x->ruta, "/%s", D[i].nombre);
			mira_fs(i, 0, D[i].sectores, x);
		}
		for (j = 0; t->tabla && j < t->n && n < cabe; j++) {
			h_parte *p = &t->p[j];
			dk_ficha *y = &f[n++];

			memset(y, 0, sizeof *y);
			snprintf(y->nombre, sizeof y->nombre, "%sp%d", D[i].nombre, p->num);
			snprintf(y->modelo, sizeof y->modelo, "%s", p->que);
			y->sectores = p->n;
			y->base = p->ini;
			y->sector = 512;
			y->clase = DK_CLASE_PARTE;
			y->padre = (uint32_t)fd;
			y->num = (uint32_t)p->num;
			y->tabla = x->tabla;
			y->marcas = x->marcas;
			y->escribible = 1;
			mira_fs(i, p->ini, p->n, y);
			if (y->fs[0])
				snprintf(y->ruta, sizeof y->ruta, "/%s", y->nombre);
		}
		free(t);
	}
	disco_es = antes;
	return n;
}

int dk_admin(void)
{
	const char *e = getenv("HDISCOS_ADMIN");

	return !e || strcmp(e, "0");
}

const char *dk_carpeta(const dk_ficha *f)
{
	char v[64];

	snprintf(v, sizeof v, "HDISCOS_VER_%s", f->nombre);
	return getenv(v);
}

int dk_toma(const char *disco)
{
	int i = busca(disco), j;
	h_tabla *t;
	const h_es *antes = disco_es;

	if (i < 0) {
		errno = ENOENT;
		return -1;
	}
	if (!dk_admin() || D[i].sistema) {
		errno = EPERM;
		return -1;
	}
	if (tomado >= 0 || D[i].abierto) {
		errno = EBUSY;
		return -1;
	}
	t = malloc(sizeof *t);
	if (!t)
		return -1;
	nprot = 0;
	disco_es = &dk_es;
	if (!lee_tabla(D[i].nombre, D[i].sectores, 512, t)) {
		for (j = 0; j < t->n && nprot < 64; j++) {
			if (t->p[j].extendida)
				continue;
			pini[nprot] = t->p[j].ini;
			pfin[nprot] = t->p[j].ini + t->p[j].n;
			pok[nprot++] = 0;
		}
	}
	disco_es = antes;
	free(t);
	tomado = i;
	return 0;
}

int dk_permite(uint64_t ini, uint64_t n)
{
	int i;

	if (tomado < 0) {
		errno = EBADF;
		return -1;
	}
	for (i = 0; i < nprot; i++)
		if (pini[i] == ini && pfin[i] == ini + n) {
			pok[i] = 1;
			return 0;
		}
	errno = ENOENT;
	return -1;
}

int dk_suelta(void)
{
	if (tomado < 0) {
		errno = EBADF;
		return -1;
	}
	tomado = -1;
	nprot = 0;
	return 0;
}
