/* principal.c - (TABLETA) TECLADO.BIN: el bucle del teclado en pantalla. Lo
 * lanza el escritorio («/FONDO») y se queda esperando: cada 50 ms mira el
 * estado (la llamada 261) y, si hay un campo de texto con el foco y no hay
 * un teclado de verdad (o se ha pedido desde los ajustes rápidos), se
 * enseña al pie de la pantalla; si no, se esconde. Lo que se toca, lo hace
 * teclado.c.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "orto.h"
#include "orto_usuario.h"
#include "tp.h"
#include "teclado.h"

static int v;			/* la ventana */
static int visto;		/* se ve */
static lienzo L;
static int e[TP_N];
static int pan, pal_, letra = -1;
static int forzado_visto, forzado_on, ocultar_visto, oculto, campos_visto = -1;
static u32 ajustes_tic;
static int derecho, geometria_dicha = -1;
static int fisicas_vistas = -1, campos_dedo = -1, con_dedo;

static void pinta(void)
{
	if (!L.p)
		return;
	tk_pinta(&L);
	so_mapa(v, 0, 0, L.an, L.al, L.p, L.paso);
}

/* a la medida de la pantalla (al empezar, al girarla, otro tamaño de letra) */
static int mide(void)
{
	int al;

	tk_prepara(e[TP_PAN], e[TP_PAL], letra);
	al = tk_alto_ventana();
	lz_suelta(&L);
	if (!lz_nuevo(&L, e[TP_PAN], al))
		return 0;
	if (!v) {
		v = tp_ventana_nueva(al);
		if (!v)
			return 0;
	} else
		tp_ventana_alto(al);
	pan = e[TP_PAN];
	pal_ = e[TP_PAL];
	dice("teclado: a la medida: %d x %d (pantalla %d x %d, letra %d)", e[TP_PAN], al, pan, pal_, letra);
	pinta();
	return 1;
}

static void enseña(int si)
{
	if (si == visto)
		return;
	visto = si;
	tp_ventana_ve(si);
	if (si) {
		pinta();
		/* dónde está cada tecla en la pantalla (abajo del todo, encima de la barra) */
		geometria_dicha = tk_geometria();
		tk_dice_teclas(0, e[TP_PAL] - e[TP_ABAJO] - tk_alto_ventana());
	}
	dice("teclado: %s", si ? "a la vista" : "escondido");
}

static void lee_ajustes(void)
{
	u32 c = tp_ajuste(TP_AJ_CORRECTOR), a = tp_ajuste(TP_AJ_AUTOCORRIGE), l = tp_ajuste(TP_AJ_LETRA);

	tk_ajustes(c == 1, a == 1);
	if (l <= 2 && (int)l != letra) {
		letra = (int)l;
		if (pan)
			mide();
	}
}

int ofi_principal(const char *args)
{
	so_suceso s;
	int r, k;

	(void)args;
	if (tp_estado(e) || e[TP_VERSION] != 1) {
		dice("teclado: el n\xc3\xba" "cleo no tiene teclado en pantalla");
		return 1;
	}
	orto_inicia_sistema("teclado");
	lee_ajustes();
	if (letra < 0)
		letra = 0;
	if (!mide()) {
		dice("teclado: no hay memoria (o no se puede hacer la ventana)");
		return 1;
	}
	forzado_visto = e[TP_FORZADO];
	ocultar_visto = e[TP_OCULTAR];
	dice("teclado: en marcha (el corrector: %s)", orto_hay() ? "s\xc3\xad" : "no, sin diccionario");
	for (;;) {
		if (tp_estado(e))
			break;
		if ((u32)(so_tics() - ajustes_tic) >= 100) {
			ajustes_tic = so_tics();
			lee_ajustes();
		}
		if (e[TP_PAN] != pan || e[TP_PAL] != pal_) {
			mide();
			if (visto)
				tk_dice_teclas(0, e[TP_PAL] - e[TP_ABAJO] - tk_alto_ventana());
		}
		if (e[TP_FORZADO] != forzado_visto) {
			forzado_visto = e[TP_FORZADO];
			forzado_on = !visto;
			oculto = 0;
			if (forzado_on)
				tk_campo_nuevo();
		}
		if (e[TP_OCULTAR] != ocultar_visto) {
			ocultar_visto = e[TP_OCULTAR];
			oculto = 1;
			forzado_on = 0;
		}
		if (e[TP_CAMPOS] != campos_visto) {
			campos_visto = e[TP_CAMPOS];
			oculto = 0;
			tk_campo_nuevo();
			orto_relee_propias();
			if (visto)
				pinta();
		}
		/* (TABLETA-2) con un teclado de verdad: se esconde al teclear en él */
		if (e[TP_TECLAS_FISICAS] != fisicas_vistas) {
			if (fisicas_vistas >= 0 && visto && !forzado_on)
				oculto = 1;
			fisicas_vistas = e[TP_TECLAS_FISICAS];
		}
		/* sale con un campo de texto si no hay teclado de verdad; y en el modo
		 * tableta, al tocar el campo con el dedo aunque lo haya (la base de la
		 * Acer puesta); o si se pide («Teclado») */
		if (e[TP_CAMPOS] != campos_dedo) {
			campos_dedo = e[TP_CAMPOS];
			con_dedo = e[TP_DEDO];
		}
		enseña(!oculto && (forzado_on || (e[TP_CAMPO] && (!e[TP_FISICO] || (e[TP_TABLETA] && con_dedo)))));
		while (so_lee_suceso(v, &s, 0)) {
			r = 0;
			if (s.clase == SO_BAJA && (s.botones & SO_BOTON_DER)) {
				/* mantener (el botón secundario): las variantes */
				r = tk_toque(s.x, s.y, 1);
				derecho = 1;
			} else if (s.clase == SO_SUBE) {
				if (derecho)
					derecho = 0;
				else
					r = tk_toque(s.x, s.y, 0);
			} else if (s.clase == SO_TAMANO)
				r = 1;
			if (r == 2) {
				oculto = 1;
				forzado_on = 0;
				enseña(0);
			} else if (r == 1) {
				char p[200];

				pinta();
				tk_propuestas(p, sizeof p);
				if (p[0])
					dice("teclado: propone: %s", p);
				/* (otra página, o las variantes: dónde quedan las teclas) */
				if (tk_geometria() != geometria_dicha) {
					geometria_dicha = tk_geometria();
					k = e[TP_PAL] - e[TP_ABAJO] - tk_alto_ventana();
					tk_dice_teclas(0, k);
				}
			}
		}
		if (tk_mira_pulsada() && visto)
			pinta();
		so_duerme(5);
	}
	return 0;
}
