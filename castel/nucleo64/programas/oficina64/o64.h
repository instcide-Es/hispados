/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/oficina64/o64.h - lo común de los programas nuevos de
 * la Oficina 64 (Presentaciones, Publicaciones, Datos y Facturas: docs/64/
 * HISPA-64.md, «La oficina 64, tanda 3»), encima de los accesorios (ap.h: la
 * ventana, la cinta, los cuadros, el tema) y de la biblioteca de la oficina
 * (oficina/comun):
 *
 *   - las letras: las DejaVu de dentro y las TrueType del sistema y del
 *     usuario (las carpetas de siempre de Hispa-64; lo que ponga la tanda de
 *     las letras va en /sistema/letras y se lee sin tocar nada aquí);
 *   - deshacer sin límite: una pila de fotos del documento (lo que el
 *     programa sabe escribir de sí mismo), hasta 256 MB entre todas;
 *   - el guardado automático y recuperar tras un cierre (con hoy.h: las
 *     copias en $HOME/.config/oficina/recupera/), con la misma pregunta que
 *     Pluma y Cuentas;
 *   - escribir un archivo de una vez (a otro y renombrar: nunca a medias);
 *   - el cuadro de abrir y guardar (archivo_hoy.h) con su vuelta;
 *   - el PDF al momento (al lado del documento) e imprimir (IPP).
 */
#ifndef O64_H
#define O64_H
#include "ap.h"
#include "archivo_hoy.h"
#include "pdfsal.h"

/* las letras de la DejaVu y las de las carpetas del sistema y del usuario
 * (cuántas TrueType de fuera se han leído) */
int o64_letras(void);

/* ---- deshacer sin límite ---- */
typedef struct {
	u8 **foto;
	u32 *n;
	int cuantas, cabe;
	int actual;		/* la foto de lo que se ve ahora */
	size_t octetos;
} o64_pila;
/* la foto de cómo ha quedado el documento tras un cambio (se copia); lo
 * que había para rehacer se tira */
void o64_pila_pon(o64_pila *p, const void *d, u32 n);
/* la foto de antes (deshacer) o la de después (rehacer); NULL si no hay */
const u8 *o64_pila_atras(o64_pila *p, u32 *n);
const u8 *o64_pila_adelante(o64_pila *p, u32 *n);
int o64_pila_puede_atras(const o64_pila *p);
int o64_pila_puede_adelante(const o64_pila *p);
void o64_pila_vacia(o64_pila *p);

/* ---- escribir y leer archivos ---- */
/* de una vez (a RUTA.tmp y renombrar). 0 si va bien; si no, en *error por qué */
int o64_escribe(const char *ruta, const void *d, u32 n, const char **error);
/* entero (de so_pide, con un 0 detrás); NULL si no se puede */
u8 *o64_lee(const char *ruta, u32 *n, u32 max);
/* la ruta con otra extensión («carta.pre» → «carta.pdf») */
void o64_otra_ext(const char *ruta, const char *ext, char *d, u32 cabe);

/* ---- el guardado automático ---- */
/* lo llama el programa cuando no llega nada (ap_espera con plazo): si toca,
 * escribe la copia con «escribe(ruta)» (en su formato propio, «ext») y la
 * apunta. Da las milésimas de espera hasta la siguiente (0: sin plazo) */
u32 o64_auto(u32 version, u32 guardada, const char *ext, int (*escribe)(const char *ruta),
	     const char *original, int formato, const char *titulo);
/* al empezar: si quedó una copia de un cierre de golpe, la pregunta de
 * siempre («Abrir la copia», «Ahora no», «Tirarla»); con «Abrir la copia»,
 * abre(copia, original, formato) */
void o64_ofrece_recuperar(const char *ext, void (*abre)(const char *copia, const char *original, int formato));

/* ---- abrir y guardar ---- */
/* el cuadro de abrir (guardar = 0) o guardar como (1): «tipos»
 * («Presentaciones (PRE, ODP, PPTX)|Todos los archivos») y sus extensiones;
 * «nombre» lo propuesto; «tipo» el elegido al abrirlo. Al elegir,
 * hecho(ruta, tipo) */
void o64_dialogo(int guardar, const char *titulo, const char *tipos, const char *const *exts, const char *nombre, int tipo,
		 void (*hecho)(const char *ruta, int tipo));

/* ---- el PDF ---- */
/* escribe el PDF (pdf_acaba) en ruta; 0 si va bien (y avisa) */
int o64_pdf_escribe(pdfsal *s, const char *ruta);
/* imprimir un PDF ya hecho (so_imprime); dice lo que pasa en la barra */
void o64_imprime(const char *pdf, const char *titulo);

/* ---- los argumentos ---- */
/* el argumento i (desde 0; sin las comillas; «--oscuro» y «--claro» no
 * cuentan): en d. 0 si no hay */
int o64_arg(const char *args, int i, char *d, u32 cabe);

/* ---- el color ---- */
/* «#RRGGBB» ↔ 0xRRGGBB */
u32 o64_color(const char *s, u32 si_no);
void o64_color_txt(u32 c, char *d);
/* el texto que se lee sobre un fondo (negro o blanco, el de más contraste) */
u32 o64_tinta_sobre(u32 fondo);

/* ---- los documentos de las gamas de antes (comun/retro.h) ---- */
/* al guardar uno que se abrió de un formato viejo (clase: RETRO_*): pregunta
 * «Guardar en el formato nuevo» (lo de serie), «Guardar como...» o Cancelar;
 * f recibe 0, 1 o 2 (o -1). «original» y «nuevo», los dos archivos (el
 * original no se toca nunca) */
void o64_pregunta_viejo(int clase, const char *original, const char *nuevo, void (*f)(int));
/* lo que se dice al abrirlo (en d): «de Presentaciones de Hispa-386; al
 * guardar se pasa al formato nuevo (X.HPRE) sin tocar el original» */
void o64_dice_viejo(int clase, const char *nuevo, char *d, u32 cabe);

#endif
