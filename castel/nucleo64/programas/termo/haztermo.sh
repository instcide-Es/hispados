#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/termo/haztermo.sh SALIDA [musl|anfitrion|asan]
# El Termómetro 64 (docs/64/HISPA-64.md, sección 54):
#   TERMO    el Termómetro con ventana (termo.c, sensores.c, grafica.c,
#            carga.c, lectura.c), con la cara de la Oficina 64 (oficina/comun con
#            OFI_HOY y ap.c de los accesorios) y la lógica de Hispa-Pentium
#            tal cual (castel/nucleo32/termo: potencia.c, veredicto.c,
#            disco.c, nvidia.c, ram_alg.c)
#   MTERMO   la prueba de lo del núcleo (/dev/cpu/N/msr, /dev/termo y sus
#            ioctl) y de la lógica, sin ventana (mtermo.c)
# musl (lo de serie): estáticos, para la unidad de Hispa-64 (los objetos, en
# build/termo-obj). anfitrion: para Linux, con la ventana de mentira de
# comun/so_anfitrion.c (pruebas_termo.sh); asan, lo mismo con ASan y UBSan.
# Sin «make -j». La última línea dice lo hecho («hechos: TERMO MTERMO»).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1; MODO=${2:-musl}
[ -n "$S" ] || { echo "uso: haztermo.sh SALIDA [musl|anfitrion|asan]" >&2; exit 2; }
mkdir -p "$S"; S=$(cd "$S" && pwd)
OFI=$R/castel/nucleo32/oficina
PT=$R/castel/nucleo32/termo
AC=$AQUI/../accesorios
case "$MODO" in
  musl)
    CC=$R/build/musl/bin/musl-gcc
    [ -x "$CC" ] || { echo "hechos: (sin musl)"; exit 0; }
    O=$R/build/termo-obj
    CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY -DDI_ANFITRION -DNV_ANFITRION"
    LD="-static"; SO=so_hispa64 ;;
  anfitrion)
    CC=gcc; O=$S/obj; CF="-std=gnu11 -O2 -g -DOFI_HOY -DDI_ANFITRION -DNV_ANFITRION"; LD=""; SO=so_anfitrion ;;
  asan)
    CC=gcc; O=$S/obj-asan
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_HOY -DDI_ANFITRION -DNV_ANFITRION"
    LD="-fsanitize=address,undefined"; SO=so_anfitrion ;;
  *) echo "haztermo.sh: ¿$MODO?" >&2; exit 2 ;;
esac
mkdir -p "$O"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation -Wno-stringop-truncation"
INC="-I$OFI/comun -I$AC -I$AQUI -I$PT -I$PT/../juegos -I$AQUI/../ventanas -I$R/terceros/miniz -I$R/terceros/stb"
compila() {   # FUENTE OBJETO [-w] [más banderas]
  local c=$1 o=$2 w=$W
  shift 2
  if [ "${1:-}" = "-w" ]; then w="-w"; shift; fi
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" "$PT" "$AC" -maxdepth 1 -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$CC" $CF $w $INC "$@" -c "$c" -o "$o"
  fi
}
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
if [ ! -f "$O/ap_letras.o" ] || [ "$AC/ap_letras.c" -nt "$O/ap_letras.o" ] || [ "$O/letras_dejavu.c" -nt "$O/ap_letras.o" ]; then
  # shellcheck disable=SC2086
  "$CC" $CF -w $INC -I"$O" -c "$AC/ap_letras.c" -o "$O/ap_letras.o"
fi
COMUN="$O/ap_letras.o"
for c in texto ttf letras lienzo ui cinta iconos hoy orto avisa archivo_hoy; do
  f=""; [ $c = letras ] && f="-w"
  compila "$OFI/comun/$c.c" "$O/comun_$c.o" $f; COMUN="$COMUN $O/comun_$c.o"
done
compila "$OFI/comun/$SO.c" "$O/comun_$SO.o"; COMUN="$COMUN $O/comun_$SO.o"
compila "$AC/ap.c" "$O/ap.o"; COMUN="$COMUN $O/ap.o"
# la lógica de Hispa-Pentium, tal cual
PEN=""
for c in potencia veredicto disco ram_alg nvidia; do
  compila "$PT/$c.c" "$O/pt_$c.o" -w; PEN="$PEN $O/pt_$c.o"
done
NUEVO=""
for c in sensores grafica carga lectura; do compila "$AQUI/$c.c" "$O/$c.o"; NUEVO="$NUEVO $O/$c.o"; done
compila "$AQUI/termo.c" "$O/termo.o"
HECHOS=""
# shellcheck disable=SC2086
"$CC" $LD -o "$S/TERMO" "$O/termo.o" $NUEVO $PEN $COMUN -lm -lpthread
HECHOS="$HECHOS TERMO"
# MTERMO: sin ventana (la lógica y lo del núcleo); ram_alg con RA_SIMULA (el fallo de mentira)
compila "$PT/ram_alg.c" "$O/pt_ram_alg_sim.o" -w -DRA_SIMULA
compila "$AQUI/mtermo.c" "$O/mtermo.o"
# shellcheck disable=SC2086
"$CC" $LD -o "$S/MTERMO" "$O/mtermo.o" "$O/sensores.o" "$O/carga.o" "$O/lectura.o" "$O/pt_potencia.o" "$O/pt_veredicto.o" "$O/pt_disco.o" "$O/pt_nvidia.o" "$O/pt_ram_alg_sim.o" -lm -lpthread
HECHOS="$HECHOS MTERMO"
if [ "$MODO" = musl ]; then
  for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
fi
echo "hechos:$HECHOS"
