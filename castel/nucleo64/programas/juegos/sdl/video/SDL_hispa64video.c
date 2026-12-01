/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/sdl/video/SDL_hispa64video.c - Hispa-64, los
 * juegos: el vídeo de SDL 2 en Hispa-64 («hispa64»; docs/64/HISPA-64.md,
 * «Los juegos»). Cada SDL_Window es una ventana de VENTANAS, con el
 * protocolo de hv.h (memoria compartida y futex):
 *  - los puntos de la ventana son la memoria compartida misma
 *    (/dev/shm/hv-PID-N): SDL dibuja en ella (el «framebuffer» de la
 *    ventana: SDL_GetWindowSurface y el renderer por software) y
 *    SDL_UpdateWindowSurfaceRects solo dice qué ha cambiado (HV_P_SUCIO):
 *    sin copias de más;
 *  - el teclado tal cual (HV_P_CRUDAS: las teclas pulsadas y soltadas, con
 *    los códigos de Linux, a los de SDL con la tabla de SDL) y el texto (las
 *    letras ya hechas con el mapa español, SO_TECLA: SDL_TEXTINPUT);
 *  - el ratón, la rueda, el foco, cerrar y el tamaño;
 *  - la pantalla completa (HV_P_COMPLETA: sin marco ni barra, la pantalla
 *    entera) y el puntero escondido (HV_FORMA_OCULTO).
 * Sin OpenGL: el renderer de SDL por software.
 * [0.14] Con lo de U2 de h64-estable (hv.h): si lo ha arrancado VENTANAS
 * (HV_ENTORNO), la ventana es una ranura de su bloque y los puntos, un memfd
 * sellado que se le pasa por su socket (como so_hispa64.c de la oficina);
 * si no, por lo común, con /dev/shm/hv-PID-N. Antes se llamaban
 * «/hv-PID-sN» y el VENTANAS de la 0.14 (buf_suyo) no los ponía. */
#include "../../SDL_internal.h"

#ifdef SDL_VIDEO_DRIVER_HISPA64

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

#include "SDL_video.h"
#include "SDL_mouse.h"
#include "SDL_hints.h"
#include "../SDL_sysvideo.h"
#include "../SDL_pixels_c.h"
#include "../../events/SDL_events_c.h"
#include "../../events/SDL_keyboard_c.h"
#include "../../events/SDL_mouse_c.h"
#include "../../events/SDL_windowevents_c.h"
#include "../../events/scancodes_linux.h"

#include "hv.h"

/* las clases de suceso de so.h (oficina/comun) */
enum { SO_NADA, SO_TECLA, SO_BAJA, SO_SUBE, SO_MUEVE, SO_CERRAR, SO_TAMANO, SO_FOCO, SO_SALE, SO_MENU, SO_RUEDA };
#define SO_T_BASE 0x110000u

typedef struct {
	hv_ventana *h;
	Uint32 *px;
	int an, al, n_buf;
	size_t largo;
	char buf[48];
	int botones;		/* los del ratón que ya ha visto SDL */
	int ranura;		/* [0.14] la de hv_bloque, o -1 (un hueco de los de antes) */
} H64_Ventana;

static hv_control *ctl;
static int n_bufs;

/* [0.14, U2] lo propio con VENTANAS: su socket y su bloque (hv.h) */
#ifndef F_ADD_SEALS
#define F_ADD_SEALS 1033
#define F_SEAL_SEAL 1
#define F_SEAL_SHRINK 2
#define F_SEAL_GROW 4
#endif
static int hv_sock = -1;
static hv_bloque *blq;
static int v2_mirado;

static void conecta_v2(void)
{
	const char *e;
	int s, m, ti;
	unsigned long long marca;
	struct stat st;
	socklen_t l = sizeof ti;
	hv_bloque *b;

	if (v2_mirado)
		return;
	v2_mirado = 1;
	e = getenv(HV_ENTORNO);
	if (!e || sscanf(e, "%d,%d,%llx", &s, &m, &marca) != 3)
		return;
	if (fstat(m, &st) || st.st_size != (off_t)sizeof(hv_bloque) ||
	    getsockopt(s, SOL_SOCKET, SO_TYPE, &ti, &l) || ti != SOCK_SEQPACKET)
		return;
	b = mmap(0, sizeof *b, PROT_READ | PROT_WRITE, MAP_SHARED, m, 0);
	if (b == MAP_FAILED)
		return;
	if (b->magia != HV_MAGIA2 || b->marca != marca) {
		munmap(b, sizeof *b);
		return;
	}
	close(m);
	fcntl(s, F_SETFD, FD_CLOEXEC);
	blq = b;
	hv_sock = s;
}

static int manda_msg(Uint32 tipo, int ranura, Uint32 gen, int an, int al, int fd)
{
	hv_msg m;
	struct iovec io;
	struct msghdr mh;
	union {
		struct cmsghdr c;
		char b[CMSG_SPACE(sizeof(int))];
	} u;

	SDL_memset(&m, 0, sizeof m);
	m.tipo = tipo;
	m.ranura = ranura;
	m.gen = gen;
	m.an = an;
	m.al = al;
	io.iov_base = &m;
	io.iov_len = sizeof m;
	SDL_memset(&mh, 0, sizeof mh);
	mh.msg_iov = &io;
	mh.msg_iovlen = 1;
	if (fd >= 0) {
		struct cmsghdr *c;

		SDL_memset(&u, 0, sizeof u);
		mh.msg_control = u.b;
		mh.msg_controllen = sizeof u.b;
		c = CMSG_FIRSTHDR(&mh);
		c->cmsg_level = SOL_SOCKET;
		c->cmsg_type = SCM_RIGHTS;
		c->cmsg_len = CMSG_LEN(sizeof(int));
		SDL_memcpy(CMSG_DATA(c), &fd, sizeof fd);
	}
	for (;;) {
		ssize_t r = sendmsg(hv_sock, &mh, MSG_NOSIGNAL | (fd < 0 ? MSG_DONTWAIT : 0));

		if (r >= 0)
			return 1;
		if (errno != EINTR)
			return fd < 0 && errno == EAGAIN;
	}
}

static int conecta(void)
{
	int fd;

	if (ctl)
		return 1;
	fd = shm_open(HV_NOMBRE, O_RDWR, 0);
	if (fd < 0)
		return 0;
	ctl = mmap(0, sizeof(hv_control), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (ctl == MAP_FAILED || ctl->magia != HV_MAGIA) {
		ctl = NULL;
		return 0;
	}
	return 1;
}

static void avisa(void)
{
	if (hv_sock >= 0) {
		manda_msg(HV_M_AVISO, 0, 0, 0, 0, -1);
		return;
	}
	__sync_fetch_and_add(&ctl->aviso, 1);
	hv_despierta(&ctl->aviso);
}

static void pide(H64_Ventana *v, Uint32 p)
{
	if (!v || !v->h)
		return;
	__sync_fetch_and_or(&v->h->pide, p);
	avisa();
}

/* un búfer de an x al (el de antes, fuera) */
static int pon_bufer(H64_Ventana *v, int an, int al)
{
	char nombre[48];
	size_t l = (size_t)an * (size_t)al * 4;
	int fd;
	Uint32 *p;

	if (v->ranura >= 0) {
		/* [0.14, U2] un memfd, sellado, por el socket */
		fd = (int)syscall(SYS_memfd_create, "hv", 3 /* MFD_CLOEXEC | MFD_ALLOW_SEALING */);
		if (fd < 0)
			return 0;
		if (ftruncate(fd, (off_t)l) || fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL)) {
			close(fd);
			return 0;
		}
		p = mmap(0, l, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		if (p == MAP_FAILED) {
			close(fd);
			return 0;
		}
		SDL_memset(p, 0, l);
		if (!manda_msg(HV_M_BUFER, v->ranura, v->h->gen + 1, an, al, fd)) {
			close(fd);
			munmap(p, l);
			return 0;
		}
		close(fd);
		if (v->px)
			munmap(v->px, v->largo);
		v->px = p;
		v->an = an;
		v->al = al;
		v->largo = l;
		v->buf[0] = 0;
		v->h->buf[0] = 0;
		v->h->an = an;
		v->h->al = al;
		__sync_fetch_and_add(&v->h->gen, 1);
		return 1;
	}
	/* (los nombres que acepta VENTANAS: /hv-PID-N, N en cifras) */
	SDL_snprintf(nombre, sizeof nombre, "/hv-%d-%d", (int)getpid(), ++n_bufs);
	fd = shm_open(nombre, O_CREAT | O_EXCL | O_RDWR, 0600);
	if (fd < 0)
		return 0;
	if (ftruncate(fd, (off_t)l)) {
		close(fd);
		shm_unlink(nombre);
		return 0;
	}
	p = mmap(0, l, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (p == MAP_FAILED) {
		shm_unlink(nombre);
		return 0;
	}
	SDL_memset(p, 0, l);	/* (negro mientras el juego pinta) */
	if (v->px) {
		munmap(v->px, v->largo);
		if (v->buf[0])
			shm_unlink(v->buf);
	}
	v->px = p;
	v->an = an;
	v->al = al;
	v->largo = l;
	SDL_strlcpy(v->buf, nombre, sizeof v->buf);
	SDL_strlcpy(v->h->buf, nombre, sizeof v->h->buf);
	v->h->an = an;
	v->h->al = al;
	__sync_fetch_and_add(&v->h->gen, 1);
	return 1;
}

/* ---- las ventanas ---- */
static int H64_CreateSDLWindow(_THIS, SDL_Window *window)
{
	H64_Ventana *v;
	int i, an = window->w, al = window->h;

	if (!conecta())
		return SDL_SetError("no está el servidor de ventanas (VENTANAS)");
	v = SDL_calloc(1, sizeof *v);
	if (!v)
		return SDL_OutOfMemory();
	if (an < 16)
		an = 16;
	if (al < 16)
		al = 16;
	if (an > ctl->pant_an)
		an = ctl->pant_an;
	if (al > ctl->pant_al)
		al = ctl->pant_al;
	conecta_v2();
	v->ranura = -1;
	if (blq) {
		/* [0.14, U2] una ranura LIBRE de su bloque (la que no tenga otra ventana suya) */
		for (i = 0; i < HV_RANURAS; i++)
			if (__sync_bool_compare_and_swap(&blq->v[i].estado, HV_LIBRE, HV_TOMADA))
				break;
		if (i >= HV_RANURAS) {
			SDL_free(v);
			return SDL_SetError("no quedan ventanas");
		}
		v->h = &blq->v[i];
		v->ranura = i;
	} else {
		for (i = 0; i < HV_MAX; i++)
			if (__sync_bool_compare_and_swap(&ctl->v[i].estado, HV_LIBRE, HV_TOMADA))
				break;
		if (i >= HV_MAX) {
			SDL_free(v);
			return SDL_SetError("no quedan ventanas");
		}
		v->h = &ctl->v[i];
	}
	SDL_memset((void *)&v->h->pide, 0, sizeof(hv_ventana) - offsetof(hv_ventana, pide));
	v->h->pid = getpid();
	SDL_strlcpy(v->h->titulo, window->title ? window->title : "SDL", sizeof v->h->titulo);
	if (!pon_bufer(v, an, al)) {
		v->h->estado = HV_LIBRE;
		SDL_free(v);
		return SDL_SetError("no hay memoria compartida para la ventana");
	}
	window->w = an;
	window->h = al;
	v->h->sx0 = 0;
	v->h->sy0 = 0;
	v->h->sx1 = an;
	v->h->sy1 = al;
	/* las teclas tal cual (lo pide antes de ser «lista»: el servidor lo ve al tomarla) */
	v->h->pide = HV_P_CRUDAS | HV_P_CENTRA;
	__sync_synchronize();
	v->h->estado = HV_LISTA;
	avisa();
	window->driverdata = v;
	/* (la tiene el teclado y el ratón: la nueva es la activa) */
	SDL_SetKeyboardFocus(window);
	SDL_SetMouseFocus(window);
	if (window->flags & SDL_WINDOW_FULLSCREEN)
		pide(v, HV_P_COMPLETA);
	return 0;
}

static void H64_SetWindowTitle(_THIS, SDL_Window *window)
{
	H64_Ventana *v = window->driverdata;

	if (!v)
		return;
	SDL_strlcpy(v->h->titulo, window->title ? window->title : "", sizeof v->h->titulo);
	pide(v, HV_P_TITULO);
}

/* el programa cambia el tamaño: un búfer nuevo (el servidor pone la ventana a él) */
static void H64_SetWindowSize(_THIS, SDL_Window *window)
{
	H64_Ventana *v = window->driverdata;

	if (!v || (window->w == v->an && window->h == v->al))
		return;
	if (pon_bufer(v, window->w, window->h))
		pide(v, HV_P_BUFER);
}

static void H64_SetWindowFullscreen(_THIS, SDL_Window *window, SDL_VideoDisplay *display, SDL_bool fullscreen)
{
	H64_Ventana *v = window->driverdata;

	(void)display;
	pide(v, fullscreen ? HV_P_COMPLETA : HV_P_VENTANA);
}

static void H64_RaiseWindow(_THIS, SDL_Window *window)
{
	(void)window;
}

static void H64_DestroyWindow(_THIS, SDL_Window *window)
{
	H64_Ventana *v = window->driverdata;

	if (!v)
		return;
	pide(v, HV_P_CIERRA);
	if (v->px) {
		munmap(v->px, v->largo);
		if (v->buf[0])
			shm_unlink(v->buf);
	}
	SDL_free(v);
	window->driverdata = NULL;
}

/* ---- el «framebuffer» de la ventana: la memoria compartida misma ---- */
static int H64_CreateWindowFramebuffer(_THIS, SDL_Window *window, Uint32 *format, void **pixels, int *pitch)
{
	H64_Ventana *v = window->driverdata;
	int w, h;

	if (!v)
		return SDL_SetError("la ventana no es de Hispa-64");
	SDL_GetWindowSizeInPixels(window, &w, &h);
	if (w != v->an || h != v->al) {
		if (!pon_bufer(v, w, h))
			return SDL_SetError("no hay memoria compartida para la ventana");
		pide(v, HV_P_BUFER);
	}
	*format = SDL_PIXELFORMAT_RGB888;	/* 0x00RRGGBB, como el compositor */
	*pixels = v->px;
	*pitch = v->an * 4;
	return 0;
}

static int H64_UpdateWindowFramebuffer(_THIS, SDL_Window *window, const SDL_Rect *rects, int numrects)
{
	H64_Ventana *v = window->driverdata;
	hv_ventana *h;
	int i, x0 = v->an, y0 = v->al, x1 = 0, y1 = 0;

	if (!v)
		return 0;
	h = v->h;
	for (i = 0; i < numrects; i++) {
		if (rects[i].x < x0) x0 = rects[i].x;
		if (rects[i].y < y0) y0 = rects[i].y;
		if (rects[i].x + rects[i].w > x1) x1 = rects[i].x + rects[i].w;
		if (rects[i].y + rects[i].h > y1) y1 = rects[i].y + rects[i].h;
	}
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > v->an) x1 = v->an;
	if (y1 > v->al) y1 = v->al;
	if (x1 <= x0 || y1 <= y0)
		return 0;
	hv_toma(&h->s_cerrojo);
	if (h->sx1 <= h->sx0 || h->sy1 <= h->sy0) {
		h->sx0 = x0; h->sy0 = y0; h->sx1 = x1; h->sy1 = y1;
	} else {
		if (x0 < h->sx0) h->sx0 = x0;
		if (y0 < h->sy0) h->sy0 = y0;
		if (x1 > h->sx1) h->sx1 = x1;
		if (y1 > h->sy1) h->sy1 = y1;
	}
	hv_suelta(&h->s_cerrojo);
	pide(v, HV_P_SUCIO);
	return 0;
}

static void H64_DestroyWindowFramebuffer(_THIS, SDL_Window *window)
{
	(void)window;	/* (la memoria es la de la ventana: se va con ella) */
}

/* ---- el puntero: el de la flecha, o ninguno (SDL_ShowCursor(0)) ---- */
static SDL_Cursor *H64_CreateDefaultCursor(void)
{
	SDL_Cursor *c = SDL_calloc(1, sizeof *c);

	return c;
}

static SDL_Cursor *H64_CreateCursor(SDL_Surface *s, int hx, int hy)
{
	(void)s; (void)hx; (void)hy;
	return H64_CreateDefaultCursor();
}

static SDL_Cursor *H64_CreateSystemCursor(SDL_SystemCursor id)
{
	(void)id;
	return H64_CreateDefaultCursor();
}

static void H64_FreeCursor(SDL_Cursor *c)
{
	SDL_free(c);
}

static int H64_ShowCursor(SDL_Cursor *c)
{
	SDL_VideoDevice *d = SDL_GetVideoDevice();
	SDL_Window *w;

	if (!d)
		return 0;
	for (w = d->windows; w; w = w->next) {
		H64_Ventana *v = w->driverdata;

		if (v) {
			v->h->forma = c ? 0 : HV_FORMA_OCULTO;
			v->h->n_zonas = 0;
			pide(v, HV_P_PUNTERO);
		}
	}
	return 0;
}

/* ---- los sucesos ---- */
static void manda_utf8(Uint32 u)
{
	char t[8];
	int n = 0;

	if (u < 0x80) t[n++] = (char)u;
	else if (u < 0x800) { t[n++] = (char)(0xC0 | (u >> 6)); t[n++] = (char)(0x80 | (u & 63)); }
	else if (u < 0x10000) { t[n++] = (char)(0xE0 | (u >> 12)); t[n++] = (char)(0x80 | ((u >> 6) & 63)); t[n++] = (char)(0x80 | (u & 63)); }
	else { t[n++] = (char)(0xF0 | (u >> 18)); t[n++] = (char)(0x80 | ((u >> 12) & 63)); t[n++] = (char)(0x80 | ((u >> 6) & 63)); t[n++] = (char)(0x80 | (u & 63)); }
	t[n] = 0;
	SDL_SendKeyboardText(t);
}

static void un_suceso(SDL_Window *w, H64_Ventana *v, const hv_suceso *s)
{
	int b;

	switch (s->clase) {
	case HV_SO_CRUDA:
		if (s->tecla < SDL_arraysize(linux_scancode_table)) {
			SDL_Scancode c = linux_scancode_table[s->tecla];

			if (c != SDL_SCANCODE_UNKNOWN)
				SDL_SendKeyboardKey(s->veces ? SDL_PRESSED : SDL_RELEASED, c);
		}
		break;
	case SO_TECLA:
		/* el texto: las letras ya hechas (con los acentos y AltGr) */
		if (s->tecla >= 32 && s->tecla < SO_T_BASE && s->tecla != 127 && !(s->mods & 2) && SDL_EventState(SDL_TEXTINPUT, SDL_QUERY))
			manda_utf8(s->tecla);
		break;
	case SO_MUEVE:
	case SO_BAJA:
	case SO_SUBE:
		SDL_SetMouseFocus(w);
		SDL_SendMouseMotion(w, 0, 0, s->x, s->y);
		for (b = 0; b < 3; b++) {
			int bit = 1 << b, sb = b == 0 ? SDL_BUTTON_LEFT : b == 1 ? SDL_BUTTON_RIGHT : SDL_BUTTON_MIDDLE;

			if ((s->botones & bit) && !(v->botones & bit))
				SDL_SendMouseButton(w, 0, SDL_PRESSED, (Uint8)sb);
			else if (!(s->botones & bit) && (v->botones & bit))
				SDL_SendMouseButton(w, 0, SDL_RELEASED, (Uint8)sb);
		}
		v->botones = s->botones;
		break;
	case SO_RUEDA:
		SDL_SendMouseWheel(w, 0, 0.0f, (float)s->pasos, SDL_MOUSEWHEEL_NORMAL);
		break;
	case SO_CERRAR:
		SDL_SendWindowEvent(w, SDL_WINDOWEVENT_CLOSE, 0, 0);
		break;
	case SO_TAMANO:
		if (s->x > 0 && s->y > 0)
			SDL_SendWindowEvent(w, SDL_WINDOWEVENT_RESIZED, s->x, s->y);
		break;
	case SO_FOCO:
		if (s->foco) {
			SDL_SetKeyboardFocus(w);
		} else {
			if (SDL_GetKeyboardFocus() == w)
				SDL_SetKeyboardFocus(NULL);	/* (suelta lo pulsado) */
			if (SDL_GetMouseFocus() == w)
				SDL_SetMouseFocus(NULL);
		}
		break;
	case SO_SALE:
		SDL_SendQuit();
		break;
	}
}

static void H64_PumpEvents(_THIS)
{
	SDL_Window *w;

	if (!ctl)
		return;
	for (w = _this->windows; w; w = w->next) {
		H64_Ventana *v = w->driverdata;
		hv_ventana *h;
		hv_suceso s;

		if (!v)
			continue;
		h = v->h;
		while (h->ev_toma != h->ev_pon) {
			__sync_synchronize();
			SDL_memcpy(&s, (const void *)&h->ev[h->ev_toma % HV_COLA], sizeof s);
			__sync_synchronize();
			h->ev_toma++;
			un_suceso(w, v, &s);
		}
	}
	/* (si el servidor ya no está, se sale) */
	if (ctl->servidor > 0 && kill(ctl->servidor, 0) && errno == ESRCH) {
		ctl = NULL;
		SDL_SendQuit();
	}
}

/* ---- la pantalla ---- */
static int H64_VideoInit(_THIS)
{
	SDL_DisplayMode modo;

	SDL_zero(modo);
	modo.format = SDL_PIXELFORMAT_RGB888;
	modo.w = ctl ? ctl->pant_an : 1024;
	modo.h = ctl ? ctl->pant_al : 768;
	modo.refresh_rate = 60;
	if (SDL_AddBasicVideoDisplay(&modo) < 0)
		return -1;
	SDL_AddDisplayMode(&_this->displays[0], &modo);
	{
		SDL_Mouse *m = SDL_GetMouse();

		m->CreateCursor = H64_CreateCursor;
		m->CreateSystemCursor = H64_CreateSystemCursor;
		m->ShowCursor = H64_ShowCursor;
		m->FreeCursor = H64_FreeCursor;
		SDL_SetDefaultCursor(H64_CreateDefaultCursor());
	}
	return 0;
}

static void H64_VideoQuit(_THIS)
{
	(void)_this;
}

static int H64_GetDisplayUsableBounds(_THIS, SDL_VideoDisplay *display, SDL_Rect *r)
{
	(void)display;
	r->x = 0;
	r->y = 0;
	r->w = ctl ? ctl->libre_an : 1024;
	r->h = ctl ? ctl->libre_al - 30 : 700;
	return 0;
}

static void H64_DeleteDevice(SDL_VideoDevice *d)
{
	SDL_free(d);
}

static SDL_VideoDevice *H64_CreateDevice(void)
{
	SDL_VideoDevice *d;

	if (!conecta())
		return NULL;	/* (sin VENTANAS no hay vídeo) */
	d = SDL_calloc(1, sizeof *d);
	if (!d) {
		SDL_OutOfMemory();
		return NULL;
	}
	d->VideoInit = H64_VideoInit;
	d->VideoQuit = H64_VideoQuit;
	d->GetDisplayUsableBounds = H64_GetDisplayUsableBounds;
	d->PumpEvents = H64_PumpEvents;
	d->CreateSDLWindow = H64_CreateSDLWindow;
	d->SetWindowTitle = H64_SetWindowTitle;
	d->SetWindowSize = H64_SetWindowSize;
	d->SetWindowFullscreen = H64_SetWindowFullscreen;
	d->RaiseWindow = H64_RaiseWindow;
	d->DestroyWindow = H64_DestroyWindow;
	d->CreateWindowFramebuffer = H64_CreateWindowFramebuffer;
	d->UpdateWindowFramebuffer = H64_UpdateWindowFramebuffer;
	d->DestroyWindowFramebuffer = H64_DestroyWindowFramebuffer;
	d->free = H64_DeleteDevice;
	return d;
}

VideoBootStrap HISPA64_bootstrap = {
	"hispa64", "Hispa-64: las ventanas de VENTANAS",
	H64_CreateDevice,
	NULL
};

#endif /* SDL_VIDEO_DRIVER_HISPA64 */
