# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/comun/oficina64.sh - Hispa-64, multimedia: lo común de los haz64.sh
# del Mirador, Pintura y el Reproductor (se lee con «.», no se ejecuta).
# Compila con el compilador cruzado de Hispa-64 (build/cruzado, estático) y
# la biblioteca de la oficina (castel/nucleo32/oficina/comun, con OFI_HOY y
# so_hispa64.c: el tema, la cinta, hoy.c). Deja:
#   R, MM (multimedia/), OFI (oficina/), CC, AR, TIRA, CF, W, MMO (build/mm-obj)
#   mm_compila FUENTE.c OBJETO [opciones...]   (solo si ha cambiado)
#   mm_oficina NOMBRE...  los objetos de oficina/comun (texto ttf letras lienzo
#                         imagen ui iconos cinta hoy pdfsal miniz_ofi...) en
#                         $OFI_OBJS, con las letras DejaVu y so_hispa64.o
#   mm_libs              las bibliotecas de las imágenes en $MM_LIBS (comun/hazlibs.sh)
# Sin «make -j»: un archivo cada vez, con nice.
R=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../../.." && pwd)
MM=$R/castel/nucleo64/programas/multimedia
OFI=$R/castel/nucleo32/oficina
V64=$R/castel/nucleo64/programas/ventanas
CR=${HISPA64_CRUZADO:-$R/build/cruzado}
CC=$CR/bin/x86_64-hispa64-musl-gcc
CXX=$CR/bin/x86_64-hispa64-musl-g++
AR=$CR/bin/x86_64-hispa64-musl-ar
TIRA=$CR/bin/x86_64-hispa64-musl-strip
MMO=$R/build/mm-obj
mkdir -p "$MMO/ofi"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY -D_GNU_SOURCE"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result"
INC_OFI="-I$OFI/comun -I$V64 -I$MM/comun -I$R/terceros/miniz -I$R/terceros/stb"

# mm_compila FUENTE OBJETO [opciones]: si el objeto no está, o es más viejo que
# la fuente o que alguna cabecera de oficina/comun o multimedia/comun
mm_compila() {
  local c=$1 o=$2
  shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$MM/comun" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice "$CC" $CF "$@" -c "$c" -o "$o"
  fi
}

mm_oficina() {
  local c w
  OFI_OBJS=""
  [ -f "$MMO/ofi/letras_dejavu.c" ] && [ "$MMO/ofi/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] \
    || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$MMO/ofi/letras_dejavu.c"
  for c in "$@"; do
    w="$W"
    case $c in letras|imagen|miniz_ofi) w="-w" ;; esac
    # shellcheck disable=SC2086
    mm_compila "$OFI/comun/$c.c" "$MMO/ofi/$c.o" $w $INC_OFI
    OFI_OBJS="$OFI_OBJS $MMO/ofi/$c.o"
  done
  mm_compila "$MMO/ofi/letras_dejavu.c" "$MMO/ofi/letras_dejavu.o" -w $INC_OFI
  # shellcheck disable=SC2086
  mm_compila "$OFI/comun/so_hispa64.c" "$MMO/ofi/so_hispa64.o" $W $INC_OFI
  OFI_OBJS="$OFI_OBJS $MMO/ofi/letras_dejavu.o $MMO/ofi/so_hispa64.o"
}

mm_libs() {
  "$MM/comun/hazlibs.sh" hispa64 > "$MMO/libs.txt" 2>&1 || { echo "oficina64.sh: las bibliotecas no se hacen: $(tail -3 "$MMO/libs.txt" | paste -sd '|')" >&2; return 1; }
  MM_LIBS=$(tail -1 "$MMO/libs.txt" | sed 's/^libs: //')
}
