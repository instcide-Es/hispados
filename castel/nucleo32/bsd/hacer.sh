#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/bsd/hacer.sh CARPETA
# (CAPA-BSD) Hace, en CARPETA, los módulos de controlador (.HBD) de los
# controladores traídos de OpenBSD (terceros/bsd/openbsd/, sin tocar), cada
# uno con su ficha (bsd/modulos/*_ficha.c) y contra las cabeceras de la capa
# (bsd/include/): AUTRI.HBD (ALi M5451, Trident 4DWave, SiS 7018) y AUICH.HBD
# (AC'97 de Intel ICH y compatibles), los dos con el AC'97 de OpenBSD dentro.
# Un .HBD es lo que deja «ld -r»: un ELF de 32 bits reubicable, que
# SONIDO.BIN carga (bsd/modulo.c). Aquí mismo se comprueba que no pida a la
# capa ningún nombre que no tenga (bsd/exporta.c).
# Los objetos, en build/bsd-pentium/. Necesita gcc (con -m32), ld, nm y strip.
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(readlink -f "${1:?uso: hacer.sh CARPETA}")
mkdir -p "$SAL"
cd "$RAIZ"
O=build/bsd-pentium
mkdir -p $O
B=castel/nucleo32/bsd
T=terceros/bsd/openbsd/b7eb02e1/sys
CF="-m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
    -fno-builtin -fno-common -fno-strict-aliasing -fno-tree-loop-distribute-patterns -nostdinc
    -isystem $(gcc -m32 -print-file-name=include) -I$B/include -I$T -D_KERNEL -D__HISPA__ -w"
exporta=$(sed -n 's/^\t{"\([^"]*\)".*/\1/p' $B/exporta.c | sort)
# modulo NOMBRE FICHA FUENTES...
modulo() {
  local n=$1 ficha=$2 objs= f o
  shift 2
  for f in "$@"; do
    o=$O/$n-$(basename ${f%.c}).o
    # shellcheck disable=SC2086
    gcc $CF -c $f -o $o
    objs="$objs $o"
  done
  # shellcheck disable=SC2086
  gcc $CF -Wall -c $ficha -o $O/$n-ficha.o
  # shellcheck disable=SC2086
  ld -m elf_i386 -r -o $O/$n.o $objs $O/$n-ficha.o
  strip --strip-debug --remove-section=.comment --remove-section=.note.GNU-stack $O/$n.o
  # lo que pide a la capa: todo tiene que estar en exporta.c
  local faltan
  faltan=$(comm -23 <(nm -u $O/$n.o | awk '{print $2}' | sort -u) <(echo "$exporta"))
  if [ -n "$faltan" ]; then
    echo "bsd/hacer.sh: el módulo $n pide nombres que la capa no tiene (bsd/exporta.c):" $faltan >&2
    exit 1
  fi
  cp $O/$n.o "$SAL/$(echo $n | tr a-z A-Z).HBD"
}
modulo autri $B/modulos/autri_ficha.c $T/dev/pci/autri.c $T/dev/ic/ac97.c
modulo auich $B/modulos/auich_ficha.c $T/dev/pci/auich.c $T/dev/ic/ac97.c
