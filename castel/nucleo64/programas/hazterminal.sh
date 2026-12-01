#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/hazterminal.sh SALIDA - Hispa-64, h64-terminal
# (docs/64/HISPA-64.md, «El Terminal», «La captura de pantalla» y «Las
# notificaciones»): con musl (estáticos) y la biblioteca común de la oficina
# (castel/nucleo32/oficina/comun, con OFI_HOY: el tema, la letra y hoy.c):
#   TERMINAL   el terminal (terminal/terminal.c y terminal/vt64.c)
#   CAPTURA    guarda la captura de pantalla (captura/captura.c)
#   AVISA      una notificación desde las órdenes (ventanas/avisa_orden.c)
# Lo llama hazventanas.sh (los objetos, en build/ventanas-obj/term). Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazterminal.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
OFI=$R/castel/nucleo32/oficina
O=$R/build/ventanas-obj/term
mkdir -p "$O" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY"
INC="-I$OFI/comun -I$AQUI/terminal -I$AQUI/ventanas -I$R/terceros/miniz -I$R/terceros/stb"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result"
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
compila() {   # FUENTE.c OBJETO [-w]
  local c=$1 o=$2 w=$W
  [ "${3:-}" = "-w" ] && w="-w"
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI/terminal" "$AQUI/ventanas" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $w $INC -c "$c" -o "$o"
  fi
}
COMUN=""
for c in texto ttf lienzo ui cinta iconos orto hoy so_hispa64 avisa papel_imagen; do
  compila "$OFI/comun/$c.c" "$O/$c.o"; COMUN="$COMUN $O/$c.o"
done
compila "$OFI/comun/letras.c" "$O/letras.o" -w
compila "$OFI/comun/miniz_ofi.c" "$O/miniz_ofi.o" -w
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w
compila "$AQUI/terminal/vt64.c" "$O/vt64.o"
compila "$AQUI/terminal/terminal.c" "$O/terminal.o"
compila "$AQUI/captura/captura.c" "$O/captura.o"
compila "$AQUI/ventanas/avisa_orden.c" "$O/avisa_orden.o"
# shellcheck disable=SC2086
"$M" -static -o "$S/TERMINAL" "$O/terminal.o" "$O/vt64.o" $COMUN "$O/letras.o" "$O/letras_dejavu.o" -lm
"$M" -static -o "$S/CAPTURA" "$O/captura.o" "$O/avisa.o" "$O/papel_imagen.o" "$O/miniz_ofi.o"
"$M" -static -o "$S/AVISA" "$O/avisa_orden.o" "$O/avisa.o"
for f in TERMINAL CAPTURA AVISA; do strip --strip-unneeded "$S/$f"; done
echo "hechos: TERMINAL CAPTURA AVISA"
