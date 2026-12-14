/* (AUDITORÍA 0.8.28: de las mutaciones de Claude 1, traído al árbol para CO1 y CO2.)
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * comun.h - lo comun de los arneses del Correo: la carpeta de datos de cada proceso y la cuenta de prueba */
#define _XOPEN_SOURCE 700
#include <ftw.h>
#include "correo.h"
#include "motor.h"
#include "html.h"
extern const u8 *fz_red; extern size_t fz_red_n, fz_red_p; extern char fz_et[32];
extern int fz_conexiones, fz_lanzados; extern char fz_ultimo_lanzado[1400];
static char fz_dir[400];
static int fz_quita(const char *p, const struct stat *s, int t, struct FTW *f) { (void)s; (void)t; (void)f; remove(p); return 0; }
static void fz_prepara(int tipo, int modo)
{
	const char *t = getenv("TMPDIR");
	Cuenta *c = &cuentas[0];
	snprintf(fz_dir, sizeof fz_dir, "%s/d.%d", t ? t : ".", (int)getppid());
	nftw(fz_dir, fz_quita, 16, FTW_DEPTH | FTW_PHYS);
	mkdir(fz_dir, 0755);
	setenv("CORREO_DATOS", fz_dir, 1);
	setenv("CORREO_AHORA", "1795341900", 1);
	if (!getenv("FZ_VER")) setenv("CORREO_CALLA", "1", 1);
	so_carpeta_datos(dir_datos, sizeof dir_datos);
	ajustes_lee();
	memset(cuentas, 0, sizeof cuentas);
	n_cuentas = 1;
	c->num = 1;
	strcpy(c->nombre, "ana@prueba.test"); strcpy(c->correo, "ana@prueba.test"); strcpy(c->visible, "Ana P\xc3\xa9rez");
	strcpy(c->usuario, "ana@prueba.test"); strcpy(c->clave, "secreto"); c->guardar_clave = 1;
	c->tipo = tipo; strcpy(c->entrada, "correo.prueba.test"); c->puerto_entrada = 993; c->modo_entrada = modo;
	strcpy(c->salida, "correo.prueba.test"); c->puerto_salida = 465; c->modo_salida = SO_TLS;
	c->dejar_en_servidor = 0;
}
