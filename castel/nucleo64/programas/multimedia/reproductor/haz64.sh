#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/reproductor/haz64.sh SALIDA - el Reproductor de Hispa-64
# (REPRODUC), con el compilador cruzado de Hispa-64 (estático):
#   - el «mundo del motor»: el motor del Reproductor de Hispa-Pentium
#     (castel/nucleo32/reproductor, tal cual: lista, motor, decod, dsp,
#     etiquetas...; minimp3, stb_vorbis, dr_flac y libxmp-lite) con rp_so64.c
#     (POSIX y /dev/dsp) y lo nuevo (puente.c, red.c, radio.c, podcast.c,
#     video.c con pl_mpeg, bib.c), juntado en un objeto con ld -r y con solo
#     los rpx_* a la vista (objcopy -G): sus so_* no chocan con los de la
#     oficina;
#   - la ventana (ventana64.c, car.c) con la biblioteca de la oficina
#     (oficina/comun con OFI_HOY y so_hispa64.c: comun/oficina64.sh).
# Las carátulas con multimedia/comun/imagenes.c (WebP, AVIF...) si está y se
# compila; si no, con la de la oficina (JPEG, PNG, GIF, BMP).
# Deja SALIDA/REPRODUC; la última línea, «hechos: REPRODUC». Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
# shellcheck source=../comun/oficina64.sh
. "$AQUI/../comun/oficina64.sh"
S=$1
[ -n "$S" ] || { echo "uso: haz64.sh SALIDA" >&2; exit 2; }
[ -x "$CC" ] || { echo "hechos: (sin el compilador cruzado)"; exit 0; }
mkdir -p "$S" "$MMO/repro"
O=$MMO/repro
T=$R/terceros
RD=$R/castel/nucleo32/reproductor
LD=$CR/bin/x86_64-hispa64-musl-ld
OBJCOPY=$CR/bin/x86_64-hispa64-musl-objcopy
# compila FUENTE OBJETO [opciones]: si ha cambiado (o alguna cabecera)
rcompila() {
  local c=$1 o=$2
  shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$AQUI" "$RD" "$OFI/comun" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice "$CC" -std=gnu11 -O2 -g0 -fno-stack-protector "$@" -c "$c" -o "$o"
  fi
}
# ---- el mundo del motor ----
EM="-I$RD -I$AQUI -I$T/minimp3 -I$T/stb_vorbis -I$T/dr_flac -I$T/stb -I$T/libxmp-lite/include/libxmp-lite -I$T/pl_mpeg -D_GNU_SOURCE"
X=$T/libxmp-lite/src
MOT=""
for f in virtual format period player read_event misc dataio lfo scan control filter effects mixer mix_all load_helpers load filetype hio smix memio; do
  # shellcheck disable=SC2086
  rcompila "$X/$f.c" "$O/x_$f.o" -w -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC $EM; MOT="$MOT $O/x_$f.o"; done
for f in common itsex sample xm_load mod_load s3m_load it_load; do
  # shellcheck disable=SC2086
  rcompila "$X/loaders/$f.c" "$O/xl_$f.o" -w -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC $EM; MOT="$MOT $O/xl_$f.o"; done
for f in util decod dmp3 dvorbis dflac dmod etiquetas lista dsp motor; do
  # shellcheck disable=SC2086
  rcompila "$RD/$f.c" "$O/m_$f.o" -w $EM; MOT="$MOT $O/m_$f.o"; done
for f in rp_so64 puente red radio podcast video bib; do
  w=$W; [ $f = video ] && w="$W -Wno-implicit-fallthrough"
  # shellcheck disable=SC2086
  rcompila "$AQUI/$f.c" "$O/r_$f.o" $w $EM; MOT="$MOT $O/r_$f.o"; done
# shellcheck disable=SC2086
rcompila "$AQUI/radio_ogg.c" "$O/radio_ogg0.o" -w $EM
"$LD" -r -o "$O/radio_ogg.o" "$O/radio_ogg0.o"
"$OBJCOPY" --wildcard -G 'rpv_*' "$O/radio_ogg.o"
# shellcheck disable=SC2086
"$LD" -r -o "$O/motor_todo.o" $MOT "$O/radio_ogg.o"
"$OBJCOPY" --wildcard -G 'rpx_*' "$O/motor_todo.o"
# ---- la ventana ----
mm_oficina texto ttf letras lienzo imagen ui iconos cinta hoy orto
VF="$CF $W $INC_OFI -I$AQUI"
EXTRA=""
# (las carátulas con imagenes.c y heif.c: también WebP, AVIF y HEIC; el HEVC,
# con el ayudante DE265 aparte, por la licencia de libde265)
if [ "${RP_SIN_MM:-0}" != 1 ] && mm_libs; then
  MM_CF=$(grep '^inc: ' "$MMO/libs.txt" | sed 's/^inc: //')
  for c in imagenes heif; do
    # shellcheck disable=SC2086
    mm_compila "$MM/comun/$c.c" "$O/$c.o" -w $INC_OFI $MM_CF -pthread
  done
  VF="$VF -DRP_CON_MM"
  EXTRA="$O/imagenes.o $O/heif.o $MM_LIBS"
fi
# shellcheck disable=SC2086
nice "$CC" $VF -c "$AQUI/ventana64.c" -o "$O/ventana64.o"
# shellcheck disable=SC2086
nice "$CC" $VF -c "$AQUI/car.c" -o "$O/car.o"
# shellcheck disable=SC2086
nice "$CC" -static -o "$S/REPRODUC" "$O/ventana64.o" "$O/car.o" $OFI_OBJS "$O/motor_todo.o" $EXTRA -lm
"$TIRA" --strip-unneeded "$S/REPRODUC"
echo "hechos: REPRODUC"
