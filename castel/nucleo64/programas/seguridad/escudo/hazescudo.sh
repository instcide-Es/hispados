#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/escudo/hazescudo.sh SALIDA [--anfitrion]
# Hace el Escudo de Hispa-64 (docs/64/HISPA-64.md, «Seguridad y red»):
#   ESCUDO    la orden y la ventana (--ventana), con la capa «so» de la oficina
#   ESCUDOD   el Escudo al momento (lo arranca SEGURIDAD --arranque, como uid 0)
# El motor es el de Hispa-Pentium (castel/nucleo32/escudo: motor.c, inflar.c,
# cvd.c, sumas.c), tal cual; las firmas, las de ClamAV de los paquetes
# escbase, escmes y escdia (actualiza.c). TLS: comun/hispa_posix.c con
# BearSSL (build/bearssl-obj, de hazred.sh). Objetos en build/escudo64-obj.
# Con --anfitrion, además ESCUDO-ANFITRION (la ventana de mentira de
# so_anfitrion.c, con capturas: las pruebas en Linux; es un binario de musl
# estático, que corre igual en el anfitrión).
# Sin «make -j»; con nice. Última línea: «hechos: ...».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../../.." && pwd)
S=${1:?uso: hazescudo.sh SALIDA [--anfitrion]}
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
# (la BearSSL entera, la de hazcurl.sh; la de hazred.sh, build/bearssl-obj, no lleva todo lo de TLS)
BS=$R/build/bearssl64-obj/libbearssl.a
[ -f "$BS" ] || { echo "hazescudo: falta $BS (hazcurl.sh)" >&2; exit 1; }
E=$R/castel/nucleo32/escudo
OFI=$R/castel/nucleo32/oficina/comun
COMUN=$AQUI/../comun
MC=$R/terceros/monocypher
O=$R/build/escudo64-obj
mkdir -p "$O" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector"
W="-Wall -Wextra -Wno-format-truncation -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-result"
# la clave pública de la familia (la de PAQUETES: nucleo32/clave.cas), para la firma del catálogo
python3 -I - "$R/castel/nucleo32/clave.cas" "$O/clave_familia.h.nue" <<'PY'
import re, sys
k = re.findall(r'0x([0-9A-F]{2})', open(sys.argv[1]).read())
assert len(k) == 32, 'clave.cas no lleva 32 octetos'
open(sys.argv[2], 'w').write('/* hecho por hazescudo.sh de castel/nucleo32/clave.cas: no se toca a mano */\n'
    'static const unsigned char CLAVE_FAMILIA[32] = { ' + ', '.join('0x' + x for x in k) + ' };\n')
PY
cmp -s "$O/clave_familia.h.nue" "$O/clave_familia.h" 2> /dev/null && rm "$O/clave_familia.h.nue" || mv "$O/clave_familia.h.nue" "$O/clave_familia.h"
compila() {   # FUENTE OBJETO [opciones...]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$AQUI" "$COMUN" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ] || [ "$O/clave_familia.h" -nt "$o" ]; then
    # shellcheck disable=SC2086
    nice "$M" $CF "$@" -c "$c" -o "$o"
  fi
}
# el motor de Pentium, tal cual
MOTOR=""
for f in motor inflar cvd sumas; do
  compila "$E/$f.c" "$O/motor_$f.o" -w -I"$E" -I"$R/terceros/bearssl/inc"
  MOTOR="$MOTOR $O/motor_$f.o"
done
# lo de Hispa-64
INC="-I$AQUI -I$E -I$O -I$COMUN -I$OFI -I$MC -I$R/terceros/bearssl/inc -I$R/w32/tls"
for f in logica64 escudo_orden escudod tema64; do compila "$AQUI/$f.c" "$O/$f.o" $W $INC; done
compila "$AQUI/actualiza.c" "$O/actualiza.o" $W -I"$COMUN" -I"$O" -I"$MC"
compila "$AQUI/ventana64.c" "$O/ventana64.o" $W $INC -DOFI_HISPA64
# [0.14] las notificaciones del escritorio (las de todos: oficina/comun/avisa.c)
compila "$OFI/avisa.c" "$O/avisa.o" -w
compila "$COMUN/hispa_posix.c" "$O/hispa_posix.o" -w -I"$COMUN" -I"$R/terceros/bearssl/inc" -I"$R/w32/tls"
compila "$MC/monocypher.c" "$O/monocypher.o" -w
compila "$MC/monocypher-ed25519.c" "$O/monocypher-ed25519.o" -w -I"$MC"
# la capa «so» y las letras de la oficina (como hazventanas.sh)
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/haz_letras.py" ] || python3 -I "$OFI/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
SO=""
for c in texto ttf letras lienzo; do
  compila "$OFI/$c.c" "$O/ofi_$c.o" -w -DOFI_HISPA64 -I"$OFI" -I"$R/terceros/stb"
  SO="$SO $O/ofi_$c.o"
done
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w -I"$OFI"
compila "$OFI/so_hispa64.c" "$O/so_hispa64.o" -w -DOFI_HISPA64 -Dmain=so_main -I"$OFI" -I"$R/castel/nucleo64/programas/ventanas"
COMUNES="$O/logica64.o $O/avisa.o $O/actualiza.o $O/hispa_posix.o $O/monocypher.o $O/monocypher-ed25519.o $MOTOR $BS"
# shellcheck disable=SC2086
nice "$M" -static -o "$S/ESCUDO" "$O/escudo_orden.o" "$O/ventana64.o" "$O/tema64.o" $SO "$O/letras_dejavu.o" "$O/so_hispa64.o" $COMUNES -lm
# shellcheck disable=SC2086
nice "$M" -static -o "$S/ESCUDOD" "$O/escudod.o" $COMUNES -lm
strip --strip-unneeded "$S/ESCUDO" "$S/ESCUDOD"
HECHOS="ESCUDO ESCUDOD"
if [ "${2:-}" = --anfitrion ]; then
  compila "$OFI/so_anfitrion.c" "$O/so_anfitrion.o" -w -Dmain=so_main -I"$OFI"
  # shellcheck disable=SC2086
  nice "$M" -static -o "$S/ESCUDO-ANFITRION" "$O/escudo_orden.o" "$O/ventana64.o" "$O/tema64.o" $SO "$O/letras_dejavu.o" "$O/so_anfitrion.o" $COMUNES -lm
  HECHOS="$HECHOS ESCUDO-ANFITRION"
fi
echo "hechos: $HECHOS"
