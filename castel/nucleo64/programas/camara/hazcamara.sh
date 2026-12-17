#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/camara/hazcamara.sh SALIDA [musl|anfitrion|asan]
# La cámara de Hispa-64 (docs/64/HISPA-64.md, sección 75):
#   CAMARAD   el servicio (camarad.c, con la lógica de las cámaras USB,
#             uvc.c, nuestra): lo lanza el núcleo cuando hay una cámara
#   CAMARA    la Cámara, la ventana (camara.c): verse, fotos y vídeo .AVI
#             (avi.c), con lo común de la oficina (el estilo de hoy)
#   MCAMARA   la prueba de la lógica (mcamara.c): una cámara de mentira
#             entera y una cámara hostil; y las tramas para las demás pruebas
#   MCAMSRV   la prueba del servicio, sin ventana (mcamsrv.c)
# musl (lo de serie): estáticos, para la unidad de Hispa-64 (con MUSL_CC se
# dice otro musl-gcc; si no, el de build/musl; CAMARA, solo si están los
# objetos de hazventanas.sh en build/ventanas-obj). anfitrion: para Linux,
# con el núcleo de mentira dentro del servicio (camara_anfitrion.c) y la
# ventana de mentira de la oficina (so_anfitrion.c); asan, lo mismo con ASan
# y UBSan. La última línea dice lo hecho.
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
# los objetos: los de musl, en build/camara64-obj (SALIDA es la unidad de Hispa-64: ahí solo van los programas)
if [ "$MODO" = musl ]; then O=$R/build/camara64-obj; else O=$S/obj-$MODO; fi
mkdir -p "$O"
# la lógica, con todos los avisos
# shellcheck disable=SC2086
"$CC" $CF -Wall -Wextra -Wconversion -Wno-sign-conversion -c "$AQUI/uvc.c" -o "$O/uvc.o"
# girar 180° un JPEG sin descomprimirlo (la foto y el vídeo de una cámara montada al revés), con todos los avisos
# shellcheck disable=SC2086
"$CC" $CF -Wall -Wextra -Wconversion -Wno-sign-conversion -c "$AQUI/jgira.c" -o "$O/jgira.o"
# la prueba (stb_image, de terceros, va dentro de mcamara.c: sus avisos, no)
# shellcheck disable=SC2086
"$CC" $CF -Wall -Wextra -Wno-unused-function -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-but-set-variable -Wno-unused-parameter \
  -I"$AQUI" -I"$R/terceros/stb" -c "$AQUI/mcamara.c" -o "$O/mcamara.o"
# shellcheck disable=SC2086
"$CC" $CF $LD -o "$S/MCAMARA" "$O/mcamara.o" "$O/jgira.o" "$O/uvc.o" -lm
HECHOS="MCAMARA"
# el servicio y su prueba (docs/64/HISPA-64.md, sección 75), con todos los avisos
W="-Wall -Wextra -Wconversion -Wno-sign-conversion"
case "$MODO" in
  musl) D="" ; EXTRA="" ;;
  *) D="-DCAM_ANFITRION"; EXTRA="$AQUI/camara_anfitrion.c" ;;   # en Linux, con el núcleo de mentira dentro
esac
for f in camarad cam_cliente avi mcamsrv; do
  # shellcheck disable=SC2086
  "$CC" $CF $W $D -I"$AQUI" -c "$AQUI/$f.c" -o "$O/$f.o"
done
# shellcheck disable=SC2086
"$CC" $CF $W $D $LD -pthread -o "$S/CAMARAD" "$O/camarad.o" "$O/cam_cliente.o" "$O/uvc.o" $EXTRA
# shellcheck disable=SC2086
"$CC" $CF $LD -o "$S/MCAMSRV" "$O/mcamsrv.o" "$O/cam_cliente.o" "$O/avi.o"
HECHOS="$HECHOS CAMARAD MCAMSRV"
# la Cámara (la ventana), con lo común de la oficina (el estilo de hoy):
# con musl, los objetos de hazventanas.sh (build/ventanas-obj) y so_hispa64;
# en Linux, la ventana de mentira (so_anfitrion.c, con su guion y sus capturas)
OFI=$R/castel/nucleo32/oficina/comun
VW="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation -Wno-unused-but-set-variable"
if [ "$MODO" = musl ]; then
  V=$R/build/ventanas-obj
  if [ -f "$V/so_hispa64.o" ] && [ -f "$V/letras_dejavu.o" ]; then
    VF="$CF -DOFI_HISPA64 -DOFI_HOY -I$OFI -I$AQUI -I$R/terceros/stb"
    for c in ui iconos cinta; do
      # shellcheck disable=SC2086
      "$CC" $VF -w -c "$OFI/$c.c" -o "$O/v_$c.o"
    done
    # shellcheck disable=SC2086
    "$CC" $VF $VW -c "$AQUI/camara.c" -o "$O/camara.o"
    # shellcheck disable=SC2086
    "$CC" $CF $LD -pthread -o "$S/CAMARA" "$O/camara.o" "$O/cam_cliente.o" "$O/avi.o" "$O/jgira.o" "$O/uvc.o" "$O/v_ui.o" "$O/v_iconos.o" "$O/v_cinta.o" \
      "$V/comun_texto.o" "$V/comun_ttf.o" "$V/comun_letras.o" "$V/comun_lienzo.o" "$V/letras_dejavu.o" "$V/so_hispa64.o" -lm
    HECHOS="$HECHOS CAMARA"
  fi
else
  VF="$CF -DOFI_HOY -DCAM_ANFITRION -I$OFI -I$AQUI -I$R/terceros/stb"
  [ -f "$O/letras_dejavu.c" ] || python3 -I "$OFI/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
  BASE=""
  for c in texto ttf letras lienzo ui iconos cinta so_anfitrion; do
    # shellcheck disable=SC2086
    [ -f "$O/c_$c.o" ] && [ "$O/c_$c.o" -nt "$OFI/$c.c" ] || "$CC" $VF -w -c "$OFI/$c.c" -o "$O/c_$c.o"
    BASE="$BASE $O/c_$c.o"
  done
  # shellcheck disable=SC2086
  [ -f "$O/letras_dejavu.o" ] || "$CC" $VF -w -c "$O/letras_dejavu.c" -o "$O/letras_dejavu.o"
  # shellcheck disable=SC2086
  "$CC" $VF $VW -c "$AQUI/camara.c" -o "$O/camara.o"
  # shellcheck disable=SC2086
  "$CC" $CF $LD -pthread -o "$S/CAMARA" "$O/camara.o" "$O/cam_cliente.o" "$O/avi.o" "$O/jgira.o" "$O/uvc.o" $BASE "$O/letras_dejavu.o" -lm
  HECHOS="$HECHOS CAMARA"
fi
[ "$MODO" = musl ] && for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
echo "hechos: $HECHOS"
