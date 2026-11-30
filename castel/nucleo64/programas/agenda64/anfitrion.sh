#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/agenda64/anfitrion.sh [SALIDA] [asan|rapido] - Agenda 64
# en Linux, para las pruebas (con ASan y UBSan por defecto): lo mismo que en
# Hispa-64 (fuentes.lst, la oficina de hoy con OFI_HOY y su so_anfitrion.c:
# la ventana de mentira con OFI_GUION y OFI_CAPTURAS; comun64/tls64.c con
# BearSSL, la de build/bearssl-anfitrion que hace correo64/anfitrion.sh, o
# aquí si falta; comun64/avisa.c). Deja SALIDA/agenda. Sin «make -j».
set -e -o pipefail
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../..")
S=${1:-$R/build/agenda64-anfitrion}
MODO=${2:-asan}
O=$S/obj-agenda-$MODO
mkdir -p "$O" "$S"
if [ "$MODO" = asan ]; then
  BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
else
  BF="-O2 -g"
fi
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-format-truncation -Wno-missing-field-initializers"
OFI=$R/castel/nucleo32/oficina
C64=$R/castel/nucleo64/programas/comun64
V=$R/castel/nucleo64/programas/ventanas
BS=$R/terceros/bearssl
B=$R/build/bearssl-anfitrion
mkdir -p "$B"
if [ ! -f "$B/libbearssl.a" ]; then
  for f in "$BS"/src/*.c; do
    gcc -O2 -w -I"$BS/inc" -I"$BS/src" -DBR_INT128=0 -DBR_UMUL128=0 -DBR_USE_URANDOM=0 -DBR_USE_GETENTROPY=0 -c "$f" -o "$B/$(basename "$f" .c).o"
  done
  ar rcs "$B/libbearssl.a" "$B"/*.o
fi
compila() {   # FUENTE OBJETO [opciones]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$AQUI" "$C64" "$OFI/comun" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    gcc -std=gnu11 $BF $W "$@" -c "$c" -o "$o"
  fi
}
OF=""
for c in texto ttf letras lienzo ui cinta hoy orto iconos xml so_anfitrion; do
  f=""; [ $c = letras ] && f="-w"
  # shellcheck disable=SC2086
  compila "$OFI/comun/$c.c" "$O/o_$c.o" -DOFI_HOY -I"$OFI/comun" -I"$R/terceros/stb" $f
  OF="$OF $O/o_$c.o"
done
[ -f "$O/letras_dejavu.c" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w -I"$OFI/comun"
OF="$OF $O/letras_dejavu.o"
compila "$C64/tls64.c" "$O/tls64.o" -I"$BS/inc" -I"$R/w32/tls"
compila "$C64/avisa.c" "$O/avisa.o" -I"$C64" -I"$V"
A=""
while read -r c; do
  case "$c" in ""|\#*) continue;; esac
  compila "$AQUI/$c.c" "$O/a_$c.o" -DOFI_HOY -I"$AQUI" -I"$OFI/comun" -I"$C64" -I"$V"
  A="$A $O/a_$c.o"
done < "$AQUI/fuentes.lst"
# shellcheck disable=SC2086
gcc $BF -o "$S/agenda" $A $O/tls64.o $O/avisa.o $OF "$B/libbearssl.a" -lm
echo "anfitrion.sh: $S/agenda"
