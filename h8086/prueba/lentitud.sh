#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# prueba/lentitud.sh: después de compilar con CASTEL dentro de Hispa-8086,
# leer archivos grandes no va más despacio (docs/8086/HISPA-8086.md, «La
# lentitud después de CASTEL»).
#
# Dos disqueteras: en A: el sistema de 1,44 M con CASTEL.EXE, ENSAMBLA.COM,
# CUENTA.COM, BARRE.COM y los fuentes del compilador; en B:, un archivo de
# 400 K (GRANDE.ASM) y lo que sale. En un mismo arranque:
#   1. COPIAR B:GRANDE.ASM NUL, contando los sectores que lee el núcleo (CUENTA)
#      y el tiempo;
#   2. CASTEL compila el compilador entero (700 K de ensamblador, a B:);
#   3. la misma copia: tiene que leer los MISMOS sectores (±10, por lo que
#      haya en la reserva de los directorios) y no tardar más del doble
#      (+1 s);
#   4. BARRE y ENSAMBLA B:C2.ASM; en otro arranque, el mismo ENSAMBLA en un
#      sistema recién encendido: no puede tardar más del doble (+3 s), y los
#      dos .EXE tienen que ser el CASTEL.EXE de partida.
# BARRE escribe sobre la memoria libre: sin él, en QEMU, ENSAMBLA después de
# CASTEL tarda 150 s en vez de 4, por cómo trata QEMU las páginas donde ha
# corrido código (ver barre.asm). Eso no es del núcleo ni pasa en un PC.
# Necesita qemu-system-i386, socat, mtools, nasm y python3. Un minuto.
set -u
cd "$(dirname "$0")/.."
C=../castel
B=build
T=$(mktemp -d)
QPID=
trap '[ -n "$QPID" ] && kill $QPID 2> /dev/null; rm -rf "$T"' EXIT
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
for f in $B/hispa8086-1440.img $B/CASTEL.EXE $B/ENSAMBLA.COM $B/CUENTA.COM $B/BARRE.COM; do
  [ -f $f ] || { echo "Falta $f (make prueba-programacion)"; exit 2; }
done
echo "== Leer archivos grandes después de compilar con CASTEL =="

# los disquetes
cp $B/hispa8086-1440.img $T/a.img
mmd -i $T/a.img ::BIB
mcopy -i $T/a.img $B/CASTEL.EXE $B/ENSAMBLA.COM $B/CUENTA.COM $B/BARRE.COM ::
for f in $C/compilador/*.cas; do mcopy -i $T/a.img $f ::$(basename $f .cas | tr a-z A-Z | cut -c1-8).CAS; done
for f in $C/biblioteca/*.cas; do mcopy -i $T/a.img $f ::BIB/$(basename $f .cas | tr a-z A-Z | cut -c1-8).CAS; done
python3 -I $C/ccastel.py $C/compilador/castel.cas -o $T/ref.asm > /dev/null || { ko "ccastel.py no compila el compilador"; exit 1; }
head -c 400000 $T/ref.asm > $T/GRANDE.ASM
mformat -C -f 1440 -i $T/b.img ::
mcopy -i $T/b.img $T/GRANDE.ASM ::

declare -A HORA
# arranca con las órdenes dadas en el AUTOEXEC y apunta cuándo sale en la
# pantalla cada marca [x] (las letras de $2)
arranca() {
  printf '@ECO OFF\n%sECO [fin]\n' "$1" | sed 's/$/\r/' > $T/AUTOEXEC.BAT
  mcopy -o -i $T/a.img $T/AUTOEXEC.BAT ::
  rm -f $T/mon
  qemu-system-i386 -display none -monitor unix:$T/mon,server,nowait -cpu 486 -m 4 \
    -drive file=$T/a.img,format=raw,if=floppy,index=0 -drive file=$T/b.img,format=raw,if=floppy,index=1 \
    -boot a -no-reboot > /dev/null 2>&1 &
  QPID=$!
  local t0 i m vistas= faltan="$2 fin"
  t0=$(date +%s.%N)
  for ((i = 0; i < 1500; i++)); do
    sleep 0.1
    printf 'pmemsave 0xb8000 4000 "%s"\n' $T/scr.bin | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1
    [ -f $T/scr.bin ] || continue
    for m in $(python3 -c "
import sys
d = open(sys.argv[1], 'rb').read()[::2]
print(' '.join(m for m in sys.argv[2:] if ('[' + m + ']').encode() in d))" $T/scr.bin $faltan); do
      HORA[$m]=$(python3 -c "import sys, time; print(time.time() - float(sys.argv[1]))" $t0)
      faltan=$(echo " $faltan " | sed "s/ $m / /")
    done
    [ -z "${faltan// /}" ] && break
  done
  printf 'quit\n' | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1
  wait $QPID 2> /dev/null
  QPID=
  [ -z "${faltan// /}" ]
}
seg() { python3 -c "import sys; print('%.2f' % (float(sys.argv[2]) - float(sys.argv[1])))" "${HORA[$1]}" "${HORA[$2]}"; }
leidos() { mcopy -n -i $T/b.img ::$1.SAL $T/$1.SAL > /dev/null 2>&1; sed -n 's/.*leidos 0*\([0-9][0-9]*\) .*/\1/p' $T/$1.SAL; }

arranca "CUENTA > B:C1.SAL
ECO [a]
COPIAR B:GRANDE.ASM NUL
ECO [b]
CUENTA > B:C2.SAL
CASTEL CASTEL.CAS -o B:C2.ASM -I BIB > B:P.SAL
CUENTA > B:C3.SAL
ECO [c]
COPIAR B:GRANDE.ASM NUL
ECO [d]
CUENTA > B:C4.SAL
BARRE
ECO [e]
ENSAMBLA B:C2.ASM B:C2.EXE > B:E1.SAL
ECO [f]
" "a b c d e f" || ko "el primer arranque no ha llegado al final"
arranca "ECO [g]
ENSAMBLA B:C2.ASM B:C3.EXE > B:E2.SAL
ECO [h]
" "g h" || ko "el segundo arranque no ha llegado al final"
for x in C2.ASM C2.EXE C3.EXE; do mcopy -n -i $T/b.img ::$x $T/$x > /dev/null 2>&1; done

if cmp -s $T/C2.ASM $T/ref.asm; then ok "CASTEL compila el compilador dentro de Hispa-8086 (el mismo ensamblador que ccastel.py)"
else ko "CASTEL no ha dejado el ensamblador de ccastel.py"; fi
l1=$(( $(leidos C2) - $(leidos C1) )); l2=$(( $(leidos C4) - $(leidos C3) ))
d=$((l2 - l1)); d=${d#-}
if [ $l1 -gt 780 ] && [ $d -le 10 ]; then ok "leer 400 K: $l1 sectores antes de CASTEL y $l2 después"
else ko "leer 400 K: $l1 sectores antes de CASTEL y $l2 después (tienen que ser los mismos)"; fi
t1=$(seg a b); t2=$(seg c d)
if python3 -c "import sys; sys.exit(0 if float(sys.argv[2]) <= 2 * float(sys.argv[1]) + 1 else 1)" $t1 $t2; then ok "y tarda lo mismo: $t1 s antes y $t2 s después"
else ko "leer 400 K tarda $t1 s antes de CASTEL y $t2 s después"; fi
t3=$(seg e f); t4=$(seg g h)
if python3 -c "import sys; sys.exit(0 if float(sys.argv[1]) <= 2 * float(sys.argv[2]) + 3 else 1)" $t3 $t4; then ok "ENSAMBLA de los 700 K después de CASTEL: $t3 s (recién encendido: $t4 s)"
else ko "ENSAMBLA de los 700 K tarda $t3 s después de CASTEL y $t4 s recién encendido"; fi
if cmp -s $T/C2.EXE $B/CASTEL.EXE && cmp -s $T/C3.EXE $B/CASTEL.EXE; then ok "y los dos dan el mismo CASTEL.EXE ($(stat -c %s $T/C2.EXE) octetos)"
else ko "ENSAMBLA no ha dado el CASTEL.EXE de NASM"; fi
exit $fail
