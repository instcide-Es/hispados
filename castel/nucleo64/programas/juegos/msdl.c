/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/msdl.c - Hispa-64, los juegos: MSDL, la prueba de
 * SDL 2 en Hispa-64 (en el escritorio: «escritorio mandosim juego=MSDL»):
 *  - los drivers: el vídeo «hispa64», el sonido «hispa64» y los mandos;
 *  - el renderer por software (rectángulos y una textura que se actualiza
 *    cada cuadro) a 60 cuadros por segundo: 4 s en la ventana y 4 s a
 *    pantalla completa, contando los cuadros por segundo y los que llegan
 *    tarde (más de 1,5 veces lo que toca, por el reloj del núcleo);
 *  - el sonido con la llamada de SDL (un la de 440 Hz, a 48 kHz) a la vez,
 *    con los cortes que cuente el driver (HISPA_SONIDO_CUENTA);
 *  - un mando simulado (el DualShock 4, por /dev/input/mandos: hace falta
 *    «mandosim»): SDL lo ve llegar como GameController, sus botones y ejes
 *    con los nombres de SDL (cruz = A, ...), y lo ve irse;
 *  - el teclado: dice cada tecla que llega («MSDL: tecla ...»), pulsada y
 *    soltada, y el texto (las pruebas las mandan con el monitor de QEMU
 *    al ver «MSDL: teclas, ahora»), durante 6 s.
 * Acaba con «MSDL: todo bien (N pruebas)» o los MAL. */
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "SDL.h"
#include "juego.h"
#include "mandos.h"

static int bien, mal;
#define MIRA(c, ...) do { if (c) bien++; else { mal++; fprintf(stderr, "MSDL: MAL: " __VA_ARGS__); fputc('\n', stderr); } } while (0)

static const uint8_t DS4[] = {
	0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35,
	0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, 0x09, 0x39, 0x15, 0x00, 0x25,
	0x07, 0x35, 0x00, 0x46, 0x3B, 0x01, 0x65, 0x14, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42, 0x65, 0x00,
	0x05, 0x09, 0x19, 0x01, 0x29, 0x0E, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0E, 0x81, 0x02,
	0x06, 0x00, 0xFF, 0x09, 0x20, 0x75, 0x06, 0x95, 0x01, 0x15, 0x00, 0x25, 0x7F, 0x81, 0x02, 0x05,
	0x01, 0x09, 0x33, 0x09, 0x34, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02,
	0x06, 0x00, 0xFF, 0x09, 0x21, 0x95, 0x36, 0x81, 0x02, 0xC0
};

static int ctl = -1;

static void ds4(int k, int lx, int cruceta, unsigned botones, int r2)
{
	struct hm_informe i;

	memset(&i, 0, sizeof i);
	i.k = (uint32_t)k;
	i.largo = 64;
	i.datos[0] = 1;
	i.datos[1] = (uint8_t)lx;
	i.datos[2] = i.datos[3] = i.datos[4] = 128;
	i.datos[5] = (uint8_t)((cruceta & 15) | ((botones & 15) << 4));
	i.datos[6] = (uint8_t)(botones >> 4);
	i.datos[7] = (uint8_t)((botones >> 12) & 3);
	i.datos[9] = (uint8_t)r2;
	ioctl(ctl, HM_INFORME, &i);
}

/* el la de 440 Hz, por la llamada de SDL (el hilo del sonido) */
static double fase;
static void suena(void *u, Uint8 *s, int n)
{
	int16_t *m = (int16_t *)s;
	int i;

	(void)u;
	for (i = 0; i < n / 2; i++) {
		m[i] = (int16_t)(6000 * sin(fase));
		fase += 2 * M_PI * 440.0 / 48000.0;
		if (fase > 2 * M_PI)
			fase -= 2 * M_PI;
	}
}

/* los sucesos: lo que dice, y lo que mira la prueba */
static int vistos_anadido, vistos_quitado, a_pulsado, a_soltado, eje_x_max, eje_rt_max, cruceta_der, teclas, letras;
static char texto[256];

static void sucesos(void)
{
	SDL_Event e;

	while (SDL_PollEvent(&e)) {
		switch (e.type) {
		case SDL_CONTROLLERDEVICEADDED:
			if (SDL_GameControllerOpen(e.cdevice.which)) {
				vistos_anadido++;
				fprintf(stderr, "MSDL: el mando llega: «%s» (GameController)\n", SDL_GameControllerNameForIndex(e.cdevice.which));
			}
			break;
		case SDL_CONTROLLERDEVICEREMOVED:
			vistos_quitado++;
			fprintf(stderr, "MSDL: el mando se va\n");
			break;
		case SDL_CONTROLLERBUTTONDOWN:
			fprintf(stderr, "MSDL: botón %s pulsado\n", SDL_GameControllerGetStringForButton(e.cbutton.button));
			if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) a_pulsado++;
			if (e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) cruceta_der++;
			break;
		case SDL_CONTROLLERBUTTONUP:
			if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) a_soltado++;
			break;
		case SDL_CONTROLLERAXISMOTION:
			if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX && e.caxis.value > eje_x_max) eje_x_max = e.caxis.value;
			if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT && e.caxis.value > eje_rt_max) eje_rt_max = e.caxis.value;
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
			teclas++;
			fprintf(stderr, "MSDL: tecla %s %s\n", SDL_GetScancodeName(e.key.keysym.scancode), e.type == SDL_KEYDOWN ? (e.key.repeat ? "repetida" : "pulsada") : "soltada");
			break;
		case SDL_TEXTINPUT:
			letras++;
			if (strlen(texto) + strlen(e.text.text) < sizeof texto)
				strcat(texto, e.text.text);
			break;
		}
	}
}

/* n segundos a 60 cuadros por segundo, pintando con el renderer */
static void corre(SDL_Renderer *r, SDL_Texture *t, int segundos, const char *donde)
{
	uint64_t t0 = jg_us(), sig = t0, periodo = 1000000 / 60;
	int n = 0, w, h;
	static uint32_t px[64 * 64];

	jg_cuenta_empieza("MSDL", 60.0);
	while (jg_us() - t0 < (uint64_t)segundos * 1000000u) {
		SDL_Rect q;
		int i;

		sucesos();
		SDL_GetRendererOutputSize(r, &w, &h);
		SDL_SetRenderDrawColor(r, 0, 160, 0, 255);	/* (el fondo: verde) */
		SDL_RenderClear(r);
		SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
		q.x = (n * 4) % (w > 80 ? w - 80 : 1);
		q.y = h / 3;
		q.w = 80;
		q.h = 80;
		SDL_RenderFillRect(r, &q);
		for (i = 0; i < 64 * 64; i++)
			px[i] = 0xFF000000u | (uint32_t)((i + n) & 255) << 16 | (uint32_t)(i & 63) << 2;
		SDL_UpdateTexture(t, NULL, px, 64 * 4);
		q.x = 20;
		q.y = 20;
		q.w = 128;
		q.h = 128;
		SDL_RenderCopy(r, t, NULL, &q);
		SDL_RenderPresent(r);
		jg_cuadro();
		n++;
		sig += periodo;
		if (jg_us() > sig + 100000)
			sig = jg_us();
		jg_espera_hasta(sig);
	}
	fprintf(stderr, "MSDL: %s, %dx%d: ", donde, w, h);
	jg_cuenta_resumen();
}

int main(void)
{
	SDL_Window *v;
	SDL_Renderer *r;
	SDL_Texture *t;
	SDL_AudioSpec q, d;
	SDL_AudioDeviceID au;
	int k = -1;

	setvbuf(stderr, NULL, _IOLBF, 0);
	setenv("HISPA_SONIDO_CUENTA", "1", 1);
	MIRA(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) == 0, "SDL_Init: %s", SDL_GetError());
	fprintf(stderr, "MSDL: SDL %d.%d.%d; el vídeo «%s», el sonido «%s»\n", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL,
		SDL_GetCurrentVideoDriver(), SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "(ninguno)");
	MIRA(SDL_GetCurrentVideoDriver() && !strcmp(SDL_GetCurrentVideoDriver(), "hispa64"), "el vídeo no es hispa64");
	v = SDL_CreateWindow("Prueba de SDL", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 640, 400, 0);
	MIRA(v != NULL, "SDL_CreateWindow: %s", SDL_GetError());
	if (!v)
		return 1;
	r = SDL_CreateRenderer(v, -1, SDL_RENDERER_SOFTWARE);
	MIRA(r != NULL, "SDL_CreateRenderer: %s", SDL_GetError());
	if (!r)
		return 1;
	{
		SDL_RendererInfo ri;

		SDL_GetRendererInfo(r, &ri);
		fprintf(stderr, "MSDL: el renderer «%s»\n", ri.name);
	}
	t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 64, 64);
	MIRA(t != NULL, "SDL_CreateTexture");
	SDL_zero(q);
	q.freq = 48000;
	q.format = AUDIO_S16SYS;
	q.channels = 1;
	q.samples = 512;
	q.callback = suena;
	au = SDL_OpenAudioDevice(NULL, 0, &q, &d, 0);
	MIRA(au != 0, "SDL_OpenAudioDevice: %s", SDL_GetError());
	if (au) {
		fprintf(stderr, "MSDL: el sonido: %d Hz, %d canal(es), bloques de %d muestras\n", d.freq, d.channels, d.samples);
		SDL_PauseAudioDevice(au, 0);
	}
	/* el mando simulado */
	ctl = open("/dev/input/mandos", O_RDWR | O_CLOEXEC);
	if (ctl >= 0) {
		struct hm_simula s;

		memset(&s, 0, sizeof s);
		s.fabricante = 0x054C;
		s.producto = 0x09CC;
		s.largo = sizeof DS4;
		memcpy(s.desc, DS4, sizeof DS4);
		k = ioctl(ctl, HM_SIMULA, &s);
	}
	MIRA(k >= 0, "no se puede simular el mando (¿sin «mandosim»?): %s", strerror(errno));
	corre(r, t, 1, "la ventana (el mando)");
	MIRA(vistos_anadido == 1, "el mando no llega a SDL (%d)", vistos_anadido);
	if (k >= 0) {
		ds4(k, 255, 2, 1u << 1, 255);		/* cruz (A), la palanca a la derecha, la cruceta a la derecha, R2 */
		corre(r, t, 1, "la ventana (el mando)");
		ds4(k, 128, 8, 0, 0);
		corre(r, t, 1, "la ventana (el mando)");
		MIRA(a_pulsado == 1 && a_soltado == 1, "A: %d pulsado, %d soltado", a_pulsado, a_soltado);
		MIRA(eje_x_max == 32767 && eje_rt_max == 32767 && cruceta_der == 1, "el eje X %d, RT %d, la cruceta %d", eje_x_max, eje_rt_max, cruceta_der);
		ioctl(ctl, HM_QUITA, k);
		corre(r, t, 1, "la ventana (el mando)");
		MIRA(vistos_quitado == 1, "el mando no se va de SDL (%d)", vistos_quitado);
	}
	/* los cuadros por segundo: en la ventana y a pantalla completa */
	corre(r, t, 4, "en la ventana");
	MIRA(SDL_SetWindowFullscreen(v, SDL_WINDOW_FULLSCREEN_DESKTOP) == 0, "SDL_SetWindowFullscreen");
	SDL_ShowCursor(SDL_DISABLE);
	fprintf(stderr, "MSDL: a pantalla completa\n");
	corre(r, t, 4, "a pantalla completa");
	SDL_SetWindowFullscreen(v, 0);
	SDL_ShowCursor(SDL_ENABLE);
	/* el teclado */
	SDL_StartTextInput();
	fprintf(stderr, "MSDL: teclas, ahora\n");
	corre(r, t, 6, "las teclas");
	fprintf(stderr, "MSDL: %d sucesos de teclas; el texto: «%s»\n", teclas, texto);
	if (au)
		SDL_CloseAudioDevice(au);
	SDL_DestroyRenderer(r);
	SDL_DestroyWindow(v);
	SDL_Quit();
	if (mal) {
		fprintf(stderr, "MSDL: %d MAL de %d\n", mal, bien + mal);
		return 1;
	}
	fprintf(stderr, "MSDL: todo bien (%d pruebas)\n", bien);
	return 0;
}
