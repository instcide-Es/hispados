/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/publica.c - PUBLICACIONES, los carteles,
 * panfletos, dípticos, trípticos y tarjetas de la Oficina 64 (docs/64/
 * HISPA-64.md, «La Oficina 64, tanda 3»): plantillas, marcos de texto
 * enlazados (lo que no cabe en uno sigue en otro, también en otra página) y
 * en columnas, imágenes y formas, las guías y los márgenes (todo se pega a
 * ellos, a los pliegues y a los demás), las rayas de doblar, el PDF (las
 * tarjetas, diez en cada A4 con las marcas de corte) e imprimir; .HPUB (el
 * propio), deshacer sin límite, el guardado automático y recuperar, claro u
 * oscuro y la letra a la escala.
 *
 * Sin ventana (las pruebas): PUBLICA --plantilla N SALIDA, --convierte
 * ENTRADA SALIDA.pdf, --vuelca ARCHIVO, --pinta ARCHIVO N SALIDA.ppm ANCHO.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "o64.h"
#include "ofi_sistema.h"
#include "lamina.h"
#include "lamina_ed.h"
#include "retro.h"
#include "letras.h"

const char ofi_programa[] = "PUBLICA";

static lam_doc *D;
static lam_ed E;
static char ruta[900];
static u32 guardada;
static int luego, plantilla_pedida, enlazando, enlaza_desde;
enum { L_NADA, L_SALIR, L_NUEVO, L_ABRIR };
static int mini_an, mini_primera, mini_alto, vista_y, vista_al;

enum {
	O_NUEVO = 100, O_ABRIR, O_GUARDAR, O_GUARDAR_COMO, O_PDF, O_IMPRIMIR, O_PROPIEDADES,
	O_DESHACER, O_REHACER, O_CORTAR, O_COPIAR, O_PEGAR,
	O_LETRA, O_TAM, O_MAS, O_MENOS, O_NEGRITA, O_CURSIVA, O_SUBRAYADO, O_COLOR,
	O_IZQ, O_CENTRO, O_DCHA, O_JUST, O_VINETAS,
	O_TEXTO, O_IMAGEN, O_FORMA, O_LINEA, O_RELLENO, O_BORDE, O_FRENTE, O_FONDO, O_ARRIBA, O_MEDIO, O_ABAJO,
	O_ENLAZAR, O_DESENLAZAR, O_COL1, O_COL2, O_COL3, O_INTERLINEA,
	O_PAG_NUEVA, O_PAG_DUPLICAR, O_PAG_BORRAR, O_PAG_FONDO, O_PAG_TAMANO, O_PAG_ANTES, O_PAG_DESPUES,
	O_GUIAS, O_GUIA_V, O_GUIA_H, O_AJUSTAR, O_ZOOM_MAS, O_ZOOM_MENOS,
};
enum { M_LETRA = 0x5201, M_TAM, M_COLOR, M_RELLENO, M_BORDE, M_FORMA, M_FONDO, M_TAMANO, M_NUEVO, M_INTER };

#define B(i, t, ic, ay, ro) { .id = (i), .tipo = (t), .icono = (ic), .ayuda = (ay), .rotulo = (ro) }
#define S { .tipo = UB_SEPARA }
#define NP(x) ((int)(sizeof(x) / sizeof((x)[0])))
#ifdef OFI_CLASICA
/* (la cara clásica de Hispa-Pentium, ap_clasica.c: los menús desplegables
 * como los de Pluma 2, con sus atajos, y debajo una barra de herramientas) */
#define M(i, t, ro) { .id = (i), .tipo = (t), .rotulo = (ro) }
static ui_boton m_archivo[] = {
	M(O_NUEVO, UB_MENU, "Nueva, de una plantilla... (Ctrl+U)"), M(O_ABRIR, UB_BOTON, "Abrir... (Ctrl+A)"),
	M(O_GUARDAR, UB_BOTON, "Guardar (Ctrl+G)"), M(O_GUARDAR_COMO, UB_BOTON, "Guardar como... (Ctrl+Mayús+G)"), S,
	M(O_PDF, UB_BOTON, "Exportar a PDF"), M(O_IMPRIMIR, UB_BOTON, "Imprimir... (Ctrl+P)"), S,
	M(O_PROPIEDADES, UB_BOTON, "Propiedades..."), S, M(AP_SALIR, UB_BOTON, "Salir"),
};
static ui_boton m_edicion[] = {
	M(O_DESHACER, UB_BOTON, "Deshacer (Ctrl+Z)"), M(O_REHACER, UB_BOTON, "Rehacer (Ctrl+Y)"), S,
	M(O_CORTAR, UB_BOTON, "Cortar (Ctrl+X)"), M(O_COPIAR, UB_BOTON, "Copiar (Ctrl+C)"), M(O_PEGAR, UB_BOTON, "Pegar (Ctrl+V)"),
};
static ui_boton m_ver[] = {
	M(O_GUIAS, UB_CONMUTA, "Guías y márgenes"), M(O_GUIA_V, UB_BOTON, "Guía vertical nueva"), M(O_GUIA_H, UB_BOTON, "Guía horizontal nueva"), S,
	M(O_AJUSTAR, UB_BOTON, "Ajustar a la ventana"), M(O_ZOOM_MAS, UB_BOTON, "Acercar (Ctrl+rueda)"), M(O_ZOOM_MENOS, UB_BOTON, "Alejar (Ctrl+rueda)"),
};
static ui_boton m_insertar[] = {
	M(O_TEXTO, UB_BOTON, "Marco de texto"), M(O_IMAGEN, UB_BOTON, "Imagen..."), M(O_FORMA, UB_MENU, "Forma..."),
	M(O_LINEA, UB_BOTON, "Línea"), S, M(O_PAG_NUEVA, UB_BOTON, "Página nueva"),
};
static ui_boton m_formato[] = {
	M(O_LETRA, UB_LISTA, "Letra..."), M(O_TAM, UB_LISTA, "Tamaño..."), M(O_MAS, UB_BOTON, "Letra más grande"),
	M(O_MENOS, UB_BOTON, "Letra más pequeña"), M(O_COLOR, UB_COLOR, "Color de la letra..."), S,
	M(O_NEGRITA, UB_CONMUTA, "Negrita (Ctrl+N)"), M(O_CURSIVA, UB_CONMUTA, "Cursiva (Ctrl+K)"), M(O_SUBRAYADO, UB_CONMUTA, "Subrayado (Ctrl+S)"), S,
	M(O_IZQ, UB_CONMUTA, "Alinear a la izquierda (Ctrl+Q)"), M(O_CENTRO, UB_CONMUTA, "Centrar (Ctrl+T)"),
	M(O_DCHA, UB_CONMUTA, "Alinear a la derecha (Ctrl+D)"), M(O_JUST, UB_CONMUTA, "Justificar (Ctrl+J)"), M(O_VINETAS, UB_CONMUTA, "Viñetas"),
};
/* (lo de la forma o el marco elegido: aparte, que a 800 x 600 el de Formato no cabe entero) */
static ui_boton m_objeto[] = {
	M(O_RELLENO, UB_COLOR, "Relleno..."), M(O_BORDE, UB_COLOR, "Borde..."), S,
	M(O_ARRIBA, UB_BOTON, "Texto arriba en el marco"), M(O_MEDIO, UB_BOTON, "Texto en medio del marco"), M(O_ABAJO, UB_BOTON, "Texto abajo en el marco"), S,
	M(O_FRENTE, UB_BOTON, "Traer al frente"), M(O_FONDO, UB_BOTON, "Enviar al fondo"),
};
static ui_boton m_marcos[] = {
	M(O_ENLAZAR, UB_CONMUTA, "Enlazar con otro marco..."), M(O_DESENLAZAR, UB_BOTON, "Desenlazar"), S,
	M(O_COL1, UB_CONMUTA, "Una columna"), M(O_COL2, UB_CONMUTA, "Dos columnas"), M(O_COL3, UB_CONMUTA, "Tres columnas"), S,
	M(O_INTERLINEA, UB_MENU, "Interlineado..."),
};
static ui_boton m_pagina[] = {
	M(O_PAG_NUEVA, UB_BOTON, "Página nueva"), M(O_PAG_DUPLICAR, UB_BOTON, "Duplicar la página"), M(O_PAG_BORRAR, UB_BOTON, "Borrar la página"), S,
	M(O_PAG_ANTES, UB_BOTON, "Un puesto antes"), M(O_PAG_DESPUES, UB_BOTON, "Un puesto después"), S,
	M(O_PAG_FONDO, UB_MENU, "Fondo de la página..."), M(O_PAG_TAMANO, UB_MENU, "Tamaño del papel..."),
};
static ui_boton m_ayuda[] = {
	M(AP_AYUDA, UB_BOTON, "Ayuda: las teclas (F1)"), S, M(AP_OPCION + 0, UB_BOTON, "Acerca de Publicaciones"),
};
#undef M
static ui_pestana pestanas[] = {
	{ "&Archivo", m_archivo, NP(m_archivo) }, { "&Edición", m_edicion, NP(m_edicion) }, { "&Ver", m_ver, NP(m_ver) },
	{ "&Insertar", m_insertar, NP(m_insertar) }, { "&Formato", m_formato, NP(m_formato) }, { "&Objeto", m_objeto, NP(m_objeto) }, { "&Marcos", m_marcos, NP(m_marcos) },
	{ "&Página", m_pagina, NP(m_pagina) }, { "&?", m_ayuda, NP(m_ayuda) },
};
/* las barras de herramientas (como Pluma: la de siempre y, debajo, la de formato) */
static ui_boton rapidos[] = {
	B(O_NUEVO, UB_MENU, IC_NUEVO, "Una publicación nueva, de una plantilla (Ctrl+U)", NULL),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una publicación (.HPUB) (Ctrl+A)", NULL),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL), S,
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P)", NULL),
	B(O_PDF, UB_BOTON, IC_PDF, "Exportar a PDF (las tarjetas, diez en cada A4 con las marcas de corte)", NULL), S,
	B(O_CORTAR, UB_BOTON, IC_CORTAR, "Cortar (Ctrl+X)", NULL), B(O_COPIAR, UB_BOTON, IC_COPIAR, "Copiar (Ctrl+C)", NULL),
	B(O_PEGAR, UB_BOTON, IC_PEGAR, "Pegar (Ctrl+V)", NULL), S,
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite", NULL), B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL), S,
	B(O_IMAGEN, UB_BOTON, IC_IMAGEN, "Una imagen (PNG, JPG, GIF, BMP)", NULL), B(O_RELLENO, UB_COLOR, IC_RELLENO, "El relleno de lo elegido", NULL),
	B(O_BORDE, UB_COLOR, IC_BORDES, "El borde de lo elegido", NULL), S,
	B(O_TEXTO, UB_BOTON, IC_NADA, "Un marco de texto", "Marco"),
	B(O_ENLAZAR, UB_CONMUTA, IC_NADA, "Lo que no quepa en este marco, que siga en otro: elija este y luego aquel (también en otra página)", "Enlazar"),
	B(O_GUIAS, UB_CONMUTA, IC_NADA, "Ver los márgenes, las guías, los pliegues y los bordes de los marcos (no salen impresos)", "Guías"),
	{ .id = AP_FILA, .tipo = UB_SEPARA },
	B(O_LETRA, UB_LISTA, IC_NADA, "La letra", NULL), B(O_TAM, UB_LISTA, IC_NADA, "El tamaño de la letra", NULL),
	B(O_NEGRITA, UB_CONMUTA, IC_NEGRITA, "Negrita (Ctrl+N)", NULL), B(O_CURSIVA, UB_CONMUTA, IC_CURSIVA, "Cursiva (Ctrl+K)", NULL),
	B(O_SUBRAYADO, UB_CONMUTA, IC_SUBRAYADO, "Subrayado (Ctrl+S)", NULL), B(O_COLOR, UB_COLOR, IC_COLOR_LETRA, "El color de la letra", NULL), S,
	B(O_IZQ, UB_CONMUTA, IC_IZQUIERDA, "A la izquierda (Ctrl+Q)", NULL), B(O_CENTRO, UB_CONMUTA, IC_CENTRO, "Centrado (Ctrl+T)", NULL),
	B(O_DCHA, UB_CONMUTA, IC_DERECHA, "A la derecha (Ctrl+D)", NULL), B(O_JUST, UB_CONMUTA, IC_JUSTIFICADO, "Justificado (Ctrl+J)", NULL),
	B(O_VINETAS, UB_CONMUTA, IC_VINETAS, "Viñetas", NULL),
};
#else
static ui_boton c_archivo[] = {
	B(O_NUEVO, UB_MENU, IC_NUEVO, "Una publicación nueva, de una plantilla (Ctrl+U)", "Nueva"),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una publicación (.HPUB) (Ctrl+A)", "Abrir"),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", "Guardar"),
	B(O_GUARDAR_COMO, UB_BOTON, IC_NADA, "Guardar con otro nombre", "Guardar como"),
	S,
	B(O_PDF, UB_BOTON, IC_PDF, "Exportar a PDF (las tarjetas, diez en cada A4 con las marcas de corte)", "PDF"),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P)", "Imprimir"),
	S,
	B(O_PROPIEDADES, UB_BOTON, IC_NADA, "El título y el autor (van en el PDF)", "Propiedades"),
};
static ui_boton c_inicio[] = {
	B(O_CORTAR, UB_BOTON, IC_CORTAR, "Cortar (Ctrl+X)", NULL),
	B(O_COPIAR, UB_BOTON, IC_COPIAR, "Copiar (Ctrl+C)", NULL),
	B(O_PEGAR, UB_BOTON, IC_PEGAR, "Pegar (Ctrl+V)", "Pegar"),
	S,
	B(O_LETRA, UB_LISTA, IC_NADA, "La letra", NULL),
	B(O_TAM, UB_LISTA, IC_NADA, "El tamaño de la letra", NULL),
	B(O_MENOS, UB_BOTON, IC_NADA, "Letra más pequeña", "A\xe2\x88\x92"),
	B(O_MAS, UB_BOTON, IC_NADA, "Letra más grande", "A+"),
	B(O_NEGRITA, UB_CONMUTA, IC_NEGRITA, "Negrita (Ctrl+N)", NULL),
	B(O_CURSIVA, UB_CONMUTA, IC_CURSIVA, "Cursiva (Ctrl+K)", NULL),
	B(O_SUBRAYADO, UB_CONMUTA, IC_SUBRAYADO, "Subrayado (Ctrl+S)", NULL),
	B(O_COLOR, UB_COLOR, IC_COLOR_LETRA, "El color de la letra", NULL),
	S,
	B(O_IZQ, UB_CONMUTA, IC_IZQUIERDA, "A la izquierda (Ctrl+Q)", NULL),
	B(O_CENTRO, UB_CONMUTA, IC_CENTRO, "Centrado (Ctrl+T)", NULL),
	B(O_DCHA, UB_CONMUTA, IC_DERECHA, "A la derecha (Ctrl+D)", NULL),
	B(O_JUST, UB_CONMUTA, IC_JUSTIFICADO, "Justificado (Ctrl+J)", NULL),
	B(O_VINETAS, UB_CONMUTA, IC_VINETAS, "Viñetas", NULL),
};
static ui_boton c_anadir[] = {
	B(O_TEXTO, UB_BOTON, IC_NADA, "Un marco de texto", "Marco de texto"),
	B(O_IMAGEN, UB_BOTON, IC_IMAGEN, "Una imagen (PNG, JPG, GIF, BMP)", "Imagen"),
	B(O_FORMA, UB_MENU, IC_NADA, "Una forma: rectángulo, elipse, flecha, estrella...", "Forma"),
	B(O_LINEA, UB_BOTON, IC_NADA, "Una línea", "Línea"),
	S,
	B(O_RELLENO, UB_COLOR, IC_RELLENO, "El relleno de lo elegido", "Relleno"),
	B(O_BORDE, UB_COLOR, IC_BORDES, "El borde de lo elegido", "Borde"),
	S,
	B(O_ARRIBA, UB_BOTON, IC_NADA, "El texto, arriba en su marco", "Arriba"),
	B(O_MEDIO, UB_BOTON, IC_NADA, "El texto, en medio de su marco", "En medio"),
	B(O_ABAJO, UB_BOTON, IC_NADA, "El texto, abajo en su marco", "Abajo"),
	S,
	B(O_FRENTE, UB_BOTON, IC_NADA, "Lo elegido, delante de todo", "Al frente"),
	B(O_FONDO, UB_BOTON, IC_NADA, "Lo elegido, detrás de todo", "Al fondo"),
};
static ui_boton c_marcos[] = {
	B(O_ENLAZAR, UB_CONMUTA, IC_NADA, "Lo que no quepa en este marco, que siga en otro: elija este y luego aquel (también en otra página)", "Enlazar con..."),
	B(O_DESENLAZAR, UB_BOTON, IC_NADA, "Que el texto no siga en otro marco", "Desenlazar"),
	S,
	B(O_COL1, UB_CONMUTA, IC_NADA, "El marco en una columna", "1 columna"),
	B(O_COL2, UB_CONMUTA, IC_NADA, "El marco en dos columnas", "2 columnas"),
	B(O_COL3, UB_CONMUTA, IC_NADA, "El marco en tres columnas", "3 columnas"),
	S,
	B(O_INTERLINEA, UB_MENU, IC_NADA, "El espacio entre los renglones", "Interlineado"),
};
static ui_boton c_pagina[] = {
	B(O_PAG_NUEVA, UB_BOTON, IC_NUEVO, "Una página nueva detrás de esta", "Página nueva"),
	B(O_PAG_DUPLICAR, UB_BOTON, IC_COPIAR, "Duplicar la página", "Duplicar"),
	B(O_PAG_BORRAR, UB_BOTON, IC_NADA, "Borrar la página", "Borrar"),
	B(O_PAG_ANTES, UB_BOTON, IC_NADA, "La página, un puesto antes", "Antes"),
	B(O_PAG_DESPUES, UB_BOTON, IC_NADA, "La página, un puesto después", "Después"),
	S,
	B(O_PAG_FONDO, UB_MENU, IC_RELLENO, "El color del fondo de esta página", "Fondo"),
	B(O_PAG_TAMANO, UB_MENU, IC_NADA, "El tamaño del papel (A4, A5, A3, carta, tarjeta)", "Tamaño"),
};
static ui_boton c_ver[] = {
	B(O_GUIAS, UB_CONMUTA, IC_NADA, "Ver los márgenes, las guías, los pliegues y los bordes de los marcos (no salen impresos)", "Guías"),
	B(O_GUIA_V, UB_BOTON, IC_NADA, "Una guía de arriba abajo (se arrastra; fuera de la página, se quita)", "Guía vertical"),
	B(O_GUIA_H, UB_BOTON, IC_NADA, "Una guía de lado a lado", "Guía horizontal"),
	S,
	B(O_AJUSTAR, UB_BOTON, IC_ZOOM, "La página entera en la ventana", "Ajustar"),
	B(O_ZOOM_MENOS, UB_BOTON, IC_NADA, "Alejar (Ctrl+rueda)", "\xe2\x88\x92"),
	B(O_ZOOM_MAS, UB_BOTON, IC_NADA, "Acercar (Ctrl+rueda)", "+"),
};
static ui_pestana pestanas[] = {
	{ "&Archivo", c_archivo, NP(c_archivo) },
	{ "&Inicio", c_inicio, NP(c_inicio) },
	{ "A&ñadir", c_anadir, NP(c_anadir) },
	{ "&Marcos", c_marcos, NP(c_marcos) },
	{ "&Página", c_pagina, NP(c_pagina) },
	{ "&Ver", c_ver, NP(c_ver) },
};
static ui_boton rapidos[12] = {
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL),
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite", NULL),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	B(O_PDF, UB_BOTON, IC_PDF, "El PDF al momento, al lado de la publicación", NULL),
};

#endif
static const struct {
	const char *n;
	u32 c;
} colores[] = {
	{ "Negro", 0x000000 }, { "Gris oscuro", 0x3D4652 }, { "Gris", 0x767F8C }, { "Gris claro", 0xD0D5DC }, { "Blanco", 0xFFFFFF },
	{ "Azul marino", 0x0B3D7A }, { "Azul", 0x1F5FC4 }, { "Azul claro", 0x9CC3F5 }, { "Turquesa", 0x0E9F9F },
	{ "Verde oscuro", 0x1D4D2B }, { "Verde", 0x2F9E44 }, { "Verde claro", 0xB7E4C0 },
	{ "Amarillo", 0xFFD43B }, { "Crema", 0xFFF4D6 }, { "Naranja", 0xF08C00 }, { "Marrón", 0x7A4A1E },
	{ "Rojo", 0xC8102E }, { "Granate", 0x7A0F25 }, { "Rosa", 0xF783AC }, { "Morado", 0x6F42C1 }, { "Lila", 0xC5B3F0 },
};
#define N_COLORES NP(colores)

/* los tamaños del papel (en puntos) */
static const struct {
	const char *n;
	double an, al;
} papeles[] = {
	{ "A4 vertical", 595.3, 841.9 }, { "A4 apaisado", 841.9, 595.3 }, { "A5 vertical", 419.5, 595.3 }, { "A5 apaisado", 595.3, 419.5 },
	{ "A3 vertical", 841.9, 1190.6 }, { "Carta", 612, 792 }, { "Tarjeta de visita (85 × 55 mm)", 240.9, 155.9 }, { "Postal (148 × 105 mm)", 419.5, 297.6 },
};

/* ---- las plantillas ---- */
static const char *const plantillas[] = { "Cartel A4", "Cartel A3", "Panfleto A5", "Díptico (A4 doblado)", "Tríptico (A4 doblado en tres)", "Tarjetas de visita", "Página en blanco A4" };
#define N_PLANTILLAS NP(plantillas)

static const char TEXTO_LARGO[] =
	"La asociación organiza durante todo el año actividades para sus socios y para el barrio: excursiones, talleres, charlas y fiestas. "
	"Cualquiera puede proponer una actividad nueva en la junta.\n"
	"Los talleres son por la tarde, en el local, y se apuntan en secretaría. Hay de informática, de pintura, de memoria y de baile.\n"
	"Las excursiones salen en autobús desde la plaza. El precio incluye el viaje, la comida y el seguro; los niños, la mitad.\n"
	"La cuota es de 20 euros al año y se puede pagar en efectivo o por el banco. Con la cuota, los socios tienen descuento en todas las actividades.\n"
	"Para cualquier duda, pregunte en el local de lunes a viernes de 17 a 20 horas, o escríbanos.";

static lam_obj *marco(lam_doc *d, int k, double x, double y, double an, double al, double tam, int neg, int alin, u32 color, const char *t)
{
	lam_obj *o = lam_obj_nuevo(d, k, LO_TEXTO);

	if (!o)
		return NULL;
	o->x = x;
	o->y = y;
	o->an = an;
	o->al = al;
	o->tam = tam;
	o->negrita = neg;
	o->alin = alin;
	o->color = color;
	lam_obj_pon_texto(o, t);
	return o;
}

static lam_obj *caja(lam_doc *d, int k, int forma, double x, double y, double an, double al, u32 relleno, const char *t, double tam)
{
	lam_obj *o = lam_obj_nuevo(d, k, LO_FORMA);

	if (!o)
		return NULL;
	o->forma = forma;
	o->x = x;
	o->y = y;
	o->an = an;
	o->al = al;
	o->relleno = relleno;
	o->grosor = 0;
	o->color = o64_tinta_sobre(relleno);
	o->tam = tam;
	if (t)
		lam_obj_pon_texto(o, t);
	return o;
}

static void cartel(lam_doc *d, int k, double f)
{
	double W = d->an, m = d->margen;
	lam_obj *o;

	caja(d, k, LF_RECT, 0, 0, W, 150 * f, 0x0B3D7A, NULL, 12);
	o = marco(d, k, m, 18 * f, W - 2 * m, 120 * f, 40 * f, 1, LA_CENTRO, 0xFFFFFF, "Gran fiesta de primavera");
	if (o) {
		o->ajusta = 1;
		o->valin = LV_MEDIO;
	}
	o = caja(d, k, LF_RECT, m, 180 * f, W - 2 * m, 330 * f, 0xE4E7EC, LAM_TXT_IMAGEN, 14 * f);
	if (o) {
		o->grosor = 1;
		o->borde = 0x767F8C;
		o->color = 0x3D4652;
	}
	o = marco(d, k, m, 530 * f, W - 2 * m, 150 * f, 22 * f, 0, LA_CENTRO, 0x1A212B, "Sábado 18 de abril, a las 18:00\nEn la plaza del barrio\nMúsica, juegos para los niños y merienda para todos");
	if (o)
		o->interlinea = 1.3;
	caja(d, k, LF_ESTRELLA, W - m - 110 * f, 120 * f, 110 * f, 110 * f, 0xFFD43B, "¡Gratis!", 16 * f);
	caja(d, k, LF_RECT, 0, d->al - 90 * f, W, 90 * f, 0xC8102E, "Organiza: la asociación · Colabora: el Ayuntamiento", 16 * f);
}

static lam_doc *de_plantilla(int n)
{
	lam_doc *d;
	int k, p2;
	lam_obj *a, *b, *c;

	switch (n) {
	case 1: d = lam_nuevo(LAM_PUBLICA, 841.9, 1190.6); break;
	case 2: d = lam_nuevo(LAM_PUBLICA, 419.5, 595.3); break;
	case 3: case 4: d = lam_nuevo(LAM_PUBLICA, 841.9, 595.3); break;
	case 5: d = lam_nuevo(LAM_PUBLICA, 240.9, 155.9); break;
	default: d = lam_nuevo(LAM_PUBLICA, 595.3, 841.9); break;
	}
	if (!d)
		return NULL;
	k = lam_pag_nueva(d, -1);
	if (k < 0)
		return d;
	switch (n) {
	case 0: cartel(d, k, 1); break;
	case 1: cartel(d, k, 1.414); break;
	case 2: {
		double W = d->an, m = d->margen;

		marco(d, k, m, m, W - 2 * m, 70, 30, 1, LA_IZQ, 0x0B3D7A, "Cursos de otoño");
		caja(d, k, LF_RECT, m, m + 72, 60, 4, 0xC8102E, NULL, 10);
		a = marco(d, k, m, m + 90, W - 2 * m, 250, 10.5, 0, LA_IZQ, 0x1A212B, TEXTO_LARGO);
		if (a)
			a->columnas = 2;
		a = caja(d, k, LF_REDONDO, m, m + 360, W - 2 * m, d->al - 2 * m - 360, 0xFFF4D6, "Inscripciones en el local, de lunes a viernes de 17 a 20 h", 13);
		if (a) {
			a->grosor = 1.5;
			a->borde = 0xF08C00;
			a->color = 0x3D2A14;
		}
		break;
	}
	case 3: case 4: {
		/* el exterior (página 1) y el interior (página 2); los paneles, por los pliegues */
		int np = n == 3 ? 2 : 3, i;
		double W = d->an, H = d->al, pw = W / np, m = d->margen;

		d->pliegues = np - 1;
		/* la portada: el panel de la derecha del exterior */
		caja(d, k, LF_RECT, W - pw, 0, pw, H * 0.42, 0x1D4D2B, NULL, 10);
		a = marco(d, k, W - pw + m, m, pw - 2 * m, H * 0.42 - 2 * m, 24, 1, LA_CENTRO, 0xFFFFFF, "Asociación de vecinos\nActividades 2027");
		if (a) {
			a->ajusta = 1;
			a->valin = LV_MEDIO;
		}
		a = caja(d, k, LF_RECT, W - pw + m, H * 0.46, pw - 2 * m, H * 0.4, 0xE4E7EC, "Imagen de la portada", 12);
		if (a)
			a->grosor = 1, a->borde = 0x767F8C, a->color = 0x3D4652;
		/* la contraportada: el panel de en medio (tríptico) o el de la izquierda (díptico) */
		marco(d, k, W - 2 * pw + m, H - m - 150, pw - 2 * m, 150, 12, 0, LA_CENTRO, 0x1A212B, "Calle Mayor, 12\nDe lunes a viernes, de 17 a 20 h\nTeléfono 900 000 000\nasociacion@ejemplo.es");
		if (np == 3)
			marco(d, k, m, m, pw - 2 * m, H - 2 * m, 13, 0, LA_IZQ, 0x1A212B, "Hágase socio\n\nRellene la hoja de inscripción y entréguela en el local. La cuota anual es de 20 euros.");
		/* el interior: marcos enlazados, uno en cada panel */
		p2 = lam_pag_nueva(d, -1);
		if (p2 < 0)
			break;
		marco(d, p2, m, m, W - 2 * m, 40, 24, 1, LA_IZQ, 0x1D4D2B, "Lo que hacemos");
		{
			int ant = 0;

			for (i = 0; i < np; i++) {
				c = marco(d, p2, i * pw + m, m + 50, pw - 2 * m, H - 2 * m - 50, np == 2 ? 15 : 13, 0, LA_IZQ, 0x1A212B, i == 0 ? TEXTO_LARGO : "");
				if (!c)
					break;
				c->interlinea = 1.25;
				if (ant && (b = lam_obj_id(d, ant, NULL)))
					b->sigue = c->id;
				ant = c->id;
			}
		}
		break;
	}
	case 5: {
		double W = d->an, H = d->al;

		d->margen = 12;
		d->por_hoja = 10;
		caja(d, k, LF_RECT, 0, 0, 14, H, 0x1F5FC4, NULL, 10);
		marco(d, k, 26, 18, W - 40, 30, 15, 1, LA_IZQ, 0x1A212B, "Nombre Apellido");
		marco(d, k, 26, 44, W - 40, 20, 9, 0, LA_IZQ, 0x1F5FC4, "Secretaría · Asociación de vecinos");
		marco(d, k, 26, H - 62, W - 40, 50, 8.5, 0, LA_IZQ, 0x3D4652, "Teléfono 900 000 000\nnombre@ejemplo.es\nCalle Mayor, 12");
		break;
	}
	default:
		break;
	}
	copia(d->titulo, plantillas[n % N_PLANTILLAS], sizeof d->titulo);
	return d;
}

/* ---- el PDF ---- */
static int pdf_doc(const lam_doc *d, bufer *b)
{
	pdfsal *s = pdf_nuevo();
	int x;

	if (!s)
		return -1;
	lam_reparte((lam_doc *)d);
	if (d->por_hoja > 0 && d->an < 300 && d->al < 300) {
		/* las tarjetas: 2 × 5 en un A4, centradas, con las marcas de corte */
		double W = 595.3, H = 841.9, gx = (W - 2 * d->an) / 2, gy = (H - 5 * d->al) / 2;
		int *imgs = lam_pdf_imgs(d), k, f, c;

		pdf_datos(s, d->titulo[0] ? d->titulo : NULL, d->autor[0] ? d->autor : NULL, NULL);
		for (k = 0; k < d->np; k++) {
			pdf_pagina(s, W, H);
			for (f = 0; f < 5; f++)
				for (c = 0; c < 2; c++)
					lam_pdf_en(d, s, k, gx + c * d->an, gy + f * d->al, 1, imgs);
			/* las marcas de corte, fuera de las tarjetas */
			for (f = 0; f <= 5; f++) {
				pdf_raya(s, gx - 24, gy + f * d->al, gx - 6, gy + f * d->al, 0.5, 0x000000);
				pdf_raya(s, gx + 2 * d->an + 6, gy + f * d->al, gx + 2 * d->an + 24, gy + f * d->al, 0.5, 0x000000);
			}
			for (c = 0; c <= 2; c++) {
				pdf_raya(s, gx + c * d->an, gy - 24, gx + c * d->an, gy - 6, 0.5, 0x000000);
				pdf_raya(s, gx + c * d->an, gy + 5 * d->al + 6, gx + c * d->an, gy + 5 * d->al + 24, 0.5, 0x000000);
			}
		}
		free(imgs);
	} else
		lam_pdf(d, s, 0, -1, 0);
	pdf_productor(s, "" OFI_SISTEMA " Publicaciones");
	x = pdf_acaba(s, b);
	pdf_suelta(s);
	return x;
}

/* ---- guardar y abrir ---- */
static int escribe_en(const lam_doc *d, const char *r, int pdf)
{
	bufer b = { 0 };
	const char *e = NULL;
	int x = pdf ? pdf_doc(d, &b) : lam_escribe(d, &b, 0);

	if (x || b.mal) {
		buf_suelta(&b);
		return -1;
	}
	x = o64_escribe(r, b.d, b.n, &e);
	buf_suelta(&b);
	if (x && A.v)
		ap_avisa("No se ha podido guardar: %s", e);
	return x;
}

static int escribe_copia(const char *r)
{
	return escribe_en(D, r, 0);
}

static void pon_titulo(void)
{
	char t[400];

	fmt(t, sizeof t, "%s%s - Publicaciones", E.version != guardada ? "• " : "", ruta[0] ? sin_carpeta(ruta) : "Publicación nueva");
	so_titulo(A.v, t);
}

static void haz_luego(void);

static int viejo;		/* se abrió de un formato de una gama de antes (RETRO_*; 0 no) */
static char ruta_vieja[900];	/* el original, que no se toca */

static void guarda_en(const char *r)
{
	if (E.foto_pendiente)
		led_foto(&E);
	if (escribe_en(D, r, 0))
		return;
	copia(ruta, r, sizeof ruta);
	viejo = 0;
	guardada = E.version;
	rec_quita();
	ap_avisa("Guardado: %s", sin_carpeta(r));
	dice("publica: guardado %s", r);
	pon_titulo();
	if (luego != L_NADA)
		haz_luego();
}

static void al_guardar_como(const char *r, int tipo)
{
	char d[900], ext[8];

	extension(r, ext);
	if (!iguales(ext, "HPUB")) {
		fmt(d, sizeof d, "%s.hpub", r);
		r = d;
	}
	guarda_en(r);
}

static void guardar_como(void)
{
	static const char *const e[] = { "HPUB" };

	o64_dialogo(1, "Guardar como", "Publicación de Hispa (HPUB)", e, ruta[0] ? ruta : D->titulo[0] ? D->titulo : "publicacion.hpub", 0, al_guardar_como);
}

/* un documento de una gama de antes: «Guardar en el formato nuevo» */
static void al_guardar_viejo(int r)
{
	if (r == 0)
		guarda_en(ruta);
	else if (r == 1)
		guardar_como();
	else
		luego = L_NADA;
}

static void guardar(void)
{
	if (ruta[0] && viejo)
		o64_pregunta_viejo(viejo, ruta_vieja, ruta, al_guardar_viejo);
	else if (ruta[0])
		guarda_en(ruta);
	else
		guardar_como();
}

static void nuevo_doc(lam_doc *d)
{
	lam_doc *v = D;

	D = d;
	led_pon_doc(&E, d);
	lam_suelta(v);
	ruta[0] = 0;
	viejo = 0;
	guardada = E.version;
	mini_primera = 0;
	pon_titulo();
}

static void abre(const char *r)
{
	u32 n;
	u8 *dt = o64_lee(r, &n, 256u * 1024 * 1024);
	const char *e = "no se puede leer";
	lam_doc *d;
	int gama;

	if (!dt) {
		ap_avisa("No se puede abrir %s", sin_carpeta(r));
		return;
	}
	/* una de Publicaciones de Hispa-386 (.PUB): se convierte en la memoria;
	 * al guardar se pregunta («Guardar en el formato nuevo») y va a un
	 * .HPUB a su lado: el original no se toca */
	gama = lam_es_386(dt, n) ? retro_clase(dt, n) : 0;
	d = gama ? lam_lee_386(dt, n, &e) : lam_lee(dt, n, &e);
	so_suelta(dt);
	if (!d) {
		ap_aviso_cuadro("No se puede abrir", e);
		return;
	}
	d->clase = LAM_PUBLICA;
	nuevo_doc(d);
	copia(ruta, r, sizeof ruta);
	if (gama) {
		char t[400];

		/* (antes de tocar «ruta»: r puede ser ella misma) */
		copia(ruta_vieja, r, sizeof ruta_vieja);
		o64_otra_ext(ruta_vieja, "hpub", ruta, sizeof ruta);
		r = ruta_vieja;
		viejo = gama;
		o64_dice_viejo(viejo, ruta, t, sizeof t);
		ap_avisa("Abierta: %s (%d páginas): %s", sin_carpeta(r), D->np, t);
	} else
	ap_avisa("Abierta: %s (%d páginas)", sin_carpeta(r), D->np);
	dice("publica: abierto %s: %d páginas", r, D->np);
	pon_titulo();
}

static void al_abrir(const char *r, int tipo)
{
	abre(r);
}

static void abre_copia(const char *c, const char *original, int f)
{
	abre(c);
	copia(ruta, original, sizeof ruta);
	guardada = E.version - 1;
	pon_titulo();
}

static void haz_luego(void)
{
	int l = luego;

	luego = L_NADA;
	if (l == L_SALIR)
		A.sale = 1;
	else if (l == L_NUEVO) {
		lam_doc *d = de_plantilla(plantilla_pedida);

		if (d)
			nuevo_doc(d);
	} else if (l == L_ABRIR) {
		static const char *const e[] = { "HPUB PUB", "" };

		o64_dialogo(0, "Abrir una publicación", "Publicaciones (HPUB, PUB)|Todos los archivos", e, ruta, 0, al_abrir);
	}
}

static void al_preguntar(int r)
{
	if (r == 0)
		guardar();
	else if (r == 1) {
		rec_quita();
		guardada = E.version;
		haz_luego();
	} else
		luego = L_NADA;
}

static void pide_dejar(int que)
{
	luego = que;
	if (E.version == guardada) {
		haz_luego();
		return;
	}
	ap_pregunta("Publicaciones", "¿Guardar los cambios de la publicación antes?", "&Guardar|&No guardar|Cancelar", al_preguntar);
}

static void pdf_a(const char *r)
{
	if (E.foto_pendiente)
		led_foto(&E);
	if (escribe_en(D, r, 1) == 0) {
		ap_avisa("Hecho el PDF: %s", sin_carpeta(r));
		dice("publica: pdf %s", r);
	}
}

static void al_pdf(const char *r, int tipo)
{
	char d[900], ext[8];

	extension(r, ext);
	if (!iguales(ext, "PDF")) {
		fmt(d, sizeof d, "%s.pdf", r);
		r = d;
	}
	pdf_a(r);
}

static void exporta_pdf(void)
{
	char r[900];

	if (!ruta[0]) {
		static const char *const e[] = { "PDF" };

		o64_dialogo(1, "Exportar a PDF", "PDF", e, "publicacion.pdf", 0, al_pdf);
		return;
	}
	o64_otra_ext(ruta, "pdf", r, sizeof r);
	pdf_a(r);
}

/* ---- los menús ---- */
static void menu_colores(int x, int y, u32 etiq, int con_ninguno)
{
	char t[900] = "";
	int i;

	if (con_ninguno)
		anade(t, "Sin color|-|", sizeof t);
	for (i = 0; i < N_COLORES; i++) {
		if (i)
			anade(t, "|", sizeof t);
		anade(t, colores[i].n, sizeof t);
	}
	so_menu(A.v, x, y, t, 0, etiq);
}

static void menu_de(int id)
{
	ui_boton *b = ui_cinta_boton(&A.cinta, id);
	int x = b ? b->x : ui_esc(40), y = b ? b->y + b->al : ui_esc(60), i;
	char t[1500] = "";

	switch (id) {
	case O_NUEVO:
		for (i = 0; i < N_PLANTILLAS; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, plantillas[i], sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_NUEVO);
		break;
	case O_FORMA:
		for (i = 0; i < LF_LINEA; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, lam_nombre_forma[i], sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_FORMA);
		break;
	case O_PAG_TAMANO:
		for (i = 0; i < NP(papeles); i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, papeles[i].n, sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_TAMANO);
		break;
	case O_LETRA: {
		const char *f[LETRAS_MAX];
		int n = letras_familias(f, LETRAS_MAX);

		for (i = 0; i < n; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, f[i], sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_LETRA);
		break;
	}
	case O_TAM: so_menu(A.v, x, y, "8|9|10|11|12|14|16|18|20|24|28|32|36|44|54|72|96|120", 0, M_TAM); break;
	case O_INTERLINEA: so_menu(A.v, x, y, "Sencillo|1,15|1,5|Doble", 0, M_INTER); break;
	case O_COLOR: menu_colores(x, y, M_COLOR, 0); break;
	case O_RELLENO: menu_colores(x, y, M_RELLENO, 1); break;
	case O_BORDE: menu_colores(x, y, M_BORDE, 1); break;
	case O_PAG_FONDO: menu_colores(x, y, M_FONDO, 0); break;
	}
}

static ui_control prop_c[6];
static ui_cuadro prop_q;
static void al_propiedades(int id)
{
	if (id != 10)
		return;
	copia(D->titulo, prop_c[1].valor, sizeof D->titulo);
	copia(D->autor, prop_c[3].valor, sizeof D->autor);
	led_cambio(&E, 0);
}

static void propiedades(void)
{
	memset(prop_c, 0, sizeof prop_c);
	prop_c[0] = (ui_control){ .tipo = UC_ROTULO, .x = ui_esc(16), .y = ui_esc(16), .rotulo = "&Título:" };
	prop_c[1] = (ui_control){ .tipo = UC_CAMPO, .id = 1, .x = ui_esc(100), .y = ui_esc(12), .an = ui_esc(320) };
	prop_c[2] = (ui_control){ .tipo = UC_ROTULO, .x = ui_esc(16), .y = ui_esc(56), .rotulo = "&Autor:" };
	prop_c[3] = (ui_control){ .tipo = UC_CAMPO, .id = 2, .x = ui_esc(100), .y = ui_esc(52), .an = ui_esc(320) };
	prop_c[4] = (ui_control){ .tipo = UC_BOTON, .id = 10, .x = ui_esc(220), .y = ui_esc(100), .an = ui_esc(96), .rotulo = "Aceptar", .principal = 1 };
	prop_c[5] = (ui_control){ .tipo = UC_BOTON, .id = 11, .x = ui_esc(324), .y = ui_esc(100), .an = ui_esc(96), .rotulo = "Cancelar", .cancela = 1 };
	copia(prop_c[1].valor, D->titulo, sizeof prop_c[1].valor);
	copia(prop_c[3].valor, D->autor, sizeof prop_c[3].valor);
	memset(&prop_q, 0, sizeof prop_q);
	prop_q.titulo = "Propiedades de la publicación";
	prop_q.an = ui_esc(440);
	prop_q.al = ui_esc(146);
	prop_q.c = prop_c;
	prop_q.n = 6;
	prop_q.foco = 1;
	ap_cuadro_abre(&prop_q, al_propiedades);
}

static void al_imagen(const char *r, int tipo)
{
	led_anade_imagen(&E, r);
	dice("publica: imagen %s", r);
}

/* enlazar: el marco elegido sigue en el que se pulse */
static void enlaza_con(lam_obj *a, lam_obj *b)
{
	lam_obj *r;
	int vueltas = 0;

	if (!a || !b || a == b || a->tipo != LO_TEXTO || b->tipo != LO_TEXTO) {
		ap_avisa("Se enlaza un marco de texto con otro marco de texto");
		return;
	}
	/* sin vueltas: b no puede llevar ya a a */
	for (r = b; r && vueltas++ < 500; r = lam_obj_id(D, r->sigue, NULL))
		if (r == a) {
			ap_avisa("Ese marco ya va antes en la cadena");
			return;
		}
	if (b->es_cola) {
		ap_avisa("Ese marco ya recibe el texto de otro");
		return;
	}
	/* lo que tuviera b, al final del texto de la cadena */
	if (b->texto && b->texto[0]) {
		lam_obj *c = a;
		int k, j;

		if (a->es_cola)
			for (k = 0; k < D->np; k++)
				for (j = 0; j < D->p[k].n; j++)
					if (D->p[k].o[j].texto && D->p[k].o[j].texto == a->src)
						c = &D->p[k].o[j];
		{
			char *t = malloc(strlen(c->texto ? c->texto : "") + strlen(b->texto) + 2);

			if (t) {
				strcpy(t, c->texto ? c->texto : "");
				if (t[0])
					strcat(t, "\n");
				strcat(t, b->texto);
				lam_obj_pon_texto(c, t);
				free(t);
			}
		}
		lam_obj_pon_texto(b, "");
	}
	b->sigue = a->sigue;	/* (si a seguía en otro, ahora b va en medio) */
	a->sigue = b->id;
	led_cambio(&E, 0);
	ap_avisa("Enlazados: lo que no quepa sigue en el marco elegido");
	dice("publica: enlazado %d con %d", a->id, b->id);
}

static void orden(int id)
{
	lam_obj *o = led_obj(&E);

	switch (id) {
	case O_NUEVO: case O_FORMA: case O_PAG_TAMANO: case O_LETRA: case O_TAM: case O_INTERLINEA: case O_COLOR: case O_RELLENO:
	case O_BORDE: case O_PAG_FONDO:
		menu_de(id);
		break;
	case O_ABRIR: pide_dejar(L_ABRIR); break;
	case O_GUARDAR: guardar(); break;
	case O_GUARDAR_COMO: guardar_como(); break;
	case O_PDF: exporta_pdf(); break;
	case O_IMPRIMIR: {
		char r[300];

#ifdef OFI_PENTIUM
		/* (sin impresoras aún: el PDF se queda, y o64_imprime dice dónde) */
		fmt(r, sizeof r, "%s\\IMPRIMIR.PDF", hoy_carpeta());
		pdf_a(r);
		o64_imprime(r, D->titulo[0] ? D->titulo : "Publicación");
		break;
#endif
		fmt(r, sizeof r, "/tmp/publica-%d.pdf", (int)getpid());
		pdf_a(r);
		o64_imprime(r, D->titulo[0] ? D->titulo : "Publicación");
		so_borra(r);	/* (auditoría 06/12/2026) como Pluma: antes se
				 * quedaba en /tmp */
		break;
	}
	case O_PROPIEDADES: propiedades(); break;
	case O_DESHACER: if (!led_deshacer(&E)) ap_avisa("No hay nada que deshacer"); break;
	case O_REHACER: if (!led_rehacer(&E)) ap_avisa("No hay nada que rehacer"); break;
	case O_CORTAR: led_copia(&E, 1); break;
	case O_COPIAR: led_copia(&E, 0); break;
	case O_PEGAR: led_pega(&E); break;
	case O_MAS: case O_MENOS:
		if (o)
			led_estilo(&E, LE_TAM, (int)(id == O_MAS ? o->tam * 1.15 + 1 : o->tam / 1.15));
		break;
	case O_NEGRITA: led_estilo(&E, LE_NEGRITA, -1); break;
	case O_CURSIVA: led_estilo(&E, LE_CURSIVA, -1); break;
	case O_SUBRAYADO: led_estilo(&E, LE_SUBRAYADO, -1); break;
	case O_IZQ: led_estilo(&E, LE_ALIN, LA_IZQ); break;
	case O_CENTRO: led_estilo(&E, LE_ALIN, LA_CENTRO); break;
	case O_DCHA: led_estilo(&E, LE_ALIN, LA_DCHA); break;
	case O_JUST: led_estilo(&E, LE_ALIN, LA_JUST); break;
	case O_VINETAS: led_estilo(&E, LE_VINETAS, -1); break;
	case O_ARRIBA: led_estilo(&E, LE_VALIN, LV_ARRIBA); break;
	case O_MEDIO: led_estilo(&E, LE_VALIN, LV_MEDIO); break;
	case O_ABAJO: led_estilo(&E, LE_VALIN, LV_ABAJO); break;
	case O_FRENTE: led_estilo(&E, LE_AL_FRENTE, 0); break;
	case O_FONDO: led_estilo(&E, LE_AL_FONDO, 0); break;
	case O_TEXTO: led_anade(&E, LO_TEXTO, 0); break;
	case O_LINEA: led_anade(&E, LO_FORMA, LF_LINEA); break;
	case O_IMAGEN: {
		static const char *const e[] = { "PNG JPG JPEG GIF BMP", "" };

		o64_dialogo(0, "Añadir una imagen", "Imágenes (PNG, JPG, GIF, BMP)|Todos los archivos", e, "", 0, al_imagen);
		break;
	}
	case O_ENLAZAR:
		if (!o || o->tipo != LO_TEXTO) {
			ap_avisa("Elija antes el marco de texto que tiene el texto");
			break;
		}
		enlazando = !enlazando;
		enlaza_desde = o->id;
		if (enlazando)
			ap_avisa("Haga clic en el marco donde sigue el texto (puede ser de otra página). Esc: dejarlo");
		E.edita = 0;
		break;
	case O_DESENLAZAR:
		if (o && o->sigue) {
			o->sigue = 0;
			led_cambio(&E, 0);
			ap_avisa("Desenlazado: el texto que no quepa ya no sigue en otro marco");
		}
		break;
	case O_COL1: case O_COL2: case O_COL3:
		if (o && o->tipo == LO_TEXTO) {
			o->columnas = id - O_COL1 + 1;
			led_cambio(&E, 0);
		}
		break;
	case O_PAG_NUEVA: {
		int k;

		if (E.foto_pendiente)
			led_foto(&E);
		k = lam_pag_nueva(D, E.pag + 1);
		if (k >= 0) {
			led_ir(&E, k);
			led_cambio(&E, 0);
		}
		break;
	}
	case O_PAG_DUPLICAR: {
		int k = lam_pag_duplica(D, E.pag);

		if (k >= 0) {
			led_ir(&E, k);
			led_cambio(&E, 0);
		}
		break;
	}
	case O_PAG_BORRAR:
		if (D->np > 1) {
			lam_pag_borra(D, E.pag);
			led_ir(&E, E.pag >= D->np ? D->np - 1 : E.pag);
			led_cambio(&E, 0);
		} else
			ap_avisa("La publicación tiene al menos una página");
		break;
	case O_PAG_ANTES:
	case O_PAG_DESPUES: {
		int a = E.pag + (id == O_PAG_ANTES ? -1 : 1);

		if (a >= 0 && a < D->np) {
			lam_pag_mueve(D, E.pag, a);
			E.pag = a;
			led_cambio(&E, 0);
		}
		break;
	}
	case O_GUIAS: E.opc = E.opc & LP_GUIAS ? 0 : (LP_GUIAS | LP_MARCOS); break;
	case O_GUIA_V:
		if (D->ngx < 16) {
			D->guia_x[D->ngx++] = D->an / 2;
			led_cambio(&E, 0);
			ap_avisa("Una guía en medio: arrástrela; fuera de la página, se quita");
		}
		break;
	case O_GUIA_H:
		if (D->ngy < 16) {
			D->guia_y[D->ngy++] = D->al / 2;
			led_cambio(&E, 0);
			ap_avisa("Una guía en medio: arrástrela; fuera de la página, se quita");
		}
		break;
	case O_AJUSTAR: E.zoom = 0; E.desp_y = 0; break;
	case O_ZOOM_MAS: E.zoom = E.zoom ? E.zoom * 5 / 4 : 125; if (E.zoom > 800) E.zoom = 800; break;
	case O_ZOOM_MENOS: E.zoom = E.zoom * 4 / 5; if (E.zoom <= 100) E.zoom = 0; break;
	default:
		if (!ap_orden_comun(id) && id == AP_AYUDA)
			ap_aviso_cuadro("Publicaciones",
					"Doble clic en un marco (o Intro) para escribir; Esc para dejar de escribir.\n"
					"Un texto largo en varios marcos: elija el primero, «Marcos» › «Enlazar con...» y haga clic en el siguiente (puede estar en otra página). Un marco con lo que no cabe lleva un cuadrito con «+» abajo a la derecha; uno que sigue en otro, un triángulo.\n"
					"Todo se pega a los márgenes, a las guías, a los pliegues y a los demás objetos (Ctrl al arrastrar: sin pegarse). Las guías se arrastran; fuera de la página, se quitan.\n"
					"Ctrl+U nueva, Ctrl+A abrir, Ctrl+G guardar, Ctrl+P imprimir, Ctrl+Z deshacer (sin límite), Ctrl+Y rehacer; Ctrl+N, Ctrl+K y Ctrl+S: negrita, cursiva y subrayado.\n"
					"Las tarjetas de visita salen en el PDF diez en cada A4, con las marcas de corte. Se guarda una copia sola a los pocos segundos de cada cambio: si se va la luz, al abrir se ofrece.");
		break;
	}
	A.sucio = 1;
	pon_titulo();
}

static void al_menu(const so_suceso *s)
{
	int i = s->opcion;
	lam_obj *o = led_obj(&E);

	if (i < 0)
		return;
	switch (s->etiqueta) {
	case M_NUEVO:
		if (i < N_PLANTILLAS) {
			plantilla_pedida = i;
			pide_dejar(L_NUEVO);
		}
		break;
	case M_FORMA:
		if (i < LF_LINEA)
			led_anade(&E, LO_FORMA, i);
		break;
	case M_TAMANO:
		if (i < NP(papeles)) {
			D->an = papeles[i].an;
			D->al = papeles[i].al;
			D->por_hoja = D->an < 300 && D->al < 300 ? 10 : 0;
			led_cambio(&E, 0);
			ap_avisa("Papel: %s", papeles[i].n);
		}
		break;
	case M_LETRA: {
		const char *f[LETRAS_MAX];
		int n = letras_familias(f, LETRAS_MAX);

		if (i < n)
			led_familia(&E, f[i]);
		break;
	}
	case M_TAM: {
		static const int t[] = { 8, 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 32, 36, 44, 54, 72, 96, 120 };

		if (i < NP(t))
			led_estilo(&E, LE_TAM, t[i]);
		break;
	}
	case M_INTER:
		if (o) {
			static const double v[] = { 1, 1.15, 1.5, 2 };

			o->interlinea = v[i & 3];
			led_cambio(&E, 0);
		}
		break;
	case M_COLOR:
		if (i < N_COLORES)
			led_estilo(&E, LE_COLOR, (int)colores[i].c);
		break;
	case M_RELLENO:
	case M_BORDE:
		if (!o)
			break;
		if (i == 0)
			led_estilo(&E, s->etiqueta == M_RELLENO ? LE_SIN_RELLENO : LE_GROSOR, 0);
		else if (i >= 2 && i - 2 < N_COLORES)
			led_estilo(&E, s->etiqueta == M_RELLENO ? LE_RELLENO : LE_BORDE, (int)colores[i - 2].c);
		break;
	case M_FONDO:
		if (i < N_COLORES) {
			D->p[E.pag].fondo = D->p[E.pag].fondo2 = colores[i].c;
			D->p[E.pag].degradado = 0;
			led_cambio(&E, 0);
		}
		break;
	case AP_ETIQ_FUERA:
		if (i < 64) {
			ui_pestana *pe = &A.cinta.p[A.cinta.activa];
			int k = A.fuera_orden[i];

			if (k >= 0 && k < pe->n)
				orden(pe->b[k].id);
		}
		break;
	case AP_ETIQ_MENU:
		if (i == 0)
			ap_acerca("Carteles, panfletos, dípticos, trípticos y tarjetas de " OFI_OFICINA ": plantillas, marcos de texto enlazados y en columnas, guías, imágenes y formas, y el PDF para imprimir.");
		break;
	}
	A.sucio = 1;
	pon_titulo();
}

/* ---- pintar ---- */
static void cinta_estado(void)
{
	lam_obj *o = led_obj(&E);
	ui_boton *b;
	static char t_tam[16];

	ap_cinta_estado();
#define PON(id, campo, v) do { if ((b = ui_cinta_boton(&A.cinta, id))) b->campo = (v); } while (0)
	PON(O_NEGRITA, activo, o && o->negrita);
	PON(O_CURSIVA, activo, o && o->cursiva);
	PON(O_SUBRAYADO, activo, o && o->subrayado);
	PON(O_IZQ, activo, o && o->alin == LA_IZQ);
	PON(O_CENTRO, activo, o && o->alin == LA_CENTRO);
	PON(O_DCHA, activo, o && o->alin == LA_DCHA);
	PON(O_JUST, activo, o && o->alin == LA_JUST);
	PON(O_VINETAS, activo, o && o->vinetas);
	PON(O_ENLAZAR, activo, enlazando);
	PON(O_DESENLAZAR, apagado, !o || !o->sigue);
	PON(O_COL1, activo, o && o->tipo == LO_TEXTO && o->columnas <= 1);
	PON(O_COL2, activo, o && o->tipo == LO_TEXTO && o->columnas == 2);
	PON(O_COL3, activo, o && o->tipo == LO_TEXTO && o->columnas == 3);
	PON(O_GUIAS, activo, (E.opc & LP_GUIAS) != 0);
	PON(O_DESHACER, apagado, !o64_pila_puede_atras(&E.pila) && !E.foto_pendiente);
	PON(O_REHACER, apagado, !o64_pila_puede_adelante(&E.pila));
	PON(O_PAG_BORRAR, apagado, D->np <= 1);
	PON(O_COLOR, color, o ? o->color : 0);
	PON(O_RELLENO, color, o && o->con_relleno ? o->relleno : 0xFFFFFF);
	PON(O_BORDE, color, o && o->grosor > 0 ? o->borde : 0xFFFFFF);
	if ((b = ui_cinta_boton(&A.cinta, O_LETRA))) {
		copia(b->texto, o ? o->familia : "Letra", sizeof b->texto);
		b->ancho = ui_esc(150);
	}
	if ((b = ui_cinta_boton(&A.cinta, O_TAM))) {
		if (o)
			fmt(t_tam, sizeof t_tam, "%d", (int)(o->tam + 0.5));
		copia(b->texto, o ? t_tam : "—", sizeof b->texto);
		b->ancho = ui_esc(54);
	}
#undef PON
}

static int mini_en(int x, int y)
{
	int k;

	if (x < 0 || x >= mini_an)
		return -1;
	for (k = mini_primera; k < D->np; k++) {
		int yy = vista_y + ui_esc(12) + (k - mini_primera) * mini_alto;

		if (y >= yy - ui_esc(6) && y < yy + mini_alto - ui_esc(6))
			return k;
	}
	return -1;
}

static void pinta(void)
{
	lienzo *l = &A.l;
	char est[300];
	int hc, k, mx, an, al;

	cinta_estado();
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo);
	hc = ap_cinta_pinta();
	{
		static int antes = -1, antes_an = -1;
		ui_pestana *pe = &A.cinta.p[A.cinta.activa];

		if (antes != A.cinta.activa || antes_an != l->an) {
			char t[1500];
			int i;

			antes = A.cinta.activa;
			antes_an = l->an;
			fmt(t, sizeof t, "publica: botones:");
			for (i = 0; i < pe->n; i++)
				if (pe->b[i].tipo != UB_SEPARA && pe->b[i].an > 0) {
					char u[40];

					fmt(u, sizeof u, " %d=%d,%d", pe->b[i].id, pe->b[i].x + pe->b[i].an / 2, pe->b[i].y + pe->b[i].al / 2);
					anade(t, u, sizeof t);
				}
			dice("%s", t);
		}
	}
	vista_y = hc;
	vista_al = l->al - hc - ap_estado_alto();
	/* las páginas, a la izquierda */
	mini_an = ui_esc(170);
	if (mini_an > l->an / 4)
		mini_an = l->an / 4;
	mx = ui_esc(34);
	an = mini_an - mx - ui_esc(14);
	al = (int)(an * D->al / D->an);
	if (al > ui_esc(200)) {
		al = ui_esc(200);
		an = (int)(al * D->an / D->al);
	}
	mini_alto = al + ui_esc(16);
	lz_rect(l, 0, vista_y, mini_an, vista_al, ui_t->fondo);
	lz_raya_v(l, mini_an - 1, vista_y, vista_al, ui_t->raya);
	lz_recorte(l, 0, vista_y, mini_an - 1, vista_al);
	if (E.pag < mini_primera)
		mini_primera = E.pag;
	while (mini_primera < E.pag && vista_y + ui_esc(12) + (E.pag - mini_primera + 1) * mini_alto > vista_y + vista_al)
		mini_primera++;
	for (k = mini_primera; k < D->np; k++) {
		int y = vista_y + ui_esc(12) + (k - mini_primera) * mini_alto, g = ui_esc(3);
		char n[16];

		if (y > vista_y + vista_al)
			break;
		if (k == E.pag)
			lz_marco_grueso(l, mx - g - 2, y - g - 2, an + 2 * g + 4, al + 2 * g + 4, g, ui_t->acento);
		lam_pinta(D, k, l, mx, y, an / D->an, 0);
		lz_marco(l, mx, y, an, al, ui_t->raya);
		fmt(n, sizeof n, "%d", k + 1);
		if (k == E.pag)
			lz_ui_negrita(l, mx - lz_ui_ancho_negrita(n) - ui_esc(8), y + lz_ui_base(), n, ui_t->tinta);
		else
			lz_ui(l, mx - lz_ui_ancho(n) - ui_esc(8), y + lz_ui_base(), n, ui_t->tinta_gris);
	}
	lz_sin_recorte(l);
	led_vista(&E, mini_an, vista_y, l->an - mini_an, vista_al);
	{
		static int vx = -1, vy = -1, va = -1;

		if (vx != E.ox || vy != E.oy || va != (int)(E.esc * 10000)) {
			vx = E.ox;
			vy = E.oy;
			va = (int)(E.esc * 10000);
			dice("publica: vista %d %d %d", E.ox, E.oy, va);
		}
	}
	led_pinta(&E, l);
	{
		lam_obj *o = led_obj(&E);
		int desb = 0, j;

		for (j = 0; j < D->p[E.pag].n; j++)
			desb |= D->p[E.pag].o[j].desborda;
		fmt(est, sizeof est, "Página %d de %d · %d × %d mm%s%s%s|%s", E.pag + 1, D->np, (int)(D->an * 25.4 / 72 + 0.5), (int)(D->al * 25.4 / 72 + 0.5),
		    D->pliegues ? (D->pliegues == 1 ? " · díptico" : " · tríptico") : "", desb ? " · hay texto que no cabe (el «+»)" : "",
		    enlazando ? " · ENLAZANDO: haga clic en el marco siguiente" : o && o->sigue ? " · el texto sigue en otro marco" : "",
		    E.version == guardada ? "Guardado" : "Sin guardar");
	}
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- el ratón y el teclado ---- */
static void raton(const so_suceso *s)
{
	int id;

	if (ap_raton_cinta(s, &id)) {
		if (id >= 0 && id != AP_PESTANA)
			orden(id);
		return;
	}
	if (s->x < mini_an && s->y >= vista_y) {
		int k = mini_en(s->x, s->y);

		if (s->clase == SO_BAJA && k >= 0) {
			int sel_antes = E.sel, pag_antes = E.pag;

			led_ir(&E, k);
			/* (enlazando: el elegido de la otra página sigue elegido) */
			if (enlazando) {
				E.sel = -1;
				dice("publica: enlazando desde la página %d (objeto %d)", pag_antes + 1, sel_antes);
			}
		} else if (s->clase == SO_RUEDA) {
			mini_primera -= s->pasos;
			if (mini_primera > D->np - 1)
				mini_primera = D->np - 1;
			if (mini_primera < 0)
				mini_primera = 0;
		}
		A.sucio = 1;
		return;
	}
	if (enlazando && s->clase == SO_BAJA) {
		/* el marco pulsado es el siguiente de la cadena */
		int i;
		lam_pag *p = &D->p[E.pag];

		for (i = p->n - 1; i >= 0; i--) {
			lam_obj *o = &p->o[i];
			int x = E.ox + (int)(o->x * E.esc), y = E.oy + (int)(o->y * E.esc);

			if (s->x >= x && s->x < x + (int)(o->an * E.esc) && s->y >= y && s->y < y + (int)(o->al * E.esc))
				break;
		}
		if (i >= 0) {
			lam_obj *a = lam_obj_id(D, enlaza_desde, NULL);

			enlaza_con(a, &D->p[E.pag].o[i]);
			E.sel = i;
		}
		enlazando = 0;
		A.sucio = 1;
		return;
	}
	if (led_raton(&E, s)) {
		if (s->clase == SO_BAJA || s->clase == SO_SUBE)
			led_dice(&E, "publica");
		A.sucio = 1;
	}
}

static void tecla(const so_suceso *s)
{
	u32 t = s->tecla;
	int ctrl = (s->mods & SO_CON_CONTROL) != 0, mayus = (s->mods & SO_CON_MAYUS) != 0;

	if (ap_tecla_cinta(s)) {
		A.sucio = 1;
		return;
	}
	if (enlazando && t == SO_ESC) {
		enlazando = 0;
		ap_avisa("Sin enlazar");
		A.sucio = 1;
		return;
	}
	if (t == SO_T_F1) {
		orden(AP_AYUDA);
		return;
	}
	if (ctrl) {
		switch (t) {
		case 21: orden(O_NUEVO); return;
		case 1: orden(O_ABRIR); return;
		case 7: orden(mayus ? O_GUARDAR_COMO : O_GUARDAR); return;
		case 16: orden(O_IMPRIMIR); return;
		case 26: orden(O_DESHACER); return;
		case 25: orden(O_REHACER); return;
		}
	}
	if (led_tecla(&E, s)) {
		A.sucio = 1;
		return;
	}
	if (!led_obj(&E) && (t == SO_T_AV_PAG || t == SO_T_RE_PAG)) {
		led_ir(&E, E.pag + (t == SO_T_AV_PAG ? 1 : -1));
		A.sucio = 1;
	}
}

/* ---- sin ventana ---- */
static int sin_ventana(const char *args)
{
	char a0[64], a1[900], a2[900], a3[64], a4[64];
	u32 n;
	u8 *dt;
	const char *e = "";
	lam_doc *d;

	if (!o64_arg(args, 0, a0, sizeof a0) || strncmp(a0, "--", 2))
		return -1;
	letras_inicia();
	o64_letras();
	if (!strcmp(a0, "--plantilla") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2)) {
		char ext[8];

		d = de_plantilla(atoi(a1) % N_PLANTILLAS);
		extension(a2, ext);
		if (!d || escribe_en(d, a2, iguales(ext, "PDF"))) {
			fprintf(stderr, "publica: no se puede escribir %s\n", a2);
			return 1;
		}
		printf("plantilla %s: %d páginas\n", plantillas[atoi(a1) % N_PLANTILLAS], d->np);
		lam_suelta(d);
		return 0;
	}
	if (!o64_arg(args, 1, a1, sizeof a1)) {
		fprintf(stderr, "uso: PUBLICA --plantilla N SALIDA | --convierte ENTRADA SALIDA.pdf | --vuelca ARCHIVO | --pinta ARCHIVO N SALIDA.ppm ANCHO\n");
		return 2;
	}
	dt = o64_lee(a1, &n, 256u * 1024 * 1024);
	if (!dt) {
		fprintf(stderr, "publica: no se puede leer %s\n", a1);
		return 1;
	}
	d = lam_es_386(dt, n) ? lam_lee_386(dt, n, &e) : lam_lee(dt, n, &e);
	so_suelta(dt);
	if (!d) {
		fprintf(stderr, "publica: %s: %s\n", a1, e);
		return 1;
	}
	lam_reparte(d);
	if (!strcmp(a0, "--vuelca")) {
		bufer b = { 0 };

		lam_vuelca(d, &b);
		fwrite(b.d, 1, b.n, stdout);
		buf_suelta(&b);
	} else if (!strcmp(a0, "--convierte") && o64_arg(args, 2, a2, sizeof a2)) {
		char ext[8];

		extension(a2, ext);
		if (escribe_en(d, a2, iguales(ext, "PDF"))) {
			fprintf(stderr, "publica: no se puede escribir %s\n", a2);
			return 1;
		}
		printf("convertido: %s -> %s (%d páginas)\n", a1, a2, d->np);
	} else if (!strcmp(a0, "--pinta") && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3) && o64_arg(args, 4, a4, sizeof a4)) {
		lienzo l;
		int k = atoi(a2) - 1, an = atoi(a4), x, y;
		FILE *f;

		if (an < 16 || an > 8000 || k < 0 || k >= d->np || !lz_nuevo(&l, an, (int)(an * d->al / d->an))) {
			fprintf(stderr, "publica: --pinta: mal\n");
			return 2;
		}
		lam_pinta(d, k, &l, 0, 0, an / d->an, 0);
		f = fopen(a3, "wb");
		if (f) {
			fprintf(f, "P6\n%d %d\n255\n", l.an, l.al);
			for (y = 0; y < l.al; y++)
				for (x = 0; x < l.an; x++) {
					u32 c = l.p[y * l.paso + x];

					fputc((c >> 16) & 255, f);
					fputc((c >> 8) & 255, f);
					fputc(c & 255, f);
				}
			fclose(f);
		}
		lz_suelta(&l);
	} else {
		fprintf(stderr, "publica: ¿%s?\n", a0);
		return 2;
	}
	lam_suelta(d);
	return 0;
}

int ofi_principal(const char *args)
{
	so_suceso s;
	char a[900];
	int n, r;

	r = sin_ventana(args);
	if (r >= 0)
		return r;
	ap_mira_args(args);
	n = 0;
#ifdef OFI_CLASICA
	n = NP(rapidos);
#else
	while (rapidos[n].id)
		n++;
#endif
	n = ap_rapidos(rapidos, n);
	if (!ap_inicia("publica", "Publicaciones", 1180, 760))
		return 1;
	o64_letras();
	so_maximiza(A.v);
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = NP(pestanas);
	A.cinta.activa = 1;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.menu = "Acerca de Publicaciones";
	D = de_plantilla(0);
	if (!D)
		return 1;
	led_inicia(&E, D);
	guardada = E.version;
	if (o64_arg(args, 0, a, sizeof a))
		abre(a);
	else
		o64_ofrece_recuperar("HPUB", abre_copia);
	pon_titulo();
	dice("publica: lista (%dx%d), tema %s, %d páginas", A.l.an, A.l.al, ui_t->nombre, D->np);
	while (!A.sale) {
		u32 ms = 0, m2;

		if (E.foto_pendiente) {
			u32 pasado = (so_tics() - E.t_cambio) * 1000 / (so_hz() ? so_hz() : 1);

			if (pasado >= 1000)
				led_foto(&E);
			else
				ms = 1000 - pasado;
		}
		m2 = o64_auto(E.version, guardada, "HPUB", escribe_copia, ruta, 0, ruta[0] ? sin_carpeta(ruta) : "");
		if (m2 && (!ms || m2 < ms))
			ms = m2;
		if (!ap_espera(&s, ms)) {
			if (A.sucio)
				pinta();
			continue;
		}
		if (ap_cuadro_suceso(&s)) {
			if (A.al_cambiar)
				A.al_cambiar();
			continue;
		}
#ifdef OFI_CLASICA
		if (ap_menu_suceso(&s))
			continue;
#endif
		switch (s.clase) {
		case SO_TECLA: tecla(&s); break;
		case SO_BAJA:
		case SO_SUBE:
		case SO_MUEVE:
		case SO_RUEDA: raton(&s); break;
		case SO_MENU: al_menu(&s); break;
		case SO_TAMANO: ap_tamano(s.x, s.y); break;
		case SO_SALE:
			A.c_encima = A.c_encima_p = A.c_encima_r = -1;
			A.ayuda_encima = NULL;
			A.sucio = 1;
			break;
		case SO_FOCO: A.sucio = 1; break;
		case SO_CERRAR: pide_dejar(L_SALIR); break;
		}
		pon_titulo();
	}
	if (E.version == guardada)
		rec_quita();
	dice("publica: adiós");
	ap_fin();
	return 0;
}
