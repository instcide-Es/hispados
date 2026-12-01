/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/ladrillos.c - Hispa-64, los juegos: LADRILLOS,
 * romper el muro con la pelota y la pala (nuestro, para probar SDL 2: el
 * ratón, el teclado, el mando con la palanca analógica, el sonido y la
 * pantalla completa).
 *   El ratón, las flechas, o la palanca o la cruceta del mando: la pala.
 *   Espacio, clic o A: sacar; P o Start: pausa; F11: pantalla completa;
 *   Esc: salir de la pantalla completa (o del juego).
 * Las filas de ladrillos van de claro a oscuro (se distinguen por la luz) y
 * las de arriba valen más. Tres vidas; al romperlo todo, otro muro, más
 * deprisa. Todo en coordenadas propias (640 x 480), escalado a la ventana.
 * Para las pruebas: --segundos=N y --solo (la pala sigue a la pelota). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SDL.h"
#include "juego.h"

#define AN 640
#define AL 480
#define COLS 12
#define FILAS 6
#define LAD_AN 50
#define LAD_AL 18
#define PALA_AN 90
#define PALA_AL 12

static SDL_Window *ven;
static SDL_Surface *sup;
static int muro[FILAS][COLS], quedan, vidas, puntos, nivel, en_juego, pausa, completa, salir, solo, sacada;
static double pala_x, bola_x, bola_y, vel_x, vel_y, rapidez;
static double esc;
static int ox, oy;

static const Uint32 color_fila[FILAS] = { 0xF2F2F2, 0xD8C8B0, 0xC0A070, 0xA07848, 0x805030, 0x603018 };

static void muro_nuevo(void)
{
	int f, c;

	for (f = 0; f < FILAS; f++)
		for (c = 0; c < COLS; c++)
			muro[f][c] = 1;
	quedan = FILAS * COLS;
}

static void a_la_pala(void)
{
	sacada = 0;
	bola_x = pala_x + PALA_AN / 2.0;
	bola_y = AL - 40 - 8;
}

static void saca(void)
{
	if (!en_juego) {
		en_juego = 1;
		vidas = 3;
		puntos = 0;
		nivel = 1;
		rapidez = 5.0;
		muro_nuevo();
		a_la_pala();
	}
	if (!sacada) {
		sacada = 1;
		vel_x = rapidez * 0.6;
		vel_y = -rapidez * 0.8;
		jg_pita(520, 520, 40, 40);
	}
}

static void choca_muro(void)
{
	int c = (int)((bola_x - 20) / LAD_AN), f = (int)((bola_y - 60) / LAD_AL);

	if (bola_x < 20 || bola_y < 60 || f < 0 || f >= FILAS || c < 0 || c >= COLS || !muro[f][c])
		return;
	muro[f][c] = 0;
	quedan--;
	puntos += (FILAS - f) * 10;
	vel_y = -vel_y;
	jg_pita(900 - f * 80, 900 - f * 80, 45, 45);
	if (!quedan) {
		nivel++;
		rapidez += 1.0;
		muro_nuevo();
		a_la_pala();
		jg_pita(523, 1046, 300, 50);
	}
}

static void mueve_bola(void)
{
	int i;

	if (!sacada) {
		a_la_pala();
		return;
	}
	/* (en pasos cortos: que no atraviese ladrillos) */
	for (i = 0; i < 4; i++) {
		bola_x += vel_x / 4;
		bola_y += vel_y / 4;
		if (bola_x < 6) { bola_x = 6; vel_x = fabs(vel_x); jg_pita(300, 300, 20, 30); }
		if (bola_x > AN - 6) { bola_x = AN - 6; vel_x = -fabs(vel_x); jg_pita(300, 300, 20, 30); }
		if (bola_y < 36) { bola_y = 36; vel_y = fabs(vel_y); jg_pita(300, 300, 20, 30); }
		choca_muro();
		if (vel_y > 0 && bola_y >= AL - 40 - 6 && bola_y <= AL - 40 + PALA_AL && bola_x >= pala_x - 4 && bola_x <= pala_x + PALA_AN + 4) {
			/* el ángulo, según dónde da en la pala */
			double d = (bola_x - (pala_x + PALA_AN / 2.0)) / (PALA_AN / 2.0);

			if (d < -0.9) d = -0.9;
			if (d > 0.9) d = 0.9;
			vel_x = rapidez * d;
			vel_y = -sqrt(rapidez * rapidez - vel_x * vel_x);
			jg_pita(400, 400, 30, 40);
		}
		if (bola_y > AL) {
			vidas--;
			jg_pita(250, 90, 350, 60);
			fprintf(stderr, "LADRILLOS: pelota perdida (quedan %d vidas; %d puntos)\n", vidas, puntos);
			if (vidas <= 0)
				en_juego = 0;
			a_la_pala();
			return;
		}
	}
}

static void diseno(void)
{
	sup = SDL_GetWindowSurface(ven);
	if (!sup)
		return;
	esc = (double)sup->w / AN < (double)sup->h / AL ? (double)sup->w / AN : (double)sup->h / AL;
	ox = (int)((sup->w - AN * esc) / 2);
	oy = (int)((sup->h - AL * esc) / 2);
	SDL_FillRect(sup, NULL, 0x000000);
}

static void caja(double x, double y, double an, double al, Uint32 c)
{
	jg_rect(sup, ox + (int)(x * esc), oy + (int)(y * esc), (int)(an * esc + 0.5), (int)(al * esc + 0.5), c);
}

static void pinta(void)
{
	char t[160];
	int f, c;

	if (!sup)
		return;
	caja(0, 0, AN, AL, 0x101826);
	caja(0, 0, AN, 30, 0x1C2638);
	for (f = 0; f < FILAS; f++)
		for (c = 0; c < COLS; c++)
			if (muro[f][c])
				caja(20 + c * LAD_AN + 1, 60 + f * LAD_AL + 1, LAD_AN - 2, LAD_AL - 2, color_fila[f]);
	caja(pala_x, AL - 40, PALA_AN, PALA_AL, 0x7FC4FF);
	caja(bola_x - 5, bola_y - 5, 10, 10, 0xFFFFFF);
	snprintf(t, sizeof t, "Ladrillos   Puntos: %d   Vidas: %d   Muro %d   %d c/s", puntos, vidas, nivel, jg_fps());
	jg_texto(sup, ox + (int)(10 * esc), oy + (int)(21 * esc), (int)(15 * esc) + 1, 0xE6ECF5, t);
	if (!en_juego || pausa) {
		const char *a = pausa ? "En pausa (P o Start sigue)" : "Espacio, clic o A: empezar";
		const char *b = "El ratón, las flechas o la palanca: la pala   F11: pantalla completa";
		int al_ = (int)(20 * esc) + 1, w = jg_ancho(al_, a);

		caja(AN / 2.0 - 230, AL / 2.0 - 10, 460, 70, 0x000000);
		jg_texto(sup, (sup->w - w) / 2, oy + (int)((AL / 2.0 + 20) * esc), al_, 0xFFFFFF, a);
		jg_texto(sup, (sup->w - jg_ancho((int)(12 * esc) + 1, b)) / 2, oy + (int)((AL / 2.0 + 45) * esc), (int)(12 * esc) + 1, 0xB0BCCC, b);
	}
	SDL_UpdateWindowSurface(ven);
}

static void cambia_completa(void)
{
	completa = !completa;
	SDL_SetWindowFullscreen(ven, completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
	SDL_ShowCursor(completa ? SDL_DISABLE : SDL_ENABLE);
	if (!completa)
		SDL_SetWindowSize(ven, AN, AL);
}

int main(int argc, char **argv)
{
	int segundos = 0, i;
	uint64_t t0, sig;
	uint32_t antes = 0;

	setvbuf(stderr, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (!strncmp(argv[i], "--segundos", 10) && argv[i][10])
			segundos = atoi(argv[i] + 11);
		else if (!strcmp(argv[i], "--solo"))
			solo = 1;
		else if (!strcmp(argv[i], "--completa"))
			completa = 1;
	}
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) {
		fprintf(stderr, "LADRILLOS: SDL: %s\n", SDL_GetError());
		return 1;
	}
	ven = SDL_CreateWindow("Ladrillos", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, AN, AL,
			       SDL_WINDOW_RESIZABLE | (completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
	if (!ven)
		return 1;
	if (completa)
		SDL_ShowCursor(SDL_DISABLE);
	jg_mandos_abre();
	jg_sonido_abre();
	pala_x = (AN - PALA_AN) / 2.0;
	muro_nuevo();
	a_la_pala();
	diseno();
	if (solo)
		saca();
	jg_cuenta_empieza("LADRILLOS", 60.0);
	t0 = sig = jg_us();
	while (!salir) {
		SDL_Event e;
		uint32_t m, nuevos;
		const Uint8 *k;

		while (SDL_PollEvent(&e)) {
			jg_mandos_suceso(&e);
			if (e.type == SDL_QUIT)
				salir = 1;
			else if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_RESIZED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED))
				diseno();
			else if (e.type == SDL_MOUSEMOTION && esc > 0 && !pausa)
				pala_x = (e.motion.x - ox) / esc - PALA_AN / 2.0;
			else if (e.type == SDL_MOUSEBUTTONDOWN)
				saca();
			else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
				switch (e.key.keysym.sym) {
				case SDLK_SPACE: case SDLK_RETURN: if (pausa) pausa = 0; else saca(); break;
				case SDLK_p: if (en_juego) pausa = !pausa; break;
				case SDLK_F11: cambia_completa(); break;
				case SDLK_ESCAPE: if (completa) cambia_completa(); else salir = 1; break;
				}
			}
		}
		k = SDL_GetKeyboardState(NULL);
		m = jg_mando(0) | jg_mando(1);
		nuevos = m & ~antes;
		antes = m;
		if (nuevos & (1u << SDL_CONTROLLER_BUTTON_A)) { if (pausa) pausa = 0; else saca(); }
		if ((nuevos & (1u << SDL_CONTROLLER_BUTTON_START)) && en_juego)
			pausa = !pausa;
		if (!pausa) {
			double v = 0;

			if (k[SDL_SCANCODE_LEFT] || (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT))) v = -9;
			if (k[SDL_SCANCODE_RIGHT] || (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT))) v = 9;
			pala_x += v;
			if (solo)
				pala_x = bola_x - PALA_AN / 2.0 + (vel_x > 0 ? 10 : -10);
			if (pala_x < 0) pala_x = 0;
			if (pala_x > AN - PALA_AN) pala_x = AN - PALA_AN;
			if (en_juego)
				mueve_bola();
			if (solo && !en_juego)
				saca();
			if (solo && !sacada)
				saca();
		}
		pinta();
		jg_cuadro();
		sig += 1000000 / 60;
		if (jg_us() > sig + 100000)
			sig = jg_us();
		jg_espera_hasta(sig);
		if (segundos && jg_us() - t0 >= (uint64_t)segundos * 1000000u)
			salir = 1;
	}
	fprintf(stderr, "LADRILLOS: %d puntos, muro %d\n", puntos, nivel);
	jg_cuenta_resumen();
	jg_sonido_cierra();
	SDL_Quit();
	return 0;
}
