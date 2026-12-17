#!/bin/sh
# pruebas_qemu.sh - prueba Hispa-ARM en QEMU -M raspi3b (sin ventana):
#  1) arranca kernel8.img con -serial stdio, saca dos capturas de la pantalla
#     (screendump del monitor de QEMU, en PNG) con 5 s de diferencia y mira:
#     los textos de la serie, que el reloj de la serie y el de la pantalla
#     avanzan y que hay interrupciones del temporizador;
#  2) arranca kernel8-excepcion.img y mira que el vector dice el tipo, la
#     clase y la dirección (y saca su captura).
# Deja en la carpeta: serie.txt, pantalla-1.png, pantalla-2.png,
# serie-excepcion.txt, pantalla-excepcion.png.
#
#   ./pruebas_qemu.sh [carpeta]       (por omisión, construido/)
#
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-construido}
case "$OUT" in /*) ;; *) OUT="$AQUI/$OUT" ;; esac
QEMU=${QEMU:-qemu-system-aarch64}
BIEN=0; MAL=0
bien() { BIEN=$((BIEN + 1)); echo "  bien: $1"; }
mal()  { MAL=$((MAL + 1));  echo "  MAL:  $1"; }

monitor() {	# monitor <socket> <orden>
	python3 -I -c '
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); s.settimeout(2)
time.sleep(0.2)
try: s.recv(4096)
except Exception: pass
s.sendall((sys.argv[2] + "\n").encode()); time.sleep(0.8)
try: s.recv(4096)
except Exception: pass
' "$1" "$2"
}

arranca() {	# arranca <imagen> <serie> ; deja PID y SOCK
	SOCK="$OUT/qemu-mon.$$"
	rm -f "$SOCK"
	$QEMU -M raspi3b -kernel "$1" -display none -serial stdio -serial null \
		-monitor "unix:$SOCK,server,nowait" -no-reboot >"$2" 2>"$2.err" </dev/null &
	PID=$!
	i=0; while [ ! -S "$SOCK" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
}

para() {
	monitor "$SOCK" quit 2>/dev/null
	i=0; while kill -0 "$PID" 2>/dev/null && [ $i -lt 30 ]; do sleep 0.1; i=$((i + 1)); done
	kill "$PID" 2>/dev/null; wait "$PID" 2>/dev/null
	rm -f "$SOCK"
}

hay() {	# hay <archivo> <texto> <qué>
	if grep -qF -- "$2" "$1"; then bien "$3"; else mal "$3 (falta «$2»)"; fi
}

echo "== 1. Arranque normal (QEMU raspi3b) =="
S="$OUT/serie.txt"
arranca "$OUT/kernel8.img" "$S"
sleep 6
monitor "$SOCK" "screendump $OUT/pantalla-1.png -f png"
sleep 5
monitor "$SOCK" "screendump $OUT/pantalla-2.png -f png"
sleep 1
para
hay "$S" "Hispa-ARM 0.0.1 «de pruebas» (etapa 0: el arranque)" "saludo por la serie"
hay "$S" "Entró en EL2; ahora en EL1." "baja de EL2 a EL1"
hay "$S" "Placa: Raspberry Pi 3 Model B" "modelo de la placa por el buzón"
hay "$S" "Memoria: " "memoria por el buzón"
hay "$S" "Pantalla: " "framebuffer por el buzón"
hay "$S" "Temporizador genérico: " "frecuencia del temporizador"
hay "$S" "Vive: 0 s" "primer «Vive»"
hay "$S" "Vive: 10 s" "el reloj avanza (10 s)"
if grep -q 'Vive: 10 s.*, [1-9][0-9]* interrupciones' "$S"; then bien "interrupciones del temporizador"; else mal "sin interrupciones del temporizador"; fi
grep -q EXCEPCI "$S" && mal "salió una EXCEPCIÓN en el arranque normal" || bien "sin excepciones"
for p in 1 2; do
	if [ -s "$OUT/pantalla-$p.png" ]; then bien "captura pantalla-$p.png"; else mal "no hay captura pantalla-$p.png"; fi
done
if [ -s "$OUT/pantalla-1.png" ] && [ -s "$OUT/pantalla-2.png" ]; then
	if cmp -s "$OUT/pantalla-1.png" "$OUT/pantalla-2.png"; then
		mal "la pantalla no cambia en 5 s (el reloj no avanza)"
	else
		bien "la pantalla cambia en 5 s (el reloj avanza)"
	fi
fi

echo "== 2. Vector de excepción (kernel8-excepcion.img) =="
S="$OUT/serie-excepcion.txt"
if [ -f "$OUT/kernel8-excepcion.img" ]; then
	arranca "$OUT/kernel8-excepcion.img" "$S"
	sleep 7
	monitor "$SOCK" "screendump $OUT/pantalla-excepcion.png -f png"
	para
	hay "$S" "Prueba: leo de una dirección que no existe" "la prueba provoca el fallo"
	hay "$S" "EXCEPCIÓN síncrona del mismo nivel (EL1) con su pila" "tipo de la excepción"
	hay "$S" "Clase 0x25: aborto de datos (mismo nivel)" "clase de ESR en español"
	hay "$S" "Dirección de memoria (FAR):        0xffff000000000000" "dirección que falló (FAR)"
	hay "$S" "Dirección de la instrucción (ELR): 0x00000000000" "dirección de la instrucción (ELR)"
else
	mal "falta kernel8-excepcion.img (make prueba-excepcion)"
fi

echo "== $BIEN bien, $MAL mal =="
[ $MAL -eq 0 ]
