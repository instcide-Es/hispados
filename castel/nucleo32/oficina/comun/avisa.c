/* avisa.c - las notificaciones (oficina/comun/avisa.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "avisa.h"
#include "ui.h"
#include "texto.h"

void avisa_suena(void)
{
	so_lanza("SONAR", "/AVISO.WAV");
}

void avisa_icono(lienzo *l, int icono, int x, int y, int t, u32 tinta, u32 fondo)
{
	int cx = x + t / 2, k;

	/* un círculo del acento detrás, y la forma encima con la tinta clara */
	lz_circulo(l, cx * 16, (y + t / 2) * 16, t * 8, tinta);
	switch (icono) {
	case AVISO_CAMPANA: {
		/* la campana: la copa, el borde y el badajo */
		int xy[] = {
			(cx - t / 5) * 16, (y + t * 3 / 10) * 16,
			(cx + t / 5) * 16, (y + t * 3 / 10) * 16,
			(cx + t * 6 / 25) * 16, (y + t * 6 / 10) * 16,
			(cx + t * 8 / 25) * 16, (y + t * 7 / 10) * 16,
			(cx - t * 8 / 25) * 16, (y + t * 7 / 10) * 16,
			(cx - t * 6 / 25) * 16, (y + t * 6 / 10) * 16,
		};

		lz_poligono(l, xy, 6, fondo);
		lz_circulo(l, cx * 16, (y + t * 3 / 10) * 16, t * 16 / 5, fondo);
		lz_circulo(l, cx * 16, (y + t * 39 / 50) * 16, t * 16 / 12, fondo);
		lz_circulo(l, cx * 16, (y + t / 5) * 16, t * 16 / 18, fondo);
		break;
	}
	case AVISO_ARENA: {
		/* el reloj de arena: dos triángulos y las tapas */
		int a[] = { (cx - t / 4) * 16, (y + t / 4) * 16, (cx + t / 4) * 16, (y + t / 4) * 16, cx * 16, (y + t / 2) * 16 };
		int b[] = { cx * 16, (y + t / 2) * 16, (cx + t / 4) * 16, (y + t * 3 / 4) * 16, (cx - t / 4) * 16, (y + t * 3 / 4) * 16 };

		lz_poligono(l, a, 3, fondo);
		lz_poligono(l, b, 3, fondo);
		k = t / 14 > 1 ? t / 14 : 1;
		lz_rect(l, cx - t * 3 / 10, y + t / 4 - k, t * 3 / 5, k * 2, fondo);
		lz_rect(l, cx - t * 3 / 10, y + t * 3 / 4 - k, t * 3 / 5, k * 2, fondo);
		break;
	}
	default:
		/* la exclamación */
		k = t / 9 > 1 ? t / 9 : 1;
		lz_redondeado(l, cx - k, y + t / 5, 2 * k, t * 2 / 5, k, fondo);
		lz_circulo(l, cx * 16, (y + t * 7 / 10) * 16, k * 18, fondo);
		break;
	}
}

static void pinta(lienzo *l, int icono, const char *titulo, const char *texto, const char *b1, const char *b2, int encima, int pulsado, int foco, int *bx, int *by, int *bw, int *bh)
{
	int U = lz_ui_alto(), pad = ui_esc(16), ic = ui_esc(44), i, y;
	const char *s;

	lz_sin_recorte(l);
	lz_rect(l, 0, 0, l->an, l->al, UI_FONDO2);
	/* una raya del acento a la izquierda (como los cuadros de hoy) */
	lz_rect(l, 0, 0, ui_esc(5), l->al, UI_ACENTO);
	avisa_icono(l, icono, pad + ui_esc(4), pad, ic, UI_ACENTO, ui_t->sobre_acento);
	lz_ui_negrita(l, pad + ic + ui_esc(18), pad + lz_ui_base() + ui_esc(2), titulo, UI_TINTA);
	y = pad + U + ui_esc(10);
	for (s = texto; s && *s;) {
		const char *e = strchr(s, '\n');
		char t[300];
		u32 k = e ? (u32)(e - s) : largo(s);

		copia(t, s, k + 1 < sizeof t ? k + 1 : sizeof t);
		lz_ui(l, pad + ic + ui_esc(18), y + lz_ui_base(), t, UI_TINTA);
		y += U + ui_esc(2);
		s = e ? e + 1 : NULL;
	}
	for (i = 0; i < 2; i++) {
		const char *t = i ? b2 : b1;
		u32 fondo;

		if (!t) {
			bw[i] = 0;
			continue;
		}
		bh[i] = ui_alto_control() + ui_esc(4);
		bw[i] = lz_ui_ancho_negrita(t) + ui_esc(36);
		by[i] = l->al - bh[i] - pad;
		bx[i] = i == 0 ? l->an - pad - bw[0] - (b2 ? lz_ui_ancho_negrita(b2) + ui_esc(36) + ui_esc(10) : 0) : l->an - pad - bw[1];
		fondo = i == 0 ? (pulsado == 0 ? ui_t->principal_pulsado : ui_t->principal) : pulsado == 1 ? UI_PULSADO : encima == 1 ? UI_ENCIMA : ui_t->boton;
		lz_redondeado(l, bx[i], by[i], bw[i], bh[i], ui_esc(6), fondo);
		lz_marco_redondeado(l, bx[i], by[i], bw[i], bh[i], ui_esc(6), i == 0 ? ui_t->principal_borde : UI_RAYA_FUERTE);
		if (foco == i)
			lz_marco_grueso(l, bx[i] - 3, by[i] - 3, bw[i] + 6, bh[i] + 6, 2, UI_ACENTO);
		lz_ui_negrita(l, bx[i] + (bw[i] - lz_ui_ancho_negrita(t)) / 2, by[i] + (bh[i] - U) / 2 + lz_ui_base(), t, i == 0 ? ui_t->sobre_acento : UI_TINTA);
	}
}

int avisa(int icono, const char *titulo, const char *texto, const char *b1, const char *b2, int segundos, int insiste)
{
	int U, an, al, v, lineas = 1, ancho = 0, encima = -1, pulsado = -1, foco = 0, r = -2, veces = 1;
	int bx[2] = { 0 }, by[2] = { 0 }, bw[2] = { 0 }, bh[2] = { 0 };
	u32 t0 = so_tics(), hz = so_hz(), ult_son;
	lienzo l;
	const char *s;

	U = lz_ui_alto();
	for (s = texto; s && *s;) {
		const char *e = strchr(s, '\n');
		char t[300];
		u32 k = e ? (u32)(e - s) : largo(s);
		int w;

		copia(t, s, k + 1 < sizeof t ? k + 1 : sizeof t);
		w = lz_ui_ancho(t);
		if (w > ancho)
			ancho = w;
		s = e ? e + 1 : NULL;
		if (s)
			lineas++;
	}
	if (lz_ui_ancho_negrita(titulo) > ancho)
		ancho = lz_ui_ancho_negrita(titulo);
	an = ui_esc(16) * 2 + ui_esc(44) + ui_esc(18) + ancho + ui_esc(10);
	if (an < ui_esc(380))
		an = ui_esc(380);
	al = ui_esc(16) * 2 + U + ui_esc(10) + lineas * (U + ui_esc(2)) + ui_esc(16) + ui_alto_control() + ui_esc(4);
	v = so_ventana(titulo, an, al);
	if (!v)
		return -1;
	if (!lz_nuevo(&l, an, al)) {
		so_cierra_ventana(v);
		return -1;
	}
	so_centra(v);
	dice("aviso: «%s»: %s", titulo, texto);
	avisa_suena();
	ult_son = so_tics();
	for (;;) {
		so_suceso e;
		int hay, i, en = -1;
		u32 ahora = so_tics(), plazo = 0xFFFFFFFFu;

		pinta(&l, icono, titulo, texto, b1, b2, encima, pulsado, foco, bx, by, bw, bh);
		so_mapa(v, 0, 0, l.an, l.al, l.p, l.paso);
		if (segundos > 0) {
			u32 fin = t0 + (u32)segundos * hz;

			if ((i32)(fin - ahora) <= 0)
				break;
			plazo = (fin - ahora) * 1000u / hz;
		}
		if (insiste && veces < 12) {
			u32 son = ult_son + 5 * hz;

			if ((i32)(son - ahora) <= 0) {
				avisa_suena();
				ult_son = ahora;
				veces++;
				continue;
			}
			if ((son - ahora) * 1000u / hz < plazo)
				plazo = (son - ahora) * 1000u / hz;
		}
		hay = plazo == 0xFFFFFFFFu ? so_lee_suceso(v, &e, 1) : so_lee_suceso_plazo(v, &e, plazo ? plazo : 1);
		if (!hay)
			continue;
		for (i = 0; i < 2; i++)
			if (bw[i] && e.x >= bx[i] && e.x < bx[i] + bw[i] && e.y >= by[i] && e.y < by[i] + bh[i])
				en = i;
		if (e.clase == SO_CERRAR) {
			r = -1;
			break;
		} else if (e.clase == SO_MUEVE)
			encima = en;
		else if (e.clase == SO_BAJA)
			pulsado = en;
		else if (e.clase == SO_SUBE) {
			if (pulsado >= 0 && pulsado == en) {
				r = en;
				break;
			}
			pulsado = -1;
		} else if (e.clase == SO_TECLA) {
			if (e.tecla == SO_ESC) {
				r = -1;
				break;
			}
			if (e.tecla == SO_INTRO || e.tecla == ' ') {
				r = foco;
				break;
			}
			if ((e.tecla == SO_TAB || e.tecla == SO_T_MAYUS_TAB || e.tecla == SO_T_IZQUIERDA || e.tecla == SO_T_DERECHA) && b2)
				foco = !foco;
		}
	}
	dice("aviso: «%s»: %s", titulo, r >= 0 ? (r == 0 ? b1 : b2) : r == -1 ? "cerrado" : "pasó el plazo");
	lz_suelta(&l);
	so_cierra_ventana(v);
	return r;
}
