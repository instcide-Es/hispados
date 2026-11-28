#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/reproductor/hacer_w32.sh SALIDA
# Hace REPRODUC.EXE, el Reproductor como programa de Win32 (Hispa-486 y un
# Windows de verdad): el MISMO C portable de esta carpeta que REPRODUC.BIN
# de Hispa-Pentium (hacer.sh), con so_w32.c en vez de so_pentium.c, y las
# mismas bibliotecas de terceros/ y letras. Para un 486 (-march=i486, con el
# coprocesador: un 486DX o un 486SX con su 487). Se enlaza con
# tools/elf2pe.py contra MSVCRT.DLL y WINMM.DLL de Hispa-486 (y USER32,
# GDI32, SHELL32 y KERNEL32), que también están en un Windows de verdad.
# Los objetos, en build/reproductor-w32/ (solo lo que ha cambiado). Necesita
# gcc (con -m32), y build/MSVCRT.DLL y build/WINMM.DLL. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(readlink -f "${1:?uso: hacer_w32.sh SALIDA}")
cd "$RAIZ"
O=build/reproductor-w32
mkdir -p $O
T=terceros
BF="-m32 -std=gnu11 -march=i486 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
    -fno-builtin -fno-tree-loop-distribute-patterns -fno-strict-aliasing -Werror=implicit-function-declaration -Werror=int-conversion -Werror=incompatible-pointer-types
    -nostdinc -isystem $(gcc -m32 -print-file-name=include) -I$AQUI/inc -I$AQUI -I$T/minimp3 -I$T/stb_vorbis -I$T/dr_flac -I$T/stb
    -I$T/libxmp-lite/include/libxmp-lite -DREPRO_W32"
CABECERAS="$AQUI/so.h $AQUI/decod.h $AQUI/util.h $AQUI/lista.h $AQUI/motor.h $AQUI/dsp.h $AQUI/etiquetas.h $AQUI/vista.h"
objeto() {
  local f=$1 o=$2 h hacer=
  shift 2
  [ -f $o ] && [ ! $f -nt $o ] || hacer=1
  for h in $CABECERAS; do [ $h -nt $o ] && hacer=1; done
  if [ -n "$hacer" ]; then
    # shellcheck disable=SC2086
    gcc $BF "$@" -c $f -o $o
  fi
}
OBJ=
X=$T/libxmp-lite/src
for f in virtual format period player read_event misc dataio lfo scan control filter effects mixer mix_all load_helpers load filetype hio smix memio; do
  objeto $X/$f.c $O/x_$f.o -w -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC
  OBJ="$OBJ $O/x_$f.o"
done
for f in common itsex sample xm_load mod_load s3m_load it_load; do
  objeto $X/loaders/$f.c $O/xl_$f.o -w -DLIBXMP_CORE_PLAYER -DLIBXMP_STATIC
  OBJ="$OBJ $O/xl_$f.o"
done
if [ ! -f $O/letras.c ] || [ $AQUI/haz_letras.c -nt $O/letras.c ]; then
  gcc -O2 -I$T/stb -o $O/haz_letras $AQUI/haz_letras.c -lm
  $O/haz_letras $T/dejavu/SANS.TTF $T/dejavu/SANSN.TTF > $O/letras.c
fi
objeto $O/letras.c $O/letras.o -w
OBJ="$OBJ $O/letras.o"
for f in dmp3 dvorbis dflac dmod; do
  objeto $AQUI/$f.c $O/$f.o -w
  OBJ="$OBJ $O/$f.o"
done
for f in util decod etiquetas lista dsp motor dibujo vista imagen principal so_w32; do
  objeto $AQUI/$f.c $O/$f.o -Wall -Wno-unused-function
  OBJ="$OBJ $O/$f.o"
done
# shellcheck disable=SC2086
python3 tools/elf2pe.py --gui --pila 0x40000 -e inicio -o "$SAL" -l build/MSVCRT.DLL -l build/WINMM.DLL \
  -i SHELL32.dll:DragAcceptFiles,DragQueryFileA,DragFinish,ShellExecuteA -t ventanas/win32.inc $OBJ
# lo que importa (para ver que no falta nada: lo que no está en ninguna DLL
# iría a KERNEL32 y fallaría al abrirlo)
echo "hacer_w32.sh: $SAL ($(stat -c %s "$SAL") octetos)"
