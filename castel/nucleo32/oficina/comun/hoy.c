/* hoy.c - la Oficina 64: los ajustes, el guardado automático y la
 * recuperación, el diccionario (oficina/comun/hoy.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <dirent.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include "hoy.h"
#include "tema.h"
#include "lienzo.h"
#include "texto.h"
#include "orto.h"

static char carpeta[300], prog[32] = "oficina";
static int tema_elegido = TEMA_HOY_CLARO, letra_elegida, letra_actual = 13;

static int de_escribir(const char *d)
{
	struct stat st;

	return d && d[0] == '/' && !stat(d, &st) && S_ISDIR(st.st_mode) && !access(d, W_OK);
}

/* mkdir -p (con 0700 lo que se crea) */
static void hazla(const char *r)
{
	char t[300];
	u32 i;

	copia(t, r, sizeof t);
	for (i = 1; t[i]; i++)
		if (t[i] == '/') {
			t[i] = 0;
			mkdir(t, 0700);
			t[i] = '/';
		}
	mkdir(t, 0700);
}

const char *hoy_carpeta(void)
{
	if (carpeta[0])
		return carpeta;
	if (getenv("OFI_CARPETA") && getenv("OFI_CARPETA")[0])
		copia(carpeta, getenv("OFI_CARPETA"), sizeof carpeta);
	else if (de_escribir(getenv("HOME")) && strcmp(getenv("HOME"), "/"))
		fmt(carpeta, sizeof carpeta, "%s/.config/oficina", getenv("HOME"));
	else
		fmt(carpeta, sizeof carpeta, "/tmp/oficina-%u", (u32)getuid());
	hazla(carpeta);
	return carpeta;
}

const char *hoy_programa(void)
{
	return prog;
}

/* ---- los ajustes: «tema=oscuro», «letra=16», una por línea ---- */
static void lee_ajustes(void)
{
	char r[400], l[200];
	FILE *f;

	fmt(r, sizeof r, "%s/ajustes.txt", hoy_carpeta());
	f = fopen(r, "r");
	if (!f)
		return;
	while (fgets(l, sizeof l, f)) {
		char *e = strchr(l, '\n');

		if (e)
			*e = 0;
		if (!strcmp(l, "tema=oscuro"))
			tema_elegido = TEMA_HOY_OSCURO;
		else if (!strcmp(l, "tema=claro"))
			tema_elegido = TEMA_HOY_CLARO;
		else if (!strncmp(l, "letra=", 6))
			letra_elegida = atoi(l + 6);
	}
	fclose(f);
}

static void guarda_ajustes(void)
{
	char r[400], t[420];
	FILE *f;

	fmt(r, sizeof r, "%s/ajustes.txt", hoy_carpeta());
	fmt(t, sizeof t, "%s.nuevo", r);
	f = fopen(t, "w");
	if (!f)
		return;
	fprintf(f, "tema=%s\n", tema_elegido == TEMA_HOY_OSCURO ? "oscuro" : "claro");
	if (letra_elegida)
		fprintf(f, "letra=%d\n", letra_elegida);
	if (fclose(f) == 0)
		rename(t, r);
}

static void pon_letra(void)
{
	int an, al;

	so_pantalla_entera(&an, &al);
	letra_actual = letra_elegida ? letra_elegida : ui_letra_para(an, al);
	lz_ui_tamano(letra_actual);
}

void hoy_inicia(const char *programa)
{
	const char *e = getenv("OFI_TEMA");

	copia(prog, programa, sizeof prog);
#ifndef OFI_HISPA64
	/* (en el anfitrión de Linux, el clásico si no se pide otro: así las
	 * pruebas de Hispa-Pentium, con sus guiones, siguen igual; «hoy», el de
	 * los ajustes) */
	if (!e || !e[0]) {
		ui_tema_pon(TEMA_CLASICO);
		return;
	}
#endif
	lee_ajustes();
	if (e && !strcmp(e, "oscuro"))
		tema_elegido = TEMA_HOY_OSCURO;
	else if (e && !strcmp(e, "claro"))
		tema_elegido = TEMA_HOY_CLARO;
	if (e && (!strcmp(e, "clasico") || !strcmp(e, "clásico"))) {
		ui_tema_pon(TEMA_CLASICO);
		return;
	}
	ui_tema_pon(tema_elegido);
	pon_letra();
}

void hoy_pon_tema(int t)
{
	tema_elegido = t == TEMA_HOY_OSCURO ? TEMA_HOY_OSCURO : TEMA_HOY_CLARO;
	ui_tema_pon(tema_elegido);
	guarda_ajustes();
}

void hoy_pon_letra(int p)
{
	letra_elegida = p;
	pon_letra();
	guarda_ajustes();
}

int hoy_letra(void)
{
	return letra_elegida;
}

int hoy_letra_actual(void)
{
	return letra_actual;
}

/* ---- el diccionario y las palabras propias ---- */
static char propias[400];

int hoy_carga_diccionario(void)
{
	static const char *const sitios[] = { "/DICCIO.DAT", "/sistema/oficina/DICCIO.DAT", "/boot/prog/DICCIO.DAT", NULL };
	int i;

	for (i = 0; sitios[i] && !orto_hay(); i++)
		if (!access(sitios[i], R_OK) && orto_carga_archivo(sitios[i]))
			dice("%s: diccionario %s", prog, sitios[i]);
	if (!orto_hay() && getenv("PLUMA_DICCIO") && orto_carga_archivo(getenv("PLUMA_DICCIO")))
		dice("%s: diccionario %s", prog, getenv("PLUMA_DICCIO"));
	return orto_hay();
}

const char *hoy_propias(void)
{
	if (!propias[0])
		fmt(propias, sizeof propias, "%s/propias.txt", hoy_carpeta());
	return propias;
}

void hoy_lee_propias(void)
{
	u32 n;
	u8 *t = so_lee_archivo(hoy_propias(), &n, 1u << 20, NULL);

	if (t) {
		orto_propias_poner((char *)t, n);
		so_suelta(t);
	}
}

int hoy_anade_propia(const u32 *pal, u32 n)
{
	u32 m;
	char *t;
	int r = 0;

	/* (las de otro programa, que puede haber añadido mientras tanto) */
	hoy_lee_propias();
	if (orto_propia(pal, n))
		return -1;
	t = orto_propias(&m);
	if (t) {
		char tmp[420];
		FILE *f;

		fmt(tmp, sizeof tmp, "%s.nuevo", hoy_propias());
		f = fopen(tmp, "w");
		if (!f || fwrite(t, 1, m, f) != m)
			r = -1;
		if (f && fclose(f))
			r = -1;
		if (!r)
			rename(tmp, hoy_propias());
		so_suelta(t);
	}
	return r;
}

/* ---- el guardado automático ---- */
static char mi_copia[400], mi_inf[400];
static u32 ver_copia = 0xFFFFFFFFu, ver_vista = 0xFFFFFFFFu, t_cambio, t_primero;
static int hay_copia;

static const char *recupera(void)
{
	static char r[360];

	if (!r[0]) {
		fmt(r, sizeof r, "%s/recupera", hoy_carpeta());
		hazla(r);
	}
	return r;
}

const char *rec_copia(const char *ext)
{
	fmt(mi_copia, sizeof mi_copia, "%s/%s-%u.%s", recupera(), prog, (u32)getpid(), ext);
	fmt(mi_inf, sizeof mi_inf, "%s/%s-%u.inf", recupera(), prog, (u32)getpid());
	return mi_copia;
}

void rec_apunta(const char *original, int formato, const char *titulo, u32 version)
{
	char t[420];
	FILE *f;

	if (!mi_inf[0])
		return;
	fmt(t, sizeof t, "%s.nuevo", mi_inf);
	f = fopen(t, "w");
	if (!f)
		return;
	fprintf(f, "copia=%s\noriginal=%s\nformato=%d\ntitulo=%s\ncuando=%lld\n", mi_copia, original ? original : "", formato,
		titulo ? titulo : "", (long long)time(NULL));
	if (fclose(f) == 0 && rename(t, mi_inf) == 0) {
		hay_copia = 1;
		ver_copia = version;
		t_primero = 0;
		dice("%s: copia de recuperación: %s", prog, mi_copia);
	}
}

void rec_quita(void)
{
	if (!hay_copia || !mi_inf[0])
		return;
	unlink(mi_inf);
	unlink(mi_copia);
	hay_copia = 0;
	dice("%s: sin copia de recuperación (lo de ahora está guardado)", prog);
}

u32 rec_plazo(u32 version, u32 guardada)
{
	u32 ahora = so_tics(), hz = so_hz(), fin;

	if (version == guardada) {
		/* lo de ahora está guardado: la copia sobra */
		rec_quita();
		ver_copia = version;
		ver_vista = version;
		t_primero = 0;
		return 0xFFFFFFFFu;
	}
	if (version == ver_copia)
		return 0xFFFFFFFFu;
	if (version != ver_vista) {
		ver_vista = version;
		t_cambio = ahora;
		if (!t_primero)
			t_primero = ahora | 1;
	}
	/* 5 s sin cambios, o un minuto de cambios seguidos */
	fin = t_cambio + 5 * hz;
	if ((i32)(t_primero + 60 * hz - fin) < 0)
		fin = t_primero + 60 * hz;
	if ((i32)(fin - ahora) <= 0)
		return 0;
	return (u32)((u64)(fin - ahora) * 1000 / hz);
}

/* «cuando» en palabras */
static void cuando_txt(long long t, char *d, u32 cabe)
{
	time_t a = time(NULL), x = (time_t)t;
	struct tm ma, mx;

	localtime_r(&a, &ma);
	localtime_r(&x, &mx);
	if (ma.tm_year == mx.tm_year && ma.tm_yday == mx.tm_yday)
		fmt(d, cabe, "hoy a las %d:%02d", mx.tm_hour, mx.tm_min);
	else if (ma.tm_year == mx.tm_year && ma.tm_yday == mx.tm_yday + 1)
		fmt(d, cabe, "ayer a las %d:%02d", mx.tm_hour, mx.tm_min);
	else
		fmt(d, cabe, "el %d/%d/%d a las %d:%02d", mx.tm_mday, mx.tm_mon + 1, mx.tm_year + 1900, mx.tm_hour, mx.tm_min);
}

static int lee_inf(const char *r, rec_pendiente *p)
{
	FILE *f = fopen(r, "r");
	char l[700];
	long long t = 0;

	if (!f)
		return 0;
	memset(p, 0, sizeof *p);
	copia(p->inf, r, sizeof p->inf);
	while (fgets(l, sizeof l, f)) {
		char *e = strchr(l, '\n');

		if (e)
			*e = 0;
		if (!strncmp(l, "copia=", 6))
			copia(p->copia, l + 6, sizeof p->copia);
		else if (!strncmp(l, "original=", 9))
			copia(p->original, l + 9, sizeof p->original);
		else if (!strncmp(l, "formato=", 8))
			p->formato = atoi(l + 8);
		else if (!strncmp(l, "titulo=", 7))
			copia(p->titulo, l + 7, sizeof p->titulo);
		else if (!strncmp(l, "cuando=", 7))
			t = atoll(l + 7);
	}
	fclose(f);
	cuando_txt(t, p->cuando, sizeof p->cuando);
	return p->copia[0] && !access(p->copia, R_OK);
}

int rec_busca(rec_pendiente *r)
{
	DIR *d = opendir(recupera());
	struct dirent *e;
	u32 lp = largo(prog);
	int hay = 0;

	if (!d)
		return 0;
	while (!hay && (e = readdir(d))) {
		const char *n = e->d_name, *g;
		char ruta[700];
		long pid;

		if (strncmp(n, prog, lp) || n[lp] != '-')
			continue;
		g = strstr(n, ".inf");
		if (!g || g[4])
			continue;
		pid = atol(n + lp + 1);
		if (pid <= 0 || pid == (long)getpid())
			continue;
		/* (la de un programa que sigue abierto no es de recuperar) */
		if (!kill((pid_t)pid, 0) || errno != ESRCH)
			continue;
		fmt(ruta, sizeof ruta, "%s/%s", recupera(), n);
		if (lee_inf(ruta, r))
			hay = 1;
		else {
			/* (una a medias: sin su copia) */
			unlink(ruta);
		}
	}
	closedir(d);
	return hay;
}

void rec_toma(rec_pendiente *r, const char *ext)
{
	rec_copia(ext);
	if (rename(r->copia, mi_copia) == 0) {
		copia(r->copia, mi_copia, sizeof r->copia);
		unlink(r->inf);
		/* (la suya, ya con el nombre nuevo de la copia; una versión que no
		 * es ninguna: el primer cambio hará otra) */
		rec_apunta(r->original, r->formato, r->titulo, 0xFFFFFFFEu);
		copia(r->inf, mi_inf, sizeof r->inf);
	}
}

void rec_descarta(const rec_pendiente *r)
{
	unlink(r->copia);
	unlink(r->inf);
	dice("%s: copia de recuperación descartada: %s", prog, r->copia);
}
