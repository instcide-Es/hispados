#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# q.sh NOMBRE SEGUNDOS ARGS...: QEMU imitando al Acer TravelMate 632XV (i386,
# 256 MB, el CD en el IDE secundario, RTL8139, SIN pantalla) con la serie en
# NOMBRE.sal y el monitor en NOMBRE.mon; se para solo a los SEGUNDOS
# (timeout). Va en su propio grupo (setsid, lo pone quien lo llama): para
# pararlo antes, «quit» por el monitor o kill -- -PGID; nunca pkill.
# El CD es $CD (cdusb2.iso). SeaBIOS arranca del CD (-boot d) y no de la
# memoria USB: la memoria no tiene «bootindex» y el menú de SeaBIOS no sale.
set -u
cd "$(dirname "$(readlink -f "$0")")/trabajo"
N=$1; T=$2; shift 2
rm -f $N.sal $N.mon
exec timeout $T nice qemu-system-i386 -display none -M pc -cpu pentium3 -m 256 \
  -drive file=${CD:-cdusb2.iso},media=cdrom,if=ide,index=2,readonly=on -boot d \
  -netdev user,id=n0 -device rtl8139,netdev=n0 \
  -serial file:$N.sal -monitor unix:$N.mon,server,nowait "$@" > $N.qemu 2>&1
