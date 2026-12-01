/* puente.h - el Reproductor de Hispa-64: lo que la ventana (ventana64.c, con
 * la biblioteca de la oficina) pide al «mundo del motor» (el motor de
 * Hispa-Pentium, castel/nucleo32/reproductor, con rp_so64.c; y lo nuevo de
 * Hispa-64: la biblioteca por discos, la radio, los podcasts y el vídeo).
 * Los dos mundos tienen sus so.h, que chocan: haz64.sh junta el del motor
 * en un objeto y deja a la vista solo los nombres rpx_* de aquí. Por eso
 * aquí solo hay tipos de C.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef RPX_PUENTE_H
#define RPX_PUENTE_H
#include <stdint.h>

/* ---- lo general ---- */
int rpx_inicia(int con_lista_de_antes);	/* 0 si va bien */
/* lo que haya que hacer (el motor, la radio, el vídeo, las descargas, la
 * biblioteca), sin pasar de «presupuesto_ms»; 1 si algo ha cambiado */
int rpx_ciclo(int presupuesto_ms);
void rpx_cierra(void);			/* guarda la lista y los ajustes */
const char *rpx_carpeta(void);		/* $HOME/.config/reproductor/ */
const char *rpx_error(void);		/* lo último que ha fallado («» si nada) */
/* ¿un vídeo, por la extensión? (.mpg, .mpeg, .m1v, .vcd: MPEG-1) */
int rpx_es_video(const char *ruta);
int rpx_es_sonido(const char *ruta);	/* lo que sabe tocar el motor (y las listas) */

/* ---- la lista ---- */
int rpx_anade(const char *ruta);	/* un archivo, una carpeta o una lista (.M3U, .PLS, .CUE): las añadidas */
int rpx_n(void);
void rpx_nombre(int i, char *d, int cabe);	/* «Artista — Título» */
void rpx_cancion(int i, char *titulo, int ct, char *artista, int ca, uint32_t *segundos, int *fallo);
int rpx_actual(void);			/* la que suena (o -1) */
void rpx_quita(int i);
void rpx_vacia(void);
void rpx_mueve(int de, int a);
int rpx_guarda_lista(const char *ruta);	/* 0 si va bien */
int rpx_cambios(void);			/* sube con cada cambio de la lista */
uint32_t rpx_duracion_lista(int *sin_saber);

/* ---- tocar ---- */
enum { RPX_PARADO, RPX_SONANDO, RPX_PAUSA };
void rpx_toca(int i);
void rpx_pausa(void);			/* pausa o sigue (también la radio y el vídeo) */
void rpx_para(void);
void rpx_siguiente(void);
void rpx_anterior(void);
void rpx_busca_ms(uint32_t ms);
void rpx_volumen(int v);		/* 0 a 100 */
int rpx_volumen_de(void);
int rpx_estado(void);
uint32_t rpx_pos_ms(void);
uint32_t rpx_total_ms(void);
void rpx_aleatorio(int si);
int rpx_aleatorio_de(void);
void rpx_repetir(int como);		/* 0 no, 1 todo, 2 una */
int rpx_repetir_de(void);
int rpx_cola_ms(void);			/* lo que va por delante en la tarjeta */
int rpx_sin_tarjeta(void);

typedef struct {
	char titulo[128], artista[128], album[128], formato[64];
	uint32_t hz, kbps;
	int canales, bits;
	int cancion;			/* de la lista (o -1: la radio, un podcast, el vídeo) */
	int fuente;			/* RPX_F_* */
} rpx_info;
enum { RPX_F_NADA, RPX_F_LISTA, RPX_F_RADIO, RPX_F_PODCAST, RPX_F_VIDEO };
int rpx_info_de(rpx_info *i);		/* 1 si suena (o está en pausa) algo */
/* la carátula de lo que suena: la imagen tal cual (JPEG, PNG, WebP...) o
 * NULL; «version» sube cuando cambia */
const uint8_t *rpx_caratula(uint32_t *n, int *version);
/* el espectro de lo que se oye: 32 bandas de 0 a 1 */
void rpx_espectro(float *bandas32);

/* ---- el ecualizador ---- */
int rpx_eq_n(void);			/* los preajustes */
const char *rpx_eq_nombre(int i);
void rpx_eq_pon(int i);			/* -1: apagado */
int rpx_eq_de(void);

/* ---- la biblioteca: los discos de la carpeta de la música ---- */
void rpx_bib_mira(const char *carpeta);	/* NULL: la de siempre (so_carpeta_musica) */
const char *rpx_bib_carpeta(void);
int rpx_bib_trabajando(void);		/* aún mirando carpetas */
int rpx_bib_n(void);
void rpx_bib_disco(int i, char *titulo, int ct, char *artista, int ca, int *canciones, uint32_t *segundos);
const uint8_t *rpx_bib_caratula(int i, uint32_t *n);	/* la imagen tal cual, o NULL */
void rpx_bib_toca(int i, int anadir);	/* el disco a la lista (en vez de lo que había, o detrás) y a sonar */
int rpx_bib_cambios(void);

/* ---- la radio por Internet ---- */
int rpx_radio_n(void);
void rpx_radio_emisora(int i, char *nombre, int cn, char *url, int cu);
int rpx_radio_anade(const char *nombre, const char *url);	/* su número, o -1 */
void rpx_radio_quita(int i);
int rpx_radio_toca(int i);		/* 0 si empieza */
int rpx_radio_toca_url(const char *url, const char *nombre, int fuente);
int rpx_radio_actual(void);		/* la emisora que suena (o -1) */
enum { RPX_R_NADA, RPX_R_CONECTANDO, RPX_R_CARGANDO, RPX_R_SONANDO, RPX_R_ERROR };
int rpx_radio_estado(char *msj, int cabe);
void rpx_radio_titulo(char *d, int cabe);	/* lo que dice la emisora que suena (ICY) */
int rpx_radio_kbps(void);

/* ---- los podcasts ---- */
int rpx_pod_n(void);
void rpx_pod_nombre(int p, char *d, int cabe);
int rpx_pod_suscribe(const char *url);	/* empieza a bajar el RSS: su número, o -1 */
void rpx_pod_actualiza(int p);		/* (-1: todos) */
void rpx_pod_quita(int p);
int rpx_pod_estado(int p, char *msj, int cabe);	/* 0 listo, 1 bajando, -1 error */
int rpx_pod_episodios(int p);
void rpx_pod_episodio(int p, int e, char *titulo, int ct, char *fecha, int cf, uint32_t *segundos, int *oido, int *bajado);
int rpx_pod_escucha(int p, int e);	/* el bajado, o en directo */
int rpx_pod_descarga(int p, int e);
int rpx_pod_bajando(int p, int e, uint32_t *octetos);	/* 1 si se está bajando */
void rpx_pod_marca(int p, int e, int oido);
int rpx_pod_cambios(void);

/* ---- el vídeo (MPEG-1, con su sonido MP2) ---- */
int rpx_video_abre(const char *ruta);	/* 0 si va (y suena) */
int rpx_video_hay(void);
void rpx_video_para(void);
/* el cuadro de ahora (0xAARRGGBB, an x al); «version» sube con cada uno */
const uint32_t *rpx_video_cuadro(int *an, int *al, int *version);
uint32_t rpx_video_pos_ms(void);
uint32_t rpx_video_total_ms(void);
void rpx_video_busca_ms(uint32_t ms);
void rpx_video_mide(int *cuadros, int *tarde, int *perdidos);	/* (para las pruebas) */

/* ---- el CD de música (cuando el núcleo los lea) ---- */
int rpx_cd_lectores(char *letras, int cabe);
int rpx_cd_anade(char letra);		/* sus pistas a la lista; las añadidas, o -1 */

/* ---- para las pruebas (el anfitrión): cuántas tramas ha dado a la tarjeta ---- */
uint64_t rpx_tramas_dadas(void);
#endif
