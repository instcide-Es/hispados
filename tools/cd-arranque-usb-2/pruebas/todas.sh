#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# todas.sh: todas las pruebas del CD «Arranque desde USB 2.0» (pruebas/LEEME.TXT).
# En pruebas/trabajo: cdusb2.iso, cdusb2-p.iso (con EXTRA="usbprueba=tecladoid")
# y mem.img (la imagen de la memoria USB publicada). Deja RESULTADO.txt.
set -u
AQUI=$(dirname "$(readlink -f "$0")")
cd $AQUI/trabajo
P="bash $AQUI/prueba.sh"
serie() { tr -d '\r' < $1.sal | iconv -f CP437 -t UTF-8 2> /dev/null; }
mem() { cp --sparse=always mem.img $1.img; echo "-drive if=none,id=m,file=$1.img,format=raw"; }
arranque_txt() { mcopy -n -i $1.img@@1048576 ::ARRANQUE.TXT $1.arranque.txt 2> /dev/null && iconv -f CP437 -t UTF-8 $1.arranque.txt > $1.arranque.utf8 2> /dev/null; }
foto() {    # NOMBRE SEGUNDOS ARGS...: una captura a los SEGUNDOS de arrancar
  local n=$1 t=$2; shift 2
  setsid bash $AQUI/q.sh $n $((t + 30)) "$@" &
  local q=$!
  sleep $t
  python3 -I $AQUI/mon.py $n.mon "screendump $n.ppm" espera:1 quit > /dev/null 2>&1
  wait $q 2> /dev/null
  convert $n.ppm $n.png 2> /dev/null && rm -f $n.ppm && echo "      $n.png"
}
ok() { echo "BIEN  $1"; }
mal() { echo "MAL   $1"; }
mira() {    # NOMBRE TEXTO QUÉ: ¿sale TEXTO por la serie?
  if serie $1 | grep -qF "$2"; then ok "$1: $3"; else mal "$1: $3 (falta «$2»)"; fi
}
escribible() {    # NOMBRE: ¿se ha escrito ARRANQUE.TXT en la memoria, con lo de «sistema=usb»?
  arranque_txt $1
  if grep -qF "sistema=usb" $1.arranque.utf8 2> /dev/null && grep -qF "de la memoria USB (X:)" $1.arranque.utf8; then ok "$1: X: se puede escribir (ARRANQUE.TXT en la memoria, $(wc -c < $1.arranque.txt) octetos)"; else mal "$1: ARRANQUE.TXT no está en la memoria"; fi
}
{
echo "== CD Arranque desde USB 2.0: pruebas en QEMU ($(date '+%d/%m/%Y %H:%M')) =="
echo "-- 1. OHCI (como el TravelMate): la memoria publicada en una pci-ohci --"
$P ohci 150 -device pci-ohci,id=o $(mem ohci) -device usb-storage,bus=o.0,drive=m
mira ohci "escritorio: en marcha" "llega al escritorio"; mira ohci "lo demás (los programas, los servicios y el escritorio), de la memoria USB (X:)" "el sistema, de la memoria"
if serie ohci | grep -q "sonda a un aparato de verdad.*por la lista periódica, código [45]h.*por la de a granel, código [45]h"; then ok "ohci: la sonda dice que la OHCI recorre las dos listas"; else mal "ohci: la sonda ($(serie ohci | grep -o 'sonda a un aparato.*' | cut -c1-200 | head -1))"; fi
mira ohci "tras un reinicio (uno solo, de 10 ms): HcRhPortStatus 00100103h" "el reinicio de un solo pulso deja el puerto enchufado y habilitado"
mira ohci "son de la misma versión" "el núcleo del CD y el de la memoria, la misma versión"; escribible ohci
echo "-- 2. UHCI --"
$P uhci 150 -device piix3-usb-uhci,id=u $(mem uhci) -device usb-storage,bus=u.0,drive=m
mira uhci "escritorio: en marcha" "llega al escritorio"; escribible uhci
echo "-- 3. EHCI --"
$P ehci 150 -device usb-ehci,id=e $(mem ehci) -device usb-storage,bus=e.0,drive=m
mira ehci "escritorio: en marcha" "llega al escritorio"; escribible ehci
echo "-- 4. EHCI con UHCI compañeras y la entrada «sin USB 2 ni 3» --"
ENTRADA=3 $P solousb1 150 -device ich9-usb-ehci1,id=e -device ich9-usb-uhci1,masterbus=e.0,firstport=0 -device ich9-usb-uhci2,masterbus=e.0,firstport=2 $(mem solousb1) -device usb-storage,bus=e.0,drive=m
mira solousb1 "solo USB 1.1" "«solousb1» dicho"; mira solousb1 "(UHCI); almacenamiento" "la memoria, por la UHCI"; mira solousb1 "escritorio: en marcha" "llega al escritorio (por la UHCI)"; escribible solousb1
echo "-- 5. La memoria tardía: enchufada a los 20 s --"
TARDE="20 device_add usb-storage,bus=o.0,drive=m,id=tarde" $P tardia 200 -device pci-ohci,id=o $(mem tardia)
mira tardia "NO SE VE la memoria USB" "dice que no la ve"; mira tardia "ha llegado a los" "la ve al llegar"; mira tardia "escritorio: en marcha" "llega al escritorio"; escribible tardia
echo "-- 6. Sin memoria: el mensaje y, a los 90 s, el escritorio de socorro (sin cuelgue) --"
TRAS=12 $P sinmem 260 -device pci-ohci,id=o
mira sinmem "NO SE VE la memoria USB" "dice que no la ve"; mira sinmem "no ha aparecido en 90 segundos" "lo dice a los 90 s"; mira sinmem "escritorio: en marcha" "sigue: el escritorio con lo del CD"
echo "-- 6b. Lo que se ve en la pantalla mientras espera (a los 40 s): espera.png --"
foto espera 40 -device pci-ohci,id=o
echo "-- 7. El núcleo de la memoria es otro (0.8.20) --"
cp --sparse=always mem.img otro.img
python3 -I - otro.img <<'PY'
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); n = 0; i = 0
while True:
    i = d.find(b'\x000.8.19\x00\xde', i)
    if i < 0: break
    d[i + 1:i + 7] = b'0.8.20'; n += 1; i += 8
open(sys.argv[1], 'wb').write(d); print('    (la versión cambiada en %d núcleos de la memoria)' % n)
PY
TRAS=2 $P otro 180 -device pci-ohci,id=o -drive if=none,id=m,file=otro.img,format=raw -device usb-storage,bus=o.0,drive=m
mira otro "el núcleo del CD es 0.8.19; la memoria USB trae 0.8.20" "lo dice"; mira otro "GRABE EL CD NUEVO" "manda grabar el CD nuevo"; mira otro "escritorio: en marcha" "y sigue"
echo "-- 7b. Lo que se ve en la pantalla con el aviso del núcleo (a los 19 s): aviso.png --"
foto aviso 19 -device pci-ohci,id=o -drive if=none,id=m,file=otro.img,format=raw -device usb-storage,bus=o.0,drive=m
echo "-- 7c. La entrada de reserva (como el CD 2.1) --"
ENTRADA=4 $P reserva 150 -device pci-ohci,id=o $(mem reserva) -device usb-storage,bus=o.0,drive=m -device usb-kbd,bus=o.0 -device usb-mouse,bus=o.0
mira reserva "usbcomo21" "la entrada de reserva"; mira reserva "como en el CD 2.1" "el modo de antes, dicho"; mira reserva "escritorio: en marcha" "llega al escritorio"; escribible reserva
echo "-- 7d. La memoria que no contesta a la manera 0 y se suelta 1 s (usbprueba=sorda0): la ve al arrancar --"
CD=cdusb2-s.iso $P sorda 150 -device pci-ohci,id=o $(mem sorda) -device usb-storage,bus=o.0,drive=m -device usb-kbd,bus=o.0
mira sorda "se ha enumerado de la manera 1" "enumerada como Windows"; mira sorda "escritorio: en marcha" "llega al escritorio"; escribible sorda
if serie sorda | grep -qF "NO SE VE la memoria USB"; then mal "sorda: ha tenido que esperarla"; else ok "sorda: sin esperas (la ve al arrancar)"; fi
echo "-- 7e. Como en el TravelMate: lo enchufado se suelta al reiniciar el puerto (usbprueba=rebota, 3 veces): se le espera y entra al arrancar --"
CD=cdusb2-r.iso $P rebota 150 -device pci-ohci,id=o $(mem rebota) -device usb-storage,bus=o.0,drive=m -device usb-kbd,bus=o.0
mira rebota "se suelta al reiniciar el puerto" "lo dice"; mira rebota "escritorio: en marcha" "llega al escritorio"; escribible rebota
if serie rebota | grep -qF "NO SE VE la memoria USB"; then mal "rebota: ha tenido que esperarla"; else ok "rebota: sin la espera de 90 s (la ve al arrancar)"; fi
prueba_teclado() {    # NOMBRE CD: las órdenes de la memoria con un teclado USB en la OHCI (junto a la memoria), y el teclado español
local N=$1
cp --sparse=always mem.img $N.img
CD=$2 setsid bash $AQUI/q.sh $N 200 -device pci-ohci,id=o -drive if=none,id=m,file=$N.img,format=raw -device usb-storage,bus=o.0,drive=m -device usb-kbd,bus=o.0 &
Q=$!
sleep 5
for k in $(seq 1 12); do python3 -I $AQUI/mon.py $N.mon "sendkey down" > /dev/null 2>&1; done
python3 -I $AQUI/mon.py $N.mon "screendump $N-menu.ppm" "sendkey ret" > /dev/null 2>&1
for i in $(seq 1 120); do grep -aq 'X:\\>' $N.sal 2> /dev/null && break; sleep 1; done
sleep 4
python3 -I - $N.mon <<'PY'
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(.3); s.recv(4096)
for k in ['e', 'c', 'h', 'o', 'spc', 'semicolon', 'alt_r-grave_accent', 'alt_r-2', 'spc', 'shift-semicolon', 'ret']:
    s.send(('sendkey %s\n' % k).encode()); time.sleep(.4)
time.sleep(9)
s.send(b'screendump teclado.ppm\n'); time.sleep(1)
s.send(b'quit\n'); time.sleep(.5)
PY
wait $Q 2> /dev/null
for f in $N-menu teclado; do convert $f.ppm $f.png 2> /dev/null; rm -f $f.ppm; done
mira $N "X:\\>" "el intérprete de órdenes, de X:"
mira $N "en el protocolo de informes, por su descriptor" "el teclado USB, por su descriptor"
mcopy -n -i $N.img@@1048576 ::ARRANQUE.TXT $N.arr 2> /dev/null; iconv -f CP437 -t UTF-8 $N.arr > $N.arr8 2> /dev/null
if grep -q "tubería de interrupción (aparato 1, interfaz 0): [1-9][0-9]* informes, 0 fallos" $N.arr8; then ok "$N: el diagnóstico de la tubería, en ARRANQUE.TXT ($(grep -c 'tubería de interrupción' $N.arr8) veces)"; else mal "$N: el diagnóstico de la tubería"; fi
grep -m2 "tubería de interrupción" $N.arr8 | cut -c1-330
if serie $N | grep -a -A2 'echo ' | grep -qxF 'ñ\@ Ñ'; then ok "$N: TECLADO ESPAÑOL (ñ, \\ y @) por el teclado USB"; else mal "$N: el teclado español"; fi
}
echo "-- 8. El intérprete de órdenes de la memoria y el teclado español, por un teclado USB en la OHCI (la lista periódica) --"
prueba_teclado teclado cdusb2-p.iso
N=teclado
mira $N "entendido 1; identificador 1; modificadores en el octeto 1; teclas desde el 3, 6; informe de 9 octetos" "el analizador, con un receptor con identificador"
mira $N "da modificadores 02 y teclas 04 00" "su informe, bien pasado"
mira $N "se deja pasar: EE" "el informe de multimedia no se toma por teclas"
mira teclado "los teclados y los ratones, como Windows" "el modo de Windows, dicho"
if grep -q "las luces, puestas ya en marcha: 0[0-7]h" teclado.arr8; then ok "teclado: las luces, a los 2 s y aceptadas"; else mal "teclado: las luces de después"; fi
if grep -q "se le pregunta cada 8 tramas" teclado.arr8; then ok "teclado: se le pregunta cada 8 tramas (su bInterval; QEMU dice 10 ms)"; else mal "teclado: el ritmo ($(grep -o 'se le pregunta cada [0-9]* tramas' teclado.arr8 | head -1))"; fi
if grep -q "descriptor de configuración de lo del puerto" teclado.arr8 && grep -q "descriptor de aparato de lo del puerto" teclado.arr8; then ok "teclado: los descriptores de aparato y de configuración, en ARRANQUE.TXT"; else mal "teclado: faltan los descriptores en ARRANQUE.TXT"; fi
if grep -q "luces 0[0-7]" teclado.arr8; then ok "teclado: las luces, puestas después ($(grep -o 'luces [0-9A-F]*' teclado.arr8 | sort | uniq -c | tr '\n' ' '))"; else mal "teclado: las luces no se han puesto"; fi
echo "-- 9. El ratón USB (con el teclado y la memoria) en el escritorio: se mueve la flecha --"
cp --sparse=always mem.img raton.img
setsid bash $AQUI/q.sh raton 120 -device pci-ohci,id=o -drive if=none,id=m,file=raton.img,format=raw -device usb-storage,bus=o.0,drive=m -device usb-kbd,bus=o.0 -device usb-mouse,bus=o.0 &
Q=$!
for i in $(seq 1 90); do grep -aq "escritorio: en marcha" raton.sal 2> /dev/null && break; sleep 1; done
sleep 6
python3 -I $AQUI/mon.py raton.mon "mouse_move 60 40" espera:0.5 "mouse_move 60 40" espera:0.5 "mouse_move -30 20" espera:6 "mouse_move 20 20" espera:0.5 "mouse_move 20 -20" espera:14 quit > /dev/null 2>&1
wait $Q 2> /dev/null
mcopy -n -i raton.img@@1048576 ::ARRANQUE.TXT raton.arr 2> /dev/null; iconv -f CP437 -t UTF-8 raton.arr > raton.arr8 2> /dev/null
if grep -q "informe de un ratón" raton.arr8; then ok "raton: llegan los informes del ratón USB ($(grep -c 'informe de un ratón' raton.arr8))"; else mal "raton: no llegan informes del ratón"; fi
grep -m1 "ratón (aparato" raton.arr8 | cut -c1-200
} 2>&1 | tee RESULTADO.txt
