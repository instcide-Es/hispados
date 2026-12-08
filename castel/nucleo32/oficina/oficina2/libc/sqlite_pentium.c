/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc/sqlite_pentium.c - SQLite en Hispa-Pentium: lo que
 * pide al sistema cuando se compila con SQLITE_OS_OTHER=1 (sqlite3_os_init
 * y sqlite3_os_end) y un VFS mínimo, «hispa».
 *
 * so.h no da archivos de acceso aleatorio (se leen y se escriben enteros),
 * así que aquí SQLite NO abre archivos: la base vive en la memoria
 * (datos_motor.c: «:memory:» con sqlite3_deserialize) y se guarda entera
 * (sqlite3_serialize, a otro archivo y se renombra). Los temporales, los
 * diarios y las ordenaciones van también a la memoria
 * (SQLITE_TEMP_STORE=3). Por eso xOpen dice siempre que no se puede
 * (SQLITE_CANTOPEN): si algún día alguien abre una ruta de verdad con
 * sqlite3_open, se entera en vez de trabajar sobre nada.
 * Del VFS queda lo demás: el azar (los tics y la hora), dormir y la hora.
 */
#include <string.h>
#include <time.h>
#include "sqlite3.h"
#include "so.h"

static int h_abre(sqlite3_vfs *v, sqlite3_filename nombre, sqlite3_file *f, int marcas, int *marcas_sal)
{
	(void)v;
	(void)nombre;
	(void)marcas;
	(void)marcas_sal;
	/* (sin métodos: SQLite no llama a xClose de un archivo que no se abrió) */
	f->pMethods = NULL;
	return SQLITE_CANTOPEN;
}

static int h_borra(sqlite3_vfs *v, const char *nombre, int sincroniza)
{
	(void)v;
	(void)nombre;
	(void)sincroniza;
	return SQLITE_OK;
}

static int h_acceso(sqlite3_vfs *v, const char *nombre, int que, int *res)
{
	(void)v;
	(void)nombre;
	(void)que;
	*res = 0;
	return SQLITE_OK;
}

static int h_ruta_entera(sqlite3_vfs *v, const char *nombre, int cabe, char *d)
{
	size_t n = strlen(nombre);

	(void)v;
	if (cabe <= 0 || n >= (size_t)cabe)
		return SQLITE_CANTOPEN;
	memcpy(d, nombre, n + 1);
	return SQLITE_OK;
}

/* el azar: no hay una fuente buena; los tics, la hora y un contador,
 * revueltos (SQLite solo lo usa de semilla de su generador: los rowid al
 * azar cuando se acaban y los nombres de los temporales; nada secreto) */
static int h_azar(sqlite3_vfs *v, int n, char *d)
{
	static u32 x = 0x9E3779B9u;
	int a, m, dd, h, mi, s, i;

	(void)v;
	so_ahora(&a, &m, &dd, &h, &mi, &s);
	x ^= so_tics() * 2654435761u;
	x ^= (u32)(((a * 13 + m) * 32 + dd) * 86400 + h * 3600 + mi * 60 + s);
	for (i = 0; i < n; i++) {
		x ^= x << 13;
		x ^= x >> 17;
		x ^= x << 5;
		d[i] = (char)(x >> 11);
	}
	return n;
}

static int h_duerme(sqlite3_vfs *v, int micros)
{
	u32 hz = so_hz(), t = (u32)(((u64)(u32)micros * hz + 999999) / 1000000);

	(void)v;
	so_duerme(t ? t : 1);
	return micros;
}

/* la hora: el día juliano en milésimas (la del sistema es la local, como
 * si fuera UTC: lo mismo que time() en libc_pentium.c) */
static int h_ahora64(sqlite3_vfs *v, sqlite3_int64 *t)
{
	(void)v;
	*t = (sqlite3_int64)time(NULL) * 1000 + 210866760000000LL;
	return SQLITE_OK;
}

static int h_ahora(sqlite3_vfs *v, double *t)
{
	sqlite3_int64 i;

	h_ahora64(v, &i);
	*t = (double)i / 86400000.0;
	return SQLITE_OK;
}

static int h_ultimo_error(sqlite3_vfs *v, int n, char *d)
{
	(void)v;
	if (n > 0)
		d[0] = 0;
	return 0;
}

int sqlite3_os_init(void)
{
	static sqlite3_vfs hispa = {
		2,			/* iVersion (con xCurrentTimeInt64) */
		sizeof(sqlite3_file),	/* szOsFile */
		512,			/* mxPathname */
		NULL,			/* pNext */
		"hispa",		/* zName */
		NULL,			/* pAppData */
		h_abre,
		h_borra,
		h_acceso,
		h_ruta_entera,
		NULL, NULL, NULL, NULL,	/* xDlOpen... (sin extensiones) */
		h_azar,
		h_duerme,
		h_ahora,
		h_ultimo_error,
		h_ahora64,
	};

	return sqlite3_vfs_register(&hispa, 1);
}

int sqlite3_os_end(void)
{
	return SQLITE_OK;
}
