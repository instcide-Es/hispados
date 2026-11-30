/* rp_interno.h - el Reproductor de Hispa-64: lo que comparten los trozos
 * del «mundo del motor» (puente.c, radio.c, podcast.c, video.c, bib.c).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef RP_INTERNO_H
#define RP_INTERNO_H
#include "motor.h"
#include "util.h"
#include "puente.h"

extern motor M;
extern lista L;
extern int fuente;			/* RPX_F_*: lo que suena ahora */
extern char error_rp[160];
const char *carpeta_rp(void);		/* $HOME/.config/reproductor/ (con «/») */
void error_pon(const char *f, ...);
/* que el motor deje la tarjeta (para la radio, un podcast en directo o el vídeo) */
void motor_suelta_tarjeta(void);

/* la salida para lo que no es el motor: estéreo de coma flotante a la
 * frecuencia de la tarjeta (M.hz); lo que no cabe se guarda para la vez
 * siguiente. salida_ms: lo que hay ya dado y sin sonar */
void salida_da(const float *s, int n);
int salida_ms(void);
void salida_vacia(void);
int salida_pendiente(void);		/* tramas guardadas que aún no han entrado */

/* radio.c */
int radio_ciclo(u32 presupuesto);
void radio_para(void);
void radio_pausa(int si);
int radio_sonando(void);
void radio_info(rpx_info *i);
void radio_lee_emisoras(void);
/* podcast.c */
int pod_ciclo(void);
void pod_lee(void);
void pod_al_acabar_flujo(void);
/* video.c */
int video_ciclo(u32 presupuesto);
void video_pausa(int si);
int video_en_pausa(void);
void video_info(rpx_info *i);
/* bib.c */
int bib_ciclo(u32 presupuesto);
#endif
