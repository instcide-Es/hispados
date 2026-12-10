/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/lamina.h - las láminas: el documento de
 * Presentaciones (las diapositivas) y de Publicaciones (las páginas de un
 * cartel, un díptico, unas tarjetas): páginas con objetos encima (cuadros
 * de texto, imágenes y formas), su fondo, sus notas y su transición; los
 * marcos de texto enlazados (el texto que no cabe sigue en otro); las guías;
 * los temas y las disposiciones; pintarlas en la pantalla (a cualquier
 * escala, HiDPI) y en un PDF con las mismas medidas; y guardarlas y leerlas
 * (el formato propio .HPRE/.HPUB, un ZIP con lamina.txt y las imágenes; y
 * .ODP y .PPTX en lamina_odp.c y lamina_pptx.c).
 *
 * Las medidas, en puntos (1/72 de pulgada), desde la esquina de arriba a la
 * izquierda de la página. Los colores, 0xRRGGBB.
 */
#ifndef LAMINA_H
#define LAMINA_H
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "pdfsal.h"

enum { LAM_PRESENTA, LAM_PUBLICA };
enum { LO_TEXTO, LO_IMAGEN, LO_FORMA };
enum { LF_RECT, LF_REDONDO, LF_ELIPSE, LF_TRIANGULO, LF_ROMBO, LF_FLECHA, LF_ESTRELLA, LF_LINEA, LF_N };
enum { LA_IZQ, LA_CENTRO, LA_DCHA, LA_JUST };
enum { LV_ARRIBA, LV_MEDIO, LV_ABAJO };
/* el papel del cuadro en la disposición (para los temas) */
enum { LR_LIBRE, LR_TITULO, LR_CUERPO, LR_SUBTITULO, LR_ADORNO /* (la raya del tema: toma su acento) */ };
/* las transiciones del pase */
enum { LT_NINGUNA, LT_FUNDIDO, LT_DESLIZA, LT_CORTINA, LT_ZOOM, LT_N };
/* las disposiciones de una diapositiva */
enum { LD_TITULO, LD_TITULO_CONTENIDO, LD_DOS_COLUMNAS, LD_SOLO_TITULO, LD_IMAGEN_TEXTO, LD_BLANCO, LD_N };

typedef struct {
	int id;			/* único en el documento (para los enlaces) */
	int tipo;		/* LO_* */
	int forma;		/* LF_* (las formas; y el fondo de un cuadro de texto) */
	int papel;		/* LR_* */
	double x, y, an, al;
	int con_relleno;
	u32 relleno;
	double grosor;		/* el borde (0: sin borde) */
	u32 borde;
	/* el texto (también el de dentro de una forma) */
	char *texto;		/* UTF-8; «\n» separa los párrafos; los «\t» del principio, el nivel */
	char familia[48];
	double tam;
	int negrita, cursiva, subrayado;
	u32 color;
	int alin, valin;
	int vinetas;		/* los párrafos con su viñeta */
	int ajusta;		/* encoger la letra si no cabe (Presentaciones) */
	double interlinea;	/* 1 = sencillo */
	double margen;		/* por dentro */
	int columnas;		/* (Publicaciones) el marco en columnas */
	/* la imagen */
	int img;		/* en el almacén del documento (-1 ninguna) */
	/* el marco siguiente de la cadena (su id; 0 ninguno) */
	int sigue;
	/* (lo pone lam_reparte: lo que se ve en este marco) */
	const char *src;	/* el texto de la cadena (el del primer marco) */
	u32 vi, vf;		/* de dónde a dónde (octetos de src) */
	int desborda;		/* no cabe todo y no hay marco siguiente */
	double esc;		/* la escala de la letra (ajusta) */
	int es_cola;		/* es un marco de seguida (su texto es de otro) */
} lam_obj;

typedef struct {
	lam_obj *o;
	int n, cabe;
	u32 fondo, fondo2;	/* el fondo; con «degradado», de fondo arriba a fondo2 abajo */
	int degradado;
	int img_fondo;		/* una imagen de fondo (-1 ninguna) */
	char *notas;		/* las notas del orador */
	int transicion;		/* LT_* */
	int oculta;		/* no sale en el pase */
} lam_pag;

typedef struct {
	u8 *datos;
	u32 n;
	u32 *px;		/* descomprimida (ARGB) */
	int an, al;
	char ext[8];
} lam_img;

typedef struct {
	int clase;		/* LAM_* */
	double an, al;		/* lo que mide cada página */
	lam_pag *p;
	int np, cabe;
	lam_img *img;
	int nimg, cabe_img;
	int tema;		/* (Presentaciones) el tema */
	char titulo[200], autor[120];
	/* (Publicaciones) las guías y los pliegues */
	double guia_x[16], guia_y[16];
	int ngx, ngy;
	double margen;		/* el margen de la página (las guías azules) */
	int pliegues;		/* 1 díptico, 2 tríptico: las rayas de doblar */
	int por_hoja;		/* (tarjetas) cuántas en cada A4 al imprimir */
	int sig_id;
} lam_doc;

/* ---- los temas de las presentaciones ---- */
typedef struct {
	const char *nombre;
	u32 fondo, fondo2;
	int degradado;
	const char *fam_titulo, *fam_texto;
	u32 tinta_titulo, tinta_texto, acento;
	int titulo_negrita;
	int raya;		/* una raya del acento debajo del título */
} lam_tema;
extern const lam_tema lam_temas[];
extern const int lam_n_temas;
extern const char *const lam_nombre_disp[LD_N];
extern const char *const lam_nombre_trans[LT_N];
extern const char *const lam_nombre_forma[LF_N];

/* ---- el documento ---- */
lam_doc *lam_nuevo(int clase, double an, double al);
void lam_suelta(lam_doc *d);
/* una página nueva en «pos» (al final si pos < 0); da su número o -1 */
int lam_pag_nueva(lam_doc *d, int pos);
void lam_pag_borra(lam_doc *d, int i);
/* (auditoría 06/12/2026) lo leído de un archivo, dentro de lo razonable */
void lam_sanea(lam_doc *d);
void lam_pag_mueve(lam_doc *d, int de, int a);
int lam_pag_duplica(lam_doc *d, int i);
/* un objeto nuevo en la página (con lo de siempre ya puesto); NULL si no hay memoria */
lam_obj *lam_obj_nuevo(lam_doc *d, int pag, int tipo);
void lam_obj_borra(lam_doc *d, int pag, int i);
/* al frente (1) o al fondo (0); da su índice nuevo */
int lam_obj_orden(lam_pag *p, int i, int al_frente);
lam_obj *lam_obj_id(lam_doc *d, int id, int *pag);
void lam_obj_pon_texto(lam_obj *o, const char *t);
/* una imagen (el archivo entero) al almacén: su número (-1 si no se lee).
 * La misma dos veces, una vez */
int lam_img_mete(lam_doc *d, const u8 *datos, u32 n, const char *ext);

/* ---- los temas y las disposiciones (Presentaciones) ---- */
void lam_tema_pon(lam_doc *d, int tema);
/* los cuadros de la disposición, en una diapositiva vacía */
void lam_disposicion(lam_doc *d, int pag, int disp, const char *titulo, const char *cuerpo);

/* ---- el texto ---- */
typedef struct {
	u32 ini, fin;		/* los octetos del texto de la línea (sin el salto) */
	double x, y;		/* dónde empieza y su línea de base (en puntos de la página) */
	double ancho;		/* lo que mide */
	double hueco;		/* lo que se añade a cada espacio (justificado) */
	int vineta;		/* lleva viñeta (el primer renglón de un párrafo) */
	int nivel;
	double tam;
} lam_linea;
/* reparte el texto de las cadenas en sus marcos (y el ajuste de la letra) */
void lam_reparte(lam_doc *d);
/* los renglones del marco (lo que se ve en él): hasta «max»; da cuántos */
int lam_lineas(const lam_obj *o, lam_linea *ln, int max);
/* la cara de la letra del objeto (y las falsas) */
int lam_cara(const lam_obj *o, int *falsas);
/* lo que avanza la letra c (puntos) */
double lam_avance(int cara, double tam, u32 c);

/* ---- pintar ---- */
enum { LP_GUIAS = 1, LP_MARCOS = 2, LP_SIN_FONDO = 4 };
/* la página en el lienzo: la esquina en (x0, y0), «esc» puntos de pantalla
 * por punto de la página. «opc»: LP_* (las guías y los bordes de los marcos,
 * para editar) */
void lam_pinta(const lam_doc *d, int pag, lienzo *l, int x0, int y0, double esc, int opc);
/* un objeto solo (para arrastrarlo) */
void lam_pinta_obj(const lam_doc *d, const lam_obj *o, lienzo *l, int x0, int y0, double esc, int opc);

/* ---- el PDF ---- */
/* las páginas de la a a la b (b < 0: hasta el final) a un PDF; con
 * «notas», cada diapositiva con sus notas debajo (A4). 0 si va bien */
int lam_pdf(const lam_doc *d, pdfsal *s, int a, int b, int notas);
/* una página en la página del PDF de ahora, en (ox, oy) y a «esc» (para
 * poner varias en una hoja: las tarjetas); «imgs», de lam_pdf_imgs (las
 * imágenes ya puestas en el PDF; free al acabar) */
int *lam_pdf_imgs(const lam_doc *d);
void lam_pdf_en(const lam_doc *d, pdfsal *s, int pag, double ox, double oy, double esc, int *imgs);

/* ---- guardar y leer ---- */
/* el formato propio (un ZIP: lamina.txt y las imágenes); con «foto», solo
 * el texto (para deshacer: las imágenes siguen en el almacén) */
int lam_escribe(const lam_doc *d, bufer *b, int foto);
/* lee el formato propio (o una foto); NULL si no lo es. En *error, por qué */
lam_doc *lam_lee(const u8 *datos, u32 n, const char **error);
/* vuelve a una foto: el documento se rehace con las imágenes del de antes */
int lam_de_foto(lam_doc *d, const u8 *foto, u32 n);
/* el formato por la extensión o por lo de dentro */
enum { LFMT_PROPIO, LFMT_ODP, LFMT_PPTX, LFMT_PDF, LFMT_386 /* un .PRE o un .PUB de Hispa-386 (lamina_386.c): solo se lee */ };
int lam_formato(const char *ruta, const u8 *d, u32 n);
/* .ODP (lamina_odp.c) y .PPTX (lamina_pptx.c) */
lam_doc *lam_lee_odp(const u8 *datos, u32 n, const char **error);
int lam_escribe_odp(const lam_doc *d, bufer *b);
lam_doc *lam_lee_pptx(const u8 *datos, u32 n, const char **error);
int lam_escribe_pptx(const lam_doc *d, bufer *b);
/* las láminas de la oficina de Hispa-386 y Hispa-486 (.PRE de Presentaciones,
 * .PUB de Publicaciones: lamina_386.c): cada gama abre lo de las de antes */
int lam_es_386(const u8 *datos, u32 n);
lam_doc *lam_lee_386(const u8 *datos, u32 n, const char **error);
/* abrir de un archivo cualquiera de los de arriba (por lo de dentro) */
lam_doc *lam_abre(const u8 *datos, u32 n, const char *ruta, const char **error);
/* lo que dice de él para las pruebas (una línea por página y objeto) */
void lam_vuelca(const lam_doc *d, bufer *b);

/* ---- ayudas ---- */
double lam_cm(double cm);	/* de centímetros a puntos */
/* lo que dice el sitio de una imagen de las plantillas: dónde se añade */
#ifdef OFI_CLASICA
#define LAM_TXT_IMAGEN "Imagen: «Insertar» › «Imagen...»"
#else
#define LAM_TXT_IMAGEN "Imagen: «Añadir» › «Imagen»"
#endif

#endif
