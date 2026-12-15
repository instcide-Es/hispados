#!/bin/bash
# HSPPMAN.SYS (PROTMAN$): el IOCTL de entrada (INT 21h 4402h) con una cuenta
# menor que el bloque de 14 octetos da error y no escribe detrás del búfer del
# programa; con 14 contesta como siempre (GetProtocolManagerInfo, NDIS 2.01).
# HSPPMAN IOCTL count check (PMANTEST.COM).
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
[ -f build/HSPPMAN.SYS ] || { echo "falta build/HSPPMAN.SYS (make build/HSPPMAN.SYS)"; exit 1; }
nasm -f bin -o $T/PMANTEST.COM tests/progs/pmantest.asm || exit 1
cp "$IMG" $T/f.img
printf 'DEVICE=A:\\HSPPMAN.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
mcopy -o -i $T/f.img build/HSPPMAN.SYS ::HSPPMAN.SYS
mcopy -o -i $T/f.img $T/PMANTEST.COM ::PMANTEST.COM
{ sleep 6; printf 'PMANTEST\r'; sleep 3; printf 'ECHO tras-pmantest\r'; sleep 2; } |
  timeout 20 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
    -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot > $T/raw 2>&1
tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 -c > $T/log.txt
check() { if grep -qF -- "$1" $T/log.txt; then echo "  OK   $1"; else echo "  FAIL $1"; fail=1; fi; }
echo "== HSPPMAN: IOCTL de entrada con la cuenta mirada =="
check "HSPPMAN 0.1 - gestor de protocolos NDIS 2 de Hispa-DOS"
check "PMANTEST cuenta corta: OK"
check "PMANTEST cuenta de 14: OK"
check "PMANTEST: sigue vivo"
check "tras-pmantest"
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then cat $T/log.txt; fi
exit $fail
