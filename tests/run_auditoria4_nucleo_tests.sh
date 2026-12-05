#!/bin/bash
# Hallazgos MEDIOS de la auditoría del 02/12/2026 en el núcleo de Hispa-DOS
# (los ALTOS, en run_auditoria3_nucleo_tests.sh):
#  K7) crear (3Ch) sin handles libres: el error 4 y el archivo que ya estaba,
#      COMO ESTABA (antes se vaciaba y luego faltaba el handle; el N5 de
#      Hispa-8086); 5Ah sin handles: el error 4 y ningún archivo nuevo
#      (antes quedaba uno creado y sin abrir).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
Q="qemu-system-i386 -display none -serial stdio -monitor none -parallel none"
conv() { tr -d '\r' < "$1" | iconv -f CP437 -t UTF-8 -c > "$1.txt"; }
check() { if grep -qF -- "$2" "$1.txt"; then echo "  OK   $2"; else echo "  FAIL $2"; fail=1; fi; }
show() { if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for f in "$@"; do echo "--- $f ---"; cat "$f.txt"; done; fi; }
nasm -f bin -o $T/FICHAS.COM tests/progs/fichas.asm || exit 1
# B: X.TXT (para abrirlo muchas veces) e Y.TXT (con algo dentro)
mformat -C -i $T/b.img -f 1440 ::
printf 'x' > $T/X.TXT; printf 'lo que hay' > $T/Y.TXT
mcopy -i $T/b.img $T/X.TXT $T/Y.TXT ::
cp "$IMG" $T/f.img
mcopy -o -i $T/f.img $T/FICHAS.COM ::
{ sleep 6
  for c in 'B:' 'A:\FICHAS' 'ECHO fin-audit4'; do printf '%s\r' "$c"; sleep 2; done
  sleep 1
} | timeout 40 $Q -drive file=$T/f.img,format=raw,if=floppy,index=0 -drive file=$T/b.img,format=raw,if=floppy,index=1 \
      -boot a -no-reboot > $T/l1 2>&1
conv $T/l1
echo "== Hispa-DOS, auditoría del 02/12 (MEDIOS): K7 (crear sin handles) =="
check $T/l1 "FICHAS: 3Ch=1,0004 5Ah=1,0004"
v=$(mtype -i $T/b.img ::Y.TXT 2>/dev/null)
if [ "$v" = "lo que hay" ]; then echo "  OK   K7: Y.TXT sigue como estaba"; else echo "  FAIL K7: Y.TXT = «$v»"; fail=1; fi
n=$(mdir -b -i $T/b.img :: 2>/dev/null | wc -l)
if [ "$n" = 2 ]; then echo "  OK   K7: 5Ah no ha dejado ningún archivo"; else echo "  FAIL K7: en B: hay $n archivos: $(mdir -b -i $T/b.img :: 2>/dev/null | tr '\n' ' ')"; fail=1; fi
check $T/l1 "fin-audit4"
show $T/l1
exit $fail
