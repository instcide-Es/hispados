/* cmp3.c - el Reproductor: MP3 para «Copiar el CD» (cod.h), con LAME 3.100
 * (terceros/lame, LGPL-2.0 o posterior). Este archivo es el único que habla
 * con LAME (y cshine.c, con shine): lo que pide la LGPL, que se pueda
 * cambiar la biblioteca por otra, es cambiar terceros/lame y volver a
 * enlazar (hacer.sh). LAME va sin su decodificador (mpglib) ni su ID3: la
 * etiqueta ID3v2.3 la escribe cod.c, y la cabecera de LAME (Xing/Info: la
 * duración exacta y lo que sobra del principio y del final, para que no
 * haya huecos) se pone al acabar sobre el primer cuadro.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "lame.h"
#include "cod.h"
#include "util.h"

/* LAME nombra lo de su decodificador aunque no esté (sin HAVE_MPGLIB no lo usa) */
hip_t hip_decode_init(void) { return NULL; }
int hip_decode_exit(hip_t h) { (void)h; return 0; }
void hip_set_errorf(hip_t h, lame_report_function f) { (void)h; (void)f; }
void hip_set_debugf(hip_t h, lame_report_function f) { (void)h; (void)f; }
void hip_set_msgf(hip_t h, lame_report_function f) { (void)h; (void)f; }
int hip_decode1_unclipped(hip_t h, unsigned char *b, size_t n, float *l, float *r);
int hip_decode1_unclipped(hip_t h, unsigned char *b, size_t n, float *l, float *r)
{
	(void)h, (void)b, (void)n, (void)l, (void)r;
	return 0;
}

#define POR_VEZ 4608
#define SALIDA_MP3 (POR_VEZ * 5 / 4 + 7200)

typedef struct {
	lame_global_flags *g;
	u8 *sal;
	u32 donde_tag;		/* dónde empieza el sonido (detrás de la ID3v2): ahí, la cabecera de LAME */
} mp3_priv;

static int lame_da(codificador *c, const i16 *pcm, u32 tramas)
{
	mp3_priv *m = c->priv;

	while (tramas) {
		u32 k = tramas > POR_VEZ ? POR_VEZ : tramas;
		int n = lame_encode_buffer_interleaved(m->g, (short *)pcm, (int)k, m->sal, SALIDA_MP3);

		if (n < 0) {
			fmt(c->error, sizeof c->error, "LAME falla (%d)", n);
			return -1;
		}
		if (cod_escribe(c, m->sal, (u32)n))
			return -1;
		pcm += 2 * k;
		tramas -= k;
	}
	return 0;
}

static int lame_acaba(codificador *c)
{
	mp3_priv *m = c->priv;
	int n = lame_encode_flush(m->g, m->sal, SALIDA_MP3);
	size_t t;

	if (n < 0) {
		fmt(c->error, sizeof c->error, "LAME falla al acabar (%d)", n);
		return -1;
	}
	if (cod_escribe(c, m->sal, (u32)n))
		return -1;
	t = lame_get_lametag_frame(m->g, m->sal, SALIDA_MP3);
	if (t > 0 && t < SALIDA_MP3) {
		if (cod_vacia(c) || so_salta_a(c->a, m->donde_tag) || so_escribe(c->a, m->sal, (u32)t)) {
			copia(c->error, sizeof c->error, "no se puede escribir la cabecera de LAME");
			return -1;
		}
	}
	return 0;
}

static void lame_suelta(codificador *c)
{
	mp3_priv *m = c->priv;

	if (m) {
		if (m->g)
			lame_close(m->g);
		so_suelta(m->sal);
		so_suelta(m);
	}
	c->priv = NULL;
}

int cshine_abre(codificador *c, int kbps);

int cmp3_abre(codificador *c, const cod_calidad *q, const cod_etiquetas *e)
{
	mp3_priv *m;
	u8 *id3;
	u32 n;

	/* la etiqueta, delante (la misma con los dos motores) */
	id3 = cod_id3v2(e, &n);
	if (id3) {
		int r = cod_escribe(c, id3, n);

		so_suelta(id3);
		if (r)
			return -1;
	}
	if (q->motor_mp3 == MP3_SHINE)
		return cshine_abre(c, q->kbps ? q->kbps : 192);
	m = so_pide(sizeof *m);
	if (!m) {
		copia(c->error, sizeof c->error, "MP3: no hay memoria");
		return -1;
	}
	memset(m, 0, sizeof *m);
	c->priv = m;
	c->da = lame_da;
	c->acaba = lame_acaba;
	c->suelta = lame_suelta;
	m->donde_tag = (u32)c->octetos;
	m->sal = so_pide(SALIDA_MP3);
	m->g = lame_init();
	if (!m->sal || !m->g) {
		copia(c->error, sizeof c->error, "MP3: no hay memoria para LAME");
		return -1;
	}
	lame_set_in_samplerate(m->g, 44100);
	lame_set_out_samplerate(m->g, 44100);
	lame_set_num_channels(m->g, 2);
	lame_set_mode(m->g, JOINT_STEREO);
	lame_set_quality(m->g, q->lame_q < 0 ? 0 : q->lame_q > 9 ? 9 : q->lame_q);
	lame_set_write_id3tag_automatic(m->g, 0);
	lame_set_bWriteVbrTag(m->g, 1);
	lame_set_findReplayGain(m->g, 0);
	if (q->kbps) {
		lame_set_VBR(m->g, vbr_off);
		lame_set_brate(m->g, q->kbps);
	} else {
		lame_set_VBR(m->g, vbr_default);
		lame_set_VBR_quality(m->g, (float)(q->vbr < 0 ? 0 : q->vbr > 9 ? 9 : q->vbr));
	}
	if (c->tramas)
		lame_set_num_samples(m->g, c->tramas);
	if (lame_init_params(m->g) < 0) {
		copia(c->error, sizeof c->error, "LAME no acepta esa calidad");
		return -1;
	}
	return 0;
}
