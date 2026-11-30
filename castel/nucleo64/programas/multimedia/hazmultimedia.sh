#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/multimedia/hazmultimedia.sh SALIDA - Hispa-64, el paquete
# «multimedia» (docs/64/HISPA-64.md, «La multimedia de Hispa-64»): el
# Mirador (las fotos), Pintura (el dibujo, con capas) y el Reproductor (la
# música, la radio, los podcasts y el vídeo ligero), mejorados respecto a
# los de Hispa-Pentium, con el aspecto de la Oficina 64 (el tema claro u
# oscuro, la cinta o la barra sencilla). Cada uno tiene su haz64.sh (en su
# carpeta: mirador/, pintura/, reproductor/), que deja sus programas en
# SALIDA y dice en la última línea «hechos: ...». Con el compilador cruzado
# de Hispa-64 (build/cruzado); sin él, nada. Sin «make -j».
# La última línea: «hechos: MIRADOR PINTURA REPRODUC ...».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazmultimedia.sh SALIDA" >&2; exit 2; }
[ -x "${HISPA64_CRUZADO:-$R/build/cruzado}/bin/x86_64-hispa64-musl-gcc" ] || { echo "hechos: (sin el compilador cruzado)"; exit 0; }
mkdir -p "$S"
HECHOS=""
for p in mirador pintura reproductor; do
  [ -x "$AQUI/$p/haz64.sh" ] || continue
  h=$("$AQUI/$p/haz64.sh" "$S" | tail -1)
  case "$h" in hechos:*) HECHOS="$HECHOS ${h#hechos:}" ;; *) echo "hazmultimedia.sh: $p no dice lo hecho: $h" >&2; exit 1 ;; esac
done
echo "hechos:$(echo "$HECHOS" | tr -s ' ')"
