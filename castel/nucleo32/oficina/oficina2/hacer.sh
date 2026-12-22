#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/hacer.sh PROGRAMA SALIDA [pentium|anfitrion|asan]
# Los programas de la oficina 2 de Hispa-Pentium (docs/PENTIUM.md, «La
# oficina 2 entera»): los de la Oficina 64 (los mismos fuentes en C
# portable), con la biblioteca de la oficina de 32 bits (oficina/comun), la
# cara de Pluma 2 y Cuentas 2 (ap_clasica.c) y, en Hispa-Pentium, una
# biblioteca de C pequeña (libc/):
#   PRESENTA   Presentaciones 2 (.HPRE, .ODP, .PPTX, el pase, el PDF)
#   PUBLICA    Publicaciones 2 (carteles, dípticos, tarjetas, el PDF)
#   FACTURAS   Facturas 2 (clientes, productos, series, IVA e IRPF, el PDF)
#   DATOS      Datos 2 (tablas, formularios, consultas, informes; SQLite)
#   LECTOR     el Lector de PDF 2 (el motor de Hispa-PDF, nucleo32/pdf)
# pentium (lo de serie): SALIDA es el .BIN (un programa del anillo 3
# enlazado para 0x40000000, -march=i586, sin CMOV); anfitrion y asan: el
# programa de Linux con la ventana de mentira (las pruebas). Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
OFI=$(readlink -f "$AQUI/..")
RAIZ=$(readlink -f "$AQUI/../../../..")
PROG=${1:?uso: hacer.sh PROGRAMA SALIDA [pentium|anfitrion|asan]}
SAL=$(readlink -f "${2:?uso: hacer.sh PROGRAMA SALIDA [pentium|anfitrion|asan]}")
MODO=${3:-pentium}
HP=$RAIZ/castel/nucleo32/pdf
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result"
INC="-I$OFI/comun -I$AQUI -I$RAIZ/terceros/miniz -I$RAIZ/terceros/stb"
case "$MODO" in
  pentium)
    O=$RAIZ/build/oficina2-pentium
    GCCINC=$(gcc -m32 -print-file-name=include)
    CF="-m32 -std=gnu11 -march=i586 -O2 -ffreestanding -nostdinc -isystem $GCCINC -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
        -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -DOFI_PENTIUM -DOFI_CLASICA"
    INC="-I$AQUI/libc $INC"
    SO=so_pentium ;;
  anfitrion)
    O=$(dirname "$SAL")/obj-anfitrion; CF="-std=gnu11 -O2 -g -DOFI_CLASICA"; SO=so_anfitrion ;;
  asan)
    O=$(dirname "$SAL")/obj-asan
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_CLASICA"
    SO=so_anfitrion ;;
  *) echo "hacer.sh: ¿$MODO?" >&2; exit 2 ;;
esac
mkdir -p "$O"
OBJS=""
compila() {   # FUENTE.c OBJETO [-w] [más banderas]: solo si ha cambiado (o una cabecera)
  local c=$1 o=$2 w=$W
  shift 2
  if [ "${1:-}" = "-w" ]; then w="-w"; shift; fi
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ "$AQUI/hacer.sh" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" "$HP" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    gcc $CF $w $INC "$@" -c "$c" -o "$o"
  fi
  OBJS="$OBJS $o"
}
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$RAIZ/terceros/dejavu" "$O/letras_dejavu.c"
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w
for c in texto ttf letras lienzo ui cinta iconos zip xml pdfsal imagen miniz_ofi archivo_hoy retro; do
  f=""; case $c in letras|imagen|miniz_ofi) f="-w" ;; esac
  compila "$OFI/comun/$c.c" "$O/comun_$c.o" $f
done
compila "$OFI/comun/$SO.c" "$O/comun_$SO.o"
compila "$AQUI/ap_clasica.c" "$O/ap_clasica.o"
compila "$AQUI/hoy_clasica.c" "$O/hoy_clasica.o"
compila "$AQUI/ruta_original.c" "$O/ruta_original.o"
if [ "$MODO" = pentium ]; then
  compila "$AQUI/libc/libc_pentium.c" "$O/libc_pentium.o"
  # (ABRIR-URL) el cuadro de Abrir acepta direcciones web: el motor de las
  # descargas y su ventana de avance (descargas/, solo en Hispa-Pentium)
  compila "$OFI/../descargas/motor.c" "$O/descargas_motor.o"
  compila "$OFI/../descargas/abre_url.c" "$O/descargas_abre_url.o"
fi
unos() {   # PREFIJO...: los objetos de AQUI/PREFIJO*.c
  local p c
  for p in "$@"; do
    for c in "$AQUI"/$p*.c; do
      [ -f "$c" ] && compila "$c" "$O/$(basename "$c" .c).o"
    done
  done
}
case "$PROG" in
  PRESENTA) compila "$AQUI/o64.c" "$O/o64.o"; unos lamina presenta ;;
  PUBLICA) compila "$AQUI/o64.c" "$O/o64.o"; unos lamina publica ;;
  FACTURAS) compila "$AQUI/o64.c" "$O/o64.o"; unos facturas ;;
  DATOS)
    compila "$AQUI/o64.c" "$O/o64.o"
    SQF="-DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION=1 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DQS=0 -DSQLITE_ENABLE_MATH_FUNCTIONS=1
         -DSQLITE_OMIT_DEPRECATED=1 -DSQLITE_OMIT_SHARED_CACHE=1"
    INC="$INC -I$RAIZ/terceros/sqlite"
    if [ "$MODO" = pentium ]; then
      # En Hispa-Pentium SQLite no abre archivos (SQLITE_OS_OTHER: el VFS
      # mínimo de libc/sqlite_pentium.c): la base va entera en la memoria
      # (datos_motor.c) y los temporales también (SQLITE_TEMP_STORE=3). OJO:
      # SQLITE_ZERO_MALLOC, SQLITE_OMIT_AUTOINIT y SQLITE_OMIT_RANDOMNESS se
      # miran con #ifdef: ni con «=0» (deja a SQLite sin memoria ni arranque).
      # Los SQLITE_OMIT_* de la segunda línea (y UNTESTABLE) quitan lo que
      # Datos no usa (EXPLAIN, trazas, permisos): unos 16 KB menos, y son de
      # los que SQLite recomienda para adelgazar. (revisión 10/12/2026) SIN
      # «MAX_EXPR_DEPTH=0»: sin tope, una vista de 30.000 términos en una base
      # ajena agotaba la pila de Datos al abrirla (el tope de siempre, 1000,
      # la deja en «Expression tree is too large» y la base no se abre)
      # shellcheck disable=SC2086
      compila "$RAIZ/terceros/sqlite/sqlite3.c" "$O/sqlite3.o" -w -Os $SQF -DSQLITE_OS_OTHER=1 -DSQLITE_OMIT_WAL=1 -DSQLITE_OMIT_LOCALTIME=1 \
        -DSQLITE_TEMP_STORE=3 -DSQLITE_OMIT_AUTHORIZATION=1 -DSQLITE_OMIT_PROGRESS_CALLBACK=1 -DSQLITE_OMIT_TRACE=1 -DSQLITE_OMIT_EXPLAIN=1 \
        -DSQLITE_OMIT_COMPILEOPTION_DIAGS=1 -DSQLITE_UNTESTABLE=1
      compila "$AQUI/libc/sqlite_pentium.c" "$O/sqlite_pentium.o"
    else
      # shellcheck disable=SC2086
      compila "$RAIZ/terceros/sqlite/sqlite3.c" "$O/sqlite3.o" -w -Os $SQF -DHAVE_USLEEP=1
    fi
    unos datos ;;
  LECTOR)
    # el motor de Hispa-PDF con sus nombres aparte (su fmt, su dice...) y lo
    # que pide a su so.h, con el de la oficina (lector/puente.c)
    REN="-Dfmt=hpdf_fmt -Dvfmt=hpdf_vfmt -Ddice=hpdf_dice -Dutf8_a_437=hpdf_utf8_a_437 -Dde_437=hpdf_de_437 -Da_utf8=hpdf_a_utf8"
    [ -f "$O/hpdf_fuentes.c" ] || python3 -I "$HP/haz_fuentes.py" "$RAIZ/terceros/dejavu" "$O/hpdf_fuentes.c"
    INC0=$INC
    INC="${INC/-I$OFI\/comun /} -I$HP -I$AQUI/lector"
    for c in objetos documento filtros cifra escribe paginas fuente pinta texto imagen util; do
      # shellcheck disable=SC2086
      compila "$HP/$c.c" "$O/hpdf_$c.o" -w $REN
    done
    compila "$O/hpdf_fuentes.c" "$O/hpdf_fuentes.o" -w
    # shellcheck disable=SC2086
    compila "$AQUI/lector/formulario.c" "$O/lector_formulario.o" $REN
    INC="$INC0 -I$HP -I$AQUI/lector"
    # shellcheck disable=SC2086
    compila "$AQUI/lector/puente.c" "$O/lector_puente.o" $REN
    compila "$AQUI/lector/lector.c" "$O/lector.o" ;;
  *) echo "hacer.sh: ¿$PROG?" >&2; exit 2 ;;
esac
if [ "$MODO" = pentium ]; then
  nasm -f elf32 "$OFI/comun/entrada.asm" -o "$O/entrada.o"
  # shellcheck disable=SC2086
  ld -m elf_i386 --no-warn-rwx-segments -z noexecstack --gc-sections -T "$OFI/comun/pentium.ld" -o "$O/$PROG.elf" "$O/entrada.o" $OBJS
  objcopy -O binary "$O/$PROG.elf" "$SAL"
  # (sin la cabecera HPU3, que son datos: con una imagen de 960 K a 1 MB su «dd _fin_imagen» se lee como un cmovo)
  if objdump -d "$O/$PROG.elf" | awk '/^[0-9a-f]+ <.*>:$/ { f = $2 } f != "<_inicio>:"' | grep -qE '\scmov'; then echo "hacer.sh: ¡hay CMOV!" >&2; exit 1; fi
  T=$(stat -c %s "$SAL")
  MAX=$(( $(sed -n 's/^ *constante MAX_PROGRAMA = \(0x[0-9A-Fa-f]*\).*/\1/p' "$RAIZ/castel/nucleo32/usuario.cas") ))
  [ "$T" -le "$MAX" ] || { echo "hacer.sh: $PROG.BIN mide $T y el núcleo no carga más de $MAX" >&2; exit 1; }
  echo "hacer.sh: $SAL ($T octetos)"
else
  L=""; [ "$MODO" = asan ] && L="-fsanitize=address,undefined"
  # shellcheck disable=SC2086
  gcc $L -o "$SAL" $OBJS -lm
  echo "hacer.sh: $SAL"
fi
