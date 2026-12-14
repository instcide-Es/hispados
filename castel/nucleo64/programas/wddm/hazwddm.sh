#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/hazwddm.sh [SALIDA]
# nucleo64/programas/wddm/hazwddm.sh --hispa SALIDA
# Hispa-64, WDDMD (docs/64/HISPA-64.md, sección 75).
#  - sin «--hispa»: SALIDA/wddmd (por omisión build/wddm/), el del banco de
#    pruebas (Linux, estático, con el gcc del sistema) y del informe «--mira»;
#  - con «--hispa»: SALIDA/WDDMD, el servicio de Hispa-64 (con musl,
#    estático; los mismos fuentes: Hispa-64 habla como Linux). Con PIE si la
#    musl de build/ lo sabe hacer (rcrt1.o) y WDDM_PIE no es 0; sin pila
#    ejecutable. La última línea, «hechos: WDDMD» (para hazlos.sh).
# Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../../.." && pwd)
CF="-O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -fno-stack-protector -fno-omit-frame-pointer"
F="$AQUI/wddmd.c $AQUI/base.c $AQUI/pe64.c $AQUI/ntos.c $AQUI/esperas.c $AQUI/ntos2.c $AQUI/ntos3.c $AQUI/ntreg.c $AQUI/ntio.c $AQUI/ntacpi.c $AQUI/dxgk.c $AQUI/maq_linux.c $AQUI/maq_hispa.c $AQUI/maq_seca.c"
if [ "${1:-}" = --hispa ]; then
  SAL=${2:?uso: hazwddm.sh --hispa SALIDA}; mkdir -p "$SAL" "$RAIZ/build/wddm"
  M=${CC_MUSL:-$RAIZ/build/musl/bin/musl-gcc}
  if [ -x "$M" ]; then
    # (B7) de posición libre y estático: el arranque de musl para eso (rcrt1.o)
    # puesto a mano, que el envoltorio musl-gcc no sabe de «-static-pie»
    L=$(cd "$(dirname "$M")/../lib" && pwd); R=$L/rcrt1.o
    if [ "${WDDM_PIE:-1}" = 1 ] && [ -f "$R" ]; then
      # shellcheck disable=SC2086
      nice "$M" $CF -fPIE -static -nostartfiles -o "$RAIZ/build/wddm/WDDMD.elf" "$R" "$L/crti.o" "$(gcc -print-file-name=crtbeginS.o)" $F \
        -Wl,-pie,--no-dynamic-linker,-z,text,-z,noexecstack,-z,relro,-z,now "$(gcc -print-file-name=crtendS.o)" "$L/crtn.o"
    else
      # shellcheck disable=SC2086
      nice "$M" $CF -static -Wl,-z,noexecstack -o "$RAIZ/build/wddm/WDDMD.elf" $F
    fi
    strip --strip-unneeded -o "$SAL/WDDMD" "$RAIZ/build/wddm/WDDMD.elf"
    echo "hechos: WDDMD"
  else
    echo "hazwddm: sin musl ($M): sin WDDMD" >&2
    echo "hechos:"
  fi
  exit 0
fi
SAL=${1:-$RAIZ/build/wddm}
mkdir -p "$SAL"
# shellcheck disable=SC2086
nice gcc $CF -static -pthread -Wl,-z,noexecstack -o "$SAL/wddmd" $F
echo "hecho: $SAL/wddmd"
