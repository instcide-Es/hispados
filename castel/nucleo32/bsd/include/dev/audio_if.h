/* dev/audio_if.h - (CAPA-BSD) la interfaz entre un controlador de sonido de
 * OpenBSD y quien lo maneja (allí, audio(4); aquí, bsd/audio.c): los
 * parámetros del sonido (audio_params) y la tabla de funciones que da el
 * controlador (audio_hw_if). Los nombres de los campos son los que usan los
 * controladores al rellenarla («.open = ...», «.trigger_output = ...»).
 * Escrita para Hispa-Pentium: el audio_if.h de OpenBSD/NetBSD lleva la
 * licencia BSD de 4 cláusulas (la de la «publicidad»), que no casa con la
 * GPL, y por eso NO se ha traído.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_DEV_AUDIO_IF_H_
#define _HISPA_BSD_DEV_AUDIO_IF_H_
#include <sys/types.h>
#include <sys/mutex.h>

struct device;
struct mixer_devinfo;
struct mixer_ctrl;

/* cuántos octetos ocupa una muestra de tantos bits */
#define AUDIO_BPS(bits) (bits) <= 8 ? 1 : ((bits) <= 16 ? 2 : 4)

#define AUDIO_ENCODING_NONE 0
#define AUDIO_ENCODING_ULAW 1
#define AUDIO_ENCODING_ALAW 2
#define AUDIO_ENCODING_SLINEAR_LE 6	/* con signo, el octeto bajo delante */
#define AUDIO_ENCODING_SLINEAR_BE 7
#define AUDIO_ENCODING_ULINEAR_LE 8	/* sin signo */
#define AUDIO_ENCODING_ULINEAR_BE 9

struct audio_params {
	u_long sample_rate;		/* muestras por segundo */
	u_int encoding;			/* AUDIO_ENCODING_* */
	u_int precision;		/* bits de cada muestra */
	u_int bps;			/* octetos de cada muestra */
	u_int msb;			/* ¿la muestra va pegada arriba? */
	u_int channels;			/* 1 o 2 (o más) */
};

/* lo que da el controlador (lo que no tenga, a cero). Primer argumento, el
 * suyo (el «hdl» de audio_attach_mi) */
struct audio_hw_if {
	int (*open)(void *, int);
	void (*close)(void *);
	/* los parámetros para tocar y para grabar; puede cambiarlos por los
	 * que de verdad da (la frecuencia más cercana...) */
	int (*set_params)(void *, int, int, struct audio_params *, struct audio_params *);
	int (*round_blocksize)(void *, int);
	int (*commit_settings)(void *);
	/* la manera antigua de empezar (bloque a bloque) */
	int (*init_output)(void *, void *, int);
	int (*init_input)(void *, void *, int);
	int (*start_output)(void *, void *, int, void (*)(void *), void *);
	int (*start_input)(void *, void *, int, void (*)(void *), void *);
	int (*halt_output)(void *);
	int (*halt_input)(void *);
	/* el mezclador */
	int (*set_port)(void *, struct mixer_ctrl *);
	int (*get_port)(void *, struct mixer_ctrl *);
	int (*query_devinfo)(void *, struct mixer_devinfo *);
	/* la memoria del anillo (de DMA) */
	void *(*allocm)(void *, int, size_t, int, int);
	void (*freem)(void *, void *, int);
	size_t (*round_buffersize)(void *, int, size_t);
	/* la DMA dando vueltas a un anillo (principio, final, bloque) y una
	 * función a la que avisar al acabar cada bloque */
	int (*trigger_output)(void *, void *, void *, int, void (*)(void *), void *, struct audio_params *);
	int (*trigger_input)(void *, void *, void *, int, void (*)(void *), void *, struct audio_params *);
	void (*copy_output)(void *, size_t);
	void (*underrun)(void *);
	unsigned int (*set_blksz)(void *, int, struct audio_params *, struct audio_params *, unsigned int);
	unsigned int (*set_nblks)(void *, int, struct audio_params *, unsigned int, unsigned int);
	size_t (*display_name)(void *, char *, size_t);
};

struct audio_attach_args {
	int type;
	const void *hwif;
	void *hdl;
	void *cookie;
};
#define AUDIODEV_TYPE_AUDIO 0
#define AUDIODEV_TYPE_MIDI 1
#define AUDIODEV_TYPE_OPL 2
#define AUDIODEV_TYPE_MPU 3
#define AUDIODEV_TYPE_RADIO 4

/* el controlador se presenta a quien lo maneja */
struct device *audio_attach_mi(const struct audio_hw_if *, void *, void *, struct device *);
int audioprint(void *, const char *);

extern struct mutex audio_lock;
#endif
