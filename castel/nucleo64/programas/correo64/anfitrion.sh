#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/correo64/anfitrion.sh [SALIDA] [asan|rapido] - Correo 64
# y Agenda 64 en Linux, para las pruebas (con ASan y UBSan por defecto): lo
# mismo que en Hispa-64 (el motor del Correo de castel/nucleo32/correo con
# renombra.h, so_correo64.c, comun64/tls64.c con BearSSL, la ventana de hoy
# sobre la biblioteca de la oficina con su so_anfitrion.c: la ventana de
# mentira con guion y capturas). Deja SALIDA/correo y SALIDA/agenda.
# BearSSL, una vez, en build/bearssl-anfitrion. Sin «make -j».
set -e -o pipefail
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../..")
S=${1:-$R/build/correo64-anfitrion}
MODO=${2:-asan}
O=$S/obj-$MODO
mkdir -p "$O" "$S"
if [ "$MODO" = asan ]; then
  BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
else
  BF="-O2 -g"
fi
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-format-truncation -Wno-missing-field-initializers"
CO=$R/castel/nucleo32/correo
OFI=$R/castel/nucleo32/oficina
C64=$R/castel/nucleo64/programas/comun64
BS=$R/terceros/bearssl
# BearSSL (sin ASan: es de fuera y no se toca)
B=$R/build/bearssl-anfitrion
mkdir -p "$B"
if [ ! -f "$B/libbearssl.a" ]; then
  for f in "$BS"/src/*.c; do
    gcc -O2 -w -I"$BS/inc" -I"$BS/src" -DBR_INT128=0 -DBR_UMUL128=0 -DBR_USE_URANDOM=0 -DBR_USE_GETENTROPY=0 -c "$f" -o "$B/$(basename "$f" .c).o"
  done
  ar rcs "$B/libbearssl.a" "$B"/*.o
fi
# compila FUENTE OBJETO [opciones...]: solo si ha cambiado (o una cabecera)
compila() {
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$CO" "$AQUI" "$C64" "$OFI/comun" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    gcc -std=gnu11 $BF $W "$@" -c "$c" -o "$o"
  fi
}
# el motor del Correo (sin la ventana de Hispa-Pentium), con renombra.h
MOTOR=""
for c in juegos mime construye html vcard red imap smtp pop3 cuentas autocfg almacen libreta motor orden; do
  compila "$CO/$c.c" "$O/m_$c.o" -include "$AQUI/renombra.h" -I"$CO" -I"$R/terceros/stb"
  MOTOR="$MOTOR $O/m_$c.o"
done
compila "$AQUI/so_correo64.c" "$O/so_correo64.o" -include "$AQUI/renombra.h" -I"$CO" -I"$C64"
compila "$C64/tls64.c" "$O/tls64.o" -I"$BS/inc" -I"$R/w32/tls"
compila "$C64/avisa.c" "$O/avisa.o" -I"$C64" -I"$R/castel/nucleo64/programas/ventanas"
MOTOR="$MOTOR $O/so_correo64.o $O/tls64.o $O/avisa.o"
# la oficina (la ventana de mentira del anfitrión, el tema de hoy, la cinta)
OF=""
for c in texto ttf letras lienzo imagen ui cinta hoy orto iconos so_anfitrion; do
  f=""; { [ $c = letras ] || [ $c = imagen ]; } && f="-w"
  # shellcheck disable=SC2086
  compila "$OFI/comun/$c.c" "$O/o_$c.o" -DOFI_HOY -I"$OFI/comun" -I"$R/terceros/stb" $f
  OF="$OF $O/o_$c.o"
done
[ -f "$O/letras_dejavu.c" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w -I"$OFI/comun"
OF="$OF $O/letras_dejavu.o"
# el Correo 64: lo suyo
C=""
# (lo que solo usa el motor, con renombra.h; la ventana, con los dos so.h
# a la vez: incluye renombra.h y desrenombra.h ella misma)
for c in principal64 bandeja64; do
  compila "$AQUI/$c.c" "$O/c_$c.o" -include "$AQUI/renombra.h" -I"$CO" -I"$C64" -I"$R/castel/nucleo64/programas/ventanas"
  C="$C $O/c_$c.o"
done
while read -r c; do
  case "$c" in ""|\#*) continue;; esac
  compila "$AQUI/$c.c" "$O/c_$c.o" -DOFI_HOY -I"$OFI/comun" -I"$CO" -I"$C64" -I"$R/terceros/stb" -I"$R/castel/nucleo64/programas/ventanas"
  C="$C $O/c_$c.o"
done < "$AQUI/ventana.lst"
# shellcheck disable=SC2086
gcc $BF -o "$S/correo" $C $MOTOR $OF "$B/libbearssl.a" -lm
echo "anfitrion.sh: $S/correo"
# la Agenda 64 (agenda64/anfitrion.sh, si está)
if [ -x "$R/castel/nucleo64/programas/agenda64/anfitrion.sh" ]; then
  "$R/castel/nucleo64/programas/agenda64/anfitrion.sh" "$S" "$MODO"
fi
