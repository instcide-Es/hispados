/* ritmo.h - (CONSOLAS-RITMO) el ritmo de las consolas de Hispa-Pentium:
 * «manda el reloj y el sonido se ajusta solo» (docs/PENTIUM.md, «Las
 * consolas», y nucleo32/consolas/LEEME.txt).
 *
 * Lo que hace, sin llamar al sistema y solo con enteros (se prueba igual en
 * el anfitrión: prueba/prueba_ritmo.c):
 * - lo que dura un cuadro de la consola sale de su propio sonido: la media de
 *   las muestras que ha dado en los últimos RT_HIST cuadros, a la frecuencia a
 *   la que suenan (así la consola siempre da su sonido, aunque esté callada);
 * - cada cuadro tiene su hora (la anterior más lo que dura uno). Si se va con
 *   más de un cuadro de retraso, se emula el siguiente sin dibujarlo (como
 *   mucho RT_MAX_SALTOS seguidos): se salta el dibujo, nunca la emulación. Con
 *   más de RT_EN_HORA_US de retraso (un diálogo, el disco), se pone en hora;
 * - el sonido nunca hace esperar a la partida: lo que hay por delante en la
 *   cola del canal se mide antes de dar cada cuadro, se suaviza (1/16) y la
 *   diferencia con RT_OBJETIVO_MS da un ajuste fino de la frecuencia (RT_GANANCIA
 *   ppm por ms, más lo acumulado poco a poco, RT_INTEGRAL_4 / 4 ppm por ms y
 *   cuadro, para que el colchón no se quede desviado cuando los relojes se
 *   separan mucho; hasta ±RT_MAX_PPM: no se oye), que se aplica remuestreando lo
 *   de cada cuadro (lineal, en 16.16, empezando por la última muestra del
 *   cuadro anterior: sin escalones);
 * - al empezar, arranque_ms de silencio delante (RT_OBJETIVO_MS si no se
 *   dice otra cosa); con menos de RT_HUECO_MS por delante, silencio hasta RT_OBJETIVO_MS (mejor
 *   un silencio que cortes seguidos); con más de RT_SOBRA_MS, el sonido de ese
 *   cuadro se tira.
 *
 * Idea estudiada: SOMA_795 (MIT), «el ritmo con sonido». Escrito aquí desde
 * cero, sin su código.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef RITMO_H
#define RITMO_H
#include <stdint.h>

#define RT_HIST 64			/* los cuadros de la media */
#define RT_OBJETIVO_MS 80		/* el sonido por delante que se busca */
#define RT_GANANCIA 150			/* ppm por cada ms de diferencia */
#define RT_INTEGRAL_4 1			/* lo acumulado: 1/4 ppm por ms y cuadro (unos 10 s para ±2.000 ppm) */
#define RT_MAX_PPM 5000			/* el ajuste, como mucho un 0,5 % */
#define RT_HUECO_MS 10			/* por debajo: silencio hasta el objetivo */
#define RT_SOBRA_MS 240			/* por encima: se tira el sonido del cuadro */
#define RT_MAX_SALTOS 3			/* cuadros seguidos sin dibujar, como mucho */
#define RT_EN_HORA_US 100000		/* con más retraso, se pone en hora */
#define RT_CUADRO_MIN_US 8000		/* (de 125 a 25 cuadros por segundo: lo que no, no es una consola) */
#define RT_CUADRO_MAX_US 40000

/* lo que cabe a la salida del remuestreo de n muestras (con +0,5 %) */
#define RT_CABE(n) ((n) + (n) / 128 + 2)

/* ritmo_toca */
#define RT_AUN 0			/* aún no toca */
#define RT_DIBUJAR 1			/* un cuadro, y dibujarlo */
#define RT_SIN_DIBUJO 2			/* un cuadro sin dibujar: se va tarde */

/* ritmo_sonido */
#define RT_DAR 0
#define RT_TIRAR 1

struct ritmo {
	/* lo que dura un cuadro */
	uint16_t muestras[RT_HIST];
	uint32_t suma;
	int sig, llenos;
	/* el reloj (µs): la hora del cuadro siguiente; 0, sin empezar */
	uint64_t toca;
	int seguidos;			/* cuadros sin dibujar, seguidos */
	/* el sonido */
	int sonando;			/* ya se ha dado algo (desde el principio o la última pausa) */
	uint32_t arranque_ms;		/* el silencio al empezar (RT_OBJETIVO_MS; más si el sistema se lleva algo por delante) */
	int32_t delante256;		/* lo que hay por delante (ms x 256), suavizado; < 0, aún nada */
	int32_t integral256;		/* lo acumulado del ajuste (ppm x 256) */
	int32_t ppm;			/* el ajuste de ahora (+: más muestras) */
	uint32_t fase;			/* el remuestreo: 16.16 sobre [anterior, lo nuevo...] */
	int16_t anterior;
	int con_anterior;
	/* lo que ha pasado (el contador de F9 y las pruebas) */
	uint32_t n_sin_dibujo, n_en_hora, n_huecos, n_tirados;
	int32_t ppm_menor, ppm_mayor;
};

void ritmo_empieza(struct ritmo *r);
void ritmo_olvida_cuadros(struct ritmo *r);	/* cambian las muestras por cuadro (PAL, el refresco) */
void ritmo_para(struct ritmo *r);		/* una pausa: al seguir, el reloj y el sonido empiezan de nuevo */
void ritmo_reloj_de_nuevo(struct ritmo *r);	/* tras un diálogo o el disco: el reloj, desde ahora (el sonido sigue) */
void ritmo_corta_sonido(struct ritmo *r);	/* se ha vaciado la cola: el sonido empieza de nuevo */

/* un cuadro ha dado n muestras (0 o menos: no cuenta) */
void ritmo_apunta(struct ritmo *r, int n);
/* lo que dura un cuadro (µs) si sus muestras suenan a hz; sin saberlo, si_no */
uint32_t ritmo_periodo_us(const struct ritmo *r, uint32_t hz, uint32_t si_no);

/* el reloj: ahora (µs); da RT_AUN (y en *falta lo que queda), RT_DIBUJAR o RT_SIN_DIBUJO */
int ritmo_toca(struct ritmo *r, uint64_t ahora, uint32_t periodo, uint32_t *falta);
/* a un cuadro por refresco: el refresco ha sido en «cuando»; la hora del
 * cuadro se pega a él si está a menos de medio cuadro */
void ritmo_engancha(struct ritmo *r, uint64_t cuando, uint32_t periodo);

/* (el contador de F9) desde qué hueco entre dos imágenes vistas hay un
 * tirón: lo que obliga la pantalla (un cuadro de la consola llevado al
 * refresco siguiente) más medio refresco; sin refresco, cuadro y medio */
uint32_t ritmo_tiron_us(uint32_t periodo, uint32_t refresco);

/* antes de dar el sonido de un cuadro: lo que hay por delante (µs). Da
 * RT_TIRAR (no darlo) o RT_DAR; en *silencio, lo que hay que poner antes (µs) */
int ritmo_sonido(struct ritmo *r, uint32_t delante_us, uint32_t *silencio);
/* el sonido del cuadro (mono, n muestras) con el ajuste de ahora, a sal
 * (caben «cabe»; con RT_CABE(n) siempre cabe todo): da cuántas */
uint32_t ritmo_remuestrea(struct ritmo *r, const int16_t *ent, uint32_t n, int16_t *sal, uint32_t cabe);
#endif
