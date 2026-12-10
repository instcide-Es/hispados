/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/facturas.c - Facturas de la Oficina 64 (docs/
 * 64/HISPA-64.md, «La Oficina 64, tanda 3»): la ventana. La cinta con
 * Facturas, Clientes, Productos, Empresa y Ver; a la izquierda las facturas
 * (número, fecha, cliente, total y si está cobrada: con su palabra y un
 * círculo lleno o vacío, nunca solo el color) y a la derecha la elegida, con
 * sus líneas y sus totales. Deshacer sin límite, el guardado automático con
 * la recuperación, el PDF al momento, imprimir y el libro en CSV.
 * Sin ventana (las pruebas y los guiones): --muestra, --totales, --pdf,
 * --csv, --comprueba, --nif, --nueva, --quita, --rectifica, --vuelca; y
 * (auditoría 06/12/2026) --linea, --operacion, --cobrada y --emite. Las
 * facturas nacen en borrador («Borrador N», sin número) y se emiten
 * («Emitir», Ctrl+E): entonces se les pone el número y ya no se cambian. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "o64.h"
#include "imagen.h"
#include "facturas.h"
#include "retro.h"

const char ofi_programa[] = "FACTURAS";

static fa_libro L;
static char ruta[900];
static u32 version = 1, guardada = 1;
static o64_pila pila;
static int sel_f = -1, sel_l = -1, sel_c = -1, sel_p = -1;
static int filtro;		/* 0 todas, 1 pendientes, 2 cobradas */
static int vis[100000], n_vis;	/* las facturas que se ven, de la más nueva a la más vieja */
static int prim_f, prim_c, prim_p;	/* la primera fila que se ve */
static int saliendo;

/* ---- las órdenes ---- */
enum {
	O_NUEVA = 1, O_RECTIFICA, O_CAMBIA_F, O_LINEA_NUEVA, O_LINEA_CAMBIA, O_LINEA_QUITA, O_COBRADA, O_PDF, O_IMPRIMIR,
	O_CSV, O_ABRIR, O_GUARDAR, O_GUARDAR_COMO, O_QUITA_F, O_DESHACER, O_REHACER,
	O_CLI_NUEVO, O_CLI_CAMBIA, O_CLI_QUITA, O_CLI_FACTURA,
	O_PRO_NUEVO, O_PRO_CAMBIA, O_PRO_QUITA,
	O_EMPRESA, O_LOGO, O_LOGO_QUITA, O_SERIE, O_COMPRUEBA,
	O_VER_TODAS, O_VER_PEND, O_VER_COBR, O_NUEVO_LIBRO, O_EMITIR,
	O_RECIBIDAS	/* (las gamas de antes) las facturas recibidas que vienen de Facturas de Hispa-386 */
};
enum { P_FACTURAS, P_CLIENTES, P_PRODUCTOS, P_EMPRESA, P_VER };

#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define SEP { .tipo = UB_SEPARA }
#ifdef OFI_CLASICA
#define DONDE_EMPRESA "menú Empresa"
#define EN_EMPRESA "el menú Empresa"
#define DONDE_VER "menú Ver"
/* (la cara clásica de Hispa-Pentium, ap_clasica.c: los menús desplegables
 * como los de Pluma 2, con sus atajos, y debajo una barra de herramientas;
 * lo que se ve, las facturas, los clientes, los productos o la empresa, se
 * elige en «Ver» (o con el menú de cada cosa), y no con la pestaña) */
enum { O_VISTA_FAC = 200, O_VISTA_CLI, O_VISTA_PRO, O_VISTA_EMP };
static int vista_fac = P_FACTURAS;
#define VISTA vista_fac
#define M(i, t, ro) { .id = (i), .tipo = (t), .rotulo = (ro) }
static ui_boton m_archivo[] = {
	M(O_NUEVO_LIBRO, UB_BOTON, "Libro nuevo (otra empresa)..."), M(O_ABRIR, UB_BOTON, "Abrir otro libro... (Ctrl+A)"),
	M(O_GUARDAR, UB_BOTON, "Guardar (Ctrl+G)"), M(O_GUARDAR_COMO, UB_BOTON, "Guardar como... (Ctrl+Mayús+G)"), SEP,
	M(O_PDF, UB_BOTON, "La factura en PDF (Ctrl+P)"), M(O_IMPRIMIR, UB_BOTON, "Imprimir la factura..."),
	M(O_CSV, UB_BOTON, "El libro de facturas emitidas (CSV)..."), M(O_RECIBIDAS, UB_BOTON, "Las facturas recibidas..."), SEP, M(AP_SALIR, UB_BOTON, "Salir"),
};
static ui_boton m_edicion[] = {
	M(O_DESHACER, UB_BOTON, "Deshacer (Ctrl+Z)"), M(O_REHACER, UB_BOTON, "Rehacer (Ctrl+Y)"),
};
static ui_boton m_ver[] = {
	M(O_VISTA_FAC, UB_CONMUTA, "Facturas"), M(O_VISTA_CLI, UB_CONMUTA, "Clientes"), M(O_VISTA_PRO, UB_CONMUTA, "Productos"),
	M(O_VISTA_EMP, UB_CONMUTA, "La empresa y las series"), SEP, M(O_VER_TODAS, UB_CONMUTA, "Todas las facturas"),
	M(O_VER_PEND, UB_CONMUTA, "Solo las pendientes de cobro"), M(O_VER_COBR, UB_CONMUTA, "Solo las cobradas"),
};
static ui_boton m_fact[] = {
	M(O_NUEVA, UB_BOTON, "Factura nueva (Ctrl+U)"), M(O_CAMBIA_F, UB_BOTON, "Cambiar los datos... (Intro)"),
	M(O_EMITIR, UB_BOTON, "Emitir (Ctrl+E)"), M(O_RECTIFICA, UB_BOTON, "Rectificar..."), SEP,
	M(O_LINEA_NUEVA, UB_BOTON, "Añadir una línea... (Ctrl+L)"), M(O_LINEA_CAMBIA, UB_BOTON, "Cambiar la línea..."),
	M(O_LINEA_QUITA, UB_BOTON, "Quitar la línea (Supr)"), SEP, M(O_COBRADA, UB_CONMUTA, "Cobrada"), SEP,
	M(O_QUITA_F, UB_BOTON, "Quitar el borrador"),
};
static ui_boton m_cli[] = {
	M(O_CLI_NUEVO, UB_BOTON, "Cliente nuevo... (Ctrl+U)"), M(O_CLI_CAMBIA, UB_BOTON, "Cambiar el cliente... (Intro)"),
	M(O_CLI_QUITA, UB_BOTON, "Quitar el cliente"), SEP, M(O_CLI_FACTURA, UB_BOTON, "Una factura para este cliente..."),
};
static ui_boton m_pro[] = {
	M(O_PRO_NUEVO, UB_BOTON, "Producto nuevo... (Ctrl+U)"), M(O_PRO_CAMBIA, UB_BOTON, "Cambiar el producto... (Intro)"),
	M(O_PRO_QUITA, UB_BOTON, "Quitar el producto"),
};
static ui_boton m_emp[] = {
	M(O_EMPRESA, UB_BOTON, "Datos de la empresa..."), M(O_LOGO, UB_BOTON, "Logotipo..."), M(O_LOGO_QUITA, UB_BOTON, "Sin logotipo"), SEP,
	M(O_SERIE, UB_BOTON, "Serie nueva..."), M(O_COMPRUEBA, UB_BOTON, "Comprobar la numeración"),
};
static ui_boton m_ayuda[] = {
	M(AP_AYUDA, UB_BOTON, "Ayuda: las teclas (F1)"), SEP, M(AP_OPCION + 3, UB_BOTON, "Acerca de Facturas"),
};
#undef M
/* la barra de herramientas */
static ui_boton rapidos[] = {
	B(O_NUEVO_LIBRO, UB_BOTON, IC_NUEVO, "Un libro de facturas nuevo (otra empresa)", NULL),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir otro libro de facturas (Ctrl+A)", NULL),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL), SEP,
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir la factura", NULL),
	B(O_PDF, UB_BOTON, IC_PDF, "La factura en PDF, al lado del libro, al momento (Ctrl+P)", NULL), SEP,
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite", NULL), B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL), SEP,
	B(O_NUEVA, UB_BOTON, IC_NADA, "Una factura nueva, en borrador: el número se le pone al emitirla (Ctrl+U)", "Nueva"),
	B(O_EMITIR, UB_BOTON, IC_NADA, "Emitir el borrador: se le pone su número y la fecha de hoy, y ya no se podrá cambiar (Ctrl+E)", "Emitir"),
	B(O_LINEA_NUEVA, UB_BOTON, IC_TABLA, "Añadir una línea (un producto o lo que sea) (Ctrl+L)", NULL),
	B(O_COBRADA, UB_CONMUTA, IC_NADA, "Cobrada (con la fecha de hoy) o pendiente de cobro", "Cobrada"), SEP,
	B(O_VISTA_FAC, UB_CONMUTA, IC_NADA, "Ver las facturas", "Facturas"), B(O_VISTA_CLI, UB_CONMUTA, IC_NADA, "Ver los clientes", "Clientes"),
	B(O_VISTA_PRO, UB_CONMUTA, IC_NADA, "Ver los productos", "Productos"),
	B(O_VISTA_EMP, UB_CONMUTA, IC_NADA, "Ver la empresa: sus datos, el logotipo y las series", "Empresa"),
};
#undef B
#undef SEP
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Archivo", m_archivo, NP(m_archivo) }, { "&Edición", m_edicion, NP(m_edicion) }, { "&Ver", m_ver, NP(m_ver) },
	{ "Fac&turas", m_fact, NP(m_fact) }, { "&Clientes", m_cli, NP(m_cli) }, { "&Productos", m_pro, NP(m_pro) },
	{ "E&mpresa", m_emp, NP(m_emp) }, { "&?", m_ayuda, NP(m_ayuda) },
};
/* lo que se ve con cada menú (lo de las facturas, de los clientes...) */
static const int vista_del_menu[] = { -1, -1, -1, P_FACTURAS, P_CLIENTES, P_PRODUCTOS, P_EMPRESA, -1 };
#else
#define VISTA A.cinta.activa
#define DONDE_EMPRESA "pestaña Empresa"
#define EN_EMPRESA "la pestaña Empresa"
#define DONDE_VER "pestaña Ver"
static ui_boton c_fact[] = {
	B(O_NUEVA, UB_BOTON, IC_NUEVO, "Una factura nueva, en borrador: el número se le pone al emitirla (Ctrl+U)", "Nueva"),
	B(O_CAMBIA_F, UB_BOTON, IC_NADA, "Cambiar la fecha de la operación, el cliente, la retención o la forma de pago del borrador; de una emitida, solo el cobro (Intro)", "Datos"),
	/* (auditoría 06/12/2026) */
	B(O_EMITIR, UB_BOTON, IC_NADA, "Emitir el borrador: se le pone su número y la fecha de hoy, y ya no se podrá cambiar (Ctrl+E)", "Emitir"),
	B(O_RECTIFICA, UB_BOTON, IC_NADA, "Corregir o anular la factura emitida: se hace una rectificativa", "Rectificar"),
	SEP,
	B(O_LINEA_NUEVA, UB_BOTON, IC_TABLA, "Añadir una línea (un producto o lo que sea) (Ctrl+L)", "Añadir línea"),
	B(O_LINEA_CAMBIA, UB_BOTON, IC_NADA, "Cambiar la línea elegida", "Cambiar línea"),
	B(O_LINEA_QUITA, UB_BOTON, IC_NADA, "Quitar la línea elegida (Supr)", "Quitar línea"),
	SEP,
	B(O_COBRADA, UB_CONMUTA, IC_NADA, "Cobrada (con la fecha de hoy) o pendiente de cobro", "Cobrada"),
	SEP,
	B(O_PDF, UB_BOTON, IC_PDF, "La factura en PDF, al lado del libro, al momento (Ctrl+P)", "PDF"),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir la factura", "Imprimir"),
	B(O_CSV, UB_BOTON, IC_NADA, "El libro de facturas emitidas del año, en CSV (para la gestoría o Cuentas)", "Libro CSV"),
	B(O_RECIBIDAS, UB_BOTON, IC_NADA, "Las facturas recibidas (las que vienen de Facturas de Hispa-386): verlas, marcarlas pagadas y sacarlas en CSV", "Recibidas"),
	SEP,
	B(O_QUITA_F, UB_BOTON, IC_NADA, "Quitar el borrador (una factura emitida no se quita: se corrige con una rectificativa)", "Quitar"),
};
static ui_boton c_cli[] = {
	B(O_CLI_NUEVO, UB_BOTON, IC_NUEVO, "Un cliente nuevo (Ctrl+U)", "Nuevo cliente"),
	B(O_CLI_CAMBIA, UB_BOTON, IC_NADA, "Cambiar los datos del cliente elegido (Intro)", "Cambiar"),
	B(O_CLI_QUITA, UB_BOTON, IC_NADA, "Quitar el cliente elegido (sus facturas se quedan como están)", "Quitar"),
	SEP,
	B(O_CLI_FACTURA, UB_BOTON, IC_NADA, "Una factura nueva para este cliente", "Facturarle"),
};
static ui_boton c_pro[] = {
	B(O_PRO_NUEVO, UB_BOTON, IC_NUEVO, "Un producto o servicio nuevo (Ctrl+U)", "Nuevo producto"),
	B(O_PRO_CAMBIA, UB_BOTON, IC_NADA, "Cambiar el elegido (Intro)", "Cambiar"),
	B(O_PRO_QUITA, UB_BOTON, IC_NADA, "Quitar el elegido", "Quitar"),
};
static ui_boton c_emp[] = {
	B(O_EMPRESA, UB_BOTON, IC_NADA, "El nombre, el NIF, la dirección, el IBAN y el pie legal", "Datos de la empresa"),
	B(O_LOGO, UB_BOTON, IC_IMAGEN, "El logotipo de las facturas (PNG o JPG)", "Logotipo"),
	B(O_LOGO_QUITA, UB_BOTON, IC_NADA, "Sin logotipo", "Sin logotipo"),
	SEP,
	B(O_SERIE, UB_BOTON, IC_NADA, "Una serie nueva (otro año, otra tienda, las rectificativas)", "Serie nueva"),
	B(O_COMPRUEBA, UB_BOTON, IC_NADA, "Comprobar que la numeración no tiene huecos y las fechas van en orden", "Comprobar"),
	SEP,
	B(O_NUEVO_LIBRO, UB_BOTON, IC_NUEVO, "Un libro de facturas nuevo (otra empresa)", "Libro nuevo"),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir otro libro de facturas (Ctrl+A)", "Abrir"),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", "Guardar"),
	B(O_GUARDAR_COMO, UB_BOTON, IC_NADA, "Guardar con otro nombre (Ctrl+Mayús+G)", "Guardar como"),
};
static ui_boton c_ver[] = {
	B(O_VER_TODAS, UB_CONMUTA, IC_NADA, "Todas las facturas", "Todas"),
	B(O_VER_PEND, UB_CONMUTA, IC_NADA, "Solo las pendientes de cobro", "Pendientes"),
	B(O_VER_COBR, UB_CONMUTA, IC_NADA, "Solo las cobradas", "Cobradas"),
};
static ui_boton rapidos[12] = {
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL),
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite", NULL),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	B(O_PDF, UB_BOTON, IC_PDF, "La factura en PDF, al momento (Ctrl+P)", NULL),
};
#undef B
#undef SEP
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Facturas", c_fact, NP(c_fact) }, { "&Clientes", c_cli, NP(c_cli) }, { "&Productos", c_pro, NP(c_pro) },
	{ "&Empresa", c_emp, NP(c_emp) }, { "&Ver", c_ver, NP(c_ver) },
};

#endif

/* ---- lo de cada día ---- */
static void hoy_iso(char *d)
{
	struct tm m;
	const char *fijo = getenv("FACTURAS_HOY");

	/* (auditoría 06/12/2026) solo para las pruebas: «hoy» fijo (como
	 * 2026-11-22); sin ella (o si no vale), el reloj de verdad */
	if (fijo && !fa_fecha_lee(fijo, d))
		return;
	ap_local(ap_ahora(), &m);
	char t[40];

	snprintf(t, sizeof t, "%04d-%02d-%02d", m.tm_year + 1900, m.tm_mon + 1, m.tm_mday);
	copia(d, t, 11);
}

static int ano_de_hoy(void)
{
	char d[11];

	hoy_iso(d);
	return atoi(d);
}

static fa_factura *factura(void)
{
	return sel_f >= 0 && sel_f < L.nf ? &L.f[sel_f] : NULL;
}

/* (auditoría 06/12/2026) los borradores no tienen número: «Borrador N» (N,
 * el orden entre los borradores del libro); y de vuelta, el N-ésimo */
static int borrador_n(const fa_libro *b, int i)
{
	int k, n = 0;

	for (k = 0; k <= i && k < b->nf; k++)
		if (!b->f[k].emitida)
			n++;
	return n;
}

static int borrador_i(const fa_libro *b, int n)
{
	int k;

	for (k = 0; k < b->nf; k++)
		if (!b->f[k].emitida && --n == 0)
			return k;
	return -1;
}

static const char *nombre_f(const fa_libro *b, int i, char *d, u32 cabe)
{
	if (b->f[i].emitida)
		copia(d, b->f[i].numero, cabe);
	else
		fmt(d, cabe, "Borrador %d", borrador_n(b, i));
	return d;
}

/* lo que se dice al querer cambiar una emitida */
static void no_se_cambia(const fa_factura *f)
{
	ap_avisa("La factura %s ya está emitida: no se puede cambiar. Para corregirla, haga una rectificativa (botón «Rectificar»)", f->numero);
}

static void rehaz_vista(void)
{
	int i, k = 0;

	n_vis = 0;
	for (i = L.nf - 1; i >= 0 && n_vis < NP(vis); i--)
		if (filtro == 0 || (filtro == 1 && !L.f[i].cobrada) || (filtro == 2 && L.f[i].cobrada))
			vis[n_vis++] = i;
	/* (de la fecha más nueva a la más vieja; con la misma, por el número) */
	for (i = 1; i < n_vis; i++)
		for (k = i; k > 0; k--) {
			const fa_factura *a = &L.f[vis[k - 1]], *b = &L.f[vis[k]];
			int c = strcmp(a->fecha, b->fecha);

			if (c > 0 || (c == 0 && strcmp(a->numero, b->numero) >= 0))
				break;
			c = vis[k];
			vis[k] = vis[k - 1];
			vis[k - 1] = c;
		}
	if (sel_f >= L.nf)
		sel_f = L.nf - 1;
	if (sel_c >= L.nc)
		sel_c = L.nc - 1;
	if (sel_p >= L.np)
		sel_p = L.np - 1;
	{
		fa_factura *f = factura();

		if (!f || sel_l >= f->nl)
			sel_l = f && f->nl ? f->nl - 1 : -1;
	}
}

static void titulo(void)
{
	char t[400];

	fmt(t, sizeof t, "%s%s — Facturas", version != guardada ? "*" : "", sin_carpeta(ruta));
	so_titulo(A.v, t);
}

/* un cambio: la foto para deshacer, la versión (el guardado automático) */
static void cambio(const char *que)
{
	char *t;
	u32 n = fa_escribe(&L, &t);

	if (t) {
		o64_pila_pon(&pila, t, n);
		free(t);
	}
	version++;
	rehaz_vista();
	titulo();
	dice("facturas: cambio: %s", que);
	A.sucio = 1;
}

static void pon_libro(fa_libro *n)
{
	fa_libro_suelta(&L);
	L = *n;
	rehaz_vista();
}

static void deshaz(int atras)
{
	u32 n;
	const u8 *d = atras ? o64_pila_atras(&pila, &n) : o64_pila_adelante(&pila, &n);
	fa_libro nl;
	const char *e;

	if (!d) {
		ap_avisa(atras ? "No hay nada que deshacer" : "No hay nada que rehacer");
		return;
	}
	if (fa_lee(&nl, (const char *)d, n, &e))
		return;
	pon_libro(&nl);
	version++;
	titulo();
	ap_avisa(atras ? "Deshecho" : "Rehecho");
	A.sucio = 1;
}

/* ---- guardar y abrir ---- */
static int escribe_en(const char *r)
{
	char *t;
	u32 n = fa_escribe(&L, &t);
	const char *e = NULL;
	int k;

	if (!t)
		return -1;
	k = o64_escribe(r, t, n, &e);
	free(t);
	if (k)
		ap_avisa("No se ha podido guardar %s: %s", sin_carpeta(r), e);
	return k;
}

static void (*luego)(void);

static int viejo;
static int guarda(void)
{
	if (escribe_en(ruta))
		return -1;
	viejo = 0;
	guardada = version;
	rec_quita();
	titulo();
	ap_avisa("Guardado: %s", sin_carpeta(ruta));
	dice("facturas: guardado %s", ruta);
	return 0;
}

static void foto_inicial(void)
{
	char *t;
	u32 n = fa_escribe(&L, &t);

	o64_pila_vacia(&pila);
	if (t) {
		o64_pila_pon(&pila, t, n);
		free(t);
	}
}

/* ---- el archivo de Facturas de Hispa-386 y Hispa-486 (FACTURAS.DAT): se
 * lee en un libro de hoy (facturas_386.c: nada se pierde ni se renumera) y
 * al guardar va a un .FAC nuevo a su lado; el original no se toca ---- */
/* (viejo: el libro viene de una gama de antes: RETRO_*; 0 no) */
static char ruta_vieja[900];
static char resumen_viejo[300];
static int de_386_al_empezar;
static int cli_gama;	/* (las órdenes sin ventana) el libro leído es de una gama de antes */
static int ano_de_hoy(void);

/* lee un libro: el de hoy (.FAC) o el de Hispa-386 (en *gama, RETRO_FAC386) */
static int lee_libro(fa_libro *b, const char *r, const char **e, int *gama, char *resumen, u32 cabe)
{
	u32 n = 0;
	u8 *d = so_lee_archivo(r, &n, 64u << 20, e);
	int x;

	*gama = 0;
	if (resumen && cabe)
		resumen[0] = 0;
	if (!d)
		return -1;
	if (fa_es_386(d, n)) {
		*gama = RETRO_FAC386;
		x = fa_lee_386(b, d, n, ano_de_hoy(), resumen, cabe, e);
	} else
		x = fa_lee(b, (const char *)d, n, e);
	so_suelta(d);
	return x;
}

static int abre(const char *r)
{
	fa_libro nl;
	const char *e = NULL;
	int gama = 0;

	if (lee_libro(&nl, r, &e, &gama, resumen_viejo, sizeof resumen_viejo)) {
		char t[900];

		/* (auditoría 06/12/2026) un libro que no casa no se abre: dicho en
		 * un cuadro, que no se pase por alto (abajo, solo que no se ha abierto) */
		ap_avisa("No se ha abierto %s", sin_carpeta(r));
		dice("facturas: no se abre %s: %s", sin_carpeta(r), e ? e : "?");
		fmt(t, sizeof t, "No se ha abierto «%s»: %s.\n\nEl archivo no se ha tocado.", sin_carpeta(r), e ? e : "?");
		ap_aviso_cuadro("No se puede abrir el libro", t);
		return -1;
	}
	pon_libro(&nl);
	copia(ruta, r, sizeof ruta);
	version++;
	guardada = version;
	viejo = gama;
	if (gama) {
		/* el libro nuevo, al lado, con un nombre que no haya: un .FAC que
		 * ya esté (de otra vez) no se pisa nunca: son facturas */
		char base[900];
		int k;

		copia(ruta_vieja, r, sizeof ruta_vieja);
		o64_otra_ext(ruta_vieja, "fac", ruta, sizeof ruta);
		o64_otra_ext(ruta_vieja, "", base, sizeof base);
		if (base[0])
			base[largo(base) - 1] = 0;
		for (k = 2; k < 1000 && so_existe(ruta) == 1; k++)
			fmt(ruta, sizeof ruta, "%s-%d.fac", base, k);
		guardada = version - 1;		/* (sin guardar todavía en el formato nuevo) */
		/* (ruta_vieja y no r: r puede ser la misma «ruta», que ya es la nueva) */
		ap_avisa("Abierto «%s», de Facturas de Hispa-386: %s. Al guardar va a «%s»; el original no se toca",
			 sin_carpeta(ruta_vieja), resumen_viejo, sin_carpeta(ruta));
		dice("facturas: de Hispa-386 %s: %s; se guardará en %s", ruta_vieja, resumen_viejo, ruta);
	}
	sel_f = n_vis ? vis[0] : -1;
	sel_l = sel_c = sel_p = -1;
	rehaz_vista();
	foto_inicial();
	titulo();
	dice("facturas: abierto %s: %d facturas, %d clientes, %d productos", r, L.nf, L.nc, L.np);
	A.sucio = 1;
	return 0;
}

static void al_guardar_como(const char *r, int tipo)
{
	char d[900];

	copia(d, r, sizeof d);
	{
		char e[8];

		extension(d, e);
		if (!iguales(e, "FAC"))
			anade(d, ".fac", sizeof d);
	}
	copia(ruta, d, sizeof ruta);
	if (guarda() == 0 && luego) {
		void (*f)(void) = luego;

		luego = NULL;
		f();
	}
}

static const char *const EXT_FAC[] = { "FAC", "" };
static const char *const EXT_FAC_ABRIR[] = { "FAC DAT", "" };	/* (y el FACTURAS.DAT de Hispa-386) */

static void guarda_como(void)
{
	o64_dialogo(1, "Guardar el libro de facturas como", "Libros de facturas (FAC)|Todos los archivos", EXT_FAC, ruta, 0, al_guardar_como);
}

static void al_guardar_viejo(int r)
{
	if (r == 0)
		guarda();
	else if (r == 1)
		guarda_como();
}

static void al_pregunta_guardar(int r)
{
	void (*f)(void) = luego;

	if (r == 0) {
		if (guarda() == 0) {
			luego = NULL;
			if (f)
				f();
		}
	} else if (r == 1) {
		rec_quita();
		luego = NULL;
		if (f)
			f();
	} else {
		luego = NULL;
		saliendo = 0;
	}
}

/* si hay cambios sin guardar, preguntar; luego, f */
static void antes_guardar(void (*f)(void))
{
	char t[600];

	if (version == guardada) {
		f();
		return;
	}
	luego = f;
	if (viejo)
		fmt(t, sizeof t, "«%s» es de Facturas de Hispa-386. ¿Guardarlo en el formato nuevo, «%s», a su lado? El original no se toca.",
		    sin_carpeta(ruta_vieja), sin_carpeta(ruta));
	else
	fmt(t, sizeof t, "¿Guardar los cambios de «%s»?", sin_carpeta(ruta));
	ap_pregunta("Facturas", t, "&Guardar|&No guardar|Cancelar", al_pregunta_guardar);
}

static void al_abrir(const char *r, int tipo)
{
	abre(r);
}

static void pide_abrir(void)
{
	o64_dialogo(0, "Abrir un libro de facturas", "Libros de facturas (FAC, y FACTURAS.DAT de Hispa-386)|Todos los archivos", EXT_FAC_ABRIR, ruta, 0, al_abrir);
}

static void libro_nuevo(void)
{
	fa_libro nl;
	char d[900], c[900];

	fa_libro_nuevo(&nl, ano_de_hoy());
	pon_libro(&nl);
	copia(d, ruta, sizeof d);
	{
		char *p = (char *)sin_carpeta(d);

		*p = 0;
	}
	fmt(c, sizeof c, "%sLibro nuevo.fac", d);
	copia(ruta, c, sizeof ruta);
	version++;
	guardada = version - 1;
	sel_f = sel_l = sel_c = sel_p = -1;
	foto_inicial();
	rehaz_vista();
	titulo();
	ap_avisa("Libro nuevo: ponga los datos de la empresa (" DONDE_EMPRESA ") y guárdelo con su nombre");
}

static void sale_ya(void)
{
	A.sale = 1;
}

/* el PDF de la elegida: al lado del libro, «Factura 2026-0001.pdf» */
static int pdf_de(int i, const char *r)
{
	bufer b = { 0 };
	const char *e = NULL;
	int k;

	if (fa_pdf(&L, i, &b)) {
		buf_suelta(&b);
		ap_avisa("No se ha podido hacer el PDF");
		return -1;
	}
	k = o64_escribe(r, b.d, b.n, &e);
	buf_suelta(&b);
	if (k)
		ap_avisa("No se ha podido escribir %s: %s", sin_carpeta(r), e);
	return k;
}

static void ruta_pdf(const fa_factura *f, char *d, u32 cabe)
{
	char c[900], n[80];
	u32 k;

	copia(c, ruta, sizeof c);
	*(char *)sin_carpeta(c) = 0;
	nombre_f(&L, (int)(f - L.f), n, sizeof n);
	for (k = 0; n[k]; k++)
		if (n[k] == '/' || n[k] == '\\' || n[k] == ':')
			n[k] = '-';
	/* (auditoría 06/12/2026) el de un borrador: «Borrador 2 (sin validez).pdf» */
	if (!f->emitida)
		fmt(d, cabe, "%s%s (sin validez).pdf", c, n);
	else
		fmt(d, cabe, "%s%s %s.pdf", c, f->rectifica[0] ? "Factura rectificativa" : "Factura", n);
}

/* ---- los cuadros ---- */
enum { D_OK = 100, D_NO, D_SERIE = 1, D_FECHA, D_CLIENTE, D_IRPF, D_PAGO, D_NOTA, D_COBRADA, D_COBRO, D_MOTIVO,
	D_PRODUCTO = 20, D_DESC, D_CANT, D_PRECIO, D_DTO, D_IVA, D_EXENTO,
	D_NOMBRE = 40, D_NIF, D_DIR, D_POB, D_CORREO, D_RECARGO, D_TEL, D_IBAN, D_PIE,
	D_PREFIJO = 60, D_RECT };
static ui_control dc[48];
static ui_cuadro dq;
static int dn, dy, dan, dx0;
static void (*d_al)(int);

static ui_control *d_ctl(int tipo, int id, int x, int y, int an, const char *r)
{
	ui_control *c = &dc[dn++];

	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = r;
	return c;
}

static void d_empieza(const char *t, int an)
{
	memset(&dq, 0, sizeof dq);
	dn = 0;
	dy = ui_esc(14);
	dan = ui_esc(an);
	dx0 = ui_esc(200);
	dq.titulo = t;
}

static ui_control *d_campo(const char *rot, int id, const char *v)
{
	int H = ui_alto_control(), U = lz_ui_alto();
	ui_control *c;

	d_ctl(UC_ROTULO, 0, ui_esc(16), dy + (H - U) / 2, dx0 - ui_esc(20), rot);
	c = d_ctl(UC_CAMPO, id, dx0, dy, dan - dx0 - ui_esc(16), NULL);
	copia(c->valor, v ? v : "", sizeof c->valor);
	dy += H + ui_esc(10);
	return c;
}

static ui_control *d_lista(const char *rot, int id, const char *ops, int el)
{
	int H = ui_alto_control(), U = lz_ui_alto();
	ui_control *c;

	d_ctl(UC_ROTULO, 0, ui_esc(16), dy + (H - U) / 2, dx0 - ui_esc(20), rot);
	c = d_ctl(UC_DESPLEGABLE, id, dx0, dy, dan - dx0 - ui_esc(16), NULL);
	c->opciones = ops;
	c->elegida = el;
	dy += H + ui_esc(10);
	return c;
}

static ui_control *d_casilla(const char *rot, int id, int m)
{
	ui_control *c = d_ctl(UC_CASILLA, id, dx0, dy, dan - dx0 - ui_esc(16), rot);

	c->marcado = m;
	dy += ui_alto_control() + ui_esc(10);
	return c;
}

static void d_nota(const char *t)
{
	d_ctl(UC_ROTULO, 0, dx0, dy, dan - dx0 - ui_esc(16), t);
	dy += lz_ui_alto() + ui_esc(8);
}

static void d_abre(const char *ok, void (*f)(int))
{
	ui_control *c;
	int bw = ui_esc(130);

	dy += ui_esc(8);
	c = d_ctl(UC_BOTON, D_OK, dan - ui_esc(16) - 2 * bw - ui_esc(10), dy, bw, ok);
	c->principal = 1;
	c = d_ctl(UC_BOTON, D_NO, dan - ui_esc(16) - bw, dy, bw, "Cancelar");
	c->cancela = 1;
	dq.an = dan;
	dq.al = dy + ui_alto_control() + ui_esc(14);
	dq.c = dc;
	dq.n = dn;
	d_al = f;
	ap_cuadro_abre(&dq, f);
}

/* otra vez el mismo cuadro, con lo escrito (cuando algo no vale) */
static void d_otra_vez(void)
{
	int foco = dq.foco;

	ap_cuadro_abre(&dq, d_al);
	dq.foco = foco;
}

static const char *val(int id)
{
	ui_control *c = ui_control_id(&dq, id);

	return c ? c->valor : "";
}

static int eleg(int id)
{
	ui_control *c = ui_control_id(&dq, id);

	return c ? c->elegida : 0;
}

/* las opciones de las listas */
static char ops_cli[16000], ops_ser[2000], ops_pro[16000];
static int ser_de[FA_SERIES], n_ser_op;
static const char OPS_IVA[] = "21 % (general)|10 % (reducido)|5 %|4 % (superreducido)|0 % (exento o no sujeto)";
static const int IVA_DE[] = { 2100, 1000, 500, 400, 0 };

static int iva_op(int iva)
{
	int k;

	for (k = 0; k < 5; k++)
		if (IVA_DE[k] == iva)
			return k;
	return 0;
}

static void haz_ops_cli(void)
{
	int i;

	copia(ops_cli, "(sin cliente)", sizeof ops_cli);
	for (i = 0; i < L.nc; i++) {
		char t[300];

		fmt(t, sizeof t, "|%s%s%s%s", L.c[i].nombre[0] ? L.c[i].nombre : "(sin nombre)", L.c[i].nif[0] ? " (" : "", L.c[i].nif, L.c[i].nif[0] ? ")" : "");
		for (char *p = t + 1; *p; p++)
			if (*p == '|')
				*p = '/';
		anade(ops_cli, t, sizeof ops_cli);
	}
}

/* -- la factura (nueva o la elegida) -- */
static int df_nueva, df_cliente0;

static int lee_irpf(const char *s, int *v)
{
	if (!*s) {
		*v = 0;
		return 0;
	}
	return fa_lee_pct(s, v) || *v < 0 || *v > 10000 ? -1 : 0;
}

static int df_emitida, df_serie;	/* (auditoría 06/12/2026) la de una emitida: solo el cobro; ¿con la serie? */

/* (auditoría 06/12/2026) la fecha de la operación escrita: vacía (la misma
 * que la de la factura) o una fecha que no sea posterior a hoy. 0 si vale
 * (en iso, «» o «2026-11-20»); si no, en *por, por qué */
static int lee_operacion(const char *s, char *iso, const char **por)
{
	static char m[200];
	char hoy[11], a[16];

	iso[0] = 0;
	while (*s == ' ')
		s++;
	if (!*s || iguales(s, "-"))
		return 0;
	if (fa_fecha_lee(s, iso)) {
		iso[0] = 0;
		fmt(m, sizeof m, "La fecha de la operación «%s» no vale: escríbala como 22/11/2026, o déjela vacía si es la de la factura", s);
		*por = m;
		return -1;
	}
	hoy_iso(hoy);
	if (strcmp(iso, hoy) > 0) {
		fa_fecha_txt(hoy, a, sizeof a);
		fmt(m, sizeof m, "La fecha de la operación no puede ser posterior a hoy (%s)", a);
		iso[0] = 0;
		*por = m;
		return -1;
	}
	return 0;
}

static void al_factura(int id)
{
	char iso[11], cob[11] = "", n[40], hoy[11];
	int irpf, cl, i;
	fa_factura *f;
	const char *por;

	if (id != D_OK)
		return;
	/* (auditoría 06/12/2026) de una emitida, solo el cobro */
	if (df_emitida) {
		f = factura();
		if (!f)
			return;
		if (ui_control_id(&dq, D_COBRADA)->marcado && fa_fecha_lee(val(D_COBRO), cob)) {
			ap_avisa("La fecha de cobro «%s» no vale: escríbala como 22/11/2026", val(D_COBRO));
			d_otra_vez();
			return;
		}
		f->cobrada = ui_control_id(&dq, D_COBRADA)->marcado;
		copia(f->cobro, f->cobrada ? cob : "", sizeof f->cobro);
		cambio("cobro de la factura");
		ap_avisa("%s: %s", f->numero, f->cobrada ? "cobrada" : "pendiente de cobro");
		return;
	}
	/* (auditoría 06/12/2026) la fecha de la factura no se escribe (es la del
	 * día en que se emita); la de la operación, sí, si es otra */
	if (lee_operacion(val(D_FECHA), iso, &por)) {
		ap_avisa("%s", por);
		d_otra_vez();
		return;
	}
	if (lee_irpf(val(D_IRPF), &irpf)) {
		ap_avisa("La retención «%s» no vale: un tanto por ciento, como 15 o 7", val(D_IRPF));
		d_otra_vez();
		return;
	}
	if (!df_nueva && factura() && factura()->rectifica[0] && !val(D_MOTIVO)[0]) {
		ap_avisa("Diga el motivo de la rectificación (lo pide la ley)");
		d_otra_vez();
		return;
	}
	cl = eleg(D_CLIENTE);
	cl = cl > 0 && cl <= L.nc ? L.c[cl - 1].id : 0;
	if (df_nueva) {
		int s = ser_de[eleg(D_SERIE) < n_ser_op ? eleg(D_SERIE) : 0];

		/* (auditoría 06/12/2026) en borrador: el número y la fecha, al emitirla */
		hoy_iso(hoy);
		i = fa_factura_nueva(&L, s, hoy, cl);
		if (i < 0)
			return;
		sel_f = i;
		sel_l = -1;
		copia(L.f[i].operacion, iso, sizeof L.f[i].operacion);
	} else {
		f = factura();
		if (!f)
			return;
		if (!fa_editable(f)) {
			no_se_cambia(f);
			return;
		}
		if (cl != df_cliente0 || !f->c_nombre[0])
			fa_factura_cliente(&L, f, cl);
		copia(f->operacion, iso, sizeof f->operacion);
		if (df_serie)
			f->serie = ser_de[eleg(D_SERIE) < n_ser_op ? eleg(D_SERIE) : 0];
		if (f->rectifica[0])
			copia(f->motivo, val(D_MOTIVO), sizeof f->motivo);
	}
	f = &L.f[sel_f];
	f->irpf = irpf;
	copia(f->pago, val(D_PAGO), sizeof f->pago);
	copia(f->nota, val(D_NOTA), sizeof f->nota);
	cambio(df_nueva ? "factura nueva" : "datos del borrador");
	nombre_f(&L, sel_f, n, sizeof n);
	if (df_nueva) {
		ap_avisa("%s hecho: ahora, sus líneas (Añadir línea). Cuando esté bien, «Emitir»", n);
		dice("facturas: nueva %s", n);
	}
}

static void dlg_factura(int nueva, int cliente)
{
	fa_factura *f = nueva ? NULL : factura();
	char hoy[11], fe[16], irpf[16] = "", co[16] = "";
	int i, cl = 0;

	if (!nueva && !f)
		return;
	df_nueva = nueva;
	df_emitida = f && f->emitida;
	df_serie = 0;
	/* (auditoría 06/12/2026) la emitida: solo el cobro */
	if (df_emitida) {
		static char t1[160];

		d_empieza("El cobro de la factura", 620);
		fmt(t1, sizeof t1, "Factura %s, emitida: ya no se puede cambiar.", f->numero);
		d_nota(t1);
		d_nota("Aquí solo se apunta si está cobrada.");
		hoy_iso(hoy);
		d_casilla("&Cobrada", D_COBRADA, f->cobrada);
		fa_fecha_txt(f->cobro[0] ? f->cobro : hoy, co, sizeof co);
		d_campo("Fecha de c&obro:", D_COBRO, co);
		d_abre("&Aceptar", al_factura);
		return;
	}
	haz_ops_cli();
	ops_ser[0] = 0;
	n_ser_op = 0;
	for (i = 0; i < L.ns; i++)
		if (!L.s[i].rectificativa && !L.s[i].historica) {	/* (la de las facturas de antes no admite nuevas) */
			char t[160];

			fmt(t, sizeof t, "%s%s (%s)", n_ser_op ? "|" : "", L.s[i].prefijo, L.s[i].nombre);
			anade(ops_ser, t, sizeof ops_ser);
			ser_de[n_ser_op++] = i;
		}
	if (!n_ser_op) {
		ap_avisa("No hay ninguna serie de facturas: haga una en " EN_EMPRESA);
		return;
	}
	/* (auditoría 06/12/2026) la de la operación (vacía: la de la factura) */
	fe[0] = 0;
	if (f && f->operacion[0])
		fa_fecha_txt(f->operacion, fe, sizeof fe);
	if (f ? f->irpf : L.e.irpf)
		fa_pct(f ? f->irpf : L.e.irpf, irpf, sizeof irpf);
	df_cliente0 = f ? f->cliente : cliente;
	for (i = 0; i < L.nc; i++)
		if (L.c[i].id == df_cliente0)
			cl = i + 1;
	d_empieza(nueva ? "Factura nueva (borrador)" : "Los datos del borrador", 620);
	if (nueva || !f->rectifica[0]) {
		int el = 0, k;

		/* (la serie de la elegida, si es de las normales) */
		for (k = 0; k < n_ser_op; k++)
			if (factura() && ser_de[k] == factura()->serie)
				el = k;
		d_lista("&Serie:", D_SERIE, ops_ser, el);
		df_serie = 1;
	} else {
		static char t[160];
		char n[40];

		/* (el borrador de una rectificativa: su serie no se cambia) */
		fmt(t, sizeof t, "%s, rectificativa de %s", nombre_f(&L, sel_f, n, sizeof n), f->rectifica);
		d_nota(t);
		d_campo("&Motivo:", D_MOTIVO, f->motivo);
	}
	d_campo("&Fecha de la operación:", D_FECHA, fe);
	d_nota("(vacía si es la de la factura; nunca posterior a hoy)");
	d_lista("C&liente:", D_CLIENTE, ops_cli, cl);
	d_campo("&Retención de IRPF (%):", D_IRPF, irpf);
	d_campo("Forma de &pago:", D_PAGO, f ? f->pago : L.e.pago);
	d_campo("&Nota:", D_NOTA, f ? f->nota : "");
	/* (auditoría 06/12/2026) el número, al emitirla; el cobro, después */
	d_nota("(es un borrador: el número y la fecha se le ponen al emitirla, con «Emitir»)");
	d_abre(nueva ? "&Hacerla" : "&Aceptar", al_factura);
}

/* -- emitir (auditoría 06/12/2026) -- */
static void al_emitir(int id)
{
	fa_factura *f = factura();
	char hoy[11];
	const char *por;

	if (id != D_OK || !f || f->emitida)
		return;
	/* (auditoría 06/12/2026) la fecha de la factura, la de hoy: no se escribe */
	hoy_iso(hoy);
	if (fa_emite(&L, sel_f, hoy, &por)) {
		/* no se emite: se dice por qué, en un cuadro que hay que leer y
		 * aceptar (no en la barra de abajo), y el borrador sigue como estaba */
		char t[600];

		fmt(t, sizeof t, "No se puede emitir: %s.\n\nSigue en borrador: cámbielo y vuelva a pulsar «Emitir».", por);
		ap_aviso_cuadro("No se puede emitir", t);
		dice("facturas: no se emite: %s", por);
		return;
	}
	/* lo emitido no se deshace (si no, el número se podría volver a dar):
	 * la pila de deshacer empieza aquí; y se guarda en el acto */
	foto_inicial();
	version++;
	rehaz_vista();
	titulo();
	dice("facturas: emitida %s", f->numero);
	A.sucio = 1;
	if (guarda() == 0)
		ap_avisa("Factura %s emitida y guardada. Ya no se puede cambiar", f->numero);
}

static void dlg_emitir(void)
{
	fa_factura *f = factura();
	static char t1[200], t2[160], t3[80], t4[80];
	char fe[16], n[40], a[48], hoy[11];
	fa_totales tt;

	if (!f)
		return;
	if (f->emitida) {
		ap_avisa("La factura %s ya está emitida", f->numero);
		return;
	}
	if (!f->nl) {
		ap_avisa("El borrador no tiene líneas: añada lo que se factura antes de emitirlo (Añadir línea)");
		return;
	}
	fa_totales_de(f, &tt);
	fa_importe(tt.total, a, sizeof a, 1);
	fmt(t1, sizeof t1, "%s · %s · %s €", nombre_f(&L, sel_f, n, sizeof n), f->c_nombre[0] ? f->c_nombre : "(sin cliente)", a);
	{
		/* (con las cifras de su serie: «2026-004» en una que viene de Hispa-386) */
		char nn[64];

		int sg = fa_siguiente(&L, f->serie);

		fa_numero_de(&L, f->serie, sg, nn, sizeof nn);
		if (sg < 0)
			fmt(t2, sizeof t2, "Su serie ha llegado a su último número: elija otra.");
		else
			fmt(t2, sizeof t2, "Se le pondrá el número %s.", nn);
	}
	/* (auditoría 06/12/2026) la fecha no se escribe: la de hoy */
	hoy_iso(hoy);
	fa_fecha_txt(hoy, fe, sizeof fe);
	fmt(t3, sizeof t3, "Fecha de la factura: hoy, %s", fe);
	d_empieza("Emitir la factura", 640);
	d_nota(t1);
	d_nota(t2);
	d_nota(t3);
	if (f->operacion[0] && !iguales(f->operacion, hoy)) {
		fa_fecha_txt(f->operacion, fe, sizeof fe);
		fmt(t4, sizeof t4, "Fecha de la operación: %s", fe);
		d_nota(t4);
	}
	d_nota("Después NO se podrá cambiar ni quitar.");
	d_nota("Si tiene un error, se corrige con una rectificativa.");
	d_abre("&Emitir", al_emitir);
}

/* -- la rectificativa -- */
static void al_rectifica(int id)
{
	char iso[11];
	int r;
	fa_factura *f;

	if (id != D_OK || !factura())
		return;
	/* (auditoría 06/12/2026) su fecha, también la del día en que se emita */
	hoy_iso(iso);
	if (!val(D_MOTIVO)[0]) {
		ap_avisa("Diga el motivo de la rectificación (lo pide la ley)");
		d_otra_vez();
		return;
	}
	r = fa_rectificativa(&L, sel_f, iso, val(D_MOTIVO));
	if (r < 0) {
		ap_avisa("No se ha podido hacer la rectificativa (¿no caben más series?)");
		return;
	}
	sel_f = r;
	sel_l = -1;
	f = &L.f[r];
	cambio("rectificativa");
	/* (auditoría 06/12/2026) nace en borrador */
	{
		char n[40];

		nombre_f(&L, r, n, sizeof n);
		ap_avisa("%s: la rectificativa de %s, con las líneas en negativo (la anula entera). Cámbielas si solo se corrige una parte; luego, «Emitir»", n, f->rectifica);
		dice("facturas: rectificativa %s de %s", n, f->rectifica);
	}
}

static void dlg_rectifica(void)
{
	fa_factura *f = factura();
	static char t[200];

	if (!f)
		return;
	/* (auditoría 06/12/2026) solo se rectifica lo emitido */
	if (!f->emitida) {
		ap_avisa("Es un borrador: no hace falta rectificarlo; cámbielo («Datos», las líneas) o quítelo");
		return;
	}
	if (f->rectifica[0]) {
		ap_avisa("%s ya es una rectificativa: rectifique la original", f->numero);
		return;
	}
	d_empieza("Factura rectificativa", 620);
	fmt(t, sizeof t, "Rectifica la factura %s (%s)", f->numero, f->c_nombre);
	d_nota(t);
	d_campo("&Motivo:", D_MOTIVO, "");
	d_nota("(su fecha será la del día en que se emita)");
	d_nota("(sale en borrador, con las mismas líneas en negativo: la anula entera)");
	d_abre("&Hacerla", al_rectifica);
}

/* -- una línea -- */
static int dl_nueva, dl_prod;

static void al_linea_cambia(void)
{
	int p = eleg(D_PRODUCTO);

	if (p != dl_prod) {
		dl_prod = p;
		if (p > 0 && p <= L.np) {
			const fa_producto *q = &L.p[p - 1];

			copia(ui_control_id(&dq, D_DESC)->valor, q->nombre, sizeof dq.c[0].valor);
			fa_importe(q->precio, ui_control_id(&dq, D_PRECIO)->valor, sizeof dq.c[0].valor, 0);
			ui_control_id(&dq, D_IVA)->elegida = iva_op(q->iva);
			A.sucio = 1;
		}
	}
}

static void al_linea(int id)
{
	fa_factura *f = factura();
	fa_linea l, *d;
	int iva;

	A.al_cambiar = NULL;
	if (id != D_OK || !f)
		return;
	if (!fa_editable(f)) {
		no_se_cambia(f);
		return;
	}
	memset(&l, 0, sizeof l);
	copia(l.desc, val(D_DESC), sizeof l.desc);
	if (fa_lee_cant(val(D_CANT), &l.cant)) {
		ap_avisa("La cantidad «%s» no vale", val(D_CANT));
		d_otra_vez();
		A.al_cambiar = al_linea_cambia;
		return;
	}
	if (fa_lee_importe(val(D_PRECIO), &l.precio)) {
		ap_avisa("El precio «%s» no vale: como 12,50", val(D_PRECIO));
		d_otra_vez();
		A.al_cambiar = al_linea_cambia;
		return;
	}
	if (val(D_DTO)[0] && (fa_lee_pct(val(D_DTO), &l.dto) || l.dto < 0 || l.dto > 10000)) {
		ap_avisa("El descuento «%s» no vale: de 0 a 100", val(D_DTO));
		d_otra_vez();
		A.al_cambiar = al_linea_cambia;
		return;
	}
	iva = eleg(D_IVA);
	l.iva = IVA_DE[iva >= 0 && iva < 5 ? iva : 0];
	copia(l.exento, l.iva ? "" : val(D_EXENTO), sizeof l.exento);
	if (dl_nueva) {
		d = fa_linea_nueva(f);
		if (!d)
			return;
		sel_l = f->nl - 1;
	} else {
		if (sel_l < 0 || sel_l >= f->nl)
			return;
		d = &f->l[sel_l];
	}
	*d = l;
	cambio(dl_nueva ? "línea nueva" : "línea cambiada");
	{
		char a[48];

		fa_importe(fa_linea_importe(&l), a, sizeof a, 1);
		ap_avisa("Línea «%s»: %s €", l.desc, a);
	}
}

static void dlg_linea(int nueva)
{
	fa_factura *f = factura();
	fa_linea l0 = { "", 1000, 0, 0, 2100, "" };
	const fa_linea *l;
	char cant[40], pre[40], dto[24] = "";
	int i;

	if (!f) {
		ap_avisa("Primero, una factura (Nueva)");
		return;
	}
	if (!fa_editable(f)) {
		no_se_cambia(f);
		return;
	}
	if (!nueva && (sel_l < 0 || sel_l >= f->nl)) {
		ap_avisa("Elija antes una línea");
		return;
	}
	l = nueva ? &l0 : &f->l[sel_l];
	dl_nueva = nueva;
	dl_prod = 0;
	copia(ops_pro, "(escrito a mano)", sizeof ops_pro);
	for (i = 0; i < L.np; i++) {
		char t[300], a[40];

		fa_importe(L.p[i].precio, a, sizeof a, 1);
		fmt(t, sizeof t, "|%s — %s €", L.p[i].nombre, a);
		for (char *p = t + 1; *p; p++)
			if (*p == '|')
				*p = '/';
		anade(ops_pro, t, sizeof ops_pro);
	}
	fa_cant(l->cant, cant, sizeof cant);
	fa_importe(l->precio, pre, sizeof pre, 0);
	if (l->dto)
		fa_pct(l->dto, dto, sizeof dto);
	d_empieza(nueva ? "Línea nueva" : "Cambiar la línea", 640);
	d_lista("&Producto:", D_PRODUCTO, ops_pro, 0);
	d_campo("&Descripción:", D_DESC, l->desc);
	d_campo("&Cantidad:", D_CANT, cant);
	d_campo("P&recio (sin IVA, €):", D_PRECIO, nueva ? "" : pre);
	d_campo("Desc&uento (%):", D_DTO, dto);
	d_lista("&IVA:", D_IVA, OPS_IVA, iva_op(l->iva));
	d_campo("Si es 0 %, &por qué:", D_EXENTO, l->exento);
	d_nota("(p. ej. «Exenta por el art. 20.Uno.9.º de la Ley del IVA»)");
	d_abre(nueva ? "&Añadirla" : "&Aceptar", al_linea);
	A.al_cambiar = al_linea_cambia;
	dq.foco = 2;	/* (la descripción... o el producto, con Mayús+Tab) */
	for (i = 0; i < dq.n; i++)
		if (dq.c[i].id == D_PRODUCTO)
			dq.foco = i;
}

/* -- un cliente -- */
static int dc_nuevo;
static char nif_avisado[24];

static void al_cliente(int id)
{
	fa_cliente *c;
	const char *por;

	if (id != D_OK)
		return;
	if (val(D_NIF)[0] && fa_nif_valido(val(D_NIF), &por) && !iguales(nif_avisado, val(D_NIF))) {
		ap_avisa("El NIF «%s» no parece bueno: %s. Corríjalo, o pulse Guardar otra vez para dejarlo así", val(D_NIF), por);
		copia(nif_avisado, val(D_NIF), sizeof nif_avisado);
		d_otra_vez();
		return;
	}
	nif_avisado[0] = 0;
	if (dc_nuevo) {
		c = fa_cliente_nuevo(&L);
		if (!c)
			return;
		sel_c = L.nc - 1;
	} else {
		if (sel_c < 0 || sel_c >= L.nc)
			return;
		c = &L.c[sel_c];
	}
	copia(c->nombre, val(D_NOMBRE), sizeof c->nombre);
	copia(c->nif, val(D_NIF), sizeof c->nif);
	copia(c->direccion, val(D_DIR), sizeof c->direccion);
	copia(c->poblacion, val(D_POB), sizeof c->poblacion);
	copia(c->correo, val(D_CORREO), sizeof c->correo);
	c->recargo = ui_control_id(&dq, D_RECARGO)->marcado;
	cambio(dc_nuevo ? "cliente nuevo" : "cliente cambiado");
	ap_avisa("Cliente «%s» guardado%s", c->nombre, dc_nuevo ? "" : " (las facturas ya hechas no cambian)");
}

static void dlg_cliente(int nuevo)
{
	fa_cliente c0, *c = &c0;

	memset(&c0, 0, sizeof c0);
	if (!nuevo) {
		if (sel_c < 0 || sel_c >= L.nc) {
			ap_avisa("Elija antes un cliente");
			return;
		}
		c = &L.c[sel_c];
	}
	dc_nuevo = nuevo;
	nif_avisado[0] = 0;
	d_empieza(nuevo ? "Cliente nuevo" : "Los datos del cliente", 640);
	d_campo("&Nombre o razón social:", D_NOMBRE, c->nombre);
	d_campo("N&IF:", D_NIF, c->nif);
	d_campo("&Dirección:", D_DIR, c->direccion);
	d_campo("CP y &población:", D_POB, c->poblacion);
	d_campo("C&orreo:", D_CORREO, c->correo);
	d_casilla("En &recargo de equivalencia (comercio minorista)", D_RECARGO, c->recargo);
	d_abre("&Guardar", al_cliente);
}

/* -- un producto -- */
static int dp_nuevo;

static void al_producto(int id)
{
	fa_producto *p;
	fa_cent pr;
	int iva;

	if (id != D_OK)
		return;
	if (fa_lee_importe(val(D_PRECIO), &pr)) {
		ap_avisa("El precio «%s» no vale: como 12,50", val(D_PRECIO));
		d_otra_vez();
		return;
	}
	if (dp_nuevo) {
		p = fa_producto_nuevo(&L);
		if (!p)
			return;
		sel_p = L.np - 1;
	} else {
		if (sel_p < 0 || sel_p >= L.np)
			return;
		p = &L.p[sel_p];
	}
	copia(p->nombre, val(D_NOMBRE), sizeof p->nombre);
	p->precio = pr;
	iva = eleg(D_IVA);
	p->iva = IVA_DE[iva >= 0 && iva < 5 ? iva : 0];
	cambio(dp_nuevo ? "producto nuevo" : "producto cambiado");
	ap_avisa("Producto «%s» guardado", p->nombre);
}

static void dlg_producto(int nuevo)
{
	fa_producto p0 = { 0, "", 0, 2100 }, *p = &p0;
	char pre[40] = "";

	if (!nuevo) {
		if (sel_p < 0 || sel_p >= L.np) {
			ap_avisa("Elija antes un producto");
			return;
		}
		p = &L.p[sel_p];
		fa_importe(p->precio, pre, sizeof pre, 0);
	}
	dp_nuevo = nuevo;
	d_empieza(nuevo ? "Producto o servicio nuevo" : "El producto o servicio", 600);
	d_campo("&Nombre:", D_NOMBRE, p->nombre);
	d_campo("&Precio (sin IVA, €):", D_PRECIO, pre);
	d_lista("&IVA:", D_IVA, OPS_IVA, iva_op(p->iva));
	d_abre("&Guardar", al_producto);
}

/* -- la empresa -- */
static int iban_valido(const char *s)
{
	char t[64];
	int k = 0, i, r = 0;

	for (; *s && k < 40; s++)
		if (*s != ' ')
			t[k++] = (char)(*s >= 'a' && *s <= 'z' ? *s - 32 : *s);
	t[k] = 0;
	if (k < 15 || k > 34)
		return 0;
	for (i = 0; i < k; i++) {
		char c = t[(i + 4) % k];

		if (c >= '0' && c <= '9')
			r = (r * 10 + (c - '0')) % 97;
		else if (c >= 'A' && c <= 'Z')
			r = (r * 100 + (c - 'A' + 10)) % 97;
		else
			return 0;
	}
	return r == 1;
}

static char iban_avisado[48];

static void al_empresa(int id)
{
	fa_empresa *e = &L.e;
	const char *por;
	int irpf;

	if (id != D_OK)
		return;
	if (val(D_NIF)[0] && fa_nif_valido(val(D_NIF), &por) && !iguales(nif_avisado, val(D_NIF))) {
		ap_avisa("El NIF «%s» no parece bueno: %s. Corríjalo, o pulse Guardar otra vez para dejarlo así", val(D_NIF), por);
		copia(nif_avisado, val(D_NIF), sizeof nif_avisado);
		d_otra_vez();
		return;
	}
	if (val(D_IBAN)[0] && !iban_valido(val(D_IBAN)) && !iguales(iban_avisado, val(D_IBAN))) {
		ap_avisa("El IBAN «%s» no cuadra (sus dígitos de control). Corríjalo, o pulse Guardar otra vez", val(D_IBAN));
		copia(iban_avisado, val(D_IBAN), sizeof iban_avisado);
		d_otra_vez();
		return;
	}
	if (lee_irpf(val(D_IRPF), &irpf)) {
		ap_avisa("La retención «%s» no vale", val(D_IRPF));
		d_otra_vez();
		return;
	}
	copia(e->nombre, val(D_NOMBRE), sizeof e->nombre);
	copia(e->nif, val(D_NIF), sizeof e->nif);
	copia(e->direccion, val(D_DIR), sizeof e->direccion);
	copia(e->poblacion, val(D_POB), sizeof e->poblacion);
	copia(e->telefono, val(D_TEL), sizeof e->telefono);
	copia(e->correo, val(D_CORREO), sizeof e->correo);
	copia(e->iban, val(D_IBAN), sizeof e->iban);
	copia(e->pago, val(D_PAGO), sizeof e->pago);
	copia(e->pie, val(D_PIE), sizeof e->pie);
	e->irpf = irpf;
	cambio("datos de la empresa");
	ap_avisa("Datos de la empresa guardados (valen para las facturas que se hagan desde ahora)");
}

static void dlg_empresa(void)
{
	char irpf[16] = "";

	if (L.e.irpf)
		fa_pct(L.e.irpf, irpf, sizeof irpf);
	nif_avisado[0] = iban_avisado[0] = 0;
	d_empieza("Los datos de la empresa", 700);
	d_campo("&Nombre o razón social:", D_NOMBRE, L.e.nombre);
	d_campo("N&IF:", D_NIF, L.e.nif);
	d_campo("&Dirección:", D_DIR, L.e.direccion);
	d_campo("CP y &población:", D_POB, L.e.poblacion);
	d_campo("&Teléfono:", D_TEL, L.e.telefono);
	d_campo("C&orreo:", D_CORREO, L.e.correo);
	d_campo("I&BAN:", D_IBAN, L.e.iban);
	d_campo("Forma de pa&go:", D_PAGO, L.e.pago);
	d_campo("&Retención de IRPF (%):", D_IRPF, irpf);
	d_nota("(los profesionales: 15 %, o 7 % los tres primeros años; vacío, sin)");
	d_campo("Pie &legal:", D_PIE, L.e.pie);
	d_nota("(p. ej. «Inscrita en el Registro Mercantil de ...» o la protección de datos)");
	d_abre("&Guardar", al_empresa);
}

/* -- una serie -- */
static void al_serie(int id)
{
	int i;

	if (id != D_OK)
		return;
	if (!val(D_PREFIJO)[0]) {
		ap_avisa("Ponga el principio de los números de la serie (como «2027-»)");
		d_otra_vez();
		return;
	}
	for (i = 0; i < L.ns; i++)
		if (iguales(L.s[i].prefijo, val(D_PREFIJO))) {
			ap_avisa("Ya hay una serie «%s»", val(D_PREFIJO));
			d_otra_vez();
			return;
		}
	if (L.ns >= FA_SERIES) {
		ap_avisa("No caben más series");
		return;
	}
	copia(L.s[L.ns].prefijo, val(D_PREFIJO), sizeof L.s[0].prefijo);
	copia(L.s[L.ns].nombre, val(D_NOMBRE)[0] ? val(D_NOMBRE) : val(D_PREFIJO), sizeof L.s[0].nombre);
	L.s[L.ns].rectificativa = ui_control_id(&dq, D_RECT)->marcado;
	L.ns++;
	cambio("serie nueva");
	ap_avisa("Serie «%s»: la primera será %s0001", L.s[L.ns - 1].prefijo, L.s[L.ns - 1].prefijo);
}

static void dlg_serie(void)
{
	char p[24], n[80];
	int a = ano_de_hoy() + 1;

	fmt(p, sizeof p, "%d-", a);
	fmt(n, sizeof n, "Facturas de %d", a);
	d_empieza("Serie nueva", 600);
	d_campo("&Principio del número:", D_PREFIJO, p);
	d_campo("&Nombre:", D_NOMBRE, n);
	d_casilla("Es de facturas &rectificativas", D_RECT, 0);
	d_nota("(los números siguen solos: 2027-0001, 2027-0002...)");
	d_abre("&Hacerla", al_serie);
}

/* -- el logotipo -- */
static const char *const EXT_IMG[] = { "PNG JPG JPEG", "" };

static void al_logo(const char *r, int tipo)
{
	u32 n;
	const char *e;
	u8 *d = so_lee_archivo(r, &n, 16u << 20, &e);
	int w, h;

	if (!d || !imagen_mide(d, n, &w, &h)) {
		ap_avisa("«%s» no es una imagen que se pueda leer (PNG o JPG)", sin_carpeta(r));
		if (d)
			so_suelta(d);
		return;
	}
	so_suelta(d);
	copia(L.e.logo, r, sizeof L.e.logo);
	cambio("logotipo");
	ap_avisa("Logotipo: %s (%dx%d)", sin_carpeta(r), w, h);
}

/* ---- el CSV ---- */
static char csv_ruta[900];
static int csv_ano;

static void al_csv(const char *r, int tipo)
{
	char *t, d[900];
	u32 n = fa_csv(&L, csv_ano, &t);
	const char *e = NULL;

	if (!t)
		return;
	copia(d, r, sizeof d);
	{
		char x[8];

		extension(d, x);
		if (!iguales(x, "CSV"))
			anade(d, ".csv", sizeof d);
	}
	if (o64_escribe(d, t, n, &e))
		ap_avisa("No se ha podido escribir %s: %s", sin_carpeta(d), e);
	else {
		ap_avisa("Hecho el libro de facturas emitidas de %d: %s", csv_ano, sin_carpeta(d));
		dice("facturas: csv %s", d);
	}
	free(t);
}

static const char *const EXT_CSV[] = { "CSV", "" };

/* ---- (las gamas de antes) las facturas recibidas: las que vienen de
 * Facturas de Hispa-386 (los gastos). Se ven en un cuadro, se marcan
 * pagadas o pendientes y se sacan en CSV ---- */
#define D_REC_LISTA 200
#define D_REC_PAGADA 201
static char rec_ops[16000];
static char rec_csv[900];
static void recibidas(void);

static void al_rec_csv(const char *r, int tipo)
{
	char *t, d[900];
	u32 n = fa_csv_recibidas(&L, 0, &t);
	const char *e = NULL;

	(void)tipo;
	if (!t)
		return;
	copia(d, r, sizeof d);
	{
		char x[8];

		extension(d, x);
		if (!iguales(x, "CSV"))
			anade(d, ".csv", sizeof d);
	}
	if (o64_escribe(d, t, n, &e))
		ap_avisa("No se ha podido escribir %s: %s", sin_carpeta(d), e);
	else {
		ap_avisa("Hechas las facturas recibidas (%d): %s", L.nr, sin_carpeta(d));
		dice("facturas: csv de recibidas %s", d);
	}
	free(t);
}

static void al_recibidas(int id)
{
	int k = eleg(D_REC_LISTA);

	if (id == D_REC_PAGADA && k >= 0 && k < L.nr) {
		L.r[k].cobrada = !L.r[k].cobrada;
		cambio(L.r[k].cobrada ? "recibida pagada" : "recibida pendiente");
		recibidas();
		ui_control_id(&dq, D_REC_LISTA)->elegida = k;
	} else if (id == D_OK) {
		char c[900];

		copia(c, ruta, sizeof c);
		*(char *)sin_carpeta(c) = 0;
		fmt(rec_csv, sizeof rec_csv, "%sFacturas recibidas.csv", c);
		o64_dialogo(1, "Las facturas recibidas (CSV)", "CSV, con «;» (Cuentas, la gestoría)|Todos los archivos", EXT_CSV, rec_csv, 0, al_rec_csv);
	}
}

static void recibidas(void)
{
	ui_control *c;
	int i, bw = ui_esc(170), H = ui_alto_control();
	fa_cent suma = 0, pend = 0;
	static char pie[200];
	char a[40], b[40];

	if (!L.nr) {
		ap_aviso_cuadro("Facturas recibidas", "Este libro no tiene facturas recibidas.\nSon las que vienen de Facturas de Hispa-386 (los gastos): se conservan al abrir su FACTURAS.DAT.");
		return;
	}
	rec_ops[0] = 0;
	for (i = 0; i < L.nr; i++) {
		const fa_factura *f = &L.r[i];
		fa_totales t;
		char l[400], fe[16], im[40], *q;

		fa_totales_de(f, &t);
		suma += t.total;
		if (!f->cobrada)
			pend += t.total;
		fa_fecha_txt(f->fecha, fe, sizeof fe);
		fa_importe(t.total, im, sizeof im, 1);
		fmt(l, sizeof l, "%s%s   %s   %s   %s \xe2\x82\xac   %s", i ? "|" : "", fe[0] ? fe : "(sin fecha)", f->numero[0] ? f->numero : "(sin número)",
		    f->c_nombre[0] ? f->c_nombre : "(sin proveedor)", im, f->cobrada ? "Pagada" : "Pendiente");
		for (q = l + (i ? 1 : 0); *q; q++)
			if (*q == '|')
				*q = '/';
		anade(rec_ops, l, sizeof rec_ops);
	}
	d_empieza("Facturas recibidas", 760);
	c = d_ctl(UC_LISTA, D_REC_LISTA, ui_esc(16), dy, dan - ui_esc(32), NULL);
	c->opciones = rec_ops;
	c->al = ui_esc(260);
	dy += c->al + ui_esc(10);
	fa_importe(suma, a, sizeof a, 1);
	fa_importe(pend, b, sizeof b, 1);
	fmt(pie, sizeof pie, "%d %s: %s \xe2\x82\xac en total; %s \xe2\x82\xac pendientes de pagar", L.nr, L.nr == 1 ? "factura recibida" : "facturas recibidas", a, b);
	d_ctl(UC_ROTULO, 0, ui_esc(16), dy, dan - ui_esc(32), pie);
	dy += lz_ui_alto() + ui_esc(10);
	d_ctl(UC_BOTON, D_REC_PAGADA, ui_esc(16), dy + ui_esc(8), bw + ui_esc(30), "&Pagada o pendiente");
	(void)H;
	d_abre("&Exportar CSV", al_recibidas);
	dice("facturas: recibidas: %d, %s en total, %s pendientes", L.nr, a, b);
}

static void pide_csv(void)
{
	char c[900];

	csv_ano = factura() ? atoi(factura()->fecha) : ano_de_hoy();
	copia(c, ruta, sizeof c);
	*(char *)sin_carpeta(c) = 0;
	fmt(csv_ruta, sizeof csv_ruta, "%sLibro de facturas emitidas %d.csv", c, csv_ano);
	o64_dialogo(1, "El libro de facturas emitidas (CSV)", "CSV, con «;» (Cuentas, la gestoría)|Todos los archivos", EXT_CSV, csv_ruta, 0, al_csv);
}

/* ---- las órdenes ---- */
static void orden(int id)
{
	fa_factura *f = factura();
	char t[900];

	switch (id) {
	case O_NUEVA: dlg_factura(1, 0); break;
	case O_CAMBIA_F: if (f) dlg_factura(0, 0); else ap_avisa("Elija antes una factura"); break;
	case O_RECTIFICA: if (f) dlg_rectifica(); else ap_avisa("Elija antes la factura que se rectifica"); break;
	case O_EMITIR: if (f) dlg_emitir(); else ap_avisa("Elija antes el borrador que se emite"); break;
	case O_LINEA_NUEVA: dlg_linea(1); break;
	case O_LINEA_CAMBIA: dlg_linea(0); break;
	case O_LINEA_QUITA:
		if (f && !fa_editable(f)) {
			no_se_cambia(f);
			break;
		}
		if (!f || sel_l < 0 || sel_l >= f->nl) {
			ap_avisa("Elija antes una línea");
			break;
		}
		fa_linea_quita(f, sel_l);
		if (sel_l >= f->nl)
			sel_l = f->nl - 1;
		cambio("línea quitada");
		ap_avisa("Línea quitada (Ctrl+Z la devuelve)");
		break;
	case O_COBRADA:
		if (!f)
			break;
		/* (auditoría 06/12/2026) un borrador no es una factura: no se cobra */
		if (!f->emitida) {
			ap_avisa("Es un borrador: emítalo antes de apuntar el cobro");
			break;
		}
		f->cobrada = !f->cobrada;
		if (f->cobrada)
			hoy_iso(f->cobro);
		else
			f->cobro[0] = 0;
		cambio(f->cobrada ? "cobrada" : "pendiente");
		if (f->cobrada) {
			fa_fecha_txt(f->cobro, t, sizeof t);
			ap_avisa("%s: cobrada el %s", f->numero, t);
		} else
			ap_avisa("%s: pendiente de cobro", f->numero);
		break;
	case O_PDF:
		if (!f) {
			ap_avisa("Elija antes una factura");
			break;
		}
		ruta_pdf(f, t, sizeof t);
		if (pdf_de(sel_f, t) == 0) {
			ap_avisa(f->emitida ? "Hecho el PDF: %s" : "Hecho el PDF del borrador (dice «BORRADOR — sin validez como factura»): %s", sin_carpeta(t));
			dice("facturas: pdf %s", t);
		}
		break;
	case O_IMPRIMIR:
		if (!f)
			break;
		fmt(t, sizeof t, "%s%cfacturas-imprimir.pdf", hoy_carpeta(), strchr(hoy_carpeta(), ':') ? '\\' : '/');
		if (pdf_de(sel_f, t) == 0) {
			char n[40];

			o64_imprime(t, nombre_f(&L, sel_f, n, sizeof n));
		}
		break;
	case O_CSV: pide_csv(); break;
	case O_RECIBIDAS: recibidas(); break;
	case O_QUITA_F:
		if (!f)
			break;
		{
			char n[40];

			nombre_f(&L, sel_f, n, sizeof n);
			/* (auditoría 06/12/2026) solo los borradores */
			if (fa_factura_quita(&L, sel_f)) {
				ap_aviso_cuadro("Quitar la factura", f->emitida ?
					"Esta factura ya está emitida: no se puede quitar (la ley pide que los números vayan seguidos, sin huecos). Para corregirla o anularla, haga una rectificativa: botón «Rectificar»." :
					"No se ha podido quitar.");
				dice("facturas: no se quita %s", n);
				break;
			}
			sel_f = -1;
			rehaz_vista();
			sel_f = n_vis ? vis[0] : -1;
			cambio("borrador quitado");
			ap_avisa("%s quitado (Ctrl+Z lo devuelve)", n);
		}
		break;
	case O_ABRIR: antes_guardar(pide_abrir); break;
	case O_GUARDAR:
		/* el de una gama de antes: «Guardar en el formato nuevo» */
		if (viejo)
			o64_pregunta_viejo(viejo, ruta_vieja, ruta, al_guardar_viejo);
		else
			guarda();
		break;
	case O_GUARDAR_COMO: guarda_como(); break;
	case O_NUEVO_LIBRO: antes_guardar(libro_nuevo); break;
	case O_DESHACER: deshaz(1); break;
	case O_REHACER: deshaz(0); break;
	case O_CLI_NUEVO: dlg_cliente(1); break;
	case O_CLI_CAMBIA: dlg_cliente(0); break;
	case O_CLI_QUITA:
		if (sel_c < 0 || sel_c >= L.nc)
			break;
		copia(t, L.c[sel_c].nombre, sizeof t);
		memmove(&L.c[sel_c], &L.c[sel_c + 1], (size_t)(L.nc - sel_c - 1) * sizeof *L.c);
		L.nc--;
		cambio("cliente quitado");
		ap_avisa("Cliente «%s» quitado (sus facturas siguen igual; Ctrl+Z lo devuelve)", t);
		break;
	case O_CLI_FACTURA:
		if (sel_c < 0 || sel_c >= L.nc)
			break;
		VISTA = P_FACTURAS;
		dlg_factura(1, L.c[sel_c].id);
		break;
	case O_PRO_NUEVO: dlg_producto(1); break;
	case O_PRO_CAMBIA: dlg_producto(0); break;
	case O_PRO_QUITA:
		if (sel_p < 0 || sel_p >= L.np)
			break;
		copia(t, L.p[sel_p].nombre, sizeof t);
		memmove(&L.p[sel_p], &L.p[sel_p + 1], (size_t)(L.np - sel_p - 1) * sizeof *L.p);
		L.np--;
		cambio("producto quitado");
		ap_avisa("Producto «%s» quitado", t);
		break;
	case O_EMPRESA: dlg_empresa(); break;
	case O_LOGO: o64_dialogo(0, "El logotipo", "Imágenes (PNG, JPG)|Todos los archivos", EXT_IMG, L.e.logo, 0, al_logo); break;
	case O_LOGO_QUITA:
		if (L.e.logo[0]) {
			L.e.logo[0] = 0;
			cambio("sin logotipo");
		}
		break;
	case O_SERIE: dlg_serie(); break;
	case O_COMPRUEBA: {
		char d[2000];
		int m = fa_comprueba(&L, d, sizeof d);

		if (m)
			ap_aviso_cuadro("La numeración", d);
		else
			ap_aviso_cuadro("La numeración", "Todo bien: cada serie va seguida, sin huecos ni repetidos, y con las fechas en orden.");
		dice("facturas: comprueba: %d (%s)", m, d);
		break;
	}
	case O_VER_TODAS: case O_VER_PEND: case O_VER_COBR:
		filtro = id - O_VER_TODAS;
#ifdef OFI_CLASICA
		VISTA = P_FACTURAS;
#endif
		rehaz_vista();
		prim_f = 0;
		ap_avisa(filtro == 0 ? "Todas las facturas" : filtro == 1 ? "Solo las pendientes de cobro" : "Solo las cobradas");
		break;
#ifdef OFI_CLASICA
	case O_VISTA_FAC: case O_VISTA_CLI: case O_VISTA_PRO: case O_VISTA_EMP:
		VISTA = id - O_VISTA_FAC;
		dice("facturas: se ve %d", VISTA);
		break;
#endif
	}
	A.sucio = 1;
}

static void estado_cinta(void)
{
	fa_factura *f = factura();
	int k;

	for (k = -1; k < A.cinta.n; k++) {
		ui_boton *d = k < 0 ? A.cinta.rapidos : A.cinta.p[k].b;
		int nd = k < 0 ? A.cinta.n_rapidos : A.cinta.p[k].n, j;

		for (j = 0; j < nd; j++) {
			ui_boton *b = &d[j];

			switch (b->id) {
			case O_CAMBIA_F: case O_RECTIFICA: case O_LINEA_NUEVA: case O_PDF: case O_IMPRIMIR: case O_QUITA_F:
				b->apagado = !f;
				break;
			case O_LINEA_CAMBIA: case O_LINEA_QUITA: b->apagado = !f || sel_l < 0 || sel_l >= f->nl; break;
			case O_COBRADA: b->apagado = !f || !f->emitida; b->activo = f && f->cobrada; break;
			/* (auditoría 06/12/2026) emitir, solo un borrador; las demás siguen
			 * encendidas: con una emitida, dicen por qué no se puede */
			case O_EMITIR: b->apagado = !f || f->emitida; break;
			case O_DESHACER: b->apagado = !o64_pila_puede_atras(&pila); break;
			case O_REHACER: b->apagado = !o64_pila_puede_adelante(&pila); break;
			case O_CLI_CAMBIA: case O_CLI_QUITA: case O_CLI_FACTURA: b->apagado = sel_c < 0 || sel_c >= L.nc; break;
			case O_PRO_CAMBIA: case O_PRO_QUITA: b->apagado = sel_p < 0 || sel_p >= L.np; break;
			case O_LOGO_QUITA: b->apagado = !L.e.logo[0]; break;
			case O_VER_TODAS: case O_VER_PEND: case O_VER_COBR: b->activo = filtro == b->id - O_VER_TODAS; break;
#ifdef OFI_CLASICA
			case O_VISTA_FAC: case O_VISTA_CLI: case O_VISTA_PRO: case O_VISTA_EMP: b->activo = VISTA == b->id - O_VISTA_FAC; break;
#endif
			}
		}
	}
}

/* ---- pintar ---- */
/* lo que se ve: las filas de las listas, para el ratón */
static int lx, ly, lw, lfila, ln_vis;	/* la lista de la izquierda (o la de clientes/productos) */
static int dlx, dly, dlw, dlfila, dln;	/* las líneas de la factura */

static void corta(char *t, int an, int neg)
{
	u32 n = largo(t);

	if ((neg ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t)) <= an)
		return;
	while (n > 0) {
		do
			n--;
		while (n > 0 && ((u8)t[n] & 0xC0) == 0x80);
		t[n] = 0;
		{
			char p[600];

			fmt(p, sizeof p, "%s…", t);
			if ((neg ? lz_ui_ancho_negrita(p) : lz_ui_ancho(p)) <= an) {
				copia(t, p, 600);
				return;
			}
		}
	}
}

static void texto(int x, int y, int an, const char *s, u32 c, int neg, int dcha)
{
	char t[600];
	int w;

#ifdef OFI_CLASICA
	/* (sin sitio, nada: en una ventana de 800 × 600 la columna del cliente
	 * no cabe y se montaba encima del total) */
	if (an < 0)
		return;
#endif
	copia(t, s, sizeof t);
	if (an > 0)
		corta(t, an, neg);
	w = neg ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t);
	if (dcha)
		x -= w;
	if (neg)
		lz_ui_negrita(&A.l, x, y, t, c);
	else
		lz_ui(&A.l, x, y, t, c);
}

static void tarjeta(int x, int y, int an, int al)
{
	int s = ui_esc(3), k;

	/* una sombra suave (tres pasos translúcidos) */
	for (k = 1; k <= s; k++)
		lz_rect_a(&A.l, x + k, y + k, an, al, 0x000000, ui_t->oscuro ? 40 : 14);
	lz_rect(&A.l, x, y, an, al, ui_t->campo);
	lz_marco(&A.l, x, y, an, al, ui_t->raya);
}

/* una fila elegida: el fondo, la raya del acento a la izquierda y la letra en negrita */
static void fila_elegida(int x, int y, int an, int al)
{
	lz_rect(&A.l, x, y, an, al, ui_t->pulsado);
	lz_rect(&A.l, x, y, ui_esc(4), al, ui_t->acento);
}

/* cobrada: un círculo lleno; pendiente: un aro (la forma, no el color);
 * (auditoría 06/12/2026) borrador (cobrada < 0): un cuadrado hueco */
static void marca_estado(int x, int cy, int cobrada)
{
	int r = ui_esc(5);

	if (cobrada < 0) {
		lz_rect(&A.l, x - r, cy - r, 2 * r, 2 * r, UI_TINTA);
		lz_rect(&A.l, x - r + ui_esc(2), cy - r + ui_esc(2), 2 * r - 2 * ui_esc(2), 2 * r - 2 * ui_esc(2), ui_t->campo);
		return;
	}
	lz_circulo(&A.l, x * 16, cy * 16, r * 16, UI_TINTA);
	if (!cobrada)
		lz_circulo(&A.l, x * 16, cy * 16, (r - ui_esc(2)) * 16, ui_t->campo);
}

static void cabecera_lista(int x, int y, int an, int al)
{
	lz_rect(&A.l, x, y, an, al, ui_t->cabecera);
	lz_raya_h(&A.l, x, y + al - 1, an, ui_t->raya_fuerte);
}

static void pinta_facturas(int y0, int y1)
{
	int pad = ui_esc(12), U = lz_ui_alto(), B = lz_ui_base(), fila = U + ui_esc(12);
	int x = pad, an = (A.l.an - 3 * pad) / 2, al = y1 - y0 - 2 * pad, y = y0 + pad;
	int w_num = lz_ui_ancho_negrita("R2026-0000") + ui_esc(14), w_fe = lz_ui_ancho_negrita("00/00/0000") + ui_esc(14);
	int w_to = lz_ui_ancho_negrita("-00.000,00 €"), w_es = lz_ui_ancho_negrita("Pendiente") + ui_esc(28);
	int c_fe = x + pad + w_num, c_cl = c_fe + w_fe, c_es = x + an - pad - w_es, c_to = c_es - ui_esc(14);
	int k;
	char t[300], a[48];
	fa_factura *f;

	tarjeta(x, y, an, al);
	cabecera_lista(x + 1, y + 1, an - 2, fila);
	texto(x + pad, y + 1 + (fila - U) / 2 + B, c_fe - x - pad - 4, "Número", UI_TINTA, 1, 0);
	texto(c_fe, y + 1 + (fila - U) / 2 + B, c_cl - c_fe - 4, "Fecha", UI_TINTA, 1, 0);
	texto(c_cl, y + 1 + (fila - U) / 2 + B, c_to - c_cl - ui_esc(70), "Cliente", UI_TINTA, 1, 0);
	texto(c_to, y + 1 + (fila - U) / 2 + B, 0, "Total", UI_TINTA, 1, 1);
	texto(c_es + ui_esc(16), y + 1 + (fila - U) / 2 + B, x + an - c_es - ui_esc(20), "Estado", UI_TINTA, 1, 0);
	lx = x;
	ly = y + 1 + fila;
	lw = an;
	lfila = fila;
	ln_vis = (al - fila - 2) / fila;
	if (ln_vis < 1)
		ln_vis = 1;
	/* (que la elegida se vea) */
	for (k = 0; k < n_vis; k++)
		if (vis[k] == sel_f) {
			if (k < prim_f)
				prim_f = k;
			if (k >= prim_f + ln_vis)
				prim_f = k - ln_vis + 1;
		}
	if (prim_f > n_vis - ln_vis)
		prim_f = n_vis - ln_vis;
	if (prim_f < 0)
		prim_f = 0;
	lz_recorte(&A.l, x + 1, ly, an - 2, al - fila - 2);
	if (!n_vis)
		texto(x + pad, ly + ui_esc(16) + B, an - 2 * pad, L.nf ? "Ninguna con este filtro (" DONDE_VER ")" : "Aún no hay facturas: «Nueva» (Ctrl+U)", UI_TINTA_GRIS, 0, 0);
	for (k = prim_f; k < n_vis && k < prim_f + ln_vis + 1; k++) {
		fa_totales tt;
		int yy = ly + (k - prim_f) * fila, el = vis[k] == sel_f, by = yy + (fila - U) / 2 + B;

		f = &L.f[vis[k]];
		fa_totales_de(f, &tt);
		if (el)
			fila_elegida(x + 1, yy, an - 2, fila);
		/* (auditoría 06/12/2026) el borrador: «Borrador N», en negrita, y en
		 * Estado la palabra «Borrador» con su marca (un cuadrado hueco) */
		texto(x + pad, by, c_fe - x - pad - 4, nombre_f(&L, vis[k], t, sizeof t), UI_TINTA, el || !f->emitida, 0);
		fa_fecha_txt(f->fecha, a, sizeof a);
		texto(c_fe, by, c_cl - c_fe - 4, a, UI_TINTA, el, 0);
		fa_importe(tt.total, a, sizeof a, 1);
		anade(a, " €", sizeof a);
		{
			int wt = el ? lz_ui_ancho_negrita(a) : lz_ui_ancho(a);

			texto(c_cl, by, c_to - c_cl - (wt > w_to ? wt : w_to) - ui_esc(10), f->c_nombre[0] ? f->c_nombre : "(sin cliente)", UI_TINTA, el, 0);
		}
		texto(c_to, by, 0, a, UI_TINTA, el, 1);
		marca_estado(c_es + ui_esc(6), yy + fila / 2, f->emitida ? f->cobrada : -1);
		texto(c_es + ui_esc(16), by, x + an - c_es - ui_esc(20), !f->emitida ? "Borrador" : f->cobrada ? "Cobrada" : "Pendiente", UI_TINTA, el || !f->cobrada, 0);
		lz_raya_h(&A.l, x + 1, yy + fila - 1, an - 2, ui_t->rejilla);
	}
	lz_sin_recorte(&A.l);

	/* la elegida, a la derecha */
	x = 2 * pad + an;
	an = A.l.an - x - pad;
	tarjeta(x, y, an, al);
	f = factura();
	dln = 0;
	if (!f) {
		texto(x + pad, y + pad + B + ui_esc(8), an - 2 * pad, "Elija una factura de la lista, o haga una nueva", UI_TINTA_GRIS, 0, 0);
		return;
	}
	{
		fa_totales tt;
		int yy = y + pad, cx = x + pad, cw = an - 2 * pad, j;
		int g = ui_esc(14), k_im = cx + cw, k_iv = k_im - ui_esc(6) - lz_ui_ancho_negrita("-00.000,00") - g;
		int k_dt = k_iv - lz_ui_ancho_negrita("10 %") - g, k_pr = k_dt - lz_ui_ancho_negrita("10,5 %") - g;
		int k_ca = k_pr - lz_ui_ancho_negrita("00.000,00") - g, k_de = k_ca - lz_ui_ancho_negrita("Cant.") - g;
		int gt = hoy_letra_actual() * 3 / 2;

		fa_totales_de(f, &tt);
		if (f->emitida)
			fmt(t, sizeof t, "%s %s", f->rectifica[0] ? "Rectificativa" : "Factura", f->numero);
		else
			nombre_f(&L, sel_f, t, sizeof t);
		ap_texto_grande(&A.l, cx, yy + gt, t, gt, UI_TINTA, 1);
		if (!f->emitida) {
			/* (auditoría 06/12/2026) */
			copia(t, "Borrador: sin número", sizeof t);
		} else if (f->cobrada) {
			char c[16];

			fa_fecha_txt(f->cobro, c, sizeof c);
			fmt(t, sizeof t, "Cobrada el %s", c);
		} else
			copia(t, "Pendiente de cobro", sizeof t);
		{
			int wt = !f->cobrada ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t);

			marca_estado(k_im - wt - ui_esc(12), yy + gt * 2 / 3, f->emitida ? f->cobrada : -1);
			texto(k_im, yy + gt * 2 / 3 - U / 2 + B, 0, t, UI_TINTA, !f->cobrada, 1);
		}
		yy += gt + ui_esc(12);
		lz_rect(&A.l, cx, yy, ui_esc(48), ui_esc(3), ui_t->acento);
		yy += ui_esc(10);
		/* (auditoría 06/12/2026) qué se puede hacer con ella, dicho llano */
		texto(cx, yy + B, cw, f->emitida ? "Emitida: ya no se puede cambiar. Para corregirla, «Rectificar»." :
			"BORRADOR: aún se puede cambiar. Cuando esté bien, «Emitir» (Ctrl+E).", UI_TINTA, 1, 0);
		yy += U + ui_esc(4);
		/* (auditoría 06/12/2026) la de la factura (el borrador, aún no) y la
		 * de la operación si es otra */
		fa_fecha_txt(f->fecha, a, sizeof a);
		if (f->emitida)
			fmt(t, sizeof t, "Fecha: %s", a);
		else
			copia(t, "Fecha: la del día en que se emita", sizeof t);
		if (f->operacion[0] && (!f->emitida || !iguales(f->operacion, f->fecha))) {
			char o[16], u[80];

			fa_fecha_txt(f->operacion, o, sizeof o);
			fmt(u, sizeof u, " · Fecha de la operación: %s", o);
			anade(t, u, sizeof t);
		}
		texto(cx, yy + B, cw, t, UI_TINTA, 0, 0);
		yy += U + ui_esc(4);
		fmt(t, sizeof t, "%s%s%s", f->c_nombre[0] ? f->c_nombre : "(sin cliente)", f->c_nif[0] ? " · NIF " : "", f->c_nif);
		texto(cx, yy + B, cw, t, UI_TINTA, 1, 0);
		yy += U + ui_esc(4);
		if (f->rectifica[0]) {
			fmt(t, sizeof t, "Rectifica la %s: %s", f->rectifica, f->motivo);
			texto(cx, yy + B, cw, t, UI_TINTA, 0, 0);
			yy += U + ui_esc(4);
		}
		if (f->recargo || f->irpf) {
			char p[16];

			fa_pct(f->irpf, p, sizeof p);
			fmt(t, sizeof t, "%s%s%s%s", f->recargo ? "Con recargo de equivalencia" : "", f->recargo && f->irpf ? " · " : "", f->irpf ? "Retención de IRPF " : "", f->irpf ? p : "");
			if (f->irpf)
				anade(t, " %", sizeof t);
			texto(cx, yy + B, cw, t, UI_TINTA_GRIS, 0, 0);
			yy += U + ui_esc(4);
		}
		yy += ui_esc(8);
		/* las líneas */
		cabecera_lista(cx, yy, cw, fila);
		{
			int by = yy + (fila - U) / 2 + B;

			texto(cx + ui_esc(8), by, k_de - cx - 8, "Descripción", UI_TINTA, 1, 0);
			texto(k_ca, by, 0, "Cant.", UI_TINTA, 1, 1);
			texto(k_pr, by, 0, "Precio", UI_TINTA, 1, 1);
			texto(k_dt, by, 0, "Dto.", UI_TINTA, 1, 1);
			texto(k_iv, by, 0, "IVA", UI_TINTA, 1, 1);
			texto(k_im - ui_esc(6), by, 0, "Importe", UI_TINTA, 1, 1);
		}
		yy += fila;
		dlx = cx;
		dly = yy;
		dlw = cw;
		dlfila = fila;
		{
			int sitio_tot = (tt.nt * (2 + f->recargo) + 3 + (f->irpf != 0)) * (U + ui_esc(6)) + ui_esc(20);
			int caben = (y + al - pad - sitio_tot - yy) / fila;

			if (caben < 2)
				caben = 2;
			for (j = 0; j < f->nl && j < caben; j++) {
				const fa_linea *l = &f->l[j];
				int el = j == sel_l, by = yy + (fila - U) / 2 + B;

				if (j == caben - 1 && f->nl > caben) {
					fmt(t, sizeof t, "(y %d líneas más: en el PDF salen todas)", f->nl - j);
					texto(cx + ui_esc(8), by, cw, t, UI_TINTA_GRIS, 0, 0);
					yy += fila;
					break;
				}
				if (el)
					fila_elegida(cx, yy, cw, fila);
				texto(cx + ui_esc(10), by, k_de - cx - ui_esc(14), l->desc, UI_TINTA, el, 0);
				fa_cant(l->cant, a, sizeof a);
				texto(k_ca, by, 0, a, UI_TINTA, el, 1);
				fa_importe(l->precio, a, sizeof a, 1);
				texto(k_pr, by, 0, a, UI_TINTA, el, 1);
				if (l->dto) {
					fa_pct(l->dto, a, sizeof a);
					anade(a, " %", sizeof a);
					texto(k_dt, by, 0, a, UI_TINTA, el, 1);
				}
				fa_pct(l->iva, a, sizeof a);
				anade(a, " %", sizeof a);
				texto(k_iv, by, 0, a, UI_TINTA, el, 1);
				fa_importe(fa_linea_importe(l), a, sizeof a, 1);
				texto(k_im - ui_esc(6), by, 0, a, UI_TINTA, el, 1);
				lz_raya_h(&A.l, cx, yy + fila - 1, cw, ui_t->rejilla);
				yy += fila;
				dln = j + 1;
			}
			if (!f->nl) {
				texto(cx + ui_esc(10), yy + (fila - U) / 2 + B, cw, "Sin líneas: «Añadir línea» (Ctrl+L)", UI_TINTA_GRIS, 0, 0);
				yy += fila;
			}
		}
		/* los totales */
		yy += ui_esc(12);
		{
			int xl = cx + cw * 45 / 100, xr = k_im - ui_esc(6), paso = U + ui_esc(6);
			char p[16];

			for (j = 0; j < tt.nt; j++) {
				const fa_tramo *q = &tt.t[j];

				fa_pct(q->iva, p, sizeof p);
				fmt(t, sizeof t, "Base al %s %%", p);
				texto(xl, yy + B, xr - xl - ui_esc(110), t, UI_TINTA, 0, 0);
				fa_importe(q->base, a, sizeof a, 1);
				texto(xr, yy + B, 0, a, UI_TINTA, 0, 1);
				yy += paso;
				fmt(t, sizeof t, "IVA %s %%", p);
				texto(xl, yy + B, xr - xl - ui_esc(110), t, UI_TINTA, 0, 0);
				fa_importe(q->cuota, a, sizeof a, 1);
				texto(xr, yy + B, 0, a, UI_TINTA, 0, 1);
				yy += paso;
				if (f->recargo) {
					fa_pct(q->rrec, p, sizeof p);
					fmt(t, sizeof t, "Recargo %s %%", p);
					texto(xl, yy + B, xr - xl - ui_esc(110), t, UI_TINTA, 0, 0);
					fa_importe(q->recargo, a, sizeof a, 1);
					texto(xr, yy + B, 0, a, UI_TINTA, 0, 1);
					yy += paso;
				}
			}
			if (f->irpf) {
				fa_pct(f->irpf, p, sizeof p);
				fmt(t, sizeof t, "Retención IRPF %s %%", p);
				texto(xl, yy + B, xr - xl - ui_esc(110), t, UI_TINTA, 0, 0);
				fa_importe(-tt.irpf, a, sizeof a, 1);
				texto(xr, yy + B, 0, a, UI_TINTA, 0, 1);
				yy += paso;
			}
			lz_rect(&A.l, xl, yy, xr - xl + ui_esc(4), ui_esc(2), UI_TINTA);
			yy += ui_esc(8);
			fa_importe(tt.total, a, sizeof a, 1);
			anade(a, " €", sizeof a);
			ap_texto_grande(&A.l, xl, yy + gt, "Total", gt, UI_TINTA, 1);
			ap_texto_grande(&A.l, xr - ap_ancho_grande(a, gt, 1), yy + gt, a, gt, UI_TINTA, 1);
		}
	}
}

static void pinta_tabla(int y0, int y1, int clientes)
{
	int pad = ui_esc(12), U = lz_ui_alto(), B = lz_ui_base(), fila = U + ui_esc(12);
	int x = pad, an = A.l.an - 2 * pad, al = y1 - y0 - 2 * pad, y = y0 + pad, k, n = clientes ? L.nc : L.np;
	int *prim = clientes ? &prim_c : &prim_p, sel = clientes ? sel_c : sel_p;
	int c1 = x + an * 38 / 100, c2 = x + an * 60 / 100, c3 = x + an * 86 / 100;
	char t[300], a[48];

	tarjeta(x, y, an, al);
	cabecera_lista(x + 1, y + 1, an - 2, fila);
	{
		int by = y + 1 + (fila - U) / 2 + B;

		texto(x + pad, by, c1 - x - pad, "Nombre", UI_TINTA, 1, 0);
		if (clientes) {
			texto(c1, by, c2 - c1, "NIF", UI_TINTA, 1, 0);
			texto(c2, by, c3 - c2, "Población", UI_TINTA, 1, 0);
			texto(c3, by, x + an - c3, "Recargo", UI_TINTA, 1, 0);
		} else {
			texto(c2 - ui_esc(10), by, 0, "Precio sin IVA", UI_TINTA, 1, 1);
			texto(c2 + ui_esc(30), by, c3 - c2, "IVA", UI_TINTA, 1, 0);
			texto(c3, by, x + an - c3, "Con IVA", UI_TINTA, 1, 0);
		}
	}
	lx = x;
	ly = y + 1 + fila;
	lw = an;
	lfila = fila;
	ln_vis = (al - fila - 2) / fila;
	if (ln_vis < 1)
		ln_vis = 1;
	if (sel >= 0 && sel < *prim)
		*prim = sel;
	if (sel >= *prim + ln_vis)
		*prim = sel - ln_vis + 1;
	if (*prim > n - ln_vis)
		*prim = n - ln_vis;
	if (*prim < 0)
		*prim = 0;
	lz_recorte(&A.l, x + 1, ly, an - 2, al - fila - 2);
	if (!n)
		texto(x + pad, ly + ui_esc(16) + B, an - 2 * pad, clientes ? "Aún no hay clientes: «Nuevo cliente» (Ctrl+U)" : "Aún no hay productos: «Nuevo producto» (Ctrl+U)", UI_TINTA_GRIS, 0, 0);
	for (k = *prim; k < n && k < *prim + ln_vis + 1; k++) {
		int yy = ly + (k - *prim) * fila, el = k == sel, by = yy + (fila - U) / 2 + B;

		if (el)
			fila_elegida(x + 1, yy, an - 2, fila);
		if (clientes) {
			const fa_cliente *c = &L.c[k];
			const char *por;

			texto(x + pad, by, c1 - x - pad - 8, c->nombre[0] ? c->nombre : "(sin nombre)", UI_TINTA, el, 0);
			if (c->nif[0] && fa_nif_valido(c->nif, &por)) {
				/* el NIF que no cuadra: con su aviso escrito y el trazo ondulado */
				fmt(t, sizeof t, "%s (¡no cuadra!)", c->nif);
				texto(c1, by, c2 - c1 - 8, t, UI_TINTA, 1, 0);
				lz_ondulada(&A.l, c1, by + ui_esc(3), lz_ui_ancho_negrita(c->nif), UI_TINTA);
			} else
				texto(c1, by, c2 - c1 - 8, c->nif[0] ? c->nif : "—", UI_TINTA, el, 0);
			texto(c2, by, c3 - c2 - 8, c->poblacion, UI_TINTA, el, 0);
			texto(c3, by, x + an - c3 - 8, c->recargo ? "Sí" : "No", UI_TINTA, el, 0);
		} else {
			const fa_producto *p = &L.p[k];
			char q[16];

			texto(x + pad, by, c2 - x - pad - ui_esc(130), p->nombre, UI_TINTA, el, 0);
			fa_importe(p->precio, a, sizeof a, 1);
			anade(a, " €", sizeof a);
			texto(c2 - ui_esc(10), by, 0, a, UI_TINTA, el, 1);
			fa_pct(p->iva, q, sizeof q);
			fmt(t, sizeof t, "%s %%", q);
			texto(c2 + ui_esc(30), by, c3 - c2, t, UI_TINTA, el, 0);
			fa_importe(p->precio + fa_muldiv(p->precio, p->iva, 1, 10000), a, sizeof a, 1);
			anade(a, " €", sizeof a);
			texto(c3, by, x + an - c3, a, UI_TINTA, el, 0);
		}
		lz_raya_h(&A.l, x + 1, yy + fila - 1, an - 2, ui_t->rejilla);
	}
	lz_sin_recorte(&A.l);
}

/* el logotipo, para la pestaña Empresa (se lee una vez) */
static char logo_visto[600];
static u32 *logo_px;
static int logo_an, logo_al;

static void carga_logo(void)
{
	u32 n;
	const char *e;
	u8 *d;

	if (iguales(logo_visto, L.e.logo))
		return;
	copia(logo_visto, L.e.logo, sizeof logo_visto);
	if (logo_px)
		so_suelta(logo_px);
	logo_px = NULL;
	if (!L.e.logo[0])
		return;
	d = so_lee_archivo(L.e.logo, &n, 16u << 20, &e);
	if (d) {
		logo_px = imagen_lee(d, n, &logo_an, &logo_al);
		so_suelta(d);
	}
}

static void pinta_empresa(int y0, int y1)
{
	int pad = ui_esc(12), U = lz_ui_alto(), B = lz_ui_base(), paso = U + ui_esc(8);
	int x = pad, an = A.l.an - 2 * pad, al = y1 - y0 - 2 * pad, y = y0 + pad, yy, xv = x + pad + ui_esc(200), i;
	const fa_empresa *e = &L.e;
	char t[400], p[16];
	const char *por;
	static const char *const rot[] = { "Nombre o razón social", "NIF", "Dirección", "CP y población", "Teléfono", "Correo", "IBAN", "Forma de pago", "Retención de IRPF", "Pie legal", "Logotipo" };

	tarjeta(x, y, an, al);
	yy = y + pad;
	ap_texto_grande(&A.l, x + pad, yy + hoy_letra_actual() * 3 / 2, "La empresa", hoy_letra_actual() * 3 / 2, UI_TINTA, 1);
	yy += hoy_letra_actual() * 3 / 2 + ui_esc(16);
	for (i = 0; i < 11; i++) {
		const char *v = "";

		switch (i) {
		case 0: v = e->nombre; break;
		case 1:
			if (e->nif[0] && fa_nif_valido(e->nif, &por)) {
				fmt(t, sizeof t, "%s (¡no cuadra: %s!)", e->nif, por);
				v = t;
			} else
				v = e->nif;
			break;
		case 2: v = e->direccion; break;
		case 3: v = e->poblacion; break;
		case 4: v = e->telefono; break;
		case 5: v = e->correo; break;
		case 6: v = e->iban; break;
		case 7: v = e->pago; break;
		case 8:
			if (e->irpf) {
				fa_pct(e->irpf, p, sizeof p);
				fmt(t, sizeof t, "%s %%", p);
				v = t;
			} else
				v = "sin retención";
			break;
		case 9: v = e->pie; break;
		case 10: v = e->logo[0] ? sin_carpeta(e->logo) : "sin logotipo"; break;
		}
		texto(x + pad, yy + B, xv - x - pad - 8, rot[i], UI_TINTA_GRIS, 0, 0);
		texto(xv, yy + B, x + an * 62 / 100 - xv, v[0] ? v : "—", UI_TINTA, i == 0, 0);
		yy += paso;
	}
	if (!e->nombre[0])
		texto(x + pad, yy + ui_esc(8) + B, an - 2 * pad, "Ponga los datos con «Datos de la empresa»: salen en cada factura", UI_TINTA, 1, 0);
	/* el logotipo y las series, a la derecha */
	carga_logo();
	{
		int rx = x + an * 64 / 100, rw = x + an - pad - rx, ry = y + pad + ui_esc(40);

		if (logo_px) {
			int w = rw, h = logo_al * rw / (logo_an ? logo_an : 1);

			/* (sin agrandarlo más que la escala de la letra: no se pixela) */
			if (w > ui_esc(logo_an)) {
				w = ui_esc(logo_an);
				h = ui_esc(logo_al);
			}
			if (h > ui_esc(160)) {
				h = ui_esc(160);
				w = logo_an * h / (logo_al ? logo_al : 1);
			}
			lz_marco(&A.l, rx - 1, ry - 1, w + 2, h + 2, ui_t->raya);
			lz_rect(&A.l, rx, ry, w, h, 0xFFFFFF);
			lz_imagen(&A.l, logo_px, logo_an, logo_al, rx, ry, w, h, 1);
			ry += h + ui_esc(20);
		}
		texto(rx, ry + B, rw, "Las series", UI_TINTA, 1, 0);
		ry += paso;
		for (i = 0; i < L.ns; i++) {
			int n = 0, k;

			for (k = 0; k < L.nf; k++)
				if (L.f[k].emitida && L.f[k].serie == i)
					n++;
			if (L.s[i].historica)
				fmt(t, sizeof t, "%s — %d (no admite nuevas)", L.s[i].nombre, n);
			else {
				char nn[64];

				fa_numero_de(&L, i, 1, nn, sizeof nn);
				fmt(t, sizeof t, "%s…  %s%s — %d", nn, L.s[i].nombre, L.s[i].rectificativa && !strstr(L.s[i].nombre, "ectificativ") ? " (rectificativas)" : "", n);
			}
			texto(rx, ry + B, rw, t, UI_TINTA, 0, 0);
			ry += paso;
		}
	}
}

static void pinta(void)
{
	int y0, y1, p = VISTA;
	char est[400], a[48], b[48], nbt[40];
	fa_cent pend = 0, ano = 0;
	int i, na = ano_de_hoy(), nb = 0;

	estado_cinta();
	lz_rect(&A.l, 0, 0, A.l.an, A.l.al, ui_t->mesa);
	y0 = ap_cinta_pinta();
	y1 = A.l.al - ap_estado_alto();
	if (p == P_CLIENTES || p == P_PRODUCTOS)
		pinta_tabla(y0, y1, p == P_CLIENTES);
	else if (p == P_EMPRESA)
		pinta_empresa(y0, y1);
	else
		pinta_facturas(y0, y1);
	/* (auditoría 06/12/2026) las cuentas, solo con las emitidas */
	for (i = 0; i < L.nf; i++) {
		fa_totales tt;

		if (!L.f[i].emitida) {
			nb++;
			continue;
		}
		fa_totales_de(&L.f[i], &tt);
		if (!L.f[i].cobrada)
			pend += tt.total;
		if (atoi(L.f[i].fecha) == na)
			ano += tt.base;
	}
	fa_importe(pend, a, sizeof a, 1);
	fa_importe(ano, b, sizeof b, 1);
	if (nb)
		fmt(nbt, sizeof nbt, " (y %d borrador%s)", nb, nb == 1 ? "" : "es");
	else
		nbt[0] = 0;
	fmt(est, sizeof est, "%d facturas%s · %d clientes · %d productos|Por cobrar: %s € · Base facturada en %d: %s €%s", L.nf - nb, nbt, L.nc, L.np, a, na, b, version != guardada ? " · sin guardar" : "");
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- el ratón y el teclado ---- */
static int en_lista(int x, int y)
{
	if (x < lx || x >= lx + lw || y < ly || y >= ly + ln_vis * lfila)
		return -1;
	return (y - ly) / lfila;
}

static void raton(const so_suceso *s)
{
	int id, k, p = VISTA;

	if (ap_raton_cinta(s, &id)) {
		if (id == AP_AYUDA)
			ap_aviso_cuadro("Facturas", "Facturas: Ctrl+U una nueva (o un cliente, o un producto, según la pestaña), Intro cambia la elegida, Ctrl+L añade una línea, Supr la quita, Ctrl+P el PDF, Ctrl+G guarda, Ctrl+A abre otro libro, Ctrl+Z y Ctrl+Y deshacen y rehacen sin límite. Las flechas eligen. Una factura nueva es un borrador: se cambia y se quita libremente. Con «Emitir» (Ctrl+E) se le pone su número, el siguiente de la serie, y la fecha de hoy, y ya no se puede cambiar ni quitar (solo apuntar el cobro): si tiene un error, se corrige con una rectificativa. Los importes se cuentan en céntimos exactos. Se guarda una copia sola cada pocos segundos: si se va la luz, se recupera.");
		else if (id >= 0 && !ap_orden_comun(id) && id != AP_PESTANA)
			orden(id);
		A.sucio = 1;
		return;
	}
	if (s->clase != SO_BAJA || !(s->botones & SO_BOTON_IZQ))
		return;
	k = en_lista(s->x, s->y);
	if (p == P_CLIENTES || p == P_PRODUCTOS) {
		int n = p == P_CLIENTES ? L.nc : L.np, *prim = p == P_CLIENTES ? &prim_c : &prim_p;

		if (k >= 0 && *prim + k < n) {
			*(p == P_CLIENTES ? &sel_c : &sel_p) = *prim + k;
			if (s->veces >= 2)
				orden(p == P_CLIENTES ? O_CLI_CAMBIA : O_PRO_CAMBIA);
			A.sucio = 1;
		}
		return;
	}
	if (p == P_EMPRESA) {
		if (s->veces >= 2)
			orden(O_EMPRESA);
		return;
	}
	if (k >= 0 && prim_f + k < n_vis) {
		if (sel_f != vis[prim_f + k])
			sel_l = -1;
		sel_f = vis[prim_f + k];
		rehaz_vista();
		if (s->veces >= 2)
			orden(O_CAMBIA_F);
		A.sucio = 1;
		return;
	}
	if (s->x >= dlx && s->x < dlx + dlw && s->y >= dly && s->y < dly + dln * dlfila) {
		sel_l = (s->y - dly) / dlfila;
		if (s->veces >= 2)
			orden(O_LINEA_CAMBIA);
		A.sucio = 1;
	}
}

static void mueve(int d)
{
	int p = VISTA;

	if (p == P_CLIENTES) {
		sel_c += d;
		if (sel_c >= L.nc)
			sel_c = L.nc - 1;
		if (sel_c < 0)
			sel_c = L.nc ? 0 : -1;
	} else if (p == P_PRODUCTOS) {
		sel_p += d;
		if (sel_p >= L.np)
			sel_p = L.np - 1;
		if (sel_p < 0)
			sel_p = L.np ? 0 : -1;
	} else if (p != P_EMPRESA && n_vis) {
		int k;

		for (k = 0; k < n_vis && vis[k] != sel_f; k++)
			;
		k = k == n_vis ? 0 : k + d;
		if (k < 0)
			k = 0;
		if (k >= n_vis)
			k = n_vis - 1;
		if (vis[k] != sel_f)
			sel_l = -1;
		sel_f = vis[k];
		rehaz_vista();
		{
			char n[40];

			dice("facturas: elegida %s", nombre_f(&L, sel_f, n, sizeof n));
		}
	}
	A.sucio = 1;
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int p = VISTA;

	if (ap_tecla_cinta(s))
		return;
#ifdef OFI_CLASICA
	/* Ctrl+Tab y Ctrl+Mayús+Tab: lo siguiente del menú «Ver» */
	if (t == SO_T_CTRL_TAB || (t == SO_TAB && (s->mods & SO_CON_CONTROL))) {
		VISTA = (VISTA + ((s->mods & SO_CON_MAYUS) ? 3 : 1)) % 4;
		A.sucio = 1;
		return;
	}
#endif
	if (s->mods & SO_CON_CONTROL) {
		switch (t) {
		/* (los de toda la oficina, como en Pluma: U nuevo, A abrir, G guardar) */
		case 21: orden(p == P_CLIENTES ? O_CLI_NUEVO : p == P_PRODUCTOS ? O_PRO_NUEVO : O_NUEVA); break;	/* U */
		case 7: orden(s->mods & SO_CON_MAYUS ? O_GUARDAR_COMO : O_GUARDAR); break;	/* G (con Mayús: como) */
		case 1: orden(O_ABRIR); break;			/* A */
		case 26: orden(O_DESHACER); break;		/* Z */
		case 25: orden(O_REHACER); break;		/* Y */
		case 16: orden(O_PDF); break;			/* P */
		case 12: orden(O_LINEA_NUEVA); break;		/* L */
		case 5: orden(O_EMITIR); break;			/* E (auditoría 06/12/2026) */
		}
		return;
	}
	switch (t) {
	case SO_T_ARRIBA: mueve(-1); break;
	case SO_T_ABAJO: mueve(1); break;
	case SO_T_RE_PAG: mueve(-ln_vis); break;
	case SO_T_AV_PAG: mueve(ln_vis); break;
	case SO_T_INICIO: mueve(-1000000); break;
	case SO_T_FIN: mueve(1000000); break;
	case SO_T_DERECHA: case SO_T_IZQUIERDA: {
		/* las líneas de la factura */
		fa_factura *f = factura();

		if (f && f->nl) {
			sel_l += t == SO_T_DERECHA ? 1 : -1;
			if (sel_l >= f->nl)
				sel_l = f->nl - 1;
			if (sel_l < 0)
				sel_l = 0;
			A.sucio = 1;
		}
		break;
	}
	case SO_INTRO:
		orden(p == P_CLIENTES ? O_CLI_CAMBIA : p == P_PRODUCTOS ? O_PRO_CAMBIA : p == P_EMPRESA ? O_EMPRESA : O_CAMBIA_F);
		break;
	case SO_T_SUPR:
		if (p == P_FACTURAS || p == P_VER)
			orden(O_LINEA_QUITA);
		break;
	case SO_T_F1:
		ap_aviso_cuadro("Facturas", "Ctrl+U nueva (en borrador), Ctrl+E emitirla (después ya no se cambia), Intro cambiar, Ctrl+L añadir una línea, Supr quitarla, ← y → elegir la línea, Ctrl+P el PDF, Ctrl+G guardar, Ctrl+A abrir, Ctrl+Z y Ctrl+Y deshacer y rehacer (sin límite). "
#ifdef OFI_CLASICA
				"Ctrl+Tab: lo siguiente del menú Ver (las facturas, los clientes, los productos, la empresa). Alt y la letra subrayada, o F10: los menús.");
#else
				"Ctrl+Tab la pestaña siguiente.");
#endif
		break;
	}
}

static void menu(const so_suceso *s)
{
	if (s->etiqueta == AP_ETIQ_FUERA && s->opcion >= 0 && s->opcion < 64) {
		ui_pestana *pe = &A.cinta.p[A.cinta.activa];
		int k = A.fuera_orden[s->opcion];

#ifdef OFI_CLASICA
		/* (lo de un menú de cosas, con esas cosas a la vista) */
		if (A.cinta.activa >= 0 && A.cinta.activa < NP(vista_del_menu) && vista_del_menu[A.cinta.activa] >= 0)
			VISTA = vista_del_menu[A.cinta.activa];
#endif
		if (k >= 0 && k < pe->n)
			orden(pe->b[k].id);
	} else if (s->etiqueta == AP_ETIQ_MENU) {
		switch (s->opcion) {
		case 0: orden(O_ABRIR); break;
		case 1: orden(O_GUARDAR_COMO); break;
		case 2: orden(O_NUEVO_LIBRO); break;
		case 3: ap_acerca("Las facturas de una empresa, un autónomo o una asociación: clientes, productos, series sin huecos, IVA por tipos, recargo de equivalencia, retención de IRPF, rectificativas, la factura en PDF con el logotipo y el libro de facturas emitidas en CSV."); break;
		}
	}
	A.sucio = 1;
}

/* ---- la recuperación ---- */
static void abre_copia(const char *c, const char *original, int formato)
{
	fa_libro nl;
	const char *e;

	if (fa_lee_archivo(&nl, c, &e)) {
		ap_avisa("La copia no se puede leer: %s", e);
		return;
	}
	pon_libro(&nl);
	if (original && original[0])
		copia(ruta, original, sizeof ruta);
	version++;
	guardada = version - 1;
	sel_f = n_vis ? vis[0] : -1;
	foto_inicial();
	titulo();
	ap_avisa("Abierta la copia: está como se quedó; guárdela (Ctrl+G) para que quede en %s", sin_carpeta(ruta));
}

static int escribe_copia(const char *r)
{
	char *t;
	u32 n = fa_escribe(&L, &t);
	int k;

	if (!t)
		return -1;
	k = o64_escribe(r, t, n, NULL);
	free(t);
	return k;
}

static void sigue_saliendo(void)
{
	saliendo = 1;
	antes_guardar(sale_ya);
}

/* ---- sin ventana ---- */
static void muestra(fa_libro *b)
{
	fa_cliente *c;
	fa_producto *p;
	fa_linea *l;
	int i;
	const char *av;

	fa_libro_nuevo(b, 2026);
	copia(b->e.nombre, "Taller Ñandú, S.L.", sizeof b->e.nombre);
	copia(b->e.nif, "B12345674", sizeof b->e.nif);
	copia(b->e.direccion, "Calle Mayor, 12, bajo", sizeof b->e.direccion);
	copia(b->e.poblacion, "46001 València", sizeof b->e.poblacion);
	copia(b->e.telefono, "960 000 000", sizeof b->e.telefono);
	copia(b->e.correo, "hola@tallernandu.es", sizeof b->e.correo);
	copia(b->e.iban, "ES91 2100 0418 4502 0005 1332", sizeof b->e.iban);
	copia(b->e.pie, "Inscrita en el Registro Mercantil de Valencia, tomo 1, folio 1, hoja V-1. Sus datos se tratan para facturar, según el RGPD.", sizeof b->e.pie);
	c = fa_cliente_nuevo(b);
	copia(c->nombre, "Begoña Fernández Muñoz", sizeof c->nombre);
	copia(c->nif, "12345678Z", sizeof c->nif);
	copia(c->direccion, "Avenida del Puerto, 3, 2.º 1.ª", sizeof c->direccion);
	copia(c->poblacion, "46023 València", sizeof c->poblacion);
	c = fa_cliente_nuevo(b);
	copia(c->nombre, "Librería La Eñe, S.L.", sizeof c->nombre);
	copia(c->nif, "B98765431", sizeof c->nif);
	copia(c->direccion, "Plaza de la Reina, 7", sizeof c->direccion);
	copia(c->poblacion, "03001 Alacant", sizeof c->poblacion);
	c = fa_cliente_nuevo(b);
	copia(c->nombre, "Comercio Peña", sizeof c->nombre);
	copia(c->nif, "X1234567L", sizeof c->nif);
	copia(c->direccion, "Calle Ancha, 40", sizeof c->direccion);
	copia(c->poblacion, "12001 Castelló", sizeof c->poblacion);
	c->recargo = 1;
	p = fa_producto_nuevo(b); copia(p->nombre, "Diseño de cartel", sizeof p->nombre); p->precio = 12000; p->iva = 2100;
	p = fa_producto_nuevo(b); copia(p->nombre, "Libro de texto", sizeof p->nombre); p->precio = 1850; p->iva = 400;
	p = fa_producto_nuevo(b); copia(p->nombre, "Comida de grupo", sizeof p->nombre); p->precio = 1200; p->iva = 1000;
	p = fa_producto_nuevo(b); copia(p->nombre, "Clase de formación reglada", sizeof p->nombre); p->precio = 3000; p->iva = 0;
	p = fa_producto_nuevo(b); copia(p->nombre, "Tornillería (kg)", sizeof p->nombre); p->precio = 199; p->iva = 2100;
	/* 2026-0001: 2 carteles con el 10 % de descuento y la retención del 15 % */
	/* ((auditoría 06/12/2026) cada una, en borrador y luego emitida) */
	i = fa_factura_nueva(b, 0, "2026-11-02", 1);
	b->f[i].irpf = 1500;
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Diseño de cartel para las fiestas de la Mare de Déu", sizeof l->desc); l->cant = 2000; l->precio = 12000; l->dto = 1000;
	fa_emite(b, i, "2026-11-02", &av);	/* (emitida ese día) */
	b->f[i].cobrada = 1;
	copia(b->f[i].cobro, "2026-11-10", sizeof b->f[i].cobro);
	/* 2026-0002: los cuatro tipos (21, 10, 4 y exento) */
	i = fa_factura_nueva(b, 0, "2026-11-15", 2);
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Diseño de cartel", sizeof l->desc); l->cant = 1000; l->precio = 12000; l->iva = 2100;
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Libro de texto", sizeof l->desc); l->cant = 3000; l->precio = 1850; l->iva = 400;
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Comida de grupo (7 personas)", sizeof l->desc); l->cant = 7000; l->precio = 1200; l->dto = 500; l->iva = 1000;
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Clase de formación reglada", sizeof l->desc); l->cant = 2000; l->precio = 3000; l->iva = 0;
	copia(l->exento, "Exenta por el art. 20.Uno.9.º de la Ley 37/1992 del IVA", sizeof l->exento);
	fa_emite(b, i, "2026-11-15", &av);
	/* 2026-0003: con recargo de equivalencia y redondeos */
	i = fa_factura_nueva(b, 0, "2026-11-20", 3);
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Tornillería (kg)", sizeof l->desc); l->cant = 3333; l->precio = 199; l->iva = 2100;
	l = fa_linea_nueva(&b->f[i]); copia(l->desc, "Libro de texto", sizeof l->desc); l->cant = 10000; l->precio = 1850; l->dto = 1250; l->iva = 400;
	fa_emite(b, i, "2026-11-20", &av);
}

/* (auditoría 06/12/2026) la factura de las órdenes: su número («2026-0001»)
 * o, un borrador, «Borrador N» (o «borrador-N»); -1 si no está */
static int busca_f(const fa_libro *b, const char *s)
{
	if ((s[0] == 'B' || s[0] == 'b') && empieza(s + 1, "orrador")) {
		const char *p = s + 8;

		while (*p == ' ' || *p == '-')
			p++;
		return *p >= '1' && *p <= '9' ? borrador_i(b, atoi(p)) : -1;
	}
	return s[0] ? fa_factura_num(b, s) : -1;
}

static int sin_ventana(const char *args, int *hecho)
{
	char op[40], a1[900], a2[900], a3[900], a4[900], a5[900];
	fa_libro b;
	const char *e = NULL;
	int i;

	*hecho = 0;
	if (!o64_arg(args, 0, op, sizeof op) || !empieza(op, "--") || iguales(op, "--oscuro") || iguales(op, "--claro"))
		return 0;
	*hecho = 1;
	/* ((auditoría 06/12/2026) o64_arg deja en d el último que ha leído
	 * cuando no hay tantos: el que falta, vacío) */
	if (!o64_arg(args, 1, a1, sizeof a1))
		a1[0] = 0;
	if (!o64_arg(args, 2, a2, sizeof a2))
		a2[0] = 0;
	if (!o64_arg(args, 3, a3, sizeof a3))
		a3[0] = 0;
	if (!o64_arg(args, 4, a4, sizeof a4))
		a4[0] = 0;
	if (!o64_arg(args, 5, a5, sizeof a5))
		a5[0] = 0;
	letras_inicia();
	ap_reloj_inicia();	/* (auditoría 06/12/2026) «hoy», sin ventana */
	if (iguales(op, "--nif")) {
		const char *por;

		if (fa_nif_valido(a1, &por)) {
			printf("nif %s: no vale: %s\n", a1, por);
			return 1;
		}
		printf("nif %s: vale\n", a1);
		return 0;
	}
	if (iguales(op, "--muestra")) {
		char *t;
		u32 n;

		muestra(&b);
		if (a2[0])
			copia(b.e.logo, a2, sizeof b.e.logo);
		n = fa_escribe(&b, &t);
		i = t && !o64_escribe(a1, t, n, &e) ? 0 : 1;
		free(t);
		fa_libro_suelta(&b);
		printf("muestra: %s\n", i ? "MAL" : a1);
		return i;
	}
	{
		/* (también el FACTURAS.DAT de Hispa-386: se lee en un libro de hoy) */
		char res[300];

		if (lee_libro(&b, a1, &e, &cli_gama, res, sizeof res)) {
			printf("facturas: no se puede abrir %s: %s\n", a1, e ? e : "?");
			return 2;
		}
		if (cli_gama)
			fprintf(stderr, "de Hispa-386: %s\n", res);
	}
	i = busca_f(&b, a2);
	if (iguales(op, "--totales") || iguales(op, "--pdf")) {
		if (i < 0) {
			printf("facturas: no hay la factura %s\n", a2);
			fa_libro_suelta(&b);
			return 2;
		}
	}
	if (iguales(op, "--totales")) {
		fa_totales tt;
		char x[48], y[48], z[16];
		int j;

		fa_totales_de(&b.f[i], &tt);
		for (j = 0; j < b.f[i].nl; j++) {
			fa_importe(fa_linea_importe(&b.f[i].l[j]), x, sizeof x, 0);
			printf("linea %d: %s\n", j + 1, x);
		}
		for (j = 0; j < tt.nt; j++) {
			fa_pct(tt.t[j].iva, z, sizeof z);
			fa_importe(tt.t[j].base, x, sizeof x, 0);
			fa_importe(tt.t[j].cuota, y, sizeof y, 0);
			printf("iva %s: base %s cuota %s", z, x, y);
			if (tt.t[j].rrec) {
				fa_pct(tt.t[j].rrec, z, sizeof z);
				fa_importe(tt.t[j].recargo, x, sizeof x, 0);
				printf(" recargo %s: %s", z, x);
			}
			printf("\n");
		}
#define TOT(n, v) fa_importe(v, x, sizeof x, 0), printf("%s: %s\n", n, x)
		TOT("base", tt.base);
		TOT("iva", tt.iva);
		TOT("recargo", tt.recargo);
		TOT("irpf", tt.irpf);
		TOT("total", tt.total);
#undef TOT
	} else if (iguales(op, "--pdf")) {
		bufer o = { 0 };

		if (fa_pdf(&b, i, &o) || o64_escribe(a3, o.d, o.n, &e)) {
			printf("pdf: MAL\n");
			i = -1;
		} else
			printf("pdf: %s (%u octetos)\n", a3, o.n);
		buf_suelta(&o);
		fa_libro_suelta(&b);
		return i < 0;
	} else if (iguales(op, "--csv")) {
		char *t;
		u32 n = fa_csv(&b, a3[0] ? atoi(a3) : 0, &t);

		i = t && !o64_escribe(a2, t, n, &e) ? 0 : 1;
		free(t);
		printf("csv: %s\n", i ? "MAL" : a2);
	} else if (iguales(op, "--comprueba")) {
		char d[4000];
		int m = fa_comprueba(&b, d, sizeof d);

		printf("comprueba: %s\n", m ? d : "bien");
		fa_libro_suelta(&b);
		return m ? 1 : 0;
	} else if (iguales(op, "--convierte")) {
		/* --convierte ENTRADA SALIDA.fac: el libro (también el FACTURAS.DAT
		 * de Hispa-386) a un .FAC nuevo; uno que ya esté no se pisa */
		char *t;
		u32 n = fa_escribe(&b, &t);

		if (so_existe(a2) == 1) {
			printf("convierte: no (ya hay un «%s»: no se pisa)\n", a2);
			free(t);
			fa_libro_suelta(&b);
			return 1;
		}
		i = t && a2[0] && !o64_escribe(a2, t, n, &e) ? 0 : 1;
		free(t);
		printf("convierte: %s (%d facturas, %d recibidas)\n", i ? "MAL" : a2, b.nf, b.nr);
		fa_libro_suelta(&b);
		return i;
	} else if (iguales(op, "--recibidas")) {
		/* --recibidas LIBRO SALIDA.csv: las facturas recibidas, en CSV */
		char *t;
		u32 n = fa_csv_recibidas(&b, 0, &t);

		i = t && a2[0] && !o64_escribe(a2, t, n, &e) ? 0 : 1;
		free(t);
		printf("recibidas: %s (%d)\n", i ? "MAL" : a2, b.nr);
	} else if (cli_gama && (iguales(op, "--nueva") || iguales(op, "--rectifica") || iguales(op, "--quita") || iguales(op, "--emite")
		   || iguales(op, "--linea") || iguales(op, "--operacion") || iguales(op, "--cobrada"))) {
		/* el archivo de Hispa-386 no se toca nunca */
		printf("%s: no (el archivo es de Facturas de Hispa-386 y no se toca: páselo antes a un libro nuevo con --convierte ENTRADA SALIDA.fac)\n", op + 2);
		fa_libro_suelta(&b);
		return 1;
	} else if (iguales(op, "--vuelca")) {
		char *t;

		fa_escribe(&b, &t);
		if (t)
			fputs(t, stdout);
		free(t);
	} else if (iguales(op, "--nueva") || iguales(op, "--rectifica") || iguales(op, "--quita") || iguales(op, "--emite")
		   || iguales(op, "--linea") || iguales(op, "--operacion") || iguales(op, "--cobrada")) {
		char iso[11], *t, nom[40], hoy[11];
		int r = -1, s;
		u32 n;
		const char *por;

		/* (auditoría 06/12/2026) las de una factura que ya está: si no está, se dice */
		if (!iguales(op, "--nueva") && i < 0) {
			printf("%s: no hay la factura %s\n", op + 2, a2);
			fa_libro_suelta(&b);
			return 1;
		}
		if (i >= 0)
			nombre_f(&b, i, nom, sizeof nom);
		if (iguales(op, "--nueva")) {
			/* (auditoría 06/12/2026) --nueva FAC SERIE OPERACION CLIENTE: en
			 * borrador («nueva: Borrador N»), con la fecha de hoy provisional;
			 * OPERACION, la fecha de la operación («-», la de la factura) */
			hoy_iso(hoy);
			for (s = 0; s < b.ns && !iguales(b.s[s].prefijo, a2); s++)
				;
			if (s == b.ns)
				printf("nueva: no (no hay la serie «%s»)\n", a2);
			else if (lee_operacion(a3, iso, &por))
				printf("nueva: no (%s)\n", por);
			else if ((r = fa_factura_nueva(&b, s, hoy, atoi(a4))) >= 0) {
				copia(b.f[r].operacion, iso, sizeof b.f[r].operacion);
				printf("nueva: %s\n", nombre_f(&b, r, nom, sizeof nom));
			}
		} else if (iguales(op, "--rectifica")) {
			/* (auditoría 06/12/2026) --rectifica FAC NUMERO MOTIVO (la fecha,
			 * la del día en que se emita) */
			hoy_iso(hoy);
			if (!b.f[i].emitida)
				printf("rectificativa: no (%s es un borrador: se cambia o se quita, no se rectifica)\n", nom);
			else
				r = fa_rectificativa(&b, i, hoy, a3);
			if (r >= 0)
				printf("rectificativa: %s de %s\n", nombre_f(&b, r, nom, sizeof nom), b.f[r].rectifica);
		} else if (iguales(op, "--emite")) {
			/* (auditoría 06/12/2026) --emite FAC BORRADOR: con la fecha de hoy
			 * (no se escribe) */
			if (a3[0]) {
				printf("emite: no (la fecha no se escribe: la factura lleva la de hoy)\n");
				fa_libro_suelta(&b);
				return 1;
			}
			hoy_iso(hoy);
			r = fa_emite(&b, i, hoy, &e);
			if (r)
				printf("emite: no (%s)\n", e);
			else
				printf("emite: %s es %s\n", nom, b.f[i].numero);
		} else if (iguales(op, "--linea")) {
			/* --linea FAC BORRADOR DESC CANT PRECIO (con el 21 %) */
			fa_linea l;

			memset(&l, 0, sizeof l);
			copia(l.desc, a3, sizeof l.desc);
			l.iva = 2100;
			if (!fa_editable(&b.f[i]))
				printf("linea: no (%s ya está emitida: no se puede cambiar; se corrige con una rectificativa)\n", nom);
			else if (fa_lee_cant(a4, &l.cant) || fa_lee_importe(a5, &l.precio))
				printf("linea: no (la cantidad «%s» o el precio «%s» no valen)\n", a4, a5);
			else {
				fa_linea *d = fa_linea_nueva(&b.f[i]);

				if (d) {
					*d = l;
					r = 0;
					printf("linea: %s, %d líneas\n", nom, b.f[i].nl);
				}
			}
		} else if (iguales(op, "--operacion")) {
			/* (auditoría 06/12/2026) --operacion FAC BORRADOR FECHA (o «-»):
			 * la fecha de la operación de un borrador; de una emitida, no */
			if (!fa_editable(&b.f[i]))
				printf("operacion: no (%s ya está emitida: no se puede cambiar; se corrige con una rectificativa)\n", nom);
			else if (lee_operacion(a3, iso, &por))
				printf("operacion: no (%s)\n", por);
			else {
				copia(b.f[i].operacion, iso, sizeof b.f[i].operacion);
				r = 0;
				printf("operacion: %s, %s\n", nom, iso[0] ? iso : "la de la factura");
			}
		} else if (iguales(op, "--cobrada")) {
			/* --cobrada FAC NUMERO FECHA (el cobro: lo único de una emitida que se cambia) */
			if (!b.f[i].emitida)
				printf("cobrada: no (%s es un borrador: emítalo antes)\n", nom);
			else if (fa_fecha_lee(a3, iso))
				printf("cobrada: no (la fecha «%s» no vale)\n", a3);
			else {
				b.f[i].cobrada = 1;
				copia(b.f[i].cobro, iso, sizeof b.f[i].cobro);
				r = 0;
				printf("cobrada: %s, el %s\n", nom, iso);
			}
		} else {
			/* (auditoría 06/12/2026) solo un borrador */
			r = fa_factura_quita(&b, i);
			if (r)
				printf("quita: no (%s ya está emitida: no se puede quitar; para anularla, una rectificativa)\n", nom);
			else
				printf("quita: %s\n", nom);
			r = r ? -1 : 0;
		}
		if (r < 0) {
			fa_libro_suelta(&b);
			return 1;
		}
		n = fa_escribe(&b, &t);
		if (t)
			o64_escribe(a1, t, n, &e);
		free(t);
	} else {
		printf("facturas: ¿%s? (--muestra --totales --pdf --csv --comprueba --nif --nueva --linea --operacion --emite --cobrada --rectifica --quita --vuelca)\n", op);
		fa_libro_suelta(&b);
		return 2;
	}
	fa_libro_suelta(&b);
	return 0;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	int n, hecho;
	char a[900];

	n = sin_ventana(args, &hecho);
	if (hecho)
		return n;
	ap_mira_args(args);
#ifdef OFI_CLASICA
	n = ap_rapidos(rapidos, NP(rapidos));
#else
	memset(rapidos + 4, 0, sizeof rapidos - 4 * sizeof rapidos[0]);
	n = ap_rapidos(rapidos, 4);
#endif
	if (!ap_inicia("facturas", "Facturas", 1180, 720))
		return 1;
	so_maximiza(A.v);
	o64_letras();
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = NP(pestanas);
	A.cinta.activa = P_FACTURAS;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.menu = "Abrir otro libro de facturas… (Ctrl+A)|Guardar como… (Ctrl+Mayús+G)|Libro nuevo (otra empresa)|Acerca de Facturas";
	pila.actual = -1;
	if (o64_arg(args, 0, a, sizeof a))
		copia(ruta, a, sizeof ruta);
	else {
		char d[800];

		ah_documentos(d, sizeof d);
		fmt(ruta, sizeof ruta, "%s%sFacturas.fac", d, strchr(d, '/') ? "/" : "\\");
	}
#ifdef OFI_PENTIUM
	/* (RETRO, 09/12/2026: cada gama abre lo de las anteriores) las facturas
	 * del Facturas de Hispa-386 las abre este programa (facturas_386.c). La
	 * primera vez (aún no hay libro), si están las de aquel en su sitio de
	 * siempre (\OFICINA\FACTURAS.DAT, al lado de su módulo), se abren: al
	 * guardar van al libro nuevo; el FACTURAS.DAT no se toca */
	if (so_existe(ruta) != 1 && !o64_arg(args, 0, a, sizeof a)) {
		char dat[40], libro[900];

		fmt(dat, sizeof dat, "%c:\\OFICINA\\FACTURAS.DAT", so_unidad_sistema());
		copia(libro, ruta, sizeof libro);
		if (so_existe(dat) == 1 && abre(dat) == 0) {
			copia(ruta, libro, sizeof ruta);
			ap_avisa("Abiertas las facturas de Facturas de Hispa-386 (%s): %s. Al guardar van a «%s»; el FACTURAS.DAT no se toca",
				 dat, resumen_viejo, sin_carpeta(ruta));
			de_386_al_empezar = 1;
		}
	}
#endif
	if (de_386_al_empezar)
		;	/* (ya está abierto el de Hispa-386) */
	else if (so_existe(ruta) == 1) {
		if (abre(ruta)) {
			/* (auditoría 06/12/2026) el que no se abre no se pisa al guardar:
			 * el libro vacío, con otro nombre al lado */
			char d[900];

			fa_libro_nuevo(&L, ano_de_hoy());
			copia(d, ruta, sizeof d);
			*(char *)sin_carpeta(d) = 0;
			fmt(ruta, sizeof ruta, "%sLibro nuevo.fac", d);
			foto_inicial();
		}
	} else {
		fa_libro_nuevo(&L, ano_de_hoy());
		foto_inicial();
		ap_avisa("Un libro de facturas nuevo: empiece por los datos de la empresa (" DONDE_EMPRESA ")");
	}
	rehaz_vista();
	if (sel_f < 0 && n_vis)
		sel_f = vis[0];
	titulo();
	dice("facturas: lista (%dx%d), %s: %d facturas, tema %s", A.l.an, A.l.al, sin_carpeta(ruta), L.nf, ui_t->nombre);
	o64_ofrece_recuperar("FAC", abre_copia);
	while (!A.sale) {
		u32 ms = o64_auto(version, guardada, "FAC", escribe_copia, ruta, 0, sin_carpeta(ruta));

		if (!ap_espera(&s, ms)) {
			if (A.sucio)
				pinta();
			continue;
		}
		if (ap_cuadro_suceso(&s))
			continue;
#ifdef OFI_CLASICA
		if (ap_menu_suceso(&s))
			continue;
#endif
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE: raton(&s); break;
		case SO_RUEDA: mueve(-s.pasos * 3); break;
		case SO_MENU: menu(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR:
			if (!saliendo)
				sigue_saliendo();
			break;
		}
	}
	dice("facturas: adiós");
	o64_pila_vacia(&pila);
	fa_libro_suelta(&L);
	ap_fin();
	return 0;
}
