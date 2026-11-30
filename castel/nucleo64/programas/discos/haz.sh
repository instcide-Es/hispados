#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/discos/haz.sh SALIDA - Hispa-64, h64-discos: DISCOS
# (la ventana de los discos y la orden), con musl (estático), la oficina de
# hoy (castel/nucleo32/oficina/comun con OFI_HOY: el tema, la barra, los
# cuadros) y lo de INSTALAR (instalar/disco.c: las tablas y el FAT32). Los
# objetos comunes, de hazventanas.sh (build/ventanas-obj), que lo llama.
# Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: haz.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
OFI=$R/castel/nucleo32/oficina
INS=$AQUI/../instalar
O=$R/build/ventanas-obj
D=$R/build/discos-obj
mkdir -p "$D" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
INC="-I$OFI/comun -I$AQUI -I$INS -I$D -I$AQUI/../ventanas -I$R/terceros/stb -I$R/terceros/miniz"
for f in "$O/comun_texto.o" "$O/comun_ttf.o" "$O/comun_letras.o" "$O/comun_lienzo.o" "$O/letras_dejavu.o" "$O/so_hispa64.o"; do
  [ -f "$f" ] || { echo "haz.sh (discos): falta $f (hazventanas.sh)" >&2; exit 1; }
done
[ -f "$D/mayus_exfat.h" ] && [ "$D/mayus_exfat.h" -nt "$AQUI/hazmayus.py" ] || python3 -I "$AQUI/hazmayus.py" "$D/mayus_exfat.h"
compila() {   # FUENTE OBJETO [-w]
  local c=$1 o=$2 w=$W
  [ "${3:-}" = "-w" ] && w="-w"
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" "$INS" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ] || [ "$AQUI/haz.sh" -nt "$o" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $w $INC -c "$c" -o "$o"
  fi
}
OBJS=""
# (la oficina de hoy: con OFI_HOY no son los objetos de hazventanas.sh)
for c in ui iconos cinta hoy orto; do compila "$OFI/comun/$c.c" "$D/comun_$c.o"; OBJS="$OBJS $D/comun_$c.o"; done
compila "$OFI/comun/imagen.c" "$D/comun_imagen.o" -w
compila "$INS/disco.c" "$D/disco.o"
for c in discos operar formato dk_hispa64; do compila "$AQUI/$c.c" "$D/$c.o"; OBJS="$OBJS $D/$c.o"; done
# shellcheck disable=SC2086
"$M" -static -o "$S/DISCOS" $OBJS "$D/comun_imagen.o" "$D/disco.o" "$O/comun_texto.o" "$O/comun_ttf.o" "$O/comun_letras.o" "$O/comun_lienzo.o" "$O/letras_dejavu.o" "$O/so_hispa64.o" -lm
strip --strip-unneeded "$S/DISCOS"
echo "hechos: DISCOS"
