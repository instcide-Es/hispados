/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/lista.c - Hispa-64, los juegos: JUEGOS, la lista
 * de los juegos (Inicio > Juegos): las consolas, los juegos y «Configurar
 * mando», en recuadros grandes que se eligen con el teclado, el ratón o el
 * mando (la cruceta o la palanca, y A; Start también), para jugar desde el
 * sofá. Solo salen los que están (el paquete «juegos»). F11: pantalla
 * completa. */
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "SDL.h"
#include "juego.h"

extern char **environ;

static const struct {
	const char *nombre, *que, *ruta;
	Uint32 color;
} todos[] = {
	{ "Hispa-Nes", "Los cartuchos de la NES", "/HISPANES", 0x8A2B2B },
	{ "Hispa-System", "Los de la Master System", "/HISPASMS", 0x2B4F8A },
	{ "Hispa-Spectrum", "El ZX Spectrum 48K y 128K", "/HISPAZX", 0x3A3A3A },
	{ "Serpiente", "Come manzanas y crece", "/SERPIENTE", 0x2E6B3A },
	{ "Ladrillos", "Rompe el muro", "/LADRILLOS", 0x7A5A20 },
	{ "Configurar mando", "Que cada botón sea el que es", "/MANDOS", 0x505A66 },
};
#define N_TODOS ((int)(sizeof todos / sizeof todos[0]))

static int hay[N_TODOS], n_hay, sel, completa;
static SDL_Window *ven;
static SDL_Surface *sup;
static char dicho[160];

static void arranca(int i)
{
	pid_t h;
	char *argv[2];

	argv[0] = (char *)todos[i].ruta;
	argv[1] = NULL;
	if (posix_spawn(&h, todos[i].ruta, NULL, NULL, argv, environ))
		snprintf(dicho, sizeof dicho, "No se puede arrancar %s", todos[i].nombre);
	else
		snprintf(dicho, sizeof dicho, "%s, en marcha", todos[i].nombre);
	fprintf(stderr, "JUEGOS: %s\n", dicho);
}

static int columnas(void)
{
	return sup && sup->w >= 900 ? 3 : 2;
}

static void caja_de(int k, int *x, int *y, int *an, int *al)
{
	int c = columnas(), m = 24;

	*an = (sup->w - m * (c + 1)) / c;
	*al = 110;
	*x = m + (k % c) * (*an + m);
	*y = 80 + (k / c) * (*al + m);
}

static void pinta(void)
{
	int k = 0, i;

	sup = SDL_GetWindowSurface(ven);
	if (!sup)
		return;
	SDL_FillRect(sup, NULL, 0x14181E);
	jg_texto(sup, 24, 48, 26, 0xFFFFFF, "Juegos");
	jg_texto(sup, 140, 46, 14, 0x9AA5B1, "Flechas o la cruceta: elegir.   Intro, clic o A: jugar.   F11: pantalla completa.   Esc: salir.");
	for (i = 0; i < N_TODOS; i++) {
		int x, y, an, al;

		if (!hay[i])
			continue;
		caja_de(k, &x, &y, &an, &al);
		if (k == sel)
			jg_rect(sup, x - 4, y - 4, an + 8, al + 8, 0xFFFFFF);
		jg_rect(sup, x, y, an, al, todos[i].color);
		jg_texto(sup, x + 18, y + 48, 24, 0xFFFFFF, todos[i].nombre);
		jg_texto(sup, x + 18, y + 80, 14, 0xE0E4E8, todos[i].que);
		k++;
	}
	if (!n_hay)
		jg_texto(sup, 24, 120, 16, 0xE0E4E8, "No hay ningún juego (el paquete «juegos»: Actualizar…)");
	if (dicho[0])
		jg_texto(sup, 24, sup->h - 16, 14, 0x9AA5B1, dicho);
	SDL_UpdateWindowSurface(ven);
}

static int en(int px, int py)
{
	int k;

	for (k = 0; k < n_hay; k++) {
		int x, y, an, al;

		caja_de(k, &x, &y, &an, &al);
		if (px >= x && py >= y && px < x + an && py < y + al)
			return k;
	}
	return -1;
}

static int real(int k)
{
	int i;

	for (i = 0; i < N_TODOS; i++)
		if (hay[i] && k-- == 0)
			return i;
	return -1;
}

int main(void)
{
	int salir = 0, i;
	uint32_t antes = 0;

	for (i = 0; i < N_TODOS; i++) {
		hay[i] = access(todos[i].ruta, X_OK) == 0 || access(todos[i].ruta, F_OK) == 0;
		n_hay += hay[i];
	}
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0)
		return 1;
	ven = SDL_CreateWindow("Juegos", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 900, 480, SDL_WINDOW_RESIZABLE);
	if (!ven)
		return 1;
	jg_mandos_abre();
	while (!salir) {
		SDL_Event e;
		uint32_t m, nuevos;
		int c = columnas();

		while (SDL_PollEvent(&e)) {
			jg_mandos_suceso(&e);
			if (e.type == SDL_QUIT)
				salir = 1;
			else if (e.type == SDL_KEYDOWN) {
				switch (e.key.keysym.sym) {
				case SDLK_LEFT: if (sel > 0) sel--; break;
				case SDLK_RIGHT: if (sel + 1 < n_hay) sel++; break;
				case SDLK_UP: if (sel >= c) sel -= c; break;
				case SDLK_DOWN: if (sel + c < n_hay) sel += c; break;
				case SDLK_RETURN: case SDLK_SPACE: if (n_hay) arranca(real(sel)); break;
				case SDLK_F11:
					completa = !completa;
					SDL_SetWindowFullscreen(ven, completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
					break;
				case SDLK_ESCAPE:
					if (completa) {
						completa = 0;
						SDL_SetWindowFullscreen(ven, 0);
					} else
						salir = 1;
					break;
				}
			} else if (e.type == SDL_MOUSEBUTTONDOWN) {
				int k = en(e.button.x, e.button.y);

				if (k >= 0) {
					sel = k;
					arranca(real(k));
				}
			}
		}
		m = jg_mando(0) | jg_mando(1);
		nuevos = m & ~antes;
		antes = m;
		if ((nuevos & (1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT)) && sel > 0) sel--;
		if ((nuevos & (1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) && sel + 1 < n_hay) sel++;
		if ((nuevos & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP)) && sel >= c) sel -= c;
		if ((nuevos & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN)) && sel + c < n_hay) sel += c;
		if ((nuevos & ((1u << SDL_CONTROLLER_BUTTON_A) | (1u << SDL_CONTROLLER_BUTTON_START))) && n_hay)
			arranca(real(sel));
		while (waitpid(-1, NULL, WNOHANG) > 0)
			;
		pinta();
		SDL_Delay(33);
	}
	SDL_Quit();
	return 0;
}
