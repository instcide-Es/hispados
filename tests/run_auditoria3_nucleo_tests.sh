#!/bin/bash
# Hallazgos de la auditoría del 02/12/2026 en el núcleo de Hispa-DOS:
#  K1) un archivo cuya entrada tiene el primer clúster fuera de rango (1):
#      escribir en él no puede escribir fuera del área de datos (antes, el
#      último sector del directorio raíz);
#  K3) un nombre que empieza por σ (E5h en la 437, la marca de «borrado»):
#      se guarda como 05h y el archivo existe (antes, nacía borrado);
#  K4) 6Ch «sustituir» sobre un archivo de solo lectura: error 5 y el
#      archivo sigue como estaba (antes, a 0 octetos).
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
nasm -f bin -o $T/X6CRO.COM tests/progs/x6cro.asm || exit 1
# B: un disquete de 1,44 con MALO.TXT (primer clúster 1) y RO.TXT (solo lectura)
mformat -C -i $T/b.img -f 1440 ::
printf 'malo' > $T/MALO.TXT; printf 'lo que hay' > $T/RO.TXT
mcopy -i $T/b.img $T/MALO.TXT $T/RO.TXT ::
mattrib -i $T/b.img +r ::RO.TXT
python3 - $T/b.img <<'PY'
import sys
f = open(sys.argv[1], 'r+b'); d = bytearray(f.read())
raiz = 19 * 512
for i in range(raiz, raiz + 14 * 512, 32):
    if d[i:i + 11] == b'MALO    TXT':
        d[i + 26:i + 28] = (1).to_bytes(2, 'little')
        break
else:
    sys.exit('no está MALO.TXT')
f.seek(0); f.write(d)
PY
dd if=$T/b.img of=$T/s32.antes bs=512 skip=32 count=1 2> /dev/null
cp "$IMG" $T/f.img
mcopy -o -i $T/f.img $T/X6CRO.COM ::
S=$(printf '\xe5')
{ sleep 6
  for c in 'B:' 'ECHO otra-cosa>>MALO.TXT' "ECHO hola-sigma>${S}DATOS.TXT" "TYPE ${S}DATOS.TXT" 'A:\X6CRO' 'ECHO fin-audit3'; do printf '%s\r' "$c"; sleep 2; done
  sleep 1
} | timeout 50 $Q -drive file=$T/f.img,format=raw,if=floppy,index=0 -drive file=$T/b.img,format=raw,if=floppy,index=1 \
      -boot a -no-reboot > $T/l1 2>&1
conv $T/l1
echo "== Hispa-DOS, auditoría del 02/12: K1 (clúster fuera de rango), K3 (σ), K4 (6Ch y solo lectura) =="
dd if=$T/b.img of=$T/s32.despues bs=512 skip=32 count=1 2> /dev/null
if cmp -s $T/s32.antes $T/s32.despues; then echo "  OK   K1: el último sector de la raíz sigue igual"; else echo "  FAIL K1: se ha escrito en el último sector de la raíz"; fail=1; fi
if grep -qx 'hola-sigma' $T/l1.txt; then echo "  OK   K3: el archivo que empieza por σ existe y se lee"; else echo "  FAIL K3: σDATOS.TXT no se lee"; fail=1; fi
if python3 -c "
import sys
d = open(sys.argv[1], 'rb').read()
sys.exit(0 if any(d[i:i+11] == b'\x05DATOS  TXT' for i in range(19*512, 33*512, 32)) else 1)" $T/b.img; then echo "  OK   K3: en el disco, con 05h"; else echo "  FAIL K3: en el disco no hay una entrada con 05h"; fail=1; fi
check $T/l1 "X6C: CF=1 AX=0005"
v=$(mtype -i $T/b.img ::RO.TXT 2>/dev/null)
if [ "$v" = "lo que hay" ]; then echo "  OK   K4: RO.TXT sigue como estaba"; else echo "  FAIL K4: RO.TXT = «$v»"; fail=1; fi
check $T/l1 "fin-audit3"
show $T/l1
exit $fail
