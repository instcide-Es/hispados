#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# teclado/hacer.sh SALIDA
# (TABLETA) Hace TECLADO.BIN, el teclado en pantalla de Hispa-Pentium
# (docs/PENTIUM.md, «El modo tableta»): teclado.c y principal.c con la
# biblioteca de la oficina de 32 bits (oficina/comun: el corrector orto.c y
# orto_usuario.c, las letras DejaVu y el lienzo) y tp_pentium.c (las
# llamadas 260 a 263), enlazado para 0x40000000 como programa del anillo 3
# (como PLUMA.BIN). -march=i586: nada de CMOV. Necesita gcc (con -m32),
# nasm, ld y objcopy. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
OFI=$(readlink -f "$AQUI/../oficina")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(readlink -f "${1:?uso: hacer.sh SALIDA}")
O=$RAIZ/build/teclado-pentium
mkdir -p $O
python3 -I "$OFI/comun/haz_letras.py" "$RAIZ/terceros/dejavu" $O/letras_dejavu.c
BF="-m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
    -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -DOFI_PENTIUM
    -I$OFI/comun/inc -I$OFI/comun -I$AQUI -I$RAIZ/terceros/stb"
OBJS=""
for c in comun/texto comun/ttf comun/letras comun/lienzo comun/orto comun/orto_usuario comun/so_pentium; do
	o=$O/$(echo $c | tr / _).o
	# shellcheck disable=SC2086
	gcc $BF -w -c "$OFI/$c.c" -o $o
	OBJS="$OBJS $o"
done
for c in teclado principal tp_pentium; do
	# shellcheck disable=SC2086
	gcc $BF -Wall -c "$AQUI/$c.c" -o $O/$c.o
	OBJS="$OBJS $O/$c.o"
done
# shellcheck disable=SC2086
gcc $BF -w -c $O/letras_dejavu.c -o $O/letras_dejavu.o
nasm -f elf32 "$OFI/comun/entrada.asm" -o $O/entrada.o
# shellcheck disable=SC2086
ld -m elf_i386 --no-warn-rwx-segments -z noexecstack --gc-sections -T "$OFI/comun/pentium.ld" -o $O/teclado.elf \
  $O/entrada.o $OBJS $O/letras_dejavu.o
objcopy -O binary $O/teclado.elf "$SAL"
if objdump -d $O/teclado.elf | grep -qE '\scmov'; then echo "hacer.sh: ¡hay CMOV!" >&2; exit 1; fi
T=$(stat -c %s "$SAL")
MAX=$(( $(sed -n 's/^ *constante MAX_PROGRAMA = \(0x[0-9A-Fa-f]*\).*/\1/p' $RAIZ/castel/nucleo32/usuario.cas) ))
[ "$T" -le "$MAX" ] || { echo "hacer.sh: TECLADO.BIN mide $T y el núcleo no carga más de $MAX" >&2; exit 1; }
echo "hacer.sh: $SAL ($T octetos)"
