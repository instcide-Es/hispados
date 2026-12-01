#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/correo64/hazcorreo.sh SALIDA - Hispa-64, tanda 3 del
# plan de las herramientas (docs/64/HISPA-64.md, «Correo y Agenda 64»):
#   CORREO   Correo 64: el motor del Correo de Hispa-Pentium
#            (castel/nucleo32/correo, con renombra.h), so_correo64.c,
#            comun64/tls64.c (BearSSL de hazred.sh, build/bearssl-obj),
#            oficina/comun/avisa.c (las notificaciones: [0.14] las de todos) y la ventana de hoy sobre
#            la biblioteca de la oficina con OFI_HOY (la cinta, el tema)
#   AGENDA   Agenda 64 (agenda64/hazagenda.sh, si está)
# Con musl (estáticos). Los objetos, en build/correo64-obj (con OFI_HOY: no
# son los de ventanas-obj). Lo llama hazventanas.sh. Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazcorreo.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
BS=$R/build/bearssl-obj/libbearssl.a
[ -f "$BS" ] || { echo "hechos: (sin BearSSL: hazred.sh)"; exit 0; }
CO=$R/castel/nucleo32/correo
OFI=$R/castel/nucleo32/oficina
C64=$R/castel/nucleo64/programas/comun64
V=$R/castel/nucleo64/programas/ventanas
O=$R/build/correo64-obj
mkdir -p "$O" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
compila() {   # FUENTE OBJETO [opciones]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ "$AQUI/hazcorreo.sh" -nt "$o" ] || \
     [ -n "$(find "$CO" "$AQUI" "$C64" "$V" "$OFI/comun" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $W "$@" -c "$c" -o "$o"
  fi
}
# la oficina de hoy (lo común, con OFI_HOY)
OF=""
for c in texto ttf letras lienzo imagen ui cinta hoy orto iconos so_hispa64; do
  f=""; { [ $c = letras ] || [ $c = imagen ]; } && f="-w"
  # shellcheck disable=SC2086
  compila "$OFI/comun/$c.c" "$O/o_$c.o" -DOFI_HOY -I"$OFI/comun" -I"$V" -I"$R/terceros/stb" $f
  OF="$OF $O/o_$c.o"
done
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w -I"$OFI/comun"
OF="$OF $O/letras_dejavu.o"
# lo de Hispa-64 que comparten el Correo y la Agenda
compila "$C64/tls64.c" "$O/tls64.o" -I"$R/terceros/bearssl/inc" -I"$R/w32/tls"
compila "$OFI/comun/avisa.c" "$O/avisa.o"
# el motor del Correo, con renombra.h
MOTOR=""
for c in juegos mime construye html vcard red imap smtp pop3 cuentas autocfg almacen libreta motor orden; do
  compila "$CO/$c.c" "$O/m_$c.o" -w -include "$AQUI/renombra.h" -I"$CO" -I"$R/terceros/stb"
  MOTOR="$MOTOR $O/m_$c.o"
done
compila "$AQUI/so_correo64.c" "$O/so_correo64.o" -include "$AQUI/renombra.h" -I"$CO" -I"$C64"
MOTOR="$MOTOR $O/so_correo64.o $O/tls64.o $O/avisa.o"
C=""
for c in principal64 bandeja64; do
  compila "$AQUI/$c.c" "$O/c_$c.o" -include "$AQUI/renombra.h" -I"$CO" -I"$C64" -I"$V" -I"$OFI/comun"
  C="$C $O/c_$c.o"
done
while read -r c; do
  case "$c" in ""|\#*) continue;; esac
  compila "$AQUI/$c.c" "$O/c_$c.o" -DOFI_HOY -I"$OFI/comun" -I"$CO" -I"$C64" -I"$R/terceros/stb" -I"$V"
  C="$C $O/c_$c.o"
done < "$AQUI/ventana.lst"
# shellcheck disable=SC2086
"$M" -static -o "$S/CORREO" $C $MOTOR $OF "$BS" -lm
HECHOS="CORREO"
# la Agenda 64
if [ -x "$R/castel/nucleo64/programas/agenda64/hazagenda.sh" ]; then
  HECHOS="$HECHOS$("$R/castel/nucleo64/programas/agenda64/hazagenda.sh" "$S" | tail -1 | cut -d: -f2)"
fi
echo "hechos: $HECHOS"
