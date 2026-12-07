#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# todas.sh ISO: todas las pruebas del CD «Arranque desde USB» en QEMU, como el
# TravelMate 632XV: SeaBIOS arrancando SOLO del CD (order=d, strict), el CD en
# el IDE secundario, 256 MB, Pentium III (QEMU no tiene Pentium 4 de 32 bits),
# RTL8139 y sin teclado PS/2 cuando hace falta. Resultado en resumen.txt
set -u
cd ~/cd-usb
ISO=$1
R=resumen.txt; : > $R
B="-machine pc -cpu pentium3 -m 256 -nic user,model=rtl8139 -drive file=$ISO,media=cdrom,if=ide,index=2 -boot order=d,strict=on"
U="-drive if=none,id=u,file=uP.img,format=raw"
nueva() { cp hispa-pentium-0.8.19-usb.img uP.img; }
resul() { # NOMBRE
  local n=$1
  echo "== $n" >> $R
  cat $n.tiempos >> $R 2>/dev/null
  tr -d '\r' < $n.sal | iconv -f cp437 -t utf-8 2>/dev/null | grep -a "^unidades:\|línea del cargador\|^usb: controladora\|^usb: [0-9] teclado" | head -5 >> $R
  MTOOLS_SKIP_CHECK=1 mdir -i uP.img@@1M ::/ARRANQUE.TXT 2>/dev/null | grep -i arranque >> $R || echo "(ARRANQUE.TXT no escrito en la memoria)" >> $R
}
# B) UHCI
nueva; bash prueba.sh uhci 200 $B -device piix3-usb-uhci,id=uh $U -device usb-storage,bus=uh.0,drive=u > uhci.tiempos 2>&1; resul uhci
# C) la memoria detrás de un concentrador (hub) en la OHCI
nueva; bash prueba.sh hub 200 $B -device pci-ohci,id=ohci -device usb-hub,bus=ohci.0,port=1 $U -device usb-storage,bus=ohci.0,port=1.1,drive=u > hub.tiempos 2>&1; resul hub
# D) EHCI (USB 2.0)
nueva; bash prueba.sh ehci 200 $B -device usb-ehci,id=eh $U -device usb-storage,bus=eh.0,drive=u > ehci.tiempos 2>&1; resul ehci
# E) sin memoria al arrancar; se enchufa en el menú «no encontrada» y «Volver a buscar»
nueva
DEJAR=1 setsid bash q.sh caliente 220 $B -machine pc,i8042=off -device pci-ohci,id=ohci -device usb-kbd,bus=ohci.0 $U &
for i in $(seq 1 60); do grep -aq "No se ha encontrado" caliente.sal 2>/dev/null && break; sleep 1; done
python3 -I mon.py caliente.mon "screendump caliente-no.ppm" espera:1 "device_add usb-storage,bus=ohci.0,drive=u,id=memo" espera:3 "sendkey ret" > /dev/null
t0=$(date +%s)
for i in $(seq 1 150); do grep -aq "escritorio: en marcha" caliente.sal 2>/dev/null && break; sleep 1; done
echo "   enchufada y «Volver a buscar»: al escritorio en $(( $(date +%s) - t0 )) s" > caliente.tiempos
grep -aq "escritorio: en marcha" caliente.sal || echo "   NO LLEGA al escritorio" >> caliente.tiempos
python3 -I mon.py caliente.mon quit > /dev/null 2>&1; sleep 2
convert caliente-no.ppm caliente-no.png 2>/dev/null; rm -f caliente-no.ppm
resul caliente
# F) ESC al principio: el disco duro por la BIOS (el disco: una copia de la memoria, con su GRUB en el MBR)
cp hispa-pentium-0.8.19-usb.img disco.img
setsid bash q.sh escbios 120 $B -drive file=disco.img,format=raw,if=ide,index=0 &
for i in $(seq 1 30); do grep -aq "Pulse ESC" escbios.sal 2>/dev/null && break; sleep 0.5; done
python3 -I mon.py escbios.mon "sendkey esc" espera:2 "screendump escbios-menu.ppm" "sendkey down" "sendkey ret" > /dev/null
for i in $(seq 1 60); do grep -aq "Hispa-Pentium (semilla)" escbios.sal 2>/dev/null && break; sleep 1; done
{ echo "== escbios (ESC y «Arrancar del disco duro (por la BIOS)»)"; grep -aq "Hispa-Pentium (semilla)" escbios.sal && echo "   arranca el GRUB del disco y su Hispa: BIEN" || echo "   NO arranca del disco"; grep -ac "Poniendo en marcha el USB" escbios.sal | sed 's/^/   veces que toca el USB: /'; } >> $R
python3 -I mon.py escbios.mon quit > /dev/null 2>&1; sleep 2
convert escbios-menu.ppm escbios-menu.png 2>/dev/null; rm -f escbios-menu.ppm
# G) sin memoria: «Arrancar del disco duro» con el USB ya en marcha (controlador IDE de GRUB)
cp hispa-pentium-0.8.19-usb.img disco.img
setsid bash q.sh nativo 150 $B -drive file=disco.img,format=raw,if=ide,index=0 -device pci-ohci,id=ohci &
for i in $(seq 1 60); do grep -aq "No se ha encontrado" nativo.sal 2>/dev/null && break; sleep 1; done
python3 -I mon.py nativo.mon "sendkey down" "sendkey down" "sendkey ret" > /dev/null
for i in $(seq 1 60); do grep -aq "Hispa-Pentium (semilla)" nativo.sal 2>/dev/null && break; sleep 1; done
{ echo "== nativo (sin memoria, «Arrancar del disco duro» por el IDE de GRUB)"; grep -aq "Hispa-Pentium (semilla)" nativo.sal && echo "   arranca el GRUB del disco y su Hispa: BIEN" || { echo "   NO arranca del disco:"; tr -d '\r' < nativo.sal | sed 's/\x1b\[[0-9;?]*[a-zA-Z]//g' | grep -a "disco\|error" | tail -5; }; } >> $R
python3 -I mon.py nativo.mon quit > /dev/null 2>&1; sleep 2
echo FIN >> $R
