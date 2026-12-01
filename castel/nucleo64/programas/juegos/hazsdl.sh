#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/juegos/hazsdl.sh - Hispa-64, los juegos
# (docs/64/HISPA-64.md, «Los juegos»): SDL 2 (terceros/sdl2, zlib) para
# Hispa-64, con musl-gcc: build/sdl2-obj/libSDL2-2.0.so.0 (la compartida, la
# que usan los programas del paquete «juegos»), libSDL2.a (la estática) y sus
# cabeceras en build/sdl2-obj/arbol/include. Lo de Hispa-64 (sdl/):
#   SDL_config.h                    la configuración (en lugar de la de SDL)
#   video/SDL_hispa64video.c        el vídeo: las ventanas de VENTANAS
#   audio/SDL_hispa64audio.c        el sonido: /dev/dsp, con poca latencia
#   joystick/SDL_hispa64joystick.c  los mandos: /dev/input/js*
# Las fuentes de SDL no se tocan en terceros/: se copian a build/sdl2-obj/arbol
# y ahí se apuntan los tres drivers en sus listas (SDL_video.c, SDL_audio.c,
# SDL_joystick.c y sus cabeceras: una línea cada una; y en SDL_systhread.c, sin
# las prioridades de los hilos). Sin OpenGL (el
# renderer por software), sin hidapi, sin cargar bibliotecas.
# Uso: hazsdl.sh   (se rehace solo si cambia algo; sin «make -j»)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hazsdl.sh: sin musl (hazmusl.sh)" >&2; exit 1; }
F=${SDL_FUENTE:-$R/terceros/sdl2}
O=$R/build/sdl2-obj
A=$O/arbol
# la firma: lo de terceros, lo nuestro, este guion y el compilador
FIRMA=$( { cat "$F/SHA256SUMS" 2> /dev/null; find "$AQUI/sdl" "$AQUI/mandos.h" "$AQUI/../ventanas/hv.h" -type f -exec sha256sum {} + | sort; sha256sum "$0"; "$M" --version | head -1; } | sha256sum | cut -c1-16)
if [ -f "$O/libSDL2.a" ] && [ "$(cat "$O/.firma" 2> /dev/null)" = "$FIRMA" ]; then echo "hazsdl.sh: libSDL2.a (ya hecha)"; exit 0; fi
rm -rf "$O"; mkdir -p "$A"
cp -r "$F/include" "$F/src" "$A/"
cp "$AQUI/sdl/SDL_config.h" "$A/include/SDL_config.h"
mkdir -p "$A/src/video/hispa64" "$A/src/audio/hispa64" "$A/src/joystick/hispa64"
cp "$AQUI/sdl/video/SDL_hispa64video.c" "$A/src/video/hispa64/"
cp "$AQUI/sdl/audio/SDL_hispa64audio.c" "$A/src/audio/hispa64/"
cp "$AQUI/sdl/joystick/SDL_hispa64joystick.c" "$A/src/joystick/hispa64/"
# los tres drivers, en sus listas
python3 -I - "$A/src" <<'PY'
import sys
s = sys.argv[1]
def pon(archivo, antes, nuevo):
    t = open(f'{s}/{archivo}').read()
    assert t.count(antes) == 1, (archivo, antes)
    open(f'{s}/{archivo}', 'w').write(t.replace(antes, nuevo + antes))
pon('video/SDL_sysvideo.h', 'extern VideoBootStrap DUMMY_bootstrap;', 'extern VideoBootStrap HISPA64_bootstrap;\n')
pon('video/SDL_video.c', '#ifdef SDL_VIDEO_DRIVER_DUMMY\n    &DUMMY_bootstrap,', '#ifdef SDL_VIDEO_DRIVER_HISPA64\n    &HISPA64_bootstrap,\n#endif\n')
pon('audio/SDL_sysaudio.h', 'extern AudioBootStrap DUMMYAUDIO_bootstrap;', 'extern AudioBootStrap HISPA64AUDIO_bootstrap;\n')
pon('audio/SDL_audio.c', '#ifdef SDL_AUDIO_DRIVER_DUMMY\n    &DUMMYAUDIO_bootstrap,', '#ifdef SDL_AUDIO_DRIVER_HISPA64\n    &HISPA64AUDIO_bootstrap,\n#endif\n')
pon('joystick/SDL_sysjoystick.h', 'extern SDL_JoystickDriver SDL_DUMMY_JoystickDriver;', 'extern SDL_JoystickDriver SDL_HISPA64_JoystickDriver;\n')
pon('joystick/SDL_joystick.c', '#ifdef SDL_JOYSTICK_VIRTUAL\n    &SDL_VIRTUAL_JoystickDriver,', '#ifdef SDL_JOYSTICK_HISPA64\n    &SDL_HISPA64_JoystickDriver,\n#endif\n')
# (las prioridades de los hilos: Hispa-64 tiene las suyas, sin sched_getparam ni
# sched_setscheduler; SDL lo intentaba con el hilo del sonido)
pon('thread/pthread/SDL_systhread.c', 'int SDL_SYS_SetThreadPriority(SDL_ThreadPriority priority)\n{\n', '')
t = open(f'{s}/thread/pthread/SDL_systhread.c').read()
t = t.replace('int SDL_SYS_SetThreadPriority(SDL_ThreadPriority priority)\n{\n', 'int SDL_SYS_SetThreadPriority(SDL_ThreadPriority priority)\n{\n#ifdef SDL_HISPA64\n    return 0;\n#endif\n', 1)
open(f'{s}/thread/pthread/SDL_systhread.c', 'w').write(t)
PY
S=$A/src
LISTA="
SDL.c SDL_assert.c SDL_dataqueue.c SDL_error.c SDL_guid.c SDL_hints.c SDL_list.c SDL_log.c SDL_utils.c
atomic/SDL_atomic.c atomic/SDL_spinlock.c
audio/SDL_audio.c audio/SDL_audiocvt.c audio/SDL_audiodev.c audio/SDL_audiotypecvt.c audio/SDL_mixer.c audio/SDL_wave.c
audio/dummy/SDL_dummyaudio.c audio/hispa64/SDL_hispa64audio.c
cpuinfo/SDL_cpuinfo.c
dynapi/SDL_dynapi.c
events/SDL_clipboardevents.c events/SDL_displayevents.c events/SDL_dropevents.c events/SDL_events.c events/SDL_gesture.c
events/SDL_keyboard.c events/SDL_keysym_to_scancode.c events/SDL_mouse.c events/SDL_quit.c events/SDL_scancode_tables.c
events/SDL_touch.c events/SDL_windowevents.c events/imKStoUCS.c
file/SDL_rwops.c
filesystem/unix/SDL_sysfilesystem.c
haptic/SDL_haptic.c haptic/dummy/SDL_syshaptic.c
joystick/SDL_gamecontroller.c joystick/SDL_joystick.c joystick/controller_type.c joystick/SDL_steam_virtual_gamepad.c
joystick/virtual/SDL_virtualjoystick.c joystick/hispa64/SDL_hispa64joystick.c
loadso/dummy/SDL_sysloadso.c
locale/SDL_locale.c locale/dummy/SDL_syslocale.c
misc/SDL_url.c misc/dummy/SDL_sysurl.c
power/SDL_power.c
render/SDL_d3dmath.c render/SDL_render.c render/SDL_yuv_sw.c
render/software/SDL_blendfillrect.c render/software/SDL_blendline.c render/software/SDL_blendpoint.c render/software/SDL_drawline.c
render/software/SDL_drawpoint.c render/software/SDL_render_sw.c render/software/SDL_rotate.c render/software/SDL_triangle.c
sensor/SDL_sensor.c sensor/dummy/SDL_dummysensor.c
stdlib/SDL_crc16.c stdlib/SDL_crc32.c stdlib/SDL_getenv.c stdlib/SDL_iconv.c stdlib/SDL_malloc.c stdlib/SDL_mslibc.c
stdlib/SDL_qsort.c stdlib/SDL_stdlib.c stdlib/SDL_string.c stdlib/SDL_strtokr.c
core/linux/SDL_threadprio.c
thread/SDL_thread.c thread/pthread/SDL_syscond.c thread/pthread/SDL_sysmutex.c thread/pthread/SDL_syssem.c
thread/pthread/SDL_systhread.c thread/pthread/SDL_systls.c
timer/SDL_timer.c timer/unix/SDL_systimer.c
video/SDL_RLEaccel.c video/SDL_blit.c video/SDL_blit_0.c video/SDL_blit_1.c video/SDL_blit_A.c video/SDL_blit_N.c
video/SDL_blit_auto.c video/SDL_blit_copy.c video/SDL_blit_slow.c video/SDL_bmp.c video/SDL_clipboard.c video/SDL_egl.c
video/SDL_fillrect.c video/SDL_pixels.c video/SDL_rect.c video/SDL_shape.c video/SDL_stretch.c video/SDL_surface.c
video/SDL_video.c video/SDL_vulkan_utils.c video/SDL_yuv.c
video/yuv2rgb/yuv_rgb_lsx.c video/yuv2rgb/yuv_rgb_sse.c video/yuv2rgb/yuv_rgb_std.c
video/hispa64/SDL_hispa64video.c
"
CF="-std=gnu11 -O2 -g0 -fPIC -fno-stack-protector -ffunction-sections -fdata-sections -DDYNAPI_NEEDS_DLOPEN -D_REENTRANT -DHAVE_LINUX_VERSION_H=0"
INC="-I$A/include -I$S -I$AQUI -I$AQUI/../ventanas"
OBJS=""
for f in $LISTA; do
  [ -f "$S/$f" ] || continue
  o=$O/$(echo "${f%.c}" | tr / _).o
  # shellcheck disable=SC2086
  "$M" $CF -w $INC -c "$S/$f" -o "$o"
  OBJS="$OBJS $o"
done
# shellcheck disable=SC2086
ar rcs "$O/libSDL2.a" $OBJS
# y compartida (la que usan los programas del paquete: una copia de SDL para todos)
# shellcheck disable=SC2086
"$M" -shared -Wl,-soname,libSDL2-2.0.so.0 -Wl,--gc-sections -Wl,-z,pack-relative-relocs -o "$O/libSDL2-2.0.so.0" $OBJS -lm 2> /dev/null \
  || "$M" -shared -Wl,-soname,libSDL2-2.0.so.0 -Wl,--gc-sections -o "$O/libSDL2-2.0.so.0" $OBJS -lm
strip --strip-unneeded "$O/libSDL2-2.0.so.0"
ln -sf libSDL2-2.0.so.0 "$O/libSDL2.so"
echo "$FIRMA" > "$O/.firma"
echo "hazsdl.sh: libSDL2.a ($(stat -c %s "$O/libSDL2.a") octetos) y libSDL2-2.0.so.0 ($(stat -c %s "$O/libSDL2-2.0.so.0") octetos), $(echo $OBJS | wc -w) objetos"
