#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/camara/hazcamara.sh SALIDA [musl|anfitrion|asan]
# La cámara de Hispa-64, primer paso (Estudios/SOMA-aprovechar.md): la lógica
# de las cámaras USB (uvc.c, nuestra) y su prueba:
#   MCAMARA   mcamara.c: una cámara de mentira entera y una cámara hostil
# musl (lo de serie): estático, para la unidad de Hispa-64 (con MUSL_CC se
# dice otro musl-gcc; si no, el de build/musl). anfitrion: para Linux; asan,
# lo mismo con ASan y UBSan. La última línea dice lo hecho.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1; MODO=${2:-musl}
[ -n "$S" ] || { echo "uso: hazcamara.sh SALIDA [musl|anfitrion|asan]" >&2; exit 2; }
mkdir -p "$S"; S=$(cd "$S" && pwd)
case "$MODO" in
  musl)
    CC=${MUSL_CC:-$R/build/musl/bin/musl-gcc}
    [ -x "$CC" ] || { echo "hechos: (sin musl)"; exit 0; }
    CF="-std=gnu11 -O2 -g0 -fno-stack-protector"; LD="-static" ;;
  anfitrion) CC=gcc; CF="-std=gnu11 -O2 -g"; LD="" ;;
  asan)
    CC=gcc
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
    LD="-fsanitize=address,undefined" ;;
  *) echo "hazcamara.sh: ¿$MODO?" >&2; exit 2 ;;
esac
O=$S/obj-$MODO; mkdir -p "$O"
# la lógica, con todos los avisos
# shellcheck disable=SC2086
"$CC" $CF -Wall -Wextra -Wconversion -Wno-sign-conversion -c "$AQUI/uvc.c" -o "$O/uvc.o"
# la prueba (stb_image, de terceros, va dentro de mcamara.c: sus avisos, no)
# shellcheck disable=SC2086
"$CC" $CF -Wall -Wextra -Wno-unused-function -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-but-set-variable -Wno-unused-parameter \
  -I"$AQUI" -I"$R/terceros/stb" -c "$AQUI/mcamara.c" -o "$O/mcamara.o"
# shellcheck disable=SC2086
"$CC" $CF $LD -o "$S/MCAMARA" "$O/mcamara.o" "$O/uvc.o" -lm
echo "hechos: MCAMARA"
