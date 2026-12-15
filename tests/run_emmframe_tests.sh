#!/bin/bash
# HSPEMM FRAME=: el marco que pide el usuario tiene que ser memoria superior
# libre (A000-EFFF). Con FRAME=F000 (la BIOS) o FRAME=C000 (la ROM de
# vídeo), antes esas páginas pasaban a RAM puesta a cero y el equipo se
# colgaba al arrancar; ahora se dice y el marco se elige solo (EMSTEST va).
# HSPEMM FRAME= over ROM.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
B=build
[ -f $B/EMSTEST.COM ] || { echo "falta $B/EMSTEST.COM (make emmprogs)"; exit 1; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
corre() {   # corre NOMBRE SEGMENTO
  cp "$IMG" $T/$1.img
  printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS FRAME=%s\r\nFILES=30\r\n' $2 > $T/$1.cfg
  mcopy -o -i $T/$1.img $T/$1.cfg ::CONFIG.SYS
  mcopy -o -i $T/$1.img $B/EMSTEST.COM ::EMSTEST.COM
  { sleep 7; printf 'EMSTEST\r'; sleep 3; printf 'ECHO fin-de-la-prueba\r'; sleep 2; } |
    timeout 30 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
      -drive file=$T/$1.img,format=raw,if=floppy -boot a -no-reboot > $T/$1.raw 2>&1
  tr -d '\r' < $T/$1.raw | iconv -f CP437 -t UTF-8 -c > $T/$1.txt
}
corre f000 F000 & corre c000 C000 & corre d000 D000 & wait
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
echo "== HSPEMM: FRAME= solo sobre memoria superior libre =="
for n in f000 c000; do
  if grep -qF "HSPEMM: FRAME= no son 64 KB de memoria superior libre" $T/$n.txt && grep -qF "EMS test OK" $T/$n.txt && grep -qF "fin-de-la-prueba" $T/$n.txt; then
    ok "FRAME=${n^^}: se dice, el marco se elige solo y EMS va"
  else ko "FRAME=${n^^}: se dice, el marco se elige solo y EMS va"; fi
done
if grep -qF "marco de página en D000" $T/d000.txt && ! grep -qF "FRAME= no son" $T/d000.txt && grep -qF "EMS test OK" $T/d000.txt; then ok "FRAME=D000 (libre): se respeta"; else ko "FRAME=D000 (libre): se respeta"; fi
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for n in f000 c000 d000; do echo "---- $n"; grep -a "HSPEMM\|EMS\|fin-de" $T/$n.txt; done; fi
exit $fail
