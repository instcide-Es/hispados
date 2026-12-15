#!/bin/bash
# HSPEMM: el DMA del 8237 con el búfer en el marco EMS (DMATEST.COM). El
# monitor traduce la dirección del principio del búfer; si el búfer entero
# no está seguido en física, o cruza 64 KB en física, o pasa de 16 MB, el
# canal se tapa (la BIOS da error de plazo) en vez de pisar memoria de otro.
#   C  en una página EMS: los datos, bien (la traducción de siempre)
#   A  de una página EMS a otra que en física no es la de al lado: tapado,
#      y la página de al lado en física sigue intacta (antes: «bien» y los
#      datos en la página EMS de otro)
#   B  seguido en física pero cruzando 64 KB en física (no en virtual):
#      tapado. (El 8237 de QEMU no da la vuelta a los 64 KB como el de
#      verdad, así que aquí antes salían los datos bien: es el caso dirigido.)
#   E  después la disquetera sigue yendo, y el DOS también.
# HSPEMM DMA buffer check (DMATEST.COM).
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
nasm -f bin -o $T/DMATEST.COM tests/progs/dmatest.asm || exit 1
cp "$IMG" $T/f.img
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
mcopy -o -i $T/f.img $T/DMATEST.COM ::DMATEST.COM
{ sleep 6; printf 'DMATEST\r'; sleep 30; printf 'DIR A:\\HISPADOS\\HSPEMM.SYS\r'; sleep 3; printf 'ECHO tras-dmatest\r'; sleep 2; } |
  timeout 60 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
    -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot > $T/raw 2>&1
tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 -c > $T/log.txt
check() { if grep -qF -- "$1" $T/log.txt; then echo "  OK   $1"; else echo "  FAIL $1"; fail=1; fi; }
checkn() { if grep -qF -- "$1" $T/log.txt; then echo "  FAIL (no debía salir) $1"; fail=1; else echo "  OK   sin \"$1\""; fi; }
echo "== HSPEMM: el búfer de DMA entero, mirado en física =="
check "HSPEMM 0.1: EMS 4.0 y VCPI, "
check "DMATEST R: OK"
check "DMATEST C: OK, en una pagina EMS"
check "DMATEST A: OK"
check "DMATEST B: cruza 64 KB en fisica"
check "DMATEST B: OK, tapado"
check "DMATEST E: OK, la disquetera sigue yendo"
check "DMATEST: sigue vivo"
checkn "FALLO"
check "tras-dmatest"
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then cat $T/log.txt; fi
exit $fail
