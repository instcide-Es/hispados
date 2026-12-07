#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# teclado-cd.sh NOMBRE ARGS...: el CD + la memoria; en el menú de la memoria,
# con el TECLADO USB (usb-kbd en la OHCI: GRUB lo lleva con usb_keyboard),
# 7 veces abajo e INTRO = el intérprete de órdenes; allí, el teclado español
# (ñ, \ con AltGr+º, @ con AltGr+2, Ñ)
set -u
cd ~/cd-usb
N=$1; shift
setsid bash q.sh $N 150 "$@" &
P=$!
for i in $(seq 1 60); do grep -aq "arranca sola dentro" $N.sal 2>/dev/null && break; sleep 1; done
python3 -I mon.py $N.mon "sendkey down" espera:0.5 "screendump $N-menu.ppm" > /dev/null
for k in 1 2 3 4 5 6; do python3 -I mon.py $N.mon "sendkey down" > /dev/null; sleep 0.3; done
python3 -I mon.py $N.mon "sendkey ret" > /dev/null
for i in $(seq 1 90); do grep -aq 'X:\\>\|M:\\>\|C:\\>' $N.sal 2>/dev/null && break; sleep 1; done
sleep 4
python3 -I - $N.mon <<'PY'
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(.3); s.recv(4096)
for k in ['e', 'c', 'h', 'o', 'spc', 'semicolon', 'alt_r-grave_accent', 'alt_r-2', 'spc', 'shift-semicolon', 'ret']:
    s.send(('sendkey %s\n' % k).encode()); time.sleep(.3)
time.sleep(3)
s.send(b'quit\n'); time.sleep(.5)
PY
wait $P 2> /dev/null
convert $N-menu.ppm $N-menu.png 2>/dev/null; rm -f $N-menu.ppm
grep -a "la línea del cargador\|l.nea del cargador" $N.sal | head -1 | iconv -f cp437 -t utf-8
L=$(tr -d '\r' < $N.sal | iconv -f CP437 -t UTF-8 2> /dev/null | grep -a -A1 'echo ' | tail -3)
echo "$L"
if printf '%s' "$L" | grep -q -F 'ñ\@ Ñ'; then echo "TECLADO ESPAÑOL: BIEN (ñ, \\ y @)"; else echo "TECLADO: MAL"; fi
