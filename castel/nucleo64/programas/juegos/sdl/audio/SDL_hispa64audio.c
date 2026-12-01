/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/juegos/sdl/audio/SDL_hispa64audio.c - Hispa-64, los
 * juegos: el sonido de SDL 2 en Hispa-64 («hispa64»; docs/64/HISPA-64.md,
 * «Los juegos»): /dev/dsp del núcleo (OSS: cada programa, una voz de la
 * mezcla de Hda64), con **poca latencia**: SNDCTL_DSP_SETFRAGMENT pone el
 * tope de lo que va por delante (cuatro bloques de SDL: con 512 muestras
 * a 48 kHz, unos 43 ms), y write espera (de 5 en 5 ms) a que quepa: el hilo
 * del sonido de SDL va al paso de la tarjeta, sin llenar el anillo entero.
 * Con HISPA_SONIDO_CUENTA=1 en el entorno, al cerrar dice por stderr los
 * bloques y los cortes (las veces que la tarjeta ha alcanzado a esta voz:
 * SNDCTL_DSP_GETERROR, que cuenta el núcleo), y lo que ha ido por delante. */
#include "../../SDL_internal.h"

#ifdef SDL_AUDIO_DRIVER_HISPA64

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>

/* (los de OSS que se usan: los números de Linux; musl no trae linux/soundcard.h) */
#define AFMT_S16_LE 0x10
#define SNDCTL_DSP_SPEED 0xC0045002u
#define SNDCTL_DSP_SETFMT 0xC0045005u
#define SNDCTL_DSP_CHANNELS 0xC0045006u
#define SNDCTL_DSP_SETFRAGMENT 0xC004500Au
#define SNDCTL_DSP_GETODELAY 0x80045017u
#define SNDCTL_DSP_GETERROR 0x80705019u	/* (audio_errinfo, 112 octetos: play_underruns el primero) */

#include "SDL_timer.h"
#include "SDL_audio.h"
#include "../SDL_audio_c.h"
#include "../SDL_sysaudio.h"
#undef _THIS
#define _THIS SDL_AudioDevice *this

struct SDL_PrivateAudioData {
	int fd;
	Uint8 *mezcla;
	int largo;
	int cuenta;
	unsigned long bloques, cortes, retraso_min, retraso_max, retraso_suma;
};

static int H64A_OpenDevice(_THIS, const char *nombre)
{
	struct SDL_PrivateAudioData *h;
	int v, frag, n;

	(void)nombre;
	if (this->iscapture)
		return SDL_SetError("hispa64: sin grabar");
	h = SDL_calloc(1, sizeof *h);
	if (!h)
		return SDL_OutOfMemory();
	this->hidden = h;
	h->fd = open("/dev/dsp", O_WRONLY | O_CLOEXEC);
	if (h->fd < 0)
		return SDL_SetError("no se abre /dev/dsp: %s", strerror(errno));
	v = AFMT_S16_LE;
	ioctl(h->fd, SNDCTL_DSP_SETFMT, &v);
	this->spec.format = AUDIO_S16LSB;
	if (this->spec.channels > 2)
		this->spec.channels = 2;
	v = this->spec.channels;
	if (ioctl(h->fd, SNDCTL_DSP_CHANNELS, &v) < 0 || v < 1 || v > 2)
		return SDL_SetError("/dev/dsp: SNDCTL_DSP_CHANNELS");
	this->spec.channels = (Uint8)v;
	v = this->spec.freq;
	if (ioctl(h->fd, SNDCTL_DSP_SPEED, &v) < 0)
		return SDL_SetError("/dev/dsp: SNDCTL_DSP_SPEED");
	this->spec.freq = v;
	SDL_CalculateAudioSpec(&this->spec);
	/* el tope de lo que va por delante: 4 bloques de SDL (en potencia de 2):
	 * con el tic de 10 ms del núcleo, 3 se quedaban justos con el equipo cargado */
	for (frag = 7; (1 << frag) < (int)this->spec.size && frag < 16; frag++)
		;
	frag |= 4 << 16;
	ioctl(h->fd, SNDCTL_DSP_SETFRAGMENT, &frag);
	h->largo = (int)this->spec.size;
	h->mezcla = SDL_malloc((size_t)h->largo);
	if (!h->mezcla)
		return SDL_OutOfMemory();
	SDL_memset(h->mezcla, this->spec.silence, (size_t)h->largo);
	h->cuenta = SDL_getenv("HISPA_SONIDO_CUENTA") != NULL;
	h->retraso_min = ~0ul;
	n = 0;
	(void)n;
	return 0;
}

static void H64A_PlayDevice(_THIS)
{
	struct SDL_PrivateAudioData *h = this->hidden;
	int escrito = 0, r;

	if (h->cuenta) {
		int d = 0;

		if (ioctl(h->fd, SNDCTL_DSP_GETODELAY, &d) == 0) {
			if ((unsigned long)d < h->retraso_min) h->retraso_min = (unsigned long)d;
			if ((unsigned long)d > h->retraso_max) h->retraso_max = (unsigned long)d;
			h->retraso_suma += (unsigned long)d;
		}
	}
	while (escrito < h->largo) {
		r = (int)write(h->fd, h->mezcla + escrito, (size_t)(h->largo - escrito));
		if (r < 0) {
			if (errno == EINTR)
				continue;
			SDL_OpenedAudioDeviceDisconnected(this);
			return;
		}
		escrito += r;
	}
	h->bloques++;
}

static Uint8 *H64A_GetDeviceBuf(_THIS)
{
	return this->hidden->mezcla;
}

static void H64A_CloseDevice(_THIS)
{
	struct SDL_PrivateAudioData *h = this->hidden;

	if (h->cuenta && h->bloques) {
		int tb = this->spec.channels * 2, hz = this->spec.freq;
		int e[28];

		/* los cortes: las veces que la tarjeta ha alcanzado a esta voz (el núcleo los cuenta) */
		memset(e, 0, sizeof e);
		if (ioctl(h->fd, SNDCTL_DSP_GETERROR, e) == 0)
			h->cortes = (unsigned long)e[0];

		fprintf(stderr, "SDL hispa64: el sonido: %lu bloques de %d muestras a %d Hz, %lu cortes; por delante, de %lu a %lu ms (%lu de media)\n",
			h->bloques, this->spec.samples, hz, h->cortes,
			h->retraso_min / (unsigned long)tb * 1000 / (unsigned long)hz, h->retraso_max / (unsigned long)tb * 1000 / (unsigned long)hz,
			h->retraso_suma / h->bloques / (unsigned long)tb * 1000 / (unsigned long)hz);
	}
	if (h->fd >= 0)
		close(h->fd);
	SDL_free(h->mezcla);
	SDL_free(h);
}

static SDL_bool H64A_Init(SDL_AudioDriverImpl *impl)
{
	if (access("/dev/dsp", F_OK) != 0) {
		int fd = open("/dev/dsp", O_WRONLY | O_CLOEXEC);

		if (fd < 0)
			return SDL_FALSE;
		close(fd);
	}
	impl->OpenDevice = H64A_OpenDevice;
	impl->PlayDevice = H64A_PlayDevice;
	impl->GetDeviceBuf = H64A_GetDeviceBuf;
	impl->CloseDevice = H64A_CloseDevice;
	impl->OnlyHasDefaultOutputDevice = SDL_TRUE;
	return SDL_TRUE;
}

AudioBootStrap HISPA64AUDIO_bootstrap = {
	"hispa64", "Hispa-64: /dev/dsp (la mezcla del núcleo)", H64A_Init, SDL_FALSE
};

#endif /* SDL_AUDIO_DRIVER_HISPA64 */
