#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/prueba_teclanum_memoria.sh IMAGEN SRC [ENTRADA]: arranca una COPIA de la memoria en QEMU
# (BIOS) por su entrada por omisión (o la ENTRADA: 0, 1...), con el teclado
# de mentira de la Acer (usbmando.py, perfil acer) en el mismo xHCI; teclea
# uiojklm789, Bloq Num, lo mismo y Bloq Num; y enseña lo que queda en ARRANQUE.TXT
set -u
export MTOOLS_SKIP_CHECK=1
I=$(readlink -f "$1"); SRC=$(readlink -f "$2"); E=${3:-}
T=$(mktemp -d "${TMPDIR:-/tmp}/memp.XXXX")
cp "$I" $T/u.img
if [ -n "$E" ]; then
  mcopy -n -i "$T/u.img@@1M" ::boot/grub/grub.cfg $T/g.cfg
  { printf 'set default=%s\nset timeout=1\n' "$E"; grep -v '^set timeout=\|^set default=' $T/g.cfg; } > $T/g2.cfg
  mcopy -o -i "$T/u.img@@1M" $T/g2.cfg ::boot/grub/grub.cfg
fi
USBMANDO_LOG=$T/m.log ${SORDO:+USBMANDO_SORDO=1} python3 -I $SRC/tests/tools/usbmando.py $T/redir acer wait ${ESPERA:-75} teclas "uiojklm789" wait 1 uso 53 wait 1 teclas "uiojklm789" wait 1 uso 53 wait 1 teclas "uio" wait 20 > $T/m.err 2>&1 &
MP=$!
# con UEFI=1, por UEFI de 32 bits (OVMF32), como el Acer
FW=
if [ -n "${UEFI:-}" ]; then
  cp /usr/share/OVMF/OVMF32_VARS_4M.fd $T/vars.fd
  FW="-drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF32_CODE_4M.fd -drive if=pflash,format=raw,file=$T/vars.fd"
fi
timeout 150 qemu-system-i386 -machine pc,i8042=off -m 512 -display none -serial file:$T/s.txt -monitor none $FW \
  -drive if=none,id=u,file=$T/u.img,format=raw -device qemu-xhci,id=x -device usb-storage,bus=x.0,drive=u,bootindex=0 \
  -chardev socket,id=rd,path=$T/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=x.0 > $T/q.txt 2>&1
for k in $(seq 50); do kill -0 $MP 2> /dev/null || break; sleep .1; done
kill $MP 2> /dev/null; wait $MP 2> /dev/null
mcopy -n -i "$T/u.img@@1M" ::ARRANQUE.TXT $T/a.txt 2> /dev/null
tr -d '\r' < $T/a.txt | iconv -f CP437 -t UTF-8 2> /dev/null > $T/a.u
echo "== ARRANQUE.TXT: $(wc -l < $T/a.u) líneas"
grep -n "línea del cargador\|teclascrudas\|numincrustado\|usb: teclado\|luces" $T/a.u | cut -c1-230
echo "== informes del teclado: $(grep -c 'usb: informe de un teclado' $T/a.u)"
grep "usb: informe de un teclado" $T/a.u | sed 's/.*octetos): //' | cut -c1-11 | tr '\n' '|'; echo
echo "== el teclado de mentira:"; grep "^luces" $T/m.log; cat $T/m.err
grep -c "excepción\|\*\*\*" $T/a.u
rm -rf $T
