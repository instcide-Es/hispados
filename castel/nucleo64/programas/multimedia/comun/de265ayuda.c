/* de265ayuda.c - DE265, el ayudante de las fotos HEIC de Hispa-64: un
 * programa aparte que descodifica HEVC con libde265 (LGPL-3.0 o posterior),
 * enlazada como biblioteca compartida (libde265.so.0, sustituible: lo que
 * pide la LGPL). El Mirador, Pintura y el Reproductor (heif.c) no llevan
 * libde265 dentro: le hablan a este programa por un socket (socketpair, el
 * descriptor 3), así siguen siendo GPL-2.0 o posterior.
 *
 * Cada petición: «H265», n (u32) y n octetos: los NAL, cada uno con su largo
 * (u32) delante. Cada respuesta: «R265», el estado (0 bien), lo que mide
 * (an, al), el croma (0 mono, 1 4:2:0, 2 4:2:2, 3 4:4:4), los bits de Y y
 * de C, el rango completo, la matriz (H.273), lo que mide el croma (can,
 * cal) y los planos Y, Cb y Cr seguidos (de 1 octeto por muestra, o 2 si
 * son más de 8 bits), sin huecos. Todo en el orden de la máquina. Al cerrar
 * el socket, se acaba.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include "libde265/de265.h"

#define FD 3
#define MAX_PETICION (256u * 1024 * 1024)
#define MAX_LADO 16384

static int lee_todo(void *d, size_t n)
{
	uint8_t *p = d;

	while (n) {
		ssize_t r = read(FD, p, n);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= (size_t)r;
	}
	return 0;
}

static int escribe_todo(const void *d, size_t n)
{
	const uint8_t *p = d;

	while (n) {
		ssize_t r = write(FD, p, n);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= (size_t)r;
	}
	return 0;
}

/* un plano entero, sin el paso de libde265 */
static int manda_plano(const de265_image *img, int c, int an, int al, int bytes)
{
	int paso, y;
	const uint8_t *p = de265_get_image_plane(img, c, &paso);

	for (y = 0; y < al; y++)
		if (escribe_todo(p + (size_t)y * paso, (size_t)an * bytes))
			return -1;
	return 0;
}

int main(void)
{
	for (;;) {
		char m[4];
		uint32_t n, i;
		uint8_t *d;
		int32_t r[11] = { 0 };
		de265_decoder_context *ctx;
		const de265_image *img;
		int mas = 1;

		if (lee_todo(m, 4) || memcmp(m, "H265", 4) || lee_todo(&n, 4) || n > MAX_PETICION)
			return 0;
		if (!(d = malloc(n ? n : 1)) || lee_todo(d, n))
			return 1;
		ctx = de265_new_decoder();
		if (!ctx)
			return 1;
		de265_set_parameter_bool(ctx, DE265_DECODER_PARAM_SUPPRESS_FAULTY_PICTURES, 0);
		for (i = 0; i + 4 <= n;) {
			uint32_t l;

			memcpy(&l, d + i, 4);
			i += 4;
			if (l > n - i)
				break;
			de265_push_NAL(ctx, d + i, (int)l, 0, NULL);
			i += l;
		}
		free(d);
		de265_flush_data(ctx);
		while (mas) {
			de265_error e = de265_decode(ctx, &mas);

			if (e != DE265_OK && e != DE265_ERROR_WAITING_FOR_INPUT_DATA)
				break;
			if (de265_peek_next_picture(ctx))
				break;
		}
		img = de265_get_next_picture(ctx);
		r[0] = 1;
		if (img) {
			int an = de265_get_image_width(img, 0), al = de265_get_image_height(img, 0);
			int cf = (int)de265_get_chroma_format(img), by = de265_get_bits_per_pixel(img, 0);
			int bc = cf ? de265_get_bits_per_pixel(img, 1) : by;
			int can = cf ? de265_get_image_width(img, 1) : 0, cal = cf ? de265_get_image_height(img, 1) : 0;

			if (an > 0 && al > 0 && an <= MAX_LADO && al <= MAX_LADO && by >= 8 && by <= 16 && bc >= 8 && bc <= 16
			    && can >= 0 && cal >= 0 && can <= an && cal <= al) {
				r[0] = 0;
				r[1] = an;
				r[2] = al;
				r[3] = cf;
				r[4] = by;
				r[5] = bc;
				r[6] = de265_get_image_full_range_flag(img);
				r[7] = de265_get_image_matrix_coefficients(img);
				r[8] = can;
				r[9] = cal;
			}
		}
		if (escribe_todo("R265", 4) || escribe_todo(r, sizeof r))
			return 1;
		if (!r[0]) {
			int b = r[4] > 8 ? 2 : 1, bc = r[5] > 8 ? 2 : 1;

			if (manda_plano(img, 0, r[1], r[2], b) || (r[3] && (manda_plano(img, 1, r[8], r[9], bc) || manda_plano(img, 2, r[8], r[9], bc))))
				return 1;
		}
		if (img)
			de265_release_next_picture(ctx);
		de265_free_decoder(ctx);
	}
}
