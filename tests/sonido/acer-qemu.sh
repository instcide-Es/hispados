#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# acer-qemu.sh IMAGEN SALIDA [SEGUNDOS]: una COPIA de la memoria, en QEMU imitando al Acer One 10
# lo que se puede: UEFI de 32 bits (OVMF32), sin teclado ni ratón PS/2 (i8042=off), sin teclado USB,
# la pantalla de pie (800 x 1280), la memoria por xHCI, lo del Acer de ACPI (las SSDT de prueba
# sacadas de su DSDT: las I2C, la pantalla, el LPE y el códec), la primera entrada (UEFI) con
# «tabletasim» (el primer arranque: aprende ACPI y sigue sin él) y el COM1 SIN NADIE QUE LEA
# (-serial pty: a los 4 K deja de aceptar letras, como el COM1 a medias del Acer).
set -u
export MTOOLS_SKIP_CHECK=1
I=$(readlink -f "$1"); S=$2; SEG=${3:-200}
R=$(readlink -f "$(dirname "$(readlink -f "$0")")/../..")
mkdir -p $S; T=$S
cp "$I" $T/u.img
cp /usr/share/OVMF/OVMF32_VARS_4M.fd $T/vars.fd
mcopy -n -i "$T/u.img@@1M" ::boot/grub/grub.cfg $T/g.cfg
# la primera entrada (la del escritorio por UEFI), con «tabletasim»; y sin esperar en el menú
python3 -I - $T/g.cfg $T/g2.cfg <<'PY'
import sys
s=open(sys.argv[1],encoding='latin-1').read()
a="multiboot2 /ESCRIT8.BIN escritorio escritura=usb unidad=X registro"
assert a in s
s=s.replace(a,a+" tabletasim",1).replace("set timeout=8","set timeout=1",1)
open(sys.argv[2],'w',encoding='latin-1').write(s)
PY
mcopy -o -i "$T/u.img@@1M" $T/g2.cfg ::boot/grub/grub.cfg
SERIE="-serial pty"
if [ "${COM1:-}" = mudo ]; then
  # un COM1 que deja de aceptar letras: una tubería de 4 K que alguien tiene abierta y no lee
  rm -f $T/com.in $T/com.out; mkfifo $T/com.in $T/com.out
  setsid python3 -I -c "
import os, fcntl, time, sys
o = os.open(sys.argv[1] + '.out', os.O_RDONLY | os.O_NONBLOCK)
i = os.open(sys.argv[1] + '.in', os.O_RDWR)
fcntl.fcntl(o, 1031, 4096)
# lee (como un COM1 que va) hasta que el nucleo dice que ACPI.BIN empieza a aprender; desde ahi, mudo
t0 = time.time(); visto = b''
while time.time() - t0 < int(sys.argv[2]):
    try:
        d = os.read(o, 4096)
    except BlockingIOError:
        d = b''
    if d:
        visto = (visto + d)[-200:]
        if b'acpiaprende' in visto:
            open(sys.argv[1] + '.mudo', 'w').write('mudo a los %d s\n' % (time.time() - t0))
            break
    else:
        time.sleep(0.01)
time.sleep(max(1, int(sys.argv[2]) - (time.time() - t0)))
" $T/com $((SEG + 60)) &
  sleep 1
  SERIE="-serial pipe:$T/com"
fi
setsid nice qemu-system-i386 -machine pc,i8042=off -m 1024 -display none -vga none -device VGA,xres=800,yres=1280 \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF32_CODE_4M.fd -drive if=pflash,format=raw,file=$T/vars.fd \
  $SERIE -monitor unix:$T/mon,server,nowait \
  -acpitable file=$R/tests/acpi/acer-real.aml -acpitable file=$R/tests/acpi/acer-sonido.aml \
  -drive if=none,id=u,file=$T/u.img,format=raw -device qemu-xhci,id=x -device usb-storage,bus=x.0,drive=u,bootindex=0 > $T/q.txt 2>&1 &
P=$!
mon() { python3 -I - $T/mon "$@" <<'PY'
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(.3); s.recv(4096)
for o in sys.argv[2:]:
    s.send((o + '\n').encode()); time.sleep(1.5)
PY
}
n=0
for t in 40 80 120 160 $SEG; do
  sleep $((t - n)); n=$t
  mon "screendump $T/p$t.ppm"
done
mon quit
for i in 1 2 3 4 5 6 7 8; do kill -0 $P 2> /dev/null || break; sleep 1; done
kill -0 $P 2> /dev/null && [ $P -gt 1 ] && kill -- -$P 2> /dev/null
wait $P 2> /dev/null
cat $T/com.mudo 2> /dev/null
mdir -i "$T/u.img@@1M" :: 2> /dev/null | grep -i "ARRANQUE\|SDHCI\|I2C\|UART\|LPE \|ACPIDISP\|SONIDO  *LOG\|ACPI  *TXT"
for f in ARRANQUE.TXT LPE.TXT ACPIDISP.TXT SONIDO.LOG ACPI.TXT; do mcopy -n -i "$T/u.img@@1M" ::$f $T/$f 2> /dev/null && iconv -f CP437 -t UTF-8 -c $T/$f | tr -d '\r' > $T/$f.utf8; done
for p in $T/p*.ppm; do python3 -I -c "
import sys
d=open(sys.argv[1],'rb').read(); print(sys.argv[1], d[:20].split(b'\n')[:2])" $p; done
