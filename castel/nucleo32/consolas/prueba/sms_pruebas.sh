#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# castel/nucleo32/consolas/prueba/sms_pruebas.sh SALIDA
# (CONSOLAS) Las pruebas en el anfitrión del núcleo de Hispa-System en C
# (sms.c, z80.c, psg.c): dice «OK ...», «MAL ...» o «SALTA ...» por cada
# cosa y, si nada ha ido mal, «== todo bien ==» al final. Deja en SALIDA lo
# que hace (sms_nativo, las ROM, las imágenes).
#  0. Los fuentes compilan sin avisos para Hispa-Pentium (-m32 -march=i586
#     -ffreestanding -fno-builtin) y en el anfitrión; sin más llamadas que
#     memcpy, memmove, memset y strcmp. sms_nativo, con ASan y UBSan.
#  1. Z80PRUEBA.SMS (prueba/z80_prueba.s, nuestra): lo comprobado a mano y
#     las 78 sumas, que tienen que ser las de prueba/z80_prueba.sumas (las
#     del Z80 de Hispa-386) y, si hay NASM, las que da ahora el de 386.
#  2. zexdoc y zexall, si están en tests/thirdparty/dl/sms/ (no van en el
#     proyecto; si no están, se saltan).
#  3. VDPTEST, TMSTEST y MAPTEST (las de tests/hispasms/), como en
#     tests/run_hispasms_tests.sh, con las pantallas guardadas.
#  4. Buzo (sms/buzo) con las teclas de la prueba de 386: las imágenes de
#     tests/hispasms/esperado/ punto por punto, la RAM igual que la del de
#     386, la mejor puntuación en la RAM con pila y el título con la partida
#     guardada; y las sumas (CRC32) de cada imagen (para QEMU).
#  5. El sonido de Buzo: ni callado ni saturado.
#  6. PAL: 313 líneas, 49,70 cuadros por segundo; la interrupción de cuadro
#     sigue (Buzo da las mismas imágenes, que van por cuadros).
#  Y lo que tarda: cuadros por segundo con Buzo.
# Solo con gcc, nasm (si lo hay, para el de 386) y python3. Sin «make -j».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
S=$(mkdir -p "${1:?uso: sms_pruebas.sh SALIDA}" && readlink -f "$1")
C=$RAIZ/castel/nucleo32/consolas
H="python3 -I $RAIZ/tests/tools/hispasms_check.py"
ESP=$RAIZ/tests/hispasms/esperado
mal=0
ok() { echo "OK $1"; }
ko() { echo "MAL $1"; mal=1; }
salta() { echo "SALTA $1"; }
cd "$S" || exit 1

# ---- 0. compilar ----
av=0
for f in z80 psg sms; do
  gcc -m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -Wall -Wextra \
      -I$RAIZ/castel/nucleo32/comprim/inc -c $C/$f.c -o p_$f.o 2> p_$f.txt || av=1
  [ -s p_$f.txt ] && av=1
  gcc -std=gnu11 -O2 -Wall -Wextra -c $C/$f.c -o a_$f.o 2>> p_$f.txt || av=1
  [ -s p_$f.txt ] && av=1
done
if [ $av = 0 ]; then ok "z80.c, psg.c y sms.c compilan sin avisos para Hispa-Pentium (-m32 -march=i586 -ffreestanding) y en el anfitrión"
else ko "los fuentes no compilan limpios: $(cat p_*.txt | head -n 4 | tr '\n' ' ')"; fi
fuera=$(objdump -dr p_z80.o p_psg.o p_sms.o 2> /dev/null | grep -oE 'R_386_(PC32|PLT32)\s+\S+' | awk '{print $2}' | grep -v '^[.]' | sort -u | grep -vxE 'memcpy|memmove|memset|strcmp|z80_.*|psg_.*' | tr '\n' ' ')
if [ -z "$fuera" ]; then ok "las consolas no llaman a nada del sistema (solo memcpy, memmove, memset y strcmp)"
else ko "llamadas de fuera: $fuera"; fi
if objdump -d p_z80.o p_psg.o p_sms.o | grep -qE '\scmov|\sfcomi|\sfucomi'; then ko "llevan instrucciones de después del Pentium"
else ok "sin CMOV ni FCOMI (para el Pentium)"; fi
gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$C \
    -o sms_nativo $C/prueba/sms_nativo.c $C/sms.c $C/z80.c $C/psg.c 2> nat.txt || { ko "sms_nativo no compila: $(head -n 3 nat.txt)"; exit 1; }
gcc -std=gnu11 -O2 -I$C -o sms_rapido $C/prueba/sms_nativo.c $C/sms.c $C/z80.c $C/psg.c
REF=
if command -v nasm > /dev/null && nasm -f bin -i $RAIZ/programas/hispasms/ -i $RAIZ/programas/comun/ -o smsnativo386 $RAIZ/tests/hispasms/smsnativo.asm 2> /dev/null; then
  chmod +x smsnativo386
  REF=./smsnativo386	# (el de Hispa-386: la referencia)
fi
# las ROM
A="python3 -I $RAIZ/tools/asmz80.py"
$A $RAIZ/sms/buzo/buzo.s BUZO.SMS > /dev/null && $A $RAIZ/tests/hispasms/vdptest.s VDPTEST.SMS > /dev/null && $A $RAIZ/tests/hispasms/tmstest.s TMSTEST.SMS > /dev/null \
  && $A $C/prueba/z80_prueba.s Z80PRUEBA.SMS > /dev/null || { ko "no se ensamblan las ROM"; exit 1; }
$A $RAIZ/tests/hispasms/maptest.s MAPSEGA.SMS -D BANCO1=0xFFFE -D BANCO2=0xFFFF -D SUMA=0 > /dev/null
$A $RAIZ/tests/hispasms/maptest.s MAPCM.SMS -D BANCO1=0x4000 -D BANCO2=0x8000 -D SUMA=0x1234 > /dev/null
$A $RAIZ/tests/hispasms/maptest.s MAPNO.SMS -D BANCO1=0x4000 -D BANCO2=0x8000 -D SUMA=0 > /dev/null

# ---- 1. nuestra prueba del Z80 ----
./sms_nativo Z80PRUEBA.SMS 8000 z.pgm - z.mem 2> z.err || ko "sms_nativo no ha podido con Z80PRUEBA.SMS: $(head -n 3 z.err)"
r=$($H resultado z.mem 2> z.fallan)
if [ "$r" = "0 Z80PRUEBA BIEN" ]; then ok "Z80PRUEBA: lo de a mano (ADD, SUB, XOR, DAA, CP, ADC y SBC de 16 bits, LDIR, CPIR, giros de CB, IX e IY, DDCB, IXH, EX y EXX, la pila, IM 1 con HALT): $r"
else ko "Z80PRUEBA: $r $(cat z.fallan)"; fi
python3 -I - z.mem $C/prueba/z80_prueba.sumas > z.sumas <<'PY'
import struct, sys
m = open(sys.argv[1], 'rb').read()[0x2100:0x2100 + 78 * 2]
hay = ['%04X' % w for w in struct.unpack('<78H', m)]
quiero = [l.strip() for l in open(sys.argv[2]) if l.strip() and not l.startswith(';')]
mal = [i for i in range(78) if i >= len(quiero) or hay[i] != quiero[i]]
print(len(mal), ' '.join('%d:%s/%s' % (i, hay[i], quiero[i] if i < len(quiero) else '-') for i in mal[:6]))
PY
read nm resto < z.sumas
if [ "$nm" = 0 ]; then ok "Z80PRUEBA: las 78 sumas (ALU, INC, DEC, DAA, NEG, giros, SCF, CCF, 16 bits, CB, DD, FD, ED, DDCB, de bloque, LD A,R) son las del Z80 de Hispa-386"
else ko "Z80PRUEBA: $nm sumas distintas de las de 386 ($resto)"; fi
if [ -n "$REF" ]; then
  $REF Z80PRUEBA.SMS 8000 z386.pgm - z386.mem
  if cmp -s z.mem z386.mem; then ok "Z80PRUEBA: la RAM y la del cartucho, octeto a octeto, igual que con el de 386 de ahora (programas/comun/z80.inc)"
  else ko "Z80PRUEBA: la memoria no es la del de 386"; fi
else salta "Z80PRUEBA contra el de 386 de ahora (sin NASM): vale la de z80_prueba.sumas"; fi

# ---- 2. zexdoc y zexall ----
for z in zexdoc zexall; do
  f=$RAIZ/tests/thirdparty/dl/sms/$z.com
  if [ ! -s "$f" ]; then salta "$z (no está en tests/thirdparty/dl/sms/: no va en el proyecto)"; continue; fi
  timeout 1200 ./sms_rapido -c "$f" > $z.txt 2>&1
  nok=$(grep -c '  OK' $z.txt); nmal=$(grep -c 'ERROR' $z.txt)
  if grep -q "Tests complete" $z.txt && [ "$nmal" = 0 ] && [ "$nok" = 67 ]; then ok "$z: las 67 pruebas del Z80, bien"
  else ko "$z: $nok bien y $nmal mal: $(grep ERROR $z.txt | head -n 3 | tr '\n' ' ')"; fi
done

# ---- 3. las ROM de prueba de Hispa-System ----
prueba_rom() {	# ROM NOMBRE ESPERADO [ram]
  local r
  ./sms_nativo $1 60 e_$2.pgm - e_$2.mem 2> e_$2.err || { ko "sms_nativo no ha podido con $1: $(head -n 2 e_$2.err)"; return; }
  r=$($H resultado e_$2.mem ${4:-} 2> /dev/null)
  if [ "$r" = "$3" ]; then ok "$1: $r"; else ko "$1: $r"; fi
}
prueba_rom VDPTEST.SMS vdptest "0 VDPTEST BIEN"
$H iguales e_vdptest.pgm $ESP/vdptest.pgm.gz "VDPTEST: la pantalla del modo 4 es la guardada" | sed 's/^ *OK */OK /; s/^ *FAIL */MAL /' | tee -a todo.txt
prueba_rom TMSTEST.SMS tmstest "0 TMSTEST BIEN"
$H iguales e_tmstest.pgm $ESP/tmstest.pgm.gz "TMSTEST: la pantalla del modo gráfico II es la guardada" | sed 's/^ *OK */OK /; s/^ *FAIL */MAL /' | tee -a todo.txt
prueba_rom MAPSEGA.SMS mapsega "0 MAPTEST BIEN" ram
prueba_rom MAPCM.SMS mapcm "0 MAPTEST BIEN" ram
r=$(./sms_nativo MAPNO.SMS 10 x.pgm - x.mem && $H resultado x.mem ram 2> /dev/null)
case $r in "0 "*) ko "MAPTEST: sin la cabecera de Codemasters se ha tomado por uno de Codemasters ($r)" ;;
           *) ok "MAPTEST: sin su cabecera, un cartucho no se toma por uno de Codemasters ($r)" ;; esac

# ---- 4. Buzo ----
T_JUEGO="z"
T_TIROS="$T_JUEGO right right right z z spc z z up up z spc z z"
T_PAUSA="$T_TIROS ret"
T_FIN="$T_PAUSA ret $(printf 'spc %.0s' $(seq 25))"
: > sumas_buzo.txt
crc() {	# IMAGEN.pgm IMAGEN.ppm -> «puntos=CRC rgb=CRC»
  python3 -I - "$1" "$2" <<'PY'
import sys, zlib, re
d = open(sys.argv[1], 'rb').read(); m = re.match(rb'P5\s+\d+\s+\d+\s+\d+\s', d); p = d[m.end():]
e = open(sys.argv[2], 'rb').read(); m = re.match(rb'P6\s+\d+\s+\d+\s+\d+\s', e); q = e[m.end():]
# el RGB como lo deja imagen(): 0x00RRGGBB por punto, en memoria (BB GG RR 00)
u = b''.join(bytes((q[i + 2], q[i + 1], q[i], 0)) for i in range(0, len(q), 3))
print('puntos=%08X rgb=%08X' % (zlib.crc32(p), zlib.crc32(u)))
PY
}
for c in "b_titulo:" "b_juego:$T_JUEGO" "b_tiros:$T_TIROS" "b_pausa:$T_PAUSA" "b_fin:$T_FIN"; do
  nm=${c%%:*}; k=${c#*:}
  # shellcheck disable=SC2086
  n=$($H guion g_$nm.bin $k)
  SMS_PPM=e_$nm.ppm ./sms_nativo BUZO.SMS $n e_$nm.pgm g_$nm.bin e_$nm.mem 2> e_$nm.err || { ko "sms_nativo no ha podido con Buzo ($nm): $(head -n 2 e_$nm.err)"; continue; }
  $H iguales e_$nm.pgm $ESP/$nm.pgm.gz "Buzo, $nm ($n cuadros): la imagen es la guardada (la de Hispa-386), punto por punto" | sed 's/^ *OK */OK /; s/^ *FAIL */MAL /' | tee -a todo.txt
  if [ -n "$REF" ]; then
    $REF BUZO.SMS $n r_$nm.pgm g_$nm.bin r_$nm.mem
    if cmp -s e_$nm.mem r_$nm.mem; then ok "Buzo, $nm: la RAM y la del cartucho son las del de 386"; else ko "Buzo, $nm: la memoria no es la del de 386"; fi
  fi
  echo "$nm cuadros=$n $(crc e_$nm.pgm e_$nm.ppm)" >> sumas_buzo.txt
done
if [ "$(xxd -s 0x2000 -l 6 -p e_b_fin.mem)" = "42555a000010" ] && [ "$(xxd -l 1 -p e_b_fin.mem)" = 02 ]; then
  ok "Buzo: al acabar la partida, la mejor puntuación (10) queda en la RAM de la pila"
else ko "Buzo: la RAM de la pila al acabar: $(xxd -s 0x2000 -l 6 -p e_b_fin.mem)"; fi
head -c 32768 < <(tail -c +8193 e_b_fin.mem) > b.sav
n=$($H guion g_t2.bin)
SMS_PPM=e_b_titulo2.ppm ./sms_nativo BUZO.SMS $n e_b_titulo2.pgm g_t2.bin - - b.sav || ko "sms_nativo no ha podido con b_titulo2"
$H iguales e_b_titulo2.pgm $ESP/b_titulo2.pgm.gz "Buzo, b_titulo2: con la partida guardada (sms_pila_dentro), la mejor en el título" | sed 's/^ *OK */OK /; s/^ *FAIL */MAL /' | tee -a todo.txt
echo "b_titulo2 cuadros=$n (con el .SAV de b_fin) $(crc e_b_titulo2.pgm e_b_titulo2.ppm)" >> sumas_buzo.txt
while read -r l; do echo "   (suma) $l"; done < sumas_buzo.txt
grep -q "^MAL" todo.txt 2> /dev/null && mal=1

# ---- 5. el sonido ----
n=$($H guion g_s.bin $T_TIROS)
SMS_HZ=44100 ./sms_nativo BUZO.SMS $n x.pgm g_s.bin - son.raw
python3 -I - son.raw $n <<'PY' > son.txt
import struct, sys
d = open(sys.argv[1], 'rb').read(); n = int(sys.argv[2])
s = struct.unpack('<%dh' % (len(d) // 2), d)
seg = [s[i:i + 4410] for i in range(0, len(s), 4410)]
con = sum(1 for g in seg if max(g) - min(g) > 2000)
print(len(s), con, len(seg), max(abs(v) for v in s), round(n * 44100 / 59.922))
PY
read nm con nseg pico quiero < son.txt
if [ "$nm" -ge $((quiero - 800)) ] && [ "$nm" -le $((quiero + 800)) ] && [ "$con" -ge $((nseg * 3 / 4)) ] && [ "$pico" -lt 32000 ]; then
  ok "Buzo: el sonido a 44.100 Hz ($nm muestras en $n cuadros; suena en $con de $nseg décimas de segundo; el pico, $pico: no satura)"
else ko "Buzo: el sonido: $nm muestras (se esperaban unas $quiero), con sonido $con de $nseg, pico $pico"; fi

# ---- 6. PAL ----
# (Buzo cuenta los cuadros en C002h, uno por cada interrupción de cuadro:
# de 200 a 300 cuadros tienen que ser 100 más, como en NTSC)
SMS_PAL=1 SMS_LINEAS=1 SMS_HZ=44100 ./sms_nativo BUZO.SMS 200 x.pgm - p200.mem pal.raw 2> pal.err
SMS_PAL=1 ./sms_nativo BUZO.SMS 300 x.pgm - p300.mem 2> /dev/null
np=$(($(stat -c %s pal.raw) / 2))
c200=$((0x$(xxd -s 2 -l 2 -p p200.mem | sed 's/\(..\)\(..\)/\2\1/')))
c300=$((0x$(xxd -s 2 -l 2 -p p300.mem | sed 's/\(..\)\(..\)/\2\1/')))
quiero=$((200 * 44100 * 1000 / 49701))
if grep -q "PAL, 49701 cuadros por segundo" pal.err && [ $((c300 - c200)) = 100 ] && [ $np -ge $((quiero - 300)) ] && [ $np -le $((quiero + 300)) ]; then
  ok "PAL: 313 líneas y 49,70 cuadros por segundo ($(sed -n 's/^sms_nativo: //p' pal.err)); la interrupción de cuadro, una por cuadro (Buzo cuenta $c200 y $c300) y el sonido a su ritmo ($np muestras en 200 cuadros)"
else ko "PAL: $(cat pal.err) / cuadros de Buzo $c200 y $c300 / $np muestras (unas $quiero)"; fi
# ---- lo que tarda ----
n=$($H guion g_v.bin $T_FIN)
v=$(SMS_VELOCIDAD=1 ./sms_rapido BUZO.SMS $n x.pgm g_v.bin 2>&1 | sed -n 's/^sms_nativo: //p')
echo "   (velocidad, sin ASan, -O2, en este equipo) Buzo: $v"

if [ $mal = 0 ]; then echo "== todo bien =="; fi
exit $mal
