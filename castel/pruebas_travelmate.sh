# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_travelmate.sh - (TRAVELMATE) la parte de pruebas.sh del Acer
# TravelMate 632XV (SOLO=travelmate), que lee este archivo («.»): la
# función parte_travelmate, con los ayudantes de pruebas.sh (ok, ko, mira,
# sano, saca) y sus carpetas ($AQUI, $P, $G). Se puede correr sola: bash
# castel/pruebas_travelmate.sh (hace lo mismo; con CACHE_NUCLEO=carpeta, el
# núcleo compilado se guarda ahí).
#
# Su hardware: dos USB OHCI ALi M5237 (sin USB 2.0), el sonido ALi M5451,
# el CardBus O2Micro OZ6933 y la RTL8139. QEMU tiene la OHCI (pci-ohci, la
# «Apple USB Controller» 106B:003F, la de VirtualBox) pero no el M5451 ni un
# puente CardBus, así que esos se prueban en el anfitrión con el aparato
# imitado:
#   1. OHCI (ohci.cas), sin teclado ni ratón PS/2: el teclado USB (el
#      español: ñ, \ y @) y una memoria USB (leer, escribir, «escribe», y
#      fsck.fat la da por sana);
#   2. OHCI: detrás de un concentrador (teclado, ratón y memoria), y la
#      tableta de QEMU (usb-tablet);
#   3. OHCI en caliente: una memoria que se enchufa (E:) y se lee, y se
#      quita; un teclado que se enchufa y teclea;
#   4. un EHCI con sus compañeras OHCI (como los de NVIDIA, SiS y AMD): el
#      teclado de USB 1.1, cedido a la OHCI; la memoria, por el EHCI;
#   5. OHCI con «usbasinc» (usbalm.cas recibe a granel sin esperar: el
#      camino de la red por el móvil): copiar y comparar;
#   6. el traspaso desde la BIOS: con «usbprueba=smm», como si la BIOS la
#      tuviera por SMM y no la soltara (QEMU no imita la SMM): se le quita y
#      el teclado va; con «usbprueba=paro», parada justo después de ponerla
#      en marcha: se pone en marcha otra vez y el teclado va;
#   7. el informe de dispositivos (DISPOSIT.BIN): la OHCI, «[OK]» con ohci.cas;
#   8. el sonido ALi M5451 (sonido/ali5451.c) en el anfitrión
#      (sonido/prueba_ali.c, con ASan);
#  10. arrancado del CD (la unidad del sistema en la memoria, M:) con
#      «registro escritura=usb» (la entrada del CD de pruebas): ARRANQUE.TXT
#      va a la memoria USB;
#   9. el CardBus (cardbus.cas): con «cardbusprueba», un O2Micro OZ6933 de
#      mentira (pci.cas: dos zócalos en 00:1E, los registros en la RAM) con
#      una Atheros AR5416 CardBus (168C:0023) en el zócalo 0: los buses, las
#      ventanas, la corriente a 3,3 V, el reinicio soltado y la zona de la
#      tarjeta dentro de la ventana; el zócalo 1, vacío; en el informe de
#      dispositivos, el puente con cardbus.cas y la tarjeta en su bus; y con
#      «sincardbus», ni se toca. (AUDITORÍA) La corriente, con cuidado: Vcc y
#      Vpp a 3,3 V (control 33h) y nunca más; una de 16 bits («=16»), una
#      «CardBus de 5 V» («=5v»), una cuya corriente no queda bien («=mala») y
#      una que no contesta en su bus («=muda») acaban todas sin corriente
#      (control 00h); la ventana de puertos, cerrada si la tarjeta no tiene
#      puertos, y abierta si los tiene («=es»);
#  11. (AUDITORÍA) OHCI en caliente, lo que faltaba: el teclado con el que se
#      teclea se quita y se vuelve a poner (y sigue tecleando: ñ, \ y @); un
#      concentrador que se enchufa, con una memoria detrás, y se quita entero.
#  12. (TRAVELMATE-2) el informe de dispositivos con un lector de CD en el
#      canal secundario del IDE, un disco en el primario y una memoria USB:
#      el lector, de atapi.cas y colgando de la controladora IDE, con su
#      tamaño en sectores de 2048; la controladora, con sus dos canales y los
#      puertos de siempre (1F0h, 3F6h, 170h, 376h).
#  30. (TRAVELMATE-2) las tarjetas PC Card ATA de 16 bits (pccard.cas: la CF
#      con su adaptador): con «cardbusprueba=ata», una CF de mentira (su CIS
#      en una página de la RAM, su disco uno de QEMU en FCF0h): la corriente
#      (3,3 V; 5 V solo la que es solo de 5 V; nunca 12 V), el CIS, el COR,
#      los registros ExCA, y el disco: se lee, se escribe con «escritura» y
#      queda sano; y lo que no: una de red, una de 5 V en un zócalo que no
#      los da, la corriente que no queda bien, el disco que no contesta y
#      «sinpccard16» acaban sin corriente y sin disco. (3C589, 380XD) Y con
#      «escritura=usb» la tarjeta de disco se escribe (como una memoria USB).
#  31. (3C589) la 3Com EtherLink III de PC Card (3C589D, la del ThinkPad
#      380XD), con «cardbusprueba=3c589»: cardbus.cas la configura, RED.BIN
#      la lleva (rel3.cas) y sus puertos los imita rel3sim.cas, con la e1000
#      de QEMU de cable: DHCP, IPCONFIG, PING, DESCARGAR y 0 avisos del modelo.
parte_travelmate() {
echo "== Hispa-Pentium: el Acer TravelMate 632XV (OHCI, ALi M5451, CardBus O2Micro) =="
local X=$P/travelmate N=$AQUI/nucleo32 S K BIN
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $N/semilla.cas -o $X/semilla.asm > $X/cc.txt 2>&1 && nice nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN \
  || { ko "el núcleo no compila: $(tail -n 2 $X/cc.txt)"; return; }
BIN=$X/SEMILLA.BIN
[ -f $P/d16.img ] || $N/disco.sh $P/d16.img 16 > $X/disco16.txt 2>&1
# ---- 1. el teclado y una memoria por la OHCI ----
cp $P/d16.img $X/o.img
ESCRIBE=1 MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes escritura" \
  QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -drive id=mu,file=$X/o.img,format=raw,if=none -device usb-storage,bus=o.0,port=2,drive=mu" \
  nice $N/probar.sh $BIN "" "copy textos\\largo.txt copia.txt" "echo El pingüino de la señora: ñ\\@ > a.txt" "type a.txt" escribe ":hasta 180 1 todo queda como estaba" ":pausa 1" salir disco apagar > $X/o.sal 2>&1
tr -d '\r' < $X/o.sal > $X/o.txt; S=$X/o.txt
mira "OHCI: la controladora (sin teclado ni ratón PS/2), tomada a la BIOS, y lo enchufado: el teclado y la memoria, a velocidad plena" \
  "^usb: controladora OHCI 106B:003F, 3 puertos; revisión 1\.0, registros en [0-9A-F]*h, IRQ [0-9]* (sin interrupciones: se mira); la usaba la BIOS (sin SMM)" \
  "; páginas en [0-9A-F]*h; HcRhDescriptorA [0-9A-F]*03h, puertos: 00000[01]03h 00000[01]03h 00000[01]00h$" \
  "velocidad plena, en el puerto 1 (OHCI); teclado$" "velocidad plena, en el puerto 2 (OHCI); almacenamiento$" "^usb: 1 teclado, 0 ratones, 1 memoria\.$"
mira "OHCI: el teclado USB, el español (ñ, \\ y @)" "^X:.>echo El pingüino de la señora: ñ\\\\@ > a\.txt$" "^El pingüino de la señora: ñ\\\\@$"
mira "OHCI: la memoria se lee y se escribe (copiar, y «escribe»: leído de vuelta igual, sin perder clusters)" "^ *1 archivo(s) copiado(s)\.$" \
  "^escribir: leído de vuelta: 10000 octetos, 0 distintos" "^escribe: todo queda como estaba (los mismos clusters libres): cierto$" "^\[código 5\]"
saca $X/o.img TEXTOS/LARGO.TXT $X/largo.txt; saca $X/o.img COPIA.TXT $X/copia.txt; saca $X/o.img A.TXT $X/a.txt
if sano $X/o.img && cmp -s $X/largo.txt $X/copia.txt && [ "$(iconv -f CP437 -t UTF-8 $X/a.txt | tr -d '\r')" = 'El pingüino de la señora: ñ\@' ]; then
  ok "OHCI: la memoria queda sana (fsck.fat), con lo copiado igual que el original y lo tecleado con sus letras"
else ko "OHCI: la memoria no queda bien:"; sed 's/^/        /' $P/fsck.txt | head -6; fi
# ---- 2. detrás de un concentrador, y la tableta ----
ESCRIBE= MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes" \
  QEMU_MAS="-device pci-ohci,id=o -device usb-hub,bus=o.0,port=1 -device usb-kbd,bus=o.0,port=1.1 -device usb-mouse,bus=o.0,port=1.2 -drive id=mu,file=$P/d16.img,format=raw,if=none,snapshot=on -device usb-storage,bus=o.0,port=1.3,drive=mu -device usb-tablet,bus=o.0,port=2" \
  nice $N/probar.sh $BIN "" "type textos\\pirata.txt" "dir" salir apagar > $X/hub.sal 2>&1
tr -d '\r' < $X/hub.sal > $X/hub.txt; S=$X/hub.txt
mira "OHCI: un concentrador (se enciende y se enumera lo que cuelga: teclado, ratón y memoria) y la tableta en otro puerto" \
  "en el puerto 1 (OHCI): concentrador de 8 puertos$" "en el puerto 1 del concentrador 0; teclado$" "en el puerto 2 del concentrador 0; ratón$" \
  "en el puerto 3 del concentrador 0; almacenamiento$" "^usb: aparato [0-9]*, 0627:0001, velocidad plena, en el puerto 2 (OHCI)"
mira "OHCI: y detrás del concentrador se teclea y se lee la memoria" "^X:.>type textos.pirata.txt$" "^X:.>dir$" "^\[código 5\]"
# ---- 3. en caliente ----
cp $P/d16.img $X/cal.img
DISCO=$P/d16.img MODULOS= MAQUINA=pc ARRANQUE="ordenes" \
  QEMU_MAS="-device pci-ohci,id=o -drive id=mc,file=$X/cal.img,format=raw,if=none,snapshot=on" \
  nice $N/probar.sh $BIN "" ":pausa 2" ":monitor device_add usb-storage,id=m1,bus=o.0,port=2,drive=mc" ":hasta 20 1 Memoria USB conectada" ":pausa 1" "dir e:\\textos" \
  ":monitor device_del m1" ":hasta 20 1 se desenchufa" ":pausa 1" "dir e:" ":monitor device_add usb-kbd,id=k1,bus=o.0,port=3" ":hasta 20 1 teclado" ":pausa 1" salir apagar > $X/cal.sal 2>&1
tr -d '\r' < $X/cal.sal > $X/cal.txt; S=$X/cal.txt
mira "OHCI en caliente: una memoria que se enchufa sale como E: y se lee; se quita y E: ya no está; un teclado que se enchufa se ve" \
  "^usb: aviso: Memoria USB conectada: E:" "^ Directorio de E:.TEXTOS$" "se desenchufa" "usb: se enchufa el aparato [0-9]*, 0627:0001, velocidad plena, en el puerto 3 (OHCI); teclado$"
if grep -q "^ Directorio de E:.$" $S; then ko "OHCI en caliente: E: sigue estando después de quitar la memoria"; else ok "OHCI en caliente: tras quitarla, «dir e:» ya no la ve"; fi
# ---- 11. (AUDITORÍA) en caliente: el teclado se quita y se vuelve a poner; un concentrador entero ----
cp $P/d16.img $X/cal2.img
DISCO=$P/d16.img MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes" \
  QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,id=k0,bus=o.0,port=1 -drive id=mc,file=$X/cal2.img,format=raw,if=none,snapshot=on" \
  nice $N/probar.sh $BIN "" ":pausa 2" "echo antes: ñ\\@" ":pausa 1" ":monitor device_del k0" ":hasta 20 1 se desenchufa" ":pausa 2" \
  ":monitor device_add usb-kbd,id=k1,bus=o.0,port=1" ":hasta 20 1 se enchufa el aparato" ":pausa 2" "echo despues: ñ\\@" ":pausa 1" \
  ":monitor device_add usb-hub,id=h1,bus=o.0,port=2" ":hasta 20 1 concentrador" ":pausa 2" \
  ":monitor device_add usb-storage,id=m1,bus=o.0,port=2.1,drive=mc" ":hasta 20 1 Memoria USB conectada" ":pausa 1" "dir e:\\textos" \
  ":monitor device_del h1" ":hasta 20 2 se desenchufa" ":pausa 2" "dir e:" "echo al final: ñ\\@" salir apagar > $X/cal2.sal 2>&1
tr -d '\r' < $X/cal2.sal > $X/cal2.txt; S=$X/cal2.txt
mira "OHCI en caliente: el teclado con el que se teclea (sin PS/2) se quita y se vuelve a poner en el mismo puerto, y sigue tecleando (ñ, \\ y @)" \
  "^antes: ñ\\\\@$" "se desenchufa" "usb: se enchufa el aparato [0-9]*, 0627:0001, velocidad plena, en el puerto 1 (OHCI); teclado$" "^despues: ñ\\\\@$"
mira "OHCI en caliente: un concentrador que se enchufa, una memoria detrás (E:, se lee), y el concentrador se quita entero: el teclado sigue" \
  "en el puerto 2 (OHCI): concentrador de 8 puertos$" "^usb: aviso: Memoria USB conectada: E:" "^ Directorio de E:.TEXTOS$" "^al final: ñ\\\\@$" "^\[código 5\]"
if [ "$(grep -a -c "^ Directorio de E:" $S)" = 1 ]; then ok "OHCI en caliente: quitado el concentrador, E: ya no está"; else ko "OHCI en caliente: tras quitar el concentrador E: sigue (o no se llegó a ver)"; fi
# ---- 4. un EHCI con sus compañeras OHCI ----
cp $P/d16.img $X/comp.img
ESCRIBE=1 MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes escritura" \
  QEMU_MAS="-device ich9-usb-ehci1,id=e -device pci-ohci,id=c1,masterbus=e.0,firstport=0,num-ports=3 -device pci-ohci,id=c2,masterbus=e.0,firstport=3,num-ports=3 -device usb-kbd,bus=e.0,port=1,usb_version=1 -drive id=mu,file=$X/comp.img,format=raw,if=none -device usb-storage,bus=e.0,port=4,drive=mu" \
  nice $N/probar.sh $BIN "" "copy textos\\largo.txt copia.txt" "echo ñ\\@ compañera > b.txt" "type b.txt" salir disco apagar > $X/comp.sal 2>&1
tr -d '\r' < $X/comp.sal > $X/comp.txt; S=$X/comp.txt
mira "un EHCI con dos compañeras OHCI: el teclado (USB 1.1) se cede y va por la OHCI; la memoria, por el EHCI" \
  "^usb: controladora EHCI 8086:293A, 6 puertos (1 cedidos a las compañeras" "^usb: controladora OHCI 106B:003F, 3 puertos" "velocidad plena, en el puerto 1 (OHCI); teclado$" \
  "velocidad alta, en el puerto 4 (EHCI); almacenamiento$" "^ñ\\\\@ compañera$" "^ *1 archivo(s) copiado(s)\.$"
if sano $X/comp.img; then ok "y la memoria queda sana"; else ko "con el EHCI y sus compañeras OHCI la memoria no queda sana"; fi
# ---- 5. a granel sin esperar («usbasinc») ----
head -c 300000 /dev/urandom > $X/AZAR.BIN
rm -f $X/mem.img; mkfs.fat -C -F 16 -n MEMORIA $X/mem.img 16384 > /dev/null; mcopy -i $X/mem.img $X/AZAR.BIN ::AZAR.BIN
cp $P/d16.img $X/asi.img
ESCRIBE=1 DISCO=$X/asi.img ARRANQUE="ordenes usbasinc" MODULOS= QEMU_MAS="-device pci-ohci,id=o -drive if=none,id=mm,file=$X/mem.img,format=raw -device usb-storage,bus=o.0,drive=mm" \
  nice $N/probar.sh $BIN ":pausa 1" "copy e:\\azar.bin c:\\azar.bin" ":pausa 3" "copy c:\\azar.bin e:\\copia.bin" ":pausa 3" "dir e:" ":pausa 1" > $X/asi.sal 2>&1
if saca $X/asi.img AZAR.BIN $X/a1.bin && cmp -s $X/a1.bin $X/AZAR.BIN && saca $X/mem.img COPIA.BIN $X/a2.bin && cmp -s $X/a2.bin $X/AZAR.BIN && sano $X/mem.img; then
  ok "OHCI, recibir a granel sin esperar («usbasinc»): 300 K leídos y escritos, iguales, y la memoria sana"
else ko "OHCI con «usbasinc» no va:"; grep -a -i "usb\|copia" $X/asi.sal | head -8 | sed 's/^/        /'; fi
# ---- 6. el traspaso desde la BIOS, y una OHCI que se para ----
for pr in smm paro; do
  DISCO=$P/d16.img MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes usbprueba=$pr" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0" \
    nice $N/probar.sh $BIN "" ":pausa 8" "echo tecleado tras $pr: ñ\\@" salir apagar > $X/$pr.sal 2>&1
  tr -d '\r' < $X/$pr.sal > $X/$pr.txt; S=$X/$pr.txt
  if [ $pr = smm ]; then
    mira "OHCI «de la BIOS» que no la suelta (IR a 1 y OwnershipChangeRequest sin respuesta en 5 s): se le quita, y el teclado USB va" \
      "; era de la BIOS (SMM) y no la soltaba ([0-9]* ms esperando): se le ha quitado; HcControl de la BIOS 00000[13]..h" "^tecleado tras smm: ñ\\\\@$"
  else
    mira "OHCI que se para sola justo después de ponerla en marcha: se pone en marcha otra vez (y se dice), y el teclado USB va" \
      "^usb: la OHCI 0 se había parado (la primera vez: HcInterruptStatus [0-9A-F]*h, HcControl 000000C0h); puesta en marcha otra vez" "^tecleado tras paro: ñ\\\\@$"
  fi
done
# ---- 7. el informe de dispositivos ----
if python3 -I $AQUI/ccastel.py $N/udisposi.cas -o $X/udisposi.asm -I $N > /dev/null 2>&1 && nice nasm -f bin $X/udisposi.asm -o $X/DISPOSIT.BIN \
  && python3 -I $AQUI/ccastel.py $N/uordenes.cas -o $X/uordenes.asm -I $N > /dev/null 2>&1 && nice nasm -f bin $X/uordenes.asm -o $X/ORDENES.BIN; then
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0 -netdev user,id=n0 -device rtl8139,netdev=n0" \
    nice $N/probar.sh $BIN ":pausa 3" "disposit /informe" ":pausa 6" > $X/inf.sal 2>&1
  tr -d '\r' < $X/inf.sal > $X/inf.txt; S=$X/inf.txt
  mira "el informe de dispositivos: la OHCI, en marcha con ohci.cas y sus puertos; el teclado cuelga de ella" \
    "USB 1.1 (OHCI)  \[106B:003F\]$" "^       Controlador: ohci.cas (en el núcleo)$" "^       Detalle: USB 1.1 (OHCI), 3 puertos$" "^  \[OK\] QEMU USB Keyboard  \[0627:0001\]$"
else ko "DISPOSIT.BIN u ORDENES.BIN no compilan"; fi
# ---- 9. el CardBus, con el puente de mentira ----
if [ -f $X/DISPOSIT.BIN ]; then
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes cardbusprueba" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0" \
    nice $N/probar.sh $BIN ":pausa 3" "disposit /informe" ":pausa 6" > $X/cb.sal 2>&1
  tr -d '\r' < $X/cb.sal > $X/cb.txt; S=$X/cb.txt
  mira "CardBus: el O2Micro OZ6933 (zócalo 0): bus 1 y la ventana de memoria puestos aquí (la de puertos, cerrada: la tarjeta no tiene); la tarjeta a 3,3 V (Vcc y Vpp: control 33h), encendida y en su bus: la Atheros AR5416 (168C:0023), con su zona en la ventana" \
    "^cardbus: zócalo 0: O2Micro OZ6933 (1217:6933) en 00:1E\.0; registros en [0-9A-F]*h; bus 1, ventanas [0-9A-F]*h-[0-9A-F]*FFFh y puertos 0000h (puesto aquí 6h;" \
    "estado del zócalo 30000828h, control (la corriente) 33h: tarjeta CardBus a 3,3 V: 168C:0023, clase 020000h, 1 funciones; su zona, en [0-9A-F]*0000h$"
  mira "CardBus: el zócalo 1 (la función 1 del puente), vacío, en su propio bus, sin corriente y con las ventanas cerradas (no se abren sin tarjeta)" "^cardbus: zócalo 1: O2Micro OZ6933 (1217:6933) en 00:1E\.1; registros en [0-9A-F]*h; bus 2, ventanas 00000000h-00000000h y puertos 0000h (puesto aquí 2h; .*control (la corriente) 00h: vacío$"
  mira "CardBus: el informe de dispositivos: el puente, en marcha con cardbus.cas; y la tarjeta, como un aparato PCI más" \
    "\[1217:6933\]$" "^       Controlador: cardbus.cas (en el núcleo)$" "^       Detalle: bus 1: tarjeta CardBus 168C:0023$" "^       Detalle: zócalo vacío (bus 2)$" "\[168C:0023\]$"
  if [ "$(grep -a -c "\[168C:0023\]$" $S)" = 1 ]; then ok "CardBus: la tarjeta sale una sola vez (no tiene IDSEL y contesta en los 32 números de aparato de su bus: solo se mira el 0)"
  else ko "CardBus: la tarjeta sale $(grep -a -c "\[168C:0023\]$" $S) veces en el informe"; fi
  vent=$(sed -n 's/^cardbus: zócalo 0: .*ventanas \([0-9A-F]*\)h-\([0-9A-F]*\)h .*su zona, en \([0-9A-F]*\)h$/\1 \2 \3/p' $S)
  if [ -n "$vent" ] && python3 -I -c "import sys; b,f,z=(int(x,16) for x in sys.argv[1:]); sys.exit(0 if b <= z and z + 0x10000 <= f + 1 and z % 0x10000 == 0 and f - b + 1 == 0x400000 else 1)" $vent; then
    ok "CardBus: la ventana de memoria mide 4 MB y la zona de 64 K de la tarjeta cae dentro, alineada ($vent)"
  else ko "CardBus: la zona de la tarjeta no cae bien en la ventana: «$vent»"; fi
  # (AUDITORÍA) la corriente, con cuidado: lo que no es una CardBus de 3,3 V que contesta acaba sin corriente
  local v que
  for v in 16 5v mala muda; do
    MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes cardbusprueba=$v" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0" \
      nice $N/probar.sh $BIN ":pausa 4" "disposit /informe" ":pausa 6" > $X/cb$v.sal 2>&1
    tr -d '\r' < $X/cb$v.sal > $X/cb$v.txt; S=$X/cb$v.txt
    case $v in
      16) mira "CardBus, una tarjeta de 16 bits cuyo CIS no se lee (TRAVELMATE-2: ahora se enciende para leerlo): acaba sin corriente, y no se mira su bus" \
            "^cardbus: zócalo 0: .*estado del zócalo 30000418h, control (la corriente) 00h: tarjeta de 16 bits: su CIS no se lee (o no dice dónde se configura); apagada$" "^       Detalle: tarjeta de 16 bits: su CIS no se lee; apagada$" ;;
      5v) mira "CardBus, una «CardBus» que dice ser de 5 V (no las hay: el zócalo ha mirado mal): no se le dan 5 V" \
            "^cardbus: zócalo 0: .*estado del zócalo 30000428h, control (la corriente) 00h: tarjeta CardBus que no dice ser de 3,3 V: no se enciende" "^       Detalle: tarjeta CardBus que no es de 3,3 V: no se enciende$" ;;
      mala) mira "CardBus, la corriente no queda bien («Vcc mal», sin ciclo): se quita, el reinicio se queda puesto y no se mira su bus" \
            "^cardbus: zócalo 0: la corriente no queda bien (estado del zócalo 30000A20h): la tarjeta, apagada$" \
            "^cardbus: zócalo 0: .*control (la corriente) 00h: tarjeta CardBus: la corriente no queda bien; apagada$" "^       Detalle: tarjeta CardBus: la corriente no queda bien$" ;;
      muda) mira "CardBus, una tarjeta que no contesta en su bus: otra vez en reinicio y sin corriente" \
            "^cardbus: zócalo 0: .*control (la corriente) 00h: tarjeta CardBus a 3,3 V que no contesta en su bus$" "^       Detalle: bus 1: la tarjeta CardBus no contesta$" ;;
    esac
    if grep -a -q "\[168C:0023\]" $S; then ko "CardBus «$v»: la tarjeta sale en el informe (se ha mirado su bus)"; else ok "CardBus «$v»: la tarjeta no aparece como aparato PCI"; fi
  done
  # (AUDITORÍA) la ventana de puertos, solo si la tarjeta tiene una zona de puertos
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes cardbusprueba=es" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0" \
    nice $N/probar.sh $BIN ":pausa 4" "disposit /informe" ":pausa 6" > $X/cbes.sal 2>&1
  tr -d '\r' < $X/cbes.sal > $X/cbes.txt; S=$X/cbes.txt
  mira "CardBus, una tarjeta con una zona de puertos: entonces sí se abre la ventana de puertos (256, donde no hay nadie), y la tarjeta se monta" \
    "^cardbus: zócalo 0: la tarjeta tiene puertos: se le abre la ventana FD00h$" "y puertos FD00h (puesto aquí Eh;" "control (la corriente) 33h: tarjeta CardBus a 3,3 V: 168C:0023" "\[168C:0023\]$"
  MODULOS= ARRANQUE="ordenes cardbusprueba sincardbus" nice $N/probar.sh $BIN ":pausa 2" salir apagar > $X/sincb.sal 2>&1
  if ! grep -a -q "^cardbus:" $X/sincb.sal && grep -a -q "^\[código 5\]" $X/sincb.sal; then ok "CardBus: con «sincardbus» ni se toca"
  else ko "CardBus: con «sincardbus» se toca algo"; fi
fi
# ---- 10. arrancado del CD (la unidad del sistema, M:, en la memoria): ARRANQUE.TXT a la memoria USB ----
if [ -f $X/ORDENES.BIN ]; then
  rm -f $X/reg.img; mkfs.fat -C -F 16 -n REGISTRO $X/reg.img 16384 > /dev/null
  ESCRIBE=1 MODULOS=$X/ORDENES.BIN ARRANQUE="ordenes unidad=M registro escritura=usb" \
    QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -drive id=mr,file=$X/reg.img,format=raw,if=none -device usb-storage,bus=o.0,port=2,drive=mr" \
    nice $N/probar.sh $BIN ":pausa 4" "ver" ":pausa 2" salir apagar > $X/reg.sal 2>&1
  tr -d '\r' < $X/reg.sal > $X/reg.txt; S=$X/reg.txt
  mira "arrancado del CD (M:, en la memoria) con «registro escritura=usb»: ARRANQUE.TXT va a la memoria USB" "^arranque: la unidad del sistema está en la memoria (el CD): ARRANQUE.TXT, en la memoria USB [A-Z]:$"
  if saca $X/reg.img ARRANQUE.TXT $X/arr.txt && grep -a -q "usb: controladora OHCI 106B:003F" $X/arr.txt && sano $X/reg.img; then ok "y en la memoria está ARRANQUE.TXT (con la línea de la OHCI), y la memoria queda sana"
  else ko "ARRANQUE.TXT no ha llegado a la memoria USB"; fi
fi
# ==== (TRAVELMATE-2) lo del CD Pentium-2: lo que falló en el equipo de verdad con el Pentium-1 ====
# ---- 40. todo «de baja velocidad» (QEMU no tiene aparatos de baja velocidad: «usbprueba=baja») ----
cp $P/d16.img $X/baja.img
ESCRIBE=1 MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes escritura usbprueba=baja" \
  QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -device usb-mouse,bus=o.0,port=2 -drive id=mu,file=$X/baja.img,format=raw,if=none -device usb-storage,bus=o.0,port=3,drive=mu" \
  nice $N/probar.sh $BIN "" "echo baja: ñ\\@" salir apagar > $X/baja.sal 2>&1
tr -d '\r' < $X/baja.sal > $X/baja.txt; S=$X/baja.txt
mira "(TRAVELMATE-2) OHCI, todo tratado como de baja velocidad (el bit S del ED, el paquete de 8): se enumeran el teclado, el ratón y la memoria, y se teclea" \
  "velocidad baja, en el puerto 1 (OHCI); teclado$" "velocidad baja, en el puerto 2 (OHCI); ratón$" "velocidad baja, en el puerto 3 (OHCI); almacenamiento$" "^baja: ñ\\\\@$"
mira "(TRAVELMATE-2) el ratón USB va en el protocolo de informes, por su descriptor (como Windows y Linux), y el descriptor queda en el registro" \
  "^usb: ratón (aparato [0-9]*): en el protocolo de informes, por su descriptor (X en el bit [0-9]*, Y en el [0-9]*, de [0-9]* bits" "^usb: su descriptor de informe, [0-9]* octetos:$"
# ---- 41. las otras maneras de enumerar (las de los reintentos en las OHCI), a la primera ----
for pr in manera1 manera2; do
  cp $P/d16.img $X/$pr.img
  MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes usbprueba=$pr" \
    QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -device usb-mouse,bus=o.0,port=2 -drive id=mu,file=$X/$pr.img,format=raw,if=none,snapshot=on -device usb-storage,bus=o.0,port=3,drive=mu" \
    nice $N/probar.sh $BIN "" "echo $pr: ñ\\@" salir apagar > $X/$pr.sal 2>&1
  tr -d '\r' < $X/$pr.sal > $X/$pr.txt; S=$X/$pr.txt
  mira "(TRAVELMATE-2) OHCI, enumerar de la ${pr#manera}.ª manera (1: como Windows, el descriptor antes que la dirección y otro reinicio; 2: despacio): teclado, ratón y memoria, y se teclea" \
    "^usb: lo del puerto 1 se ha enumerado de la manera ${pr#manera} " "^usb: lo del puerto 3 se ha enumerado de la manera ${pr#manera} " \
    "velocidad plena, en el puerto 1 (OHCI); teclado$" "velocidad plena, en el puerto 2 (OHCI); ratón$" "velocidad plena, en el puerto 3 (OHCI); almacenamiento$" "^$pr: ñ\\\\@$"
done
# ---- 42. alguien vuelve a tocar la controladora (una BIOS que se cree la dueña): se ve y se le quita ----
MODULOS= MAQUINA=pc,i8042=off ARRANQUE="ordenes usbprueba=intrusa" \
  QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -drive id=mu,file=$P/d16.img,format=raw,if=none,snapshot=on -device usb-storage,bus=o.0,port=3,drive=mu" \
  nice $N/probar.sh $BIN "" "echo antes de la intrusa: ñ\\@" ":hasta 30 1 la ha vuelto a tocar alguien" ":pausa 2" "echo tras la intrusa: ñ\\@" "dir" salir apagar > $X/intrusa.sal 2>&1
tr -d '\r' < $X/intrusa.sal > $X/intrusa.txt; S=$X/intrusa.txt
mira "(TRAVELMATE-2) OHCI: si alguien le habilita avisos (la SMM de una BIOS que no la ha soltado de verdad), se apunta, se le quita otra vez y el teclado y la memoria siguen" \
  "usb: la OHCI 0 la ha vuelto a tocar alguien (¿la BIOS, por SMM?) 1 veces: se le quita otra vez\. La primera: HcControl [0-9A-F]*h, HcInterruptEnable 80000002h" \
  "^antes de la intrusa: ñ\\\\@$" "^tras la intrusa: ñ\\\\@$" "^ Directorio de X:"
# ---- 43. lo que no se deja enumerar: una ficha por puerto, con sus datos, en el registro y en el informe ----
if [ -f $X/DISPOSIT.BIN ]; then
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes usbprueba=falla" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -device usb-mouse,id=r1,bus=o.0,port=2" \
    nice $N/probar.sh $BIN ":pausa 3" ":monitor device_del r1" ":pausa 2" ":monitor device_add usb-mouse,id=r2,bus=o.0,port=2" ":hasta 30 1 no se deja enumerar\$" ":pausa 12" "disposit /informe" ":pausa 6" > $X/falla.sal 2>&1
  tr -d '\r' < $X/falla.sal > $X/falla.txt; S=$X/falla.txt
  mira "(TRAVELMATE-2) lo que no se deja enumerar queda en el registro con la controladora, las veces, la manera, el código y el puerto" \
    "^usb: lo que hay en el puerto 2 (velocidad plena) no se deja enumerar (paso 3) en la OHCI 0, [0-9]* veces (la última, de la manera 2); código [0-9]* (.*), HcRhPortStatus [0-9A-F]*h"
  # (0.8.19, con el INFORME-TODO) la ficha del puerto se quita cuando se queda vacío (device_del): cuentan solo los 3 intentos del ratón nuevo
  mira "(TRAVELMATE-2) y en el informe de dispositivos, UNA ficha (aunque se haya probado dos veces), con el puerto, la velocidad, el paso y las veces" \
    "^  \[X\]  Aparato USB que no se deja enumerar$" "^       Detalle: puerto 2 (OHCI 0), plena (12 Mbit/s): paso 3, 3 veces, cód\. [0-9]*, [0-9A-F]*h$"
  if [ "$(grep -a -c "^  \[X\]  Aparato USB que no se deja enumerar$" $S)" = 1 ]; then ok "(TRAVELMATE-2) una sola ficha para el puerto que falla (antes, una por intento, hasta 8)"
  else ko "(TRAVELMATE-2) el aparato que no se deja sale $(grep -a -c "^  \[X\]  Aparato USB que no se deja enumerar$" $S) veces en el informe"; fi
fi
# ---- 44. arrancado del CD, con un lector de CD en el canal secundario y la memoria USB que llega TARDE: ARRANQUE.TXT, a ella; y con letra normal ----
if [ -f $X/ORDENES.BIN ]; then
  rm -f $X/reg2.img; mkfs.fat -C -F 16 -n REGISTRO $X/reg2.img 16384 > /dev/null
  rm -f $X/cd.iso; mkdir -p $X/cdr; echo hola > $X/cdr/HOLA.TXT; xorriso -as mkisofs -quiet -o $X/cd.iso $X/cdr 2> /dev/null
  DISCO=$P/d16.img SOLO_LECTURA=1 ESCRIBE=1 MODULOS=$X/ORDENES.BIN ARRANQUE="ordenes unidad=M registro escritura=usb" \
    QEMU_MAS="-drive file=$X/cd.iso,if=ide,index=2,media=cdrom,readonly=on -device pci-ohci,id=o -device usb-kbd,bus=o.0,port=1 -drive id=mr,file=$X/reg2.img,format=raw,if=none" \
    nice $N/probar.sh $BIN ":pausa 6" ":monitor device_add usb-storage,id=m1,bus=o.0,port=2,drive=mr" ":hasta 20 1 Memoria USB conectada" ":pausa 4" "ver" "dir e:" ":pausa 2" salir apagar > $X/reg2.sal 2>&1
  tr -d '\r' < $X/reg2.sal > $X/reg2.txt; S=$X/reg2.txt
  mira "(TRAVELMATE-2) arrancado del CD sin memoria USB: se dice que ARRANQUE.TXT irá a la primera que llegue; llega, con letra normal (E:, tras el disco C: y el lector D:), y va a ella" \
    "^arranque: aún no hay dónde guardar ARRANQUE.TXT: irá a la primera memoria USB" "^usb: aviso: Memoria USB conectada: E:" \
    "^arranque: la unidad del sistema está en la memoria (el CD): ARRANQUE.TXT, en la memoria USB E:$" "^ARRANQUE TXT"
  if saca $X/reg2.img ARRANQUE.TXT $X/arr2.txt && grep -a -q "usb: controladora OHCI 106B:003F" $X/arr2.txt && grep -a -q "Memoria USB conectada: E:" $X/arr2.txt && sano $X/reg2.img; then
    ok "(TRAVELMATE-2) y en la memoria que llegó tarde está ARRANQUE.TXT entero (desde el principio hasta su propia llegada), y queda sana"
  else ko "(TRAVELMATE-2) ARRANQUE.TXT no ha llegado a la memoria USB que se enchufó después"; fi
fi
# ---- 45. INSTALAR: se sale con ESC y se confirma con INTRO, sin teclear letras (la S rota del TravelMate) ----
if [ -f $X/ORDENES.BIN ] && python3 -I $AQUI/ccastel.py $N/uinstala.cas -o $X/uinstala.asm -I $N > /dev/null 2>&1 && nice nasm -f bin $X/uinstala.asm -o $X/INSTALAR.BIN; then
  rm -f $X/blanco.img; truncate -s 100M $X/blanco.img; mkdir -p $X/cap
  CAPTURAS=$X/cap SATA=$X/blanco.img MODULOS=$X/INSTALAR.BIN,$X/ORDENES.BIN ARRANQUE="instalar unidad=M" \
    nice $N/probar.sh $BIN ":pausa 2" ":texto i1" ":tecla esc" ":pausa 1" ":texto i2" ":tecla esc" ":pausa 1" ":texto i3" ":tecla esc" ":pausa 1" ":tecla ret" ":pausa 2" > $X/inst.sal 2>&1
  if grep -q "F3 o ESC=Salir" $X/cap/i1.txt && grep -q "INTRO o S=Salir y reiniciar   ESC o N=Seguir con la instalación" $X/cap/i2.txt && grep -q "Bienvenido a la instalación" $X/cap/i3.txt \
     && [ "$(grep -a -c "instalar: bienvenida" $X/inst.sal)" = 2 ] && grep -a -q "instalar: se sale" $X/inst.sal && ! grep -q . <(tr -d '\0' < $X/blanco.img | head -c 1); then
    ok "(TRAVELMATE-2) INSTALAR: ESC en la bienvenida pregunta; ESC otra vez vuelve; ESC e INTRO sale y reinicia, sin teclear ninguna letra y sin tocar el disco"
  else ko "(TRAVELMATE-2) de INSTALAR no se sale con ESC e INTRO: $(grep -a "instalar:" $X/inst.sal | tr '\n' ' ')"; fi
else ko "(TRAVELMATE-2) INSTALAR.BIN no compila"; fi
if ! grep -a -q "excepción\|\*\*\*" $X/*.sal; then ok "OHCI: ni una excepción del núcleo en todas las arrancadas"
else ko "hay excepciones: $(grep -a -l 'excepción\|\*\*\*' $X/*.sal | head -3)"; fi
# ---- 8. el sonido ALi M5451, en el anfitrión ----
K=$X/son; mkdir -p $K
if gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-unused-function -DSONIDO_ANFITRION \
     -I$N/sonido/anfitrion -I$N/sonido $N/sonido/prueba_ali.c $N/sonido/ali5451.c -o $K/prueba > $K/cc.txt 2>&1; then
  $K/prueba > $K/sal.txt 2>&1
  grep -E "^  (OK|FAIL)" $K/sal.txt | while read -r r; do echo "  ${r}" ; done > $K/lineas.txt
  local b m
  b=$(grep -c "^  OK" $K/sal.txt); m=$(grep -c "^  FAIL" $K/sal.txt)
  if [ "$m" = 0 ] && [ "$b" -ge 20 ]; then ok "ALi M5451 (ali5451.c, el aparato imitado en el anfitrión, con ASan): $b comprobaciones bien (reinicio, códec, la voz en bucle, por dónde va, un códec mudo)"
  else ko "ALi M5451 en el anfitrión: $m mal:"; grep "FAIL\|ERROR\|runtime" $K/sal.txt | head -8 | sed 's/^/        /'; fi
else ko "prueba_ali.c no compila: $(head -n 3 $K/cc.txt)"; fi
if bash $N/sonido/hacer.sh $K/son > $K/hacer.txt 2>&1 && [ -s $K/son/SONIDO.BIN ]; then ok "SONIDO.BIN se hace con ali5451.c dentro"
else ko "sonido/hacer.sh falla: $(tail -n 2 $K/hacer.txt)"; fi
# ---- 12. (TRAVELMATE-2) el lector de CD del IDE (canal secundario) y la controladora IDE en el informe ----
# (lo que salió mal en el TravelMate con el CD Pentium-1: el DVD del IDE como
# «disco USB» colgando de la memoria USB, con el tamaño dividido entre cuatro;
# la controladora IDE sin su canal secundario y con puertos «01F0-FFFF»)
if [ -f $X/DISPOSIT.BIN ] && [ -f $X/ORDENES.BIN ]; then
  mkdir -p $X/cdf; head -c 5000000 /dev/urandom > $X/cdf/DATOS.BIN; echo hola > $X/cdf/LEEME.TXT
  if xorriso -as mkisofs -quiet -V PRUEBA -o $X/cd.iso $X/cdf > /dev/null 2>&1; then
    MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN MAQUINA=pc ARRANQUE="ordenes unidad=M" \
      QEMU_MAS="-drive file=$P/d16.img,if=ide,index=0,format=raw,snapshot=on -drive file=$X/cd.iso,if=ide,index=2,media=cdrom,format=raw -device pci-ohci,id=o -drive id=mu,file=$P/d16.img,format=raw,if=none,snapshot=on -device usb-storage,bus=o.0,port=2,drive=mu" \
      nice $N/probar.sh $BIN ":pausa 4" "disposit /informe" ":pausa 8" salir apagar > $X/ide.sal 2>&1
    tr -d '\r' < $X/ide.sal > $X/ide.txt; S=$X/ide.txt
    # (la ficha del lector: desde su línea hasta la siguiente ficha)
    sed -n '/^  \[OK\] QEMU DVD-ROM/,/^       Recursos:/p' $S > $X/ide-cd.txt
    S=$X/ide-cd.txt
    mira "(TRAVELMATE-2) el lector de CD del IDE, con una memoria USB puesta: sale como lector ATAPI del canal secundario, lo lleva atapi.cas y cuelga de la controladora IDE (no de la memoria USB)" \
      "^  \[OK\] QEMU DVD-ROM (5 MB)$" "^       Dónde está: lector de CD/DVD IDE (ATAPI), canal secundario, maestro$" "^       Estado: Funciona: lo lleva atapi.cas\.$" \
      "^       Detalle: 5 MB; unidades D:; de solo lectura$" "^       Cuelga de: Intel PIIX3: controladora IDE$"
    mira "(TRAVELMATE-2) su tamaño, en sectores de 2048 (no divididos entre cuatro)" "^       Tamaño: 26[0-9][0-9] sectores de 2048 octetos (5 MB)$"
    if grep -a -q "USB" $X/ide-cd.txt; then ko "(TRAVELMATE-2) en la ficha del lector de CD del IDE se habla del USB"; else ok "(TRAVELMATE-2) en la ficha del lector de CD del IDE no se nombra el USB"; fi
    S=$X/ide.txt
    mira "(TRAVELMATE-2) la controladora IDE dice lo de sus dos canales, y sus puertos son los de siempre (modo compatible) más los del «bus master»" \
      "^       Detalle: primario (1F0h, IRQ 14): 1 discos, 0 CD; secundario (170h, IRQ 15): 1 CD$" \
      "^       Puertos: 01F0-01F7 (8 octetos)$" "^       Puertos: 03F6$" "^       Puertos: 0170-0177 (8 octetos)$" "^       Puertos: 0376$" "^       Puertos: [0-9A-F]*0-[0-9A-F]*F (16 octetos)$"
    mira "(TRAVELMATE-2) y la memoria USB sigue saliendo como disco USB, colgando de su aparato" "^       Dónde está: disco USB$" "^       Cuelga de: QEMU USB HARDDRIVE$" "^       Dónde está: disco IDE$"
    if grep -a -q "FFFF (65[0-9]* octetos)" $S; then ko "(TRAVELMATE-2) hay puertos medidos «-FFFF (65... octetos)»"; else ok "(TRAVELMATE-2) ninguna zona de puertos con una medida imposible"; fi
  else ko "(TRAVELMATE-2) xorriso no hace la imagen de CD de prueba"; fi
fi
# ---- 30. (TRAVELMATE-2) las tarjetas PC Card ATA de 16 bits (la CF con su adaptador): un disco más ----
# «cardbusprueba=ata»: en el zócalo 0 del O2Micro de mentira, una tarjeta de 16 bits que admite 3,3 y 5 V, con el
# CIS de una CompactFlash en su memoria de atributos (una página de la RAM); su disco, uno de QEMU en los puertos
# que cardbus.cas le da (FCF0h: -device isa-ide). Se mira la corriente, lo leído del CIS, el COR, los registros
# ExCA como quedan, y el disco (leer, escribir con «escritura», y la imagen sana)
if [ -f $X/DISPOSIT.BIN ]; then
  local CF="-drive id=cf,file=$X/cf.img,format=raw,if=none -device isa-ide,id=pcc,iobase=0xfcf0,iobase2=0xfcfe,irq=9 -device ide-hd,drive=cf,bus=pcc.0"
  cp $P/d16.img $X/cf.img
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes unidad=M cardbusprueba=ata escritura" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0 $CF" \
    nice $N/probar.sh $BIN ":pausa 4" "dir c:\\textos" "copy c:\\textos\\largo.txt c:\\copia.txt" ":pausa 2" "disposit /informe" ":pausa 6" salir apagar > $X/pcata.sal 2>&1
  tr -d '\r' < $X/pcata.sal > $X/pcata.txt; S=$X/pcata.txt
  mira "PC Card ATA (una CF): a 3,3 V (admite las dos: control 33h, nunca 12 V), su CIS leído (SanDisk; disco; configuración 1, la de «E/S en cualquier sitio»; el COR en 200h, escrito: 41h), en modo E/S sin IRQ (ExCA 03h = 60h) y con la ventana de E/S en FCF0h-FCFFh" \
    "^cardbus: zócalo 0: .*estado del zócalo 30000C18h, control (la corriente) 33h: tarjeta ATA de 16 bits a 3,3 V (SanDisk SDP 5/3 0\.6): un disco, en los puertos FCF0h (configuración 1; su COR, en 200h, dice 41h); disco [0-9]*: QEMU HARDDISK, 16 MB; ExCA: estado 6Ch, corriente 80h, control 60h, ventanas 40h, E/S FCF0h-FCFFh (07h: 02h)$"
  mira "PC Card ATA: es un disco más, con su letra (C:, no hay otro), y se lee" "^disco [0-9]*: QEMU HARDDISK, 16 MB, FAT16 (PC Card)\.$" "^ Directorio de C:.TEXTOS$" "^ *1 archivo(s) copiado(s)\.$"
  mira "PC Card ATA: en el informe de dispositivos, la tarjeta en su zócalo y su disco, con pccard.cas" \
    "^       Detalle: tarjeta ATA de 16 bits: QEMU HARDDISK, 16 MB$" "^       Controlador: pccard.cas (en el núcleo)$" "MB; unidades C:; se puede escribir$"
  saca $X/cf.img TEXTOS/LARGO.TXT $X/pclargo.txt; saca $X/cf.img COPIA.TXT $X/pccopia.txt
  if sano $X/cf.img && [ -s $X/pccopia.txt ] && cmp -s $X/pclargo.txt $X/pccopia.txt; then ok "PC Card ATA: se escribe en ella (con «escritura»): lo copiado es igual y la tarjeta queda sana (fsck.fat)"
  else ko "PC Card ATA: lo escrito en la tarjeta no queda bien"; fi
  # sin «escritura», de solo lectura; y una tarjeta ATA solo de 5 V, a 5 V (Vpp igual: 22h)
  cp $P/d16.img $X/cf5.img
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes unidad=M cardbusprueba=ata5" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0 ${CF//cf.img/cf5.img}" \
    nice $N/probar.sh $BIN ":pausa 4" "copy c:\\textos\\largo.txt c:\\copia.txt" ":pausa 2" "disposit /informe" ":pausa 6" salir apagar > $X/pcata5.sal 2>&1
  tr -d '\r' < $X/pcata5.sal > $X/pcata5.txt; S=$X/pcata5.txt
  mira "PC Card ATA solo de 5 V (dice 5 V y no 3,3, en un zócalo que da 5 V): a 5 V, con Vpp igual que Vcc (control 22h)" \
    "estado del zócalo 30000418h, control (la corriente) 22h: tarjeta ATA de 16 bits a 5,0 V (SanDisk SDP 5/3 0\.6): un disco, en los puertos FCF0h"
  if cmp -s $P/d16.img $X/cf5.img && grep -a -q "MB; unidades C:; de solo lectura$" $S; then ok "PC Card ATA: sin «escritura» es de solo lectura, como los discos de dentro (ni un sector escrito)"
  else ko "PC Card ATA: sin «escritura» se ha escrito en la tarjeta (o no dice «de solo lectura»)"; fi
  # lo que no se enciende, o se apaga otra vez: siempre acaba sin corriente (control 00h) y sin disco
  local c16 que16
  for c16 in red ata5s3 atamala sindisco sinpccard16; do
    case $c16 in
      red) que16="cardbusprueba=red" ;;
      sindisco) que16="cardbusprueba=ata" ;;
      sinpccard16) que16="cardbusprueba=ata sinpccard16" ;;
      *) que16="cardbusprueba=$c16" ;;
    esac
    # («sindisco»: la CF de mentira sin disco detrás: en sus puertos no contesta nadie)
    MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes unidad=M $que16" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0" \
      nice $N/probar.sh $BIN ":pausa 4" "disposit /informe" ":pausa 6" salir apagar > $X/pc$c16.sal 2>&1
    tr -d '\r' < $X/pc$c16.sal > $X/pc$c16.txt; S=$X/pc$c16.txt
    case $c16 in
      red) mira "PC Card de 16 bits que no es un disco (una de red: FUNCID 6): se dice qué es y se apaga otra vez" \
             "control (la corriente) 00h: tarjeta de 16 bits que no es un disco (FUNCID 6: red; ACCTON EN2216): aún no se lleva en Hispa-Pentium; apagada$" "^       Detalle: tarjeta de 16 bits (red): aún no se lleva; apagada$" ;;
      ata5s3) mira "PC Card de 16 bits solo de 5 V en un zócalo que no da 5 V: no se enciende (ni a 3,3 V)" \
             "estado del zócalo 20000418h, control (la corriente) 00h: tarjeta de 16 bits de una tensión que no se le da" "^       Detalle: tarjeta de 16 bits de una tensión que no se le da: no se enciende$" ;;
      atamala) mira "PC Card de 16 bits cuya corriente no queda bien («Vcc mal», sin ciclo): fuera la corriente, y ni se lee su CIS" \
             "^cardbus: zócalo 0: la corriente no queda bien (estado del zócalo 30000E10h): la tarjeta de 16 bits, apagada$" "control (la corriente) 00h: tarjeta de 16 bits: la corriente no queda bien; apagada$" ;;
      sindisco) mira "PC Card ATA cuyo disco no contesta (en sus puertos no hay nadie): se apaga otra vez" \
             "^cardbus: zócalo 0: el disco de la tarjeta no contesta (su estado FFh" "control (la corriente) 00h: tarjeta ATA de 16 bits: su disco no contesta; apagada$" ;;
      sinpccard16) mira "con «sinpccard16», las de 16 bits ni se encienden (como antes)" \
             "estado del zócalo 30000C18h, control (la corriente) 00h: tarjeta de 16 bits (PC Card): no se enciende («sinpccard16»)$" "^       Detalle: tarjeta de 16 bits: no se enciende («sinpccard16»)$" ;;
    esac
    if grep -a -q "(PC Card)\.$\|pccard\.cas" $S; then ko "PC Card «$c16»: sale un disco de tarjeta"; else ok "PC Card «$c16»: no hay disco de tarjeta"; fi
  done
  # (3C589, 380XD) con «escritura=usb» (la línea de las memorias de prueba) la tarjeta PC Card de disco también se
  # escribe, como una memoria USB: el ThinkPad 380XD arranca de una CF por la ranura PC Card y ARRANQUE.TXT va ahí
  cp $P/d16.img $X/cfu.img
  MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes unidad=M cardbusprueba=ata escritura=usb" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0 ${CF//cf.img/cfu.img}" \
    nice $N/probar.sh $BIN ":pausa 4" "copy c:\\textos\\largo.txt c:\\copia.txt" ":pausa 2" "disposit /informe" ":pausa 6" salir apagar > $X/pcatau.sal 2>&1
  tr -d '\r' < $X/pcatau.sal > $X/pcatau.txt; S=$X/pcatau.txt
  saca $X/cfu.img TEXTOS/LARGO.TXT $X/pculargo.txt; saca $X/cfu.img COPIA.TXT $X/pcucopia.txt
  if grep -a -q "MB; unidades C:; se puede escribir$" $S && sano $X/cfu.img && [ -s $X/pcucopia.txt ] && cmp -s $X/pculargo.txt $X/pcucopia.txt; then
    ok "(3C589, 380XD) PC Card ATA con «escritura=usb»: se escribe en ella como en una memoria USB (lo copiado, igual; la tarjeta, sana)"
  else ko "(3C589, 380XD) PC Card ATA con «escritura=usb»: no se escribe (o no queda bien)"; fi
  if ! grep -a -q "excepción\|\*\*\*" $X/pc*.sal; then ok "PC Card de 16 bits: ni una excepción del núcleo en todas las arrancadas"
  else ko "PC Card: hay excepciones: $(grep -a -l 'excepción\|\*\*\*' $X/pc*.sal | head -3)"; fi
fi
# ---- 31. (3C589) la 3Com EtherLink III de PC Card (3C589D, la del ThinkPad 380XD), de punta a punta ----
# «cardbusprueba=3c589»: en el zócalo 0 del O2Micro de mentira, una tarjeta de 16 bits solo de 5 V con el CIS de una
# 3C589D (MANFID 0101h/0589h, el COR en 10000h); cardbus.cas la configura (16 puertos, el COR) y RED.BIN la lleva con
# rel3.cas; sus puertos los imita rel3sim.cas (ventanas, EEPROM, FIFO, filtro; cuenta los «avisos») y su cable es la
# e1000 de QEMU. DHCP, IPCONFIG, PING y DESCARGAR (contra servidor_prueba.py), y lo descargado igual
if [ -f $X/DISPOSIT.BIN ]; then
  mkdir -p $X/srv
  python3 -I $N/servidor_prueba.py $X/srv > $X/srv.txt 2>&1 &
  local SPID=$! U
  for _ in $(seq 50); do [ -s $X/srv/puerto ] && break; sleep 0.1; done
  U=http://10.0.2.2:$(cat $X/srv/puerto 2> /dev/null)
  if $N/disco.sh $X/dred.img 16 red > $X/dred.txt 2>&1 && mcopy -o -i $X/dred.img $X/DISPOSIT.BIN ::DISPOSIT.BIN; then
    ESCRIBE=1 DISCO=$X/dred.img MODULOS= ARRANQUE="ordenes cardbusprueba=3c589" QEMU_MAS="-nic user,model=e1000" \
      nice $N/probar.sh $BIN ":pausa 3" ipconfig ":pausa 2" "ping -n 3 10.0.2.2" ":pausa 3" "descargar $U/grande.bin" ":pausa 6" \
      "descargar $U/trozos.bin" ":pausa 4" "ipconfig /todo" ":pausa 2" "disposit /informe" ":pausa 6" apagar > $X/el3.sal 2>&1
    tr -d '\r' < $X/el3.sal > $X/el3.txt; S=$X/el3.txt
    mira "(3C589) cardbus.cas: la 3Com del zócalo 0, a 5 V (solo de 5 V: control 22h), su CIS (3Com, MANFID 0101h/0589h), la configuración 1 en su COR de 10000h (41h), la ventana de E/S de 16 bits fija (07h: 01h) y sin IRQ (ExCA 03h = 60h)" \
      "estado del zócalo 30000418h, control (la corriente) 22h: tarjeta de red de 16 bits a 5,0 V: 3Com 3C589D (EtherLink III, PC Card) (3Com Corporation 3C589D TP/BNC LAN Card Ver\. 2), en los puertos FCF0h (configuración 1; su COR, en 10000h, dice 41h); sin interrupción: la mira RED\.BIN; ExCA: estado 6Ch, corriente 80h, control 60h, ventanas 40h, E/S FCF0h-FCFFh (07h: 01h)$"
    mira "(3C589) RED.BIN: la toma (rel3.cas), contesta en sus ventanas, la MAC de su EEPROM (00:60:08, de 3Com), en marcha sin interrupción y con enlace; DHCP" \
      "^red: 3c589: 3Com 3C589D (EtherLink III, PC Card) en el zócalo 0, puertos FCF0; su COR dice 41$" \
      "^red: 3c589: estado en la ventana 1 2000, en la 0 0000; fabricante 6D50, producto 9058 (EEPROM)$" \
      "^red: 3c589: en marcha, sin interrupción (se mira cada tic); enlace: 1$" "^red: MAC 00:60:08:12$" \
      "^red: DHCP: IP 10.0.2.15, máscara 255.255.255.0, puerta 10.0.2.2, DNS 10.0.2.3$"
    mira "(3C589) IPCONFIG: la 3Com de PC Card, su MAC y el enlace a 10 Mbit/s" \
      "^  Tarjeta . . . . . . . : 3Com 3C589D (EtherLink III, PC Card) (PC Card 0101:0589, sin IRQ: se mira)$" "^  MAC . . . . . . . . . : 00:60:08:12:AB:CD$" \
      "^  Enlace  . . . . . . . : sí, a 10 Mbit/s$" "^  Dirección IP  . . . . : 10.0.2.15$"
    mira "(3C589) PING a la puerta de enlace por la 3Com: tres respuestas, ninguna perdida" "^    Paquetes: enviados = 3, recibidos = 3, perdidos = 0 (0% perdidos)$"
    mira "(3C589) DESCARGAR por la 3Com: 400 K y 150 K (en trozos)" "^Hecho: GRANDE.BIN, 409600 octetos" "^Hecho: TROZOS.BIN, 150001 octetos"
    mira "(3C589) el modelo de la tarjeta no ha visto nada mal hecho (0 avisos), y en el informe de dispositivos el zócalo dice qué es" \
      "^red: 3c589 de prueba: avisos del modelo 0; tramas entradas [1-9][0-9]*, salidas [1-9][0-9]*" "^       Detalle: 3Com 3C589D (EtherLink III, PC Card): red, puertos FCF0h$"
    if grep -a -q "3c589 de prueba: AVISO" $S; then ko "(3C589) el modelo ha visto cosas mal hechas: $(grep -a '3c589 de prueba: AVISO' $S | head -3 | tr '\n' ' ')"; fi
    local iguales=1
    for f in GRANDE.BIN:grande.bin TROZOS.BIN:trozos.bin; do
      saca $X/dred.img ${f%%:*} $X/x.bin && cmp -s $X/x.bin $X/srv/${f##*:} || iguales=0
    done
    if [ $iguales = 1 ] && sano $X/dred.img; then ok "(3C589) lo descargado por la 3Com es igual octeto a octeto que lo del servidor, y el disco queda sano"
    else ko "(3C589) lo descargado por la 3Com no es igual (o el disco no queda sano)"; fi
    # con «sin3c589», como antes: no se lleva y se apaga
    MODULOS=$X/DISPOSIT.BIN,$X/ORDENES.BIN ARRANQUE="ordenes unidad=M cardbusprueba=3c589 sin3c589" QEMU_MAS="-device pci-ohci,id=o -device usb-kbd,bus=o.0" \
      nice $N/probar.sh $BIN ":pausa 4" salir apagar > $X/el3no.sal 2>&1
    tr -d '\r' < $X/el3no.sal > $X/el3no.txt; S=$X/el3no.txt
    mira "(3C589) con «sin3c589», la 3Com no se configura: se dice qué es y se apaga (como antes)" \
      "control (la corriente) 00h: tarjeta de 16 bits que no es un disco (FUNCID 6: red; 3Com Corporation 3C589D TP/BNC LAN Card Ver\. 2): aún no se lleva en Hispa-Pentium; apagada$"
    if ! grep -a -q "excepción\|\*\*\*" $X/el3.sal $X/el3no.sal; then ok "(3C589) ni una excepción del núcleo"; else ko "(3C589) hay excepciones"; fi
  else ko "(3C589) disco.sh no hace el disco con la red"; fi
  kill $SPID 2> /dev/null
fi
}

# sola: bash castel/pruebas_travelmate.sh
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
  set -u
  AQUI=$(dirname "$(readlink -f "$0")")
  P=${PRUEBAS_DIR:-$(mktemp -d)}; G=${CAPTURAS:-$P/capturas}; mkdir -p $G
  nok=0; fail=0
  ok() { echo "  OK   $1"; nok=$((nok + 1)); }
  ko() { echo "  FAIL $1"; fail=$((fail + 1)); }
  mira() { local que=$1 l; shift; for l in "$@"; do if ! grep -a -q -- "$l" $S; then ko "$que: falta «$l»"; return; fi; done; ok "$que"; }
  sano() { fsck.fat -n $1 > $P/fsck.txt 2>&1; }
  saca() { rm -f $3; mcopy -n -i $1 "::$2" $3 > /dev/null 2>&1; }
  parte_travelmate
  echo "== El TravelMate: $nok bien, $fail mal (en $P) =="
  [ $fail = 0 ]
fi
