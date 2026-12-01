/* cvorbis.c - el Reproductor: OGG Vorbis para «Copiar el CD» (cod.h), con
 * libvorbis 1.3.7 y libogg 1.3.5 (terceros, BSD). La calidad, la de
 * «oggenc -q» (0 a 10: 6, unos 192 kbps). Los comentarios (las etiquetas)
 * los hace cod.c; aquí van en la segunda cabecera.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "vorbis/vorbisenc.h"
#include "cod.h"
#include "util.h"

typedef struct {
	ogg_stream_state os;
	vorbis_info vi;
	vorbis_comment vc;
	vorbis_dsp_state vd;
	vorbis_block vb;
	int hay_vd, hay_os;
} vorbis_priv;

static int paginas(codificador *c, vorbis_priv *v, int todas)
{
	ogg_page og;

	while (todas ? ogg_stream_flush(&v->os, &og) : ogg_stream_pageout(&v->os, &og)) {
		if (cod_escribe(c, og.header, (u32)og.header_len) || cod_escribe(c, og.body, (u32)og.body_len))
			return -1;
	}
	return 0;
}

static int analiza(codificador *c, vorbis_priv *v)
{
	ogg_packet op;

	while (vorbis_analysis_blockout(&v->vd, &v->vb) == 1) {
		vorbis_analysis(&v->vb, NULL);
		vorbis_bitrate_addblock(&v->vb);
		while (vorbis_bitrate_flushpacket(&v->vd, &op)) {
			ogg_stream_packetin(&v->os, &op);
			if (paginas(c, v, 0))
				return -1;
		}
	}
	return 0;
}

static int vorbis_da(codificador *c, const i16 *pcm, u32 tramas)
{
	vorbis_priv *v = c->priv;

	while (tramas) {
		u32 k = tramas > 1024 ? 1024 : tramas, i;
		float **b = vorbis_analysis_buffer(&v->vd, (int)k);

		for (i = 0; i < k; i++) {
			b[0][i] = (float)pcm[2 * i] * (1.0f / 32768.0f);
			b[1][i] = (float)pcm[2 * i + 1] * (1.0f / 32768.0f);
		}
		vorbis_analysis_wrote(&v->vd, (int)k);
		if (analiza(c, v))
			return -1;
		pcm += 2 * k;
		tramas -= k;
	}
	return 0;
}

static int vorbis_acaba(codificador *c)
{
	vorbis_priv *v = c->priv;

	vorbis_analysis_wrote(&v->vd, 0);
	if (analiza(c, v))
		return -1;
	return paginas(c, v, 1);
}

static void vorbis_suelta(codificador *c)
{
	vorbis_priv *v = c->priv;

	if (v) {
		if (v->hay_os)
			ogg_stream_clear(&v->os);
		if (v->hay_vd) {
			vorbis_block_clear(&v->vb);
			vorbis_dsp_clear(&v->vd);
		}
		vorbis_comment_clear(&v->vc);
		vorbis_info_clear(&v->vi);
		so_suelta(v);
	}
	c->priv = NULL;
}

static void comenta(vorbis_comment *vc, const char *k, const char *v)
{
	if (v && v[0])
		vorbis_comment_add_tag(vc, k, v);
}

int cvorbis_abre(codificador *c, int calidad, const cod_etiquetas *e)
{
	vorbis_priv *v = so_pide(sizeof *v);
	ogg_packet cab, com, lib;
	char num[16];

	if (!v) {
		copia(c->error, sizeof c->error, "OGG: no hay memoria");
		return -1;
	}
	memset(v, 0, sizeof *v);
	c->priv = v;
	c->da = vorbis_da;
	c->acaba = vorbis_acaba;
	c->suelta = vorbis_suelta;
	vorbis_info_init(&v->vi);
	vorbis_comment_init(&v->vc);
	if (calidad < 0)
		calidad = 0;
	if (calidad > 10)
		calidad = 10;
	if (vorbis_encode_init_vbr(&v->vi, 2, 44100, (float)calidad / 10.0f)) {
		copia(c->error, sizeof c->error, "libvorbis no acepta esa calidad");
		return -1;
	}
	comenta(&v->vc, "TITLE", e->titulo);
	comenta(&v->vc, "ARTIST", e->artista);
	comenta(&v->vc, "ALBUM", e->album);
	if (e->artista_disco[0] && strcmp(e->artista_disco, e->artista))
		comenta(&v->vc, "ALBUMARTIST", e->artista_disco);
	if (e->pista) {
		fmt(num, sizeof num, "%d", e->pista);
		comenta(&v->vc, "TRACKNUMBER", num);
	}
	if (e->pistas) {
		fmt(num, sizeof num, "%d", e->pistas);
		comenta(&v->vc, "TRACKTOTAL", num);
	}
	comenta(&v->vc, "DATE", e->anyo);
	comenta(&v->vc, "GENRE", e->genero);
	comenta(&v->vc, "COMMENT", e->comentario);
	comenta(&v->vc, "CDDB", e->discid);
	if (vorbis_analysis_init(&v->vd, &v->vi) || vorbis_block_init(&v->vd, &v->vb)) {
		copia(c->error, sizeof c->error, "libvorbis no arranca");
		return -1;
	}
	v->hay_vd = 1;
	/* el número de la corriente: cualquiera (el número de la pista y la duración) */
	ogg_stream_init(&v->os, (int)(0x48530000u | ((u32)e->pista << 8) | (c->tramas & 0xFF)));
	v->hay_os = 1;
	vorbis_analysis_headerout(&v->vd, &v->vc, &cab, &com, &lib);
	ogg_stream_packetin(&v->os, &cab);
	ogg_stream_packetin(&v->os, &com);
	ogg_stream_packetin(&v->os, &lib);
	return paginas(c, v, 1);
}
