#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# prueba/programacion.sh: el disquete aparte de Programación (make
# programacion). Que en las cuatro medidas está todo; que los del sistema
# no llevan nada de Castel; y que arranca solo y compila dentro, con
# COMPILA.BAT, los tres ejemplos (en el de 360 K, el más justo de sitio).
# Necesita qemu-system-i386, socat y mtools.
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
echo "== El disquete de Programación =="
for m in 360 720 1200 1440; do
  i=$B/programacion-$m.img
  [ -f $i ] || { ko "falta $i"; continue; }
  mdir -b -/ -i $i :: > $T/dir.txt 2> /dev/null
  falta=
  for f in NUCLEO86.SYS COMMAND.COM EDITAR.COM CASTEL.EXE ENSAMBLA.COM COMPILA.BAT LEEME.TXT AUTOEXEC.BAT \
           SALUDO.CAS PARES.CAS MAS.CAS BIB/TEXTOS.CAS BIB/ARCHIVOS.CAS BIB/MEMORIA.CAS BIB/ARGUMENT.CAS BIB/LEJOS.CAS; do
    grep -qi "^::/$f\$" $T/dir.txt || falta="$falta $f"
  done
  libre=$(mdir -i $i :: 2> /dev/null | sed -n 's/^ *\([0-9 ]*\) bytes free.*/\1/p' | tr -d ' ')
  if [ -z "$falta" ]; then ok "programacion-$m.img: todo dentro, y $((libre / 1024)) K libres"; else ko "a programacion-$m.img le falta:$falta"; fi
  s=$B/hispa8086-$m.img
  if mdir -b -/ -i $s :: 2> /dev/null | grep -qiE 'CASTEL|ENSAMBLA|\.CAS$'; then ko "hispa8086-$m.img lleva cosas de Castel (tiene que ser como siempre)"
  else ok "hispa8086-$m.img, sin nada de Castel"; fi
done

# arranca el de 360 K tal cual y teclea COMPILA... (con el AUTOEXEC suyo:
# se comprueba también lo que dice al arrancar)
cp $B/programacion-360.img $T/p.img
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.12}"; }
teclea() {
  local t="$1" i c
  for ((i = 0; i < ${#t}; i++)); do
    c="${t:$i:1}"
    case "$c" in ' ') mon "sendkey spc";; '.') mon "sendkey dot";; '>') mon "sendkey shift-dot";; '[') mon "sendkey bracket_left";; ']') mon "sendkey bracket_right";;
      [A-Z]) mon "sendkey shift-${c,,}";; *) mon "sendkey $c";; esac
  done
  mon "sendkey ret"
}
pantalla() {
  mon "pmemsave 0xb8000 4000 \"$T/scr.bin\"" 0.4
  python3 - $T/scr.bin <<'PY' > $T/$1.txt
import sys
d = open(sys.argv[1], 'rb').read()
for f in range(25):
    print(bytes(d[f * 160:(f + 1) * 160:2]).decode('cp437').rstrip())
PY
}
espera() {   # a que salga el texto $2 en la pantalla (como mucho $1 segundos)
  local i
  for ((i = 0; i < $1 * 2; i++)); do pantalla p; grep -qF -- "$2" $T/p.txt && return 0; sleep 0.1; done
  return 1
}
qemu-system-i386 -display none -monitor unix:$T/mon,server,nowait -cpu 486 -m 4 \
  -drive file=$T/p.img,format=raw,if=floppy,index=0 -boot a -no-reboot > /dev/null 2>&1 &
QPID=$!
sleep 3
if espera 20 "COMPILA SALUDO"; then ok "arranca solo y dice cómo empezar («COMPILA SALUDO»)"; else ko "no arranca o no dice cómo empezar"; fi
orden() {    # teclea la orden y, detrás, «ECO [marca]»; espera a la marca
  teclea "$1"
  teclea "ECO [$2]"
  local i
  for ((i = 0; i < 300; i++)); do pantalla p; grep -qx -- "\[$2\]" $T/p.txt && return 0; sleep 0.2; done
  ko "«$1» no ha acabado"
  return 1
}
# (lo que escribe un lote no se puede mandar a un archivo, como en MS-DOS:
# lo de COMPILA se mira en la pantalla)
orden "LIMPIAR" l0
orden "COMPILA SALUDO" k1
cp $T/p.txt $T/c1.txt
orden "SALUDO > S1.SAL" k2
orden "LIMPIAR" l3
orden "COMPILA PARES" k3
orden "PARES > S2.SAL" k4
orden "LIMPIAR" l5
orden "COMPILA MAS" k5
cp $T/p.txt $T/c3.txt
orden "COMPILA" k6
mon quit 0.5
wait $QPID 2> /dev/null
QPID=
mkdir $T/sal
for f in S1.SAL S2.SAL MAS.COM; do mcopy -n -i $T/p.img ::$f $T/sal/ > /dev/null 2>&1; done
[ -n "${VER:-}" ] && { mdir -i $T/p.img ::; tail -5 $T/p.txt; }
txt() { tr -d '\r' < $T/sal/$1 2> /dev/null | iconv -f CP437 -t UTF-8 2> /dev/null; }
if txt S1.SAL | cmp -s - $C/ejemplos/esperado/saludo.txt; then ok "COMPILA SALUDO, y SALUDO cuenta del 1 al 10"
else ko "SALUDO no sale bien: $(grep -v '^$' $T/c1.txt | tail -3 | tr '\n' ' ')"; fi
if txt S2.SAL | cmp -s - $C/ejemplos/esperado/pares.txt; then ok "COMPILA PARES, y PARES dice los pares y los impares"
else ko "PARES no sale bien"; fi
python3 -I $C/ccastel.py $C/ejemplos/mas.cas -o $T/mas.asm > /dev/null 2>&1 && nasm -f bin $T/mas.asm -o $T/mas.com
if cmp -s $T/sal/MAS.COM $T/mas.com && grep -q "ensambla: MAS.ASM -> MAS.COM" $T/c3.txt; then ok "COMPILA MAS: la orden MAS, escrita en Castel, igual que con ccastel.py y NASM ($(stat -c %s $T/sal/MAS.COM) octetos)"
else ko "COMPILA MAS no ha dejado el MAS.COM de ccastel.py y NASM: $(grep -v '^$' $T/c3.txt | tail -3 | tr '\n' ' ')"; fi
if grep -q "Se escribe asi: COMPILA SALUDO" $T/p.txt; then ok "COMPILA sin nada dice cómo se usa"
else ko "COMPILA sin nada no dice cómo se usa"; fi
exit $fail
