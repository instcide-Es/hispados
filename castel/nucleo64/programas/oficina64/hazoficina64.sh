#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/oficina64/hazoficina64.sh SALIDA [musl|anfitrion|asan]
# Los programas nuevos de la Oficina 64 (docs/64/HISPA-64.md, «La Oficina 64,
# tanda 3»), con la biblioteca de la oficina (oficina/comun, con OFI_HOY), lo
# común de los accesorios (accesorios/ap.c) y lo de aquí (o64.c):
#   PRESENTA   Presentaciones: diapositivas, temas, el pase a pantalla
#              completa, el clasificador, .PRE, .ODP y .PPTX, el PDF
#              (lamina*.c, presenta.c)
#   PUBLICA    Publicaciones: carteles, dípticos, trípticos, tarjetas, los
#              marcos enlazados, las guías, el PDF (lamina*.c, publica.c)
#   DATOS      la base de datos (tablas, formularios, consultas, informes,
#              CSV) con SQLite (terceros/sqlite, de dominio público) (datos*.c)
#   FACTURAS   clientes, productos, series, IVA e IRPF, la factura en PDF
#              con el logotipo, CSV (facturas*.c)
# Cada uno se hace si están sus fuentes. musl (lo de serie): estáticos, para
# la unidad de Hispa-64 (los objetos en build/oficina64-obj); anfitrion y
# asan, para Linux con la ventana de mentira (las pruebas). Sin «make -j».
# Dice en la última línea lo hecho («hechos: PRESENTA ...»).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1; MODO=${2:-musl}
[ -n "$S" ] || { echo "uso: hazoficina64.sh SALIDA [musl|anfitrion|asan]" >&2; exit 2; }
mkdir -p "$S"; S=$(cd "$S" && pwd)
OFI=$R/castel/nucleo32/oficina
AC=$AQUI/../accesorios
case "$MODO" in
  musl)
    CC=$R/build/musl/bin/musl-gcc
    [ -x "$CC" ] || { echo "hechos: (sin musl)"; exit 0; }
    O=$R/build/oficina64-obj
    CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY"
    LD="-static"
    SO=so_hispa64 ;;
  anfitrion)
    CC=gcc; O=$S/obj; CF="-std=gnu11 -O2 -g -DOFI_HOY"; LD=""; SO=so_anfitrion ;;
  asan)
    CC=gcc; O=$S/obj-asan
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_HOY"
    LD="-fsanitize=address,undefined"; SO=so_anfitrion ;;
  *) echo "hazoficina64.sh: ¿$MODO?" >&2; exit 2 ;;
esac
mkdir -p "$O"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result"
INC="-I$OFI/comun -I$AQUI -I$AC -I$AQUI/../ventanas -I$R/terceros/miniz -I$R/terceros/stb -I$R/terceros/sqlite"
compila() {   # FUENTE.c OBJETO [-w] [más banderas]: solo si ha cambiado (o una cabecera)
  local c=$1 o=$2 w=$W
  shift 2
  if [ "${1:-}" = "-w" ]; then w="-w"; shift; fi
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" "$AC" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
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
for c in texto ttf letras lienzo ui cinta iconos hoy orto avisa archivo_hoy zip xml pdfsal imagen miniz_ofi retro; do
  f=""; case $c in letras|imagen|miniz_ofi) f="-w" ;; esac
  compila "$OFI/comun/$c.c" "$O/comun_$c.o" $f; COMUN="$COMUN $O/comun_$c.o"
done
compila "$OFI/comun/$SO.c" "$O/comun_$SO.o"
COMUN="$COMUN $O/comun_$SO.o"
compila "$AC/ap.c" "$O/ap.o"; COMUN="$COMUN $O/ap.o"
compila "$AQUI/o64.c" "$O/o64.o"; COMUN="$COMUN $O/o64.o"
HECHOS=""
enlaza() {   # NOMBRE OBJETOS...
  local n=$1; shift
  # shellcheck disable=SC2086
  "$CC" $LD -o "$S/$n" "$@" $COMUN -lm
  HECHOS="$HECHOS $n"
}
objs() {   # PREFIJO: los objetos de AQUI/PREFIJO*.c (en OBJS)
  local c o
  OBJS=""
  for c in "$AQUI"/$1*.c; do
    [ -f "$c" ] || continue
    o=$O/$(basename "$c" .c).o
    compila "$c" "$o"
    OBJS="$OBJS $o"
  done
}
# lo de las láminas (Presentaciones y Publicaciones)
LAM=""
if [ -f "$AQUI/lamina.c" ]; then objs lamina; LAM=$OBJS; fi
if [ -f "$AQUI/presenta.c" ]; then objs presenta; enlaza PRESENTA $OBJS $LAM; fi
if [ -f "$AQUI/publica.c" ]; then objs publica; enlaza PUBLICA $OBJS $LAM; fi
# Datos, con SQLite (la amalgamación, sin hilos ni extensiones)
if [ -f "$AQUI/datos.c" ]; then
  SQ=$O/sqlite3.o
  if [ ! -f "$SQ" ] || [ "$R/terceros/sqlite/sqlite3.c" -nt "$SQ" ]; then
    # shellcheck disable=SC2086
    "$CC" ${CF/-O2/-Os} -w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION=1 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DQS=0 \
      -DSQLITE_ENABLE_MATH_FUNCTIONS=1 -DSQLITE_OMIT_DEPRECATED=1 -DSQLITE_OMIT_SHARED_CACHE=1 -DHAVE_USLEEP=1 \
      -c "$R/terceros/sqlite/sqlite3.c" -o "$SQ"
  fi
  objs datos; enlaza DATOS $OBJS "$SQ"
fi
if [ -f "$AQUI/facturas.c" ]; then objs facturas; enlaza FACTURAS $OBJS; fi
if [ "$MODO" = musl ]; then
  for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
fi
echo "hechos:$HECHOS"
