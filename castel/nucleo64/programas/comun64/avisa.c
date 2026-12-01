/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/comun64/avisa.c - Hispa-64: pedir una notificación al
 * escritorio (avisa.h, ventanas/avisos.h). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include "hv.h"
#include "avisa.h"

static av_zona *Z;
static hv_control *H;

static void copia(char *d, const char *o, size_t cabe)
{
	size_t n = o ? strlen(o) : 0;

	if (n >= cabe) {
		n = cabe - 1;
		/* (sin partir una letra de UTF-8) */
		while (n && ((unsigned char)o[n] & 0xC0) == 0x80)
			n--;
	}
	if (n)
		memcpy(d, o, n);
	d[n] = 0;
}

static int abre(void)
{
	int fd;

	if (Z)
		return 0;
	fd = shm_open(AV_NOMBRE, O_RDWR | O_CLOEXEC, 0);
	if (fd < 0)
		return -1;
	Z = mmap(0, sizeof(av_zona), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (Z == MAP_FAILED || Z->magia != AV_MAGIA) {
		if (Z != MAP_FAILED)
			munmap(Z, sizeof(av_zona));
		Z = NULL;
		return -1;
	}
	fd = shm_open(HV_NOMBRE, O_RDWR | O_CLOEXEC, 0);
	if (fd >= 0) {
		H = mmap(0, sizeof(hv_control), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		close(fd);
		if (H == MAP_FAILED || H->magia != HV_MAGIA)
			H = NULL;
	}
	return 0;
}

static void despierta(void)
{
	__sync_fetch_and_add(&Z->cambio, 1);
	if (H) {
		__sync_fetch_and_add(&H->aviso, 1);
		hv_despierta(&H->aviso);
	}
}

/* en Linux (las pruebas): AVISA_ARCHIVO, un aviso por línea */
static int apunta(const av_dato *d)
{
	const char *r = getenv("AVISA_ARCHIVO");
	FILE *f;

	fprintf(stderr, "aviso: %s: %s — %s\n", d->programa ? d->programa : "", d->titulo ? d->titulo : "", d->texto ? d->texto : "");
	if (!r || !(f = fopen(r, "a")))
		return -1;
	fprintf(f, "%s|%d|%d|%s|%s|%s|%s|%s|%s|%s|%s\n", d->programa ? d->programa : "", d->icono, d->fijo, d->clave ? d->clave : "",
		d->titulo ? d->titulo : "", d->texto ? d->texto : "", d->boton[0] ? d->boton[0] : "", d->boton[1] ? d->boton[1] : "",
		d->orden[0] ? d->orden[0] : "", d->orden[1] ? d->orden[1] : "", d->orden[2] ? d->orden[2] : "");
	fclose(f);
	return 1;
}

int avisa(const av_dato *d)
{
	int i, k = -1;
	av_aviso *a;
	uint32_t id;

	if (abre())
		return apunta(d);
	hv_toma(&Z->cerrojo);
	if (d->clave && d->clave[0])
		for (i = 0; i < AV_MAX; i++)
			if ((Z->a[i].estado == AV_NUEVO || Z->a[i].estado == AV_VISTO) && Z->a[i].uid == getuid() &&
			    !strcmp(Z->a[i].clave, d->clave)) {
				k = i;
				break;
			}
	for (i = 0; k < 0 && i < AV_MAX; i++)
		if (Z->a[i].estado == AV_LIBRE || Z->a[i].estado == AV_QUITADO)
			k = i;
	if (k < 0) {
		/* el más viejo que no sea fijo; si no, el más viejo */
		int64_t v = 0;

		for (i = 0; i < AV_MAX; i++)
			if (!Z->a[i].fijo && (k < 0 || Z->a[i].cuando < v)) {
				k = i;
				v = Z->a[i].cuando;
			}
		for (i = 0; k < 0 && i < AV_MAX; i++)
			if (k < 0 || Z->a[i].cuando < v) {
				k = i;
				v = Z->a[i].cuando;
			}
	}
	a = &Z->a[k];
	id = ++Z->siguiente;
	if (!id)
		id = ++Z->siguiente;
	memset(a, 0, sizeof *a);
	a->id = id;
	a->pid = getpid();
	a->uid = getuid();
	a->icono = d->icono >= 0 && d->icono < AV_IC_N ? (uint32_t)d->icono : AV_IC_CAMPANA;
	a->fijo = d->fijo != 0;
	a->cuando = time(NULL);
	copia(a->programa, d->programa, sizeof a->programa);
	copia(a->clave, d->clave, sizeof a->clave);
	copia(a->titulo, d->titulo, sizeof a->titulo);
	copia(a->texto, d->texto, sizeof a->texto);
	for (i = 0; i < 2; i++)
		copia(a->boton[i], d->boton[i], sizeof a->boton[i]);
	for (i = 0; i < 3; i++)
		copia(a->orden[i], d->orden[i], sizeof a->orden[i]);
	__sync_synchronize();
	a->estado = AV_NUEVO;
	hv_suelta(&Z->cerrojo);
	despierta();
	return (int)id;
}

static int quita(uint32_t id, const char *clave)
{
	int i, n = 0;

	if (abre())
		return -1;
	hv_toma(&Z->cerrojo);
	for (i = 0; i < AV_MAX; i++)
		if ((Z->a[i].estado == AV_NUEVO || Z->a[i].estado == AV_VISTO) && Z->a[i].uid == getuid() &&
		    (clave ? !strcmp(Z->a[i].clave, clave) : Z->a[i].id == id)) {
			Z->a[i].estado = AV_QUITADO;
			n++;
		}
	hv_suelta(&Z->cerrojo);
	if (n)
		despierta();
	return n;
}

int avisa_quita(uint32_t id)
{
	return quita(id, NULL);
}

int avisa_quita_clave(const char *clave)
{
	return clave && clave[0] ? quita(0, clave) : 0;
}

int avisa_no_molestar(void)
{
	return abre() ? 0 : (int)Z->no_molestar;
}
