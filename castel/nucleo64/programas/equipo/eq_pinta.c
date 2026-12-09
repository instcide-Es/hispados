/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/eq_pinta.c - Hispa-64, ARCHIVOS: el dibujo de
 * la ventana (las pestañas, la barra con la ruta y Buscar, la barra
 * lateral, la lista en sus tres vistas, la vista previa, la barra de estado
 * con los trabajos) y lo que hay en cada punto (las zonas que deja apuntadas
 * el dibujo). */
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include "eq.h"

/* ---- las zonas: lo que se ha pintado y dónde (para el ratón) ---- */
#define MAX_ZONAS 3000
static struct {
	int x, y, an, al, que, cual;
} Z[MAX_ZONAS];
static int nz;

static void zona(int x, int y, int an, int al, int que, int cual)
{
	if (nz < MAX_ZONAS) {
		Z[nz].x = x;
		Z[nz].y = y;
		Z[nz].an = an;
		Z[nz].al = al;
		Z[nz].que = que;
		Z[nz].cual = cual;
		nz++;
	}
}

sitio eq_que_hay(int x, int y)
{
	sitio s = { EN_NADA, 0 };
	int i;

	for (i = nz - 1; i >= 0; i--)
		if (x >= Z[i].x && x < Z[i].x + Z[i].an && y >= Z[i].y && y < Z[i].y + Z[i].al) {
			s.que = Z[i].que;
			s.cual = Z[i].cual;
			break;
		}
	return s;
}

/* ---- las migas de la ruta ---- */
#define MAX_MIGAS 24
static char migas_ruta[MAX_MIGAS][RUTA];
static int n_migas;

const char *eq_titulo_lugar(const pestana *p, char *d, u32 cabe)
{
	const char *h = getenv("HOME");

	switch (p->lugar) {
	case L_EQUIPO:
		copia(d, "Equipo", cabe);
		break;
	case L_PAPELERA:
		copia(d, "Papelera", cabe);
		break;
	case L_BUSCAR:
		fmt(d, cabe, "Buscar «%s»", p->filtro);
		break;
	default: {
		const char *n = strrchr(p->ruta, '/');
		int v = vo_de(E.vol, E.nvol, p->ruta);

		if (h && !strcmp(p->ruta, h))
			copia(d, "Casa", cabe);
		else if (v >= 0 && !strcmp(E.vol[v].ruta, p->ruta))
			copia(d, E.vol[v].nombre, cabe);
		else if (!strcmp(p->ruta, "/"))
			copia(d, "La unidad del sistema", cabe);
		else
			copia(d, n ? n + 1 : p->ruta, cabe);
	}
	}
	return d;
}

static const char *NOMBRE_SITIO[S_N] = { "Casa", "Documentos", "Descargas", "Imágenes", "Música", "Vídeos", "Papelera", "Equipo" };

const char *eq_nombre_sitio(int s)
{
	return s >= 0 && s < S_N ? NOMBRE_SITIO[s] : "";
}

int eq_icono_sitio(int s)
{
	static const int ic[S_N] = { PI_CASA, PI_DOCUMENTOS, PI_DESCARGAS, PI_IMAGENES, PI_MUSICA_C, PI_VIDEOS, PI_PAPELERA, PI_EQUIPO };

	if (s == S_PAPELERA && E.papelera_llena)
		return PI_PAPELERA_LLENA;
	return s >= 0 && s < S_N ? ic[s] : PI_CARPETA;
}

int eq_sitio_ruta(int s, char *d)
{
	const char *h = getenv("HOME");
	struct stat st;

	if (!h || !h[0])
		h = "/";
	if (s == S_CASA) {
		copia(d, h, RUTA);
		return 1;
	}
	if (s >= S_DOCUMENTOS && s <= S_VIDEOS) {
		op_une(h, NOMBRE_SITIO[s], d);
		return !stat(d, &st) && S_ISDIR(st.st_mode);
	}
	return 0;
}

static int icono_vol(const volumen *v)
{
	if (v->clase == VO_USB)
		return !strncmp(v->etiqueta, "SD", 2) ? PI_TARJETA : PI_USB;
	if (v->clase == VO_SISTEMA || v->clase == VO_EFI)
		return PI_SISTEMA;
	return PI_DISCO;
}

static void haz_migas(const pestana *p)
{
	const char *h = getenv("HOME");
	char r[RUTA];
	int v, base;

	n_migas = 0;
	if (p->lugar != L_CARPETA && p->lugar != L_BUSCAR)
		return;
	copia(r, p->ruta, sizeof r);
	v = vo_de(E.vol, E.nvol, r);
	if (h && h[0] && strcmp(h, "/") && eq_dentro_de(r, h)) {
		copia(migas_ruta[n_migas++], h, RUTA);
		base = (int)strlen(h);
	} else if (v >= 0 && E.vol[v].clase != VO_CASA) {
		copia(migas_ruta[n_migas++], E.vol[v].ruta, RUTA);
		base = (int)strlen(E.vol[v].ruta);
	} else {
		copia(migas_ruta[n_migas++], "/", RUTA);
		base = 0;
	}
	while (r[base] && n_migas < MAX_MIGAS) {
		const char *q;

		if (r[base] == '/')
			base++;
		q = strchr(r + base, '/');
		base = q ? (int)(q - r) : (int)strlen(r);
		copia(migas_ruta[n_migas], r, (u32)base + 1);
		n_migas++;
	}
}

static void nombre_miga(int k, char *d, u32 cabe)
{
	const char *h = getenv("HOME");
	const char *r = migas_ruta[k], *n;
	int v = vo_de(E.vol, E.nvol, r);

	if (h && !strcmp(r, h))
		copia(d, "Casa", cabe);
	else if (!strcmp(r, "/"))
		copia(d, "Equipo", cabe);
	else if (v >= 0 && !strcmp(E.vol[v].ruta, r))
		copia(d, E.vol[v].nombre, cabe);
	else {
		n = strrchr(r, '/');
		copia(d, n ? n + 1 : r, cabe);
	}
}

const char *eq_miga_ruta(int k)
{
	return k >= 0 && k < n_migas ? migas_ruta[k] : NULL;
}

/* ---- las medidas ---- */
static int es_detalles(const pestana *p)
{
	return p->lugar != L_EQUIPO && (p->vista == V_DETALLES || p->lugar == L_PAPELERA || p->lugar == L_BUSCAR);
}

void eq_mide(void)
{
	int U = lz_ui_alto();
	pestana *p = PA;

	E.h_pest = U + ui_esc(20);
	E.h_barra = U + ui_esc(26);
	E.h_aviso = E.aviso[0] ? U + ui_esc(22) : 0;
	E.w_lat = ui_esc(220);
	if (E.w_lat > E.an / 3)
		E.w_lat = E.an / 3;
	E.h_est = U + ui_esc(16);
	E.w_prev = E.previa && E.an > ui_esc(900) ? ui_esc(300) : 0;
	E.h_cab = es_detalles(p) ? U + ui_esc(12) : 0;
	E.lx = E.w_lat + 1;
	E.ly = E.h_pest + E.h_barra + E.h_aviso + E.h_cab;
	E.lan = E.an - E.lx - E.w_prev - ui_esc(14);
	E.lal = E.al - E.ly - E.h_est;
	if (E.lan < 50)
		E.lan = 50;
	if (E.lal < 20)
		E.lal = 20;
	if (p->lugar == L_EQUIPO) {
		E.celda_an = ui_esc(330);
		E.celda_al = 4 * U + ui_esc(34);
	} else if (es_detalles(p)) {
		E.celda_an = E.lan;
		E.celda_al = U + ui_esc(14);
	} else if (p->vista == V_LISTA) {
		E.celda_an = ui_esc(250);
		E.celda_al = U + ui_esc(14);
	} else {
		E.celda_an = ui_esc(118);
		E.celda_al = ui_esc(70) + 2 * U + ui_esc(14);
	}
	E.columnas = E.lan / E.celda_an;
	if (E.columnas < 1)
		E.columnas = 1;
	if (p->lugar != L_EQUIPO && !es_detalles(p))
		E.celda_an = E.lan / E.columnas;
}

int eq_alto_total(void)
{
	pestana *p = PA;
	int filas = (p->n_vis + E.columnas - 1) / E.columnas;

	if (p->lugar == L_EQUIPO)
		return filas * E.celda_al + 3 * (lz_ui_alto() + ui_esc(24));
	return filas * E.celda_al + ui_esc(8);
}

/* (en Equipo: las de los discos de dentro primero; las memorias, aparte, con su título) */
static int equipo_fila(int i, int *grupo)
{
	pestana *p = PA;
	int dentro = 0, k, ves_usb;

	for (k = 0; k < p->n_vis; k++) {
		int v = vo_de(E.vol, E.nvol, p->l.e[p->vis[k]].ruta);

		if (v < 0 || E.vol[v].clase != VO_USB)
			dentro++;
	}
	ves_usb = i >= dentro;
	*grupo = ves_usb;
	return ves_usb ? i - dentro : i;
}

void eq_rect_entrada(int i, int *x, int *y, int *an, int *al)
{
	pestana *p = PA;
	int col, fila;

	if (p->lugar == L_EQUIPO) {
		int g, k = equipo_fila(i, &g), dentro = 0, j, U = lz_ui_alto(), titulo = U + ui_esc(24);

		for (j = 0; j < p->n_vis; j++) {
			int v = vo_de(E.vol, E.nvol, p->l.e[p->vis[j]].ruta);

			if (v < 0 || E.vol[v].clase != VO_USB)
				dentro++;
		}
		col = k % E.columnas;
		fila = k / E.columnas;
		*x = E.lx + ui_esc(16) + col * (E.celda_an + ui_esc(12));
		*y = E.ly + titulo + fila * (E.celda_al + ui_esc(12)) - p->desp;
		if (g)
			*y += titulo + ((dentro + E.columnas - 1) / E.columnas) * (E.celda_al + ui_esc(12));
		*an = E.celda_an;
		*al = E.celda_al;
		return;
	}
	col = i % E.columnas;
	fila = i / E.columnas;
	*x = E.lx + col * E.celda_an + ui_esc(4);
	*y = E.ly + fila * E.celda_al + ui_esc(4) - p->desp;
	*an = E.celda_an - ui_esc(4);
	*al = E.celda_al;
	if (es_detalles(p))
		*an = E.lan - ui_esc(8);
}

int eq_entrada_en(int x, int y)
{
	sitio s = eq_que_hay(x, y);

	return s.que == EN_ENTRADA ? s.cual : -1;
}

void eq_ve_foco(void)
{
	pestana *p = PA;
	int x, y, an, al, total;

	if (p->foco < 0 || p->foco >= p->n_vis)
		return;
	eq_mide();
	eq_rect_entrada(p->foco, &x, &y, &an, &al);
	y += p->desp;	/* (sin lo corrido) */
	if (y - E.ly < p->desp)
		p->desp = y - E.ly - ui_esc(4);
	if (y + al - E.ly > p->desp + E.lal)
		p->desp = y + al - E.ly - E.lal + ui_esc(4);
	total = eq_alto_total();
	if (p->desp > total - E.lal)
		p->desp = total - E.lal;
	if (p->desp < 0)
		p->desp = 0;
}

/* ---- las pestañas ---- */
static int icono_lugar(const pestana *p)
{
	const char *h = getenv("HOME");
	int v;

	switch (p->lugar) {
	case L_EQUIPO:
		return PI_EQUIPO;
	case L_PAPELERA:
		return E.papelera_llena ? PI_PAPELERA_LLENA : PI_PAPELERA;
	case L_BUSCAR:
		return PI_BUSCAR;
	}
	if (h && !strcmp(p->ruta, h))
		return PI_CASA;
	v = vo_de(E.vol, E.nvol, p->ruta);
	if (v >= 0 && !strcmp(E.vol[v].ruta, p->ruta))
		return icono_vol(&E.vol[v]);
	return PI_CARPETA;
}

static void pinta_pestanas(void)
{
	lienzo *l = &E.L;
	int U = lz_ui_alto(), x = ui_esc(8), y = 0, h = E.h_pest, an, k, mas = h - ui_esc(8);
	int max = ui_esc(240);

	lz_rect(l, 0, 0, E.an, h, ui_t->cinta);
	an = (E.an - x - mas - ui_esc(16)) / (E.np ? E.np : 1);
	if (an > max)
		an = max;
	for (k = 0; k < E.np; k++) {
		pestana *p = E.P[k];
		char t[300], r[300];
		int act = k == E.pa, ic = U, cx, cer = ui_esc(20), en = E.encima.que == EN_PESTANA && E.encima.cual == k;
		int en_cer = E.encima.que == EN_PESTANA_CERRAR && E.encima.cual == k;
		int drop = E.arrastra == 1 && E.soltar.que == EN_PESTANA && E.soltar.cual == k;

		if (act) {
			lz_redondeado(l, x, y + ui_esc(5), an, h, ui_esc(8), UI_FONDO);
			lz_marco_redondeado(l, x, y + ui_esc(5), an, h + 10, ui_esc(8), UI_RAYA);
			lz_rect(l, x + ui_esc(8), y + ui_esc(5), an - 2 * ui_esc(8), ui_esc(3), UI_ACENTO);
		} else if (en)
			lz_redondeado(l, x, y + ui_esc(5), an, h - ui_esc(9), ui_esc(8), UI_ENCIMA);
		if (drop)
			lz_marco_grueso(l, x, y + ui_esc(5), an, h - ui_esc(6), 3, UI_ACENTO);
		cx = x + ui_esc(10);
		pi_icono(l, icono_lugar(p), cx, y + ui_esc(5) + (h - ui_esc(5) - ic) / 2, ic, 0, NULL);
		cx += ic + ui_esc(6);
		eq_titulo_lugar(p, t, sizeof t);
		pz_recorta(t, r, sizeof r, x + an - cer - ui_esc(8) - cx, act);
		if (act)
			lz_ui_negrita(l, cx, y + ui_esc(5) + (h - ui_esc(5) - U) / 2 + lz_ui_base(), r, UI_TINTA);
		else
			lz_ui(l, cx, y + ui_esc(5) + (h - ui_esc(5) - U) / 2 + lz_ui_base(), r, UI_TINTA);
		zona(x, y + ui_esc(5), an, h - ui_esc(5), EN_PESTANA, k);
		if (E.np > 1) {
			int bx = x + an - cer - ui_esc(6), by = y + ui_esc(5) + (h - ui_esc(5) - cer) / 2;

			if (en_cer)
				lz_redondeado(l, bx, by, cer, cer, ui_esc(4), UI_PULSADO);
			pi_icono(l, PI_CERRAR, bx + ui_esc(3), by + ui_esc(3), cer - ui_esc(6), 0, NULL);
			zona(bx, by, cer, cer, EN_PESTANA_CERRAR, k);
		}
		x += an + ui_esc(4);
	}
	pz_boton_icono(l, x + ui_esc(2), ui_esc(5), mas - ui_esc(2), PI_MAS, E.encima.que == EN_PESTANA_NUEVA, 0, 0);
	zona(x + ui_esc(2), ui_esc(5), mas - ui_esc(2), mas - ui_esc(2), EN_PESTANA_NUEVA, 0);
	E.dice_sitios |= 0;
}

/* ---- la barra: atrás, adelante, subir, la ruta, Buscar y las vistas ---- */
static int boton_apagado(int b)
{
	pestana *p = PA;

	switch (b) {
	case B_ATRAS:
		return p->pos_hist <= 0;
	case B_ADELANTE:
		return p->pos_hist >= p->n_hist - 1;
	case B_SUBIR:
		return p->lugar != L_CARPETA || !strcmp(p->ruta, "/");
	case B_ICONOS:
	case B_LISTA:
	case B_DETALLES:
		return p->lugar == L_EQUIPO || p->lugar == L_PAPELERA || p->lugar == L_BUSCAR;
	}
	return 0;
}

static void pinta_barra(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int y = E.h_pest, h = E.h_barra, lado = h - ui_esc(10), x = ui_esc(8), b, U = lz_ui_alto();
	static const int ic[B_N] = { PI_ATRAS, PI_ADELANTE, PI_SUBIR, PI_REFRESCAR, PI_VISTA_ICONOS, PI_VISTA_LISTA, PI_VISTA_DETALLES, PI_IMAGEN, PI_MENU };
	int busca_an = ui_esc(250), xr, ar, xd;

	lz_rect(l, 0, y, E.an, h, UI_FONDO);
	lz_raya_h(l, 0, y + h - 1, E.an, UI_RAYA);
	for (b = B_ATRAS; b <= B_REFRESCAR; b++) {
		pz_boton_icono(l, x, y + ui_esc(5), lado, ic[b], E.encima.que == EN_BOTON && E.encima.cual == b, boton_apagado(b), 0);
		zona(x, y + ui_esc(5), lado, lado, EN_BOTON, b);
		x += lado + ui_esc(2);
	}
	x += ui_esc(6);
	/* a la derecha: las vistas, la vista previa y el menú */
	xd = E.an - ui_esc(8) - (lado + ui_esc(2)) * 5 - ui_esc(8);
	if (busca_an > (xd - x) / 3)
		busca_an = (xd - x) / 3;
	xr = x;
	ar = xd - busca_an - ui_esc(10) - x;
	/* la ruta: las migas (o el campo, si se escribe) */
	if (E.zona == Z_RUTA) {
		cm_pinta(l, &E.ruta, xr, y + ui_esc(5), ar, lado);
		zona(xr, y + ui_esc(5), ar, lado, EN_RUTA, 0);
	} else {
		int k, cx = xr + ui_esc(8), base = y + ui_esc(5) + (lado - U) / 2 + lz_ui_base(), sep = lz_ui_ancho(" \xe2\x80\xba ");
		int primero = 0, ancho_todo = 0;
		char t[300], cr[300];

		lz_redondeado(l, xr, y + ui_esc(5), ar, lado, ui_esc(5), UI_BLANCO);
		lz_marco_redondeado(l, xr, y + ui_esc(5), ar, lado, ui_esc(5), UI_RAYA_FUERTE);
		zona(xr, y + ui_esc(5), ar, lado, EN_RUTA, 0);
		haz_migas(p);
		if (n_migas == 0) {
			eq_titulo_lugar(p, t, sizeof t);
			pi_icono(l, icono_lugar(p), cx, y + ui_esc(5) + (lado - U) / 2, U, 0, NULL);
			lz_ui_negrita(l, cx + U + ui_esc(6), base, t, UI_TINTA);
		} else {
			/* (si no caben, las de delante se quitan y queda «…») */
			for (k = 0; k < n_migas; k++) {
				nombre_miga(k, t, sizeof t);
				ancho_todo += lz_ui_ancho_negrita(t) + sep + ui_esc(8);
			}
			while (primero < n_migas - 1 && ancho_todo > ar - U - ui_esc(30)) {
				nombre_miga(primero, t, sizeof t);
				ancho_todo -= lz_ui_ancho_negrita(t) + sep + ui_esc(8);
				primero++;
			}
			pi_icono(l, icono_lugar(p) == PI_CASA || primero ? PI_CARPETA : icono_lugar(p), cx, y + ui_esc(5) + (lado - U) / 2, U, 0, NULL);
			if (primero == 0) {
				char r0[RUTA];
				const char *h0 = getenv("HOME");
				int v = vo_de(E.vol, E.nvol, migas_ruta[0]);

				copia(r0, migas_ruta[0], sizeof r0);
				lz_rect(l, cx, y + ui_esc(5) + (lado - U) / 2, U, U, UI_BLANCO);
				pi_icono(l, h0 && !strcmp(r0, h0) ? PI_CASA : v >= 0 && !strcmp(E.vol[v].ruta, r0) ? icono_vol(&E.vol[v]) : PI_EQUIPO,
					 cx, y + ui_esc(5) + (lado - U) / 2, U, 0, NULL);
			}
			cx += U + ui_esc(4);
			if (primero) {
				lz_ui(l, cx, base, "\xe2\x80\xa6 \xe2\x80\xba ", UI_TINTA_GRIS);
				cx += lz_ui_ancho("\xe2\x80\xa6 \xe2\x80\xba ");
			}
			for (k = primero; k < n_migas; k++) {
				int w, ult = k == n_migas - 1, en = E.encima.que == EN_MIGA && E.encima.cual == k;
				int drop = E.arrastra == 1 && E.soltar.que == EN_MIGA && E.soltar.cual == k;

				nombre_miga(k, t, sizeof t);
				pz_recorta(t, cr, sizeof cr, xr + ar - cx - ui_esc(10), ult);
				w = (ult ? lz_ui_ancho_negrita(cr) : lz_ui_ancho(cr)) + ui_esc(8);
				if (en || drop)
					lz_redondeado(l, cx, y + ui_esc(8), w, lado - ui_esc(6), ui_esc(4), drop ? UI_PULSADO : UI_ENCIMA);
				if (drop)
					lz_marco_redondeado(l, cx, y + ui_esc(8), w, lado - ui_esc(6), ui_esc(4), UI_ACENTO);
				if (ult)
					lz_ui_negrita(l, cx + ui_esc(4), base, cr, UI_TINTA);
				else
					lz_ui(l, cx + ui_esc(4), base, cr, UI_TINTA);
				zona(cx, y + ui_esc(5), w, lado, EN_MIGA, k);
				cx += w;
				if (!ult) {
					lz_ui(l, cx, base, " \xe2\x80\xba ", UI_TINTA_GRIS);
					cx += sep;
				}
				if (cx > xr + ar - ui_esc(12))
					break;
			}
		}
	}
	/* Buscar */
	{
		int bx = xd - busca_an - ui_esc(2);
		char pista[300], t[300];

		eq_titulo_lugar(p, t, sizeof t);
		if (p->lugar == L_EQUIPO || p->lugar == L_PAPELERA)
			fmt(t, sizeof t, "Buscar en %s", t[0] == 'E' ? "Equipo" : "la Papelera");
		else {
			char c[300];

			copia(c, t, sizeof c);
			fmt(t, sizeof t, "Buscar en «%s»", c);
		}
		pz_recorta(t, pista, sizeof pista, busca_an - U - ui_esc(24), 0);
		E.busca.pista = pista;
		E.busca.foco = E.zona == Z_BUSCA;
		cm_pinta(l, &E.busca, bx, y + ui_esc(5), busca_an, lado);
		if (!E.busca.t[0] && !E.busca.foco)
			pi_icono(l, PI_BUSCAR, bx + busca_an - U - ui_esc(8), y + ui_esc(5) + (lado - U) / 2, U, 1, NULL);
		E.busca.pista = NULL;
		zona(bx, y + ui_esc(5), busca_an, lado, EN_BUSCA, 0);
	}
	x = xd + ui_esc(8);
	for (b = B_ICONOS; b <= B_MENU; b++) {
		int act = (b == B_ICONOS && p->vista == V_ICONOS) || (b == B_LISTA && p->vista == V_LISTA)
			  || (b == B_DETALLES && p->vista == V_DETALLES) || (b == B_PREVIA && E.previa);

		pz_boton_icono(l, x, y + ui_esc(5), lado, ic[b], E.encima.que == EN_BOTON && E.encima.cual == b, boton_apagado(b),
			       act && !boton_apagado(b));
		zona(x, y + ui_esc(5), lado, lado, EN_BOTON, b);
		x += lado + ui_esc(2);
	}
}

/* ---- el aviso (un icono y el texto; con su botón) ---- */
static void pinta_aviso(void)
{
	lienzo *l = &E.L;
	int y = E.h_pest + E.h_barra, h = E.h_aviso, U = lz_ui_alto(), cer = ui_esc(22), x = ui_esc(12);

	if (!h)
		return;
	lz_rect(l, 0, y, E.an, h, ui_t->aviso);
	lz_raya_h(l, 0, y + h - 1, E.an, UI_RAYA);
	lz_rect(l, 0, y, ui_esc(4), h, UI_ACENTO);
	pi_icono(l, E.aviso_ic, x, y + (h - U) / 2, U, 0, NULL);
	x += U + ui_esc(10);
	lz_ui(l, x, y + (h - U) / 2 + lz_ui_base(), E.aviso, ui_t->oscuro ? 0xF1E6C8 : 0x2B2410);
	x += lz_ui_ancho(E.aviso) + ui_esc(14);
	if (E.aviso_boton[0]) {
		int bh = h - ui_esc(8);

		pz_boton(l, x, y + ui_esc(4), bh, -1, E.aviso_boton, 0, E.encima.que == EN_AVISO_BOTON, 0);
		zona(x, y + ui_esc(4), pz_boton_ancho(-1, E.aviso_boton, bh), bh, EN_AVISO_BOTON, 0);
	}
	pz_boton_icono(l, E.an - cer - ui_esc(10), y + (h - cer) / 2, cer, PI_CERRAR, E.encima.que == EN_AVISO_CERRAR, 0, 0);
	zona(E.an - cer - ui_esc(10), y + (h - cer) / 2, cer, cer, EN_AVISO_CERRAR, 0);
}

/* ---- la barra lateral ---- */
static void titulo_lateral(lienzo *l, int x, int y, const char *t)
{
	lz_ui_negrita(l, x + ui_esc(14), y + lz_ui_base(), t, UI_TINTA_GRIS);
}

static void pinta_lateral(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int x = 0, y = E.h_pest + E.h_barra + E.h_aviso, an = E.w_lat, s, k, U = lz_ui_alto();
	int hl = pz_alto_lateral();
	const char *h = getenv("HOME");
	char r[RUTA];
	int g[4];

	lz_rect(l, x, y, an, E.al - y - E.h_est, UI_FONDO);
	lz_raya_v(l, an, y, E.al - y - E.h_est, UI_RAYA);
	pz_recorta_zona(l, x, y, an, E.al - y - E.h_est, g);
	y += ui_esc(10);
	titulo_lateral(l, x, y, "Lugares");
	y += U + ui_esc(6);
	for (s = S_CASA; s <= S_PAPELERA; s++) {
		int elegida = 0, en, drop;

		if (s != S_PAPELERA && !eq_sitio_ruta(s, r))
			continue;
		if (s == S_PAPELERA)
			elegida = p->lugar == L_PAPELERA;
		else
			elegida = p->lugar == L_CARPETA && !strcmp(p->ruta, r);
		en = E.encima.que == EN_LATERAL && E.encima.cual == s;
		drop = E.arrastra == 1 && E.soltar.que == EN_LATERAL && E.soltar.cual == s;
		pz_lateral(l, x, y, an, eq_icono_sitio(s), eq_nombre_sitio(s), elegida, en || drop, 0);
		if (drop)
			lz_marco_grueso(l, x + ui_esc(4), y, an - ui_esc(8), hl, 3, UI_ACENTO);
		zona(x, y, an, hl, EN_LATERAL, s);
		y += hl;
	}
	y += ui_esc(10);
	titulo_lateral(l, x, y, "Este equipo");
	y += U + ui_esc(6);
	pz_lateral(l, x, y, an, PI_EQUIPO, "Equipo", p->lugar == L_EQUIPO, E.encima.que == EN_LATERAL && E.encima.cual == S_EQUIPO, 0);
	zona(x, y, an, hl, EN_LATERAL, S_EQUIPO);
	y += hl;
	for (k = 0; k < E.nvol; k++) {
		volumen *v = &E.vol[k];
		int elegida, en, drop, ex = v->clase == VO_USB;
		char t[200];

		if (v->clase == VO_CASA || v->clase == VO_EFI || v->clase == VO_SISTEMA)
			continue;
		if (v->no_lee[0])	/* [h64-ext4] (las de Linux que no se pueden leer: solo en Equipo) */
			continue;
		elegida = p->lugar == L_CARPETA && !strcmp(p->ruta, v->ruta);
		en = E.encima.que == EN_LATERAL && E.encima.cual == 100 + k;
		drop = E.arrastra == 1 && E.soltar.que == EN_LATERAL && E.soltar.cual == 100 + k;
		copia(t, v->nombre, sizeof t);
		pz_lateral(l, x, y, ex ? an - ui_esc(30) : an, icono_vol(v), t, elegida, en || drop, ui_esc(10));
		if (drop)
			lz_marco_grueso(l, x + ui_esc(4), y, an - ui_esc(8), hl, 3, UI_ACENTO);
		zona(x, y, an, hl, EN_LATERAL, 100 + k);
		if (ex) {
			int lado = hl - ui_esc(8), bx = an - lado - ui_esc(8);

			pz_boton_icono(l, bx, y + ui_esc(4), lado, PI_EXPULSAR, E.encima.que == EN_LATERAL_EXPULSAR && E.encima.cual == k, 0, 0);
			zona(bx, y + ui_esc(4), lado, lado, EN_LATERAL_EXPULSAR, k);
		}
		y += hl;
	}
	pz_recorte_vuelve(l, g);
	(void)h;
}

/* ---- la lista ---- */
static int entrada_elegida(const pestana *p, int i)
{
	return p->l.e[p->vis[i]].elegido;
}

static int cortado(const entrada *e);

static void pinta_marco_entrada(lienzo *l, int x, int y, int an, int al, int i)
{
	pestana *p = PA;
	int eleg = entrada_elegida(p, i), en = E.encima.que == EN_ENTRADA && E.encima.cual == i;
	int drop = E.arrastra == 1 && E.soltar.que == EN_ENTRADA && E.soltar.cual == i;
	int foco = i == p->foco && E.zona == Z_LISTA;
	int r = ui_esc(6);

	if (eleg)
		lz_redondeado(l, x, y, an, al, r, UI_PULSADO);
	else if (en || drop)
		lz_redondeado(l, x, y, an, al, r, UI_ENCIMA);
	if (eleg)
		lz_marco_redondeado(l, x, y, an, al, r, UI_ACENTO);
	if (foco)
		lz_marco_redondeado(l, x + 1, y + 1, an - 2, al - 2, r, eleg ? UI_ACENTO : UI_RAYA_FUERTE);
	if (drop)
		lz_marco_grueso(l, x, y, an, al, 3, UI_ACENTO);
}

static void icono_entrada(lienzo *l, const entrada *e, int x, int y, int t, int miniatura)
{
	char ext[8];
	int apag = e->oculto || cortado(e);

	if (miniatura && e->mini_est == 2 && e->mini) {
		int w = e->mini_an, h = e->mini_al, dw, dh;

		if (w >= h) {
			dw = t;
			dh = h * t / w;
		} else {
			dh = t;
			dw = w * t / h;
		}
		if (dw < 1)
			dw = 1;
		if (dh < 1)
			dh = 1;
		lz_rect(l, x + (t - dw) / 2 - 1, y + (t - dh) / 2 - 1, dw + 2, dh + 2, UI_RAYA_FUERTE);
		lz_imagen(l, e->mini, w, h, x + (t - dw) / 2, y + (t - dh) / 2, dw, dh, 1);
		return;
	}
	extension(e->nombre, ext);
	pi_icono(l, e->carpeta ? PI_CARPETA : op_icono_clase(e->clase), x, y, t, apag, e->carpeta ? NULL : ext);
}

/* el nombre en dos renglones (vista de iconos), centrado */
static void nombre_dos(lienzo *l, const char *n, int x, int y, int an, u32 c, int entero)
{
	char a[300], b[300];
	int U = lz_ui_alto(), k = 0, corte = -1, i;

	copia(a, n, sizeof a);
	if (lz_ui_ancho(a) <= an) {
		lz_ui(l, x + (an - lz_ui_ancho(a)) / 2, y + lz_ui_base(), a, c);
		return;
	}
	/* (el primer renglón: lo que quepa, cortando mejor en un espacio) */
	for (i = 0; n[i]; i++) {
		char p[300];

		copia(p, n, (u32)i + 2);
		if (lz_ui_ancho(p) > an)
			break;
		if (n[i] == ' ' || n[i] == '-' || n[i] == '_' || n[i] == '.')
			corte = i + 1;
		k = i + 1;
	}
	while (k > 0 && ((u8)n[k] & 0xC0) == 0x80)
		k--;
	if (corte > k / 2)
		k = corte;
	copia(a, n, (u32)k + 1);
	lz_ui(l, x + (an - lz_ui_ancho(a)) / 2, y + lz_ui_base(), a, c);
	if (entero) {
		copia(b, n + k, sizeof b);
		pz_recorta(b, a, sizeof a, an, 0);
	} else
		pz_recorta(n + k, a, sizeof a, an, 0);
	lz_ui(l, x + (an - lz_ui_ancho(a)) / 2, y + U + lz_ui_base(), a, c);
}

static void columna(lienzo *l, const char *t, int x, int base, int an, u32 c, int derecha)
{
	char r[300];

	pz_recorta(t, r, sizeof r, an - ui_esc(8), 0);
	if (derecha)
		lz_ui(l, x + an - ui_esc(8) - lz_ui_ancho(r), base, r, c);
	else
		lz_ui(l, x, base, r, c);
}

/* las columnas de la vista de detalles: x y ancho de cada una */
enum { C_NOMBRE, C_TAMANO, C_CLASE, C_FECHA, C_ORIGEN, C_BORRADO, C_N };
static int col_x[C_N], col_an[C_N], col_hay[C_N];

static void mide_columnas(const pestana *p)
{
	int x = E.lx + ui_esc(8), resto = E.lan - ui_esc(16), k;

	memset(col_hay, 0, sizeof col_hay);
	col_an[C_TAMANO] = ui_esc(100);
	col_an[C_CLASE] = ui_esc(170);
	col_an[C_FECHA] = ui_esc(150);
	col_an[C_BORRADO] = ui_esc(150);
	if (p->lugar == L_PAPELERA) {
		col_hay[C_NOMBRE] = col_hay[C_ORIGEN] = col_hay[C_BORRADO] = col_hay[C_TAMANO] = 1;
		col_an[C_NOMBRE] = col_an[C_ORIGEN] = (resto - col_an[C_BORRADO] - col_an[C_TAMANO]) / 2;
	} else if (p->lugar == L_BUSCAR) {
		col_hay[C_NOMBRE] = col_hay[C_ORIGEN] = col_hay[C_TAMANO] = col_hay[C_FECHA] = 1;
		col_an[C_NOMBRE] = col_an[C_ORIGEN] = (resto - col_an[C_FECHA] - col_an[C_TAMANO]) / 2;
	} else {
		col_hay[C_NOMBRE] = col_hay[C_TAMANO] = col_hay[C_CLASE] = col_hay[C_FECHA] = 1;
		if (resto < ui_esc(700))
			col_an[C_CLASE] = ui_esc(110);
		col_an[C_NOMBRE] = resto - col_an[C_TAMANO] - col_an[C_CLASE] - col_an[C_FECHA];
	}
	{
		static const int orden_pap[] = { C_NOMBRE, C_ORIGEN, C_BORRADO, C_TAMANO };
		static const int orden_bus[] = { C_NOMBRE, C_ORIGEN, C_TAMANO, C_FECHA };
		static const int orden[] = { C_NOMBRE, C_TAMANO, C_CLASE, C_FECHA };
		const int *o = p->lugar == L_PAPELERA ? orden_pap : p->lugar == L_BUSCAR ? orden_bus : orden;

		for (k = 0; k < 4; k++) {
			col_x[o[k]] = x;
			x += col_an[o[k]];
		}
	}
}

static int orden_de_columna(int c)
{
	static const int o[C_N] = { ORD_NOMBRE, ORD_TAMANO, ORD_CLASE, ORD_FECHA, ORD_ORIGEN, ORD_BORRADO };

	return o[c];
}

static void pinta_cabecera(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int y = E.ly - E.h_cab, h = E.h_cab, c, U = lz_ui_alto();
	static const char *nom[C_N] = { "Nombre", "Tamaño", "Clase", "Modificado", "Estaba en", "Borrado" };

	if (!h)
		return;
	mide_columnas(p);
	lz_rect(l, E.lx, y, E.an - E.lx - E.w_prev, h, UI_FONDO2);
	lz_raya_h(l, E.lx, y + h - 1, E.an - E.lx - E.w_prev, UI_RAYA);
	for (c = 0; c < C_N; c++) {
		int x, act, en;
		const char *n = nom[c];

		if (!col_hay[c])
			continue;
		x = col_x[c];
		if (c == C_ORIGEN && p->lugar == L_BUSCAR)
			n = "En la carpeta";
		act = p->orden == orden_de_columna(c);
		en = E.encima.que == EN_CABECERA && E.encima.cual == c;
		if (en)
			lz_rect(l, x - ui_esc(4), y, col_an[c], h - 1, UI_ENCIMA);
		if (act) {
			lz_ui_negrita(l, x, y + (h - U) / 2 + lz_ui_base(), n, UI_TINTA);
			pi_icono(l, p->desc ? PI_ORDEN_ABAJO : PI_ORDEN_ARRIBA, x + lz_ui_ancho_negrita(n) + ui_esc(4), y + (h - U * 2 / 3) / 2, U * 2 / 3, 0, NULL);
		} else
			lz_ui(l, x, y + (h - U) / 2 + lz_ui_base(), n, UI_TINTA_GRIS);
		if (c != C_NOMBRE)
			lz_raya_v(l, x - ui_esc(6), y + ui_esc(5), h - ui_esc(10), UI_RAYA);
		zona(x - ui_esc(4), y, col_an[c], h, EN_CABECERA, c);
	}
}

static int cortado_n;
static char **cortado_r;

void eq_marca_cortados(char **r, int n)
{
	int i;

	for (i = 0; i < cortado_n; i++)
		free(cortado_r[i]);
	free(cortado_r);
	cortado_r = NULL;
	cortado_n = 0;
	if (n <= 0)
		return;
	cortado_r = calloc((size_t)n, sizeof(char *));
	if (!cortado_r)
		return;
	for (i = 0; i < n; i++)
		cortado_r[i] = strdup(r[i]);
	cortado_n = n;
}

static int cortado(const entrada *e)
{
	char r[RUTA];
	int i;

	if (!cortado_n)
		return 0;
	op_ruta_de(PA->ruta, e, r);
	for (i = 0; i < cortado_n; i++)
		if (!strcmp(cortado_r[i], r))
			return 1;
	return 0;
}

static void pinta_volumen(lienzo *l, int i, int x, int y, int an, int al)
{
	pestana *p = PA;
	entrada *e = &p->l.e[p->vis[i]];
	int v = vo_de(E.vol, E.nvol, e->ruta), U = lz_ui_alto(), ic = ui_esc(52), tx, ty;
	char t[300], a[100], b[100], r[300];

	if (v < 0)
		return;
	pz_tarjeta(l, x, y, an, al, e->elegido, E.encima.que == EN_ENTRADA && E.encima.cual == i);
	if (i == p->foco && E.zona == Z_LISTA)
		lz_marco_redondeado(l, x + 2, y + 2, an - 4, al - 4, ui_esc(8), UI_RAYA_FUERTE);
	if (E.arrastra == 1 && E.soltar.que == EN_ENTRADA && E.soltar.cual == i)
		lz_marco_grueso(l, x, y, an, al, 3, UI_ACENTO);
	pi_icono(l, icono_vol(&E.vol[v]), x + ui_esc(12), y + (al - ic) / 2, ic, 0, NULL);
	tx = x + ui_esc(12) + ic + ui_esc(12);
	ty = y + ui_esc(10);
	pz_recorta(E.vol[v].nombre, r, sizeof r, x + an - tx - ui_esc(40), 1);
	lz_ui_negrita(l, tx, ty + lz_ui_base(), r, UI_TINTA);
	fmt(t, sizeof t, "%s \xc2\xb7 %s%s", E.vol[v].fs[0] ? E.vol[v].fs : "?", E.vol[v].dispositivo, E.vol[v].solo_leer ? " \xc2\xb7 solo leer" : "");
	pz_recorta(t, r, sizeof r, x + an - tx - ui_esc(10), 0);
	lz_ui(l, tx, ty + U + lz_ui_base(), r, UI_TINTA_GRIS);
	if (E.vol[v].no_lee[0]) {
		/* [h64-ext4] de Linux, pero no se puede leer: el porqué y lo que mide */
		pz_recorta(E.vol[v].no_lee, r, sizeof r, x + an - tx - ui_esc(10), 0);
		lz_ui(l, tx, ty + 2 * U + ui_esc(4) + lz_ui_base(), r, UI_TINTA);
		pz_tamano(E.vol[v].total, b, sizeof b);
		lz_ui(l, tx, ty + 3 * U + ui_esc(10) + lz_ui_base() - ui_esc(4), b, UI_TINTA_GRIS);
		return;
	}
	if (E.vol[v].total) {
		int bw = x + an - tx - ui_esc(14), uso = (int)((E.vol[v].total - E.vol[v].libre) * 1000 / E.vol[v].total);

		pz_progreso(l, tx, ty + 2 * U + ui_esc(6), bw, ui_esc(10), uso);
		/* (casi lleno: además, una raya debajo y el texto en negrita) */
		pz_tamano(E.vol[v].libre, a, sizeof a);
		pz_tamano(E.vol[v].total, b, sizeof b);
		fmt(t, sizeof t, "%s libres de %s", a, b);
		if (uso > 900)
			lz_ui_negrita(l, tx, ty + 3 * U + ui_esc(10) + lz_ui_base() - ui_esc(4), t, UI_TINTA);
		else
			lz_ui(l, tx, ty + 3 * U + ui_esc(10) + lz_ui_base() - ui_esc(4), t, UI_TINTA);
	}
	if (E.vol[v].clase == VO_USB) {
		int lado = ui_esc(30), bx = x + an - lado - ui_esc(8);

		pz_boton_icono(l, bx, y + ui_esc(6), lado, PI_EXPULSAR, E.encima.que == EN_VOLUMEN_EXPULSAR && E.encima.cual == v, 0, 0);
		zona(bx, y + ui_esc(6), lado, lado, EN_VOLUMEN_EXPULSAR, v);
	}
}

static void pinta_lista(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int i, U = lz_ui_alto(), g[4], top = E.ly - E.h_cab;

	lz_rect(l, E.lx, top, E.an - E.lx - E.w_prev, E.al - top - E.h_est, UI_BLANCO);
	pinta_cabecera();
	pz_recorta_zona(l, E.lx, E.ly, E.lan + ui_esc(14), E.lal, g);
	zona(E.lx, E.ly, E.lan, E.lal, EN_VACIO, 0);
	if (p->lugar == L_EQUIPO) {
		int dentro = 0, k, y0 = E.ly - p->desp + ui_esc(8);

		for (k = 0; k < p->n_vis; k++) {
			int v = vo_de(E.vol, E.nvol, p->l.e[p->vis[k]].ruta);

			if (v < 0 || E.vol[v].clase != VO_USB)
				dentro++;
		}
		lz_ui_negrita(l, E.lx + ui_esc(16), y0 + lz_ui_base(), "Discos de este equipo", UI_TINTA);
		if (dentro < p->n_vis) {
			int y1 = y0 + U + ui_esc(24) + ((dentro + E.columnas - 1) / E.columnas) * (E.celda_al + ui_esc(12));

			lz_ui_negrita(l, E.lx + ui_esc(16), y1 + lz_ui_base(), "Memorias USB y tarjetas", UI_TINTA);
		} else
			lz_ui(l, E.lx + ui_esc(16), y0 + U + ui_esc(24) + ((dentro + E.columnas - 1) / E.columnas) * (E.celda_al + ui_esc(12)) + lz_ui_base(),
			      "No hay memorias USB ni tarjetas. Al enchufar una, sale aquí.", UI_TINTA_GRIS);
	}
	if (p->n_vis == 0 && p->lugar != L_EQUIPO) {
		const char *t = p->error ? op_error(p->error) : p->lugar == L_PAPELERA ? "La Papelera está vacía."
				: p->lugar == L_BUSCAR ? (p->bu && !p->bu->acabado ? "Buscando\xe2\x80\xa6" : "No se ha encontrado nada.")
				: p->filtro[0] ? "Nada se llama así en esta carpeta. Pulse Intro para buscar también en las de dentro."
				: "Esta carpeta está vacía.";
		char e[400];

		if (p->error)
			fmt(e, sizeof e, "No se puede abrir: %s.", t);
		else
			copia(e, t, sizeof e);
		pi_icono(l, p->error ? PI_ACERCA : p->lugar == L_PAPELERA ? PI_PAPELERA : PI_CARPETA_ABIERTA, E.lx + (E.lan - ui_esc(64)) / 2,
			 E.ly + E.lal / 3 - ui_esc(70), ui_esc(64), 1, NULL);
		lz_ui(l, E.lx + (E.lan - lz_ui_ancho(e)) / 2, E.ly + E.lal / 3 + lz_ui_base(), e, UI_TINTA_GRIS);
	}
	if (es_detalles(p))
		mide_columnas(p);
	for (i = 0; i < p->n_vis; i++) {
		entrada *e = &p->l.e[p->vis[i]];
		int x, y, an, al;
		u32 tinta = e->oculto || cortado(e) ? UI_TINTA_GRIS : UI_TINTA;

		eq_rect_entrada(i, &x, &y, &an, &al);
		if (y + al < E.ly || y > E.ly + E.lal)
			continue;
		zona(x, y, an, al, EN_ENTRADA, i);
		if (p->lugar == L_EQUIPO) {
			pinta_volumen(l, i, x, y, an, al);
			continue;
		}
		pinta_marco_entrada(l, x, y, an, al, i);
		if (es_detalles(p)) {
			int base = y + (al - U) / 2 + lz_ui_base(), ic = U, c;
			char t[300];

			icono_entrada(l, e, col_x[C_NOMBRE], y + (al - ic) / 2, ic, 0);
			if (!(E.zona == Z_RENOMBRA && E.renombra_i == i)) {
				char r[300];

				pz_recorta(e->nombre, r, sizeof r, col_an[C_NOMBRE] - ic - ui_esc(16), 0);
				lz_ui(l, col_x[C_NOMBRE] + ic + ui_esc(8), base, r, tinta);
			} else
				cm_pinta(l, &E.renombra, col_x[C_NOMBRE] + ic + ui_esc(4), y + 1, col_an[C_NOMBRE] - ic - ui_esc(12), al - 2);
			for (c = C_TAMANO; c < C_N; c++) {
				if (!col_hay[c])
					continue;
				t[0] = 0;
				switch (c) {
				case C_TAMANO:
					if (!e->carpeta)
						pz_tamano(e->tam, t, sizeof t);
					break;
				case C_CLASE:
					copia(t, op_clase_nombre(e->clase, e->nombre), sizeof t);
					break;
				case C_FECHA:
					pz_fecha(e->mtime, t, sizeof t);
					break;
				case C_ORIGEN:
					if (e->origen) {
						if (p->lugar == L_PAPELERA) {
							char d[RUTA];

							if (!op_arriba(e->origen, d))
								copia(d, "/", sizeof d);
							copia(t, d, sizeof t);
						} else {
							/* (buscar: la carpeta desde la casa, «Casa › Documentos») */
							const char *h = getenv("HOME");
							const char *o = e->origen;
							u32 k = 0;

							t[0] = 0;
							if (h && h[0] && strcmp(h, "/") && eq_dentro_de(o, h)) {
								copia(t, "Casa", sizeof t);
								o += strlen(h);
							}
							k = largo(t);
							for (; *o && k < sizeof t - 8; o++) {
								if (*o == '/') {
									if (k)
										k += (u32)fmt(t + k, sizeof t - k, " \xe2\x80\xba ");
								} else
									t[k++] = *o;
							}
							t[k] = 0;
						}
					}
					break;
				case C_BORRADO:
					pz_fecha(e->borrado, t, sizeof t);
					break;
				}
				columna(l, t, col_x[c], base, col_an[c], c == C_TAMANO ? UI_TINTA : UI_TINTA_GRIS, c == C_TAMANO);
			}
		} else if (p->vista == V_LISTA) {
			int ic = U, base = y + (al - U) / 2 + lz_ui_base();
			char r[300];

			icono_entrada(l, e, x + ui_esc(6), y + (al - ic) / 2, ic, 0);
			if (E.zona == Z_RENOMBRA && E.renombra_i == i)
				cm_pinta(l, &E.renombra, x + ic + ui_esc(8), y + 1, an - ic - ui_esc(12), al - 2);
			else {
				pz_recorta(e->nombre, r, sizeof r, an - ic - ui_esc(20), 0);
				lz_ui(l, x + ic + ui_esc(12), base, r, tinta);
			}
		} else {
			int ic = ui_esc(64), iy = y + ui_esc(6);

			if (e->clase == K_IMAGEN && e->mini_est == 0) {
				char r[RUTA];

				op_ruta_de(p->ruta, e, r);
				e->mini_est = 1;
				mi_pide(r, 128);
			}
			icono_entrada(l, e, x + (an - ic) / 2, iy, ic, 1);
			if (E.zona == Z_RENOMBRA && E.renombra_i == i)
				cm_pinta(l, &E.renombra, x + 2, iy + ic + ui_esc(6), an - 4, U + ui_esc(8));
			else
				nombre_dos(l, e->nombre, x + ui_esc(4), iy + ic + ui_esc(6), an - ui_esc(8), tinta, entrada_elegida(p, i));
		}
	}
	/* el recuadro de elegir */
	if (E.arrastra == 2) {
		int x0 = E.banda_x0, y0 = E.banda_y0 - p->desp, x1 = E.raton_x, y1 = E.raton_y;
		int bx = x0 < x1 ? x0 : x1, by = y0 < y1 ? y0 : y1, bw = abs(x1 - x0), bh = abs(y1 - y0);

		lz_rect_a(l, bx, by, bw, bh, UI_ACENTO, 50);
		lz_marco(l, bx, by, bw, bh, UI_ACENTO);
	}
	pz_recorte_vuelve(l, g);
	/* la barra de desplazamiento */
	{
		ui_desp d;
		int total = eq_alto_total();

		d.x = E.lx + E.lan;
		d.y = E.ly;
		d.an = ui_esc(14);
		d.al = E.lal;
		d.total = total;
		d.visto = E.lal;
		d.pos = p->desp;
		if (total > E.lal) {
			ui_desp_pinta(l, &d, 0);
			zona(d.x, d.y, d.an, d.al, EN_DESP, 0);
		}
	}
}

/* ---- la vista previa ---- */
static void pinta_previa(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int x = E.an - E.w_prev, y = E.h_pest + E.h_barra + E.h_aviso, an = E.w_prev, h = E.al - y - E.h_est, U = lz_ui_alto();
	int g[4];
	entrada *e;
	char t[300], r[300];

	if (!an)
		return;
	lz_rect(l, x, y, an, h, UI_FONDO);
	lz_raya_v(l, x, y, h, UI_RAYA);
	zona(x, y, an, h, EN_PREVIA, 0);
	pz_recorta_zona(l, x, y, an, h, g);
	x += ui_esc(16);
	an -= ui_esc(32);
	y += ui_esc(16);
	if (p->foco < 0 || p->foco >= p->n_vis || p->lugar == L_EQUIPO) {
		lz_ui(l, x, y + lz_ui_base(), "Elija algo para verlo aquí.", UI_TINTA_GRIS);
		pz_recorte_vuelve(l, g);
		return;
	}
	e = &p->l.e[p->vis[p->foco]];
	if (E.previa_px) {
		int w = E.previa_an, hh = E.previa_al, dw = an, dh = hh * an / (w ? w : 1);

		if (dh > an) {
			dh = an;
			dw = w * an / (hh ? hh : 1);
		}
		lz_rect(l, x + (an - dw) / 2 - 1, y - 1, dw + 2, dh + 2, UI_RAYA_FUERTE);
		lz_imagen(l, E.previa_px, w, hh, x + (an - dw) / 2, y, dw, dh, 1);
		y += dh + ui_esc(14);
	} else {
		char ext[8];
		int ic = ui_esc(96);

		extension(e->nombre, ext);
		pi_icono(l, e->carpeta ? PI_CARPETA : op_icono_clase(e->clase), x + (an - ic) / 2, y, ic, 0, e->carpeta ? NULL : ext);
		y += ic + ui_esc(14);
	}
	pz_recorta(e->nombre, r, sizeof r, an, 1);
	lz_ui_negrita(l, x, y + lz_ui_base(), r, UI_TINTA);
	y += U + ui_esc(6);
	lz_ui(l, x, y + lz_ui_base(), op_clase_nombre(e->clase, e->nombre), UI_TINTA_GRIS);
	y += U + ui_esc(4);
	if (!e->carpeta) {
		pz_tamano(e->tam, t, sizeof t);
		lz_ui(l, x, y + lz_ui_base(), t, UI_TINTA);
		y += U + ui_esc(4);
	}
	if (E.previa_px) {
		fmt(t, sizeof t, "%d \xc3\x97 %d puntos", E.previa_an, E.previa_al);
		lz_ui(l, x, y + lz_ui_base(), t, UI_TINTA);
		y += U + ui_esc(4);
	}
	pz_fecha(e->mtime, t, sizeof t);
	fmt(r, sizeof r, "Modificado: %s", t);
	lz_ui(l, x, y + lz_ui_base(), r, UI_TINTA_GRIS);
	y += U + ui_esc(12);
	if (E.previa_txt) {
		const char *s = E.previa_txt;
		int falsas, cara = letra_cara(FAM_MONO, 0, 0, &falsas), tam = (U * 4) * 3 / 4, renglon = U * 3 / 4 + 2;

		lz_rect(l, x - ui_esc(6), y - ui_esc(6), an + ui_esc(12), h, UI_BLANCO);
		lz_marco(l, x - ui_esc(6), y - ui_esc(6), an + ui_esc(12), h, UI_RAYA);
		while (*s && y < E.al - E.h_est) {
			const char *z = strchr(s, '\n');
			char lin[400];
			u32 n = z ? (u32)(z - s) : largo(s);

			if (n > sizeof lin - 1)
				n = sizeof lin - 1;
			memcpy(lin, s, n);
			lin[n] = 0;
			{
				char *q;

				for (q = lin; *q; q++)
					if (*q == '\t' || *q == '\r')
						*q = ' ';
			}
			y += renglon;
			lz_texto(l, cara, tam, falsas, x, y, lin, UI_TINTA);
			s = z ? z + 1 : s + n;
		}
	}
	pz_recorte_vuelve(l, g);
}

/* ---- la barra de estado: lo elegido, los trabajos, lo libre ---- */
static void pinta_estado(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int y = E.al - E.h_est, h = E.h_est, U = lz_ui_alto(), i, n = 0, ocultos = 0, base = y + (h - U) / 2 + lz_ui_base();
	u64 tam = 0;
	char t[400], a[64];

	lz_rect(l, 0, y, E.an, h, UI_FONDO);
	lz_raya_h(l, 0, y, E.an, UI_RAYA);
	for (i = 0; i < p->l.n; i++)
		if (p->l.e[i].oculto)
			ocultos++;
	for (i = 0; i < p->n_vis; i++)
		if (p->l.e[p->vis[i]].elegido) {
			n++;
			tam += p->l.e[p->vis[i]].tam;
		}
	if (p->lugar == L_BUSCAR && p->bu)
		fmt(t, sizeof t, "%d hallados%s (%u carpetas miradas)", p->n_vis, p->bu->acabado ? "" : ", buscando\xe2\x80\xa6", p->bu->carpetas);
	else if (p->lugar == L_EQUIPO)
		fmt(t, sizeof t, "%d discos y memorias", p->n_vis);
	else
		fmt(t, sizeof t, "%d %s", p->n_vis, p->n_vis == 1 ? "elemento" : "elementos");
	if (n && p->lugar == L_EQUIPO)
		fmt(t + largo(t), sizeof t - largo(t), " \xc2\xb7 %d %s", n, n == 1 ? "elegido" : "elegidos");
	else if (n) {
		pz_tamano(tam, a, sizeof a);
		fmt(t + largo(t), sizeof t - largo(t), " \xc2\xb7 %d %s (%s)", n, n == 1 ? "elegido" : "elegidos", a);
	}
	lz_ui(l, ui_esc(12), base, t, UI_TINTA);
	/* lo libre del volumen */
	if (p->lugar == L_CARPETA) {
		int v = vo_de(E.vol, E.nvol, p->ruta);

		if (v >= 0 && E.vol[v].total) {
			pz_tamano(E.vol[v].libre, a, sizeof a);
			fmt(t, sizeof t, "Libre: %s%s", a, E.vol[v].solo_leer ? " \xc2\xb7 solo leer" : "");
			lz_ui(l, E.an - ui_esc(12) - lz_ui_ancho(t), base, t, UI_TINTA_GRIS);
		}
	}
	/* el primer trabajo que no ha acabado */
	for (i = 0; i < E.ntr; i++) {
		trabajo *tr = E.tr[i];
		int x = E.an / 2 - ui_esc(140), bw = ui_esc(160), mil, quedan = 0, k;
		char act[256], b1[64], b2[64];

		if (tr_acabado(tr))
			continue;
		pthread_mutex_lock(&tr->m);
		copia(act, tr->actual, sizeof act);
		pthread_mutex_unlock(&tr->m);
		mil = tr->total ? (int)(tr->hecho * 1000 / tr->total) : tr->arch_total ? (int)((u64)tr->arch_hechos * 1000 / tr->arch_total) : 0;
		for (k = i + 1; k < E.ntr; k++)
			if (!tr_acabado(E.tr[k]))
				quedan++;
		if (tr->fase == TF_CONTANDO)
			fmt(t, sizeof t, "%s: contando\xe2\x80\xa6", tr_nombre(tr));
		else {
			u32 pasado = (so_tics() - E.tr_t0[i]) * 1000 / so_hz();

			pz_tamano(tr->hecho, b1, sizeof b1);
			pz_tamano(tr->total, b2, sizeof b2);
			if (tr->total)
				fmt(t, sizeof t, "%s %d %% \xc2\xb7 %s de %s", tr_nombre(tr), mil / 10, b1, b2);
			else
				fmt(t, sizeof t, "%s %u de %u", tr_nombre(tr), tr->arch_hechos, tr->arch_total);
			if (pasado > 1500 && tr->hecho && tr->total > tr->hecho) {
				u64 seg = (u64)pasado * (tr->total - tr->hecho) / tr->hecho / 1000;

				if (seg < 60)
					fmt(t + largo(t), sizeof t - largo(t), " \xc2\xb7 quedan %u s", (u32)seg + 1);
				else
					fmt(t + largo(t), sizeof t - largo(t), " \xc2\xb7 quedan %u min", (u32)(seg / 60) + 1);
			}
		}
		if (quedan)
			fmt(t + largo(t), sizeof t - largo(t), " (y %d más)", quedan);
		lz_rect(l, x - ui_esc(8), y + 1, E.an - x - ui_esc(220) + ui_esc(8), h - 1, UI_FONDO);
		pz_progreso(l, x, y + (h - ui_esc(10)) / 2, bw, ui_esc(10), mil);
		lz_ui(l, x + bw + ui_esc(10), base, t, UI_TINTA);
		{
			int cer = h - ui_esc(8), bx = x + bw + ui_esc(10) + lz_ui_ancho(t) + ui_esc(8);

			pz_boton_icono(l, bx, y + ui_esc(4), cer, PI_CERRAR, E.encima.que == EN_TRABAJO_CANCELAR, 0, 0);
			zona(bx, y + ui_esc(4), cer, cer, EN_TRABAJO_CANCELAR, i);
		}
		break;
	}
}

/* lo que se arrastra, junto al ratón: un icono y cuántos, y si se copia o se mueve (escrito) */
static void pinta_arrastre(void)
{
	lienzo *l = &E.L;
	pestana *p = PA;
	int i, n = 0, primero = -1, U = lz_ui_alto(), x = E.raton_x + ui_esc(14), y = E.raton_y + ui_esc(14), an, h = U + ui_esc(12);
	char t[300], r[300];
	extern int eq_soltar_copia(void);

	if (E.arrastra != 1)
		return;
	for (i = 0; i < p->n_vis; i++)
		if (p->l.e[p->vis[i]].elegido) {
			if (primero < 0)
				primero = i;
			n++;
		}
	if (!n)
		return;
	if (n == 1)
		pz_recorta(p->l.e[p->vis[primero]].nombre, r, sizeof r, ui_esc(200), 0);
	else
		fmt(r, sizeof r, "%d elementos", n);
	if (E.soltar.que != EN_NADA && E.soltar.que != EN_VACIO)
		fmt(t, sizeof t, "%s \xe2\x80\x94 %s", r, eq_soltar_copia() ? "copiar aquí (+)" : "mover aquí (\xe2\x86\x92)");
	else
		copia(t, r, sizeof t);
	an = U + ui_esc(24) + lz_ui_ancho(t);
	lz_rect_a(l, x + 3, y + 3, an, h, 0x000000, 40);
	lz_redondeado(l, x, y, an, h, ui_esc(6), UI_FONDO2);
	lz_marco_redondeado(l, x, y, an, h, ui_esc(6), UI_ACENTO);
	icono_entrada(l, &p->l.e[p->vis[primero]], x + ui_esc(6), y + ui_esc(6), U, 0);
	lz_ui(l, x + U + ui_esc(14), y + ui_esc(6) + lz_ui_base(), t, UI_TINTA);
}

void eq_pinta(void)
{
	nz = 0;
	eq_mide();
	lz_rect(&E.L, 0, 0, E.an, E.al, UI_FONDO);
	pinta_pestanas();
	pinta_barra();
	pinta_aviso();
	pinta_lateral();
	pinta_lista();
	pinta_previa();
	pinta_estado();
	pinta_arrastre();
	if (E.cuadro)
		ui_cuadro_pinta(&E.L, E.cuadro);
	so_mapa(E.v, 0, 0, E.an, E.al, E.L.p, E.L.paso);
	E.sucio = 0;
	if (E.dice_sitios)
		eq_dice_sitios();
}

/* (para las pruebas) dónde están las cosas, por la salida */
void eq_dice_sitios(void)
{
	static char antes[4000];
	char t[4000];
	int i;

	t[0] = 0;
	for (i = 0; i < nz; i++) {
		const char *q = NULL;
		char n[300];

		switch (Z[i].que) {
		case EN_LATERAL:
			q = Z[i].cual >= 100 ? E.vol[Z[i].cual - 100].nombre : eq_nombre_sitio(Z[i].cual);
			break;
		case EN_LATERAL_EXPULSAR:
			fmt(n, sizeof n, "expulsar %s", E.vol[Z[i].cual].nombre);
			q = n;
			break;
		case EN_BOTON: {
			static const char *b[B_N] = { "atrás", "adelante", "subir", "refrescar", "iconos", "lista", "detalles", "previa", "menú" };

			q = b[Z[i].cual];
			break;
		}
		case EN_BUSCA:
			q = "buscar";
			break;
		case EN_PESTANA_NUEVA:
			q = "pestaña nueva";
			break;
		}
		if (q && largo(t) < sizeof t - 200)
			fmt(t + largo(t), sizeof t - largo(t), "%s%s=%d,%d", t[0] ? "; " : "", q, Z[i].x + Z[i].an / 2, Z[i].y + Z[i].al / 2);
	}
	if (strcmp(t, antes)) {
		copia(antes, t, sizeof antes);
		dice("equipo: sitios: %s", t);
	}
}
