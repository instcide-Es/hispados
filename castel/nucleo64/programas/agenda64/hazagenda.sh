#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/agenda64/hazagenda.sh SALIDA - Hispa-64: AGENDA (la
# Agenda 64), con musl (estático), la oficina de hoy (OFI_HOY, so_hispa64.c),
# comun64/tls64.c (BearSSL de hazred.sh, build/bearssl-obj) y oficina/comun/avisa.c ([0.14] las notificaciones de todos).
# Lo de la oficina y de comun64, de build/correo64-obj si ya lo ha hecho
# correo64/hazcorreo.sh (que llama a este al acabar); si no, aquí. Lo suyo,
# en build/agenda64-obj. Acaba con «hechos: AGENDA». Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazagenda.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
BS=$R/build/bearssl-obj/libbearssl.a
[ -f "$BS" ] || { echo "hechos: (sin BearSSL: hazred.sh)"; exit 0; }
OFI=$R/castel/nucleo32/oficina
C64=$R/castel/nucleo64/programas/comun64
V=$R/castel/nucleo64/programas/ventanas
CO=$R/build/correo64-obj
O=$R/build/agenda64-obj
mkdir -p "$O" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
compila() {   # FUENTE OBJETO [opciones]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ "$AQUI/hazagenda.sh" -nt "$o" ] || \
     [ -n "$(find "$AQUI" "$C64" "$V" "$OFI/comun" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $W "$@" -c "$c" -o "$o"
  fi
}
# lo común: el de correo64-obj si está y es nuevo; si no, el de aquí
comun() {   # NOMBRE FUENTE [opciones]: deja en OBJ el objeto
  local n=$1 c=$2; shift 2
  if [ -f "$CO/$n.o" ] && [ "$CO/$n.o" -nt "$c" ]; then
    OBJ="$CO/$n.o"
  else
    compila "$c" "$O/$n.o" "$@"
    OBJ="$O/$n.o"
  fi
}
OF=""
for c in texto ttf letras lienzo ui cinta hoy orto iconos so_hispa64; do
  f=""; [ $c = letras ] && f="-w"
  # shellcheck disable=SC2086
  comun "o_$c" "$OFI/comun/$c.c" -I"$OFI/comun" -I"$V" -I"$R/terceros/stb" $f
  OF="$OF $OBJ"
done
compila "$OFI/comun/xml.c" "$O/o_xml.o" -I"$OFI/comun"
OF="$OF $O/o_xml.o"
if [ -f "$CO/letras_dejavu.o" ]; then
  OF="$OF $CO/letras_dejavu.o"
else
  [ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
  compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w -I"$OFI/comun"
  OF="$OF $O/letras_dejavu.o"
fi
comun tls64 "$C64/tls64.c" -I"$R/terceros/bearssl/inc" -I"$R/w32/tls"
OF="$OF $OBJ"
comun avisa "$OFI/comun/avisa.c"
OF="$OF $OBJ"
A=""
while read -r c; do
  case "$c" in ""|\#*) continue;; esac
  compila "$AQUI/$c.c" "$O/a_$c.o" -I"$AQUI" -I"$OFI/comun" -I"$C64" -I"$V"
  A="$A $O/a_$c.o"
done < "$AQUI/fuentes.lst"
# shellcheck disable=SC2086
"$M" -static -o "$S/AGENDA" $A $OF "$BS" -lm
echo "hechos: AGENDA"
