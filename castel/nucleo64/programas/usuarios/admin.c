/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/usuarios/admin.c - Hispa-64, etapa 13
 * (docs/64/HISPA-64.md, sección 31): ADMIN, hacer algo como administrador
 * (como sudo):
 *
 *   ADMIN [--ventana] PROGRAMA [ARGUMENTOS...]
 *
 * El núcleo lo arranca con el uid efectivo 0, pero solo si es el de la
 * unidad del sistema (los módulos de GRUB, que no se pueden cambiar). Pide
 * la contraseña de un administrador (el que lo pide, si lo es; si no, uno
 * de ellos), en la consola o, con --ventana (el escritorio), en una
 * ventanita; la comprueba con Argon2id y, si vale, ejecuta PROGRAMA de la
 * unidad (/PROGRAMA: solo un nombre, y un archivo de verdad, no un enlace)
 * como uid 0, con HOME=/casa. Si no vale, no hace nada, lo dice y espera 3 s
 * (contra probar muchas). Lo pide uid 0 (la casa de un solo usuario): sin
 * preguntar. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <grp.h>
#include <unistd.h>
#include <sys/stat.h>
#include "../instalar/ui.h"
#include "cuentas.h"

static int ventana;

/* (la capa «so» de la oficina trae su main, que llama a esta: aquí no se usa,
 * hazusuarios.sh la compila con su main con otro nombre: hace falta argv tal cual) */
int ofi_principal(const char *a)
{
	(void)a;
	return 0;
}

/* [etapa 13, U3] ¿solo letras, cifras y «-_.@»? */
static int limpio(const char *v)
{
	for (; *v; v++)
		if (!((*v >= 'a' && *v <= 'z') || (*v >= 'A' && *v <= 'Z') || (*v >= '0' && *v <= '9') || strchr("-_.@", *v)))
			return 0;
	return 1;
}

/* [etapa 13, U3] la orden entera, para enseñarla (lo que no es imprimible, «?») */
static void orden_entera(int argc, char **argv, int ini, char *d, size_t cabe)
{
	size_t n = 0;
	int k;

	d[0] = 0;
	for (k = ini; k < argc && n + 4 < cabe; k++) {
		const unsigned char *c = (const unsigned char *)argv[k];

		if (k > ini)
			d[n++] = ' ';
		for (; *c && n + 4 < cabe; c++)
			d[n++] = *c < 32 || *c == 127 ? '?' : (char)*c;
	}
	if (k < argc || n + 4 >= cabe) {
		d[n++] = '.'; d[n++] = '.'; d[n++] = '.';
	}
	d[n] = 0;
}

static void ejecuta(int argc, char **argv, int ini)
{
	char ruta[80], *args[64];
	struct stat st;
	int k, n = 0;

	snprintf(ruta, sizeof ruta, "/%s", argv[ini]);
	for (k = ini; k < argc && n < 62; k++)
		args[n++] = argv[k];
	args[n] = NULL;
	args[0] = ruta;
	if (setgroups(0, NULL) || setresgid(0, 0, 0) || setresuid(0, 0, 0)) {
		ui_dice("MAL: no se puede ser uid 0 (%s)", strerror(errno));
		exit(1);
	}
	/* [etapa 13, U3] un entorno nuevo y fijo: nada de LD_PRELOAD,
	 * LD_LIBRARY_PATH, https_proxy... del que lo pide; TERM y LANG, solo
	 * si son letras, cifras, «-», «_», «.» y «@» */
	{
		static char *ent[8], tterm[64], tlang[64];
		const char *v;
		int e = 0;

		ent[e++] = "HOME=/casa";
		ent[e++] = "USER=root";
		ent[e++] = "LOGNAME=root";
		ent[e++] = "PATH=/";
		if ((v = getenv("TERM")) && limpio(v) && strlen(v) < 50) {
			snprintf(tterm, sizeof tterm, "TERM=%s", v);
			ent[e++] = tterm;
		}
		if ((v = getenv("LANG")) && limpio(v) && strlen(v) < 50) {
			snprintf(tlang, sizeof tlang, "LANG=%s", v);
			ent[e++] = tlang;
		}
		ent[e] = NULL;
		if (ventana)
			ui_fin();
		/* (los descriptores de más, cerrados: solo 0, 1 y 2) */
		for (k = 3; k < 1024; k++)
			close(k);
		execve(ruta, args, ent);
	}
	(void)st;
	fprintf(stderr, "ADMIN: no se puede ejecutar %s (%s)\n", ruta, strerror(errno));
	exit(1);
}

int main(int argc, char **argv)
{
	cu_usuario U[CU_MAX];
	int n, yo, k, ini = 1, quien = -1, r;
	char c[200], t[200];
	struct stat st;

	if (ini < argc && !strcmp(argv[ini], "--ventana")) {
		ventana = 1;
		ini++;
	}
	if (ini >= argc) {
		fprintf(stderr, "uso: ADMIN [--ventana] PROGRAMA [ARGUMENTOS...]\n");
		return 2;
	}
	if (geteuid() != 0) {
		fprintf(stderr, "ADMIN: no corre como uid 0 (tiene que ser el de la unidad del sistema)\n");
		return 1;
	}
	/* solo un programa de la unidad: un nombre, y un archivo (no un enlace) */
	snprintf(t, sizeof t, "/%s", argv[ini]);
	if (strchr(argv[ini], '/') || lstat(t, &st) || !S_ISREG(st.st_mode)) {
		fprintf(stderr, "ADMIN: «%s» no es un programa del sistema (de la unidad)\n", argv[ini]);
		return 1;
	}
	ui_inicia("ADMIN", "Como administrador", ventana);
	if (getuid() == 0) {
		ui_dice("ya es uid 0: %s, sin preguntar", argv[ini]);
		ejecuta(argc, argv, ini);
	}
	{
		/* [E0-1] (con líneas que no se entienden en la base: que conste) */
		cu_leida le;
		char pq[300];

		n = cu_lee_e(U, CU_MAX, &le);
		if (n >= 1 && cu_aviso_tocada(&le, pq, sizeof pq))
			ui_dice("aviso: %s", pq);
	}
	if (n < 1) {
		ui_dice("MAL: no hay cuentas");
		return 1;
	}
	yo = cu_busca_uid(U, n, (unsigned)getuid());
	if (yo >= 0 && U[yo].admin) {
		quien = yo;
	} else {
		const char *op[CU_MAX];
		int ix[CU_MAX], m = 0;

		for (k = 0; k < n; k++)
			if (U[k].admin && U[k].clave[0]) {
				ix[m] = k;
				op[m++] = U[k].visible;
			}
		if (m == 0) {
			ui_pantalla("Como administrador");
			ui_aviso("Ningún administrador tiene contraseña todavía: no se puede.");
			ui_espera("Pulse Intro para cerrar.");
			ui_fin();
			return 1;
		}
		if (m == 1) {
			quien = ix[0];
		} else {
			ui_pantalla("Como administrador");
			ui_texto("Para %s hace falta la contraseña de un administrador.", argv[ini]);
			k = ui_elige("¿Quién?", op, m);
			if (k < 0) {
				ui_fin();
				return 1;
			}
			quien = ix[k];
		}
	}
	if (!U[quien].clave[0]) {
		ui_pantalla("Como administrador");
		ui_aviso("«%s» aún no tiene contraseña: póngala antes (al entrar, o con USUARIOS clave).", U[quien].visible);
		ui_espera("Pulse Intro para cerrar.");
		ui_fin();
		return 1;
	}
	ui_pantalla("Como administrador");
	{
		char o[160];

		orden_entera(argc, argv, ini, o, sizeof o);
		ui_texto("%s quiere hacer «%s» como administrador (uid 0).", yo >= 0 ? U[yo].visible : "Alguien", o);
		ui_dice("la orden entera: «%s»", o);
	}
	snprintf(t, sizeof t, "La contraseña de %s:", U[quien].visible);
	if (ui_pide_clave(t, c, sizeof c)) {
		ui_dice("sin contraseña: no se hace nada");
		ui_fin();
		return 1;
	}
	{
		/* [E0, 29/12/2026] contra la base de AHORA, no la de antes de pedir la
		 * contraseña (la ventana puede llevar un rato abierta): la misma cuenta
		 * (nombre y uid), que siga siendo de administrador, y su contraseña de
		 * ahora. Si se la han cambiado, o ya no administra, no vale */
		cu_usuario V[CU_MAX];
		int nv = cu_lee(V, CU_MAX), kv = nv > 0 ? cu_busca(V, nv, U[quien].nombre) : -1;

		r = kv >= 0 && V[kv].uid == U[quien].uid && V[kv].admin && V[kv].clave[0] ? cu_comprueba(c, V[kv].clave) : 0;
		cu_borra(V, sizeof V);
	}
	cu_borra(c, sizeof c);
	if (r != 1) {
		ui_dice("contraseña mala (de %s): no se hace nada", U[quien].nombre);
		sleep(3);
		if (ventana) {
			ui_pantalla("Como administrador");
			ui_aviso("La contraseña no es esa: no se ha hecho nada.");
			ui_espera("Pulse Intro para cerrar.");
		} else {
			fprintf(stderr, "ADMIN: la contraseña no es esa: no se ha hecho nada.\n");
		}
		ui_fin();
		return 1;
	}
	ui_dice("bien (%s, administrador): %s como uid 0", U[quien].nombre, argv[ini]);
	ejecuta(argc, argv, ini);
	return 1;
}
