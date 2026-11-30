/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/mandos.c - Hispa-64, los juegos: MANDOS,
 * «Configurar mando», como el asistente de Hispa-Pentium (BT /MANDO): para
 * cada control del orden de dentro (A, B, X, Y, LB, RB, LT, RT, View, Menu,
 * las palancas hundidas, Home, Captura, la cruceta y las dos palancas) pide
 * que se pulse o se mueva, y apunta de dónde sale en el informe del mando
 * (el botón n, el eje k y hacia dónde, o la cruceta). Lo guarda en
 * MANDOS.INI (el mismo archivo de Hispa-Pentium: mandos_ini.c) y se lo da
 * al núcleo, que desde entonces da ese mando en el orden de dentro a todos
 * los programas.
 *   MANDOS            la ventana (con el teclado: Intro empieza; Tab salta un
 *                     control que el mando no tiene; Retroceso, el anterior;
 *                     Supr quita la configuración del mando; Esc sale)
 *   MANDOS --carga    MANDOS.INI al núcleo (lo hace VENTANAS al empezar)
 *   MANDOS --lista    los mandos que hay, con su configuración */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "SDL.h"
#include "juego.h"
#include "mandos.h"

static const char *const control[26] = {
	"A (el botón de abajo)", "B (el de la derecha)", "X (el de la izquierda)", "Y (el de arriba)",
	"LB (el hombro izquierdo)", "RB (el hombro derecho)", "LT (el gatillo izquierdo)", "RT (el gatillo derecho)",
	"View (Select, Share, «−»)", "Menu (Start, Options, «+»)", "L3 (hundir la palanca izquierda)", "R3 (hundir la palanca derecha)",
	"Home (el del centro: PS, Home)", "Captura (o el panel)",
	"la cruceta hacia arriba", "la cruceta hacia abajo", "la cruceta hacia la izquierda", "la cruceta hacia la derecha",
	"la palanca izquierda hacia la derecha", "la palanca izquierda hacia la izquierda",
	"la palanca izquierda hacia abajo", "la palanca izquierda hacia arriba",
	"la palanca derecha hacia la derecha", "la palanca derecha hacia la izquierda",
	"la palanca derecha hacia abajo", "la palanca derecha hacia arriba",
};

static int ctl = -1;

static int estado(int k, struct hm_estado *e)
{
	memset(e, 0, sizeof *e);
	e->k = (uint32_t)k;
	return ctl >= 0 && !ioctl(ctl, HM_ESTADO, e) && e->presente;
}

static const char *como(uint32_t con_mapa)
{
	return con_mapa == 1 ? "con su configuración (MANDOS.INI)" : con_mapa == 2 ? "con la configuración de fábrica" : "sin configurar";
}

static int carga(int decir)
{
	struct mando_ini m[MANDOS_MAX_INI];
	char ruta[300];
	int n = mandos_lee_ini(m, MANDOS_MAX_INI, ruta, sizeof ruta), h;

	if (!n) {
		if (decir)
			printf("MANDOS: no hay MANDOS.INI: los mandos, con la configuración de fábrica o tal cual\n");
		return 0;
	}
	h = mandos_al_nucleo(m, n);
	printf("MANDOS: %d configuraciones de %s, al núcleo (%d)\n", n, ruta, h);
	return h == n ? 0 : 1;
}

/* ---- la ventana ---- */
static SDL_Window *ven;
static SDL_Surface *sup;
static int k_sel, paso = -1, n_hechos;
static uint32_t f[HM_FUENTES];
static struct hm_estado reposo;
static char dicho[200];
static int espera_suelto;

/* (el reposo se toma al empezar, con el mando sin tocar: los gatillos sueltos
 * pueden estar en -32768; cada paso espera a que todo vuelva a él) */
static void empieza_paso(void)
{
	espera_suelto = 1;
}

/* lo que ha cambiado desde el reposo: la fuente (0x100 + n, 0x200 + 2k (+1), 0x300 + d), o 0 */
static uint32_t que_se_mueve(const struct hm_estado *e)
{
	uint32_t nuevos = e->c_botones & ~reposo.c_botones;
	int i;

	for (i = 0; i < 32; i++)
		if (nuevos & (1u << i))
			return 0x100u + (uint32_t)i;
	for (i = 0; i < 8; i++) {
		int d = e->c_ejes[i] - reposo.c_ejes[i];

		if (!(e->ejes_hay & (1u << i)))
			continue;
		if (d > 20000)
			return 0x200u + (uint32_t)(2 * i);
		if (d < -20000)
			return 0x200u + (uint32_t)(2 * i + 1);
	}
	if (e->c_cruceta < 8 && e->c_cruceta != reposo.c_cruceta && !(e->c_cruceta & 1))
		return 0x300u + e->c_cruceta;
	return 0;
}

static int en_reposo(const struct hm_estado *e)
{
	int i;

	if (e->c_botones & ~reposo.c_botones)
		return 0;
	for (i = 0; i < 8; i++)
		if ((e->ejes_hay & (1u << i)) && abs(e->c_ejes[i] - reposo.c_ejes[i]) > 8000)
			return 0;
	return e->c_cruceta == reposo.c_cruceta || e->c_cruceta >= 8;
}

static void guarda(void)
{
	struct mando_ini m[MANDOS_MAX_INI];
	struct hm_estado e;
	int n, i;

	n = mandos_lee_ini(m, MANDOS_MAX_INI, NULL, 0);
	if (!estado(k_sel, &e))
		return;
	for (i = 0; i < n && strcmp(m[i].ident, e.ident); i++)
		;
	if (i >= MANDOS_MAX_INI)
		i = MANDOS_MAX_INI - 1;
	if (i == n)
		n++;
	memset(&m[i], 0, sizeof m[i]);
	snprintf(m[i].ident, sizeof m[i].ident, "%s", e.ident);
	memcpy(m[i].f, f, sizeof f);
	if (mandos_escribe_ini(m, n)) {
		snprintf(dicho, sizeof dicho, "No se ha podido guardar MANDOS.INI (%s): solo hasta que se apague", strerror(errno));
		mandos_al_nucleo(m, n);
	} else if (mandos_al_nucleo(m, n) != n)
		snprintf(dicho, sizeof dicho, "MANDOS.INI guardado, pero el núcleo no lo toma");
	else
		snprintf(dicho, sizeof dicho, "Guardado: «%s», configurado (%d controles)", e.ident, n_hechos);
	printf("MANDOS: %s\n", dicho);
}

static void quita(void)
{
	struct mando_ini m[MANDOS_MAX_INI];
	struct hm_estado e;
	int n, i, j = 0;

	n = mandos_lee_ini(m, MANDOS_MAX_INI, NULL, 0);
	if (!estado(k_sel, &e))
		return;
	for (i = 0; i < n; i++)
		if (strcmp(m[i].ident, e.ident))
			m[j++] = m[i];
	mandos_escribe_ini(m, j);
	mandos_al_nucleo(m, j);
	snprintf(dicho, sizeof dicho, "«%s»: sin su configuración (la de fábrica, si la tiene)", e.ident);
}

static void pinta(void)
{
	char t[300];
	int k, y = 40;

	sup = SDL_GetWindowSurface(ven);
	if (!sup)
		return;
	SDL_FillRect(sup, NULL, 0xF4F4F4);
	jg_texto(sup, 20, y, 20, 0x1F3F6E, "Configurar mando");
	y += 36;
	for (k = 0; k < 4; k++) {
		struct hm_estado e;

		if (!estado(k, &e)) {
			snprintf(t, sizeof t, "Mando %d: (no hay)", k + 1);
			jg_texto(sup, 30, y, 15, 0x9AA0A8, t);
		} else {
			if (k == k_sel)
				jg_rect(sup, 20, y - 18, sup->w - 40, 26, 0xD6E4F5);
			snprintf(t, sizeof t, "Mando %d: %s, %u ejes, %u botones%s; %s", k + 1, e.ident, e.n_ejes, e.n_botones,
				 e.hay_cruceta ? ", cruceta" : "", como(e.con_mapa));
			jg_texto(sup, 30, y, 15, 0x202428, t);
		}
		y += 28;
	}
	y += 14;
	if (paso < 0) {
		jg_texto(sup, 30, y, 15, 0x30343A, "Flechas: elegir el mando.  Intro: configurarlo.  Supr: quitarle la configuración.  Esc: salir.");
		y += 26;
		jg_texto(sup, 30, y, 14, 0x60666E, "Lo configurado vale en todos los juegos (y en Hispa-Pentium: el mismo MANDOS.INI).");
	} else {
		snprintf(t, sizeof t, "Paso %d de 26: pulse o mueva %s", paso + 1, control[paso]);
		jg_texto(sup, 30, y, 18, 0x1F3F6E, t);
		y += 30;
		jg_texto(sup, 30, y, 14, 0x60666E, espera_suelto ? "(suelte todo)" : "Tab: el mando no lo tiene.  Retroceso: el paso anterior.  Esc: dejarlo.");
	}
	if (dicho[0])
		jg_texto(sup, 30, sup->h - 20, 14, 0x205020, dicho);
	SDL_UpdateWindowSurface(ven);
}

int main(int argc, char **argv)
{
	int salir = 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	ctl = open("/dev/input/mandos", O_RDWR | O_CLOEXEC);
	if (argc > 1 && !strcmp(argv[1], "--carga"))
		return carga(1);
	if (argc > 1 && !strcmp(argv[1], "--lista")) {
		int k;

		for (k = 0; k < 4; k++) {
			struct hm_estado e;

			if (estado(k, &e))
				printf("MANDOS: %d: %s, %u ejes, %u botones%s; %s\n", k + 1, e.ident, e.n_ejes, e.n_botones, e.hay_cruceta ? ", cruceta" : "", como(e.con_mapa));
		}
		return 0;
	}
	if (SDL_Init(SDL_INIT_VIDEO) < 0) {
		fprintf(stderr, "MANDOS: SDL: %s\n", SDL_GetError());
		return 1;
	}
	ven = SDL_CreateWindow("Configurar mando", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 820, 360, 0);
	if (!ven)
		return 1;
	while (!salir) {
		SDL_Event ev;

		while (SDL_PollEvent(&ev)) {
			if (ev.type == SDL_QUIT)
				salir = 1;
			if (ev.type != SDL_KEYDOWN)
				continue;
			switch (ev.key.keysym.sym) {
			case SDLK_ESCAPE:
				if (paso >= 0) {
					paso = -1;
					snprintf(dicho, sizeof dicho, "Dejado sin guardar");
				} else
					salir = 1;
				break;
			case SDLK_UP: if (paso < 0 && k_sel > 0) k_sel--; break;
			case SDLK_DOWN: if (paso < 0 && k_sel < 3) k_sel++; break;
			case SDLK_DELETE: if (paso < 0) quita(); break;
			case SDLK_RETURN:
				if (paso < 0) {
					struct hm_estado e;

					if (estado(k_sel, &e)) {
						memset(f, 0, sizeof f);
						n_hechos = 0;
						paso = 0;
						dicho[0] = 0;
						reposo = e;
						empieza_paso();
					}
				}
				break;
			case SDLK_TAB:
				if (paso >= 0) {
					f[paso] = 0;
					if (++paso >= 26) {
						paso = -1;
						guarda();
					} else
						empieza_paso();
				}
				break;
			case SDLK_BACKSPACE:
				if (paso > 0) {
					paso--;
					empieza_paso();
				}
				break;
			}
		}
		if (paso >= 0) {
			struct hm_estado e;

			if (!estado(k_sel, &e)) {
				paso = -1;
				snprintf(dicho, sizeof dicho, "El mando se ha ido");
			} else if (espera_suelto) {
				if (en_reposo(&e))
					espera_suelto = 0;
			} else {
				uint32_t q = que_se_mueve(&e);

				if (q) {
					f[paso] = q;
					n_hechos++;
					printf("MANDOS: %s: %X\n", control[paso], q);
					if (++paso >= 26) {
						paso = -1;
						guarda();
					} else
						empieza_paso();
				}
			}
		}
		pinta();
		SDL_Delay(16);
	}
	SDL_Quit();
	return 0;
}
