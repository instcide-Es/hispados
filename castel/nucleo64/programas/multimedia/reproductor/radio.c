/* radio.c - el Reproductor de Hispa-64: la radio por Internet (y los
 * episodios de los podcasts en directo): el flujo por HTTP o HTTPS con el
 * programa CURL (red.c), las cabeceras («icy-metaint», «Content-Type»,
 * «icy-name»), los metadatos ICY (lo que suena: «StreamTitle='...'») y el
 * sonido: MP3 con minimp3 (la de dvorbis.c del motor, sin otra copia) y
 * Ogg Vorbis de a poco (radio_ogg.c), remuestreado a la tarjeta (dsp.c) y
 * por la salida común (puente.c), con medio segundo por delante y unos
 * segundos de reserva por si la red se para. Las listas de emisora (.PLS,
 * .M3U) se leen primero y se toca su primera dirección.
 * Las emisoras: $HOME/.config/reproductor/emisoras.txt («nombre<TAB>dirección»).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "rp_interno.h"
#include "red.h"
#include "radio_ogg.h"

#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_NO_SIMD
#include "minimp3.h"

#define MAX_AUDIO (2u * 1024 * 1024)	/* lo bajado y sin tocar (unos 2 min a 128 kbps) */
#define RESERVA 48000			/* octetos antes de empezar a sonar */
#define POR_DELANTE_MS 600

enum { D_NADA, D_MP3, D_VORBIS, D_NO_SE };
int strncasecmp_(const char *a, const char *b, int n);

static struct {
	int estado;			/* RPX_R_* */
	int pausa;
	int fuente;			/* RPX_F_RADIO o RPX_F_PODCAST */
	int emisora;
	char url[1024], nombre[160], titulo[256], msj[160], tipo[96];
	red_flujo f;
	int lista_desc;			/* (resolviendo un .PLS o .M3U) */
	int en_cabeceras;
	u8 cab[16384];
	int n_cab;
	int metaint, hasta_meta, meta_falta, n_meta;
	char meta[4096];
	u8 *a;				/* el sonido bajado y sin decodificar */
	int n_a, pos_a;
	int acabado;			/* el flujo se ha acabado */
	int decod;
	mp3dec_t mp3;
	void *vorbis;
	remuestreo rm;
	u32 hz_rm;
	int kbps, canales, hz;
	u32 cortes;
	u64 octetos;
} R;

/* ---- las emisoras ---- */
#define MAX_EMISORAS 200
static struct { char nombre[96]; char url[512]; } E[MAX_EMISORAS];
static int n_em;

static const struct { const char *n, *u; } de_fabrica[] = {
	{ "Radio Paradise (rock y de todo, MP3)", "http://stream.radioparadise.com/mp3-128" },
	{ "SomaFM Groove Salad (ambiente, MP3)", "https://ice1.somafm.com/groovesalad-128-mp3" },
	{ "SomaFM Secret Agent (MP3)", "https://ice1.somafm.com/secretagent-128-mp3" },
	{ "Catalunya Ràdio (MP3)", "https://shoutcast.ccma.cat/ccma/catalunyaradioHD.mp3" },
};

static void guarda_emisoras(void)
{
	char r[MAX_RUTA], r2[MAX_RUTA + 8], t[700];
	so_archivo *a;
	int i;

	fmt(r, sizeof r, "%semisoras.txt", carpeta_rp());
	fmt(r2, sizeof r2, "%s.nuevo", r);
	a = so_crea(r2);
	if (!a)
		return;
	so_escribe(a, "# Las emisoras del Reproductor: nombre<TAB>dirección\n", 54);
	for (i = 0; i < n_em; i++) {
		fmt(t, sizeof t, "%s\t%s\n", E[i].nombre, E[i].url);
		so_escribe(a, t, (u32)strlen(t));
	}
	so_cierra(a);
	rename(r2, r);
}

void radio_lee_emisoras(void)
{
	char r[MAX_RUTA], *t, *p;
	u32 n;
	int i;

	n_em = 0;
	fmt(r, sizeof r, "%semisoras.txt", carpeta_rp());
	t = (char *)so_lee_todo(r, &n, 1024 * 1024);
	if (!t) {
		for (i = 0; i < (int)(sizeof de_fabrica / sizeof de_fabrica[0]); i++)
			rpx_radio_anade(de_fabrica[i].n, de_fabrica[i].u);
		return;
	}
	for (p = t; p && *p && n_em < MAX_EMISORAS; ) {
		char *fin = strchr(p, '\n'), *tab;

		if (fin)
			*fin = 0;
		if (*p != '#' && (tab = strchr(p, '\t'))) {
			*tab = 0;
			copia(E[n_em].nombre, sizeof E[n_em].nombre, p);
			copia(E[n_em].url, sizeof E[n_em].url, tab + 1);
			n = (u32)strlen(E[n_em].url);
			while (n && (E[n_em].url[n - 1] == '\r' || E[n_em].url[n - 1] == ' '))
				E[n_em].url[--n] = 0;
			if (E[n_em].url[0])
				n_em++;
		}
		p = fin ? fin + 1 : NULL;
	}
	so_suelta(t);
}

int rpx_radio_n(void) { return n_em; }

void rpx_radio_emisora(int i, char *nombre, int cn, char *url, int cu)
{
	if (i < 0 || i >= n_em)
		return;
	if (nombre)
		copia(nombre, cn, E[i].nombre);
	if (url)
		copia(url, cu, E[i].url);
}

int rpx_radio_anade(const char *nombre, const char *url)
{
	if (n_em >= MAX_EMISORAS || (strncmp(url, "http://", 7) && strncmp(url, "https://", 8)))
		return -1;
	copia(E[n_em].nombre, sizeof E[n_em].nombre, nombre && nombre[0] ? nombre : url);
	copia(E[n_em].url, sizeof E[n_em].url, url);
	n_em++;
	guarda_emisoras();
	return n_em - 1;
}

void rpx_radio_quita(int i)
{
	if (i < 0 || i >= n_em)
		return;
	if (R.emisora == i && R.estado != RPX_R_NADA)
		radio_para();
	memmove(&E[i], &E[i + 1], (size_t)(n_em - i - 1) * sizeof E[0]);
	n_em--;
	if (R.emisora > i)
		R.emisora--;
	guarda_emisoras();
}

/* ---- el flujo ---- */
void radio_para(void)
{
	if (R.estado == RPX_R_NADA && !R.f.pid)
		return;
	red_cierra(&R.f);
	if (R.lista_desc >= 0)
		desc_suelta(R.lista_desc);
	R.lista_desc = -1;
	if (R.vorbis)
		rpv_cierra(R.vorbis);
	R.vorbis = NULL;
	rm_suelta(&R.rm);
	R.hz_rm = 0;
	so_suelta(R.a);
	R.a = NULL;
	R.n_a = R.pos_a = 0;
	R.estado = RPX_R_NADA;
	R.titulo[0] = 0;
	if (fuente == RPX_F_RADIO || fuente == RPX_F_PODCAST) {
		salida_vacia();
		fuente = RPX_F_NADA;
	}
	R.emisora = -1;
}

static int conecta(const char *url)
{
	if (red_abre(&R.f, url, R.fuente == RPX_F_RADIO)) {
		R.estado = RPX_R_ERROR;
		fmt(R.msj, sizeof R.msj, "No se puede lanzar CURL para %s", url);
		return -1;
	}
	R.en_cabeceras = R.fuente == RPX_F_RADIO;
	R.estado = RPX_R_CONECTANDO;
	copia(R.msj, sizeof R.msj, "Conectando…");
	return 0;
}

static int es_lista(const char *url)
{
	const char *q = strchr(url, '?');
	int n = q ? (int)(q - url) : (int)strlen(url);

	return (n > 4 && (!strncmp(url + n - 4, ".pls", 4) || !strncmp(url + n - 4, ".PLS", 4) || !strncmp(url + n - 4, ".m3u", 4) || !strncmp(url + n - 4, ".M3U", 4)));
}

int rpx_radio_toca_url(const char *url, const char *nombre, int fuente_)
{
	radio_para();
	rpx_video_para();
	motor_suelta_tarjeta();
	memset(&R, 0, sizeof R);
	R.lista_desc = -1;
	R.emisora = -1;
	R.fuente = fuente_ == RPX_F_PODCAST ? RPX_F_PODCAST : RPX_F_RADIO;
	copia(R.url, sizeof R.url, url);
	copia(R.nombre, sizeof R.nombre, nombre && nombre[0] ? nombre : url);
	R.a = so_pide(MAX_AUDIO);
	if (!R.a)
		return -1;
	mp3dec_init(&R.mp3);
	fuente = R.fuente;
	error_rp[0] = 0;
	if (es_lista(url)) {
		R.lista_desc = desc_empieza(url, NULL);
		if (R.lista_desc < 0) {
			R.estado = RPX_R_ERROR;
			copia(R.msj, sizeof R.msj, "No se puede lanzar CURL");
			return -1;
		}
		R.estado = RPX_R_CONECTANDO;
		copia(R.msj, sizeof R.msj, "Leyendo la lista de la emisora…");
		return 0;
	}
	return conecta(url);
}

int rpx_radio_toca(int i)
{
	int r;

	if (i < 0 || i >= n_em)
		return -1;
	r = rpx_radio_toca_url(E[i].url, E[i].nombre, RPX_F_RADIO);
	R.emisora = i;
	return r;
}

int rpx_radio_actual(void) { return R.estado != RPX_R_NADA ? R.emisora : -1; }

int rpx_radio_estado(char *msj, int cabe)
{
	if (msj)
		copia(msj, cabe, R.estado == RPX_R_NADA ? "" : R.pausa ? "En pausa" : R.msj);
	return R.estado;
}

void rpx_radio_titulo(char *d, int cabe) { copia(d, cabe, R.titulo); }
int rpx_radio_kbps(void) { return R.kbps; }
int radio_sonando(void) { return R.estado == RPX_R_NADA || R.estado == RPX_R_ERROR ? 0 : R.pausa ? 2 : 1; }

void radio_pausa(int si)
{
	R.pausa = si < 0 ? !R.pausa : si;
	if (R.pausa)
		salida_vacia();
}

void radio_info(rpx_info *i)
{
	copia(i->titulo, sizeof i->titulo, R.titulo[0] ? R.titulo : R.nombre);
	copia(i->artista, sizeof i->artista, R.titulo[0] ? R.nombre : "");
	copia(i->album, sizeof i->album, R.fuente == RPX_F_RADIO ? "Radio por Internet" : "Podcast");
	fmt(i->formato, sizeof i->formato, "%s%s", R.decod == D_MP3 ? "MP3" : R.decod == D_VORBIS ? "Ogg Vorbis" : "", R.decod == D_NADA ? "" : " (en directo)");
	i->hz = (u32)R.hz;
	i->kbps = (u32)R.kbps;
	i->canales = R.canales;
	i->fuente = R.fuente;
}

/* «Clave: valor» de un bloque de cabeceras */
static int cabecera(const char *b, const char *clave, char *d, int cabe)
{
	const char *p = b;
	int n = (int)strlen(clave);

	while (p && *p) {
		if (!strncasecmp_(p, clave, n) && p[n] == ':') {
			int k = 0;

			p += n + 1;
			while (*p == ' ')
				p++;
			while (*p && *p != '\r' && *p != '\n' && k + 1 < cabe)
				d[k++] = *p++;
			d[k] = 0;
			return 1;
		}
		p = strchr(p, '\n');
		if (p)
			p++;
	}
	return 0;
}

/* (el que no hay en util.c) */
int strncasecmp_(const char *a, const char *b, int n)
{
	int i;

	for (i = 0; i < n; i++) {
		int x = mayus((u8)a[i]), y = mayus((u8)b[i]);

		if (x != y)
			return x - y;
		if (!x)
			return 0;
	}
	return 0;
}

/* lo de las cabeceras; 1 si ya empieza el sonido */
static int mira_cabeceras(void)
{
	for (;;) {
		char *fin = NULL, tmp[96];
		int i, largo = 0, st = 0;

		for (i = 0; i + 1 < R.n_cab; i++) {
			if (R.cab[i] == '\n' && R.cab[i + 1] == '\n') { fin = (char *)R.cab + i; largo = i + 2; break; }
			if (i + 3 < R.n_cab && !memcmp(R.cab + i, "\r\n\r\n", 4)) { fin = (char *)R.cab + i; largo = i + 4; break; }
		}
		if (!fin) {
			if (R.n_cab >= (int)sizeof R.cab - 1) {
				/* (no son cabeceras: el sonido sin más) */
				R.en_cabeceras = 0;
				return 1;
			}
			return 0;
		}
		*fin = 0;
		{
			const char *l = (const char *)R.cab, *sp = strchr(l, ' ');

			if (sp && (!strncmp(l, "HTTP/", 5) || !strncmp(l, "ICY", 3)))
				st = a_entero(sp + 1);
		}
		if (st >= 100 && st < 200) {
			memmove(R.cab, R.cab + largo, (size_t)(R.n_cab - largo));
			R.n_cab -= largo;
			continue;
		}
		if (st >= 300 && st < 400) {
			memmove(R.cab, R.cab + largo, (size_t)(R.n_cab - largo));
			R.n_cab -= largo;
			continue;
		}
		if (cabecera((char *)R.cab, "icy-metaint", tmp, sizeof tmp))
			R.metaint = a_entero(tmp);
		if (R.metaint < 0 || R.metaint > 1 << 20)
			R.metaint = 0;
		R.hasta_meta = R.metaint;
		cabecera((char *)R.cab, "Content-Type", R.tipo, sizeof R.tipo);
		if (cabecera((char *)R.cab, "icy-name", tmp, sizeof tmp) && tmp[0] && R.emisora < 0)
			copia(R.nombre, sizeof R.nombre, tmp);
		if (cabecera((char *)R.cab, "icy-br", tmp, sizeof tmp))
			R.kbps = a_entero(tmp);
		reg("radio: cabeceras: %d, %s, icy-metaint %d", st, R.tipo, R.metaint);
		/* lo que queda detrás de las cabeceras ya es el sonido */
		memmove(R.cab, R.cab + largo, (size_t)(R.n_cab - largo));
		R.n_cab -= largo;
		R.en_cabeceras = 0;
		return 1;
	}
}

static void anade_audio(const u8 *d, int n)
{
	if (R.pos_a > 0 && R.n_a + n > (int)MAX_AUDIO) {
		memmove(R.a, R.a + R.pos_a, (size_t)(R.n_a - R.pos_a));
		R.n_a -= R.pos_a;
		R.pos_a = 0;
	}
	if (R.n_a + n > (int)MAX_AUDIO) {
		/* (en pausa mucho rato: lo más viejo se tira; la radio es en directo) */
		int sobra = R.n_a + n - (int)MAX_AUDIO;

		if (sobra > R.n_a)
			sobra = R.n_a;
		memmove(R.a, R.a + sobra, (size_t)(R.n_a - sobra));
		R.n_a -= sobra;
		if (R.decod == D_MP3)
			mp3dec_init(&R.mp3);
	}
	memcpy(R.a + R.n_a, d, (size_t)n);
	R.n_a += n;
	R.octetos += (u64)n;
}

static void mira_meta(void)
{
	const char *p = strstr(R.meta, "StreamTitle='");

	if (p) {
		const char *f;
		char t[256];
		int n;

		p += 13;
		f = strstr(p, "';");
		n = f ? (int)(f - p) : (int)strlen(p);
		if (n >= (int)sizeof t)
			n = (int)sizeof t - 1;
		memcpy(t, p, (size_t)n);
		t[n] = 0;
		if (!es_utf8((const u8 *)t, n)) {
			char u[256];

			latin1_a_utf8((const u8 *)t, n, u, sizeof u);
			copia(t, sizeof t, u);
		}
		if (strcmp(t, R.titulo)) {
			copia(R.titulo, sizeof R.titulo, t);
			reg("radio: suena «%s»", t);
		}
	}
}

/* lo que llega del tubo: las cabeceras, el sonido y los metadatos */
static void entra(const u8 *d, int n)
{
	while (n > 0) {
		if (R.en_cabeceras) {
			int k = (int)sizeof R.cab - 1 - R.n_cab;

			if (k > n)
				k = n;
			memcpy(R.cab + R.n_cab, d, (size_t)k);
			R.n_cab += k;
			d += k;
			n -= k;
			if (mira_cabeceras() && R.n_cab) {
				/* (lo que ha sobrado de las cabeceras, otra vez por aquí) */
				u8 sobra[sizeof R.cab];
				int s = R.n_cab;

				memcpy(sobra, R.cab, (size_t)s);
				R.n_cab = 0;
				entra(sobra, s);
			}
			continue;
		}
		if (R.meta_falta > 0) {
			int k = n < R.meta_falta ? n : R.meta_falta;

			if (R.n_meta + k < (int)sizeof R.meta) {
				memcpy(R.meta + R.n_meta, d, (size_t)k);
				R.n_meta += k;
			}
			R.meta_falta -= k;
			d += k;
			n -= k;
			if (!R.meta_falta) {
				R.meta[R.n_meta < (int)sizeof R.meta ? R.n_meta : (int)sizeof R.meta - 1] = 0;
				mira_meta();
				R.hasta_meta = R.metaint;
			}
			continue;
		}
		if (R.metaint > 0 && R.hasta_meta == 0) {
			R.meta_falta = d[0] * 16;
			R.n_meta = 0;
			d++;
			n--;
			if (!R.meta_falta)
				R.hasta_meta = R.metaint;
			continue;
		}
		{
			int k = n;

			if (R.metaint > 0 && k > R.hasta_meta)
				k = R.hasta_meta;
			anade_audio(d, k);
			if (R.metaint > 0)
				R.hasta_meta -= k;
			d += k;
			n -= k;
		}
	}
}

static void elige_decod(void)
{
	const u8 *p = R.a + R.pos_a;
	int n = R.n_a - R.pos_a;

	if (R.decod != D_NADA || n < 4)
		return;
	if (!memcmp(p, "OggS", 4) || strstr(R.tipo, "ogg"))
		R.decod = D_VORBIS;
	else if (strstr(R.tipo, "aac") || strstr(R.tipo, "mp4") || strstr(R.tipo, "m4a") || strstr(R.tipo, "mpegurl")) {
		R.decod = D_NO_SE;
		R.estado = RPX_R_ERROR;
		fmt(R.msj, sizeof R.msj, "Esta emisora va en %s: aún no se sabe tocar (sí MP3 y Ogg Vorbis)", R.tipo);
	} else
		R.decod = D_MP3;
}

/* decodifica un trozo y lo da a la salida; 0 si no hay bastante */
static float pcm[MINIMP3_MAX_SAMPLES_PER_FRAME], est[4608 * 2], sal[4608 * 2 * 8];

static void a_salida(const float *s, int n, int hz)
{
	int k;

	if (R.hz_rm != (u32)hz) {
		rm_suelta(&R.rm);
		rm_prepara(&R.rm, (u32)hz, M.hz);
		R.hz_rm = (u32)hz;
	}
	k = rm_hace(&R.rm, s, n, sal, (int)(sizeof sal / sizeof sal[0] / 2));
	if (k > 0)
		salida_da(sal, k);
}

static int decodifica(void)
{
	const u8 *p = R.a + R.pos_a;
	int n = R.n_a - R.pos_a;

	if (R.decod == D_MP3) {
		mp3dec_frame_info_t fi;
		int s, i;

		if (n < 16384 && !R.acabado)
			return 0;
		if (n <= 0)
			return 0;
		s = mp3dec_decode_frame(&R.mp3, p, n, pcm, &fi);
		if (!fi.frame_bytes) {
			if (R.acabado)
				R.pos_a = R.n_a;
			return 0;
		}
		R.pos_a += fi.frame_bytes;
		if (s <= 0)
			return 1;
		R.hz = fi.hz;
		R.canales = fi.channels;
		if (!R.kbps || R.fuente == RPX_F_PODCAST)
			R.kbps = fi.bitrate_kbps;
		for (i = 0; i < s; i++) {
			est[2 * i] = pcm[fi.channels > 1 ? 2 * i : i];
			est[2 * i + 1] = pcm[fi.channels > 1 ? 2 * i + 1 : i];
		}
		a_salida(est, s, fi.hz);
		return 1;
	}
	if (R.decod == D_VORBIS) {
		int usados = 0, k;

		if (n <= 0)
			return 0;
		if (!R.vorbis) {
			int falta;

			R.vorbis = rpv_abre(p, n, &usados, &R.hz, &R.canales, &falta);
			if (!R.vorbis) {
				if (!falta || n > 256 * 1024) {
					R.estado = RPX_R_ERROR;
					copia(R.msj, sizeof R.msj, "No es un Ogg Vorbis que se sepa tocar");
				}
				return 0;
			}
			R.pos_a += usados;
			return 1;
		}
		k = rpv_trozo(R.vorbis, p, n, &usados, est, 4608);
		R.pos_a += usados;
		if (k < 0) {
			/* (una canción nueva en la emisora: otro flujo lógico) */
			rpv_cierra(R.vorbis);
			R.vorbis = NULL;
			return 1;
		}
		if (k > 0)
			a_salida(est, k, R.hz);
		return usados > 0 || k > 0;
	}
	return 0;
}

int radio_ciclo(u32 presupuesto)
{
	static u8 b[65536];
	u32 t0 = so_ms();
	int cambio = 0, k, vueltas = 0;

	if (R.estado == RPX_R_NADA || R.estado == RPX_R_ERROR)
		return 0;
	if (R.lista_desc >= 0) {
		int e = desc_estado(R.lista_desc, NULL);

		if (e == 0)
			return 0;
		if (e == 1) {
			unsigned int n;
			char *t = (char *)desc_toma(R.lista_desc, &n), *p, url[1024] = "";

			for (p = t; p && *p && !url[0]; ) {
				char *h = strstr(p, "http");
				int i = 0;

				if (!h)
					break;
				while (h[i] && h[i] != '\r' && h[i] != '\n' && h[i] != ' ' && i < (int)sizeof url - 1) {
					url[i] = h[i];
					i++;
				}
				url[i] = 0;
				p = h + i;
			}
			free(t);
			desc_suelta(R.lista_desc);
			R.lista_desc = -1;
			if (url[0]) {
				copia(R.url, sizeof R.url, url);
				conecta(url);
				return 1;
			}
		} else {
			desc_suelta(R.lista_desc);
			R.lista_desc = -1;
		}
		R.estado = RPX_R_ERROR;
		copia(R.msj, sizeof R.msj, "La lista de la emisora no se ha podido leer");
		return 1;
	}
	/* lo que haya llegado */
	while (!R.acabado && vueltas++ < 8 && (k = red_lee(&R.f, b, sizeof b)) != 0) {
		if (k < 0) {
			R.acabado = 1;
			break;
		}
		entra(b, k);
		if (R.estado == RPX_R_CONECTANDO) {
			R.estado = RPX_R_CARGANDO;
			copia(R.msj, sizeof R.msj, "Cargando…");
			cambio = 1;
		}
	}
	if (R.acabado && R.octetos == 0) {
		R.estado = RPX_R_ERROR;
		copia(R.msj, sizeof R.msj, R.fuente == RPX_F_RADIO ? "La emisora no contesta (o la dirección no vale)" : "El episodio no se puede bajar");
		red_cierra(&R.f);
		return 1;
	}
	elige_decod();
	if (R.estado == RPX_R_ERROR)
		return 1;
	if (R.pausa)
		return cambio;
	if (R.estado == RPX_R_CARGANDO && (R.n_a - R.pos_a >= RESERVA || R.acabado)) {
		R.estado = RPX_R_SONANDO;
		copia(R.msj, sizeof R.msj, "En directo");
		cambio = 1;
	}
	if (R.estado != RPX_R_SONANDO)
		return cambio;
	while (salida_ms() < POR_DELANTE_MS && so_ms() - t0 < presupuesto) {
		if (!decodifica())
			break;
	}
	if (R.n_a - R.pos_a < 2048 && !R.acabado && salida_ms() < 80) {
		/* la red no da para tanto: se espera otra vez la reserva */
		R.estado = RPX_R_CARGANDO;
		R.cortes++;
		copia(R.msj, sizeof R.msj, "Cargando… (la red va lenta)");
		cambio = 1;
	}
	if (R.acabado && R.n_a - R.pos_a <= 0 && salida_ms() == 0) {
		int era = R.fuente;

		reg("radio: se acaba el flujo (%u octetos)", (unsigned)R.octetos);
		radio_para();
		if (era == RPX_F_PODCAST)
			pod_al_acabar_flujo();
		cambio = 1;
	}
	return cambio;
}
