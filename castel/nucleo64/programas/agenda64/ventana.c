/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/agenda64/ventana.c - Agenda 64: la ventana de hoy, con
 * la biblioteca de la oficina (oficina/comun: el tema claro u oscuro, la
 * letra a la escala de la pantalla, la cinta, los cuadros).
 *
 *   ┌ Agenda  Ver  Contactos                      [+] [⟳] [☾] ? ┐  la cinta
 *   │ Nueva cita · Hoy ◀ ▶ · Día Semana Mes Próximos · Sincronizar│
 *   ├ Noviembre de 2026                     ● Personal  ■ Trabajo ┤  el periodo y los calendarios
 *   │  lu    ma    mi    ju    vi    sá    do                     │
 *   │ ...                                                         │  Día, Semana, Mes, Próximos o Contactos
 *   └ Lunes, 30 de noviembre · 3 citas              Sincronizado ┘
 *
 * Carlos es daltónico: nada se distingue solo por el color. Cada calendario
 * lleva su símbolo (● ■ ▲ ◆ ▼...) delante de cada cita, además del color;
 * HOY va con un recuadro grueso y la palabra HOY; el día elegido, con un
 * borde; los festivos, con un banderín y su nombre; los cumpleaños, con un
 * pastel con su vela; la cita
 * elegida, con un marco grueso. Los fondos de las citas se aclaran (u
 * oscurecen) hasta que el texto se lee con 4,5:1 (ui_contraste).
 *
 * Teclas: flechas (el día), Re Pág y Av Pág (el periodo), Inicio (hoy),
 * Tab (la cita siguiente del día), Intro (abrir la elegida o una nueva),
 * Supr (abrirla para borrarla), Ctrl+N (nueva),
 * F5 (sincronizar), D, S, M, P (las vistas), C (los contactos), F1 (ayuda);
 * en los contactos, lo que se escribe busca. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "agenda.h"
#include "tls64.h"
#include "so.h"
#include "ui.h"
#include "cinta.h"
#include "hoy.h"
#include "letras.h"
#include "texto.h"

enum { V_DIA, V_SEMANA, V_MES, V_PROXIMOS, V_CONTACTOS };

/* las órdenes */
enum {
	O_NUEVA = 1, O_HOY, O_ANTES, O_DESPUES, O_DIA, O_SEMANA, O_MES, O_PROXIMOS, O_SINCRONIZA, O_SERVIDOR,
	O_TEMA, O_LETRA_MAS, O_LETRA_MENOS, O_FESTIVOS, O_NUEVO_CONTACTO, O_CONTACTOS, O_IMPORTAR, O_EXPORTAR, O_AYUDA,
	O_CALENDARIOS
};

static struct {
	int v;			/* la ventana */
	lienzo l;
	int vista;
	int dia;		/* el día elegido */
	char sel_uid[160], sel_cal[64];	/* la cita elegida */
	i64 sel_vez;
	int sucio, sale;
	ui_cuadro *cuadro;
	void (*al_cerrar)(int id);
	int hora0;		/* la primera hora que se ve (Día, Semana) */
	int contacto;		/* el elegido (en contactos[]) */
	char busca[80];
	char estado[300];
	int y_cuerpo, al_cuerpo;	/* (lo pone pinta) */
} A;

/* ---- la cinta ---- */
#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define S { .tipo = UB_SEPARA }
static ui_boton c_agenda[] = {
	B(O_NUEVA, UB_BOTON, IC_NUEVO, "Una cita nueva en el día elegido (Ctrl+N)", "Nueva cita"),
	S,
	B(O_HOY, UB_BOTON, IC_NADA, "Volver a hoy (Inicio)", "Hoy"),
	B(O_ANTES, UB_BOTON, IC_NADA, "El periodo de antes (Re Pág)", "\xe2\x97\x80 Antes"),
	B(O_DESPUES, UB_BOTON, IC_NADA, "El periodo siguiente (Av Pág)", "Después \xe2\x96\xb6"),
	S,
	B(O_DIA, UB_CONMUTA, IC_NADA, "Un día, por horas (D)", "Día"),
	B(O_SEMANA, UB_CONMUTA, IC_NADA, "La semana, por horas (S)", "Semana"),
	B(O_MES, UB_CONMUTA, IC_NADA, "El mes entero (M)", "Mes"),
	B(O_PROXIMOS, UB_CONMUTA, IC_NADA, "Lo de los próximos 60 días, en lista (P)", "Próximos"),
	S,
	B(O_SINCRONIZA, UB_BOTON, IC_RECUPERAR, "Sincronizar con el móvil por el servidor (F5)", "Sincronizar"),
	B(O_SERVIDOR, UB_BOTON, IC_NADA, "El servidor CalDAV y CardDAV (Nextcloud, Radicale...): dirección, usuario y contraseña",
	  "Servidor…"),
};
static ui_boton c_ver[] = {
	B(O_TEMA, UB_CONMUTA, IC_TEMA, "El aspecto oscuro (encendido) o claro: para todos los programas de hoy", "Oscuro"),
	B(O_LETRA_MENOS, UB_BOTON, IC_NADA, "La letra, más pequeña", "A\xe2\x88\x92"),
	B(O_LETRA_MAS, UB_BOTON, IC_NADA, "La letra, más grande", "A+"),
	S,
	B(O_FESTIVOS, UB_BOTON, IC_NADA, "Los festivos de qué comunidad y qué municipio", "Festivos…"),
	B(O_CALENDARIOS, UB_BOTON, IC_NADA, "Qué calendarios se ven", "Calendarios…"),
};
static ui_boton c_contactos[] = {
	B(O_NUEVO_CONTACTO, UB_BOTON, IC_NUEVO, "Un contacto nuevo", "Nuevo contacto"),
	B(O_CONTACTOS, UB_CONMUTA, IC_NADA, "La lista de los contactos (C)", "Lista"),
	S,
	B(O_IMPORTAR, UB_BOTON, IC_ABRIR, "Importar un .ics (citas) o un .vcf (contactos)", "Importar…"),
	B(O_EXPORTAR, UB_BOTON, IC_GUARDAR, "Exportar todas las citas a un .ics", "Exportar…"),
};
static ui_boton c_rapidos[] = {
	B(O_NUEVA, UB_BOTON, IC_NUEVO, "Nueva cita (Ctrl+N)", NULL),
	B(O_SINCRONIZA, UB_BOTON, IC_RECUPERAR, "Sincronizar (F5)", NULL),
	B(O_TEMA, UB_CONMUTA, IC_TEMA, "Oscuro o claro", NULL),
	B(O_AYUDA, UB_BOTON, IC_AYUDA, "Ayuda (F1)", NULL),
};
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "Agenda", c_agenda, NP(c_agenda) },
	{ "Ver", c_ver, NP(c_ver) },
	{ "Contactos", c_contactos, NP(c_contactos) },
};
static ui_cinta cinta = { pestanas, NP(pestanas), 0, c_rapidos, NP(c_rapidos) };
static int c_encima = -1, c_pulsado = -1, c_encima_p = -1, c_encima_r = -1, c_pulsado_r = -1;
#undef B
#undef S

/* ---- lo de pintar ---- */
static int tam(void)
{
	return hoy_letra_actual();
}

static int cara(int negrita)
{
	return letra_cara(FAM_SANS, negrita, 0, NULL);
}

static int texto_t(int x, int y, const char *t, int t_pt, int neg, u32 c)
{
	return lz_texto(&A.l, cara(neg), t_pt * 4, 0, x, y, t, c);
}

static int ancho_t(const char *t, int t_pt, int neg)
{
	return lz_ancho(cara(neg), t_pt * 4, 0, t);
}

/* «t» cortado a lo ancho «an» (con «…») */
static void recorta(const char *t, int an, int t_pt, int neg, char *d, size_t cabe)
{
	size_t n;

	snprintf(d, cabe, "%s", t);
	if (ancho_t(d, t_pt, neg) <= an)
		return;
	n = strlen(d);
	while (n > 0) {
		n--;
		while (n && ((unsigned char)d[n] & 0xC0) == 0x80)
			n--;
		d[n] = 0;
		if (n + 4 < cabe) {
			char tmp[600];

			snprintf(tmp, sizeof tmp, "%s…", d);
			if (ancho_t(tmp, t_pt, neg) <= an) {
				snprintf(d, cabe, "%s", tmp);
				return;
			}
		}
	}
}

/* un color que se lea sobre «fondo» (3:1 los símbolos y bordes) */
static u32 legible(u32 c, u32 fondo, int minimo)
{
	int k;
	u32 r = c, otro = ui_t->oscuro ? 0xFFFFFF : 0x000000;

	for (k = 0; k <= 255 && ui_contraste(r, fondo) < minimo; k += 16)
		r = ui_mezcla(c, otro, k);
	return r;
}

/* el fondo de una cita: el color del calendario, aclarado hasta que la tinta se lea a 4,5:1 */
static u32 fondo_cita(u32 c)
{
	int k;
	u32 r = c;

	for (k = 110; k >= 0; k -= 10) {
		r = ui_mezcla(UI_BLANCO, c, k);
		if (ui_contraste(UI_TINTA, r) >= 470)
			return r;
	}
	return UI_BLANCO;
}

/* las marcas que no están en la letra: el banderín de los festivos y el
 * pastel con su vela de los cumpleaños (dibujados: se ven por la forma) */
#define M_FESTIVO 0
#define M_CUMPLE 1
static int marca(int tipo, int x, int base, int t_pt, u32 c)
{
	int s = t_pt * 8 / 10, y = base - s;

	if (s < 6)
		s = 6;
	if (tipo == M_FESTIVO) {
		int xy[6] = { (x + 2) * 16, y * 16, (x + s) * 16, (y + s * 3 / 10) * 16, (x + 2) * 16, (y + s * 6 / 10) * 16 };

		lz_rect(&A.l, x, y, 2, s, c);
		lz_poligono(&A.l, xy, 3, c);
	} else {
		lz_rect(&A.l, x, y + s / 2, s, s / 2, c);
		lz_rect(&A.l, x + s / 2 - 1, y + s / 6, 2, s / 3, c);
		lz_circulo(&A.l, (x + s / 2) * 16, (y + s / 10) * 16, 2 * 16, c);
	}
	return s + s / 2;
}

static const Calendario *cal_de(const Cita *c)
{
	int k = almacen_cal(c->calendario);

	return k >= 0 ? &cals[k] : NULL;
}

static const char *simbolo_de(const Cita *c)
{
	const Calendario *k = cal_de(c);

	if (c->cumple)
		return "";
	return k ? k->simbolo : "●";
}

static u32 color_de(const Cita *c)
{
	const Calendario *k = cal_de(c);

	if (c->cumple)
		return 0xC2185B;
	return k ? k->color : 0x1F5FC4;
}

static int visible(const Cita *c)
{
	const Calendario *k = cal_de(c);

	return c->cumple || !k || k->visible;
}

static int elegida(const Vez *z)
{
	return A.sel_uid[0] && !strcmp(z->c->uid, A.sel_uid) && !strcmp(z->c->calendario, A.sel_cal) && z->id_vez == A.sel_vez;
}

static void elige_vez(const Vez *z)
{
	if (!z) {
		A.sel_uid[0] = 0;
		return;
	}
	snprintf(A.sel_uid, sizeof A.sel_uid, "%s", z->c->uid);
	snprintf(A.sel_cal, sizeof A.sel_cal, "%s", z->c->calendario);
	A.sel_vez = z->id_vez;
}

/* las veces que se ven entre dos días [d0, d1) */
static int veces(int d0, int d1, Vez **v)
{
	int n = veces_entre(citas, n_citas, inicio_dia(d0), inicio_dia(d1), v), i, k = 0;

	for (i = 0; i < n; i++)
		if (visible((*v)[i].c))
			(*v)[k++] = (*v)[i];
	return k;
}

static int dia_de_vez(const Vez *z)
{
	return z->c->todo_dia ? z->dia_ini : dia_local(z->ini);
}

static void hora_de(i64 t, char *d, size_t cabe)
{
	int h, m;

	utc_a_local(t, NULL, NULL, NULL, &h, &m, NULL);
	snprintf(d, cabe, "%02d:%02d", h, m);
}

/* ---- las zonas que se pulsan (para el ratón): las citas y los días ---- */
#define MAX_ZONAS 600
static struct {
	int x, y, an, al;
	int dia;		/* (los días) */
	Vez vez;		/* (las citas) */
	int es_vez;
	int minuto;		/* (Día y Semana) el minuto de esa fila; -1 */
	int contacto;		/* (la lista de contactos) */
} Z[MAX_ZONAS];
static int nZ;

static void zona_dia(int x, int y, int an, int al, int dia, int minuto)
{
	if (nZ >= MAX_ZONAS)
		return;
	memset(&Z[nZ], 0, sizeof Z[0]);
	Z[nZ].x = x;
	Z[nZ].y = y;
	Z[nZ].an = an;
	Z[nZ].al = al;
	Z[nZ].dia = dia;
	Z[nZ].minuto = minuto;
	Z[nZ].contacto = -1;
	nZ++;
}

static void zona_vez(int x, int y, int an, int al, const Vez *z)
{
	if (nZ >= MAX_ZONAS)
		return;
	memset(&Z[nZ], 0, sizeof Z[0]);
	Z[nZ].x = x;
	Z[nZ].y = y;
	Z[nZ].an = an;
	Z[nZ].al = al;
	Z[nZ].vez = *z;
	Z[nZ].es_vez = 1;
	Z[nZ].dia = dia_de_vez(z);
	Z[nZ].minuto = -1;
	Z[nZ].contacto = -1;
	nZ++;
}

/* (las de las citas van detrás: se miran primero) */
static int zona_en(int x, int y)
{
	int i;

	for (i = nZ - 1; i >= 0; i--)
		if (x >= Z[i].x && x < Z[i].x + Z[i].an && y >= Z[i].y && y < Z[i].y + Z[i].al)
			return i;
	return -1;
}

/* ---- el periodo ---- */
static int lunes_de(int d)
{
	return d - dsem(d);
}

static void titulo_periodo(char *t, size_t cabe)
{
	int d, m, a, d2, m2, a2;

	de_numero(A.dia, &d, &m, &a);
	switch (A.vista) {
	case V_DIA:
		fecha_larga(A.dia, t, (int)cabe);
		break;
	case V_SEMANA: {
		int l = lunes_de(A.dia);

		de_numero(l, &d, &m, &a);
		de_numero(l + 6, &d2, &m2, &a2);
		if (m == m2)
			snprintf(t, cabe, "Del %d al %d de %s de %d", d, d2, MESES[m - 1], a);
		else if (a == a2)
			snprintf(t, cabe, "Del %d de %s al %d de %s de %d", d, MESES[m - 1], d2, MESES[m2 - 1], a);
		else
			snprintf(t, cabe, "Del %d de %s de %d al %d de %s de %d", d, MESES[m - 1], a, d2, MESES[m2 - 1], a2);
		break;
	}
	case V_MES:
		snprintf(t, cabe, "%c%s de %d", MESES[m - 1][0] - 32, MESES[m - 1] + 1, a);
		break;
	case V_PROXIMOS:
		snprintf(t, cabe, "Lo de los próximos 60 días");
		break;
	default:
		snprintf(t, cabe, "Contactos (%d)", n_contactos);
	}
}

/* ---- Mes ---- */
static void pinta_mes(int x0, int y0, int an, int al)
{
	int d, m, a, primero, ini, hoy = dia_local(ahora()), fila, col;
	int t = tam(), cab = lz_ui_alto() + ui_esc(6), filas = 6, an_c = an / 7, al_c = (al - cab) / filas;
	int alto_lin = t * 17 / 10;
	Vez *v;
	int nv, k;
	char s[300];

	de_numero(A.dia, &d, &m, &a);
	primero = numero_de_dia(1, m, a);
	ini = lunes_de(primero);
	if (ini + 35 > numero_de_dia(dias_del_mes(m, a), m, a))
		filas = 5;
	al_c = (al - cab) / filas;
	nv = veces(ini, ini + 7 * filas, &v);
	/* la cabecera: los días de la semana */
	for (col = 0; col < 7; col++) {
		char ds[24];

		snprintf(ds, sizeof ds, "%s", DIAS[col]);
		texto_t(x0 + col * an_c + ui_esc(8), y0 + (cab - lz_ui_alto()) / 2 + lz_ui_base(), ds, t, col >= 5, col >= 5 ? UI_TINTA_GRIS : UI_TINTA);
	}
	lz_raya_h(&A.l, x0, y0 + cab - 1, an, UI_RAYA);
	for (fila = 0; fila < filas; fila++)
		for (col = 0; col < 7; col++) {
			int dia = ini + fila * 7 + col, cx = x0 + col * an_c, cy = y0 + cab + fila * al_c, dd, mm, aa, cl, ly, mas = 0;
			const char *fe = festivo(dia, &cl);
			int del_mes, lineas, usadas = 0;
			u32 fondo = col >= 5 ? ui_mezcla(UI_BLANCO, UI_FONDO, 150) : UI_BLANCO;

			de_numero(dia, &dd, &mm, &aa);
			del_mes = mm == m;
			if (!del_mes)
				fondo = ui_mezcla(fondo, UI_FONDO, 200);
			lz_rect(&A.l, cx, cy, an_c, al_c, fondo);
			lz_raya_h(&A.l, cx, cy + al_c - 1, an_c, UI_RAYA);
			lz_raya_v(&A.l, cx + an_c - 1, cy, al_c, UI_RAYA);
			zona_dia(cx, cy, an_c, al_c, dia, -1);
			/* el número (y HOY) */
			snprintf(s, sizeof s, "%d", dd);
			ly = cy + ui_esc(4) + lz_ui_base();
			if (dia == hoy) {
				int w = ancho_t("HOY", t * 4 / 5, 1) + ui_esc(10);

				lz_marco_grueso(&A.l, cx + 1, cy + 1, an_c - 3, al_c - 3, 3, UI_ACENTO);
				lz_redondeado(&A.l, cx + an_c - w - ui_esc(8), cy + ui_esc(5), w, lz_ui_alto() - ui_esc(4), 4, UI_ACENTO);
				texto_t(cx + an_c - w - ui_esc(8) + ui_esc(5), ly - ui_esc(1), "HOY", t * 4 / 5, 1, ui_t->sobre_acento);
			} else if (dia == A.dia)
				lz_marco_grueso(&A.l, cx + 1, cy + 1, an_c - 3, al_c - 3, 2, UI_RAYA_FUERTE);
			texto_t(cx + ui_esc(8), ly, s, t, dia == hoy || dia == A.dia, del_mes ? UI_TINTA : UI_TINTA_GRIS);
			ly += alto_lin * 0;
			lineas = (al_c - lz_ui_alto() - ui_esc(8)) / alto_lin;
			ly = cy + lz_ui_alto() + ui_esc(4);
			lz_recorte(&A.l, cx + 2, cy, an_c - 4, al_c - 1);
			if (fe && lineas > 0) {
				char f2[200];

				int w = marca(M_FESTIVO, cx + ui_esc(8), ly + alto_lin * 3 / 4, t, UI_TINTA_GRIS);

				recorta(fe, an_c - ui_esc(14) - w, t * 85 / 100, 0, f2, sizeof f2);
				texto_t(cx + ui_esc(8) + w, ly + alto_lin * 3 / 4, f2, t * 85 / 100, 0, UI_TINTA_GRIS);
				ly += alto_lin;
				usadas++;
			}
			for (k = 0; k < nv; k++) {
				const Vez *z = &v[k];
				int dz0 = z->c->todo_dia ? z->dia_ini : dia_local(z->ini), dz1 = z->c->todo_dia ? z->dia_fin - 1 : dia_local(z->fin > z->ini ? z->fin - 1 : z->ini);
				u32 cc = color_de(z->c);
				char lin[400], hh[8];
				int sx;

				if (dia < dz0 || dia > dz1)
					continue;
				if (usadas >= lineas - (k + 1 < nv ? 1 : 0) && usadas >= lineas - 1 && lineas - usadas <= 1 && k + 1 < nv) {
					mas++;
					continue;
				}
				if (usadas >= lineas) {
					mas++;
					continue;
				}
				if (z->c->todo_dia || dz0 != dz1) {
					u32 bg = fondo_cita(cc);

					lz_redondeado(&A.l, cx + ui_esc(4), ly + 1, an_c - ui_esc(9), alto_lin - 2, 3, bg);
				}
				if (elegida(z))
					lz_marco_grueso(&A.l, cx + ui_esc(3), ly, an_c - ui_esc(7), alto_lin, 2, UI_TINTA);
				sx = cx + ui_esc(8);
				if (z->c->cumple)
					marca(M_CUMPLE, sx, ly + alto_lin * 3 / 4, t, legible(cc, fondo_cita(cc), 300));
				else
					texto_t(sx, ly + alto_lin * 3 / 4, simbolo_de(z->c), t * 85 / 100, 0,
						legible(cc, z->c->todo_dia || dz0 != dz1 ? fondo_cita(cc) : fondo, 300));
				sx += ancho_t("● ", t * 85 / 100, 0);
				if (!z->c->todo_dia && dz0 == dia) {
					hora_de(z->ini, hh, sizeof hh);
					snprintf(lin, sizeof lin, "%s %s", hh, z->c->titulo[0] ? z->c->titulo : "(sin título)");
				} else
					snprintf(lin, sizeof lin, "%s", z->c->titulo[0] ? z->c->titulo : "(sin título)");
				recorta(lin, cx + an_c - sx - ui_esc(6), t * 85 / 100, 0, s, sizeof s);
				texto_t(sx, ly + alto_lin * 3 / 4, s, t * 85 / 100, 0, UI_TINTA);
				zona_vez(cx, ly, an_c, alto_lin, z);
				ly += alto_lin;
				usadas++;
			}
			if (mas) {
				snprintf(s, sizeof s, "y %d más…", mas);
				texto_t(cx + ui_esc(8), cy + al_c - ui_esc(5), s, t * 80 / 100, 1, UI_TINTA_GRIS);
			}
			lz_sin_recorte(&A.l);
		}
	free(v);
}

/* ---- Día y Semana ---- */
static void pinta_horas(int x0, int y0, int an, int al, int d0, int ndias)
{
	int t = tam(), cab = lz_ui_alto() * 2 + ui_esc(8), gut = ancho_t("00:00", t * 85 / 100, 0) + ui_esc(16);
	int an_c = (an - gut) / ndias, hoy = dia_local(ahora()), i, k, h;
	int fila = lz_ui_alto() * 2, todo_al, y_h, horas_vis;
	Vez *v;
	int nv = veces(d0, d0 + ndias, &v), max_todo = 0;
	char s[400];

	/* lo de todo el día: cuántas filas */
	for (i = 0; i < ndias; i++) {
		int n = 0;

		for (k = 0; k < nv; k++)
			if (v[k].c->todo_dia && d0 + i >= v[k].dia_ini && d0 + i < v[k].dia_fin)
				n++;
		if (festivo(d0 + i, NULL))
			n++;
		if (n > max_todo)
			max_todo = n;
	}
	if (max_todo > 4)
		max_todo = 4;
	todo_al = max_todo ? max_todo * (lz_ui_alto() + 2) + ui_esc(6) : 0;
	/* la cabecera de los días */
	for (i = 0; i < ndias; i++) {
		int dia = d0 + i, cx = x0 + gut + i * an_c, dd, mm, aa;
		char ds[60];

		de_numero(dia, &dd, &mm, &aa);
		if (ndias == 1)
			snprintf(ds, sizeof ds, "%s %d", DIAS[dsem(dia)], dd);
		else
			snprintf(ds, sizeof ds, "%s %d", DIAS_CORTOS[dsem(dia)], dd);
		zona_dia(cx, y0, an_c, cab + todo_al, dia, -1);
		if (dia == hoy) {
			int w = ancho_t("HOY", t * 4 / 5, 1) + ui_esc(10);

			lz_marco_grueso(&A.l, cx + 2, y0 + 2, an_c - 4, cab - 4, 3, UI_ACENTO);
			lz_redondeado(&A.l, cx + an_c - w - ui_esc(8), y0 + ui_esc(6), w, lz_ui_alto() - ui_esc(4), 4, UI_ACENTO);
			texto_t(cx + an_c - w - ui_esc(3), y0 + ui_esc(6) + lz_ui_base() - ui_esc(3), "HOY", t * 4 / 5, 1, ui_t->sobre_acento);
		} else if (dia == A.dia && ndias > 1)
			lz_marco_grueso(&A.l, cx + 2, y0 + 2, an_c - 4, cab - 4, 2, UI_RAYA_FUERTE);
		recorta(ds, an_c - ui_esc(16) - (dia == hoy ? ancho_t("HOY", t, 1) + ui_esc(16) : 0), t * 6 / 5, 1, s, sizeof s);
		texto_t(cx + ui_esc(8), y0 + ui_esc(6) + lz_ui_base() * 6 / 5, s, t * 6 / 5, 1, dsem(dia) >= 5 ? UI_TINTA_GRIS : UI_TINTA);
		{
			const char *fe = festivo(dia, NULL);
			int ly = y0 + cab + ui_esc(2);

			lz_recorte(&A.l, cx + 2, y0, an_c - 4, cab + todo_al);
			if (fe) {
				char f2[200];

				int w = marca(M_FESTIVO, cx + ui_esc(8), ly + lz_ui_base(), t, UI_TINTA_GRIS);

				recorta(fe, an_c - ui_esc(14) - w, t * 85 / 100, 0, f2, sizeof f2);
				texto_t(cx + ui_esc(8) + w, ly + lz_ui_base(), f2, t * 85 / 100, 0, UI_TINTA_GRIS);
				ly += lz_ui_alto() + 2;
			}
			for (k = 0; k < nv; k++) {
				const Vez *z = &v[k];
				u32 cc, bg;

				if (!z->c->todo_dia || dia < z->dia_ini || dia >= z->dia_fin || ly + lz_ui_alto() > y0 + cab + todo_al)
					continue;
				cc = color_de(z->c);
				bg = fondo_cita(cc);
				lz_redondeado(&A.l, cx + ui_esc(4), ly, an_c - ui_esc(8), lz_ui_alto(), 4, bg);
				if (elegida(z))
					lz_marco_grueso(&A.l, cx + ui_esc(4), ly, an_c - ui_esc(8), lz_ui_alto(), 2, UI_TINTA);
				if (z->c->cumple)
					marca(M_CUMPLE, cx + ui_esc(8), ly + lz_ui_base(), t, legible(cc, bg, 300));
				else
					texto_t(cx + ui_esc(8), ly + lz_ui_base(), simbolo_de(z->c), t * 85 / 100, 0, legible(cc, bg, 300));
				recorta(z->c->titulo, an_c - ui_esc(16) - ancho_t("● ", t, 0), t * 85 / 100, 0, s, sizeof s);
				texto_t(cx + ui_esc(8) + ancho_t("● ", t * 85 / 100, 0), ly + lz_ui_base(), s, t * 85 / 100, 0, UI_TINTA);
				zona_vez(cx, ly, an_c, lz_ui_alto(), z);
				ly += lz_ui_alto() + 2;
			}
			lz_sin_recorte(&A.l);
		}
	}
	lz_raya_h(&A.l, x0, y0 + cab + todo_al - 1, an, UI_RAYA_FUERTE);
	/* las horas */
	y_h = y0 + cab + todo_al;
	horas_vis = (al - (y_h - y0)) / fila;
	if (horas_vis < 1)
		horas_vis = 1;
	if (A.hora0 + horas_vis > 24)
		A.hora0 = 24 - horas_vis < 0 ? 0 : 24 - horas_vis;
	lz_recorte(&A.l, x0, y_h, an, al - (y_h - y0));
	for (h = A.hora0; h < 24 && h < A.hora0 + horas_vis + 1; h++) {
		int yy = y_h + (h - A.hora0) * fila;

		snprintf(s, sizeof s, "%02d:00", h);
		texto_t(x0 + ui_esc(6), yy + lz_ui_base(), s, t * 85 / 100, 0, UI_TINTA_GRIS);
		lz_raya_h(&A.l, x0 + gut, yy, an - gut, UI_RAYA);
		lz_punteada_h(&A.l, x0 + gut, yy + fila / 2, an - gut, UI_RAYA);
		for (i = 0; i < ndias; i++) {
			zona_dia(x0 + gut + i * an_c, yy, an_c, fila / 2, d0 + i, h * 60);
			zona_dia(x0 + gut + i * an_c, yy + fila / 2, an_c, fila - fila / 2, d0 + i, h * 60 + 30);
		}
	}
	for (i = 0; i <= ndias; i++)
		lz_raya_v(&A.l, x0 + gut + i * an_c - (i == ndias), y0, al, UI_RAYA);
	/* la hora de ahora: una raya gruesa con un punto (la forma) */
	{
		i64 ya = ahora();
		int hd = dia_local(ya), hh, mi;

		utc_a_local(ya, NULL, NULL, NULL, &hh, &mi, NULL);
		if (hd >= d0 && hd < d0 + ndias) {
			int yy = y_h + (hh - A.hora0) * fila + mi * fila / 60, cx = x0 + gut + (hd - d0) * an_c;

			lz_rect(&A.l, cx, yy - 1, an_c, 3, UI_ACENTO);
			lz_circulo(&A.l, cx * 16, yy * 16, 5 * 16, UI_ACENTO);
		}
	}
	/* las citas con hora: carriles para las que se pisan */
	for (i = 0; i < ndias; i++) {
		int dia = d0 + i, cx = x0 + gut + i * an_c;
		int carril[200], nc = 0, idx[200], ni = 0, j;
		i64 fin_carril[16];

		for (k = 0; k < nv && ni < 200; k++)
			if (!v[k].c->todo_dia && dia_local(v[k].ini) <= dia && dia_local(v[k].fin > v[k].ini ? v[k].fin - 1 : v[k].ini) >= dia)
				idx[ni++] = k;
		for (j = 0; j < ni; j++) {
			int c;

			for (c = 0; c < nc; c++)
				if (fin_carril[c] <= v[idx[j]].ini)
					break;
			if (c == nc && nc < 16)
				nc++;
			if (c >= 16)
				c = 15;
			fin_carril[c] = v[idx[j]].fin > v[idx[j]].ini ? v[idx[j]].fin : v[idx[j]].ini + 1800;
			carril[j] = c;
		}
		for (j = 0; j < ni; j++) {
			const Vez *z = &v[idx[j]];
			i64 a0 = z->ini < inicio_dia(dia) ? inicio_dia(dia) : z->ini, a1 = z->fin > inicio_dia(dia + 1) ? inicio_dia(dia + 1) : z->fin;
			int h0, m0, h1, m1, yy, al_z, ancho = (an_c - ui_esc(8)) / (nc ? nc : 1), xx = cx + ui_esc(4) + carril[j] * ancho;
			u32 cc = color_de(z->c), bg = fondo_cita(cc);
			char hh[8], lin[400];
			int ly;

			utc_a_local(a0, NULL, NULL, NULL, &h0, &m0, NULL);
			utc_a_local(a1, NULL, NULL, NULL, &h1, &m1, NULL);
			if (a1 >= inicio_dia(dia + 1))
				h1 = 24, m1 = 0;
			yy = y_h + (h0 - A.hora0) * fila + m0 * fila / 60;
			al_z = ((h1 * 60 + m1) - (h0 * 60 + m0)) * fila / 60;
			if (al_z < lz_ui_alto())
				al_z = lz_ui_alto();
			lz_redondeado(&A.l, xx, yy + 1, ancho - 2, al_z - 2, 4, bg);
			lz_rect(&A.l, xx, yy + 1, ui_esc(5), al_z - 2, legible(cc, bg, 300));
			if (elegida(z))
				lz_marco_grueso(&A.l, xx, yy + 1, ancho - 2, al_z - 2, 2, UI_TINTA);
			lz_recorte(&A.l, xx, yy > y_h ? yy : y_h, ancho - 2, al_z);
			ly = yy + lz_ui_base() + 1;
			hora_de(z->ini, hh, sizeof hh);
			snprintf(lin, sizeof lin, "%s %s", simbolo_de(z->c), hh);
			texto_t(xx + ui_esc(9), ly, lin, t * 85 / 100, 0, UI_TINTA);
			if (al_z >= lz_ui_alto() * 2)
				ly += lz_ui_alto() - ui_esc(2);
			else {
				int w = ancho_t(lin, t * 85 / 100, 0) + ui_esc(6);

				recorta(z->c->titulo, ancho - w - ui_esc(14), t * 85 / 100, 1, lin, sizeof lin);
				texto_t(xx + ui_esc(9) + w, ly, lin, t * 85 / 100, 1, UI_TINTA);
				lin[0] = 0;
				ly += 1000;
			}
			if (ly < yy + al_z) {
				recorta(z->c->titulo[0] ? z->c->titulo : "(sin título)", ancho - ui_esc(16), t * 85 / 100, 1, lin, sizeof lin);
				texto_t(xx + ui_esc(9), ly, lin, t * 85 / 100, 1, UI_TINTA);
				ly += lz_ui_alto() - ui_esc(2);
			}
			if (ly < yy + al_z && z->c->lugar[0]) {
				recorta(z->c->lugar, ancho - ui_esc(16), t * 85 / 100, 0, lin, sizeof lin);
				texto_t(xx + ui_esc(9), ly, lin, t * 85 / 100, 0, UI_TINTA);
			}
			lz_recorte(&A.l, x0, y_h, an, al - (y_h - y0));
			zona_vez(xx, yy, ancho - 2, al_z, z);
		}
	}
	lz_sin_recorte(&A.l);
	free(v);
}

/* ---- Próximos ---- */
static void pinta_proximos(int x0, int y0, int an, int al)
{
	int hoy = dia_local(ahora()), d0 = A.dia < hoy ? A.dia : hoy, dia, k = 0, y = y0 + ui_esc(6), t = tam();
	Vez *v;
	int nv = veces(d0, d0 + 61, &v);
	char s[500];

	lz_recorte(&A.l, x0, y0, an, al);
	for (dia = d0; dia <= d0 + 60 && y < y0 + al; dia++) {
		const char *fe = festivo(dia, NULL);
		int hay = fe != NULL, j;

		for (j = k; j < nv && dia_de_vez(&v[j]) <= dia; j++)
			hay = 1;
		if (!hay && dia != hoy)
			continue;
		fecha_larga(dia, s, sizeof s);
		if (dia == hoy)
			strncat(s, " · HOY", sizeof s - strlen(s) - 1);
		texto_t(x0 + ui_esc(16), y + lz_ui_base() * 6 / 5, s, t * 6 / 5, 1, UI_TINTA);
		if (dia == hoy)
			lz_rect(&A.l, x0 + ui_esc(6), y + 2, ui_esc(4), lz_ui_alto() * 6 / 5 - 4, UI_ACENTO);
		zona_dia(x0, y, an, lz_ui_alto() * 6 / 5, dia, -1);
		y += lz_ui_alto() * 6 / 5 + ui_esc(4);
		if (fe) {
			int w = marca(M_FESTIVO, x0 + ui_esc(40), y + lz_ui_base(), t, UI_TINTA_GRIS);

			snprintf(s, sizeof s, "Festivo: %s", fe);
			texto_t(x0 + ui_esc(40) + w, y + lz_ui_base(), s, t, 0, UI_TINTA_GRIS);
			y += lz_ui_alto();
		}
		for (; k < nv && dia_de_vez(&v[k]) <= dia; k++) {
			const Vez *z = &v[k];
			char hh[40];
			u32 cc = color_de(z->c);

			if (dia_de_vez(z) < dia)
				continue;
			if (z->c->todo_dia)
				snprintf(hh, sizeof hh, "todo el día");
			else {
				char a[8], b[8];

				hora_de(z->ini, a, sizeof a);
				hora_de(z->fin, b, sizeof b);
				snprintf(hh, sizeof hh, "%s–%s", a, b);
			}
			if (elegida(z))
				lz_marco_grueso(&A.l, x0 + ui_esc(30), y, an - ui_esc(46), lz_ui_alto(), 2, UI_TINTA);
			texto_t(x0 + ui_esc(40), y + lz_ui_base(), hh, t, 0, UI_TINTA_GRIS);
			if (z->c->cumple)
				marca(M_CUMPLE, x0 + ui_esc(40) + ancho_t("00:00–00:00  ", t, 0), y + lz_ui_base(), t, legible(cc, UI_BLANCO, 300));
			else
				texto_t(x0 + ui_esc(40) + ancho_t("00:00–00:00  ", t, 0), y + lz_ui_base(), simbolo_de(z->c), t, 0, legible(cc, UI_BLANCO, 300));
			snprintf(s, sizeof s, "%s%s%s", z->c->titulo[0] ? z->c->titulo : "(sin título)", z->c->lugar[0] ? " · " : "", z->c->lugar);
			texto_t(x0 + ui_esc(40) + ancho_t("00:00–00:00  ● ", t, 0), y + lz_ui_base(), s, t, 0, UI_TINTA);
			zona_vez(x0, y, an, lz_ui_alto(), z);
			y += lz_ui_alto();
		}
		y += ui_esc(10);
	}
	if (nv == 0 && !festivo(hoy, NULL))
		texto_t(x0 + ui_esc(40), y + lz_ui_base(), "Nada apuntado. «Nueva cita» (Ctrl+N) para apuntar algo.", t, 0, UI_TINTA_GRIS);
	lz_sin_recorte(&A.l);
	free(v);
}

/* ---- Contactos ---- */
static int casa_busca(const Contacto *c)
{
	int k;

	if (!A.busca[0])
		return 1;
	if (strcasestr(c->nombre, A.busca) || strcasestr(c->organizacion, A.busca))
		return 1;
	for (k = 0; k < VC_MAX; k++)
		if (strcasestr(c->correo[k], A.busca) || strstr(c->telefono[k], A.busca))
			return 1;
	return 0;
}

static void pinta_contactos(int x0, int y0, int an, int al)
{
	int t = tam(), an_l = an * 34 / 100, y = y0 + ui_esc(8), i, fila = lz_ui_alto() + ui_esc(8);
	char s[400];
	const Contacto *c;

	if (an_l < ancho_t("MMMMMMMMMMMMMMMMMM", t, 0))
		an_l = ancho_t("MMMMMMMMMMMMMMMMMM", t, 0);
	/* la búsqueda */
	lz_redondeado(&A.l, x0 + ui_esc(10), y, an_l - ui_esc(20), lz_ui_alto() + ui_esc(8), 6, UI_BLANCO);
	lz_marco_redondeado(&A.l, x0 + ui_esc(10), y, an_l - ui_esc(20), lz_ui_alto() + ui_esc(8), 6, UI_RAYA_FUERTE);
	ui_icono(&A.l, IC_BUSCAR, x0 + ui_esc(16), y + ui_esc(4), lz_ui_alto(), 0);
	snprintf(s, sizeof s, "%s", A.busca[0] ? A.busca : "Buscar (escriba)");
	texto_t(x0 + ui_esc(20) + lz_ui_alto(), y + ui_esc(4) + lz_ui_base(), s, t, 0, A.busca[0] ? UI_TINTA : UI_TINTA_GRIS);
	y += lz_ui_alto() + ui_esc(16);
	lz_raya_v(&A.l, x0 + an_l, y0, al, UI_RAYA);
	lz_recorte(&A.l, x0, y, an_l, y0 + al - y);
	for (i = 0; i < n_contactos && y < y0 + al; i++) {
		if (!casa_busca(&contactos[i]))
			continue;
		if (A.contacto < 0)
			A.contacto = i;
		if (i == A.contacto) {
			lz_rect(&A.l, x0, y, an_l, fila, UI_PULSADO);
			lz_rect(&A.l, x0, y, ui_esc(4), fila, UI_ACENTO);
		}
		recorta(contactos[i].nombre, an_l - ui_esc(24), t, i == A.contacto, s, sizeof s);
		texto_t(x0 + ui_esc(14), y + (fila - lz_ui_alto()) / 2 + lz_ui_base(), s, t, i == A.contacto, UI_TINTA);
		if (nZ < MAX_ZONAS) {
			zona_dia(x0, y, an_l, fila, -1, -1);
			Z[nZ - 1].contacto = i;
		}
		y += fila;
	}
	lz_sin_recorte(&A.l);
	if (!n_contactos) {
		texto_t(x0 + an_l + ui_esc(24), y0 + ui_esc(30), "Aún no hay contactos: «Nuevo contacto», o «Importar…» un .vcf,", t, 0, UI_TINTA_GRIS);
		texto_t(x0 + an_l + ui_esc(24), y0 + ui_esc(30) + lz_ui_alto(), "o sincronice con el móvil.", t, 0, UI_TINTA_GRIS);
		return;
	}
	if (A.contacto < 0 || A.contacto >= n_contactos)
		return;
	c = &contactos[A.contacto];
	{
		int x = x0 + an_l + ui_esc(28), yy = y0 + ui_esc(20), lab = ancho_t("Organización  ", t, 1), k;
		char v[300];

		texto_t(x, yy + lz_ui_base() * 3 / 2, c->nombre, t * 3 / 2, 1, UI_TINTA);
		yy += lz_ui_alto() * 3 / 2 + ui_esc(14);
		lz_raya_h(&A.l, x, yy - ui_esc(6), an - an_l - ui_esc(56), UI_RAYA);
#define FILA(et, val)                                                                                          \
	do {                                                                                                   \
		texto_t(x, yy + lz_ui_base(), et, t, 0, UI_TINTA_GRIS);                                         \
		recorta(val, an - an_l - lab - ui_esc(60), t, 0, s, sizeof s);                                  \
		texto_t(x + lab, yy + lz_ui_base(), s, t, 0, UI_TINTA);                                         \
		yy += lz_ui_alto() + ui_esc(6);                                                                 \
	} while (0)
		for (k = 0; k < VC_MAX; k++)
			if (c->correo[k][0])
				FILA(k ? "" : "Correo", c->correo[k]);
		for (k = 0; k < VC_MAX; k++)
			if (c->telefono[k][0])
				FILA(k ? "" : "Teléfono", c->telefono[k]);
		if (c->direccion[0])
			FILA("Dirección", c->direccion);
		if (c->organizacion[0])
			FILA("Organización", c->organizacion);
		if (c->cumple_m) {
			if (c->cumple_a)
				snprintf(v, sizeof v, "%d de %s de %d", c->cumple_d, MESES[c->cumple_m - 1], c->cumple_a);
			else
				snprintf(v, sizeof v, "%d de %s", c->cumple_d, MESES[c->cumple_m - 1]);
			FILA("Cumpleaños", v);
		}
		if (c->notas && c->notas[0]) {
			char *p = strdup(c->notas), *q, *sv;
			int primera = 1;

			for (q = strtok_r(p, "\n", &sv); q && yy < y0 + al - lz_ui_alto() * 3; q = strtok_r(NULL, "\n", &sv)) {
				FILA(primera ? "Notas" : "", q);
				primera = 0;
			}
			free(p);
		}
#undef FILA
		yy += ui_esc(10);
		texto_t(x, yy + lz_ui_base(), "Intro: cambiarlo · Supr: borrarlo", t * 85 / 100, 0, UI_TINTA_GRIS);
	}
}

/* ---- todo ---- */
static void pinta(void)
{
	int an = A.l.an, al = A.l.al, y, h_est = ui_alto_estado(), t = tam(), x;
	char s[400], est[600];
	ui_boton *b;

	nZ = 0;
	/* lo de la cinta que cambia */
	for (int k = O_DIA; k <= O_PROXIMOS; k++)
		if ((b = ui_cinta_boton(&cinta, k)))
			b->activo = A.vista == k - O_DIA;
	if ((b = ui_cinta_boton(&cinta, O_CONTACTOS)))
		b->activo = A.vista == V_CONTACTOS;
	for (int k = 0; k < cinta.n_rapidos; k++)
		if (cinta.rapidos[k].id == O_TEMA)
			cinta.rapidos[k].activo = ui_t->oscuro;
	if ((b = ui_cinta_boton(&cinta, O_TEMA)))
		b->activo = ui_t->oscuro;
	lz_rect(&A.l, 0, 0, an, al, UI_BLANCO);
	y = ui_cinta_pinta(&A.l, 0, 0, an, &cinta, c_encima, c_pulsado, c_encima_p, c_encima_r, c_pulsado_r);
	ui_cinta_dice(&cinta, "agenda");
	/* el periodo y la leyenda */
	{
		int alto = lz_ui_alto() * 2;

		lz_rect(&A.l, 0, y, an, alto, UI_FONDO2);
		titulo_periodo(s, sizeof s);
		texto_t(ui_esc(16), y + (alto - lz_ui_alto() * 3 / 2) / 2 + lz_ui_base() * 3 / 2, s, t * 3 / 2, 1, UI_TINTA);
		x = an - ui_esc(16);
		if (A.vista != V_CONTACTOS)
			for (int k = n_cals - 1; k >= 0; k--) {
				char ley[140];
				int w;

				if (!cals[k].visible)
					continue;
				snprintf(ley, sizeof ley, "%s %s", cals[k].simbolo, cals[k].nombre);
				w = ancho_t(ley, t, 0);
				x -= w;
				if (x < an / 2)
					break;
				texto_t(x, y + (alto - lz_ui_alto()) / 2 + lz_ui_base(), cals[k].simbolo, t, 0, legible(cals[k].color, UI_FONDO2, 300));
				texto_t(x + ancho_t(cals[k].simbolo, t, 0) + ancho_t(" ", t, 0), y + (alto - lz_ui_alto()) / 2 + lz_ui_base(), cals[k].nombre, t, 0,
					UI_TINTA);
				x -= ui_esc(18);
			}
		lz_raya_h(&A.l, 0, y + alto - 1, an, UI_RAYA);
		y += alto;
	}
	A.y_cuerpo = y;
	A.al_cuerpo = al - y - h_est;
	switch (A.vista) {
	case V_MES:
		pinta_mes(0, y, an, A.al_cuerpo);
		break;
	case V_SEMANA:
		pinta_horas(0, y, an, A.al_cuerpo, lunes_de(A.dia), 7);
		break;
	case V_DIA:
		pinta_horas(0, y, an, A.al_cuerpo, A.dia, 1);
		break;
	case V_PROXIMOS:
		pinta_proximos(0, y, an, A.al_cuerpo);
		break;
	default:
		pinta_contactos(0, y, an, A.al_cuerpo);
	}
	/* la barra de estado */
	{
		const char *fe = festivo(A.dia, NULL);
		Vez *v;
		int n = veces(A.dia, A.dia + 1, &v);

		free(v);
		fecha_larga(A.dia, s, sizeof s);
		snprintf(est, sizeof est, "%s%s%s|%d %s|%s", s, fe ? " · Festivo: " : "", fe ? fe : "", n, n == 1 ? "cita" : "citas",
			 A.estado[0] ? A.estado : AGENDA_PROGRAMA);
		ui_estado(&A.l, 0, al - h_est, an, est);
	}
	if (A.cuadro)
		ui_cuadro_pinta(&A.l, A.cuadro);
	so_mapa(A.v, 0, 0, an, al, A.l.p, A.l.paso);
	A.sucio = 0;
}

/* ===================================================================== */
/*  Los cuadros                                                           */
/* ===================================================================== */
static ui_control C[40];
static int nC;
static ui_cuadro Q;
#define H (ui_alto_control())
/* la contraseña de verdad (en el campo se ven «•») */
static char clave_real[128];
static int id_clave = -1;

static ui_control *ctl(int tipo, int id, int x, int y, int an, const char *rot)
{
	ui_control *c;

	if (nC >= 40)
		nC = 39;
	c = &C[nC++];
	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = rot;
	return c;
}

static void nuevo_cuadro(const char *titulo, int an, int al)
{
	memset(&Q, 0, sizeof Q);
	memset(C, 0, sizeof C);
	nC = 0;
	id_clave = -1;
	Q.titulo = titulo;
	Q.an = an;
	Q.al = al;
}

static ui_control *campo(int id, int x, int y, int an, const char *v)
{
	ui_control *c = ctl(UC_CAMPO, id, x, y, an, NULL);

	copia(c->valor, v ? v : "", sizeof c->valor);
	return c;
}

static ui_control *boton(int id, int x, int y, int an, const char *t, int principal)
{
	ui_control *c = ctl(UC_BOTON, id, x, y, an, t);

	c->principal = principal;
	return c;
}

static ui_control *desple(int id, int x, int y, int an, const char *ops, int e)
{
	ui_control *c = ctl(UC_DESPLEGABLE, id, x, y, an, NULL);

	c->opciones = ops;
	c->elegida = e;
	return c;
}

static ui_control *c_(int id)
{
	int i;

	for (i = 0; i < nC; i++)
		if (C[i].id == id)
			return &C[i];
	return &C[39];	/* (no debería pasar: uno de sobra, sin uso) */
}

static void abre_cuadro(void (*f)(int))
{
	int i;

	Q.c = C;
	Q.n = nC;
	Q.cerrado = -9999;
	Q.pulsado = -1;
	Q.menu_de = -1;
	Q.arrastra = -1;
	Q.foco = 0;
	for (i = 0; i < Q.n; i++)
		if (!C[i].apagado && C[i].tipo != UC_ROTULO && C[i].tipo != UC_TEXTO && C[i].tipo != UC_MUESTRA) {
			Q.foco = i;
			break;
		}
	if (Q.foco < Q.n && C[Q.foco].tipo == UC_CAMPO)
		C[Q.foco].cursor = (int)utf8_cuenta(C[Q.foco].valor, largo(C[Q.foco].valor));
	A.cuadro = &Q;
	A.al_cerrar = f;
	A.sucio = 1;
	dice("agenda: cuadro «%s»", Q.titulo);
}

/* el ancho de una columna de rótulos */
static int col_rotulos(const char *const *r, int n)
{
	int i, w = 0;

	for (i = 0; i < n; i++)
		if (lz_ui_ancho(r[i]) > w)
			w = lz_ui_ancho(r[i]);
	return w + ui_esc(30);
}

static void mensaje(const char *titulo, const char *t)
{
	static char texto[1200];
	int an = ui_esc(560), lineas = 1;
	const char *p;

	copia(texto, t, sizeof texto);
	for (p = texto; *p; p++)
		lineas += *p == '\n';
	nuevo_cuadro(titulo, an, lineas * lz_ui_alto() + H + ui_esc(48));
	ctl(UC_TEXTO, 0, ui_esc(18), ui_esc(14), an - ui_esc(36), texto)->al = lineas * lz_ui_alto();
	boton(1, an - ui_esc(130), lineas * lz_ui_alto() + ui_esc(30), ui_esc(112), "Aceptar", 1);
	abre_cuadro(NULL);
}

/* ---- la cita ---- */
static const char *const REPITE = "No se repite|Cada día|Cada semana|Cada mes|Cada año|Los días laborables (lu a vi)";
static const char *const AVISOS = "Sin aviso|A la hora|5 minutos antes|10 minutos antes|15 minutos antes|30 minutos antes|1 hora antes|2 horas antes|1 día antes|2 días antes|1 semana antes";
static const int avisos_min[] = { -1, 0, 5, 10, 15, 30, 60, 120, 1440, 2880, 10080 };
static char ops_cals[MAX_CALENDARIOS * 100];
static Cita editando;
static int editando_nueva;
static i64 editando_vez;

enum { K_TITULO = 10, K_LUGAR, K_DIA, K_TODO, K_INI, K_FIN, K_REPITE, K_HASTA, K_AVISO, K_CAL, K_NOTAS, K_GUARDAR, K_BORRAR, K_QUITA_VEZ,
       K_CANCELAR };

static void al_cerrar_cita(int id);

static void abre_cita(const Cita *c, int nueva, i64 id_vez)
{
	int an = ui_esc(640), x0 = ui_esc(18), y = ui_esc(14), paso, xc, wc, i, k;
	static const char *const rot[] = { "Título", "Lugar", "Día", "Empieza", "Repetir", "Aviso", "Calendario", "Notas" };
	char t[300];
	ui_control *z;

	cita_limpia(&editando);
	cita_copia(&editando, c);
	editando_nueva = nueva;
	editando_vez = id_vez;
	paso = H + ui_esc(10);
	xc = x0 + col_rotulos(rot, 8);
	wc = an - xc - x0;
	nuevo_cuadro(nueva ? "Nueva cita" : "La cita", an, paso * 8 + H + ui_esc(34));
	ctl(UC_ROTULO, 0, x0, y, 0, "&Título");
	campo(K_TITULO, xc, y, wc, c->titulo);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Lugar");
	campo(K_LUGAR, xc, y, wc, c->lugar);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Día");
	{
		int d, m, a, dia = c->todo_dia ? c->dia_ini : dia_local(c->ini);

		if (id_vez && !nueva)
			dia = c->todo_dia ? (int)id_vez : dia_local(id_vez);
		de_numero(dia, &d, &m, &a);
		snprintf(t, sizeof t, "%02d/%02d/%04d", d, m, a);
	}
	campo(K_DIA, xc, y, ui_esc(150), t);
	z = ctl(UC_CASILLA, K_TODO, xc + ui_esc(170), y, ui_esc(200), "T&odo el día");
	z->marcado = c->todo_dia;
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Empieza");
	if (c->todo_dia)
		snprintf(t, sizeof t, "09:00");
	else
		hora_de(c->ini, t, sizeof t);
	campo(K_INI, xc, y, ui_esc(100), t);
	ctl(UC_ROTULO, 0, xc + ui_esc(120), y, 0, "&acaba");
	if (c->todo_dia)
		snprintf(t, sizeof t, "10:00");
	else
		hora_de(c->fin, t, sizeof t);
	campo(K_FIN, xc + ui_esc(120) + lz_ui_ancho("acaba") + ui_esc(12), y, ui_esc(100), t);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Repetir");
	k = 0;
	if (strcasestr(c->rrule, "FREQ=DAILY"))
		k = 1;
	else if (strcasestr(c->rrule, "FREQ=WEEKLY"))
		k = strcasestr(c->rrule, "BYDAY=MO,TU,WE,TH,FR") ? 5 : 2;
	else if (strcasestr(c->rrule, "FREQ=MONTHLY"))
		k = 3;
	else if (strcasestr(c->rrule, "FREQ=YEARLY"))
		k = 4;
	desple(K_REPITE, xc, y, ui_esc(300), REPITE, k);
	ctl(UC_ROTULO, 0, xc + ui_esc(316), y, 0, "&hasta");
	t[0] = 0;
	{
		const char *u = strcasestr(c->rrule, "UNTIL=");

		if (u && strlen(u) >= 14)
			snprintf(t, sizeof t, "%.2s/%.2s/%.4s", u + 12, u + 10, u + 6);
	}
	campo(K_HASTA, xc + ui_esc(316) + lz_ui_ancho("hasta") + ui_esc(12), y, wc - ui_esc(316) - lz_ui_ancho("hasta") - ui_esc(12), t);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "A&viso");
	for (k = 0, i = 0; i < (int)(sizeof avisos_min / sizeof avisos_min[0]); i++)
		if (avisos_min[i] == c->aviso)
			k = i;
	desple(K_AVISO, xc, y, ui_esc(300), AVISOS, k);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Calendario");
	ops_cals[0] = 0;
	for (k = 0, i = 0; i < n_cals; i++) {
		char e[120];

		snprintf(e, sizeof e, "%s%s %s", i ? "|" : "", cals[i].simbolo, cals[i].nombre);
		strncat(ops_cals, e, sizeof ops_cals - strlen(ops_cals) - 1);
		if (!strcmp(cals[i].carpeta, c->calendario))
			k = i;
	}
	desple(K_CAL, xc, y, ui_esc(300), ops_cals, k);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Notas");
	{
		/* (las notas, en una línea: los saltos, « ¶ ») */
		char n[260];
		size_t j = 0;
		const char *p;

		for (p = c->notas ? c->notas : ""; *p && j + 4 < sizeof n; p++)
			if (*p == '\n') {
				memcpy(n + j, " ¶ ", 4);
				j += 4;
			} else
				n[j++] = *p;
		n[j] = 0;
		campo(K_NOTAS, xc, y, wc, n);
	}
	y += paso + ui_esc(10);
	{
		int bw = ui_esc(130), bx = an - x0 - bw;

		boton(K_GUARDAR, bx - 2 * (bw + ui_esc(10)), y, bw, "Guardar", 1);
		boton(K_CANCELAR, bx, y, bw, "Cancelar", 0)->cancela = 1;
		if (!nueva) {
			boton(K_BORRAR, x0, y, bw, c->rrule[0] ? "Borrar todas" : "Borrar", 0);
			if (c->rrule[0] && id_vez)
				boton(K_QUITA_VEZ, x0 + bw + ui_esc(10), y, bw + ui_esc(30), "Quitar esta vez", 0);
		}
		/* (Guardar, a la izquierda de Cancelar) */
		c_(K_GUARDAR)->x = bx - bw - ui_esc(10);
	}
	abre_cuadro(al_cerrar_cita);
}

static int cita_del_cuadro(Cita *c, char *por, size_t cabe)
{
	int dia = lee_fecha(c_(K_DIA)->valor), mi, mf, d, m, a, k;
	char n[1000];
	const char *p;
	size_t j = 0;

	if (dia < 0) {
		snprintf(por, cabe, "El día está mal escrito: póngalo como 30/11/2026.");
		return -1;
	}
	copia(c->titulo, c_(K_TITULO)->valor, sizeof c->titulo);
	copia(c->lugar, c_(K_LUGAR)->valor, sizeof c->lugar);
	c->todo_dia = c_(K_TODO)->marcado;
	de_numero(dia, &d, &m, &a);
	if (c->todo_dia) {
		int largo_ = c->dia_fin - c->dia_ini;

		c->dia_ini = dia;
		c->dia_fin = dia + (largo_ > 0 && editando.todo_dia ? largo_ : 1);
		c->en_utc = 0;
	} else {
		mi = lee_hora(c_(K_INI)->valor);
		mf = lee_hora(c_(K_FIN)->valor);
		if (mi < 0 || mf < 0) {
			snprintf(por, cabe, "La hora está mal escrita: póngala como 17:30.");
			return -1;
		}
		c->ini = local_a_utc(a, m, d, mi / 60, mi % 60, 0);
		c->fin = mf > mi ? local_a_utc(a, m, d, mf / 60, mf % 60, 0) : c->ini + (mf == mi ? 0 : 86400 - (mi - mf) * 60);
		c->en_utc = 0;
	}
	k = c_(K_REPITE)->elegida;
	if (k == 0)
		c->rrule[0] = 0;
	else {
		static const char *const fr[] = { "", "FREQ=DAILY", "FREQ=WEEKLY", "FREQ=MONTHLY", "FREQ=YEARLY", "FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR" };
		const char *h = c_(K_HASTA)->valor;
		/* lo de antes, si es del mismo tipo (para no perder un BYDAY del móvil) */
		int igual = editando.rrule[0] && strcasestr(editando.rrule, fr[k] + 0) && k != 5;

		if (igual)
			snprintf(c->rrule, sizeof c->rrule, "%s", editando.rrule);
		else
			snprintf(c->rrule, sizeof c->rrule, "%s", fr[k]);
		/* el «hasta» (o quitarlo) */
		{
			char *u = strcasestr(c->rrule, ";UNTIL=");

			if (u) {
				char *e = strchr(u + 1, ';');

				memmove(u, e ? e : u + strlen(u), strlen(e ? e : u + strlen(u)) + 1);
			}
		}
		if (h[0]) {
			int hd = lee_fecha(h), dd, mm, aa;
			size_t l = strlen(c->rrule);

			if (hd < 0) {
				snprintf(por, cabe, "El «hasta» está mal escrito: póngalo como 31/12/2026, o déjelo vacío.");
				return -1;
			}
			de_numero(hd, &dd, &mm, &aa);
			if (c->todo_dia)
				snprintf(c->rrule + l, sizeof c->rrule - l, ";UNTIL=%04d%02d%02d", aa, mm, dd);
			else {
				i64 t = local_a_utc(aa, mm, dd, 23, 59, 59);
				int a2, m2, d2;
				i64 s = t % 86400;

				de_numero((int)((t - s) / 86400), &d2, &m2, &a2);
				snprintf(c->rrule + l, sizeof c->rrule - l, ";UNTIL=%04d%02d%02dT%02d%02d%02dZ", a2, m2, d2, (int)(s / 3600),
					 (int)(s / 60 % 60), (int)(s % 60));
			}
		}
	}
	c->aviso = avisos_min[c_(K_AVISO)->elegida];
	k = c_(K_CAL)->elegida;
	if (k >= 0 && k < n_cals)
		copia(c->calendario, cals[k].carpeta, sizeof c->calendario);
	for (p = c_(K_NOTAS)->valor; *p && j + 1 < sizeof n; p++)
		if (!strncmp(p, " ¶ ", 4)) {
			n[j++] = '\n';
			p += 3;
		} else
			n[j++] = *p;
	n[j] = 0;
	free(c->notas);
	c->notas = n[0] ? strdup(n) : NULL;
	return 0;
}

static void al_cerrar_cita(int id)
{
	char por[300];

	if (id == K_GUARDAR) {
		Cita c;
		char cal_antes[64];

		cita_copia(&c, &editando);
		snprintf(cal_antes, sizeof cal_antes, "%s", editando.calendario);
		if (cita_del_cuadro(&c, por, sizeof por)) {
			cita_limpia(&c);
			mensaje("No se puede guardar", por);
			return;
		}
		/* (cambia de calendario: fuera del de antes) */
		if (!editando_nueva && strcmp(cal_antes, c.calendario))
			almacen_borra_cita(c.uid, cal_antes);
		if (almacen_guarda_cita(&c))
			mensaje("No se puede guardar", "La cita no se ha podido guardar en el disco.");
		else {
			Vez z;

			memset(&z, 0, sizeof z);
			z.c = &c;
			z.id_vez = c.todo_dia ? c.dia_ini : c.ini;
			elige_vez(&z);
			A.dia = c.todo_dia ? c.dia_ini : dia_local(c.ini);
			snprintf(A.estado, sizeof A.estado, "Guardada «%s»", c.titulo);
			dice("agenda: guardada «%s» (%s)", c.titulo, c.uid);
		}
		cita_limpia(&c);
	} else if (id == K_BORRAR) {
		almacen_borra_cita(editando.uid, editando.calendario);
		snprintf(A.estado, sizeof A.estado, "Borrada «%s»", editando.titulo);
		A.sel_uid[0] = 0;
	} else if (id == K_QUITA_VEZ) {
		almacen_quita_vez(editando.uid, editando.calendario, editando_vez);
		snprintf(A.estado, sizeof A.estado, "Quitada esa vez de «%s»", editando.titulo);
		A.sel_uid[0] = 0;
	}
	A.sucio = 1;
}

static const Cita *cita_elegida(i64 *vez)
{
	int i;

	if (!A.sel_uid[0])
		return NULL;
	for (i = 0; i < n_citas; i++)
		if (!strcmp(citas[i].uid, A.sel_uid) && !strcmp(citas[i].calendario, A.sel_cal) && !citas[i].recur_id) {
			*vez = A.sel_vez;
			return &citas[i];
		}
	for (i = 0; i < n_citas; i++)
		if (!strcmp(citas[i].uid, A.sel_uid) && !strcmp(citas[i].calendario, A.sel_cal)) {
			*vez = A.sel_vez;
			return &citas[i];
		}
	return NULL;
}

static void nueva_cita(int dia, int minuto)
{
	Cita c;
	int d, m, a, k;

	memset(&c, 0, sizeof c);
	uid_nuevo(c.uid, sizeof c.uid);
	de_numero(dia, &d, &m, &a);
	if (minuto < 0) {
		int h;

		utc_a_local(ahora(), NULL, NULL, NULL, &h, NULL, NULL);
		minuto = (h + 1) * 60;
		if (minuto > 22 * 60)
			minuto = 9 * 60;
	}
	c.ini = local_a_utc(a, m, d, minuto / 60, minuto % 60, 0);
	c.fin = c.ini + 3600;
	c.aviso = 15;
	for (k = 0; k < n_cals && !cals[k].visible; k++)
		;
	copia(c.calendario, cals[k < n_cals ? k : 0].carpeta, sizeof c.calendario);
	abre_cita(&c, 1, 0);
	cita_limpia(&c);
}

static void abre_elegida(void)
{
	i64 vez;
	const Cita *c = cita_elegida(&vez);

	if (!c)
		return;
	if (c->cumple) {
		/* (un cumpleaños: el contacto) */
		int i;

		for (i = 0; i < n_contactos; i++)
			if (!strcmp(c->uid + 7, contactos[i].uid)) {
				A.vista = V_CONTACTOS;
				A.contacto = i;
				A.busca[0] = 0;
			}
		A.sucio = 1;
		return;
	}
	abre_cita(c, 0, vez);
}

/* ---- el contacto ---- */
static Contacto ed_contacto;
static int contacto_nuevo;
enum { T_NOMBRE = 40, T_APELLIDOS, T_CORREO, T_CORREO2, T_TEL, T_TEL2, T_DIR, T_ORG, T_CUMPLE, T_NOTAS, T_GUARDAR, T_CANCELAR, T_BORRAR };

static void al_cerrar_contacto(int id)
{
	Contacto *c = &ed_contacto;

	if (id == T_GUARDAR) {
		const char *cu = c_(T_CUMPLE)->valor;
		int d = 0, m = 0, a = 0;

		copia(c->nombre_pila, c_(T_NOMBRE)->valor, sizeof c->nombre_pila);
		copia(c->apellidos, c_(T_APELLIDOS)->valor, sizeof c->apellidos);
		snprintf(c->nombre, sizeof c->nombre, "%s%s%s", c->nombre_pila, c->nombre_pila[0] && c->apellidos[0] ? " " : "", c->apellidos);
		copia(c->correo[0], c_(T_CORREO)->valor, sizeof c->correo[0]);
		copia(c->correo[1], c_(T_CORREO2)->valor, sizeof c->correo[1]);
		copia(c->telefono[0], c_(T_TEL)->valor, sizeof c->telefono[0]);
		copia(c->telefono[1], c_(T_TEL2)->valor, sizeof c->telefono[1]);
		copia(c->direccion, c_(T_DIR)->valor, sizeof c->direccion);
		copia(c->organizacion, c_(T_ORG)->valor, sizeof c->organizacion);
		if (cu[0] && (sscanf(cu, "%d/%d/%d", &d, &m, &a) < 2 || m < 1 || m > 12 || d < 1 || d > 31)) {
			mensaje("No se puede guardar", "El cumpleaños está mal escrito: póngalo como 3/12 o 3/12/1950.");
			return;
		}
		c->cumple_d = cu[0] ? d : 0;
		c->cumple_m = cu[0] ? m : 0;
		c->cumple_a = cu[0] ? (a && a < 100 ? a + 1900 : a) : 0;
		free(c->notas);
		c->notas = c_(T_NOTAS)->valor[0] ? strdup(c_(T_NOTAS)->valor) : NULL;
		if (!c->nombre[0] && !c->correo[0][0]) {
			mensaje("No se puede guardar", "Ponga al menos el nombre o el correo.");
			return;
		}
		if (almacen_guarda_contacto(c))
			mensaje("No se puede guardar", "El contacto no se ha podido guardar en el disco.");
		else {
			int i;

			for (i = 0; i < n_contactos; i++)
				if (!strcmp(contactos[i].uid, c->uid))
					A.contacto = i;
			snprintf(A.estado, sizeof A.estado, "Guardado «%s»", c->nombre);
			dice("agenda: contacto guardado «%s»", c->nombre);
		}
	} else if (id == T_BORRAR) {
		almacen_borra_contacto(c->uid);
		A.contacto = -1;
	}
	A.sucio = 1;
}

static void abre_contacto(const Contacto *o, int nuevo)
{
	int an = ui_esc(620), x0 = ui_esc(18), y = ui_esc(14), paso = H + ui_esc(10), xc, wc;
	static const char *const rot[] = { "Nombre", "Apellidos", "Correo", "Otro correo", "Teléfono", "Otro teléfono", "Dirección", "Organización",
					   "Cumpleaños", "Notas" };
	char t[40];

	contacto_limpia(&ed_contacto);
	ed_contacto = *o;
	ed_contacto.notas = o->notas ? strdup(o->notas) : NULL;
	ed_contacto.otras = o->otras ? strdup(o->otras) : NULL;
	contacto_nuevo = nuevo;
	xc = x0 + col_rotulos(rot, 10);
	wc = an - xc - x0;
	nuevo_cuadro(nuevo ? "Contacto nuevo" : "El contacto", an, paso * 10 + H + ui_esc(34));
	ctl(UC_ROTULO, 0, x0, y, 0, "&Nombre");
	campo(T_NOMBRE, xc, y, wc, o->nombre_pila[0] || o->apellidos[0] ? o->nombre_pila : o->nombre);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Apellidos");
	campo(T_APELLIDOS, xc, y, wc, o->apellidos);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Correo");
	campo(T_CORREO, xc, y, wc, o->correo[0]);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "Otro correo");
	campo(T_CORREO2, xc, y, wc, o->correo[1]);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Teléfono");
	campo(T_TEL, xc, y, wc, o->telefono[0]);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "Otro teléfono");
	campo(T_TEL2, xc, y, wc, o->telefono[1]);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Dirección");
	campo(T_DIR, xc, y, wc, o->direccion);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Organización");
	campo(T_ORG, xc, y, wc, o->organizacion);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "C&umpleaños");
	t[0] = 0;
	if (o->cumple_m)
		snprintf(t, sizeof t, o->cumple_a ? "%d/%d/%d" : "%d/%d", o->cumple_d, o->cumple_m, o->cumple_a);
	campo(T_CUMPLE, xc, y, ui_esc(180), t);
	ctl(UC_ROTULO, 0, xc + ui_esc(196), y, 0, "(día/mes, y el año si se sabe)");
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "No&tas");
	campo(T_NOTAS, xc, y, wc, o->notas);
	y += paso + ui_esc(10);
	boton(T_GUARDAR, an - x0 - 2 * ui_esc(130) - ui_esc(10), y, ui_esc(130), "Guardar", 1);
	boton(T_CANCELAR, an - x0 - ui_esc(130), y, ui_esc(130), "Cancelar", 0)->cancela = 1;
	if (!nuevo)
		boton(T_BORRAR, x0, y, ui_esc(130), "Borrar", 0);
	abre_cuadro(al_cerrar_contacto);
}

/* ---- el servidor ---- */
enum { S_URL = 60, S_USUARIO, S_CLAVE, S_GUARDAR, S_CANCELAR, S_CONFIAR, S_NO };
static void sincroniza(void);

static void al_cerrar_servidor(int id)
{
	if (id != S_GUARDAR)
		return;
	copia(cuenta.url, c_(S_URL)->valor, sizeof cuenta.url);
	copia(cuenta.usuario, c_(S_USUARIO)->valor, sizeof cuenta.usuario);
	copia(cuenta.clave, clave_real, sizeof cuenta.clave);
	memset(clave_real, 0, sizeof clave_real);
	cuenta.cal_home[0] = cuenta.libreta[0] = 0;
	if (cuenta_guarda())
		mensaje("No se puede guardar", "No se ha podido guardar la cuenta.");
	else
		sincroniza();
}

static void abre_servidor(void)
{
	int an = ui_esc(640), x0 = ui_esc(18), y = ui_esc(14), paso = H + ui_esc(10), xc, wc, k;
	static const char *const rot[] = { "Dirección", "Usuario", "Contraseña" };
	ui_control *c;
	static const char *const ayuda =
		"La del servidor de su móvil, la misma para el calendario y los contactos:\n"
		"Nextcloud: https://su.nube/remote.php/dav  ·  Radicale, Baïkal: su dirección\n"
		"iCloud o Fastmail: con una «contraseña de aplicación» (se hace en su web).";

	cuenta_lee();
	xc = x0 + col_rotulos(rot, 3);
	wc = an - xc - x0;
	nuevo_cuadro("Sincronizar con el móvil (CalDAV y CardDAV)", an, paso * 3 + lz_ui_alto() * 3 + H + ui_esc(56));
	c = ctl(UC_TEXTO, 0, x0, y, an - 2 * x0, ayuda);
	c->al = lz_ui_alto() * 3;
	y += lz_ui_alto() * 3 + ui_esc(14);
	ctl(UC_ROTULO, 0, x0, y, 0, "&Dirección");
	campo(S_URL, xc, y, wc, cuenta.url[0] ? cuenta.url : "https://");
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Usuario");
	campo(S_USUARIO, xc, y, wc, cuenta.usuario);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Contraseña");
	c = campo(S_CLAVE, xc, y, wc, "");
	copia(clave_real, cuenta.clave, sizeof clave_real);
	for (k = 0; clave_real[k] && largo(c->valor) + 4 < sizeof c->valor; k++)
		if (((unsigned char)clave_real[k] & 0xC0) != 0x80)
			anade(c->valor, "•", sizeof c->valor);
	id_clave = S_CLAVE;
	y += paso + ui_esc(10);
	boton(S_GUARDAR, an - x0 - ui_esc(250) - ui_esc(10), y, ui_esc(250), "Guardar y sincronizar", 1);
	boton(S_CANCELAR, an - x0 - ui_esc(130), y, ui_esc(130), "Cancelar", 0)->cancela = 1;
	c_(S_GUARDAR)->x = an - x0 - ui_esc(130) - ui_esc(10) - ui_esc(250);
	abre_cuadro(al_cerrar_servidor);
}

/* el campo de la contraseña: lo escrito va a clave_real; en el campo, «•» */
static int tecla_clave(const so_suceso *s)
{
	ui_control *c;
	u32 t = s->tecla;

	if (id_clave < 0 || !A.cuadro || A.cuadro->foco < 0 || A.cuadro->foco >= A.cuadro->n || A.cuadro->c[A.cuadro->foco].id != id_clave)
		return 0;
	c = &A.cuadro->c[A.cuadro->foco];
	if (t == SO_RETROCESO) {
		size_t n = strlen(clave_real);

		while (n && ((unsigned char)clave_real[n - 1] & 0xC0) == 0x80)
			clave_real[--n] = 0;
		if (n)
			clave_real[--n] = 0;
	} else if (t >= 32 && t < SO_T_BASE && !(s->mods & SO_CON_CONTROL)) {
		char u[8];
		int k = utf8_pon(t, u);

		u[k] = 0;
		if (strlen(clave_real) + (size_t)k + 1 < sizeof clave_real)
			anade(clave_real, u, sizeof clave_real);
	} else
		return 0;
	c->valor[0] = 0;
	for (size_t i = 0; clave_real[i]; i++)
		if (((unsigned char)clave_real[i] & 0xC0) != 0x80 && largo(c->valor) + 4 < sizeof c->valor)
			anade(c->valor, "•", sizeof c->valor);
	c->cursor = c->ancla = (int)utf8_cuenta(c->valor, largo(c->valor));
	A.sucio = 1;
	return 1;
}

static void al_cerrar_confiar(int id)
{
	if (id == S_CONFIAR) {
		if (tls64_confia(NULL))
			mensaje("No se ha podido", "No se ha podido guardar el certificado.");
		else
			sincroniza();
	}
}

static void sincroniza(void)
{
	char r[800];
	int e;

	if (cuenta_lee()) {
		abre_servidor();
		return;
	}
	snprintf(A.estado, sizeof A.estado, "Sincronizando con %s…", cuenta.url);
	pinta();
	e = dav_sincroniza(r, sizeof r);
	almacen_lee();
	snprintf(A.estado, sizeof A.estado, "%s", r);
	dice("agenda: %s", r);
	if (e && dav_cert_desconocido) {
		static char t[900];
		char h[120], s[120];

		tls64_rechazado(h, sizeof h, s, sizeof s);
		snprintf(t, sizeof t,
			 "El certificado de «%s» no lo firma ninguna autoridad conocida.\n"
			 "Si el servidor es suyo (hecho en casa), compruebe que la huella es la suya:\n%s\n"
			 "Si no sabe de quién es, no confíe: alguien podría estar en medio.",
			 cuenta.cert_dudoso, h);
		{
			int an = ui_esc(720), lineas = 4;

			nuevo_cuadro("¿Confiar en este certificado?", an, lineas * lz_ui_alto() + H + ui_esc(48));
			ctl(UC_TEXTO, 0, ui_esc(18), ui_esc(14), an - ui_esc(36), t)->al = lineas * lz_ui_alto();
			boton(S_CONFIAR, an - ui_esc(18) - ui_esc(220) - ui_esc(10) - ui_esc(150), lineas * lz_ui_alto() + ui_esc(30), ui_esc(220),
			      "Confiar en él", 0);
			boton(S_NO, an - ui_esc(18) - ui_esc(150), lineas * lz_ui_alto() + ui_esc(30), ui_esc(150), "No confiar", 1)->cancela = 1;
			abre_cuadro(al_cerrar_confiar);
		}
	} else if (e)
		mensaje("No se ha podido sincronizar", r);
	A.sucio = 1;
}

/* ---- los festivos y los calendarios ---- */
enum { F_COM = 80, F_MUN, F_ACEPTAR, F_CANCELAR, F_CAL0 = 100 };

static void al_cerrar_festivos(int id)
{
	if (id != F_ACEPTAR)
		return;
	festivos_elige(c_(F_COM)->elegida, c_(F_MUN)->elegida);
	ajustes_agenda_guarda();
	A.sucio = 1;
}

static void abre_festivos(void)
{
	int an = ui_esc(560), x0 = ui_esc(18), y = ui_esc(14), paso = H + ui_esc(10), xc, c, m;
	static const char *const rot[] = { "Comunidad", "Municipio" };

	festivos_cual(&c, &m);
	xc = x0 + col_rotulos(rot, 2);
	nuevo_cuadro("Los festivos", an, paso * 3 + ui_esc(20));
	ctl(UC_ROTULO, 0, x0, y, 0, "&Comunidad");
	desple(F_COM, xc, y, an - xc - x0, COMUNIDADES, c);
	y += paso;
	ctl(UC_ROTULO, 0, x0, y, 0, "&Municipio");
	desple(F_MUN, xc, y, an - xc - x0, MUNICIPIOS, m);
	y += paso + ui_esc(10);
	boton(F_ACEPTAR, an - x0 - 2 * ui_esc(130) - ui_esc(10), y, ui_esc(130), "Aceptar", 1);
	boton(F_CANCELAR, an - x0 - ui_esc(130), y, ui_esc(130), "Cancelar", 0)->cancela = 1;
	abre_cuadro(al_cerrar_festivos);
}

static char rot_cals[MAX_CALENDARIOS][120];

static void al_cerrar_calendarios(int id)
{
	int k;

	if (id != F_ACEPTAR)
		return;
	for (k = 0; k < n_cals; k++)
		if (c_(F_CAL0 + k) && c_(F_CAL0 + k)->marcado != cals[k].visible) {
			cals[k].visible = c_(F_CAL0 + k)->marcado;
			almacen_guarda_cal(k);
		}
	A.sucio = 1;
}

static void abre_calendarios(void)
{
	int an = ui_esc(520), x0 = ui_esc(18), y = ui_esc(14), paso = H + ui_esc(6), k;

	nuevo_cuadro("Qué calendarios se ven", an, paso * (n_cals + 1) + ui_esc(30));
	for (k = 0; k < n_cals; k++) {
		ui_control *c;

		snprintf(rot_cals[k], sizeof rot_cals[k], "%s %s", cals[k].simbolo, cals[k].nombre);
		c = ctl(UC_CASILLA, F_CAL0 + k, x0, y, an - 2 * x0, rot_cals[k]);
		c->marcado = cals[k].visible;
		y += paso;
	}
	y += ui_esc(10);
	boton(F_ACEPTAR, an - x0 - 2 * ui_esc(130) - ui_esc(10), y, ui_esc(130), "Aceptar", 1);
	boton(F_CANCELAR, an - x0 - ui_esc(130), y, ui_esc(130), "Cancelar", 0)->cancela = 1;
	abre_cuadro(al_cerrar_calendarios);
}

/* ---- importar y exportar ---- */
enum { I_RUTA = 120, I_BIEN, I_NO };
static int exportando;

static void al_cerrar_archivo(int id)
{
	const char *r = c_(I_RUTA)->valor;
	size_t n;
	char *d;
	char t[400];

	if (id != I_BIEN || !r[0])
		return;
	if (exportando) {
		Cita *v = malloc((size_t)(n_citas + 1) * sizeof *v);
		int k = 0, i;
		size_t l;
		char *s;

		for (i = 0; v && i < n_citas; i++)
			if (!citas[i].cumple)
				v[k++] = citas[i];
		s = v ? ical_escribe(v, k, &l) : NULL;
		free(v);
		if (!s || escribe_archivo(r, s, l))
			mensaje("No se ha podido", "No se ha podido escribir el archivo.");
		else {
			snprintf(t, sizeof t, "Exportadas %d citas a %s", k, r);
			copia(A.estado, t, sizeof A.estado);
		}
		free(s);
		return;
	}
	d = lee_archivo(r, &n);
	if (!d) {
		mensaje("No se ha podido", "No se puede leer ese archivo.");
		return;
	}
	if (strcasestr(d, "BEGIN:VCARD")) {
		Contacto *v;
		int k = vcard_lee64(d, n, &v), i, b = 0;

		for (i = 0; i < k; i++) {
			b += !almacen_guarda_contacto(&v[i]);
			contacto_limpia(&v[i]);
		}
		free(v);
		snprintf(t, sizeof t, "Importados %d contactos", b);
	} else {
		Cita *v;
		int k = ical_lee(d, n, &v), i, b = 0;

		for (i = 0; i < k; i++) {
			copia(v[i].calendario, cals[0].carpeta, sizeof v[i].calendario);
			b += !almacen_guarda_cita(&v[i]);
			cita_limpia(&v[i]);
		}
		free(v);
		if (k < 0)
			snprintf(t, sizeof t, "Ese archivo no es ni un calendario (.ics) ni unos contactos (.vcf)");
		else
			snprintf(t, sizeof t, "Importadas %d citas en «%s»", b, cals[0].nombre);
	}
	free(d);
	copia(A.estado, t, sizeof A.estado);
	A.sucio = 1;
}

static void abre_archivo(int exportar)
{
	int an = ui_esc(620), x0 = ui_esc(18), y = ui_esc(14), paso = H + ui_esc(10);
	char def[300];
	const char *h = getenv("HOME");

	exportando = exportar;
	snprintf(def, sizeof def, "%s/%s", h && h[0] ? h : "/tmp", exportar ? "agenda.ics" : "");
	nuevo_cuadro(exportar ? "Exportar las citas (.ics)" : "Importar un .ics o un .vcf", an, paso * 2 + ui_esc(20));
	ctl(UC_ROTULO, 0, x0, y, 0, "&Archivo");
	campo(I_RUTA, x0 + lz_ui_ancho("Archivo") + ui_esc(20), y, an - 2 * x0 - lz_ui_ancho("Archivo") - ui_esc(20), def);
	y += paso + ui_esc(10);
	boton(I_BIEN, an - x0 - 2 * ui_esc(130) - ui_esc(10), y, ui_esc(130), exportar ? "Exportar" : "Importar", 1);
	boton(I_NO, an - x0 - ui_esc(130), y, ui_esc(130), "Cancelar", 0)->cancela = 1;
	abre_cuadro(al_cerrar_archivo);
}

/* ===================================================================== */
/*  Las órdenes, el teclado y el ratón                                    */
/* ===================================================================== */
static void mueve_periodo(int s)
{
	int d, m, a;

	switch (A.vista) {
	case V_DIA:
		A.dia += s;
		break;
	case V_SEMANA:
		A.dia += 7 * s;
		break;
	case V_MES:
	case V_PROXIMOS:
		de_numero(A.dia, &d, &m, &a);
		m += s;
		if (m < 1)
			m = 12, a--;
		if (m > 12)
			m = 1, a++;
		if (d > dias_del_mes(m, a))
			d = dias_del_mes(m, a);
		A.dia = numero_de_dia(d, m, a);
		break;
	}
	A.sucio = 1;
}

static void pon_vista(int v)
{
	A.vista = v;
	cinta.activa = v == V_CONTACTOS ? 2 : cinta.activa == 2 ? 0 : cinta.activa;
	if (v != V_CONTACTOS) {
		vista_guardada = v;
		ajustes_agenda_guarda();
	}
	A.sucio = 1;
}

static void orden(int id)
{
	switch (id) {
	case O_NUEVA:
		if (A.vista == V_CONTACTOS) {
			Contacto c;

			memset(&c, 0, sizeof c);
			uid_nuevo(c.uid, sizeof c.uid);
			abre_contacto(&c, 1);
		} else
			nueva_cita(A.dia, -1);
		break;
	case O_HOY:
		A.dia = dia_local(ahora());
		if (A.vista == V_CONTACTOS)
			A.vista = vista_guardada;
		break;
	case O_ANTES: mueve_periodo(-1); break;
	case O_DESPUES: mueve_periodo(1); break;
	case O_DIA: pon_vista(V_DIA); break;
	case O_SEMANA: pon_vista(V_SEMANA); break;
	case O_MES: pon_vista(V_MES); break;
	case O_PROXIMOS: pon_vista(V_PROXIMOS); break;
	case O_CONTACTOS: pon_vista(V_CONTACTOS); break;
	case O_SINCRONIZA: sincroniza(); break;
	case O_SERVIDOR: abre_servidor(); break;
	case O_TEMA:
		hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO);
		dice("agenda: tema %s", ui_t->nombre);
		break;
	case O_LETRA_MAS:
	case O_LETRA_MENOS: {
		int t = hoy_letra_actual() + (id == O_LETRA_MAS ? 2 : -2);

		hoy_pon_letra(t < 11 ? 11 : t > 24 ? 24 : t);
		break;
	}
	case O_FESTIVOS: abre_festivos(); break;
	case O_CALENDARIOS: abre_calendarios(); break;
	case O_NUEVO_CONTACTO: {
		Contacto c;

		memset(&c, 0, sizeof c);
		uid_nuevo(c.uid, sizeof c.uid);
		abre_contacto(&c, 1);
		break;
	}
	case O_IMPORTAR: abre_archivo(0); break;
	case O_EXPORTAR: abre_archivo(1); break;
	case O_AYUDA:
		mensaje("Ayuda de la Agenda",
			"Flechas: el día · Re Pág, Av Pág: antes y después · Inicio: hoy\n"
			"D, S, M, P: Día, Semana, Mes, Próximos · C: los contactos\n"
			"Intro o dos clics: abrir la cita (en un hueco: una nueva) · Supr: borrarla\n"
			"Ctrl+N: nueva cita · F5: sincronizar con el móvil\n"
			"Cada calendario lleva su símbolo (● ■ ▲ ◆ ▼...); el banderín, los festivos; el pastel, los cumpleaños.\n"
			"Los avisos salen aunque la Agenda esté cerrada.");
		break;
	}
	A.sucio = 1;
}

static void borra_elegida(void)
{
	i64 vez;
	const Cita *c = cita_elegida(&vez);

	if (A.vista == V_CONTACTOS) {
		if (A.contacto >= 0 && A.contacto < n_contactos)
			abre_contacto(&contactos[A.contacto], 0);
		return;
	}
	if (!c || c->cumple)
		return;
	abre_cita(c, 0, vez);
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0;

	if (A.cuadro) {
		if (s->clase == SO_TECLA && tecla_clave(s))
			return;
		if (ui_cuadro_suceso(A.cuadro, A.v, s))
			A.sucio = 1;
		return;
	}
	if (ctrl && (t == 14 || t == 'n' || t == 'N')) {
		orden(O_NUEVA);
		return;
	}
	if (t == SO_T_F5) {
		orden(O_SINCRONIZA);
		return;
	}
	if (t == SO_T_F1) {
		orden(O_AYUDA);
		return;
	}
	if (A.vista == V_CONTACTOS) {
		int i, k = -1, prim = -1, ult = -1;

		for (i = 0; i < n_contactos; i++)
			if (casa_busca(&contactos[i])) {
				if (prim < 0)
					prim = i;
				ult = i;
			}
		switch (t) {
		case SO_T_ARRIBA:
			for (i = A.contacto - 1; i >= 0; i--)
				if (casa_busca(&contactos[i])) {
					k = i;
					break;
				}
			if (k >= 0)
				A.contacto = k;
			break;
		case SO_T_ABAJO:
			for (i = A.contacto + 1; i < n_contactos; i++)
				if (casa_busca(&contactos[i])) {
					k = i;
					break;
				}
			if (k >= 0)
				A.contacto = k;
			break;
		case SO_INTRO:
			if (A.contacto >= 0 && A.contacto < n_contactos)
				abre_contacto(&contactos[A.contacto], 0);
			break;
		case SO_T_SUPR:
			borra_elegida();
			break;
		case SO_ESC:
			if (A.busca[0])
				A.busca[0] = 0;
			else
				pon_vista(vista_guardada);
			break;
		case SO_RETROCESO: {
			size_t n = strlen(A.busca);

			while (n && ((unsigned char)A.busca[n - 1] & 0xC0) == 0x80)
				A.busca[--n] = 0;
			if (n)
				A.busca[--n] = 0;
			A.contacto = -1;
			break;
		}
		default:
			if (t >= 32 && t < SO_T_BASE && !ctrl) {
				char u[8];
				int k2 = utf8_pon(t, u);

				u[k2] = 0;
				anade(A.busca, u, sizeof A.busca);
				A.contacto = -1;
			}
		}
		(void)prim;
		(void)ult;
		A.sucio = 1;
		return;
	}
	switch (t) {
	case SO_T_IZQUIERDA: A.dia--; break;
	case SO_T_DERECHA: A.dia++; break;
	case SO_T_ARRIBA:
		if (A.vista == V_MES)
			A.dia -= 7;
		else if (A.hora0 > 0)
			A.hora0--;
		break;
	case SO_T_ABAJO:
		if (A.vista == V_MES)
			A.dia += 7;
		else if (A.hora0 < 23)
			A.hora0++;
		break;
	case SO_T_RE_PAG: mueve_periodo(-1); break;
	case SO_T_AV_PAG: mueve_periodo(1); break;
	case SO_T_INICIO: orden(O_HOY); break;
	case SO_INTRO:
		if (A.sel_uid[0])
			abre_elegida();
		else
			nueva_cita(A.dia, -1);
		break;
	case SO_T_SUPR: borra_elegida(); break;
	case SO_TAB:
	case SO_T_MAYUS_TAB: {
		/* (las citas del día elegido, una tras otra) */
		Vez *v;
		int n = veces(A.dia, A.dia + 1, &v), i, k = -1;

		for (i = 0; i < n; i++)
			if (elegida(&v[i]))
				k = i;
		if (n) {
			k = t == SO_TAB && !(s->mods & SO_CON_MAYUS) ? (k + 1) % n : (k <= 0 ? n - 1 : k - 1);
			elige_vez(&v[k]);
		}
		free(v);
		break;
	}
	case 'd': case 'D': pon_vista(V_DIA); break;
	case 's': case 'S': pon_vista(V_SEMANA); break;
	case 'm': case 'M': pon_vista(V_MES); break;
	case 'p': case 'P': pon_vista(V_PROXIMOS); break;
	case 'c': case 'C': pon_vista(V_CONTACTOS); break;
	case 't': case 'T': orden(O_HOY); break;
	default: return;
	}
	A.sucio = 1;
}

static void raton_cinta(const so_suceso *s)
{
	int cual, flecha, que = ui_cinta_en(&cinta, s->x, s->y, &cual, &flecha);
	int e = que == CINTA_BOTON ? cual : -1, ep = que == CINTA_PESTANA ? cual : -1, er = que == CINTA_RAPIDO ? cual : -1;
	ui_pestana *pe = &cinta.p[cinta.activa];

	if (s->clase == SO_MUEVE) {
		if (e != c_encima || ep != c_encima_p || er != c_encima_r) {
			c_encima = e;
			c_encima_p = ep;
			c_encima_r = er;
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_BAJA) {
		if (que == CINTA_PESTANA) {
			cinta.activa = cual;
			if (cual == 2 && A.vista != V_CONTACTOS)
				pon_vista(V_CONTACTOS);
			A.sucio = 1;
		} else if (que == CINTA_BOTON && !pe->b[cual].apagado) {
			c_pulsado = cual;
			A.sucio = 1;
		} else if (que == CINTA_RAPIDO) {
			c_pulsado_r = cual;
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_SUBE) {
		int p = c_pulsado, pr = c_pulsado_r;

		c_pulsado = c_pulsado_r = -1;
		A.sucio = 1;
		if (p >= 0 && que == CINTA_BOTON && p == cual)
			orden(pe->b[p].id);
		else if (pr >= 0 && que == CINTA_RAPIDO && pr == cual)
			orden(cinta.rapidos[pr].id);
	}
}

static void raton(const so_suceso *s)
{
	int z;

	if (A.cuadro) {
		if (ui_cuadro_suceso(A.cuadro, A.v, s))
			A.sucio = 1;
		return;
	}
	if (s->y < ui_cinta_alto(&cinta) || (s->clase == SO_SUBE && (c_pulsado >= 0 || c_pulsado_r >= 0))) {
		raton_cinta(s);
		return;
	}
	if (c_encima >= 0 || c_encima_p >= 0 || c_encima_r >= 0) {
		c_encima = c_encima_p = c_encima_r = -1;
		A.sucio = 1;
	}
	if (s->clase != SO_BAJA)
		return;
	z = zona_en(s->x, s->y);
	if (z < 0)
		return;
	if (Z[z].contacto >= 0) {
		A.contacto = Z[z].contacto;
		if (s->veces >= 2)
			abre_contacto(&contactos[A.contacto], 0);
		A.sucio = 1;
		return;
	}
	if (Z[z].dia >= 0)
		A.dia = Z[z].dia;
	if (Z[z].es_vez) {
		/* (la vez guardada apunta a una cita que puede haber cambiado: se busca otra vez) */
		Vez v = Z[z].vez;

		elige_vez(&v);
		if (s->veces >= 2 || (s->botones & SO_BOTON_DER))
			abre_elegida();
	} else {
		A.sel_uid[0] = 0;
		if (s->veces >= 2) {
			if (A.vista == V_PROXIMOS)
				nueva_cita(A.dia, -1);
			else
				nueva_cita(A.dia, Z[z].minuto);
		}
	}
	A.sucio = 1;
}

static void rueda(const so_suceso *s)
{
	if (A.cuadro)
		return;
	if (A.vista == V_DIA || A.vista == V_SEMANA) {
		A.hora0 -= s->pasos;
		if (A.hora0 < 0)
			A.hora0 = 0;
		if (A.hora0 > 23)
			A.hora0 = 23;
	} else if (A.vista == V_MES)
		mueve_periodo(s->pasos > 0 ? -1 : 1);
	A.sucio = 1;
}

int agenda_ventana(int n, char **v)
{
	so_suceso s;
	int an, al, i;
	const char *tema = NULL;

	memset(&A, 0, sizeof A);
	for (i = 0; i < n; i++)
		if (!strcmp(v[i], "--oscuro"))
			tema = "oscuro";
		else if (!strcmp(v[i], "--claro"))
			tema = "claro";
	if (tema)
		setenv("OFI_TEMA", tema, 1);
	else if (!getenv("OFI_TEMA"))
		setenv("OFI_TEMA", "hoy", 1);
	letras_inicia();
	hoy_inicia("agenda");
	if (tema)
		unsetenv("OFI_TEMA");
	A.vista = vista_guardada >= V_DIA && vista_guardada <= V_PROXIMOS ? vista_guardada : V_MES;
	A.dia = dia_local(ahora());
	A.hora0 = 8;
	A.contacto = -1;
	so_pantalla(&an, &al);
	A.v = so_ventana("Agenda", an * 9 / 10, al * 9 / 10);
	if (!A.v || !lz_nuevo(&A.l, an * 9 / 10, al * 9 / 10)) {
		dice("agenda: no se puede abrir la ventana");
		return 1;
	}
	so_maximiza(A.v);
	for (i = 0; i < n; i++) {
		size_t l = strlen(v[i]);

		if (!strcmp(v[i], "--contactos"))
			A.vista = V_CONTACTOS;
		else if (l > 4 && (!strcasecmp(v[i] + l - 4, ".ics") || !strcasecmp(v[i] + l - 4, ".vcf"))) {
			/* (dos clics en un .ics o un .vcf: importarlo) */
			abre_archivo(0);
			copia(c_(I_RUTA)->valor, v[i], sizeof c_(I_RUTA)->valor);
		}
	}
	dice("agenda: lista (%dx%d) tema %s, letra %d, %d citas, %d contactos, %d calendarios", A.l.an, A.l.al, ui_t->nombre, hoy_letra_actual(),
	     n_citas, n_contactos, n_cals);
	A.sucio = 1;
	while (!A.sale) {
		if (A.sucio)
			pinta();
		if (!so_lee_suceso(A.v, &s, 1))
			continue;
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_RUEDA: rueda(&s); break;
		case SO_MENU:
			if (A.cuadro && ui_cuadro_suceso(A.cuadro, A.v, &s))
				A.sucio = 1;
			break;
		case SO_TAMANO:
			if (s.x >= 200 && s.y >= 140 && (s.x != A.l.an || s.y != A.l.al)) {
				lz_suelta(&A.l);
				if (!lz_nuevo(&A.l, s.x, s.y))
					lz_nuevo(&A.l, 320, 200);
				A.sucio = 1;
			}
			break;
		case SO_FOCO:
		case SO_SALE:
			A.sucio = 1;
			break;
		case SO_CERRAR:
			if (A.cuadro)
				A.cuadro->cerrado = -1;
			else
				A.sale = 1;
			break;
		}
		if (A.cuadro && A.cuadro->cerrado != -9999) {
			int id = A.cuadro->cerrado;
			void (*f)(int) = A.al_cerrar;

			A.cuadro = NULL;
			A.al_cerrar = NULL;
			if (f)
				f(id);
			A.sucio = 1;
		}
	}
	dice("agenda: adiós");
	lz_suelta(&A.l);
	so_cierra_ventana(A.v);
	return 0;
}
