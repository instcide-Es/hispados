#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/nvidia/haznvidia.sh SALIDA
# Hispa-64, etapa 14 (docs/64/HISPA-64.md, sección 48): hace NVIDIAD, el
# servicio de la NVIDIA (la sonda: nv_*.c y nvidiad.c, con musl, estático),
# en SALIDA; y la prueba del anfitrión (prueba_nvidia, con el gcc del
# sistema) en build/nvidia/. Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../../.." && pwd)
SAL=${1:?uso: haznvidia.sh SALIDA}
mkdir -p "$SAL" "$RAIZ/build/nvidia"
M=${CC_MUSL:-$RAIZ/build/musl/bin/musl-gcc}
NUCLEO="$AQUI/nv_chip.c $AQUI/nv_vbios.c $AQUI/nv_fw.c $AQUI/nv_sonda.c $AQUI/nv_sim.c"
CF="-O2 -Wall -Wextra -Wno-unused-parameter -fno-stack-protector"
# shellcheck disable=SC2086
nice gcc $CF -o "$RAIZ/build/nvidia/prueba_nvidia" "$AQUI/prueba_nvidia.c" $NUCLEO
if [ -x "$M" ]; then
  # shellcheck disable=SC2086
  nice "$M" $CF -static -o "$SAL/NVIDIAD" "$AQUI/nvidiad.c" $NUCLEO
  strip --strip-unneeded "$SAL/NVIDIAD"
  echo "hechos: NVIDIAD"
else
  echo "haznvidia: sin musl ($M): sin NVIDIAD" >&2
  echo "hechos:"
fi
