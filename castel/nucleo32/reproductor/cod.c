/* cod.c - el Reproductor: lo común de los codificadores de «Copiar el CD»
 * (cod.h): elegir el formato, escribir, las etiquetas (ID3v2.3 y los
 * comentarios de Vorbis), el MD5 y el WAV.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <string.h>
#include "cod.h"
#include "util.h"

const char *cod_ext(int formato)
{
	switch (formato) {
	case CF_FLAC: return "flac";
	case CF_OGG: return "ogg";
	case CF_WAV: return "wav";
	}
	return "mp3";
}

void cod_calidad_omision(cod_calidad *q, int formato)
{
	memset(q, 0, sizeof *q);
	q->formato = formato;
	q->kbps = 192;
	q->vbr = 2;
	q->motor_mp3 = MP3_LAME;
	q->lame_q = 5;
	q->nivel_flac = 5;
	q->calidad_ogg = 6;
}

void cod_nombre(const cod_calidad *q, char *d, int cabe)
{
	switch (q->formato) {
	case CF_FLAC:
		fmt(d, cabe, "FLAC nivel %d (sin pérdida)", q->nivel_flac);
		return;
	case CF_OGG:
		fmt(d, cabe, "OGG Vorbis calidad %d", q->calidad_ogg);
		return;
	case CF_WAV:
		copia(d, cabe, "WAV (tal cual, sin comprimir)");
		return;
	}
	if (q->motor_mp3 == MP3_SHINE)
		fmt(d, cabe, "MP3 %d kbps (shine)", q->kbps ? q->kbps : 192);
	else if (q->kbps)
		fmt(d, cabe, "MP3 %d kbps (LAME)", q->kbps);
	else
		fmt(d, cabe, "MP3 VBR V%d (LAME)", q->vbr);
}

int cod_abre(codificador *c, const cod_calidad *q, so_archivo *a, const cod_etiquetas *e, u32 tramas)
{
	memset(c, 0, sizeof *c);
	c->a = a;
	c->tramas = tramas;
	switch (q->formato) {
	case CF_FLAC: return cflac_abre(c, q->nivel_flac, e);
	case CF_OGG: return cvorbis_abre(c, q->calidad_ogg, e);
	case CF_WAV: return cwav_abre(c, e);
	}
	return cmp3_abre(c, q, e);
}

int cod_da(codificador *c, const i16 *pcm, u32 tramas)
{
	if (!c->da)
		return -1;
	c->dadas += tramas;
	return c->da(c, pcm, tramas);
}

int cod_acaba(codificador *c)
{
	if (c->acaba && c->acaba(c))
		return -1;
	return cod_vacia(c);
}

void cod_suelta(codificador *c)
{
	if (c->suelta)
		c->suelta(c);
	so_suelta(c->sal);
	c->sal = NULL;
	c->sal_n = 0;
	c->suelta = NULL;
	c->da = NULL;
	c->acaba = NULL;
}

int cod_vacia(codificador *c)
{
	u32 t0;
	int r;

	if (!c->sal_n)
		return 0;
	t0 = so_ms();
	r = so_escribe(c->a, c->sal, c->sal_n);
	c->ms_escribir += so_ms() - t0;
	c->sal_n = 0;
	if (r) {
		copia(c->error, sizeof c->error, "no se puede escribir (¿el disco está lleno?)");
		return -1;
	}
	return 0;
}

int cod_escribe(codificador *c, const void *dd, u32 n)
{
	const u8 *d = dd;

	if (!n)
		return 0;
	if (!c->sal)
		c->sal = so_pide(SAL_COD);
	if (!c->sal) {
		/* (sin memoria para esperar: derecho al disco) */
		if (so_escribe(c->a, d, n)) {
			copia(c->error, sizeof c->error, "no se puede escribir (¿el disco está lleno?)");
			return -1;
		}
		c->octetos += n;
		return 0;
	}
	c->octetos += n;
	while (n) {
		u32 k = SAL_COD - c->sal_n;

		if (k > n)
			k = n;
		memcpy(c->sal + c->sal_n, d, k);
		c->sal_n += k;
		d += k;
		n -= k;
		if (c->sal_n == SAL_COD && cod_vacia(c))
			return -1;
	}
	return 0;
}

/* ===================================================== ID3v2.3 (UTF-16) */
typedef struct { u8 *d; u32 n, cabe; } trozos;

static void pon(trozos *t, const void *d, u32 n)
{
	if (t->n + n > t->cabe) {
		u32 nc = (t->n + n) * 2 + 256;
		u8 *nd = so_repide(t->d, nc);

		if (!nd)
			return;
		t->d = nd;
		t->cabe = nc;
	}
	memcpy(t->d + t->n, d, n);
	t->n += n;
}

static void pon8(trozos *t, u32 v) { u8 b = (u8)v; pon(t, &b, 1); }

/* UTF-8 a UTF-16LE (con los pares para lo de fuera del plano básico) */
static void pon_utf16(trozos *t, const char *s)
{
	while (*s) {
		u32 u = utf8_sig(&s);

		if (u >= 0x10000) {
			u32 v = u - 0x10000, a = 0xD800 + (v >> 10), b = 0xDC00 + (v & 0x3FF);

			pon8(t, a), pon8(t, a >> 8), pon8(t, b), pon8(t, b >> 8);
		} else
			pon8(t, u), pon8(t, u >> 8);
	}
}

/* un marco de texto: «TIT2», en UTF-16 con su BOM (comm: el de COMM, con
 * el idioma y una descripción vacía) */
static void marco(trozos *t, const char *id, const char *s, int comm)
{
	u32 inicio, largo;

	if (!s || !s[0])
		return;
	pon(t, id, 4);
	inicio = t->n;
	pon(t, "\0\0\0\0\0\0", 6);	/* el tamaño y las banderas, luego */
	pon8(t, 1);			/* UTF-16 con BOM */
	if (comm) {
		pon(t, "spa", 3);
		pon(t, "\xFF\xFE\0\0", 4);	/* la descripción: vacía */
	}
	pon(t, "\xFF\xFE", 2);
	pon_utf16(t, s);
	if (t->n < inicio + 6)
		return;		/* (sin memoria) */
	largo = t->n - inicio - 6;
	t->d[inicio] = (u8)(largo >> 24);
	t->d[inicio + 1] = (u8)(largo >> 16);
	t->d[inicio + 2] = (u8)(largo >> 8);
	t->d[inicio + 3] = (u8)largo;
}

u8 *cod_id3v2(const cod_etiquetas *e, u32 *n)
{
	trozos t = { 0, 0, 0 };
	char num[24];
	u32 largo;
	static const u8 relleno[256];

	pon(&t, "ID3\x03\0\0\0\0\0\0", 10);
	marco(&t, "TIT2", e->titulo, 0);
	marco(&t, "TPE1", e->artista, 0);
	marco(&t, "TALB", e->album, 0);
	if (e->artista_disco[0] && strcmp(e->artista_disco, e->artista))
		marco(&t, "TPE2", e->artista_disco, 0);
	if (e->pista) {
		if (e->pistas)
			fmt(num, sizeof num, "%d/%d", e->pista, e->pistas);
		else
			fmt(num, sizeof num, "%d", e->pista);
		marco(&t, "TRCK", num, 0);
	}
	marco(&t, "TYER", e->anyo, 0);
	marco(&t, "TCON", e->genero, 0);
	marco(&t, "COMM", e->comentario, 1);
	/* un poco de relleno: para cambiar las etiquetas luego sin reescribirlo todo */
	pon(&t, relleno, sizeof relleno);
	if (!t.d || t.n < 10) {
		so_suelta(t.d);
		*n = 0;
		return NULL;
	}
	largo = t.n - 10;
	t.d[6] = (u8)((largo >> 21) & 0x7F);
	t.d[7] = (u8)((largo >> 14) & 0x7F);
	t.d[8] = (u8)((largo >> 7) & 0x7F);
	t.d[9] = (u8)(largo & 0x7F);
	*n = t.n;
	return t.d;
}

/* ===================================================== los comentarios de Vorbis */
static void pon32le(trozos *t, u32 v) { pon8(t, v), pon8(t, v >> 8), pon8(t, v >> 16), pon8(t, v >> 24); }

static void comentario(trozos *t, u32 *cuantos, const char *clave, const char *v)
{
	u32 a = (u32)strlen(clave), b;

	if (!v || !v[0])
		return;
	b = (u32)strlen(v);
	pon32le(t, a + 1 + b);
	pon(t, clave, a);
	pon(t, "=", 1);
	pon(t, v, b);
	(*cuantos)++;
}

u8 *cod_comentarios(const cod_etiquetas *e, const char *fabricante, u32 *n)
{
	trozos t = { 0, 0, 0 };
	u32 cuantos = 0, donde;
	char num[16];

	pon32le(&t, (u32)strlen(fabricante));
	pon(&t, fabricante, (u32)strlen(fabricante));
	donde = t.n;
	pon32le(&t, 0);
	comentario(&t, &cuantos, "TITLE", e->titulo);
	comentario(&t, &cuantos, "ARTIST", e->artista);
	comentario(&t, &cuantos, "ALBUM", e->album);
	if (e->artista_disco[0] && strcmp(e->artista_disco, e->artista))
		comentario(&t, &cuantos, "ALBUMARTIST", e->artista_disco);
	if (e->pista) {
		fmt(num, sizeof num, "%d", e->pista);
		comentario(&t, &cuantos, "TRACKNUMBER", num);
	}
	if (e->pistas) {
		fmt(num, sizeof num, "%d", e->pistas);
		comentario(&t, &cuantos, "TRACKTOTAL", num);
	}
	comentario(&t, &cuantos, "DATE", e->anyo);
	comentario(&t, &cuantos, "GENRE", e->genero);
	comentario(&t, &cuantos, "COMMENT", e->comentario);
	comentario(&t, &cuantos, "CDDB", e->discid);
	if (!t.d || t.n < donde + 4) {
		so_suelta(t.d);
		*n = 0;
		return NULL;
	}
	t.d[donde] = (u8)cuantos;
	t.d[donde + 1] = (u8)(cuantos >> 8);
	t.d[donde + 2] = (u8)(cuantos >> 16);
	t.d[donde + 3] = (u8)(cuantos >> 24);
	*n = t.n;
	return t.d;
}

/* ===================================================== MD5 (RFC 1321) */
static const u32 md5_k[64] = {
	0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
	0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
	0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
	0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
	0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
	0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
};
static const u8 md5_r[64] = {
	7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
	5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
	4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
	6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
};

static void md5_bloque(md5 *m, const u8 *p)
{
	u32 w[16], a = m->a, b = m->b, c = m->c, d = m->d, i;

	for (i = 0; i < 16; i++)
		w[i] = le32(p + 4 * i);
	for (i = 0; i < 64; i++) {
		u32 f, g, t;

		if (i < 16)
			f = (b & c) | (~b & d), g = i;
		else if (i < 32)
			f = (d & b) | (~d & c), g = (5 * i + 1) & 15;
		else if (i < 48)
			f = b ^ c ^ d, g = (3 * i + 5) & 15;
		else
			f = c ^ (b | ~d), g = (7 * i) & 15;
		t = d;
		d = c;
		c = b;
		f += a + md5_k[i] + w[g];
		b += (f << md5_r[i]) | (f >> (32 - md5_r[i]));
		a = t;
	}
	m->a += a, m->b += b, m->c += c, m->d += d;
}

void md5_empieza(md5 *m)
{
	m->a = 0x67452301, m->b = 0xefcdab89, m->c = 0x98badcfe, m->d = 0x10325476;
	m->largo = 0;
}

void md5_mas(md5 *m, const void *dd, u32 n)
{
	const u8 *d = dd;
	u32 h = (u32)(m->largo & 63);

	m->largo += n;
	if (h) {
		u32 k = 64 - h < n ? 64 - h : n;

		memcpy(m->buf + h, d, k);
		d += k, n -= k, h += k;
		if (h < 64)
			return;
		md5_bloque(m, m->buf);
	}
	while (n >= 64) {
		md5_bloque(m, d);
		d += 64, n -= 64;
	}
	memcpy(m->buf, d, n);
}

void md5_acaba(md5 *m, u8 suma[16])
{
	u64 bits = m->largo * 8;
	u8 fin[8];
	int i;

	md5_mas(m, "\x80", 1);
	while ((m->largo & 63) != 56)
		md5_mas(m, "", 1);
	for (i = 0; i < 8; i++)
		fin[i] = (u8)(bits >> (8 * i));
	md5_mas(m, fin, 8);
	for (i = 0; i < 4; i++) {
		suma[i] = (u8)(m->a >> (8 * i));
		suma[4 + i] = (u8)(m->b >> (8 * i));
		suma[8 + i] = (u8)(m->c >> (8 * i));
		suma[12 + i] = (u8)(m->d >> (8 * i));
	}
}

/* ===================================================== WAV */
static void pon16le(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8); }
static void pon32le_(u8 *p, u32 v) { p[0] = (u8)v, p[1] = (u8)(v >> 8), p[2] = (u8)(v >> 16), p[3] = (u8)(v >> 24); }

typedef struct { u8 *info; u32 info_n; } wav_priv;

static void cabecera_wav(u8 *c, u32 datos, u32 info_n)
{
	memcpy(c, "RIFF", 4);
	pon32le_(c + 4, 36 + datos + (datos & 1) + info_n);
	memcpy(c + 8, "WAVEfmt ", 8);
	pon32le_(c + 16, 16);
	pon16le(c + 20, 1);
	pon16le(c + 22, 2);
	pon32le_(c + 24, 44100);
	pon32le_(c + 28, 44100 * 4);
	pon16le(c + 32, 4);
	pon16le(c + 34, 16);
	memcpy(c + 36, "data", 4);
	pon32le_(c + 40, datos);
}

static int wav_da(codificador *c, const i16 *pcm, u32 tramas)
{
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	return cod_escribe(c, pcm, tramas * 4);
#else
#error "el WAV, en little endian"
#endif
}

static int wav_acaba(codificador *c)
{
	wav_priv *w = c->priv;
	u8 cab[44];
	u32 datos = c->dadas * 4;

	/* la LIST INFO (las etiquetas), detrás de los datos */
	if (w->info && cod_escribe(c, w->info, w->info_n))
		return -1;
	cabecera_wav(cab, datos, w->info_n);
	if (cod_vacia(c) || so_salta_a(c->a, 0) || so_escribe(c->a, cab, 44)) {
		copia(c->error, sizeof c->error, "no se puede rehacer la cabecera del WAV");
		return -1;
	}
	return 0;
}

static void wav_suelta(codificador *c)
{
	wav_priv *w = c->priv;

	if (w) {
		so_suelta(w->info);
		so_suelta(w);
	}
	c->priv = NULL;
}

static void info(trozos *t, const char *id, const char *v)
{
	u32 n;

	if (!v || !v[0])
		return;
	n = (u32)strlen(v) + 1;
	pon(t, id, 4);
	pon32le(t, n);
	pon(t, v, n);
	if (n & 1)
		pon8(t, 0);
}

int cwav_abre(codificador *c, const cod_etiquetas *e)
{
	wav_priv *w = so_pide(sizeof *w);
	trozos t = { 0, 0, 0 };
	u8 cab[44];
	char num[16];

	if (!w)
		return -1;
	memset(w, 0, sizeof *w);
	c->priv = w;
	c->da = wav_da;
	c->acaba = wav_acaba;
	c->suelta = wav_suelta;
	pon(&t, "LIST\0\0\0\0INFO", 12);
	info(&t, "INAM", e->titulo);
	info(&t, "IART", e->artista);
	info(&t, "IPRD", e->album);
	info(&t, "ICRD", e->anyo);
	info(&t, "IGNR", e->genero);
	if (e->pista) {
		fmt(num, sizeof num, "%d", e->pista);
		info(&t, "ITRK", num);
	}
	if (t.d && t.n > 12) {
		pon32le_(t.d + 4, t.n - 8);
		w->info = t.d;
		w->info_n = t.n;
	} else
		so_suelta(t.d);
	cabecera_wav(cab, c->tramas * 4, w->info_n);
	return cod_escribe(c, cab, 44);
}
