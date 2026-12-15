#!/bin/bash
# HSPSND: la IRQ «I» de BLASTER mal tecleada. Solo valen las de una Sound
# Blaster (2, 3, 5, 7, 9 y 10); con I0 o I1 el manejador de la SB se
# quedaba con el reloj o el teclado (sin pasarlos al de antes) en cuanto
# sonaba algo. Ahora se avisa y se usa la de la tarjeta (la SB16 de QEMU,
# IRQ 5, por el mezclador): suena el tono y el equipo sigue.
# HSPSND: bad BLASTER IRQ.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
corre() {   # corre IRQ
  cp "$IMG" $T/$1.img
  { sleep 4
    printf 'SET BLASTER=A220 I%s D1 H5 T6\r' $1; sleep 1
    printf 'A:\\HISPADOS\\HSPSND\r'; sleep 3
    printf 'PLAYWAV /TONE 440 800\r'; sleep 4
    printf 'ECHO sigue-I%s\r' $1; sleep 2
  } | timeout 22 qemu-system-i386 -display none -serial stdio -monitor none -net none \
        -audiodev wav,id=snd0,path=$T/$1.wav -device sb16,audiodev=snd0 \
        -drive file=$T/$1.img,format=raw,if=floppy -boot a -no-reboot > $T/$1.raw 2>&1
  tr -d '\r' < $T/$1.raw | iconv -f CP437 -t UTF-8 -c | grep -v '^audio:' > $T/$1.txt
  python3 tests/tools/audio.py check $T/$1.wav > $T/$1.audio 2>&1
}
corre 0 & corre 1 & wait
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
echo "== HSPSND: la IRQ de BLASTER, solo las de una Sound Blaster =="
for i in 0 1; do
  if grep -qF "HSPSND: la IRQ de BLASTER (I) no es de una Sound Blaster" $T/$i.txt; then ok "I$i: avisa"; else ko "I$i: avisa"; fi
  if grep -qF "Sound Blaster 16 en 220h, IRQ 5" $T/$i.txt; then ok "I$i: usa la IRQ 5 de la tarjeta"; else ko "I$i: usa la IRQ 5 de la tarjeta"; fi
  if grep -qE "tramo [0-9.]+-[0-9.]+ s: 4[2-6][0-9] Hz" $T/$i.audio; then ok "I$i: suena el tono"; else ko "I$i: suena el tono"; fi
  if grep -qF "sigue-I$i" $T/$i.txt; then ok "I$i: el equipo sigue"; else ko "I$i: el equipo sigue"; fi
done
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for i in 0 1; do echo "---- I$i"; sed -n '/BLASTER/,$p' $T/$i.txt | head -20; cat $T/$i.audio; done; fi
exit $fail
