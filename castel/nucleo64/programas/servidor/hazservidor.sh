#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/hazservidor.sh - Hispa-Servidor, fase 0
# (docs/64/SERVIDOR.md), con la musl de build/musl (hazmusl.sh):
#   SERVICIO   el gestor de servicios y su orden
#   HORAD      la hora por la red (el servicio «hora»)
#   MSERV      lo de las pruebas (pruebas/mserv.c)
#   PANEL      [fase 2] el Panel Hispa (panel/hazpanel.sh; docs/64/PANEL.md)
# Uso: hazservidor.sh SALIDA   (la última línea dice los que ha hecho)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazservidor.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
mkdir -p "$S"
CF="-std=gnu11 -O2 -g0 -static -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation"
# shellcheck disable=SC2086
nice "$M" $CF -o "$S/SERVICIO" "$AQUI/servicio.c"
# shellcheck disable=SC2086
nice "$M" $CF -o "$S/HORAD" "$AQUI/horad.c"
# shellcheck disable=SC2086
nice "$M" $CF -o "$S/MSERV" "$AQUI/pruebas/mserv.c"
strip --strip-unneeded "$S/SERVICIO" "$S/HORAD" "$S/MSERV"
# [fase 2] el Panel Hispa (panel/hazpanel.sh)
P=$("$AQUI/panel/hazpanel.sh" "$S" | tail -1 | cut -d: -f2)
echo "hechos: SERVICIO HORAD MSERV$P"
