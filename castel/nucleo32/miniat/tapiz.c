/* tapiz.c - (FONDOS) MINIAT /TAPIZ RUTA: una imagen de fondo del escritorio
 * de Hispa-Pentium, sin ventana (la usan el Panel de control, con «Fondos de
 * Hispa-DOS», y el escritorio, cuando cambia la resolución):
 *
 *   - lee la imagen (BMP, PNG, JPG, GIF, TGA, PSD, PNM: stb_image, la de
 *     miniat.c), con topes: el archivo, como mucho MAX_ARCHIVO_TAPIZ; cada
 *     lado, como mucho 8192 (STBI_MAX_DIMENSIONS); los puntos, como mucho
 *     MAX_PUNTOS_TAPIZ; y la memoria, la que hay libre menos RESERVA (antes
 *     de descodificar se mira lo que va a hacer falta, y stb_image no puede
 *     pasar de ahí: un malloc que no cabe da NULL, no cuelga el sistema);
 *   - la deja a la medida de la pantalla LLENÁNDOLA (lo que sobra, cortado
 *     por igual a los dos lados: como «Usar como fondo de escritorio» del
 *     Mirador), con la media de los puntos al achicar y el bilineal al
 *     agrandar;
 *   - se la da al núcleo (la llamada 172, a = 1: la guarda en FONDO.HPM y el
 *     escritorio la pinta) y le dice de dónde ha salido (a = 2: FONDO.ORI),
 *     para hacerla otra vez a la medida si cambia la resolución.
 *
 * Si la ruta es la de uno de los «Fondos de Hispa-DOS» (el paquete
 * «fondos»: X:\HISPA\FONDOS\<proporción>\NOMBRE.JPG, con las carpetas 169,
 * 1610, 43 y 54), se usa el de la proporción más parecida a la de la
 * pantalla (así casi no se corta nada).
 *
 * Lo que pasa se dice en la pantalla (la consola) y por el puerto serie
 * («miniat: ...»). El código de salida: 0 puesta; 1 la imagen no se puede
 * leer; 2 el núcleo no la deja poner; 3 no hay escritorio; 4 no hay memoria
 * bastante; 5 mal escrita la orden.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "miniat.h"

typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned long long u64;

#define ES_ERROR(r) ((u32)(r) >= 0xFFFFFFF0u)
#define MAX_ARCHIVO_TAPIZ (16u * 1024 * 1024)
#define MAX_PUNTOS_TAPIZ (16u * 1024 * 1024)	/* una foto de 16 MP (con 64 MB de memoria, o más) */
#define MAX_LADO 8192				/* el STBI_MAX_DIMENSIONS de miniat.c */
#define MAX_PANTALLA 4096			/* lo que admite la llamada 172 */
#define MIN_PANTALLA 64
#define RESERVA (4u * 1024 * 1024)		/* lo que se deja libre para los demás */
#define MAX_RUTA 260

/* los errores del núcleo (fat.cas, usuario.cas) */
#define DENEGADO 0xFFFFFFF0u
#define PROTEGIDO 0xFFFFFFF5u
#define DISCO_LLENO 0xFFFFFFF8u
#define NO_VALE 0xFFFFFFF9u

#define DATO_MARCOS_LIBRES 0
#define DATO_ANCHO_PANTALLA 11
#define DATO_ALTO_PANTALLA 12

/* ------------------------------------------------------------ decir */
static void di(const char *t)
{
	char s[300];
	u32 n = strlen(t);

	mt_escribe(t, n);
	/* y por el puerto serie, con «miniat: » delante (sin el «\n» de más) */
	memcpy(s, "miniat: ", 8);
	if (n > sizeof(s) - 10)
		n = sizeof(s) - 10;
	memcpy(s + 8, t, n);
	mt_serie(s, 8 + n);
}

/* un número, en texto (sin printf: este programa no lo lleva) */
static char *num(char *d, u32 v)
{
	char t[12];
	int n = 0;

	do {
		t[n++] = (char)('0' + v % 10);
		v /= 10;
	} while (v);
	while (n)
		*d++ = t[--n];
	*d = 0;
	return d;
}

static char *pon(char *d, const char *t)
{
	while (*t)
		*d++ = *t++;
	*d = 0;
	return d;
}

static u32 mayus(u32 c)
{
	return c >= 'a' && c <= 'z' ? c - 32 : c;
}

static int iguales(const char *a, u32 n, const char *b)
{
	u32 i;

	for (i = 0; i < n; i++)
		if (!b[i] || mayus((u8)a[i]) != mayus((u8)b[i]))
			return 0;
	return b[n] == 0;
}

static int existe(const char *ruta)
{
	u32 m = mt_abrir(ruta);

	if (ES_ERROR(m))
		return 0;
	mt_cerrar(m);
	return 1;
}

/* -------------------------------------------- la proporción más parecida
 * «...\FONDOS\<ASP>\NOMBRE»: ASP es 169, 1610, 43 o 54. Prueba las cuatro,
 * de la más parecida a la pantalla a la que menos, y deja en «ruta» la
 * k-ésima que esté (contando desde 0: si la primera no cabe en la memoria,
 * se prueba la siguiente). Da 2 si es de los fondos y la ha dejado; 1 si la
 * ruta no es de los fondos (tal cual, solo con k = 0; o de los fondos sin
 * ninguna de las cuatro: «no se encuentra»); 0 si no hay una k-ésima. */
static const char *const PROP[4] = { "169", "1610", "43", "54" };
static const u32 PROP_MIL[4] = { 1778, 1600, 1333, 1250 };	/* ancho / alto x 1000 */

static int la_de_la_pantalla(char *ruta, u32 W, u32 H, u32 k)
{
	char otra[MAX_RUTA];
	u32 n = strlen(ruta), b1, b2, b3, i, j, orden[4], r, d[4], hay = 0;

	/* las tres últimas barras: ...\FONDOS\ASP\NOMBRE */
	for (b3 = n; b3 > 0 && ruta[b3 - 1] != '\\'; b3--)
		;
	if (b3 < 2)
		return k == 0;
	for (b2 = b3 - 1; b2 > 0 && ruta[b2 - 1] != '\\'; b2--)
		;
	if (b2 < 2)
		return k == 0;
	for (b1 = b2 - 1; b1 > 0 && ruta[b1 - 1] != '\\'; b1--)
		;
	if (!iguales(ruta + b1, b2 - 1 - b1, "FONDOS"))
		return k == 0;
	for (i = 0; i < 4 && !iguales(ruta + b2, b3 - 1 - b2, PROP[i]); i++)
		;
	if (i == 4)
		return k == 0;
	r = W * 1000 / H;			/* (W, hasta 4096: cabe; sin divisiones de 64 bits, que aquí no hay libgcc) */
	for (i = 0; i < 4; i++) {
		orden[i] = i;
		d[i] = r > PROP_MIL[i] ? r - PROP_MIL[i] : PROP_MIL[i] - r;
	}
	for (i = 1; i < 4; i++)	/* por inserción: son cuatro */
		for (j = i; j > 0 && d[orden[j]] < d[orden[j - 1]]; j--) {
			u32 t = orden[j];

			orden[j] = orden[j - 1];
			orden[j - 1] = t;
		}
	for (i = 0; i < 4; i++) {
		u32 l = strlen(PROP[orden[i]]);

		if (b2 + l + 1 + (n - b3) + 1 > sizeof(otra))
			continue;
		memcpy(otra, ruta, b2);
		memcpy(otra + b2, PROP[orden[i]], l);
		otra[b2 + l] = '\\';
		memcpy(otra + b2 + l + 1, ruta + b3, n - b3 + 1);
		if (existe(otra) && hay++ == k) {
			memcpy(ruta, otra, strlen(otra) + 1);
			return 2;
		}
	}
	return k == 0;
}

/* ------------------------------------------------------------ escalar
 * La parte de la imagen (w x h, RGB) que se ve: la de la forma de la
 * pantalla, en el centro. Achicando, cada punto es la media de los suyos;
 * agrandando, el bilineal. Las tablas, una vez por columna y por fila. */
static u32 tx0[MAX_PANTALLA + 1], ty0[MAX_PANTALLA + 1];	/* achicar: dónde empieza cada uno */
static u32 tfx[MAX_PANTALLA], tfy[MAX_PANTALLA];		/* agrandar: 16.16 */

/* q / d en 16.16, menos medio punto (el centro del primero es el 0,5),
 * sin pasar de 32 bits: q, hasta 8193 x 8192; d, hasta 8192 */
static u32 en_16_16(u32 q, u32 d)
{
	u32 f = ((q / d) << 16) + (((q % d) << 16) / d);

	return f > 32768 ? f - 32768 : 0;
}

static void escala(const u8 *img, u32 w, u32 h, u32 *sal, u32 W, u32 H)
{
	u32 vw, vh, x0, y0, x, y;

	if ((u64)w * H > (u64)h * W) {		/* más ancha que la pantalla: se cortan los lados */
		vh = h;
		vw = h * W / H;			/* (8192 x 4096: cabe en 32 bits) */
	} else {				/* más alta: se cortan arriba y abajo */
		vw = w;
		vh = w * H / W;
	}
	if (vw < 1)
		vw = 1;
	if (vh < 1)
		vh = 1;
	x0 = (w - vw) / 2;
	y0 = (h - vh) / 2;
	if (vw >= W) {
		/* achicar (o igual): la media de cada recuadro (como mucho
		 * 128 x 128 puntos de 255: cabe de sobra en 32 bits) */
		for (x = 0; x <= W; x++)
			tx0[x] = x0 + x * vw / W;
		for (y = 0; y <= H; y++)
			ty0[y] = y0 + y * vh / H;
		for (y = 0; y < H; y++) {
			u32 ya = ty0[y], yb = ty0[y + 1] > ya ? ty0[y + 1] : ya + 1;

			for (x = 0; x < W; x++) {
				u32 xa = tx0[x], xb = tx0[x + 1] > xa ? tx0[x + 1] : xa + 1;
				u32 r = 0, g = 0, b = 0, c = (xb - xa) * (yb - ya), yy, xx;

				for (yy = ya; yy < yb; yy++) {
					const u8 *p = img + ((size_t)yy * w + xa) * 3;

					for (xx = xa; xx < xb; xx++, p += 3) {
						r += p[0];
						g += p[1];
						b += p[2];
					}
				}
				sal[(size_t)y * W + x] = ((r / c) << 16) | ((g / c) << 8) | (b / c);
			}
		}
		return;
	}
	/* agrandar: el centro de cada punto de la pantalla, en la imagen */
	for (x = 0; x < W; x++)
		tfx[x] = en_16_16((2 * x + 1) * vw, 2 * W);
	for (y = 0; y < H; y++)
		tfy[y] = en_16_16((2 * y + 1) * vh, 2 * H);
	for (y = 0; y < H; y++) {
		u32 iy = tfy[y] >> 16, fy = (tfy[y] >> 8) & 255;
		u32 iy1 = iy + 1 < vh ? iy + 1 : vh - 1;
		const u8 *f0 = img + (size_t)(y0 + iy) * w * 3, *f1 = img + (size_t)(y0 + iy1) * w * 3;

		for (x = 0; x < W; x++) {
			u32 ix = tfx[x] >> 16, fx = (tfx[x] >> 8) & 255;
			u32 ix1 = ix + 1 < vw ? ix + 1 : vw - 1, k, v = 0;
			const u8 *a = f0 + (x0 + ix) * 3, *b = f0 + (x0 + ix1) * 3, *c = f1 + (x0 + ix) * 3, *d = f1 + (x0 + ix1) * 3;

			for (k = 0; k < 3; k++) {
				u32 arriba = a[k] * (256 - fx) + b[k] * fx, abajo = c[k] * (256 - fx) + d[k] * fx;

				v = (v << 8) | ((arriba * (256 - fy) + abajo * fy + 32768) >> 16);
			}
			sal[(size_t)y * W + x] = v;
		}
	}
}

/* ------------------------------------------------------------ la orden */
/* (FONDOS, con 32 MB) no cabe: lo que se ha pedido para esta, devuelto, y
 * la proporción siguiente (dice cuál falla por el puerto serie) */
#define SIGUIENTE(por_que, cuanto) do {					\
		u32 l_ = strlen(por_que);					\
		if (l_ >= sizeof(falta))					\
			l_ = sizeof(falta) - 1;					\
		if (!falta[0] || (u64)(cuanto) < falta_cuanto) {		\
			memcpy(falta, por_que, l_);				\
			falta[l_] = 0;						\
			falta_cuanto = (cuanto);				\
		}								\
		mt_vuelve(marca);						\
		mt_serie("miniat: no cabe en la memoria; pruebo con otra proporci\xA2n\n", 58); \
		k++;								\
		goto otra;							\
	} while (0)

static int uso(void)
{
	di("Uso: MINIAT /TAPIZ RUTA\n"
	   "  Pone esa imagen (JPG, PNG, BMP, GIF...) de fondo del escritorio, llen\xA0ndolo.\n");
	return 5;
}

int tapiz(const char *args)
{
	static char ruta[MAX_RUTA], t[300];
	u32 W, H, m, largo, i, n, libres, fin;
	u64 hace_falta;
	u8 *datos, *img;
	u32 *sal;
	int w, h, comp, w0, h0, fondos;
	u32 k = 0, marca;
	static char falta[200];		/* (si no cabe ninguna de las proporciones: lo de la que menos pide) */
	u64 falta_cuanto = 0;
	char *q;

	while (*args == ' ')
		args++;
	n = strlen(args);
	while (n && args[n - 1] == ' ')
		n--;
	if (!n)
		return uso();
	if (n >= sizeof(ruta)) {
		di("La ruta es demasiado larga.\n");
		return 5;
	}
	memcpy(ruta, args, n);
	ruta[n] = 0;
	for (i = 0; i < n; i++)
		if ((u8)ruta[i] < 32) {
			di("La ruta lleva caracteres que no valen.\n");
			return 5;
		}
	/* la pantalla del escritorio */
	W = mt_dato(DATO_ANCHO_PANTALLA);
	H = mt_dato(DATO_ALTO_PANTALLA);
	if (ES_ERROR(W) || ES_ERROR(H) || W == 0 || H == 0) {
		di("No hay escritorio en marcha: el fondo se pone con el escritorio.\n");
		return 3;
	}
	if (W < MIN_PANTALLA || H < MIN_PANTALLA || W > MAX_PANTALLA || H > MAX_PANTALLA) {
		di("La pantalla tiene una medida que no se admite para el fondo.\n");
		return 3;
	}
	/* de los Fondos de Hispa-DOS, el de la forma de la pantalla; y si no
	 * cabe en la memoria, la memoria otra vez como estaba y la proporción
	 * siguiente (las hay más pequeñas: 1280 x 1024 en vez de 1600 x 1200) */
	falta[0] = 0;
otra:
	marca = mt_fin_memoria();
	{
		static char elegida[MAX_RUTA];

		memcpy(elegida, ruta, strlen(ruta) + 1);	/* («n» ya es otra cosa la segunda vez) */
		fondos = la_de_la_pantalla(elegida, W, H, k);
		if (!fondos) {		/* ninguna más: la última tampoco cabía */
			di(falta);
			return 4;
		}
		/* el archivo, entero a la memoria */
		m = mt_abrir(elegida);
		if (ES_ERROR(m)) {
			q = pon(t, "No se encuentra la imagen ");
			q = pon(q, elegida);
			pon(q, ".\n");
			di(t);
			return 1;
		}
		largo = mt_largo(m);
		if (ES_ERROR(largo) || largo == 0 || largo > MAX_ARCHIVO_TAPIZ) {
			mt_cerrar(m);
			di(ES_ERROR(largo) || largo == 0 ? "La imagen est\xA0 vac\xA1" "a o no se puede leer.\n"
			   : "La imagen es demasiado grande (el archivo, como mucho 16 MB).\n");
			return 1;
		}
		libres = mt_dato(DATO_MARCOS_LIBRES);
		libres = ES_ERROR(libres) ? 0 : (libres > 0xFFFFF ? 0xFFFFFFFFu : libres << 12);
		if ((u64)largo + RESERVA > libres || (datos = malloc(largo)) == NULL) {
			mt_cerrar(m);
			if (fondos == 2)
				SIGUIENTE("No hay memoria bastante para leer la imagen.\n", ~0ull);
			di("No hay memoria bastante para leer la imagen.\n");
			return 4;
		}
		for (i = 0; i < largo; i += n) {
			n = mt_leer(m, datos + i, largo - i);
			if (ES_ERROR(n) || n == 0)
				break;
		}
		mt_cerrar(m);
		if (i < largo) {
			di("No se ha podido leer la imagen entera.\n");
			return 1;
		}
		q = elegida + strlen(elegida);
		while (q > elegida && q[-1] != '\\' && q[-1] != ':')
			q--;
		memcpy(t, q, strlen(q) + 1);	/* el nombre, para decirlo */
	}
	/* lo que mide, sin descodificarla (un BMP de arriba abajo dice su alto
	 * en negativo) */
	if (!mt_info(datos, largo, &w, &h, &comp) || w <= 0 || h == 0 || h < -MAX_LADO) {
		di("No es una imagen que se sepa leer (JPG, PNG, BMP, GIF, TGA, PSD o PNM).\n");
		return 1;
	}
	if (h < 0)
		h = -h;
	w0 = w;
	h0 = h;
	if (w > MAX_LADO || h > MAX_LADO || (u64)w * (u64)h > MAX_PUNTOS_TAPIZ) {
		char e[160];

		q = pon(e, "La imagen es demasiado grande (");
		q = num(q, (u32)w);
		q = pon(q, " x ");
		q = num(q, (u32)h);
		pon(q, "; como mucho 8192 de lado y 16 millones de puntos).\n");
		di(e);
		return 1;
	}
	/* la memoria: la imagen (3 octetos por punto, más lo de stb_image) y la
	 * pantalla (4), con RESERVA libre para los demás; y stb_image, con su tope */
	libres = mt_dato(DATO_MARCOS_LIBRES);
	libres = ES_ERROR(libres) ? 0 : (libres > 0xFFFFF ? 0xFFFFFFFFu : libres << 12);
	/* (revisión) y lo que usa stb_image mientras: con un JPEG 4:2:0, unos
	 * 1,5 por punto; se cuentan 2 (lo que pase de eso lo para su tope) */
	hace_falta = (u64)w * (u64)h * 5 + (u64)W * H * 4;
	if (hace_falta + RESERVA > libres) {
		char e[200];

		q = pon(e, "No hay memoria bastante para esta imagen (");
		q = num(q, (u32)w);
		q = pon(q, " x ");
		q = num(q, (u32)h);
		q = pon(q, "): hacen falta unos ");
		q = num(q, (u32)((hace_falta + RESERVA + 1048575) >> 20));
		q = pon(q, " MB y hay ");
		q = num(q, libres >> 20);
		pon(q, " MB libres.\n");
		if (fondos == 2)
			SIGUIENTE(e, hace_falta + RESERVA);
		di(e);
		return 4;
	}
	fin = mt_fin_memoria();
	{
		u64 tope = (u64)fin + (u64)w * (u64)h * 20 + 3 * (u64)largo + 8u * 1024 * 1024;
		u64 cabe = (u64)fin + libres - RESERVA - (u64)W * H * 4;

		if (tope > cabe)
			tope = cabe;
		mt_tope(tope < 0xFFFFF000u ? (u32)tope : 0xFFFFF000u);
	}
	img = mt_descodifica(datos, largo, &w, &h, &comp, 3);
	mt_tope(0);
	if (!img || w <= 0 || h <= 0) {
		if (mt_sin_memoria() && fondos == 2)
			SIGUIENTE("No hay memoria bastante para descodificar la imagen.\n", ~0ull);
		di(mt_sin_memoria() ? "No hay memoria bastante para descodificar la imagen.\n"
		   : "La imagen est\xA0 estropeada o es de una variante que no se sabe leer.\n");
		return mt_sin_memoria() ? 4 : 1;
	}
	/* (revisión) lo descodificado tiene que medir lo que dijo la cabecera:
	 * los topes y la memoria se han mirado con eso */
	if (w != w0 || h != h0) {
		di("La imagen est\xA0 estropeada: no mide lo que dice su cabecera.\n");
		return 1;
	}
	sal = malloc((size_t)W * H * 4);
	if (!sal) {
		if (fondos == 2)
			SIGUIENTE("No hay memoria bastante para hacer el fondo.\n", ~0ull);
		di("No hay memoria bastante para hacer el fondo.\n");
		return 4;
	}
	escala(img, (u32)w, (u32)h, sal, W, H);
	i = mt_pon_tapiz(W, H, sal);
	if (ES_ERROR(i)) {
		switch (i) {
		case DENEGADO:
			di("El fondo no se puede cambiar desde aqu\xA1 (la visita, o una sesi\xA2n que no es la del escritorio).\n");
			break;
		case PROTEGIDO:
			di("No se puede escribir en el disco del sistema (\xA8" "est\xA0 protegido?).\n");
			break;
		case DISCO_LLENO:
			di("No cabe el fondo en el disco del sistema.\n");
			break;
		default:
			di("El n\xA3" "cleo no ha dejado poner el fondo (\xA8hay escritorio?).\n");
		}
		return 2;
	}
	/* de dónde ha salido (la pedida: con otra resolución se elige otra vez) */
	i = mt_origen_tapiz(ruta);
	{
		char e[MAX_RUTA + 160];	/* (revisión) el nombre puede ser casi tan largo como la ruta */

		q = pon(e, "Puesto de fondo: ");
		q = pon(q, t);
		q = pon(q, " (");
		q = num(q, (u32)w);
		q = pon(q, " x ");
		q = num(q, (u32)h);
		q = pon(q, ", a ");
		q = num(q, W);
		q = pon(q, " x ");
		q = num(q, H);
		pon(q, ES_ERROR(i) ? ").\n(No se ha podido apuntar de d\xA2nde ha salido: si cambia la medida de la pantalla, no se rehar\xA0.)\n" : ").\n");
		di(e);
	}
	return 0;
}
