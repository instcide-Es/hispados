/* prueba_imagenes.c - Hispa-64, multimedia: la prueba de imagenes.c, heif.c y
 * exif.c en el anfitrión (con ASan y UBSan: anfitrion.sh), con las fotos de
 * haz_fotos.py:
 *
 *   imagenes CARPETA     (dice «bien: ...» o «MAL: ...» de cada cosa y acaba
 *                         con «== imágenes: N bien, M mal»)
 *   imagenes --webp ENTRADA SALIDA CALIDAD   (para hacer las fotos WebP de las
 *                         pruebas en Hispa-64: 101 sin pérdida)
 *   imagenes --webp-animada SALIDA           (3 cuadros de 100 ms)
 *
 * Lo que se compara con lo que da ImageMagick va con la PSNR (los JPEG, AVIF y
 * HEIC pierden algo, y cada descodificador redondea a su manera); lo que no
 * pierde (PNG, WebP sin pérdida, la ida y vuelta de PNG), punto por punto.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "imagenes.h"
#include "heif.h"
#include "exif.h"
#include "webp/encode.h"
#include "webp/mux.h"

static int nbien, nmal;
static const char *C;

static void bien(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void bien(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	printf("  bien: ");
	vprintf(f, a);
	printf("\n");
	va_end(a);
	nbien++;
}

static void mal(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void mal(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	printf("  MAL:  ");
	vprintf(f, a);
	printf("\n");
	va_end(a);
	nmal++;
}

static uint8_t *lee(const char *nombre, uint32_t *n)
{
	char r[600];
	FILE *f;
	long l;
	uint8_t *d;

	snprintf(r, sizeof r, "%s/%s", C, nombre);
	if (!(f = fopen(r, "rb")))
		return NULL;
	fseek(f, 0, SEEK_END);
	l = ftell(f);
	fseek(f, 0, SEEK_SET);
	d = malloc((size_t)l + 1);
	if (d && fread(d, 1, (size_t)l, f) != (size_t)l) {
		free(d);
		d = NULL;
	}
	fclose(f);
	*n = (uint32_t)l;
	return d;
}

/* un PPM (P6) o PAM (P7, RGB_ALPHA) a 0xAARRGGBB */
static uint32_t *lee_pnm(const char *nombre, int *an, int *al)
{
	uint32_t n, i;
	uint8_t *d = lee(nombre, &n), *p;
	uint32_t *o;
	int prof = 3, max = 255;

	if (!d)
		return NULL;
	if (!memcmp(d, "P6", 2)) {
		if (sscanf((char *)d + 2, "%d %d %d", an, al, &max) != 3) {
			free(d);
			return NULL;
		}
		p = d + 2;
		for (i = 0; i < 3; i++) {
			while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')
				p++;
			while (*p >= '0' && *p <= '9')
				p++;
		}
		p++;
	} else if (!memcmp(d, "P7", 2)) {
		char *q;

		*an = atoi(strstr((char *)d, "WIDTH") + 6);
		*al = atoi(strstr((char *)d, "HEIGHT") + 7);
		prof = atoi(strstr((char *)d, "DEPTH") + 6);
		q = strstr((char *)d, "ENDHDR\n");
		p = (uint8_t *)q + 7;
	} else {
		free(d);
		return NULL;
	}
	o = malloc((size_t)*an * *al * 4);
	for (i = 0; i < (uint32_t)(*an * *al); i++) {
		uint8_t *s = p + (size_t)i * prof;

		o[i] = (prof == 4 ? (uint32_t)s[3] << 24 : 0xFF000000u) | (uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | s[2];
	}
	free(d);
	return o;
}

/* la PSNR de lo que se ve (RGB, sobre negro lo transparente) */
static double psnr(const uint32_t *a, const uint32_t *b, int n)
{
	double e = 0;
	int i, k;

	for (i = 0; i < n; i++)
		for (k = 0; k < 24; k += 8) {
			int x = a[i] >> k & 255, y = b[i] >> k & 255;

			e += (double)(x - y) * (x - y);
		}
	e /= 3.0 * n;
	return e == 0 ? 99 : 10 * log10(255.0 * 255.0 / e);
}

static int abre(const char *nombre, mm_imagen *im, int solo_primero, int max_lado)
{
	uint32_t n;
	uint8_t *d = lee(nombre, &n);
	char err[300];
	int r;

	if (!d) {
		mal("%s: no está", nombre);
		return -1;
	}
	r = mm_lee(d, n, im, solo_primero, max_lado, err, sizeof err);
	free(d);
	if (r)
		mal("%s: %s", nombre, err);
	return r;
}

/* la imagen girada como dice su orientación */
static uint32_t *vista(const mm_imagen *im, int *an, int *al)
{
	return mm_orienta(im->cuadro[0], im->an, im->al, im->orientacion, an, al);
}

static void compara(const char *nombre, const char *esperada, double minimo)
{
	mm_imagen im;
	uint32_t *e, *v;
	int ea, el, va, vl;

	if (abre(nombre, &im, 0, 0))
		return;
	e = lee_pnm(esperada, &ea, &el);
	v = vista(&im, &va, &vl);
	if (getenv("MM_VUELCA") && v) {	/* (para mirar a ojo lo que sale) */
		char r[600];
		FILE *f;
		int i;

		snprintf(r, sizeof r, "%s/%s.ppm", getenv("MM_VUELCA"), nombre);
		if ((f = fopen(r, "wb"))) {
			fprintf(f, "P6\n%d %d\n255\n", va, vl);
			for (i = 0; i < va * vl; i++) {
				uint8_t b[3] = { (uint8_t)(v[i] >> 16), (uint8_t)(v[i] >> 8), (uint8_t)v[i] };

				fwrite(b, 1, 3, f);
			}
			fclose(f);
		}
	}
	if (!e)
		mal("%s: no está %s", nombre, esperada);
	else if (ea != va || el != vl)
		mal("%s: %d x %d, y debía ser %d x %d", nombre, va, vl, ea, el);
	else {
		double q = psnr(e, v, ea * el);

		if (q >= minimo)
			bien("%s (%s): %d x %d, orientación %d, como ImageMagick (PSNR %.1f dB, de %.0f como poco)", nombre, mm_nombre(im.formato), va, vl,
			     im.orientacion, q, minimo);
		else
			mal("%s: PSNR %.1f dB con lo de ImageMagick (de %.0f como poco)", nombre, q, minimo);
	}
	free(e);
	free(v);
	mm_suelta(&im);
}

static void prueba_exif(void)
{
	mm_imagen im;
	mm_exif e;
	char t[1500];

	if (abre("foto.jpg", &im, 1, 0))
		return;
	if (!im.exif || mm_exif_lee(im.exif, im.n_exif, &e)) {
		mal("foto.jpg: sin EXIF");
		mm_suelta(&im);
		return;
	}
	mm_exif_texto(&e, t, sizeof t);
	for (char *q = t; *q; q++)
		if (*q == '\n')
			*q = ';';
	if (im.orientacion == 6 && e.orientacion == 6 && !strcmp(e.marca, "Hispa") && !strcmp(e.modelo, "Cámara de prueba") && e.iso == 200
	    && e.exp_num == 1 && e.exp_den == 250 && e.f_num == 18 && e.f_den == 10 && e.focal35 == 26 && e.gps && fabs(e.lat - 40.41667) < 1e-4
	    && fabs(e.lon + 3.70380) < 1e-4 && fabs(e.alt - 657) < 1e-6 && strstr(t, "Exposición: 1/250 s, f/1,8, ISO 200") && strstr(t, "Hecha el 29/11/2026 a las 18:05")
	    && strstr(t, "Lugar: 40,41667 N, 3,70380 O"))
		bien("EXIF de foto.jpg: %s", t);
	else
		mal("EXIF de foto.jpg: orientación %d/%d, «%s» «%s», ISO %d, %d/%d, f %d/%d, GPS %d %.5f %.5f %.0f; «%s»", im.orientacion, e.orientacion, e.marca, e.modelo,
		    e.iso, e.exp_num, e.exp_den, e.f_num, e.f_den, e.gps, e.lat, e.lon, e.alt, t);
	mm_suelta(&im);
	/* el de la rejilla HEIC (un item Exif) */
	if (!abre("rejilla.heic", &im, 1, 0)) {
		if (im.exif && !mm_exif_lee(im.exif, im.n_exif, &e) && !strcmp(e.marca, "Hispa") && e.orientacion == 1)
			bien("EXIF de rejilla.heic (el item «Exif» que describe a la imagen): «%s %s»", e.marca, e.modelo);
		else
			mal("EXIF de rejilla.heic: %s", im.exif ? "no se lee" : "no está");
		mm_suelta(&im);
	}
}

static void prueba_miniatura(void)
{
	mm_imagen im;

	if (abre("foto.jpg", &im, 1, 100))
		return;
	if (im.an == 160 && im.al == 120)
		bien("miniatura de un JPEG: descomprimido ya a 1/4 (160 x 120 para pedir 100 o más)");
	else
		mal("miniatura de un JPEG: %d x %d (y debía ser 160 x 120)", im.an, im.al);
	mm_suelta(&im);
}

static void prueba_png_alfa(void)
{
	mm_imagen im;
	uint32_t *e, n;
	int ea, el;
	uint8_t *s;

	if (abre("alfa.png", &im, 0, 0))
		return;
	e = lee_pnm("esperadas/alfa.pam", &ea, &el);
	if (e && ea == im.an && el == im.al && !memcmp(e, im.cuadro[0], (size_t)ea * el * 4) && im.alfa)
		bien("alfa.png: con su transparencia, punto por punto como ImageMagick");
	else
		mal("alfa.png: no sale igual (alfa %d)", im.alfa);
	/* ida y vuelta: PNG */
	if (!mm_png(im.cuadro[0], im.an, im.al, &s, &n)) {
		mm_imagen b;
		char err[200];

		if (!mm_lee(s, n, &b, 0, 0, err, sizeof err) && b.an == im.an && b.al == im.al && !memcmp(b.cuadro[0], im.cuadro[0], (size_t)im.an * im.al * 4)) {
			bien("PNG escrito y leído otra vez: igual, punto por punto (%u octetos)", n);
			mm_suelta(&b);
		} else
			mal("PNG escrito: no se lee igual");
		free(s);
	} else
		mal("PNG: no se escribe");
	free(e);
	mm_suelta(&im);
}

static void prueba_gif(void)
{
	mm_imagen im;

	if (abre("anim.gif", &im, 0, 0))
		return;
	if (im.n == 3 && im.ms[0] == 100 && im.ms[1] == 200 && im.ms[2] == 300 && (im.cuadro[0][0] & 0xFFFFFF) == 0xD32F2F
	    && (im.cuadro[1][5] & 0xFFFFFF) == 0x388E3C && (im.cuadro[2][9] & 0xFFFFFF) == 0x1976D2)
		bien("anim.gif: 3 cuadros de 100, 200 y 300 ms con sus colores");
	else
		mal("anim.gif: %d cuadros (%d, %d...)", im.n, im.n > 0 ? im.ms[0] : -1, im.n > 1 ? im.ms[1] : -1);
	mm_suelta(&im);
}

static void prueba_avif_animada(void)
{
	mm_imagen im;

	if (abre("anim.avif", &im, 0, 0))
		return;
	if (im.n == 4 && im.an == 320 && im.al == 240 && im.ms[0] == 200 && im.formato == MM_AVIF)
		bien("anim.avif: una secuencia de 4 cuadros de 200 ms (libavif con dav1d)");
	else
		mal("anim.avif: %d cuadros de %d ms, %d x %d", im.n, im.n ? im.ms[0] : -1, im.an, im.al);
	mm_suelta(&im);
}

static void prueba_webp(void)
{
	int an, al;
	uint32_t *e = lee_pnm("paisaje.ppm", &an, &al), n;
	uint8_t *s;
	mm_imagen im;
	char err[200];

	if (!e) {
		mal("paisaje.ppm: no está");
		return;
	}
	if (!mm_webp(e, an, al, 101, &s, &n) && !mm_lee(s, n, &im, 0, 0, err, sizeof err)) {
		if (im.formato == MM_WEBP && im.an == an && im.al == al && !memcmp(im.cuadro[0], e, (size_t)an * al * 4))
			bien("WebP sin pérdida: escrito y leído, igual punto por punto (%u octetos)", n);
		else
			mal("WebP sin pérdida: no sale igual");
		mm_suelta(&im);
		free(s);
	} else
		mal("WebP sin pérdida: no se escribe o no se lee");
	if (!mm_webp(e, an, al, 80, &s, &n) && !mm_lee(s, n, &im, 0, 0, err, sizeof err)) {
		double q = psnr(e, im.cuadro[0], an * al);

		if (q > 32)
			bien("WebP con pérdida (calidad 80): %u octetos, PSNR %.1f dB", n, q);
		else
			mal("WebP con pérdida: PSNR %.1f", q);
		mm_suelta(&im);
		/* la miniatura de un WebP: descodificado ya pequeño */
		if (!mm_lee(s, n, &im, 1, 100, err, sizeof err)) {
			if (im.an == 100 && im.al == 75)
				bien("miniatura de un WebP: descodificado ya a 100 x 75");
			else
				mal("miniatura de un WebP: %d x %d", im.an, im.al);
			mm_suelta(&im);
		}
		free(s);
	} else
		mal("WebP con pérdida: no se escribe o no se lee");
	/* JPEG escrito */
	if (!mm_jpeg(e, an, al, 95, &s, &n) && !mm_lee(s, n, &im, 0, 0, err, sizeof err)) {
		double q = psnr(e, im.cuadro[0], an * al);

		if (q > 36)
			bien("JPEG escrito (calidad 95, sin submuestrear el color): %u octetos, PSNR %.1f dB", n, q);
		else
			mal("JPEG escrito: PSNR %.1f", q);
		mm_suelta(&im);
		free(s);
	} else
		mal("JPEG: no se escribe o no se lee");
	free(e);
}

static int haz_webp_animada(const char *sal, int con_prueba)
{
	WebPAnimEncoderOptions o;
	WebPAnimEncoder *en;
	WebPConfig c;
	WebPData d;
	static const uint32_t col[3] = { 0xFFD32F2F, 0xFF388E3C, 0xFF1976D2 };
	uint32_t *px = malloc(200 * 150 * 4);
	int k, i, r = -1;

	WebPAnimEncoderOptionsInit(&o);
	WebPConfigInit(&c);
	c.lossless = 1;
	en = WebPAnimEncoderNew(200, 150, &o);
	for (k = 0; k < 3; k++) {
		WebPPicture p;

		for (i = 0; i < 200 * 150; i++)
			px[i] = (i % 200 > 20 + 60 * k && i % 200 < 60 + 60 * k) ? 0xFFFFFFFF : col[k];
		WebPPictureInit(&p);
		p.width = 200;
		p.height = 150;
		p.use_argb = 1;
		WebPPictureImportBGRA(&p, (const uint8_t *)px, 200 * 4);
		WebPAnimEncoderAdd(en, &p, k * 100, &c);
		WebPPictureFree(&p);
	}
	WebPAnimEncoderAdd(en, NULL, 300, NULL);
	WebPDataInit(&d);
	if (WebPAnimEncoderAssemble(en, &d)) {
		if (sal) {
			FILE *f = fopen(sal, "wb");

			if (f) {
				fwrite(d.bytes, 1, d.size, f);
				fclose(f);
				r = 0;
			}
		}
		if (con_prueba) {
			mm_imagen im;
			char err[200];

			if (!mm_lee(d.bytes, (uint32_t)d.size, &im, 0, 0, err, sizeof err)) {
				if (im.n == 3 && im.ms[0] == 100 && im.ms[2] == 100 && im.cuadro[1][0] == col[1] && im.cuadro[2][150] == 0xFFFFFFFF)
					bien("WebP animado: 3 cuadros de 100 ms, con lo de cada uno");
				else
					mal("WebP animado: %d cuadros (%d ms), %08X", im.n, im.ms[0], im.cuadro[1][0]);
				mm_suelta(&im);
			} else
				mal("WebP animado: %s", err);
		}
	}
	WebPDataClear(&d);
	WebPAnimEncoderDelete(en);
	free(px);
	return r;
}

static void prueba_orientacion(void)
{
	/* 3 x 2: 0 1 2 / 3 4 5 */
	static const uint32_t a[6] = { 0, 1, 2, 3, 4, 5 };
	static const uint32_t esp[9][6] = {
		{ 0 }, { 0, 1, 2, 3, 4, 5 }, { 2, 1, 0, 5, 4, 3 }, { 5, 4, 3, 2, 1, 0 }, { 3, 4, 5, 0, 1, 2 },
		{ 0, 3, 1, 4, 2, 5 }, { 3, 0, 4, 1, 5, 2 }, { 5, 2, 4, 1, 3, 0 }, { 2, 5, 1, 4, 0, 3 } };
	int o, buenas = 0, an, al;

	for (o = 1; o <= 8; o++) {
		uint32_t *r = mm_orienta(a, 3, 2, o, &an, &al);

		if (r && !memcmp(r, esp[o], sizeof a) && (o >= 5 ? an == 2 && al == 3 : an == 3 && al == 2))
			buenas++;
		else
			mal("mm_orienta %d: %u %u %u %u %u %u", o, r ? r[0] : 9, r ? r[1] : 9, r ? r[2] : 9, r ? r[3] : 9, r ? r[4] : 9, r ? r[5] : 9);
		free(r);
	}
	if (buenas == 8)
		bien("las 8 orientaciones de EXIF");
	if (heif_orientacion(1, -1, 0) == 8 && heif_orientacion(2, -1, 0) == 3 && heif_orientacion(3, -1, 0) == 6 && heif_orientacion(0, 0, 0) == 4
	    && heif_orientacion(0, 1, 0) == 2 && heif_orientacion(1, 1, 0) == 7 && heif_orientacion(1, 1, 1) == 5)
		bien("irot e imir de HEIF a la orientación de EXIF (90 al revés de las agujas = 8; voltear = 4 y 2; girar y voltear = 7; voltear y girar = 5)");
	else
		mal("irot e imir: %d %d %d %d %d %d %d", heif_orientacion(1, -1, 0), heif_orientacion(2, -1, 0), heif_orientacion(3, -1, 0), heif_orientacion(0, 0, 0),
		    heif_orientacion(0, 1, 0), heif_orientacion(1, 1, 0), heif_orientacion(1, 1, 1));
}

/* el fuzz: cortados y con octetos cambiados, que no se rompa nada (ASan lo dice) */
static void prueba_fuzz(void)
{
	static const char *const f[] = { "foto.jpg", "alfa.png", "anim.gif", "foto.avif", "anim.avif", "rejilla.heic", "sola.heic" };
	unsigned k, i, semilla = 12345, leidas = 0, total = 0;

	for (k = 0; k < sizeof f / sizeof f[0]; k++) {
		uint32_t n;
		uint8_t *d = lee(f[k], &n), *c;

		if (!d)
			continue;
		c = malloc(n);
		for (i = 0; i < 60; i++) {
			mm_imagen im;
			char err[200];
			uint32_t m = n, j;

			memcpy(c, d, n);
			if (i < 12)
				m = n * (i + 1) / 13;
			else
				for (j = 0; j < 1 + i % 8; j++) {
					semilla = semilla * 1103515245 + 12345;
					c[(semilla >> 8) % n] ^= (uint8_t)(1 + (semilla >> 20) % 255);
				}
			total++;
			if (!mm_lee(c, m, &im, 0, 0, err, sizeof err)) {
				leidas++;
				mm_suelta(&im);
			}
		}
		free(c);
		free(d);
	}
	bien("fuzz: %u archivos cortados o cambiados, sin romperse nada (%u aún se leen)", total, leidas);
}

int main(int argc, char **argv)
{
	if (argc >= 5 && !strcmp(argv[1], "--webp")) {
		mm_imagen im;
		uint32_t n;
		uint8_t *s;
		FILE *f = fopen(argv[2], "rb");
		uint8_t *d;
		long l;
		char err[200];

		if (!f)
			return 1;
		fseek(f, 0, SEEK_END);
		l = ftell(f);
		fseek(f, 0, SEEK_SET);
		d = malloc((size_t)l);
		if (fread(d, 1, (size_t)l, f) != (size_t)l)
			return 1;
		fclose(f);
		if (mm_lee(d, (uint32_t)l, &im, 1, 0, err, sizeof err) || mm_webp(im.cuadro[0], im.an, im.al, atoi(argv[4]), &s, &n))
			return 1;
		f = fopen(argv[3], "wb");
		fwrite(s, 1, n, f);
		fclose(f);
		free(s);
		free(d);
		mm_suelta(&im);
		return 0;
	}
	if (argc >= 3 && !strcmp(argv[1], "--webp-animada"))
		return haz_webp_animada(argv[2], 0) ? 1 : 0;
	if (argc < 2) {
		fprintf(stderr, "uso: imagenes CARPETA | --webp ENTRADA SALIDA CALIDAD | --webp-animada SALIDA\n");
		return 2;
	}
	C = argv[1];
	printf("== imagenes.c, heif.c y exif.c (con las fotos de %s)\n", C);
	compara("foto.jpg", "esperadas/foto.ppm", 40);
	prueba_exif();
	prueba_miniatura();
	prueba_png_alfa();
	prueba_gif();
	compara("foto.avif", "esperadas/foto_avif.ppm", 38);
	prueba_avif_animada();
	compara("rejilla.heic", "esperadas/rejilla.ppm", 28);
	compara("sola.heic", "esperadas/sola.ppm", 28);
	prueba_webp();
	haz_webp_animada(NULL, 1);
	prueba_orientacion();
	prueba_fuzz();
	printf("== imágenes: %d bien, %d mal\n", nbien, nmal);
	return nmal ? 1 : 0;
}
