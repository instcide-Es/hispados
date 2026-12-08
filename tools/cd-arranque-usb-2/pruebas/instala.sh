#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# instala.sh: la prueba del INSTALADOR del CD y del NÚCLEO DE PRUEBAS, en QEMU
# (sin pantalla), imitando al TravelMate: un disco IDE con una sola partición
# NTFS que lo ocupa entero («el Windows XP»), el CD en el IDE secundario.
#  1. el instalador, SIN LETRAS: INTRO, flechas y nada más. La primera
#     confirmación, con INTRO a secas, NO borra; con flecha abajo e INTRO dos
#     veces, sí. Se instala y se reinicia.
#  2. arranca del disco (sin CD ni memoria): el escritorio, con C: del sistema.
#  3. una memoria USB con \PRUEBA\NUCLEO.BIN: se copia sola a C:\PRUEBA.
#  4. en el menú de arranque del disco, flecha abajo e INTRO: arranca el
#     núcleo de pruebas; y sin tocar nada, el de siempre.
# En pruebas/trabajo: cdusb2.iso. Deja INSTALA.txt.
set -u
AQUI=$(dirname "$(readlink -f "$0")")
cd $AQUI/trabajo
M="python3 -I $AQUI/mon.py"
serie() { tr -d '\r' < $1.sal | iconv -f CP437 -t UTF-8 2> /dev/null; }
ok() { echo "BIEN  $1"; }
mal() { echo "MAL   $1"; }
espera() {    # NOMBRE TEXTO SEGUNDOS [VECES]: espera a que salga TEXTO por la serie (VECES veces)
  local i
  for i in $(seq 1 $(($3 * 2))); do [ "$(grep -a -c -F "$2" $1.sal 2> /dev/null || echo 0)" -ge ${4:-1} ] 2> /dev/null && return 0; sleep 0.5; done
  return 1
}
tecla() { $M $1.mon "sendkey $2" > /dev/null 2>&1; sleep 0.4; }
{
echo "== El instalador del CD y el núcleo de pruebas ($(date '+%d/%m/%Y %H:%M')) =="
# el disco: 2 GB, una partición de la clase 07 (NTFS) que lo ocupa entero
rm -f disco.img; truncate -s 2G disco.img
python3 -I - disco.img <<'PY'
import struct, sys
f = open(sys.argv[1], 'r+b'); n = 2 * 1024 * 1024 * 2
mbr = bytearray(512)
mbr[446:462] = struct.pack('<BBBBBBBBII', 0x80, 1, 1, 0, 7, 254, 255, 255, 63, n - 63)
mbr[510:512] = b'\x55\xaa'
f.write(mbr); f.seek(63 * 512 + 3); f.write(b'NTFS    '); f.close()
PY
echo "-- 1. el instalador, sin letras --"
N=inst
rm -f $N.sal $N.mon
( cd $AQUI/trabajo; exec setsid timeout 900 nice qemu-system-i386 -display none -M pc -cpu pentium3 -m 256 \
  -drive file=disco.img,format=raw,if=ide,index=0 -drive file=${CD:-cdusb2.iso},media=cdrom,if=ide,index=2,readonly=on -boot d \
  -netdev user,id=n0 -device rtl8139,netdev=n0 -serial file:$N.sal -monitor unix:$N.mon,server,nowait > $N.qemu 2>&1 ) &
Q=$!
sleep 5
for k in $(seq 1 15); do $M $N.mon "sendkey down" > /dev/null 2>&1; done
$M $N.mon "sendkey ret" > /dev/null 2>&1
if espera $N "instalar: bienvenida" 120; then ok "el instalador arranca del CD (sin memoria USB)"; else mal "el instalador no arranca"; fi
sleep 1; tecla $N ret
espera $N "instalar: elegir disco" 30 && { sleep 1; tecla $N ret; }
espera $N "instalar: elegir sitio" 30 && { sleep 1; tecla $N ret; }
if espera $N "instalar: confirmar borrar (1)" 30; then ok "pide confirmar antes de borrar"; else mal "no llega a la confirmación"; fi
$M $N.mon "screendump inst-confirma.ppm" > /dev/null 2>&1
sleep 1; tecla $N ret                       # INTRO a secas: NO borra
if espera $N "instalar: no se borra" 20; then ok "con INTRO a secas NO se borra (el «no» es el elegido)"; else mal "INTRO a secas no vuelve"; fi
if cmp -s <(head -c 512 disco.img | tail -c 66) <(python3 -I -c "import sys,struct;sys.stdout.buffer.write(struct.pack('<BBBBBBBBII',0x80,1,1,0,7,254,255,255,63,2*1024*1024*2-63)+bytes(48)+b'\x55\xaa')"); then ok "el disco, sin tocar todavía"; else mal "el disco ha cambiado antes de confirmar"; fi
espera $N "instalar: elegir sitio" 30 2 && { sleep 1; tecla $N ret; }
espera $N "instalar: confirmar borrar (1)" 30 2 && { sleep 1; tecla $N down; tecla $N ret; }
if espera $N "instalar: confirmar borrar (2)" 30; then ok "la segunda confirmación (flecha abajo e INTRO, sin letras)"; else mal "no llega la segunda confirmación"; fi
sleep 1; tecla $N down; tecla $N ret
espera $N "instalar: todo listo" 30 && { sleep 1; tecla $N ret; }
if espera $N "instalar: terminado" 600; then ok "instalado ($(serie $N | grep -c 'instalar:') líneas del instalador)"; else mal "la instalación no termina"; serie $N | grep "instalar:" | tail -n 5; fi
$M $N.mon "screendump inst-fin.ppm" > /dev/null 2>&1
sleep 1; tecla $N ret; sleep 3
$M $N.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
for f in inst-confirma inst-fin; do convert $f.ppm $f.png 2> /dev/null; rm -f $f.ppm; done
# lo instalado: la partición FAT32 nueva y lo que hay
INI=$(python3 -I -c "import sys,struct;d=open(sys.argv[1],'rb').read(512);print(struct.unpack_from('<I',d,446+8)[0]*512)" disco.img)
if mdir -i disco.img@@$INI ::HISPA/NUCLEO.BIN > /dev/null 2>&1 && mdir -i disco.img@@$INI ::PRUEBA/PRUEBA.TXT > /dev/null 2>&1; then ok "en el disco: \\HISPA\\NUCLEO.BIN y la carpeta \\PRUEBA"; else mal "falta \\HISPA\\NUCLEO.BIN o \\PRUEBA en el disco"; fi
mcopy -n -i disco.img@@$INI ::HISPA/GRUB.CFG grub-disco.cfg 2> /dev/null
if grep -q "NUCLEO DE PRUEBAS" grub-disco.cfg && grep -q "hidwindows sondaohci" grub-disco.cfg; then ok "el menú del disco: la entrada del núcleo de pruebas y el USB nuevo"; else mal "el menú del disco"; fi
arranca_disco() {    # NOMBRE SEGUNDOS [ARGS]: QEMU del disco (sin CD)
  local n=$1 t=$2; shift 2
  rm -f $n.sal $n.mon
  ( exec setsid timeout $t nice qemu-system-i386 -display none -M pc -cpu pentium3 -m 256 \
    -drive file=disco.img,format=raw,if=ide,index=0 -boot c -netdev user,id=n0 -device rtl8139,netdev=n0 \
    -serial file:$n.sal -monitor unix:$n.mon,server,nowait "$@" > $n.qemu 2>&1 ) &
  Q=$!
}
echo "-- 2. arranca del disco, sin CD ni memoria --"
arranca_disco d1 150
if espera d1 "escritorio: en marcha" 120; then ok "del disco, el escritorio"; else mal "del disco no llega al escritorio"; fi
serie d1 | grep -a "cargador:\|unidades:" | cut -c1-200
serie d1 | grep -q "asistente: el primer arranque" && ok "es el sistema instalado (sale el asistente del primer arranque)" || mal "no sale el asistente del primer arranque"
sleep 6; $M d1.mon "screendump d1.ppm" quit > /dev/null 2>&1; wait $Q 2> /dev/null; convert d1.ppm d1.png 2> /dev/null; rm -f d1.ppm
echo "-- 3. una memoria USB con \\PRUEBA\\NUCLEO.BIN: se copia sola al disco --"
# (una memoria como las de verdad: tabla de particiones y una FAT16 desde 1 MiB)
rm -f prueba-usb.img; truncate -s 64M prueba-usb.img
python3 -I - prueba-usb.img <<'PY'
import struct, sys
f = open(sys.argv[1], 'r+b'); mbr = bytearray(512)
mbr[446:462] = struct.pack('<BBBBBBBBII', 0x80, 0x20, 0x21, 0, 0x0E, 0xFE, 0xFF, 0xFF, 2048, 64 * 2048 - 2048)
mbr[510:512] = b'\x55\xaa'; f.write(mbr); f.close()
PY
mformat -i prueba-usb.img@@1048576 -v PRUEBA ::
mmd -i prueba-usb.img@@1048576 ::PRUEBA
rm -f nucleo-prueba.bin; xorriso -osirrox on -indev ${CD:-cdusb2.iso} -extract /ESCRIT8.BIN nucleo-prueba.bin > /dev/null 2>&1; chmod u+w nucleo-prueba.bin
printf 'DE-PRUEBAS' >> nucleo-prueba.bin          # (distinto del instalado)
mcopy -i prueba-usb.img@@1048576 nucleo-prueba.bin ::PRUEBA/NUCLEO.BIN
arranca_disco d2 200 -device pci-ohci,id=o -drive if=none,id=m,file=prueba-usb.img,format=raw -device usb-storage,bus=o.0,drive=m
if espera d2 "prueba: el núcleo de pruebas de" 150; then ok "el núcleo de pruebas, copiado solo de la memoria"; else mal "no se copia el núcleo de pruebas"; fi
serie d2 | grep -a "prueba:" | cut -c1-200
sleep 5; $M d2.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
mcopy -n -i disco.img@@$INI ::PRUEBA/NUCLEO.BIN nucleo-en-disco.bin 2> /dev/null
if cmp -s nucleo-en-disco.bin nucleo-prueba.bin; then ok "C:\\PRUEBA\\NUCLEO.BIN es el de la memoria"; else mal "C:\\PRUEBA\\NUCLEO.BIN no es el de la memoria"; fi
echo "-- 4. el menú del disco: flecha abajo e INTRO = el núcleo de pruebas; sin tocar nada, el de siempre --"
arranca_disco d3 150
sleep 3; $M d3.mon "sendkey down" "sendkey ret" > /dev/null 2>&1
if espera d3 "escritorio: en marcha" 120 && serie d3 | grep -q "cargador: .*nucleodepruebas"; then ok "con flecha abajo e INTRO arranca el núcleo de pruebas"; else mal "no arranca el núcleo de pruebas ($(serie d3 | grep -o 'cargador: .*' | head -1))"; fi
$M d3.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
arranca_disco d4 150
if espera d4 "escritorio: en marcha" 120 && ! serie d4 | grep -q "nucleodepruebas"; then ok "sin tocar nada arranca el de siempre"; else mal "sin tocar nada no arranca el de siempre ($(serie d4 | grep -o 'cargador: .*' | head -1))"; fi
$M d4.mon quit > /dev/null 2>&1; wait $Q 2> /dev/null
} 2>&1 | tee INSTALA.txt
