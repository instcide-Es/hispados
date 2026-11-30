#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/mirador/anfitrion.sh SALIDA [asan|rapido] - el Mirador en Linux,
# para las pruebas: lo mismo que MIRADOR de Hispa-64 con la ventana de
# mentira de oficina/comun/so_anfitrion.c (OFI_GUION, OFI_CAPTURAS,
# OFI_VENTANA) y las bibliotecas de las imágenes del anfitrión
# (comun/hazlibs.sh anfitrion). Con ASan y UBSan por defecto. Deja también, al
# lado, «imagenes» (pruebas/prueba_imagenes.c: la prueba de imagenes.c).
# Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
MM=$(cd "$AQUI/.." && pwd)
R=$(cd "$MM/../../../.." && pwd)
OFI=$R/castel/nucleo32/oficina
SAL=${1:?uso: anfitrion.sh SALIDA [asan|rapido]}
MODO=${2:-asan}
O=$(dirname "$SAL")/obj-mirador-$MODO
mkdir -p "$O"
"$MM/comun/hazlibs.sh" anfitrion > "$O/libs.txt" 2>&1 || { tail -3 "$O/libs.txt" >&2; exit 1; }
INC_MM=$(grep '^inc: ' "$O/libs.txt" | sed 's/^inc: //')
LIBS=$(grep '^libs: ' "$O/libs.txt" | sed 's/^libs: //')
if [ "$MODO" = asan ]; then BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
else BF="-O2 -g"; fi
BF="$BF -std=gnu11 -DOFI_HOY -D_GNU_SOURCE -pthread"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-format-truncation"
INC="-I$OFI/comun -I$MM/comun -I$R/terceros/miniz -I$R/terceros/stb $INC_MM"
[ -f "$O/letras_dejavu.c" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
OBJS=""
compila() {   # FUENTE OBJETO [avisos]
  local c=$1 o=$2 w=${3:-$W}
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$MM/comun" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice gcc $BF $w $INC -c "$c" -o "$o"
  fi
  OBJS="$OBJS $o"
}
for c in texto ttf lienzo ui iconos cinta hoy orto so_anfitrion; do compila "$OFI/comun/$c.c" "$O/ofi_$c.o"; done
compila "$OFI/comun/letras.c" "$O/ofi_letras.o" -w
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w
COMUN=$OBJS
OBJS=""
for c in imagenes heif exif; do compila "$MM/comun/$c.c" "$O/mm_$c.o"; done
MMOBJS=$OBJS
OBJS=""
compila "$AQUI/mirador.c" "$O/mirador.o"
# shellcheck disable=SC2086
nice g++ $BF -o "$SAL" $OBJS $MMOBJS $COMUN $LIBS
OBJS=""
compila "$AQUI/pruebas/prueba_imagenes.c" "$O/prueba_imagenes.o"
# shellcheck disable=SC2086
nice g++ $BF -o "$(dirname "$SAL")/imagenes" $OBJS $MMOBJS $LIBS
echo "anfitrion.sh: $SAL"
