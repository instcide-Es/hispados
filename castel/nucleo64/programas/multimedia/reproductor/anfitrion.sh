#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/reproductor/anfitrion.sh SALIDA [asan|rapido]
# El Reproductor de Hispa-64 en el anfitrión (Linux), para las pruebas:
#   SALIDA            la ventana (con la de mentira de oficina/comun/
#                     so_anfitrion.c: OFI_GUION, OFI_CAPTURAS, OFI_VENTANA;
#                     el sonido a REPRO_DSP=archivo.wav)
#   SALIDA-prueba     el motor sin ventana (prueba64.c: tocar a un .WAV, la
#                     radio, el vídeo, los podcasts, la biblioteca)
# Como haz64.sh: el «mundo del motor» (castel/nucleo32/reproductor, tal
# cual, con rp_so64.c y lo nuevo) en un objeto con solo los rpx_* a la
# vista (ld -r y objcopy -G), y la ventana con la oficina. Con ASan y UBSan
# por defecto. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../../..")
SAL=$(readlink -f "${1:?uso: anfitrion.sh SALIDA [asan|rapido]}")
MODO=${2:-asan}
O=$(dirname "$SAL")/obj-repro-$MODO
mkdir -p "$O"
T=$R/terceros
RD=$R/castel/nucleo32/reproductor
OFI=$R/castel/nucleo32/oficina
MM=$R/castel/nucleo64/programas/multimedia
if [ "$MODO" = asan ]; then BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
else BF="-O2 -g"; fi
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers"
# compila FUENTE OBJETO OPCIONES...: si ha cambiado (o alguna cabecera de sus carpetas)
compila() {
  local c=$1 o=$2
  shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$AQUI" "$RD" "$OFI/comun" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice gcc -std=gnu11 $BF "$@" -c "$c" -o "$o"
  fi
}
# ---- el mundo del motor ----
EM="-I$RD -I$AQUI -I$T/minimp3 -I$T/stb_vorbis -I$T/dr_flac -I$T/stb -I$T/libxmp-lite/include/libxmp-lite -I$T/pl_mpeg -D_GNU_SOURCE"
X=$T/libxmp-lite/src
MOT=""
for f in virtual format period player read_event misc dataio lfo scan control filter effects mixer mix_all load_helpers load filetype hio smix memio; do
  compila "$X/$f.c" "$O/x_$f.o" -w -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC $EM; MOT="$MOT $O/x_$f.o"; done
for f in common itsex sample xm_load mod_load s3m_load it_load; do
  compila "$X/loaders/$f.c" "$O/xl_$f.o" -w -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC $EM; MOT="$MOT $O/xl_$f.o"; done
for f in util decod dmp3 dvorbis dflac dmod etiquetas lista dsp motor; do
  compila "$RD/$f.c" "$O/m_$f.o" $W -Wno-unused-variable $EM; MOT="$MOT $O/m_$f.o"; done
for f in rp_so64 puente red radio podcast video bib; do
  w=$W; [ $f = video ] && w="$W -Wno-unused-parameter -Wno-implicit-fallthrough"
  compila "$AQUI/$f.c" "$O/r_$f.o" $w $EM; MOT="$MOT $O/r_$f.o"; done
# (la otra copia de stb_vorbis, con lo de a poco: solo rpv_* a la vista)
compila "$AQUI/radio_ogg.c" "$O/radio_ogg0.o" -w $EM
ld -r -o "$O/radio_ogg.o" "$O/radio_ogg0.o"
objcopy --wildcard -G 'rpv_*' "$O/radio_ogg.o"
# shellcheck disable=SC2086
ld -r -o "$O/motor_todo.o" $MOT "$O/radio_ogg.o"
objcopy --wildcard -G 'rpx_*' "$O/motor_todo.o"
# ---- la ventana, con la oficina ----
python3 -I "$OFI/comun/haz_letras.py" "$T/dejavu" "$O/letras_dejavu.c"
VF="-DOFI_HOY -I$OFI/comun -I$AQUI -I$MM/comun -I$T/miniz -I$T/stb"
VEN=""
for c in texto ttf letras lienzo imagen ui iconos cinta hoy orto; do
  w=$W; case $c in letras|imagen) w=-w ;; esac
  compila "$OFI/comun/$c.c" "$O/o_$c.o" $w $VF; VEN="$VEN $O/o_$c.o"; done
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w $VF
compila "$OFI/comun/so_anfitrion.c" "$O/o_so_anfitrion.o" $W $VF
# (las carátulas con multimedia/comun/imagenes.c y heif.c, como en Hispa-64;
# el HEVC de las HEIC, con el ayudante DE265 aparte)
"$MM/comun/hazlibs.sh" anfitrion > "$O/libs.txt" 2>&1 || { tail -3 "$O/libs.txt" >&2; exit 1; }
MMI=$(grep '^inc: ' "$O/libs.txt" | sed 's/^inc: //')
MML=$(grep '^libs: ' "$O/libs.txt" | sed 's/^libs: //')
for c in imagenes heif; do compila "$MM/comun/$c.c" "$O/mm_$c.o" -w -D_GNU_SOURCE -pthread $VF $MMI; VEN="$VEN $O/mm_$c.o"; done
VF="$VF -DRP_CON_MM"
for f in ventana64 car; do compila "$AQUI/$f.c" "$O/v_$f.o" $W $VF; VEN="$VEN $O/v_$f.o"; done
# shellcheck disable=SC2086
nice gcc $BF -o "$SAL" $VEN "$O/letras_dejavu.o" "$O/o_so_anfitrion.o" "$O/motor_todo.o" $MML -lm
# ---- el motor sin ventana (las pruebas) ----
compila "$AQUI/pruebas/prueba64.c" "$O/prueba64.o" $W -I"$AQUI"
nice gcc $BF -o "$SAL-prueba" "$O/prueba64.o" "$O/motor_todo.o" -lm
echo "anfitrion.sh: $SAL $SAL-prueba"
