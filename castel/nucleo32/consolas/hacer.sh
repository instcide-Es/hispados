#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/consolas/hacer.sh CARPETA
# (CONSOLAS) Hace Hispa-Nes e Hispa-System para Hispa-Pentium (docs/PENTIUM.md,
# «Las consolas»): deja en CARPETA HISPANES.BIN e HISPASMS.BIN, programas del
# anillo 3 en C (frontal.c con nes.c, o con sms.c + z80.c + psg.c; y el marco
# de los juegos: ../juegos/juego.c, dibujo.c y sintes.c, con la entrada y la
# biblioteca de C de Comprimidos) enlazados para 0x40000000; en CARPETA\NES y
# CARPETA\SMS los cartuchos nuestros (HISPA1.NES, Cometas; MANDOS.NES; BUZO.SMS;
# MANDOS.SMS), ensamblados aquí; y, al lado de CARPETA, el acceso del menú
# Inicio de cada uno (HISPANES.MNU e HISPASMS.MNU, «tipo=Juegos») con su icono
# (.ICP). Con JUEGOS_CARPETA=\OTRA, los .MNU dicen que los programas están allí
# (si no, en \HISPA\JUEGOS). Necesita gcc (con -m32), nasm, ld, objcopy y
# python3. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
mkdir -p "${1:?uso: hacer.sh CARPETA}"
SAL=$(readlink -f "$1")
cd "$RAIZ"
O=build/consolas-pentium
mkdir -p $O "$SAL/NES" "$SAL/SMS"
C=castel/nucleo32/comprim
J=castel/nucleo32/juegos
K=castel/nucleo32/consolas
python3 -I $J/datos386.py $O/datos386.h $O/letra.h
# (como mucho -march=i586: nada de CMOV ni de FCOMI, que el Pentium no tiene)
BF="-m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
    -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -I$C/inc -I$C -I$J -I$K -I$O"
W="-Wall -Wextra -Wno-unused-parameter"
for f in juego dibujo sintes; do
  # shellcheck disable=SC2086
  gcc $BF $W -c $J/$f.c -o $O/$f.o
done
# shellcheck disable=SC2086
gcc $BF -Wall -c $C/base.c -o $O/base.o
nasm -f elf32 -DPRINCIPAL=principal $C/entrada.asm -o $O/entrada.o
COMUN="$O/entrada.o $O/juego.o $O/dibujo.o $O/sintes.o $O/base.o"
for f in nes sms z80 psg; do
  # shellcheck disable=SC2086
  gcc $BF $W -c $K/$f.c -o $O/$f.o
done
# shellcheck disable=SC2086
gcc $BF $W -DNES -c $K/frontal.c -o $O/frontal_nes.o
# shellcheck disable=SC2086
gcc $BF $W -DSMS -c $K/frontal.c -o $O/frontal_sms.o
DONDE=${JUEGOS_CARPETA:-\\HISPA\\JUEGOS}
for j in "HISPANES:nes:Hispa-Nes:frontal_nes nes" "HISPASMS:sms:Hispa-System:frontal_sms sms z80 psg"; do
  IFS=: read -r B ICO NOMBRE OBJS <<< "$j"
  L=
  for f in $OBJS; do L="$L $O/$f.o"; done
  # shellcheck disable=SC2086
  ld -m elf_i386 --no-warn-rwx-segments -z noexecstack --gc-sections -T $C/pentium.ld -o $O/$B.elf $COMUN $L
  objcopy -O binary $O/$B.elf "$SAL/$B.BIN"
  if objdump -d $O/$B.elf | grep -qE '\scmov|\sfcomi|\sfucomi'; then echo "hacer.sh: $B.BIN lleva instrucciones de después del Pentium"; exit 1; fi
  python3 -I $K/hazicono.py $ICO "$SAL/../$B.ICP"
  printf "nombre=$NOMBRE\r\nprograma=%s\\\\$B.BIN\r\nargumentos=\r\nicono=%s\\\\$B.ICP\r\nescritorio=no\r\ntipo=Juegos\r\n" \
    "$DONDE" "${JUEGOS_ICONOS:-\\HISPA\\MENU}" > "$SAL/../$B.MNU"
done
# los cartuchos nuestros
python3 -I tools/asm6502.py nes/hispa1/hispa1.s "$SAL/NES/HISPA1.NES" > /dev/null
python3 -I tools/asm6502.py $K/prueba/mandos_nes.s "$SAL/NES/MANDOS.NES" > /dev/null
python3 -I tools/asmz80.py sms/buzo/buzo.s "$SAL/SMS/BUZO.SMS" > /dev/null
python3 -I tools/asmz80.py $K/prueba/mandos_sms.s "$SAL/SMS/MANDOS.SMS" > /dev/null
echo "hacer.sh: $(cd "$SAL" && ls HISPANES.BIN HISPASMS.BIN NES/* SMS/* | tr '\n' ' ')"
