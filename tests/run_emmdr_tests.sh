#!/bin/bash
# HSPEMM: MOV DRn y MOV CR0 desde el modo V86 (EMMDR.COM). Lo que el
# programa carga en DR7 o CR0 no puede parar al monitor:
#   G  DR7 con GD: se quita (si no, el MOV DRn del monitor da #DB en el
#      anillo 0);
#   B  un punto de parada por hardware que salta cuando el monitor escribe
#      en el búfer del programa: el #DB del anillo 0 se pasa por alto;
#   N  CR0 con NW y sin CD (no válido): sin NW.
# Antes, cada uno paraba el equipo con «error interno del monitor».
# HSPEMM debug registers and CR0 from V86.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
nasm -f bin -o $T/EMMDR.COM tests/progs/emmdr.asm || exit 1
corre() {   # corre CASO
  cp "$IMG" $T/$1.img
  printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS\r\nFILES=30\r\n' > $T/$1.cfg
  mcopy -o -i $T/$1.img $T/$1.cfg ::CONFIG.SYS
  mcopy -o -i $T/$1.img $T/EMMDR.COM ::EMMDR.COM
  { sleep 7; printf 'EMMDR %s\r' $1; sleep 3; printf 'ECHO fin-de-la-prueba\r'; sleep 2; } |
    timeout 25 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
      -drive file=$T/$1.img,format=raw,if=floppy -boot a -no-reboot > $T/$1.raw 2>&1
  tr -d '\r' < $T/$1.raw | iconv -f CP437 -t UTF-8 -c > $T/$1.txt
}
corre G & corre B & corre N & wait
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
echo "== HSPEMM: DR7, puntos de parada y CR0 desde el modo V86 =="
for c in G B N; do
  if grep -qF "EMMDR $c: sigue" $T/$c.txt && grep -qF "fin-de-la-prueba" $T/$c.txt && ! grep -qiF "error interno" $T/$c.txt; then
    ok "EMMDR $c: el monitor sigue"
  else ko "EMMDR $c: el monitor sigue"; fi
done
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for c in G B N; do echo "---- $c"; sed -n '/Ejecutando/,$p' $T/$c.txt | head -20; done; fi
exit $fail
