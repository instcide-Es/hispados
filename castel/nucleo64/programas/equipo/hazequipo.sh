#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/equipo/hazequipo.sh - Hispa-64: ARCHIVOS (EQUIPO) y
# AJUSTES, con la biblioteca de la oficina de hoy (oficina/comun, con
# OFI_HOY: el tema claro y oscuro, la letra a la escala) y las piezas
# comunes de equipo/piezas.c.
#   hazequipo.sh SALIDA                      para Hispa-64 (musl, estáticos):
#                                            SALIDA/EQUIPO y SALIDA/AJUSTES
#   hazequipo.sh --anfitrion CARPETA [asan|rapido]
#                                            para Linux (las pruebas, con
#                                            comun/so_anfitrion.c: la ventana
#                                            de mentira con su guion):
#                                            CARPETA/equipo y CARPETA/ajustes
# Sin «make -j». Dice en la última línea lo que ha hecho («hechos: ...»).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
OFI=$R/castel/nucleo32/oficina
COMUN="texto ttf letras lienzo imagen ui iconos cinta orto hoy"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
if [ "${1:-}" = --anfitrion ]; then
  S=${2:?uso: hazequipo.sh --anfitrion CARPETA [asan|rapido]}
  MODO=${3:-asan}
  CC=gcc
  O=$S/obj-$MODO
  if [ "$MODO" = asan ]; then
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_HOY"
  else
    CF="-std=gnu11 -O2 -g -DOFI_HOY"
  fi
  SO=so_anfitrion
  LF="$CF -pthread"
else
  S=${1:?uso: hazequipo.sh SALIDA}
  CC=$R/build/musl/bin/musl-gcc
  [ -x "$CC" ] || { echo "hechos: (sin musl)"; exit 0; }
  O=$R/build/ventanas-obj/equipo
  CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY"
  SO=so_hispa64
  LF="-static"
fi
mkdir -p "$O" "$S"
INC="-I$OFI/comun -I$AQUI -I$AQUI/../ajustes -I$AQUI/../ventanas -I$AQUI/../wifi -I$AQUI/../usuarios -I$R/terceros/stb -I$R/terceros/miniz"
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
OBJS=""
# compila FUENTE.c OBJETO [-w]
compila() {
  local c=$1 o=$2 w=$W
  [ "${3:-}" = "-w" ] && w="-w"
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$CC" $CF $w $INC -c "$c" -o "$o"
  fi
}
BASE=""
for c in $COMUN; do
  f=""; case $c in letras|imagen) f="-w";; esac
  compila "$OFI/comun/$c.c" "$O/comun_$c.o" $f; BASE="$BASE $O/comun_$c.o"
done
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w
compila "$OFI/comun/$SO.c" "$O/$SO.o"
BASE="$BASE $O/letras_dejavu.o $O/$SO.o"
for c in piezas ops eq_pinta eq_hace equipo; do
  compila "$AQUI/$c.c" "$O/$c.o"
done
# shellcheck disable=SC2086
"$CC" $LF -o "$S/$( [ "${1:-}" = --anfitrion ] && echo equipo || echo EQUIPO)" "$O/equipo.o" "$O/eq_hace.o" "$O/eq_pinta.o" "$O/ops.o" "$O/piezas.o" $BASE -lm -lpthread
HECHOS="EQUIPO"
if [ -f "$AQUI/../ajustes/ajustes.c" ]; then
  AJ=$AQUI/../ajustes
  AJO=""
  for c in $(cd "$AJ" && ls ./*.c | sed 's|^\./||; s|\.c$||'); do
    if [ ! -f "$O/aj_$c.o" ] || [ "$AJ/$c.c" -nt "$O/aj_$c.o" ] || [ -n "$(find "$AJ" "$AQUI" -name '*.h' -newer "$O/aj_$c.o" 2> /dev/null | head -1)" ]; then
      # shellcheck disable=SC2086
      "$CC" $CF $W $INC -I"$AJ" -c "$AJ/$c.c" -o "$O/aj_$c.o"
    fi
    AJO="$AJO $O/aj_$c.o"
  done
  # shellcheck disable=SC2086
  "$CC" $LF -o "$S/$( [ "${1:-}" = --anfitrion ] && echo ajustes || echo AJUSTES)" $AJO "$O/piezas.o" "$O/ops.o" $BASE -lm -lpthread
  HECHOS="$HECHOS AJUSTES"
fi
if [ "${1:-}" != --anfitrion ]; then
  strip --strip-unneeded "$S/EQUIPO"
  [ -f "$S/AJUSTES" ] && strip --strip-unneeded "$S/AJUSTES"
fi
echo "hechos: $HECHOS"
