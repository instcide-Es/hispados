/* ventana_hoy.inc - Pintura 64 (con OFI_HOY): lo de hoy de la ventana de
 * Pintura, que ventana.c incluye (así ve su estado): la cinta en vez de la
 * barra de menús y la barra de opciones (Archivo, Herramienta, Imagen,
 * Capas y Ver; los rápidos: Guardar, Deshacer, Rehacer, el aspecto y la
 * ayuda), el panel de las capas a la derecha (cada una con su ojo, su
 * miniatura, su nombre y su opacidad; la activa, con fondo, borde, raya a
 * la izquierda y el nombre en negrita: se ve por la forma, no solo por el
 * color; la oculta, con el ojo tachado y «(oculta)»), y el guardado
 * automático con la recuperación (en .ORA: no pierde las capas).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "cinta.h"
#include "hoy.h"
#include "capas.h"

#define H_TEMA 0x5001
#define H_LETRA_MAS 0x5002
#define H_LETRA_MENOS 0x5003
#define H_CAPA_NUEVA 0x5010
#define H_CAPA_DUPLICA 0x5011
#define H_CAPA_BORRA 0x5012
#define H_CAPA_SUBE 0x5013
#define H_CAPA_BAJA 0x5014
#define H_CAPA_COMBINA 0x5015
#define H_CAPA_APLANA 0x5016
#define H_CAPA_VISIBLE 0x5017
#define H_CAPA_NOMBRE 0x5018
#define H_L_OPACIDAD 0x5020
#define H_VER_CAPAS 0x5021
#define H_MENU 0x5100			/* + el número del menú de siempre */
#define ETIQ_FUERA 0x500
#define ETIQ_OPACIDAD 0x501

static void abre_lista(int id, int x, int y);
static int activa(int o);
static int marcada(int o);
static void pon_globo(const char *t, int x, int y);

#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define L(i, ay, an) { .id = (i), .tipo = UB_LISTA, .ayuda = (ay), .ancho = (an) }
#define S { .tipo = UB_SEPARA }
#define M(m, ro) { .id = H_MENU + (m), .tipo = UB_MENU, .ayuda = "Todo lo del menú " ro " de siempre", .rotulo = (ro) }
static ui_boton c_archivo[] = {
	B(O_NUEVO, UB_BOTON, IC_NUEVO, "Imagen nueva (Ctrl+U)", "Nueva"),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una imagen: PNG, JPG, WebP, AVIF, HEIC (las fotos de los móviles), ORA... (Ctrl+A)", "Abrir"),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", "Guardar"),
	B(O_GUARDAR_COMO, UB_BOTON, IC_NADA, "Guardar con otro nombre o en otro formato: PNG, JPG, WebP, ORA (con las capas)... (F12)", "Guardar como"),
	S,
	B(O_PDF, UB_BOTON, IC_PDF, "Exportar a PDF", "Exportar a PDF"),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P)", "Imprimir"),
	S,
	B(O_FONDO, UB_BOTON, IC_IMAGEN, "Usar la imagen como fondo del escritorio", "Fondo de escritorio"),
	B(O_PROPIEDADES, UB_BOTON, IC_NADA, "El tamaño, el formato y la memoria de la imagen", "Propiedades"),
	M(0, "Archivo"),
};
/* (la pestaña de la herramienta: la arma arma_barra con lo de cada una) */
static ui_boton c_herr[40];
static int n_c_herr;
static ui_boton c_imagen[] = {
	B(O_TAMANO, UB_BOTON, IC_NADA, "Cambiar el tamaño de la imagen, en puntos o en % (Ctrl+W)", "Tamaño"),
	B(O_ATRIBUTOS, UB_BOTON, IC_NADA, "El tamaño del lienzo, sin estirar lo pintado (Ctrl+T)", "Lienzo"),
	B(O_RECORTAR, UB_BOTON, IC_CORTAR, "Recortar la imagen a lo elegido (Ctrl+K)", "Recortar"),
	S,
	B(O_GIRA_DER, UB_BOTON, IC_REHACER, "Girar 90° a la derecha (Ctrl+R)", "Girar a la der."),
	B(O_GIRA_IZQ, UB_BOTON, IC_DESHACER, "Girar 90° a la izquierda", "Girar a la izq."),
	B(O_GIRAR, UB_BOTON, IC_NADA, "Girar lo que se diga", "Girar..."),
	B(O_VOLTEA_H, UB_BOTON, IC_NADA, "Voltear de izquierda a derecha (como en un espejo)", "Voltear \xe2\x86\x94"),
	B(O_VOLTEA_V, UB_BOTON, IC_NADA, "Voltear de arriba abajo", "Voltear \xe2\x86\x95"),
	B(O_INCLINAR, UB_BOTON, IC_NADA, "Estirar e inclinar", "Inclinar"),
	S,
	B(O_INVERTIR, UB_BOTON, IC_NADA, "Invertir los colores (de la capa activa, o de lo elegido)", "Invertir"),
	B(O_GRISES, UB_BOTON, IC_NADA, "Pasar a escala de grises (la capa activa, o lo elegido)", "Grises"),
	B(O_BRILLO, UB_BOTON, IC_NADA, "Brillo y contraste", "Brillo"),
	S,
	M(3, "Imagen"),
	M(4, "Colores"),
};
static ui_boton c_capas[] = {
	B(H_CAPA_NUEVA, UB_BOTON, IC_NUEVO, "Una capa nueva, transparente, encima de la activa", "Nueva"),
	B(H_CAPA_DUPLICA, UB_BOTON, IC_COPIAR, "Otra capa igual que la activa, encima", "Duplicar"),
	B(H_CAPA_BORRA, UB_BOTON, IC_NADA, "Borrar la capa activa (se puede deshacer)", "Borrar"),
	S,
	B(H_CAPA_SUBE, UB_BOTON, IC_NADA, "Subir la capa activa (que tape a la de encima)", "\xe2\x96\xb2 Subir"),
	B(H_CAPA_BAJA, UB_BOTON, IC_NADA, "Bajar la capa activa", "\xe2\x96\xbc Bajar"),
	S,
	B(H_CAPA_COMBINA, UB_BOTON, IC_NADA, "Juntar la capa activa con la de debajo", "Combinar abajo"),
	B(H_CAPA_APLANA, UB_BOTON, IC_NADA, "Juntar todas las capas en una", "Aplanar"),
	S,
	B(H_CAPA_VISIBLE, UB_CONMUTA, IC_NADA, "Ver u ocultar la capa activa (encendido: se ve)", "Visible"),
	L(H_L_OPACIDAD, "Lo que tapa la capa activa (100 %: del todo)", 150),
	B(H_CAPA_NOMBRE, UB_BOTON, IC_NADA, "Cambiar el nombre de la capa activa", "Nombre..."),
	S,
	B(H_VER_CAPAS, UB_CONMUTA, IC_NADA, "El panel de las capas, a la derecha", "Panel"),
};
static ui_boton c_ver[] = {
	L(O_L_ZOOM, "Zoom (Control y la rueda; + y -)", 92),
	B(O_ACERCAR, UB_BOTON, IC_ZOOM, "Acercar (+)", "Acercar"),
	B(O_ALEJAR, UB_BOTON, IC_NADA, "Alejar (-)", "Alejar"),
	B(O_ZOOM_100, UB_BOTON, IC_NADA, "Tamaño real (100 %)", "100 %"),
	B(O_AJUSTAR, UB_BOTON, IC_NADA, "Toda la imagen en la ventana", "Ajustar"),
	S,
	B(O_VER_CAJA, UB_CONMUTA, IC_NADA, "La caja de herramientas", "Herramientas"),
	B(O_VER_PALETA, UB_CONMUTA, IC_NADA, "La paleta de colores", "Paleta"),
	B(H_VER_CAPAS, UB_CONMUTA, IC_NADA, "El panel de las capas", "Capas"),
	B(O_VER_REGLAS, UB_CONMUTA, IC_NADA, "Las reglas", "Reglas"),
	B(O_VER_REJILLA, UB_CONMUTA, IC_NADA, "La rejilla (con zoom de 400 % o más)", "Rejilla"),
	B(O_VER_ESTADO, UB_CONMUTA, IC_NADA, "La barra de estado", "Estado"),
	S,
	B(H_TEMA, UB_CONMUTA, IC_TEMA, "El aspecto oscuro (encendido) o claro: para todos los programas", "Oscuro"),
	B(H_LETRA_MENOS, UB_BOTON, IC_NADA, "La letra de los menús y los botones, más pequeña", "A\xe2\x88\x92"),
	B(H_LETRA_MAS, UB_BOTON, IC_NADA, "La letra de los menús y los botones, más grande", "A+"),
	S,
	M(2, "Ver"),
};
static ui_boton c_rapidos[] = {
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL),
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite, también lo de las capas", NULL),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	B(H_TEMA, UB_CONMUTA, IC_TEMA, "Oscuro o claro", NULL),
	B(H_MENU + 6, UB_BOTON, IC_AYUDA, "Ayuda y «Acerca de Pintura»", NULL),
};
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "Archivo", c_archivo, NP(c_archivo) },
	{ "Herramienta", c_herr, 0 },
	{ "Imagen", c_imagen, NP(c_imagen) },
	{ "Capas", c_capas, NP(c_capas) },
	{ "Ver", c_ver, NP(c_ver) },
};
static ui_cinta cinta = { pestanas, NP(pestanas), 1, c_rapidos, NP(c_rapidos) };
static int c_encima = -1, c_pulsado = -1, c_encima_p = -1, c_encima_r = -1, c_pulsado_r = -1;
static int fuera_orden[64];
#undef B
#undef L
#undef S
#undef M

/* el panel de las capas */
static int ver_capas = 1, s_capas;
static int panel_x, panel_primera, panel_encima = -1, panel_ojo_encima = -1;
static ui_boton panel_b[6];
static int panel_b_encima = -1, panel_b_pulsado = -1;
static const struct { int id; const char *ro, *ay; } PANEL_B[6] = {
	{ H_CAPA_NUEVA, "Nueva", "Una capa nueva, transparente, encima de la activa" },
	{ H_CAPA_DUPLICA, "Duplicar", "Otra capa igual que la activa" },
	{ H_CAPA_BORRA, "Borrar", "Borrar la capa activa" },
	{ H_CAPA_SUBE, "\xe2\x96\xb2 Subir", "Subir la capa activa" },
	{ H_CAPA_BAJA, "\xe2\x96\xbc Bajar", "Bajar la capa activa" },
	{ H_CAPA_COMBINA, "Combinar", "Juntar la capa activa con la de debajo" },
};

static int hoy(void)
{
	return ui_hoy();
}

static int panel_an(void)
{
	return hoy() && ver_capas ? ui_esc(256) : 0;
}

static int fila_al(void)
{
	int a = 2 * lz_ui_alto() + ui_esc(12);

	return a > ui_esc(46) ? a : ui_esc(46);
}

static int titulo_al(void)
{
	return ui_esc(30);
}

/* (la pestaña de la herramienta, con lo de arma_barra: sin lo que ya está en
 * Archivo y en los rápidos; con su rótulo lo de copiar y pegar) */
static void arma_herr_hoy(void)
{
	int i, k = 0, sep = 1;

	for (i = 0; i < n_barra && k < NP(c_herr) - 4; i++) {
		ui_boton b = barra[i];

		if (b.id == O_NUEVO || b.id == O_ABRIR || b.id == O_GUARDAR || b.id == O_DESHACER || b.id == O_REHACER || b.id == O_L_ZOOM)
			continue;
		if (b.tipo == UB_SEPARA) {
			if (sep)
				continue;
			sep = 1;
		} else
			sep = 0;
		if (b.id == O_CORTAR)
			b.rotulo = NULL;
		else if (b.id == O_COPIAR)
			b.rotulo = NULL;
		else if (b.id == O_PEGAR)
			b.rotulo = "Pegar";
		c_herr[k++] = b;
	}
	if (!sep)
		c_herr[k++] = (ui_boton){ .tipo = UB_SEPARA };
	c_herr[k++] = (ui_boton){ .id = H_MENU + 1, .tipo = UB_MENU, .ayuda = "Todo lo del menú Edición de siempre", .rotulo = "Edición" };
	c_herr[k++] = (ui_boton){ .id = H_MENU + 5, .tipo = UB_MENU, .ayuda = "Todas las herramientas, por su nombre", .rotulo = "Herramientas" };
	n_c_herr = k;
	pestanas[1].n = k;
}

static void estado_cinta(void)
{
	int k, i;
	const capa_t *ca = capas_capa(capas_activa());

	ui_cinta_copia_estado(&cinta, barra, n_barra);
	for (k = -1; k < cinta.n; k++) {
		ui_boton *d = k < 0 ? cinta.rapidos : cinta.p[k].b;
		int nd = k < 0 ? cinta.n_rapidos : cinta.p[k].n;

		for (i = 0; i < nd; i++) {
			int id = d[i].id;

			if (d[i].tipo == UB_SEPARA)
				continue;
			if (id < O_N && id != O_L_ZOOM) {
				d[i].apagado = !activa(id);
				if (d[i].tipo == UB_CONMUTA)
					d[i].activo = marcada(id);
			}
			switch (id) {
			case H_TEMA: d[i].activo = ui_t->oscuro; break;
			case H_VER_CAPAS: d[i].activo = ver_capas; break;
			case H_CAPA_VISIBLE: d[i].activo = ca && ca->visible; break;
			case H_CAPA_BORRA: d[i].apagado = capas_n() <= 1; break;
			case H_CAPA_SUBE: d[i].apagado = capas_activa() >= capas_n() - 1; break;
			case H_CAPA_BAJA: case H_CAPA_COMBINA: d[i].apagado = capas_activa() <= 0; break;
			case H_CAPA_APLANA: d[i].apagado = capas_n() <= 1; break;
			case H_L_OPACIDAD:
				fmt(d[i].texto, sizeof d[i].texto, "Opacidad: %d %%", ca ? (ca->opacidad * 100 + 127) / 255 : 100);
				break;
			case O_L_ZOOM:
				if (P.zoom % 10)
					fmt(d[i].texto, sizeof d[i].texto, "%d,%d %%", P.zoom / 10, P.zoom % 10);
				else
					fmt(d[i].texto, sizeof d[i].texto, "%d %%", P.zoom / 10);
				break;
			}
		}
	}
}

/* el menú de siempre «m»: debajo de su «▾» si se ve; si no, debajo de las pestañas */
static void abre_menu_hoy(int m, const char *t, u32 g)
{
	ui_pestana *pe = &cinta.p[cinta.activa];
	int i, x0 = ui_esc(10);

	for (i = 0; i < pe->n; i++)
		if (pe->b[i].id == H_MENU + m && pe->b[i].an > 0) {
			so_menu(P.v, pe->b[i].x, pe->b[i].y + pe->b[i].al, t, g, (ETIQ_MENU + (u32)m) | CON_FLECHAS);
			return;
		}
	for (i = 0; i < cinta.n_rapidos; i++)
		if (cinta.rapidos[i].id == H_MENU + m)
			x0 = cinta.rapidos[i].x;
	so_menu(P.v, x0, cinta.y + cinta.al_pestanas, t, g, (ETIQ_MENU + (u32)m) | CON_FLECHAS);
}

/* ---- el ojo: abierto (la almendra y la pupila) o tachado (sin pupila y con una raya) ---- */
static void ojo(lienzo *L, int x, int y, int t, int abierto, u32 c)
{
	int cx = (x + t / 2) * 16, cy = (y + t / 2) * 16, w = t * 7, h = t * 4, i, g = 24;
	int px = cx - w, py = cy;

	for (i = 1; i <= 12; i++) {
		double a = 3.14159265 * i / 12;
		int nx = cx - (int)(w * op_coseno(a)), ny = cy - (int)(h * op_seno(a));
		int my = cy + (int)(h * op_seno(a));

		lz_linea(L, px, py, nx, ny, g, c);
		lz_linea(L, px, 2 * cy - py, nx, my, g, c);
		px = nx;
		py = ny;
	}
	if (abierto)
		lz_circulo(L, cx, cy, t * 3, c);
	else
		lz_linea(L, (x + 2) * 16, (y + t - 3) * 16, (x + t - 2) * 16, (y + 3) * 16, 40, c);
}

static int filas_caben(void)
{
	int al = y_pal - y_cuerpo - titulo_al() - 2 * (ui_alto_barra() + ui_esc(4)) - ui_esc(8);

	return al / fila_al() > 0 ? al / fila_al() : 1;
}

/* la fila (de arriba abajo) en y: el índice de la capa, o -1 */
static int capa_en(int y)
{
	int f = (y - y_cuerpo - titulo_al()) / fila_al(), i;

	if (y < y_cuerpo + titulo_al() || f >= filas_caben())
		return -1;
	i = capas_n() - 1 - (panel_primera + f);
	return i >= 0 && i < capas_n() ? i : -1;
}

static void pinta_panel(lienzo *L)
{
	int x = panel_x, an = panel_an(), y = y_cuerpo, al = y_pal - y_cuerpo, n = capas_n(), f, caben = filas_caben();
	int t = fila_al() - ui_esc(10), lado = ui_alto_barra(), by;
	char txt[100];

	if (!an)
		return;
	lz_rect(L, x, y, an, al, UI_FONDO);
	lz_raya_v(L, x, y, al, UI_RAYA);
	fmt(txt, sizeof txt, "Capas (%d)", n);
	lz_ui_negrita(L, x + ui_esc(10), y + (titulo_al() - lz_ui_alto()) / 2 + lz_ui_base(), txt, UI_TINTA);
	lz_raya_h(L, x + 1, y + titulo_al() - 1, an - 1, UI_RAYA);
	if (panel_primera > n - caben)
		panel_primera = n - caben > 0 ? n - caben : 0;
	lz_recorte(L, x + 1, y + titulo_al(), an - 1, caben * fila_al());
	for (f = 0; f < caben; f++) {
		int i = n - 1 - (panel_primera + f), fy = y + titulo_al() + f * fila_al(), es = i == capas_activa(), tx;
		const capa_t *c = capas_capa(i);

		if (i < 0 || !c)
			break;
		if (es) {
			lz_rect(L, x + 1, fy, an - 1, fila_al(), UI_PULSADO);
			lz_marco(L, x + 2, fy + 1, an - 3, fila_al() - 2, UI_ACENTO);
			lz_rect(L, x + 2, fy + 1, ui_esc(4), fila_al() - 2, UI_ACENTO);	/* (la raya: la forma) */
		} else if (i == panel_encima)
			lz_rect(L, x + 1, fy, an - 1, fila_al(), UI_ENCIMA);
		/* el ojo (con un marco si el ratón está encima) */
		if (i == panel_ojo_encima)
			lz_marco_redondeado(L, x + ui_esc(8), fy + (fila_al() - ui_esc(24)) / 2, ui_esc(24), ui_esc(24), ui_esc(4), UI_ACENTO);
		ojo(L, x + ui_esc(10), fy + (fila_al() - ui_esc(20)) / 2, ui_esc(20), c->visible, c->visible ? UI_TINTA : UI_TINTA_GRIS);
		capas_miniatura(L, i, x + ui_esc(38), fy + ui_esc(5), t);
		tx = x + ui_esc(38) + t + ui_esc(8);
		lz_recorte(L, tx, fy, x + an - tx - ui_esc(4), fila_al());
		(es ? lz_ui_negrita : lz_ui)(L, tx, fy + ui_esc(4) + lz_ui_base(), c->nombre, c->visible ? UI_TINTA : UI_TINTA_GRIS);
		fmt(txt, sizeof txt, "%s%d %%", c->visible ? "" : "(oculta) ", (c->opacidad * 100 + 127) / 255);
		lz_ui(L, tx, fy + ui_esc(4) + lz_ui_alto() + lz_ui_base(), txt, UI_TINTA_GRIS);
		lz_recorte(L, x + 1, y + titulo_al(), an - 1, caben * fila_al());
		lz_raya_h(L, x + ui_esc(6), fy + fila_al() - 1, an - ui_esc(12), UI_RAYA);
	}
	lz_sin_recorte(L);
	if (n > caben) {
		/* (hay más: cuántas, escrito) */
		fmt(txt, sizeof txt, "%d de %d (la rueda)", caben, n);
		lz_ui(L, x + ui_esc(10), y + titulo_al() + caben * fila_al() + lz_ui_base(), txt, UI_TINTA_GRIS);
	}
	/* los botones, en dos filas */
	by = y_pal - 2 * (lado + ui_esc(4)) - ui_esc(4);
	{
		/* (para las pruebas: dónde está cada cosa, si ha cambiado) */
		static int dicho;
		int firma = x ^ y << 8 ^ by << 16 ^ fila_al() << 24;

		if (firma != dicho) {
			int w = (an - ui_esc(12)) / 3;

			dicho = firma;
			dice("pintura: panel: filas desde y=%d, de %d; el ojo en x=%d, el nombre en x=%d; botones: Nueva=%d,%d Duplicar=%d,%d Borrar=%d,%d Subir=%d,%d Bajar=%d,%d Combinar=%d,%d",
			     y + titulo_al(), fila_al(), x + ui_esc(20), x + ui_esc(120),
			     x + ui_esc(6) + w / 2, by + lado / 2, x + ui_esc(6) + w + w / 2, by + lado / 2, x + ui_esc(6) + 2 * w + w / 2, by + lado / 2,
			     x + ui_esc(6) + w / 2, by + lado + ui_esc(4) + lado / 2, x + ui_esc(6) + w + w / 2, by + lado + ui_esc(4) + lado / 2,
			     x + ui_esc(6) + 2 * w + w / 2, by + lado + ui_esc(4) + lado / 2);
		}
	}
	lz_raya_h(L, x + 1, by - ui_esc(4), an - 1, UI_RAYA);
	for (f = 0; f < 6; f++) {
		ui_boton *b = &panel_b[f];
		int fila = f / 3, col = f % 3, w = (an - ui_esc(12)) / 3;

		memset(b, 0, sizeof *b);
		b->id = PANEL_B[f].id;
		b->tipo = UB_BOTON;
		b->rotulo = PANEL_B[f].ro;
		b->ayuda = PANEL_B[f].ay;
		b->x = x + ui_esc(6) + col * w;
		b->y = by + fila * (lado + ui_esc(4));
		b->an = w - ui_esc(4);
		b->al = lado;
		b->apagado = (b->id == H_CAPA_BORRA && n <= 1) || (b->id == H_CAPA_SUBE && capas_activa() >= n - 1)
			     || ((b->id == H_CAPA_BAJA || b->id == H_CAPA_COMBINA) && capas_activa() <= 0);
		lz_redondeado(L, b->x, b->y, b->an, b->al, ui_esc(5), f == panel_b_pulsado ? UI_PULSADO : f == panel_b_encima && !b->apagado ? UI_ENCIMA : UI_FONDO2);
		lz_marco_redondeado(L, b->x, b->y, b->an, b->al, ui_esc(5), f == panel_b_encima && !b->apagado ? UI_ACENTO : UI_RAYA_FUERTE);
		lz_recorte(L, b->x + 2, b->y, b->an - 4, b->al);
		lz_ui(L, b->x + (b->an - lz_ui_ancho(b->rotulo)) / 2, b->y + (b->al - lz_ui_alto()) / 2 + lz_ui_base(), b->rotulo, b->apagado ? UI_TINTA_GRIS : UI_TINTA);
		lz_sin_recorte(L);
	}
}

static int panel_boton_en(int x, int y)
{
	int f;

	for (f = 0; f < 6; f++)
		if (x >= panel_b[f].x && y >= panel_b[f].y && x < panel_b[f].x + panel_b[f].an && y < panel_b[f].y + panel_b[f].al)
			return f;
	return -1;
}

/* ---- las órdenes de hoy ---- */
static void orden_hoy(int id, int x, int y)
{
	if (id >= H_MENU && id < H_MENU + N_MENUS) {
		abre_menu(id - H_MENU);
		return;
	}
	switch (id) {
	case H_TEMA:
		hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO);
		pin_aviso("Aspecto %s (para todos los programas)", ui_t->oscuro ? "oscuro" : "claro");
		dice("pintura: tema %s", ui_t->nombre);
		break;
	case H_LETRA_MAS:
	case H_LETRA_MENOS: {
		int t = hoy_letra_actual() + (id == H_LETRA_MAS ? 2 : -2);

		if (t < 11)
			t = 11;
		if (t > 24)
			t = 24;
		hoy_pon_letra(t);
		P.tam_ui = t;
		pin_aviso("Letra de la interfaz: %d", t);
		break;
	}
	case H_CAPA_NUEVA: capas_nueva(); break;
	case H_CAPA_DUPLICA: capas_duplica(); break;
	case H_CAPA_BORRA: capas_borra(); break;
	case H_CAPA_SUBE: capas_sube(); break;
	case H_CAPA_BAJA: capas_baja(); break;
	case H_CAPA_COMBINA: capas_combina_abajo(); break;
	case H_CAPA_APLANA: capas_aplana(); break;
	case H_CAPA_VISIBLE: {
		const capa_t *c = capas_capa(capas_activa());

		if (c)
			capas_visible(capas_activa(), !c->visible);
		break;
	}
	case H_CAPA_NOMBRE: dlg_nombre_capa(capas_activa()); break;
	case H_L_OPACIDAD:
		so_menu(P.v, x, y, "100 %|90 %|80 %|75 %|70 %|60 %|50 %|40 %|30 %|25 %|20 %|10 %|0 %", 0, ETIQ_OPACIDAD);
		return;
	case H_VER_CAPAS:
		ver_capas = !ver_capas;
		break;
	default:
		pin_orden(id);
		return;
	}
	s_barra = 1;
	pin_repinta_todo();
}

/* las teclas de las capas (todo se puede hacer con el teclado):
 *   Ctrl+Mayús+N nueva, +D duplicar, +Supr borrar, +J juntar con la de
 *   debajo, +A aplanar, +H ver u ocultar, +RePág y +AvPág subir y bajar,
 *   +1..9 la opacidad (10 %..90 %), +0 al 100 %;
 *   Ctrl+RePág y Ctrl+AvPág: pasar a la capa de encima o a la de debajo.
 * 1 si era de las capas */
static int tecla_capas(const so_suceso *s)
{
	u32 k = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0, may = (s->mods & SO_CON_MAYUS) != 0;

	if (!ctrl)
		return 0;
	if (!may) {
		if (k == SO_T_RE_PAG)
			capas_elige(capas_activa() + 1);
		else if (k == SO_T_AV_PAG)
			capas_elige(capas_activa() - 1);
		else
			return 0;
		s_barra = 1;
		return 1;
	}
	if (k >= 'A' && k <= 'Z')
		k = k - 'A' + 1;
	else if (k >= 'a' && k <= 'z')
		k = k - 'a' + 1;
	switch (k) {
	case 'n' - 'a' + 1: orden_hoy(H_CAPA_NUEVA, 0, 0); break;
	case 'd' - 'a' + 1: orden_hoy(H_CAPA_DUPLICA, 0, 0); break;
	case 'j' - 'a' + 1: orden_hoy(H_CAPA_COMBINA, 0, 0); break;
	case 'a' - 'a' + 1: orden_hoy(H_CAPA_APLANA, 0, 0); break;
	case 'h' - 'a' + 1: orden_hoy(H_CAPA_VISIBLE, 0, 0); break;
	case SO_T_SUPR: orden_hoy(H_CAPA_BORRA, 0, 0); break;
	case SO_T_RE_PAG: orden_hoy(H_CAPA_SUBE, 0, 0); break;
	case SO_T_AV_PAG: orden_hoy(H_CAPA_BAJA, 0, 0); break;
	default:
		if (k >= '0' && k <= '9') {
			capas_opacidad(capas_activa(), k == '0' ? 255 : ((int)(k - '0') * 255 + 5) / 10);
			s_barra = 1;
			break;
		}
		return 0;
	}
	return 1;
}

static void elige_opacidad(int op)
{
	static const int v[] = { 100, 90, 80, 75, 70, 60, 50, 40, 30, 25, 20, 10, 0 };

	if (op >= 0 && op < (int)(sizeof v / sizeof v[0]))
		capas_opacidad(capas_activa(), (v[op] * 255 + 50) / 100);
}

static void pulsa_cinta(ui_boton *b, int flecha, int x, int y)
{
	if (b->apagado)
		return;
	if (b->tipo == UB_LISTA) {
		if (b->id == H_L_OPACIDAD)
			orden_hoy(b->id, x, y);
		else
			abre_lista(b->id, x, y);
	} else
		orden_hoy(b->id, x, y);
	(void)flecha;
}

static void raton_cinta(const so_suceso *s)
{
	int cual, flecha, que = ui_cinta_en(&cinta, s->x, s->y, &cual, &flecha);
	int e = que == CINTA_BOTON ? cual : que == CINTA_FUERA ? -2 : -1, ep = que == CINTA_PESTANA ? cual : -1, er = que == CINTA_RAPIDO ? cual : -1;
	ui_pestana *pe = &cinta.p[cinta.activa];

	if (s->clase == SO_MUEVE) {
		if (e != c_encima || ep != c_encima_p || er != c_encima_r) {
			const char *ay = e >= 0 ? pe->b[e].ayuda : er >= 0 ? cinta.rapidos[er].ayuda : e == -2 ? "Lo que no cabe" : NULL;

			c_encima = e;
			c_encima_p = ep;
			c_encima_r = er;
			if (ay) {
				pin_aviso("%s", ay);
				pon_globo(ay, s->x + 8, ui_cinta_alto(&cinta) + 4);
			} else
				pon_globo(NULL, 0, 0);
			s_menus = 1;
			P.sucio = 1;
		}
		return;
	}
	pon_globo(NULL, 0, 0);
	if (s->clase == SO_BAJA) {
		if (que == CINTA_PESTANA) {
			if (cual == cinta.activa)
				cinta.plegada = !cinta.plegada;
			else {
				cinta.activa = cual;
				cinta.plegada = 0;
			}
			c_encima = -1;
			dice("pintura: pestaña %s", cinta.p[cinta.activa].nombre);
			pin_repinta_todo();
		} else if (que == CINTA_BOTON && !pe->b[cual].apagado) {
			c_pulsado = cual;
			if (pe->b[cual].tipo == UB_LISTA || pe->b[cual].tipo == UB_MENU)
				pulsa_cinta(&pe->b[cual], flecha, pe->b[cual].x, pe->b[cual].y + pe->b[cual].al);
		} else if (que == CINTA_RAPIDO && !cinta.rapidos[cual].apagado)
			c_pulsado_r = cual;
		else if (que == CINTA_FUERA) {
			char t[1100];
			int n = ui_cinta_menu_fuera(&cinta, t, sizeof t, fuera_orden, 64);

			if (n)
				so_menu(P.v, cinta.x_fuera, cinta.y_fuera + pe->b[0].al, t, 0, ETIQ_FUERA);
		}
		s_menus = 1;
		P.sucio = 1;
		return;
	}
	if (s->clase == SO_SUBE) {
		int p = c_pulsado, pr = c_pulsado_r;

		c_pulsado = c_pulsado_r = -1;
		s_menus = 1;
		P.sucio = 1;
		if (p >= 0 && que == CINTA_BOTON && p == cual) {
			ui_boton *b = &pe->b[p];

			if (b->tipo != UB_LISTA && b->tipo != UB_MENU)
				orden_hoy(b->id, b->x, b->y + b->al);
		} else if (pr >= 0 && que == CINTA_RAPIDO && pr == cual)
			orden_hoy(cinta.rapidos[pr].id, cinta.rapidos[pr].x, cinta.rapidos[pr].y + cinta.rapidos[pr].al);
	}
}

static void raton_panel(const so_suceso *s)
{
	int i = capa_en(s->y), b = panel_boton_en(s->x, s->y);
	int en_ojo = i >= 0 && s->x < panel_x + ui_esc(36);

	if (s->clase == SO_MUEVE) {
		int ojo_e = en_ojo ? i : -1, fila_e = en_ojo ? -1 : i;

		if (fila_e != panel_encima || ojo_e != panel_ojo_encima || b != panel_b_encima) {
			panel_encima = fila_e;
			panel_ojo_encima = ojo_e;
			panel_b_encima = b;
			if (b >= 0)
				pin_aviso("%s", panel_b[b].ayuda);
			else if (ojo_e >= 0)
				pin_aviso("Ver u ocultar «%s»", capas_capa(ojo_e)->nombre);
			else if (fila_e >= 0)
				pin_aviso("«%s»: un clic, pintar en ella; dos clics, cambiarle el nombre", capas_capa(fila_e)->nombre);
			s_capas = 1;
			P.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_BAJA) {
		if (b >= 0 && !panel_b[b].apagado) {
			panel_b_pulsado = b;
		} else if (en_ojo) {
			capas_visible(i, !capas_capa(i)->visible);
		} else if (i >= 0) {
			capas_elige(i);
			if (s->veces >= 2)
				dlg_nombre_capa(i);
		}
		s_capas = s_barra = 1;
		P.sucio = 1;
		return;
	}
	if (s->clase == SO_SUBE) {
		int p = panel_b_pulsado;

		panel_b_pulsado = -1;
		if (p >= 0 && p == b)
			orden_hoy(panel_b[p].id, 0, 0);
		s_capas = s_barra = 1;
		P.sucio = 1;
	}
}

static void sale_panel(void)
{
	if (panel_encima >= 0 || panel_ojo_encima >= 0 || panel_b_encima >= 0 || panel_b_pulsado >= 0) {
		panel_encima = panel_ojo_encima = panel_b_encima = panel_b_pulsado = -1;
		s_capas = 1;
		P.sucio = 1;
	}
}

static void sale_cinta(void)
{
	if (c_encima != -1 || c_encima_p >= 0 || c_encima_r >= 0 || c_pulsado >= 0 || c_pulsado_r >= 0) {
		c_encima = c_encima_p = c_encima_r = c_pulsado = c_pulsado_r = -1;
		s_menus = 1;
		P.sucio = 1;
	}
}

/* ---- el guardado automático: una copia en .ORA (con las capas) ---- */
static void copia_recupera(void)
{
	bufer b = { 0 };
	const char *r = rec_copia("ORA"), *e = NULL;
	void *f;
	int ok = 0;

	herr_fija();
	if (!capas_ora_escribe(&b) && !b.mal && (f = so_crea(r, &e)) != NULL) {
		ok = !so_escribe(f, b.d, b.n);
		ok = !so_cierra(f) && ok;
	}
	buf_suelta(&b);
	if (ok) {
		rec_apunta(P.ruta, P.formato, P.ruta[0] ? sin_carpeta(P.ruta) : "Sin título", his_version());
		dice("pintura: copia de recuperación (%d capas)", capas_n());
	} else {
		dice("pintura: la copia de recuperación no se ha podido hacer");
		rec_apunta(NULL, 0, NULL, his_version());	/* (no reintentar sin parar) */
	}
}

void pin_recupera(rec_pendiente *r)
{
	char orig[600];
	int f = r->formato;

	copia(orig, r->original, sizeof orig);
	if (pin_abre(r->copia))
		return;
	rec_toma(r, "ORA");
	copia(P.ruta, orig, sizeof P.ruta);
	P.formato = orig[0] && f ? f : FI_ORA;
	P.cambiado = 1;
	if (orig[0]) {
		u32 i, k = 0;

		copia(P.carpeta, orig, sizeof P.carpeta);
		for (i = 0; P.carpeta[i]; i++)
			if (P.carpeta[i] == '\\' || P.carpeta[i] == '/')
				k = i;
		P.carpeta[k] = 0;
	} else
		fmt(P.carpeta, sizeof P.carpeta, "%c:\\DOCUMENT", so_unidad_sistema());
	pin_titulo();
	pin_aviso("Recuperada: %s, como estaba %s (%d capas). Guárdela (Ctrl+G) para quedársela.", orig[0] ? sin_carpeta(orig) : "Sin título", r->cuando, capas_n());
	dice("pintura: recuperado %s de %s (%d capas)", orig[0] ? orig : "Sin título", r->copia, capas_n());
	pin_repinta_todo();
}
