#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/grabar/hazgrabar.sh SALIDA [musl|anfitrion|asan]
# Grabar CD, DVD y Blu-ray en Hispa-64 (docs/64/HISPA-64.md, sección 78):
#   GRABAD      el servicio (grabad.c, con la lógica MMC: mmc.c): lo lanza el
#               núcleo cuando hay un lector ATAPI
#   GRABAR      la orden de la consola (grabar.c; y leer discos de datos:
#               discofs.c, ISO 9660, Joliet y UDF)
#   GRABADISCO  «Grabar disco», la ventana (grabadisco.c), con lo común de
#               los accesorios (accesorios/ap.c, el estilo de hoy)
#   MGRABAR     la prueba de la lógica contra la grabadora de mentira
# musl (lo de serie): estáticos, para la unidad (los objetos, en
# build/grabar64-obj). anfitrion: para Linux, con el núcleo de mentira dentro
# de GRABAD (grabar_anfitrion.c) y la ventana de mentira de la oficina; asan,
# lo mismo con ASan y UBSan. La última línea dice lo hecho.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1; MODO=${2:-musl}
[ -n "$S" ] || { echo "uso: hazgrabar.sh SALIDA [musl|anfitrion|asan]" >&2; exit 2; }
mkdir -p "$S"; S=$(cd "$S" && pwd)
OFI=$R/castel/nucleo32/oficina
AC=$AQUI/../accesorios
case "$MODO" in
  musl)
    CC=${MUSL_CC:-$R/build/musl/bin/musl-gcc}
    [ -x "$CC" ] || { echo "hechos: (sin musl)"; exit 0; }
    O=$R/build/grabar64-obj; CF="-std=gnu11 -O2 -g0 -fno-stack-protector"; LD="-static"; D=""; SO=so_hispa64; OF="-DOFI_HISPA64 -DOFI_HOY" ;;
  anfitrion) CC=gcc; O=$S/obj-anfitrion; CF="-std=gnu11 -O2 -g"; LD=""; D="-DGRAB_ANFITRION"; SO=so_anfitrion; OF="-DOFI_HOY" ;;
  asan)
    CC=gcc; O=$S/obj-asan
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
    LD="-fsanitize=address,undefined"; D="-DGRAB_ANFITRION"; SO=so_anfitrion; OF="-DOFI_HOY" ;;
  *) echo "hazgrabar.sh: ¿$MODO?" >&2; exit 2 ;;
esac
mkdir -p "$O"
W="-Wall -Wextra -Wconversion -Wno-sign-conversion"
for f in mmc sha256 discofs grab_cliente mgrabar mmc_modelo grabar; do
  # shellcheck disable=SC2086
  "$CC" $CF $W -I"$AQUI" -c "$AQUI/$f.c" -o "$O/$f.o"
done
# shellcheck disable=SC2086
"$CC" $CF $W $D -pthread -I"$AQUI" -c "$AQUI/grabad.c" -o "$O/grabad.o"
EXTRA=""
if [ "$MODO" != musl ]; then
  # shellcheck disable=SC2086
  "$CC" $CF $W -pthread -I"$AQUI" -c "$AQUI/grabar_anfitrion.c" -o "$O/grabar_anfitrion.o"
  EXTRA="$O/grabar_anfitrion.o $O/mmc_modelo.o"
fi
# shellcheck disable=SC2086
"$CC" $CF $LD -pthread -o "$S/GRABAD" "$O/grabad.o" "$O/grab_cliente.o" "$O/mmc.o" "$O/sha256.o" $EXTRA
# shellcheck disable=SC2086
"$CC" $CF $LD -o "$S/GRABAR" "$O/grabar.o" "$O/grab_cliente.o" "$O/mmc.o" "$O/sha256.o" "$O/discofs.o"
# shellcheck disable=SC2086
"$CC" $CF $LD -o "$S/MGRABAR" "$O/mgrabar.o" "$O/mmc.o" "$O/mmc_modelo.o" "$O/sha256.o" "$O/discofs.o"
HECHOS="GRABAD GRABAR MGRABAR"
# la ventana, con lo común de los accesorios (como hazaccesorios.sh)
VW="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
INC="-I$OFI/comun -I$AC -I$AQUI -I$AQUI/../ventanas -I$R/terceros/miniz -I$R/terceros/stb"
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
# shellcheck disable=SC2086
"$CC" $CF $OF -w $INC -I"$O" -c "$AC/ap_letras.c" -o "$O/ap_letras.o"
COMUN="$O/ap_letras.o"
for c in texto ttf letras lienzo ui cinta iconos hoy orto avisa archivo_hoy $SO; do
  if [ ! -f "$O/c_$c.o" ] || [ "$OFI/comun/$c.c" -nt "$O/c_$c.o" ]; then
    # shellcheck disable=SC2086
    "$CC" $CF $OF -w $INC -c "$OFI/comun/$c.c" -o "$O/c_$c.o"
  fi
  COMUN="$COMUN $O/c_$c.o"
done
# shellcheck disable=SC2086
"$CC" $CF $OF $VW $INC -c "$AC/ap.c" -o "$O/ap.o"
# shellcheck disable=SC2086
"$CC" $CF $OF $VW $INC -c "$AQUI/grabadisco.c" -o "$O/grabadisco.o"
# shellcheck disable=SC2086
"$CC" $CF $LD -pthread -o "$S/GRABADISCO" "$O/grabadisco.o" "$O/ap.o" "$O/grab_cliente.o" "$O/mmc.o" "$O/sha256.o" $COMUN -lm
HECHOS="$HECHOS GRABADISCO"
[ "$MODO" = musl ] && for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
echo "hechos: $HECHOS"
