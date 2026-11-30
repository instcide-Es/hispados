/* ventana64.c - BLUETOOTH, la ventana del Bluetooth de Hispa-64
 * (docs/64/HISPA-64.md, sección 38), con el estilo de hoy de la oficina
 * (h64-oficina: tema.h claro y oscuro, la letra a la escala de la pantalla,
 * los iconos de una tinta) y la capa «so» de Hispa-64. Le pide todo al
 * servicio BTD por la llamada 626 (cliente64.h):
 *  - arriba, la runa, «Bluetooth» y el interruptor (con su palabra:
 *    «Encendido» o «Apagado»), el adaptador y cómo está;
 *  - los botones: Buscar aparatos, Emparejar, Conectar, Olvidar;
 *  - la lista: cada aparato con su icono (por su forma), su nombre, qué es y
 *    cómo está, en palabras; el elegido, con un borde grueso y una barra;
 *  - al emparejar, un cuadro con el código EN GRANDE (las cifras ya
 *    tecleadas, subrayadas y en negrita) o, al comparar, el número y «Sí,
 *    es el mismo» / «No».
 * Nada se distingue solo por el color (Carlos es daltónico).
 * Las teclas: arriba y abajo eligen; Intro empareja (o conecta uno
 * emparejado); F5 busca; Supr olvida; en la comparación, S y N; Esc cancela
 * o sale. «--oscuro» y «--claro», ese aspecto (si no, el de los ajustes de
 * la oficina, ~/.config/oficina/ajustes.txt).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "so.h"
#include "ui.h"
#include "texto.h"
#include "lienzo.h"
#include "letras.h"
#include "tema.h"
#include "iconos_bt.h"
#include "cliente64.h"

const char ofi_programa[] = "BLUETOOTH";

static lienzo L;
static int v, U, AN, AL;		/* U: la letra de la interfaz (puntos); lo demás, en U */
static int sel = -1, primera, foco_b = -1, en_lista = 1;
static u32 t_lee;
static int cara_n, cara_b;
static int capturas;			/* (las pruebas: dice lo que pinta) */

/* ---- lo que se puede pulsar ---- */
enum { Z_NADA, Z_INTERRUPTOR, Z_BUSCAR, Z_EMPAREJAR, Z_CONECTAR, Z_OLVIDAR, Z_FILA, Z_SI, Z_NO, Z_CANCELAR, Z_ACEPTAR };
#define MAX_Z 48
static struct { int x, y, an, al, que, dato; } zs[MAX_Z];
static int nz;

static void zona(int x, int y, int an, int al, int que, int dato)
{
	if (nz < MAX_Z) {
		zs[nz].x = x, zs[nz].y = y, zs[nz].an = an, zs[nz].al = al, zs[nz].que = que, zs[nz].dato = dato;
		nz++;
	}
}

static int zona_en(int x, int y, int *dato)
{
	int i;

	for (i = nz - 1; i >= 0; i--)
		if (x >= zs[i].x && x < zs[i].x + zs[i].an && y >= zs[i].y && y < zs[i].y + zs[i].al) {
			*dato = zs[i].dato;
			return zs[i].que;
		}
	return Z_NADA;
}

/* ---- el texto: (x, la línea de base), de «px» puntos ---- */
static int txt(int x, int y, const char *t, u32 c, int px, int negrita)
{
	return lz_texto(&L, negrita ? cara_b : cara_n, px * 4, 0, x, y, t, c);
}

static int ancho(const char *t, int px, int negrita) { return lz_ancho(negrita ? cara_b : cara_n, px * 4, 0, t); }

/* un botón: borde de 3:1, el foco con un borde grueso y una raya debajo; apagado, su texto aclarado y sin borde fuerte */
static int boton(int x, int y, const char *t, int que, int foco, int apagado, int principal)
{
	int an = ancho(t, U, 0) + 2 * U, al = U * 2 + U / 2;
	u32 fondo = principal && !apagado ? ui_t->principal : ui_t->boton;
	u32 tinta = principal && !apagado ? ui_t->sobre_acento : apagado ? ui_t->tinta_gris : ui_t->tinta;

	lz_redondeado(&L, x, y, an, al, U / 3, fondo);
	lz_marco_redondeado(&L, x, y, an, al, U / 3, apagado ? ui_t->raya : principal ? ui_t->principal_borde : ui_t->raya_fuerte);
	if (foco) {
		lz_marco_grueso(&L, x - 3, y - 3, an + 6, al + 6, 2, ui_t->acento);
		lz_raya_h(&L, x + U, y + al - U / 2, an - 2 * U, tinta);
	}
	txt(x + U, y + al / 2 + U * 2 / 5, t, tinta, U, principal);
	if (!apagado)
		zona(x, y, an, al, que, 0);
	return an;
}

/* el interruptor: la forma (la bola a un lado o al otro, rellena o hueca) y la palabra */
static void interruptor(int x, int y, int encendido, int apagado)
{
	int an = U * 3, al = U * 3 / 2, r = al / 2;
	u32 c = apagado ? ui_t->tinta_gris : ui_t->tinta;
	const char *t = encendido ? "Encendido" : "Apagado";

	if (encendido)
		lz_redondeado(&L, x, y, an, al, r, ui_t->acento);
	else
		lz_redondeado(&L, x, y, an, al, r, ui_t->campo);
	lz_marco_redondeado(&L, x, y, an, al, r, ui_t->raya_fuerte);
	if (encendido)
		lz_circulo(&L, (x + an - r) * 16, (y + r) * 16, (r - 3) * 16, ui_t->sobre_acento);
	else {
		lz_circulo(&L, (x + r) * 16, (y + r) * 16, (r - 3) * 16, ui_t->tinta);
		lz_circulo(&L, (x + r) * 16, (y + r) * 16, (r - 5) * 16, ui_t->campo);
	}
	txt(x + an + U / 2, y + al / 2 + U * 2 / 5, t, c, U, 1);
	if (!apagado)
		zona(x, y - 4, an + U / 2 + ancho(t, U, 1), al + 8, Z_INTERRUPTOR, 0);
}

static int icono_de(const struct bt_fila *f)
{
	switch (clase_de(f)) {
	case 3:
	case HID_TECLADO: return BI_TECLADO;
	case HID_RATON: return BI_RATON;
	case 7: return BI_MANDO;
	case 4: return BI_AURICULARES;
	case 5: return BI_TELEFONO;
	case 6: return BI_ORDENADOR;
	}
	return BI_OTRO;
}

static int fila_al(void) { return U * 3 + U / 2; }

/* el cuadro de emparejar: el código en grande */
static void cuadro_emparejar(int x0, int y0, int an, int al)
{
	char t[200], c[8];
	int x, y, i, g = U * 4, cx;

	lz_rect_a(&L, x0, y0, an, al, 0, ui_t->oscuro ? 120 : 60);
	x = x0 + U * 2, y = y0 + U * 2;
	an -= U * 4;
	al = U * 17;
	if (e.em == EM_COMPARAR || e.em == EM_BIEN || e.em == EM_MAL)
		al = U * 15;
	lz_redondeado(&L, x, y, an, al, U / 2, ui_t->fondo2);
	lz_marco_grueso(&L, x, y, an, al, 2, ui_t->raya_fuerte);
	snprintf(t, sizeof t, "Emparejar con «%s»", e.em_nombre[0] ? e.em_nombre : "el aparato");
	txt(x + U, y + U * 2, t, ui_t->tinta, U * 5 / 4, 1);
	y += U * 3;
	switch (e.em) {
	case EM_TECLEAR:
	case EM_PIN:
		txt(x + U, y + U, e.em == EM_PIN ? "Escriba este número en el teclado y pulse Intro:" : "Escriba este código en el teclado Bluetooth y pulse Intro:",
		    ui_t->tinta, U, 0);
		snprintf(c, sizeof c, e.em == EM_PIN ? "%u" : "%06u", e.codigo);
		/* las cifras, una a una: las ya tecleadas, en negrita y subrayadas, con «✓» debajo */
		cx = x + (an - (int)strlen(c) * g * 7 / 10) / 2;
		for (i = 0; c[i]; i++) {
			char d[2] = { c[i], 0 };
			int hecha = e.em == EM_TECLEAR && (u32)i < e.tecleados, w = ancho(d, g, hecha);
			int xx = cx + i * g * 7 / 10 + (g * 7 / 10 - w) / 2;
			txt(xx, y + U * 6, d, ui_t->tinta, g, hecha);
			if (hecha) {
				lz_rect(&L, cx + i * g * 7 / 10 + U / 4, y + U * 6 + U / 2, g * 7 / 10 - U / 2, U / 4 + 1, ui_t->tinta);
				txt(xx + w / 2 - ancho("✓", U, 1) / 2, y + U * 8, "✓", ui_t->tinta, U, 1);
			}
		}
		if (e.em == EM_TECLEAR) {
			snprintf(t, sizeof t, "Tecleadas: %u de 6", e.tecleados);
			txt(x + U, y + U * 10, t, ui_t->tinta, U, 0);
		}
		boton(x + an - U * 9, y + U * 10 + U / 2, "Cancelar", Z_CANCELAR, 0, 0, 0);
		break;
	case EM_COMPARAR:
		txt(x + U, y + U, "¿Sale este mismo número en el otro aparato?", ui_t->tinta, U, 0);
		snprintf(c, sizeof c, "%06u", e.codigo);
		txt(x + (an - ancho(c, g, 1)) / 2, y + U * 6, c, ui_t->tinta, g, 1);
		{
			int bx = x + U;
			bx += boton(bx, y + U * 8, "Sí, es el mismo", Z_SI, 0, 0, 1) + U;
			boton(bx, y + U * 8, "No", Z_NO, 0, 0, 0);
		}
		break;
	case EM_EN_CURSO:
		txt(x + U, y + U, "Emparejando... (ponga el aparato en modo de emparejar)", ui_t->tinta, U, 0);
		boton(x + an - U * 9, y + U * 10 + U / 2, "Cancelar", Z_CANCELAR, 0, 0, 0);
		break;
	case EM_BIEN:
	case EM_MAL:
		txt(x + U, y + U * 2, e.em == EM_BIEN ? "✓  Emparejado" : "✗  No se ha podido emparejar", ui_t->tinta, U * 3 / 2, 1);
		if (e.aviso[0])
			txt(x + U, y + U * 4, e.aviso, ui_t->tinta, U, 0);
		boton(x + U, y + U * 7, "Aceptar", Z_ACEPTAR, 1, 0, 1);
		break;
	}
}

static int em_visto = EM_NADA;		/* (para cerrar el cuadro de BIEN o MAL con «Aceptar») */
static int em_cerrado;

static void pinta(void)
{
	char t[200];
	int x, y, i, an_b, lista_y, lista_al, n_vis;
	int encendido = e.estado == BTE_ENCENDIDO, con = hay_servicio && (e.estado == BTE_ENCENDIDO || e.estado == BTE_APAGADO);
	struct bt_fila *f = sel >= 0 && sel < (int)e.n ? &e.fila[sel] : NULL;

	nz = 0;
	lz_rect(&L, 0, 0, AN, AL, ui_t->fondo);
	/* arriba */
	bt_icono(&L, BI_RUNA, U, U, U * 5 / 2, ui_t->tinta);
	txt(U * 4, U * 5 / 2 + U / 2, "Bluetooth", ui_t->tinta, U * 2, 1);
	interruptor(AN - U * 11, U + U / 2, encendido, !con);
	if (e.adaptador[0])
		snprintf(t, sizeof t, "%s · %s", estado_texto(), e.adaptador);
	else
		snprintf(t, sizeof t, "%s", estado_texto());
	txt(U * 4, U * 5, t, ui_t->tinta, U, 0);
	/* los botones */
	y = U * 6 + U / 2;
	x = U;
	x += boton(x, y, e.buscando ? "Buscando..." : "Buscar aparatos", Z_BUSCAR, foco_b == 0, !encendido || e.buscando, 0) + U / 2;
	x += boton(x, y, "Emparejar", Z_EMPAREJAR, foco_b == 1, !encendido || !f || (f->banderas & BL_EMPAREJADO), 1) + U / 2;
	x += boton(x, y, "Conectar", Z_CONECTAR, foco_b == 2, !encendido || !f || !(f->banderas & BL_EMPAREJADO) || (f->banderas & BL_CONECTADO), 0) + U / 2;
	boton(x, y, "Olvidar", Z_OLVIDAR, foco_b == 3, !f || !(f->banderas & BL_EMPAREJADO), 0);
	an_b = AN - 2 * U;
	/* la lista */
	lista_y = y + U * 3 + U / 2;
	lista_al = AL - lista_y - U * 3;
	lz_rect(&L, U, lista_y, an_b, lista_al, ui_t->campo);
	lz_marco(&L, U, lista_y, an_b, lista_al, en_lista && foco_b < 0 ? ui_t->acento : ui_t->raya_fuerte);
	n_vis = lista_al / fila_al();
	if (sel >= 0 && sel < primera)
		primera = sel;
	if (sel >= primera + n_vis)
		primera = sel - n_vis + 1;
	if (!e.n) {
		txt(U * 2, lista_y + U * 2,
		    !hay_servicio ? (ocupado ? "Poniendo en marcha el adaptador..." : "El servicio Bluetooth no está en marcha (¿hay un adaptador?).")
		    : !encendido ? "El Bluetooth está apagado: enciéndalo con el interruptor de arriba."
		    : e.buscando ? "Buscando aparatos..." : "Ningún aparato todavía: pulse «Buscar aparatos» (o F5).",
		    ui_t->tinta, U, 0);
	}
	lz_recorte(&L, U + 1, lista_y + 1, an_b - 2, lista_al - 2);
	for (i = primera; i < (int)e.n && i < primera + n_vis; i++) {
		struct bt_fila *g = &e.fila[i];
		int fy = lista_y + (i - primera) * fila_al(), elegida = i == sel;
		char q[120];
		if (elegida) {
			lz_rect(&L, U + 1, fy + 1, an_b - 2, fila_al() - 2, ui_t->pulsado);
			lz_rect(&L, U + 1, fy + 1, U / 3 + 1, fila_al() - 2, ui_t->tinta);	/* la barra */
			lz_marco_grueso(&L, U + 1, fy + 1, an_b - 2, fila_al() - 2, 2, ui_t->acento);
		} else
			lz_raya_h(&L, U + U / 2, fy + fila_al() - 1, an_b - U, ui_t->raya);
		bt_icono(&L, icono_de(g), U * 2, fy + U * 3 / 4, U * 2, ui_t->tinta);
		txt(U * 5, fy + U * 3 / 2, nombre_fila(g), ui_t->tinta, U, 1);
		como_esta(g, q, sizeof q);
		snprintf(t, sizeof t, "%s · %s", que_es(g), q);
		txt(U * 5, fy + U * 3, t, ui_t->tinta, U * 7 / 8, 0);
		if (g->banderas & BL_CONECTADO) {
			/* conectado: un círculo relleno y la palabra (no solo el color) */
			int w = ancho("Conectado", U * 7 / 8, 1);
			lz_circulo(&L, (U + an_b - w - U * 2) * 16, (fy + U * 3 / 2 - U / 3) * 16, (U / 3) * 16, ui_t->tinta);
			txt(U + an_b - w - U, fy + U * 3 / 2, "Conectado", ui_t->tinta, U * 7 / 8, 1);
		}
		zona(U, fy, an_b, fila_al(), Z_FILA, i);
	}
	lz_sin_recorte(&L);
	/* abajo, lo último que ha pasado */
	lz_raya_h(&L, 0, AL - U * 2 - U / 2, AN, ui_t->raya);
	txt(U, AL - U, e.aviso[0] ? e.aviso : "Intro: emparejar o conectar · F5: buscar · Supr: olvidar · Esc: salir", ui_t->tinta, U * 7 / 8, 0);
	/* el emparejamiento */
	if (e.em != EM_NADA && !(em_cerrado && (e.em == EM_BIEN || e.em == EM_MAL))) {
		nz = 0;
		cuadro_emparejar(0, 0, AN, AL);
	}
	so_mapa(v, 0, 0, AN, AL, L.p, L.paso);
	if (capturas) {
		static char dicho[600];
		char d[600];
		int k = snprintf(d, sizeof d, "bluetooth: pinta: %s; %u aparatos; elegido %d; em %u", estado_texto(), e.n, sel, e.em);
		if (e.em == EM_TECLEAR || e.em == EM_COMPARAR)
			snprintf(d + k, sizeof d - k, " (el código en grande, %u tecleadas)", e.tecleados);
		if (strcmp(d, dicho)) {
			copia(dicho, d, sizeof dicho);
			dice("%s", d);
		}
	}
}

static void haz(int que)
{
	struct bt_fila *f = sel >= 0 && sel < (int)e.n ? &e.fila[sel] : NULL;
	unsigned r;

	switch (que) {
	case Z_INTERRUPTOR:
		pide(e.estado == BTE_ENCENDIDO ? BO_APAGAR : BO_ENCENDER, 0, 0);
		break;
	case Z_BUSCAR:
		pide(BO_BUSCAR, 0, 0);
		break;
	case Z_EMPAREJAR:
		if (f) {
			em_cerrado = 0;
			r = pide(BO_EMPAREJAR, 0, f->dir);
			if (r == 1)
				snprintf(e.aviso, sizeof e.aviso, "Para emparejar hace falta ser administrador.");
			dice("bluetooth: emparejar %s: %u", nombre_fila(f), r);
		}
		break;
	case Z_CONECTAR:
		if (f)
			pide(BO_CONECTAR, 0, f->dir);
		break;
	case Z_OLVIDAR:
		if (f)
			pide(BO_OLVIDAR, 0, f->dir);
		break;
	case Z_SI:
	case Z_NO:
		pide(BO_RESPONDER, que == Z_SI, 0);
		break;
	case Z_CANCELAR:
		pide(BO_CANCELAR, 0, 0);
		break;
	case Z_ACEPTAR:
		em_cerrado = 1;
		break;
	}
	lee();
	t_lee = so_tics();
}

static void elige_tema(const char *args)
{
	const char *t = getenv("OFI_TEMA");
	int oscuro = 0;
	char r[300], l[80];
	FILE *a;

	if (getenv("HOME")) {
		snprintf(r, sizeof r, "%s/.config/oficina/ajustes.txt", getenv("HOME"));
		a = fopen(r, "r");
		while (a && fgets(l, sizeof l, a))
			if (!strncmp(l, "tema=oscuro", 11))
				oscuro = 1;
		if (a)
			fclose(a);
	}
	if (t && !strcmp(t, "oscuro"))
		oscuro = 1;
	if (t && !strcmp(t, "claro"))
		oscuro = 0;
	if (strstr(args, "--oscuro"))
		oscuro = 1;
	if (strstr(args, "--claro"))
		oscuro = 0;
	ui_tema_pon(oscuro ? TEMA_HOY_OSCURO : TEMA_HOY_CLARO);
}

int ofi_principal(const char *args)
{
	so_suceso s;
	int pan, pal, d, cambia = 1;

	capturas = strstr(args, "--dice") != NULL || getenv("BT_DICE") != NULL;
	elige_tema(args);
	letras_inicia();
	so_pantalla_entera(&pan, &pal);
	U = ui_letra_para(pan, pal);
	lz_ui_tamano(U);
	cara_n = letra_cara(FAM_SANS, 0, 0, NULL);
	cara_b = letra_cara(FAM_SANS, 1, 0, NULL);
	AN = U * 46, AL = U * 38;
	so_pantalla(&pan, &pal);
	if (AN > pan)
		AN = pan;
	if (AL > pal - 8)
		AL = pal - 8;
	if (!lz_nuevo(&L, AN, AL))
		return 1;
	v = so_ventana("Bluetooth", AN, AL);
	if (!v)
		return 1;
	so_centra(v);
	lee();
	if (e.n)
		sel = 0;
	pinta();
	dice("bluetooth: lista (%dx%d, letra %d, tema %s)", AN, AL, U, ui_t->oscuro ? "oscuro" : "claro");
	t_lee = so_tics();
	for (;;) {
		int hay = so_lee_suceso_plazo(v, &s, 300);
		cambia = 0;
		if (so_tics() - t_lee > so_hz() * 7 / 10) {
			struct bt_estado antes = e;
			lee();
			t_lee = so_tics();
			if (memcmp(&antes, &e, sizeof e))
				cambia = 1;
			if (e.em != em_visto) {
				if (e.em == EM_BIEN || e.em == EM_MAL)
					em_cerrado = 0;
				em_visto = e.em;
			}
			if (sel >= (int)e.n)
				sel = e.n ? (int)e.n - 1 : -1;
			if (sel < 0 && e.n)
				sel = 0;
		}
		if (hay) {
			cambia = 1;
			if (s.clase == SO_CERRAR)
				break;
			if (s.clase == SO_BAJA && (s.botones & SO_BOTON_IZQ)) {
				int q = zona_en(s.x, s.y, &d);
				if (q == Z_FILA) {
					sel = d;
					foco_b = -1;
					if (s.veces == 2)
						haz(e.fila[sel].banderas & BL_EMPAREJADO ? Z_CONECTAR : Z_EMPAREJAR);
				} else if (q != Z_NADA)
					haz(q);
			}
			if (s.clase == SO_RUEDA) {
				primera -= s.pasos;
				if (primera < 0)
					primera = 0;
			}
			if (s.clase == SO_TECLA) {
				u32 k = s.tecla;
				if (e.em == EM_COMPARAR && (k == 's' || k == 'S' || k == 'n' || k == 'N'))
					haz(k == 's' || k == 'S' ? Z_SI : Z_NO);
				else if (k == SO_ESC) {
					if (e.em == EM_TECLEAR || e.em == EM_COMPARAR || e.em == EM_EN_CURSO || e.em == EM_PIN)
						haz(Z_CANCELAR);
					else if ((e.em == EM_BIEN || e.em == EM_MAL) && !em_cerrado)
						haz(Z_ACEPTAR);
					else
						break;
				} else if (k == SO_T_ABAJO && sel + 1 < (int)e.n)
					sel++, foco_b = -1;
				else if (k == SO_T_ARRIBA && sel > 0)
					sel--, foco_b = -1;
				else if (k == SO_T_F5)
					haz(Z_BUSCAR);
				else if (k == SO_T_SUPR)
					haz(Z_OLVIDAR);
				else if (k == SO_TAB)
					foco_b = foco_b >= 3 ? -1 : foco_b + 1;
				else if (k == SO_INTRO) {
					if ((e.em == EM_BIEN || e.em == EM_MAL) && !em_cerrado)
						haz(Z_ACEPTAR);
					else if (foco_b >= 0)
						haz(Z_BUSCAR + foco_b);
					else if (sel >= 0 && sel < (int)e.n)
						haz(e.fila[sel].banderas & BL_EMPAREJADO ? Z_CONECTAR : Z_EMPAREJAR);
				}
			}
		}
		if (cambia)
			pinta();
	}
	so_cierra_ventana(v);
	return 0;
}
