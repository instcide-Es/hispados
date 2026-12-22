/* =============================================================================
 *  gestdesc/cola.h - (GESTOR, 22/12/2026) la lista del gestor de descargas de
 *  Hispa-Pentium (GESTDESC.BIN): las descargas y los paquetes de enlaces, el
 *  orden de la cola, cuántas a la vez, el límite de velocidad, comprobar al
 *  acabar (el tamaño, la huella SHA-256 y Escudo), guardarla (sigue al
 *  cerrar y al reiniciar) y lo que le mandan los demás (las .ENT). Quien
 *  baja es el motor común (descargas/motor.c y DESCARGA.BIN /TRABAJO=).
 *  Sin ventana: la ventana es gestdesc.c (y la prueba del anfitrión,
 *  prueba_cola.c, usa esto mismo). Todo en UTF-8.
 *  Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * ============================================================================= */
#ifndef GESTDESC_COLA_H
#define GESTDESC_COLA_H

#include "../descargas/motor.h"
#include "sha256.h"

#define GD_MAX 256		/* descargas en la lista */
#define GD_PAQ 64		/* paquetes de enlaces */

/* el estado de una descarga */
enum {
	GD_COLA = 1,		/* en la cola: se bajará cuando le toque */
	GD_BAJANDO,		/* el motor la está bajando (o conectando, o reintentando) */
	GD_PAUSA,		/* parada por el usuario (lo bajado sigue en DESTINO.PAR) */
	GD_COMPRUEBA,		/* acabada: mirando el tamaño y la huella */
	GD_ESCUDO,		/* acabada: Escudo la revisa */
	GD_HECHA,
	GD_FALLIDA,		/* no se ha podido (el porqué, en error) */
	GD_CANCELADA
};
/* lo que ha dado comprobarla (en GD_HECHA y GD_FALLIDA). (GD-1) con la huella
 * o el tamaño distintos NO queda hecha: GD_FALLIDA, y el archivo se aparta
 * (NOMBRE.MAL: ya no es un .EXE con su nombre en la carpeta) */
enum { GD_R_NADA = 0, GD_R_BIEN, GD_R_HUELLA_BIEN, GD_R_HUELLA_MAL, GD_R_TAMANO_MAL, GD_R_VIRUS };
/* Escudo: sin mirar, limpio, no está instalado */
enum { GD_E_NADA = 0, GD_E_LIMPIO, GD_E_SIN, GD_E_NO_REVISADO, GD_E_APAGADO };	/* (J-3) APAGADO: Escudo tiene apagado «revisar las descargas» (su código 5): tampoco es «limpio» */	/* (NO_REVISADO: Escudo ha acabado con otro código: nunca «limpio») */

typedef struct {
	int est;		/* GD_* */
	int paq;		/* su paquete (1..GD_PAQ) o 0 */
	int motor;		/* su trabajo en el motor (-1: ninguno) */
	int fijo;		/* el nombre lo ha dado quien la mandó: no se cambia por el del servidor */
	int res, escudo;	/* GD_R_*, GD_E_* */
	int programa;		/* lo bajado es un programa (no se abre solo: nada bajado se ejecuta) */
	int al_cerrar;		/* (pausada al cerrar el programa: vuelve a la cola) */
	unsigned hecho, total, max;
	unsigned vel;		/* octetos por segundo (suavizado) */
	unsigned v_hecho, v_t;	/* (para la velocidad) */
	unsigned vel_puesta;	/* el límite que se le ha dado al motor (K/s) */
	char url[DSC_URL];
	char destino[DSC_RUTA];
	char sha[65];		/* la huella que se espera (en minúsculas) o «» */
	char *galleta;		/* la de la página (del Navegador) o NULL */
	char texto[200];	/* lo que dice el motor («Bajando», «Reintentando (2 de 5)»...) */
	char error[260];	/* por qué no se ha podido */
	char mal[DSC_RUTA];	/* (GD-1) lo bajado con la huella o el tamaño distintos, apartado con este nombre (NOMBRE.MAL) o «» */
	/* comprobar */
	int c_m;		/* el archivo abierto (-1) */
	unsigned c_hecho;
	sha256_ctx c_sha;
	int esc_t;		/* la tarea de Escudo */
} gd_item;

typedef struct {
	int usado, abierto;
	char nombre[96];
} gd_paquete;

extern gd_item *gd[GD_MAX];
extern int gd_n;
extern gd_paquete gd_paq[GD_PAQ + 1];	/* (el 0 no se usa) */
extern int gd_simultaneas;		/* 1 a 4 */
extern unsigned gd_limite;		/* K/s entre todas (0: sin límite) */
extern int gd_vigila;			/* vigilar el portapapeles */
extern int gd_sucio;			/* hay que guardar la lista */
extern const char *gd_error;		/* por qué no se ha podido lo último */

/* lo que pone quien lo enlaza (gestdesc.c en Hispa; prueba_cola.c en el
 * anfitrión): el reloj, leer un archivo a trozos y el puerto serie */
unsigned gd_tics(void);
unsigned gd_hz(void);
int gd_abre_leer(const char *ruta8);	/* -1 si no */
int gd_lee(int m, void *d, int n);	/* cuántos (0 al final, -1 error) */
void gd_cierra_archivo(int m);
void gd_serie(const char *t8);
void gd_duerme(void);			/* un poco (unos 50 ms) */
/* Escudo sin esperar: lanza «ESCUDO /DESCARGA "ruta"» (con comillas: la ruta
 * puede llevar espacios) y da su tarea; -1 si no hay Escudo, -2 si no se
 * puede lanzar. Y si esa tarea ha acabado: su código (0 limpio, 1 algo malo,
 * otro: no revisado), o -1 si sigue */
int gd_escudo_lanza(const char *ruta8);
int gd_escudo_acabado(int tarea);

/* la lista: dónde se guarda (la carpeta del motor), cargarla y guardarla */
int gd_inicia(void);
int gd_carga(void);
int gd_guarda(void);

/* una línea de lo pegado: «dirección», «dirección  huella» (o «sha256:huella»).
 * 1 si es una dirección (url y sha, en minúsculas o «»), 0 si está vacía,
 * -1 si no es una dirección http(s), -2 si lo de detrás no es una huella */
int gd_linea(const char *l, char *url, int cabe, char *sha);
/* un paquete nuevo (su número) o 0 si no caben */
int gd_paquete_nuevo(const char *nombre);
/* una descarga a la lista (al final): con destino (el archivo entero, fijo)
 * o con carpeta (el nombre sale de la dirección; al acabar, el del
 * servidor). Da su índice o -1 (gd_error) */
int gd_anade(const char *url, const char *carpeta, const char *destino, const char *sha,
	     const char *galleta, unsigned max, int paq);
/* lo que deja otro programa (un .ENT: «clave=valor» por línea) */
int gd_entrada(const char *texto);
/* (GD-5) ¿vale como archivo de destino? Con su unidad («C:\\...»), sin letras
 * de control ni comillas y sin pasarse de largo; 0 si vale (si no, gd_error).
 * La misma para lo que se añade y para la lista guardada */
int gd_destino_vale(const char *r);

/* sin esperar: el motor, lo que acaba, lo que toca empezar, comprobar.
 * Da 1 si ha cambiado algo que se vea */
int gd_atiende(void);
/* al cerrar: lo que baja se pausa (y vuelve a la cola al abrir) y se guarda */
void gd_cierra(void);

/* lo que se puede hacer con una (i) o con un paquete entero (gd_*_paq) */
int gd_pausa(int i);
int gd_reanuda(int i);
int gd_cancela(int i);
int gd_reintenta(int i);
int gd_quita(int i);		/* (lo bajado a medias se borra; lo acabado, y lo apartado como .MAL, se queda en el disco) */
int gd_se_puede(int i, int que);	/* ¿se puede? que: 'p' pausar, 'r' reanudar, 'c' cancelar, 'i' reintentar */
void gd_quita_paquete(int p);
/* el orden: sube o baja un bloque (una descarga sin paquete o un paquete
 * entero); i es una descarga (dentro de su paquete, entre las suyas) o, con
 * paq, el paquete. 1 si se ha movido */
int gd_mueve(int i, int paq, int arriba);

/* los textos (UTF-8) */
void gd_texto_estado(const gd_item *it, char *d, int cabe);
void gd_texto_tamano(unsigned n, char *d, int cabe);	/* «12,3 MB» */
void gd_texto_tiempo(unsigned s, char *d, int cabe);	/* «3 min 20 s» */
const char *gd_nombre(const gd_item *it);		/* lo de detrás de la última barra */
void gd_carpeta_de(const gd_item *it, char *d, int cabe);
/* lo de un paquete: cuántas, octetos, velocidad, cuántas en cada estado */
void gd_suma_paquete(int p, int *n, unsigned *hecho, unsigned *total, unsigned *vel, int *bajando, int *cola, int *hechas, int *mal);

#endif
