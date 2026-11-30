#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/mirador/haz64.sh SALIDA - Hispa-64: el Mirador (mirador.c), con
# la biblioteca de la oficina (el tema y la letra de hoy) y la de las imágenes
# (multimedia/comun: imagenes.c, heif.c y exif.c con libjpeg-turbo, libwebp,
# libavif, dav1d y libde265). Deja SALIDA/MIRADOR (estático) y dice
# «hechos: MIRADOR». Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
. "$AQUI/../comun/oficina64.sh"
S=${1:?uso: haz64.sh SALIDA}
mkdir -p "$S" "$MMO/mirador"
mm_libs
INC_MM=$(grep '^inc: ' "$MMO/libs.txt" | sed 's/^inc: //')
mm_oficina texto ttf letras lienzo ui iconos cinta hoy orto
OBJS=""
for c in imagenes heif exif; do
  # shellcheck disable=SC2086
  mm_compila "$MM/comun/$c.c" "$MMO/mirador/$c.o" $W $INC_OFI $INC_MM -pthread
  OBJS="$OBJS $MMO/mirador/$c.o"
done
# shellcheck disable=SC2086
mm_compila "$AQUI/mirador.c" "$MMO/mirador/mirador.o" $W -Wno-format-truncation $INC_OFI $INC_MM -pthread
# shellcheck disable=SC2086
nice "$CXX" -static -o "$S/MIRADOR" "$MMO/mirador/mirador.o" $OBJS $OFI_OBJS $MM_LIBS
"$TIRA" --strip-unneeded "$S/MIRADOR"
echo "hechos: MIRADOR"
