#!/bin/bash
# (auditoría 02/12/2026, HSPEMM D1) el DMA del disquete desde y hacia el
# marco EMS con páginas lógicas NO seguidas (tests/progs/emsdma.asm): con un
# búfer de 8 K que cruza de una página física del marco a la otra, escribir
# en B: tiene que dejar en el disco lo que había en el marco, y leer tiene que
# traerlo entero. Antes, el 8237 seguía por la memoria física de al lado.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
nasm -f bin -o $T/EMSDMA.COM tests/progs/emsdma.asm || exit 1
cp "$IMG" $T/f.img
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
mcopy -o -i $T/f.img $T/EMSDMA.COM ::EMSDMA.COM
mformat -C -i $T/b.img -f 1440 ::
{ sleep 8; printf 'EMSDMA\r'; sleep 8; printf 'ECHO fin-emsdma\r'; sleep 2; } |
  timeout 45 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
    -drive file=$T/f.img,format=raw,if=floppy,index=0 -drive file=$T/b.img,format=raw,if=floppy,index=1 \
    -boot a -no-reboot > $T/raw 2>&1
tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 -c > $T/log.txt
echo "== HSPEMM: el DMA del disquete con el marco EMS de páginas no seguidas =="
for l in "EMSDMA: escribir AH=00" "EMSDMA: leer     AH=00" "EMSDMA: igual" "fin-emsdma"; do
  if grep -qF -- "$l" $T/log.txt; then echo "  OK   $l"; else echo "  FAIL falta «$l»"; fail=1; fi
done
if python3 - $T/b.img <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()[108 * 512:(108 + 16) * 512]
e = bytes((((i & 255) * 7 + 13) & 255) ^ (i >> 8) for i in range(8192))
sys.exit(0 if d == e else 1)
PY
then echo "  OK   desde fuera: los 16 sectores de B: son el patrón (lo que había en el marco)"; else echo "  FAIL desde fuera: los 16 sectores de B: no son lo que había en el marco"; fail=1; fi
[ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ] && grep -a -E 'EMSDMA|HSPEMM' $T/log.txt | head -8
exit $fail
