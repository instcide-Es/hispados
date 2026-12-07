/* sys/audioio.h - (CAPA-BSD) lo del sonido que comparten un controlador de
 * BSD y quien lo maneja: el modo (tocar, grabar) y el mezclador (sus
 * controles, sus clases y los nombres de siempre: «outputs», «master»,
 * «mute»...). Es la interfaz que esperan los controladores de sonido de
 * OpenBSD; escrita para Hispa-Pentium (aquí no hay /dev/audio ni ioctl): el
 * audioio.h de BSD lleva en su texto la cláusula de la «publicidad» y NO se
 * ha traído.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_AUDIOIO_H_
#define _HISPA_BSD_SYS_AUDIOIO_H_
#include <sys/types.h>

#define AUMODE_PLAY 0x01
#define AUMODE_RECORD 0x02

#define MAX_AUDIO_DEV_LEN 16
#define AUDIO_MIN_GAIN 0
#define AUDIO_MAX_GAIN 255

/* ---- el mezclador ---- */
typedef struct mixer_level {
	int num_channels;
	u_char level[8];
} mixer_level_t;
#define AUDIO_MIXER_LEVEL_MONO 0
#define AUDIO_MIXER_LEVEL_LEFT 0
#define AUDIO_MIXER_LEVEL_RIGHT 1

typedef struct audio_mixer_name {
	char name[MAX_AUDIO_DEV_LEN];
	int msg_id;
} audio_mixer_name_t;

#define AUDIO_MIXER_CLASS 0		/* una clase de controles («outputs») */
#define AUDIO_MIXER_ENUM 1		/* uno de varios (sí/no, una fuente) */
#define AUDIO_MIXER_SET 2		/* varios a la vez */
#define AUDIO_MIXER_VALUE 3		/* un nivel, de 0 a 255 */
#define AUDIO_MIXER_LAST -1

typedef struct mixer_devinfo {
	int index;
	audio_mixer_name_t label;
	int type;
	int mixer_class;
	int next, prev;
	union {
		struct audio_mixer_enum {
			int num_mem;
			struct {
				audio_mixer_name_t label;
				int ord;
			} member[32];
		} e;
		struct audio_mixer_set {
			int num_mem;
			struct {
				audio_mixer_name_t label;
				int mask;
			} member[32];
		} s;
		struct audio_mixer_value {
			audio_mixer_name_t units;
			int num_channels;
			int delta;
		} v;
	} un;
} mixer_devinfo_t;

typedef struct mixer_ctrl {
	int dev;
	int type;
	union {
		int ord;
		int mask;
		mixer_level_t value;
	} un;
} mixer_ctrl_t;

/* ---- los nombres de los controles y de sus clases ---- */
#define AudioNmicrophone "mic"
#define AudioNline "line"
#define AudioNcd "cd"
#define AudioNdac "dac"
#define AudioNaux "aux"
#define AudioNrecord "record"
#define AudioNvolume "volume"
#define AudioNmonitor "monitor"
#define AudioNtreble "treble"
#define AudioNmid "mid"
#define AudioNbass "bass"
#define AudioNbassboost "bassboost"
#define AudioNspeaker "spkr"
#define AudioNheadphone "hp"
#define AudioNoutput "output"
#define AudioNinput "input"
#define AudioNmaster "master"
#define AudioNstereo "stereo"
#define AudioNmono "mono"
#define AudioNloudness "loudness"
#define AudioNspatial "spatial"
#define AudioNsurround "surround"
#define AudioNpseudo "pseudo"
#define AudioNmute "mute"
#define AudioNenhanced "enhanced"
#define AudioNpreamp "preamp"
#define AudioNon "on"
#define AudioNoff "off"
#define AudioNmode "mode"
#define AudioNsource "source"
#define AudioNfmsynth "fmsynth"
#define AudioNwave "wave"
#define AudioNmidi "midi"
#define AudioNmixerout "mixerout"
#define AudioNswap "swap"
#define AudioNagc "agc"
#define AudioNdelay "delay"
#define AudioNselect "select"
#define AudioNvideo "video"
#define AudioNcenter "center"
#define AudioNdepth "depth"
#define AudioNlfe "lfe"
#define AudioNextamp "extamp"

#define AudioCinputs "inputs"
#define AudioCoutputs "outputs"
#define AudioCrecord "record"
#define AudioCmonitor "monitor"
#define AudioCequalization "equalization"
#endif
