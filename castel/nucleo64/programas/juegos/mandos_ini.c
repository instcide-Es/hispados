/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/mandos_ini.c - Hispa-64, los juegos: MANDOS.INI,
 * el archivo de Hispa-Pentium (amandos.cas) tal cual: un mando por línea,
 *   Mando=USB 054C:09CC|101,102,100,103,104,105,206,208,...   (32, en hexadecimal)
 * Se lee el de Hispa-64 ($HOME/.config/MANDOS.INI, o /casa/.config) o, si no
 * hay, uno de Hispa-Pentium en un disco (\HISPA\MANDOS.INI o \MANDOS.INI):
 * así un mando configurado en Hispa-Pentium vale aquí. Se escribe el de
 * Hispa-64 (con CRLF, como Hispa-Pentium: se puede copiar de uno a otro). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include "mandos.h"

static int hex(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return -1;
}

/* una línea «Mando=nombre|h,h,...»; 1 si vale (26 números como poco) */
static int una_linea(const char *r, struct mando_ini *m)
{
	int k = 0, n = 0, c;
	unsigned v;

	if (strncmp(r, "Mando=", 6))
		return 0;
	r += 6;
	while (*r && *r != '|') {
		if (k < 47)
			m->ident[k++] = *r;
		r++;
	}
	m->ident[k] = 0;
	if (*r != '|' || !k)
		return 0;
	r++;
	memset(m->f, 0, sizeof m->f);
	while (n < HM_FUENTES && *r && *r != '\r' && *r != '\n') {
		v = 0;
		while ((c = hex((unsigned char)*r)) >= 0) {
			v = v * 16 + (unsigned)c;
			r++;
		}
		m->f[n++] = v;
		if (*r == ',')
			r++;
		else if (*r && *r != '\r' && *r != '\n')
			return 0;
	}
	return n >= 26;
}

static int lee_de(const char *ruta, struct mando_ini *m, int cabe)
{
	FILE *f = fopen(ruta, "rb");
	char l[400];
	int n = 0;

	if (!f)
		return -1;
	while (n < cabe && fgets(l, sizeof l, f))
		if (una_linea(l, &m[n]))
			n++;
	fclose(f);
	return n;
}

/* $HOME/.config/MANDOS.INI; sin casa (arrancado sin disco: «sincasa»), el de /tmp */
static void ruta_propia(char *d, int cabe)
{
	const char *h = getenv("HOME");
	struct stat st;

	if (h && h[0] == '/' && h[1] && !stat(h, &st) && S_ISDIR(st.st_mode) && !access(h, W_OK))
		snprintf(d, (size_t)cabe, "%s/.config/MANDOS.INI", h);
	else if (!stat("/casa", &st) && S_ISDIR(st.st_mode) && !access("/casa", W_OK))
		snprintf(d, (size_t)cabe, "/casa/.config/MANDOS.INI");
	else
		snprintf(d, (size_t)cabe, "/tmp/.config/MANDOS.INI");
}

int mandos_lee_ini(struct mando_ini *m, int cabe, char *ruta, int cabe_ruta)
{
	char r[300];
	int n;
	DIR *d;
	struct dirent *e;

	ruta_propia(r, sizeof r);
	if ((n = lee_de(r, m, cabe)) >= 0)
		goto hecho;
	snprintf(r, sizeof r, "/casa/.config/MANDOS.INI");
	if ((n = lee_de(r, m, cabe)) >= 0)
		goto hecho;
	/* el de Hispa-Pentium, en algún disco */
	d = opendir("/");
	n = -1;
	if (d) {
		while (n < 0 && (e = readdir(d))) {
			if (e->d_name[0] == '.' || !strcmp(e->d_name, "dev") || !strcmp(e->d_name, "proc") || !strcmp(e->d_name, "tmp"))
				continue;
			snprintf(r, sizeof r, "/%s/HISPA/MANDOS.INI", e->d_name);
			if ((n = lee_de(r, m, cabe)) >= 0)
				break;
			snprintf(r, sizeof r, "/%s/MANDOS.INI", e->d_name);
			n = lee_de(r, m, cabe);
		}
		closedir(d);
	}
	if (n < 0) {
		if (ruta && cabe_ruta)
			ruta[0] = 0;
		return 0;
	}
hecho:
	if (ruta && cabe_ruta)
		snprintf(ruta, (size_t)cabe_ruta, "%s", r);
	return n;
}

int mandos_escribe_ini(const struct mando_ini *m, int n)
{
	char r[300], t[310], *b;
	FILE *f;
	int i, j;

	ruta_propia(r, sizeof r);
	b = strrchr(r, '/');
	*b = 0;
	mkdir(r, 0755);
	*b = '/';
	snprintf(t, sizeof t, "%s.nuevo", r);
	f = fopen(t, "wb");
	if (!f)
		return -1;
	fputs("; los mandos de juegos: de dónde sale cada control (Configurar mando; el mismo archivo que Hispa-Pentium)\r\n", f);
	for (i = 0; i < n; i++) {
		fprintf(f, "Mando=%s|", m[i].ident);
		for (j = 0; j < HM_FUENTES; j++)
			fprintf(f, j + 1 < HM_FUENTES ? "%X," : "%X\r\n", m[i].f[j]);
	}
	if (fclose(f))
		return -1;
	return rename(t, r);
}

int mandos_al_nucleo(const struct mando_ini *m, int n)
{
	int fd = open("/dev/input/mandos", O_RDWR | O_CLOEXEC), i, hechas = 0;
	struct hm_config c;

	if (fd < 0)
		return -1;
	ioctl(fd, HM_SIN_CONFIGS, 0);
	for (i = 0; i < n; i++) {
		memset(&c, 0, sizeof c);
		snprintf(c.ident, sizeof c.ident, "%s", m[i].ident);
		memcpy(c.f, m[i].f, sizeof c.f);
		if (!ioctl(fd, HM_CONFIG, &c))
			hechas++;
	}
	close(fd);
	return hechas;
}
