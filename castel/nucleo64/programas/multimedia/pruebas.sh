#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/pruebas.sh [CARPETA] [CAPTURAS] - el paquete «multimedia» en el
# anfitrión (con ASan y UBSan): las pruebas.sh del Mirador, Pintura y el
# Reproductor, una detrás de otra (cada una en CARPETA/<programa>; sus
# capturas, en CAPTURAS/<Programa>-64 si se dice). La última línea:
# «== multimedia en el anfitrión: N bien, M mal» (la suma) y, antes, la de
# cada uno. Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:-$(mktemp -d)}
CAP=${2:-}
mkdir -p "$T"
b=0; m=0
for p in mirador:Mirador pintura:Pintura reproductor:Reproductor; do
  d=${p%%:*}; n=${p#*:}
  [ -x "$AQUI/$d/pruebas.sh" ] || continue
  nice "$AQUI/$d/pruebas.sh" "$T/$d" ${CAP:+"$CAP/$n-64"} > "$T/$d.txt" 2>&1
  l=$(grep '^== .*: [0-9]* bien, [0-9]* mal' "$T/$d.txt" | tail -1)
  [ -n "$l" ] || l="== $n 64: 0 bien, 1 mal (no acaba: $(tail -1 "$T/$d.txt"))"
  echo "$l"
  grep '  MAL' "$T/$d.txt" | head -5
  b=$((b + $(echo "$l" | grep -o '[0-9]* bien' | grep -o '[0-9]*')))
  m=$((m + $(echo "$l" | grep -o '[0-9]* mal' | grep -o '[0-9]*')))
done
echo "== multimedia en el anfitrión: $b bien, $m mal"
[ $m = 0 ]
