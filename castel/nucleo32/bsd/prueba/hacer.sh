#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/bsd/prueba/hacer.sh CARPETA
# (CAPA-BSD) Hace, en CARPETA, la prueba del anfitrión de la capa BSD con el
# controlador «autri» de OpenBSD (prueba_autri.c): la capa (nucleo.c y
# audio.c, con -DBSD_ANFITRION: los registros del aparato son de mentira),
# autri.c y ac97.c tal cual y la ficha del módulo (autri_ficha.c), con ASan y
# UBSan. Se corre tres veces: «prueba_autri» (la posición leída del aparato),
# «prueba_autri cuenta» y «prueba_autri reloj». Los nombres del núcleo de BSD
# que usan (malloc, printf, delay...), que aquí chocarían con los de la libc
# del anfitrión, van a los de la capa (bsd_*): la lista sale de exporta.c.
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
SAL=$(readlink -f "${1:?uso: hacer.sh CARPETA}")
mkdir -p "$SAL"
cd "$RAIZ"
B=castel/nucleo32/bsd
T=terceros/bsd/openbsd/b7eb02e1/sys
D=$(sed -n 's/^\t{"\([^"]*\)", (void \*)bsd_.*/-D\1=bsd_\1/p' $B/exporta.c | tr '\n' ' ')
CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-builtin -fno-common -fno-strict-aliasing
    -I$B -I$B/include -I$T -D_KERNEL -D__HISPA__ -DBSD_ANFITRION"
# (el controlador y su AC'97, sin las cabeceras del anfitrión: solo las de la
# capa; con ASan pero sin UBSan: autri.c desplaza un dato de 16 bits a la
# izquierda 16 sitios como «int» (data << 16), que con gcc da lo que espera
# pero UBSan lo para; el código de fuera no se toca)
# shellcheck disable=SC2086
for f in $T/dev/pci/autri.c $T/dev/ic/ac97.c $B/modulos/autri_ficha.c; do
  gcc $CF -fno-sanitize=undefined -w -ffreestanding -nostdinc -isystem "$(gcc -print-file-name=include)" $D -c $f -o "$SAL/$(basename ${f%.c}).o"
done
# shellcheck disable=SC2086
for f in nucleo audio; do
  gcc $CF -Wall -Wno-unused -ffreestanding -nostdinc -isystem "$(gcc -print-file-name=include)" -c $B/$f.c -o "$SAL/capa_$f.o"
done
# shellcheck disable=SC2086
gcc $CF -Wall -c $B/prueba/prueba_autri.c -o "$SAL/prueba_autri.o"
gcc -fsanitize=address,undefined "$SAL"/prueba_autri.o "$SAL"/capa_nucleo.o "$SAL"/capa_audio.o "$SAL"/autri.o "$SAL"/ac97.o "$SAL"/autri_ficha.o -o "$SAL/prueba_autri"
