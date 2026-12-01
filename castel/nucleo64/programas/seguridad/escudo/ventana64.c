/* ventana64.c - ESCUDO --ventana: la ventana del Escudo de Hispa-64, con la
 * capa «so» de la oficina (como REDWIFI) y el estilo de hoy (claro u
 * oscuro: los colores de la Oficina 64, tema64.h).
 *
 *   - arriba, cómo está: el escudo con su signo (✓, ! o i) y su palabra
 *     («Protegido», «Atención», «Sin protección»), las firmas y si el
 *     Escudo al momento está en marcha;
 *   - cuatro pestañas (la activa, subrayada y en negrita): Revisar,
 *     Cuarentena, Registro y Opciones;
 *   - Revisar: la casa, las Descargas, cada memoria USB o una ruta escrita;
 *     la barra (con «n de m» y el tanto por ciento escritos) y «Cancelar»;
 *     lo encontrado, con [!];
 *   - Cuarentena: lo que hay, «Devolver a su sitio» y «Borrar para siempre»
 *     (este, pulsado dos veces);
 *   - Registro: lo último que ha hecho;
 *   - Opciones: las casillas y «Actualizar las firmas ahora».
 * Teclas: Tab y Mayús+Tab cambian de pestaña, ↑ ↓ eligen, Intro revisa la
 * ruta escrita (con ñ, @, \ del teclado español), F5 revisa la casa, Supr
 * borra de la cuarentena (dos veces), Esc cierra. A+ y A− (Ctrl++ y Ctrl+−)
 * cambian la letra.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#define _GNU_SOURCE
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "logica64.h"
#include "tema64.h"

static lienzo L;
static int v, sucio = 1, pestana, tam = 14;
static char aviso_[400];
static int aviso_nivel;		/* 0 bien, 1 aviso, 2 mal, 3 nada */
static char ruta_[RUTA];
static int n_ruta;
static int sel_cua = -1, arriba_cua, confirmar_borrar = -1;
static int revisando;
static u32 ultimo_pinta;
static char memorias[8][64];
static int n_memorias;
static char registro_[16384];

#define E(x) ((x) * tam / 14)

struct boton { int x, y, an, al; const char *t; int activo; };
enum { B_CASA, B_DESCARGAS, B_RUTA, B_CANCELAR, B_DEVOLVER, B_BORRAR, B_ACTUALIZAR,
       B_MEM0, B_MEM7 = B_MEM0 + 7, B_P0, B_P3 = B_P0 + 3, C_MOMENTO, C_EJECUTAR, C_ZIP, C_SOLAS, B_AMAS, B_AMENOS, B_N };
static struct boton bt[B_N];

static const char *const PESTANAS[4] = { "Revisar", "Cuarentena", "Registro", "Opciones" };

static void avisa_v(int nivel, const char *t)
{
	copia(aviso_, t, sizeof aviso_);
	aviso_nivel = nivel;
	dice("ESCUDO: %s", t);
	sucio = 1;
}

/* ---- los dibujos (de una tinta) ---- */
/* el escudo: su silueta y dentro el signo (0 ✓, 1 !, 2 ×) */
static void escudo_icono(int x, int y, int t, int signo, u32 c, u32 dentro)
{
	int xy[] = { (x) * 16, (y) * 16, (x + t) * 16, (y) * 16, (x + t) * 16, (y + t * 55 / 100) * 16,
		     (x + t / 2) * 16, (y + t + t / 6) * 16, (x) * 16, (y + t * 55 / 100) * 16 };
	int g = t / 9 > 2 ? t / 9 : 2;
	lz_poligono(&L, xy, 5, c);
	if (signo == 0) {
		lz_linea(&L, (x + t * 25 / 100) * 16, (y + t * 52 / 100) * 16, (x + t * 44 / 100) * 16, (y + t * 72 / 100) * 16, g * 16, dentro);
		lz_linea(&L, (x + t * 44 / 100) * 16, (y + t * 72 / 100) * 16, (x + t * 76 / 100) * 16, (y + t * 30 / 100) * 16, g * 16, dentro);
	} else if (signo == 1) {
		lz_rect(&L, x + t / 2 - g / 2, y + t * 18 / 100, g, t * 45 / 100, dentro);
		lz_rect(&L, x + t / 2 - g / 2, y + t * 72 / 100, g, g, dentro);
	} else {
		lz_linea(&L, (x + t * 28 / 100) * 16, (y + t * 28 / 100) * 16, (x + t * 72 / 100) * 16, (y + t * 72 / 100) * 16, g * 16, dentro);
		lz_linea(&L, (x + t * 72 / 100) * 16, (y + t * 28 / 100) * 16, (x + t * 28 / 100) * 16, (y + t * 72 / 100) * 16, g * 16, dentro);
	}
}

static int dentro_b(const struct boton *b, int x, int y)
{
	return b->activo && x >= b->x && x < b->x + b->an && y >= b->y && y < b->y + b->al;
}

static void boton(int k, int x, int y, const char *t, int activo, int principal)
{
	struct boton *b = &bt[k];
	b->x = x, b->y = y, b->an = (principal && activo ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t)) + E(28), b->al = E(30), b->t = t, b->activo = activo;
	if (principal && activo) {
		lz_redondeado(&L, x, y, b->an, b->al, E(5), T->acento);
		lz_ui_negrita(&L, x + E(14), y + E(20), t, T->sobre_acento);
	} else {
		lz_redondeado(&L, x, y, b->an, b->al, E(5), T->fondo2);
		lz_marco_redondeado(&L, x, y, b->an, b->al, E(5), activo ? T->raya_fuerte : T->raya);
		lz_ui(&L, x + E(14), y + E(20), t, activo ? T->tinta : T->tinta_gris);
	}
}

static void casilla(int k, int x, int y, const char *t, int marcada, int activo)
{
	struct boton *b = &bt[k];
	int c = E(16);
	b->x = x, b->y = y, b->an = c + E(8) + lz_ui_ancho(t), b->al = E(24), b->t = t, b->activo = activo;
	lz_rect(&L, x, y + E(4), c, c, T->campo);
	lz_marco_grueso(&L, x, y + E(4), c, c, marcada ? 2 : 1, activo ? T->raya_fuerte : T->raya);
	if (marcada) {	/* la marca: una ✓ (no un color) */
		lz_linea(&L, (x + c / 5) * 16, (y + E(4) + c / 2) * 16, (x + c * 2 / 5) * 16, (y + E(4) + c * 4 / 5) * 16, E(2) * 16 + 8, T->acento);
		lz_linea(&L, (x + c * 2 / 5) * 16, (y + E(4) + c * 4 / 5) * 16, (x + c * 4 / 5) * 16, (y + E(4) + c / 5) * 16, E(2) * 16 + 8, T->acento);
	}
	lz_ui(&L, x + c + E(8), y + E(18), t, activo ? T->tinta : T->tinta_gris);
}

/* una línea con signo: [OK] [!] [i] (la palabra va siempre) */
static int linea_signo(int x, int y, int nivel, const char *t)
{
	static const char *const sig[4] = { "[OK]", "[i]", "[!]", "" };
	u32 c = nivel == 0 ? T->bien : nivel == 1 ? T->ojo : nivel == 2 ? T->mal : T->tinta;
	int w = 0;
	if (nivel < 3) {
		lz_ui_negrita(&L, x, y, sig[nivel], c);
		w = lz_ui_ancho_negrita("[OK]") + E(8);
	}
	lz_ui(&L, x + w, y, t, T->tinta);
	return w;
}

static void busca_memorias(void)
{
	const char *raiz = getenv("ESCUDO_MONTAJES") && *getenv("ESCUDO_MONTAJES") ? getenv("ESCUDO_MONTAJES") : "/";
	DIR *d = opendir(raiz);
	struct dirent *e;
	n_memorias = 0;
	while (d && (e = readdir(d)) && n_memorias < 8)
		if (!strncmp(e->d_name, "usb", 3) && e->d_name[3] >= '0' && e->d_name[3] <= '9' && !strchr(e->d_name, '.'))
			snprintf(memorias[n_memorias++], 64, "%s%s%s", raiz, raiz[largo(raiz) - 1] == '/' ? "" : "/", e->d_name);
	if (d)
		closedir(d);
}

/* ---- pintar ---- */
static void pinta_cabeza(void)
{
	char t[400], v2[200];
	int nivel, hay_nucleo = access("/dev/escudo", F_OK) == 0, y = E(12), x;
	const char *palabra;
	u32 c;
	texto_estado(t, sizeof t, &nivel);
	if (!op.al_momento && nivel == 0)
		nivel = 1;
	palabra = nivel == 0 ? "Protegido" : nivel == 1 ? "Atención" : "Sin protección";
	c = nivel == 0 ? T->bien : nivel == 1 ? T->ojo : T->mal;
	lz_rect(&L, 0, 0, L.an, E(92), T->fondo2);
	lz_raya_h(&L, 0, E(92), L.an, T->raya);
	escudo_icono(E(18), y + E(4), E(54), nivel == 0 ? 0 : nivel == 1 ? 1 : 2, c, T->fondo2);
	x = E(90);
	lz_ui_tamano(tam + 6);
	lz_ui_negrita(&L, x, y + E(26), palabra, T->tinta);
	lz_ui_tamano(tam);
	lz_ui(&L, x, y + E(50), t, T->tinta);
	snprintf(v2, sizeof v2, "Al momento: %s%s", op.al_momento ? "en marcha" : "apagado",
	    op.al_momento ? (hay_nucleo ? " (lo que se descarga y lo que se ejecuta)" : " (las Descargas y las memorias USB)") : "");
	lz_ui(&L, x, y + E(72), v2, T->tinta_gris);
	/* A− A+ a la derecha */
	{
		int wa = lz_ui_ancho("A+") + E(28), wm = lz_ui_ancho("A−") + E(28);
		boton(B_AMAS, L.an - E(14) - wa, E(12), "A+", 1, 0);
		boton(B_AMENOS, L.an - E(14) - wa - E(8) - wm, E(12), "A−", 1, 0);
	}
}

static void pinta_pestanas(int y)
{
	int k, x = E(14);
	for (k = 0; k < 4; k++) {
		struct boton *b = &bt[B_P0 + k];
		int w = (k == pestana ? lz_ui_ancho_negrita(PESTANAS[k]) : lz_ui_ancho(PESTANAS[k])) + E(28);
		b->x = x, b->y = y, b->an = w, b->al = E(34), b->t = PESTANAS[k], b->activo = 1;
		if (k == pestana) {
			lz_ui_negrita(&L, x + E(14), y + E(22), PESTANAS[k], T->tinta);
			lz_rect(&L, x + E(6), y + E(30), w - E(12), E(3) > 3 ? E(3) : 3, T->acento);	/* la raya */
		} else
			lz_ui(&L, x + E(14), y + E(22), PESTANAS[k], T->tinta_gris);
		x += w + E(4);
	}
	lz_raya_h(&L, 0, y + E(34), L.an, T->raya);
}

static void pinta_revisar(int y)
{
	char t[RUTA + 64];
	int x = E(14), k, alto = lz_ui_alto() + E(6), fondo;
	boton(B_CASA, x, y, "Revisar mi casa", !revisando, 1);
	boton(B_DESCARGAS, bt[B_CASA].x + bt[B_CASA].an + E(10), y, "Revisar las Descargas", !revisando, 0);
	y += E(42);
	busca_memorias();
	if (n_memorias) {
		static char rot[8][96];
		int xx = x;
		for (k = 0; k < n_memorias; k++) {
			snprintf(rot[k], sizeof rot[k], "Revisar la memoria %s", sin_carpeta(memorias[k]));
			boton(B_MEM0 + k, xx, y, rot[k], !revisando, 0);
			xx += bt[B_MEM0 + k].an + E(10);
		}
		y += E(42);
	} else {
		for (k = 0; k < 8; k++)
			bt[B_MEM0 + k].activo = 0;
		lz_ui(&L, x, y + E(18), "No hay ninguna memoria USB puesta.", T->tinta_gris);
		y += E(30);
	}
	/* la ruta */
	lz_ui(&L, x, y + E(20), "Ruta:", T->tinta);
	{
		int cx = x + lz_ui_ancho("Ruta:") + E(10), cw = L.an - cx - E(140);
		lz_rect(&L, cx, y, cw, E(30), T->campo);
		lz_marco_grueso(&L, cx, y, cw, E(30), 2, T->acento);	/* (el foco: el borde grueso) */
		lz_ui(&L, cx + E(8), y + E(20), ruta_, T->tinta);
		lz_rect(&L, cx + E(8) + lz_ui_ancho(ruta_) + 1, y + E(6), 2, E(18), T->tinta);
		boton(B_RUTA, cx + cw + E(10), y, "Revisar", !revisando && n_ruta > 0, 0);
	}
	y += E(46);
	/* la barra */
	if (revisando || rev.acabada) {
		u64 tot = rev.octetos_total ? rev.octetos_total : 1;
		int pc = rev.contando ? 0 : (int)(rev.octetos * 100 / tot), bw = L.an - E(28) - (revisando ? E(130) : 0);
		if (pc > 100)
			pc = 100;
		if (rev.acabada && !rev.cortada)
			pc = 100;
		lz_rect(&L, x, y, bw, E(22), T->campo);
		lz_marco(&L, x, y, bw, E(22), T->raya_fuerte);
		lz_rect(&L, x + 2, y + 2, (bw - 4) * pc / 100, E(22) - 4, T->acento);
		if (revisando)
			boton(B_CANCELAR, x + bw + E(10), y - E(4), "Cancelar", 1, 0);
		else
			bt[B_CANCELAR].activo = 0;
		y += E(40);
		if (rev.contando)
			snprintf(t, sizeof t, "Contando lo que hay que revisar: %u archivos...", rev.contados);
		else if (revisando)
			snprintf(t, sizeof t, "%u de %u archivos (%d %%): %s", rev.revisados, rev.contados, pc, rev.actual);
		else
			snprintf(t, sizeof t, "%s: %u archivos revisados en %u s; %u encontrados%s", rev.raiz, rev.revisados, rev.ms / 1000,
			    rev.n_hallados, rev.cortada ? " (cancelado)" : "");
		{
			lienzo b = L;
			b.rx1 = L.an - E(14);
			lz_ui(&b, x, y, t, T->tinta);
		}
		y += alto + E(6);
	} else
		bt[B_CANCELAR].activo = 0;
	/* lo encontrado */
	fondo = L.al - E(40);
	for (k = 0; k < (int)rev.n_hallados && y + alto < fondo; k++) {
		hallado *h = &rev.h[k];
		lienzo b = L;
		b.rx1 = L.an - E(14);
		snprintf(t, sizeof t, "%s%s%s: %s%s", h->ruta, h->dentro[0] ? " > " : "", h->dentro,
		    h->aviso ? "AUTORUN.INF (no es un virus; en un Windows viejo lanzaría un programa)" : h->nombre,
		    h->hecho == 1 ? " · en cuarentena" : "");
		{
			lienzo g = L;
			L = b;
			linea_signo(x, y + E(4), h->aviso ? 1 : 2, t);
			L = g;
		}
		y += alto;
	}
}

static void pinta_cuarentena(int y)
{
	char t[RUTA + 200];
	int x = E(14), k, fila = lz_ui_alto() * 2 + E(10), filas, lista_y = y;
	filas = (L.al - E(110) - y) / fila;
	if (filas < 1)
		filas = 1;
	lz_rect(&L, x, y, L.an - 2 * x, filas * fila + E(4), T->campo);
	lz_marco(&L, x, y, L.an - 2 * x, filas * fila + E(4), T->raya_fuerte);
	if (!n_cua)
		linea_signo(x + E(12), y + E(28), 0, "La cuarentena está vacía.");
	if (sel_cua >= (int)n_cua)
		sel_cua = (int)n_cua - 1;
	for (k = 0; k < filas && arriba_cua + k < (int)n_cua; k++) {
		en_cuarentena *c = &cua[arriba_cua + k];
		int yy = lista_y + E(2) + k * fila, es = arriba_cua + k == sel_cua;
		lienzo b = L;
		b.rx1 = L.an - x - E(4);
		if (es) {	/* la elegida: fondo y borde grueso, y «▶» delante */
			lz_rect(&L, x + 2, yy, L.an - 2 * x - 4, fila, T->pulsado);
			lz_marco_grueso(&L, x + 2, yy, L.an - 2 * x - 4, fila, 2, T->acento);
			lz_ui_negrita(&b, x + E(8), yy + lz_ui_alto(), "▶", T->tinta);
		}
		snprintf(t, sizeof t, "%u. %s", arriba_cua + k + 1, c->ruta);
		lz_ui_negrita(&b, x + E(28), yy + lz_ui_alto(), t, T->tinta);
		snprintf(t, sizeof t, "%s · %s · %llu octetos", c->nombre, c->cuando, (unsigned long long)c->tam);
		lz_ui(&b, x + E(28), yy + lz_ui_alto() * 2 + E(2), t, T->tinta_gris);
	}
	y = lista_y + filas * fila + E(16);
	boton(B_DEVOLVER, x, y, "Devolver a su sitio", sel_cua >= 0, 0);
	boton(B_BORRAR, bt[B_DEVOLVER].x + bt[B_DEVOLVER].an + E(10), y,
	      confirmar_borrar == sel_cua && sel_cua >= 0 ? "Pulse otra vez para borrar" : "Borrar para siempre", sel_cua >= 0, 0);
}

static void pinta_registro(int y)
{
	int x = E(14), alto = lz_ui_alto() + E(4), n = 0, k;
	char *l[400], *p;
	lienzo b = L;
	static char copia_[sizeof registro_];
	copia(copia_, registro_, sizeof copia_);
	for (p = copia_; *p && n < 400; ) {
		l[n++] = p;
		p = strchr(p, '\n');
		if (!p)
			break;
		*p++ = 0;
	}
	b.rx1 = L.an - x;
	if (!n || !l[0][0])
		lz_ui(&b, x, y + alto, "(Aún no hay nada en el registro.)", T->tinta_gris);
	k = n - (L.al - E(50) - y) / alto;
	if (k < 0)
		k = 0;
	for (; k < n; k++, y += alto)
		if (l[k][0])
			lz_ui(&b, x, y + alto, l[k], strstr(l[k], "encontrado") || strstr(l[k], "cuarentena") ? T->tinta : T->tinta_gris);
}

static void pinta_opciones(int y)
{
	int x = E(14), puede = access(dir_estado, W_OK) == 0;
	char t[300];
	casilla(C_MOMENTO, x, y, "Revisar al momento lo que se descarga o se copia", op.al_momento, puede);
	casilla(C_EJECUTAR, x, y + E(32), "Revisar los programas antes de que se ejecuten (y pararlos si llevan algo)", op.antes_ejecutar, puede);
	casilla(C_ZIP, x, y + E(64), "Mirar dentro de los ZIP", op.zip, puede);
	casilla(C_SOLAS, x, y + E(96), "Traer las firmas solas, una vez al día", op.actualizar_solo, puede);
	y += E(140);
	boton(B_ACTUALIZAR, x, y, "Actualizar las firmas ahora", puede, 1);
	y += E(52);
	if (versiones_firmas(t, sizeof t)) {
		char u[360];
		snprintf(u, sizeof u, "Paquetes de firmas: %s", t);
		lz_ui(&L, x, y, u, T->tinta_gris);
		y += lz_ui_alto() + E(6);
	}
	snprintf(t, sizeof t, "Las firmas, en %s", dir_firmas);
	lz_ui(&L, x, y, t, T->tinta_gris);
	if (!puede)
		linea_signo(x, y + lz_ui_alto() + E(10), 1, "Las opciones las cambia un administrador: ADMIN ESCUDO --ventana");
}

static void pinta(void)
{
	int y;
	lz_ui_tamano(tam);
	lz_sin_recorte(&L);
	lz_rect(&L, 0, 0, L.an, L.al, T->fondo);
	pinta_cabeza();
	pinta_pestanas(E(100));
	y = E(148);
	switch (pestana) {
	case 0: pinta_revisar(y); break;
	case 1: pinta_cuarentena(y); break;
	case 2: pinta_registro(y); break;
	default: pinta_opciones(y); break;
	}
	/* abajo: lo último que ha pasado, con su signo */
	lz_rect(&L, 0, L.al - E(34), L.an, E(34), T->fondo2);
	lz_raya_h(&L, 0, L.al - E(34), L.an, T->raya);
	if (aviso_[0]) {
		lienzo g = L, b = L;
		b.rx1 = L.an - E(14);
		L = b;
		linea_signo(E(14), L.al - E(12), aviso_nivel, aviso_);
		L = g;
	}
	so_mapa(v, 0, 0, L.an, L.al, L.p, L.paso);
	sucio = 0;
	ultimo_pinta = so_tics();
}

/* ---- revisar con la ventana viva ----
 * (lo que llega mientras y no es «Cancelar», Esc o cerrar se guarda y se
 * atiende después: no se pierde ninguna tecla) */
static so_suceso guardados[64];
static int n_guardados, i_guardados;

static void durante(void)
{
	so_suceso s;
	if ((u32)(so_tics() - ultimo_pinta) < so_hz() / 8)
		return;
	while (n_guardados < 64 && so_lee_suceso(v, &s, 0)) {
		if (s.clase == SO_BAJA && dentro_b(&bt[B_CANCELAR], s.x, s.y))
			cortar = 1;
		else if (s.clase == SO_TECLA && s.tecla == SO_ESC)
			cortar = 1;
		else if (s.clase == SO_CERRAR || s.clase == SO_SALE) {
			cortar = 1;
			guardados[n_guardados++] = s;
		} else
			guardados[n_guardados++] = s;
	}
	pinta();
}

static int siguiente(so_suceso *s, int espera)
{
	if (i_guardados < n_guardados) {
		*s = guardados[i_guardados++];
		if (i_guardados == n_guardados)
			i_guardados = n_guardados = 0;
		return 1;
	}
	return so_lee_suceso(v, s, espera);
}

static void revisa_v(const char *ruta, const char *nombre)
{
	int k, virus = 0;
	char t[RUTA + 100];
	revisando = 1;
	pestana = 0;
	poner_en_cuarentena = 1;
	callado = 1;
	al_avanzar = durante;
	revisa_empieza(nombre);
	pinta();
	revisa(ruta);
	revisa_acaba();
	revisando = 0;
	al_avanzar = 0;
	for (k = 0; k < (int)rev.n_hallados; k++)
		virus += !rev.h[k].aviso;
	if (rev.cortada)
		snprintf(t, sizeof t, "Revisión cancelada: %u archivos revisados, %d encontrados.", rev.revisados, virus);
	else if (virus)
		snprintf(t, sizeof t, "Encontrados %d (en cuarentena: se pueden devolver desde la pestaña Cuarentena).", virus);
	else
		snprintf(t, sizeof t, "%s: limpio (%u archivos).", nombre, rev.revisados);
	avisa_v(rev.cortada ? 1 : virus ? 2 : 0, t);
	lee_cuarentena();
}

static void casa_propia(char *d)
{
	const char *h = getenv("HOME");
	copia(d, h && *h ? h : casas, RUTA);
}

static void actualizar(void)
{
	char d[400];
	int r;
	avisa_v(3, "Trayendo las firmas de actualiza.hispados.es... (la primera vez, unos 47 MB)");
	pinta();
	r = actualiza_firmas(0, d, sizeof d);
	op.ultima_act = fecha_hoy();
	guarda_opciones();
	if (r >= 0) {
		suelta_firmas();
		escudo_prepara();
		carga_firmas();
	}
	avisa_v(r < 0 ? 2 : 0, d);
}

static void opcion(int *o)
{
	*o = !*o;
	if (guarda_opciones())
		avisa_v(2, "No se pueden guardar las opciones (las cambia un administrador)");
	else
		avisa_v(0, "Guardado. El Escudo al momento lo tiene en cuenta enseguida.");
	lee_opciones();
}

static void devolver(void)
{
	char donde[RUTA], t[RUTA + 100];
	if (sel_cua < 0 || sel_cua >= (int)n_cua)
		return;
	if (restaura((u32)sel_cua, donde)) {
		avisa_v(2, "No se ha podido devolver.");
	} else {
		snprintf(t, sizeof t, "Devuelto a %s (queda permitido).", donde);
		avisa_v(0, t);
	}
	lee_cuarentena();
	confirmar_borrar = -1;
}

static void borrar(void)
{
	if (sel_cua < 0 || sel_cua >= (int)n_cua)
		return;
	if (confirmar_borrar != sel_cua) {
		confirmar_borrar = sel_cua;
		avisa_v(1, "¿Borrarlo para siempre? Pulse otra vez «Borrar» (o Supr) para confirmarlo.");
		return;
	}
	if (borra_de_cuarentena((u32)sel_cua))
		avisa_v(2, "No se ha podido borrar.");
	else
		avisa_v(0, "Borrado para siempre.");
	confirmar_borrar = -1;
	lee_cuarentena();
}

static void a_pestana(int p)
{
	pestana = (p + 4) % 4;
	if (pestana == 1)
		lee_cuarentena();
	if (pestana == 2)
		lee_registro(registro_, sizeof registro_);
	sucio = 1;
}

static void mete_letra(u32 c)
{
	char u[5];
	int n = utf8_pon(c, u);
	if (n_ruta + n >= RUTA - 1)
		return;
	memcpy(ruta_ + n_ruta, u, (size_t)n);
	n_ruta += n;
	ruta_[n_ruta] = 0;
}

static void tecla(so_suceso *s)
{
	u32 t = s->tecla;
	if (t == SO_ESC) {
		v = -v;
		return;
	}
	if (t == SO_TAB) {
		a_pestana(pestana + ((s->mods & SO_CON_MAYUS) ? -1 : 1));
		return;
	}
	if (t == SO_T_MAYUS_TAB) {
		a_pestana(pestana - 1);
		return;
	}
	if ((s->mods & SO_CON_CONTROL) && (t == '+' || t == '=')) {
		tam = tam < 24 ? tam + 2 : 24;
	} else if ((s->mods & SO_CON_CONTROL) && t == '-') {
		tam = tam > 12 ? tam - 2 : 12;
	} else if (t == SO_T_F5) {
		char c[RUTA];
		casa_propia(c);
		revisa_v(c, "tu casa");
	} else if (pestana == 1 && t == SO_T_ARRIBA) {
		if (sel_cua > 0)
			sel_cua--;
		if (sel_cua < arriba_cua)
			arriba_cua = sel_cua;
	} else if (pestana == 1 && t == SO_T_ABAJO) {
		if (sel_cua + 1 < (int)n_cua)
			sel_cua++;
		if (sel_cua >= arriba_cua + 4)
			arriba_cua = sel_cua - 3;
	} else if (pestana == 1 && t == SO_T_SUPR) {
		borrar();
	} else if (pestana == 1 && t == SO_INTRO) {
		devolver();
	} else if (pestana == 0 && t == SO_RETROCESO) {
		while (n_ruta > 0 && (ruta_[n_ruta - 1] & 0xC0) == 0x80)
			n_ruta--;
		if (n_ruta > 0)
			n_ruta--;
		ruta_[n_ruta] = 0;
	} else if (pestana == 0 && t == SO_INTRO) {
		if (n_ruta)
			revisa_v(ruta_, ruta_);
	} else if (pestana == 0 && t >= 32 && t < SO_T_BASE && !(s->mods & SO_CON_CONTROL)) {
		mete_letra(t);
	} else
		return;
	sucio = 1;
}

static void clic(so_suceso *s)
{
	int x = s->x, y = s->y, k;
	char c[RUTA];
	for (k = 0; k < 4; k++)
		if (dentro_b(&bt[B_P0 + k], x, y)) {
			a_pestana(k);
			return;
		}
	if (dentro_b(&bt[B_AMAS], x, y))
		tam = tam < 24 ? tam + 2 : 24;
	else if (dentro_b(&bt[B_AMENOS], x, y))
		tam = tam > 12 ? tam - 2 : 12;
	else if (pestana == 0 && dentro_b(&bt[B_CASA], x, y)) {
		casa_propia(c);
		revisa_v(c, "tu casa");
	} else if (pestana == 0 && dentro_b(&bt[B_DESCARGAS], x, y)) {
		casa_propia(c);
		anade(c, "/Descargas", sizeof c);
		revisa_v(c, "las Descargas");
	} else if (pestana == 0 && dentro_b(&bt[B_RUTA], x, y)) {
		revisa_v(ruta_, ruta_);
	} else if (pestana == 0) {
		for (k = 0; k < n_memorias; k++)
			if (dentro_b(&bt[B_MEM0 + k], x, y)) {
				copia(c, memorias[k], sizeof c);
				revisa_v(c, sin_carpeta(memorias[k]));
			}
	} else if (pestana == 1) {
		int fila = lz_ui_alto() * 2 + E(10), y0 = E(148);
		if (dentro_b(&bt[B_DEVOLVER], x, y))
			devolver();
		else if (dentro_b(&bt[B_BORRAR], x, y))
			borrar();
		else if (y >= y0 && x > E(14) && x < L.an - E(14)) {
			k = arriba_cua + (y - y0) / fila;
			if (k < (int)n_cua) {
				if (k != sel_cua)
					confirmar_borrar = -1;
				sel_cua = k;
			}
		}
	} else if (pestana == 3) {
		if (dentro_b(&bt[C_MOMENTO], x, y))
			opcion(&op.al_momento);
		else if (dentro_b(&bt[C_EJECUTAR], x, y))
			opcion(&op.antes_ejecutar);
		else if (dentro_b(&bt[C_ZIP], x, y))
			opcion(&op.zip);
		else if (dentro_b(&bt[C_SOLAS], x, y))
			opcion(&op.actualizar_solo);
		else if (dentro_b(&bt[B_ACTUALIZAR], x, y))
			actualizar();
	}
	sucio = 1;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	int an, al;
	letras_inicia();
	tema64_elige();
	so_pantalla(&an, &al);
	tam = tema64_letra(an, al);
	escudo_prepara();
	lee_opciones();
	carga_firmas();
	lee_cuarentena();
	v = so_ventana("Escudo", E(760), E(560));
	if (!v)
		return 1;
	if (!lz_nuevo(&L, E(760), E(560)))
		return 1;
	if (getenv("ESCUDO_PESTANA"))
		a_pestana(atoi(getenv("ESCUDO_PESTANA")));
	if (args && args[0]) {
		char r[RUTA];
		copia(r, args, sizeof r);
		if (r[0] == '"') {
			memmove(r, r + 1, largo(r));
			if (largo(r) && r[largo(r) - 1] == '"')
				r[largo(r) - 1] = 0;
		}
		revisa_v(r, r);
	}
	while (v > 0) {
		if (sucio)
			pinta();
		if (!siguiente(&s, 1)) {
			so_duerme(so_hz() / 20 ? so_hz() / 20 : 1);
			continue;
		}
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA: clic(&s); break;
		case SO_RUEDA:
			if (pestana == 1) {
				arriba_cua -= s.pasos;
				if (arriba_cua > (int)n_cua - 1)
					arriba_cua = (int)n_cua - 1;
				if (arriba_cua < 0)
					arriba_cua = 0;
			}
			sucio = 1;
			break;
		case SO_TAMANO:
			if (s.x > 200 && s.y > 140) {
				lz_suelta(&L);
				lz_nuevo(&L, s.x, s.y);
			}
			sucio = 1;
			break;
		case SO_FOCO: sucio = 1; break;
		case SO_CERRAR:
		case SO_SALE: v = -v; break;
		}
	}
	so_cierra_ventana(-v);
	lz_suelta(&L);
	return 0;
}
