#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# q.sh NOMBRE SEGUNDOS ARGS...: QEMU (i386, -display none) con la serie en NOMBRE.sal y
# el monitor en NOMBRE.mon; se para a los SEGUNDOS (timeout). Sin pkill: su propio grupo.
set -u
cd ~/cd-usb
N=$1; T=$2; shift 2
rm -f $N.sal $N.mon
exec timeout $T nice qemu-system-i386 -display none -serial file:$N.sal -monitor unix:$N.mon,server,nowait "$@" > $N.qemu 2>&1
