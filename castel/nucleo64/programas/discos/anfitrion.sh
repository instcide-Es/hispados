#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/discos/anfitrion.sh [SALIDA] [asan|rapido] - Hispa-64,
# h64-discos: DISCOS en Linux, sobre imágenes de disco (dk_anfitrion.c:
# HDISCOS=...), con la ventana de mentira de la oficina (so_anfitrion.c:
# OFI_GUION y OFI_CAPTURAS): para las pruebas y las capturas. Con ASan y
# UBSan por defecto. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../..")
OFI=$R/castel/nucleo32/oficina
INS=$AQUI/../instalar
SAL=${1:-$R/build/discos-anfitrion/discos}
MODO=${2:-asan}
O=$(dirname "$SAL")/obj-$MODO
mkdir -p "$O"
[ -f "$O/mayus_exfat.h" ] && [ "$O/mayus_exfat.h" -nt "$AQUI/hazmayus.py" ] || python3 -I "$AQUI/hazmayus.py" "$O/mayus_exfat.h"
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
if [ "$MODO" = asan ]; then BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"; else BF="-O2 -g"; fi
BF="$BF -DOFI_HOY"
INC="-I$OFI/comun -I$AQUI -I$INS -I$O -I$R/terceros/stb -I$R/terceros/miniz"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-format-truncation"
OBJS=""
compila() {   # FUENTE [-w]
  local c=$1 w=$W o=$O/$(basename "$(dirname "$1")")_$(basename "${1%.c}").o
  [ "${2:-}" = "-w" ] && w="-w"
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" "$INS" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    gcc -std=gnu11 $BF $w $INC -c "$c" -o "$o"
  fi
  OBJS="$OBJS $o"
}
for c in texto ttf lienzo ui iconos cinta hoy orto so_anfitrion; do compila "$OFI/comun/$c.c"; done
compila "$OFI/comun/letras.c" -w
compila "$OFI/comun/imagen.c" -w
compila "$INS/disco.c"
for c in discos operar formato dk_anfitrion; do compila "$AQUI/$c.c"; done
# shellcheck disable=SC2086
gcc -std=gnu11 $BF -w -I"$OFI/comun" -c "$O/letras_dejavu.c" -o "$O/letras_dejavu.o"
# shellcheck disable=SC2086
gcc $BF -o "$SAL" $OBJS "$O/letras_dejavu.o" -lm
echo "anfitrion.sh: $SAL"
