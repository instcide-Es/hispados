#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/hazsonido.sh - Hispa-64, la mezcla del sonido
# (docs/64/HISPA-64.md, sección 28): en la carpeta SALIDA,
#   SONAR                         hace sonar un .WAV por /dev/dsp (musl/sonar.c)
#   INICIO.WAV APAGAR.WAV         los sonidos del sistema, los de Hispa-Pentium
#   AVISO.WAV ERROR.WAV           (nucleo32/sonido/hazwav.py: 22.050 Hz, mono)
#   MMEZCLA                       la prueba de la mezcla (musl/mmezcla.c: dos
#                                 programas y SONAR a la vez; la saturación;
#                                 GETODELAY y GETOPTR), con «mezcla» en la línea
# Con musl (build/musl, de hazmusl.sh). Uso: hazsonido.sh SALIDA (la última
# línea dice los que ha hecho).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazsonido.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl: hazmusl.sh)"; exit 0; }
mkdir -p "$S"
CF="-O2 -Wall -Wno-unused-result -fno-stack-protector"
"$M" $CF -static -o "$S/SONAR" "$AQUI/musl/sonar.c"
"$M" $CF -static -o "$S/MMEZCLA" "$AQUI/musl/mmezcla.c" -lm
strip --strip-unneeded "$S/SONAR" "$S/MMEZCLA"
python3 -I "$R/castel/nucleo32/sonido/hazwav.py" "$S" > /dev/null
echo "hechos: SONAR MMEZCLA INICIO.WAV APAGAR.WAV AVISO.WAV ERROR.WAV"
