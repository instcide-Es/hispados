/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/hoy_clasica.c - lo de comun/hoy.h que usan los
 * programas de la oficina 2 de Hispa-Pentium (la carpeta de los ajustes, el
 * guardado automático y recuperar tras un cierre de golpe), sin POSIX: todo
 * sobre so.h, así que vale en Hispa-Pentium y en el anfitrión. Aquí no hay
 * tema claro u oscuro ni letra a escala (la cara es la clásica).
 *
 * La carpeta: (USUARIOS) con usuarios, «C:\USUARIOS\ANA\OFICINA», la de
 * quien ha entrado (so_carpeta_usuario, la llamada 200, 4, como la Agenda):
 * solo la leen y la escriben ella y el modo administrador. Sin usuarios (un
 * equipo de una persona), «C:\DOCUMENT\OFICINA» (si no hay \DOCUMENT,
 * «C:\OFICINA»). Las copias, en «RECUPERA» dentro de ella: PRESENTA-N.HPRE y
 * PRESENTA-N.INF (N, de 1 a 9: el primer hueco). En Hispa-Pentium no se sabe
 * si otro programa igual sigue abierto: una copia de otro que aún lo está se
 * ofrece también (se dice «Ahora no» y sigue ahí).
 *
 * (revisión 10/12/2026) Antes iba siempre a \DOCUMENT\OFICINA, que es libre
 * para todos (permisos.cas): otro usuario podía dejar ahí un .INF con
 * «copia=» la ruta de un archivo de Ana, y al «Tirarla» Ana lo borraba (y al
 * «Abrir la copia», se lo llevaba a RECUPERA). Ahora la carpeta es la suya
 * y, además, del .INF solo vale la copia que tiene el nombre que le toca
 * (RECUPERA\PRESENTA-N.algo, la de ese hueco): cualquier otra, ni se ofrece.
 */
#include <stdlib.h>
#include <string.h>
#include "hoy.h"
#include "tema.h"
#include "lienzo.h"
#include "texto.h"

static char carpeta[300], prog[32] = "oficina";
static int mi_hueco;

static char sep(const char *r)
{
	return strchr(r, ':') ? '\\' : '/';
}

const char *hoy_carpeta(void)
{
	char u = so_unidad_sistema();

	const char *o = getenv("OFI_CARPETA");	/* (las pruebas del anfitrión) */

	if (carpeta[0])
		return carpeta;
	if (o && o[0]) {
		copia(carpeta, o, sizeof carpeta);
		so_haz_carpeta(carpeta);
		return carpeta;
	}
	if (so_carpeta_usuario(carpeta, sizeof carpeta - 10)) {
		anade(carpeta, "\\OFICINA", sizeof carpeta);
		so_haz_carpeta(carpeta);
		/* (auditoría 10/12/2026) se falla CERRADO: con usuarios, si su
		 * carpeta no se puede hacer, no se vuelve a \DOCUMENT\OFICINA (la de
		 * todos): se queda la suya, y lo que se escriba ahí dará error */
		if (so_existe(carpeta) != 2)
			dice("%s: no se puede crear la carpeta de su usuario «%s»: los ajustes y las copias de recuperación no se guardarán (no se dejan en la carpeta de todos)", prog, carpeta);
		return carpeta;
	}
	fmt(carpeta, sizeof carpeta, "%c:\\DOCUMENT", u);
	if (so_existe(carpeta) == 2)
		fmt(carpeta, sizeof carpeta, "%c:\\DOCUMENT\\OFICINA", u);
	else
		fmt(carpeta, sizeof carpeta, "%c:\\OFICINA", u);
	so_haz_carpeta(carpeta);
	return carpeta;
}

const char *hoy_programa(void)
{
	return prog;
}

void hoy_inicia(const char *programa)
{
	copia(prog, programa, sizeof prog);
	ui_tema_pon(TEMA_CLASICO);
}

void hoy_pon_tema(int t)
{
	(void)t;
}

void hoy_pon_letra(int p)
{
	(void)p;
}

int hoy_letra(void)
{
	return 0;
}

int hoy_letra_actual(void)
{
	return 13;	/* (la de los menús de la oficina de 32 bits: lienzo.c) */
}

/* ---- el guardado automático ---- */
static char mi_copia[400], mi_inf[400];
static u32 ver_copia = 0xFFFFFFFFu, ver_vista = 0xFFFFFFFFu, t_cambio, t_primero;
static int hay_copia;

static const char *recupera(void)
{
	static char r[360];

	if (!r[0]) {
		const char *c = hoy_carpeta();

		fmt(r, sizeof r, "%s%cRECUPERA", c, sep(c));
		so_haz_carpeta(r);
	}
	return r;
}

static void nombre_inf(int hueco, char *d, u32 cabe)
{
	const char *r = recupera();

	fmt(d, cabe, "%s%c%s-%d.INF", r, sep(r), prog, hueco);
}

const char *rec_copia(const char *ext)
{
	const char *r = recupera();

	if (!mi_hueco) {
		char t[400];

		for (mi_hueco = 1; mi_hueco < 9; mi_hueco++) {
			nombre_inf(mi_hueco, t, sizeof t);
			if (!so_existe(t))
				break;
		}
	}
	fmt(mi_copia, sizeof mi_copia, "%s%c%s-%d.%s", r, sep(r), prog, mi_hueco, ext);
	nombre_inf(mi_hueco, mi_inf, sizeof mi_inf);
	return mi_copia;
}

/* los minutos desde el año 2000 (para «hoy a las...») */
static u32 minutos_ahora(int *dia_del_siglo)
{
	static const int antes[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	int a, m, d, h, mi, s, dias;

	so_ahora(&a, &m, &d, &h, &mi, &s);
	if (m < 1 || m > 12)
		m = 1;
	dias = (a - 2000) * 365 + (a - 2000 + 3) / 4 + antes[m - 1] + d - 1 + (m > 2 && a % 4 == 0);
	if (dia_del_siglo)
		*dia_del_siglo = dias;
	return (u32)dias * 1440u + (u32)(h * 60 + mi);
}

void rec_apunta(const char *original, int formato, const char *titulo, u32 version)
{
	char t[420], cuerpo[1800];
	int a, m, d, h, mi, s, n;
	void *f;

	if (!mi_inf[0])
		return;
	so_ahora(&a, &m, &d, &h, &mi, &s);
	n = fmt(cuerpo, sizeof cuerpo, "copia=%s\noriginal=%s\nformato=%d\ntitulo=%s\ncuando=%u\nfecha=%d/%d/%d\nhora=%d:%02d\n", mi_copia,
		original ? original : "", formato, titulo ? titulo : "", minutos_ahora(NULL), d, m, a, h, mi);
	fmt(t, sizeof t, "%s.NUE", mi_inf);
	f = so_crea(t, NULL);
	if (!f)
		return;
	if (so_escribe(f, cuerpo, (u32)n)) {
		so_cierra(f);
		so_borra(t);
		return;
	}
	if (so_cierra(f))
		return;
	so_borra(mi_inf);
	if (so_renombra(t, mi_inf) == 0) {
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
	so_borra(mi_inf);
	so_borra(mi_copia);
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

/* (revisión 10/12/2026) ¿es «c» la copia del hueco h: RECUPERA, el nombre del
 * programa, «-h.» y una extensión de letras y cifras (la del .INF de al lado)?
 * Lo demás (otra carpeta, «..», otro hueco) no es una copia nuestra */
static int copia_del_hueco(const char *c, int hueco)
{
	char base[400];
	const char *r = recupera(), *e;
	u32 n, k;

	fmt(base, sizeof base, "%s%c%s-%d.", r, sep(r), prog, hueco);
	n = largo(base);
	if (strncmp(c, base, n))
		return 0;
	e = c + n;
	for (k = 0; e[k]; k++)
		if (!((e[k] >= 'A' && e[k] <= 'Z') || (e[k] >= 'a' && e[k] <= 'z') || (e[k] >= '0' && e[k] <= '9')))
			return 0;
	return k >= 1 && k <= 5 && strcmp(e, "INF") && strcmp(e, "inf");
}

/* (auditoría 10/12/2026) el «original=» del .INF es donde Ctrl+G guardará el
 * documento recuperado sin preguntar: solo vale una ruta entera (con su
 * unidad, o desde la raíz en el anfitrión), sin «..», sin letras de control,
 * fuera de \HISPA (el sistema) y, con usuarios, fuera de las carpetas de
 * los demás (\USUARIOS\OTRO). Lo que no, se recupera como documento nuevo */
static int sin_caja_empieza(const char *a, const char *b)
{
	for (; *b; a++, b++) {
		char x = *a, y = *b;

		if (x >= 'a' && x <= 'z')
			x = (char)(x - 32);
		if (y >= 'a' && y <= 'z')
			y = (char)(y - 32);
		if (x != y)
			return 0;
	}
	return 1;
}

static int original_valido(const char *o)
{
	char yo[300];
	const char *q, *resto;
	u32 i;

	for (i = 0; o[i]; i++)
		if ((unsigned char)o[i] < 32)
			return 0;
	for (q = o; *q; q++)
		if (q[0] == '.' && q[1] == '.' && (q == o || q[-1] == '\\' || q[-1] == '/') && (!q[2] || q[2] == '\\' || q[2] == '/'))
			return 0;
	if (o[0] == '/')
		return 1;	/* (el anfitrión: las pruebas) */
#ifndef OFI_PENTIUM
	if (o[0] != '\\' && !strchr(o, ':'))
		return 1;	/* (el anfitrión: una ruta relativa, ya sin «..») */
#endif
	if (!((o[0] >= 'A' && o[0] <= 'Z') || (o[0] >= 'a' && o[0] <= 'z')) || o[1] != ':' || o[2] != '\\')
		return 0;
	resto = o + 2;
	if (sin_caja_empieza(resto, "\\HISPA\\") || (sin_caja_empieza(resto, "\\HISPA") && !resto[6]))
		return 0;
	if (sin_caja_empieza(resto, "\\USUARIOS\\")) {
		u32 n;

		if (!so_carpeta_usuario(yo, sizeof yo - 2))
			return 0;
		n = largo(yo);
		yo[n++] = '\\';
		yo[n] = 0;
		if (!sin_caja_empieza(o, yo))
			return 0;
	}
	return 1;
}

static int lee_inf(const char *r, int hueco, rec_pendiente *p)
{
	u32 n, cuando = 0, ahora;
	char *t = (char *)so_lee_archivo(r, &n, 8192, NULL), *l, fecha[40] = "", hora[20] = "";
	int hoy_dia;

	if (!t)
		return 0;
	memset(p, 0, sizeof *p);
	copia(p->inf, r, sizeof p->inf);
	for (l = t; l && *l;) {
		char *e = strchr(l, '\n');

		if (e)
			*e = 0;
		if (!strncmp(l, "copia=", 6))
			copia(p->copia, l + 6, sizeof p->copia);
		else if (!strncmp(l, "original=", 9))
			copia(p->original, l + 9, sizeof p->original);
		else if (!strncmp(l, "formato=", 8))
			p->formato = (int)numero(l + 8, NULL);
		else if (!strncmp(l, "titulo=", 7))
			copia(p->titulo, l + 7, sizeof p->titulo);
		else if (!strncmp(l, "cuando=", 7))
			cuando = (u32)numero(l + 7, NULL);
		else if (!strncmp(l, "fecha=", 6))
			copia(fecha, l + 6, sizeof fecha);
		else if (!strncmp(l, "hora=", 5))
			copia(hora, l + 5, sizeof hora);
		l = e ? e + 1 : NULL;
	}
	so_suelta(t);
	ahora = minutos_ahora(&hoy_dia);
	(void)ahora;
	if ((int)(cuando / 1440u) == hoy_dia)
		fmt(p->cuando, sizeof p->cuando, "hoy a las %s", hora);
	else if ((int)(cuando / 1440u) == hoy_dia - 1)
		fmt(p->cuando, sizeof p->cuando, "ayer a las %s", hora);
	else
		fmt(p->cuando, sizeof p->cuando, "el %s a las %s", fecha, hora);
	if (p->original[0] && !original_valido(p->original)) {
		dice("%s: %s dice que el documento era «%s», que no es un sitio donde se pueda guardar sin preguntar: se recupera como documento nuevo (Guardar como)", prog, r, p->original);
		p->original[0] = 0;
	}
	if (p->copia[0] && !copia_del_hueco(p->copia, hueco)) {
		dice("%s: %s dice que su copia es «%s», que no es la de ese hueco: no se ofrece", prog, r, p->copia);
		p->copia[0] = 0;
	}
	return p->copia[0] && so_existe(p->copia) == 1;
}

int rec_busca(rec_pendiente *r)
{
	int h;

	for (h = 1; h <= 9; h++) {
		char ruta[400];

		if (h == mi_hueco)
			continue;
		nombre_inf(h, ruta, sizeof ruta);
		if (so_existe(ruta) != 1)
			continue;
		if (lee_inf(ruta, h, r))
			return 1;
		so_borra(ruta);	/* (una a medias: sin su copia) */
	}
	return 0;
}

void rec_toma(rec_pendiente *r, const char *ext)
{
	rec_copia(ext);
	if (!strcmp(r->copia, mi_copia) || so_renombra(r->copia, mi_copia) == 0) {
		copia(r->copia, mi_copia, sizeof r->copia);
		if (strcmp(r->inf, mi_inf))
			so_borra(r->inf);
		/* (la suya, ya con el nombre nuevo de la copia; una versión que no
		 * es ninguna: el primer cambio hará otra) */
		rec_apunta(r->original, r->formato, r->titulo, 0xFFFFFFFEu);
		copia(r->inf, mi_inf, sizeof r->inf);
	}
}

void rec_descarta(const rec_pendiente *r)
{
	so_borra(r->copia);
	so_borra(r->inf);
	dice("%s: copia de recuperación descartada: %s", prog, r->copia);
}
