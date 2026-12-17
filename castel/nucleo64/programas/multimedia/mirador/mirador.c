/* mirador.c - MIRADOR, el visor de fotos de Hispa-64 (docs/64/HISPA-64.md,
 * «La multimedia de Hispa-64»): el Mirador de Hispa-Pentium, mejorado y con
 * el aspecto de la Oficina 64 (el tema claro u oscuro de oficina/comun/tema.h,
 * la «barra sencilla»: los botones de siempre y un menú ☰):
 *
 *   MIRADOR [--oscuro|--claro] [--galeria] [--datos] [--sin-animacion] [FOTO | CARPETA]
 *
 *   - la carpeta como galería (G): las miniaturas en cuadrícula (se hacen en
 *     otro hilo, sin parar la ventana; las de lo que se ve, primero), las
 *     carpetas de dentro y «Subir»; Intro o dos clics abren;
 *   - la foto: ajustada a la ventana (sin agrandar las pequeñas) o al
 *     100 %; el zoom suave (la rueda acerca y aleja donde está la flecha,
 *     + y -, con una pequeña animación), arrastrar mueve; al alejar se lee de
 *     la imagen a la mitad, a la cuarta parte... (la media de los puntos) y
 *     con el bilineal; al acercar, bilineal hasta el 400 % y luego los puntos
 *     tal cual (para mirar de cerca);
 *   - girar (R, Mayús+R) y la orientación de la foto, sola (EXIF; irot e
 *     imir en HEIC y AVIF); las animaciones (GIF, WebP y AVIF) se mueven;
 *   - abajo, la tira de las miniaturas de la carpeta (un clic abre);
 *   - el pase de diapositivas (F5: cada 4 s, con fundido; Espacio para y
 *     sigue) y la pantalla completa (F11, Intro o dos clics; Esc vuelve);
 *   - los datos de la foto (I): la cámara, la exposición, la fecha, el GPS
 *     (de EXIF), lo que mide, el formato y lo que ocupa;
 *   - JPEG, PNG, GIF, BMP, TGA, PSD, PNM, WebP, AVIF y HEIC (multimedia/comun/imagenes.c).
 *
 * Nada se distingue solo por el color: lo elegido va con un borde grueso y
 * su nombre en negrita; los botones encendidos, con una raya debajo. Lo que
 * pasa, por so_dice («mirador: ...»): lo miran las pruebas.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#include "so.h"
#include "ui.h"
#include "tema.h"
#include "hoy.h"
#include "lienzo.h"
#include "imagenes.h"
#include "exif.h"
#include "../../comun64/acerca64.h"	/* [h64-acerca-de] */

const char ofi_programa[] = "MIRADOR";

#define MINI 176			/* el lado mayor de las miniaturas */
#define DIAPO_MS 4000
#define FUNDIDO_MS 450
#define MAX_ARCHIVO (256u * 1024 * 1024)

static void dice(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void dice(const char *f, ...)
{
	char t[600];
	va_list a;

	va_start(a, f);
	vsnprintf(t, sizeof t, f, a);
	va_end(a);
	strncat(t, "\n", sizeof t - strlen(t) - 1);
	so_dice(t);
}

static u32 ms_ahora(void)
{
	return (u32)((u64)so_tics() * 1000 / so_hz());
}

/* ------------------------------------------------------------ la carpeta */
typedef struct {
	char nombre[260];
	u64 tamano;
	int carpeta;
	u32 *mini;		/* (del hilo) la miniatura, 0xAARRGGBB */
	int man, mal;
	int estado;		/* 0 por hacer, 1 hecha, 2 no se puede */
	int rot;		/* lo girado a mano (en cuartos de vuelta, a la derecha) */
} entrada;

static char carpeta[600];
static entrada *ent;
static int n_ent, n_fotos, n_carpetas;
static pthread_mutex_t cerrojo = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t hay_trabajo = PTHREAD_COND_INITIALIZER;
static volatile int generacion, nuevas, vis0, vis1, actual = -1, hilo_vivo, por_hacer;
static u32 t_minis0;

static int natural(const char *a, const char *b)
{
	while (*a && *b) {
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
			unsigned long x = strtoul(a, (char **)&a, 10), y = strtoul(b, (char **)&b, 10);

			if (x != y)
				return x < y ? -1 : 1;
			continue;
		}
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
			return tolower((unsigned char)*a) - tolower((unsigned char)*b);
		a++;
		b++;
	}
	return (unsigned char)*a - (unsigned char)*b;
}

static int compara_ent(const void *x, const void *y)
{
	const entrada *a = x, *b = y;

	if (a->carpeta != b->carpeta)
		return b->carpeta - a->carpeta;		/* las carpetas, antes */
	return natural(a->nombre, b->nombre);
}

static void ruta_de(int i, char *d, size_t cabe)
{
	snprintf(d, cabe, "%s%s%s", carpeta, carpeta[0] && carpeta[strlen(carpeta) - 1] == '/' ? "" : "/", ent[i].nombre);
}

/* lee la carpeta (las fotos y las carpetas de dentro); 0 si va bien */
static int lee_carpeta(const char *c)
{
	DIR *d = opendir(c);
	struct dirent *e;
	entrada *n = NULL;
	int k = 0, cabe = 0, i;

	if (!d)
		return -1;
	while ((e = readdir(d))) {
		char r[900];
		struct stat st;

		if (e->d_name[0] == '.')
			continue;
		snprintf(r, sizeof r, "%s/%s", c, e->d_name);
		if (stat(r, &st))
			continue;
		if (!S_ISDIR(st.st_mode) && !mm_extension(e->d_name))
			continue;
		if (k == cabe) {
			entrada *q = realloc(n, (size_t)(cabe = cabe ? cabe * 2 : 64) * sizeof *n);

			if (!q)
				break;
			n = q;
		}
		memset(&n[k], 0, sizeof n[k]);
		snprintf(n[k].nombre, sizeof n[k].nombre, "%s", e->d_name);
		n[k].carpeta = S_ISDIR(st.st_mode);
		n[k].tamano = (u64)st.st_size;
		k++;
	}
	closedir(d);
	if (k > 1)
		qsort(n, (size_t)k, sizeof *n, compara_ent);
	pthread_mutex_lock(&cerrojo);
	for (i = 0; i < n_ent; i++)
		free(ent[i].mini);
	free(ent);
	ent = n;
	n_ent = k;
	n_fotos = n_carpetas = 0;
	for (i = 0; i < k; i++) {
		if (n[i].carpeta) {
			n[i].estado = 1;
			n_carpetas++;
		} else
			n_fotos++;
	}
	snprintf(carpeta, sizeof carpeta, "%s", c);
	generacion++;
	actual = -1;
	por_hacer = n_fotos;
	t_minis0 = ms_ahora();
	pthread_cond_signal(&hay_trabajo);
	pthread_mutex_unlock(&cerrojo);
	dice("mirador: carpeta %s: %d %s, %d carpeta%s", c, n_fotos, n_fotos == 1 ? "imagen" : "imágenes", n_carpetas, n_carpetas == 1 ? "" : "s");
	return 0;
}

static u8 *lee_todo(const char *r, u32 *n)
{
	FILE *f = fopen(r, "rb");
	long l;
	u8 *d;

	if (!f)
		return NULL;
	if (fseek(f, 0, SEEK_END) || (l = ftell(f)) < 0 || (u64)l > MAX_ARCHIVO || fseek(f, 0, SEEK_SET) || !(d = malloc((size_t)l + 1))) {
		fclose(f);
		return NULL;
	}
	if (fread(d, 1, (size_t)l, f) != (size_t)l) {
		free(d);
		fclose(f);
		return NULL;
	}
	fclose(f);
	*n = (u32)l;
	return d;
}

/* el hilo de las miniaturas: primero las que se ven (vis0..vis1), luego las de al lado de la actual */
static void *hilo_minis(void *a)
{
	(void)a;
	for (;;) {
		int i, elegida = -1, gen, mejor = 1 << 30;
		char r[900];
		u8 *d;
		u32 n = 0;
		mm_imagen im;
		u32 *mini = NULL;
		int man = 0, mal = 0, ok = 0;

		pthread_mutex_lock(&cerrojo);
		for (;;) {
			for (i = 0; i < n_ent; i++) {
				int p;

				if (ent[i].estado)
					continue;
				if (i >= vis0 && i < vis1)
					p = i - vis0;
				else
					p = 100000 + (actual >= 0 ? abs(i - actual) : i);
				if (p < mejor) {
					mejor = p;
					elegida = i;
				}
			}
			if (elegida >= 0)
				break;
			pthread_cond_wait(&hay_trabajo, &cerrojo);
			mejor = 1 << 30;
		}
		gen = generacion;
		ruta_de(elegida, r, sizeof r);
		ent[elegida].estado = 3;	/* (en marcha) */
		pthread_mutex_unlock(&cerrojo);
		if ((d = lee_todo(r, &n))) {
			char err[200];

			if (!mm_lee(d, n, &im, 1, MINI, err, sizeof err)) {
				u32 *o = im.cuadro[0];
				int an = im.an, al = im.al;

				if (im.orientacion != 1 && (o = mm_orienta(im.cuadro[0], im.an, im.al, im.orientacion, &an, &al)) == NULL)
					o = im.cuadro[0], an = im.an, al = im.al;
				if (an >= al) {
					man = an < MINI ? an : MINI;
					mal = (int)((long long)al * man / an);
				} else {
					mal = al < MINI ? al : MINI;
					man = (int)((long long)an * mal / al);
				}
				if (man < 1)
					man = 1;
				if (mal < 1)
					mal = 1;
				mini = mm_reduce(o, an, al, man, mal);
				if (o != im.cuadro[0])
					free(o);
				ok = mini != NULL;
				mm_suelta(&im);
			}
			free(d);
		}
		pthread_mutex_lock(&cerrojo);
		if (gen == generacion && elegida < n_ent) {
			ent[elegida].mini = mini;
			ent[elegida].man = man;
			ent[elegida].mal = mal;
			ent[elegida].estado = ok ? 1 : 2;
			mini = NULL;
			nuevas++;
			if (--por_hacer == 0)
				dice("mirador: miniaturas: %d hechas en %u ms", n_fotos, ms_ahora() - t_minis0);
		}
		pthread_mutex_unlock(&cerrojo);
		free(mini);
	}
	return NULL;
}

/* ------------------------------------------------------------ la imagen */
typedef struct {
	int an, al;
	u32 *p;
} capa;

static mm_imagen im;
static u32 **cuadros;			/* ya girados */
static int ian, ial, n_cuadros, cuadro, hay_imagen, rot_mano;
static capa mip[14];			/* el cuadro 0: entero, a la mitad, a la cuarta parte... */
static int n_mip;
static char ruta[900], error_img[300];
static u32 t_cuadro;			/* cuándo toca el cuadro siguiente */
static mm_exif exif;
static char exif_txt[1500];

static void suelta_imagen(void)
{
	int i;

	for (i = 1; i < n_mip; i++)
		free(mip[i].p);
	n_mip = 0;
	if (cuadros) {
		for (i = 0; i < n_cuadros; i++)
			if (cuadros[i] != (im.cuadro ? im.cuadro[i] : NULL))
				free(cuadros[i]);
		free(cuadros);
	}
	cuadros = NULL;
	mm_suelta(&im);
	hay_imagen = 0;
	n_cuadros = 0;
}

static void haz_mips(void)
{
	int k;

	for (k = 1; k < n_mip; k++)
		free(mip[k].p);
	mip[0].an = ian;
	mip[0].al = ial;
	mip[0].p = cuadros[0];
	n_mip = 1;
	if (n_cuadros > 1)
		return;		/* (las animadas, sin: suelen ser pequeñas) */
	while (n_mip < 14 && (mip[n_mip - 1].an > 1 || mip[n_mip - 1].al > 1)) {
		capa *a = &mip[n_mip - 1], *b = &mip[n_mip];

		b->an = (a->an + 1) / 2;
		b->al = (a->al + 1) / 2;
		if (!(b->p = mm_reduce(a->p, a->an, a->al, b->an, b->al)))
			break;
		n_mip++;
	}
}

/* gira todos los cuadros con la orientación o (de EXIF) */
static void orienta(int o)
{
	int i, an = ian, al = ial;

	if (o <= 1 || o > 8)
		return;
	for (i = 0; i < n_cuadros; i++) {
		u32 *n = mm_orienta(cuadros[i], ian, ial, o, &an, &al);

		if (!n)
			return;
		if (cuadros[i] != im.cuadro[i])
			free(cuadros[i]);
		cuadros[i] = n;
	}
	ian = an;
	ial = al;
}

static int carga(const char *r)
{
	u8 *d;
	u32 n = 0, t0 = ms_ahora();
	int i;

	suelta_imagen();
	snprintf(ruta, sizeof ruta, "%s", r);
	error_img[0] = 0;
	exif_txt[0] = 0;
	memset(&exif, 0, sizeof exif);
	if (!(d = lee_todo(r, &n))) {
		snprintf(error_img, sizeof error_img, "No se puede leer el archivo.");
		dice("mirador: %s: no se puede leer", r);
		return -1;
	}
	if (mm_lee(d, n, &im, 0, 0, error_img, sizeof error_img)) {
		free(d);
		dice("mirador: %s: %s", r, error_img);
		if (error_img[0])
			error_img[0] = (char)toupper((unsigned char)error_img[0]);
		return -1;
	}
	free(d);
	n_cuadros = im.n;
	cuadros = malloc((size_t)n_cuadros * sizeof *cuadros);
	if (!cuadros) {
		mm_suelta(&im);
		snprintf(error_img, sizeof error_img, "No hay memoria para la imagen.");
		return -1;
	}
	for (i = 0; i < n_cuadros; i++)
		cuadros[i] = im.cuadro[i];
	ian = im.an;
	ial = im.al;
	orienta(im.orientacion);
	rot_mano = 0;
	cuadro = 0;
	t_cuadro = ms_ahora() + (u32)(im.ms[0] > 0 ? im.ms[0] : 100);
	haz_mips();
	hay_imagen = 1;
	if (im.exif && !mm_exif_lee(im.exif, im.n_exif, &exif))
		mm_exif_texto(&exif, exif_txt, sizeof exif_txt);
	dice("mirador: imagen %s: %d x %d, %s, %d cuadro%s, orientación %d%s%s (%u ms)", strrchr(r, '/') ? strrchr(r, '/') + 1 : r, ian, ial,
	     mm_nombre(im.formato), n_cuadros, n_cuadros == 1 ? "" : "s", im.orientacion, im.alfa ? ", con transparencia" : "",
	     exif.hay ? ", con EXIF" : "", ms_ahora() - t0);
	if (exif_txt[0]) {
		char t[1500], *p;

		snprintf(t, sizeof t, "%s", exif_txt);
		for (p = t; *p; p++)
			if (*p == '\n')
				*p = '|';
		dice("mirador: exif: %s", t);
	}
	return 0;
}

/* girar a mano: 1 a la derecha, -1 a la izquierda */
static void gira(int s)
{
	if (!hay_imagen)
		return;
	orienta(s > 0 ? 6 : 8);
	rot_mano = (rot_mano + (s > 0 ? 1 : 3)) & 3;
	haz_mips();
	dice("mirador: girada a la %s: %d x %d", s > 0 ? "derecha" : "izquierda", ian, ial);
}

/* ------------------------------------------------------------ la ventana */
static int V;
static lienzo L;
static int AN = 1100, AL = 720;
static int modo_galeria, ver_tira = 1, ver_info, completa, diapos, diapo_pausa;
static u32 t_diapo, t_fundido;
static lienzo antes;			/* lo de antes, para el fundido */
static double zoom = 1, zoom_obj = 1, vx, vy;	/* vx, vy: el punto de la imagen arriba a la izquierda */
static int ajustada = 1, anim_zoom, ax_ancla, ay_ancla;
static int arrastrando, ax0, ay0;
static double avx0, avy0;
static int encima = -1, pulsado = -1, gal_primera_fila, gal_sel = -1, tira_primera;
static char ayuda_txt[200];
/* [h64-acerca-de] «Acerca del Mirador» (acerca()) */
static ui_cuadro QA;
static ui_control CA[2];
static int acerca_abierto;
static char acerca_txt[700];
static int sucio = 1, dicho_lista, visto_tamano;
static int sin_animacion, espera_minis;	/* --sin-animacion (y para las pruebas), --espera (las pruebas: las miniaturas, antes de cada suceso) */

/* ---- los botones de la barra ---- */
enum { B_GALERIA = 1, B_ANTERIOR, B_SIGUIENTE, B_ALEJA, B_ACERCA, B_AJUSTA, B_UNO, B_GIRA_I, B_GIRA_D, B_DIAPOS, B_INFO, B_COMPLETA, B_MENU, B_SUBIR };
enum { I_GALERIA = 1, I_ATRAS, I_ADELANTE, I_MENOS, I_MAS, I_AJUSTA, I_UNO, I_GIRA_I, I_GIRA_D, I_DIAPOS, I_INFO, I_COMPLETA, I_MENU, I_SUBIR, I_CARPETA };
typedef struct {
	int id, icono;
	const char *ayuda;
	int separa;		/* raya antes */
	int x, y, an, al;
	int activo, apagado;
} mboton;
static mboton bot[] = {
	{ B_GALERIA, I_GALERIA, "Galería: la carpeta en miniaturas (G)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_SUBIR, I_SUBIR, "Subir a la carpeta de arriba (Retroceso)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_ANTERIOR, I_ATRAS, "La foto anterior (flecha izquierda)", 1, 0, 0, 0, 0, 0, 0 },
	{ B_SIGUIENTE, I_ADELANTE, "La foto siguiente (flecha derecha)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_ALEJA, I_MENOS, "Alejar (-, o la rueda del ratón)", 1, 0, 0, 0, 0, 0, 0 },
	{ B_ACERCA, I_MAS, "Acercar (+, o la rueda del ratón)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_AJUSTA, I_AJUSTA, "Ajustar a la ventana (A)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_UNO, I_UNO, "Al 100 %: un punto de la foto, un punto de la pantalla (1)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_GIRA_I, I_GIRA_I, "Girar a la izquierda (Mayús+R)", 1, 0, 0, 0, 0, 0, 0 },
	{ B_GIRA_D, I_GIRA_D, "Girar a la derecha (R)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_DIAPOS, I_DIAPOS, "Pase de diapositivas (F5)", 1, 0, 0, 0, 0, 0, 0 },
	{ B_COMPLETA, I_COMPLETA, "Pantalla completa (F11; Esc vuelve)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_INFO, I_INFO, "Los datos de la foto: cámara, exposición, fecha, lugar (I)", 0, 0, 0, 0, 0, 0, 0 },
	{ B_MENU, I_MENU, "Más: el aspecto, la letra, Acerca del Mirador", 1, 0, 0, 0, 0, 0, 0 },
};
#define NB ((int)(sizeof bot / sizeof bot[0]))

static int alto_barra(void) { return completa ? 0 : ui_esc(44); }
static int alto_estado(void) { return completa ? 0 : ui_alto_estado(); }
static int alto_tira(void) { return completa || modo_galeria || !ver_tira ? 0 : ui_esc(92); }
static int ancho_info(void) { return completa || modo_galeria || !ver_info ? 0 : ui_esc(330); }

/* el sitio de la foto */
static void area(int *x, int *y, int *an, int *al)
{
	*x = 0;
	*y = alto_barra();
	*an = AN - ancho_info();
	*al = AL - *y - alto_tira() - alto_estado();
	if (*an < 1)
		*an = 1;
	if (*al < 1)
		*al = 1;
}

/* ---- los iconos de la barra: de una tinta, con rayas suavizadas (en dieciseisavos) ---- */
#define P16(v) ((int)((v) * 16))
static void icono(lienzo *l, int ic, int x, int y, int t, u32 c)
{
	double u = t / 20.0;	/* el icono se dibuja en una rejilla de 20 x 20 */
	int g = P16(u * 1.8) < 20 ? 20 : P16(u * 1.8);
#define LX(a) P16(x + (a) * u)
#define LY(b) P16(y + (b) * u)
#define R(a, b, c_, d) lz_linea(l, LX(a), LY(b), LX(c_), LY(d), g, c)
	switch (ic) {
	case I_GALERIA:
		lz_marco_redondeado(l, x + (int)(2 * u), y + (int)(2 * u), (int)(7 * u), (int)(7 * u), (int)(1.5 * u), c);
		lz_marco_redondeado(l, x + (int)(11 * u), y + (int)(2 * u), (int)(7 * u), (int)(7 * u), (int)(1.5 * u), c);
		lz_marco_redondeado(l, x + (int)(2 * u), y + (int)(11 * u), (int)(7 * u), (int)(7 * u), (int)(1.5 * u), c);
		lz_redondeado(l, x + (int)(11 * u), y + (int)(11 * u), (int)(7 * u), (int)(7 * u), (int)(1.5 * u), c);
		break;
	case I_SUBIR:
		R(10, 4, 10, 17);
		R(4, 10, 10, 4);
		R(16, 10, 10, 4);
		break;
	case I_ATRAS:
		R(13, 3, 6, 10);
		R(6, 10, 13, 17);
		break;
	case I_ADELANTE:
		R(7, 3, 14, 10);
		R(14, 10, 7, 17);
		break;
	case I_MENOS:
	case I_MAS:
		lz_linea(l, LX(13), LY(13), LX(18), LY(18), g + 8, c);
		{
			int cx = x + (int)(8.5 * u), cy = y + (int)(8.5 * u), r = (int)(6.5 * u);

			lz_circulo(l, P16(cx), P16(cy), P16(r), c);
			lz_circulo(l, P16(cx), P16(cy), P16(r) - g, ui_t->fondo);
		}
		R(5.5, 8.5, 11.5, 8.5);
		if (ic == I_MAS)
			R(8.5, 5.5, 8.5, 11.5);
		break;
	case I_AJUSTA:
		R(2, 7, 2, 2); R(2, 2, 7, 2);
		R(13, 2, 18, 2); R(18, 2, 18, 7);
		R(18, 13, 18, 18); R(18, 18, 13, 18);
		R(7, 18, 2, 18); R(2, 18, 2, 13);
		lz_marco(l, x + (int)(6 * u), y + (int)(6 * u), (int)(8 * u), (int)(8 * u), c);
		break;
	case I_UNO: {
		int w = lz_ui_ancho_negrita("1:1");

		lz_ui_negrita(l, x + (t - w) / 2, y + t / 2 + lz_ui_base() / 2 - 1, "1:1", c);
		break;
	}
	case I_GIRA_I:
	case I_GIRA_D: {
		/* un arco de tres cuartos y su punta */
		int k, s = ic == I_GIRA_D ? 1 : -1;
		double cx = 10, cy = 11, r = 6.5, a0 = -1.9, px = 0, py = 0;

		for (k = 0; k <= 12; k++) {
			double a = a0 + s * k * (4.7 / 12), qx = cx + r * cos(a), qy = cy + r * sin(a);

			if (k)
				R(px, py, qx, qy);
			px = qx;
			py = qy;
		}
		{
			double ex = cx + r * cos(a0), ey = cy + r * sin(a0);
			int tri[6] = { LX(ex - 3.2 * s * -1 * 0 + (s > 0 ? -0.5 : 0.5)), LY(ey - 3.5), LX(ex + (s > 0 ? -0.5 : 0.5)), LY(ey + 3.5), LX(ex + 4.5 * s), LY(ey) };

			(void)tri;
			R(ex, ey, ex + 4 * s, ey - 0.2);
			R(ex, ey, ex + 0.6 * s, ey + 3.6);
		}
		break;
	}
	case I_DIAPOS: {
		int tri[6] = { LX(7), LY(5), LX(7), LY(15), LX(15), LY(10) };

		lz_marco_redondeado(l, x + (int)(1 * u), y + (int)(2 * u), (int)(18 * u), (int)(16 * u), (int)(2 * u), c);
		lz_poligono(l, tri, 3, c);
		break;
	}
	case I_COMPLETA:
		R(2, 7, 2, 2); R(2, 2, 7, 2);
		R(13, 2, 18, 2); R(18, 2, 18, 7);
		R(18, 13, 18, 18); R(18, 18, 13, 18);
		R(7, 18, 2, 18); R(2, 18, 2, 13);
		break;
	case I_INFO:
		lz_circulo(l, LX(10), LY(10), P16(8.5 * u), c);
		lz_circulo(l, LX(10), LY(10), P16(8.5 * u) - g, ui_t->fondo);
		lz_circulo(l, LX(10), LY(6), P16(1.3 * u), c);
		R(10, 9, 10, 15);
		break;
	case I_MENU:
		R(3, 5, 17, 5);
		R(3, 10, 17, 10);
		R(3, 15, 17, 15);
		break;
	case I_CARPETA: {
		int a[12] = { LX(1), LY(4), LX(7), LY(4), LX(9), LY(6), LX(19), LY(6), LX(19), LY(17), LX(1), LY(17) };

		lz_poligono(l, a, 6, c);
		break;
	}
	}
#undef R
#undef LX
#undef LY
}

static void pinta_barra(void)
{
	int y = 0, h = alto_barra(), x = ui_esc(8), lado = ui_esc(34), i, t = ui_esc(20);

	lz_rect(&L, 0, y, AN, h, ui_t->fondo);
	lz_raya_h(&L, 0, h - 1, AN, ui_t->raya);
	for (i = 0; i < NB; i++) {
		mboton *b = &bot[i];
		u32 tinta = b->apagado ? ui_t->tinta_gris : ui_t->tinta;

		if (b->id == B_SUBIR && !modo_galeria) {
			b->an = 0;
			continue;
		}
		if (b->separa) {
			lz_raya_v(&L, x + ui_esc(3), y + ui_esc(10), h - ui_esc(20), ui_t->raya);
			x += ui_esc(8);
		}
		if (b->id == B_MENU)
			x = AN - lado - ui_esc(8);
		b->x = x;
		b->y = y + (h - lado) / 2;
		b->an = lado;
		b->al = lado;
		if (!b->apagado && (pulsado == i || b->activo))
			lz_redondeado(&L, b->x, b->y, lado, lado, ui_esc(6), ui_t->pulsado);
		else if (!b->apagado && encima == i)
			lz_redondeado(&L, b->x, b->y, lado, lado, ui_esc(6), ui_t->encima);
		if (b->activo)	/* encendido: con una raya debajo (no solo el color) */
			lz_rect(&L, b->x + ui_esc(6), b->y + lado - ui_esc(3), lado - ui_esc(12), ui_esc(3), ui_t->acento);
		icono(&L, b->icono, b->x + (lado - t) / 2, b->y + (lado - t) / 2, t, tinta);
		x += lado + ui_esc(4);
	}
	/* el nombre de la foto, en medio, si cabe */
	{
		char t2[300];
		int w, x0 = bot[NB - 2].x + bot[NB - 2].an + ui_esc(16), x1 = bot[NB - 1].x - ui_esc(16);

		if (modo_galeria)
			snprintf(t2, sizeof t2, "%s", carpeta);
		else
			snprintf(t2, sizeof t2, "%s", ruta[0] ? (strrchr(ruta, '/') ? strrchr(ruta, '/') + 1 : ruta) : "");
		w = lz_ui_ancho_negrita(t2);
		while (w > x1 - x0 && strlen(t2) > 4) {
			size_t n = strlen(t2);

			memmove(t2 + 3, t2 + 4, n - 3);	/* (lo del principio fuera: «…» delante) */
			memcpy(t2, "\xe2\x80\xa6", 3);
			w = lz_ui_ancho_negrita(t2);
		}
		if (w <= x1 - x0)
			lz_ui_negrita(&L, x0 + (x1 - x0 - w) / 2, (h + lz_ui_base()) / 2 - 2, t2, ui_t->tinta);
	}
}

static int boton_en(int x, int y)
{
	int i;

	for (i = 0; i < NB; i++)
		if (bot[i].an && x >= bot[i].x && x < bot[i].x + bot[i].an && y >= bot[i].y && y < bot[i].y + bot[i].al)
			return i;
	return -1;
}

/* ---- la foto ---- */
static void calcula_ajuste(void)
{
	int x, y, an, al;
	double z;

	if (!hay_imagen)
		return;
	area(&x, &y, &an, &al);
	z = (double)an / ian;
	if ((double)al / ial < z)
		z = (double)al / ial;
	if (z > 1 && !completa && !diapos)
		z = 1;		/* (las pequeñas, sin agrandar; a pantalla completa, sí) */
	zoom = zoom_obj = z;
	vx = (ian - an / z) / 2;
	vy = (ial - al / z) / 2;
}

/* que no se vaya la foto: centrada si cabe; si no, sin dejar hueco */
static void limita(void)
{
	int x, y, an, al;
	double w, h;

	area(&x, &y, &an, &al);
	w = an / zoom;
	h = al / zoom;
	if (w >= ian)
		vx = (ian - w) / 2;
	else if (vx < 0)
		vx = 0;
	else if (vx > ian - w)
		vx = ian - w;
	if (h >= ial)
		vy = (ial - h) / 2;
	else if (vy < 0)
		vy = 0;
	else if (vy > ial - h)
		vy = ial - h;
}

/* el zoom hacia z (con animación), con el punto (px, py) de la ventana quieto */
static void pon_zoom(double z, int px, int py, int animado)
{
	if (z < 0.01)
		z = 0.01;
	if (z > 32)
		z = 32;
	ajustada = 0;
	zoom_obj = z;
	ax_ancla = px;
	ay_ancla = py;
	if (!animado) {
		int x, y, an, al;
		double ix, iy;

		area(&x, &y, &an, &al);
		ix = vx + (px - x) / zoom;
		iy = vy + (py - y) / zoom;
		zoom = z;
		vx = ix - (px - x) / zoom;
		vy = iy - (py - y) / zoom;
		limita();
		dice("mirador: zoom %d %%", (int)(zoom * 100 + 0.5));
	} else
		anim_zoom = 1;
	if (sin_animacion && anim_zoom) {
		anim_zoom = 0;
		pon_zoom(z, px, py, 0);
	}
	sucio = 1;
}

/* un paso de la animación del zoom: 1 si sigue */
static int paso_zoom(void)
{
	int x, y, an, al;
	double ix, iy, z;

	if (!anim_zoom)
		return 0;
	area(&x, &y, &an, &al);
	ix = vx + (ax_ancla - x) / zoom;
	iy = vy + (ay_ancla - y) / zoom;
	z = zoom + (zoom_obj - zoom) * 0.45;
	if (fabs(z - zoom_obj) / zoom_obj < 0.01) {
		z = zoom_obj;
		anim_zoom = 0;
	}
	zoom = z;
	vx = ix - (ax_ancla - x) / zoom;
	vy = iy - (ay_ancla - y) / zoom;
	limita();
	if (!anim_zoom)
		dice("mirador: zoom %d %%", (int)(zoom * 100 + 0.5));
	return anim_zoom;
}

static u32 cuadros_fondo(int x, int y)
{
	int k = ((x >> 3) ^ (y >> 3)) & 1;

	return ui_t->oscuro ? (k ? 0x3A3F47 : 0x2E3239) : (k ? 0xFFFFFF : 0xD9DDE3);
}

static inline u32 mezcla_alfa(u32 f, u32 c)
{
	u32 a = c >> 24;

	if (a == 255)
		return c & 0xFFFFFF;
	if (a == 0)
		return f;
	return ((((c >> 16 & 255) * a + (f >> 16 & 255) * (255 - a)) / 255) << 16) | ((((c >> 8 & 255) * a + (f >> 8 & 255) * (255 - a)) / 255) << 8)
	       | (((c & 255) * a + (f & 255) * (255 - a)) / 255);
}

/* la foto en el área, con el zoom: bilineal de la capa que toca (alejando) o
 * de la entera (acercando hasta el 400 %); más, los puntos tal cual */
static void pinta_foto(lienzo *l, int x0, int y0, int an, int al, u32 fondo)
{
	int k = 0, dx, dy, w, h, cerca = zoom >= 4;
	double s, ox, oy;
	const u32 *p;
	int *cx0, *cx1;
	u16 *fx;

	lz_rect(l, x0, y0, an, al, fondo);
	if (!hay_imagen)
		return;
	if (n_cuadros > 1) {
		w = ian;
		h = ial;
		p = cuadros[cuadro];
		s = zoom;
	} else {
		while (k + 1 < n_mip && zoom * (1 << (k + 1)) <= 1.0)
			k++;
		w = mip[k].an;
		h = mip[k].al;
		p = mip[k].p;
		s = zoom * (1 << k);
	}
	/* (el punto de la capa en el centro del punto de la pantalla) */
	ox = vx / (1 << k);
	oy = vy / (1 << k);
	if (n_cuadros > 1)
		ox = vx, oy = vy;
	cx0 = malloc((size_t)an * sizeof *cx0);
	cx1 = malloc((size_t)an * sizeof *cx1);
	fx = malloc((size_t)an * sizeof *fx);
	if (!cx0 || !cx1 || !fx) {
		free(cx0);
		free(cx1);
		free(fx);
		return;
	}
	for (dx = 0; dx < an; dx++) {
		double sx = ox + (dx + 0.5) / s - 0.5;
		int i = (int)floor(sx);

		if (cerca)
			i = (int)floor(ox + (dx + 0.5) / s);
		fx[dx] = (u16)((sx - floor(sx)) * 256);
		cx0[dx] = i;
		cx1[dx] = i + 1;
	}
	for (dy = 0; dy < al; dy++) {
		double sy = oy + (dy + 0.5) / s - 0.5;
		int j = (int)floor(sy), fy = (int)((sy - floor(sy)) * 256), j1;
		u32 *o = l->p + (size_t)(y0 + dy) * l->paso + x0;
		const u32 *f0, *f1;

		if (cerca)
			j = (int)floor(oy + (dy + 0.5) / s);
		if (j < -1 || j >= h || (j == -1 && cerca))
			continue;
		j1 = j + 1;
		f0 = p + (size_t)(j < 0 ? 0 : j) * w;
		f1 = p + (size_t)(j1 >= h ? h - 1 : j1) * w;
		for (dx = 0; dx < an; dx++) {
			int i = cx0[dx], i1 = cx1[dx];
			u32 c;

			if (i < -1 || i >= w || (i == -1 && cerca))
				continue;
			if (cerca)
				c = f0[i];
			else {
				int ia = i < 0 ? 0 : i, ib = i1 >= w ? w - 1 : i1, a = fx[dx];
				u32 c00 = f0[ia], c01 = f0[ib], c10 = f1[ia], c11 = f1[ib];
				u32 r = 0, sh;

				/* (en los bordes, solo lo de dentro: sin halo) */
				if (i < 0 || j < 0 || i1 >= w || j1 >= h) {
					if (i < 0 || j < 0)
						continue;
				}
				for (sh = 0; sh < 32; sh += 8) {
					u32 v00 = c00 >> sh & 255, v01 = c01 >> sh & 255, v10 = c10 >> sh & 255, v11 = c11 >> sh & 255;
					u32 top = v00 * (256 - a) + v01 * a, bot2 = v10 * (256 - a) + v11 * a;

					r |= ((top * (256 - fy) + bot2 * fy) >> 16 & 255) << sh;
				}
				c = r;
			}
			o[dx] = (c >> 24) == 255 ? (c & 0xFFFFFF) : mezcla_alfa(cuadros_fondo(x0 + dx, y0 + dy), c);
		}
	}
	free(cx0);
	free(cx1);
	free(fx);
}

/* ---- la tira de abajo y la galería ---- */
static void pinta_mini(lienzo *l, int i, int x, int y, int lado, int elegida)
{
	entrada *e = &ent[i];

	if (e->carpeta) {
		int t = lado * 2 / 3;

		icono(l, I_CARPETA, x + (lado - t) / 2, y + (lado - t) / 2, t, ui_t->tinta_gris);
	} else if (e->estado == 1 && e->mini) {
		int w = e->man, h = e->mal;

		if (w > lado || h > lado) {
			if (w >= h) {
				h = h * lado / w;
				w = lado;
			} else {
				w = w * lado / h;
				h = lado;
			}
		}
		if (w < 1)
			w = 1;
		if (h < 1)
			h = 1;
		lz_imagen(l, e->mini, e->man, e->mal, x + (lado - w) / 2, y + (lado - h) / 2, w, h, 1);
	} else {
		/* (aún no: un marco punteado; no se puede: una raya cruzada) */
		lz_punteada_h(l, x + lado / 4, y + lado / 4, lado / 2, ui_t->raya_fuerte);
		lz_punteada_h(l, x + lado / 4, y + lado * 3 / 4, lado / 2, ui_t->raya_fuerte);
		lz_punteada_v(l, x + lado / 4, y + lado / 4, lado / 2, ui_t->raya_fuerte);
		lz_punteada_v(l, x + lado * 3 / 4, y + lado / 4, lado / 2, ui_t->raya_fuerte);
		if (e->estado == 2)
			lz_linea(l, (x + lado / 4) * 16, (y + lado / 4) * 16, (x + lado * 3 / 4) * 16, (y + lado * 3 / 4) * 16, 24, ui_t->tinta_gris);
	}
	if (elegida)	/* (lo elegido: un marco grueso, no solo el color) */
		lz_marco_grueso(l, x - ui_esc(4), y - ui_esc(4), lado + ui_esc(8), lado + ui_esc(8), ui_esc(3), ui_t->acento);
}

static void pinta_tira(void)
{
	int h = alto_tira(), y, lado, paso, x, i, cuantas;

	if (!h)
		return;
	y = AL - alto_estado() - h;
	lz_rect(&L, 0, y, AN, h, ui_t->fondo2);
	lz_raya_h(&L, 0, y, AN, ui_t->raya);
	lado = h - ui_esc(24);
	paso = lado + ui_esc(14);
	cuantas = (AN - ui_esc(16)) / paso;
	if (cuantas < 1)
		cuantas = 1;
	/* la actual, en medio si se puede */
	tira_primera = actual - cuantas / 2;
	if (tira_primera > n_ent - cuantas)
		tira_primera = n_ent - cuantas;
	if (tira_primera < 0)
		tira_primera = 0;
	x = (AN - cuantas * paso) / 2 + ui_esc(7);
	for (i = tira_primera; i < n_ent && i < tira_primera + cuantas; i++, x += paso)
		pinta_mini(&L, i, x, y + ui_esc(12), lado, i == actual);
	vis0 = tira_primera;
	vis1 = tira_primera + cuantas;
}

static int tira_en(int px, int py)
{
	int h = alto_tira(), y, lado, paso, cuantas, x0, k;

	if (!h)
		return -1;
	y = AL - alto_estado() - h;
	if (py < y || py >= y + h)
		return -1;
	lado = h - ui_esc(24);
	paso = lado + ui_esc(14);
	cuantas = (AN - ui_esc(16)) / paso;
	if (cuantas < 1)
		cuantas = 1;
	x0 = (AN - cuantas * paso) / 2;
	if (px < x0)
		return -1;
	k = (px - x0) / paso;
	if (k >= cuantas || tira_primera + k >= n_ent)
		return -1;
	return tira_primera + k;
}

/* la galería: celdas de lado C (la miniatura) + el nombre debajo */
static void gal_medidas(int *cols, int *celda_an, int *celda_al, int *x0, int *y0, int *alto)
{
	int x, y, an, al, c = ui_esc(MINI);

	area(&x, &y, &an, &al);
	*celda_an = c + ui_esc(28);
	*celda_al = c + ui_esc(24) + lz_ui_alto() + ui_esc(6);
	*cols = (an - ui_esc(24)) / *celda_an;
	if (*cols < 1)
		*cols = 1;
	*x0 = (an - *cols * *celda_an) / 2;
	*y0 = y + ui_esc(12);
	*alto = al;
}

static void gal_visible(int i)
{
	int cols, ca, cl, x0, y0, alto, fila, filas_v;

	gal_medidas(&cols, &ca, &cl, &x0, &y0, &alto);
	fila = i / cols;
	filas_v = (alto - ui_esc(12)) / cl;
	if (filas_v < 1)
		filas_v = 1;
	if (fila < gal_primera_fila)
		gal_primera_fila = fila;
	else if (fila >= gal_primera_fila + filas_v)
		gal_primera_fila = fila - filas_v + 1;
}

static void pinta_galeria(void)
{
	int cols, ca, cl, x0, y0, alto, i, filas, filas_v, ax, ay, aan, aal;

	area(&ax, &ay, &aan, &aal);
	lz_rect(&L, ax, ay, aan, aal, ui_t->mesa);
	gal_medidas(&cols, &ca, &cl, &x0, &y0, &alto);
	filas = (n_ent + cols - 1) / cols;
	filas_v = (alto - ui_esc(12)) / cl;
	if (filas_v < 1)
		filas_v = 1;
	if (gal_primera_fila > filas - filas_v)
		gal_primera_fila = filas - filas_v;
	if (gal_primera_fila < 0)
		gal_primera_fila = 0;
	lz_recorte(&L, ax, ay, aan, aal);
	if (!n_ent) {
		const char *t = "En esta carpeta no hay fotos.";

		lz_ui(&L, ax + (aan - lz_ui_ancho(t)) / 2, ay + aal / 2, t, ui_t->tinta);
	}
	for (i = gal_primera_fila * cols; i < n_ent && i < (gal_primera_fila + filas_v + 1) * cols; i++) {
		int f = i / cols - gal_primera_fila, c = i % cols, x = x0 + c * ca, y = y0 + f * cl, lado = ui_esc(MINI);
		char nom[260];
		int w, el = i == gal_sel;

		pinta_mini(&L, i, x + (ca - lado) / 2, y + ui_esc(6), lado, el);
		snprintf(nom, sizeof nom, "%s", ent[i].nombre);
		w = el ? lz_ui_ancho_negrita(nom) : lz_ui_ancho(nom);
		while (w > ca - ui_esc(8) && strlen(nom) > 4) {
			size_t n = strlen(nom);

			/* el final fuera, con «…» (sin partir una letra de UTF-8) */
			n -= 4;
			while (n > 0 && ((unsigned char)nom[n] & 0xC0) == 0x80)
				n--;
			memcpy(nom + n, "\xe2\x80\xa6", 4);
			w = el ? lz_ui_ancho_negrita(nom) : lz_ui_ancho(nom);
		}
		if (el)
			lz_ui_negrita(&L, x + (ca - w) / 2, y + lado + ui_esc(22) + lz_ui_base(), nom, ui_t->tinta);
		else
			lz_ui(&L, x + (ca - w) / 2, y + lado + ui_esc(22) + lz_ui_base(), nom, ui_t->tinta);
	}
	lz_sin_recorte(&L);
	vis0 = gal_primera_fila * cols;
	vis1 = (gal_primera_fila + filas_v + 1) * cols;
}

static int galeria_en(int px, int py)
{
	int cols, ca, cl, x0, y0, alto, c, f, i, ax, ay, aan, aal;

	area(&ax, &ay, &aan, &aal);
	if (px < ax || py < ay || px >= ax + aan || py >= ay + aal)
		return -1;
	gal_medidas(&cols, &ca, &cl, &x0, &y0, &alto);
	if (px < x0 || py < y0)
		return -1;
	c = (px - x0) / ca;
	f = (py - y0) / cl;
	if (c >= cols)
		return -1;
	i = (gal_primera_fila + f) * cols + c;
	return i < n_ent ? i : -1;
}

/* ---- los datos de la foto (a la derecha) ---- */
static void tamano_humano(u64 n, char *d, size_t cabe)
{
	if (n >= 1024 * 1024)
		snprintf(d, cabe, "%.1f MB", n / 1048576.0);
	else if (n >= 1024)
		snprintf(d, cabe, "%.0f KB", n / 1024.0);
	else
		snprintf(d, cabe, "%u octetos", (unsigned)n);
	for (char *p = d; *p; p++)
		if (*p == '.')
			*p = ',';
}

static void pinta_info(void)
{
	int an = ancho_info(), x, y, al, ln = lz_ui_alto() + ui_esc(6);
	char t[400], tam[40];
	const char *p;

	if (!an)
		return;
	x = AN - an;
	y = alto_barra();
	al = AL - y - alto_tira() - alto_estado();
	lz_rect(&L, x, y, an, al, ui_t->fondo2);
	lz_raya_v(&L, x, y, al, ui_t->raya);
	lz_recorte(&L, x, y, an, al);
	x += ui_esc(16);
	y += ui_esc(14) + lz_ui_base();
	lz_ui_negrita(&L, x, y, "Datos de la foto", ui_t->tinta);
	y += ln + ui_esc(6);
	if (!hay_imagen) {
		lz_ui(&L, x, y, "Ninguna foto abierta", ui_t->tinta_gris);
		lz_sin_recorte(&L);
		return;
	}
	snprintf(t, sizeof t, "%s", strrchr(ruta, '/') ? strrchr(ruta, '/') + 1 : ruta);
	lz_ui(&L, x, y, t, ui_t->tinta);
	y += ln;
	snprintf(t, sizeof t, "%d × %d puntos (%.1f megapíxeles)", ian, ial, ian * (double)ial / 1e6);
	for (char *q = t; *q; q++)
		if (*q == '.')
			*q = ',';
	lz_ui(&L, x, y, t, ui_t->tinta);
	y += ln;
	tamano_humano(actual >= 0 && actual < n_ent ? ent[actual].tamano : 0, tam, sizeof tam);
	snprintf(t, sizeof t, "%s, %d bits%s, %s", mm_nombre(im.formato), im.bits, im.alfa ? ", con transparencia" : "", tam);
	lz_ui(&L, x, y, t, ui_t->tinta);
	y += ln;
	if (n_cuadros > 1) {
		snprintf(t, sizeof t, "Animada: %d cuadros", n_cuadros);
		lz_ui(&L, x, y, t, ui_t->tinta);
		y += ln;
	}
	if (im.orientacion > 1 || rot_mano) {
		snprintf(t, sizeof t, "Girada %s%s", im.orientacion > 1 ? "por la cámara" : "", rot_mano ? (im.orientacion > 1 ? " y a mano" : "a mano") : "");
		lz_ui(&L, x, y, t, ui_t->tinta);
		y += ln;
	}
	y += ui_esc(8);
	lz_raya_h(&L, x, y - ln + ui_esc(4), an - ui_esc(32), ui_t->raya);
	y += ui_esc(6);
	if (!exif_txt[0]) {
		lz_ui(&L, x, y, "Sin datos de la cámara (EXIF)", ui_t->tinta_gris);
		y += ln;
	}
	for (p = exif_txt; *p;) {
		const char *f = strchr(p, '\n'), *dos;
		size_t n = f ? (size_t)(f - p) : strlen(p);

		snprintf(t, sizeof t, "%.*s", (int)n, p);
		/* «Cámara: Apple»: lo de antes de los dos puntos, en negrita (no solo el color) */
		if ((dos = strstr(t, ": "))) {
			char a[100];
			int w;

			snprintf(a, sizeof a, "%.*s:", (int)(dos - t), t);
			w = lz_ui_negrita(&L, x, y, a, ui_t->tinta);
			(void)w;
			y += ln;
			lz_ui(&L, x + ui_esc(12), y, dos + 2, ui_t->tinta);
		} else
			lz_ui(&L, x, y, t, ui_t->tinta);
		y += ln;
		p += n + (f ? 1 : 0);
	}
	lz_sin_recorte(&L);
}

static void pinta_estado(void)
{
	char t[600], tam[40];
	int y = AL - alto_estado();

	if (!alto_estado())
		return;
	if (ayuda_txt[0])
		snprintf(t, sizeof t, "%s", ayuda_txt);
	else if (modo_galeria)
		snprintf(t, sizeof t, "%d foto%s, %d carpeta%s|Intro o dos clics: abrir; Retroceso: subir|Galería", n_fotos, n_fotos == 1 ? "" : "s",
			 n_carpetas, n_carpetas == 1 ? "" : "s");
	else if (hay_imagen) {
		int pos = 0, i;

		for (i = 0; i <= actual && i < n_ent; i++)
			pos += !ent[i].carpeta;
		tamano_humano(actual >= 0 && actual < n_ent ? ent[actual].tamano : 0, tam, sizeof tam);
		snprintf(t, sizeof t, "%d de %d|%d × %d|%s|%s|%s%d %%", pos, n_fotos, ian, ial, mm_nombre(im.formato), tam,
			 diapos ? (diapo_pausa ? "Diapositivas en pausa  " : "Diapositivas  ") : "", (int)(zoom * 100 + 0.5));
	} else
		snprintf(t, sizeof t, "%s|", error_img[0] ? error_img : "Sin foto");
	ui_estado(&L, 0, y, AN, t);
}

static void pinta_todo(void)
{
	int x, y, an, al;

	if (L.an != AN || L.al != AL) {
		lz_suelta(&L);
		if (!lz_nuevo(&L, AN, AL))
			return;
	}
	area(&x, &y, &an, &al);
	if (!completa)
		pinta_barra();
	if (modo_galeria)
		pinta_galeria();
	else {
		u32 fondo = completa || diapos ? 0x000000 : ui_t->mesa;

		pinta_foto(&L, x, y, an, al, fondo);
		if (!hay_imagen && error_img[0]) {
			int w = lz_ui_ancho(error_img);

			lz_ui(&L, x + (an - w) / 2, y + al / 2, error_img, completa ? 0xFFFFFF : ui_t->tinta);
		}
		/* el fundido de las diapositivas */
		if (t_fundido && antes.p && antes.an == AN && antes.al == AL) {
			u32 t = ms_ahora() - t_fundido;

			if (t >= FUNDIDO_MS)
				t_fundido = 0;
			else {
				int a = 255 - (int)(t * 255 / FUNDIDO_MS), i, j;

				for (j = y; j < y + al; j++)
					for (i = x; i < x + an; i++) {
						u32 *o = L.p + (size_t)j * L.paso + i;

						*o = lz_mezcla_color(*o, antes.p[(size_t)j * antes.paso + i], a);
					}
			}
		}
		pinta_tira();
		pinta_info();
	}
	pinta_estado();
	if (acerca_abierto)	/* [h64-acerca-de] */
		ui_cuadro_pinta(&L, &QA);
	so_mapa(V, 0, 0, AN, AL, L.p, L.paso);
	if (!dicho_lista && visto_tamano) {
		dicho_lista = 1;
		dice("mirador: lista (%dx%d, %s)", AN, AL, modo_galeria ? "galería" : hay_imagen ? "foto" : "vacía");
	}
	sucio = 0;
}

static void titulo(void)
{
	char t[400];

	if (modo_galeria || !ruta[0])
		snprintf(t, sizeof t, "%s — Mirador", carpeta[0] ? (strrchr(carpeta, '/') && strrchr(carpeta, '/')[1] ? strrchr(carpeta, '/') + 1 : carpeta) : "Mirador");
	else
		snprintf(t, sizeof t, "%s — Mirador", strrchr(ruta, '/') ? strrchr(ruta, '/') + 1 : ruta);
	so_titulo(V, t);
}

static void estado_botones(void)
{
	int i;

	for (i = 0; i < NB; i++) {
		mboton *b = &bot[i];

		b->activo = 0;
		b->apagado = 0;
		switch (b->id) {
		case B_GALERIA: b->activo = modo_galeria; break;
		case B_INFO: b->activo = ver_info && !modo_galeria; b->apagado = modo_galeria; break;
		case B_DIAPOS: b->activo = diapos; b->apagado = !n_fotos; break;
		case B_COMPLETA: b->activo = completa; b->apagado = modo_galeria; break;
		case B_ANTERIOR: case B_SIGUIENTE: b->apagado = n_fotos < 2 || modo_galeria; break;
		case B_ALEJA: case B_ACERCA: case B_AJUSTA: case B_UNO: case B_GIRA_I: case B_GIRA_D: b->apagado = modo_galeria || !hay_imagen; break;
		case B_AJUSTA + 100: break;
		}
		if (b->id == B_AJUSTA)
			b->activo = ajustada && hay_imagen && !modo_galeria;
	}
}

/* ---- abrir ---- */
static void abre_indice(int i)
{
	char r[900];

	if (i < 0 || i >= n_ent)
		return;
	if (ent[i].carpeta) {
		ruta_de(i, r, sizeof r);
		if (!lee_carpeta(r)) {
			gal_sel = n_ent ? 0 : -1;
			gal_primera_fila = 0;
			ruta[0] = 0;
			suelta_imagen();
		}
		titulo();
		sucio = 1;
		return;
	}
	ruta_de(i, r, sizeof r);
	actual = i;
	gal_sel = i;
	modo_galeria = 0;
	{
		/* «Abriendo…» antes (las fotos grandes tardan) */
		int x, y, an, al;

		titulo();
		area(&x, &y, &an, &al);
		if (L.p && !diapos) {
			const char *t = "Abriendo…";

			lz_rect(&L, x, y, an, al, completa ? 0 : ui_t->mesa);
			lz_ui(&L, x + (an - lz_ui_ancho(t)) / 2, y + al / 2, t, completa ? 0xFFFFFF : ui_t->tinta);
			so_mapa(V, x, y, an, al, L.p + (size_t)y * L.paso + x, L.paso);
		}
	}
	carga(r);
	ajustada = 1;
	calcula_ajuste();
	titulo();
	pthread_mutex_lock(&cerrojo);
	pthread_cond_signal(&hay_trabajo);
	pthread_mutex_unlock(&cerrojo);
	sucio = 1;
}

/* la foto siguiente (s = 1) o anterior (-1), dando la vuelta */
static void otra(int s)
{
	int i, k;

	if (n_fotos < 1)
		return;
	i = actual < 0 ? (s > 0 ? -1 : n_ent) : actual;
	for (k = 0; k < n_ent; k++) {
		i += s;
		if (i >= n_ent)
			i = 0;
		if (i < 0)
			i = n_ent - 1;
		if (!ent[i].carpeta)
			break;
	}
	abre_indice(i);
}

static void subir(void)
{
	char c[600], *p;
	char antes_nom[260];
	int i;

	snprintf(c, sizeof c, "%s", carpeta);
	p = strrchr(c, '/');
	if (!p)
		return;
	snprintf(antes_nom, sizeof antes_nom, "%s", p + 1);
	if (p == c)
		c[1] = 0;
	else
		*p = 0;
	if (!strcmp(c, carpeta))
		return;
	if (!lee_carpeta(c)) {
		gal_sel = 0;
		for (i = 0; i < n_ent; i++)
			if (!strcmp(ent[i].nombre, antes_nom))
				gal_sel = i;
		gal_primera_fila = 0;
		gal_visible(gal_sel);
		suelta_imagen();
		ruta[0] = 0;
	}
	modo_galeria = 1;
	titulo();
	sucio = 1;
}

/* ---- las diapositivas y la pantalla completa ---- */
static void pon_completa(int si)
{
	if (si == completa)
		return;
	completa = si;
	if (si)
		so_maximiza(V);
	dice("mirador: pantalla completa %s", si ? "sí" : "no");
	if (ajustada)
		calcula_ajuste();
	sucio = 1;
}

static void pon_diapos(int si)
{
	if (si == diapos)
		return;
	diapos = si;
	diapo_pausa = 0;
	if (si) {
		if (modo_galeria) {
			modo_galeria = 0;
			if (actual < 0)
				otra(1);
		}
		pon_completa(1);
		t_diapo = ms_ahora() + DIAPO_MS;
		dice("mirador: diapositivas, cada %d s", DIAPO_MS / 1000);
	} else {
		pon_completa(0);
		dice("mirador: diapositivas, fin");
	}
	sucio = 1;
}

static void siguiente_diapo(void)
{
	if (L.p) {
		if (antes.an != L.an || antes.al != L.al) {
			lz_suelta(&antes);
			lz_nuevo(&antes, L.an, L.al);
		}
		if (antes.p)
			memcpy(antes.p, L.p, (size_t)L.paso * L.al * 4);
	}
	otra(1);
	t_fundido = ms_ahora();
	t_diapo = ms_ahora() + DIAPO_MS;
	dice("mirador: diapositiva %d", actual);
}

/* ---- el menú ---- */
#define ETIQ_MENU 0x4D49
static void abre_menu(int x, int y)
{
	char t[600];

	snprintf(t, sizeof t, "Galería de la carpeta\tG|Pase de diapositivas\tF5|Pantalla completa\tF11|Datos de la foto\tI|Tira de miniaturas|-|Girar a la derecha\tR|Girar a la izquierda\tMayús+R|-|%s|Letra más grande\tA+|Letra más pequeña\tA−|-|Acerca del Mirador",
		 ui_t->oscuro ? "Aspecto claro" : "Aspecto oscuro");
	so_menu(V, x, y, t, hay_imagen ? 0 : (1u << 5 | 1u << 6), ETIQ_MENU);
}

/* [h64-acerca-de] «Acerca del Mirador»: un cuadro con «Aceptar» (antes, solo
 * la barra de abajo), con la línea de los derechos de todos (acerca64.h) */

static void acerca(void)
{
	int an = ui_esc(600), y = ui_esc(16), n = 1;
	const char *p;

	h64_acerca_texto(acerca_txt, sizeof acerca_txt, "Mirador",
			 "Ver las fotos: JPEG, PNG, GIF, BMP, TGA, PSD, PNM, WebP, AVIF y HEIC;\n"
			 "la galería, el pase de diapositivas, el zoom y los datos de la foto.",
			 "Las fotos HEIC, con el ayudante DE265 y libde265 (LGPL-3.0).");
	for (p = acerca_txt; *p; p++)
		n += *p == '\n';
	memset(CA, 0, sizeof CA);
	memset(&QA, 0, sizeof QA);
	CA[0].tipo = UC_TEXTO;
	CA[0].id = 1;
	CA[0].x = ui_esc(16);
	CA[0].y = y;
	CA[0].an = an - ui_esc(32);
	CA[0].al = n * lz_ui_alto();
	CA[0].rotulo = acerca_txt;
	y += CA[0].al + ui_esc(16);
	CA[1].tipo = UC_BOTON;
	CA[1].id = 10;
	CA[1].x = an - ui_esc(126);
	CA[1].y = y;
	CA[1].an = ui_esc(110);
	CA[1].rotulo = "&Aceptar";
	CA[1].principal = 1;
	CA[1].cancela = 1;
	QA.titulo = "Acerca del Mirador";
	QA.an = an;
	QA.al = y + ui_alto_control() + ui_esc(14);
	QA.c = CA;
	QA.n = 2;
	QA.foco = 1;
	QA.cerrado = -9999;
	QA.pulsado = -1;
	QA.menu_de = -1;
	QA.arrastra = -1;
	acerca_abierto = 1;
	dice("mirador: cuadro «Acerca del Mirador»: %s", H64_COPYRIGHT);
	sucio = 1;
}

static void cambia_letra(int mas)
{
	int p = hoy_letra_actual() + (mas ? 2 : -2);

	if (p < 12)
		p = 12;
	if (p > 24)
		p = 24;
	hoy_pon_letra(p);
	dice("mirador: letra %d", hoy_letra_actual());
	if (ajustada)
		calcula_ajuste();
	sucio = 1;
}

static void orden(int id)
{
	int x, y, an, al;

	area(&x, &y, &an, &al);
	ayuda_txt[0] = 0;
	switch (id) {
	case B_GALERIA:
		modo_galeria = !modo_galeria;
		if (modo_galeria) {
			gal_sel = actual >= 0 ? actual : (n_ent ? 0 : -1);
			if (gal_sel >= 0)
				gal_visible(gal_sel);
			dice("mirador: galería: %d %s, %d carpeta%s", n_fotos, n_fotos == 1 ? "imagen" : "imágenes", n_carpetas, n_carpetas == 1 ? "" : "s");
		} else if (!hay_imagen && gal_sel >= 0)
			abre_indice(gal_sel);
		titulo();
		break;
	case B_SUBIR: subir(); break;
	case B_ANTERIOR: otra(-1); break;
	case B_SIGUIENTE: otra(1); break;
	case B_ALEJA: pon_zoom(zoom_obj / 1.25, x + an / 2, y + al / 2, 1); break;
	case B_ACERCA: pon_zoom(zoom_obj * 1.25, x + an / 2, y + al / 2, 1); break;
	case B_AJUSTA: ajustada = 1; calcula_ajuste(); dice("mirador: ajustada (%d %%)", (int)(zoom * 100 + 0.5)); break;
	case B_UNO: pon_zoom(1, x + an / 2, y + al / 2, 1); break;
	case B_GIRA_I: gira(-1); if (ajustada) calcula_ajuste(); else limita(); break;
	case B_GIRA_D: gira(1); if (ajustada) calcula_ajuste(); else limita(); break;
	case B_DIAPOS: pon_diapos(!diapos); break;
	case B_COMPLETA: pon_completa(!completa); break;
	case B_INFO: ver_info = !ver_info; if (ajustada) calcula_ajuste(); else limita(); dice("mirador: datos %s", ver_info ? "sí" : "no"); break;
	case B_MENU: {
		int i;

		for (i = 0; i < NB; i++)
			if (bot[i].id == B_MENU)
				abre_menu(bot[i].x, bot[i].y + bot[i].al);
		break;
	}
	}
	estado_botones();
	sucio = 1;
}

static void elige_menu(int op)
{
	switch (op) {
	case 0: orden(B_GALERIA); break;
	case 1: orden(B_DIAPOS); break;
	case 2: orden(B_COMPLETA); break;
	case 3: orden(B_INFO); break;
	case 4: ver_tira = !ver_tira; if (ajustada) calcula_ajuste(); break;
	case 6: orden(B_GIRA_D); break;
	case 7: orden(B_GIRA_I); break;
	case 9:
		hoy_pon_tema(ui_t->oscuro ? TEMA_HOY_CLARO : TEMA_HOY_OSCURO);
		dice("mirador: tema %s", ui_t->oscuro ? "oscuro" : "claro");
		break;
	case 10: cambia_letra(1); break;
	case 11: cambia_letra(0); break;
	case 13: acerca(); break;
	}
	sucio = 1;
}

/* ---- las teclas ---- */
static void tecla(u32 k, int mods)
{
	int x, y, an, al;

	area(&x, &y, &an, &al);
	ayuda_txt[0] = 0;
	if (k == SO_ESC) {
		if (diapos)
			pon_diapos(0);
		else if (completa)
			pon_completa(0);
		else if (ver_info)
			orden(B_INFO);
		sucio = 1;
		return;
	}
	if (k == SO_T_F5) {
		orden(B_DIAPOS);
		return;
	}
	if (k == SO_T_F11) {
		orden(B_COMPLETA);
		return;
	}
	if (k == SO_T_F1) {
		acerca();
		return;
	}
	if (modo_galeria) {
		int cols, ca, cl, x0, y0, alto;

		gal_medidas(&cols, &ca, &cl, &x0, &y0, &alto);
		if (gal_sel < 0 && n_ent)
			gal_sel = 0;
		switch (k) {
		case SO_T_IZQUIERDA: if (gal_sel > 0) gal_sel--; break;
		case SO_T_DERECHA: if (gal_sel + 1 < n_ent) gal_sel++; break;
		case SO_T_ARRIBA: if (gal_sel >= cols) gal_sel -= cols; break;
		case SO_T_ABAJO: if (gal_sel + cols < n_ent) gal_sel += cols; else if (n_ent) gal_sel = n_ent - 1; break;
		case SO_T_INICIO: gal_sel = 0; break;
		case SO_T_FIN: gal_sel = n_ent - 1; break;
		case SO_T_RE_PAG: gal_sel -= cols * 3; if (gal_sel < 0) gal_sel = 0; break;
		case SO_T_AV_PAG: gal_sel += cols * 3; if (gal_sel >= n_ent) gal_sel = n_ent - 1; break;
		case SO_INTRO: abre_indice(gal_sel); return;
		case SO_RETROCESO: subir(); return;
		case 'g': case 'G': orden(B_GALERIA); return;
		}
		if (gal_sel >= 0)
			gal_visible(gal_sel);
		sucio = 1;
		return;
	}
	switch (k) {
	case SO_T_IZQUIERDA: case SO_T_RE_PAG: otra(-1); break;
	case SO_T_DERECHA: case SO_T_AV_PAG: otra(1); break;
	case ' ':
		if (diapos) {
			diapo_pausa = !diapo_pausa;
			t_diapo = ms_ahora() + DIAPO_MS;
			dice("mirador: diapositivas %s", diapo_pausa ? "en pausa" : "siguen");
		} else
			otra(1);
		break;
	case SO_T_INICIO: { int i; for (i = 0; i < n_ent && ent[i].carpeta; i++) ; abre_indice(i); break; }
	case SO_T_FIN: abre_indice(n_ent - 1); break;
	case '+': orden(B_ACERCA); break;
	case '-': orden(B_ALEJA); break;
	case '1': orden(B_UNO); break;
	case 'a': case 'A': case '0': orden(B_AJUSTA); break;
	case 'r': orden(B_GIRA_D); break;
	case 'R': orden(B_GIRA_I); break;
	case 'i': case 'I': orden(B_INFO); break;
	case 'g': case 'G': case SO_RETROCESO: orden(B_GALERIA); break;
	case 'f': case 'F': case SO_INTRO: orden(B_COMPLETA); break;
	case SO_T_ARRIBA: vy -= 60 / zoom; limita(); break;
	case SO_T_ABAJO: vy += 60 / zoom; limita(); break;
	}
	(void)mods;
	sucio = 1;
}

static void raton(const so_suceso *s)
{
	int x, y, an, al, b;

	area(&x, &y, &an, &al);
	switch (s->clase) {
	case SO_MUEVE:
		if (arrastrando && hay_imagen && !modo_galeria) {
			vx = avx0 - (s->x - ax0) / zoom;
			vy = avy0 - (s->y - ay0) / zoom;
			ajustada = 0;
			limita();
			sucio = 1;
			break;
		}
		b = completa ? -1 : boton_en(s->x, s->y);
		if (b != encima) {
			encima = b;
			snprintf(ayuda_txt, sizeof ayuda_txt, "%s", b >= 0 ? bot[b].ayuda : "");
			sucio = 1;
		}
		break;
	case SO_SALE:
		if (encima >= 0) {
			encima = -1;
			ayuda_txt[0] = 0;
			sucio = 1;
		}
		break;
	case SO_BAJA:
		b = completa ? -1 : boton_en(s->x, s->y);
		if (b >= 0 && !bot[b].apagado) {
			pulsado = b;
			sucio = 1;
			break;
		}
		if (modo_galeria) {
			int i = galeria_en(s->x, s->y);

			if (i >= 0) {
				gal_sel = i;
				if (s->veces >= 2)
					abre_indice(i);
				sucio = 1;
			}
			break;
		}
		{
			int i = tira_en(s->x, s->y);

			if (i >= 0) {
				abre_indice(i);
				break;
			}
		}
		if (s->x >= x && s->x < x + an && s->y >= y && s->y < y + al) {
			if (s->veces >= 2) {
				orden(B_COMPLETA);
				break;
			}
			if (s->botones & SO_BOTON_DER) {
				abre_menu(s->x, s->y);
				break;
			}
			arrastrando = 1;
			ax0 = s->x;
			ay0 = s->y;
			avx0 = vx;
			avy0 = vy;
		}
		break;
	case SO_SUBE:
		if (pulsado >= 0) {
			int p = pulsado;

			pulsado = -1;
			if (boton_en(s->x, s->y) == p)
				orden(bot[p].id);
			sucio = 1;
		}
		arrastrando = 0;
		break;
	case SO_RUEDA:
		if (modo_galeria) {
			gal_primera_fila -= s->pasos;
			if (gal_primera_fila < 0)
				gal_primera_fila = 0;
			sucio = 1;
		} else if (hay_imagen && s->y >= y && s->y < y + al) {
			double f = pow(1.2, s->pasos);

			pon_zoom(zoom_obj * f, s->x, s->y, 1);
		}
		break;
	}
}

/* ------------------------------------------------------------ el principio */
static const char *arg(const char *s, char *d, size_t cabe)
{
	size_t k = 0;

	while (*s == ' ')
		s++;
	if (*s == '"') {
		s++;
		while (*s && *s != '"') {
			if (k + 1 < cabe)
				d[k++] = *s;
			s++;
		}
		if (*s)
			s++;
	} else
		while (*s && *s != ' ') {
			if (k + 1 < cabe)
				d[k++] = *s;
			s++;
		}
	d[k] = 0;
	return s;
}

int ofi_principal(const char *args)
{
	char a[2000], uno[900], que[900] = "";
	const char *p;
	pthread_t hilo;
	int pa, pl, i;
	struct stat st;

	hoy_inicia("mirador");
	so_argumentos(a, sizeof a);
	if (args && args[0])
		snprintf(a, sizeof a, "%s", args);
	for (p = a; *(p = arg(p, uno, sizeof uno)) || uno[0];) {
		if (!strcmp(uno, "--oscuro"))
			ui_tema_pon(TEMA_HOY_OSCURO);
		else if (!strcmp(uno, "--claro"))
			ui_tema_pon(TEMA_HOY_CLARO);
		else if (!strcmp(uno, "--galeria"))
			modo_galeria = 1;
		else if (!strcmp(uno, "--datos"))
			ver_info = 1;
		else if (!strcmp(uno, "--sin-animacion"))
			sin_animacion = 1;
		else if (!strcmp(uno, "--espera"))
			espera_minis = 1;
		else if (!strcmp(uno, "--contraste")) {
			/* (las pruebas) el contraste de lo que pinta el Mirador con los
			 * colores del tema, en los dos: el texto 4,5:1 y lo demás 3:1 */
			int t, malos = 0;

			for (t = TEMA_HOY_CLARO; t <= TEMA_HOY_OSCURO; t++) {
				struct { const char *que; u32 a, b; int min; } par[] = {
					{ "el texto de la barra", ui_temas[t].tinta, ui_temas[t].fondo, 450 },
					{ "el texto de los datos", ui_temas[t].tinta, ui_temas[t].fondo2, 450 },
					{ "el texto apagado de los datos", ui_temas[t].tinta_gris, ui_temas[t].fondo2, 450 },
					{ "el nombre en la galería", ui_temas[t].tinta, ui_temas[t].mesa, 450 },
					{ "el marco de lo elegido (galería)", ui_temas[t].acento, ui_temas[t].mesa, 300 },
					{ "el marco de lo elegido (tira)", ui_temas[t].acento, ui_temas[t].fondo2, 300 },
					{ "la raya de lo encendido", ui_temas[t].acento, ui_temas[t].pulsado, 300 },
					{ "un icono de la barra", ui_temas[t].tinta, ui_temas[t].pulsado, 300 },
					{ "una miniatura que falta", ui_temas[t].raya_fuerte, ui_temas[t].fondo2, 300 },
				};
				unsigned k;

				for (k = 0; k < sizeof par / sizeof par[0]; k++) {
					int c = ui_contraste(par[k].a, par[k].b);

					dice("mirador: contraste %s, %s: %d,%02d:1 (%s)", ui_temas[t].oscuro ? "oscuro" : "claro", par[k].que, c / 100, c % 100,
					     c >= par[k].min ? "bien" : "MAL");
					malos += c < par[k].min;
				}
			}
			dice("mirador: contraste: %d mal", malos);
			return malos ? 1 : 0;
		}
		else if (uno[0])
			snprintf(que, sizeof que, "%s", uno);
		if (!*p)
			break;
	}
	if (ui_tema_cual() == TEMA_CLASICO)
		ui_tema_pon(TEMA_HOY_CLARO);	/* (el Mirador no tiene aspecto clásico) */
	dice("mirador: tema %s, letra %d", ui_t->oscuro ? "oscuro" : "claro", hoy_letra_actual());
	so_pantalla(&pa, &pl);
	AN = pa * 4 / 5;
	AL = pl * 4 / 5;
	if (AN < 640)
		AN = pa;
	if (AL < 420)
		AL = pl;
	if (!(V = so_ventana("Mirador", AN, AL))) {
		dice("mirador: no se puede abrir la ventana");
		return 1;
	}
	/* (maximizada, como Pluma: el tamaño de verdad llega con SO_TAMANO) */
	so_maximiza(V);
	hilo_vivo = !pthread_create(&hilo, NULL, hilo_minis, NULL);
	/* ¿una foto o una carpeta? */
	if (!que[0]) {
		const char *h = getenv("HOME");

		snprintf(que, sizeof que, "%s", h && h[0] ? h : "/");
		modo_galeria = 1;
	}
	while (strlen(que) > 1 && que[strlen(que) - 1] == '/')
		que[strlen(que) - 1] = 0;
	if (!stat(que, &st) && S_ISDIR(st.st_mode)) {
		lee_carpeta(que);
		modo_galeria = 1;
		gal_sel = n_ent ? 0 : -1;
	} else {
		char c[900], *q;
		const char *nom;

		snprintf(c, sizeof c, "%s", que);
		q = strrchr(c, '/');
		nom = q ? q + 1 : que;
		if (q == c)
			c[1] = 0;
		else if (q)
			*q = 0;
		else
			snprintf(c, sizeof c, ".");
		lee_carpeta(c);
		for (i = 0; i < n_ent; i++)
			if (!strcmp(ent[i].nombre, nom))
				break;
		if (i < n_ent && !modo_galeria)
			abre_indice(i);
		else if (!modo_galeria) {
			carga(que);
			ajustada = 1;
			calcula_ajuste();
		}
	}
	titulo();
	estado_botones();
	for (;;) {
		so_suceso s;
		u32 plazo = 1000000, ahora = ms_ahora();
		int hay;

		/* lo que hace falta pintar */
		if (anim_zoom) {
			paso_zoom();
			sucio = 1;
		}
		if (nuevas) {
			nuevas = 0;
			sucio = 1;
		}
		if (diapos && !diapo_pausa && (int)(ahora - t_diapo) >= 0)
			siguiente_diapo();
		if (hay_imagen && n_cuadros > 1 && (int)(ahora - t_cuadro) >= 0 && !modo_galeria) {
			cuadro = (cuadro + 1) % n_cuadros;
			t_cuadro = ahora + (u32)(im.ms[cuadro] > 0 ? im.ms[cuadro] : 100);
			sucio = 1;
		}
		if (sucio || t_fundido) {
			estado_botones();
			pinta_todo();
		}
		/* cuánto esperar */
		if (anim_zoom || t_fundido)
			plazo = 16;
		if (diapos && !diapo_pausa) {
			u32 d = (int)(t_diapo - ahora) > 0 ? t_diapo - ahora : 0;

			if (d < plazo)
				plazo = d;
		}
		if (hay_imagen && n_cuadros > 1 && !modo_galeria) {
			u32 d = (int)(t_cuadro - ahora) > 0 ? t_cuadro - ahora : 0;

			if (d < plazo)
				plazo = d;
		}
		if (por_hacer > 0 && plazo > 120)
			plazo = 120;
		if (espera_minis && por_hacer > 0) {
			int k;

			for (k = 0; k < 3000 && por_hacer > 0; k++)
				usleep(10000);
			continue;
		}
		hay = so_lee_suceso_plazo(V, &s, plazo ? plazo : 1);
		if (!hay)
			continue;
		/* [h64-acerca-de] con «Acerca del Mirador» abierto, todo es suyo
		 * (salvo cerrar la ventana y el tamaño) */
		if (acerca_abierto && s.clase != SO_CERRAR && s.clase != SO_TAMANO) {
			if (ui_cuadro_suceso(&QA, V, &s))
				sucio = 1;
			if (QA.cerrado != -9999) {
				acerca_abierto = 0;
				dice("mirador: cuadro «Acerca del Mirador» cerrado");
				sucio = 1;
			}
			continue;
		}
		switch (s.clase) {
		case SO_CERRAR:
			dice("mirador: adiós");
			so_cierra_ventana(V);
			return 0;
		case SO_TAMANO:
			visto_tamano = 1;
			AN = s.x;
			AL = s.y;
			if (ajustada)
				calcula_ajuste();
			else
				limita();
			sucio = 1;
			break;
		case SO_TECLA:
			tecla(s.tecla, s.mods);
			break;
		case SO_MENU:
			if (s.etiqueta == ETIQ_MENU && s.opcion >= 0)
				elige_menu(s.opcion);
			break;
		case SO_FOCO:
			sucio = 1;
			break;
		default:
			raton(&s);
		}
	}
}
