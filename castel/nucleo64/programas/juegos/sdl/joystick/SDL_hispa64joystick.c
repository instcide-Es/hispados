/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/sdl/joystick/SDL_hispa64joystick.c - Hispa-64,
 * los juegos: los mandos de SDL 2 en Hispa-64 («hispa64»; docs/64/HISPA-64.md,
 * «Los juegos»), por /dev/input/js0..3 del núcleo (mandos64.cas) y
 * /dev/input/mandos (cuáles hay: HM_ESTADO).
 *  - Los ejes: 0 y 1 la palanca izquierda, 2 LT, 3 y 4 la derecha, 5 RT; la
 *    cruceta (los ejes 6 y 7 del núcleo), como un «hat» de SDL.
 *  - Configurado (MANDOS.INI, la de Hispa-Pentium; o la de fábrica), los
 *    botones ya vienen en el orden de los mandos tipo Xbox: el driver da a
 *    SDL_GameController su correspondencia (GetGamepadMapping), la misma
 *    para todos; sin configurar, el mando tal cual (SDL_Joystick), y
 *    «Configurar mando» (MANDOS) lo arregla.
 *  - Enchufar y desenchufar en marcha: lo mira cada medio segundo. */
#include "../../SDL_internal.h"

#ifdef SDL_JOYSTICK_HISPA64

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>

#include "SDL_events.h"
#include "SDL_joystick.h"
#include "SDL_timer.h"
#include "../SDL_sysjoystick.h"
#include "../SDL_joystick_c.h"

#include "mandos.h"

#define MAX 4

static struct {
	int hay;
	Uint32 gen;
	SDL_JoystickID id;
	int configurado;
	Uint16 fab, prod;
	char nombre[64];
	char ruta[24];
} M[MAX];
static Uint32 mirado;

struct joystick_hwdata {
	int fd, k;
	int hx, hy;		/* la cruceta, de los ejes 6 y 7 */
};

static int ctl = -1;

static void mira(int forzado)
{
	int k;
	Uint32 ahora = SDL_GetTicks();

	if (!forzado && ahora - mirado < 500)
		return;
	mirado = ahora;
	if (ctl < 0)
		ctl = open("/dev/input/mandos", O_RDWR | O_CLOEXEC);
	if (ctl < 0)
		return;
	for (k = 0; k < MAX; k++) {
		struct hm_estado e;

		SDL_zero(e);
		e.k = (Uint32)k;
		if (ioctl(ctl, HM_ESTADO, &e))
			continue;
		if (M[k].hay && (!e.presente || e.gen != M[k].gen)) {
			M[k].hay = 0;
			SDL_PrivateJoystickRemoved(M[k].id);
		}
		if (e.presente && !M[k].hay) {
			M[k].hay = 1;
			M[k].gen = e.gen;
			M[k].id = SDL_GetNextJoystickInstanceID();
			M[k].configurado = e.con_mapa != 0;
			M[k].fab = (Uint16)e.fabricante;
			M[k].prod = (Uint16)e.producto;
			SDL_snprintf(M[k].nombre, sizeof M[k].nombre, "%s %s", e.ident,
				     e.con_mapa == 2 ? "(de fábrica)" : e.con_mapa == 1 ? "(MANDOS.INI)" : "(sin configurar)");
			SDL_snprintf(M[k].ruta, sizeof M[k].ruta, "/dev/input/js%d", k);
			SDL_PrivateJoystickAdded(M[k].id);
		}
	}
}

/* el k del n-ésimo que hay */
static int de_indice(int i)
{
	int k;

	for (k = 0; k < MAX; k++)
		if (M[k].hay && i-- == 0)
			return k;
	return -1;
}

static int H64J_Init(void)
{
	mira(1);
	return 0;
}

static int H64J_GetCount(void)
{
	int k, n = 0;

	for (k = 0; k < MAX; k++)
		n += M[k].hay;
	return n;
}

static void H64J_Detect(void)
{
	mira(0);
}

static const char *H64J_GetDeviceName(int i)
{
	int k = de_indice(i);

	return k < 0 ? NULL : M[k].nombre;
}

static const char *H64J_GetDevicePath(int i)
{
	int k = de_indice(i);

	return k < 0 ? NULL : M[k].ruta;
}

static int H64J_GetDeviceSteamVirtualGamepadSlot(int i)
{
	(void)i;
	return -1;
}

static int H64J_GetDevicePlayerIndex(int i)
{
	return de_indice(i);
}

static void H64J_SetDevicePlayerIndex(int i, int p)
{
	(void)i; (void)p;
}

static SDL_JoystickGUID H64J_GetDeviceGUID(int i)
{
	int k = de_indice(i);
	SDL_JoystickGUID g;

	if (k < 0) {
		SDL_zero(g);
		return g;
	}
	/* ('H': de Hispa-64 —la 'h' minúscula es la de hidapi de SDL, que le pondría
	 * su correspondencia de botones—; los números de los botones son los nuestros, no
	 * los de evdev: que no se tome por uno de la base de datos de SDL) */
	return SDL_CreateJoystickGUID(SDL_HARDWARE_BUS_USB, M[k].fab, M[k].prod, 0, NULL, M[k].nombre, 'H', (Uint8)M[k].configurado);
}

static SDL_JoystickID H64J_GetDeviceInstanceID(int i)
{
	int k = de_indice(i);

	return k < 0 ? -1 : M[k].id;
}

static int H64J_Open(SDL_Joystick *j, int i)
{
	int k = de_indice(i), fd;
	unsigned char nb = 0;
	struct joystick_hwdata *h;

	if (k < 0)
		return SDL_SetError("no hay ese mando");
	fd = open(M[k].ruta, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return SDL_SetError("no se abre %s: %s", M[k].ruta, strerror(errno));
	h = SDL_calloc(1, sizeof *h);
	if (!h) {
		close(fd);
		return SDL_OutOfMemory();
	}
	h->fd = fd;
	h->k = k;
	ioctl(fd, JSIOCGBUTTONS, &nb);
	j->hwdata = h;
	j->naxes = 6;
	j->nhats = 1;
	j->nbuttons = nb ? nb : 1;
	j->instance_id = M[k].id;
	return 0;
}

static int H64J_Rumble(SDL_Joystick *j, Uint16 a, Uint16 b)
{
	(void)j; (void)a; (void)b;
	return SDL_Unsupported();
}

static int H64J_RumbleTriggers(SDL_Joystick *j, Uint16 a, Uint16 b)
{
	(void)j; (void)a; (void)b;
	return SDL_Unsupported();
}

static Uint32 H64J_GetCapabilities(SDL_Joystick *j)
{
	(void)j;
	return 0;
}

static int H64J_SetLED(SDL_Joystick *j, Uint8 r, Uint8 g, Uint8 b)
{
	(void)j; (void)r; (void)g; (void)b;
	return SDL_Unsupported();
}

static int H64J_SendEffect(SDL_Joystick *j, const void *d, int n)
{
	(void)j; (void)d; (void)n;
	return SDL_Unsupported();
}

static int H64J_SetSensorsEnabled(SDL_Joystick *j, SDL_bool e)
{
	(void)j; (void)e;
	return SDL_Unsupported();
}

static void pon_hat(SDL_Joystick *j, struct joystick_hwdata *h)
{
	Uint8 v = SDL_HAT_CENTERED;

	if (h->hy < -16384) v |= SDL_HAT_UP;
	if (h->hy > 16384) v |= SDL_HAT_DOWN;
	if (h->hx < -16384) v |= SDL_HAT_LEFT;
	if (h->hx > 16384) v |= SDL_HAT_RIGHT;
	SDL_PrivateJoystickHat(j, 0, v);
}

static void H64J_Update(SDL_Joystick *j)
{
	struct joystick_hwdata *h = j->hwdata;
	struct js_event e[32];
	int n, i;

	if (!h)
		return;
	while ((n = (int)read(h->fd, e, sizeof e)) > 0) {
		for (i = 0; i < n / (int)sizeof e[0]; i++) {
			int t = e[i].type & 0x7F;

			if (t == JS_EVENT_BUTTON) {
				if (e[i].number < j->nbuttons)
					SDL_PrivateJoystickButton(j, e[i].number, e[i].value ? SDL_PRESSED : SDL_RELEASED);
			} else if (t == JS_EVENT_AXIS) {
				if (e[i].number < 6) {
					SDL_PrivateJoystickAxis(j, e[i].number, e[i].value);
				} else if (e[i].number == 6) {
					h->hx = e[i].value;
					pon_hat(j, h);
				} else if (e[i].number == 7) {
					h->hy = e[i].value;
					pon_hat(j, h);
				}
			}
		}
	}
	if (n < 0 && errno == ENODEV)
		mira(1);	/* (se ha ido: SDL lo quita) */
}

static void H64J_Close(SDL_Joystick *j)
{
	struct joystick_hwdata *h = j->hwdata;

	if (h) {
		close(h->fd);
		SDL_free(h);
	}
	j->hwdata = NULL;
}

static void H64J_Quit(void)
{
	if (ctl >= 0)
		close(ctl);
	ctl = -1;
	SDL_zeroa(M);
}

static void boton(SDL_InputMapping *m, int b)
{
	m->kind = EMappingKind_Button;
	m->target = (Uint8)b;
}

static void eje(SDL_InputMapping *m, int a)
{
	m->kind = EMappingKind_Axis;
	m->target = (Uint8)a;
}

static void hat(SDL_InputMapping *m, int mask)
{
	m->kind = EMappingKind_Hat;
	m->target = (Uint8)(0x00 | mask);	/* (el hat 0: el número << 4 | la máscara) */
}

/* configurado: el orden de dentro, el de los mandos tipo Xbox (mandos.h) */
static SDL_bool H64J_GetGamepadMapping(int i, SDL_GamepadMapping *o)
{
	int k = de_indice(i);

	if (k < 0 || !M[k].configurado)
		return SDL_FALSE;
	boton(&o->a, MB_A);
	boton(&o->b, MB_B);
	boton(&o->x, MB_X);
	boton(&o->y, MB_Y);
	boton(&o->leftshoulder, MB_LB);
	boton(&o->rightshoulder, MB_RB);
	boton(&o->back, MB_VIEW);
	boton(&o->start, MB_MENU);
	boton(&o->leftstick, MB_L3);
	boton(&o->rightstick, MB_R3);
	boton(&o->guide, MB_HOME);
	boton(&o->misc1, MB_CAPTURA);
	eje(&o->leftx, ME_X);
	eje(&o->lefty, ME_Y);
	eje(&o->rightx, ME_RX);
	eje(&o->righty, ME_RY);
	eje(&o->lefttrigger, ME_LT);
	eje(&o->righttrigger, ME_RT);
	hat(&o->dpup, SDL_HAT_UP);
	hat(&o->dpdown, SDL_HAT_DOWN);
	hat(&o->dpleft, SDL_HAT_LEFT);
	hat(&o->dpright, SDL_HAT_RIGHT);
	return SDL_TRUE;
}

SDL_JoystickDriver SDL_HISPA64_JoystickDriver = {
	H64J_Init,
	H64J_GetCount,
	H64J_Detect,
	H64J_GetDeviceName,
	H64J_GetDevicePath,
	H64J_GetDeviceSteamVirtualGamepadSlot,
	H64J_GetDevicePlayerIndex,
	H64J_SetDevicePlayerIndex,
	H64J_GetDeviceGUID,
	H64J_GetDeviceInstanceID,
	H64J_Open,
	H64J_Rumble,
	H64J_RumbleTriggers,
	H64J_GetCapabilities,
	H64J_SetLED,
	H64J_SendEffect,
	H64J_SetSensorsEnabled,
	H64J_Update,
	H64J_Close,
	H64J_Quit,
	H64J_GetGamepadMapping
};

#endif /* SDL_JOYSTICK_HISPA64 */
