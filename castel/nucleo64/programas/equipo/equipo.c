/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/equipo.c - Hispa-64: ARCHIVOS (el programa
 * EQUIPO de la unidad), el explorador de archivos: el «Mi equipo» de
 * Hispa-Pentium (castel/nucleo32/uequipo.cas) llevado a Hispa-64 y
 * mejorado, con el estilo de hoy de la Oficina 64 (tema claro y oscuro, la
 * letra a la escala de la pantalla, los iconos de una tinta):
 *
 *   - pestañas (Ctrl+T, Ctrl+W, Ctrl+Tab), cada una con su historia (Atrás,
 *     Adelante, Subir);
 *   - la barra de la ruta en migas («Casa › Documentos › Cartas»: cada una
 *     se pulsa, y se suelta encima lo arrastrado), que se escribe con un
 *     clic (o Ctrl+L);
 *   - Buscar al escribir: lo de la carpeta se filtra con cada letra (sin
 *     mirar mayúsculas ni tildes); con Intro busca también en las de dentro,
 *     en un hilo, y lo hallado sale a medida que llega;
 *   - la barra lateral: Casa, Documentos, Descargas, Imágenes, Música,
 *     Vídeos, la Papelera, Equipo y los discos y memorias, con «expulsar»
 *     al lado de las memorias USB y las tarjetas;
 *   - tres vistas: iconos (con las miniaturas de las imágenes, hechas en un
 *     hilo y guardadas en ~/.cache/miniaturas), lista y detalles (las
 *     columnas se ordenan con un clic; la flecha dice hacia dónde); y la
 *     vista previa (Espacio): la imagen en grande, el principio de un texto;
 *   - elegir con el ratón (Control, Mayús, el recuadro) y el teclado;
 *     arrastrar y soltar en una carpeta, en las migas, en la barra lateral
 *     (también a la Papelera) y en otra pestaña: en el mismo disco se
 *     mueve, a otro se copia (con Control, siempre copia; lo dice al lado
 *     del ratón);
 *   - copiar, mover, mandar a la Papelera y borrar en un hilo, con la barra
 *     de progreso abajo (lo que va, lo que falta y cuánto queda) y un botón
 *     de cancelar: la ventana no se para; «¿Reemplazar?» con los dos
 *     tamaños y fechas, «Mantener los dos» y «Hacer lo mismo con los
 *     demás»;
 *   - la Papelera de freedesktop.org (la de Linux), por usuario: restaurar
 *     a donde estaba, borrar del todo, vaciar;
 *   - deshacer (Ctrl+Z): mover, cambiar el nombre, la Papelera, copiar, la
 *     carpeta nueva;
 *   - las propiedades (el tamaño de una carpeta, medido en un hilo mientras
 *     se mira; de un disco: el sistema de archivos, la etiqueta, lo usado
 *     con su barra); «Abrir con…» y «abrir siempre los .x con este»;
 *   - Equipo: los discos (FAT32, exFAT y lo que el núcleo sepa leer; NTFS
 *     cuando lo lea) con lo libre en una barra y en letra, y las memorias
 *     USB y tarjetas aparte; las que se enchufan y se quitan en marcha se
 *     ven solas; expulsar («quitar con seguridad»: sync y umount2); y
 *     «Formatear…» en el menú de un disco, que llama a FORMATEAR si está.
 * Nada se distingue solo por el color (Carlos es daltónico): lo elegido va
 * con fondo y borde, lo que se va a soltar con un borde grueso, el orden
 * con una flecha, lo cortado y lo oculto, con el icono aclarado.
 *
 *   EQUIPO [CARPETA]       abre ahí (sin nada: la casa)
 *   EQUIPO /PAPELERA       la Papelera
 *   EQUIPO /EQUIPO         los discos
 *   EQUIPO /ABRIR RUTA     abre ese archivo con lo suyo, sin ventana
 *   EQUIPO --oscuro|--claro  con ese tema
 * Lo que pasa lo dice por la salida («equipo: ...»: lo miran las pruebas).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include "eq.h"

equipo E;
extern int eq_ocultos;
u64 eq_firma(const char *r);
int eq_puede_soltar(sitio s);
int eq_soltar_copia(void);
const char *eq_miga_ruta(int k);
void eq_marca_cortados(char **r, int n);
int mi_ocupado(void);

const char ofi_programa[] = "EQUIPO";

static int igual_sitio(sitio a, sitio b)
{
	return a.que == b.que && a.cual == b.cual;
}

/* ---- los botones de la barra ---- */
static void ir_historia(int k)
{
	pestana *p = PA;

	if (k < 0 || k >= p->n_hist)
		return;
	p->pos_hist = k;
	eq_ve(p, p->lug_hist[k], p->hist[k], 0);
}

static void subir(void)
{
	pestana *p = PA;
	char d[RUTA], antes[RUTA];
	int v;

	if (p->lugar == L_BUSCAR) {
		eq_ve(p, L_CARPETA, p->ruta, 1);
		return;
	}
	if (p->lugar != L_CARPETA)
		return;
	v = vo_de(E.vol, E.nvol, p->ruta);
	if (v >= 0 && !strcmp(E.vol[v].ruta, p->ruta) && E.vol[v].clase != VO_CASA) {
		eq_ve(p, L_EQUIPO, NULL, 1);
		return;
	}
	if (!op_arriba(p->ruta, d))
		return;
	copia(antes, p->ruta, sizeof antes);
	eq_ve(p, L_CARPETA, d, 1);
	/* (la de antes, elegida) */
	{
		int i;

		for (i = 0; i < p->n_vis; i++) {
			char x[RUTA];

			op_ruta_de(p->ruta, &p->l.e[p->vis[i]], x);
			if (!strcmp(x, antes)) {
				p->foco = p->ancla = i;
				p->l.e[p->vis[i]].elegido = 1;
				eq_ve_foco();
				break;
			}
		}
	}
}

static void boton(int b)
{
	pestana *p = PA;

	switch (b) {
	case B_ATRAS:
		ir_historia(p->pos_hist - 1);
		break;
	case B_ADELANTE:
		ir_historia(p->pos_hist + 1);
		break;
	case B_SUBIR:
		subir();
		break;
	case B_REFRESCAR:
		eq_lee_volumenes();
		eq_recarga(p);
		dice("equipo: al día (%d elementos)", p->n_vis);
		break;
	case B_ICONOS:
	case B_LISTA:
	case B_DETALLES:
		if (p->lugar == L_CARPETA) {
			p->vista = b == B_ICONOS ? V_ICONOS : b == B_LISTA ? V_LISTA : V_DETALLES;
			p->desp = 0;
			eq_ve_foco();
			dice("equipo: vista %s", b == B_ICONOS ? "iconos" : b == B_LISTA ? "lista" : "detalles");
		}
		break;
	case B_PREVIA:
		E.previa = !E.previa;
		eq_previa_pon();
		break;
	case B_MENU: {
		char t[400];

		fmt(t, sizeof t, "Pestaña nueva (Ctrl+T)|Carpeta nueva|Deshacer (Ctrl+Z)|Elegirlo todo (Ctrl+A)|-|%s los ocultos (Ctrl+H)|Ordenar por\xe2\x80\xa6|-|Vaciar la Papelera|-|Acerca de Archivos",
		    eq_ocultos ? "No ver" : "Ver");
		so_menu(E.v, E.raton_x, E.raton_y, t, (p->lugar != L_CARPETA ? 2 : 0) | (E.ndh ? 0 : 4), M_PRINCIPAL);
		break;
	}
	}
	E.sucio = 1;
}

static void a_sitio(sitio s)
{
	pestana *p = PA;
	char r[RUTA];

	if (s.cual >= 100) {
		eq_ve(p, L_CARPETA, E.vol[s.cual - 100].ruta, 1);
		return;
	}
	if (s.cual == S_PAPELERA)
		eq_ve(p, L_PAPELERA, NULL, 1);
	else if (s.cual == S_EQUIPO)
		eq_ve(p, L_EQUIPO, NULL, 1);
	else if (eq_sitio_ruta(s.cual, r))
		eq_ve(p, L_CARPETA, r, 1);
}

/* ---- ir a lo escrito en la ruta ---- */
static void ir_a_lo_escrito(void)
{
	pestana *p = PA;
	char r[RUTA];
	struct stat st;
	const char *t = E.ruta.t, *h = getenv("HOME");

	while (*t == ' ')
		t++;
	if (t[0] == '~' && h)
		fmt(r, sizeof r, "%s%s", h, t + 1);
	else if (t[0] != '/') {
		/* (relativa a la de ahora; «Casa» y «Equipo» también) */
		if (iguales_sin_caja(t, "casa") && h)
			copia(r, h, sizeof r);
		else if (iguales_sin_caja(t, "equipo")) {
			E.zona = Z_LISTA;
			eq_ve(p, L_EQUIPO, NULL, 1);
			return;
		} else if (iguales_sin_caja(t, "papelera")) {
			E.zona = Z_LISTA;
			eq_ve(p, L_PAPELERA, NULL, 1);
			return;
		} else
			op_une(p->lugar == L_CARPETA ? p->ruta : (h ? h : "/"), t, r);
	} else
		copia(r, t, sizeof r);
	{
		size_t n = strlen(r);

		while (n > 1 && r[n - 1] == '/')
			r[--n] = 0;
	}
	if (stat(r, &st)) {
		char a[RUTA + 100];

		fmt(a, sizeof a, "No se encuentra «%s».", r);
		eq_avisa(PI_ACERCA, a);
		return;
	}
	E.zona = Z_LISTA;
	if (S_ISDIR(st.st_mode))
		eq_ve(p, L_CARPETA, r, 1);
	else {
		char d[RUTA];
		int i;

		if (op_arriba(r, d)) {
			eq_ve(p, L_CARPETA, d, 1);
			for (i = 0; i < p->n_vis; i++) {
				char x[RUTA];

				op_ruta_de(p->ruta, &p->l.e[p->vis[i]], x);
				if (!strcmp(x, r)) {
					eq_mueve_foco(i, 0, 0);
					break;
				}
			}
		}
	}
}

/* ---- buscar ---- */
static void filtro_cambia(void)
{
	pestana *p = PA;

	if (p->lugar == L_BUSCAR) {
		/* (escribir otra cosa: vuelve a filtrar la carpeta de donde se buscaba) */
		if (p->bu) {
			bu_para(p->bu);
			p->bu = NULL;
		}
		p->lugar = L_CARPETA;
		eq_recarga(p);
	}
	copia(p->filtro, E.busca.t, sizeof p->filtro);
	p->desp = 0;
	eq_filtra(p);
	dice("equipo: filtro «%s»: %d", p->filtro, p->n_vis);
}

static void busca_dentro(void)
{
	pestana *p = PA;
	const char *h = getenv("HOME");
	char desde[RUTA];

	if (!E.busca.t[0])
		return;
	copia(desde, p->lugar == L_CARPETA || p->lugar == L_BUSCAR ? p->ruta : (h ? h : "/"), sizeof desde);
	if (p->bu)
		bu_para(p->bu);
	ls_vacia(&p->l);
	p->lugar = L_BUSCAR;
	copia(p->ruta, desde, sizeof p->ruta);
	copia(p->filtro, E.busca.t, sizeof p->filtro);
	p->bu = bu_empieza(desde, E.busca.t, eq_ocultos);
	p->bu_visto = 0;
	p->desp = 0;
	p->foco = 0;
	eq_filtra(p);
	E.zona = Z_LISTA;
	dice("equipo: busca «%s» en %s", p->filtro, desde);
	{
		char t[300], w[400];

		eq_titulo_lugar(p, t, sizeof t);
		fmt(w, sizeof w, "%s \xe2\x80\x94 Archivos", t);
		so_titulo(E.v, w);
	}
}

static void busca_quita(void)
{
	pestana *p = PA;

	cm_pon(&E.busca, "");
	E.zona = Z_LISTA;
	if (p->lugar == L_BUSCAR)
		eq_ve(p, L_CARPETA, p->ruta, 0);
	else if (p->filtro[0]) {
		p->filtro[0] = 0;
		eq_filtra(p);
	}
}

/* ---- el teclado ---- */
static int filas_visibles(void)
{
	int f = E.lal / (E.celda_al ? E.celda_al : 1);

	return f < 1 ? 1 : f;
}

static int tecla_lista(const so_suceso *s)
{
	pestana *p = PA;
	u32 t = s->tecla;
	int mayus = s->mods & SO_CON_MAYUS, ctrl = (s->mods & SO_CON_CONTROL) != 0, col = E.columnas;
	int detalles = p->vista == V_DETALLES || p->lugar == L_PAPELERA || p->lugar == L_BUSCAR;

	if (p->lugar == L_EQUIPO)
		detalles = 0;
	if (detalles)
		col = 1;
	switch (t) {
	case SO_T_IZQUIERDA:
		if (detalles) {
			subir();
			return 1;
		}
		eq_mueve_foco(p->foco - 1, mayus, ctrl);
		return 1;
	case SO_T_DERECHA:
		if (detalles)
			return 1;
		eq_mueve_foco(p->foco + 1, mayus, ctrl);
		return 1;
	case SO_T_ARRIBA:
		eq_mueve_foco(p->foco - col, mayus, ctrl);
		return 1;
	case SO_T_ABAJO:
		eq_mueve_foco(p->foco < 0 ? 0 : p->foco + col, mayus, ctrl);
		return 1;
	case SO_T_RE_PAG:
		eq_mueve_foco(p->foco - col * filas_visibles(), mayus, ctrl);
		return 1;
	case SO_T_AV_PAG:
		eq_mueve_foco(p->foco + col * filas_visibles(), mayus, ctrl);
		return 1;
	case SO_T_INICIO:
		eq_mueve_foco(0, mayus, ctrl);
		return 1;
	case SO_T_FIN:
		eq_mueve_foco(p->n_vis - 1, mayus, ctrl);
		return 1;
	case SO_INTRO:
		if (ctrl)
			eq_propiedades(p->foco);
		else {
			char **r;
			int n = eq_elegidos(&r), i, abiertos = 0;

			/* (varios archivos elegidos: cada uno con lo suyo; una carpeta: entra) */
			if (n > 1 && p->lugar != L_EQUIPO) {
				for (i = 0; i < p->n_vis; i++)
					if (p->l.e[p->vis[i]].elegido && !p->l.e[p->vis[i]].carpeta && abiertos < 10) {
						eq_abre_entrada(i, 0);
						abiertos++;
					}
				if (!abiertos)
					eq_abre_entrada(p->foco, 0);
			} else
				eq_abre_entrada(p->foco, 0);
			eq_suelta_rutas(r, n);
		}
		return 1;
	case SO_RETROCESO:
		subir();
		return 1;
	case SO_T_SUPR:
		if (p->lugar == L_EQUIPO)
			return 1;
		eq_papelera(mayus != 0);
		return 1;
	case SO_T_F2:
		eq_renombra_empieza(p->foco);
		return 1;
	case SO_T_F3:
		E.zona = Z_BUSCA;
		return 1;
	case SO_T_F5:
		boton(B_REFRESCAR);
		return 1;
	case SO_T_F10:
		/* Mayús+F10: el menú del botón derecho de lo que tiene el foco */
		if (mayus) {
			int x, y, an, al;

			if (p->foco >= 0 && p->foco < p->n_vis) {
				eq_rect_entrada(p->foco, &x, &y, &an, &al);
				if (!p->l.e[p->vis[p->foco]].elegido)
					eq_mueve_foco(p->foco, 0, 0);
				eq_menu_contexto(x + an / 2, y + al / 2, p->foco);
			} else
				eq_menu_contexto(E.lx + ui_esc(40), E.ly + ui_esc(40), -1);
		}
		return 1;
	case SO_T_CTRL_TAB:
		if (E.np > 1) {
			E.pa = mayus ? (E.pa + E.np - 1) % E.np : (E.pa + 1) % E.np;
			cm_pon(&E.busca, PA->lugar == L_BUSCAR || PA->filtro[0] ? PA->filtro : "");
			eq_ve(PA, PA->lugar, PA->ruta, 0);
		}
		return 1;
	case SO_TAB:
		E.zona = Z_BUSCA;
		return 1;
	case SO_ESC:
		if (p->filtro[0] || p->lugar == L_BUSCAR)
			busca_quita();
		else
			eq_elige_todo(0);
		return 1;
	case ' ':
		if (!ctrl) {
			E.previa = !E.previa;
			eq_previa_pon();
			return 1;
		}
		break;
	}
	if (ctrl) {
		switch (t) {
		case 1:	/* Ctrl+A */
			eq_elige_todo(1);
			return 1;
		case 3:
			eq_copia(0);
			return 1;
		case 24:
			eq_copia(1);
			return 1;
		case 22:
			if (p->lugar == L_CARPETA)
				eq_pega(p->ruta);
			return 1;
		case 26:
			eq_deshace();
			return 1;
		case 20:	/* Ctrl+T */
			eq_pestana_nueva(p->lugar == L_BUSCAR ? L_CARPETA : p->lugar, p->ruta);
			return 1;
		case 23:	/* Ctrl+W */
			if (E.np > 1)
				eq_pestana_cierra(E.pa);
			else
				return 2;
			return 1;
		case 5:	/* Ctrl+E: expulsar (la memoria elegida en Equipo, o en la que se está) */
		{
			int v = -1;

			if (p->lugar == L_EQUIPO && p->foco >= 0 && p->foco < p->n_vis)
				v = vo_de(E.vol, E.nvol, p->l.e[p->vis[p->foco]].ruta);
			else if (p->lugar == L_CARPETA)
				v = vo_de(E.vol, E.nvol, p->ruta);
			if (v >= 0 && E.vol[v].clase == VO_USB)
				eq_expulsa(v);
			else
				eq_avisa(PI_USB, "Ctrl+E expulsa una memoria USB o una tarjeta: elíjala en Equipo, o entre en ella.");
			return 1;
		}
		case 6:	/* Ctrl+F */
			E.zona = Z_BUSCA;
			return 1;
		case 12:	/* Ctrl+L */
			E.zona = Z_RUTA;
			cm_pon(&E.ruta, p->lugar == L_CARPETA || p->lugar == L_BUSCAR ? p->ruta : "");
			E.ruta.foco = 1;
			return 1;
		case 8:	/* Ctrl+H */
		{
			int i;

			eq_ocultos = !eq_ocultos;
			for (i = 0; i < E.np; i++)
				eq_filtra(E.P[i]);
			eq_avisa(PI_ACERCA, eq_ocultos ? "Se ven los ocultos (los que empiezan por un punto)." : "Los ocultos ya no se ven.");
			return 1;
		}
		case 14:	/* Ctrl+N: carpeta nueva con Mayús; si no, otra ventana */
			if (mayus)
				eq_carpeta_nueva(0);
			else
				eq_lanza("EQUIPO", p->lugar == L_CARPETA ? p->ruta : (getenv("HOME") ? getenv("HOME") : "/"));
			return 1;
		case '1':
			boton(B_ICONOS);
			return 1;
		case '2':
			boton(B_LISTA);
			return 1;
		case '3':
			boton(B_DETALLES);
			return 1;
		}
		return 0;
	}
	/* una letra: a Buscar (lo de la carpeta se filtra) */
	if (t > 32 && t < SO_T_BASE && t != 127) {
		E.zona = Z_BUSCA;
		cm_pon(&E.busca, "");
		cm_tecla(&E.busca, s);
		filtro_cambia();
		return 1;
	}
	return 0;
}

static int tecla(const so_suceso *s)
{
	int r;

	switch (E.zona) {
	case Z_RENOMBRA:
		if (s->tecla == SO_INTRO) {
			eq_renombra_acaba(1);
			return 0;
		}
		if (s->tecla == SO_ESC) {
			eq_renombra_acaba(0);
			return 0;
		}
		cm_tecla(&E.renombra, s);
		E.sucio = 1;
		return 0;
	case Z_RUTA:
		if (s->tecla == SO_INTRO) {
			ir_a_lo_escrito();
			return 0;
		}
		if (s->tecla == SO_ESC || s->tecla == SO_TAB) {
			E.zona = Z_LISTA;
			E.sucio = 1;
			return 0;
		}
		cm_tecla(&E.ruta, s);
		E.sucio = 1;
		return 0;
	case Z_BUSCA:
		if (s->tecla == SO_INTRO) {
			busca_dentro();
			return 0;
		}
		if (s->tecla == SO_ESC) {
			busca_quita();
			return 0;
		}
		if (s->tecla == SO_TAB || s->tecla == SO_T_ABAJO) {
			E.zona = Z_LISTA;
			E.sucio = 1;
			return 0;
		}
		r = cm_tecla(&E.busca, s);
		if (r == 1)
			filtro_cambia();
		E.sucio = 1;
		return 0;
	}
	r = tecla_lista(s);
	E.sucio = 1;
	return r == 2;
}

/* ---- el ratón ---- */
static void elige_en_banda(void)
{
	pestana *p = PA;
	int x0 = E.banda_x0, y0 = E.banda_y0 - p->desp, x1 = E.raton_x, y1 = E.raton_y, i;
	int bx0 = x0 < x1 ? x0 : x1, bx1 = x0 < x1 ? x1 : x0, by0 = y0 < y1 ? y0 : y1, by1 = y0 < y1 ? y1 : y0;

	for (i = 0; i < p->n_vis; i++) {
		int x, y, an, al;

		eq_rect_entrada(i, &x, &y, &an, &al);
		p->l.e[p->vis[i]].elegido = x < bx1 && x + an > bx0 && y < by1 && y + al > by0;
		if (p->l.e[p->vis[i]].elegido)
			p->foco = i;
	}
}

static void baja(const so_suceso *s)
{
	pestana *p = PA;
	sitio z = eq_que_hay(s->x, s->y);
	int ctrl = (s->mods & SO_CON_CONTROL) || so_control(), mayus = s->mods & SO_CON_MAYUS;

	E.raton_x = s->x;
	E.raton_y = s->y;
	E.pulsado = z;
	E.pulsado_x = s->x;
	E.pulsado_y = s->y;
	E.pulsado_mods = s->mods | (ctrl ? SO_CON_CONTROL : 0);
	if (E.zona == Z_RENOMBRA && !(z.que == EN_ENTRADA && z.cual == E.renombra_i && cm_dentro(&E.renombra, s->x, s->y)))
		eq_renombra_acaba(1);
	if (E.zona == Z_RUTA && z.que != EN_RUTA)
		E.zona = Z_LISTA;
	if (E.zona == Z_BUSCA && z.que != EN_BUSCA)
		E.zona = Z_LISTA;
	E.sucio = 1;
	if (s->botones & SO_BOTON_DER) {
		if (z.que == EN_ENTRADA) {
			if (!p->l.e[p->vis[z.cual]].elegido) {
				eq_elige_todo(0);
				p->l.e[p->vis[z.cual]].elegido = 1;
			}
			p->foco = p->ancla = z.cual;
			eq_menu_contexto(s->x, s->y, z.cual);
		} else if (z.que == EN_VACIO) {
			eq_elige_todo(0);
			eq_menu_contexto(s->x, s->y, -1);
		}
		return;
	}
	switch (z.que) {
	case EN_PESTANA:
		if (z.cual != E.pa) {
			E.pa = z.cual;
			cm_pon(&E.busca, PA->lugar == L_BUSCAR || PA->filtro[0] ? PA->filtro : "");
			E.zona = Z_LISTA;
			{
				char t[300], w[400];

				eq_titulo_lugar(PA, t, sizeof t);
				fmt(w, sizeof w, "%s \xe2\x80\x94 Archivos", t);
				so_titulo(E.v, w);
			}
		}
		break;
	case EN_PESTANA_CERRAR:
		eq_pestana_cierra(z.cual);
		break;
	case EN_PESTANA_NUEVA:
		eq_pestana_nueva(p->lugar == L_BUSCAR ? L_CARPETA : p->lugar, p->ruta);
		break;
	case EN_BOTON:
		boton(z.cual);
		break;
	case EN_MIGA: {
		const char *r = eq_miga_ruta(z.cual);

		if (r) {
			char x[RUTA];
			int v;

			copia(x, r, sizeof x);
			v = vo_de(E.vol, E.nvol, x);
			if (!strcmp(x, "/") && v < 0)
				eq_ve(p, L_EQUIPO, NULL, 1);
			else
				eq_ve(p, L_CARPETA, x, 1);
		}
		break;
	}
	case EN_RUTA:
		if (E.zona != Z_RUTA) {
			E.zona = Z_RUTA;
			cm_pon(&E.ruta, p->lugar == L_CARPETA || p->lugar == L_BUSCAR ? p->ruta : "");
			E.ruta.foco = 1;
		} else
			cm_raton(&E.ruta, s->x, s->veces, 0);
		break;
	case EN_BUSCA:
		E.zona = Z_BUSCA;
		E.busca.foco = 1;
		cm_raton(&E.busca, s->x, s->veces, 0);
		break;
	case EN_LATERAL:
		a_sitio(z);
		break;
	case EN_LATERAL_EXPULSAR:
		eq_expulsa(z.cual);
		break;
	case EN_VOLUMEN_EXPULSAR:
		eq_expulsa(z.cual);
		break;
	case EN_ENTRADA:
		if (E.zona == Z_RENOMBRA) {
			cm_raton(&E.renombra, s->x, s->veces, 0);
			break;
		}
		if (s->veces >= 2 && !ctrl && !mayus) {
			eq_mueve_foco(z.cual, 0, 0);
			eq_abre_entrada(z.cual, 0);
			break;
		}
		if (ctrl) {
			p->l.e[p->vis[z.cual]].elegido ^= 1;
			p->foco = p->ancla = z.cual;
		} else if (mayus)
			eq_mueve_foco(z.cual, 1, 0);
		else if (!p->l.e[p->vis[z.cual]].elegido)
			eq_mueve_foco(z.cual, 0, 0);
		else
			p->foco = z.cual;
		E.zona = Z_LISTA;
		if (E.previa)
			eq_previa_pon();
		break;
	case EN_VACIO:
		if (!ctrl)
			eq_elige_todo(0);
		E.zona = Z_LISTA;
		E.arrastra = 2;
		E.banda_x0 = s->x;
		E.banda_y0 = s->y + p->desp;
		break;
	case EN_CABECERA: {
		static const int o[] = { ORD_NOMBRE, ORD_TAMANO, ORD_CLASE, ORD_FECHA, ORD_ORIGEN, ORD_BORRADO };
		int k = o[z.cual];

		if (p->orden == k)
			p->desc = !p->desc;
		else {
			p->orden = k;
			p->desc = 0;
		}
		eq_filtra(p);
		dice("equipo: orden %d%s", p->orden, p->desc ? " (de más a menos)" : "");
		break;
	}
	case EN_TRABAJO_CANCELAR:
		if (z.cual < E.ntr) {
			E.tr[z.cual]->cancela = 1;
			tr_responde(E.tr[z.cual], RESP_CANCELAR, 0);
			dice("equipo: cancelado por el usuario");
		}
		break;
	case EN_AVISO_CERRAR:
		E.aviso[0] = 0;
		break;
	case EN_AVISO_BOTON:
		eq_aviso_accion(E.aviso_accion);
		break;
	case EN_DESP: {
		ui_desp d;
		int en, paso = E.celda_al;

		d.x = E.lx + E.lan;
		d.y = E.ly;
		d.an = ui_esc(14);
		d.al = E.lal;
		d.total = eq_alto_total();
		d.visto = E.lal;
		d.pos = p->desp;
		en = ui_desp_en(&d, s->x, s->y);
		if (en == 1)
			p->desp -= paso;
		else if (en == 2)
			p->desp += paso;
		else if (en == 3)
			p->desp -= E.lal;
		else if (en == 4)
			p->desp += E.lal;
		else if (en == 5) {
			E.arrastra = 3;
			E.desp0 = p->desp;
		}
		{
			int max = eq_alto_total() - E.lal;

			if (p->desp > max)
				p->desp = max;
			if (p->desp < 0)
				p->desp = 0;
		}
		break;
	}
	}
}

static void mueve(const so_suceso *s)
{
	pestana *p = PA;
	sitio z;

	E.raton_x = s->x;
	E.raton_y = s->y;
	z = eq_que_hay(s->x, s->y);
	if (!(s->botones & SO_BOTON_IZQ)) {
		if (E.arrastra) {
			E.arrastra = 0;
			E.sucio = 1;
		}
		if (!igual_sitio(z, E.encima)) {
			E.encima = z;
			E.sucio = 1;
		}
		return;
	}
	switch (E.arrastra) {
	case 0:
		if (E.pulsado.que == EN_ENTRADA && E.zona == Z_LISTA && p->lugar != L_EQUIPO
		    && abs(s->x - E.pulsado_x) + abs(s->y - E.pulsado_y) > ui_esc(8)) {
			E.arrastra = 1;
			if (!p->l.e[p->vis[E.pulsado.cual]].elegido) {
				eq_elige_todo(0);
				p->l.e[p->vis[E.pulsado.cual]].elegido = 1;
			}
			dice("equipo: arrastra");
		} else if ((E.pulsado.que == EN_BUSCA && E.zona == Z_BUSCA) || (E.pulsado.que == EN_RUTA && E.zona == Z_RUTA)) {
			cm_raton(E.zona == Z_BUSCA ? &E.busca : &E.ruta, s->x, 1, 1);
			E.sucio = 1;
		}
		break;
	case 1:
		E.soltar = eq_puede_soltar(z) ? z : (sitio){ EN_NADA, 0 };
		E.sucio = 1;
		break;
	case 2:
		/* (y la lista corre si se sale por arriba o por abajo) */
		if (s->y > E.ly + E.lal - ui_esc(10))
			p->desp += ui_esc(20);
		else if (s->y < E.ly + ui_esc(10))
			p->desp -= ui_esc(20);
		{
			int max = eq_alto_total() - E.lal;

			if (p->desp > max)
				p->desp = max;
			if (p->desp < 0)
				p->desp = 0;
		}
		elige_en_banda();
		E.sucio = 1;
		break;
	case 3: {
		ui_desp d;

		d.x = E.lx + E.lan;
		d.y = E.ly;
		d.an = ui_esc(14);
		d.al = E.lal;
		d.total = eq_alto_total();
		d.visto = E.lal;
		d.pos = E.desp0;
		p->desp = ui_desp_arrastra(&d, E.desp0, E.pulsado_y, s->y);
		E.sucio = 1;
		break;
	}
	}
}

static void sube(const so_suceso *s)
{
	pestana *p = PA;

	E.raton_x = s->x;
	E.raton_y = s->y;
	if (E.arrastra == 1) {
		sitio z = eq_que_hay(s->x, s->y);

		if (eq_puede_soltar(z)) {
			E.soltar = z;
			{
				int c = eq_soltar_copia();

				dice("equipo: suelta (%s)", c ? "copiar" : "mover");
				eq_suelta_en(z, c);
			}
		}
	} else if (E.arrastra == 0 && E.pulsado.que == EN_ENTRADA && !(E.pulsado_mods & (SO_CON_CONTROL | SO_CON_MAYUS))
		   && E.zona == Z_LISTA && E.pulsado.cual < p->n_vis) {
		int i, otros = 0;

		for (i = 0; i < p->n_vis; i++)
			if (i != E.pulsado.cual && p->l.e[p->vis[i]].elegido)
				otros++;
		if (otros)
			eq_mueve_foco(E.pulsado.cual, 0, 0);
	}
	E.arrastra = 0;
	E.soltar.que = EN_NADA;
	E.pulsado.que = EN_NADA;
	E.sucio = 1;
}

static void rueda(const so_suceso *s)
{
	pestana *p = PA;
	int max;

	if (s->x < E.lx || s->x > E.an - E.w_prev)
		return;
	p->desp -= s->pasos * (E.celda_al > lz_ui_alto() * 3 ? E.celda_al / 2 : E.celda_al * 3);
	max = eq_alto_total() - E.lal;
	if (p->desp > max)
		p->desp = max;
	if (p->desp < 0)
		p->desp = 0;
	E.sucio = 1;
}

static int trabajando(void)
{
	int i;

	for (i = 0; i < E.ntr; i++)
		if (!tr_acabado(E.tr[i]))
			return 1;
	return 0;
}

/* ---- lo de cada rato: los trabajos, los discos, la carpeta al día ---- */
static void cada_rato(void)
{
	static u32 t_vol, t_firma;
	u32 ahora = so_tics(), hz = so_hz();
	pestana *p = PA;

	eq_trabajos();
	if (ahora - t_vol > hz * 3 / 2) {
		t_vol = ahora;
		if (vo_cambio())
			eq_lee_volumenes();
	}
	if (ahora - t_firma > hz * 5 / 2) {
		t_firma = ahora;
		if (p->lugar == L_CARPETA && !trabajando() && E.zona != Z_RENOMBRA && !E.arrastra) {
			u64 f = eq_firma(p->ruta);

			if (f != p->firma) {
				dice("equipo: la carpeta ha cambiado: al día");
				eq_recarga(p);
			}
		}
	}
	if (E.aviso[0] && (i32)(ahora - E.aviso_hasta) > 0 && !E.aviso_boton[0]) {
		E.aviso[0] = 0;
		E.sucio = 1;
	}
	if (trabajando())
		E.sucio = 1;	/* (la barra de progreso) */
}

/* (las pruebas en Linux: con EQUIPO_ESPERA, cada suceso del guion espera a
 * que acabe lo de fondo, para que las capturas sean siempre iguales) */
static void espera_fondo(void)
{
	int k;

	if (!getenv("EQUIPO_ESPERA"))
		return;
	for (k = 0; k < 3000; k++) {
		int busca = 0, i;

		for (i = 0; i < E.np; i++)
			if (E.P[i]->bu && !E.P[i]->bu->acabado)
				busca = 1;
		cada_rato();
		if (E.preguntando || E.cuadro)
			break;
		if (!trabajando() && !busca && !mi_ocupado())
			break;
		usleep(10000);
	}
	cada_rato();
}

static int abre_sin_ventana(const char *r)
{
	extern int eq_abre_ruta(const char *r);

	return eq_abre_ruta(r);
}

int ofi_principal(const char *args)
{
	char a[RUTA], *q;
	const char *h = getenv("HOME");
	int pan, pal, an, al, lugar = L_CARPETA;
	char ruta[RUTA];

	copia(a, args ? args : "", sizeof a);
	/* (las comillas de los argumentos con espacios) */
	q = a;
	while (*q == ' ')
		q++;
	if (!strncmp(q, "--oscuro", 8) || !strncmp(q, "--claro", 7)) {
		setenv("OFI_TEMA", q[2] == 'o' ? "oscuro" : "claro", 1);
		q += q[2] == 'o' ? 8 : 7;
		while (*q == ' ')
			q++;
	}
	if (*q == '"') {
		char *z = strrchr(q + 1, '"');

		q++;
		if (z)
			*z = 0;
	}
	letras_inicia();
	hoy_inicia("equipo");
	if (!strncmp(q, "/ABRIR ", 7)) {
		/* ([h64-menu-inicio] la ruta con espacios llega entre comillas: lo
		 * que busca el menú Inicio en los archivos de la casa) */
		char *r = q + 7;

		if (r[0] == '"' && r[1] && r[strlen(r) - 1] == '"') {
			r[strlen(r) - 1] = 0;
			r++;
		}
		return abre_sin_ventana(r) ? 0 : 1;
	}
	if (iguales_sin_caja(q, "/PAPELERA"))
		lugar = L_PAPELERA;
	else if (iguales_sin_caja(q, "/EQUIPO"))
		lugar = L_EQUIPO;
	if (q[0] == '/' && lugar == L_CARPETA)
		copia(ruta, q, sizeof ruta);
	else if (h && h[0] && strcmp(h, "/"))
		copia(ruta, h, sizeof ruta);
	else {
		copia(ruta, "/", sizeof ruta);
		if (lugar == L_CARPETA)
			lugar = L_EQUIPO;
	}
	so_pantalla(&pan, &pal);
	an = pan * 4 / 5;
	al = pal * 4 / 5;
	if (an < 900)
		an = pan < 900 ? pan : 900;
	if (al < 600)
		al = pal < 600 ? pal : 600;
#ifndef OFI_HISPA64
	if (getenv("OFI_VENTANA")) {	/* (en Linux, la ventana de mentira mide eso) */
		const char *t = getenv("OFI_VENTANA");

		an = atoi(t);
		if (strchr(t, 'x'))
			al = atoi(strchr(t, 'x') + 1);
	}
#endif
	E.v = so_ventana("Archivos", an, al);
	if (!E.v)
		return 1;
	so_centra(E.v);
	E.an = an;
	E.al = al;
	if (!lz_nuevo(&E.L, an, al))
		return 1;
#ifdef OFI_HISPA64
	E.dice_sitios = 1;
#else
	E.dice_sitios = getenv("EQUIPO_SITIOS") != NULL;
#endif
	vo_cambio();
	E.nvol = vo_lee(E.vol, MAX_VOL);
	E.papelera_llena = pp_hay_algo();
	eq_pestana_nueva(lugar, ruta);
	dice("equipo: lista (tema %s, letra %d)", ui_t->nombre, lz_ui_alto());
	for (;;) {
		so_suceso s;
		int hay;

		if (E.sucio)
			eq_pinta();
		espera_fondo();
		if (E.sucio)
			eq_pinta();
		hay = so_lee_suceso_plazo(E.v, &s, 150);
		if (!hay) {
			cada_rato();
			continue;
		}
		if (s.clase == SO_SALE)
			break;
		if (s.clase == SO_TAMANO && s.x > 0 && s.y > 0) {
			lz_suelta(&E.L);
			if (!lz_nuevo(&E.L, s.x, s.y))
				break;
			E.an = s.x;
			E.al = s.y;
			E.sucio = 1;
			continue;
		}
		if (E.cuadro) {
			ui_cuadro *qq = E.cuadro;

			if (s.clase == SO_CERRAR) {
				qq->cerrado = -1;
			} else if (s.clase == SO_MENU && s.etiqueta != UI_ETIQUETA_MENU)
				continue;
			else
				ui_cuadro_suceso(qq, E.v, &s);
			if (qq->cerrado != -9999) {
				int id = qq->cerrado;
				void (*f)(int) = E.al_cerrar;

				E.cuadro = NULL;
				E.al_cerrar = NULL;
				dice("equipo: cuadro cerrado (%d)", id);
				if (f)
					f(id);
			}
			E.sucio = 1;
			continue;
		}
		switch (s.clase) {
		case SO_CERRAR:
			if (trabajando()) {
				static u32 avisado;

				if (!avisado || so_tics() - avisado > 5 * so_hz()) {
					avisado = so_tics();
					eq_avisa(PI_ACERCA, "Aún se está copiando: espere a que acabe o cancélelo (cerrar otra vez lo corta).");
					break;
				}
			}
			goto fuera;
		case SO_TECLA:
			if (tecla(&s))
				goto fuera;
			break;
		case SO_BAJA:
			baja(&s);
			break;
		case SO_MUEVE:
			mueve(&s);
			break;
		case SO_SUBE:
			sube(&s);
			break;
		case SO_RUEDA:
			rueda(&s);
			break;
		case SO_MENU:
			eq_menu_eleccion(s.etiqueta, s.opcion);
			break;
		case SO_FOCO:
			E.sucio = 1;
			break;
		}
	}
fuera:
	dice("equipo: adiós");
	so_cierra_ventana(E.v);
	return 0;
}
