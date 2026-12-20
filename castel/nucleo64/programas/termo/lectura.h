/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/termo/lectura.h - el Termómetro 64: la prueba de
 * lectura de los discos de dentro (ESTUDIO.md, fase 1), la de Hispa-Pentium
 * (castel/nucleo32/termo/disco.c, prueba_lectura) con lo del MSI GT80
 * (20/12/2026: un SanDisk moribundo con una lectura de 16,9 s):
 *   - 256 trozos de 1 MB repartidos por todo el disco y hasta 256 MB
 *     seguidos desde el principio, en lecturas de 64 K sin pasar por la
 *     caché; de cada lectura, lo que tarda;
 *   - 1 minuto por disco como mucho, mirado tras CADA lectura; y si lo
 *     leído ya da el MAL (3 atascos de más de 0,5 s, o un trozo que no se
 *     lee ni reintentando) y los atascos suman más de 10 s, se deja de leer
 *     ese disco (cortada = 2): seguir solo sirve para tener el equipo
 *     esperándolo;
 *   - mientras dura la prueba de esfuerzo, espera (lo esperado no cuenta).
 * SOLO LEE, y lo leído ni se mira ni se guarda. En Hispa-64, con la llamada
 * 602 LEE del núcleo (Partes64: solo el administrador). Aquí no hay tarea
 * hija ni archivos de estado, como en Pentium: es un hilo, y lo que va
 * diciendo está en LE. Lo que mide lo entiende disco.c (di_lectura_cuenta,
 * di_juzga, di_informe, di_veredicto).
 * El lector se puede cambiar: el de mentira de «--simula» y el de las
 * pruebas (MTERMO lectura), que dicen lo que «ha tardado» cada lectura sin
 * esperar de verdad (el reloj de la prueba se adelanta). */
#ifndef TM_LECTURA_H
#define TM_LECTURA_H
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include "disco.h"

#define LE_TOPE_S 60		/* lo que dura como mucho la lectura de un disco */
#define LE_OCTETOS 65536	/* cada lectura */

/* leer n sectores (los del disco: 512 o 4096 octetos) desde lba del disco k
 * de su clase (1 SATA, 2 NVMe: como tm_disco) en d (LE_OCTETOS como mucho).
 * 0, bien; otra cosa, no se ha podido. *us_falso entra a 0: si sale con
 * otra cosa, eso es lo que «ha tardado» (microsegundos) */
typedef int (*le_lector)(void *ctx, int clase, int k, uint64_t lba, unsigned n, unsigned char *d, uint64_t *us_falso);

/* (atómicos: los escribe el hilo de la lectura y los mira la ventana) */
typedef struct {
	atomic_int activa;	/* 1: el hilo está leyendo */
	atomic_int parada;	/* 1: la última se paró a mano (lo del disco a medias no cuenta) */
	atomic_int disco, discos;	/* el que se lee (desde 1) y cuántos son */
	char estado[240];	/* cómo va, en llano (para leerlo: le_dice) */
	atomic_long vez;	/* sube al acabar cada prueba (para releer los discos) */
} le_estado;
extern le_estado LE;

/* el lector: NULL, el de Hispa-64 (la llamada 602) */
void le_pon_lector(le_lector f, void *ctx);
/* el de mentira de «--simula»: un disco sano y rápido */
int le_lector_simula(void *ctx, int clase, int k, uint64_t lba, unsigned n, unsigned char *d, uint64_t *us_falso);
/* ¿se puede? (con el lector de Hispa-64: solo el administrador, y solo en
 * Hispa-64); si no, «porque» (o NULL) dice por qué, en llano */
int le_puede(const char **porque);
/* un disco, aquí mismo (sin hilo): MTERMO y el informe. sectores, los del
 * disco (de «sector» octetos); tope_s, los segundos que puede durar */
void le_mide(int clase, int k, uint64_t sectores, unsigned sector, int tope_s, struct di_lectura *l);
/* todos los discos de TM.d, uno tras otro, en su hilo. 0 si no se puede */
int le_empieza(void);
/* parar. Con «espera», hasta que el hilo acabe (como mucho, lo que dure la
 * lectura ya pedida: con un disco atascado, lo que aguante el controlador
 * del núcleo); sin ella, se le pide y ya parará (la ventana no se congela) */
void le_para(int espera);
/* cómo va, en llano (d: cabe octetos) */
char *le_dice(char *d, size_t cabe);
/* la prueba de esfuerzo empieza (1) o acaba (0): la lectura espera */
void le_pausa(int si);
/* lo medido de ese disco, si lo hay (1) */
int le_resultado(int clase, int k, struct di_lectura *l);
/* (las pruebas) lo medido, fuera */
void le_olvida(void);
#endif
