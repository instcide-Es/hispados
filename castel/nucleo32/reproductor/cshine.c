/* cshine.c - el Reproductor: MP3 con shine 3.1.1 (terceros/shine, LGPL-2.0:
 * coma fija, muy ligero; para los equipos más lentos) para «Copiar el CD».
 * Aparte de cmp3.c porque los nombres de shine (STEREO...) chocan con los
 * de LAME; como allí, el único archivo que habla con shine (la LGPL: se
 * cambia terceros/shine y se vuelve a enlazar). shine no hace «joint
 * stereo» ni VBR: estéreo y la velocidad fija que se pida.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "layer3.h"
#include "cod.h"
#include "util.h"

typedef struct {
	shine_t s;
	int por_vez;		/* las tramas que quiere shine de cada vez (1152) */
	i16 *espera;		/* las que aún no llegan a un cuadro */
	int n;
} shine_priv;

static int shine_da(codificador *c, const i16 *pcm, u32 tramas)
{
	shine_priv *p = c->priv;

	while (tramas) {
		u32 k = (u32)(p->por_vez - p->n);
		unsigned char *d;
		int esc = 0;

		if (k > tramas)
			k = tramas;
		memcpy(p->espera + 2 * p->n, pcm, k * 4);
		p->n += (int)k;
		pcm += 2 * k;
		tramas -= k;
		if (p->n < p->por_vez)
			break;
		d = shine_encode_buffer_interleaved(p->s, p->espera, &esc);
		p->n = 0;
		if (esc > 0 && cod_escribe(c, d, (u32)esc))
			return -1;
	}
	return 0;
}

static int shine_acaba(codificador *c)
{
	shine_priv *p = c->priv;
	unsigned char *d;
	int esc = 0;

	if (p->n) {
		memset(p->espera + 2 * p->n, 0, (u32)(p->por_vez - p->n) * 4);
		d = shine_encode_buffer_interleaved(p->s, p->espera, &esc);
		p->n = 0;
		if (esc > 0 && cod_escribe(c, d, (u32)esc))
			return -1;
	}
	d = shine_flush(p->s, &esc);
	if (esc > 0 && cod_escribe(c, d, (u32)esc))
		return -1;
	return 0;
}

static void shine_suelta(codificador *c)
{
	shine_priv *p = c->priv;

	if (p) {
		if (p->s)
			shine_close(p->s);
		so_suelta(p->espera);
		so_suelta(p);
	}
	c->priv = NULL;
}

int cshine_abre(codificador *c, int kbps);
int cshine_abre(codificador *c, int kbps)
{
	shine_priv *p = so_pide(sizeof *p);
	shine_config_t cfg;

	if (!p) {
		copia(c->error, sizeof c->error, "MP3: no hay memoria");
		return -1;
	}
	memset(p, 0, sizeof *p);
	c->priv = p;
	c->da = shine_da;
	c->acaba = shine_acaba;
	c->suelta = shine_suelta;
	if (shine_check_config(44100, kbps) < 0) {
		fmt(c->error, sizeof c->error, "shine no hace %d kbps", kbps);
		return -1;
	}
	memset(&cfg, 0, sizeof cfg);
	shine_set_config_mpeg_defaults(&cfg.mpeg);
	cfg.wave.channels = PCM_STEREO;
	cfg.wave.samplerate = 44100;
	cfg.mpeg.mode = STEREO;
	cfg.mpeg.bitr = kbps;
	p->s = shine_initialise(&cfg);
	if (!p->s) {
		copia(c->error, sizeof c->error, "shine no arranca");
		return -1;
	}
	p->por_vez = shine_samples_per_pass(p->s);
	p->espera = so_pide((u32)p->por_vez * 4);
	if (!p->espera) {
		copia(c->error, sizeof c->error, "MP3: no hay memoria");
		return -1;
	}
	return 0;
}
