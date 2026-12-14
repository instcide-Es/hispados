#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tests/run_surf_seguridad_tests.sh CARPETA
# (AUDITORÍA 0.8.28, NV1 y NV2) el Navegador completo en el anfitrión
# (w32/surf/anfitrion.c, el surfppm de siempre) compilado en 32 bits, como en
# Hispa-Pentium, con ASan y UBSan, con las páginas hechas a mala idea de las
# mutaciones de Claude 1 (tests/surf/seguridad/): un BMP y un GIF de medidas
# enormes (la cuenta del tamaño de la imagen daba la vuelta y se escribía
# fuera) y dos tablas con colspan enorme (la cuenta de las columnas daba la
# vuelta; con 2147483647, realloc con 0 y doble liberación). Basta con
# visitarlas. Dice «  OK   ...» o «  FAIL ...» de cada una.
set -u
cd "$(dirname "$(readlink -f "$0")")/.."
O=$(readlink -f "${1:?uso: run_surf_seguridad_tests.sh CARPETA}")
mkdir -p "$O"
B=$O/b
SAN="-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer"
CF="-m32 -O1 -g $SAN -std=gnu99 -w -D_GNU_SOURCE -DSURF_ANFITRION -fno-common"
for l in libcss libparserutils libwapcaplet libnsutils libnsfb libnspsl libsvgtiny libnsgif libnsbmp libhubbub libdom; do CF="$CF -Iterceros/netsurf/$l/include"; done
CF="$CF -DNDEBUG '-D_ALIGNED=__attribute__((aligned))'"
OBJ=$(xargs -n1 < w32/surf/fuentes.txt | grep -v -e '^w32/surf/surf.c$' -e '^w32/surf/apoyo.c$' -e '^w32/surf/memoria.c$' -e '^w32/surf/guion.c$' -e 'css_property_parser_gen.c' | sed "s|\.c$|.o|; s|^|$B/anf/|")
OBJ="$OBJ $B/anf/w32/surf/anfitrion.o $B/anf/w32/surf/anfitrion_rh.o $B/anf/w32/surf/guion_nada.o $B/anf/terceros/netsurf/netsurf/content/handlers/javascript/none/none.o"
# shellcheck disable=SC2086
if ! nice -n 10 make -s -k -j${SURF_J:-8} -f w32/surf/surf.mk B="$B" "SURF_ANF_CF=$CF" $OBJ > "$O/make.txt" 2>&1 \
   || ! gcc -m32 $SAN -g -o "$O/surfppm" $OBJ -lm -lz >> "$O/make.txt" 2>&1; then
  echo "  FAIL el Navegador en 32 bits con ASan no se compila (¿gcc -m32 y la zlib de 32 bits?): $(grep -m 2 'error' "$O/make.txt" | tr '\n' ' ')"
  exit 1
fi
mkdir -p "$O/RECURSOS"
cp terceros/netsurf/netsurf/resources/default.css terceros/netsurf/netsurf/resources/quirks.css terceros/netsurf/netsurf/resources/adblock.css \
   terceros/netsurf/netsurf/resources/internal.css w32/surf/recursos/MESSAGES w32/surf/recursos/inicio.htm w32/surf/recursos/BROTLI.DIC "$O/RECURSOS/"
export ASAN_OPTIONS=detect_leaks=0:allocator_may_return_null=1 UBSAN_OPTIONS=print_stacktrace=1 SURF_RECURSOS="$O/RECURSOS" SURF_LETRAS=terceros/dejavu
uno() {   # uno PÁGINA LO_QUE_ES
  local p=$1 s=$O/$(basename "$1").txt
  timeout 120 "$O/surfppm" -w 360 -h 300 -o "$O/p.ppm" "$(readlink -f "$p")" > "$s" 2>&1
  local r=$?
  if [ $r = 0 ] && ! grep -q 'Sanitizer\|runtime error\|double-free' "$s"; then echo "  OK   (auditoría 0.8.28, $2: se pinta sin salirse de la memoria"
  else echo "  FAIL (auditoría 0.8.28, $2 ($r): $(grep -m 1 'ERROR: AddressSanitizer\|runtime error\|double-free' "$s")"; fi
}
uno tests/surf/seguridad/imagen_bmp.html "NV1) una página con un BMP de 4 x 268 millones de puntos (102 octetos)"
uno tests/surf/seguridad/imagen_gif.html "NV1) una página con un GIF de medidas enormes (126 octetos)"
uno tests/surf/seguridad/colspan_8.html "NV2) una tabla con colspan=1431655765 y rowspan=3"
uno tests/surf/seguridad/colspan_doble.html "NV2) una tabla con colspan=2147483647"
