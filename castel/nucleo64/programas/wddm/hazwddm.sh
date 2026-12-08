#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/hazwddm.sh [SALIDA]
# Hispa-64, WDDMD (docs/64/HISPA-64.md, sección 75), etapa W0: hace el
# wddmd del banco de pruebas (Linux, estático, con el gcc del sistema) en
# SALIDA (por omisión build/wddm/). Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../../.." && pwd)
SAL=${1:-$RAIZ/build/wddm}
mkdir -p "$SAL"
CF="-O2 -g -Wall -Wextra -Wno-unused-parameter -fno-stack-protector -fno-omit-frame-pointer"
# shellcheck disable=SC2086
nice gcc $CF -static -pthread -o "$SAL/wddmd" "$AQUI/wddmd.c" "$AQUI/base.c" "$AQUI/pe64.c" "$AQUI/ntos.c" "$AQUI/dxgk.c" "$AQUI/maq_linux.c"
echo "hecho: $SAL/wddmd"
