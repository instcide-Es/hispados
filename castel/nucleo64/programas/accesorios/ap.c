/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/accesorios/ap.c - lo común de los accesorios de
 * Hispa-64 (ap.h). */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include "ap.h"
#include "../comun64/acerca64.h"	/* [h64-acerca-de] */

ap_estado A;

static i64 t0_seg;
static u32 t0_tics;

int ap_cara_sans(int negrita)
{
	int f;

	return letra_cara(FAM_SANS, negrita, 0, &f);
}

int ap_cara_mono(int negrita)
{
	int f;

	return letra_cara(FAM_MONO, negrita, 0, &f);
}

void ap_mira_args(const char *args)
{
	if (args && busca(args, "--oscuro"))
		setenv("OFI_TEMA", "oscuro", 1);
	else if (args && busca(args, "--claro"))
		setenv("OFI_TEMA", "claro", 1);
}

int ap_inicia(const char *prog, const char *nombre, int an, int al)
{
	int pa, pal;

	memset(&A, 0, sizeof A);
	A.prog = prog;
	A.nombre = nombre;
	A.c_encima = A.c_pulsado = A.c_encima_p = A.c_encima_r = A.c_pulsado_r = -1;
	letras_inicia();
	hoy_inicia(prog);
	/* (en el anfitrión, sin OFI_TEMA: el de hoy igualmente; estos programas
	 * no tienen cara clásica) */
	if (!ui_hoy()) {
		ui_tema_pon(TEMA_HOY_CLARO);
		lz_ui_tamano(14);
	}
	ap_reloj_inicia();
	/* a la escala de la letra, sin pasar de la pantalla */
	an = ui_esc(an);
	al = ui_esc(al);
	so_pantalla(&pa, &pal);
	/* (con el marco y el título de la ventana, que pone VENTANAS) */
	if (pa > 0 && an > pa - 16)
		an = pa - 16;
	if (pal > 0 && al > pal - 40)
		al = pal - 40;
	A.v = so_ventana(nombre, an, al);
	if (!A.v)
		return 0;
	if (!lz_nuevo(&A.l, an, al))
		return 0;
	so_centra(A.v);
	A.sucio = 1;
	return 1;
}

void ap_fin(void)
{
	lz_suelta(&A.l);
	so_cierra_ventana(A.v);
}

void ap_tamano(int an, int al)
{
	if (an < 120)
		an = 120;
	if (al < 100)
		al = 100;
	if (an == A.l.an && al == A.l.al)
		return;
	lz_suelta(&A.l);
	if (!lz_nuevo(&A.l, an, al)) {
		dice("%s: sin memoria para la ventana", A.prog);
		A.sale = 1;
		return;
	}
	A.sucio = 1;
}

void ap_muestra(void)
{
	so_mapa(A.v, 0, 0, A.l.an, A.l.al, A.l.p, A.l.paso);
}

int ap_espera(so_suceso *s, u32 ms)
{
	if (A.sucio)
		return so_lee_suceso(A.v, s, 0);
	if (ms)
		return so_lee_suceso_plazo(A.v, s, ms);
	return so_lee_suceso(A.v, s, 1);
}

/* ---- la cinta ---- */
static ui_boton rap_comunes[] = {
	{ .id = AP_LETRA_MENOS, .tipo = UB_BOTON, .icono = IC_NADA, .ayuda = "La letra, más pequeña", .rotulo = "A\xe2\x88\x92" },
	{ .id = AP_LETRA_MAS, .tipo = UB_BOTON, .icono = IC_NADA, .ayuda = "La letra, más grande", .rotulo = "A+" },
	{ .id = AP_TEMA, .tipo = UB_CONMUTA, .icono = IC_TEMA, .ayuda = "El aspecto oscuro (encendido) o claro: para todos los programas", .rotulo = NULL },
	{ .id = AP_MENU, .tipo = UB_BOTON, .icono = IC_NADA, .ayuda = "El menú del programa (también con F10)", .rotulo = "\xe2\x98\xb0" },
	{ .id = AP_AYUDA, .tipo = UB_BOTON, .icono = IC_AYUDA, .ayuda = "Ayuda: las teclas y lo que hace (F1)", .rotulo = NULL },
};

int ap_rapidos(ui_boton *r, int n)
{
	int i;

	for (i = 0; i < (int)(sizeof rap_comunes / sizeof rap_comunes[0]); i++)
		r[n++] = rap_comunes[i];
	return n;
}

int ap_cinta_alto(void)
{
	return A.con_cinta ? ui_cinta_alto(&A.cinta) : 0;
}

void ap_cinta_estado(void)
{
	ui_boton *b = ui_cinta_boton(&A.cinta, AP_TEMA);

	if (b)
		b->activo = ui_t->oscuro;
	b = ui_cinta_boton(&A.cinta, AP_LETRA_MAS);
	if (b)
		b->apagado = hoy_letra_actual() >= 24;
	b = ui_cinta_boton(&A.cinta, AP_LETRA_MENOS);
	if (b)
		b->apagado = hoy_letra_actual() <= 11;
}

int ap_cinta_pinta(void)
{
	if (!A.con_cinta)
		return 0;
	ap_cinta_estado();
	ui_cinta_pinta(&A.l, 0, 0, A.l.an, &A.cinta, A.c_encima, A.c_pulsado, A.c_encima_p, A.c_encima_r, A.c_pulsado_r);
	ui_cinta_dice(&A.cinta, A.prog);
	return ui_cinta_alto(&A.cinta);
}

static void menu_programa(int x, int y)
{
	if (A.menu)
		so_menu(A.v, x, y, A.menu, 0, AP_ETIQ_MENU);
}

int ap_raton_cinta(const so_suceso *s, int *id)
{
	int cual, flecha, que;
	int e, ep, er;
	ui_pestana *pe;

	*id = -1;
	if (!A.con_cinta)
		return 0;
	if (s->y >= ui_cinta_alto(&A.cinta) && A.c_pulsado < 0 && A.c_pulsado_r < 0) {
		if (A.c_encima != -1 || A.c_encima_p >= 0 || A.c_encima_r >= 0) {
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
		}
		return 0;
	}
	que = ui_cinta_en(&A.cinta, s->x, s->y, &cual, &flecha);
	e = que == CINTA_BOTON ? cual : que == CINTA_FUERA ? -2 : -1;
	ep = que == CINTA_PESTANA ? cual : -1;
	er = que == CINTA_RAPIDO ? cual : -1;
	pe = &A.cinta.p[A.cinta.activa];
	if (s->clase == SO_MUEVE) {
		if (e != A.c_encima || ep != A.c_encima_p || er != A.c_encima_r) {
			A.c_encima = e;
			A.c_encima_p = ep;
			A.c_encima_r = er;
			A.ayuda_encima = e >= 0 ? pe->b[e].ayuda : er >= 0 ? A.cinta.rapidos[er].ayuda : e == -2 ? "Lo que no cabe" : NULL;
			A.sucio = 1;
		}
		return 1;
	}
	if (s->clase == SO_BAJA) {
		if (que == CINTA_PESTANA) {
			if (cual != A.cinta.activa || A.cinta.plegada) {
				A.cinta.activa = cual;
				*id = AP_PESTANA;
			}
			A.c_encima = -1;
			A.sucio = 1;
		} else if (que == CINTA_BOTON && !pe->b[cual].apagado) {
			A.c_pulsado = cual;
			if (pe->b[cual].tipo == UB_LISTA || pe->b[cual].tipo == UB_MENU || (pe->b[cual].tipo == UB_COLOR && flecha))
				*id = pe->b[cual].id;
			A.sucio = 1;
		} else if (que == CINTA_RAPIDO && !A.cinta.rapidos[cual].apagado) {
			A.c_pulsado_r = cual;
			A.sucio = 1;
		} else if (que == CINTA_FUERA) {
			char t[1100];
			int n = ui_cinta_menu_fuera(&A.cinta, t, sizeof t, A.fuera_orden, 64);

			if (n)
				so_menu(A.v, A.cinta.x_fuera, A.cinta.y_fuera + ui_alto_barra_hoy() - ui_esc(8), t, 0, AP_ETIQ_FUERA);
		}
		return 1;
	}
	if (s->clase == SO_SUBE) {
		int p = A.c_pulsado, pr = A.c_pulsado_r;

		A.c_pulsado = A.c_pulsado_r = -1;
		A.sucio = 1;
		if (p >= 0 && que == CINTA_BOTON && p == cual) {
			ui_boton *b = &pe->b[p];

			if (b->tipo != UB_LISTA && b->tipo != UB_MENU && !(b->tipo == UB_COLOR && flecha))
				*id = b->id;
		} else if (pr >= 0 && que == CINTA_RAPIDO && pr == cual) {
			ui_boton *b = &A.cinta.rapidos[pr];

			if (b->id == AP_MENU)
				menu_programa(b->x, b->y + b->al);
			else
				*id = b->id;
		}
		return 1;
	}
	return 1;
}

int ap_orden_comun(int id)
{
	switch (id) {
	case AP_TEMA:
		hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO);
		ap_avisa("Aspecto %s (para todos los programas)", ui_t->oscuro ? "oscuro" : "claro");
		dice("%s: tema %s", A.prog, ui_t->nombre);
		A.sucio = 1;
		return 1;
	case AP_LETRA_MAS:
	case AP_LETRA_MENOS: {
		int t = hoy_letra_actual() + (id == AP_LETRA_MAS ? 2 : -2);

		if (t < 11)
			t = 11;
		if (t > 24)
			t = 24;
		hoy_pon_letra(t);
		ap_avisa("Letra: %d puntos", t);
		dice("%s: letra %d", A.prog, t);
		A.sucio = 1;
		return 1;
	}
	case AP_MENU: {
		ui_boton *b = ui_cinta_boton(&A.cinta, AP_MENU);

		if (b)
			menu_programa(b->x, b->y + b->al);
		else
			menu_programa(ui_esc(10), ui_esc(10));
		return 1;
	}
	}
	return 0;
}

int ap_tecla_cinta(const so_suceso *s)
{
	if (!A.con_cinta || !A.cinta.n)
		return 0;
	if (s->tecla == SO_T_CTRL_TAB || (s->tecla == SO_TAB && (s->mods & SO_CON_CONTROL))) {
		int atras = (s->mods & SO_CON_MAYUS) != 0;

		A.cinta.activa = (A.cinta.activa + (atras ? A.cinta.n - 1 : 1)) % A.cinta.n;
		A.sucio = 1;
		return 1;
	}
	if (s->tecla >= SO_T_ALT && s->tecla < SO_T_ALT + 26) {
		int p = ui_cinta_letra(&A.cinta, 'a' + (s->tecla - SO_T_ALT));

		if (p >= 0) {
			A.cinta.activa = p;
			A.sucio = 1;
			return 1;
		}
	}
	if (s->tecla == SO_T_F10) {
		ap_orden_comun(AP_MENU);
		return 1;
	}
	return 0;
}

/* ---- la barra de estado ---- */
int ap_estado_alto(void)
{
	return ui_alto_estado();
}

void ap_estado_pinta(const char *trozos)
{
	char t[600];
	const char *dcha = strrchr(trozos, '|');

	if (A.ayuda_encima) {
		fmt(t, sizeof t, "%s%s", A.ayuda_encima, dcha ? dcha : "");
		trozos = t;
	} else if (A.aviso[0]) {
		fmt(t, sizeof t, "%s|%s", A.aviso, trozos);
		trozos = t;
	}
	ui_estado(&A.l, 0, A.l.al - ui_alto_estado(), A.l.an, trozos);
}

void ap_avisa(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	vfmt(A.aviso, sizeof A.aviso, f, a);
	va_end(a);
	dice("%s: aviso: %s", A.prog, A.aviso);
	A.sucio = 1;
}

/* ---- los cuadros ---- */
void ap_cuadro_abre(ui_cuadro *q, void (*f)(int id))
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
	if (q->foco < q->n && (q->c[q->foco].tipo == UC_CAMPO || q->c[q->foco].tipo == UC_NUMERO)) {
		q->c[q->foco].ancla = 0;
		q->c[q->foco].cursor = (int)utf8_cuenta(q->c[q->foco].valor, largo(q->c[q->foco].valor));
	}
	A.cuadro = q;
	A.al_cerrar = f;
	A.al_cambiar = NULL;
	A.sucio = 1;
	dice("%s: cuadro «%s»", A.prog, q->titulo);
}

int ap_cuadro_suceso(const so_suceso *s)
{
	ui_cuadro *q = A.cuadro;

	if (!q)
		return 0;
	if (s->clase == SO_CERRAR)
		q->cerrado = -1;
	else if (s->clase == SO_TAMANO) {
		ap_tamano(s->x, s->y);
		return 1;
	} else if (s->clase == SO_MENU && s->etiqueta != UI_ETIQUETA_MENU)
		return 1;
	else if (ui_cuadro_suceso(q, A.v, s))
		A.sucio = 1;
	if (A.al_cambiar && q->cerrado == -9999)
		A.al_cambiar();
	if (q->cerrado != -9999) {
		void (*f)(int) = A.al_cerrar;
		int id = q->cerrado;

		A.cuadro = NULL;
		A.al_cerrar = NULL;
		A.al_cambiar = NULL;
		A.sucio = 1;
		dice("%s: cuadro cerrado (%d)", A.prog, id);
		if (f)
			f(id);
	}
	return 1;
}

void ap_cuadro_pinta(void)
{
	if (!A.cuadro)
		return;
	/* lo de detrás, atenuado: el cuadro manda */
	lz_rect_a(&A.l, 0, 0, A.l.an, A.l.al, 0x000000, ui_t->oscuro ? 90 : 50);
	ui_cuadro_pinta(&A.l, A.cuadro);
}

static ui_control av_c[8];
static ui_cuadro av_q;
static char av_txt[1200];
static char av_bot[3][40];
static void (*av_f)(int);

static void al_pregunta(int id)
{
	void (*f)(int) = av_f;

	av_f = NULL;
	if (f)
		f(id >= 100 && id < 103 ? id - 100 : -1);
}

/* las líneas que salen de partir «t» a lo ancho «an» (y las parte con \n) */
static int parte(char *t, int an)
{
	int n = 1;
	char *ini = t, *ult_esp = NULL, *p;

	for (p = t; *p; p++) {
		if (*p == '\n') {
			ini = p + 1;
			ult_esp = NULL;
			n++;
			continue;
		}
		if (*p == ' ')
			ult_esp = p;
		{
			char c = p[1];
			int w;

			p[1] = 0;
			w = lz_ui_ancho(ini);
			p[1] = c;
			if (w > an && ult_esp) {
				*ult_esp = '\n';
				ini = ult_esp + 1;
				ult_esp = NULL;
				n++;
			}
		}
	}
	return n;
}

void ap_pregunta(const char *titulo, const char *texto, const char *botones, void (*f)(int))
{
	int U = lz_ui_alto(), H = ui_alto_control(), an = ui_esc(460), nl, nb = 0, i, bw = ui_esc(120);
	const char *b = botones;

	/* [h64-acerca-de] con la línea de los derechos, tan ancho que quepa entera
	 * (sin pasar de la ventana) */
	if (strstr(texto, H64_COPYRIGHT) && lz_ui_ancho(H64_COPYRIGHT) + ui_esc(48) > an) {
		an = lz_ui_ancho(H64_COPYRIGHT) + ui_esc(48);
		if (A.l.an > 0 && an > A.l.an - ui_esc(16))
			an = A.l.an - ui_esc(16) > ui_esc(460) ? A.l.an - ui_esc(16) : ui_esc(460);
	}
	copia(av_txt, texto, sizeof av_txt);
	nl = parte(av_txt, an - ui_esc(40));
	memset(&av_q, 0, sizeof av_q);
	memset(av_c, 0, sizeof av_c);
	av_q.titulo = titulo;
	av_q.an = an;
	av_q.c = av_c;
	av_c[0].tipo = UC_TEXTO;
	av_c[0].x = ui_esc(20);
	av_c[0].y = ui_esc(16);
	av_c[0].an = an - ui_esc(40);
	av_c[0].al = nl * (U + 2) + 4;
	av_c[0].rotulo = av_txt;
	while (b && *b && nb < 3) {
		const char *e = strchr(b, '|');
		u32 n = e ? (u32)(e - b) : largo(b);

		if (n >= sizeof av_bot[0])
			n = sizeof av_bot[0] - 1;
		memcpy(av_bot[nb], b, n);
		av_bot[nb][n] = 0;
		if (lz_ui_ancho(av_bot[nb]) + ui_esc(30) > bw)
			bw = lz_ui_ancho(av_bot[nb]) + ui_esc(30);
		nb++;
		b = e ? e + 1 : NULL;
	}
	/* (los botones de rótulo largo, «Guardar en el formato nuevo»: el cuadro, lo ancho que haga falta para los tres) */
	if (nb * (bw + ui_esc(10)) + ui_esc(22) > an) {
		an = nb * (bw + ui_esc(10)) + ui_esc(22);
		av_q.an = an;
		av_c[0].an = an - ui_esc(40);
	}
	av_q.al = av_c[0].y + av_c[0].al + ui_esc(18) + H + ui_esc(14);
	for (i = 0; i < nb; i++) {
		ui_control *c = &av_c[1 + i];

		c->tipo = UC_BOTON;
		c->id = 100 + i;
		c->an = bw;
		c->x = an - ui_esc(16) - (nb - i) * (bw + ui_esc(10)) + ui_esc(10);
		c->y = av_q.al - H - ui_esc(14);
		c->rotulo = av_bot[i];
		c->principal = i == 0;
		c->cancela = i == nb - 1;
	}
	av_q.n = 1 + nb;
	av_f = f;
	ap_cuadro_abre(&av_q, al_pregunta);
	av_q.foco = 1;
}

void ap_aviso_cuadro(const char *titulo, const char *texto)
{
	ap_pregunta(titulo, texto, "&Aceptar", NULL);
}

void ap_acerca(const char *que_hace)
{
	static char titulo[120];
	char t[900];

	/* [h64-acerca-de] el texto de todos (comun64/acerca64.h): el nombre y la
	 * versión del sistema, lo que hace y la línea de los derechos, tal cual */
	h64_acerca_texto(t, sizeof t, A.nombre, que_hace, NULL);
	dice("%s: Acerca de: %s", A.prog, H64_COPYRIGHT);
	/* (el título, como el de Windows: «Acerca de Bloc de notas») */
	fmt(titulo, sizeof titulo, "Acerca de %s", A.nombre);
	ap_aviso_cuadro(titulo, t);
}

/* ---- la hora ---- */
static i64 adelanto_ap;

void ap_reloj_inicia(void)
{
	t0_seg = getenv("OFI_FECHA_FIJA") ? (i64)1795339200 : (i64)time(NULL);
	t0_tics = so_tics();
}

void ap_adelanta(i64 s)
{
	adelanto_ap += s;
}

i64 ap_ahora(void)
{
	return t0_seg + adelanto_ap + (i64)((u32)(so_tics() - t0_tics) / 1000u);
}

u64 ap_ms(void)
{
	return (u64)(t0_seg + adelanto_ap) * 1000u + (u32)(so_tics() - t0_tics);
}

void ap_local(i64 t, struct tm *m)
{
	time_t tt = (time_t)t;

	localtime_r(&tt, m);
}

int ap_desfase(i64 t)
{
	struct tm m;
	time_t tt = (time_t)t;

	localtime_r(&tt, &m);
	return (int)m.tm_gmtoff;
}

/* ---- los ajustes ---- */
static char carpeta_ap[400];

const char *ap_carpeta(void)
{
	const char *h = getenv("HOME"), *o = getenv("OFI_CARPETA");
	struct stat st;

	if (carpeta_ap[0])
		return carpeta_ap;
	if (o && o[0])
		fmt(carpeta_ap, sizeof carpeta_ap, "%s/%s", o, A.prog);
	else if (h && h[0] == '/' && h[1] && !stat(h, &st) && S_ISDIR(st.st_mode) && !access(h, W_OK)) {
		char c[400];

		fmt(c, sizeof c, "%s/.config", h);
		mkdir(c, 0700);
		fmt(carpeta_ap, sizeof carpeta_ap, "%s/.config/%s", h, A.prog);
	} else
		fmt(carpeta_ap, sizeof carpeta_ap, "/tmp/%s-%u", A.prog, (u32)getuid());
	if (o && o[0])
		mkdir(o, 0700);
	mkdir(carpeta_ap, 0700);
	return carpeta_ap;
}

char *ap_lee(const char *nombre)
{
	char r[600];
	u32 n;

	fmt(r, sizeof r, "%s/%s", ap_carpeta(), nombre);
	return (char *)so_lee_archivo(r, &n, 1u << 20, NULL);
}

int ap_guarda(const char *nombre, const char *texto, u32 n)
{
	char r[600], t[620];
	FILE *f;

	fmt(r, sizeof r, "%s/%s", ap_carpeta(), nombre);
	fmt(t, sizeof t, "%s.nuevo", r);
	f = fopen(t, "w");
	if (!f)
		return -1;
	if (fwrite(texto, 1, n, f) != n) {
		fclose(f);
		unlink(t);
		return -1;
	}
	if (fclose(f) || rename(t, r))
		return -1;
	return 0;
}

int ap_valor(const char *t, const char *clave, char *d, u32 cabe)
{
	u32 k = largo(clave);

	while (t && *t) {
		if (!strncmp(t, clave, k) && t[k] == '=') {
			u32 i = 0;

			t += k + 1;
			while (t[i] && t[i] != '\n' && t[i] != '\r' && i + 1 < cabe) {
				d[i] = t[i];
				i++;
			}
			d[i] = 0;
			return 1;
		}
		t = strchr(t, '\n');
		if (t)
			t++;
	}
	return 0;
}

/* ---- piezas de pintar ---- */
void ap_centrado(lienzo *l, int cx, int y, const char *t, u32 c, int negrita)
{
	int w = negrita ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t);

	if (negrita)
		lz_ui_negrita(l, cx - w / 2, y, t, c);
	else
		lz_ui(l, cx - w / 2, y, t, c);
}

int ap_texto_grande(lienzo *l, int x, int y, const char *t, int puntos, u32 c, int negrita)
{
	return lz_texto(l, ap_cara_sans(negrita), puntos * 4, 0, x, y, t, c);
}

int ap_ancho_grande(const char *t, int puntos, int negrita)
{
	return lz_ancho(ap_cara_sans(negrita), puntos * 4, 0, t);
}

void ap_boton(lienzo *l, int x, int y, int an, int al, const char *t, int estilo, int encima, int pulsado, int foco, int activo)
{
	u32 fondo, tinta = UI_TINTA, borde = ui_t->raya;
	int r = ui_esc(8), neg = estilo == AB_PRINCIPAL || estilo == AB_FUERTE;

	switch (estilo) {
	case AB_PRINCIPAL:
		fondo = pulsado ? ui_t->principal_pulsado : ui_t->principal;
		tinta = ui_t->sobre_acento;
		borde = ui_t->principal_borde;
		break;
	case AB_FUERTE:
		fondo = ui_t->campo;
		borde = ui_t->raya_fuerte;
		break;
	case AB_SUAVE:
		fondo = UI_FONDO;
		break;
	default:
		fondo = ui_t->oscuro ? ui_mezcla(ui_t->fondo2, 0xFFFFFF, 14) : 0xFFFFFF;
		break;
	}
	if (estilo != AB_PRINCIPAL) {
		if (pulsado || activo)
			fondo = UI_PULSADO;
		else if (encima)
			fondo = UI_ENCIMA;
	} else if (encima && !pulsado)
		fondo = ui_mezcla(fondo, 0xFFFFFF, 30);
	lz_redondeado(l, x, y, an, al, r, fondo);
	lz_marco_redondeado(l, x, y, an, al, r, foco || activo ? UI_ACENTO : borde);
	if (foco)
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, r - 1, UI_ACENTO);
	if (activo)	/* lo encendido: con su raya debajo (la forma, no el color) */
		lz_redondeado(l, x + an / 4, y + al - ui_esc(6), an / 2, ui_esc(3), 1, UI_ACENTO);
	if (t && t[0]) {
		int base = y + (al - lz_ui_alto()) / 2 + lz_ui_base();

		lz_recorte(l, x + 2, y, an - 4, al);
		ap_centrado(l, x + an / 2, base, t, tinta, neg);
		lz_sin_recorte(l);
	}
}
