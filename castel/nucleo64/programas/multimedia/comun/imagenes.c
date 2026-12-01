/* imagenes.c - Hispa-64, multimedia: leer y escribir las imágenes de hoy
 * (imagenes.h). JPEG con libjpeg-turbo (a 1/2, 1/4 u 1/8 para las
 * miniaturas; CMYK también), WebP con libwebp (las animadas con su
 * descodificador de animaciones), AVIF con libavif y dav1d, HEIC con heif.c
 * y libde265; PNG, GIF (animados), BMP, TGA, PSD y PNM con stb_image. Las
 * funciones de stb van «static» (STB_IMAGE_STATIC): no chocan con las de
 * Pintura ni con las de la oficina.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <setjmp.h>
#include <strings.h>
#include <zlib.h>
#include <jpeglib.h>
#include "webp/decode.h"
#include "webp/encode.h"
#include "webp/demux.h"
#include "avif/avif.h"
#include "imagenes.h"
#include "heif.h"

#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_JPEG
#define STBI_NO_PIC
#define STB_IMAGE_STATIC
#define STBI_MAX_DIMENSIONS MM_MAX_LADO
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* PNG con zlib (comprime mejor que lo de stb_image_write) */
static unsigned char *comprime_zlib(unsigned char *d, int n, int *sal, int calidad)
{
	uLongf m = compressBound((uLong)n);
	unsigned char *o = malloc(m);

	(void)calidad;
	if (!o || compress2(o, &m, d, (uLong)n, 6) != Z_OK) {
		free(o);
		return NULL;
	}
	*sal = (int)m;
	return o;
}
#define STBIW_ZLIB_COMPRESS comprime_zlib
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static int falla(char *err, int cabe, const char *t)
{
	if (err && cabe > 0)
		snprintf(err, (size_t)cabe, "%s", t);
	return -1;
}

int mm_formato(const uint8_t *d, uint32_t n)
{
	if (n < 4)
		return MM_NADA;
	if (d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF)
		return MM_JPEG;
	if (n >= 8 && !memcmp(d, "\x89PNG\r\n\x1a\n", 8))
		return MM_PNG;
	if (!memcmp(d, "GIF8", 4))
		return MM_GIF;
	if (n >= 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4))
		return MM_WEBP;
	if (n >= 12 && !memcmp(d + 4, "ftyp", 4)) {
		int c = heif_clase(d, n);

		return c == 2 ? MM_AVIF : c == 1 ? MM_HEIC : MM_NADA;
	}
	if (d[0] == 'B' && d[1] == 'M')
		return MM_BMP;
	if (!memcmp(d, "8BPS", 4))
		return MM_PSD;
	if (d[0] == 'P' && d[1] >= '1' && d[1] <= '6' && (d[2] == '\n' || d[2] == ' ' || d[2] == '\r' || d[2] == '\t'))
		return MM_PNM;
	return MM_NADA;
}

const char *mm_nombre(int f)
{
	static const char *const n[] = { "?", "JPEG", "PNG", "GIF", "BMP", "WebP", "AVIF", "HEIC", "TGA", "PSD", "PNM", "ICO" };
	return f >= 0 && f <= MM_ICO ? n[f] : "?";
}

int mm_extension(const char *nombre)
{
	static const char *const e[] = { "jpg", "jpeg", "jpe", "jfif", "png", "gif", "bmp", "webp", "avif", "heic", "heif", "hif", "tga", "psd", "pnm", "ppm", "pgm", "pbm" };
	const char *p = strrchr(nombre, '.');
	unsigned i;

	if (!p)
		return 0;
	for (i = 0; i < sizeof e / sizeof e[0]; i++)
		if (!strcasecmp(p + 1, e[i]))
			return 1;
	return 0;
}

void mm_suelta(mm_imagen *im)
{
	int i;

	if (im->cuadro)
		for (i = 0; i < im->n; i++)
			free(im->cuadro[i]);
	free(im->cuadro);
	free(im->ms);
	free(im->exif);
	memset(im, 0, sizeof *im);
}

/* reserva n cuadros de an x al (sin rellenar) */
static int prepara(mm_imagen *im, int an, int al, int n, char *err, int cabe)
{
	int i;

	if (an <= 0 || al <= 0 || an > MM_MAX_LADO || al > MM_MAX_LADO)
		return falla(err, cabe, "la imagen mide demasiado (o nada)");
	if ((uint64_t)an * al * (uint64_t)n > MM_MAX_PUNTOS)
		return falla(err, cabe, "la imagen es demasiado grande para la memoria");
	im->an = an;
	im->al = al;
	im->cuadro = calloc((size_t)n, sizeof *im->cuadro);
	im->ms = calloc((size_t)n, sizeof *im->ms);
	if (!im->cuadro || !im->ms)
		return falla(err, cabe, "no hay memoria");
	for (i = 0; i < n; i++) {
		if (!(im->cuadro[i] = malloc((size_t)an * al * 4)))
			return falla(err, cabe, "no hay memoria");
		im->n = i + 1;
	}
	return 0;
}

static void mira_alfa(mm_imagen *im)
{
	int k;
	size_t i, t = (size_t)im->an * im->al;

	for (k = 0; k < im->n; k++)
		for (i = 0; i < t; i++)
			if ((im->cuadro[k][i] >> 24) != 255) {
				im->alfa = 1;
				return;
			}
}

static void guarda_exif(mm_imagen *im, const uint8_t *d, uint32_t n)
{
	if (!d || !n || im->exif)
		return;
	if ((im->exif = malloc(n))) {
		memcpy(im->exif, d, n);
		im->n_exif = n;
	}
}

/* ---- JPEG ---- */
typedef struct {
	struct jpeg_error_mgr pub;
	jmp_buf salto;
	char msj[JMSG_LENGTH_MAX];
} jerror;

static void j_sale(j_common_ptr c)
{
	jerror *e = (jerror *)c->err;

	(*c->err->format_message)(c, e->msj);
	longjmp(e->salto, 1);
}

static void j_calla(j_common_ptr c, int nivel)
{
	(void)c;
	(void)nivel;
}

static int lee_jpeg(const uint8_t *d, uint32_t n, mm_imagen *im, int max_lado, char *err, int cabe)
{
	struct jpeg_decompress_struct c;
	jerror e;
	jpeg_saved_marker_ptr m;
	unsigned char *volatile fila = NULL;
	int cmyk;
	volatile int adobe = 0, r = -1;

	memset(&c, 0, sizeof c);
	c.err = jpeg_std_error(&e.pub);
	e.pub.error_exit = j_sale;
	e.pub.emit_message = j_calla;
	if (setjmp(e.salto)) {
		char t[300];

		snprintf(t, sizeof t, "el JPEG está roto (%s)", e.msj);
		falla(err, cabe, t);
		free(fila);
		jpeg_destroy_decompress(&c);
		return -1;
	}
	jpeg_create_decompress(&c);
	jpeg_mem_src(&c, (unsigned char *)d, n);
	jpeg_save_markers(&c, JPEG_APP0 + 1, 0xFFFF);
	jpeg_save_markers(&c, JPEG_APP0 + 14, 0xFFFF);
	jpeg_read_header(&c, TRUE);
	for (m = c.marker_list; m; m = m->next) {
		if (m->marker == JPEG_APP0 + 1 && m->data_length > 6 && !memcmp(m->data, "Exif\0\0", 6))
			guarda_exif(im, m->data, m->data_length);
		if (m->marker == JPEG_APP0 + 14 && m->data_length >= 5 && !memcmp(m->data, "Adobe", 5))
			adobe = 1;
	}
	cmyk = c.jpeg_color_space == JCS_CMYK || c.jpeg_color_space == JCS_YCCK;
	c.out_color_space = cmyk ? JCS_CMYK : JCS_EXT_BGRA;
	if (max_lado > 0) {
		int lado = c.image_width > c.image_height ? (int)c.image_width : (int)c.image_height, den = 8;

		while (den > 1 && lado / den < max_lado)
			den /= 2;
		c.scale_num = 1;
		c.scale_denom = (unsigned)den;
	}
	c.dct_method = JDCT_ISLOW;
	jpeg_start_decompress(&c);
	if (prepara(im, (int)c.output_width, (int)c.output_height, 1, err, cabe))
		goto fin;
	if (cmyk && !(fila = malloc((size_t)c.output_width * 4))) {
		falla(err, cabe, "no hay memoria");
		goto fin;
	}
	while (c.output_scanline < c.output_height) {
		uint32_t *o = im->cuadro[0] + (size_t)c.output_scanline * im->an;
		unsigned char *f = cmyk ? fila : (unsigned char *)o;
		unsigned x;

		jpeg_read_scanlines(&c, &f, 1);
		if (cmyk)
			for (x = 0; x < c.output_width; x++) {
				unsigned cc = fila[4 * x], mm = fila[4 * x + 1], yy = fila[4 * x + 2], kk = fila[4 * x + 3];

				if (!adobe) {	/* (sin Adobe, CMYK «de verdad»; con él, invertido) */
					cc = 255 - cc;
					mm = 255 - mm;
					yy = 255 - yy;
					kk = 255 - kk;
				}
				o[x] = 0xFF000000u | (cc * kk / 255) << 16 | (mm * kk / 255) << 8 | (yy * kk / 255);
			}
	}
	jpeg_finish_decompress(&c);
	im->formato = MM_JPEG;
	im->bits = 8;
	r = 0;
fin:
	free(fila);
	jpeg_destroy_decompress(&c);
	return r;
}

/* ---- WebP ---- */
static int lee_webp(const uint8_t *d, uint32_t n, mm_imagen *im, int solo_primero, int max_lado, char *err, int cabe)
{
	WebPBitstreamFeatures f;
	WebPData wd = { d, n };
	WebPDemuxer *dm;

	if (WebPGetFeatures(d, n, &f) != VP8_STATUS_OK)
		return falla(err, cabe, "el WebP está roto");
	if ((dm = WebPDemux(&wd))) {
		WebPChunkIterator ci;

		if (WebPDemuxGetChunk(dm, "EXIF", 1, &ci)) {
			guarda_exif(im, ci.chunk.bytes, (uint32_t)ci.chunk.size);
			WebPDemuxReleaseChunkIterator(&ci);
		}
		WebPDemuxDelete(dm);
	}
	im->formato = MM_WEBP;
	im->bits = 8;
	if (f.has_animation) {
		WebPAnimDecoderOptions o;
		WebPAnimDecoder *ad;
		WebPAnimInfo ai;
		int k = 0, antes = 0, t;
		uint8_t *buf;

		WebPAnimDecoderOptionsInit(&o);
		o.color_mode = MODE_BGRA;
		o.use_threads = 1;
		if (!(ad = WebPAnimDecoderNew(&wd, &o)))
			return falla(err, cabe, "el WebP animado está roto");
		WebPAnimDecoderGetInfo(ad, &ai);
		if (prepara(im, (int)ai.canvas_width, (int)ai.canvas_height, solo_primero ? 1 : (int)(ai.frame_count ? ai.frame_count : 1), err, cabe)) {
			WebPAnimDecoderDelete(ad);
			return -1;
		}
		im->bucles = (int)ai.loop_count;
		while (k < im->n && WebPAnimDecoderHasMoreFrames(ad) && WebPAnimDecoderGetNext(ad, &buf, &t)) {
			memcpy(im->cuadro[k], buf, (size_t)im->an * im->al * 4);
			im->ms[k] = t - antes > 0 ? t - antes : 100;
			antes = t;
			k++;
		}
		WebPAnimDecoderDelete(ad);
		if (k == 0)
			return falla(err, cabe, "el WebP animado no tiene cuadros");
		while (im->n > k)	/* (dijo más de los que había) */
			free(im->cuadro[--im->n]);
		if (im->n == 1)
			im->ms[0] = 0;
		mira_alfa(im);
		return 0;
	} else {
		WebPDecoderConfig c;
		int an = f.width, al = f.height;

		if (!WebPInitDecoderConfig(&c))
			return falla(err, cabe, "libwebp no arranca");
		if (max_lado > 0 && (an > max_lado * 2 || al > max_lado * 2)) {
			/* (para las miniaturas: lo descodifica ya pequeño) */
			if (an >= al) {
				al = (int)((int64_t)al * max_lado / an);
				an = max_lado;
			} else {
				an = (int)((int64_t)an * max_lado / al);
				al = max_lado;
			}
			if (an < 1)
				an = 1;
			if (al < 1)
				al = 1;
			c.options.use_scaling = 1;
			c.options.scaled_width = an;
			c.options.scaled_height = al;
		}
		if (prepara(im, an, al, 1, err, cabe))
			return -1;
		c.output.colorspace = MODE_BGRA;
		c.output.is_external_memory = 1;
		c.output.u.RGBA.rgba = (uint8_t *)im->cuadro[0];
		c.output.u.RGBA.stride = an * 4;
		c.output.u.RGBA.size = (size_t)an * al * 4;
		c.options.use_threads = 1;
		if (WebPDecode(d, n, &c) != VP8_STATUS_OK) {
			WebPFreeDecBuffer(&c.output);
			return falla(err, cabe, "el WebP está roto");
		}
		WebPFreeDecBuffer(&c.output);
		im->alfa = f.has_alpha;
		if (im->alfa)
			mira_alfa(im);
		return 0;
	}
}

/* ---- AVIF ---- */
static int lee_avif(const uint8_t *d, uint32_t n, mm_imagen *im, int solo_primero, char *err, int cabe)
{
	avifDecoder *dc = avifDecoderCreate();
	avifResult r;
	int k = 0, cuantos, eje = -1, ang = 0;

	if (!dc)
		return falla(err, cabe, "no hay memoria");
	dc->maxThreads = 4;
	dc->imageSizeLimit = MM_MAX_PUNTOS;
	dc->imageDimensionLimit = MM_MAX_LADO;
	if ((r = avifDecoderSetIOMemory(dc, d, n)) != AVIF_RESULT_OK || (r = avifDecoderParse(dc)) != AVIF_RESULT_OK) {
		char t[200];

		snprintf(t, sizeof t, "el AVIF no se puede leer (%s)", avifResultToString(r));
		avifDecoderDestroy(dc);
		return falla(err, cabe, t);
	}
	cuantos = solo_primero || dc->imageCount < 1 ? 1 : dc->imageCount;
	if (prepara(im, (int)dc->image->width, (int)dc->image->height, cuantos, err, cabe)) {
		avifDecoderDestroy(dc);
		return -1;
	}
	im->bucles = dc->repetitionCount < 0 ? 0 : dc->repetitionCount;
	while (k < cuantos && avifDecoderNextImage(dc) == AVIF_RESULT_OK) {
		avifRGBImage rgb;

		if ((int)dc->image->width != im->an || (int)dc->image->height != im->al)
			break;
		avifRGBImageSetDefaults(&rgb, dc->image);
		rgb.format = AVIF_RGB_FORMAT_BGRA;
		rgb.depth = 8;
		rgb.pixels = (uint8_t *)im->cuadro[k];
		rgb.rowBytes = (uint32_t)im->an * 4;
		rgb.maxThreads = 4;
		if (avifImageYUVToRGB(dc->image, &rgb) != AVIF_RESULT_OK)
			break;
		im->ms[k] = cuantos > 1 ? (int)(dc->imageTiming.duration * 1000 + 0.5) : 0;
		if (k == 0) {
			im->bits = (int)dc->image->depth;
			if (dc->image->exif.size)
				guarda_exif(im, dc->image->exif.data, (uint32_t)dc->image->exif.size);
			if (dc->image->transformFlags & AVIF_TRANSFORM_IROT)
				ang = dc->image->irot.angle & 3;
			if (dc->image->transformFlags & AVIF_TRANSFORM_IMIR)
				eje = dc->image->imir.axis & 1;
		}
		k++;
	}
	if (!dc->alphaPresent)
		for (int j = 0; j < k; j++)
			for (size_t i = 0; i < (size_t)im->an * im->al; i++)
				im->cuadro[j][i] |= 0xFF000000u;
	avifDecoderDestroy(dc);
	if (k == 0)
		return falla(err, cabe, "el AVIF no se puede descodificar");
	while (im->n > k)
		free(im->cuadro[--im->n]);
	im->formato = MM_AVIF;
	/* (libavif da irot antes que imir: es lo que pide el estándar para AVIF) */
	im->orientacion = heif_orientacion(ang, eje, 0);
	mira_alfa(im);
	return 0;
}

/* ---- lo de stb_image (PNG, GIF, BMP, TGA, PSD, PNM) ---- */
static void rgba_a_argb(uint32_t *p, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		uint32_t v = p[i];	/* R G B A en la memoria: 0xAABBGGRR */

		p[i] = (v & 0xFF00FF00u) | (v & 0xFF) << 16 | (v >> 16 & 0xFF);
	}
}

/* el bloque eXIf de un PNG */
static void exif_png(const uint8_t *d, uint32_t n, mm_imagen *im)
{
	uint32_t p = 8;

	while (p + 12 <= n) {
		uint32_t l = (uint32_t)d[p] << 24 | (uint32_t)d[p + 1] << 16 | (uint32_t)d[p + 2] << 8 | d[p + 3];

		if (l > n - p - 12)
			return;
		if (!memcmp(d + p + 4, "eXIf", 4)) {
			guarda_exif(im, d + p + 8, l);
			return;
		}
		if (!memcmp(d + p + 4, "IDAT", 4) || !memcmp(d + p + 4, "IEND", 4))
			return;
		p += 12 + l;
	}
}

static int lee_stb(const uint8_t *d, uint32_t n, mm_imagen *im, int formato, int solo_primero, char *err, int cabe)
{
	int an, al, c, k;
	stbi_uc *p;

	if (formato == MM_GIF) {
		int *esperas = NULL, z = 0;

		p = stbi_load_gif_from_memory(d, (int)n, &esperas, &an, &al, &z, &c, 4);
		if (!p) {
			char t[200];

			snprintf(t, sizeof t, "el GIF no se puede leer (%s)", stbi_failure_reason());
			return falla(err, cabe, t);
		}
		if (prepara(im, an, al, solo_primero ? 1 : z, err, cabe)) {
			stbi_image_free(p);
			free(esperas);
			return -1;
		}
		for (k = 0; k < im->n; k++) {
			memcpy(im->cuadro[k], p + (size_t)k * an * al * 4, (size_t)an * al * 4);
			rgba_a_argb(im->cuadro[k], (size_t)an * al);
			/* (como los navegadores: lo de menos de 20 ms va a 100) */
			im->ms[k] = im->n > 1 ? (esperas && esperas[k] >= 20 ? esperas[k] : 100) : 0;
		}
		stbi_image_free(p);
		free(esperas);
		im->formato = MM_GIF;
		im->bits = 8;
		mira_alfa(im);
		return 0;
	}
	p = stbi_load_from_memory(d, (int)n, &an, &al, &c, 4);
	if (!p) {
		char t[200];

		snprintf(t, sizeof t, "la imagen no se puede leer (%s)", stbi_failure_reason());
		return falla(err, cabe, t);
	}
	if (prepara(im, an, al, 1, err, cabe)) {
		stbi_image_free(p);
		return -1;
	}
	memcpy(im->cuadro[0], p, (size_t)an * al * 4);
	stbi_image_free(p);
	rgba_a_argb(im->cuadro[0], (size_t)an * al);
	im->formato = formato == MM_NADA ? MM_TGA : formato;
	im->bits = 8;
	if (formato == MM_PNG)
		exif_png(d, n, im);
	mira_alfa(im);
	return 0;
}

int mm_lee(const uint8_t *d, uint32_t n, mm_imagen *im, int solo_primero, int max_lado, char *err, int cabe)
{
	int f = mm_formato(d, n), r;

	memset(im, 0, sizeof *im);
	if (err && cabe > 0)
		err[0] = 0;
	switch (f) {
	case MM_JPEG: r = lee_jpeg(d, n, im, max_lado, err, cabe); break;
	case MM_WEBP: r = lee_webp(d, n, im, solo_primero, max_lado, err, cabe); break;
	case MM_AVIF: r = lee_avif(d, n, im, solo_primero, err, cabe); break;
	case MM_HEIC:
		r = heif_lee(d, n, im, err, cabe);
		if (r == -2)	/* (HEIF con AV1 dentro: para libavif) */
			r = lee_avif(d, n, im, solo_primero, err, cabe);
		break;
	default:
		/* (TGA no tiene firma: si no es nada de lo otro, se prueba con stb) */
		r = lee_stb(d, n, im, f, solo_primero, err, cabe);
		if (r && f == MM_NADA)
			falla(err, cabe, "no es una imagen que se sepa leer");
	}
	if (r) {
		mm_suelta(im);
		return -1;
	}
	if (!im->orientacion) {
		im->orientacion = 1;
		/* JPEG, WebP y PNG: la del EXIF (HEIC y AVIF ya la traen de irot e imir, y mandan esas) */
		if (im->exif && f != MM_HEIC && f != MM_AVIF) {
			const uint8_t *e = im->exif;
			uint32_t ne = im->n_exif, i, o, k, cnt;
			int mm;

			for (i = 0; i + 8 <= ne && i < 16; i++)
				if (!memcmp(e + i, "II*\0", 4) || !memcmp(e + i, "MM\0*", 4))
					break;
			if (i + 8 <= ne && i < 16) {
				const uint8_t *t = e + i;
				uint32_t tn = ne - i;

				mm = t[0] == 'M';
#define L16(o_) (mm ? (uint32_t)(t[o_] << 8 | t[(o_) + 1]) : (uint32_t)(t[(o_) + 1] << 8 | t[o_]))
#define L32(o_) (mm ? ((uint32_t)t[o_] << 24 | (uint32_t)t[(o_) + 1] << 16 | (uint32_t)t[(o_) + 2] << 8 | t[(o_) + 3]) \
		    : ((uint32_t)t[(o_) + 3] << 24 | (uint32_t)t[(o_) + 2] << 16 | (uint32_t)t[(o_) + 1] << 8 | t[o_]))
				o = L32(4);
				if (o + 2 <= tn) {
					cnt = L16(o);
					for (k = 0; k < cnt && o + 2 + 12 * k + 12 <= tn; k++)
						if (L16(o + 2 + 12 * k) == 0x0112) {
							uint32_t v = L16(o + 2 + 12 * k + 8);

							if (v >= 1 && v <= 8)
								im->orientacion = (int)v;
							break;
						}
				}
#undef L16
#undef L32
			}
		}
	}
	return 0;
}

uint32_t *mm_orienta(const uint32_t *px, int an, int al, int o, int *an2, int *al2)
{
	uint32_t *d;
	int x, y, da = an, dl = al;

	if (o >= 5 && o <= 8) {
		da = al;
		dl = an;
	}
	if (!(d = malloc((size_t)an * al * 4)))
		return NULL;
	*an2 = da;
	*al2 = dl;
	for (y = 0; y < dl; y++) {
		uint32_t *f = d + (size_t)y * da;

		switch (o) {
		case 2: for (x = 0; x < da; x++) f[x] = px[(size_t)y * an + (an - 1 - x)]; break;
		case 3: for (x = 0; x < da; x++) f[x] = px[(size_t)(al - 1 - y) * an + (an - 1 - x)]; break;
		case 4: memcpy(f, px + (size_t)(al - 1 - y) * an, (size_t)an * 4); break;
		case 5: for (x = 0; x < da; x++) f[x] = px[(size_t)x * an + y]; break;
		case 6: for (x = 0; x < da; x++) f[x] = px[(size_t)(al - 1 - x) * an + y]; break;
		case 7: for (x = 0; x < da; x++) f[x] = px[(size_t)(al - 1 - x) * an + (an - 1 - y)]; break;
		case 8: for (x = 0; x < da; x++) f[x] = px[(size_t)x * an + (an - 1 - y)]; break;
		default: memcpy(f, px + (size_t)y * an, (size_t)an * 4);
		}
	}
	return d;
}

/* ---- escribir ---- */
typedef struct {
	uint8_t *d;
	uint32_t n, cabe;
	int mal;
} salida;

static void a_salida(void *c, void *d, int n)
{
	salida *s = c;

	if (s->mal || n <= 0)
		return;
	if (s->n + (uint32_t)n > s->cabe) {
		uint32_t nc = (s->cabe ? s->cabe * 2 : 65536);
		uint8_t *q;

		while (nc < s->n + (uint32_t)n)
			nc *= 2;
		if (!(q = realloc(s->d, nc))) {
			s->mal = 1;
			return;
		}
		s->d = q;
		s->cabe = nc;
	}
	memcpy(s->d + s->n, d, (size_t)n);
	s->n += (uint32_t)n;
}

int mm_png(const uint32_t *px, int an, int al, uint8_t **sal, uint32_t *n)
{
	salida s = { 0 };
	uint8_t *b;
	size_t i, t = (size_t)an * al;
	int alfa = 0, c;

	for (i = 0; i < t && !alfa; i++)
		alfa = (px[i] >> 24) != 255;
	c = alfa ? 4 : 3;
	if (!(b = malloc(t * (size_t)c)))
		return -1;
	for (i = 0; i < t; i++) {
		b[i * c] = (uint8_t)(px[i] >> 16);
		b[i * c + 1] = (uint8_t)(px[i] >> 8);
		b[i * c + 2] = (uint8_t)px[i];
		if (alfa)
			b[i * c + 3] = (uint8_t)(px[i] >> 24);
	}
	if (!stbi_write_png_to_func(a_salida, &s, an, al, c, b, an * c) || s.mal) {
		free(b);
		free(s.d);
		return -1;
	}
	free(b);
	*sal = s.d;
	*n = s.n;
	return 0;
}

int mm_jpeg(const uint32_t *px, int an, int al, int calidad, uint8_t **sal, uint32_t *n)
{
	struct jpeg_compress_struct c;
	jerror e;
	unsigned char *volatile mem = NULL, *volatile fila;
	unsigned long largo = 0;
	int y, x;

	if (!(fila = malloc((size_t)an * 3)))
		return -1;
	memset(&c, 0, sizeof c);
	c.err = jpeg_std_error(&e.pub);
	e.pub.error_exit = j_sale;
	e.pub.emit_message = j_calla;
	if (setjmp(e.salto)) {
		jpeg_destroy_compress(&c);
		free(fila);
		free(mem);
		return -1;
	}
	jpeg_create_compress(&c);
	jpeg_mem_dest(&c, (unsigned char **)&mem, &largo);
	c.image_width = (JDIMENSION)an;
	c.image_height = (JDIMENSION)al;
	c.input_components = 3;
	c.in_color_space = JCS_RGB;
	jpeg_set_defaults(&c);
	jpeg_set_quality(&c, calidad < 1 ? 1 : calidad > 100 ? 100 : calidad, TRUE);
	c.optimize_coding = TRUE;
	if (calidad >= 90) {	/* (sin submuestrear el color: los bordes de colores, limpios) */
		c.comp_info[0].h_samp_factor = 1;
		c.comp_info[0].v_samp_factor = 1;
	}
	jpeg_start_compress(&c, TRUE);
	for (y = 0; y < al; y++) {
		const uint32_t *p = px + (size_t)y * an;

		for (x = 0; x < an; x++) {
			/* lo transparente, sobre blanco */
			uint32_t v = p[x], a = v >> 24, r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;

			fila[3 * x] = (unsigned char)((r * a + 255 * (255 - a)) / 255);
			fila[3 * x + 1] = (unsigned char)((g * a + 255 * (255 - a)) / 255);
			fila[3 * x + 2] = (unsigned char)((b * a + 255 * (255 - a)) / 255);
		}
		{
			JSAMPROW f = fila;

			jpeg_write_scanlines(&c, &f, 1);
		}
	}
	jpeg_finish_compress(&c);
	jpeg_destroy_compress(&c);
	free(fila);
	/* (mem es de libjpeg: malloc; se da tal cual) */
	*sal = mem;
	*n = (uint32_t)largo;
	return 0;
}

int mm_webp(const uint32_t *px, int an, int al, int calidad, uint8_t **sal, uint32_t *n)
{
	uint8_t *o = NULL;
	size_t t;

	if (calidad > 100)
		t = WebPEncodeLosslessBGRA((const uint8_t *)px, an, al, an * 4, &o);
	else
		t = WebPEncodeBGRA((const uint8_t *)px, an, al, an * 4, (float)(calidad < 1 ? 1 : calidad), &o);
	if (!t || !o)
		return -1;
	if (!(*sal = malloc(t))) {
		WebPFree(o);
		return -1;
	}
	memcpy(*sal, o, t);
	WebPFree(o);
	*n = (uint32_t)t;
	return 0;
}

uint32_t *mm_reduce(const uint32_t *px, int an, int al, int dan, int dal)
{
	uint32_t *d;
	int x, y;

	if (dan < 1)
		dan = 1;
	if (dal < 1)
		dal = 1;
	if (!(d = malloc((size_t)dan * dal * 4)))
		return NULL;
	for (y = 0; y < dal; y++) {
		int y0 = (int)((int64_t)y * al / dal), y1 = (int)((int64_t)(y + 1) * al / dal);

		if (y1 <= y0)
			y1 = y0 + 1;
		for (x = 0; x < dan; x++) {
			int x0 = (int)((int64_t)x * an / dan), x1 = (int)((int64_t)(x + 1) * an / dan), i, j;
			uint64_t sa = 0, sr = 0, sg = 0, sb = 0, cnt;

			if (x1 <= x0)
				x1 = x0 + 1;
			for (j = y0; j < y1; j++) {
				const uint32_t *p = px + (size_t)j * an;

				for (i = x0; i < x1; i++) {
					uint32_t v = p[i], a = v >> 24;

					sa += a;
					sr += (v >> 16 & 255) * a;
					sg += (v >> 8 & 255) * a;
					sb += (v & 255) * a;
				}
			}
			cnt = (uint64_t)(x1 - x0) * (y1 - y0);
			if (sa == 0)
				d[(size_t)y * dan + x] = 0;
			else
				d[(size_t)y * dan + x] = (uint32_t)((sa + cnt / 2) / cnt) << 24 | (uint32_t)(sr / sa) << 16 | (uint32_t)(sg / sa) << 8 | (uint32_t)(sb / sa);
		}
	}
	return d;
}
