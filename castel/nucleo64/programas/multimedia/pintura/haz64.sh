#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/pintura/haz64.sh SALIDA - Pintura 64 para Hispa-64 (el paquete
# «multimedia»): la Pintura 2 de castel/nucleo32/oficina/pintura (fuentes.lst)
# con lo de hoy (fuentes_hoy.lst y -DOFI_HOY: la cinta, el tema claro u
# oscuro, las capas con OpenRaster, el guardado automático con la
# recuperación, WebP, AVIF y HEIC con multimedia/comun/imagenes.c), con el
# compilador cruzado de Hispa-64, estática. Deja SALIDA/PINTURA y dice en
# la última línea «hechos: PINTURA». La de Hispa-Pentium (oficina/pintura/
# hacer.sh) no cambia. Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
S=${1:?uso: haz64.sh SALIDA}
# shellcheck source=../comun/oficina64.sh
. "$AQUI/../comun/oficina64.sh"
[ -x "$CC" ] || { echo "hechos: (sin el compilador cruzado)"; exit 0; }
mkdir -p "$S" "$MMO/pintura"
PIN=$OFI/pintura
mm_libs
MMINC=$(grep '^inc: ' "$MMO/libs.txt" | tail -1 | sed 's/^inc: //')
# lo de oficina/comun (los «comun/x» de las dos listas)
COMUNES=$(cat "$PIN/fuentes.lst" "$PIN/fuentes_hoy.lst" | grep -o '^comun/[a-z_]*' | sed 's|^comun/||' | tr '\n' ' ')
# shellcheck disable=SC2086
mm_oficina $COMUNES
OBJS=""
for l in fuentes.lst fuentes_hoy.lst; do
  while read -r c w; do
    case "$c" in ""|\#*|comun/*) continue;; esac
    o=$MMO/pintura/$(basename "$c").o
    # (los .inc de Pintura también cuentan: ventana_hoy.inc va dentro de ventana.c)
    [ -f "$o" ] && [ -n "$(find "$PIN" -name '*.inc' -newer "$o" | head -1)" ] && rm -f "$o"
    if [ "$w" = "-w" ]; then
      # shellcheck disable=SC2086
      mm_compila "$OFI/$c.c" "$o" -w $INC_OFI -I"$PIN"
    else
      # shellcheck disable=SC2086
      mm_compila "$OFI/$c.c" "$o" $W $INC_OFI -I"$PIN"
    fi
    OBJS="$OBJS $o"
  done < "$PIN/$l"
done
# la biblioteca de las imágenes
for c in imagenes heif; do
  # shellcheck disable=SC2086
  mm_compila "$MM/comun/$c.c" "$MMO/pintura/mm_$c.o" $W $INC_OFI $MMINC
  OBJS="$OBJS $MMO/pintura/mm_$c.o"
done
# shellcheck disable=SC2086
nice "$CC" -static -o "$S/PINTURA" $OBJS $OFI_OBJS $MM_LIBS
"$TIRA" --strip-unneeded "$S/PINTURA"
echo "hechos: PINTURA"
