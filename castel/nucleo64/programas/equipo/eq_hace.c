/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/eq_hace.c - Hispa-64, ARCHIVOS: lo que se hace
 * (ir a un sitio, abrir y «Abrir con…», copiar, cortar y pegar, la
 * Papelera, cambiar el nombre, la carpeta nueva, las propiedades, deshacer,
 * expulsar, los menús del botón derecho y los cuadros). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <spawn.h>
#include <unistd.h>
#include <sys/stat.h>
#include "eq.h"
#include "imagen.h"
#include "../comun64/acerca64.h"	/* [h64-acerca-de] */

extern char **environ;
void eq_marca_cortados(char **r, int n);
const char *eq_miga_ruta(int k);

int eq_ocultos;

int eq_dentro_de(const char *a, const char *b)
{
	size_t n = strlen(b);

	if (n == 1 && b[0] == '/')
		return a[0] == '/';
	return !strncmp(a, b, n) && (a[n] == 0 || a[n] == '/');
}

void eq_suelta_rutas(char **r, int n)
{
	int i;

	if (!r)
		return;
	for (i = 0; i < n; i++)
		free(r[i]);
	free(r);
}

/* ---- los avisos ---- */
void eq_avisa(int icono, const char *t)
{
	eq_avisa_boton(icono, t, NULL, 0);
}

void eq_avisa_boton(int icono, const char *t, const char *boton, int accion)
{
	copia(E.aviso, t, sizeof E.aviso);
	E.aviso_ic = icono;
	E.aviso_hasta = so_tics() + 12 * so_hz();
	copia(E.aviso_boton, boton ? boton : "", sizeof E.aviso_boton);
	E.aviso_accion = accion;
	E.sucio = 1;
	dice("equipo: aviso: %s", t);
}

/* ---- los cuadros ---- */
static void sin_cuadro(int id)
{
	(void)id;
}

void eq_cuadro(ui_cuadro *q, void (*f)(int id))
{
	int i;

	q->cerrado = -9999;
	q->pulsado = -1;
	q->menu_de = -1;
	q->arrastra = -1;
	q->foco = 0;
	for (i = 0; i < q->n; i++)
		if (!q->c[i].apagado && q->c[i].tipo != UC_ROTULO && q->c[i].tipo != UC_TEXTO && q->c[i].tipo != UC_MUESTRA) {
			q->foco = i;
			break;
		}
	for (i = 0; i < q->n; i++)
		if (q->c[i].tipo == UC_BOTON && q->c[i].principal && q->c[q->foco].tipo == UC_BOTON) {
			q->foco = i;
			break;
		}
	if (q->foco < q->n && q->c[q->foco].tipo == UC_CAMPO)
		q->c[q->foco].cursor = (int)utf8_cuenta(q->c[q->foco].valor, largo(q->c[q->foco].valor));
	E.cuadro = q;
	E.al_cerrar = f ? f : sin_cuadro;
	E.sucio = 1;
	dice("equipo: cuadro «%s»", q->titulo);
}

static ui_control QC[24];
static int nQC;
static ui_cuadro Q;
static char QT[2000];

static void nuevo(const char *titulo, int an, int al)
{
	memset(&Q, 0, sizeof Q);
	memset(QC, 0, sizeof QC);
	nQC = 0;
	Q.titulo = titulo;
	Q.an = an;
	Q.al = al;
	Q.c = QC;
}

static ui_control *ctl(int tipo, int id, int x, int y, int an, const char *rot)
{
	ui_control *c = &QC[nQC < 23 ? nQC++ : 23];

	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = rot;
	Q.n = nQC;
	return c;
}

/* los botones de abajo, de derecha a izquierda (el primero, el principal) */
static void botones(const char **t, const int *ids, int n, int y)
{
	int k, x = Q.an - ui_esc(16);

	for (k = 0; k < n; k++) {
		int an = ui_ancho_amp(t[k]) + ui_esc(36);
		ui_control *c;

		x -= an;
		c = ctl(UC_BOTON, ids[k], x, y, an, t[k]);
		c->principal = k == 0;
		c->cancela = k == n - 1;
		x -= ui_esc(10);
	}
}

/* un aviso con «Aceptar» */
static void cuadro_aviso(const char *titulo, const char *t)
{
	int U = lz_ui_alto(), lineas = 1, an = ui_esc(460);
	const char *s;
	static const char *b[] = { "Aceptar" };
	static const int id[] = { 1 };

	for (s = t; *s; s++)
		if (*s == '\n')
			lineas++;
	/* [h64-acerca-de] tan ancho como su renglón más largo (la línea de los derechos, entera) */
	for (s = t; *s;) {
		const char *e = strchr(s, '\n');
		char r[300];
		u32 k = e ? (u32)(e - s) : largo(s);

		copia(r, s, k + 1 < sizeof r ? k + 1 : sizeof r);
		if (lz_ui_ancho(r) + ui_esc(40) > an)
			an = lz_ui_ancho(r) + ui_esc(40);
		s = e ? e + 1 : s + k;
	}
	copia(QT, t, sizeof QT);
	nuevo(titulo, an, ui_esc(20) + lineas * U + ui_esc(20) + ui_alto_control() + ui_esc(16));
	ctl(UC_TEXTO, 0, ui_esc(16), ui_esc(16), an - ui_esc(32), QT);
	botones(b, id, 1, ui_esc(20) + lineas * U + ui_esc(20));
	eq_cuadro(&Q, NULL);
}

/* ---- ir a un sitio ---- */
static u64 firma_carpeta(const char *r)
{
	DIR *d = opendir(r);
	struct dirent *de;
	u64 h = 1469598103934665603ULL;
	int n = 0;

	if (!d)
		return 0;
	while ((de = readdir(d)) && n < 3000) {
		const char *p;

		for (p = de->d_name; *p; p++)
			h = (h ^ (u8)*p) * 1099511628211ULL;
		h = (h ^ 0x2F) * 1099511628211ULL;
		n++;
	}
	closedir(d);
	{
		struct stat st;

		if (!stat(r, &st))
			h ^= (u64)st.st_mtime;
	}
	return h;
}

u64 eq_firma(const char *r)
{
	return firma_carpeta(r);
}

void eq_filtra(pestana *p)
{
	int i, n = 0;
	char foco[300] = "";

	if (p->foco >= 0 && p->foco < p->n_vis && p->vis[p->foco] < p->l.n)
		copia(foco, p->l.e[p->vis[p->foco]].nombre, sizeof foco);
	free(p->vis);
	p->vis = malloc(sizeof(int) * (size_t)(p->l.n + 1));
	if (!p->vis) {
		p->n_vis = 0;
		return;
	}
	for (i = 0; i < p->l.n; i++) {
		entrada *e = &p->l.e[i];

		if (e->oculto && !eq_ocultos)
			continue;
		if (p->lugar != L_BUSCAR && p->filtro[0] && !op_contiene(e->nombre, p->filtro)) {
			e->elegido = 0;
			continue;
		}
		p->vis[n++] = i;
	}
	p->n_vis = n;
	if (p->lugar != L_EQUIPO)
		op_ordena(&p->l, p->vis, n, p->orden, p->desc);
	p->foco = -1;
	for (i = 0; i < n && foco[0]; i++)
		if (!strcmp(p->l.e[p->vis[i]].nombre, foco)) {
			p->foco = i;
			break;
		}
	if (p->foco < 0 && n)
		p->foco = 0;
	if (p->ancla >= n)
		p->ancla = p->foco;
	E.sucio = 1;
}

static void lee_equipo(pestana *p)
{
	int k;

	ls_vacia(&p->l);
	/* los de dentro primero; luego las memorias */
	for (k = 0; k < 2; k++) {
		int i;

		for (i = 0; i < E.nvol; i++) {
			volumen *v = &E.vol[i];
			entrada *e;

			if (v->clase == VO_CASA || v->clase == VO_EFI || v->clase == VO_UNIDAD)
				continue;
			if ((v->clase == VO_USB) != k)
				continue;
			e = ls_nueva(&p->l);
			if (!e)
				return;
			e->nombre = strdup(v->nombre);
			e->ruta = strdup(v->ruta);
			e->carpeta = 1;
			e->clase = K_CARPETA;
			e->tam = v->total;
		}
	}
}

void eq_recarga(pestana *p)
{
	char **antes = NULL, foco[300] = "";
	int n_antes = 0, i;

	if (p->foco >= 0 && p->foco < p->n_vis && p->vis[p->foco] < p->l.n)
		copia(foco, p->l.e[p->vis[p->foco]].nombre, sizeof foco);

	/* lo elegido sigue elegido (por el nombre) */
	for (i = 0; i < p->l.n; i++)
		if (p->l.e[i].elegido) {
			char **x = realloc(antes, sizeof(char *) * (size_t)(n_antes + 1));

			if (!x)
				break;
			antes = x;
			antes[n_antes++] = strdup(p->l.e[i].ruta ? p->l.e[i].ruta : p->l.e[i].nombre);
		}
	p->error = 0;
	p->n_vis = 0;
	switch (p->lugar) {
	case L_CARPETA:
		p->error = op_lee_carpeta(p->ruta, &p->l);
		p->firma = firma_carpeta(p->ruta);
		break;
	case L_EQUIPO:
		lee_equipo(p);
		break;
	case L_PAPELERA:
		pp_lee(&p->l);
		E.papelera_llena = p->l.n > 0;
		break;
	case L_BUSCAR:
		break;
	}
	for (i = 0; i < p->l.n; i++) {
		int k;
		const char *n = p->l.e[i].ruta ? p->l.e[i].ruta : p->l.e[i].nombre;

		for (k = 0; k < n_antes; k++)
			if (!strcmp(antes[k], n))
				p->l.e[i].elegido = 1;
	}
	eq_suelta_rutas(antes, n_antes);
	eq_filtra(p);
	for (i = 0; i < p->n_vis && foco[0]; i++)
		if (!strcmp(p->l.e[p->vis[i]].nombre, foco)) {
			p->foco = i;
			break;
		}
}

static void pon_titulo(void)
{
	char t[300], w[400];

	eq_titulo_lugar(PA, t, sizeof t);
	fmt(w, sizeof w, "%s \xe2\x80\x94 Archivos", t);
	so_titulo(E.v, w);
}

static void previa_quita(void)
{
	free(E.previa_px);
	E.previa_px = NULL;
	free(E.previa_txt);
	E.previa_txt = NULL;
	E.previa_ruta[0] = 0;
}

void eq_ve(pestana *p, int lugar, const char *ruta, int a_historia)
{
	if (p->bu && lugar != L_BUSCAR) {
		bu_para(p->bu);
		p->bu = NULL;
	}
	mi_olvida();
	p->lugar = lugar;
	if (ruta)
		copia(p->ruta, ruta, sizeof p->ruta);
	if (lugar != L_BUSCAR)
		p->filtro[0] = 0;
	if (p == PA && lugar != L_BUSCAR) {
		cm_pon(&E.busca, "");
		if (E.zona == Z_BUSCA || E.zona == Z_RUTA || E.zona == Z_RENOMBRA)
			E.zona = Z_LISTA;
	}
	p->desp = 0;
	p->foco = 0;
	p->ancla = 0;
	p->n_vis = 0;
	ls_vacia(&p->l);
	eq_recarga(p);
	if (a_historia && lugar != L_BUSCAR) {
		if (p->pos_hist < p->n_hist - 1)
			p->n_hist = p->pos_hist + 1;
		if (p->n_hist >= MAX_HIST) {
			memmove(p->hist[0], p->hist[1], sizeof p->hist[0] * (MAX_HIST - 1));
			memmove(p->lug_hist, p->lug_hist + 1, sizeof p->lug_hist[0] * (MAX_HIST - 1));
			p->n_hist--;
		}
		copia(p->hist[p->n_hist], p->ruta, RUTA);
		p->lug_hist[p->n_hist] = lugar;
		p->n_hist++;
		p->pos_hist = p->n_hist - 1;
	}
	previa_quita();
	if (p == PA)
		pon_titulo();
	E.sucio = 1;
	{
		char t[300];

		dice("equipo: lista (%s, %d elementos%s)", lugar == L_CARPETA ? p->ruta : eq_titulo_lugar(p, t, sizeof t), p->n_vis,
		     p->error ? ", con error" : "");
	}
}

void eq_pestana_nueva(int lugar, const char *ruta)
{
	pestana *p;

	if (E.np >= MAX_PEST) {
		eq_avisa(PI_ACERCA, "Ya hay 12 pestañas: cierre alguna antes.");
		return;
	}
	p = calloc(1, sizeof *p);
	if (!p)
		return;
	p->vista = PA ? PA->vista : V_ICONOS;
	p->orden = ORD_NOMBRE;
	E.P[E.np] = p;
	E.pa = E.np++;
	eq_ve(p, lugar, ruta, 1);
}

void eq_pestana_cierra(int k)
{
	pestana *p;

	if (E.np <= 1 || k < 0 || k >= E.np)
		return;
	p = E.P[k];
	if (p->bu)
		bu_para(p->bu);
	ls_vacia(&p->l);
	free(p->vis);
	free(p);
	memmove(&E.P[k], &E.P[k + 1], sizeof(pestana *) * (size_t)(E.np - k - 1));
	E.np--;
	if (E.pa >= E.np || E.pa > k)
		E.pa = E.pa > 0 ? E.pa - 1 : 0;
	pon_titulo();
	E.sucio = 1;
}

void eq_lee_volumenes(void)
{
	volumen antes[MAX_VOL];
	int nantes = E.nvol, i, k;

	memcpy(antes, E.vol, sizeof antes);
	E.nvol = vo_lee(E.vol, MAX_VOL);
	/* lo que se ha ido y lo que ha llegado */
	for (i = 0; i < nantes; i++) {
		for (k = 0; k < E.nvol && strcmp(antes[i].ruta, E.vol[k].ruta); k++)
			;
		if (k == E.nvol) {
			int j;

			dice("equipo: se ha ido %s (%s)", antes[i].ruta, antes[i].nombre);
			for (j = 0; j < E.np; j++)
				if (E.P[j]->lugar != L_EQUIPO && eq_dentro_de(E.P[j]->ruta, antes[i].ruta))
					eq_ve(E.P[j], L_EQUIPO, NULL, 1);
		}
	}
	for (k = 0; k < E.nvol; k++) {
		for (i = 0; i < nantes && strcmp(antes[i].ruta, E.vol[k].ruta); i++)
			;
		if (i == nantes && nantes) {
			char t[300];

			dice("equipo: ha llegado %s (%s, %s)", E.vol[k].ruta, E.vol[k].nombre, E.vol[k].fs);
			if (E.vol[k].clase == VO_USB) {
				fmt(t, sizeof t, "Se ha enchufado «%s» (%s).", E.vol[k].nombre, E.vol[k].fs);
				eq_avisa_boton(PI_USB, t, "Abrir", 100 + k);
			}
		}
	}
	for (k = 0; k < E.np; k++)
		if (E.P[k]->lugar == L_EQUIPO)
			eq_recarga(E.P[k]);
	E.sucio = 1;
}

/* ---- elegir ---- */
void eq_elige_todo(int si)
{
	pestana *p = PA;
	int i;

	for (i = 0; i < p->l.n; i++)
		p->l.e[i].elegido = 0;
	if (si)
		for (i = 0; i < p->n_vis; i++)
			p->l.e[p->vis[i]].elegido = 1;
	E.sucio = 1;
}

void eq_mueve_foco(int nuevo, int mayus, int ctrl)
{
	pestana *p = PA;
	int i, a, b;

	if (!p->n_vis)
		return;
	if (nuevo < 0)
		nuevo = 0;
	if (nuevo >= p->n_vis)
		nuevo = p->n_vis - 1;
	if (mayus) {
		if (p->ancla < 0 || p->ancla >= p->n_vis)
			p->ancla = p->foco >= 0 ? p->foco : nuevo;
		if (!ctrl)
			eq_elige_todo(0);
		a = p->ancla < nuevo ? p->ancla : nuevo;
		b = p->ancla < nuevo ? nuevo : p->ancla;
		for (i = a; i <= b; i++)
			p->l.e[p->vis[i]].elegido = 1;
	} else if (!ctrl) {
		eq_elige_todo(0);
		p->l.e[p->vis[nuevo]].elegido = 1;
		p->ancla = nuevo;
	}
	p->foco = nuevo;
	eq_ve_foco();
	if (E.previa)
		eq_previa_pon();
	E.sucio = 1;
}

int eq_elegidos(char ***rutas)
{
	pestana *p = PA;
	int i, n = 0;
	char **r;

	*rutas = NULL;
	r = calloc((size_t)p->n_vis + 1, sizeof(char *));
	if (!r)
		return 0;
	for (i = 0; i < p->n_vis; i++) {
		entrada *e = &p->l.e[p->vis[i]];
		char x[RUTA];

		if (!e->elegido)
			continue;
		op_ruta_de(p->ruta, e, x);
		r[n++] = strdup(x);
	}
	if (!n && p->foco >= 0 && p->foco < p->n_vis) {
		char x[RUTA];

		op_ruta_de(p->ruta, &p->l.e[p->vis[p->foco]], x);
		r[n++] = strdup(x);
	}
	if (!n) {
		free(r);
		return 0;
	}
	*rutas = r;
	return n;
}

/* ---- abrir ---- */
static const struct {
	const char *prog, *nombre;
} PROGS[] = {
	{ "NOTAS", "Notas (bloc de notas)" }, { "PLUMA", "Pluma (textos)" }, { "CUENTAS", "Cuentas (hojas de cálculo)" },
	{ "NAVEGADOR", "Navegador (páginas, imágenes)" }, { "SONAR", "Sonar (hacer sonar)" }, { NULL, NULL }
};

static int hay_programa(const char *prog)
{
	char r[RUTA];
	const char *d = getenv("EQUIPO_PROGRAMAS");

	if (d && d[0]) {
		fmt(r, sizeof r, "%s/%s", d, prog);
		return !access(r, F_OK);
	}
#ifdef OFI_HISPA64
	fmt(r, sizeof r, "/%s", prog);
	return !access(r, X_OK);
#else
	return 1;
#endif
}

static const char *asociacion_propia(const char *ext)
{
	static char prog[64];
	char r[RUTA], l[200];
	const char *h = getenv("HOME");
	FILE *f;

	if (!h || !ext[0])
		return NULL;
	fmt(r, sizeof r, "%s/.config/equipo/asociaciones.txt", h);
	f = fopen(r, "r");
	if (!f)
		return NULL;
	while (fgets(l, sizeof l, f)) {
		char *e = strchr(l, '='), *z = strchr(l, '\n');

		if (z)
			*z = 0;
		if (e) {
			*e = 0;
			if (iguales_sin_caja(l, ext)) {
				copia(prog, e + 1, sizeof prog);
				fclose(f);
				return prog;
			}
		}
	}
	fclose(f);
	return NULL;
}

static void guarda_asociacion(const char *ext, const char *prog)
{
	char r[RUTA], t[RUTA + 8], l[200], d[RUTA];
	const char *h = getenv("HOME");
	FILE *f, *o;

	if (!h || !ext[0])
		return;
	fmt(d, sizeof d, "%s/.config", h);
	mkdir(d, 0700);
	fmt(d, sizeof d, "%s/.config/equipo", h);
	mkdir(d, 0700);
	fmt(r, sizeof r, "%s/asociaciones.txt", d);
	fmt(t, sizeof t, "%s.nuevo", r);
	o = fopen(t, "w");
	if (!o)
		return;
	f = fopen(r, "r");
	if (f) {
		while (fgets(l, sizeof l, f)) {
			char *e = strchr(l, '=');

			if (e) {
				*e = 0;
				if (iguales_sin_caja(l, ext))
					continue;
				*e = '=';
			}
			fputs(l, o);
		}
		fclose(f);
	}
	fprintf(o, "%s=%s\n", ext, prog);
	if (fclose(o) == 0)
		rename(t, r);
}

static const char *programa_para(const entrada *e)
{
	char ext[8], em[8];
	const char *p;
	int i;

	extension(e->nombre, ext);
	for (i = 0; ext[i]; i++)
		em[i] = (char)(ext[i] >= 'A' && ext[i] <= 'Z' ? ext[i] + 32 : ext[i]);
	em[i] = 0;
	p = asociacion_propia(em);
	if (p && hay_programa(p))
		return p;
	/* (RETRO, 09/12/2026: cada gama abre lo de las anteriores) los documentos
	 * de la Oficina 64 y los de las oficinas de Hispa-Pentium, Hispa-386 y
	 * Hispa-8086, cada uno con su programa de hoy (que los lee y los pasa a
	 * su formato al guardar, sin tocar el original) */
	{
		static const struct { const char *ext, *prog; } t[] = {
			{ "hpre", "PRESENTA" }, { "odp", "PRESENTA" }, { "pptx", "PRESENTA" }, { "pre", "PRESENTA" },
			{ "hpub", "PUBLICA" }, { "pub", "PUBLICA" },
			{ "sqlite", "DATOS" }, { "sqlite3", "DATOS" }, { "db", "DATOS" }, { "bdd", "DATOS" },
			{ "fac", "FACTURAS" }, { "cta", "CUENTAS" }, { "dif", "CUENTAS" }, { NULL, NULL }
		};

		for (i = 0; t[i].ext; i++)
			if (!strcmp(em, t[i].ext) && hay_programa(t[i].prog))
				return t[i].prog;
		/* (el archivo de Facturas de Hispa-386) */
		if (iguales_sin_caja(e->nombre, "FACTURAS.DAT") && hay_programa("FACTURAS"))
			return "FACTURAS";
	}
	if (!strcmp(em, "csv"))
		p = "CUENTAS";
	else
		switch (e->clase) {
		case K_TEXTO:
		case K_CODIGO:
			p = "NOTAS";
			break;
		case K_DOCUMENTO:
			p = "PLUMA";
			break;
		case K_HOJA:
			p = "CUENTAS";
			break;
		case K_WEB:
		case K_IMAGEN:
			p = "NAVEGADOR";
			break;
		case K_MUSICA:
			p = !strcmp(em, "wav") ? "SONAR" : NULL;
			break;
		default:
			p = NULL;
		}
	return p && hay_programa(p) ? p : NULL;
}

/* (EQUIPO /ABRIR RUTA) abrir con lo suyo, sin ventana */
int eq_abre_ruta(const char *r)
{
	entrada e;
	struct stat st;
	const char *n = strrchr(r, '/'), *p;

	if (stat(r, &st))
		return 0;
	if (S_ISDIR(st.st_mode)) {
		eq_lanza("EQUIPO", r);
		return 1;
	}
	memset(&e, 0, sizeof e);
	e.nombre = (char *)(n ? n + 1 : r);
	e.clase = (u8)op_clase(e.nombre, 0);
	p = programa_para(&e);
	if (!p)
		return 0;
	eq_lanza(p, r);
	return 1;
}

void eq_lanza(const char *prog, const char *archivo)
{
	char r[RUTA], a[RUTA + 16];
	char *argv[3];
	pid_t h;
	const char *d = getenv("EQUIPO_PROGRAMAS");

	dice("equipo: abre «%s» con %s", archivo, prog);
	if (d && d[0])
		fmt(r, sizeof r, "%s/%s", d, prog);
	else {
#ifdef OFI_HISPA64
		fmt(r, sizeof r, "/%s", prog);
#else
		return;	/* (en Linux, sin EQUIPO_PROGRAMAS: solo se dice) */
#endif
	}
	if (!strcmp(prog, "NAVEGADOR"))
		fmt(a, sizeof a, "file://%s", archivo);
	else
		copia(a, archivo, sizeof a);
	argv[0] = r;
	argv[1] = a;
	argv[2] = NULL;
	if (posix_spawn(&h, r, NULL, NULL, argv, environ))
		eq_avisa(PI_ACERCA, "No se ha podido abrir el programa.");
}

static entrada *entrada_de(int i)
{
	pestana *p = PA;

	return i >= 0 && i < p->n_vis ? &p->l.e[p->vis[i]] : NULL;
}

void eq_abre_entrada(int i, int otra)
{
	pestana *p = PA;
	entrada *e = entrada_de(i);
	char r[RUTA];
	const char *prog;

	if (!e)
		return;
	op_ruta_de(p->ruta, e, r);
	if (p->lugar == L_PAPELERA) {
		eq_avisa(PI_PAPELERA, "Lo de la Papelera no se abre: restáurelo antes (botón derecho \xe2\x80\xba Restaurar).");
		return;
	}
	if (e->carpeta) {
		/* [h64-ext4] una partición de Linux que no se puede leer: se dice */
		if (p->lugar == L_EQUIPO) {
			int v = vo_de(E.vol, E.nvol, r);

			if (v >= 0 && E.vol[v].no_lee[0]) {
				char t[300];

				fmt(t, sizeof t, "Esta partición (%s) es de Linux y aquí no se puede abrir: %s.", E.vol[v].dispositivo, E.vol[v].no_lee);
				eq_avisa(PI_ACERCA, t);
				return;
			}
		}
		if (otra)
			eq_pestana_nueva(L_CARPETA, r);
		else
			eq_ve(p, L_CARPETA, r, 1);
		return;
	}
	prog = programa_para(e);
	if (prog)
		eq_lanza(prog, r);
	else
		eq_abre_con(i);
}

static int abre_con_i;
static char abre_con_ops[400];
static const char *abre_con_prog[8];
static char abre_con_ext[8];

static void abre_con_hecho(int id)
{
	ui_control *l = ui_control_id(&Q, 2), *c = ui_control_id(&Q, 3);
	entrada *e = entrada_de(abre_con_i);
	char r[RUTA];

	if (id != 1 || !l || !e)
		return;
	if (l->elegida < 0 || !abre_con_prog[l->elegida])
		return;
	if (c && c->marcado)
		guarda_asociacion(abre_con_ext, abre_con_prog[l->elegida]);
	op_ruta_de(PA->ruta, e, r);
	eq_lanza(abre_con_prog[l->elegida], r);
}

void eq_abre_con(int i)
{
	entrada *e = entrada_de(i);
	int k, n = 0, U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(440), y;
	static char cas[120], tit[300];
	static const char *b[] = { "Abrir", "Cancelar" };
	static const int ids[] = { 1, -1 };
	ui_control *c;
	const char *actual;

	if (!e || e->carpeta)
		return;
	abre_con_i = i;
	abre_con_ops[0] = 0;
	for (k = 0; PROGS[k].prog && n < 8; k++)
		if (hay_programa(PROGS[k].prog)) {
			if (n)
				anade(abre_con_ops, "|", sizeof abre_con_ops);
			anade(abre_con_ops, PROGS[k].nombre, sizeof abre_con_ops);
			abre_con_prog[n++] = PROGS[k].prog;
		}
	{
		char ext[8];
		int j;

		extension(e->nombre, ext);
		for (j = 0; ext[j]; j++)
			abre_con_ext[j] = (char)(ext[j] >= 'A' && ext[j] <= 'Z' ? ext[j] + 32 : ext[j]);
		abre_con_ext[j] = 0;
	}
	if (!n) {
		cuadro_aviso("Abrir con", "No hay ningún programa para abrirlo.");
		return;
	}
	fmt(tit, sizeof tit, "Abrir «%s» con\xe2\x80\xa6", e->nombre);
	if (abre_con_ext[0])
		fmt(cas, sizeof cas, "Abrir siempre los .%s con este", abre_con_ext);
	else
		copia(cas, "Abrir siempre los de esta clase con este", sizeof cas);
	nuevo(tit, an, ui_esc(16) + U + ui_esc(8) + n * (U + 2) + ui_esc(12) + H + ui_esc(16) + H + ui_esc(16));
	y = ui_esc(16);
	ctl(UC_ROTULO, 0, ui_esc(16), y, 0, "Elija el programa:");
	y += U + ui_esc(8);
	c = ctl(UC_LISTA, 2, ui_esc(16), y, an - ui_esc(32), NULL);
	c->al = n * (U + 2) + 4;
	c->opciones = abre_con_ops;
	actual = programa_para(e);
	for (k = 0; k < n; k++)
		if (actual && !strcmp(actual, abre_con_prog[k]))
			c->elegida = k;
	y += c->al + ui_esc(12);
	ctl(UC_CASILLA, 3, ui_esc(16), y, an - ui_esc(32), cas);
	y += H + ui_esc(16);
	botones(b, ids, 2, y);
	eq_cuadro(&Q, abre_con_hecho);
	Q.foco = 1;
}

/* ---- copiar, cortar y pegar (por el portapapeles: de una ventana a otra también) ---- */
#define MARCA_PP "x-hispa-archivos\n"

void eq_copia(int cortar)
{
	char **r;
	int n = eq_elegidos(&r), i;
	bufer b = { 0 };
	char t[100];

	if (!n || PA->lugar == L_EQUIPO || PA->lugar == L_PAPELERA)
		return;
	buf_txt(&b, MARCA_PP);
	buf_txt(&b, cortar ? "cortar\n" : "copiar\n");
	for (i = 0; i < n; i++) {
		buf_txt(&b, r[i]);
		buf_c(&b, '\n');
	}
	so_al_portapapeles((const char *)b.d, b.n);
	buf_suelta(&b);
	eq_marca_cortados(cortar ? r : NULL, cortar ? n : 0);
	fmt(t, sizeof t, "%s %d %s", cortar ? "Cortado" : "Copiado", n, n == 1 ? "elemento: péguelo donde quiera (Ctrl+V)." : "elementos: péguelos donde quiera (Ctrl+V).");
	eq_avisa(PI_DOCUMENTOS, t);
	dice("equipo: %s %d al portapapeles", cortar ? "corta" : "copia", n);
	eq_suelta_rutas(r, n);
	E.sucio = 1;
}

static void arranca(int clase, char **de, int n, const char *destino)
{
	trabajo *t;

	if (E.ntr >= MAX_TR) {
		eq_avisa(PI_ACERCA, "Hay demasiadas cosas a la vez: espere a que acabe alguna.");
		return;
	}
	t = tr_empieza(clase, de, n, destino);
	if (!t) {
		eq_avisa(PI_ACERCA, "No se ha podido empezar.");
		return;
	}
	E.tr_t0[E.ntr] = so_tics();
	E.tr[E.ntr++] = t;
	dice("equipo: empieza: %s %d → %s", tr_nombre(t), n, destino ? destino : "");
	E.sucio = 1;
}

void eq_pega(const char *destino)
{
	u32 n;
	char *p = so_del_portapapeles(&n), *s, *z;
	char *rutas[512];
	int nr = 0, cortar;

	if (!destino || !destino[0])
		return;
	if (!p)
		return;
	if (n < largo(MARCA_PP) || strncmp(p, MARCA_PP, largo(MARCA_PP))) {
		so_suelta(p);
		eq_avisa(PI_ACERCA, "En el portapapeles no hay archivos (hay un texto).");
		return;
	}
	s = p + largo(MARCA_PP);
	cortar = !strncmp(s, "cortar\n", 7);
	s = strchr(s, '\n');
	while (s && *++s && nr < 512) {
		z = strchr(s, '\n');
		if (z)
			*z = 0;
		if (*s)
			rutas[nr++] = s;
		s = z;
	}
	if (nr)
		arranca(cortar ? TR_MOVER : TR_COPIAR, rutas, nr, destino);
	if (cortar) {
		so_al_portapapeles("", 0);
		eq_marca_cortados(NULL, 0);
	}
	so_suelta(p);
}

/* ---- la Papelera y borrar ---- */
static char **borrar_r;
static int borrar_n;

static void borrar_hecho(int id)
{
	if (id == 1 && borrar_n)
		arranca(TR_BORRAR, borrar_r, borrar_n, NULL);
	eq_suelta_rutas(borrar_r, borrar_n);
	borrar_r = NULL;
	borrar_n = 0;
}

static void pregunta_borrar(char **r, int n, const char *que)
{
	static char t[600], tit[100];
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(500);
	static const char *b[] = { "Borrar del todo", "Cancelar" };
	static const int ids[] = { 1, -1 };
	const char *nombre = strrchr(r[0], '/');

	borrar_r = r;
	borrar_n = n;
	if (n == 1)
		fmt(t, sizeof t, "¿Borrar «%s» del todo?\nNo se podrá recuperar%s.", nombre ? nombre + 1 : r[0], que);
	else
		fmt(t, sizeof t, "¿Borrar del todo estos %d elementos?\nNo se podrán recuperar%s.", n, que);
	copia(tit, "Borrar del todo", sizeof tit);
	nuevo(tit, an, ui_esc(16) + 2 * U + ui_esc(20) + H + ui_esc(16));
	ctl(UC_TEXTO, 0, ui_esc(16), ui_esc(16), an - ui_esc(32), t);
	botones(b, ids, 2, ui_esc(16) + 2 * U + ui_esc(20));
	eq_cuadro(&Q, borrar_hecho);
	/* (lo de Intro, aquí no: el foco en Cancelar) */
	Q.foco = 1;
}

void eq_papelera(int del_todo)
{
	pestana *p = PA;
	char **r;
	int n;

	if (p->lugar == L_EQUIPO)
		return;
	n = eq_elegidos(&r);
	if (!n)
		return;
	if (p->lugar == L_PAPELERA) {
		/* de la Papelera: del todo (y su .trashinfo, que lo quita pp_lee al no tener archivo) */
		pregunta_borrar(r, n, " (se quita de la Papelera)");
		return;
	}
	if (del_todo) {
		pregunta_borrar(r, n, "");
		return;
	}
	arranca(TR_PAPELERA, r, n, NULL);
	eq_suelta_rutas(r, n);
}

void eq_restaura(void)
{
	pestana *p = PA;
	char *de[512], *inf[512], *a[512];
	int i, n = 0;
	trabajo *t;

	if (p->lugar != L_PAPELERA)
		return;
	for (i = 0; i < p->n_vis && n < 512; i++) {
		entrada *e = &p->l.e[p->vis[i]];

		if (!e->elegido)
			continue;
		de[n] = e->ruta;
		inf[n] = e->info;
		a[n] = e->origen;
		n++;
	}
	if (!n && p->foco >= 0 && p->foco < p->n_vis) {
		entrada *e = &p->l.e[p->vis[p->foco]];

		de[n] = e->ruta;
		inf[n] = e->info;
		a[n] = e->origen;
		n++;
	}
	if (!n || E.ntr >= MAX_TR)
		return;
	t = tr_restaura(de, inf, a, n);
	if (t) {
		E.tr_t0[E.ntr] = so_tics();
		E.tr[E.ntr++] = t;
		dice("equipo: empieza: Restaurando %d", n);
	}
}

static void vaciar_hecho(int id)
{
	char *de[2048];
	int i, n = 0;
	lista l = { 0 };

	if (id != 1)
		return;
	pp_lee(&l);
	for (i = 0; i < l.n && n < 2048; i++)
		de[n++] = l.e[i].ruta;
	if (n)
		arranca(TR_VACIAR, de, n, NULL);
	/* los .trashinfo, ya (el trabajo borra lo de files/) */
	for (i = 0; i < l.n; i++)
		if (l.e[i].info)
			unlink(l.e[i].info);
	ls_vacia(&l);
}

void eq_vacia_papelera(void)
{
	static char t[300];
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(500);
	static const char *b[] = { "Vaciar", "Cancelar" };
	static const int ids[] = { 1, -1 };
	lista l = { 0 };
	int n = pp_lee(&l);

	ls_vacia(&l);
	if (!n) {
		eq_avisa(PI_PAPELERA, "La Papelera ya está vacía.");
		return;
	}
	fmt(t, sizeof t, "¿Vaciar la Papelera? Se borran del todo %d %s.\nNo se podrán recuperar.", n, n == 1 ? "elemento" : "elementos");
	nuevo("Vaciar la Papelera", an, ui_esc(16) + 2 * U + ui_esc(20) + H + ui_esc(16));
	ctl(UC_TEXTO, 0, ui_esc(16), ui_esc(16), an - ui_esc(32), t);
	botones(b, ids, 2, ui_esc(16) + 2 * U + ui_esc(20));
	eq_cuadro(&Q, vaciar_hecho);
	Q.foco = 1;
}

/* ---- cambiar el nombre ---- */
void eq_renombra_empieza(int i)
{
	pestana *p = PA;
	entrada *e = entrada_de(i);
	const char *punto;

	if (!e || p->lugar == L_EQUIPO || p->lugar == L_PAPELERA)
		return;
	E.zona = Z_RENOMBRA;
	E.renombra_i = i;
	cm_pon(&E.renombra, e->nombre);
	E.renombra.foco = 1;
	E.renombra.ancla = 0;
	punto = strrchr(e->nombre, '.');
	if (!e->carpeta && punto && punto != e->nombre)
		E.renombra.cur = (int)(punto - e->nombre);
	E.sucio = 1;
	dice("equipo: cambia el nombre de «%s»", e->nombre);
}

static void apunta_deshacer(int clase, char **de, char **a, int n)
{
	deshacer *d;
	int i;

	if (n <= 0)
		return;
	if (E.ndh >= MAX_DESHACER) {
		eq_suelta_rutas(E.dh[0].de, E.dh[0].n);
		eq_suelta_rutas(E.dh[0].a, E.dh[0].n);
		memmove(&E.dh[0], &E.dh[1], sizeof(deshacer) * (MAX_DESHACER - 1));
		E.ndh--;
	}
	d = &E.dh[E.ndh++];
	d->clase = clase;
	d->n = n;
	d->de = calloc((size_t)n, sizeof(char *));
	d->a = calloc((size_t)n, sizeof(char *));
	for (i = 0; i < n; i++) {
		d->de[i] = strdup(de[i] ? de[i] : "");
		d->a[i] = strdup(a[i] ? a[i] : "");
	}
}

static void elige_ruta(const char *r)
{
	pestana *p = PA;
	int i;

	for (i = 0; i < p->n_vis; i++) {
		char x[RUTA];

		op_ruta_de(p->ruta, &p->l.e[p->vis[i]], x);
		if (!strcmp(x, r)) {
			eq_elige_todo(0);
			p->l.e[p->vis[i]].elegido = 1;
			p->foco = p->ancla = i;
			eq_ve_foco();
			return;
		}
	}
}

void eq_renombra_acaba(int vale)
{
	pestana *p = PA;
	entrada *e = entrada_de(E.renombra_i);
	const char *por_que;
	char de[RUTA], a[RUTA];

	E.zona = Z_LISTA;
	E.sucio = 1;
	if (!vale || !e || !strcmp(E.renombra.t, e->nombre))
		return;
	if (!op_nombre_vale(E.renombra.t, &por_que)) {
		eq_avisa(PI_ACERCA, por_que);
		return;
	}
	op_ruta_de(p->ruta, e, de);
	{
		char dir[RUTA];

		if (!op_arriba(de, dir))
			copia(dir, "/", sizeof dir);
		op_une(dir, E.renombra.t, a);
	}
	if (!access(a, F_OK) && strcasecmp(de, a)) {
		eq_avisa(PI_ACERCA, "Ya hay uno con ese nombre en esta carpeta.");
		return;
	}
	if (rename(de, a)) {
		char t[400];

		fmt(t, sizeof t, "No se ha podido cambiar el nombre: %s.", op_error(errno));
		eq_avisa(PI_ACERCA, t);
		return;
	}
	{
		char *x[1] = { de }, *y[1] = { a };

		apunta_deshacer(D_RENOMBRAR, x, y, 1);
	}
	dice("equipo: renombrado «%s» → «%s»", de, a);
	eq_recarga(p);
	elige_ruta(a);
}

void eq_carpeta_nueva(int archivo)
{
	pestana *p = PA;
	char n[300], r[RUTA];

	if (p->lugar != L_CARPETA)
		return;
	op_nombre_libre(p->ruta, archivo ? "Documento nuevo.txt" : "Carpeta nueva", n, NULL);
	op_une(p->ruta, n, r);
	if (archivo) {
		int fd = open(r, O_WRONLY | O_CREAT | O_EXCL, 0644);

		if (fd < 0) {
			char t[300];

			fmt(t, sizeof t, "No se ha podido crear: %s.", op_error(errno));
			eq_avisa(PI_ACERCA, t);
			return;
		}
		close(fd);
	} else if (mkdir(r, 0755)) {
		char t[300];

		fmt(t, sizeof t, "No se ha podido crear la carpeta: %s.", op_error(errno));
		eq_avisa(PI_ACERCA, t);
		return;
	}
	{
		char *x[1] = { r };

		apunta_deshacer(D_CARPETA_NUEVA, x, x, 1);
	}
	dice("equipo: nuevo «%s»", r);
	if (p->filtro[0]) {
		p->filtro[0] = 0;
		cm_pon(&E.busca, "");
	}
	eq_recarga(p);
	elige_ruta(r);
	eq_renombra_empieza(p->foco);
}

/* ---- deshacer ---- */
void eq_deshace(void)
{
	deshacer *d;
	int i, mal = 0;
	char t[300];

	if (!E.ndh) {
		eq_avisa(PI_ACERCA, "No hay nada que deshacer.");
		return;
	}
	d = &E.dh[--E.ndh];
	switch (d->clase) {
	case D_RENOMBRAR:
	case D_MOVER: {
		char *otro_de[256];
		char dir[RUTA];
		int k = 0;

		for (i = d->n - 1; i >= 0; i--)
			if (rename(d->a[i], d->de[i])) {
				if (errno == EXDEV && k < 256)
					otro_de[k++] = d->a[i];
				else
					mal++;
			}
		if (k && op_arriba(d->de[0], dir))
			arranca(TR_MOVER, otro_de, k, dir);
		fmt(t, sizeof t, d->clase == D_RENOMBRAR ? "Deshecho: el nombre vuelve a ser el de antes." : "Deshecho: %d %s a donde estaba.", d->n,
		    d->n == 1 ? "vuelve" : "vuelven");
		break;
	}
	case D_PAPELERA:
		for (i = 0; i < d->n; i++) {
			char info[RUTA], dir[RUTA], pp[RUTA];
			const char *n = strrchr(d->a[i], '/');

			if (rename(d->a[i], d->de[i])) {
				mal++;
				continue;
			}
			/* el .trashinfo: …/Trash/files/X -> …/Trash/info/X.trashinfo */
			if (n && op_arriba(d->a[i], dir) && op_arriba(dir, pp)) {
				fmt(info, sizeof info, "%s/info/%s.trashinfo", pp, n + 1);
				unlink(info);
			}
		}
		fmt(t, sizeof t, "Deshecho: %d %s de la Papelera.", d->n - mal, d->n - mal == 1 ? "vuelve" : "vuelven");
		break;
	case D_COPIAR:
		arranca(TR_PAPELERA, d->a, d->n, NULL);
		fmt(t, sizeof t, "Deshecho: las copias, a la Papelera.");
		break;
	case D_CARPETA_NUEVA:
		for (i = 0; i < d->n; i++) {
			struct stat st;

			if (!stat(d->a[i], &st) && (S_ISDIR(st.st_mode) ? rmdir(d->a[i]) : (st.st_size ? -1 : unlink(d->a[i]))))
				mal++;
		}
		copia(t, mal ? "No se ha deshecho: ya tiene algo dentro." : "Deshecho: ya no está lo nuevo.", sizeof t);
		break;
	default:
		t[0] = 0;
	}
	if (mal && d->clase != D_CARPETA_NUEVA)
		fmt(t + largo(t), sizeof t - largo(t), " (%d no se ha podido)", mal);
	eq_suelta_rutas(d->de, d->n);
	eq_suelta_rutas(d->a, d->n);
	eq_avisa(PI_ACTUALIZA, t);
	for (i = 0; i < E.np; i++)
		if (E.P[i]->lugar == L_CARPETA || E.P[i]->lugar == L_PAPELERA)
			eq_recarga(E.P[i]);
	E.papelera_llena = pp_hay_algo();
}

/* ---- soltar lo arrastrado ---- */
static int destino_de(sitio s, char *d)
{
	pestana *p = PA;

	switch (s.que) {
	case EN_ENTRADA: {
		entrada *e = entrada_de(s.cual);

		if (!e || !e->carpeta || e->elegido)
			return 0;
		op_ruta_de(p->ruta, e, d);
		return 1;
	}
	case EN_LATERAL:
		if (s.cual >= 100) {
			copia(d, E.vol[s.cual - 100].ruta, RUTA);
			return 1;
		}
		if (s.cual == S_PAPELERA) {
			copia(d, "papelera", RUTA);
			return 2;
		}
		return eq_sitio_ruta(s.cual, d);
	case EN_MIGA: {
		const char *r = eq_miga_ruta(s.cual);

		if (!r)
			return 0;
		copia(d, r, RUTA);
		return 1;
	}
	case EN_PESTANA:
		if (s.cual == E.pa || E.P[s.cual]->lugar != L_CARPETA)
			return E.P[s.cual]->lugar == L_PAPELERA && s.cual != E.pa ? 2 : 0;
		copia(d, E.P[s.cual]->ruta, RUTA);
		return 1;
	}
	return 0;
}

static dev_t disp(const char *r)
{
	struct stat st;

	return stat(r, &st) ? (dev_t)-1 : st.st_dev;
}

int eq_soltar_copia(void)
{
	char d[RUTA];
	int k = destino_de(E.soltar, d);

	if (k == 2)
		return 0;
	if (k != 1)
		return 0;
	if (so_control() || (E.pulsado_mods & SO_CON_CONTROL))
		return 1;
	/* (como en Windows: a otro disco se copia; en el mismo, se mueve) */
	{
		const char *o = PA->lugar == L_CARPETA ? PA->ruta : "/";

		return disp(d) != disp(o) || vo_de(E.vol, E.nvol, d) != vo_de(E.vol, E.nvol, o);
	}
}

int eq_puede_soltar(sitio s)
{
	char d[RUTA];

	return PA->lugar != L_EQUIPO && PA->lugar != L_PAPELERA && destino_de(s, d) != 0;
}

void eq_suelta_en(sitio s, int copiar)
{
	char d[RUTA], **r;
	int k = destino_de(s, d), n;

	if (!k || PA->lugar == L_EQUIPO || PA->lugar == L_PAPELERA)
		return;
	n = eq_elegidos(&r);
	if (!n)
		return;
	if (k == 2)
		arranca(TR_PAPELERA, r, n, NULL);
	else
		arranca(copiar ? TR_COPIAR : TR_MOVER, r, n, d);
	eq_suelta_rutas(r, n);
}

/* ---- expulsar ---- */
/* el aparato de un volumen: «usb0p2» -> «usb0» */
static void disp_base(const char *d, char *b)
{
	int n = (int)strlen(d), k = n;

	copia(b, d, 64);
	while (k > 0 && d[k - 1] >= '0' && d[k - 1] <= '9')
		k--;
	if (k > 0 && k < n && d[k - 1] == 'p' && k - 1 > 0 && d[k - 2] >= '0' && d[k - 2] <= '9')
		b[k - 1] = 0;
}

void eq_expulsa(int k)
{
	volumen v;
	int i, e;
	char t[400];

	if (k < 0 || k >= E.nvol)
		return;
	v = E.vol[k];
	for (i = 0; i < E.ntr; i++)
		if (!tr_acabado(E.tr[i])) {
			fmt(t, sizeof t, "Espere a que acabe lo que se está haciendo antes de expulsar «%s».", v.nombre);
			eq_avisa(PI_ACERCA, t);
			return;
		}
	/* las pestañas que lo miran, a Equipo (y sin buscar dentro) */
	for (i = 0; i < E.np; i++)
		if (E.P[i]->lugar != L_EQUIPO && E.P[i]->lugar != L_PAPELERA && eq_dentro_de(E.P[i]->ruta, v.ruta))
			eq_ve(E.P[i], L_EQUIPO, NULL, 1);
	previa_quita();
	mi_olvida();
	/* (una memoria con varios volúmenes, /usb0p1 y /usb0p2: se expulsan
	 * todos; el núcleo la para con el último) */
	{
		char base[64], b2[64];
		int j, otros = 0;

		disp_base(v.dispositivo, base);
		e = 0;
		for (j = 0; j < E.nvol && !e; j++) {
			disp_base(E.vol[j].dispositivo, b2);
			if (j != k && !strcmp(base, b2) && E.vol[j].clase == VO_USB) {
				for (i = 0; i < E.np; i++)
					if (E.P[i]->lugar == L_CARPETA && eq_dentro_de(E.P[i]->ruta, E.vol[j].ruta))
						eq_ve(E.P[i], L_EQUIPO, NULL, 1);
				e = vo_expulsa(&E.vol[j]);
				otros++;
			}
		}
		if (!e)
			e = vo_expulsa(&v);
		(void)otros;
	}
	if (!e) {
		fmt(t, sizeof t, "Ya se puede quitar «%s» con seguridad.", v.nombre);
		eq_avisa(PI_USB, t);
		dice("equipo: expulsado %s", v.ruta);
	} else if (e == EBUSY) {
		fmt(t, sizeof t, "No se puede expulsar «%s»: hay algo abierto dentro (un documento, una carpeta en otro programa). Ciérrelo y pruebe otra vez.", v.nombre);
		eq_avisa(PI_ACERCA, t);
		dice("equipo: no se expulsa %s: ocupado", v.ruta);
	} else {
		fmt(t, sizeof t, "No se puede expulsar «%s»: %s.", v.nombre, op_error(e));
		eq_avisa(PI_ACERCA, t);
		dice("equipo: no se expulsa %s: %s", v.ruta, op_error(e));
	}
	eq_lee_volumenes();
}

/* ---- las propiedades ---- */
static medida *prop_m;
static char prop_txt[1600];
static char prop_tit[300];
static char **prop_r;
static int prop_n, prop_vol;
static char prop_base[1200];

static void prop_texto(void)
{
	char a[64], b[64];

	copia(prop_txt, prop_base, sizeof prop_txt);
	if (prop_m) {
		pz_tamano(prop_m->octetos, a, sizeof a);
		snprintf(b, sizeof b, "%llu", (unsigned long long)prop_m->octetos);
		fmt(prop_txt + largo(prop_txt), sizeof prop_txt - largo(prop_txt), "Tamaño:  %s (%s octetos)%s\nContiene:  %u archivos y %u carpetas",
		    a, b, prop_m->acabado ? "" : " \xe2\x80\x94 midiendo\xe2\x80\xa6", prop_m->archivos, prop_m->carpetas);
	}
}

void eq_props_al_dia(void)
{
	if (E.cuadro == &Q && prop_m && Q.titulo == prop_tit) {
		static u32 antes;
		u32 ahora = prop_m->archivos + prop_m->carpetas + (u32)prop_m->acabado;

		if (ahora != antes) {
			antes = ahora;
			prop_texto();
			E.sucio = 1;
		}
	}
}

static void prop_pinta_uso(void *u, lienzo *l, const ui_control *c, int x, int y)
{
	volumen *v = &E.vol[prop_vol];
	int uso;

	(void)u;
	if (prop_vol < 0 || prop_vol >= E.nvol || !v->total)
		return;
	uso = (int)((v->total - v->libre) * 1000 / v->total);
	lz_rect(l, x, y, c->an, c->al, UI_FONDO2);
	pz_progreso(l, x + 2, y + 2, c->an - 4, c->al - 4, uso);
}

static void prop_hecho(int id)
{
	me_para(prop_m);
	prop_m = NULL;
	eq_suelta_rutas(prop_r, prop_n);
	prop_r = NULL;
	if (id == 2)
		eq_expulsa(prop_vol);
}

static void propiedades_de(int i, char **rutas, int nrutas)
{
	pestana *p = PA;
	entrada *e = i >= 0 ? entrada_de(i) : NULL;
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(540), lineas, y, k;
	char t[400], a[64], b[64];
	static const char *b1[] = { "Cerrar" };
	static const int i1[] = { 1 };
	static const char *b2[] = { "Cerrar", "Expulsar" };
	static const int i2[] = { 1, 2 };
	const char *s;
	int es_vol = 0;
	ui_control *c;

	if (E.cuadro) {
		eq_suelta_rutas(rutas, nrutas);
		return;
	}
	me_para(prop_m);
	prop_m = NULL;
	prop_base[0] = 0;
	prop_vol = -1;
	if (p->lugar == L_EQUIPO && e) {
		volumen *v;

		prop_vol = vo_de(E.vol, E.nvol, e->ruta);
		if (prop_vol < 0)
			return;
		v = &E.vol[prop_vol];
		es_vol = 1;
		fmt(prop_tit, sizeof prop_tit, "Propiedades de «%s»", v->nombre);
		pz_tamano(v->total - v->libre, a, sizeof a);
		pz_tamano(v->libre, b, sizeof b);
		pz_tamano(v->total, t, sizeof t);
		fmt(prop_base, sizeof prop_base,
		    "Nombre:  %s\nEtiqueta:  %s\nSistema de archivos:  %s\nDispositivo:  %s (%s)\nEstá en:  %s\n%s\n\nUsado:  %s\nLibre:  %s\nTotal:  %s",
		    v->nombre, v->etiqueta[0] ? v->etiqueta : "(sin etiqueta)", v->fs, v->dispositivo,
		    v->clase == VO_USB ? "memoria USB o tarjeta: se puede expulsar" : "disco de este equipo", v->ruta,
		    v->no_lee[0] ? "No se puede leer" : v->sin_cerrar ? "De solo leer (Linux no lo cerró bien: puede faltar lo último que se escribió)"
		    : !strncmp(v->fs, "ext", 3) ? "De solo leer (los discos de Linux, aquí, solo se leen)"
		    : v->solo_leer ? "De solo leer" : "Se puede leer y escribir", a, b, t);
		if (v->no_lee[0])
			fmt(prop_base, sizeof prop_base, "Nombre:  %s\nSistema de archivos:  Linux\nDispositivo:  %s\nNo se puede leer:  %s\n\nTotal:  %s",
			    v->nombre, v->dispositivo, v->no_lee, t);
	} else {
		char **r = rutas;
		int n = nrutas;
		struct stat st;

		if (!n)
			return;
		prop_r = r;
		prop_n = n;
		if (n == 1 && !lstat(r[0], &st)) {
			const char *nom = strrchr(r[0], '/');
			char dir[RUTA], f[64], ext[8];

			nom = nom ? nom + 1 : r[0];
			if (!op_arriba(r[0], dir))
				copia(dir, "/", sizeof dir);
			fmt(prop_tit, sizeof prop_tit, "Propiedades de «%s»", nom);
			pz_fecha(st.st_mtime, f, sizeof f);
			extension(nom, ext);
			fmt(prop_base, sizeof prop_base, "Nombre:  %s\nClase:  %s\nDónde:  %s\nModificado:  %s\nPermisos:  %s\n", nom,
			    op_clase_nombre(op_clase(nom, S_ISDIR(st.st_mode)), nom), dir, f,
			    access(r[0], W_OK) ? "solo leer" : "se puede leer y escribir");
			if (p->lugar == L_PAPELERA && e && e->origen) {
				pz_fecha(e->borrado, f, sizeof f);
				fmt(prop_base + largo(prop_base), sizeof prop_base - largo(prop_base), "Estaba en:  %s\nA la Papelera:  %s\n", e->origen, f);
			}
			if (!S_ISDIR(st.st_mode) && op_clase(nom, 0) == K_IMAGEN) {
				int fd = open(r[0], O_RDONLY), ian, ial;
				u8 cab[65536];
				ssize_t m;

				if (fd >= 0) {
					m = read(fd, cab, sizeof cab);
					close(fd);
					if (m > 0 && imagen_mide(cab, (u32)m, &ian, &ial))
						fmt(prop_base + largo(prop_base), sizeof prop_base - largo(prop_base), "Imagen:  %d \xc3\x97 %d puntos\n", ian, ial);
				}
			}
		} else {
			fmt(prop_tit, sizeof prop_tit, "Propiedades de %d elementos", n);
			fmt(prop_base, sizeof prop_base, "Elegidos:  %d\nEn:  %s\n", n, p->lugar == L_CARPETA ? p->ruta : "(varios sitios)");
		}
		prop_m = me_empieza(r, n);
	}
	prop_texto();
	lineas = 1;
	for (s = prop_txt; *s; s++)
		if (*s == '\n')
			lineas++;
	if (prop_m)
		lineas += 0;
	y = ui_esc(16) + (lineas + 1) * U + ui_esc(16);
	nuevo(prop_tit, an, y + (es_vol ? ui_esc(26) : 0) + H + ui_esc(16));
	ctl(UC_TEXTO, 0, ui_esc(16), ui_esc(16), an - ui_esc(32), prop_txt);
	if (es_vol) {
		c = ctl(UC_MUESTRA, 0, ui_esc(16), y - ui_esc(6), an - ui_esc(32), NULL);
		c->al = ui_esc(20);
		Q.pinta_extra = prop_pinta_uso;
		y += ui_esc(26);
	}
	if (es_vol && E.vol[prop_vol].clase == VO_USB)
		botones(b2, i2, 2, y);
	else
		botones(b1, i1, 1, y);
	for (k = 0; k < Q.n; k++)
		if (Q.c[k].tipo == UC_BOTON && Q.c[k].id == 1)
			Q.c[k].cancela = 1;
	eq_cuadro(&Q, prop_hecho);
}

void eq_propiedades(int i)
{
	char **r = NULL;
	int n = 0;

	if (PA->lugar != L_EQUIPO) {
		n = eq_elegidos(&r);
		if (!n)
			return;
	}
	propiedades_de(i, r, n);
}

/* ---- la vista previa ---- */
void eq_previa_pon(void)
{
	pestana *p = PA;
	entrada *e = entrada_de(p->foco);
	char r[RUTA];

	if (!E.previa || !e || p->lugar == L_EQUIPO) {
		previa_quita();
		return;
	}
	op_ruta_de(p->ruta, e, r);
	if (!strcmp(r, E.previa_ruta))
		return;
	previa_quita();
	copia(E.previa_ruta, r, sizeof E.previa_ruta);
	if (e->carpeta)
		return;
	if (e->clase == K_IMAGEN)
		mi_pide(r, 512);
	else if (e->clase == K_TEXTO || e->clase == K_CODIGO || (e->clase == K_HOJA && iguales_sin_caja(strrchr(e->nombre, '.') ? strrchr(e->nombre, '.') : "", ".csv"))) {
		int fd = open(r, O_RDONLY);

		if (fd >= 0) {
			char *t = malloc(4097);
			ssize_t n = t ? read(fd, t, 4096) : -1;

			close(fd);
			if (n >= 0) {
				t[n] = 0;
				E.previa_txt = t;
			} else
				free(t);
		}
	}
	E.sucio = 1;
}

/* ---- las preguntas de los trabajos y lo acabado ---- */
static trabajo *preg_t;

static void pregunta_hecha(int id)
{
	ui_control *c = ui_control_id(&Q, 9);
	int todos = c && c->marcado;

	if (!preg_t)
		return;
	if (id < 0)
		id = RESP_CANCELAR;
	tr_responde(preg_t, id, todos);
	preg_t = NULL;
	E.preguntando = NULL;
}

static void abre_pregunta(trabajo *t)
{
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(560), y;
	char a[64], b[64], fa[64], fb[64];

	preg_t = t;
	E.preguntando = t;
	pthread_mutex_lock(&t->m);
	if (t->pregunta == PREG_EXISTE) {
		static const char *bt[] = { "Reemplazar", "Mantener los dos", "Saltar", "Cancelar" };
		static const int id[] = { RESP_REEMPLAZAR, RESP_LOS_DOS, RESP_SALTAR, RESP_CANCELAR };

		pz_tamano(t->preg_tam_viejo, a, sizeof a);
		pz_tamano(t->preg_tam_nuevo, b, sizeof b);
		pz_fecha(t->preg_fecha_viejo, fa, sizeof fa);
		pz_fecha(t->preg_fecha_nuevo, fb, sizeof fb);
		fmt(QT, sizeof QT, "Ya hay uno llamado «%s» ahí.\n\nEl que hay:  %s, modificado %s\nEl que llega:  %s, modificado %s", t->preg_nombre, a, fa, b, fb);
		pthread_mutex_unlock(&t->m);
		nuevo("¿Reemplazar?", an, ui_esc(16) + 4 * U + ui_esc(16) + H + ui_esc(12) + H + ui_esc(16));
		ctl(UC_TEXTO, 0, ui_esc(16), ui_esc(16), an - ui_esc(32), QT);
		y = ui_esc(16) + 4 * U + ui_esc(16);
		ctl(UC_CASILLA, 9, ui_esc(16), y, an - ui_esc(32), "Hacer lo mismo con los demás");
		y += H + ui_esc(12);
		botones(bt, id, 4, y);
	} else {
		static const char *bt[] = { "Borrar del todo", "Saltar", "Cancelar" };
		static const int id[] = { RESP_BORRAR, RESP_SALTAR, RESP_CANCELAR };

		fmt(QT, sizeof QT, "«%s» no se puede mandar a la Papelera\n(el disco es de solo leer o no tiene sitio para ella).\n¿Borrarlo del todo? No se podrá recuperar.", t->preg_nombre);
		pthread_mutex_unlock(&t->m);
		nuevo("Sin Papelera", an, ui_esc(16) + 3 * U + ui_esc(16) + H + ui_esc(12) + H + ui_esc(16));
		ctl(UC_TEXTO, 0, ui_esc(16), ui_esc(16), an - ui_esc(32), QT);
		y = ui_esc(16) + 3 * U + ui_esc(16);
		ctl(UC_CASILLA, 9, ui_esc(16), y, an - ui_esc(32), "Hacer lo mismo con los demás");
		y += H + ui_esc(12);
		botones(bt, id, 3, y);
	}
	eq_cuadro(&Q, pregunta_hecha);
	if (t->pregunta == PREG_SIN_PAPELERA)
		Q.foco = Q.n - 2;	/* (Intro no borra: el foco en «Saltar») */
}

void eq_trabajos(void)
{
	int i, k;

	for (i = 0; i < E.ntr; i++) {
		trabajo *t = E.tr[i];

		if (t->pregunta != PREG_NADA && !E.cuadro && !E.preguntando) {
			abre_pregunta(t);
			return;
		}
		if (!tr_acabado(t))
			continue;
		/* acabado: lo de deshacer, el aviso y las listas al día */
		{
			char aviso[500];
			int fase = t->fase;

			if (t->n_h && (t->clase == TR_MOVER || t->clase == TR_PAPELERA || t->clase == TR_COPIAR))
				apunta_deshacer(t->clase == TR_MOVER ? D_MOVER : t->clase == TR_PAPELERA ? D_PAPELERA : D_COPIAR, t->h_de, t->h_a, t->n_h);
			if (t->error[0]) {
				if (t->errores > 1)
					fmt(aviso, sizeof aviso, "%s (y %d más que no se han podido)", t->error, t->errores - 1);
				else
					copia(aviso, t->error, sizeof aviso);
				eq_avisa(PI_ACERCA, aviso);
			} else if (fase == TF_CANCELADO)
				eq_avisa(PI_CERRAR, "Cancelado: lo hecho hasta ahora se queda (Ctrl+Z lo deshace).");
			else if (t->clase == TR_PAPELERA) {
				fmt(aviso, sizeof aviso, "%u %s a la Papelera.", t->arch_hechos, t->arch_hechos == 1 ? "elemento enviado" : "elementos enviados");
				eq_avisa_boton(PI_PAPELERA, aviso, "Deshacer", 1);
			} else if (t->clase == TR_RESTAURAR) {
				fmt(aviso, sizeof aviso, "%u %s a donde estaba.", t->arch_hechos, t->arch_hechos == 1 ? "elemento vuelve" : "elementos vuelven");
				eq_avisa(PI_PAPELERA, aviso);
			}
			{
				char oc[32];

				snprintf(oc, sizeof oc, "%llu", (unsigned long long)t->hecho);
				dice("equipo: hecho: %s (%s; %u de %u, %s octetos; %d errores)", tr_nombre(t),
				     fase == TF_HECHO ? "bien" : fase == TF_CANCELADO ? "cancelado" : "con errores", t->arch_hechos, t->arch_total,
				     oc, t->errores);
			}
			for (k = 0; k < E.np; k++)
				if (E.P[k]->lugar == L_CARPETA || E.P[k]->lugar == L_PAPELERA)
					eq_recarga(E.P[k]);
			if (t->ultimo[0] && PA->lugar == L_CARPETA)
				elige_ruta(t->ultimo);
			E.papelera_llena = pp_hay_algo();
			eq_lee_volumenes();
		}
		tr_suelta(t);
		memmove(&E.tr[i], &E.tr[i + 1], sizeof(trabajo *) * (size_t)(E.ntr - i - 1));
		memmove(&E.tr_t0[i], &E.tr_t0[i + 1], sizeof(u32) * (size_t)(E.ntr - i - 1));
		E.ntr--;
		i--;
		E.sucio = 1;
	}
	/* lo que va saliendo al buscar */
	for (i = 0; i < E.np; i++) {
		pestana *p = E.P[i];

		if (p->lugar == L_BUSCAR && p->bu) {
			int antes = p->l.n, nuevos = 0, acabado = p->bu->acabado;

			pthread_mutex_lock(&p->bu->m);
			while (p->l.n < p->bu->hallado.n) {
				entrada *o = &p->bu->hallado.e[p->l.n], *e = ls_nueva(&p->l);

				if (!e)
					break;
				*e = *o;
				e->nombre = strdup(o->nombre);
				e->ruta = strdup(o->ruta);
				e->origen = o->origen ? strdup(o->origen) : NULL;
				e->mini = NULL;
				nuevos++;
			}
			pthread_mutex_unlock(&p->bu->m);
			if (nuevos || (acabado && !p->bu_visto)) {
				eq_filtra(p);
				if (acabado && !p->bu_visto) {
					p->bu_visto = 1;
					dice("equipo: buscar «%s»: %d hallados (%u carpetas)", p->filtro, p->l.n, p->bu->carpetas);
				}
				E.sucio = 1;
			}
			(void)antes;
		}
	}
	/* las miniaturas hechas */
	{
		char r[RUTA];
		u32 *px;
		int an, al, hay = 0;

		while (mi_toma(r, &px, &an, &al)) {
			int usado = 0;

			if (E.previa && !strcmp(r, E.previa_ruta) && an > 128) {
				free(E.previa_px);
				E.previa_px = px;
				E.previa_an = an;
				E.previa_al = al;
				hay = 1;
				continue;
			}
			for (k = 0; k < E.np && !usado; k++) {
				pestana *p = E.P[k];

				for (i = 0; i < p->l.n; i++) {
					entrada *e = &p->l.e[i];
					char x[RUTA];

					if (e->mini_est != 1)
						continue;
					op_ruta_de(p->ruta, e, x);
					if (strcmp(x, r))
						continue;
					if (px && !usado) {
						e->mini = px;
						e->mini_an = (u16)an;
						e->mini_al = (u16)al;
						e->mini_est = 2;
						usado = 1;
					} else
						e->mini_est = 3;
					hay = 1;
					break;
				}
			}
			if (!usado)
				free(px);
		}
		if (hay)
			E.sucio = 1;
	}
	eq_props_al_dia();
}

/* ---- los menús ---- */
void eq_menu_contexto(int x, int y, int i)
{
	pestana *p = PA;
	entrada *e = entrada_de(i);
	u32 grises = 0;
	char t[600];

	E.menu_i = i;
	if (p->lugar == L_EQUIPO) {
		int v;

		if (!e)
			return;
		v = vo_de(E.vol, E.nvol, e->ruta);
		E.menu_vol = v;
		/* (Formatear lo hará el programa FORMATEAR, si está en la unidad) */
		if (v < 0 || E.vol[v].clase != VO_USB)
			grises |= 2;
		if (!hay_programa("FORMATEAR"))
			grises |= 8;
		/* [h64-ext4] una partición de Linux que no se puede leer: solo sus propiedades */
		if (E.menu_vol >= 0 && E.vol[E.menu_vol].no_lee[0])
			grises |= 1 | 2 | 4 | 8;
		so_menu(E.v, x, y, "Abrir|Expulsar|Abrir en una pestaña nueva|Formatear\xe2\x80\xa6|-|Propiedades", grises, M_VOLUMEN);
		return;
	}
	if (p->lugar == L_PAPELERA) {
		if (!e) {
			so_menu(E.v, x, y, "Vaciar la Papelera", p->n_vis ? 0 : 1, M_PAPELERA);
			return;
		}
		so_menu(E.v, x, y, "Restaurar|Borrar del todo|-|Propiedades", 0, M_PAPELERA + 0x10);
		return;
	}
	if (!e) {
		u32 n;
		char *pp = so_del_portapapeles(&n);
		int hay = pp && n > largo(MARCA_PP) && !strncmp(pp, MARCA_PP, largo(MARCA_PP));

		so_suelta(pp);
		if (!hay)
			grises |= 4;
		if (p->lugar != L_CARPETA)
			grises |= 1 | 2 | 4;
		fmt(t, sizeof t, "Carpeta nueva|Documento de texto nuevo|Pegar|-|Ordenar por\xe2\x80\xa6|%s los ocultos|-|Propiedades de la carpeta",
		    eq_ocultos ? "No ver" : "Ver");
		so_menu(E.v, x, y, t, grises, M_VACIO);
		return;
	}
	if (e->carpeta)
		grises |= 2;	/* (Abrir con…) */
	if (p->lugar == L_BUSCAR)
		grises |= 0;
	so_menu(E.v, x, y,
		"Abrir|Abrir con\xe2\x80\xa6|Abrir en una pestaña nueva|-|Cortar|Copiar|-|Cambiar el nombre|Mandar a la Papelera|Borrar del todo|-|Abrir la carpeta donde está|Propiedades",
		grises | (p->lugar == L_BUSCAR ? 0 : 1u << 11) | (e->carpeta ? 0 : 4), M_ENTRADA);
}

static void menu_orden(void)
{
	so_menu(E.v, E.raton_x, E.raton_y, "Por el nombre|Por el tamaño|Por la clase|Por la fecha|-|De menos a más|De más a menos", 0, M_ORDEN);
}

void eq_menu_eleccion(u32 et, int op)
{
	pestana *p = PA;
	int i = E.menu_i;
	entrada *e = entrada_de(i);

	if (op < 0)
		return;
	switch (et) {
	case M_ENTRADA:
		switch (op) {
		case 0:
			eq_abre_entrada(i, 0);
			break;
		case 1:
			eq_abre_con(i);
			break;
		case 2:
			eq_abre_entrada(i, 1);
			break;
		case 4:
			eq_copia(1);
			break;
		case 5:
			eq_copia(0);
			break;
		case 7:
			eq_renombra_empieza(i);
			break;
		case 8:
			eq_papelera(0);
			break;
		case 9:
			eq_papelera(1);
			break;
		case 11:
			if (e && e->ruta) {
				char d[RUTA];

				if (op_arriba(e->ruta, d)) {
					char nom[300];

					copia(nom, e->ruta, sizeof nom);
					eq_ve(p, L_CARPETA, d, 1);
					elige_ruta(nom);
				}
			}
			break;
		case 12:
			eq_propiedades(i);
			break;
		}
		break;
	case M_VACIO:
		switch (op) {
		case 0:
			eq_carpeta_nueva(0);
			break;
		case 1:
			eq_carpeta_nueva(1);
			break;
		case 2:
			eq_pega(p->ruta);
			break;
		case 4:
			menu_orden();
			break;
		case 5:
			eq_ocultos = !eq_ocultos;
			for (i = 0; i < E.np; i++)
				eq_filtra(E.P[i]);
			break;
		case 7:
			if (p->lugar == L_CARPETA) {
				char **r = calloc(1, sizeof(char *));

				if (r) {
					r[0] = strdup(p->ruta);
					propiedades_de(-1, r, 1);
				}
			}
			break;
		}
		break;
	case M_ORDEN:
		if (op <= 3)
			p->orden = op;
		else if (op == 5)
			p->desc = 0;
		else if (op == 6)
			p->desc = 1;
		eq_filtra(p);
		break;
	case M_VOLUMEN:
		switch (op) {
		case 0:
			eq_abre_entrada(i, 0);
			break;
		case 1:
			eq_expulsa(E.menu_vol);
			break;
		case 2:
			eq_abre_entrada(i, 1);
			break;
		case 3:
			if (E.menu_vol >= 0) {
				dice("equipo: formatear %s", E.vol[E.menu_vol].ruta);
				eq_lanza("FORMATEAR", E.vol[E.menu_vol].ruta);
			}
			break;
		case 5:
			eq_propiedades(i);
			break;
		}
		break;
	case M_PAPELERA:
		eq_vacia_papelera();
		break;
	case M_PAPELERA + 0x10:
		switch (op) {
		case 0:
			eq_restaura();
			break;
		case 1:
			eq_papelera(1);
			break;
		case 3:
			eq_propiedades(i);
			break;
		}
		break;
	case M_PRINCIPAL:
		switch (op) {
		case 0:
			eq_pestana_nueva(PA->lugar, PA->ruta);
			break;
		case 1:
			eq_carpeta_nueva(0);
			break;
		case 2:
			eq_deshace();
			break;
		case 3:
			eq_elige_todo(1);
			break;
		case 5:
			eq_ocultos = !eq_ocultos;
			for (i = 0; i < E.np; i++)
				eq_filtra(E.P[i]);
			break;
		case 6:
			menu_orden();
			break;
		case 8:
			eq_vacia_papelera();
			break;
		case 10:
		{
			/* [h64-acerca-de] con la versión del sistema y la línea de los derechos de todos */
			char t[900];

			h64_acerca_texto(t, sizeof t, "Archivos", "El «Mi equipo» de Hispa-Pentium, de hoy.\n\n"
					 "Atajos: Intro abre; Retroceso sube; F2 cambia el nombre;\n"
					 "Supr a la Papelera (Mayús+Supr, del todo); Ctrl+C, Ctrl+X, Ctrl+V;\n"
					 "Ctrl+Z deshace; Ctrl+A todo; Ctrl+T pestaña nueva; Ctrl+W la cierra;\n"
					 "Ctrl+F busca; Ctrl+L la ruta; Ctrl+H los ocultos; Ctrl+E expulsa;\nCtrl+1, 2, 3 las vistas; "
					 "Espacio, la vista previa; Ctrl+Intro, las propiedades.", NULL);
			cuadro_aviso("Acerca de Archivos", t);
			break;
		}
		}
		break;
	}
	E.sucio = 1;
}

void eq_aviso_accion(int a)
{
	if (a == 1)
		eq_deshace();
	else if (a >= 100 && a - 100 < E.nvol)
		eq_ve(PA, L_CARPETA, E.vol[a - 100].ruta, 1);
	E.aviso[0] = 0;
	E.sucio = 1;
}
