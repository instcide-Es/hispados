#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# todas2.sh ISO: imágenes de disquete con MEMDISK, dos memorias a la vez, la
# memoria del TravelMate (desde-cd.cfg) y la velocidad del USB 1.1 (la
# memoria limitada a 1 MB/s y a 0,5 MB/s con el «throttling» de QEMU)
set -u
cd ~/cd-usb
ISO=$1
R=resumen2.txt; : > $R
B="-machine pc,i8042=off -cpu pentium3 -m 256 -nic user,model=rtl8139 -drive file=$ISO,media=cdrom,if=ide,index=2 -boot order=d,strict=on -device pci-ohci,id=ohci -device usb-kbd,bus=ohci.0"
foto() { python3 -I mon.py $1.mon "screendump $2.ppm" espera:1 > /dev/null; convert $2.ppm $2.png; rm -f $2.ppm; }
# 1) solo la memoria con \ARRANQUE\HISPADOS.IMG: el menú y la imagen con MEMDISK
cp img-dos.img uD.img
setsid bash q.sh imgdos 120 $B -drive if=none,id=d,file=uD.img,format=raw -device usb-storage,bus=ohci.0,drive=d &
for i in $(seq 1 40); do grep -aq "Volver a buscar" imgdos.sal 2>/dev/null && break; sleep 1; done
sleep 2; foto imgdos imgdos-menu
python3 -I mon.py imgdos.mon "sendkey ret" > /dev/null
sleep 25; foto imgdos imgdos-dos
python3 -I mon.py imgdos.mon "quit" > /dev/null 2>&1; sleep 2
{ echo "== imgdos"; tr -d '\r' < imgdos.sal | sed 's/\x1b\[[0-9;?]*[a-zA-Z]//g' | grep -a "Arrancar la imagen\|Cargando\|error" | head -5; } >> $R
# 2) las dos memorias a la vez: el menú para elegir
cp tm-usb.img uT.img; cp img-dos.img uD.img
setsid bash q.sh dos 90 $B -drive if=none,id=t,file=uT.img,format=raw -device usb-storage,bus=ohci.0,drive=t -drive if=none,id=d,file=uD.img,format=raw -device usb-storage,bus=ohci.0,drive=d &
for i in $(seq 1 40); do grep -aq "Volver a buscar" dos.sal 2>/dev/null && break; sleep 1; done
sleep 2; foto dos dos-menu
python3 -I mon.py dos.mon "sendkey ret" > /dev/null
for i in $(seq 1 30); do grep -aq "arrancado desde el CD" dos.sal 2>/dev/null && break; sleep 1; done
sleep 2; foto dos dos-tm
python3 -I mon.py dos.mon "quit" > /dev/null 2>&1; sleep 2
{ echo "== dos memorias"; grep -aq "arrancado desde el CD" dos.sal && echo "   elegida la del TravelMate: su desde-cd.cfg, BIEN" || echo "   MAL"; } >> $R
# 3) la memoria del TravelMate a 1 MB/s y a 0,5 MB/s (USB 1.1 de verdad: ~1 MB/s como mucho)
for v in 1048576 524288; do
  cp tm-usb.img uT.img
  bash prueba.sh lento$v 400 $B -drive if=none,id=t,file=uT.img,format=raw,throttling.bps-total=$v -device usb-storage,bus=ohci.0,drive=t > lento$v.tiempos 2>&1
  { echo "== memoria a $v octetos/s"; cat lento$v.tiempos; tr -d '\r' < lento$v.sal | iconv -f cp437 -t utf-8 2>/dev/null | grep -a "^unidades:\|línea del cargador" | head -2; MTOOLS_SKIP_CHECK=1 mdir -i uT.img@@1M ::/ARRANQUE.TXT 2>/dev/null | grep -i arranque; } >> $R
done
echo FIN >> $R
