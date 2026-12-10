/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/datos.c - Datos, la base de datos sencilla de
 * la Oficina 64 (datos.h; docs/64/HISPA-64.md, «La Oficina 64, tanda 3»):
 * la ventana y las órdenes sin ventana (para las pruebas y los guiones).
 *
 * La ventana: la cinta (Base, Tabla, Consulta, Informe, Ver), a la izquierda
 * las tablas y las consultas guardadas, y en medio la tabla elegida de una
 * de tres maneras: la hoja de datos (una rejilla que se escribe como una
 * hoja de cálculo; abajo, la fila «Nuevo»), el formulario (un registro a la
 * vez, con Anterior, Siguiente, Nuevo y Borrar) y la estructura (los campos
 * y sus tipos). Cada cambio queda en la base al momento (no hay «Guardar»);
 * Ctrl+Z y Ctrl+Y deshacen y rehacen sin límite lo de los registros.
 * Nada se distingue solo por el color: la celda elegida va con un marco
 * grueso; su fila y su columna, en negrita y con una raya; lo elegido de la
 * izquierda, en negrita y con una barra. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "o64.h"
#include "datos.h"

const char ofi_programa[] = "DATOS";

enum { V_HOJA, V_FORM, V_ESTRUCTURA };
static const char *const vista_nombre[] = { "hoja", "formulario", "estructura" };

/* las órdenes */
enum {
	O_NUEVA_BASE = 1, O_ABRIR, O_IMPORTAR, O_EXPORTAR, O_EJEMPLO,
	O_NUEVA_TABLA, O_NUEVO_REG, O_BORRAR_REG, O_ANADIR_CAMPO, O_RENOMBRAR_CAMPO, O_TIPO_CAMPO, O_QUITAR_CAMPO,
	O_RENOMBRAR_TABLA, O_BORRAR_TABLA,
	O_FILTRAR, O_QUITAR_FILTRO, O_ORDEN_ASC, O_ORDEN_DESC, O_BUSCAR, O_GUARDAR_CONSULTA, O_BORRAR_CONSULTA,
	O_INFORME, O_IMPRIMIR,
	O_HOJA, O_FORM, O_ESTRUCTURA,
	O_DESHACER, O_REHACER
};

static struct {
	char tablas[DM_MAX_TABLAS][DM_NOMBRE];
	int nt;
	char consultas[DM_MAX_TABLAS][DM_NOMBRE];
	int nq;
	dm_consulta q;		/* lo que se ve */
	dm_resultado r;
	int vista;
	int fila, col;		/* la celda elegida (fila == r.n: la fila «Nuevo») */
	int primera_fila, primera_col;
	int editando;
	char ed[512];
	int ed_cur;		/* en octetos */
	/* lo pintado (para el ratón) */
	int px, pw, py, ph;	/* el panel de la izquierda */
	int it_y[2 * DM_MAX_TABLAS + 2], it_h, n_it;	/* sus filas */
	int gx, gy, gw, gh;	/* la rejilla */
	int fila_al, cab_al, num_an;
	int cx[DM_MAX_CAMPOS + 1], cw[DM_MAX_CAMPOS];
	int ncol_vis, nfil_vis;
	ui_desp desp;
	int arrastra_desp, arr_de, arr_pos0;
	/* los botones dibujados (formulario, bienvenida, filtro) */
	struct {
		int id, x, y, an, al;
		const char *t;
		int estilo;
	} bt[12];
	int n_bt, bt_encima, bt_pulsado;
	/* el formulario: dónde está cada campo */
	int fy[DM_MAX_CAMPOS], fx, fw, fh;
	int estr_sel;
	char pdf_ultimo[1000];
} D;

static void refresca(void);
static void orden(int id);

/* ---- lo que se ve ---- */
static int es_numero(int tipo)
{
	return tipo == TC_NUMERO || tipo == TC_MONEDA;
}

static int panel_elegido(void)
{
	int i;

	if (D.q.nombre[0]) {
		for (i = 0; i < D.nq; i++)
			if (iguales(D.consultas[i], D.q.nombre))
				return D.nt + i;
	}
	for (i = 0; i < D.nt; i++)
		if (iguales(D.tablas[i], D.q.tabla))
			return i;
	return -1;
}

static void lista_objetos(void)
{
	D.nt = dm_tablas(D.tablas, DM_MAX_TABLAS);
	D.nq = dm_consultas(D.consultas, DM_MAX_TABLAS);
}

static void ajusta_cursor(void)
{
	int maxc = D.r.t.n > 0 ? D.r.t.n - 1 : 0;

	if (D.fila > D.r.n)
		D.fila = D.r.n;
	if (D.fila < 0)
		D.fila = 0;
	if (D.vista == V_FORM && D.fila >= D.r.n && D.r.n > 0)
		D.fila = D.r.n - 1;
	if (D.col > maxc)
		D.col = maxc;
	if (D.col < 0)
		D.col = 0;
	if (D.estr_sel >= D.r.t.n)
		D.estr_sel = D.r.t.n - 1;
	if (D.estr_sel < 0)
		D.estr_sel = 0;
}

static void refresca(void)
{
	if (!dm_abierta())
		return;
	lista_objetos();
	if (!D.q.tabla[0] && D.nt)
		copia(D.q.tabla, D.tablas[0], sizeof D.q.tabla);
	if (!D.q.tabla[0]) {
		dm_suelta(&D.r);
		return;
	}
	if (dm_ejecuta(&D.q, &D.r)) {
		ap_avisa("%s", dm_error());
		/* (sin los filtros, que son los que fallan) */
		if (D.q.nf || D.q.orden[0]) {
			char t[DM_NOMBRE];

			copia(t, D.q.tabla, sizeof t);
			memset(&D.q, 0, sizeof D.q);
			copia(D.q.tabla, t, sizeof D.q.tabla);
			dm_ejecuta(&D.q, &D.r);
		}
	}
	ajusta_cursor();
	A.sucio = 1;
}

static void elige_tabla(const char *t)
{
	memset(&D.q, 0, sizeof D.q);
	copia(D.q.tabla, t, sizeof D.q.tabla);
	D.fila = D.col = D.primera_fila = D.primera_col = 0;
	D.editando = 0;
	refresca();
	dice("datos: tabla «%s»: %d registros, %d campos", D.q.tabla, D.r.n, D.r.t.n);
}

static void elige_consulta(const char *n)
{
	dm_consulta q;

	if (dm_lee_consulta(n, &q)) {
		ap_avisa("%s", dm_error());
		return;
	}
	D.q = q;
	D.fila = D.col = D.primera_fila = D.primera_col = 0;
	D.editando = 0;
	refresca();
	{
		char d[600];

		dm_describe(&D.q, d, sizeof d);
		dice("datos: consulta «%s» (%s): %s: %d registros", n, D.q.tabla, d, D.r.n);
	}
}

/* ---- abrir ---- */
static void guarda_ultima(void)
{
	char t[1100];

	fmt(t, sizeof t, "ultima=%s\n", dm_ruta());
	ap_guarda("ajustes.txt", t, largo(t));
}

/* ---- una base de Datos de Hispa-386 o Hispa-486 (.BDD): se pasa a una de
 * hoy (.sqlite) a su lado, preguntando antes; el .BDD no se toca ---- */
static int abre_base(const char *ruta, int crear);
static char bdd_de[1000], bdd_a[1000];

static int es_bdd(const char *ruta)
{
	u32 n = 0;
	u8 *d = o64_lee(ruta, &n, 64u * 1024 * 1024);
	int r = d && dm_es_bdd(d, n);

	so_suelta(d);
	return r;
}

static void bdd_convierte(void)
{
	int nt = 0, nr = 0;
	const char *e = NULL;

	dm_suelta(&D.r);
	memset(&D.q, 0, sizeof D.q);
	if (dm_convierte_bdd(bdd_de, bdd_a, &nt, &nr, &e)) {
		dice("datos: no se convierte %s: %s", bdd_de, e ? e : "?");
		lista_objetos();
		ap_aviso_cuadro("No se ha podido convertir", e ? e : "?");
		return;
	}
	dm_cierra();
	if (abre_base(bdd_a, 0))
		return;
	ap_avisa("Convertida «%s» (de Datos de Hispa-386) a «%s»: %d tablas, %d registros; el original no se ha tocado", sin_carpeta(bdd_de), sin_carpeta(bdd_a), nt, nr);
	dice("datos: convertida %s a %s: %d tablas, %d registros", bdd_de, bdd_a, nt, nr);
}

static void al_convertir(int r)
{
	if (r == 0)
		bdd_convierte();
}

/* ya hay una convertida: abrirla, o convertir otra vez (con otro nombre) */
static void al_convertir_otra(int r)
{
	if (r == 0)
		abre_base(bdd_a, 0);
	else if (r == 1) {
		char base[1000];
		int k;

		o64_otra_ext(bdd_de, "", base, sizeof base);
		if (base[0])
			base[largo(base) - 1] = 0;	/* (sin el punto) */
		for (k = 2; k < 100; k++) {
			fmt(bdd_a, sizeof bdd_a, "%s-%d.sqlite", base, k);
			if (so_existe(bdd_a) != 1)
				break;
		}
		if (k < 100)
			bdd_convierte();
	}
}

static void pide_convertir(const char *ruta)
{
	static char t[900];

	copia(bdd_de, ruta, sizeof bdd_de);
	o64_otra_ext(ruta, "sqlite", bdd_a, sizeof bdd_a);
	if (so_existe(bdd_a) == 1) {
		fmt(t, sizeof t, "«%s» es una base de Datos de Hispa-386, y ya hay una convertida al formato nuevo a su lado: «%s».",
		    sin_carpeta(bdd_de), sin_carpeta(bdd_a));
		ap_pregunta("Base de Datos de Hispa-386", t, "&Abrir la convertida|Convertir &otra vez|Cancelar", al_convertir_otra);
		return;
	}
	fmt(t, sizeof t, "«%s» es una base de Datos de Hispa-386.\nSe pasa al formato nuevo en «%s», a su lado, con todas sus tablas y sus registros; el original no se toca.",
	    sin_carpeta(bdd_de), sin_carpeta(bdd_a));
	ap_pregunta("Guardar en el formato nuevo", t, "&Guardar en el formato nuevo|Cancelar", al_convertir);
}

static int abre_base(const char *ruta, int crear)
{
	const char *e = NULL;

	if (!crear && es_bdd(ruta)) {
		pide_convertir(ruta);
		return -1;
	}
	dm_suelta(&D.r);
	memset(&D.q, 0, sizeof D.q);
	if (dm_abre(ruta, crear, &e)) {
		ap_avisa("%s", e);
		dice("datos: no se abre %s: %s", ruta, e);
		lista_objetos();
		A.sucio = 1;
		return -1;
	}
	D.fila = D.col = D.primera_fila = D.primera_col = 0;
	D.editando = 0;
	D.vista = V_HOJA;
	lista_objetos();
	refresca();
	so_titulo(A.v, sin_carpeta(ruta));
	guarda_ultima();
	ap_avisa("%s «%s»: cada cambio se guarda solo", crear ? "Base nueva" : "Abierta", sin_carpeta(ruta));
	dice("datos: base %s (%d tablas, %d consultas)", ruta, D.nt, D.nq);
	return 0;
}

/* la base de ejemplo: los socios de una asociación */
static int crea_ejemplo(const char *ruta)
{
	static const char *const s[][6] = {
		{ "María", "Núñez Ibáñez", "Alicante", "12/01/2019", "30", "sí" },
		{ "José", "Martínez Peña", "Elche", "03/05/2020", "30", "sí" },
		{ "Ángeles", "López Muñoz", "Alicante", "21/09/2021", "45", "no" },
		{ "Juan", "García Sánchez", "Valencia", "02/02/2022", "30", "sí" },
		{ "Begoña", "Fernández Ruiz", "Elche", "17/03/2022", "45", "sí" },
		{ "Iñaki", "Etxeberria Goñi", "Bilbao", "08/07/2022", "30", "no" },
		{ "Carmen", "Pérez Gómez", "Alicante", "30/11/2022", "30", "sí" },
		{ "Raúl", "Jiménez Ortega", "Valencia", "14/02/2023", "45", "sí" },
		{ "Lucía", "Romero Álvarez", "Elche", "05/06/2023", "30", "no" },
		{ "Óscar", "Navarro Díaz", "Alicante", "19/10/2024", "45", "sí" },
		{ "Nuria", "Castaño Vidal", "Valencia", "01/03/2025", "30", "sí" },
		{ "Sofía", "Muñoz Herrero", "Alicante", "22/09/2025", "60", "sí" },
	};
	static const char *const campos[] = { "Nombre", "Apellidos", "Población", "Alta", "Cuota", "Al día" };
	static const int tipos[] = { TC_TEXTO, TC_TEXTO, TC_TEXTO, TC_FECHA, TC_MONEDA, TC_SINO };
	dm_tabla t;
	dm_consulta q;
	const char *e = NULL;
	int i, k;

	if (dm_abre(ruta, 1, &e))
		return -1;
	memset(&t, 0, sizeof t);
	copia(t.nombre, "Socios", sizeof t.nombre);
	for (i = 0; i < 6; i++) {
		copia(t.c[i].nombre, campos[i], DM_NOMBRE);
		t.c[i].tipo = tipos[i];
	}
	t.n = 6;
	if (dm_crea_tabla(&t))
		return -1;
	dm_grupo_empieza();
	for (k = 0; k < (int)(sizeof s / sizeof s[0]); k++) {
		i64 id = dm_nuevo_registro("Socios");

		for (i = 0; i < 6; i++)
			dm_pon_valor("Socios", id, campos[i], s[k][i], &e);
	}
	dm_grupo_acaba();
	memset(&q, 0, sizeof q);
	copia(q.nombre, "Socios de Alicante", sizeof q.nombre);
	copia(q.tabla, "Socios", sizeof q.tabla);
	dm_filtro_de_texto("Población=Alicante", &q.f[0]);
	q.nf = 1;
	copia(q.orden, "Apellidos", sizeof q.orden);
	dm_guarda_consulta(&q);
	dm_olvida_deshacer();
	return 0;
}

/* ---- los cuadros ---- */
static ui_control cc[48];
static ui_cuadro cq;
static int ncc;
static char ops_campos[DM_MAX_CAMPOS * (DM_NOMBRE + 1) + 40], ops_campos2[DM_MAX_CAMPOS * (DM_NOMBRE + 1) + 40];
static char ops_tipos[200], ops_cond[400];

static ui_control *ctl(int tipo, int id, int x, int y, int an, const char *r)
{
	ui_control *c = &cc[ncc++];

	memset(c, 0, sizeof *c);
	c->tipo = tipo;
	c->id = id;
	c->x = x;
	c->y = y;
	c->an = an;
	c->rotulo = r;
	return c;
}

static void cuadro_empieza(void)
{
	memset(&cq, 0, sizeof cq);
	ncc = 0;
}

static void cuadro_acaba(const char *titulo, int an, int al, void (*f)(int))
{
	cq.titulo = titulo;
	cq.an = an;
	cq.al = al;
	cq.c = cc;
	cq.n = ncc;
	ap_cuadro_abre(&cq, f);
}

/* los botones de abajo (Aceptar y Cancelar) en y; da lo alto del cuadro */
static int botones(const char *si, int an, int y)
{
	ui_control *c;
	int bw = ui_esc(130), g = ui_esc(16);

	c = ctl(UC_BOTON, 900, an - g - 2 * bw - ui_esc(10), y, bw, si);
	c->principal = 1;
	c = ctl(UC_BOTON, 901, an - g - bw, y, bw, "Cancelar");
	c->cancela = 1;
	return y + ui_alto_control() + ui_esc(14);
}

static void opciones_listas(void)
{
	int i;

	ops_tipos[0] = 0;
	for (i = 0; i < TC_N; i++) {
		if (i)
			anade(ops_tipos, "|", sizeof ops_tipos);
		anade(ops_tipos, dm_tipo_nombre[i], sizeof ops_tipos);
	}
	ops_cond[0] = 0;
	for (i = 0; i < CO_N; i++) {
		if (i)
			anade(ops_cond, "|", sizeof ops_cond);
		anade(ops_cond, dm_cond_nombre[i], sizeof ops_cond);
	}
	/* los campos de la tabla de ahora, con «(ninguno)» delante en ops_campos2 */
	ops_campos[0] = 0;
	copia(ops_campos2, "(ninguno)", sizeof ops_campos2);
	for (i = 0; i < D.r.t.n; i++) {
		if (i)
			anade(ops_campos, "|", sizeof ops_campos);
		anade(ops_campos, D.r.t.c[i].nombre, sizeof ops_campos);
		anade(ops_campos2, "|", sizeof ops_campos2);
		anade(ops_campos2, D.r.t.c[i].nombre, sizeof ops_campos2);
	}
}

static int campo_idx(const char *n)
{
	int i;

	for (i = 0; i < D.r.t.n; i++)
		if (iguales(D.r.t.c[i].nombre, n))
			return i;
	return -1;
}

/* un cuadro con un solo campo de texto (un nombre) */
static void (*un_campo_f)(const char *);
static void al_un_campo(int id)
{
	if (id == 900 && un_campo_f)
		un_campo_f(ui_control_id(&cq, 1)->valor);
}

static void pide_texto(const char *titulo, const char *rotulo, const char *valor, const char *nota, void (*f)(const char *))
{
	int an = ui_esc(520), g = ui_esc(16), y = ui_esc(14), H = ui_alto_control(), U = lz_ui_alto();
	ui_control *c;

	cuadro_empieza();
	ctl(UC_ROTULO, 0, g, y, an - 2 * g, rotulo);
	y += U + ui_esc(6);
	c = ctl(UC_CAMPO, 1, g, y, an - 2 * g, NULL);
	copia(c->valor, valor ? valor : "", sizeof c->valor);
	y += H + ui_esc(10);
	if (nota) {
		ctl(UC_ROTULO, 0, g, y, an - 2 * g, nota);
		y += U + ui_esc(10);
	}
	y = botones("&Aceptar", an, y + ui_esc(4));
	un_campo_f = f;
	cuadro_acaba(titulo, an, y, al_un_campo);
	cq.foco = 1;
	cc[1].cursor = (int)utf8_cuenta(cc[1].valor, largo(cc[1].valor));
	cc[1].ancla = 0;
}

/* -- nueva tabla: el nombre y hasta 8 campos -- */
#define NT_FILAS 8
static void al_nueva_tabla(int id)
{
	dm_tabla t;
	int i;

	if (id != 900)
		return;
	memset(&t, 0, sizeof t);
	copia(t.nombre, ui_control_id(&cq, 1)->valor, sizeof t.nombre);
	for (i = 0; i < NT_FILAS; i++) {
		const char *n = ui_control_id(&cq, 10 + i)->valor;

		while (*n == ' ')
			n++;
		if (!*n)
			continue;
		copia(t.c[t.n].nombre, n, DM_NOMBRE);
		t.c[t.n].tipo = ui_control_id(&cq, 30 + i)->elegida;
		t.n++;
	}
	if (dm_crea_tabla(&t)) {
		ap_aviso_cuadro("No se ha creado la tabla", dm_error());
		return;
	}
	lista_objetos();
	elige_tabla(t.nombre);
	ap_avisa("Tabla «%s» creada con %d campos: ya se pueden escribir los registros", t.nombre, t.n);
	dice("datos: tabla nueva «%s» (%d campos)", t.nombre, t.n);
}

static void cuadro_nueva_tabla(void)
{
	int an = ui_esc(560), g = ui_esc(16), y = ui_esc(14), H = ui_alto_control(), U = lz_ui_alto(), i, x2 = ui_esc(330);
	static const char *const ej[NT_FILAS] = { "Nombre", "Fecha", "Importe", "", "", "", "", "" };
	static const int ejt[NT_FILAS] = { TC_TEXTO, TC_FECHA, TC_MONEDA, 0, 0, 0, 0, 0 };
	ui_control *c;

	if (!dm_abierta()) {
		ap_avisa("Primero, una base: «Nueva base» o «Abrir»");
		return;
	}
	opciones_listas();
	cuadro_empieza();
	ctl(UC_ROTULO, 0, g, y + (H - U) / 2, ui_esc(150), "&Nombre de la tabla:");
	c = ctl(UC_CAMPO, 1, ui_esc(170), y, an - ui_esc(170) - g, NULL);
	copia(c->valor, "Tabla nueva", sizeof c->valor);
	y += H + ui_esc(14);
	ctl(UC_ROTULO, 0, g, y, x2 - g, "Los campos (los vacíos no cuentan):");
	ctl(UC_ROTULO, 0, x2, y, an - x2 - g, "Su tipo:");
	y += U + ui_esc(6);
	for (i = 0; i < NT_FILAS; i++) {
		c = ctl(UC_CAMPO, 10 + i, g, y, x2 - g - ui_esc(12), NULL);
		copia(c->valor, ej[i], sizeof c->valor);
		c = ctl(UC_DESPLEGABLE, 30 + i, x2, y, an - x2 - g, NULL);
		c->opciones = ops_tipos;
		c->elegida = ejt[i];
		y += H + ui_esc(6);
	}
	y += ui_esc(4);
	ctl(UC_ROTULO, 0, g, y, an - 2 * g, "Luego se pueden añadir, quitar y cambiar en «Estructura».");
	y += U + ui_esc(12);
	y = botones("&Crear", an, y);
	cuadro_acaba("Nueva tabla", an, y, al_nueva_tabla);
	cq.foco = 1;
	cc[1].ancla = 0;
	cc[1].cursor = (int)utf8_cuenta(cc[1].valor, largo(cc[1].valor));
}

/* -- añadir un campo -- */
static void al_anadir_campo(int id)
{
	const char *n;
	int t;

	if (id != 900)
		return;
	n = ui_control_id(&cq, 1)->valor;
	t = ui_control_id(&cq, 2)->elegida;
	if (dm_anade_campo(D.q.tabla, n, t)) {
		ap_aviso_cuadro("No se ha añadido el campo", dm_error());
		return;
	}
	refresca();
	D.estr_sel = D.r.t.n - 1;
	ap_avisa("Campo «%s» (%s) añadido a «%s»", n, dm_tipo_nombre[t], D.q.tabla);
	dice("datos: campo nuevo «%s» %s", n, dm_tipo_nombre[t]);
}

static void cuadro_anadir_campo(void)
{
	int an = ui_esc(480), g = ui_esc(16), y = ui_esc(14), H = ui_alto_control(), U = lz_ui_alto(), x0 = ui_esc(110);
	ui_control *c;

	if (!D.q.tabla[0]) {
		ap_avisa("Primero, una tabla");
		return;
	}
	opciones_listas();
	cuadro_empieza();
	ctl(UC_ROTULO, 0, g, y + (H - U) / 2, x0, "&Nombre:");
	c = ctl(UC_CAMPO, 1, x0, y, an - x0 - g, NULL);
	copia(c->valor, "", sizeof c->valor);
	y += H + ui_esc(10);
	ctl(UC_ROTULO, 0, g, y + (H - U) / 2, x0, "&Tipo:");
	c = ctl(UC_DESPLEGABLE, 2, x0, y, an - x0 - g, NULL);
	c->opciones = ops_tipos;
	y += H + ui_esc(18);
	y = botones("&Añadir", an, y);
	cuadro_acaba("Añadir un campo", an, y, al_anadir_campo);
	cq.foco = 1;
}

/* -- cambiar el tipo -- */
static void al_tipo_campo(int id)
{
	int t;
	const char *n;

	if (id != 900 || D.estr_sel >= D.r.t.n)
		return;
	t = ui_control_id(&cq, 2)->elegida;
	n = D.r.t.c[D.estr_sel].nombre;
	if (dm_cambia_tipo(D.q.tabla, n, t)) {
		ap_aviso_cuadro("No se ha cambiado el tipo", dm_error());
		return;
	}
	refresca();
	ap_avisa("«%s» es ahora de tipo %s", n, dm_tipo_nombre[t]);
	dice("datos: tipo de «%s»: %s", n, dm_tipo_nombre[t]);
}

static void cuadro_tipo_campo(void)
{
	int an = ui_esc(520), g = ui_esc(16), y = ui_esc(14), H = ui_alto_control(), U = lz_ui_alto();
	ui_control *c;
	static char t[200];

	if (D.estr_sel >= D.r.t.n)
		return;
	opciones_listas();
	cuadro_empieza();
	fmt(t, sizeof t, "El tipo del campo «%s»:", D.r.t.c[D.estr_sel].nombre);
	ctl(UC_ROTULO, 0, g, y, an - 2 * g, t);
	y += U + ui_esc(6);
	c = ctl(UC_DESPLEGABLE, 2, g, y, an - 2 * g, NULL);
	c->opciones = ops_tipos;
	c->elegida = D.r.t.c[D.estr_sel].tipo;
	y += H + ui_esc(10);
	ctl(UC_TEXTO, 0, g, y, an - 2 * g, "Lo que ya hay se convierte cuando se puede;\nlo que no, se queda como estaba. No se puede deshacer.");
	y += 2 * U + ui_esc(14);
	y = botones("&Cambiar", an, y);
	cuadro_acaba("Cambiar el tipo", an, y, al_tipo_campo);
}

/* -- los nombres -- */
static void renombra_campo(const char *a)
{
	const char *de;

	if (D.estr_sel >= D.r.t.n)
		return;
	de = D.r.t.c[D.estr_sel].nombre;
	if (dm_renombra_campo(D.q.tabla, de, a)) {
		ap_aviso_cuadro("No se ha cambiado el nombre", dm_error());
		return;
	}
	if (iguales(D.q.orden, de))
		copia(D.q.orden, a, sizeof D.q.orden);
	refresca();
	ap_avisa("El campo se llama ahora «%s»", a);
}

static void renombra_tabla(const char *a)
{
	char de[DM_NOMBRE];

	copia(de, D.q.tabla, sizeof de);
	if (dm_renombra_tabla(de, a)) {
		ap_aviso_cuadro("No se ha cambiado el nombre", dm_error());
		return;
	}
	copia(D.q.tabla, a, sizeof D.q.tabla);
	refresca();
	ap_avisa("La tabla se llama ahora «%s»", a);
	dice("datos: tabla «%s» → «%s»", de, a);
}

static void guarda_consulta(const char *n)
{
	dm_consulta q = D.q;

	copia(q.nombre, n, sizeof q.nombre);
	if (dm_guarda_consulta(&q)) {
		ap_aviso_cuadro("No se ha guardado la consulta", dm_error());
		return;
	}
	D.q = q;
	lista_objetos();
	ap_avisa("Consulta «%s» guardada: está a la izquierda, debajo de las tablas", n);
	dice("datos: consulta guardada «%s»", n);
	A.sucio = 1;
}

/* -- las preguntas de borrar -- */
static void al_quitar_campo(int r)
{
	char n[DM_NOMBRE];

	if (r != 0 || D.estr_sel >= D.r.t.n)
		return;
	copia(n, D.r.t.c[D.estr_sel].nombre, sizeof n);
	if (dm_quita_campo(D.q.tabla, n)) {
		ap_aviso_cuadro("No se ha quitado el campo", dm_error());
		return;
	}
	if (iguales(D.q.orden, n))
		D.q.orden[0] = 0;
	D.q.nf = 0;
	refresca();
	ap_avisa("Campo «%s» quitado", n);
	dice("datos: campo quitado «%s»", n);
}

static void al_borrar_tabla(int r)
{
	char n[DM_NOMBRE];

	if (r != 0)
		return;
	copia(n, D.q.tabla, sizeof n);
	if (dm_borra_tabla(n)) {
		ap_aviso_cuadro("No se ha borrado la tabla", dm_error());
		return;
	}
	memset(&D.q, 0, sizeof D.q);
	dm_suelta(&D.r);
	refresca();
	ap_avisa("Tabla «%s» borrada", n);
	dice("datos: tabla borrada «%s»", n);
}

static void al_borrar_registro(int r)
{
	if (r != 0 || D.fila >= D.r.n)
		return;
	if (dm_borra_registro(D.q.tabla, D.r.id[D.fila])) {
		ap_avisa("%s", dm_error());
		return;
	}
	refresca();
	ap_avisa("Registro borrado (Ctrl+Z lo vuelve a poner)");
	dice("datos: registro borrado: quedan %d", D.r.n);
}

/* -- el filtro y el orden -- */
#define FI_FILAS 3
static void al_filtro(int id)
{
	dm_consulta q;
	int i, oc;

	if (id != 900)
		return;
	memset(&q, 0, sizeof q);
	copia(q.tabla, D.q.tabla, sizeof q.tabla);
	for (i = 0; i < FI_FILAS; i++) {
		int c = ui_control_id(&cq, 10 + i)->elegida - 1;
		dm_filtro *f;

		if (c < 0 || c >= D.r.t.n)
			continue;
		f = &q.f[q.nf++];
		copia(f->campo, D.r.t.c[c].nombre, sizeof f->campo);
		f->cond = ui_control_id(&cq, 20 + i)->elegida;
		copia(f->valor, ui_control_id(&cq, 30 + i)->valor, sizeof f->valor);
		copia(f->valor2, ui_control_id(&cq, 40 + i)->valor, sizeof f->valor2);
	}
	oc = ui_control_id(&cq, 50)->elegida - 1;
	if (oc >= 0 && oc < D.r.t.n)
		copia(q.orden, D.r.t.c[oc].nombre, sizeof q.orden);
	q.desc = ui_control_id(&cq, 51)->marcado;
	D.q = q;
	D.fila = D.primera_fila = 0;
	refresca();
	{
		char d[600];

		dm_describe(&D.q, d, sizeof d);
		ap_avisa("%d registros: %s", D.r.n, d);
		dice("datos: filtro: %s: %d registros", d, D.r.n);
	}
}

static void cuadro_filtro(void)
{
	/* (la oficina 2 de Hispa-Pentium: a 800 × 600 el cuadro, de 900, no cabía
	 * en la ventana; se encoge con ella, y sus columnas a la par) */
	int an0 = ui_esc(900), an = an0 > A.l.an - ui_esc(16) && A.l.an > ui_esc(500) ? A.l.an - ui_esc(16) : an0;
	int g = ui_esc(16), y = ui_esc(14), H = ui_alto_control(), U = lz_ui_alto(), i;
	int x1 = g, w1 = ui_esc(200) * an / an0, x2 = x1 + w1 + ui_esc(8), w2 = ui_esc(190) * an / an0, x3 = x2 + w2 + ui_esc(8), w3 = ui_esc(190) * an / an0;
	int x4 = x3 + w3 + ui_esc(6), w4 = ui_esc(18), x5 = x4 + w4 + ui_esc(4), w5 = an - g - x5;
	ui_control *c;

	if (!D.q.tabla[0]) {
		ap_avisa("Primero, una tabla");
		return;
	}
	opciones_listas();
	cuadro_empieza();
	ctl(UC_ROTULO, 0, x1, y, w1, "Campo");
	ctl(UC_ROTULO, 0, x2, y, w2, "Condición");
	ctl(UC_ROTULO, 0, x3, y, w3, "Valor");
	ctl(UC_ROTULO, 0, x5, y, w5, "(y, con «está entre»)");
	y += U + ui_esc(6);
	for (i = 0; i < FI_FILAS; i++) {
		const dm_filtro *f = i < D.q.nf ? &D.q.f[i] : NULL;

		c = ctl(UC_DESPLEGABLE, 10 + i, x1, y, w1, NULL);
		c->opciones = ops_campos2;
		c->elegida = f ? campo_idx(f->campo) + 1 : (i == 0 ? D.col + 1 : 0);
		c = ctl(UC_DESPLEGABLE, 20 + i, x2, y, w2, NULL);
		c->opciones = ops_cond;
		c->elegida = f ? f->cond : CO_CONTIENE;
		c = ctl(UC_CAMPO, 30 + i, x3, y, w3, NULL);
		copia(c->valor, f ? f->valor : "", sizeof c->valor);
		ctl(UC_ROTULO, 0, x4, y + (H - U) / 2, w4, "y");
		c = ctl(UC_CAMPO, 40 + i, x5, y, w5, NULL);
		copia(c->valor, f ? f->valor2 : "", sizeof c->valor);
		y += H + ui_esc(8);
	}
	y += ui_esc(8);
	ctl(UC_ROTULO, 0, x1, y + (H - U) / 2, w1, "&Ordenar por:");
	c = ctl(UC_DESPLEGABLE, 50, x2, y, w2, NULL);
	c->opciones = ops_campos2;
	c->elegida = D.q.orden[0] ? campo_idx(D.q.orden) + 1 : 0;
	c = ctl(UC_CASILLA, 51, x3, y, w3 + w4 + w5, "De &mayor a menor");
	c->marcado = D.q.desc;
	y += H + ui_esc(10);
	ctl(UC_TEXTO, 0, g, y, an - 2 * g,
	    "Sin mirar mayúsculas ni tildes. Los números como siempre (1.234,5), las fechas como 4/12/2026, sí o no.\nCon «(ninguno)» en el campo, esa fila no cuenta. Luego, «Guardar la consulta» le pone nombre.");
	y += 2 * U + ui_esc(16);
	y = botones("&Filtrar", an, y);
	cuadro_acaba("Filtrar y ordenar", an, y, al_filtro);
	cq.foco = 2;	/* (en el valor de la primera fila) */
	for (i = 0; i < ncc; i++)
		if (cc[i].id == 30) {
			cq.foco = i;
			cc[i].cursor = (int)utf8_cuenta(cc[i].valor, largo(cc[i].valor));
			cc[i].ancla = 0;
		}
}

/* buscar: lo que contiene el campo elegido */
static void busca_col(const char *t)
{
	if (D.col >= D.r.t.n)
		return;
	if (!*t) {
		D.q.nf = 0;
		refresca();
		return;
	}
	D.q.nombre[0] = 0;
	D.q.nf = 1;
	memset(&D.q.f[0], 0, sizeof D.q.f[0]);
	copia(D.q.f[0].campo, D.r.t.c[D.col].nombre, sizeof D.q.f[0].campo);
	D.q.f[0].cond = CO_CONTIENE;
	copia(D.q.f[0].valor, t, sizeof D.q.f[0].valor);
	D.fila = D.primera_fila = 0;
	refresca();
	ap_avisa("%d registros con «%s» en %s (Quitar el filtro: todos)", D.r.n, t, D.q.f[0].campo);
	dice("datos: buscar «%s» en %s: %d", t, D.q.f[0].campo, D.r.n);
}

/* -- el informe -- */
static int inf_imprimir;
static dm_informe inf_ult;

static void informe_en(const char *ruta, int tipo)
{
	int pag = 0;
	const char *e = NULL;

	(void)tipo;
	if (dm_informe_pdf(&D.q, &inf_ult, ruta, &pag, &e)) {
		ap_aviso_cuadro("No se ha hecho el informe", e);
		return;
	}
	copia(D.pdf_ultimo, ruta, sizeof D.pdf_ultimo);
	ap_avisa("Hecho el informe: %s (%d página%s)", sin_carpeta(ruta), pag, pag == 1 ? "" : "s");
	dice("datos: informe %s (%d páginas)", ruta, pag);
	if (inf_imprimir)
		o64_imprime(ruta, inf_ult.titulo);
}

static void al_informe(int id)
{
	int g;
	char r[1100];
	static const char *const exts[] = { "PDF" };

	if (id != 900 && id != 902)
		return;
	memset(&inf_ult, 0, sizeof inf_ult);
	copia(inf_ult.titulo, ui_control_id(&cq, 1)->valor, sizeof inf_ult.titulo);
	g = ui_control_id(&cq, 2)->elegida - 1;
	if (g >= 0 && g < D.r.t.n)
		copia(inf_ult.agrupa, D.r.t.c[g].nombre, sizeof inf_ult.agrupa);
	inf_ult.totales = ui_control_id(&cq, 3)->marcado;
	inf_ult.apaisado = ui_control_id(&cq, 4)->marcado;
	inf_imprimir = id == 902;
	if (inf_imprimir) {
		/* (imprimir: el PDF, aparte, en la carpeta de la oficina) */
#ifdef OFI_PENTIUM
		fmt(r, sizeof r, "%s\\INFDATOS.PDF", hoy_carpeta());	/* (las rutas de Hispa-Pentium: «C:\DOCUMENT\OFICINA») */
#else
		fmt(r, sizeof r, "%s/informe-datos.pdf", hoy_carpeta());
#endif
		informe_en(r, 0);
		return;
	}
	/* al lado de la base, con el título */
	{
		char nombre[200];
		const char *b = sin_carpeta(dm_ruta());
		u32 k;

		copia(nombre, inf_ult.titulo[0] ? inf_ult.titulo : "Informe", sizeof nombre);
		for (k = 0; nombre[k]; k++)
			if (nombre[k] == '/' || nombre[k] == '\\' || nombre[k] == ':' || nombre[k] == '"')
				nombre[k] = ' ';
		copia(r, dm_ruta(), sizeof r);
		r[b - dm_ruta()] = 0;
		anade(r, nombre, sizeof r);
		anade(r, ".pdf", sizeof r);
	}
	o64_dialogo(1, "Guardar el informe en PDF", "Documentos PDF", exts, r, 0, informe_en);
}

static void cuadro_informe(int imprimir)
{
	int an = ui_esc(560), g = ui_esc(16), y = ui_esc(14), H = ui_alto_control(), U = lz_ui_alto(), x0 = ui_esc(150), n_num = 0, i;
	ui_control *c;
	static char nota[300];

	if (!D.q.tabla[0]) {
		ap_avisa("Primero, una tabla");
		return;
	}
	opciones_listas();
	cuadro_empieza();
	ctl(UC_ROTULO, 0, g, y + (H - U) / 2, x0, "&Título:");
	c = ctl(UC_CAMPO, 1, x0, y, an - x0 - g, NULL);
	copia(c->valor, D.q.nombre[0] ? D.q.nombre : D.q.tabla, sizeof c->valor);
	y += H + ui_esc(10);
	ctl(UC_ROTULO, 0, g, y + (H - U) / 2, x0, "&Agrupar por:");
	c = ctl(UC_DESPLEGABLE, 2, x0, y, an - x0 - g, NULL);
	c->opciones = ops_campos2;
	y += H + ui_esc(10);
	for (i = 0; i < D.r.t.n; i++)
		n_num += es_numero(D.r.t.c[i].tipo);
	c = ctl(UC_CASILLA, 3, x0, y, an - x0 - g, "&Sumar los números y las cantidades");
	c->marcado = n_num > 0;
	c->apagado = n_num == 0;
	y += H + ui_esc(4);
	c = ctl(UC_CASILLA, 4, x0, y, an - x0 - g, "&Apaisado (para muchas columnas)");
	c->marcado = D.r.t.n > 6;
	y += H + ui_esc(10);
	dm_describe(&D.q, nota, sizeof nota);
	{
		static char t[400];

		fmt(t, sizeof t, "Con lo que se ve ahora: %d registros (%s).", D.r.n, nota);
		ctl(UC_ROTULO, 0, g, y, an - 2 * g, t);
	}
	y += U + ui_esc(16);
	{
		int bw = ui_esc(130);

		c = ctl(UC_BOTON, imprimir ? 902 : 900, an - g - 2 * bw - ui_esc(10), y, bw, imprimir ? "&Imprimir" : "&Hacer el PDF");
		c->principal = 1;
		c = ctl(UC_BOTON, 901, an - g - bw, y, bw, "Cancelar");
		c->cancela = 1;
		y += H + ui_esc(14);
	}
	cuadro_acaba(imprimir ? "Imprimir un informe" : "Informe en PDF", an, y, al_informe);
	cq.foco = 1;
}

/* -- CSV -- */
static char csv_ruta[1000];

static void importa_como(const char *tabla)
{
	int filas = 0;
	const char *e = NULL;

	if (dm_importa_csv(csv_ruta, tabla, &filas, &e)) {
		ap_aviso_cuadro("No se ha importado", e);
		return;
	}
	lista_objetos();
	elige_tabla(tabla);
	ap_avisa("Importadas %d filas en la tabla nueva «%s» (los tipos, adivinados: véalos en «Estructura»)", filas, tabla);
	dice("datos: importadas %d filas de %s en «%s»", filas, csv_ruta, tabla);
}

static void importa_de(const char *ruta, int tipo)
{
	char n[DM_NOMBRE];
	const char *b = sin_carpeta(ruta), *p = strrchr(b, '.');
	u32 k = p ? (u32)(p - b) : largo(b);

	(void)tipo;
	copia(csv_ruta, ruta, sizeof csv_ruta);
	if (k >= sizeof n)
		k = sizeof n - 1;
	memcpy(n, b, k);
	n[k] = 0;
	pide_texto("Importar un CSV", "El nombre de la tabla nueva:", n, "Los nombres de los campos, los de la primera fila.", importa_como);
}

static void exporta_a(const char *ruta, int tipo)
{
	int filas = 0;
	const char *e = NULL;

	if (dm_exporta_csv(&D.q, ruta, tipo == 1 ? ',' : ';', &filas, &e)) {
		ap_aviso_cuadro("No se ha exportado", e);
		return;
	}
	ap_avisa("Exportados %d registros a %s", filas, sin_carpeta(ruta));
	dice("datos: exportados %d a %s (%c)", filas, ruta, tipo == 1 ? ',' : ';');
}

/* -- bases -- */
static void nueva_en(const char *ruta, int tipo)
{
	char r[1000];
	char e[8];

	(void)tipo;
	extension(ruta, e);
	if (!e[0])
		fmt(r, sizeof r, "%s.sqlite", ruta);
	else
		copia(r, ruta, sizeof r);
	abre_base(r, 1);
}

static void abre_de(const char *ruta, int tipo)
{
	(void)tipo;
	abre_base(ruta, 0);
}

static void ejemplo(void)
{
	char r[1000];

	ah_documentos(r, sizeof r);
	anade(r, "\\", sizeof r);
	anade(r, "Ejemplo de Datos.sqlite", sizeof r);
	if (so_existe(r) == 1) {
		abre_base(r, 0);
		return;
	}
	if (crea_ejemplo(r)) {
		ap_aviso_cuadro("No se ha hecho el ejemplo", dm_error());
		return;
	}
	dm_cierra();
	abre_base(r, 0);
}

/* ---- editar una celda ---- */
static void empieza_edicion(const char *con)
{
	if (D.col >= D.r.t.n || !D.q.tabla[0])
		return;
	copia(D.ed, con, sizeof D.ed);
	D.ed_cur = (int)largo(D.ed);
	D.editando = 1;
	A.sucio = 1;
}

/* lo escrito, a la base; 0 si va bien */
static int acaba_edicion(void)
{
	const char *e = NULL;
	i64 id;
	const char *campo;

	if (!D.editando)
		return 0;
	campo = D.r.t.c[D.col].nombre;
	if (D.fila >= D.r.n) {
		/* la fila «Nuevo»: el registro y su valor, en un paso de deshacer */
		dm_grupo_empieza();
		id = dm_nuevo_registro(D.q.tabla);
		if (id < 0 || dm_pon_valor(D.q.tabla, id, campo, D.ed, &e)) {
			char t[300];

			dm_grupo_acaba();
			copia(t, e ? e : dm_error(), sizeof t);
			if (id >= 0)
				dm_deshace(t + 200, 100);	/* (sin el registro a medias) */
			ap_avisa("«%s»: %s", campo, e ? e : dm_error());
			dice("datos: no vale «%s» en %s: %s", D.ed, campo, e ? e : dm_error());
			return -1;
		}
		dm_grupo_acaba();
		D.editando = 0;
		refresca();
		/* (el nuevo, elegido: puede no verse si hay filtro) */
		{
			int i;

			for (i = 0; i < D.r.n; i++)
				if (D.r.id[i] == id)
					D.fila = i;
		}
		dice("datos: registro nuevo (%s = «%s»): %d registros", campo, D.ed, D.r.n);
		return 0;
	}
	id = D.r.id[D.fila];
	if (dm_pon_valor(D.q.tabla, id, campo, D.ed, &e)) {
		ap_avisa("«%s»: %s", campo, e);
		dice("datos: no vale «%s» en %s: %s", D.ed, campo, e);
		return -1;
	}
	D.editando = 0;
	refresca();
	{
		int i;

		for (i = 0; i < D.r.n; i++)
			if (D.r.id[i] == id)
				D.fila = i;
	}
	dice("datos: celda %d,%d (%s) = «%s»", D.fila + 1, D.col + 1, campo, dm_celda(&D.r, D.fila, D.col));
	return 0;
}

static void conmuta_sino(void)
{
	const char *e = NULL;
	i64 id;

	if (D.col >= D.r.t.n || D.r.t.c[D.col].tipo != TC_SINO || D.fila >= D.r.n)
		return;
	id = D.r.id[D.fila];
	if (dm_pon_valor(D.q.tabla, id, D.r.t.c[D.col].nombre, iguales(dm_celda(&D.r, D.fila, D.col), "Sí") ? "no" : "sí", &e))
		ap_avisa("%s", e);
	refresca();
	dice("datos: celda %d,%d (%s) = «%s»", D.fila + 1, D.col + 1, D.r.t.c[D.col].nombre, dm_celda(&D.r, D.fila, D.col));
}

static void deshace(int rehacer)
{
	char q[120];

	if (D.editando) {
		D.editando = 0;
		A.sucio = 1;
		return;
	}
	if (rehacer ? dm_rehace(q, sizeof q) : dm_deshace(q, sizeof q)) {
		refresca();
		ap_avisa("%s %s", rehacer ? "Rehecho" : "Deshecho", q);
		dice("datos: %s %s: %d registros", rehacer ? "rehecho" : "deshecho", q, D.r.n);
	} else
		ap_avisa(rehacer ? "No hay nada que rehacer" : "No hay nada que deshacer (cambiar la estructura no se deshace)");
}

/* ---- la cinta ---- */
#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define S { .tipo = UB_SEPARA }
#ifdef OFI_CLASICA
#define DONDE_TABLA "Con el menú «Tabla»"
#define DONDE_TABLA_C "menú Tabla"
#define DONDE_BASE "menú Archivo"
/* (la cara clásica de Hispa-Pentium, ap_clasica.c: los menús desplegables
 * como los de Pluma 2, con sus atajos, y debajo una barra de herramientas) */
#define M(i, t, ro) { .id = (i), .tipo = (t), .rotulo = (ro) }
static ui_boton m_archivo[] = {
	M(O_NUEVA_BASE, UB_BOTON, "Base nueva..."), M(O_ABRIR, UB_BOTON, "Abrir una base... (Ctrl+A)"),
	M(O_EJEMPLO, UB_BOTON, "Una base de ejemplo"), S, M(O_IMPORTAR, UB_BOTON, "Importar un CSV..."),
	M(O_EXPORTAR, UB_BOTON, "Exportar a CSV... (Ctrl+Mayús+E)"), S, M(O_INFORME, UB_BOTON, "Informe en PDF... (Ctrl+P)"),
	M(O_IMPRIMIR, UB_BOTON, "Imprimir el informe..."), S, M(AP_SALIR, UB_BOTON, "Salir"),
};
static ui_boton m_edicion[] = {
	M(O_DESHACER, UB_BOTON, "Deshacer (Ctrl+Z)"), M(O_REHACER, UB_BOTON, "Rehacer (Ctrl+Y)"), S,
	M(O_BUSCAR, UB_BOTON, "Buscar en el campo... (Ctrl+B)"),
};
static ui_boton m_ver[] = {
	M(O_HOJA, UB_CONMUTA, "Hoja de datos (Ctrl+1)"), M(O_FORM, UB_CONMUTA, "Formulario (Ctrl+2)"),
	M(O_ESTRUCTURA, UB_CONMUTA, "Estructura (Ctrl+3)"),
};
static ui_boton m_registros[] = {
	M(O_NUEVO_REG, UB_BOTON, "Registro nuevo (Ctrl+U)"), M(O_BORRAR_REG, UB_BOTON, "Borrar el registro (Ctrl+Supr)"),
};
static ui_boton m_tabla[] = {
	M(O_NUEVA_TABLA, UB_BOTON, "Tabla nueva... (Ctrl+T)"), S, M(O_ANADIR_CAMPO, UB_BOTON, "Añadir un campo..."),
	M(O_RENOMBRAR_CAMPO, UB_BOTON, "Nombre del campo..."), M(O_TIPO_CAMPO, UB_BOTON, "Tipo del campo..."),
	M(O_QUITAR_CAMPO, UB_BOTON, "Quitar el campo"), S, M(O_RENOMBRAR_TABLA, UB_BOTON, "Nombre de la tabla..."),
	M(O_BORRAR_TABLA, UB_BOTON, "Borrar la tabla"),
};
static ui_boton m_consulta[] = {
	M(O_FILTRAR, UB_BOTON, "Filtrar y ordenar... (Ctrl+F)"), M(O_QUITAR_FILTRO, UB_BOTON, "Quitar el filtro"), S,
	M(O_ORDEN_ASC, UB_BOTON, "Ordenar de menor a mayor"), M(O_ORDEN_DESC, UB_BOTON, "Ordenar de mayor a menor"), S,
	M(O_GUARDAR_CONSULTA, UB_BOTON, "Guardar la consulta... (Ctrl+G)"), M(O_BORRAR_CONSULTA, UB_BOTON, "Borrar la consulta"),
};
static ui_boton m_ayuda[] = {
	M(AP_AYUDA, UB_BOTON, "Ayuda: las teclas (F1)"), S, M(AP_OPCION + 9, UB_BOTON, "Acerca de Datos"),
};
#undef M
/* la barra de herramientas */
static ui_boton rapidos[] = {
	B(O_NUEVA_BASE, UB_BOTON, IC_NUEVO, "Una base nueva, vacía (un archivo .sqlite)", NULL),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una base (.sqlite, .db) (Ctrl+A)", NULL), S,
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir el informe", NULL),
	B(O_INFORME, UB_BOTON, IC_PDF, "Un informe de lo que se ve, en PDF (Ctrl+P)", NULL), S,
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z)", NULL), B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL), S,
	B(O_NUEVA_TABLA, UB_BOTON, IC_TABLA, "Una tabla nueva, con sus campos (Ctrl+T)", NULL), S,
	B(O_FILTRAR, UB_BOTON, IC_FILTRO, "Filtrar y ordenar (Ctrl+F)", NULL), B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar en el campo elegido (Ctrl+B)", NULL),
	B(O_ORDEN_ASC, UB_BOTON, IC_ORDEN_ASC, "Ordenar por el campo elegido, de menor a mayor", NULL),
	B(O_ORDEN_DESC, UB_BOTON, IC_ORDEN_DESC, "Ordenar por el campo elegido, de mayor a menor", NULL), S,
	B(O_HOJA, UB_CONMUTA, IC_NADA, "La hoja de datos: todos los registros en una rejilla (Ctrl+1)", "Hoja de datos"),
	B(O_FORM, UB_CONMUTA, IC_NADA, "El formulario: un registro a la vez (Ctrl+2)", "Formulario"),
	B(O_ESTRUCTURA, UB_CONMUTA, IC_NADA, "La estructura: los campos y sus tipos (Ctrl+3)", "Estructura"),
};
#undef B
#undef S
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Archivo", m_archivo, NP(m_archivo) }, { "&Edición", m_edicion, NP(m_edicion) }, { "&Ver", m_ver, NP(m_ver) },
	{ "&Registros", m_registros, NP(m_registros) }, { "&Tabla", m_tabla, NP(m_tabla) }, { "&Consultas", m_consulta, NP(m_consulta) },
	{ "&?", m_ayuda, NP(m_ayuda) },
};
#else
#define DONDE_TABLA "Con los botones de la pestaña «Tabla»"
#define DONDE_TABLA_C "pestaña Tabla"
#define DONDE_BASE "pestaña Base"
static ui_boton c_base[] = {
	B(O_NUEVA_BASE, UB_BOTON, IC_NUEVO, "Una base nueva, vacía (un archivo .sqlite)", "Nueva base"),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una base (.sqlite, .db) (Ctrl+A)", "Abrir"),
	B(O_EJEMPLO, UB_BOTON, IC_NADA, "Una base de ejemplo con los socios de una asociación, para probar", "Ejemplo"),
	S,
	B(O_IMPORTAR, UB_BOTON, IC_NADA, "Una tabla nueva con lo de un CSV (de una hoja de cálculo)", "Importar CSV"),
	B(O_EXPORTAR, UB_BOTON, IC_NADA, "Lo que se ve, a un CSV (para la hoja de cálculo) (Ctrl+Mayús+E)", "Exportar CSV"),
	S,
	B(O_INFORME, UB_BOTON, IC_PDF, "Un informe de lo que se ve, en PDF (Ctrl+P)", "Informe"),
};
static ui_boton c_tabla[] = {
	B(O_NUEVA_TABLA, UB_BOTON, IC_TABLA, "Una tabla nueva, con sus campos (Ctrl+T)", "Nueva tabla"),
	S,
	B(O_NUEVO_REG, UB_BOTON, IC_NADA, "Un registro nuevo (Ctrl+U)", "Nuevo registro"),
	B(O_BORRAR_REG, UB_BOTON, IC_NADA, "Borrar el registro elegido (Ctrl+Supr)", "Borrar registro"),
	S,
	B(O_ANADIR_CAMPO, UB_BOTON, IC_NADA, "Añadir un campo a la tabla", "Añadir campo"),
	B(O_RENOMBRAR_CAMPO, UB_BOTON, IC_NADA, "Cambiar el nombre del campo elegido", "Nombre del campo"),
	B(O_TIPO_CAMPO, UB_BOTON, IC_NADA, "Cambiar el tipo del campo elegido", "Tipo"),
	B(O_QUITAR_CAMPO, UB_BOTON, IC_NADA, "Quitar el campo elegido (con lo que tiene)", "Quitar campo"),
	S,
	B(O_RENOMBRAR_TABLA, UB_BOTON, IC_NADA, "Cambiar el nombre de la tabla", "Nombre de la tabla"),
	B(O_BORRAR_TABLA, UB_BOTON, IC_NADA, "Borrar la tabla entera", "Borrar tabla"),
};
static ui_boton c_consulta[] = {
	B(O_FILTRAR, UB_BOTON, IC_FILTRO, "Filtrar y ordenar (Ctrl+F)", "Filtrar"),
	B(O_QUITAR_FILTRO, UB_BOTON, IC_NADA, "Todos los registros otra vez", "Quitar el filtro"),
	B(O_BUSCAR, UB_BOTON, IC_BUSCAR, "Buscar en el campo elegido (Ctrl+B)", "Buscar"),
	S,
	B(O_ORDEN_ASC, UB_BOTON, IC_ORDEN_ASC, "Ordenar por el campo elegido, de menor a mayor", "Orden ↑"),
	B(O_ORDEN_DESC, UB_BOTON, IC_ORDEN_DESC, "Ordenar por el campo elegido, de mayor a menor", "Orden ↓"),
	S,
	B(O_GUARDAR_CONSULTA, UB_BOTON, IC_GUARDAR, "Guardar este filtro y este orden con un nombre (Ctrl+G)", "Guardar la consulta"),
	B(O_BORRAR_CONSULTA, UB_BOTON, IC_NADA, "Borrar la consulta guardada (la tabla no se toca)", "Borrar la consulta"),
};
static ui_boton c_informe[] = {
	B(O_INFORME, UB_BOTON, IC_PDF, "Un informe de lo que se ve, en PDF, con grupos y totales (Ctrl+P)", "Informe en PDF"),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir el informe", "Imprimir"),
};
static ui_boton c_ver[] = {
	B(O_HOJA, UB_CONMUTA, IC_TABLA, "La hoja de datos: todos los registros en una rejilla (Ctrl+1)", "Hoja de datos"),
	B(O_FORM, UB_CONMUTA, IC_NADA, "El formulario: un registro a la vez (Ctrl+2)", "Formulario"),
	B(O_ESTRUCTURA, UB_CONMUTA, IC_NADA, "La estructura: los campos y sus tipos (Ctrl+3)", "Estructura"),
};
static ui_boton rapidos[12] = {
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z)", NULL),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	B(O_INFORME, UB_BOTON, IC_PDF, "Informe en PDF (Ctrl+P)", NULL),
};
#undef B
#undef S
#define NP(a) ((int)(sizeof a / sizeof a[0]))
static ui_pestana pestanas[] = {
	{ "&Base", c_base, NP(c_base) }, { "&Tabla", c_tabla, NP(c_tabla) }, { "&Consulta", c_consulta, NP(c_consulta) },
	{ "&Informe", c_informe, NP(c_informe) }, { "&Ver", c_ver, NP(c_ver) },
};

#endif
static void estado_cinta(void)
{
	int hay = dm_abierta(), t = hay && D.q.tabla[0], i, j;
	struct {
		int id, apagado;
	} e[] = {
		{ O_IMPORTAR, !hay }, { O_EXPORTAR, !t }, { O_INFORME, !t }, { O_IMPRIMIR, !t }, { O_NUEVA_TABLA, !hay },
		{ O_NUEVO_REG, !t }, { O_BORRAR_REG, !t || D.fila >= D.r.n }, { O_ANADIR_CAMPO, !t }, { O_RENOMBRAR_CAMPO, !t },
		{ O_TIPO_CAMPO, !t }, { O_QUITAR_CAMPO, !t || D.r.t.n < 2 }, { O_RENOMBRAR_TABLA, !t }, { O_BORRAR_TABLA, !t },
		{ O_FILTRAR, !t }, { O_QUITAR_FILTRO, !t || (!D.q.nf && !D.q.orden[0]) }, { O_BUSCAR, !t }, { O_ORDEN_ASC, !t },
		{ O_ORDEN_DESC, !t }, { O_GUARDAR_CONSULTA, !t }, { O_BORRAR_CONSULTA, !D.q.nombre[0] }, { O_HOJA, !t }, { O_FORM, !t },
		{ O_ESTRUCTURA, !t }, { O_DESHACER, !dm_puede_deshacer() && !D.editando }, { O_REHACER, !dm_puede_rehacer() },
	};

	for (i = 0; i < (int)(sizeof e / sizeof e[0]); i++)
		for (j = 0; j < A.cinta.n; j++) {
			int k;

			for (k = 0; k < A.cinta.p[j].n; k++)
				if (A.cinta.p[j].b[k].id == e[i].id)
					A.cinta.p[j].b[k].apagado = e[i].apagado;
			for (k = 0; k < A.cinta.n_rapidos; k++)
				if (A.cinta.rapidos[k].id == e[i].id)
					A.cinta.rapidos[k].apagado = e[i].apagado;
		}
	{
		ui_boton *b;

		if ((b = ui_cinta_boton(&A.cinta, O_HOJA)))
			b->activo = D.vista == V_HOJA;
		if ((b = ui_cinta_boton(&A.cinta, O_FORM)))
			b->activo = D.vista == V_FORM;
		if ((b = ui_cinta_boton(&A.cinta, O_ESTRUCTURA)))
			b->activo = D.vista == V_ESTRUCTURA;
	}
}

/* ---- pintar ---- */
static void boton(int id, int x, int y, int an, int al, const char *t, int estilo)
{
	if (D.n_bt >= (int)(sizeof D.bt / sizeof D.bt[0]))
		return;
	D.bt[D.n_bt].id = id;
	D.bt[D.n_bt].x = x;
	D.bt[D.n_bt].y = y;
	D.bt[D.n_bt].an = an;
	D.bt[D.n_bt].al = al;
	D.bt[D.n_bt].t = t;
	D.bt[D.n_bt].estilo = estilo;
	ap_boton(&A.l, x, y, an, al, t, estilo, D.bt_encima == id, D.bt_pulsado == id, 0, 0);
	D.n_bt++;
}

/* el texto recortado a lo ancho (con «…» si no cabe), a la izquierda o a la derecha */
static void texto_en(lienzo *l, int x, int y, int an, const char *t, u32 c, int negrita, int dcha)
{
	int w = negrita ? lz_ui_ancho_negrita(t) : lz_ui_ancho(t);

	if (w <= an) {
		int x0 = dcha ? x + an - w : x;

		if (negrita)
			lz_ui_negrita(l, x0, y, t, c);
		else
			lz_ui(l, x0, y, t, c);
		return;
	}
	{
		char b[600];
		u32 n = largo(t), k;

		if (n > 590)
			n = 590;
		memcpy(b, t, n);
		b[n] = 0;
		k = n;
		while (k > 0) {
			k--;
			while (k > 0 && ((u8)b[k] & 0xC0) == 0x80)
				k--;
			b[k] = 0;
			anade(b, "…", sizeof b);
			if ((negrita ? lz_ui_ancho_negrita(b) : lz_ui_ancho(b)) <= an)
				break;
		}
		if (negrita)
			lz_ui_negrita(l, x, y, b, c);
		else
			lz_ui(l, x, y, b, c);
	}
}

/* la casilla de un sí/no: un cuadrado con su marca (la forma, no el color) */
static void casilla(lienzo *l, int x, int y, int lado, int si, u32 c)
{
	lz_marco(l, x, y, lado, lado, c);
	lz_marco(l, x + 1, y + 1, lado - 2, lado - 2, c);
	if (si) {
		lz_linea(l, (x + lado / 5) * 16, (y + lado / 2) * 16, (x + lado * 2 / 5) * 16, (y + lado * 3 / 4) * 16, 40, c);
		lz_linea(l, (x + lado * 2 / 5) * 16, (y + lado * 3 / 4) * 16, (x + lado * 4 / 5) * 16, (y + lado / 4) * 16, 40, c);
	}
}

static void pinta_panel(int y0, int y1)
{
	lienzo *l = &A.l;
	int x = 0, w = ui_esc(230), y = y0 + ui_esc(10), sel = panel_elegido(), i, g = ui_esc(12);
	char t[120];

	D.px = x;
	D.pw = w;
	D.py = y0;
	D.ph = y1 - y0;
	D.it_h = lz_ui_alto() + ui_esc(10);
	D.n_it = 0;
	lz_rect(l, x, y0, w, y1 - y0, UI_FONDO);
	lz_raya_v(l, x + w - 1, y0, y1 - y0, UI_RAYA);
	if (!dm_abierta())
		return;
	lz_recorte(l, x, y0, w - 1, y1 - y0);
	lz_ui_negrita(l, g, y + lz_ui_base(), "Tablas", UI_TINTA_GRIS);
	y += lz_ui_alto() + ui_esc(6);
	for (i = 0; i < D.nt + D.nq; i++) {
		int es_t = i < D.nt;

		if (i == D.nt) {
			y += ui_esc(10);
			lz_ui_negrita(l, g, y + lz_ui_base(), "Consultas", UI_TINTA_GRIS);
			y += lz_ui_alto() + ui_esc(6);
		}
		D.it_y[i] = y;
		D.n_it = i + 1;
		if (i == sel) {
			lz_redondeado(l, ui_esc(6), y, w - ui_esc(12), D.it_h, ui_esc(6), UI_PULSADO);
			lz_rect(l, ui_esc(6), y + ui_esc(4), ui_esc(4), D.it_h - ui_esc(8), UI_ACENTO);
		}
		{
			int lado = lz_ui_alto();

			ui_icono(l, es_t ? IC_TABLA : IC_FILTRO, g + ui_esc(4), y + (D.it_h - lado) / 2, lado, 0);
			copia(t, es_t ? D.tablas[i] : D.consultas[i - D.nt], sizeof t);
			texto_en(l, g + ui_esc(10) + lado, y + (D.it_h - lz_ui_alto()) / 2 + lz_ui_base(), w - g - lado - ui_esc(20), t, UI_TINTA, i == sel, 0);
		}
		y += D.it_h;
	}
	if (D.nt + D.nq == 0)
		lz_ui(l, g, y + lz_ui_base(), "(ninguna todavía)", UI_TINTA_GRIS);
	if (D.nq == 0 && D.nt) {
		y += ui_esc(10);
		lz_ui_negrita(l, g, y + lz_ui_base(), "Consultas", UI_TINTA_GRIS);
		y += lz_ui_alto() + ui_esc(4);
		lz_ui(l, g, y + lz_ui_base(), "(con «Guardar la consulta»)", UI_TINTA_GRIS);
	}
	lz_sin_recorte(l);
}

/* la tinta de las notas que van sobre la mesa (el fondo de detrás de la
 * hoja): la gris; en la cara clásica la mesa es gris y la tinta gris encima
 * no se lee, así que allí va la de siempre */
static u32 gris_mesa(void)
{
#ifdef OFI_CLASICA
	return UI_TINTA;
#else
	return UI_TINTA_GRIS;
#endif
}

/* la bienvenida (sin base abierta) */
static void pinta_bienvenida(int x0, int y0, int an, int al)
{
	static const char uno[] = "Tablas, formularios, consultas e informes: la base de datos sencilla de la oficina.";
	lienzo *l = &A.l;
	int cx = x0 + an / 2, y = y0 + al / 4, bw = ui_esc(240), bh = ui_esc(44), g = ui_esc(14);
	u32 gris = gris_mesa();

	/* (la oficina 2 de Hispa-Pentium: en una ventana estrecha, 800 × 600, el
	 * texto va en dos renglones y los botones, uno debajo de otro) */
	if (3 * bw + 2 * g > an - 2 * g)
		y = y0 + (al / 6 > ui_esc(50) ? al / 6 : ui_esc(50));
	ap_texto_grande(l, cx - ap_ancho_grande("Datos", ui_esc(30), 1) / 2, y, "Datos", ui_esc(30), UI_TINTA, 1);
	y += ui_esc(30);
	if (lz_ui_ancho(uno) <= an - 2 * g)
		ap_centrado(l, cx, y, uno, gris, 0);
	else {
		ap_centrado(l, cx, y, "Tablas, formularios, consultas e informes:", gris, 0);
		y += ui_esc(4) + lz_ui_alto();
		ap_centrado(l, cx, y, "la base de datos sencilla de la oficina.", gris, 0);
	}
	y += ui_esc(14) + lz_ui_alto();
	ap_centrado(l, cx, y, "Cada cambio se guarda solo, en un archivo .sqlite.", gris, 0);
	y += ui_esc(30);
	if (3 * bw + 2 * g <= an - 2 * g) {
		boton(O_NUEVA_BASE, cx - bw - bw / 2 - g, y, bw, bh, "Nueva base", AB_PRINCIPAL);
		boton(O_ABRIR, cx - bw / 2, y, bw, bh, "Abrir una base", AB_FUERTE);
		boton(O_EJEMPLO, cx + bw / 2 + g, y, bw, bh, "Probar con un ejemplo", AB_FUERTE);
	} else {
		int bg = ui_esc(10);

		if (bw > an - 2 * g)
			bw = an - 2 * g;
		boton(O_NUEVA_BASE, cx - bw / 2, y, bw, bh, "Nueva base", AB_PRINCIPAL);
		boton(O_ABRIR, cx - bw / 2, y + bh + bg, bw, bh, "Abrir una base", AB_FUERTE);
		boton(O_EJEMPLO, cx - bw / 2, y + 2 * (bh + bg), bw, bh, "Probar con un ejemplo", AB_FUERTE);
	}
}

static void calcula_columnas(void)
{
	int i, k, minw = ui_esc(70), maxw = ui_esc(320), g = ui_esc(10);

	for (i = 0; i < D.r.t.n; i++) {
		int w = lz_ui_ancho_negrita(D.r.t.c[i].nombre) + ui_esc(26);
		int hasta = D.r.n < 300 ? D.r.n : 300;

		for (k = 0; k < hasta; k++) {
			int x = lz_ui_ancho(dm_celda(&D.r, k, i)) + 2 * g;

			if (D.r.t.c[i].tipo == TC_SINO)
				x += lz_ui_alto();
			if (x > w)
				w = x;
		}
		if (w < minw)
			w = minw;
		if (w > maxw)
			w = maxw;
		D.cw[i] = w;
	}
}

static void pinta_hoja(int x0, int y0, int an, int al)
{
	lienzo *l = &A.l;
	int fa = lz_ui_alto() + ui_esc(12), ca = lz_ui_alto() + ui_esc(16), g = ui_esc(8), na = lz_ui_ancho_negrita("Nuevo") + 2 * g + ui_esc(8);
	int i, k, x, y, nfil, filas = D.r.n + 1;
	u32 tc = ui_t->celda_tinta;

	D.fila_al = fa;
	D.cab_al = ca;
	D.num_an = na;
	D.gx = x0;
	D.gy = y0;
	D.gw = an - UI_DESP;
	D.gh = al;
	calcula_columnas();
	nfil = (al - ca) / fa;
	if (nfil < 1)
		nfil = 1;
	D.nfil_vis = nfil;
	/* que la elegida se vea */
	if (D.fila < D.primera_fila)
		D.primera_fila = D.fila;
	if (D.fila >= D.primera_fila + nfil)
		D.primera_fila = D.fila - nfil + 1;
	if (D.primera_fila > filas - nfil)
		D.primera_fila = filas - nfil;
	if (D.primera_fila < 0)
		D.primera_fila = 0;
	if (D.col < D.primera_col)
		D.primera_col = D.col;
	for (;;) {
		int w = na;

		for (i = D.primera_col; i <= D.col && i < D.r.t.n; i++)
			w += D.cw[i];
		if (w <= D.gw || D.primera_col >= D.col)
			break;
		D.primera_col++;
	}
	lz_rect(l, x0, y0, an, al, ui_t->celda);
	/* las columnas que se ven */
	x = x0 + na;
	D.ncol_vis = 0;
	for (i = D.primera_col; i < D.r.t.n && x < x0 + D.gw; i++) {
		D.cx[i] = x;
		x += D.cw[i];
		D.ncol_vis++;
	}
	D.cx[i] = x;
	lz_recorte(l, x0, y0, D.gw, al);
	/* la cabecera */
	lz_rect(l, x0, y0, D.gw, ca, ui_t->cabecera);
	lz_raya_h(l, x0, y0 + ca - 1, D.gw, ui_t->rejilla);
	for (i = D.primera_col; i < D.primera_col + D.ncol_vis; i++) {
		int el = i == D.col, w = D.cw[i];
		char t[DM_NOMBRE + 8];

		if (el) {
			lz_rect(l, D.cx[i], y0, w, ca, ui_t->cabecera_elegida);
			lz_rect(l, D.cx[i], y0 + ca - ui_esc(3), w, ui_esc(3), UI_ACENTO);
		}
		copia(t, D.r.t.c[i].nombre, sizeof t);
		if (iguales(D.q.orden, D.r.t.c[i].nombre))
			anade(t, D.q.desc ? " ↓" : " ↑", sizeof t);
		texto_en(l, D.cx[i] + g, y0 + (ca - lz_ui_alto()) / 2 + lz_ui_base(), w - 2 * g, t, ui_t->cabecera_tinta, 1, es_numero(D.r.t.c[i].tipo));
		lz_raya_v(l, D.cx[i] + w - 1, y0, ca, ui_t->rejilla);
	}
	/* las filas */
	for (k = 0; k < nfil && D.primera_fila + k < filas; k++) {
		int f = D.primera_fila + k, nuevo = f == D.r.n, el = f == D.fila;
		char t[32];

		y = y0 + ca + k * fa;
		/* el número de la fila */
		lz_rect(l, x0, y, na, fa, el ? ui_t->cabecera_elegida : ui_t->cabecera);
		if (el)
			lz_rect(l, x0 + na - ui_esc(3), y, ui_esc(3), fa, UI_ACENTO);
		if (nuevo)
			copia(t, "Nuevo", sizeof t);
		else
			fmt(t, sizeof t, "%d", f + 1);
		texto_en(l, x0 + g, y + (fa - lz_ui_alto()) / 2 + lz_ui_base(), na - 2 * g, t, nuevo ? UI_TINTA_GRIS : ui_t->cabecera_tinta, el, 1);
		lz_raya_h(l, x0, y + fa - 1, na, ui_t->rejilla);
		for (i = D.primera_col; i < D.primera_col + D.ncol_vis; i++) {
			int w = D.cw[i], tp = D.r.t.c[i].tipo, base = y + (fa - lz_ui_alto()) / 2 + lz_ui_base();
			const char *v = nuevo ? "" : dm_celda(&D.r, f, i);

			if (tp == TC_SINO && !nuevo && v[0]) {
				int lado = lz_ui_alto() - ui_esc(4);

				casilla(l, D.cx[i] + g, y + (fa - lado) / 2, lado, iguales(v, "Sí"), tc);
				lz_ui(l, D.cx[i] + g + lado + ui_esc(6), base, v, tc);
			} else if (*v)
				texto_en(l, D.cx[i] + g, base, w - 2 * g, v, tc, 0, es_numero(tp));
			lz_raya_v(l, D.cx[i] + w - 1, y, fa, ui_t->rejilla);
			lz_raya_h(l, D.cx[i], y + fa - 1, w, ui_t->rejilla);
		}
		if (nuevo && D.ncol_vis)
			lz_punteada_h(l, x0, y, D.cx[D.primera_col + D.ncol_vis] - x0, ui_t->rejilla);
	}
	/* la celda elegida: con un marco grueso; y escribiendo, con el campo y el cursor */
	if (D.fila >= D.primera_fila && D.fila < D.primera_fila + nfil && D.col >= D.primera_col && D.col < D.primera_col + D.ncol_vis) {
		int cx = D.cx[D.col], cy = y0 + ca + (D.fila - D.primera_fila) * fa, w = D.cw[D.col];

		if (D.editando) {
			int base = cy + (fa - lz_ui_alto()) / 2 + lz_ui_base(), we, xx;
			char b[512];

			lz_rect(l, cx, cy, w, fa, UI_BLANCO);
			we = lz_ui_ancho(D.ed);
			xx = cx + g;
			if (we > w - 2 * g)
				xx = cx + w - g - we;
			lz_recorte(l, cx + 2, cy, w - 4, fa);
			lz_ui(l, xx, base, D.ed, UI_TINTA);
			copia(b, D.ed, sizeof b);
			b[D.ed_cur] = 0;
			lz_rect(l, xx + lz_ui_ancho(b), cy + ui_esc(4), ui_esc(2), fa - ui_esc(8), UI_TINTA);
			lz_sin_recorte(l);
			lz_recorte(l, x0, y0, D.gw, al);
		}
		lz_marco_grueso(l, cx - 1, cy - 1, w + 1, fa + 1, ui_esc(3), UI_ACENTO);
	}
	lz_sin_recorte(l);
	/* la barra de desplazamiento */
	D.desp.x = x0 + an - UI_DESP;
	D.desp.y = y0;
	D.desp.an = UI_DESP;
	D.desp.al = al;
	D.desp.total = filas;
	D.desp.visto = nfil;
	D.desp.pos = D.primera_fila;
	lz_rect(l, D.desp.x, y0, UI_DESP, al, UI_FONDO);
	ui_desp_pinta(l, &D.desp, 0);
	if (D.r.t.n == 0)
		ap_centrado(l, x0 + an / 2, y0 + al / 2, "La tabla no tiene campos", UI_TINTA_GRIS, 0);
}

static void pinta_form(int x0, int y0, int an, int al)
{
	lienzo *l = &A.l;
	int g = ui_esc(20), y = y0 + ui_esc(14), bh = ui_esc(36), bw = ui_esc(130), lw = ui_esc(180), fh = lz_ui_alto() + ui_esc(14);
	int fw = an - 2 * g - lw - ui_esc(44) - ui_esc(100), i;
	char t[120];

	if (fw > ui_esc(620))
		fw = ui_esc(620);
	if (fw < ui_esc(120))
		fw = ui_esc(120);
	lz_rect(l, x0, y0, an, al, ui_t->mesa);
	if (D.r.n)
		fmt(t, sizeof t, "Registro %d de %d", D.fila + 1, D.r.n);
	else
		copia(t, "Sin registros: «Nuevo» para el primero", sizeof t);
	/* (en una ventana estrecha, 800 × 600: los botones, más cortos, para que
	 * quepa «Registro N de M») */
	{
		int cabe = (an - 2 * g - ui_esc(10) - lz_ui_ancho_negrita(t) - 4 * ui_esc(8)) / 4;

		if (cabe < bw)
			bw = cabe > ui_esc(84) ? cabe : ui_esc(84);
	}
	/* la barra de los registros */
	boton(O_FORM + 100, x0 + g, y, bw, bh, "◀ Anterior", AB_NORMAL);
	boton(O_FORM + 101, x0 + g + bw + ui_esc(8), y, bw, bh, "Siguiente ▶", AB_NORMAL);
	boton(O_NUEVO_REG, x0 + g + 2 * (bw + ui_esc(8)), y, bw, bh, "Nuevo", AB_NORMAL);
	boton(O_BORRAR_REG, x0 + g + 3 * (bw + ui_esc(8)), y, bw, bh, "Borrar", AB_NORMAL);
	lz_ui_negrita(l, x0 + g + 4 * (bw + ui_esc(8)) + ui_esc(10), y + (bh - lz_ui_alto()) / 2 + lz_ui_base(), t, UI_TINTA);
	y += bh + ui_esc(18);
	/* la tarjeta con los campos */
	{
		int ta = D.r.t.n * (fh + ui_esc(10)) + ui_esc(24), tw = lw + fw + ui_esc(44) + ui_esc(90);

		lz_rect_a(l, x0 + g + ui_esc(3), y + ui_esc(4), tw, ta, 0x000000, ui_t->oscuro ? 70 : 22);
		lz_redondeado(l, x0 + g, y, tw, ta, ui_esc(10), ui_t->campo);
		lz_marco_redondeado(l, x0 + g, y, tw, ta, ui_esc(10), UI_RAYA);
	}
	y += ui_esc(12);
	D.fx = x0 + g + ui_esc(16) + lw;
	D.fw = fw;
	D.fh = fh;
	for (i = 0; i < D.r.t.n; i++) {
		int el = i == D.col, base = y + (fh - lz_ui_alto()) / 2 + lz_ui_base();
		const char *v = D.r.n ? dm_celda(&D.r, D.fila, i) : "";
		int tp = D.r.t.c[i].tipo;

		D.fy[i] = y;
		texto_en(l, x0 + g + ui_esc(16), base, lw - ui_esc(10), D.r.t.c[i].nombre, UI_TINTA, el, 0);
		lz_rect(l, D.fx, y, fw, fh, UI_BLANCO);
		if (el)
			lz_marco_grueso(l, D.fx, y, fw, fh, ui_esc(3), UI_ACENTO);
		else
			lz_marco(l, D.fx, y, fw, fh, UI_RAYA_FUERTE);
		if (el && D.editando) {
			char b[512];

			lz_recorte(l, D.fx + 2, y, fw - 4, fh);
			lz_ui(l, D.fx + ui_esc(8), base, D.ed, UI_TINTA);
			copia(b, D.ed, sizeof b);
			b[D.ed_cur] = 0;
			lz_rect(l, D.fx + ui_esc(8) + lz_ui_ancho(b), y + ui_esc(4), ui_esc(2), fh - ui_esc(8), UI_TINTA);
			lz_sin_recorte(l);
		} else if (tp == TC_SINO && v[0]) {
			int lado = lz_ui_alto() - ui_esc(4);

			casilla(l, D.fx + ui_esc(8), y + (fh - lado) / 2, lado, iguales(v, "Sí"), UI_TINTA);
			lz_ui(l, D.fx + ui_esc(14) + lado, base, v, UI_TINTA);
		} else
			texto_en(l, D.fx + ui_esc(8), base, fw - ui_esc(16), v, UI_TINTA, 0, 0);
		/* el tipo, en pequeño, a la derecha (lo que se puede escribir) */
		texto_en(l, D.fx + fw + ui_esc(10), base, ui_esc(84), dm_tipo_nombre[tp], UI_TINTA_GRIS, 0, 0);
		y += fh + ui_esc(10);
	}
}

static void pinta_estructura(int x0, int y0, int an, int al)
{
	lienzo *l = &A.l;
	int g = ui_esc(20), y = y0 + ui_esc(14), fh = lz_ui_alto() + ui_esc(14), w1 = ui_esc(60), w2 = ui_esc(300), w3 = ui_esc(160), i;
	char t[200];

	lz_rect(l, x0, y0, an, al, ui_t->mesa);
	fmt(t, sizeof t, "Los campos de «%s» (%d registros)", D.q.tabla, dm_cuenta(D.q.tabla));
	lz_ui_negrita(l, x0 + g, y + lz_ui_base(), t, UI_TINTA);
	y += lz_ui_alto() + ui_esc(12);
	lz_rect(l, x0 + g, y, w1 + w2 + w3, fh, ui_t->cabecera);
	lz_ui_negrita(l, x0 + g + ui_esc(10), y + (fh - lz_ui_alto()) / 2 + lz_ui_base(), "N.º", ui_t->cabecera_tinta);
	lz_ui_negrita(l, x0 + g + w1 + ui_esc(10), y + (fh - lz_ui_alto()) / 2 + lz_ui_base(), "Nombre del campo", ui_t->cabecera_tinta);
	lz_ui_negrita(l, x0 + g + w1 + w2 + ui_esc(10), y + (fh - lz_ui_alto()) / 2 + lz_ui_base(), "Tipo", ui_t->cabecera_tinta);
	y += fh;
	D.fx = x0 + g;
	D.fw = w1 + w2 + w3;
	D.fh = fh;
	for (i = 0; i < D.r.t.n; i++) {
		int el = i == D.estr_sel, base = y + (fh - lz_ui_alto()) / 2 + lz_ui_base();

		D.fy[i] = y;
		lz_rect(l, x0 + g, y, w1 + w2 + w3, fh, el ? UI_PULSADO : ui_t->campo);
		lz_raya_h(l, x0 + g, y + fh - 1, w1 + w2 + w3, UI_RAYA);
		fmt(t, sizeof t, "%d", i + 1);
		lz_ui(l, x0 + g + ui_esc(10), base, t, UI_TINTA_GRIS);
		texto_en(l, x0 + g + w1 + ui_esc(10), base, w2 - ui_esc(20), D.r.t.c[i].nombre, UI_TINTA, el, 0);
		lz_ui(l, x0 + g + w1 + w2 + ui_esc(10), base, dm_tipo_nombre[D.r.t.c[i].tipo], UI_TINTA);
		if (el)
			lz_marco_grueso(l, x0 + g, y, w1 + w2 + w3, fh, ui_esc(3), UI_ACENTO);
		y += fh;
	}
	y += ui_esc(16);
	lz_ui(l, x0 + g, y + lz_ui_base(), DONDE_TABLA ": añadir, cambiar el nombre o el tipo, quitar.", gris_mesa());
	y += lz_ui_alto() + ui_esc(4);
	lz_ui(l, x0 + g, y + lz_ui_base(), "Texto, Número (1.234,5), Fecha (4/12/2026), Sí/No y Moneda (12,50 €).", gris_mesa());
}

static void pinta(void)
{
	lienzo *l = &A.l;
	int yc, ye, x0, an, y;
	char est[600], d[500];

	D.n_bt = 0;
	estado_cinta();
	yc = ap_cinta_pinta();
	ye = l->al - ap_estado_alto();
	pinta_panel(yc, ye);
	x0 = D.pw;
	an = l->an - x0;
	if (!dm_abierta()) {
		lz_rect(l, x0, yc, an, ye - yc, ui_t->mesa);
		pinta_bienvenida(x0, yc, an, ye - yc);
		ap_estado_pinta("Sin base abierta|Datos");
		ap_cuadro_pinta();
		ap_muestra();
		A.sucio = 0;
		return;
	}
	/* la línea de lo que se ve */
	{
		int h = lz_ui_alto() + ui_esc(16), g = ui_esc(14);
		char t[700];

		lz_rect(l, x0, yc, an, h, UI_FONDO2);
		lz_raya_h(l, x0, yc + h - 1, an, UI_RAYA);
		y = yc + (h - lz_ui_alto()) / 2 + lz_ui_base();
		if (D.q.tabla[0]) {
			dm_describe(&D.q, d, sizeof d);
			if (D.q.nombre[0])
				fmt(t, sizeof t, "Consulta «%s» de «%s»", D.q.nombre, D.q.tabla);
			else
				fmt(t, sizeof t, "Tabla «%s»", D.q.tabla);
			{
				int w = lz_ui_ancho_negrita(t);

				lz_ui_negrita(l, x0 + g, y, t, UI_TINTA);
				fmt(t, sizeof t, "· %d registro%s · %s", D.r.n, D.r.n == 1 ? "" : "s", d);
				texto_en(l, x0 + g + w + ui_esc(10), y, an - 2 * g - w - ui_esc(10), t, UI_TINTA_GRIS, 0, 0);
			}
		} else
			lz_ui(l, x0 + g, y, "La base no tiene tablas todavía: «Nueva tabla» (" DONDE_TABLA_C ") o «Importar CSV» (" DONDE_BASE ")", UI_TINTA);
		yc += h;
	}
	if (D.q.tabla[0]) {
		if (D.vista == V_HOJA)
			pinta_hoja(x0, yc, an, ye - yc);
		else if (D.vista == V_FORM)
			pinta_form(x0, yc, an, ye - yc);
		else
			pinta_estructura(x0, yc, an, ye - yc);
	} else
		lz_rect(l, x0, yc, an, ye - yc, ui_t->mesa);
	if (D.editando)
		fmt(est, sizeof est, "Escribiendo en «%s» (Intro: ya; Esc: dejarlo)|%s", D.r.t.c[D.col].nombre,
		    dm_sin_guardar() ? "¡No se ha podido guardar!" : "Guardado solo");
	else if (D.q.tabla[0] && D.col < D.r.t.n)
		fmt(est, sizeof est, "%s: %s · %s|%s", D.vista == V_ESTRUCTURA ? "Campo" : "Columna",
		    D.r.t.c[D.vista == V_ESTRUCTURA ? D.estr_sel : D.col].nombre, dm_tipo_nombre[D.r.t.c[D.vista == V_ESTRUCTURA ? D.estr_sel : D.col].tipo],
		    dm_sin_guardar() ? "¡No se ha podido guardar!" :
		    l->an < ui_esc(900) ? "Guardado solo" : "Guardado solo: cada cambio queda en la base");	/* (a 800 × 600 no cabía la columna) */
	else
		fmt(est, sizeof est, "%s|Guardado solo", sin_carpeta(dm_ruta()));
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
	{
		static int ult_vista = -1, ult_an, ult_al;

		if (ult_vista != D.vista || ult_an != l->an || ult_al != l->al) {
			ult_vista = D.vista;
			ult_an = l->an;
			ult_al = l->al;
			dice("datos: pinta %s %dx%d: rejilla en %d,%d fila %d cab %d num %d", vista_nombre[D.vista], l->an, l->al, D.gx, D.gy, D.fila_al, D.cab_al, D.num_an);
		}
	}
}

/* ---- las órdenes ---- */
static void pon_vista(int v)
{
	if (D.editando && acaba_edicion())
		return;
	D.vista = v;
	if (v == V_ESTRUCTURA)
		D.estr_sel = D.col;
	if (v != V_ESTRUCTURA && D.estr_sel < D.r.t.n)
		D.col = D.estr_sel;
	ajusta_cursor();
	dice("datos: vista %s", vista_nombre[v]);
	A.sucio = 1;
}

static void nuevo_registro(void)
{
	i64 id;
	int i;

	if (!D.q.tabla[0])
		return;
	if (D.editando && acaba_edicion())
		return;
	id = dm_nuevo_registro(D.q.tabla);
	if (id < 0) {
		ap_avisa("%s", dm_error());
		return;
	}
	refresca();
	for (i = 0; i < D.r.n; i++)
		if (D.r.id[i] == id)
			D.fila = i;
	D.col = 0;
	ap_avisa("Registro nuevo: escriba sus campos");
	dice("datos: registro nuevo: %d registros", D.r.n);
}

static void orden(int id)
{
	static const char *const tipos_csv[] = { "CSV", "CSV" };
	static const char *const tipos_base[] = { "SQLITE DB SQLITE3", "" };
	static const char *const tipos_abrir[] = { "SQLITE DB SQLITE3 BDD", "" };	/* (y las .BDD de Hispa-386) */
	static const char *const tipos_csv_abrir[] = { "CSV TXT TSV", "" };
	char r[1100];

	if (D.editando && id != O_DESHACER && acaba_edicion())
		return;
	switch (id) {
	case O_NUEVA_BASE:
		o64_dialogo(1, "Nueva base", "Bases de datos (SQLITE, DB)|Todos los archivos", tipos_base, "Base nueva.sqlite", 0, nueva_en);
		break;
	case O_ABRIR:
		o64_dialogo(0, "Abrir una base", "Bases de datos (SQLITE, DB, BDD)|Todos los archivos", tipos_abrir, dm_ruta(), 0, abre_de);
		break;
	case O_EJEMPLO: ejemplo(); break;
	case O_IMPORTAR:
		o64_dialogo(0, "Importar un CSV", "Hojas en CSV (CSV, TXT, TSV)|Todos los archivos", tipos_csv_abrir, "", 0, importa_de);
		break;
	case O_EXPORTAR:
		fmt(r, sizeof r, "%s.csv", D.q.nombre[0] ? D.q.nombre : D.q.tabla);
		o64_dialogo(1, "Exportar a CSV", "CSV con punto y coma (la hoja de cálculo en España)|CSV con comas (internacional)", tipos_csv, r, 0, exporta_a);
		break;
	case O_NUEVA_TABLA: cuadro_nueva_tabla(); break;
	case O_NUEVO_REG: nuevo_registro(); break;
	case O_BORRAR_REG:
		if (D.fila < D.r.n)
			ap_pregunta("Borrar el registro", "¿Borrar el registro elegido? (Se puede deshacer con Ctrl+Z.)", "&Borrar|Cancelar", al_borrar_registro);
		break;
	case O_ANADIR_CAMPO: cuadro_anadir_campo(); break;
	case O_RENOMBRAR_CAMPO:
		if (D.vista != V_ESTRUCTURA)
			D.estr_sel = D.col;
		if (D.estr_sel < D.r.t.n)
			pide_texto("Cambiar el nombre del campo", "El nombre nuevo:", D.r.t.c[D.estr_sel].nombre, NULL, renombra_campo);
		break;
	case O_TIPO_CAMPO:
		if (D.vista != V_ESTRUCTURA)
			D.estr_sel = D.col;
		cuadro_tipo_campo();
		break;
	case O_QUITAR_CAMPO:
		if (D.vista != V_ESTRUCTURA)
			D.estr_sel = D.col;
		if (D.estr_sel < D.r.t.n) {
			static char t[300];

			fmt(t, sizeof t, "¿Quitar el campo «%s» de «%s», con todo lo que tiene? No se puede deshacer.", D.r.t.c[D.estr_sel].nombre, D.q.tabla);
			ap_pregunta("Quitar un campo", t, "&Quitar|Cancelar", al_quitar_campo);
		}
		break;
	case O_RENOMBRAR_TABLA: pide_texto("Cambiar el nombre de la tabla", "El nombre nuevo:", D.q.tabla, NULL, renombra_tabla); break;
	case O_BORRAR_TABLA: {
		static char t[300];

		fmt(t, sizeof t, "¿Borrar la tabla «%s» entera (%d registros) y sus consultas? No se puede deshacer.", D.q.tabla, dm_cuenta(D.q.tabla));
		ap_pregunta("Borrar una tabla", t, "&Borrar|Cancelar", al_borrar_tabla);
		break;
	}
	case O_FILTRAR: cuadro_filtro(); break;
	case O_QUITAR_FILTRO:
		D.q.nf = 0;
		D.q.orden[0] = 0;
		D.q.nombre[0] = 0;
		refresca();
		ap_avisa("Todos los registros: %d", D.r.n);
		dice("datos: sin filtro: %d", D.r.n);
		break;
	case O_BUSCAR:
		if (D.col < D.r.t.n) {
			static char t[200];

			fmt(t, sizeof t, "Buscar en «%s» (sin mirar mayúsculas ni tildes):", D.r.t.c[D.col].nombre);
			pide_texto("Buscar", t, D.q.nf == 1 && D.q.f[0].cond == CO_CONTIENE ? D.q.f[0].valor : "", NULL, busca_col);
		}
		break;
	case O_ORDEN_ASC:
	case O_ORDEN_DESC:
		if (D.col < D.r.t.n) {
			copia(D.q.orden, D.r.t.c[D.col].nombre, sizeof D.q.orden);
			D.q.desc = id == O_ORDEN_DESC;
			refresca();
			ap_avisa("Ordenado por %s, de %s", D.q.orden, D.q.desc ? "mayor a menor" : "menor a mayor");
			dice("datos: orden %s %s: primero «%s»", D.q.orden, D.q.desc ? "desc" : "asc", dm_celda(&D.r, 0, D.col));
		}
		break;
	case O_GUARDAR_CONSULTA: pide_texto("Guardar la consulta", "El nombre de la consulta:", D.q.nombre[0] ? D.q.nombre : "", "Guarda el filtro y el orden de ahora (no los registros).", guarda_consulta); break;
	case O_BORRAR_CONSULTA:
		if (D.q.nombre[0]) {
			char n[DM_NOMBRE];

			copia(n, D.q.nombre, sizeof n);
			if (!dm_borra_consulta(n)) {
				D.q.nombre[0] = 0;
				lista_objetos();
				ap_avisa("Consulta «%s» borrada (la tabla sigue igual)", n);
			}
		}
		break;
	case O_INFORME: cuadro_informe(0); break;
	case O_IMPRIMIR: cuadro_informe(1); break;
	case O_HOJA: pon_vista(V_HOJA); break;
	case O_FORM: pon_vista(V_FORM); break;
	case O_ESTRUCTURA: pon_vista(V_ESTRUCTURA); break;
	case O_DESHACER: deshace(0); break;
	case O_REHACER: deshace(1); break;
	case O_FORM + 100:
		if (D.fila > 0)
			D.fila--;
		dice("datos: registro %d de %d", D.fila + 1, D.r.n);
		break;
	case O_FORM + 101:
		if (D.fila + 1 < D.r.n)
			D.fila++;
		dice("datos: registro %d de %d", D.fila + 1, D.r.n);
		break;
	}
	A.sucio = 1;
}

/* ---- el teclado ---- */
static void mueve(int df, int dc)
{
	if (D.editando && acaba_edicion())
		return;
	if (D.vista == V_ESTRUCTURA) {
		D.estr_sel += df;
		ajusta_cursor();
		A.sucio = 1;
		return;
	}
	if (D.vista == V_FORM) {
		/* en el formulario, arriba y abajo cambian de campo */
		D.col += df + dc;
	} else {
		D.fila += df;
		D.col += dc;
	}
	ajusta_cursor();
	A.sucio = 1;
}

static void tecla_edicion(u32 t, int mods)
{
	u32 n = largo(D.ed);

	switch (t) {
	case SO_ESC: D.editando = 0; break;
	case SO_INTRO:
		if (!acaba_edicion() && D.vista == V_HOJA && D.fila < D.r.n)
			mueve(1, 0);
		break;
	case SO_TAB:
		if (!acaba_edicion())
			mueve(0, (mods & SO_CON_MAYUS) ? -1 : 1);
		break;
	case SO_T_ARRIBA: mueve(-1, 0); break;
	case SO_T_ABAJO: mueve(1, 0); break;
	case SO_T_IZQUIERDA:
		while (D.ed_cur > 0 && ((u8)D.ed[--D.ed_cur] & 0xC0) == 0x80)
			;
		break;
	case SO_T_DERECHA:
		if (D.ed_cur < (int)n)
			while (++D.ed_cur < (int)n && ((u8)D.ed[D.ed_cur] & 0xC0) == 0x80)
				;
		break;
	case SO_T_INICIO: D.ed_cur = 0; break;
	case SO_T_FIN: D.ed_cur = (int)n; break;
	case SO_RETROCESO:
		if (D.ed_cur > 0) {
			int a = D.ed_cur;

			while (D.ed_cur > 0 && ((u8)D.ed[--D.ed_cur] & 0xC0) == 0x80)
				;
			memmove(D.ed + D.ed_cur, D.ed + a, n - a + 1);
		}
		break;
	case SO_T_SUPR:
		if (D.ed_cur < (int)n) {
			int b = D.ed_cur + 1;

			while (b < (int)n && ((u8)D.ed[b] & 0xC0) == 0x80)
				b++;
			memmove(D.ed + D.ed_cur, D.ed + b, n - b + 1);
		}
		break;
	default:
		if (t >= 0x20 && t < SO_T_BASE && !(mods & SO_CON_CONTROL)) {
			char b[8];
			int k = utf8_pon(t, b);

			if (n + k + 1 < sizeof D.ed) {
				memmove(D.ed + D.ed_cur + k, D.ed + D.ed_cur, n - D.ed_cur + 1);
				memcpy(D.ed + D.ed_cur, b, k);
				D.ed_cur += k;
			}
		}
	}
	A.sucio = 1;
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;

	if (ap_tecla_cinta(s))
		return;
	if (s->mods & SO_CON_CONTROL) {
		switch (t) {
		case 26: orden(O_DESHACER); return;		/* Ctrl+Z */
		case 25: orden(O_REHACER); return;		/* Ctrl+Y */
		case 1: orden(O_ABRIR); return;			/* Ctrl+A */
		case 21: orden(O_NUEVO_REG); return;		/* Ctrl+U (lo nuevo, como en Pluma) */
		case 20: orden(O_NUEVA_TABLA); return;		/* Ctrl+T */
		case 6: orden(O_FILTRAR); return;		/* Ctrl+F */
		case 2: orden(O_BUSCAR); return;		/* Ctrl+B */
		case 16: orden(O_INFORME); return;		/* Ctrl+P */
		case 7: orden(O_GUARDAR_CONSULTA); return;	/* Ctrl+G */
		case 5:						/* Ctrl+Mayús+E (Ctrl+E es «todo» en la oficina) */
			if (s->mods & SO_CON_MAYUS)
				orden(O_EXPORTAR);
			return;
		case '1': orden(O_HOJA); return;
		case '2': orden(O_FORM); return;
		case '3': orden(O_ESTRUCTURA); return;
		case SO_T_SUPR: orden(O_BORRAR_REG); return;
		case SO_T_INICIO: if (!D.editando) { D.fila = 0; D.col = 0; A.sucio = 1; } return;
		case SO_T_FIN: if (!D.editando) { D.fila = D.r.n; A.sucio = 1; } return;
		}
	}
#ifdef OFI_CLASICA
	/* (la Ayuda del menú «?» también sin base abierta) */
	if (t == SO_T_F1 && !dm_abierta()) {
		ap_aviso_cuadro("Las teclas de Datos", "Sin base abierta: en el menú Archivo, «Base nueva», «Abrir una base» (Ctrl+A) o «Una base de ejemplo».\n"
				"Con una base: las flechas y Tab, de celda en celda; Ctrl+U registro nuevo, Ctrl+T tabla nueva, Ctrl+F filtrar, Ctrl+B buscar, Ctrl+P informe en PDF.\n"
				"Alt y la letra subrayada, o F10: los menús.");
		return;
	}
#endif
	if (!dm_abierta())
		return;
	if (D.editando) {
		tecla_edicion(t, s->mods);
		return;
	}
	switch (t) {
	case SO_T_ARRIBA: mueve(-1, 0); return;
	case SO_T_ABAJO: mueve(1, 0); return;
	case SO_T_IZQUIERDA: mueve(0, -1); return;
	case SO_T_DERECHA: mueve(0, 1); return;
	case SO_TAB: mueve(0, (s->mods & SO_CON_MAYUS) ? -1 : 1); return;
	case SO_T_RE_PAG:
		if (D.vista == V_FORM)
			orden(O_FORM + 100);
		else
			mueve(-(D.nfil_vis > 1 ? D.nfil_vis - 1 : 1), 0);
		return;
	case SO_T_AV_PAG:
		if (D.vista == V_FORM)
			orden(O_FORM + 101);
		else
			mueve(D.nfil_vis > 1 ? D.nfil_vis - 1 : 1, 0);
		return;
	case SO_T_INICIO: D.col = 0; A.sucio = 1; return;
	case SO_T_FIN: D.col = D.r.t.n - 1; A.sucio = 1; return;
	case SO_T_F1:
		ap_aviso_cuadro("Las teclas de Datos",
				"Las flechas y Tab: de celda en celda. Escribir: cambia la celda (Intro, ya; Esc, dejarlo). F2: cambiar lo que hay. Espacio: sí o no.\n"
				"En la fila «Nuevo», lo escrito hace un registro nuevo. Ctrl+U registro nuevo, Ctrl+Supr borrarlo, Ctrl+Z y Ctrl+Y deshacer y rehacer.\n"
				"Ctrl+F filtrar y ordenar, Ctrl+B buscar en la columna, Ctrl+G guardar la consulta, Ctrl+P informe en PDF, Ctrl+Mayús+E exportar a CSV, Ctrl+T tabla nueva, Ctrl+A abrir.\n"
				"Ctrl+1 la hoja, Ctrl+2 el formulario (RePág y AvPág: el registro de antes y el siguiente), Ctrl+3 la estructura.\n"
				"Cada cambio se guarda solo en la base (.sqlite): no hay que guardar.");
		return;
	case SO_T_F2:
		if (D.vista != V_ESTRUCTURA && D.col < D.r.t.n) {
			char b[512];

			/* (revisión 10/12/2026) los números, su valor («1234», no «1.234») */
			b[0] = 0;
			if (D.fila < D.r.n)
				dm_celda_editable(&D.r, D.fila, D.col, b, sizeof b);
			/* (las cantidades, sin el «€»; el menos, el de siempre) */
			if (D.r.t.c[D.col].tipo == TC_MONEDA && largo(b) > 4 && iguales(b + largo(b) - 4, " €"))
				b[largo(b) - 4] = 0;
			if (empieza(b, "−")) {
				b[0] = '-';
				memmove(b + 1, b + 3, largo(b + 3) + 1);
			}
			empieza_edicion(b);
		} else if (D.vista == V_ESTRUCTURA)
			orden(O_RENOMBRAR_CAMPO);
		return;
	case SO_T_SUPR:
		if (D.vista != V_ESTRUCTURA && D.fila < D.r.n && D.col < D.r.t.n) {
			const char *e = NULL;

			if (dm_pon_valor(D.q.tabla, D.r.id[D.fila], D.r.t.c[D.col].nombre, "", &e))
				ap_avisa("%s", e);
			refresca();
		} else if (D.vista == V_ESTRUCTURA)
			orden(O_QUITAR_CAMPO);
		return;
	case ' ':
		if (D.vista != V_ESTRUCTURA && D.col < D.r.t.n && D.r.t.c[D.col].tipo == TC_SINO && D.fila < D.r.n) {
			conmuta_sino();
			return;
		}
		break;
	case SO_INTRO:
		if (D.vista == V_ESTRUCTURA)
			orden(O_RENOMBRAR_CAMPO);
		else
			mueve(D.vista == V_FORM ? 1 : 1, 0);
		return;
	}
	if (t >= 0x20 && t < SO_T_BASE && !(s->mods & SO_CON_CONTROL) && D.vista != V_ESTRUCTURA && D.q.tabla[0]) {
		char b[8];

		b[utf8_pon(t, b)] = 0;
		if (D.vista == V_FORM && D.r.n == 0)
			return;
		empieza_edicion(b);
	}
}

/* ---- el ratón ---- */
static int boton_en(int x, int y)
{
	int i;

	for (i = 0; i < D.n_bt; i++)
		if (ap_en(x, y, D.bt[i].x, D.bt[i].y, D.bt[i].an, D.bt[i].al))
			return D.bt[i].id;
	return -1;
}

static void raton(const so_suceso *s)
{
	int id, b;

	if (ap_raton_cinta(s, &id)) {
		if (id == AP_AYUDA) {
			so_suceso f = *s;

			f.clase = SO_TECLA;
			f.tecla = SO_T_F1;
			f.mods = 0;
			tecla(&f);
		} else if (id >= 0 && !ap_orden_comun(id) && id != AP_PESTANA)
			orden(id);
		return;
	}
	if (D.arrastra_desp) {
		if (s->clase == SO_MUEVE && (s->botones & SO_BOTON_IZQ)) {
			D.primera_fila = ui_desp_arrastra(&D.desp, D.arr_pos0, D.arr_de, s->y);
			if (D.fila < D.primera_fila)
				D.fila = D.primera_fila;
			if (D.fila >= D.primera_fila + D.nfil_vis)
				D.fila = D.primera_fila + D.nfil_vis - 1;
			A.sucio = 1;
		} else if (s->clase == SO_SUBE)
			D.arrastra_desp = 0;
		return;
	}
	b = boton_en(s->x, s->y);
	if (s->clase == SO_MUEVE) {
		if (b != D.bt_encima) {
			D.bt_encima = b;
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_SUBE) {
		if (D.bt_pulsado >= 0 && b == D.bt_pulsado)
			orden(b);
		D.bt_pulsado = -1;
		A.sucio = 1;
		return;
	}
	if (s->clase != SO_BAJA || !(s->botones & SO_BOTON_IZQ))
		return;
	if (b >= 0) {
		D.bt_pulsado = b;
		A.sucio = 1;
		return;
	}
	if (!dm_abierta())
		return;
	/* el panel */
	if (ap_en(s->x, s->y, D.px, D.py, D.pw, D.ph)) {
		int i;

		for (i = 0; i < D.n_it; i++)
			if (s->y >= D.it_y[i] && s->y < D.it_y[i] + D.it_h) {
				if (D.editando && acaba_edicion())
					return;
				if (i < D.nt)
					elige_tabla(D.tablas[i]);
				else
					elige_consulta(D.consultas[i - D.nt]);
				return;
			}
		return;
	}
	if (!D.q.tabla[0])
		return;
	if (D.vista == V_HOJA) {
		int c, f;

		if (ap_en(s->x, s->y, D.desp.x, D.desp.y, D.desp.an, D.desp.al)) {
			int d = ui_desp_en(&D.desp, s->x, s->y);

			if (d == 5) {
				D.arrastra_desp = 1;
				D.arr_de = s->y;
				D.arr_pos0 = D.primera_fila;
			} else if (d == 1 || d == 3)
				D.primera_fila -= d == 1 ? 1 : D.nfil_vis;
			else if (d == 2 || d == 4)
				D.primera_fila += d == 2 ? 1 : D.nfil_vis;
			if (D.primera_fila < 0)
				D.primera_fila = 0;
			if (D.fila < D.primera_fila)
				D.fila = D.primera_fila;
			if (D.fila >= D.primera_fila + D.nfil_vis)
				D.fila = D.primera_fila + D.nfil_vis - 1;
			ajusta_cursor();
			A.sucio = 1;
			return;
		}
		if (!ap_en(s->x, s->y, D.gx, D.gy, D.gw, D.gh))
			return;
		/* la columna */
		c = -1;
		for (id = D.primera_col; id < D.primera_col + D.ncol_vis; id++)
			if (s->x >= D.cx[id] && s->x < D.cx[id] + D.cw[id])
				c = id;
		if (s->y < D.gy + D.cab_al) {
			/* la cabecera: elegir la columna; con doble clic, ordenar por ella */
			if (c >= 0) {
				if (D.editando && acaba_edicion())
					return;
				D.col = c;
				if (s->veces >= 2)
					orden(iguales(D.q.orden, D.r.t.c[c].nombre) && !D.q.desc ? O_ORDEN_DESC : O_ORDEN_ASC);
				A.sucio = 1;
			}
			return;
		}
		f = D.primera_fila + (s->y - D.gy - D.cab_al) / D.fila_al;
		if (f > D.r.n)
			return;
		if (D.editando && (f != D.fila || c != D.col) && acaba_edicion())
			return;
		D.fila = f;
		if (c >= 0)
			D.col = c;
		ajusta_cursor();
		if (c >= 0 && s->veces >= 2 && !D.editando) {
			so_suceso f2 = *s;

			f2.clase = SO_TECLA;
			f2.tecla = SO_T_F2;
			f2.mods = 0;
			tecla(&f2);
		} else if (c >= 0 && D.r.t.c[c].tipo == TC_SINO && f < D.r.n && s->x < D.cx[c] + lz_ui_alto() + ui_esc(12))
			conmuta_sino();	/* (un clic en la casilla) */
		A.sucio = 1;
		return;
	}
	if (D.vista == V_FORM || D.vista == V_ESTRUCTURA) {
		int i;

		for (i = 0; i < D.r.t.n; i++)
			if (s->y >= D.fy[i] && s->y < D.fy[i] + D.fh && s->x >= (D.vista == V_FORM ? D.fx : D.fx) && s->x < D.fx + D.fw) {
				if (D.vista == V_ESTRUCTURA) {
					D.estr_sel = i;
					if (s->veces >= 2)
						orden(O_RENOMBRAR_CAMPO);
				} else {
					if (D.editando && i != D.col && acaba_edicion())
						return;
					D.col = i;
					if (D.r.t.c[i].tipo == TC_SINO && D.r.n)
						conmuta_sino();
					else if (s->veces >= 2) {
						so_suceso f2 = *s;

						f2.clase = SO_TECLA;
						f2.tecla = SO_T_F2;
						f2.mods = 0;
						tecla(&f2);
					}
				}
				A.sucio = 1;
				return;
			}
	}
}

/* ---- sin ventana: las órdenes para las pruebas y los guiones ---- */
static int abre_o_dice(const char *r)
{
	const char *e = NULL;

	if (dm_abre(r, 0, &e)) {
		fprintf(stderr, "datos: %s\n", e);
		return -1;
	}
	return 0;
}

/* «nombre» es una consulta guardada o una tabla */
static int consulta_de(const char *n, dm_consulta *q)
{
	if (!dm_lee_consulta(n, q))
		return 0;
	memset(q, 0, sizeof *q);
	copia(q->tabla, n, sizeof q->tabla);
	return 0;
}

/* los filtros y el orden de los argumentos desde «i» («Campo~valor», «--orden Campo» o «--orden Campo-») */
static int filtros_args(const char *args, int i, dm_consulta *q, char *extra[], int nextra)
{
	char a[300];

	for (; o64_arg(args, i, a, sizeof a); i++) {
		int k, es = 0;

		for (k = 0; k < nextra; k++)
			if (iguales(a, extra[k]))
				es = 1;
		if (es) {
			i++;
			continue;
		}
		if (iguales(a, "--orden")) {
			if (!o64_arg(args, ++i, a, sizeof a))
				return -1;
			if (largo(a) > 1 && a[largo(a) - 1] == '-') {
				a[largo(a) - 1] = 0;
				q->desc = 1;
			}
			copia(q->orden, a, sizeof q->orden);
		} else if (iguales(a, "--totales") || iguales(a, "--apaisado")) {
			continue;
		} else if (q->nf < DM_MAX_FILTROS && dm_filtro_de_texto(a, &q->f[q->nf]))
			q->nf++;
		else {
			fprintf(stderr, "datos: no se entiende «%s»\n", a);
			return -1;
		}
	}
	return 0;
}

static int sin_ventana(const char *args)
{
	char o[100], a1[1000], a2[1000], a3[1000], a4[1000];
	dm_consulta q;
	const char *e = NULL;

	o64_arg(args, 0, o, sizeof o);
	memset(&q, 0, sizeof q);
	letras_inicia();
	if (iguales(o, "--ejemplo") && o64_arg(args, 1, a1, sizeof a1)) {
		if (crea_ejemplo(a1)) {
			fprintf(stderr, "datos: %s\n", dm_error());
			return 1;
		}
		printf("ejemplo: %s (Socios: %d registros)\n", a1, dm_cuenta("Socios"));
		return 0;
	}
	if (iguales(o, "--bdd-a-base") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2)) {
		/* una base de Datos de Hispa-386 (.BDD, con su .BDJ) a una de hoy */
		int nt = 0, nr = 0;

		if (dm_convierte_bdd(a1, a2, &nt, &nr, &e)) {
			fprintf(stderr, "datos: %s\n", e);
			return 1;
		}
		printf("convertida: %s (%d tablas, %d registros)\n", a2, nt, nr);
		dm_cierra();
		return 0;
	}
	if (iguales(o, "--csv-a-base") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3)) {
		int filas = 0, i;
		dm_tabla t;

		if (dm_abre(a2, so_existe(a2) != 1, &e)) {
			fprintf(stderr, "datos: %s\n", e);
			return 1;
		}
		if (dm_importa_csv(a1, a3, &filas, &e)) {
			fprintf(stderr, "datos: %s\n", e);
			return 1;
		}
		dm_lee_tabla(a3, &t);
		printf("importadas %d filas en «%s»:", filas, a3);
		for (i = 0; i < t.n; i++)
			printf(" %s (%s)%s", t.c[i].nombre, dm_tipo_nombre[t.c[i].tipo], i + 1 < t.n ? "," : "\n");
		return 0;
	}
	if (iguales(o, "--tablas") && o64_arg(args, 1, a1, sizeof a1)) {
		char n[DM_MAX_TABLAS][DM_NOMBRE];
		int k, i, nt;

		if (abre_o_dice(a1))
			return 1;
		nt = dm_tablas(n, DM_MAX_TABLAS);
		for (k = 0; k < nt; k++) {
			dm_tabla t;

			dm_lee_tabla(n[k], &t);
			printf("%s (%d):", n[k], dm_cuenta(n[k]));
			for (i = 0; i < t.n; i++)
				printf(" %s=%s", t.c[i].nombre, dm_tipo_nombre[t.c[i].tipo]);
			printf("\n");
		}
		nt = dm_consultas(n, DM_MAX_TABLAS);
		for (k = 0; k < nt; k++) {
			char d[600];

			dm_lee_consulta(n[k], &q);
			dm_describe(&q, d, sizeof d);
			printf("consulta %s (%s): %s\n", n[k], q.tabla, d);
		}
		return 0;
	}
	if (iguales(o, "--consulta") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2)) {
		dm_resultado r = { 0 };
		int i, k;

		if (abre_o_dice(a1))
			return 1;
		consulta_de(a2, &q);
		if (filtros_args(args, 3, &q, NULL, 0))
			return 2;
		if (dm_ejecuta(&q, &r)) {
			fprintf(stderr, "datos: %s\n", dm_error());
			return 1;
		}
		for (i = 0; i < r.t.n; i++)
			printf("%s%s", r.t.c[i].nombre, i + 1 < r.t.n ? "\t" : "\n");
		for (k = 0; k < r.n; k++)
			for (i = 0; i < r.t.n; i++)
				printf("%s%s", dm_celda(&r, k, i), i + 1 < r.t.n ? "\t" : "\n");
		printf("(%d)\n", r.n);
		dm_suelta(&r);
		return 0;
	}
	if (iguales(o, "--guarda-consulta") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3)) {
		char d[600];

		if (abre_o_dice(a1))
			return 1;
		copia(q.nombre, a2, sizeof q.nombre);
		copia(q.tabla, a3, sizeof q.tabla);
		if (filtros_args(args, 4, &q, NULL, 0) || dm_guarda_consulta(&q)) {
			fprintf(stderr, "datos: %s\n", dm_error());
			return 1;
		}
		dm_describe(&q, d, sizeof d);
		printf("consulta %s: %s\n", a2, d);
		return 0;
	}
	if (iguales(o, "--exporta") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3)) {
		int filas = 0;
		char sep = ';';

		if (o64_arg(args, 4, a4, sizeof a4) && a4[0] == ',')
			sep = ',';
		if (abre_o_dice(a1))
			return 1;
		consulta_de(a2, &q);
		if (dm_exporta_csv(&q, a3, sep, &filas, &e)) {
			fprintf(stderr, "datos: %s\n", e);
			return 1;
		}
		printf("exportados %d registros a %s\n", filas, a3);
		return 0;
	}
	if (iguales(o, "--informe") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3)) {
		dm_informe inf;
		int i, pag = 0;
		char *extra[] = { "--agrupa", "--titulo" };

		memset(&inf, 0, sizeof inf);
		if (abre_o_dice(a1))
			return 1;
		consulta_de(a2, &q);
		for (i = 4; o64_arg(args, i, a4, sizeof a4); i++) {
			if (iguales(a4, "--agrupa") && o64_arg(args, i + 1, a4, sizeof a4))
				copia(inf.agrupa, a4, sizeof inf.agrupa), i++;
			else if (iguales(a4, "--titulo") && o64_arg(args, i + 1, a4, sizeof a4))
				copia(inf.titulo, a4, sizeof inf.titulo), i++;
			else if (iguales(a4, "--totales"))
				inf.totales = 1;
			else if (iguales(a4, "--apaisado"))
				inf.apaisado = 1;
		}
		if (filtros_args(args, 4, &q, extra, 2))
			return 2;
		if (dm_informe_pdf(&q, &inf, a3, &pag, &e)) {
			fprintf(stderr, "datos: %s\n", e);
			return 1;
		}
		printf("informe %s: %d página%s\n", a3, pag, pag == 1 ? "" : "s");
		return 0;
	}
	if (iguales(o, "--pon") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3) &&
	    o64_arg(args, 4, a4, sizeof a4)) {
		char v[300];

		if (!o64_arg(args, 5, v, sizeof v))
			v[0] = 0;
		if (abre_o_dice(a1))
			return 1;
		if (dm_pon_valor(a2, atol(a3), a4, v, &e)) {
			printf("no vale: %s\n", e);
			return 1;
		}
		printf("puesto\n");
		return 0;
	}
	if (iguales(o, "--prueba-deshacer") && o64_arg(args, 1, a1, sizeof a1)) {
		/* en Socios: cambiar, borrar, uno nuevo; deshacerlo todo y rehacerlo */
		dm_resultado r = { 0 };
		char que[100];
		int n0, n;

		if (abre_o_dice(a1))
			return 1;
		copia(q.tabla, "Socios", sizeof q.tabla);
		dm_ejecuta(&q, &r);
		n0 = r.n;
		dm_pon_valor("Socios", r.id[0], "Nombre", "Mariví", &e);
		dm_borra_registro("Socios", r.id[1]);
		dm_grupo_empieza();
		{
			i64 id = dm_nuevo_registro("Socios");

			dm_pon_valor("Socios", id, "Nombre", "Nuevo", &e);
			dm_pon_valor("Socios", id, "Cuota", "12,5", &e);
		}
		dm_grupo_acaba();
		dm_ejecuta(&q, &r);
		printf("tras los cambios: %d registros, el primero «%s»\n", r.n, dm_celda(&r, 0, 0));
		n = 0;
		while (dm_deshace(que, sizeof que)) {
			printf("deshecho: %s\n", que);
			n++;
		}
		dm_ejecuta(&q, &r);
		printf("deshecho todo (%d pasos): %d registros (antes %d), el primero «%s», el segundo «%s»\n", n, r.n, n0, dm_celda(&r, 0, 0), dm_celda(&r, 1, 0));
		while (dm_rehace(que, sizeof que))
			printf("rehecho: %s\n", que);
		dm_ejecuta(&q, &r);
		printf("rehecho todo: %d registros, el primero «%s», el último «%s» con %s\n", r.n, dm_celda(&r, 0, 0), dm_celda(&r, r.n - 1, 0),
		       dm_celda(&r, r.n - 1, 4));
		dm_suelta(&r);
		return 0;
	}
	fprintf(stderr, "datos: uso: DATOS [BASE] | --ejemplo BASE | --csv-a-base CSV BASE TABLA | --bdd-a-base BASE.BDD BASE.sqlite | --tablas BASE | --consulta BASE TABLA|CONSULTA [Campo~valor...] [--orden Campo[-]] | "
			"--guarda-consulta BASE NOMBRE TABLA [filtros] | --exporta BASE TABLA|CONSULTA SALIDA.csv [;|,] | --informe BASE TABLA|CONSULTA SALIDA.pdf [--agrupa C] [--totales] [--apaisado] [--titulo T] [filtros] | --pon BASE TABLA ROWID CAMPO VALOR\n");
	return 2;
}

static void recupera_nada(const char *copia_, const char *original, int formato)
{
	(void)copia_;
	(void)original;
	(void)formato;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[1000];
	int n;

	ap_mira_args(args);
	if (o64_arg(args, 0, a, sizeof a) && empieza(a, "--"))
		return sin_ventana(args);
	memset(&D, 0, sizeof D);
	D.bt_encima = D.bt_pulsado = -1;
#ifdef OFI_CLASICA
	n = ap_rapidos(rapidos, NP(rapidos));
#else
	n = ap_rapidos(rapidos, 3);
#endif
	if (!ap_inicia("datos", "Datos", 1100, 700))
		return 1;
	so_maximiza(A.v);
	o64_letras();
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = NP(pestanas);
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.menu = "Nueva base|Abrir una base (Ctrl+A)|Una base de ejemplo|-|Importar un CSV|Exportar a CSV (Ctrl+Mayús+E)|-|Informe en PDF (Ctrl+P)|-|Acerca de Datos";
	(void)recupera_nada;
	if (o64_arg(args, 0, a, sizeof a))
		abre_base(a, 0);
	else {
		/* la de la última vez */
		char *aj = ap_lee("ajustes.txt");
		char u[1000];

		if (aj && ap_valor(aj, "ultima", u, sizeof u) && so_existe(u) == 1)
			abre_base(u, 0);
		so_suelta(aj);
	}
	dice("datos: ventana %dx%d, tema %s, letra %d", A.l.an, A.l.al, ui_t->nombre, hoy_letra_actual());
	while (!A.sale) {
		if (!ap_espera(&s, 0)) {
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
		case SO_RUEDA:
			if (D.vista == V_HOJA) {
				D.primera_fila -= s.pasos * 3;
				if (D.primera_fila < 0)
					D.primera_fila = 0;
				if (D.primera_fila > D.r.n)
					D.primera_fila = D.r.n;
				if (D.fila < D.primera_fila)
					D.fila = D.primera_fila;
				if (D.fila >= D.primera_fila + D.nfil_vis)
					D.fila = D.primera_fila + D.nfil_vis - 1;
				ajusta_cursor();
			} else if (D.vista == V_FORM)
				orden(s.pasos > 0 ? O_FORM + 100 : O_FORM + 101);
			A.sucio = 1;
			break;
		case SO_MENU:
			if (s.etiqueta == AP_ETIQ_MENU) {
				static const int op[] = { O_NUEVA_BASE, O_ABRIR, O_EJEMPLO, -1, O_IMPORTAR, O_EXPORTAR, -1, O_INFORME, -1, 0 };

				if (s.opcion >= 0 && s.opcion < (int)(sizeof op / sizeof op[0])) {
					if (op[s.opcion] > 0)
						orden(op[s.opcion]);
					else if (op[s.opcion] == 0)
						ap_acerca("Tablas, formularios, consultas con filtros y orden, informes en PDF, importar y exportar CSV. El archivo es una base de SQLite (de dominio público): la abren también otros programas libres.");
				}
			} else if (s.etiqueta == AP_ETIQ_FUERA && s.opcion >= 0) {
				ui_pestana *pe = &A.cinta.p[A.cinta.activa];

				orden(pe->b[A.fuera_orden[s.opcion]].id);
			}
			A.sucio = 1;
			break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			D.bt_encima = -1;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR:
			if (D.editando)
				acaba_edicion();
			A.sale = 1;
			break;
		}
	}
	if (dm_sin_guardar())
		dm_guarda();
	dice("datos: adiós");
	dm_suelta(&D.r);
	dm_cierra();
	ap_fin();
	return 0;
}
