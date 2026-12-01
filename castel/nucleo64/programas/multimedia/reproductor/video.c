/* video.c - el Reproductor de Hispa-64: el vídeo ligero, MPEG-1 con su
 * sonido MP2 (MPEG-PS: .mpg, .mpeg, los .dat de los VCD), con pl_mpeg
 * (terceros/pl_mpeg, MIT): lo que da el procesador sin gráfica acelerada
 * (un núcleo descodifica de sobra 640 x 480 a 30 cuadros). Manda el sonido:
 * se le da a la tarjeta medio segundo por delante y el cuadro que se
 * enseña es el que toca según lo que ya ha sonado (so_sonido_tocadas); sin
 * sonido, el reloj. Los cuadros que llegan tarde se saltan sin pintarlos.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "rp_interno.h"

#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

#define POR_DELANTE_MS 450

static struct {
	plm_t *plm;
	char ruta[MAX_RUTA];
	int pausa;
	int an, al, version;
	u32 *px;			/* el cuadro de ahora, 0xAARRGGBB */
	double t0;			/* el tiempo del vídeo donde empezó a contar el sonido */
	u64 tocadas0;			/* las tramas tocadas ahí (o los ms del reloj) */
	double t_audio;			/* (lo dado de sonido) hasta dónde */
	int hay_sonido, acabado_audio, acabado_video;
	remuestreo rm;
	u32 hz_rm;
	plm_frame_t *siguiente;		/* el que viene (ya descodificado) */
	int cuadros, tarde, perdidos;
	u32 ms_pausa, ms0;
	double pos;
} V;

int rpx_video_hay(void) { return V.plm != NULL; }

void rpx_video_para(void)
{
	if (!V.plm)
		return;
	plm_destroy(V.plm);
	V.plm = NULL;
	so_suelta(V.px);
	V.px = NULL;
	rm_suelta(&V.rm);
	V.hz_rm = 0;
	V.siguiente = NULL;
	if (fuente == RPX_F_VIDEO) {
		salida_vacia();
		fuente = RPX_F_NADA;
	}
}

static double reloj(void)
{
	if (V.pausa)
		return V.pos;
	if (V.hay_sonido && !V.acabado_audio) {
		u64 t = so_sonido_tocadas();

		return V.t0 + (double)(t > V.tocadas0 ? t - V.tocadas0 : 0) / M.hz;
	}
	return V.t0 + (double)(so_ms() - V.ms0) / 1000.0;
}

static void rebase(double t)
{
	V.t0 = t;
	V.tocadas0 = so_sonido_tocadas() + so_sonido_en_cola() + (u64)salida_pendiente();
	V.ms0 = so_ms();
	V.t_audio = t;
	V.pos = t;
}

int rpx_video_abre(const char *ruta)
{
	radio_para();
	rpx_video_para();
	motor_suelta_tarjeta();
	memset(&V, 0, sizeof V);
	V.plm = plm_create_with_filename(ruta);
	if (!V.plm || !plm_probe(V.plm, 5000 * 1024) || !plm_get_num_video_streams(V.plm)) {
		if (V.plm)
			plm_destroy(V.plm);
		V.plm = NULL;
		error_pon("«%s» no es un vídeo MPEG-1 que se sepa tocar", base_de(ruta));
		return -1;
	}
	copia(V.ruta, sizeof V.ruta, ruta);
	V.an = plm_get_width(V.plm);
	V.al = plm_get_height(V.plm);
	if (V.an <= 0 || V.al <= 0 || V.an > 4096 || V.al > 4096) {
		rpx_video_para();
		error_pon("El vídeo mide %dx%d: no", V.an, V.al);
		return -1;
	}
	V.px = so_pide((size_t)V.an * V.al * 4);
	if (!V.px) {
		rpx_video_para();
		error_pon("No hay memoria para el vídeo");
		return -1;
	}
	memset(V.px, 0, (size_t)V.an * V.al * 4);
	V.hay_sonido = plm_get_num_audio_streams(V.plm) > 0;
	plm_set_audio_enabled(V.plm, V.hay_sonido);
	plm_set_loop(V.plm, 0);
	fuente = RPX_F_VIDEO;
	error_rp[0] = 0;
	rebase(0);
	reg("vídeo: %s, %dx%d, %.2f cuadros/s, %s, %.1f s", base_de(ruta), V.an, V.al, plm_get_framerate(V.plm),
	    V.hay_sonido ? "con sonido" : "sin sonido", plm_get_duration(V.plm));
	return 0;
}

const uint32_t *rpx_video_cuadro(int *an, int *al, int *version)
{
	*an = V.an;
	*al = V.al;
	*version = V.version;
	return V.plm ? V.px : NULL;
}

uint32_t rpx_video_pos_ms(void) { return V.plm ? (u32)(reloj() * 1000) : 0; }
uint32_t rpx_video_total_ms(void) { return V.plm ? (u32)(plm_get_duration(V.plm) * 1000) : 0; }
void rpx_video_mide(int *c, int *t, int *p) { *c = V.cuadros; *t = V.tarde; *p = V.perdidos; }
int video_en_pausa(void) { return V.pausa; }

void video_pausa(int si)
{
	if (!V.plm || si == V.pausa)
		return;
	if (si) {
		V.pos = reloj();
		V.pausa = 1;
		salida_vacia();
		/* (lo dado y aún no sonado se vuelve a descodificar al seguir) */
		plm_seek(V.plm, V.pos, 0);
		V.siguiente = NULL;
	} else {
		V.pausa = 0;
		rebase(V.pos);
	}
}

void rpx_video_busca_ms(uint32_t ms)
{
	double t = ms / 1000.0;

	if (!V.plm)
		return;
	salida_vacia();
	if (plm_seek(V.plm, t, 0)) {
		V.siguiente = NULL;
		V.acabado_audio = V.acabado_video = 0;
		rebase(t);
		V.pos = t;
	}
}

void video_info(rpx_info *i)
{
	copia(i->titulo, sizeof i->titulo, base_de(V.ruta));
	copia(i->album, sizeof i->album, "Vídeo");
	fmt(i->formato, sizeof i->formato, "MPEG-1 %dx%d%s", V.an, V.al, V.hay_sonido ? " + MP2" : "");
	i->hz = V.hay_sonido ? (u32)plm_get_samplerate(V.plm) : 0;
	i->canales = V.hay_sonido ? 2 : 0;
	i->fuente = RPX_F_VIDEO;
}

static float sal[PLM_AUDIO_SAMPLES_PER_FRAME * 2 * 8];

int video_ciclo(u32 presupuesto)
{
	u32 t0 = so_ms();
	double ahora;
	int cambio = 0;

	if (!V.plm || V.pausa)
		return 0;
	/* el sonido, por delante */
	while (V.hay_sonido && !V.acabado_audio && salida_ms() < POR_DELANTE_MS && so_ms() - t0 < presupuesto) {
		plm_samples_t *s = plm_decode_audio(V.plm);
		int k, hz;

		if (!s) {
			/* (desde aquí, el reloj: donde iba el sonido) */
			double t = reloj();

			V.acabado_audio = 1;
			V.t0 = t;
			V.ms0 = so_ms();
			break;
		}
		hz = plm_get_samplerate(V.plm);
		if (V.hz_rm != (u32)hz) {
			rm_suelta(&V.rm);
			rm_prepara(&V.rm, (u32)hz, M.hz);
			V.hz_rm = (u32)hz;
		}
		k = rm_hace(&V.rm, s->interleaved, (int)s->count, sal, (int)(sizeof sal / sizeof sal[0] / 2));
		if (k > 0)
			salida_da(sal, k);
		V.t_audio = s->time;
	}
	/* el cuadro que toca */
	ahora = reloj();
	V.pos = ahora;
	for (;;) {
		if (!V.siguiente) {
			V.siguiente = plm_decode_video(V.plm);
			if (!V.siguiente) {
				V.acabado_video = 1;
				break;
			}
		}
		if (V.siguiente->time > ahora)
			break;
		/* ¿hay otro detrás que también toca? Este se salta */
		{
			plm_frame_t *f = V.siguiente;
			int toca_otro = f->time + 1.0 / plm_get_framerate(V.plm) <= ahora;

			if (toca_otro && so_ms() - t0 < presupuesto) {
				V.perdidos++;
				V.siguiente = NULL;
				continue;
			}
			/* (B, G, R y un octeto sin tocar: 0x??RRGGBB; la ventana lo pinta opaco) */
			plm_frame_to_bgra(f, (u8 *)V.px, V.an * 4);
			if (ahora - f->time > 0.1)
				V.tarde++;
			V.cuadros++;
			V.version++;
			V.siguiente = NULL;
			cambio = 1;
			break;
		}
	}
	if (V.acabado_video && (!V.hay_sonido || V.acabado_audio) && salida_ms() == 0) {
		reg("vídeo: acabado (%d cuadros, %d tarde, %d saltados)", V.cuadros, V.tarde, V.perdidos);
		V.pausa = 1;
		V.pos = plm_get_duration(V.plm);
		cambio = 1;
	}
	return cambio;
}
