/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/mandos.h - Hispa-64, los juegos: lo de los
 * mandos para los programas (docs/64/HISPA-64.md, «Los juegos»):
 *  - /dev/input/js0 a js3: la interfaz de joystick de Linux (linux/joystick.h:
 *    struct js_event; JSIOCGAXES, JSIOCGBUTTONS, JSIOCGNAME). 8 ejes: 0 y 1 la
 *    palanca izquierda, 2 LT, 3 y 4 la derecha, 5 RT, 6 y 7 la cruceta.
 *    Configurado (MANDOS.INI o de fábrica), 14 botones en el orden de dentro
 *    (los de un mando tipo Xbox: MB_A ... MB_CAPTURA).
 *  - /dev/input/mandos: lo propio del núcleo (mandos64.cas): el estado de
 *    cada mando tal cual (para «Configurar mando»), las configuraciones de
 *    MANDOS.INI y, con «mandosim» en la línea del núcleo, mandos simulados.
 *  - MANDOS.INI: el mismo archivo de Hispa-Pentium (amandos.cas), un mando
 *    por línea: «Mando=USB 054C:09CC|101,102,...» (32 números en hexadecimal).
 */
#ifndef MANDOS_H
#define MANDOS_H
#include <stdint.h>

struct js_event {
	uint32_t time;		/* ms */
	int16_t value;
	uint8_t type;		/* JS_EVENT_* */
	uint8_t number;
};
#define JS_EVENT_BUTTON 0x01
#define JS_EVENT_AXIS 0x02
#define JS_EVENT_INIT 0x80
#define JSIOCGVERSION 0x80046A01u
#define JSIOCGAXES 0x80016A11u
#define JSIOCGBUTTONS 0x80016A12u
#define JSIOCGNAME(len) (0x80006A13u | ((unsigned)(len) << 16))

/* los botones del orden de dentro (configurado) */
enum { MB_A, MB_B, MB_X, MB_Y, MB_LB, MB_RB, MB_LT, MB_RT, MB_VIEW, MB_MENU,
       MB_L3, MB_R3, MB_HOME, MB_CAPTURA, MB_N };
/* los ejes */
enum { ME_X, ME_Y, ME_LT, ME_RX, ME_RY, ME_RT, ME_CRUCETA_X, ME_CRUCETA_Y, ME_N };

#define HM_ESTADO 0x6801
#define HM_CONFIG 0x6802
#define HM_SIMULA 0x6803
#define HM_INFORME 0x6804
#define HM_QUITA 0x6805
#define HM_SIN_CONFIGS 0x6806
#define HM_FUENTES 32

/* el estado de un mando (HM_ESTADO; 300 octetos) */
struct hm_estado {
	uint32_t k;			/* (lo pide) el mando, de 0 a 3 */
	uint32_t presente, simulado, fabricante, producto;
	uint32_t con_mapa;		/* 0 tal cual, 1 MANDOS.INI, 2 de fábrica */
	uint32_t n_ejes, n_botones, hay_cruceta, ejes_hay;	/* lo que tiene tal cual */
	int32_t c_ejes[8];		/* tal cual: de -32768 a 32767 */
	uint32_t c_botones, c_cruceta;	/* la cruceta: 0 a 7 desde arriba a derechas; 8, suelta */
	uint32_t mapa[HM_FUENTES];	/* su configuración */
	char ident[28];			/* «USB 054C:09CC» */
	uint32_t informes;
	int32_t ejes[8];		/* lo que ven los programas */
	uint32_t botones, n_botones_js, sucesos;
	uint32_t gen;			/* cambia con cada mando que llega a este sitio */
	uint32_t reservado[3];
};

/* una configuración (HM_CONFIG; 180 octetos) */
struct hm_config {
	char ident[48];
	uint32_t f[HM_FUENTES];
	uint32_t quitar;
};

struct hm_simula {
	uint32_t fabricante, producto, largo;
	uint8_t desc[500];
};

struct hm_informe {
	uint32_t k, largo;
	uint8_t datos[64];
};

/* mandos_ini.c: MANDOS.INI */
#define MANDOS_MAX_INI 16
struct mando_ini {
	char ident[48];
	uint32_t f[HM_FUENTES];
};
/* dónde se lee: el de Hispa-64 ($HOME/.config/MANDOS.INI, o /casa/.config) o
 * uno de Hispa-Pentium (\HISPA\MANDOS.INI o \MANDOS.INI de un disco FAT) */
int mandos_lee_ini(struct mando_ini *m, int cabe, char *ruta, int cabe_ruta);
/* escribe los n en el de Hispa-64; 0 bien */
int mandos_escribe_ini(const struct mando_ini *m, int n);
/* los pasa al núcleo (todas las de antes, fuera); cuántas */
int mandos_al_nucleo(const struct mando_ini *m, int n);
#endif
