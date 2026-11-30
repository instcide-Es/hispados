#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nes_pruebas.sh SALIDA - (CONSOLAS) el núcleo de Hispa-Nes en C (nes.c), en
# el anfitrión, con ASan y UBSan: escribe «OK ...», «MAL ...» o «SALTA ...»
# y, si todo va, «== todo bien ==» al final.
#  1. CPUTEST.NES (tests/hispanes/cputest.s): sus 24 pruebas y su pantalla
#     (tests/hispanes/esperado/cputest.pgm.gz);
#  2. las seis MAPTEST (tests/hispanes/mkmaptest.py): cartuchos 1, 2, 3, 4,
#     7 y 66;
#  3. Cometas (HISPA1.NES) con las teclas de la prueba de Hispa-386: las
#     imágenes de tests/hispanes/esperado/h1_*.pgm.gz, punto por punto, sus
#     sumas (para las capturas de QEMU) y la mejor puntuación en la pila;
#  4. el sonido de Cometas: suena y no satura;
#  5. nestest, si tests/thirdparty/fetch_nes.sh ya lo ha bajado; y la traza
#     de cada instrucción, igual que la del núcleo de 386 (nesnativo_t);
#  6. la velocidad (cuadros por segundo, compilado con -O2, sin ASan).
# Sin «make -j»: un solo gcc cada vez.
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
S=$(mkdir -p "${1:?uso: nes_pruebas.sh SALIDA}" && readlink -f "$1")
C=$AQUI/..
ESP=$RAIZ/tests/hispanes/esperado
HN="python3 -I $RAIZ/tests/tools/hispanes_check.py"
mal=0
ok() { echo "OK $1"; }
ko() { echo "MAL $1"; mal=1; }
cd "$S" || exit 1
gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror \
  -o nes_nativo $AQUI/nes_nativo.c $C/nes.c || { ko "nes.c no compila en el anfitrión"; exit 1; }
gcc -std=gnu11 -O1 -g -DNES_TRAZA -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror \
  -o nes_nativo_t $AQUI/nes_nativo.c $C/nes.c || ko "nes.c no compila con la traza"
gcc -std=gnu11 -O2 -Wall -Wextra -o nes_rapido $AQUI/nes_nativo.c $C/nes.c || ko "nes.c no compila con -O2"
if gcc -m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-pic -fno-builtin -I$RAIZ/castel/nucleo32/comprim/inc \
     -Wall -Wextra -Werror -c $C/nes.c -o nes_pentium.o 2> pentium.txt; then
  if objdump -d nes_pentium.o | grep -qE '\scmov|\sfcomi|\sfucomi'; then ko "nes.c para Hispa-Pentium lleva instrucciones de después del Pentium"
  else ok "nes.c compila para Hispa-Pentium (-m32 -march=i586 -ffreestanding), sin avisos y sin CMOV ni FCOMI"; fi
else ko "nes.c no compila para Hispa-Pentium: $(head -n 3 pentium.txt)"; fi
python3 -I $RAIZ/tools/asm6502.py $RAIZ/tests/hispanes/cputest.s CPUTEST.NES > /dev/null || ko "CPUTEST.NES no se ensambla"
python3 -I $RAIZ/tools/asm6502.py $RAIZ/nes/hispa1/hispa1.s HISPA1.NES > /dev/null || ko "HISPA1.NES no se ensambla"

# rom6000 ARCHIVO.mem: el resultado que deja una ROM de prueba en 6000h
rom6000() { python3 -I -c "
import sys
m = open(sys.argv[1], 'rb').read()[0x800:]
bien = m[1:4] == b'\xde\xb0\x61'
t = m[4:m.index(0, 4)].decode('latin-1').strip().split('\n')[-1] if bien else '(sin resultado)'
print('%d %s' % (m[0] if bien else 255, t))" "$1"; }
iguales() { $HN iguales "$1" "$2" "$3" > igual.txt; if grep -q "^  OK" igual.txt; then ok "$3"; else ko "$(sed 's/^  FAIL //' igual.txt)"; fi; }

# ---- 1. CPUTEST ----
./nes_nativo CPUTEST.NES 60 cputest.pgm - cputest.mem 2> cputest.err || ko "nes_nativo no puede con CPUTEST.NES: $(cat cputest.err)"
r=$(rom6000 cputest.mem)
if [ "$r" = "0 CPUTEST BIEN" ]; then ok "CPUTEST.NES: las 24 pruebas propias de procesador, imagen, sonido y mando ($r)"; else ko "CPUTEST.NES: $r"; fi
iguales cputest.pgm $ESP/cputest.pgm.gz "CPUTEST.NES: la pantalla es la guardada (tests/hispanes/esperado/cputest.pgm.gz)"

# ---- 2. MAPTEST ----
python3 -I $RAIZ/tests/hispanes/mkmaptest.py . > /dev/null || ko "mkmaptest.py no hace las MAPTEST"
for m in 1 2 3 4 7 66; do
  ./nes_nativo MAPTEST$m.NES 60 x.pgm - x.mem 2> x.err || { ko "MAPTEST$m.NES: $(cat x.err)"; continue; }
  r=$(rom6000 x.mem)
  if [ "$r" = "0 MAPTEST BIEN" ]; then ok "cartucho del tipo $m: cada banco pedido es el que se ve (MAPTEST$m.NES: $r)"; else ko "MAPTEST$m.NES: $r"; fi
done

# ---- 3. Cometas ----
T_JUEGO="ret"
T_TIROS="$T_JUEGO right right right x x spc x x spc x x x spc x x"
T_FIN="$T_TIROS $(printf 'spc %.0s' $(seq 43))"
hace() {
  local nombre=$1 n; shift
  n=$($HN guion g_$nombre.bin "$@")
  NES_RGB=$nombre.ppm ./nes_nativo HISPA1.NES $n $nombre.pgm g_$nombre.bin $nombre.mem 2> $nombre.err || { ko "nes_nativo no puede con Cometas ($nombre): $(cat $nombre.err)"; return; }
  iguales $nombre.pgm $ESP/$nombre.pgm.gz "Cometas, $nombre ($n cuadros): la imagen es la guardada de Hispa-386, punto por punto"
  echo "SUMA $nombre cuadros=$n $(grep -o 'suma_puntos=[0-9A-F]* suma_rgb=[0-9A-F]*' $nombre.err)"
}
hace h1_titulo
hace h1_juego $T_JUEGO
hace h1_tiros $T_TIROS
NES_WAV=h1_fin.wav hace h1_fin $T_FIN
if [ "$(xxd -s 0x800 -l 8 -p h1_fin.mem)" = "484e310000000200" ]; then
  ok "Cometas: al acabar la partida, la mejor puntuación (20) queda en la RAM de la pila (como en Hispa-386)"
else ko "Cometas: la RAM de la pila al acabar: $(xxd -s 0x800 -l 8 -p h1_fin.mem)"; fi

# ---- 4. el sonido ----
if [ -s h1_fin.wav ] && python3 -I - h1_fin.wav <<'PY'
import sys, struct, wave
w = wave.open(sys.argv[1]); r = w.getframerate()
d = w.readframes(w.getnframes()); s = struct.unpack('<%dh' % (len(d) // 2), d)
pico = max(abs(x) for x in s)
tope = sum(1 for x in s if abs(x) >= 32767)
dec = [max(abs(x) for x in s[i:i + r // 10]) for i in range(0, len(s) - r // 10, r // 10)]
suenan = sum(1 for x in dec if x > 1500)
print('  (%d muestras a %d Hz; la mayor %d; %d en el tope; %d de %d décimas suenan)' % (len(s), r, pico, tope, suenan, len(dec)))
sys.exit(0 if pico > 3000 and tope == 0 and suenan >= 10 else 1)
PY
then ok "Cometas: el sonido (44.100 Hz, 16 bits) suena y no satura"
else ko "Cometas: el sonido está callado o satura"; fi

# ---- 5. nestest ----
DL=$RAIZ/tests/thirdparty/dl/nes
[ -s $DL/nestest.nes ] || DL=$(dirname "$(readlink -f "$RAIZ/../../../tests/thirdparty/dl/nes/nestest.nes" 2> /dev/null || echo /nada)")
if [ -s $DL/nestest.nes ] && [ -s $DL/nestest.log ]; then
  if python3 -I $RAIZ/tests/hispanes/nestest.py ./nes_nativo_t $DL/nestest.nes $DL/nestest.log > nestest.txt 2>&1; then
    ok "nestest: $(tail -n 1 nestest.txt | sed 's/^ *//')"
  else ko "nestest: $(tail -n 2 nestest.txt | tr '\n' ' ')"; fi
else echo "SALTA nestest: no está bajado (tests/thirdparty/fetch_nes.sh; sin red, se salta)"; fi

# ---- 5 bis. instrucción a instrucción, igual que Hispa-386 ----
# (nesnativo_t, el núcleo de 386 con su traza: cada instrucción con sus
# registros, banderas y tiempo en puntos de imagen tiene que ser la misma)
if command -v nasm > /dev/null && nasm -f bin -DTRAZA -i $RAIZ/programas/hispanes/ -o nesnativo_t $RAIZ/tests/hispanes/nesnativo.asm 2> /dev/null; then
  chmod +x nesnativo_t
  for r in CPUTEST.NES:60:- MAPTEST1.NES:60:- MAPTEST4.NES:60:- HISPA1.NES:1596:g_h1_fin.bin; do
    IFS=: read -r rom n g <<< "$r"
    ./nesnativo_t $rom $n a.pgm $g a.mem | sha1sum > ta.txt
    ./nes_nativo_t $rom $n b.pgm $g b.mem 2> /dev/null | sha1sum > tb.txt
    if cmp -s ta.txt tb.txt && cmp -s a.mem b.mem; then ok "$rom ($n cuadros): cada instrucción (registros, banderas y tiempo) y la memoria, como en Hispa-386"
    else ko "$rom: la traza o la memoria no es la de Hispa-386 (nesnativo_t)"; fi
  done
else echo "SALTA la traza de Hispa-386: sin nasm"; fi

# ---- 6. la velocidad ----
$HN guion g_vel.bin $T_FIN > /dev/null
./nes_rapido HISPA1.NES 3000 v.pgm g_vel.bin 2> v.err
echo "VELOCIDAD $(grep -o '([0-9]* cuadros por segundo)' v.err | tr -d '()') (Cometas, 3.000 cuadros, -O2, en el anfitrión)"
[ $mal = 0 ] && echo "== todo bien =="
exit $mal
