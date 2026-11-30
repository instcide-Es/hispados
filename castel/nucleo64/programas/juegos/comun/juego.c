/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/comun/juego.c - Hispa-64, los juegos: lo común
 * (juego.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sched.h>
#include "juego.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

/* ---- la letra ---- */
static unsigned char *ttf;
static stbtt_fontinfo fuente;
static int hay_letra = -1;

static unsigned char *lee(const char *r)
{
	FILE *f = fopen(r, "rb");
	long n;
	unsigned char *d;

	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	d = n > 0 ? malloc((size_t)n) : NULL;
	if (d && fread(d, 1, (size_t)n, f) != (size_t)n) {
		free(d);
		d = NULL;
	}
	fclose(f);
	return d;
}

int jg_letra(void)
{
	static const char *const sitio[] = { "/JUEGOS.TTF", "/DEJAVU.TTF", NULL };
	int i;

	if (hay_letra >= 0)
		return hay_letra;
	hay_letra = 0;
	for (i = 0; sitio[i] && !ttf; i++)
		ttf = lee(sitio[i]);
	if (ttf && stbtt_InitFont(&fuente, ttf, stbtt_GetFontOffsetForIndex(ttf, 0)))
		hay_letra = 1;
	return hay_letra;
}

/* una letra ya hecha (las de 32 a 255 y unas pocas más, por alto) */
typedef struct {
	uint32_t u;
	int alto;
	int an, al, dx, dy, avance;
	unsigned char *px;
} glifo;
#define N_GLIFOS 512
static glifo cache[N_GLIFOS];

static glifo *da_glifo(uint32_t u, int alto)
{
	unsigned h = (u * 31u + (unsigned)alto) % N_GLIFOS;
	glifo *g = &cache[h];
	float esc;
	int av, lsb;

	if (g->px && g->u == u && g->alto == alto)
		return g;
	free(g->px);
	memset(g, 0, sizeof *g);
	g->u = u;
	g->alto = alto;
	esc = stbtt_ScaleForPixelHeight(&fuente, (float)alto);
	g->px = stbtt_GetCodepointBitmap(&fuente, 0, esc, (int)u, &g->an, &g->al, &g->dx, &g->dy);
	stbtt_GetCodepointHMetrics(&fuente, (int)u, &av, &lsb);
	g->avance = (int)(av * esc + 0.5f);
	if (!g->px)
		g->px = calloc(1, 1);
	return g;
}

static uint32_t sig_utf8(const char **p)
{
	const unsigned char *s = (const unsigned char *)*p;
	uint32_t u = *s++;

	if (u >= 0xF0 && s[0] && s[1] && s[2]) { u = ((u & 7) << 18) | ((s[0] & 63u) << 12) | ((s[1] & 63u) << 6) | (s[2] & 63u); s += 3; }
	else if (u >= 0xE0 && s[0] && s[1]) { u = ((u & 15) << 12) | ((s[0] & 63u) << 6) | (s[1] & 63u); s += 2; }
	else if (u >= 0xC0 && s[0]) { u = ((u & 31) << 6) | (s[0] & 63u); s++; }
	*p = (const char *)s;
	return u;
}

int jg_ancho(int alto, const char *t)
{
	int x = 0;

	if (jg_letra() <= 0)
		return 0;
	while (*t)
		x += da_glifo(sig_utf8(&t), alto)->avance;
	return x;
}

int jg_texto(SDL_Surface *s, int x, int y, int alto, Uint32 color, const char *t)
{
	int x0 = x;

	if (jg_letra() <= 0 || !s)
		return 0;
	while (*t) {
		glifo *g = da_glifo(sig_utf8(&t), alto);
		int f, c;

		for (f = 0; f < g->al; f++) {
			int py = y + g->dy + f;
			uint32_t *fila;

			if (py < 0 || py >= s->h)
				continue;
			fila = (uint32_t *)((uint8_t *)s->pixels + (size_t)py * (size_t)s->pitch);
			for (c = 0; c < g->an; c++) {
				int px = x + g->dx + c, a = g->px[f * g->an + c];
				uint32_t d;

				if (!a || px < 0 || px >= s->w)
					continue;
				d = fila[px];
				fila[px] = (((((color >> 16) & 255) * (unsigned)a + ((d >> 16) & 255) * (255u - (unsigned)a)) / 255) << 16)
					 | (((((color >> 8) & 255) * (unsigned)a + ((d >> 8) & 255) * (255u - (unsigned)a)) / 255) << 8)
					 | (((color & 255) * (unsigned)a + (d & 255) * (255u - (unsigned)a)) / 255);
			}
		}
		x += g->avance;
	}
	return x - x0;
}

void jg_rect(SDL_Surface *s, int x, int y, int an, int al, Uint32 color)
{
	SDL_Rect r = { x, y, an, al };

	SDL_FillRect(s, &r, color);
}

/* ---- escalar ---- */
void jg_escala(SDL_Surface *s, int x, int y, const uint32_t *px, int an, int al, int e)
{
	int f, c, k, x0 = 0, x1 = an, ancho;

	if (e < 1)
		e = 1;
	/* (recortado a la superficie, por columnas de la imagen) */
	if (x < 0)
		x0 = (-x + e - 1) / e;
	if (x + an * e > s->w)
		x1 = (s->w - x) / e;
	if (x1 <= x0)
		return;
	ancho = (x1 - x0) * e;
	for (f = 0; f < al; f++) {
		const uint32_t *o = px + (size_t)f * (size_t)an;
		uint32_t *d;
		int py = y + f * e;

		if (py + e <= 0 || py >= s->h)
			continue;
		if (py < 0 || py + e > s->h) {
			/* (la fila partida por el borde: punto a punto) */
			for (k = 0; k < e; k++) {
				if (py + k < 0 || py + k >= s->h)
					continue;
				d = (uint32_t *)((uint8_t *)s->pixels + (size_t)(py + k) * (size_t)s->pitch) + x + x0 * e;
				for (c = x0; c < x1; c++) {
					int j;

					for (j = 0; j < e; j++)
						*d++ = o[c];
				}
			}
			continue;
		}
		d = (uint32_t *)((uint8_t *)s->pixels + (size_t)py * (size_t)s->pitch) + x + x0 * e;
		if (e == 1) {
			memcpy(d, o + x0, (size_t)ancho * 4);
		} else if (e == 2) {
			uint32_t *q = d;

			for (c = x0; c < x1; c++) {
				q[0] = q[1] = o[c];
				q += 2;
			}
		} else if (e == 3) {
			uint32_t *q = d;

			for (c = x0; c < x1; c++) {
				q[0] = q[1] = q[2] = o[c];
				q += 3;
			}
		} else {
			uint32_t *q = d;

			for (c = x0; c < x1; c++) {
				int j;

				for (j = 0; j < e; j++)
					*q++ = o[c];
			}
		}
		/* las otras e - 1 filas, copiando la hecha */
		for (k = 1; k < e; k++)
			memcpy((uint8_t *)d + (size_t)k * (size_t)s->pitch, d, (size_t)ancho * 4);
	}
}

/* ---- los mandos ---- */
static SDL_GameController *gc[JG_MAX_JUGADORES];
static SDL_Joystick *jo[JG_MAX_JUGADORES];

void jg_mandos_abre(void)
{
	int i, n = SDL_NumJoysticks(), j;

	for (i = 0; i < n; i++) {
		SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
		int ya = 0;

		for (j = 0; j < JG_MAX_JUGADORES; j++)
			if ((gc[j] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc[j])) == id) || (jo[j] && SDL_JoystickInstanceID(jo[j]) == id))
				ya = 1;
		if (ya)
			continue;
		for (j = 0; j < JG_MAX_JUGADORES && (gc[j] || jo[j]); j++)
			;
		if (j >= JG_MAX_JUGADORES)
			break;
		if (SDL_IsGameController(i))
			gc[j] = SDL_GameControllerOpen(i);
		else
			jo[j] = SDL_JoystickOpen(i);
		fprintf(stderr, "%s: jugador %d: %s%s\n", "mandos", j + 1, SDL_JoystickNameForIndex(i), gc[j] ? "" : " (sin configurar: tal cual)");
	}
}

void jg_mandos_suceso(const SDL_Event *e)
{
	int j;

	if (e->type == SDL_CONTROLLERDEVICEADDED || e->type == SDL_JOYDEVICEADDED) {
		jg_mandos_abre();
	} else if (e->type == SDL_JOYDEVICEREMOVED) {
		for (j = 0; j < JG_MAX_JUGADORES; j++) {
			if (gc[j] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc[j])) == e->jdevice.which) {
				SDL_GameControllerClose(gc[j]);
				gc[j] = NULL;
			}
			if (jo[j] && SDL_JoystickInstanceID(jo[j]) == e->jdevice.which) {
				SDL_JoystickClose(jo[j]);
				jo[j] = NULL;
			}
		}
	}
}

int jg_hay_mando(int j)
{
	return j >= 0 && j < JG_MAX_JUGADORES && (gc[j] || jo[j]);
}

const char *jg_nombre_mando(int j)
{
	if (!jg_hay_mando(j))
		return "";
	return gc[j] ? SDL_GameControllerName(gc[j]) : SDL_JoystickName(jo[j]);
}

uint32_t jg_mando(int j)
{
	uint32_t b = 0;
	int i, x = 0, y = 0;

	if (j < 0 || j >= JG_MAX_JUGADORES)
		return 0;
	if (gc[j]) {
		for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX && i < 32; i++)
			if (SDL_GameControllerGetButton(gc[j], (SDL_GameControllerButton)i))
				b |= 1u << i;
		x = SDL_GameControllerGetAxis(gc[j], SDL_CONTROLLER_AXIS_LEFTX);
		y = SDL_GameControllerGetAxis(gc[j], SDL_CONTROLLER_AXIS_LEFTY);
	} else if (jo[j]) {
		/* tal cual: los cuatro primeros, A B X Y; el 5.º y el 6.º, Back y Start */
		static const int como[] = { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
					    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START };
		Uint8 h = SDL_JoystickNumHats(jo[j]) ? SDL_JoystickGetHat(jo[j], 0) : 0;

		for (i = 0; i < 6 && i < SDL_JoystickNumButtons(jo[j]); i++)
			if (SDL_JoystickGetButton(jo[j], i))
				b |= 1u << como[i];
		if (h & SDL_HAT_UP) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_UP;
		if (h & SDL_HAT_DOWN) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN;
		if (h & SDL_HAT_LEFT) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT;
		if (h & SDL_HAT_RIGHT) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
		if (SDL_JoystickNumAxes(jo[j]) >= 2) {
			x = SDL_JoystickGetAxis(jo[j], 0);
			y = SDL_JoystickGetAxis(jo[j], 1);
		}
	}
	/* la palanca izquierda también mueve */
	if (x < -16000) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT;
	if (x > 16000) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
	if (y < -16000) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_UP;
	if (y > 16000) b |= 1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN;
	return b;
}

/* ---- los cuadros por segundo ---- */
static const char *prog = "juego";
static double hz_cuenta = 60.0;
static uint64_t t_ant, t_seg;
static int en_seg, fps_ult, tarde_seg;
static uint64_t peor_seg;
static unsigned long total, tarde_total, segundos;
static uint64_t peor_total;
static int fps_min = 1 << 30, fps_max;

uint64_t jg_us(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}

void jg_espera_hasta(uint64_t us)
{
	uint64_t t = jg_us();

	if (us > t + 11000) {
		struct timespec d;
		uint64_t q = us - t - 11000;

		d.tv_sec = (time_t)(q / 1000000u);
		d.tv_nsec = (long)(q % 1000000u) * 1000;
		nanosleep(&d, NULL);
	}
	while (jg_us() < us)
		sched_yield();
}

void jg_cuenta_empieza(const char *programa, double hz)
{
	prog = programa;
	hz_cuenta = hz > 0 ? hz : 60.0;
	t_ant = t_seg = jg_us();
	en_seg = 0;
	tarde_seg = 0;
	peor_seg = 0;
}

void jg_cuadro(void)
{
	uint64_t t = jg_us(), d = t - t_ant;

	t_ant = t;
	en_seg++;
	total++;
	if (d > peor_seg)
		peor_seg = d;
	if (d > peor_total)
		peor_total = d;
	if ((double)d > 1.5e6 / hz_cuenta) {
		tarde_seg++;
		tarde_total++;
	}
	if (t - t_seg >= 1000000) {
		fps_ult = (int)((uint64_t)en_seg * 1000000u / (t - t_seg));
		segundos++;
		/* (el primer segundo, el de arrancar, no cuenta para el mínimo) */
		if (segundos > 1) {
			if (fps_ult < fps_min) fps_min = fps_ult;
			if (fps_ult > fps_max) fps_max = fps_ult;
		}
		fprintf(stderr, "%s: %d cuadros por segundo, el peor de %llu ms, %d tarde\n", prog, fps_ult,
			(unsigned long long)(peor_seg / 1000), tarde_seg);
		t_seg = t;
		en_seg = 0;
		tarde_seg = 0;
		peor_seg = 0;
	}
}

int jg_fps(void)
{
	return fps_ult;
}

void jg_cuenta_resumen(void)
{
	fprintf(stderr, "%s: en total, %lu cuadros en %lu s: de %d a %d por segundo, %lu tarde (más de 1,5 veces lo que toca), el peor de %llu ms\n",
		prog, total, segundos, segundos > 1 ? fps_min : fps_ult, fps_max ? fps_max : fps_ult, tarde_total, (unsigned long long)(peor_total / 1000));
}

/* ---- los pitidos ---- */
static SDL_AudioDeviceID dev_pitos;

int jg_sonido_abre(void)
{
	SDL_AudioSpec q, d;

	SDL_zero(q);
	q.freq = 48000;
	q.format = AUDIO_S16SYS;
	q.channels = 1;
	q.samples = 512;
	dev_pitos = SDL_OpenAudioDevice(NULL, 0, &q, &d, 0);
	if (!dev_pitos)
		return 0;
	SDL_PauseAudioDevice(dev_pitos, 0);
	return 1;
}

void jg_pita(int hz, int hz_fin, int ms, int vol)
{
	static int16_t m[48000];
	int n = 48 * ms, i;
	double fase = 0;

	if (!dev_pitos || n <= 0)
		return;
	if (n > 48000)
		n = 48000;
	/* (si ya hay mucho en la cola, este no: que no se atrase el sonido) */
	if (SDL_GetQueuedAudioSize(dev_pitos) > 48000 * 2 / 5)
		return;
	for (i = 0; i < n; i++) {
		double f = hz + (double)(hz_fin - hz) * i / n;
		int a = vol * 80;

		/* (los últimos 5 ms, bajando: sin chasquido) */
		if (n - i < 240)
			a = a * (n - i) / 240;
		m[i] = (int16_t)(fase < 0.5 ? a : -a);
		fase += f / 48000.0;
		if (fase >= 1)
			fase -= 1;
	}
	SDL_QueueAudio(dev_pitos, m, (Uint32)n * 2);
}

void jg_sonido_cierra(void)
{
	if (dev_pitos)
		SDL_CloseAudioDevice(dev_pitos);
	dev_pitos = 0;
}
