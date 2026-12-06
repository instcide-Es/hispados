#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/hazseguridad.sh - Hispa-64, tanda 7: la
# seguridad y la red privada (docs/64/HISPA-64.md, sección 45), con la musl de
# build/musl (hazmusl.sh), objetos en build/seguridad64-obj, nice y sin -j:
#   SEGURIDAD      los ajustes (la orden, la ventana y lo del arranque)
#   WG             WireGuard (castel/nucleo32/wg, entero, con la capa de 64)
#   TAILSCALE      Tailscale (castel/nucleo32/tailscale, entero, con la capa de 64)
#   MSEG           la prueba de lo del núcleo (/dev/net/tun, /dev/cortafuegos, /dev/escudo)
#   ESCUDO ESCUDOD el antivirus (escudo/hazescudo.sh, si está)
#   SSH SSHD       SSH (ssh/hazssh.sh, si está)
#   MTLS           [Hispa-Servidor] el TLS 1.3 poscuántico (tls13/haztls13.sh)
# Uso: hazseguridad.sh SALIDA   (la última línea dice los que ha hecho)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazseguridad.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
O=$R/build/seguridad64-obj
mkdir -p "$O" "$S"
N=$R/castel/nucleo32
OFI=$N/oficina/comun
C=$AQUI/comun
BS=$R/build/bearssl-obj/libbearssl.a
[ -f "$BS" ] || { echo "hazseguridad: falta $BS (hazred.sh)" >&2; exit 1; }
# (sin PIE: ts.c y wgmain.c de Pentium pasan la dirección de un arreglo estático en un u32)
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -fno-pie -Wall -Wno-unused-result -Wno-unused-function -Wno-pointer-to-int-cast"
INC="-include $C/hispa.h -I$C -I$N/hispac -I$N/ssh -I$N/wg -I$N/tailscale -I$R/terceros/monocypher -I$R/terceros/bearssl/inc -I$R/w32/tls"
compila() {   # FUENTE OBJETO [opciones]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$C" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice "$M" $CF "$@" -c "$c" -o "$o"
  fi
}
# lo común: la capa de 64, la criptografía de Pentium y Monocypher
compila "$C/hispa_posix.c" "$O/hispa_posix.o" $INC
compila "$N/hispac/cripto.c" "$O/cripto.o" $INC
compila "$R/terceros/monocypher/monocypher.c" "$O/monocypher.o" -w
compila "$R/terceros/monocypher/monocypher-ed25519.c" "$O/monocypher-ed25519.o" -w -I"$R/terceros/monocypher"
COMUN="$O/hispa_posix.o $O/cripto.o $O/monocypher.o $O/monocypher-ed25519.o"
# WireGuard y Tailscale
compila "$N/wg/wg.c" "$O/wg.o" $INC
for f in control derp json; do compila "$N/tailscale/$f.c" "$O/ts_$f.o" $INC; done
compila "$AQUI/red/wg64.c" "$O/wg64.o" $INC
compila "$AQUI/red/ts64.c" "$O/ts64.o" $INC
# shellcheck disable=SC2086
nice "$M" -static -no-pie -o "$S/WG" "$O/wg64.o" "$O/wg.o" $COMUN "$BS"
# shellcheck disable=SC2086
nice "$M" -static -no-pie -o "$S/TAILSCALE" "$O/ts64.o" "$O/wg.o" "$O"/ts_control.o "$O"/ts_derp.o "$O"/ts_json.o $COMUN "$BS"
HECHOS="WG TAILSCALE"
# SEGURIDAD: con la capa «so» de la oficina (como REDWIFI)
OCF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64"
OINC="-I$OFI -I$C -I$R/castel/nucleo64/programas/ventanas -I$R/castel/nucleo64/programas/wifi -I$R/terceros/miniz -I$R/terceros/stb"
L=$R/build/ventanas-obj/letras_dejavu.c
[ -f "$L" ] || { L=$O/letras_dejavu.c; [ -f "$L" ] || python3 -I "$OFI/haz_letras.py" "$R/terceros/dejavu" "$L"; }
ocompila() {   # FUENTE OBJETO
  if [ ! -f "$2" ] || [ "$1" -nt "$2" ] || [ -n "$(find "$OFI" "$C" -name '*.h' -newer "$2" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice "$M" $OCF -w $OINC -c "$1" -o "$2"
  fi
}
OO=""
for c in texto ttf letras lienzo so_hispa64; do ocompila "$OFI/$c.c" "$O/ofi_$c.o"; OO="$OO $O/ofi_$c.o"; done
ocompila "$L" "$O/letras_dejavu.o"
ocompila "$C/estilo.c" "$O/estilo.o"
if [ ! -f "$O/seguridad.o" ] || [ "$AQUI/ajustes/seguridad.c" -nt "$O/seguridad.o" ] || [ -n "$(find "$OFI" "$C" -name '*.h' -newer "$O/seguridad.o" 2> /dev/null | head -1)" ]; then
  # shellcheck disable=SC2086
  nice "$M" $OCF -Wall -Wno-unused-result $OINC -c "$AQUI/ajustes/seguridad.c" -o "$O/seguridad.o"
fi
# shellcheck disable=SC2086
nice "$M" -static -o "$S/SEGURIDAD" "$O/seguridad.o" "$O/estilo.o" $OO "$O/letras_dejavu.o" -lm
HECHOS="$HECHOS SEGURIDAD"
# la prueba de lo del núcleo
nice "$M" -O2 -Wall -Wno-unused-result -static -o "$S/MSEG" "$AQUI/pruebas/mseg.c"
HECHOS="$HECHOS MSEG"
for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
# el Escudo y SSH (sus carpetas)
[ -x "$AQUI/escudo/hazescudo.sh" ] && HECHOS="$HECHOS $("$AQUI/escudo/hazescudo.sh" "$S" | tail -1 | cut -d: -f2)"
[ -x "$AQUI/ssh/hazssh.sh" ] && HECHOS="$HECHOS $("$AQUI/ssh/hazssh.sh" "$S" | tail -1 | cut -d: -f2)"
[ -x "$AQUI/tls13/haztls13.sh" ] && HECHOS="$HECHOS $("$AQUI/tls13/haztls13.sh" "$S" | tail -1 | cut -d: -f2)"
echo "hechos: $HECHOS"
