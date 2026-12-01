/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/serpiente.c - Hispa-64, los juegos: SERPIENTE,
 * el juego de la serpiente que come manzanas y crece (nuestro, para probar
 * SDL 2: la ventana, el teclado, el mando, el sonido y la pantalla completa).
 *   Flechas, o la cruceta o la palanca del mando: girar.
 *   Intro, Espacio o A: empezar; P o Start: pausa; F11: pantalla completa;
 *   Esc: salir de la pantalla completa (o del juego).
 * Las casillas, de verde a verde oscuro según el largo (se ven por la luz, no
 * por el tono); la manzana, roja y con brillo. La mejor puntuación, en
 * $HOME/.config/serpiente.ini.
 * Para las pruebas: --segundos=N (sale a los N) y --solo (juega sola:
 * va hacia la manzana). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "SDL.h"
#include "juego.h"

#define COLS 32
#define FILAS 22
#define ALTO_MARCADOR 34
#define MAX_LARGO (COLS * FILAS)

static SDL_Window *ven;
static SDL_Surface *sup;
static int cuerpo_x[MAX_LARGO], cuerpo_y[MAX_LARGO], largo, dx, dy, ndx, ndy;
static int manzana_x, manzana_y, puntos, mejor, jugando, perdida, pausa, completa, salir, solo;
static int casilla, ox, oy;

static void ruta_mejor(char *d, size_t cabe)
{
	const char *h = getenv("HOME");

	snprintf(d, cabe, "%s/.config/serpiente.ini", h && h[0] == '/' && h[1] ? h : "/casa");
}

static void lee_mejor(void)
{
	char r[300];
	FILE *f;

	ruta_mejor(r, sizeof r);
	f = fopen(r, "r");
	if (f) {
		if (fscanf(f, "mejor=%d", &mejor) != 1)
			mejor = 0;
		fclose(f);
	}
}

static void guarda_mejor(void)
{
	char r[300], *b;
	FILE *f;

	ruta_mejor(r, sizeof r);
	b = strrchr(r, '/');
	*b = 0;
	mkdir(r, 0755);
	*b = '/';
	f = fopen(r, "w");
	if (f) {
		fprintf(f, "mejor=%d\n", mejor);
		fclose(f);
	}
}

static int ocupada(int x, int y, int desde)
{
	int i;

	for (i = desde; i < largo; i++)
		if (cuerpo_x[i] == x && cuerpo_y[i] == y)
			return 1;
	return 0;
}

static void pon_manzana(void)
{
	do {
		manzana_x = rand() % COLS;
		manzana_y = rand() % FILAS;
	} while (ocupada(manzana_x, manzana_y, 0));
}

static void empieza(void)
{
	int i;

	largo = 4;
	for (i = 0; i < largo; i++) {
		cuerpo_x[i] = COLS / 2 - i;
		cuerpo_y[i] = FILAS / 2;
	}
	dx = ndx = 1;
	dy = ndy = 0;
	puntos = 0;
	jugando = 1;
	perdida = 0;
	pon_manzana();
	jg_pita(440, 880, 120, 50);
}

static void gira(int x, int y)
{
	/* (no se vuelve sobre sí misma) */
	if (x == -dx && y == -dy)
		return;
	ndx = x;
	ndy = y;
}

/* (sola) hacia la manzana, sin chocar si puede */
static void piensa(void)
{
	static const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	int k, mejor_k = -1, mejor_d = 1 << 30;

	for (k = 0; k < 4; k++) {
		int x = cuerpo_x[0] + d[k][0], y = cuerpo_y[0] + d[k][1], dist;

		if (d[k][0] == -dx && d[k][1] == -dy)
			continue;
		if (x < 0 || y < 0 || x >= COLS || y >= FILAS || ocupada(x, y, 0))
			continue;
		dist = abs(x - manzana_x) + abs(y - manzana_y);
		if (dist < mejor_d) {
			mejor_d = dist;
			mejor_k = k;
		}
	}
	if (mejor_k >= 0)
		gira(d[mejor_k][0], d[mejor_k][1]);
}

static void avanza(void)
{
	int x, y, i;

	if (solo)
		piensa();
	dx = ndx;
	dy = ndy;
	x = cuerpo_x[0] + dx;
	y = cuerpo_y[0] + dy;
	if (x < 0 || y < 0 || x >= COLS || y >= FILAS || ocupada(x, y, 0)) {
		jugando = 0;
		perdida = 1;
		jg_pita(300, 80, 500, 60);
		if (puntos > mejor) {
			mejor = puntos;
			guarda_mejor();
		}
		fprintf(stderr, "SERPIENTE: partida acabada: %d puntos (la mejor, %d)\n", puntos, mejor);
		return;
	}
	if (x == manzana_x && y == manzana_y) {
		if (largo < MAX_LARGO)
			largo++;
		puntos += 10;
		jg_pita(660, 990, 70, 50);
		pon_manzana();
	}
	for (i = largo - 1; i > 0; i--) {
		cuerpo_x[i] = cuerpo_x[i - 1];
		cuerpo_y[i] = cuerpo_y[i - 1];
	}
	cuerpo_x[0] = x;
	cuerpo_y[0] = y;
}

static void diseno(void)
{
	int an, al;

	sup = SDL_GetWindowSurface(ven);
	if (!sup)
		return;
	an = sup->w;
	al = sup->h - ALTO_MARCADOR;
	casilla = an / COLS < al / FILAS ? an / COLS : al / FILAS;
	if (casilla < 4)
		casilla = 4;
	ox = (an - casilla * COLS) / 2;
	oy = ALTO_MARCADOR + (al - casilla * FILAS) / 2;
	SDL_FillRect(sup, NULL, 0x0B1A10);
}

static void pinta(void)
{
	char t[160];
	int i;

	if (!sup)
		return;
	jg_rect(sup, 0, 0, sup->w, ALTO_MARCADOR, 0x13261A);
	jg_rect(sup, ox, oy, casilla * COLS, casilla * FILAS, 0x0B1A10);
	jg_rect(sup, ox - 2, oy - 2, casilla * COLS + 4, 2, 0x5E8C6A);
	jg_rect(sup, ox - 2, oy + casilla * FILAS, casilla * COLS + 4, 2, 0x5E8C6A);
	jg_rect(sup, ox - 2, oy, 2, casilla * FILAS, 0x5E8C6A);
	jg_rect(sup, ox + casilla * COLS, oy, 2, casilla * FILAS, 0x5E8C6A);
	/* la manzana */
	jg_rect(sup, ox + manzana_x * casilla + 2, oy + manzana_y * casilla + 2, casilla - 4, casilla - 4, 0xD03030);
	jg_rect(sup, ox + manzana_x * casilla + 4, oy + manzana_y * casilla + 4, casilla / 4, casilla / 4, 0xFFB0B0);
	/* la serpiente: la cabeza clara, el cuerpo oscureciéndose */
	for (i = largo - 1; i >= 0; i--) {
		int luz = i == 0 ? 255 : 210 - (i * 120 / (largo + 1));
		Uint32 c = (Uint32)(luz / 4) << 16 | (Uint32)luz << 8 | (Uint32)(luz / 3);

		jg_rect(sup, ox + cuerpo_x[i] * casilla + 1, oy + cuerpo_y[i] * casilla + 1, casilla - 2, casilla - 2, c);
	}
	snprintf(t, sizeof t, "Serpiente   Puntos: %d   La mejor: %d   %d c/s", puntos, mejor, jg_fps());
	jg_texto(sup, 12, 23, 16, 0xE8F5EC, t);
	if (!jugando || pausa) {
		const char *a = pausa ? "En pausa (P o Start sigue)" : perdida ? "¡Se acabó! Intro, Espacio o A: otra vez" : "Intro, Espacio o A: empezar";
		const char *b = "Flechas o la cruceta: girar   F11: pantalla completa";
		int w = jg_ancho(20, a);

		jg_rect(sup, (sup->w - w) / 2 - 16, sup->h / 2 - 34, w + 32, 66, 0x000000);
		jg_texto(sup, (sup->w - w) / 2, sup->h / 2 - 6, 20, 0xFFFFFF, a);
		jg_texto(sup, (sup->w - jg_ancho(14, b)) / 2, sup->h / 2 + 20, 14, 0xB8C8BC, b);
	}
	SDL_UpdateWindowSurface(ven);
}

static void cambia_completa(void)
{
	completa = !completa;
	SDL_SetWindowFullscreen(ven, completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
	SDL_ShowCursor(completa ? SDL_DISABLE : SDL_ENABLE);
	if (!completa)
		SDL_SetWindowSize(ven, COLS * 20, FILAS * 20 + ALTO_MARCADOR);
}

static void accion(void)
{
	if (pausa)
		pausa = 0;
	else if (!jugando)
		empieza();
}

int main(int argc, char **argv)
{
	int segundos = 0, i, paso_ms = 110;
	uint64_t t0, sig, sig_paso;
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
		fprintf(stderr, "SERPIENTE: SDL: %s\n", SDL_GetError());
		return 1;
	}
	srand((unsigned)jg_us());
	lee_mejor();
	ven = SDL_CreateWindow("Serpiente", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, COLS * 20, FILAS * 20 + ALTO_MARCADOR,
			       SDL_WINDOW_RESIZABLE | (completa ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
	if (!ven)
		return 1;
	if (completa)
		SDL_ShowCursor(SDL_DISABLE);
	jg_mandos_abre();
	jg_sonido_abre();
	diseno();
	if (solo)
		empieza();
	jg_cuenta_empieza("SERPIENTE", 60.0);
	t0 = sig = sig_paso = jg_us();
	while (!salir) {
		SDL_Event e;
		uint32_t m, nuevos;

		while (SDL_PollEvent(&e)) {
			jg_mandos_suceso(&e);
			if (e.type == SDL_QUIT)
				salir = 1;
			else if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_RESIZED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED))
				diseno();
			else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
				switch (e.key.keysym.sym) {
				case SDLK_UP: gira(0, -1); break;
				case SDLK_DOWN: gira(0, 1); break;
				case SDLK_LEFT: gira(-1, 0); break;
				case SDLK_RIGHT: gira(1, 0); break;
				case SDLK_RETURN: case SDLK_SPACE: accion(); break;
				case SDLK_p: if (jugando) pausa = !pausa; break;
				case SDLK_F11: cambia_completa(); break;
				case SDLK_ESCAPE: if (completa) cambia_completa(); else salir = 1; break;
				}
			}
		}
		m = jg_mando(0) | jg_mando(1);
		nuevos = m & ~antes;
		antes = m;
		if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_UP)) gira(0, -1);
		else if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_DOWN)) gira(0, 1);
		else if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_LEFT)) gira(-1, 0);
		else if (m & (1u << SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) gira(1, 0);
		if (nuevos & (1u << SDL_CONTROLLER_BUTTON_A))
			accion();
		if ((nuevos & (1u << SDL_CONTROLLER_BUTTON_START)) && jugando)
			pausa = !pausa;
		/* la serpiente avanza a su paso (más deprisa cuanto más larga); se pinta a 60 */
		if (jg_us() >= sig_paso) {
			if (jugando && !pausa)
				avanza();
			paso_ms = 110 - largo;
			if (paso_ms < 55)
				paso_ms = 55;
			sig_paso += (uint64_t)paso_ms * 1000;
			if (jg_us() > sig_paso + 200000)
				sig_paso = jg_us();
		}
		if (solo && !jugando)
			empieza();
		pinta();
		jg_cuadro();
		sig += 1000000 / 60;
		if (jg_us() > sig + 100000)
			sig = jg_us();
		jg_espera_hasta(sig);
		if (segundos && jg_us() - t0 >= (uint64_t)segundos * 1000000u)
			salir = 1;
	}
	jg_cuenta_resumen();
	jg_sonido_cierra();
	SDL_Quit();
	return 0;
}
