/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/ap_clasica.c - lo común (ap.h) de los programas de la
 * oficina 2 de Hispa-Pentium (Presentaciones, Publicaciones, Facturas,
 * Datos y el Lector: docs/PENTIUM.md, «La oficina 2 entera»), que son los
 * de Hispa-64 (nucleo64/programas/accesorios/ap.c) con la cara de siempre
 * de la oficina de 32 bits, la de Pluma 2 y Cuentas 2: el tema clásico, la
 * letra de sus menús, sus cuadros y su barra de estado; la cinta se ve
 * como en ellos: arriba la barra de menús desplegables (cada pestaña del
 * programa es un menú: Archivo, Edición, Ver...) y debajo una barra de
 * herramientas fija con los iconos de la oficina. Sin tema oscuro ni
 * tamaños de letra (eso es de la gama de arriba). Todo sobre so.h: vale
 * igual en el anfitrión (las pruebas).
 */
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include "ap.h"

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
	(void)args;	/* (aquí no hay tema claro ni oscuro) */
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
	ui_tema_pon(TEMA_CLASICO);
	ap_reloj_inicia();
	/* a la escala de la letra; en una pantalla de 1024 x 768 o menos, la
	 * ventana ocupa lo que hay (como Pluma y Cuentas, maximizada) */
	an = ui_esc(an);
	al = ui_esc(al);
	so_pantalla(&pa, &pal);
	if (pa > 0 && an > pa - 16)
		an = pa - 16;
	if (pal > 0 && al > pal - 40)
		al = pal - 40;
	A.v = so_ventana(nombre, an, al);
	if (!A.v)
		return 0;
	if (!lz_nuevo(&A.l, an, al))
		return 0;
	if (pa > 0 && pa <= 1024)
		so_maximiza(A.v);
	else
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

/* ---- los menús y la barra de herramientas ----
 * La «cinta» de cada programa (ap.h) se ve aquí como en Pluma 2 y Cuentas 2:
 *   - arriba, la barra de menús (ui_barra_menus) con los nombres de sus
 *     pestañas («&Archivo|&Edición|...»): cada pestaña es un menú
 *     desplegable (so_menu), con una opción por botón (el rótulo, que lleva
 *     su atajo, «Guardar (Ctrl+G)»), las rayas de UB_SEPARA, en gris lo
 *     apagado y «» » delante de lo encendido (UB_CONMUTA). Se abre con el
 *     ratón, con Alt+letra o con F10, y las flechas ← y → pasan de un menú
 *     a otro;
 *   - debajo, una barra de herramientas fija (los «rápidos» de la cinta:
 *     iconos, las listas y algún botón de texto), como las de Pluma; lo
 *     que no cabe, en «»».
 * Lo elegido en un menú se da al programa como siempre: AP_ETIQ_FUERA con
 * la pestaña activa y A.fuera_orden (como lo de «»» de la cinta), o
 * AP_ETIQ_MENU con la opción de A.menu (AP_OPCION + i), F1 (AP_AYUDA) o
 * cerrar la ventana (AP_SALIR): lo hace ap_menu_suceso. */
#define CON_FLECHAS 0x40000000u	/* (so_menu: ← y → dan -2 y -3) */

static int menu_abierto = -1;
static char rotulos[400];		/* «&Archivo|&Edición|...» */
static const ui_pestana *rot_de;
static int rot_n;
/* las barras de herramientas: una o dos filas (AP_FILA parte la segunda),
 * cada una con su «»» si no cabe entera */
static int filas = 1, f_ini[2], f_fin[2], f_vis[2], f_y[2], x_fuera_b, an_fuera_b;
static int fuera_b[64], n_fuera_b;	/* los del menú de «»» de ahora */

static const char *rotulos_menus(void)
{
	int i;

	if (rot_de != A.cinta.p || rot_n != A.cinta.n) {
		rotulos[0] = 0;
		for (i = 0; i < A.cinta.n; i++) {
			if (i)
				anade(rotulos, "|", sizeof rotulos);
			anade(rotulos, A.cinta.p[i].nombre, sizeof rotulos);
		}
		rot_de = A.cinta.p;
		rot_n = A.cinta.n;
	}
	return rotulos;
}

/* dónde empieza el rótulo del menú m en la barra (como ui_barra_menus) */
static int x_menu(int m)
{
	int i, x = 6;

	for (i = 0; i < m && i < A.cinta.n; i++)
		x += ui_ancho_amp(A.cinta.p[i].nombre) + 16;
	return x;
}

/* lo de la barra de herramientas (activo, apagado, color, texto), también
 * en los menús: el programa lo pone en el primero con ese id
 * (ui_cinta_boton: los de la barra primero) */
static void sincroniza(void)
{
	int k, i;

	for (k = -1; k < A.cinta.n; k++) {
		ui_boton *d = k < 0 ? A.cinta.rapidos : A.cinta.p[k].b;
		int nd = k < 0 ? A.cinta.n_rapidos : A.cinta.p[k].n;

		for (i = 0; i < nd; i++) {
			ui_boton *b = &d[i], *f;

			if (b->tipo == UB_SEPARA || !b->id)
				continue;
			f = ui_cinta_boton(&A.cinta, b->id);
			if (f && f != b) {
				b->activo = f->activo;
				b->apagado = f->apagado;
				b->color = f->color;
				copia(b->texto, f->texto, sizeof b->texto);
			}
		}
	}
}

/* el texto de una opción: el rótulo (o la ayuda), con «» » si está encendida */
static void texto_opcion(const ui_boton *b, char *t, u32 cabe)
{
	const char *r = b->rotulo ? b->rotulo : b->ayuda ? b->ayuda : "?";

	if (b->tipo == UB_SEPARA)
		copia(t, "-", cabe);
	else if (b->tipo == UB_CONMUTA && b->activo)
		fmt(t, cabe, "\xc2\xbb %s", r);
	else
		copia(t, r, cabe);
}

static void abre_menu(int m)
{
	char t[1500], x[160];
	ui_pestana *pe;
	u32 g = 0;
	int i, x0;

	if (m < 0 || m >= A.cinta.n)
		return;
	sincroniza();
	pe = &A.cinta.p[m];
	x0 = x_menu(m);
	t[0] = 0;
	for (i = 0; i < pe->n && i < 32; i++) {
		ui_boton *b = &pe->b[i];

		/* (los que abren su propio menú, UB_MENU, UB_LISTA y UB_COLOR, lo
		 * abren debajo del rótulo del menú, si no están en la barra) */
		b->x = x0;
		b->y = 0;
		b->an = 0;
		b->al = ui_alto_menus();
		texto_opcion(b, x, sizeof x);
		if (i)
			anade(t, "|", sizeof t);
		anade(t, x, sizeof t);
		if (b->tipo != UB_SEPARA && b->apagado)
			g |= 1u << i;
	}
	menu_abierto = m;
	A.c_encima_p = -1;
	A.sucio = 1;
	dice("%s: menú %s abierto (grises 0x%x)", A.prog, pe->nombre, g);
	so_menu(A.v, x0, ui_alto_menus(), t, g, (AP_ETIQ_DESPLEGABLE + (u32)m) | CON_FLECHAS);
}

/* (para las pruebas, una vez) cada menú con el número de opción de cada
 * orden: «PROG: menú 2 &Ver: 160=0 161=1 ...» */
static void dice_menus(void)
{
	static const ui_pestana *dichos;
	char t[900], x[40];
	int m, i;

	if (dichos == A.cinta.p)
		return;
	dichos = A.cinta.p;
	for (m = 0; m < A.cinta.n; m++) {
		fmt(t, sizeof t, "%s: menú %d %s:", A.prog, m, A.cinta.p[m].nombre);
		for (i = 0; i < A.cinta.p[m].n; i++)
			if (A.cinta.p[m].b[i].tipo != UB_SEPARA) {
				fmt(x, sizeof x, " %d=%d", A.cinta.p[m].b[i].id, i);
				anade(t, x, sizeof t);
			}
		dice("%s", t);
	}
}

/* lo ancho de un botón de la barra */
static int ancho_boton(const ui_boton *b, int lado)
{
	switch (b->tipo) {
	case UB_SEPARA: return 9;
	case UB_LISTA: return b->ancho > 0 ? b->ancho : ui_esc(80);
	case UB_COLOR: return lado + 12;
	}
	if (b->icono == IC_NADA && b->rotulo)
		return lz_ui_ancho(b->rotulo) + 14;
	return b->tipo == UB_MENU ? lado + 10 : lado;
}

/* la flechita de las listas y los menús */
static void flechita(lienzo *l, int cx, int cy, int r)
{
	int xy[6] = { (cx - r) * 16, (cy - r / 2) * 16, (cx + r) * 16, (cy - r / 2) * 16, cx * 16, (cy + r / 2 + 1) * 16 };

	lz_poligono(l, xy, 3, UI_TINTA);
}

/* las filas de la barra (AP_FILA: la segunda) */
static void cuenta_filas(void)
{
	int i;

	filas = 1;
	f_ini[0] = 0;
	f_fin[0] = A.cinta.n_rapidos;
	for (i = 0; i < A.cinta.n_rapidos; i++)
		if (A.cinta.rapidos[i].id == AP_FILA) {
			f_fin[0] = i;
			f_ini[1] = i + 1;
			f_fin[1] = A.cinta.n_rapidos;
			filas = 2;
			break;
		}
}

/* una fila de la barra de herramientas (como ui_barra, con los botones de
 * texto y «»» para lo que no cabe) */
static void pinta_fila(lienzo *l, int fila, int y, int an)
{
	int h = ui_alto_barra(), lado = h - 6, ic = lz_ui_alto() - 4, i, cx = 4, tot = 4, cabe;
	int i0 = f_ini[fila], i1 = f_fin[fila], vis;
	ui_boton *r = A.cinta.rapidos;

	f_y[fila] = y;
	lz_rect(l, 0, y, an, h, UI_FONDO);
	lz_raya_h(l, 0, y + h - 1, an, UI_RAYA);
	for (i = i0; i < i1; i++)
		tot += ancho_boton(&r[i], lado) + 2;
	an_fuera_b = lz_ui_ancho("\xc2\xbb") + 16;
	x_fuera_b = an - an_fuera_b - 2;
	cabe = tot <= an ? an : an - an_fuera_b - 4;
	vis = i1;
	for (i = i0; i < i1; i++) {
		int w = ancho_boton(&r[i], lado);

		if (cx + w > cabe) {
			vis = i;
			break;
		}
		cx += w + 2;
	}
	/* (una raya al final, no) */
	while (vis > i0 && r[vis - 1].tipo == UB_SEPARA)
		vis--;
	f_vis[fila] = vis;
	cx = 4;
	for (i = i0; i < i1; i++) {
		ui_boton *p = &r[i];
		int w = ancho_boton(p, lado), encima = i == A.c_encima_r, pulsado = i == A.c_pulsado_r;

		if (i >= vis) {
			/* (lo que no cabe: sus menús, debajo de «»») */
			p->x = x_fuera_b;
			p->y = y + 3;
			p->an = 0;
			p->al = lado;
			continue;
		}
		p->x = cx;
		p->y = y + 3;
		p->al = lado;
		p->an = w;
		cx += w + 2;
		if (p->tipo == UB_SEPARA) {
			lz_raya_v(l, p->x + 4, y + 6, h - 12, UI_RAYA);
			continue;
		}
		if (p->tipo == UB_LISTA) {
			char t[64];
			int fx = p->x + w - lado + 2;

			lz_rect(l, p->x, p->y + 1, w, lado - 2, p->apagado ? UI_FONDO2 : UI_BLANCO);
			lz_marco(l, p->x, p->y + 1, w, lado - 2, encima ? UI_ACENTO : UI_RAYA_FUERTE);
			copia(t, p->texto, sizeof t);
			while (t[0] && lz_ui_ancho(t) > w - lado - 6) {
				u32 k = largo(t);

				while (k > 0 && ((u8)t[k - 1] & 0xC0) == 0x80)
					k--;
				if (k)
					t[k - 1] = 0;
			}
			lz_recorte(l, p->x + 1, p->y, w - lado, lado);
			lz_ui(l, p->x + 5, p->y + (lado - lz_ui_alto()) / 2 + lz_ui_base(), t, p->apagado ? UI_TINTA_GRIS : UI_TINTA);
			lz_sin_recorte(l);
			lz_rect(l, fx, p->y + 2, lado - 3, lado - 4, encima ? UI_ENCIMA : UI_FONDO);
			lz_raya_v(l, fx - 1, p->y + 2, lado - 4, UI_RAYA);
			flechita(l, fx + (lado - 3) / 2, p->y + lado / 2, 4);
			continue;
		}
		if (p->activo || pulsado) {
			lz_redondeado(l, p->x, p->y, w, lado, 3, UI_PULSADO);
			lz_marco_redondeado(l, p->x, p->y, w, lado, 3, UI_ACENTO);
			/* (además del color: una raya abajo, que se ve sin distinguirlo) */
			if (p->activo)
				lz_rect(l, p->x + 4, p->y + lado - 3, w - 8, 2, UI_ACENTO);
		} else if (encima && !p->apagado) {
			lz_redondeado(l, p->x, p->y, w, lado, 3, UI_ENCIMA);
			lz_marco_redondeado(l, p->x, p->y, w, lado, 3, UI_RAYA_FUERTE);
		}
		if (p->icono == IC_NADA && p->rotulo) {
			int tw = lz_ui_ancho(p->rotulo);

			lz_ui(l, p->x + (w - tw) / 2, p->y + (lado - lz_ui_alto()) / 2 + lz_ui_base(), p->rotulo, p->apagado ? UI_TINTA_GRIS : UI_TINTA);
			continue;
		}
		ui_icono(l, p->icono, p->x + (lado - ic) / 2, p->y + (lado - ic) / 2 - (p->tipo == UB_COLOR ? 2 : 0), ic, p->apagado);
		if (p->tipo == UB_COLOR) {
			lz_rect(l, p->x + (lado - ic) / 2, p->y + lado - 6, ic, 4, p->color == 0xFF000000u ? UI_BLANCO : p->color);
			lz_marco(l, p->x + (lado - ic) / 2, p->y + lado - 6, ic, 4, UI_RAYA_FUERTE);
			flechita(l, p->x + w - 7, p->y + lado / 2, 3);
			lz_raya_v(l, p->x + w - 13, p->y + 4, lado - 8, UI_RAYA);
		} else if (p->tipo == UB_MENU)
			flechita(l, p->x + w - 6, p->y + lado / 2, 3);
	}
	if (vis < i1) {
		int e = A.c_encima_r == -2 - fila;

		if (e)
			lz_redondeado(l, x_fuera_b, y + 3, an_fuera_b, lado, 3, UI_ENCIMA);
		lz_marco_redondeado(l, x_fuera_b, y + 3, an_fuera_b, lado, 3, e ? UI_ACENTO : UI_RAYA_FUERTE);
		ap_centrado(l, x_fuera_b + an_fuera_b / 2, y + 3 + (lado - lz_ui_alto()) / 2 + lz_ui_base(), "\xc2\xbb", UI_TINTA, 1);
	}
}

/* (para las pruebas: dónde está cada menú y cada botón de la barra, si ha
 * cambiado) «PROG: menús: y=9; &Archivo=31 &Edición=95 ...» y «PROG:
 * barra: y=33; 102=12,33 103=36,33 ...; fuera=780,33» */
static void dice_cinta(void)
{
	static u32 antes;
	char t[1500], x[60];
	u32 h = 2166136261u;
	int i, hm = ui_alto_menus();

	for (i = 0; i < A.cinta.n_rapidos; i++)
		h = (h ^ (u32)(A.cinta.rapidos[i].x * 31 + A.cinta.rapidos[i].an)) * 16777619u;
	h = (h ^ (u32)A.l.an ^ (u32)f_vis[0] << 16 ^ (u32)f_vis[filas - 1] << 8 ^ (u32)A.cinta.n << 24) * 16777619u;
	if (h == antes)
		return;
	antes = h;
	fmt(t, sizeof t, "%s: menús: y=%d;", A.prog, hm / 2);
	for (i = 0; i < A.cinta.n; i++) {
		fmt(x, sizeof x, " %s=%d", A.cinta.p[i].nombre, x_menu(i) + (ui_ancho_amp(A.cinta.p[i].nombre) + 16) / 2);
		anade(t, x, sizeof t);
	}
	dice("%s", t);
	fmt(t, sizeof t, "%s: barra: y=%d;", A.prog, f_y[0] + ui_alto_barra() / 2);
	for (i = 0; i < A.cinta.n_rapidos; i++) {
		ui_boton *b = &A.cinta.rapidos[i];

		if (b->tipo == UB_SEPARA || !b->an)
			continue;
		fmt(x, sizeof x, " %d=%d,%d", b->id, b->x + b->an / 2, b->y + b->al / 2);
		anade(t, x, sizeof t);
	}
	for (i = 0; i < filas; i++)
		if (f_vis[i] < f_fin[i]) {
			fmt(x, sizeof x, "; fuera=%d,%d", x_fuera_b + an_fuera_b / 2, f_y[i] + ui_alto_barra() / 2);
			anade(t, x, sizeof t);
		}
	dice("%s", t);
}

int ap_rapidos(ui_boton *r, int n)
{
	(void)r;	/* (aquí la barra es la del programa: sin «Menú» ni «?») */
	return n;
}

int ap_cinta_alto(void)
{
	cuenta_filas();
	return A.con_cinta ? ui_alto_menus() + filas * ui_alto_barra() : 0;
}

void ap_cinta_estado(void)
{
	/* (sin tema oscuro ni tamaños de letra en la cara clásica) */
}

int ap_cinta_pinta(void)
{
	int hm = ui_alto_menus(), i;

	if (!A.con_cinta)
		return 0;
	sincroniza();
	ui_barra_menus(&A.l, 0, 0, A.l.an, rotulos_menus(), menu_abierto, A.c_encima_p);
	lz_raya_h(&A.l, 0, hm - 1, A.l.an, UI_RAYA);
	cuenta_filas();
	for (i = 0; i < filas; i++)
		pinta_fila(&A.l, i, hm + i * ui_alto_barra(), A.l.an);
	dice_menus();
	dice_cinta();
	return hm + filas * ui_alto_barra();
}

/* el botón de la barra en (x, y): su índice, -2 (o -3, en la segunda
 * fila) «»», o -1 */
static int en_barra(int x, int y, int *flecha)
{
	int f, k, hb = ui_alto_barra();

	for (f = 0; f < filas; f++) {
		if (y < f_y[f] || y >= f_y[f] + hb)
			continue;
		k = ui_boton_en(A.cinta.rapidos + f_ini[f], f_vis[f] - f_ini[f], x, y, flecha);
		if (k >= 0)
			return f_ini[f] + k;
		if (f_vis[f] < f_fin[f] && x >= x_fuera_b && x < x_fuera_b + an_fuera_b)
			return -2 - f;
	}
	return -1;
}

/* el menú de «»» de una fila: lo que no cabe */
static void menu_fuera(int f)
{
	char t[1500], x[160];
	u32 g = 0;
	int i;

	t[0] = 0;
	n_fuera_b = 0;
	for (i = f_vis[f]; i < f_fin[f] && n_fuera_b < 32; i++) {
		ui_boton *b = &A.cinta.rapidos[i];

		if (b->tipo == UB_SEPARA)
			continue;
		texto_opcion(b, x, sizeof x);
		if (n_fuera_b)
			anade(t, "|", sizeof t);
		anade(t, b->rotulo || !b->ayuda ? x : b->ayuda, sizeof t);
		if (b->apagado)
			g |= 1u << n_fuera_b;
		fuera_b[n_fuera_b++] = i;
	}
	if (n_fuera_b)
		so_menu(A.v, x_fuera_b, f_y[f] + ui_alto_barra() - 2, t, g, AP_ETIQ_BARRA_FUERA);
}

int ap_raton_cinta(const so_suceso *s, int *id)
{
	int hm = ui_alto_menus(), hb = filas * ui_alto_barra(), k, flecha = 0;

	*id = -1;
	if (!A.con_cinta)
		return 0;
	if ((s->y < 0 || s->y >= hm + hb) && A.c_pulsado_r == -1) {
		if (A.c_encima_p != -1 || A.c_encima_r != -1 || A.ayuda_encima) {
			A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
		}
		return 0;
	}
	/* la barra de menús */
	if (s->y >= 0 && s->y < hm && A.c_pulsado_r == -1) {
		int m = ui_menu_en(rotulos_menus(), 0, s->x, NULL);

		if (s->clase == SO_BAJA && m >= 0)
			abre_menu(m);
		else if (m != A.c_encima_p || A.c_encima_r != -1) {
			A.c_encima_p = m;
			A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
		}
		return 1;
	}
	/* la barra de herramientas */
	k = s->y >= hm && s->y < hm + hb ? en_barra(s->x, s->y, &flecha) : -1;
	if (s->clase == SO_MUEVE) {
		if (k != A.c_encima_r || A.c_encima_p != -1) {
			A.c_encima_r = k;
			A.c_encima_p = -1;
			A.ayuda_encima = k >= 0 ? A.cinta.rapidos[k].ayuda : k <= -2 ? "Lo que no cabe en la barra" : NULL;
			A.sucio = 1;
		}
		return 1;
	}
	if (s->clase == SO_BAJA) {
		/* (lo que abre un menú no se queda pulsado: el SO_SUBE se lo
		 * puede llevar el menú) */
		if (k <= -2)
			menu_fuera(-2 - k);
		else if (k >= 0 && !A.cinta.rapidos[k].apagado) {
			ui_boton *b = &A.cinta.rapidos[k];

			if (b->tipo == UB_LISTA || b->tipo == UB_MENU || (b->tipo == UB_COLOR && flecha))
				*id = b->id;
			else
				A.c_pulsado_r = k;
		}
		A.sucio = 1;
		return 1;
	}
	if (s->clase == SO_SUBE) {
		int p = A.c_pulsado_r;

		A.c_pulsado_r = -1;
		A.sucio = 1;
		if (p >= 0 && p == k) {
			ui_boton *b = &A.cinta.rapidos[p];

			if (b->tipo != UB_LISTA && b->tipo != UB_MENU && !(b->tipo == UB_COLOR && flecha))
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
	case AP_LETRA_MAS:
	case AP_LETRA_MENOS:
		return 1;	/* (no los hay en la cara clásica) */
	case AP_MENU:
		abre_menu(0);
		return 1;
	}
	return 0;
}

int ap_tecla_cinta(const so_suceso *s)
{
	if (!A.con_cinta || !A.cinta.n)
		return 0;
	if (s->tecla >= SO_T_ALT && s->tecla < SO_T_ALT + 26) {
		int m = ui_menu_letra(rotulos_menus(), 'a' + (s->tecla - SO_T_ALT));

		if (m >= 0) {
			abre_menu(m);
			return 1;
		}
	}
	if (s->tecla == SO_T_F10) {
		abre_menu(0);
		return 1;
	}
	return 0;
}

/* la orden id: en qué menú y en qué puesto está */
static int busca_en_menus(int id, int *m, int *k)
{
	int i, j;

	for (i = 0; i < A.cinta.n; i++)
		for (j = 0; j < A.cinta.p[i].n && j < 64; j++)
			if (A.cinta.p[i].b[j].id == id && A.cinta.p[i].b[j].tipo != UB_SEPARA) {
				*m = i;
				*k = j;
				return 1;
			}
	return 0;
}

int ap_menu_suceso(so_suceso *s)
{
	ui_boton *b;
	char t[160];
	int m, k;

	if (s->clase != SO_MENU)
		return 0;
	A.c_pulsado_r = -1;
	if (s->etiqueta == AP_ETIQ_BARRA_FUERA) {
		A.sucio = 1;
		if (s->opcion < 0 || s->opcion >= n_fuera_b)
			return 1;
		b = &A.cinta.rapidos[fuera_b[s->opcion]];
		if (!busca_en_menus(b->id, &m, &k)) {
			dice("%s: la orden %d de la barra no está en ningún menú", A.prog, b->id);
			return 1;
		}
	} else if (s->etiqueta >= AP_ETIQ_DESPLEGABLE && s->etiqueta < AP_ETIQ_DESPLEGABLE + (u32)A.cinta.n) {
		int n = A.cinta.n;

		m = (int)(s->etiqueta - AP_ETIQ_DESPLEGABLE);
		menu_abierto = -1;
		A.sucio = 1;
		if (s->opcion == -2 || s->opcion == -3) {
			abre_menu(s->opcion == -2 ? (m + n - 1) % n : (m + 1) % n);
			return 1;
		}
		if (s->opcion < 0 || s->opcion >= A.cinta.p[m].n || s->opcion >= 32)
			return 1;
		k = s->opcion;
	} else
		return 0;
	b = &A.cinta.p[m].b[k];
	if (b->tipo == UB_SEPARA || b->apagado)
		return 1;
	texto_opcion(b, t, sizeof t);
	dice("%s: menú: elegido «%s»", A.prog, t);
	if (b->id == AP_AYUDA) {
		s->clase = SO_TECLA;
		s->tecla = SO_T_F1;
		s->mods = 0;
	} else if (b->id == AP_SALIR)
		s->clase = SO_CERRAR;
	else if (b->id >= AP_OPCION && b->id < AP_OPCION + 32) {
		s->etiqueta = AP_ETIQ_MENU;
		s->opcion = b->id - AP_OPCION;
	} else if (ap_orden_comun(b->id))
		return 1;
	else {
		/* (como lo de «»» de la cinta: la pestaña y el puesto) */
		A.cinta.activa = m;
		A.fuera_orden[k] = k;
		s->etiqueta = AP_ETIQ_FUERA;
		s->opcion = k;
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
	char t[900];

	fmt(t, sizeof t, "%s, de Hispa-Pentium.\n%s\n\nCopyright (C) 2026 Carlos Sanz y contribuidores. Es software libre: GPL-2.0 o posterior.", A.nombre, que_hace);
	ap_aviso_cuadro(A.nombre, t);
}

/* ---- la hora ---- */
static i64 adelanto_ap;

/* los días desde el 1/1/1970 hasta ese día (el calendario de ahora) */
static i64 dias_desde_1970(int a, int m, int d)
{
	i64 y = a - (m <= 2), era = (y >= 0 ? y : y - 399) / 400;
	i64 yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	i64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

	return era * 146097 + doe - 719468;
}

void ap_reloj_inicia(void)
{
	int a, m, d, h, mi, s;

	/* (la hora del sistema es la local: se cuenta como si fuera UTC, y el
	 * desfase es 0) */
	so_ahora(&a, &m, &d, &h, &mi, &s);
	t0_seg = dias_desde_1970(a, m, d) * 86400 + h * 3600 + mi * 60 + s;
	t0_tics = so_tics();
}

void ap_adelanta(i64 s)
{
	adelanto_ap += s;
}

i64 ap_ahora(void)
{
	return t0_seg + adelanto_ap + (i64)((u32)(so_tics() - t0_tics) / so_hz());
}

u64 ap_ms(void)
{
	return (u64)(t0_seg + adelanto_ap) * 1000u + (u64)(u32)(so_tics() - t0_tics) * 1000u / so_hz();
}

void ap_local(i64 t, struct tm *m)
{
	i64 dias = t / 86400, r = t % 86400, z, era, doe, yoe, doy, mp;
	int a, me, d;

	if (r < 0) {
		r += 86400;
		dias--;
	}
	memset(m, 0, sizeof *m);
	m->tm_hour = (int)(r / 3600);
	m->tm_min = (int)(r % 3600 / 60);
	m->tm_sec = (int)(r % 60);
	m->tm_wday = (int)(((dias % 7) + 11) % 7);	/* (el 1/1/1970 fue jueves) */
	z = dias + 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	d = (int)(doy - (153 * mp + 2) / 5 + 1);
	me = (int)(mp < 10 ? mp + 3 : mp - 9);
	a = (int)(yoe + era * 400 + (me <= 2));
	m->tm_mday = d;
	m->tm_mon = me - 1;
	m->tm_year = a - 1900;
	m->tm_yday = (int)(dias - dias_desde_1970(a, 1, 1));
}

int ap_desfase(i64 t)
{
	(void)t;
	return 0;
}

/* ---- los ajustes ---- */
static char carpeta_ap[400];

const char *ap_carpeta(void)
{
	if (!carpeta_ap[0]) {
		const char *o = hoy_carpeta();

		fmt(carpeta_ap, sizeof carpeta_ap, "%s%c%s", o, strchr(o, ':') ? '\\' : '/', A.prog);
		so_haz_carpeta(carpeta_ap);
	}
	return carpeta_ap;
}

static void ruta_ap(const char *nombre, char *r, u32 cabe)
{
	const char *c = ap_carpeta();

	fmt(r, cabe, "%s%c%s", c, strchr(c, ':') ? '\\' : '/', nombre);
}

char *ap_lee(const char *nombre)
{
	char r[600];
	u32 n;

	ruta_ap(nombre, r, sizeof r);
	return (char *)so_lee_archivo(r, &n, 1u << 20, NULL);
}

int ap_guarda(const char *nombre, const char *texto, u32 n)
{
	char r[600], t[620];
	void *f;

	ruta_ap(nombre, r, sizeof r);
	fmt(t, sizeof t, "%s.nue", r);
	f = so_crea(t, NULL);
	if (!f)
		return -1;
	if (so_escribe(f, texto, n)) {
		so_cierra(f);
		so_borra(t);
		return -1;
	}
	if (so_cierra(f))
		return -1;
	so_borra(r);
	return so_renombra(t, r) ? -1 : 0;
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
