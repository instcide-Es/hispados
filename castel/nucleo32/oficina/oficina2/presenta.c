/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/presenta.c - PRESENTACIONES, las
 * diapositivas de la Oficina 64 (docs/64/HISPA-64.md, «La Oficina 64,
 * tanda 3»): plantillas y temas, cuadros de texto con viñetas y niveles,
 * imágenes, formas, transiciones, el pase a pantalla completa (con la vista
 * del orador: la diapositiva, la siguiente, las notas y el reloj), el
 * clasificador, las notas del orador, .HPRE (el propio), .ODP y .PPTX, el
 * PDF (y con las notas) e imprimir; deshacer sin límite, el guardado
 * automático y recuperar, el tema claro u oscuro y la letra a la escala.
 *
 * Sin ventana (las pruebas): PRESENTA --convierte ENTRADA SALIDA [--notas],
 * --vuelca ARCHIVO, --plantilla N SALIDA, --pinta ARCHIVO N SALIDA.ppm ANCHO.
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

const char ofi_programa[] = "PRESENTA";

/* ---- el estado ---- */
static lam_doc *D;
static lam_ed E;
static char ruta[900];
static int formato = LFMT_PROPIO;
static int viejo;		/* se abrió de un formato de una gama de antes (RETRO_*; 0 no) */
static char ruta_vieja[900];	/* el original, que no se toca */
static u32 guardada;
enum { V_NORMAL, V_CLASIFICADOR, V_PASE };
static int vista = V_NORMAL, con_notas = 1;
/* el pase */
static int pase_pag, orador, pase_negro;
static u64 pase_desde;
static char pase_num[8];
/* las miniaturas */
static int mini_an, mini_primera, mini_alto;
static int mini_arrastra = -1, mini_a = -1;
/* las notas */
static int notas_y, notas_al, notas_foco;
static u32 notas_cur;
/* la vista */
static int vista_y, vista_al;
/* lo que hacer tras guardar (salir, abrir otro...) */
static int luego;
enum { L_NADA, L_SALIR, L_NUEVO, L_ABRIR };

/* las órdenes */
enum {
	O_NUEVO = 100, O_ABRIR, O_GUARDAR, O_GUARDAR_COMO, O_PDF, O_PDF_NOTAS, O_IMPRIMIR, O_PROPIEDADES,
	O_NUEVA_DIAPO, O_DUPLICAR_DIAPO, O_BORRAR_DIAPO, O_OCULTAR, O_SUBIR, O_BAJAR,
	O_DESHACER, O_REHACER, O_CORTAR, O_COPIAR, O_PEGAR,
	O_LETRA, O_TAM, O_MAS, O_MENOS, O_NEGRITA, O_CURSIVA, O_SUBRAYADO, O_COLOR,
	O_IZQ, O_CENTRO, O_DCHA, O_JUST, O_VINETAS, O_NIVEL_MAS, O_NIVEL_MENOS,
	O_TEXTO, O_IMAGEN, O_FORMA, O_LINEA, O_RELLENO, O_BORDE, O_FRENTE, O_FONDO, O_ARRIBA, O_MEDIO, O_ABAJO,
	O_TEMA, O_DISPOSICION, O_FONDO_DIAPO, O_TAMANO, O_IMG_FONDO,
	O_TRANS0, O_TRANS1, O_TRANS2, O_TRANS3, O_TRANS4, O_TRANS_TODAS, O_PROBAR_TRANS,
	O_PASE, O_PASE_AQUI, O_ORADOR, O_CLASIFICADOR, O_NORMAL, O_NOTAS, O_AJUSTAR, O_ZOOM_MAS, O_ZOOM_MENOS,
};
/* las etiquetas de los menús */
enum { M_LETRA = 0x5101, M_TAM, M_COLOR, M_RELLENO, M_BORDE, M_FORMA, M_TEMA, M_DISPOSICION, M_FONDO, M_TAMANO, M_NUEVO, M_DERECHO };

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
	M(O_PDF, UB_BOTON, "Exportar a PDF"), M(O_PDF_NOTAS, UB_BOTON, "Exportar a PDF con las notas del orador"),
	M(O_IMPRIMIR, UB_BOTON, "Imprimir... (Ctrl+P)"), S, M(O_PROPIEDADES, UB_BOTON, "Propiedades..."), S, M(AP_SALIR, UB_BOTON, "Salir"),
};
static ui_boton m_edicion[] = {
	M(O_DESHACER, UB_BOTON, "Deshacer (Ctrl+Z)"), M(O_REHACER, UB_BOTON, "Rehacer (Ctrl+Y)"), S,
	M(O_CORTAR, UB_BOTON, "Cortar (Ctrl+X)"), M(O_COPIAR, UB_BOTON, "Copiar (Ctrl+C)"), M(O_PEGAR, UB_BOTON, "Pegar (Ctrl+V)"), S,
	M(O_DUPLICAR_DIAPO, UB_BOTON, "Duplicar la diapositiva"), M(O_BORRAR_DIAPO, UB_BOTON, "Borrar la diapositiva"),
};
static ui_boton m_ver[] = {
	M(O_NORMAL, UB_CONMUTA, "Normal"), M(O_CLASIFICADOR, UB_CONMUTA, "Clasificador de diapositivas"),
	M(O_NOTAS, UB_CONMUTA, "Notas del orador"), S, M(O_AJUSTAR, UB_BOTON, "Ajustar a la ventana"),
	M(O_ZOOM_MAS, UB_BOTON, "Acercar (Ctrl+rueda)"), M(O_ZOOM_MENOS, UB_BOTON, "Alejar (Ctrl+rueda)"),
};
static ui_boton m_insertar[] = {
	M(O_NUEVA_DIAPO, UB_MENU, "Diapositiva nueva... (Ctrl+M)"), S, M(O_TEXTO, UB_BOTON, "Cuadro de texto"),
	M(O_IMAGEN, UB_BOTON, "Imagen..."), M(O_FORMA, UB_MENU, "Forma..."), M(O_LINEA, UB_BOTON, "Línea"),
};
static ui_boton m_formato[] = {
	M(O_LETRA, UB_LISTA, "Letra..."), M(O_TAM, UB_LISTA, "Tamaño..."), M(O_MAS, UB_BOTON, "Letra más grande"),
	M(O_MENOS, UB_BOTON, "Letra más pequeña"), M(O_COLOR, UB_COLOR, "Color de la letra..."), S,
	M(O_NEGRITA, UB_CONMUTA, "Negrita (Ctrl+N)"), M(O_CURSIVA, UB_CONMUTA, "Cursiva (Ctrl+K)"), M(O_SUBRAYADO, UB_CONMUTA, "Subrayado (Ctrl+S)"), S,
	M(O_IZQ, UB_CONMUTA, "Alinear a la izquierda (Ctrl+Q)"), M(O_CENTRO, UB_CONMUTA, "Centrar (Ctrl+T)"),
	M(O_DCHA, UB_CONMUTA, "Alinear a la derecha (Ctrl+D)"), M(O_JUST, UB_CONMUTA, "Justificar (Ctrl+J)"), S,
	M(O_VINETAS, UB_CONMUTA, "Viñetas"), M(O_NIVEL_MAS, UB_BOTON, "Un nivel más (Tab)"), M(O_NIVEL_MENOS, UB_BOTON, "Un nivel menos (Mayús+Tab)"),
};
/* (lo de la forma o el cuadro elegido: aparte, que a 800 x 600 el de Formato no cabe entero) */
static ui_boton m_objeto[] = {
	M(O_RELLENO, UB_COLOR, "Relleno..."), M(O_BORDE, UB_COLOR, "Borde..."), S,
	M(O_ARRIBA, UB_BOTON, "Texto arriba en el cuadro"), M(O_MEDIO, UB_BOTON, "Texto en medio del cuadro"), M(O_ABAJO, UB_BOTON, "Texto abajo en el cuadro"), S,
	M(O_FRENTE, UB_BOTON, "Traer al frente"), M(O_FONDO, UB_BOTON, "Enviar al fondo"),
};
static ui_boton m_diapo[] = {
	M(O_TEMA, UB_MENU, "Tema..."), M(O_DISPOSICION, UB_MENU, "Disposición..."), M(O_FONDO_DIAPO, UB_MENU, "Fondo..."),
	M(O_IMG_FONDO, UB_BOTON, "Imagen de fondo..."), M(O_TAMANO, UB_MENU, "Tamaño de las diapositivas..."), S,
	M(O_OCULTAR, UB_CONMUTA, "Ocultar en el pase"), M(O_SUBIR, UB_BOTON, "Un puesto antes (Ctrl+Re Pág)"),
	M(O_BAJAR, UB_BOTON, "Un puesto después (Ctrl+Av Pág)"),
};
static ui_boton m_presentacion[] = {
	M(O_PASE, UB_BOTON, "Pase desde el principio (F5)"), M(O_PASE_AQUI, UB_BOTON, "Pase desde esta diapositiva (Mayús+F5)"),
	M(O_ORADOR, UB_CONMUTA, "Con la vista del orador"), S,
	M(O_TRANS0, UB_CONMUTA, "Sin transición"), M(O_TRANS1, UB_CONMUTA, "Transición: fundido"), M(O_TRANS2, UB_CONMUTA, "Transición: deslizar"),
	M(O_TRANS3, UB_CONMUTA, "Transición: cortina"), M(O_TRANS4, UB_CONMUTA, "Transición: acercar"), S,
	M(O_TRANS_TODAS, UB_BOTON, "Esta transición, a todas"), M(O_PROBAR_TRANS, UB_BOTON, "Probar la transición"),
};
static ui_boton m_ayuda[] = {
	M(AP_AYUDA, UB_BOTON, "Ayuda: las teclas (F1)"), S, M(AP_OPCION + 0, UB_BOTON, "Acerca de Presentaciones"),
};
#undef M
static ui_pestana pestanas[] = {
	{ "&Archivo", m_archivo, NP(m_archivo) }, { "&Edición", m_edicion, NP(m_edicion) }, { "&Ver", m_ver, NP(m_ver) },
	{ "&Insertar", m_insertar, NP(m_insertar) }, { "&Formato", m_formato, NP(m_formato) }, { "&Objeto", m_objeto, NP(m_objeto) },
	{ "&Diapositiva", m_diapo, NP(m_diapo) }, { "&Presentación", m_presentacion, NP(m_presentacion) }, { "&?", m_ayuda, NP(m_ayuda) },
};
/* las barras de herramientas (como Pluma: la de siempre y, debajo, la de formato) */
static ui_boton rapidos[] = {
	B(O_NUEVO, UB_MENU, IC_NUEVO, "Una presentación nueva, de una plantilla (Ctrl+U)", NULL),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una presentación: .HPRE, .ODP o .PPTX (Ctrl+A)", NULL),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL), S,
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P)", NULL),
	B(O_PDF, UB_BOTON, IC_PDF, "Exportar a PDF: una diapositiva por página", NULL), S,
	B(O_CORTAR, UB_BOTON, IC_CORTAR, "Cortar (Ctrl+X)", NULL), B(O_COPIAR, UB_BOTON, IC_COPIAR, "Copiar (Ctrl+C)", NULL),
	B(O_PEGAR, UB_BOTON, IC_PEGAR, "Pegar (Ctrl+V)", NULL), S,
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite", NULL), B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL), S,
	B(O_IMAGEN, UB_BOTON, IC_IMAGEN, "Una imagen (PNG, JPG, GIF, BMP)", NULL), B(O_RELLENO, UB_COLOR, IC_RELLENO, "El relleno de lo elegido", NULL),
	B(O_BORDE, UB_COLOR, IC_BORDES, "El borde de lo elegido", NULL), S,
	B(O_PASE, UB_BOTON, IC_NADA, "El pase desde el principio (F5)", "\xe2\x96\xb6 Pase"),
	{ .id = AP_FILA, .tipo = UB_SEPARA },
	B(O_LETRA, UB_LISTA, IC_NADA, "La letra", NULL), B(O_TAM, UB_LISTA, IC_NADA, "El tamaño de la letra", NULL),
	B(O_NEGRITA, UB_CONMUTA, IC_NEGRITA, "Negrita (Ctrl+N)", NULL), B(O_CURSIVA, UB_CONMUTA, IC_CURSIVA, "Cursiva (Ctrl+K)", NULL),
	B(O_SUBRAYADO, UB_CONMUTA, IC_SUBRAYADO, "Subrayado (Ctrl+S)", NULL), B(O_COLOR, UB_COLOR, IC_COLOR_LETRA, "El color de la letra", NULL), S,
	B(O_IZQ, UB_CONMUTA, IC_IZQUIERDA, "A la izquierda (Ctrl+Q)", NULL), B(O_CENTRO, UB_CONMUTA, IC_CENTRO, "Centrado (Ctrl+T)", NULL),
	B(O_DCHA, UB_CONMUTA, IC_DERECHA, "A la derecha (Ctrl+D)", NULL), B(O_JUST, UB_CONMUTA, IC_JUSTIFICADO, "Justificado (Ctrl+J)", NULL),
	B(O_VINETAS, UB_CONMUTA, IC_VINETAS, "Viñetas", NULL), B(O_NIVEL_MENOS, UB_BOTON, IC_SANGRIA_MENOS, "Un nivel menos (Mayús+Tab)", NULL),
	B(O_NIVEL_MAS, UB_BOTON, IC_SANGRIA_MAS, "Un nivel más (Tab al principio del párrafo)", NULL),
};
#else
static ui_boton c_archivo[] = {
	B(O_NUEVO, UB_MENU, IC_NUEVO, "Una presentación nueva, de una plantilla (Ctrl+U)", "Nueva"),
	B(O_ABRIR, UB_BOTON, IC_ABRIR, "Abrir una presentación: .HPRE, .ODP o .PPTX (Ctrl+A)", "Abrir"),
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", "Guardar"),
	B(O_GUARDAR_COMO, UB_BOTON, IC_NADA, "Guardar con otro nombre o en otro formato (.HPRE, .ODP, .PPTX)", "Guardar como"),
	S,
	B(O_PDF, UB_BOTON, IC_PDF, "Exportar a PDF: una diapositiva por página", "PDF"),
	B(O_PDF_NOTAS, UB_BOTON, IC_PDF, "Exportar a PDF con las notas del orador (A4, una por hoja)", "PDF con notas"),
	B(O_IMPRIMIR, UB_BOTON, IC_IMPRIMIR, "Imprimir (Ctrl+P)", "Imprimir"),
	S,
	B(O_PROPIEDADES, UB_BOTON, IC_NADA, "El título y el autor (van en el PDF)", "Propiedades"),
};
static ui_boton c_inicio[] = {
	B(O_NUEVA_DIAPO, UB_MENU, IC_NUEVO, "Una diapositiva nueva, con su disposición (Ctrl+M)", "Nueva diapositiva"),
	B(O_DUPLICAR_DIAPO, UB_BOTON, IC_COPIAR, "Duplicar la diapositiva", "Duplicar"),
	B(O_BORRAR_DIAPO, UB_BOTON, IC_NADA, "Borrar la diapositiva", "Borrar"),
	S,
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
	B(O_NIVEL_MENOS, UB_BOTON, IC_SANGRIA_MENOS, "Un nivel menos (Mayús+Tab)", NULL),
	B(O_NIVEL_MAS, UB_BOTON, IC_SANGRIA_MAS, "Un nivel más (Tab al principio del párrafo)", NULL),
};
static ui_boton c_anadir[] = {
	B(O_TEXTO, UB_BOTON, IC_NADA, "Un cuadro de texto", "Cuadro de texto"),
	B(O_IMAGEN, UB_BOTON, IC_IMAGEN, "Una imagen (PNG, JPG, GIF, BMP)", "Imagen"),
	B(O_FORMA, UB_MENU, IC_NADA, "Una forma: rectángulo, elipse, flecha, estrella...", "Forma"),
	B(O_LINEA, UB_BOTON, IC_NADA, "Una línea", "Línea"),
	S,
	B(O_RELLENO, UB_COLOR, IC_RELLENO, "El relleno de lo elegido", "Relleno"),
	B(O_BORDE, UB_COLOR, IC_BORDES, "El borde de lo elegido", "Borde"),
	S,
	B(O_ARRIBA, UB_BOTON, IC_NADA, "El texto, arriba en su cuadro", "Arriba"),
	B(O_MEDIO, UB_BOTON, IC_NADA, "El texto, en medio de su cuadro", "En medio"),
	B(O_ABAJO, UB_BOTON, IC_NADA, "El texto, abajo en su cuadro", "Abajo"),
	S,
	B(O_FRENTE, UB_BOTON, IC_NADA, "Lo elegido, delante de todo", "Al frente"),
	B(O_FONDO, UB_BOTON, IC_NADA, "Lo elegido, detrás de todo", "Al fondo"),
};
static ui_boton c_diseno[] = {
	B(O_TEMA, UB_MENU, IC_NADA, "El tema: los colores y las letras de toda la presentación", "Tema"),
	B(O_DISPOSICION, UB_MENU, IC_NADA, "Los cuadros de la diapositiva (título, contenido, dos columnas...)", "Disposición"),
	B(O_FONDO_DIAPO, UB_MENU, IC_RELLENO, "El fondo de esta diapositiva", "Fondo"),
	B(O_IMG_FONDO, UB_BOTON, IC_IMAGEN, "Una imagen de fondo para esta diapositiva", "Imagen de fondo"),
	B(O_TAMANO, UB_MENU, IC_NADA, "El tamaño de las diapositivas: 16:9 o 4:3", "Tamaño"),
};
static ui_boton c_trans[] = {
	B(O_TRANS0, UB_CONMUTA, IC_NADA, "Sin transición", "Ninguna"),
	B(O_TRANS1, UB_CONMUTA, IC_NADA, "La diapositiva aparece poco a poco", "Fundido"),
	B(O_TRANS2, UB_CONMUTA, IC_NADA, "Entra deslizándose desde la derecha", "Deslizar"),
	B(O_TRANS3, UB_CONMUTA, IC_NADA, "Una cortina de izquierda a derecha", "Cortina"),
	B(O_TRANS4, UB_CONMUTA, IC_NADA, "Se acerca desde el centro", "Acercar"),
	S,
	B(O_TRANS_TODAS, UB_BOTON, IC_NADA, "Esta transición, para todas las diapositivas", "A todas"),
	B(O_PROBAR_TRANS, UB_BOTON, IC_NADA, "Ver cómo queda (el pase desde esta)", "Probar"),
};
static ui_boton c_presentar[] = {
	B(O_PASE, UB_BOTON, IC_NADA, "El pase desde el principio, a pantalla completa (F5)", "Desde el principio"),
	B(O_PASE_AQUI, UB_BOTON, IC_NADA, "El pase desde esta diapositiva (Mayús+F5)", "Desde esta"),
	B(O_ORADOR, UB_CONMUTA, IC_NADA, "Con la vista del orador: la diapositiva, la siguiente, las notas y el reloj (O en el pase)", "Vista del orador"),
	S,
	B(O_OCULTAR, UB_CONMUTA, IC_NADA, "Que esta diapositiva no salga en el pase", "Ocultar"),
	B(O_SUBIR, UB_BOTON, IC_NADA, "La diapositiva, un puesto antes (Ctrl+Re Pág)", "Antes"),
	B(O_BAJAR, UB_BOTON, IC_NADA, "La diapositiva, un puesto después (Ctrl+Av Pág)", "Después"),
};
static ui_boton c_ver[] = {
	B(O_NORMAL, UB_CONMUTA, IC_NADA, "Normal: las miniaturas, la diapositiva y las notas", "Normal"),
	B(O_CLASIFICADOR, UB_CONMUTA, IC_NADA, "El clasificador: todas a la vez, para ordenarlas arrastrando", "Clasificador"),
	B(O_NOTAS, UB_CONMUTA, IC_NADA, "Las notas del orador debajo de la diapositiva", "Notas"),
	S,
	B(O_AJUSTAR, UB_BOTON, IC_ZOOM, "La diapositiva entera en la ventana", "Ajustar"),
	B(O_ZOOM_MENOS, UB_BOTON, IC_NADA, "Alejar (Ctrl+rueda)", "\xe2\x88\x92"),
	B(O_ZOOM_MAS, UB_BOTON, IC_NADA, "Acercar (Ctrl+rueda)", "+"),
};
static ui_pestana pestanas[] = {
	{ "&Archivo", c_archivo, NP(c_archivo) },
	{ "&Inicio", c_inicio, NP(c_inicio) },
	{ "A&ñadir", c_anadir, NP(c_anadir) },
	{ "&Diseño", c_diseno, NP(c_diseno) },
	{ "&Transiciones", c_trans, NP(c_trans) },
	{ "&Presentar", c_presentar, NP(c_presentar) },
	{ "&Ver", c_ver, NP(c_ver) },
};
static ui_boton rapidos[12] = {
	B(O_GUARDAR, UB_BOTON, IC_GUARDAR, "Guardar (Ctrl+G)", NULL),
	B(O_DESHACER, UB_BOTON, IC_DESHACER, "Deshacer (Ctrl+Z): sin límite", NULL),
	B(O_REHACER, UB_BOTON, IC_REHACER, "Rehacer (Ctrl+Y)", NULL),
	B(O_PDF, UB_BOTON, IC_PDF, "El PDF al momento, al lado de la presentación", NULL),
	B(O_PASE, UB_BOTON, IC_NADA, "El pase (F5)", "\xe2\x96\xb6"),
};

#endif
/* los colores con su nombre (Carlos es daltónico: el nombre manda) */
static const struct {
	const char *n;
	u32 c;
} colores[] = {
	{ "Negro", 0x000000 }, { "Gris oscuro", 0x3D4652 }, { "Gris", 0x767F8C }, { "Gris claro", 0xD0D5DC }, { "Blanco", 0xFFFFFF },
	{ "Azul marino", 0x0B3D7A }, { "Azul", 0x1F5FC4 }, { "Azul claro", 0x9CC3F5 }, { "Turquesa", 0x0E9F9F },
	{ "Verde oscuro", 0x1D4D2B }, { "Verde", 0x2F9E44 }, { "Verde claro", 0xB7E4C0 },
	{ "Amarillo", 0xFFD43B }, { "Naranja", 0xF08C00 }, { "Marrón", 0x7A4A1E },
	{ "Rojo", 0xC8102E }, { "Granate", 0x7A0F25 }, { "Rosa", 0xF783AC }, { "Morado", 0x6F42C1 }, { "Lila", 0xC5B3F0 },
};
#define N_COLORES NP(colores)

static void avisa_cambio(void);
static int abre(const char *r);

/* ---- el título de la ventana ---- */
static void pon_titulo(void)
{
	char t[400];

	fmt(t, sizeof t, "%s%s - Presentaciones", E.version != guardada ? "• " : "", ruta[0] ? sin_carpeta(ruta) : "Presentación nueva");
	so_titulo(A.v, t);
}

static void avisa_cambio(void)
{
	A.sucio = 1;
}

/* ---- las plantillas ---- */
static const char *const plantillas[] = { "En blanco", "Charla o conferencia", "Asamblea de la asociación", "Álbum de fotos", "Curso o taller" };
#define N_PLANTILLAS NP(plantillas)

static lam_doc *de_plantilla(int n, int tema)
{
	lam_doc *d = lam_nuevo(LAM_PRESENTA, 960, 540);
	int k;

	if (!d)
		return NULL;
	if (tema < 0)
		tema = n == 2 ? 6 : n == 3 ? 5 : n == 4 ? 3 : n == 1 ? 1 : 0;
	d->tema = tema;
#define DIAPO(disp, t, c) do { k = lam_pag_nueva(d, -1); if (k >= 0) lam_disposicion(d, k, disp, t, c); } while (0)
	switch (n) {
	case 1:
		DIAPO(LD_TITULO, "El título de la charla", "Quien la da · la fecha");
		DIAPO(LD_TITULO_CONTENIDO, "De qué vamos a hablar", "Lo primero\nLo segundo\nLo tercero\nPreguntas");
		DIAPO(LD_TITULO_CONTENIDO, "Lo primero", "Una idea\n\tun detalle\nOtra idea");
		DIAPO(LD_DOS_COLUMNAS, "Antes y ahora", "Antes:\n\tcomo era");
		DIAPO(LD_IMAGEN_TEXTO, "Una imagen que lo explica", "Lo que se ve en ella");
		DIAPO(LD_TITULO, "¿Preguntas?", "Gracias por venir");
		break;
	case 2:
		DIAPO(LD_TITULO, "Asamblea general", "Asociación · fecha y lugar");
		DIAPO(LD_TITULO_CONTENIDO, "Orden del día", "Lectura del acta anterior\nCuentas del año\nActividades\nPropuestas de los socios\nRuegos y preguntas");
		DIAPO(LD_TITULO_CONTENIDO, "Las cuentas del año", "Ingresos: cuotas, lotería, subvenciones\nGastos: salidas, local, seguros\nSaldo a 31 de diciembre");
		DIAPO(LD_TITULO_CONTENIDO, "Actividades", "Excursiones\nTalleres\nFiestas");
		DIAPO(LD_TITULO_CONTENIDO, "Propuestas", "Lo que se vota hoy");
		DIAPO(LD_TITULO, "Ruegos y preguntas", "");
		break;
	case 3:
		DIAPO(LD_TITULO, "Nuestra excursión", "Fecha y lugar");
		DIAPO(LD_IMAGEN_TEXTO, "La llegada", "Quiénes fuimos");
		DIAPO(LD_IMAGEN_TEXTO, "La comida", "Dónde comimos");
		DIAPO(LD_IMAGEN_TEXTO, "La vuelta", "Hasta la próxima");
		break;
	case 4:
		DIAPO(LD_TITULO, "El nombre del curso", "Sesión 1");
		DIAPO(LD_TITULO_CONTENIDO, "Qué vamos a aprender", "Objetivo 1\nObjetivo 2\nObjetivo 3");
		DIAPO(LD_TITULO_CONTENIDO, "Paso a paso", "Primero\nDespués\nPor último");
		DIAPO(LD_TITULO_CONTENIDO, "Ahora, a practicar", "El ejercicio\n\tlo que hay que hacer");
		DIAPO(LD_TITULO_CONTENIDO, "Resumen", "Lo más importante");
		break;
	default:
		DIAPO(LD_TITULO, "", "");
		break;
	}
#undef DIAPO
	copia(d->titulo, n ? plantillas[n] : "", sizeof d->titulo);
	return d;
}

/* ---- guardar y abrir ---- */
static int escribe_en(const lam_doc *d, const char *r, int f)
{
	bufer b = { 0 };
	const char *e = NULL;
	int x;

	if (f == LFMT_ODP)
		x = lam_escribe_odp(d, &b);
	else if (f == LFMT_PPTX)
		x = lam_escribe_pptx(d, &b);
	else if (f == LFMT_PDF) {
		pdfsal *s = pdf_nuevo();

		lam_reparte((lam_doc *)d);
		x = s ? lam_pdf(d, s, 0, -1, 0) : -1;
		if (!x) {
			pdf_productor(s, "" OFI_SISTEMA " Presentaciones");
			x = pdf_acaba(s, &b);
		}
		if (s)
			pdf_suelta(s);
	} else
		x = lam_escribe(d, &b, 0);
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
	return escribe_en(D, r, LFMT_PROPIO);
}

static int formato_ext(const char *r)
{
	char ext[8];

	extension(r, ext);
	return iguales(ext, "ODP") ? LFMT_ODP : iguales(ext, "PPTX") ? LFMT_PPTX : iguales(ext, "PDF") ? LFMT_PDF : LFMT_PROPIO;
}

static void tras_guardar(void);

static void guarda_en(const char *r, int f)
{
	if (E.foto_pendiente)
		led_foto(&E);
	if (escribe_en(D, r, f))
		return;
	if (f == LFMT_PDF) {
		ap_avisa("Hecho el PDF: %s", sin_carpeta(r));
		return;
	}
	copia(ruta, r, sizeof ruta);
	formato = f;
	viejo = 0;
	guardada = E.version;
	rec_quita();
	ap_avisa("Guardado: %s%s", sin_carpeta(r), f == LFMT_PROPIO ? "" : " (lo que el formato no sabe guardar se queda solo en .HPRE)");
	dice("presenta: guardado %s (%s)", r, f == LFMT_ODP ? "odp" : f == LFMT_PPTX ? "pptx" : "hpre");
	pon_titulo();
	tras_guardar();
}

static const char *const ext_guardar[] = { "HPRE", "ODP", "PPTX" };
static void al_guardar_como(const char *r, int tipo)
{
	char d[900];
	char ext[8];

	extension(r, ext);
	if (!ext[0] || (!iguales(ext, "HPRE") && !iguales(ext, "ODP") && !iguales(ext, "PPTX"))) {
		fmt(d, sizeof d, "%s.%s", r, tipo == 1 ? "odp" : tipo == 2 ? "pptx" : "hpre");
		r = d;
	}
	guarda_en(r, formato_ext(r));
}

static void guardar_como(void)
{
	char n[900];

	if (ruta[0])
		o64_otra_ext(ruta, formato == LFMT_ODP ? "odp" : formato == LFMT_PPTX ? "pptx" : "hpre", n, sizeof n);
	else
		copia(n, D->titulo[0] ? D->titulo : "presentacion.hpre", sizeof n);
	o64_dialogo(1, "Guardar como", "Presentación de Hispa (HPRE)|OpenDocument (ODP)|PowerPoint (PPTX)", ext_guardar, n,
		    formato == LFMT_ODP ? 1 : formato == LFMT_PPTX ? 2 : 0, al_guardar_como);
}

/* un documento de una gama de antes: «Guardar en el formato nuevo» */
static void al_guardar_viejo(int r)
{
	if (r == 0)
		guarda_en(ruta, LFMT_PROPIO);
	else if (r == 1)
		guardar_como();
	else
		luego = L_NADA;
}

static void guardar(void)
{
	if (!ruta[0])
		guardar_como();
	else if (viejo)
		o64_pregunta_viejo(viejo, ruta_vieja, ruta, al_guardar_viejo);
	else
		guarda_en(ruta, formato);
}

static void nuevo_doc(lam_doc *d)
{
	lam_doc *v = D;

	D = d;
	led_pon_doc(&E, d);
	lam_suelta(v);
	ruta[0] = 0;
	formato = LFMT_PROPIO;
	viejo = 0;
	guardada = E.version;
	vista = V_NORMAL;
	mini_primera = 0;
	pon_titulo();
}

static int plantilla_pedida;
static void al_abrir(const char *r, int tipo)
{
	(void)tipo;
	abre(r);
}

static void haz_luego(void)
{
	int l = luego;

	luego = L_NADA;
	if (l == L_SALIR)
		A.sale = 1;
	else if (l == L_NUEVO) {
		lam_doc *d = de_plantilla(plantilla_pedida, -1);

		if (d)
			nuevo_doc(d);
	} else if (l == L_ABRIR) {
		static const char *const exts[] = { "HPRE ODP PPTX PRE", "" };

		o64_dialogo(0, "Abrir una presentación", "Presentaciones (HPRE, ODP, PPTX, PRE)|Todos los archivos", exts, ruta, 0, al_abrir);
	}
}

static void tras_guardar(void)
{
	if (luego != L_NADA)
		haz_luego();
}

static void al_preguntar(int r)
{
	if (r == 0)
		guardar();	/* (tras guardar, lo de luego) */
	else if (r == 1) {
		rec_quita();
		guardada = E.version;
		haz_luego();
	} else
		luego = L_NADA;
}

/* antes de dejar el documento: si hay cambios, preguntar */
static void pide_dejar(int que)
{
	luego = que;
	if (E.version == guardada) {
		haz_luego();
		return;
	}
	ap_pregunta("Presentaciones", "¿Guardar los cambios de la presentación antes?", "&Guardar|&No guardar|Cancelar", al_preguntar);
}

static int abre(const char *r)
{
	u32 n;
	u8 *dt = o64_lee(r, &n, 256u * 1024 * 1024);
	const char *e = "no se puede leer";
	lam_doc *d;

	if (!dt) {
		ap_avisa("No se puede abrir %s", sin_carpeta(r));
		return -1;
	}
	d = lam_abre(dt, n, r, &e);
	{
		int f = lam_formato(r, dt, n), gama = retro_clase(dt, n);

		so_suelta(dt);
		if (!d) {
			ap_aviso_cuadro("No se puede abrir", e);
			return -1;
		}
		nuevo_doc(d);
		copia(ruta, r, sizeof ruta);
		formato = f == LFMT_PDF ? LFMT_PROPIO : f;
		/* (auditoría 06/12/2026) un .ODP o .PPTX: «Guardar» va a un .HPRE al
		 * lado, sin pisar el original (lo que Presenta no lee -tablas,
		 * gráficos, animaciones- se perdería de él); «Guardar como» lo
		 * vuelve a escribir en su formato, si se quiere */
		if (formato == LFMT_ODP || formato == LFMT_PPTX) {
			o64_otra_ext(r, "hpre", ruta, sizeof ruta);
			formato = LFMT_PROPIO;
		}
		/* una de Presentaciones de Hispa-386 (.PRE): se ha convertido en la
		 * memoria; al guardar se pregunta («Guardar en el formato nuevo»)
		 * y va a un .HPRE a su lado: el original no se toca */
		if (f == LFMT_386) {
			/* (antes de tocar «ruta»: r puede ser ella misma) */
			copia(ruta_vieja, r, sizeof ruta_vieja);
			o64_otra_ext(ruta_vieja, "hpre", ruta, sizeof ruta);
			r = ruta_vieja;
			formato = LFMT_PROPIO;
			viejo = gama;
			D->clase = LAM_PRESENTA;	/* (también un .PUB: sus páginas, como diapositivas) */
		}
	}
	if (viejo) {
		char t[400];

		o64_dice_viejo(viejo, ruta, t, sizeof t);
		ap_avisa("Abierta: %s (%d diapositivas): %s", sin_carpeta(r), D->np, t);
	} else
	ap_avisa("Abierta: %s (%d diapositivas)%s", sin_carpeta(r), D->np,
		 strcmp(ruta, r) ? "; «Guardar» la guarda como .HPRE, sin tocar la original" : "");
	dice("presenta: abierto %s: %d diapositivas", r, D->np);
	pon_titulo();
	return 0;
}

static void abre_copia(const char *c, const char *original, int f)
{
	/* (auditoría 06/12/2026) si la copia no se abre, nada más: antes se ponía
	 * el nombre del original a la presentación en blanco, y «Guardar» lo pisaba */
	if (abre(c))
		return;
	copia(ruta, original, sizeof ruta);
	formato = f;
	guardada = E.version - 1;	/* (sin guardar con su nombre todavía) */
	pon_titulo();
}

static void pdf_a(const char *r, int notas)
{
	pdfsal *s = pdf_nuevo();

	if (!s)
		return;
	if (E.foto_pendiente)
		led_foto(&E);
	lam_reparte(D);
	if (!D->titulo[0] && ruta[0]) {
		char t[200];

		copia(t, sin_carpeta(ruta), sizeof t);
		if (strrchr(t, '.'))
			*strrchr(t, '.') = 0;
		copia(D->titulo, t, sizeof D->titulo);
	}
	lam_pdf(D, s, 0, -1, notas);
	o64_pdf_escribe(s, r);
	pdf_suelta(s);
}

static int pdf_notas_pedido;
static void al_pdf(const char *r, int tipo)
{
	char d[900];
	char ext[8];

	extension(r, ext);
	if (!iguales(ext, "PDF")) {
		fmt(d, sizeof d, "%s.pdf", r);
		r = d;
	}
	pdf_a(r, pdf_notas_pedido);
}

static void exporta_pdf(int notas)
{
	char r[900];

	if (!ruta[0]) {
		static const char *const e[] = { "PDF" };

		pdf_notas_pedido = notas;
		o64_dialogo(1, notas ? "PDF con las notas" : "Exportar a PDF", "PDF", e, notas ? "presentacion-notas.pdf" : "presentacion.pdf", 0, al_pdf);
		return;
	}
	o64_otra_ext(ruta, "pdf", r, sizeof r);
	if (notas) {
		char *p = strrchr(r, '.');

		if (p)
			*p = 0;
		anade(r, "-notas.pdf", sizeof r);
	}
	pdf_a(r, notas);
}

static void imprime(void)
{
	char r[300];

#ifdef OFI_PENTIUM
	/* (sin impresoras aún: el PDF se queda, y o64_imprime dice dónde) */
	fmt(r, sizeof r, "%s\\IMPRIMIR.PDF", hoy_carpeta());
	pdf_a(r, 0);
	o64_imprime(r, D->titulo[0] ? D->titulo : "Presentación");
	return;
#endif
	fmt(r, sizeof r, "/tmp/presenta-%d.pdf", (int)getpid());
	pdf_a(r, 0);
	o64_imprime(r, D->titulo[0] ? D->titulo : "Presentación");
	so_borra(r);	/* (auditoría 06/12/2026) como Pluma: antes el PDF de cada
			 * impresión se quedaba en /tmp, a la vista */
}

/* ---- las diapositivas ---- */
static void nueva_diapo(int disp)
{
	int k;

	if (E.foto_pendiente)
		led_foto(&E);
	k = lam_pag_nueva(D, E.pag + 1);
	if (k < 0)
		return;
	lam_disposicion(D, k, disp, "", "");
	D->p[k].transicion = D->p[E.pag].transicion;
	led_ir(&E, k);
	led_cambio(&E, 0);
	/* el título, para escribir */
	{
		int j;

		for (j = 0; j < D->p[k].n; j++)
			if (D->p[k].o[j].papel == LR_TITULO) {
				E.sel = j;
				E.edita = 1;
				E.cur = E.ancla = 0;
				break;
			}
	}
	dice("presenta: diapositiva nueva %d (%s)", k + 1, lam_nombre_disp[disp]);
}

static void borra_diapo(void)
{
	if (D->np <= 1) {
		ap_avisa("Una presentación tiene al menos una diapositiva");
		return;
	}
	if (E.foto_pendiente)
		led_foto(&E);
	lam_pag_borra(D, E.pag);
	led_ir(&E, E.pag >= D->np ? D->np - 1 : E.pag);
	led_cambio(&E, 0);
}

static void mueve_diapo(int a)
{
	if (a < 0 || a >= D->np || a == E.pag)
		return;
	lam_pag_mueve(D, E.pag, a);
	E.pag = a;
	led_cambio(&E, 0);
}

static void tamano(int cual)
{
	double an = 960, al = cual == 1 ? 720 : 540, fx = an / D->an, fy = al / D->al;
	int k, j;

	for (k = 0; k < D->np; k++)
		for (j = 0; j < D->p[k].n; j++) {
			lam_obj *o = &D->p[k].o[j];

			o->x *= fx;
			o->y *= fy;
			o->an *= fx;
			o->al *= fy;
		}
	D->an = an;
	D->al = al;
	led_cambio(&E, 0);
	ap_avisa("Diapositivas de %s", cual == 1 ? "4:3" : "16:9");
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
	int x = b ? b->x : ui_esc(40), y = b ? b->y + b->al : ui_esc(60);
	char t[1500] = "";
	int i;

	switch (id) {
	case O_NUEVO:
		for (i = 0; i < N_PLANTILLAS; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, plantillas[i], sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_NUEVO);
		break;
	case O_NUEVA_DIAPO:
	case O_DISPOSICION:
		for (i = 0; i < LD_N; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, lam_nombre_disp[i], sizeof t);
		}
		so_menu(A.v, x, y, t, 0, id == O_NUEVA_DIAPO ? M_DISPOSICION : M_DISPOSICION + 0x100);
		break;
	case O_TEMA:
		for (i = 0; i < lam_n_temas; i++) {
			if (i)
				anade(t, "|", sizeof t);
			if (i == D->tema)
				anade(t, "\xe2\x9c\x93 ", sizeof t);
			anade(t, lam_temas[i].nombre, sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_TEMA);
		break;
	case O_FORMA:
		for (i = 0; i < LF_LINEA; i++) {
			if (i)
				anade(t, "|", sizeof t);
			anade(t, lam_nombre_forma[i], sizeof t);
		}
		so_menu(A.v, x, y, t, 0, M_FORMA);
		break;
	case O_TAMANO:
		so_menu(A.v, x, y, "Panorámica (16:9)|Clásica (4:3)", 0, M_TAMANO);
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
	case O_TAM:
		so_menu(A.v, x, y, "10|12|14|16|18|20|24|28|32|36|40|44|48|54|60|72|88|96", 0, M_TAM);
		break;
	case O_COLOR: menu_colores(x, y, M_COLOR, 0); break;
	case O_RELLENO: menu_colores(x, y, M_RELLENO, 1); break;
	case O_BORDE: menu_colores(x, y, M_BORDE, 1); break;
	case O_FONDO_DIAPO: menu_colores(x, y, M_FONDO, 0); break;
	}
}

static void pase_empieza(int desde);

static void al_propiedades(int id);
static ui_control prop_c[6];
static ui_cuadro prop_q;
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
	prop_q.titulo = "Propiedades de la presentación";
	prop_q.an = ui_esc(440);
	prop_q.al = ui_esc(146);
	prop_q.c = prop_c;
	prop_q.n = 6;
	prop_q.foco = 1;
	ap_cuadro_abre(&prop_q, al_propiedades);
}

static void al_propiedades(int id)
{
	if (id != 10)
		return;
	copia(D->titulo, prop_c[1].valor, sizeof D->titulo);
	copia(D->autor, prop_c[3].valor, sizeof D->autor);
	led_cambio(&E, 0);
}

static void al_img_fondo(const char *r, int tipo)
{
	u32 n;
	u8 *dt = o64_lee(r, &n, 64u * 1024 * 1024);
	int i;

	if (!dt)
		return;
	i = lam_img_mete(D, dt, n, NULL);
	so_suelta(dt);
	if (i < 0) {
		ap_avisa("No es una imagen que se sepa leer");
		return;
	}
	D->p[E.pag].img_fondo = i;
	led_cambio(&E, 0);
}

static void al_imagen(const char *r, int tipo)
{
	led_anade_imagen(&E, r);
	dice("presenta: imagen %s", r);
}

static const char *const ext_img[] = { "PNG JPG JPEG GIF BMP", "" };

static void orden(int id)
{
	lam_obj *o = led_obj(&E);

	switch (id) {
	case O_NUEVO: menu_de(O_NUEVO); break;
	case O_ABRIR: pide_dejar(L_ABRIR); break;
	case O_GUARDAR: guardar(); break;
	case O_GUARDAR_COMO: guardar_como(); break;
	case O_PDF: exporta_pdf(0); break;
	case O_PDF_NOTAS: exporta_pdf(1); break;
	case O_IMPRIMIR: imprime(); break;
	case O_PROPIEDADES: propiedades(); break;
	case O_NUEVA_DIAPO: menu_de(O_NUEVA_DIAPO); break;
	case O_DUPLICAR_DIAPO: {
		int k;

		if (E.foto_pendiente)
			led_foto(&E);
		k = lam_pag_duplica(D, E.pag);
		if (k >= 0) {
			led_ir(&E, k);
			led_cambio(&E, 0);
		}
		break;
	}
	case O_BORRAR_DIAPO: borra_diapo(); break;
	case O_OCULTAR: D->p[E.pag].oculta = !D->p[E.pag].oculta; led_cambio(&E, 0); break;
	case O_SUBIR: mueve_diapo(E.pag - 1); break;
	case O_BAJAR: mueve_diapo(E.pag + 1); break;
	case O_DESHACER: if (!led_deshacer(&E)) ap_avisa("No hay nada que deshacer"); break;
	case O_REHACER: if (!led_rehacer(&E)) ap_avisa("No hay nada que rehacer"); break;
	case O_CORTAR: led_copia(&E, 1); break;
	case O_COPIAR: led_copia(&E, 0); break;
	case O_PEGAR: led_pega(&E); break;
	case O_LETRA: case O_TAM: case O_COLOR: case O_RELLENO: case O_BORDE: case O_FORMA: case O_TEMA: case O_DISPOSICION:
	case O_FONDO_DIAPO: case O_TAMANO:
		menu_de(id);
		break;
	case O_MAS: case O_MENOS:
		if (o) {
			double t = o->tam;
			static const int tams[] = { 8, 10, 12, 14, 16, 18, 20, 24, 28, 32, 36, 40, 44, 48, 54, 60, 72, 88, 96, 120, 160 };
			int i;

			if (id == O_MAS) {
				for (i = 0; i < NP(tams) && tams[i] <= t + 0.01; i++)
					;
				t = i < NP(tams) ? tams[i] : t * 1.2;
			} else {
				for (i = NP(tams) - 1; i >= 0 && tams[i] >= t - 0.01; i--)
					;
				t = i >= 0 ? tams[i] : t / 1.2;
			}
			led_estilo(&E, LE_TAM, (int)t);
		}
		break;
	case O_NEGRITA: led_estilo(&E, LE_NEGRITA, -1); break;
	case O_CURSIVA: led_estilo(&E, LE_CURSIVA, -1); break;
	case O_SUBRAYADO: led_estilo(&E, LE_SUBRAYADO, -1); break;
	case O_IZQ: led_estilo(&E, LE_ALIN, LA_IZQ); break;
	case O_CENTRO: led_estilo(&E, LE_ALIN, LA_CENTRO); break;
	case O_DCHA: led_estilo(&E, LE_ALIN, LA_DCHA); break;
	case O_JUST: led_estilo(&E, LE_ALIN, LA_JUST); break;
	case O_ARRIBA: led_estilo(&E, LE_VALIN, LV_ARRIBA); break;
	case O_MEDIO: led_estilo(&E, LE_VALIN, LV_MEDIO); break;
	case O_ABAJO: led_estilo(&E, LE_VALIN, LV_ABAJO); break;
	case O_VINETAS: led_estilo(&E, LE_VINETAS, -1); break;
	case O_NIVEL_MAS: led_estilo(&E, LE_NIVEL, 1); break;
	case O_NIVEL_MENOS: led_estilo(&E, LE_NIVEL, -1); break;
	case O_FRENTE: led_estilo(&E, LE_AL_FRENTE, 0); break;
	case O_FONDO: led_estilo(&E, LE_AL_FONDO, 0); break;
	case O_TEXTO: led_anade(&E, LO_TEXTO, 0); break;
	case O_LINEA: led_anade(&E, LO_FORMA, LF_LINEA); break;
	case O_IMAGEN: o64_dialogo(0, "Añadir una imagen", "Imágenes (PNG, JPG, GIF, BMP)|Todos los archivos", ext_img, "", 0, al_imagen); break;
	case O_IMG_FONDO: o64_dialogo(0, "Imagen de fondo", "Imágenes (PNG, JPG, GIF, BMP)|Todos los archivos", ext_img, "", 0, al_img_fondo); break;
	case O_TRANS0: case O_TRANS1: case O_TRANS2: case O_TRANS3: case O_TRANS4:
		D->p[E.pag].transicion = id - O_TRANS0;
		led_cambio(&E, 0);
		ap_avisa("Transición: %s", lam_nombre_trans[id - O_TRANS0]);
		break;
	case O_TRANS_TODAS: {
		int k;

		for (k = 0; k < D->np; k++)
			D->p[k].transicion = D->p[E.pag].transicion;
		led_cambio(&E, 0);
		ap_avisa("Todas con la transición «%s»", lam_nombre_trans[D->p[E.pag].transicion]);
		break;
	}
	case O_PROBAR_TRANS: pase_empieza(E.pag > 0 ? E.pag - 1 : 0); break;
	case O_PASE: pase_empieza(0); break;
	case O_PASE_AQUI: pase_empieza(E.pag); break;
	case O_ORADOR: orador = !orador; ap_avisa(orador ? "El pase, con la vista del orador" : "El pase, la diapositiva sola"); break;
	case O_NORMAL: vista = V_NORMAL; break;
	case O_CLASIFICADOR: vista = vista == V_CLASIFICADOR ? V_NORMAL : V_CLASIFICADOR; led_foto(&E); E.edita = 0; break;
	case O_NOTAS: con_notas = !con_notas; break;
	case O_AJUSTAR: E.zoom = 0; E.desp_y = 0; break;
	case O_ZOOM_MAS: E.zoom = E.zoom ? E.zoom * 5 / 4 : 125; if (E.zoom > 800) E.zoom = 800; break;
	case O_ZOOM_MENOS: E.zoom = E.zoom * 4 / 5; if (E.zoom <= 100) E.zoom = 0; break;
	default:
		if (!ap_orden_comun(id) && id == AP_AYUDA)
			ap_aviso_cuadro("Presentaciones",
					"Doble clic en un cuadro (o Intro) para escribir; Esc para dejar de escribir. Tab al principio de un párrafo, un nivel más; Mayús+Tab, uno menos.\n"
					"Ctrl+U nueva presentación, Ctrl+A abrir, Ctrl+G guardar, Ctrl+P imprimir, Ctrl+M diapositiva nueva, Ctrl+Z deshacer (sin límite), Ctrl+Y rehacer.\n"
					"Ctrl+N negrita, Ctrl+K cursiva, Ctrl+S subrayado; Ctrl+Q, Ctrl+T, Ctrl+D y Ctrl+J: izquierda, centro, derecha y justificado. Ctrl+Mayús+D duplica lo elegido.\n"
					"Las flechas mueven lo elegido (con Mayús, de 10 en 10); Ctrl al arrastrar, sin pegarse a nada. Re Pág y Av Pág: la diapositiva anterior y la siguiente.\n"
					"F5: el pase desde el principio; Mayús+F5: desde esta. En el pase: → o Espacio, la siguiente; ←, la anterior; un número e Intro, esa; O, la vista del orador; B, la pantalla en negro; Esc, salir.\n"
					"Se guarda una copia sola a los pocos segundos de cada cambio: si se va la luz, al abrir se ofrece.");
		break;
	}
	A.sucio = 1;
	pon_titulo();
}

static void al_menu(const so_suceso *s)
{
	lam_obj *o = led_obj(&E);
	int i = s->opcion;

	if (i < 0)
		return;
	switch (s->etiqueta) {
	case M_NUEVO:
		if (i < N_PLANTILLAS) {
			plantilla_pedida = i;
			pide_dejar(L_NUEVO);
		}
		break;
	case M_DISPOSICION:
		if (i < LD_N)
			nueva_diapo(i);
		break;
	case M_DISPOSICION + 0x100:
		if (i < LD_N) {
			if (D->p[E.pag].n == 0) {
				lam_disposicion(D, E.pag, i, "", "");
				led_cambio(&E, 0);
			} else {
				nueva_diapo(i);
				ap_avisa("Esta tenía cosas: la disposición «%s», en una diapositiva nueva", lam_nombre_disp[i]);
			}
		}
		break;
	case M_TEMA:
		if (i < lam_n_temas) {
			lam_tema_pon(D, i);
			led_cambio(&E, 0);
			ap_avisa("Tema «%s»", lam_temas[i].nombre);
			dice("presenta: tema %s", lam_temas[i].nombre);
		}
		break;
	case M_FORMA:
		if (i < LF_LINEA)
			led_anade(&E, LO_FORMA, i);
		break;
	case M_TAMANO: tamano(i); break;
	case M_LETRA: {
		const char *f[LETRAS_MAX];
		int n = letras_familias(f, LETRAS_MAX);

		if (i < n)
			led_familia(&E, f[i]);
		break;
	}
	case M_TAM: {
		static const int t[] = { 10, 12, 14, 16, 18, 20, 24, 28, 32, 36, 40, 44, 48, 54, 60, 72, 88, 96 };

		if (i < NP(t))
			led_estilo(&E, LE_TAM, t[i]);
		break;
	}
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
			D->p[E.pag].img_fondo = -1;
			led_cambio(&E, 0);
		}
		break;
	case M_DERECHO: {
		/* el menú del botón derecho */
		static const int ord[] = { O_CORTAR, O_COPIAR, O_PEGAR, -1, O_FRENTE, O_FONDO, -1, O_DUPLICAR_DIAPO, O_BORRAR_DIAPO };

		if (i < NP(ord) && ord[i] >= 0)
			orden(ord[i]);
		else if (i == NP(ord) && o)
			led_borra(&E);
		break;
	}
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
			ap_acerca("Las diapositivas de " OFI_OFICINA ": plantillas y temas, cuadros de texto, imágenes y formas, transiciones, el pase con la vista del orador, el clasificador, .ODP y .PPTX, y el PDF.");
		break;
	}
	A.sucio = 1;
	pon_titulo();
}

/* ---- el estado de la cinta ---- */
static void cinta_estado(void)
{
	lam_obj *o = led_obj(&E);
	ui_boton *b;
	static char t_letra[64], t_tam[16];
	int i;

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
	PON(O_OCULTAR, activo, D->p[E.pag].oculta);
	PON(O_ORADOR, activo, orador);
	PON(O_NORMAL, activo, vista == V_NORMAL);
	PON(O_CLASIFICADOR, activo, vista == V_CLASIFICADOR);
	PON(O_NOTAS, activo, con_notas);
	for (i = 0; i < LT_N; i++)
		PON(O_TRANS0 + i, activo, D->p[E.pag].transicion == i);
	PON(O_DESHACER, apagado, !o64_pila_puede_atras(&E.pila) && !E.foto_pendiente);
	PON(O_REHACER, apagado, !o64_pila_puede_adelante(&E.pila));
	PON(O_SUBIR, apagado, E.pag == 0);
	PON(O_BAJAR, apagado, E.pag >= D->np - 1);
	PON(O_BORRAR_DIAPO, apagado, D->np <= 1);
	for (i = O_CORTAR; i <= O_COPIAR; i++)
		PON(i, apagado, !o);
	PON(O_COLOR, color, o ? o->color : 0x000000);
	PON(O_RELLENO, color, o && o->con_relleno ? o->relleno : 0xFFFFFF);
	PON(O_BORDE, color, o && o->grosor > 0 ? o->borde : 0xFFFFFF);
	copia(t_letra, o ? o->familia : "", sizeof t_letra);
	if (o)
		fmt(t_tam, sizeof t_tam, "%d", (int)(o->tam + 0.5));
	else
		t_tam[0] = 0;
	if ((b = ui_cinta_boton(&A.cinta, O_LETRA))) {
		copia(b->texto, t_letra[0] ? t_letra : "Letra", sizeof b->texto);
		b->ancho = ui_esc(150);
	}
	if ((b = ui_cinta_boton(&A.cinta, O_TAM))) {
		copia(b->texto, t_tam[0] ? t_tam : "—", sizeof b->texto);
		b->ancho = ui_esc(54);
	}
#undef PON
}

/* ---- pintar ---- */
static void pinta_mini(int k, int x, int y, int an, int al, int elegida, int encima)
{
	lienzo *l = &A.l;
	char n[16];
	int g = ui_esc(3);

	/* la elegida: un marco grueso del acento y el número en negrita (no solo un color) */
	if (elegida)
		lz_marco_grueso(l, x - g - 2, y - g - 2, an + 2 * g + 4, al + 2 * g + 4, g, ui_t->acento);
	else if (encima)
		lz_marco(l, x - 2, y - 2, an + 4, al + 4, ui_t->raya_fuerte);
	lz_rect_a(l, x + 2, y + 2, an, al, 0x000000, 30);
	lam_pinta(D, k, l, x, y, an / D->an, 0);
	lz_marco(l, x, y, an, al, ui_t->raya);
	fmt(n, sizeof n, "%d", k + 1);
	if (elegida)
		lz_ui_negrita(l, x - lz_ui_ancho_negrita(n) - ui_esc(8), y + lz_ui_base(), n, ui_t->tinta);
	else
		lz_ui(l, x - lz_ui_ancho(n) - ui_esc(8), y + lz_ui_base(), n, ui_t->tinta_gris);
	if (D->p[k].oculta) {
		/* oculta: rayada y con su letrero */
		int i;

		for (i = 0; i < an + al; i += ui_esc(10))
			lz_linea(l, (x + (i < an ? i : an)) * 16, (y + (i < an ? 0 : i - an)) * 16, (x + (i < al ? 0 : i - al)) * 16, (y + (i < al ? i : al)) * 16, 16, 0x767F8C);
		lz_ui(l, x + ui_esc(4), y + al - ui_esc(4), "oculta", ui_t->tinta);
	}
	if (D->p[k].transicion)
		lz_ui(l, x - lz_ui_ancho("\xe2\x9c\xb6") - ui_esc(8), y + lz_ui_base() + lz_ui_alto(), "\xe2\x9c\xb6", ui_t->tinta_gris);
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
	return -2;	/* (debajo de la última) */
}

static void pinta_minis(void)
{
	lienzo *l = &A.l;
	int k, mx = ui_esc(34), an = mini_an - mx - ui_esc(14), al = (int)(an * D->al / D->an);

	mini_alto = al + ui_esc(16);
	lz_rect(l, 0, vista_y, mini_an, vista_al, ui_t->fondo);
	lz_raya_v(l, mini_an - 1, vista_y, vista_al, ui_t->raya);
	lz_recorte(l, 0, vista_y, mini_an - 1, vista_al);
	/* que la elegida se vea */
	if (E.pag < mini_primera)
		mini_primera = E.pag;
	while (mini_primera < E.pag && vista_y + ui_esc(12) + (E.pag - mini_primera + 1) * mini_alto > vista_y + vista_al)
		mini_primera++;
	for (k = mini_primera; k < D->np; k++) {
		int y = vista_y + ui_esc(12) + (k - mini_primera) * mini_alto;

		if (y > vista_y + vista_al)
			break;
		pinta_mini(k, mx, y, an, al, k == E.pag, 0);
		if (mini_arrastra >= 0 && mini_a == k && mini_a != mini_arrastra)
			lz_rect(l, ui_esc(6), y - ui_esc(9), mini_an - ui_esc(12), ui_esc(3), ui_t->acento);
	}
	lz_sin_recorte(l);
}

static void notas_pinta(void)
{
	lienzo *l = &A.l;
	lam_obj no;
	lam_pag *p = &D->p[E.pag];
	int x = mini_an, an = A.l.an - mini_an, y = notas_y;

	lz_rect(l, x, y, an, notas_al, ui_t->campo);
	lz_raya_h(l, x, y, an, notas_foco ? ui_t->acento : ui_t->raya);
	if (notas_foco)
		lz_raya_h(l, x, y + 1, an, ui_t->acento);
	memset(&no, 0, sizeof no);
	no.tipo = LO_TEXTO;
	no.x = 0;
	no.y = 0;
	no.an = (an - ui_esc(24)) / 1.0;
	no.al = notas_al - ui_esc(8);
	copia(no.familia, FAM_SANS, sizeof no.familia);
	no.tam = lz_ui_alto() * 0.75;
	no.color = ui_t->tinta;
	no.interlinea = 1;
	no.margen = 0;
	no.esc = 1;
	no.src = no.texto = p->notas ? p->notas : "";
	no.vf = (u32)strlen(no.src);
	if (!no.src[0] && !notas_foco)
		lz_ui(l, x + ui_esc(12), y + ui_esc(8) + lz_ui_base(), "Haga clic para escribir las notas del orador (salen en la vista del orador y en «PDF con notas»)", ui_t->tinta_gris);
	else {
		lz_recorte(l, x, y + 2, an, notas_al - 2);
		lam_pinta_obj(D, &no, l, x + ui_esc(12), y + ui_esc(8), 1, 0);
		if (notas_foco) {
			lam_linea ln[200];
			int n = lam_lineas(&no, ln, 200), i, cual = 0, fal, cara = lam_cara(&no, &fal);
			double cx = 0, cy = no.tam * 0.95;

			for (i = 0; i < n; i++)
				if (notas_cur >= ln[i].ini)
					cual = i;
			if (n) {
				u32 q = ln[cual].ini;

				cx = ln[cual].x;
				while (q < notas_cur && q < ln[cual].fin) {
					u32 c;

					q += utf8_lee((const u8 *)no.src + q, ln[cual].fin - q, &c);
					cx += lam_avance(cara, ln[cual].tam, c);
				}
				cy = ln[cual].y;
			}
			lz_rect(l, x + ui_esc(12) + (int)cx, y + ui_esc(8) + (int)(cy - no.tam * 0.95), ui_esc(2), (int)(no.tam * 1.2), ui_t->tinta);
		}
		lz_sin_recorte(l);
	}
}

static void notas_tecla(const so_suceso *s)
{
	lam_pag *p = &D->p[E.pag];
	const char *t = p->notas ? p->notas : "";
	u32 n = (u32)strlen(t), tc = s->tecla;
	char b[8];
	char *nt;

	if (notas_cur > n)
		notas_cur = n;
	if (tc == SO_ESC) {
		notas_foco = 0;
		led_foto(&E);
		return;
	}
	if (tc == SO_T_IZQUIERDA) {
		while (notas_cur > 0 && ((u8)t[--notas_cur] & 0xC0) == 0x80)
			;
		return;
	}
	if (tc == SO_T_DERECHA) {
		if (notas_cur < n)
			notas_cur++;
		while (notas_cur < n && ((u8)t[notas_cur] & 0xC0) == 0x80)
			notas_cur++;
		return;
	}
	if (tc == SO_T_INICIO || tc == SO_T_ARRIBA) {
		notas_cur = 0;
		return;
	}
	if (tc == SO_T_FIN || tc == SO_T_ABAJO) {
		notas_cur = n;
		return;
	}
	if (tc == SO_RETROCESO || tc == SO_T_SUPR) {
		u32 a = notas_cur, z = notas_cur;

		if (tc == SO_RETROCESO) {
			if (!a)
				return;
			while (a > 0 && ((u8)t[--a] & 0xC0) == 0x80)
				;
		} else {
			if (z >= n)
				return;
			z++;
			while (z < n && ((u8)t[z] & 0xC0) == 0x80)
				z++;
		}
		nt = malloc(n + 1);
		if (!nt)
			return;
		memcpy(nt, t, a);
		memcpy(nt + a, t + z, n - z + 1);
		free(p->notas);
		p->notas = nt;
		notas_cur = a;
		led_cambio(&E, 1);
		return;
	}
	if (s->mods & SO_CON_CONTROL)
		return;
	if (tc == SO_INTRO)
		tc = '\n';
	if (tc < 0x20 && tc != '\n')
		return;
	if (tc >= SO_T_BASE)
		return;
	b[utf8_pon(tc, b)] = 0;
	nt = malloc(n + largo(b) + 1);
	if (!nt)
		return;
	memcpy(nt, t, notas_cur);
	memcpy(nt + notas_cur, b, largo(b));
	memcpy(nt + notas_cur + largo(b), t + notas_cur, n - notas_cur + 1);
	free(p->notas);
	p->notas = nt;
	notas_cur += largo(b);
	led_cambio(&E, 1);
}

/* el clasificador: todas en una rejilla */
static int clas_cols, clas_an, clas_al, clas_primera, clas_x0;

static int clas_en(int x, int y)
{
	int c, f, k;

	if (y < vista_y || x < clas_x0)
		return -1;
	c = (x - clas_x0) / (clas_an + ui_esc(40));
	f = (y - vista_y - ui_esc(20)) / (clas_al + ui_esc(36));
	if (c >= clas_cols || f < 0)
		return -1;
	k = clas_primera + f * clas_cols + c;
	return k < D->np ? k : -2;
}

static void pinta_clasificador(void)
{
	lienzo *l = &A.l;
	int k, x0, hueco = ui_esc(40);

	lz_rect(l, 0, vista_y, l->an, vista_al, ui_t->mesa);
	clas_an = ui_esc(220);
	clas_cols = (l->an - hueco) / (clas_an + hueco);
	if (clas_cols < 1)
		clas_cols = 1;
	clas_an = (l->an - hueco) / clas_cols - hueco;
	if (clas_an > ui_esc(320))
		clas_an = ui_esc(320);
	clas_al = (int)(clas_an * D->al / D->an);
	x0 = (l->an - clas_cols * (clas_an + hueco) + hueco) / 2;
	clas_x0 = x0;
	if (E.pag < clas_primera)
		clas_primera = E.pag / clas_cols * clas_cols;
	while (vista_y + ui_esc(20) + ((E.pag - clas_primera) / clas_cols + 1) * (clas_al + ui_esc(36)) > vista_y + vista_al && clas_primera + clas_cols <= E.pag)
		clas_primera += clas_cols;
	lz_recorte(l, 0, vista_y, l->an, vista_al);
	for (k = clas_primera; k < D->np; k++) {
		int i = k - clas_primera, x = x0 + (i % clas_cols) * (clas_an + hueco), y = vista_y + ui_esc(20) + (i / clas_cols) * (clas_al + ui_esc(36));

		if (y > vista_y + vista_al)
			break;
		pinta_mini(k, x, y, clas_an, clas_al, k == E.pag, 0);
		if (mini_arrastra >= 0 && mini_a == k && mini_a != mini_arrastra)
			lz_rect(l, x - ui_esc(14), y - ui_esc(4), ui_esc(4), clas_al + ui_esc(8), ui_t->acento);
	}
	lz_sin_recorte(l);
}

static void pinta(void)
{
	lienzo *l = &A.l;
	char est[300];
	int hc, he;

	if (vista == V_PASE)
		return;
	cinta_estado();
	lz_rect(l, 0, 0, l->an, l->al, ui_t->fondo);
	hc = ap_cinta_pinta();
	{
		/* (para las pruebas: dónde está cada botón de la pestaña, si ha cambiado) */
		static int antes = -1, antes_an = -1;
		ui_pestana *pe = &A.cinta.p[A.cinta.activa];

		if (antes != A.cinta.activa || antes_an != l->an) {
			char t[1500];
			int i;

			antes = A.cinta.activa;
			antes_an = l->an;
			fmt(t, sizeof t, "presenta: botones:");
			for (i = 0; i < pe->n; i++)
				if (pe->b[i].tipo != UB_SEPARA && pe->b[i].an > 0) {
					char u[40];

					fmt(u, sizeof u, " %d=%d,%d", pe->b[i].id, pe->b[i].x + pe->b[i].an / 2, pe->b[i].y + pe->b[i].al / 2);
					anade(t, u, sizeof t);
				}
			dice("%s", t);
		}
	}
	he = ap_estado_alto();
	vista_y = hc;
	vista_al = l->al - hc - he;
	if (vista == V_CLASIFICADOR) {
		mini_an = 0;
		pinta_clasificador();
	} else {
		mini_an = ui_esc(200);
		if (mini_an > l->an / 4)
			mini_an = l->an / 4;
		notas_al = con_notas ? ui_esc(120) : 0;
		if (notas_al > vista_al / 3)
			notas_al = vista_al / 3;
		notas_y = vista_y + vista_al - notas_al;
		pinta_minis();
		led_vista(&E, mini_an, vista_y, l->an - mini_an, vista_al - notas_al);
		{
			/* (para las pruebas: dónde está la diapositiva) */
			static int vx = -1, vy = -1, va = -1;

			if (vx != E.ox || vy != E.oy || va != (int)(E.esc * 10000)) {
				vx = E.ox;
				vy = E.oy;
				va = (int)(E.esc * 10000);
				dice("presenta: vista %d %d %d", E.ox, E.oy, va);
			}
		}
		led_pinta(&E, l);
		if (con_notas)
			notas_pinta();
	}
	fmt(est, sizeof est, "Diapositiva %d de %d · %s · %s%s|%s", E.pag + 1, D->np, lam_temas[D->tema].nombre, lam_nombre_trans[D->p[E.pag].transicion],
	    D->p[E.pag].oculta ? " · oculta" : "", E.version == guardada ? "Guardado" : "Sin guardar");
	ap_estado_pinta(est);
	ap_cuadro_pinta();
	ap_muestra();
	A.sucio = 0;
}

/* ---- el pase ---- */
static int pase_siguiente(int k, int dir)
{
	do
		k += dir;
	while (k >= 0 && k < D->np && D->p[k].oculta);
	return k;
}

static void pinta_pase_en(lienzo *l, int k)
{
	int an = l->an, al = l->al;
	double esc;
	int x, y;

	lz_rect(l, 0, 0, an, al, 0x000000);
	if (pase_negro || k < 0 || k >= D->np)
		return;
	if (orador) {
		/* la vista del orador: la de ahora (grande), la siguiente, las notas y el reloj */
		int m = ui_esc(20), ai = an * 60 / 100, sig = pase_siguiente(k, 1);
		char t[200];
		u64 s = (ap_ms() - pase_desde) / 1000;
		struct tm h;
		lam_obj no;

		lz_rect(l, 0, 0, an, al, 0x16191D);
		esc = (double)(ai - 2 * m) / D->an;
		lam_pinta(D, k, l, m, m * 3, esc, 0);
		lz_marco(l, m - 1, m * 3 - 1, (int)(D->an * esc) + 2, (int)(D->al * esc) + 2, 0x8B95A3);
		fmt(t, sizeof t, "Diapositiva %d de %d", k + 1, D->np);
		ap_texto_grande(l, m, m * 2, t, ui_esc(15), 0xE6EAF0, 1);
		ap_local(ap_ahora(), &h);
		fmt(t, sizeof t, "Hora %02d:%02d  ·  Pase %02d:%02d:%02d", h.tm_hour, h.tm_min, (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
		ap_texto_grande(l, m, al - m, t, ui_esc(18), 0xE6EAF0, 1);
		/* la siguiente */
		{
			int sx = ai + m, sa = an - ai - 2 * m;
			double se = (double)sa / D->an;

			ap_texto_grande(l, sx, m * 2, sig < D->np ? "La siguiente" : "Es la última", ui_esc(15), 0x9AA4B2, 0);
			if (sig < D->np) {
				lam_pinta(D, sig, l, sx, m * 3, se, 0);
				lz_marco(l, sx - 1, m * 3 - 1, sa + 2, (int)(D->al * se) + 2, 0x8B95A3);
			}
			/* las notas, grandes */
			memset(&no, 0, sizeof no);
			no.tipo = LO_TEXTO;
			no.an = sa;
			no.al = al - (m * 5 + (int)(D->al * se)) - m * 2;
			copia(no.familia, FAM_SANS, sizeof no.familia);
			no.tam = ui_esc(22);
			no.color = 0xF2F5F8;
			no.interlinea = 1.1;
			no.esc = 1;
			no.src = no.texto = D->p[k].notas && D->p[k].notas[0] ? D->p[k].notas : "(Sin notas)";
			no.vf = (u32)strlen(no.src);
			ap_texto_grande(l, sx, m * 4 + (int)(D->al * se) + ui_esc(10), "Notas", ui_esc(15), 0x9AA4B2, 0);
			lam_pinta_obj(D, &no, l, sx, m * 5 + (int)(D->al * se), 1, 0);
		}
		return;
	}
	esc = (double)an / D->an;
	if ((double)al / D->al < esc)
		esc = (double)al / D->al;
	x = (an - (int)(D->an * esc)) / 2;
	y = (al - (int)(D->al * esc)) / 2;
	lam_pinta(D, k, l, x, y, esc, 0);
	if (pase_num[0]) {
		char t[40];

		fmt(t, sizeof t, "Ir a la %s", pase_num);
		lz_rect(l, ui_esc(10), al - ui_esc(46), ap_ancho_grande(t, ui_esc(16), 1) + ui_esc(20), ui_esc(36), 0x000000);
		ap_texto_grande(l, ui_esc(20), al - ui_esc(20), t, ui_esc(16), 0xFFFFFF, 1);
	}
}

static void pase_pinta(void)
{
	pinta_pase_en(&A.l, pase_pag);
	ap_muestra();
	A.sucio = 0;
}

/* la transición de la diapositiva de antes a la nueva (unas 0,45 s) */
static void pase_transicion(int de, int a)
{
	lienzo v, n;
	int tr = a >= 0 && a < D->np ? D->p[a].transicion : 0, paso, pasos = 14, an = A.l.an, al = A.l.al;

	if (!tr || orador || pase_negro || de < 0 || getenv("OFI_SIN_TRANSICIONES")) {
		pase_pinta();
		return;
	}
	if (!lz_nuevo(&v, an, al)) {
		pase_pinta();
		return;
	}
	if (!lz_nuevo(&n, an, al)) {
		lz_suelta(&v);
		pase_pinta();
		return;
	}
	pinta_pase_en(&v, de);
	pinta_pase_en(&n, a);
	for (paso = 1; paso <= pasos; paso++) {
		int t = paso * 256 / pasos, f, c;

		/* suavizado: lento al principio y al final */
		t = (int)(256 * (0.5 - 0.5 * __builtin_cos(paso * 3.14159265 / pasos)));
		switch (tr) {
		case LT_FUNDIDO:
			for (f = 0; f < al; f++)
				for (c = 0; c < an; c++)
					A.l.p[f * A.l.paso + c] = lz_mezcla_color(v.p[f * v.paso + c], n.p[f * n.paso + c], t > 255 ? 255 : t);
			break;
		case LT_DESLIZA: {
			int dx = an - an * t / 256;

			for (f = 0; f < al; f++) {
				u32 *d = A.l.p + f * A.l.paso;

				for (c = 0; c < an; c++)
					d[c] = c < dx ? v.p[f * v.paso + c + (an - dx)] : n.p[f * n.paso + c - dx];
			}
			break;
		}
		case LT_CORTINA: {
			int bx = an * t / 256;

			for (f = 0; f < al; f++)
				for (c = 0; c < an; c++)
					A.l.p[f * A.l.paso + c] = c < bx ? n.p[f * n.paso + c] : v.p[f * v.paso + c];
			break;
		}
		default: {
			/* acercar: la nueva crece desde el centro */
			int w = an * t / 256, h = al * t / 256;

			lz_copia(&A.l, 0, 0, &v, 0, 0, an, al);
			if (w > 0 && h > 0)
				lz_imagen(&A.l, n.p, an, al, (an - w) / 2, (al - h) / 2, w, h, 0);
			break;
		}
		}
		ap_muestra();
		so_duerme(so_hz() / 32 ? so_hz() / 32 : 1);
	}
	lz_suelta(&v);
	lz_suelta(&n);
	pase_pinta();
}

static void pase_ir(int k)
{
	int de = pase_pag;

	if (k < 0)
		k = 0;
	if (k >= D->np) {
		/* tras la última: la pantalla negra que lo dice; otra vez, se sale */
		if (pase_pag >= D->np) {
			vista = V_NORMAL;
			so_pantalla_completa(A.v, 0);
			A.sucio = 1;
			return;
		}
		pase_pag = D->np;
		lz_rect(&A.l, 0, 0, A.l.an, A.l.al, 0x000000);
		ap_texto_grande(&A.l, ui_esc(30), ui_esc(50), "Fin del pase. Haga clic o pulse una tecla para salir.", ui_esc(16), 0xD0D5DC, 0);
		ap_muestra();
		dice("presenta: pase: fin");
		return;
	}
	pase_pag = k;
	dice("presenta: pase: diapositiva %d", k + 1);
	pase_transicion(de >= D->np ? -1 : de, k);
}

static void pase_empieza(int desde)
{
	if (E.foto_pendiente)
		led_foto(&E);
	E.edita = 0;
	lam_reparte(D);
	vista = V_PASE;
	pase_negro = 0;
	pase_num[0] = 0;
	pase_desde = ap_ms();
	pase_pag = desde;
	while (pase_pag < D->np && D->p[pase_pag].oculta)
		pase_pag++;
	if (pase_pag >= D->np)
		pase_pag = desde;
	so_pantalla_completa(A.v, 1);
	so_puntero(A.v, SO_P_FLECHA);
	dice("presenta: pase desde %d%s", pase_pag + 1, orador ? " (vista del orador)" : "");
	A.sucio = 1;
}

static void pase_acaba(void)
{
	vista = V_NORMAL;
	E.pag = pase_pag < D->np ? pase_pag : D->np - 1;
	so_pantalla_completa(A.v, 0);
	dice("presenta: pase acabado");
	A.sucio = 1;
}

static void pase_suceso(const so_suceso *s)
{
	if (s->clase == SO_TECLA) {
		u32 t = s->tecla;

		if (pase_pag >= D->np && t != SO_T_IZQUIERDA && t != SO_RETROCESO && t != SO_T_RE_PAG) {
			pase_acaba();
			return;
		}
		if (t >= '0' && t <= '9' && largo(pase_num) < 4) {
			char b[2] = { (char)t, 0 };

			anade(pase_num, b, sizeof pase_num);
			pase_pinta();
			return;
		}
		switch (t) {
		case SO_ESC: pase_acaba(); return;
		case SO_INTRO:
			if (pase_num[0]) {
				int k = atoi(pase_num) - 1;

				pase_num[0] = 0;
				pase_ir(k);
				return;
			}
			/* fall through */
		case ' ':
		case SO_T_DERECHA:
		case SO_T_ABAJO:
		case SO_T_AV_PAG:
		case 'n':
			pase_ir(pase_siguiente(pase_pag, 1));
			return;
		case SO_T_IZQUIERDA:
		case SO_T_ARRIBA:
		case SO_T_RE_PAG:
		case SO_RETROCESO:
		case 'p': {
			int k = pase_siguiente(pase_pag >= D->np ? D->np : pase_pag, -1);

			if (k >= 0)
				pase_ir(k);
			return;
		}
		case SO_T_INICIO: pase_ir(pase_siguiente(-1, 1)); return;
		case SO_T_FIN: pase_ir(pase_siguiente(D->np, -1)); return;
		case 'o':
		case 'O':
			orador = !orador;
			dice("presenta: vista del orador %s", orador ? "sí" : "no");
			pase_pinta();
			return;
		case 'b':
		case 'B':
		case '.':
			pase_negro = !pase_negro;
			pase_pinta();
			return;
		}
		return;
	}
	if (s->clase == SO_BAJA) {
		if (pase_pag >= D->np)
			pase_acaba();
		else if (s->botones & SO_BOTON_DER) {
			int k = pase_siguiente(pase_pag, -1);

			if (k >= 0)
				pase_ir(k);
		} else
			pase_ir(pase_siguiente(pase_pag, 1));
	} else if (s->clase == SO_RUEDA) {
		int k = pase_siguiente(pase_pag, s->pasos > 0 ? -1 : 1);

		if (k >= 0)
			pase_ir(k);
	}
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
	if (vista == V_CLASIFICADOR) {
		int k = clas_en(s->x, s->y);

		if (s->clase == SO_BAJA) {
			if (k >= 0) {
				led_ir(&E, k);
				if (s->veces >= 2) {
					vista = V_NORMAL;
				} else {
					mini_arrastra = k;
					mini_a = k;
				}
			}
			A.sucio = 1;
		} else if (s->clase == SO_MUEVE && mini_arrastra >= 0) {
			mini_a = k == -2 ? D->np - 1 : k;
			A.sucio = 1;
		} else if (s->clase == SO_SUBE && mini_arrastra >= 0) {
			if (mini_a >= 0 && mini_a != mini_arrastra) {
				E.pag = mini_arrastra;
				mueve_diapo(mini_a);
				dice("presenta: diapositiva %d llevada a %d", mini_arrastra + 1, mini_a + 1);
			}
			mini_arrastra = -1;
			A.sucio = 1;
		} else if (s->clase == SO_RUEDA) {
			clas_primera -= s->pasos * clas_cols;
			if (clas_primera < 0)
				clas_primera = 0;
			A.sucio = 1;
		}
		return;
	}
	/* las miniaturas */
	if ((s->x < mini_an && s->y >= vista_y && mini_arrastra < 0) || mini_arrastra >= 0) {
		int k = mini_en(s->x, s->y);

		if (s->clase == SO_BAJA && k >= 0) {
			led_ir(&E, k);
			notas_foco = 0;
			if (s->botones & SO_BOTON_DER)
				so_menu(A.v, s->x, s->y, "Cortar|Copiar|Pegar|-|Al frente|Al fondo|-|Duplicar la diapositiva|Borrar la diapositiva", 7, M_DERECHO);
			else {
				mini_arrastra = k;
				mini_a = k;
			}
		} else if (s->clase == SO_MUEVE && mini_arrastra >= 0) {
			mini_a = k == -2 ? D->np - 1 : k;
		} else if (s->clase == SO_SUBE && mini_arrastra >= 0) {
			if (mini_a >= 0 && mini_a != mini_arrastra) {
				E.pag = mini_arrastra;
				mueve_diapo(mini_a);
			}
			mini_arrastra = -1;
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
	/* las notas */
	if (con_notas && s->y >= notas_y && s->x >= mini_an && !E.arrastra) {
		if (s->clase == SO_BAJA) {
			notas_foco = 1;
			E.edita = 0;
			notas_cur = D->p[E.pag].notas ? (u32)strlen(D->p[E.pag].notas) : 0;
			A.sucio = 1;
		}
		return;
	}
	if (s->clase == SO_BAJA) {
		if (notas_foco)
			led_foto(&E);
		notas_foco = 0;
	}
	if (led_raton(&E, s)) {
		if (s->clase == SO_BAJA && (s->botones & SO_BOTON_DER))
			so_menu(A.v, s->x, s->y, "Cortar|Copiar|Pegar|-|Al frente|Al fondo|-|Duplicar la diapositiva|Borrar la diapositiva|Borrar lo elegido",
				led_obj(&E) ? 0 : (1 | 2 | 16 | 32 | 512), M_DERECHO);
		if (s->clase == SO_BAJA || s->clase == SO_SUBE)
			led_dice(&E, "presenta");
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
	if (t == SO_T_F5) {
		pase_empieza(mayus ? E.pag : 0);
		return;
	}
	if (t == SO_T_F1) {
		orden(AP_AYUDA);
		return;
	}
	if (ctrl) {
		switch (t) {
		case 21: orden(O_NUEVO); return;		/* Ctrl+U */
		case 1: orden(O_ABRIR); return;			/* Ctrl+A */
		case 7: orden(mayus ? O_GUARDAR_COMO : O_GUARDAR); return;	/* Ctrl+G */
		case 16: orden(O_IMPRIMIR); return;		/* Ctrl+P */
		case 13: orden(O_NUEVA_DIAPO); return;		/* Ctrl+M */
		case 26: orden(O_DESHACER); return;		/* Ctrl+Z */
		case 25: orden(O_REHACER); return;		/* Ctrl+Y */
		}
		if (t == SO_T_RE_PAG) {
			orden(O_SUBIR);
			return;
		}
		if (t == SO_T_AV_PAG) {
			orden(O_BAJAR);
			return;
		}
	}
	if (notas_foco && vista == V_NORMAL) {
		notas_tecla(s);
		A.sucio = 1;
		return;
	}
	if (vista == V_CLASIFICADOR) {
		int k = E.pag;

		switch (t) {
		case SO_T_DERECHA: k++; break;
		case SO_T_IZQUIERDA: k--; break;
		case SO_T_ABAJO: k += clas_cols; break;
		case SO_T_ARRIBA: k -= clas_cols; break;
		case SO_INTRO: vista = V_NORMAL; break;
		case SO_T_SUPR: borra_diapo(); k = E.pag; break;
		case SO_ESC: vista = V_NORMAL; break;
		}
		if (k != E.pag && k >= 0 && k < D->np)
			led_ir(&E, k);
		A.sucio = 1;
		return;
	}
	if (led_tecla(&E, s)) {
		A.sucio = 1;
		return;
	}
	if (!led_escribiendo(&E) && !led_obj(&E)) {
		if (t == SO_T_AV_PAG || t == SO_T_ABAJO || t == SO_T_DERECHA) {
			led_ir(&E, E.pag + 1);
			A.sucio = 1;
		} else if (t == SO_T_RE_PAG || t == SO_T_ARRIBA || t == SO_T_IZQUIERDA) {
			led_ir(&E, E.pag - 1);
			A.sucio = 1;
		} else if (t == SO_T_SUPR) {
			borra_diapo();
			A.sucio = 1;
		}
	} else if (t == SO_T_AV_PAG || t == SO_T_RE_PAG) {
		led_ir(&E, E.pag + (t == SO_T_AV_PAG ? 1 : -1));
		A.sucio = 1;
	}
}

/* ---- sin ventana ---- */
static int ppm(const lienzo *l, const char *r)
{
	FILE *f = fopen(r, "wb");
	int x, y;

	if (!f)
		return -1;
	fprintf(f, "P6\n%d %d\n255\n", l->an, l->al);
	for (y = 0; y < l->al; y++)
		for (x = 0; x < l->an; x++) {
			u32 c = l->p[y * l->paso + x];

			fputc((c >> 16) & 255, f);
			fputc((c >> 8) & 255, f);
			fputc(c & 255, f);
		}
	fclose(f);
	return 0;
}

static int sin_ventana(const char *args)
{
	char a0[64], a1[900], a2[900], a3[64], a4[64];
	u32 n;
	u8 *dt;
	const char *e = "";
	lam_doc *d;

	if (!o64_arg(args, 0, a0, sizeof a0) || strncmp(a0, "--", 2))
		return -1;
	if (!strcmp(a0, "--oscuro") || !strcmp(a0, "--claro"))
		return -1;
	letras_inicia();
	o64_letras();
	if (!strcmp(a0, "--plantilla") && o64_arg(args, 1, a1, sizeof a1) && o64_arg(args, 2, a2, sizeof a2)) {
		d = de_plantilla(atoi(a1), -1);
		if (!d || escribe_en(d, a2, formato_ext(a2))) {
			fprintf(stderr, "presenta: no se puede escribir %s\n", a2);
			return 1;
		}
		printf("plantilla %s: %d diapositivas\n", plantillas[atoi(a1) % N_PLANTILLAS], d->np);
		lam_suelta(d);
		return 0;
	}
	if (!o64_arg(args, 1, a1, sizeof a1)) {
		fprintf(stderr, "uso: PRESENTA --convierte ENTRADA SALIDA [--notas] | --vuelca ARCHIVO | --plantilla N SALIDA | --pinta ARCHIVO N SALIDA.ppm ANCHO\n");
		return 2;
	}
	dt = o64_lee(a1, &n, 256u * 1024 * 1024);
	if (!dt) {
		fprintf(stderr, "presenta: no se puede leer %s\n", a1);
		return 1;
	}
	d = lam_abre(dt, n, a1, &e);
	so_suelta(dt);
	if (!d) {
		fprintf(stderr, "presenta: %s: %s\n", a1, e);
		return 1;
	}
	lam_reparte(d);
	if (!strcmp(a0, "--vuelca")) {
		bufer b = { 0 };

		lam_vuelca(d, &b);
		fwrite(b.d, 1, b.n, stdout);
		buf_suelta(&b);
	} else if (!strcmp(a0, "--convierte") && o64_arg(args, 2, a2, sizeof a2)) {
		int f = formato_ext(a2), notas = o64_arg(args, 3, a3, sizeof a3) && !strcmp(a3, "--notas");

		if (f == LFMT_PDF && notas) {
			pdfsal *s = pdf_nuevo();
			bufer b = { 0 };

			lam_pdf(d, s, 0, -1, 1);
			pdf_acaba(s, &b);
			pdf_suelta(s);
			if (o64_escribe(a2, b.d, b.n, &e)) {
				fprintf(stderr, "presenta: %s\n", e);
				return 1;
			}
			buf_suelta(&b);
		} else if (escribe_en(d, a2, f)) {
			fprintf(stderr, "presenta: no se puede escribir %s\n", a2);
			return 1;
		}
		printf("convertido: %s -> %s (%d diapositivas)\n", a1, a2, d->np);
	} else if (!strcmp(a0, "--pinta") && o64_arg(args, 2, a2, sizeof a2) && o64_arg(args, 3, a3, sizeof a3) && o64_arg(args, 4, a4, sizeof a4)) {
		lienzo l;
		int k = atoi(a2) - 1, an = atoi(a4);

		if (an < 16 || an > 8000 || k < 0 || k >= d->np || !lz_nuevo(&l, an, (int)(an * d->al / d->an))) {
			fprintf(stderr, "presenta: --pinta: mal\n");
			return 2;
		}
		lam_pinta(d, k, &l, 0, 0, an / d->an, 0);
		ppm(&l, a3);
		lz_suelta(&l);
	} else {
		fprintf(stderr, "presenta: ¿%s?\n", a0);
		return 2;
	}
	lam_suelta(d);
	return 0;
}

/* ---- el principio ---- */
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
	if (!ap_inicia("presenta", "Presentaciones", 1180, 760))
		return 1;
	o64_letras();
	so_maximiza(A.v);
	A.con_cinta = 1;
	A.cinta.p = pestanas;
	A.cinta.n = NP(pestanas);
	A.cinta.activa = 1;
	A.cinta.rapidos = rapidos;
	A.cinta.n_rapidos = n;
	A.menu = "Acerca de Presentaciones";
	D = de_plantilla(0, -1);
	if (!D)
		return 1;
	led_inicia(&E, D);
	E.al_cambiar = avisa_cambio;
	guardada = E.version;
	if (o64_arg(args, 0, a, sizeof a))
		abre(a);
	else
		o64_ofrece_recuperar("HPRE", abre_copia);
	pon_titulo();
	dice("presenta: lista (%dx%d), tema %s, %d diapositivas", A.l.an, A.l.al, ui_t->nombre, D->np);
	while (!A.sale) {
		u32 ms = 0;

		if (E.foto_pendiente) {
			/* la foto de deshacer al segundo de dejar de escribir */
			u32 pasado = (so_tics() - E.t_cambio) * 1000 / (so_hz() ? so_hz() : 1);

			if (pasado >= 1000)
				led_foto(&E);
			else
				ms = 1000 - pasado;
		}
		{
			u32 m2 = o64_auto(E.version, guardada, "HPRE", escribe_copia, ruta, formato, ruta[0] ? sin_carpeta(ruta) : "");

			if (m2 && (!ms || m2 < ms))
				ms = m2;
		}
		if (vista == V_PASE && orador && !ms)
			ms = 1000;	/* (el reloj del orador) */
		if (!ap_espera(&s, ms)) {
			if (vista == V_PASE) {
				if (A.sucio || orador)
					pase_pinta();
			} else if (A.sucio)
				pinta();
			continue;
		}
		if (vista == V_PASE) {
			if (s.clase == SO_TAMANO) {
				ap_tamano(s.x, s.y);
				pase_pinta();
			} else if (s.clase == SO_CERRAR)
				pase_acaba();
			else
				pase_suceso(&s);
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
	dice("presenta: adiós");
	ap_fin();
	return 0;
}
