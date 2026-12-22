#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/gestdesc/hacer.sh CARPETA
# (GESTOR, 22/12/2026) Hace «Descargas», el gestor de descargas de
# Hispa-Pentium (docs/PENTIUM.md, «El gestor de descargas»): deja en CARPETA
# GESTDESC.BIN (gestdesc.c, la ventana; cola.c, la lista; sha256.c, la
# huella; con el motor común de las descargas, ../descargas/motor.c, y la
# ventana y la biblioteca de C de Comprimidos: ../comprim/ui.c y base.c), un
# programa del anillo 3 enlazado para 0x40000000 como MIRADOR.BIN; y, al
# lado de CARPETA, su acceso del menú Inicio (GESTDESC.MNU, «Descargas», de
# una sola ventana, y su icono, GESTDESC.ICP). Necesita gcc (con -m32),
# nasm, ld y objcopy. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
mkdir -p "${1:?uso: hacer.sh CARPETA}"
SAL=$(readlink -f "$1")
cd "$RAIZ"
O=build/gestdesc-pentium
mkdir -p $O
C=castel/nucleo32/comprim
G=castel/nucleo32/gestdesc
BF="-m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
    -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -I$C/inc -I$C"
for f in gestdesc cola sha256; do
  # shellcheck disable=SC2086
  gcc $BF -Wall -c $G/$f.c -o $O/$f.o
done
# shellcheck disable=SC2086
gcc $BF -Wall -c castel/nucleo32/descargas/motor.c -o $O/descargas_motor.o
for f in ui base; do
  # shellcheck disable=SC2086
  gcc $BF -Wall -c $C/$f.c -o $O/$f.o
done
nasm -f elf32 -DPRINCIPAL=principal $C/entrada.asm -o $O/entrada.o
ld -m elf_i386 --no-warn-rwx-segments -z noexecstack --gc-sections -T $C/pentium.ld -o $O/gestdesc.elf $O/entrada.o $O/gestdesc.o $O/cola.o $O/sha256.o \
  $O/descargas_motor.o $O/ui.o $O/base.o
objcopy -O binary $O/gestdesc.elf "$SAL/GESTDESC.BIN"
if objdump -d $O/gestdesc.elf | grep -qE '\scmov|\sfcomi|\sfucomi'; then echo "hacer.sh: GESTDESC.BIN lleva instrucciones de después del Pentium"; exit 1; fi
python3 -I tools/hpicono.py $G/gestdesc32.png "$SAL/../GESTDESC.ICP"
printf 'nombre=Descargas\r\nprograma=%s\r\nargumentos=\r\nicono=%s\r\nescritorio=no\r\ntipo=Internet\r\nunica=si\r\n' \
  "${GESTDESC_PROGRAMA:-\\HISPA\\GESTDESC.BIN}" "${GESTDESC_ICONO:-\\HISPA\\MENU\\GESTDESC.ICP}" > "$SAL/../GESTDESC.MNU"
