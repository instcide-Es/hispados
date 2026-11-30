/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/ventanas/captura_v.c - Hispa-64: la captura de
 * pantalla en VENTANAS (docs/64/HISPA-64.md, «La captura de pantalla»):
 *  - Impr Pant, la pantalla entera; Alt+Impr Pant, la ventana activa (con
 *    su marco); Mayús+Impr Pant, una zona: la pantalla se queda quieta y
 *    más oscura, la zona se elige arrastrando con el ratón (se ve clara, con
 *    un borde de trazos blancos y negros, que se ve sobre cualquier fondo, y
 *    lo que mide escrito), Esc no hace nada e Intro se lleva la pantalla
 *    entera;
 *  - lo capturado (sin el puntero) va a una memoria compartida
 *    (/dev/shm/hispa-captura-N: «HCA1», el ancho, el alto y los puntos) y
 *    VENTANAS arranca CAPTURA (como el usuario que ha entrado), que hace el
 *    PNG, lo guarda en su casa (Imágenes), lo pone en el portapapeles de
 *    imágenes y avisa (una notificación). La memoria se suelta al minuto.
 * Lo que pasa lo dice por la salida («VENTANAS: captura ...»).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "so.h"
#include "texto.h"
#include "lienzo.h"
#include "captura_v.h"

#define MAGIA_CAPTURA 0x31414348u	/* «HCA1» */
#define N_PEND 8

static const u32 *atras;
static int PASO, AN, AL;
static void (*dana_)(int, int, int, int);
static void (*compone_)(void);
static void (*lanza_)(const char *);
static int eligiendo;			/* la zona */
static u32 *quieta;			/* la pantalla, quieta mientras se elige */
static int pulsado, x0_, y0_, x1_, y1_;
static int sin_puntero;
static int n_capturas;
static struct {
	char nombre[48];
	time_t hasta;
} pend[N_PEND];

static void di(const char *f, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void di(const char *f, ...)
{
	va_list a;

	va_start(a, f);
	fputs("VENTANAS: ", stdout);
	vprintf(f, a);
	fputs("\n", stdout);
	fflush(stdout);
	va_end(a);
}

void captura_inicia(const u32 *at, int paso, int an, int al, void (*dana)(int, int, int, int), void (*compone)(void),
		    void (*lanza)(const char *))
{
	atras = at;
	PASO = paso;
	AN = an;
	AL = al;
	dana_ = dana;
	compone_ = compone;
	lanza_ = lanza;
}

int captura_sin_puntero(void)
{
	return sin_puntero;
}

int captura_activa(void)
{
	return eligiendo;
}

/* lo de la pantalla (o de la quieta) de (x, y, an, al), a la memoria
 * compartida, y CAPTURA */
static void guarda(const u32 *de, int paso, int x, int y, int an, int al, const char *que)
{
	char nombre[48], arg[80];
	int fd, f, k;
	size_t largo;
	u32 *m;

	if (x < 0) an += x, x = 0;
	if (y < 0) al += y, y = 0;
	if (x + an > AN) an = AN - x;
	if (y + al > AL) al = AL - y;
	if (an < 1 || al < 1) {
		di("captura: nada que capturar");
		return;
	}
	if (access("/CAPTURA", X_OK) && access("/CAPTURA", F_OK)) {
		di("captura: no está CAPTURA en la unidad");
		return;
	}
	n_capturas++;
	fmt(nombre, sizeof nombre, "/hispa-captura-%d-%d", (int)getpid(), n_capturas);
	largo = 16 + (size_t)an * (size_t)al * 4;
	fd = shm_open(nombre, O_CREAT | O_EXCL | O_RDWR, 0644);
	if (fd < 0 || ftruncate(fd, (off_t)largo)) {
		di("captura: no se puede hacer %s (%s)", nombre, strerror(errno));
		if (fd >= 0)
			close(fd), shm_unlink(nombre);
		return;
	}
	m = mmap(0, largo, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (m == MAP_FAILED) {
		shm_unlink(nombre);
		return;
	}
	m[0] = MAGIA_CAPTURA;
	m[1] = (u32)an;
	m[2] = (u32)al;
	m[3] = 0;
	for (f = 0; f < al; f++)
		memcpy(m + 4 + (size_t)f * an, de + (size_t)(y + f) * paso + x, (size_t)an * 4);
	munmap(m, largo);
	/* (se suelta al minuto, la haya guardado CAPTURA o no) */
	for (k = 0; k < N_PEND && pend[k].nombre[0]; k++)
		;
	if (k == N_PEND) {
		shm_unlink(pend[0].nombre);
		memmove(&pend[0], &pend[1], sizeof pend[0] * (N_PEND - 1));
		k = N_PEND - 1;
	}
	copia(pend[k].nombre, nombre, sizeof pend[k].nombre);
	pend[k].hasta = time(NULL) + 60;
	di("captura: %s de %dx%d en (%d, %d), en %s", que, an, al, x, y, nombre);
	fmt(arg, sizeof arg, "/CAPTURA=%s", nombre + 1);
	lanza_(arg);
}

void captura_mira(void)
{
	int k;
	time_t t;

	if (!pend[0].nombre[0])
		return;
	t = time(NULL);
	for (k = 0; k < N_PEND; k++)
		if (pend[k].nombre[0] && t >= pend[k].hasta) {
			shm_unlink(pend[k].nombre);
			pend[k].nombre[0] = 0;
		}
	/* (los que quedan, al principio) */
	for (k = 0; k + 1 < N_PEND; k++)
		if (!pend[k].nombre[0] && pend[k + 1].nombre[0]) {
			pend[k] = pend[k + 1];
			pend[k + 1].nombre[0] = 0;
		}
}

/* lo de la pantalla sin el puntero: se vuelve a componer sin él */
static void sin_el_puntero(void)
{
	sin_puntero = 1;
	dana_(0, 0, AN, AL);
	compone_();
	sin_puntero = 0;
}

void captura_tecla(int modo, int x, int y, int an, int al)
{
	if (eligiendo)
		return;
	if (modo == 2) {
		size_t l = (size_t)AN * AL * 4;
		int f;

		sin_el_puntero();
		quieta = malloc(l);
		if (!quieta)
			return;
		for (f = 0; f < AL; f++)
			memcpy(quieta + (size_t)f * AN, atras + (size_t)f * PASO, (size_t)AN * 4);
		eligiendo = 1;
		pulsado = 0;
		x0_ = y0_ = x1_ = y1_ = 0;
		di("captura: elegir una zona (arrastrando con el ratón; Esc no hace nada, Intro toda la pantalla)");
		dana_(0, 0, AN, AL);
		return;
	}
	sin_el_puntero();
	if (modo == 1)
		guarda(atras, PASO, x, y, an, al, "la ventana");
	else
		guarda(atras, PASO, 0, 0, AN, AL, "la pantalla");
	dana_(0, 0, AN, AL);
}

static void acaba(int guardar)
{
	int x = x0_ < x1_ ? x0_ : x1_, y = y0_ < y1_ ? y0_ : y1_;
	int an = abs(x1_ - x0_), al = abs(y1_ - y0_);

	eligiendo = 0;
	if (guardar == 2)
		guarda(quieta, AN, 0, 0, AN, AL, "la pantalla");
	else if (guardar && an >= 2 && al >= 2)
		guarda(quieta, AN, x, y, an, al, "una zona");
	else
		di("captura: no se hace");
	free(quieta);
	quieta = NULL;
	dana_(0, 0, AN, AL);
}

int captura_pulsa(int x, int y)
{
	if (!eligiendo)
		return 0;
	pulsado = 1;
	x0_ = x1_ = x;
	y0_ = y1_ = y;
	return 1;
}

int captura_mueve(int x, int y)
{
	int ax, ay, bx, by;

	if (!eligiendo)
		return 0;
	if (!pulsado)
		return 1;
	/* lo de antes y lo de ahora (con el rótulo de lo que mide) */
	ax = x0_ < x1_ ? x0_ : x1_, ay = y0_ < y1_ ? y0_ : y1_;
	bx = x0_ > x1_ ? x0_ : x1_, by = y0_ > y1_ ? y0_ : y1_;
	dana_(ax - 4, ay - 40, bx - ax + 200, by - ay + 50);
	x1_ = x;
	y1_ = y;
	ax = x0_ < x1_ ? x0_ : x1_, ay = y0_ < y1_ ? y0_ : y1_;
	bx = x0_ > x1_ ? x0_ : x1_, by = y0_ > y1_ ? y0_ : y1_;
	dana_(ax - 4, ay - 40, bx - ax + 200, by - ay + 50);
	return 1;
}

int captura_suelta(int x, int y)
{
	if (!eligiendo)
		return 0;
	if (!pulsado)
		return 1;
	x1_ = x;
	y1_ = y;
	pulsado = 0;
	acaba(1);
	return 1;
}

int captura_letra(unsigned u)
{
	if (!eligiendo)
		return 0;
	if (u == 27)
		acaba(0);
	else if (u == 13)
		acaba(2);
	return 1;
}

void captura_pinta(lienzo *l)
{
	int x, y, an, al, f, k;
	char t[40];

	if (!eligiendo || !quieta)
		return;
	x = x0_ < x1_ ? x0_ : x1_;
	y = y0_ < y1_ ? y0_ : y1_;
	an = abs(x1_ - x0_);
	al = abs(y1_ - y0_);
	/* la pantalla quieta, más oscura; la zona, como es */
	for (f = l->ry0; f < l->ry1; f++)
		for (k = l->rx0; k < l->rx1; k++) {
			u32 c = quieta[(size_t)f * AN + k];

			if (!(pulsado && k >= x && k < x + an && f >= y && f < y + al))
				c = (c >> 1) & 0x7F7F7F;
			l->p[(size_t)f * l->paso + k] = c;
		}
	if (!pulsado) {
		const char *m = "Arrastre para elegir la zona · Intro: toda la pantalla · Esc: nada";
		int w = lz_ui_ancho(m) + 32;

		lz_redondeado(l, (AN - w) / 2, 24, w, 40, 8, 0x1A212B);
		lz_marco_redondeado(l, (AN - w) / 2, 24, w, 40, 8, 0xFFFFFF);
		lz_ui(l, (AN - w) / 2 + 16, 24 + 26, m, 0xFFFFFF);
		return;
	}
	/* el borde, a trazos blancos y negros (se ve sobre todo) */
	for (k = 0; k < an; k++) {
		u32 c = (k / 6) & 1 ? 0x000000 : 0xFFFFFF;

		lz_punto(l, x + k, y, c), lz_punto(l, x + k, y - 1, c ^ 0xFFFFFF);
		lz_punto(l, x + k, y + al, c), lz_punto(l, x + k, y + al + 1, c ^ 0xFFFFFF);
	}
	for (k = 0; k < al; k++) {
		u32 c = (k / 6) & 1 ? 0x000000 : 0xFFFFFF;

		lz_punto(l, x, y + k, c), lz_punto(l, x - 1, y + k, c ^ 0xFFFFFF);
		lz_punto(l, x + an, y + k, c), lz_punto(l, x + an + 1, y + k, c ^ 0xFFFFFF);
	}
	/* lo que mide */
	fmt(t, sizeof t, "%d × %d", an, al);
	{
		int w = lz_ui_ancho_negrita(t) + 16, ty = y > 34 ? y - 32 : y + al + 6;

		lz_redondeado(l, x, ty, w, 26, 6, 0x1A212B);
		lz_ui_negrita(l, x + 8, ty + 18, t, 0xFFFFFF);
	}
}
