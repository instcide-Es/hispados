#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# castel/nucleo32/consolas/prueba/zx_pruebas.sh SALIDA
# (CONSOLAS) Las pruebas en el anfitrión del núcleo de Hispa-Spectrum en C
# (zx.c, z80.c, ay.c): dice «OK ...», «MAL ...» o «SALTA ...» por cada cosa
# y, si nada ha ido mal, «== todo bien ==» al final. Deja en SALIDA lo que
# hace (zx_nativo, las ROM de prueba, los programas, las imágenes, las sumas
# para QEMU en sumas.txt).
#
# NUNCA con las ROM de Sinclair/Amstrad ni con programas comerciales: las
# ROM son las FALSAS de prueba/zx_rom.s y zx_rom0.s (hechas aquí, sin BASIC)
# y los programas, los nuestros (prueba/zx_prueba48.s, zx_prueba128.s y
# zx_tiempo.s), empaquetados aquí con prueba/zx_haz.py.
#  0. Los fuentes compilan sin avisos para Hispa-Pentium (-m32 -march=i586
#     -ffreestanding -fno-builtin) y en el anfitrión; sin más llamadas que
#     memcpy, memmove, memset y strcmp; sin CMOV ni FCOMI. zx_nativo, con
#     ASan y UBSan. Ninguna ROM (*.rom) en el proyecto.
#  1. Los formatos: PRUEBA48 en .Z80 (versión 1 con y sin comprimir, 2 y
#     3), .SNA, .TAP y .TZX (por la carga rápida); PRUEBA128 en .Z80
#     (versión 2, 3 con y sin comprimir) y .SNA de 128K: la misma imagen; el
#     128K, con los ocho bancos de 7FFDh bien (5Ah en 5B00h).
#  2. El teclado y el mando: la casilla de PRUEBA48 con P y O, con el
#     Kempston y con los joysticks Sinclair 1 y de cursores (que son teclas);
#     el fuego (Espacio y el del mando) cambia el borde.
#  3. La contención de la ULA (ZX_TIEMPO): un cuadro de 69.888 ciclos (48K)
#     y de 70.908 (128K); el bucle en la memoria lenta (4000h-7FFFh, y el
#     banco 1 del 128K) va más despacio que en la rápida, y sin contención
#     igual.
#  4. El sonido: el altavoz (PRUEBA48, un tono) y el AY (PRUEBA128, la
#     melodía): suenan, no saturan y salen a 44.100 Hz.
#  5. Lo que no vale: un .Z80 cortado, un .SNA de otra medida, un .Z80 de
#     128K sin la ROM del 128K: lo dice, en español.
#  Y lo que tarda: cuadros por segundo.
# Solo con gcc y python3. Sin «make -j».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
S=$(mkdir -p "${1:?uso: zx_pruebas.sh SALIDA}" && readlink -f "$1")
C=$RAIZ/castel/nucleo32/consolas
HAZ="python3 -I $AQUI/zx_haz.py"
mal=0
ok() { echo "OK $1"; }
ko() { echo "MAL $1"; mal=1; }
cd "$S" || exit 1

# ---- 0. compilar ----
av=0
for f in z80 ay zx; do
  gcc -m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -Wall -Wextra \
      -I$RAIZ/castel/nucleo32/comprim/inc -c $C/$f.c -o p_$f.o 2> p_$f.txt || av=1
  [ -s p_$f.txt ] && av=1
  gcc -std=gnu11 -O2 -Wall -Wextra -c $C/$f.c -o a_$f.o 2>> p_$f.txt || av=1
  [ -s p_$f.txt ] && av=1
done
if [ $av = 0 ]; then ok "z80.c, ay.c y zx.c compilan sin avisos para Hispa-Pentium (-m32 -march=i586 -ffreestanding) y en el anfitrión"
else ko "los fuentes no compilan limpios: $(cat p_*.txt | head -n 4 | tr '\n' ' ')"; fi
fuera=$(objdump -dr p_z80.o p_ay.o p_zx.o 2> /dev/null | grep -oE 'R_386_(PC32|PLT32)\s+\S+' | awk '{print $2}' | grep -v '^[.]' | sort -u | grep -vxE 'memcpy|memmove|memset|strcmp|z80_.*|ay_.*|zx_.*' | tr '\n' ' ')
if [ -z "$fuera" ]; then ok "Hispa-Spectrum no llama a nada del sistema (solo memcpy, memmove, memset y strcmp)"
else ko "llamadas de fuera: $fuera"; fi
if objdump -d p_z80.o p_ay.o p_zx.o | grep -qE '\scmov|\sfcomi|\sfucomi'; then ko "llevan instrucciones de después del Pentium"
else ok "sin CMOV ni FCOMI (para el Pentium)"; fi
roms=$(cd $RAIZ && git ls-files 2> /dev/null | grep -iE '\.rom$' | tr '\n' ' ')
if [ -z "$roms" ]; then ok "ninguna ROM (*.rom) en el proyecto: las del Spectrum las pone el usuario"
else ko "hay ROM en el proyecto: $roms"; fi
gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$C \
    -o zx_nativo $C/prueba/zx_nativo.c $C/zx.c $C/z80.c $C/ay.c 2> nat.txt || { ko "zx_nativo no compila: $(head -n 3 nat.txt)"; exit 1; }
gcc -std=gnu11 -O2 -I$C -o zx_rapido $C/prueba/zx_nativo.c $C/zx.c $C/z80.c $C/ay.c
for f in zx_rom zx_rom0 zx_prueba48 zx_prueba128 zx_tiempo; do
  python3 -I $RAIZ/tools/asmz80.py $C/prueba/$f.s $f.bin > /dev/null || { ko "$f.s no se ensambla"; exit 1; }
done
# las ROM FALSAS de prueba (nuestras): 48.rom y 128.rom (la 0 y la 1)
cp zx_rom.bin 48.rom
cat zx_rom0.bin zx_rom.bin > 128.rom
export ZX_ROM48=$S/zx_rom.bin ZX_ROM0=$S/zx_rom0.bin ZX_ROM1=$S/zx_rom.bin
suma() { sed -n 's/.*suma_puntos=\([0-9A-F]*\).*/\1/p' "$1"; }
# el octeto (o la palabra, con 2) de la memoria volcada: banco 5 (4000h) o 2 (8000h)
lee_mem() {   # ARCHIVO DIRECCIÓN [2]
  python3 -I - "$@" <<'PY'
import sys
d = open(sys.argv[1], 'rb').read(); a = int(sys.argv[2], 16)
b = {1: 5, 2: 2, 3: 0}[a >> 14]
o = b * 16384 + (a & 0x3FFF)
print(d[o] | (d[o + 1] << 8 if len(sys.argv) > 3 else 0))
PY
}

# ---- 1. los formatos ----
f48="PRUEBA48.Z80:48: P48U.Z80:48:-u P48V2.Z80:48:-v2 P48V3.Z80:48:-v3 PRUEBA48.SNA:48: PRUEBA48.TAP:48: PRUEBA48.TZX:48:"
f128="PRUEBA128.Z80:128: P128U.Z80:128:-u P128V2.Z80:128:-v2 PRUEBA128.SNA:128:"
for x in $f48 $f128; do
  IFS=: read -r n m o <<< "$x"
  # shellcheck disable=SC2086
  $HAZ zx_prueba$m.bin $m $n $o > /dev/null || ko "zx_haz.py no hace $n"
done
s_ref=
bien=1 lista=
for x in $f48; do
  IFS=: read -r n m o <<< "$x"
  ./zx_nativo $n 100 i_$n.pgm - m_$n.mem > e_$n.txt 2>&1 || { bien=0; lista="$lista $n($(tail -n 1 e_$n.txt))"; continue; }
  s=$(suma e_$n.txt); [ -z "$s_ref" ] && s_ref=$s
  [ "$s" = "$s_ref" ] || { bien=0; lista="$lista $n=$s"; }
done
if [ $bien = 1 ] && [ -n "$s_ref" ]; then ok "PRUEBA48 en .Z80 (versión 1 comprimido y sin comprimir, 2 y 3), .SNA, .TAP y .TZX (con la carga rápida y la ROM de prueba): la misma imagen a los 100 cuadros ($s_ref)"
else ko "PRUEBA48 en los formatos: $s_ref /$lista"; fi
s48=$s_ref
s_ref=
bien=1 lista=
for x in $f128; do
  IFS=: read -r n m o <<< "$x"
  ./zx_nativo $n 100 i_$n.pgm - m_$n.mem > e_$n.txt 2>&1 || { bien=0; lista="$lista $n($(tail -n 1 e_$n.txt))"; continue; }
  s=$(suma e_$n.txt); [ -z "$s_ref" ] && s_ref=$s
  [ "$s" = "$s_ref" ] || { bien=0; lista="$lista $n=$s"; }
  [ "$(lee_mem m_$n.mem 5B00)" = 90 ] || { bien=0; lista="$lista $n:bancos=$(lee_mem m_$n.mem 5B00)"; }
done
if [ $bien = 1 ] && [ -n "$s_ref" ]; then ok "PRUEBA128 en .Z80 (versión 2, 3 comprimido y sin comprimir) y .SNA de 128K: la misma imagen ($s_ref) y los ocho bancos de 7FFDh bien (5Ah en 5B00h)"
else ko "PRUEBA128 en los formatos: $s_ref /$lista"; fi
s128=$s_ref
grep -q "128K" e_PRUEBA128.Z80.txt && grep -q "48K" e_PRUEBA48.Z80.txt && ok "cada uno, en su modelo (48K y 128K)" || ko "el modelo: $(cat e_PRUEBA48.Z80.txt e_PRUEBA128.Z80.txt | grep suma)"
# las imágenes para QEMU (la de 128K con el guion de QEMU: 60 y 72 cuadros y la casilla a la derecha)
python3 -I -c "open('g_q.bin','wb').write(bytes([0]*80 + [8]*12 + [0]*20))"
for n in 60 72 112 400; do
  ./zx_nativo PRUEBA128.Z80 $n q_$n.pgm g_q.bin > q_$n.txt 2>&1
  ZX_PPM=q_$n.ppm ./zx_nativo PRUEBA128.Z80 $n q_$n.pgm g_q.bin > /dev/null 2>&1
done

# ---- 2. el teclado y el mando ----
# 15 cuadros a la derecha y 4 a la izquierda: la casilla de la columna 10 a la 21
python3 -I -c "
open('g_p.bin','wb').write(bytes([0]*10 + [0x20]*15 + [0x40]*4 + [0]*10))
open('g_k.bin','wb').write(bytes([0]*10 + [0x08]*15 + [0x04]*4 + [0]*10))
open('g_f.bin','wb').write(bytes([0]*10 + [0x10]*2 + [0]*3 + [0x80]*2 + [0]*3 + [0x10]*2 + [0]*10))"
bien=1 lista=
for j in "p:0:P y O" "k:0:Kempston" "k:1:Sinclair 1" "k:2:cursores"; do
  IFS=: read -r g jy nom <<< "$j"
  ZX_JOY=$jy ./zx_nativo PRUEBA48.Z80 40 x.pgm g_$g.bin t_$g$jy.mem > /dev/null 2>&1
  c=$(lee_mem t_$g$jy.mem BD01)
  [ "$c" = 21 ] || { bien=0; lista="$lista $nom:$c"; }
done
if [ $bien = 1 ]; then ok "la casilla se mueve (de la columna 10 a la 21) con P y O, con el Kempston y con los joysticks Sinclair 1 (6 y 7) y de cursores (5 y 8), elegidos con «joystick»"
else ko "la casilla:$lista"; fi
ZX_JOY=1 ./zx_nativo PRUEBA48.Z80 40 x.pgm g_k.bin t_x.mem > /dev/null 2>&1
ZX_JOY=0 ./zx_nativo PRUEBA48.Z80 40 x.pgm g_f.bin t_f.mem > /dev/null 2>&1
if [ "$(lee_mem t_f.mem BD02)" = 3 ]; then ok "el fuego (el botón del mando como Kempston y la tecla Espacio) cambia el borde: tres pulsaciones, tres cambios"
else ko "el fuego: $(lee_mem t_f.mem BD02) cambios (se esperaban 3)"; fi

# ---- 3. la contención ----
$HAZ zx_tiempo.bin 48 TIEMPO48.Z80 > /dev/null
$HAZ zx_tiempo.bin 128 TIEMPO128.Z80 > /dev/null
for m in 48 128; do for c in 1 0; do
  ZX_CONTENCION=$c ./zx_nativo TIEMPO$m.Z80 12 x.pgm - ti_$m$c.mem > /dev/null 2>&1
done; done
r48=$(lee_mem ti_481.mem 5B10 2) l48=$(lee_mem ti_481.mem 5B12 2) n48=$(lee_mem ti_480.mem 5B12 2)
r128=$(lee_mem ti_1281.mem 5B10 2) l128=$(lee_mem ti_1281.mem 5B12 2) b0=$(lee_mem ti_1281.mem 5B14 2) b1=$(lee_mem ti_1281.mem 5B16 2) n128=$(lee_mem ti_1280.mem 5B16 2)
# (el bucle: 35 ciclos; en un cuadro, 69.888 / 35 = 1.996 vueltas en el 48K y 70.908 / 35 = 2.026 en el 128K, menos la interrupción)
if [ "$r48" -ge 1985 ] && [ "$r48" -le 1997 ] && [ "$r128" -ge 2015 ] && [ "$r128" -le 2027 ]; then
  ok "el cuadro dura lo que debe: $r48 vueltas de 35 ciclos en el 48K (69.888 ciclos) y $r128 en el 128K (70.908)"
else ko "el cuadro: $r48 vueltas en el 48K (unas 1.994) y $r128 en el 128K (unas 2.024)"; fi
if [ "$l48" -lt $((r48 * 92 / 100)) ] && [ "$l48" -gt $((r48 * 70 / 100)) ] && [ "$n48" = "$r48" ] \
   && [ "$b1" -lt $((b0 * 92 / 100)) ] && [ "$b0" = "$r128" ] && [ "$l128" -lt $((r128 * 92 / 100)) ] && [ "$n128" = "$r128" ]; then
  ok "la contención de la ULA: el bucle en 6000h da $l48 vueltas (en 8000h, $r48); en el 128K, en el banco 1 da $b1 y en el 0, $b0; sin contención, todas iguales ($n48 y $n128)"
else ko "la contención: 48K rápido $r48, lento $l48, sin contención $n48; 128K rápido $r128, 6000h $l128, banco 0 $b0, banco 1 $b1, sin contención $n128"; fi

# ---- 4. el sonido ----
ZX_WAV=s48.raw ./zx_nativo PRUEBA48.Z80 200 x.pgm > /dev/null 2>&1
ZX_WAV=s128.raw ./zx_nativo PRUEBA128.Z80 200 x.pgm > /dev/null 2>&1
for x in "s48:50080:el altavoz (PRUEBA48, un tono en cada franja)" "s128:50021:el AY-3-8912 (PRUEBA128, la melodía)"; do
  IFS=: read -r f hz nom <<< "$x"
  python3 -I - $f.raw $hz > son_$f.txt <<'PY'
import sys, struct
d = open(sys.argv[1], 'rb').read(); hz = int(sys.argv[2])
s = struct.unpack('<%dh' % (len(d) // 2), d)
seg = [s[i:i + 4410] for i in range(0, len(s), 4410)]
con = sum(1 for g in seg if max(g) - min(g) > 2000)
print(len(s), con, len(seg), max(abs(v) for v in s), round(200 * 44100 * 1000 / hz))
PY
  read -r nm con nseg pico quiero < son_$f.txt
  if [ "$nm" -ge $((quiero - 800)) ] && [ "$nm" -le $((quiero + 800)) ] && [ "$con" -ge $((nseg * 3 / 4)) ] && [ "$pico" -lt 32000 ]; then
    ok "$nom: $nm muestras en 200 cuadros a 44.100 Hz; suena en $con de $nseg décimas de segundo; el pico, $pico: no satura"
  else ko "$nom: $nm muestras (unas $quiero), con sonido $con de $nseg, pico $pico"; fi
done

# ---- 5. lo que no vale ----
head -c 20 PRUEBA48.Z80 > CORTO.Z80
head -c 1000 PRUEBA48.SNA > MAL.SNA
./zx_nativo CORTO.Z80 1 x.pgm > n1.txt 2>&1
./zx_nativo MAL.SNA 1 x.pgm > n2.txt 2>&1
ZX_ROM0= ZX_ROM1= ./zx_nativo PRUEBA128.Z80 1 x.pgm > n3.txt 2>&1
if grep -q "está cortado" n1.txt && grep -q "no mide lo que debe" n2.txt && grep -q "falta la ROM del 128K" n3.txt; then
  ok "lo que no vale se dice en español: «$(sed -n 's/^zx_nativo: //p' n1.txt | head -n 1)», «$(sed -n 's/^zx_nativo: //p' n3.txt | head -n 1)»"
else ko "lo que no vale: $(cat n1.txt n2.txt n3.txt | tr '\n' ' ')"; fi
# (auditoría 02/12/2026, BAJO) un .TZX con sus bloques buenos y luego uno que no
# se conoce (99h): no se carga, el archivo se suelta y, al encender, la ROM no
# carga nada de esa memoria (antes, n_bloques seguía y se leía de lo soltado)
python3 -I -c "import sys; open(sys.argv[2], 'wb').write(open(sys.argv[1], 'rb').read() + b'\x99' + bytes(16))" PRUEBA48.TZX MALO99.TZX
ZX_TRAS_ERROR=1 ZX_MODELO=48 ./zx_nativo MALO99.TZX 20 x.pgm > n4.txt 2>&1
if grep -q "no sabe leer (el 99h)" n4.txt && ! grep -q "AddressSanitizer\|runtime error" n4.txt && grep -q "suma_puntos=" n4.txt; then
  ok "un .TZX con un bloque que no se conoce detrás de los buenos: no se carga y, al encender, no se lee de la memoria soltada"
else ko "el .TZX con un bloque que no se conoce: $(grep -m1 'AddressSanitizer\|runtime error\|zx_nativo' n4.txt)"; fi

# las sumas para las pruebas en QEMU
{ echo "s48=$s48"; echo "s128=$s128"; for n in 60 72 112 400; do echo "q$n=$(suma q_$n.txt)"; done; } > sumas.txt
# (y el sonido de ese guion, para compararlo con el de QEMU)
ZX_WAV=s128q.raw ./zx_nativo PRUEBA128.Z80 450 x.pgm g_q.bin > /dev/null 2>&1

# ---- lo que tarda ----
v=$(./zx_rapido PRUEBA128.Z80 2000 x.pgm 2>&1 | sed -n 's/.*(\([0-9]*\) cuadros por segundo).*/\1/p')
echo "VELOCIDAD $v cuadros por segundo (PRUEBA128, con el AY y la contención, 2.000 cuadros, -O2, en el anfitrión)"

if [ $mal = 0 ]; then echo "== todo bien =="; fi
exit $mal
