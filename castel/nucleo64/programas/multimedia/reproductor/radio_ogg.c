/* radio_ogg.c - el Reproductor de Hispa-64: Ogg Vorbis «de a poco» (lo que
 * va llegando de una emisora), con la parte «pushdata» de stb_vorbis. El
 * motor de Hispa-Pentium ya lleva stb_vorbis sin ella (dvorbis.c): haz64.sh
 * compila esta otra copia aparte y deja a la vista solo los rpv_*.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_MAX_CHANNELS 8
#include "stb_vorbis.c"
#include "radio_ogg.h"

void *rpv_abre(const unsigned char *d, int n, int *usados, int *hz, int *canales, int *falta)
{
	int err = 0;
	stb_vorbis *v = stb_vorbis_open_pushdata(d, n, usados, &err, NULL);

	*falta = 0;
	if (!v) {
		*falta = err == VORBIS_need_more_data;
		return NULL;
	}
	{
		stb_vorbis_info i = stb_vorbis_get_info(v);

		*hz = (int)i.sample_rate;
		*canales = i.channels;
	}
	return v;
}

/* un trozo: los octetos usados en *usados; las tramas (en estéreo, s) o -1 */
int rpv_trozo(void *vv, const unsigned char *d, int n, int *usados, float *s, int cabe)
{
	stb_vorbis *v = vv;
	float **o = NULL;
	int ch = 0, k = 0, i;

	*usados = stb_vorbis_decode_frame_pushdata(v, d, n, &ch, &o, &k);
	if (*usados == 0 && k == 0)
		return stb_vorbis_get_error(v) == VORBIS_need_more_data || stb_vorbis_get_error(v) == VORBIS__no_error ? 0 : -1;
	if (k > cabe)
		k = cabe;
	for (i = 0; i < k; i++) {
		float l = o[0][i], r = ch > 1 ? o[1][i] : l;

		s[2 * i] = l;
		s[2 * i + 1] = r;
	}
	return k;
}

void rpv_cierra(void *v)
{
	if (v)
		stb_vorbis_close(v);
}
