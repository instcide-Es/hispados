/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/equipo/ops.h - Hispa-64, ARCHIVOS: lo que se hace con
 * los archivos, aparte de lo que se ve (POSIX, con musl; también en Linux
 * para las pruebas):
 *
 *   - leer una carpeta (el nombre, el tamaño, la fecha, la clase por la
 *     extensión) y ordenarla;
 *   - los trabajos de fondo, cada uno en su hilo (copiar, mover, mandar a la
 *     Papelera, borrar, restaurar, vaciar la Papelera): la ventana no se
 *     para; cada uno lleva lo hecho y lo que falta (octetos y archivos), se
 *     puede cancelar, y pregunta lo que haya que preguntar («¿Reemplazar?»)
 *     a la ventana, esperando la respuesta;
 *   - la Papelera de cada usuario, la de freedesktop.org (la de Linux):
 *     $HOME/.local/share/Trash en el volumen de la casa y .Trash-UID en la
 *     raíz de cada otro volumen (la memoria USB lleva la suya), con su
 *     .trashinfo (de dónde era y cuándo se tiró): restaurar la pone donde
 *     estaba;
 *   - los volúmenes: las carpetas de «/» que son un montaje (su st_dev),
 *     con su sistema de archivos (statfs), su etiqueta (FS_IOC_GETFSLABEL),
 *     lo que mide y lo libre; expulsar (sync y umount2);
 *   - buscar por el nombre (sin mirar mayúsculas ni tildes) en una carpeta y
 *     las de dentro, en un hilo, con lo hallado a medida que sale; y medir
 *     una carpeta (lo que ocupa, cuántos archivos y carpetas), en otro.
 *
 * Con EQUIPO_RAIZ=carpeta (las pruebas en Linux), los «volúmenes» son las
 * carpetas de esa, y expulsar la renombra a .expulsado-NOMBRE.
 */
#ifndef EQ_OPS_H
#define EQ_OPS_H
#include <pthread.h>
#include <stdint.h>
#include "so.h"

#define RUTA 1024

/* ---- las clases de archivo (por la extensión) ---- */
enum {
	K_CARPETA, K_ARCHIVO, K_TEXTO, K_DOCUMENTO, K_HOJA, K_PDF, K_IMAGEN, K_MUSICA, K_VIDEO,
	K_COMPRIMIDO, K_PROGRAMA, K_WEB, K_CODIGO, K_N
};
int op_clase(const char *nombre, int carpeta);
const char *op_clase_nombre(int k, const char *ext);	/* «Documento de texto», «Imagen PNG»... */
int op_icono_clase(int k);				/* el PI_* */

/* ---- una entrada de una carpeta ---- */
typedef struct {
	char *nombre;		/* lo que se ve */
	char *ruta;		/* la ruta entera (de buscar y de la Papelera); NULL: carpeta + nombre */
	char *origen;		/* (Papelera) de dónde era */
	char *info;		/* (Papelera) su .trashinfo */
	u64 tam;
	i64 mtime, borrado;
	u32 modo;
	u8 carpeta, oculto, clase, elegido;
	/* la miniatura (la hace el hilo de las miniaturas) */
	u32 *mini;
	u16 mini_an, mini_al;
	u8 mini_est;		/* 0 sin pedir, 1 pedida, 2 hecha, 3 no se puede */
} entrada;

typedef struct {
	entrada *e;
	int n, cabe;
} lista;

void ls_vacia(lista *l);
entrada *ls_nueva(lista *l);
/* lee la carpeta (0 si va bien; si no, el errno) */
int op_lee_carpeta(const char *ruta, lista *l);
enum { ORD_NOMBRE, ORD_TAMANO, ORD_CLASE, ORD_FECHA, ORD_ORIGEN, ORD_BORRADO };
/* ordena los índices v[0..n) de la lista (las carpetas, siempre delante) */
void op_ordena(const lista *l, int *v, int n, int orden, int desc);
/* ¿lleva «b» el nombre? (sin mayúsculas ni tildes) */
int op_contiene(const char *nombre, const char *b);
/* la ruta de la entrada (en d) */
void op_ruta_de(const char *carpeta, const entrada *e, char *d);
/* une carpeta y nombre */
void op_une(const char *a, const char *b, char *d);
/* la carpeta de arriba (0 si ya es «/») */
int op_arriba(const char *r, char *d);
/* un nombre libre en la carpeta: «nombre (2).ext», «nombre (3).ext»... */
void op_nombre_libre(const char *carpeta, const char *nombre, char *d, const char *pegote);
/* ¿vale el nombre para un archivo? (si no, en *por_que, por qué) */
int op_nombre_vale(const char *n, const char **por_que);
/* el texto del error de errno, en español y para la gente */
const char *op_error(int e);

/* ---- los trabajos de fondo ---- */
enum { TR_COPIAR, TR_MOVER, TR_PAPELERA, TR_BORRAR, TR_RESTAURAR, TR_VACIAR };
enum { TF_CONTANDO, TF_HACIENDO, TF_HECHO, TF_CANCELADO, TF_ERROR };
enum { RESP_NADA, RESP_REEMPLAZAR, RESP_SALTAR, RESP_LOS_DOS, RESP_CANCELAR, RESP_BORRAR };
enum { PREG_NADA, PREG_EXISTE, PREG_SIN_PAPELERA };

typedef struct trabajo {
	int clase;
	char **de;		/* lo de origen (rutas enteras) */
	char **info;		/* (restaurar) sus .trashinfo */
	char **a;		/* (restaurar) a dónde vuelve cada uno */
	int n;
	char destino[RUTA];	/* (copiar, mover) la carpeta */
	/* cómo va (lo lee la ventana: con el cerrojo, o tal cual: son números) */
	volatile u64 hecho, total;
	volatile u32 arch_hechos, arch_total;
	volatile int fase;
	volatile int cancela;
	char actual[256];
	char error[400];
	int errores;		/* los que no se han podido (y siguió) */
	/* la pregunta a la ventana */
	volatile int pregunta;
	char preg_nombre[256];
	u64 preg_tam_nuevo, preg_tam_viejo;
	i64 preg_fecha_nuevo, preg_fecha_viejo;
	volatile int respuesta;
	int todos;		/* la respuesta vale para los demás */
	int resp_todos;
	/* lo hecho, para deshacer (de -> a) */
	char **h_de, **h_a;
	int n_h, cabe_h;
	char ultimo[RUTA];	/* lo último hecho (para elegirlo al acabar) */
	pthread_mutex_t m;
	pthread_cond_t c;
	pthread_t hilo;
	int visto;		/* la ventana ya lo ha recogido */
	char *buf;		/* (el hilo) por donde pasan los datos al copiar */
} trabajo;

/* empieza un trabajo (copia las rutas); NULL si no se puede */
trabajo *tr_empieza(int clase, char **de, int n, const char *destino);
/* (restaurar) con los .trashinfo y a dónde */
trabajo *tr_restaura(char **de, char **info, char **a, int n);
/* la respuesta a su pregunta */
void tr_responde(trabajo *t, int r, int todos);
/* ¿ha acabado? (y entonces, se puede soltar) */
int tr_acabado(trabajo *t);
void tr_suelta(trabajo *t);
/* el nombre de lo que hace («Copiando», «Moviendo»...) */
const char *tr_nombre(const trabajo *t);

/* ---- la Papelera ---- */
/* las carpetas de Papelera de este usuario que hay (la de la casa, y las
 * .Trash-UID de cada volumen); lee todas en l */
int pp_lee(lista *l);
int pp_hay_algo(void);
/* la Papelera para una ruta (la carpeta «Trash» de su volumen; 0 si no hay) */
int pp_para(const char *ruta, char *d, int crea);

/* ---- los volúmenes ---- */
enum { VO_DISCO, VO_USB, VO_SISTEMA, VO_EFI, VO_CASA, VO_UNIDAD };
typedef struct {
	char ruta[96];		/* «/usb0p1» */
	char dispositivo[64];	/* «usb0p1» */
	char etiqueta[128];	/* «DATOS» (o «») */
	char nombre[160];	/* lo que se ve: «DATOS», «Memoria USB», «Disco local» */
	char fs[16];		/* «FAT32», «exFAT», «NTFS»... */
	int clase;
	int solo_leer;
	u64 total, libre;
	/* [h64-ext4] una partición de Linux que no se puede leer (cifrada con
	 * LUKS, LVM, un ext4 con funciones que aquí no se leen): por qué. No
	 * está montada: su «ruta» no existe y no se abre, solo se enseña */
	char no_lee[64];
	int sin_cerrar;		/* [h64-ext4] de Linux y no se cerró bien: puede faltar lo último */
} volumen;
/* los volúmenes que hay (hasta max) */
int vo_lee(volumen *v, int max);
/* el volumen de una ruta (-1 ninguno) */
int vo_de(const volumen *v, int n, const char *ruta);
/* expulsar: 0 bien; si no, el errno */
int vo_expulsa(const volumen *v);
/* ¿ha cambiado algo de los volúmenes desde la última vez? (lo mira barato) */
int vo_cambio(void);

/* ---- buscar y medir, en su hilo ---- */
typedef struct {
	char carpeta[RUTA];
	char que[256];
	volatile int acaba, acabado;
	volatile u32 carpetas;
	pthread_mutex_t m;
	lista hallado;		/* con el cerrojo */
	int ocultos;
	pthread_t hilo;
} busqueda;
busqueda *bu_empieza(const char *carpeta, const char *que, int ocultos);
void bu_para(busqueda *b);	/* para y suelta */

typedef struct {
	char **rutas;
	int n;
	volatile u64 octetos;
	volatile u32 archivos, carpetas;
	volatile int acaba, acabado;
	pthread_t hilo;
} medida;
medida *me_empieza(char **rutas, int n);
void me_para(medida *m);

/* ---- las miniaturas, en su hilo ---- */
/* pide la miniatura de una imagen (lado: lo más que mide); cuando está, la
 * da mi_toma (y la guarda en $HOME/.cache/miniaturas) */
void mi_pide(const char *ruta, int lado);
/* una hecha: su ruta en r; los puntos (de malloc) y lo que mide; 0 si no hay */
int mi_toma(char *r, u32 **px, int *an, int *al);
void mi_olvida(void);	/* tira lo pedido (al cambiar de carpeta) */
int mi_ocupado(void);	/* ¿queda algo por hacer o por recoger? */

#endif
