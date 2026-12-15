# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_btuart.sh - (BT-UART) la parte 63 de pruebas.sh (SOLO=btuart), que
# lee este archivo («.»): la función parte_btuart, con los ayudantes de
# pruebas.sh (ok, ko, mira, saca) y sus carpetas ($AQUI, $P).
#
# El Bluetooth de la UART del Acer One 10: la Realtek RTL8723BS lleva el
# Bluetooth por la HSUART 1 de LPSS en modo ACPI (80860F0A), con el HCI de 3
# hilos (H5) y su firmware (acpi/pentium/uart.c; castel/nucleo32/uartbt.cas,
# usbbt.cas; bt/h5.c, bt/rtl.c). QEMU no tiene la HSUART de LPSS, así que:
#   1. en el anfitrión: build/bt_prueba (la pila de BT.BIN, con h5.c y rtl.c,
#      contra la RTL8723BS de mentira de tests/bt/h5_sim.c) y acpi_sim con la
#      SSDT de la DSDT de verdad (tests/acpi/acer-bt.asl): lo de \UART.TXT;
#   2. en QEMU con esa SSDT y ACPI.BIN: \UART.TXT en el disco;
#   3. el arranque siguiente, SIN ACPI y con «btserie=2F8»: el núcleo lee
#      \UART.TXT (de este equipo) y la UART es el COM2 de QEMU, que va a
#      build/uart_bt (la RTL8723BS de mentira: H5, su firmware de mentira, y
#      el modelo de siempre con el teclado y el ratón): BT.BIN carga el
#      firmware (de \FIRMWARE), cambia la velocidad, busca, empareja el
#      teclado (el código, tecleado por «la persona») y el ratón, y lo que
#      teclea el teclado llega a la consola;
#   4. un \UART.TXT malo (la UART en la memoria, «mem=» y las patillas fuera
#      de sitio): ni la UART ni las escrituras.
parte_btuart() {
echo "== Hispa-Pentium: el Bluetooth de la UART del Acer One 10 (la RTL8723BS: HSUART de LPSS, H5 y su firmware) (BT-UART) =="
local X=$P/btuart R=$AQUI/.. TB=$AQUI/../tests/acpi/toshiba-nb250 S PU QM K
rm -rf $X; mkdir -p $X/fw
export MTOOLS_SKIP_CHECK=1
# ---- 1. en el anfitrión ----
if ! make -s -C $R build/bt_prueba build/uart_bt build/acpi_sim > $X/make.txt 2>&1; then ko "no se hacen build/bt_prueba, build/uart_bt y build/acpi_sim: $(tail -2 $X/make.txt)"; return; fi
$R/build/bt_prueba $X/fw > $X/anf.txt 2>&1
S=$X/anf.txt
mira "en el anfitrión, la RTL8723BS de mentira por la UART: el enlace H5, el firmware (el parche de su ROM y la configuración, a trozos), 1.500.000 baudios con RTS/CTS, y el teclado y el ratón (con paquetes perdidos)" \
  "^prueba: BIEN: sin su firmware: el enlace H5 sí" "^prueba: BIEN: el firmware: el parche de su ROM" "^prueba: BIEN: la velocidad de la configuración (FC17h)" \
  "^prueba: BIEN: lo que teclea (una H) llega al núcleo" "^prueba: BIEN: el ratón, perdiéndose uno de cada 5 paquetes" "^prueba: BIEN: la RTL8723BS de mentira no ha visto nada mal hecho"
if grep -q ", 0 fallos$" $S; then ok "la pila de BT.BIN en el anfitrión: $(tail -1 $S)"; else ko "bt_prueba: $(grep -m3 'MAL' $S | tr '\n' ' ')"; fi
if [ -n "${IASL:-}" ]; then
  cp $R/tests/acpi/acer-bt.asl $X/ && (cd $X && $IASL -p acer-bt acer-bt.asl > iasl.txt 2>&1)
  if cmp -s $X/acer-bt.aml $R/tests/acpi/acer-bt.aml; then ok "tests/acpi/acer-bt.aml es la que hace iasl de acer-bt.asl"; else ko "tests/acpi/acer-bt.aml no es la de acer-bt.asl (vuelva a hacerla con iasl)"; fi
fi
timeout 120 $R/build/acpi_sim -i2chid -gsb -n 3 -o 38 -osi 0 $(for f in $TB/*.BIN; do printf -- '-t %s ' $f; done) -t $R/tests/acpi/acer-real.aml \
  -t $R/tests/acpi/acer-bt.aml -e $TB/escenario.txt > $X/sim0.txt 2>&1
tr -d '\r' < $X/sim0.txt > $X/sim.txt
S=$X/sim.txt
mira "acpi_sim: la HSUART 1 (URT1, 80860F0A): su zona, su IRQ (39), sus FixedDMA (2 y 3) y su _PS0 (el PSAT de su región KEYS)" \
  "^ACPI: UART: ._SB_\.URT1 (HSUART 1, Intel LPSS en modo ACPI), _STA Fh: registros en 9090C000h, BAR1 00000000h, IRQ 39, DMA 2/3; _PS0 hecho"
mira "el Bluetooth de la Realtek (BTH1, OBDA8723): 115200 baudios, paridad par, RTS/CTS; las GPIO por orden (como Linux): device-wake 25 y enable 24 de GPO1, host-wake 17 de GPO2" \
  "^ACPI: UART: ._SB_\.URT1\.BTH1 (OBDA8723), _STA Fh: en la HSUART 1 a 115200 baudios, paridad par, control de flujo RTS/CTS; 3 GPIO$" \
  "^ACPI: UART:   la GPIO 0 (device-wake): ._SB\.GPO1 patilla 25 (FED0D058h), GpioIo$" "^ACPI: UART:   la GPIO 1 (enable): ._SB\.GPO1 patilla 24 (FED0D028h), GpioIo$" \
  "^ACPI: UART:   la GPIO 2 (host-wake): ._SB\.GPO2 patilla 17 (FED0E0A8h), GpioInt$" \
  "^ACPI: UART: ._SB_\.URT1\.BTH0 (BCM2E67): _STA 0h: no está"
mira "\\UART.TXT: la UART, lo de su _PS0 en la memoria y el Bluetooth con sus patillas" \
  "^uart=1 9090C000 00000000 39 2 3 00000000 0 ._SB_\.URT1$" "^mem=9090D084 00000000 32$" "^bt=1 OBDA8723 115200 2 1 FED0D058 FED0D028 FED0E0A8 1 ._SB_\.URT1\.BTH1$"
if ! grep -q "^bt=.*BCM2E67" $S; then ok "(el Broadcom de _STA 0 no va en \\UART.TXT)"; else ko "\\UART.TXT lleva el Broadcom de _STA 0"; fi

# ---- 2. en QEMU, con ACPI: \UART.TXT ----
if [ -n "${BT_NUCLEO:-}" ]; then cp $BT_NUCLEO $X/SEMILLA.BIN; else
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
fi
K=$X/SEMILLA.BIN
if ! bash $R/acpi/pentium/hacer.sh $X/ACPI.BIN > $X/hacer.txt 2>&1; then ko "acpi/pentium/hacer.sh no hace ACPI.BIN: $(tail -n 1 $X/hacer.txt)"; return; fi
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 bt > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
mcopy -o -i $X/d.img $X/ACPI.BIN ::ACPI.BIN
ESCRIBE=1 DISCO=$X/d.img MODULOS= ARRANQUE="ordenes escritura registro" QEMU_MAS="-acpitable file=$R/tests/acpi/acer-real.aml -acpitable file=$R/tests/acpi/acer-bt.aml" \
  $AQUI/nucleo32/probar.sh $K ":pausa 12" salir apagar > $X/a.sal 2>&1
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
mira "QEMU con la SSDT del Acer: ACPI.BIN aprende la HSUART y su Bluetooth y lo deja en \\UART.TXT" \
  "^ACPI: UART: ._SB_\.URT1\.BTH1 (OBDA8723), _STA Fh: en la HSUART 1 a 115200 baudios" \
  "^ACPI: UART: lo aprendido, en .UART\.TXT ([0-9]* octetos: 1 UART de modo ACPI, 1 Bluetooth, 1 escrituras en la memoria)$"
if saca $X/d.img UART.TXT $X/uart.txt && tr -d '\r' < $X/uart.txt > $X/uart2.txt && grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}$" $X/uart2.txt && grep -q "^bt=1 OBDA8723 115200 2 1 FED0D058 FED0D028 FED0E0A8 " $X/uart2.txt; then
  ok "\\UART.TXT en el disco: el equipo, la UART y el Bluetooth"
else ko "\\UART.TXT no está o no es como debe: $(head -c 400 $X/uart2.txt 2> /dev/null)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# (BAY-TRAIL, 30/11) la memoria publicada en el Acer (sin «sinacpi» ni nada
# aprendido; «tabletasim»: como si fuera una tableta Bay Trail): ACPI.BIN solo
# para aprender, deja \UART.TXT e \I2C.TXT y acaba; el núcleo, sin ACPI, usa
# lo aprendido en ese mismo arranque
cp $X/d.img $X/t.img; mdel -i $X/t.img ::UART.TXT ::I2C.TXT 2> /dev/null
ESCRIBE=1 DISCO=$X/t.img MODULOS= ARRANQUE="ordenes escritura registro tabletasim" QEMU_MAS="-acpitable file=$R/tests/acpi/acer-real.aml -acpitable file=$R/tests/acpi/acer-bt.aml" \
  $AQUI/nucleo32/probar.sh $K ":pausa 3" salir apagar > $X/t.sal 2>&1
tr -d '\r' < $X/t.sal > $X/t.txt
S=$X/t.txt
mira "(Bay Trail) sin nada aprendido: ACPI.BIN aprende la UART y las I2C del Acer, acaba, y el núcleo los usa ya, sin ACPI" \
  "^acpi: tableta Bay Trail/Cherry Trail (LPSS en modo ACPI) sin lo aprendido de este equipo" "^ACPI: «acpiaprende»: aprendido; el servicio de ACPI se para" \
  "^ACPI: UART: lo aprendido, en .UART\.TXT" "^uart: uso C:.UART\.TXT (la UART de LPSS y su Bluetooth" "^i2c: (.I2C\.TXT)"
if saca $X/t.img UART.TXT $X/uartt.txt && saca $X/t.img I2C.TXT $X/i2ct.txt && ! grep -q "excepción\|\*\*\*" $S; then ok "(Bay Trail) \\UART.TXT e \\I2C.TXT, en el disco del sistema; sin excepciones"
else ko "(Bay Trail) no deja \\UART.TXT o \\I2C.TXT (o hay excepciones)"; fi

# ---- 3. SIN ACPI, «btserie=2F8»: la RTL8723BS de mentira en el COM2 ----
python3 -I - $X/fw <<'EOF'
import sys, os
d = sys.argv[1]
# (de mentira, con la forma del de linux-firmware: el de verdad nunca va en el repositorio)
l1, l2 = 1200, 3010
f = bytearray(b'Realtech') + bytes([0x2e, 0x46, 0x5d, 0x36, 2, 0, 1, 0, 2, 0, l1 & 255, l1 >> 8, l2 & 255, l2 >> 8])
o1 = len(f) + 8; o2 = o1 + l1
f += bytes([o1 & 255, o1 >> 8, 0, 0, o2 & 255, o2 >> 8, 0, 0]) + bytes([0x11]) * l1
f += bytes((((i * 13 + 7) ^ (i >> 5)) & 255) for i in range(l2)) + bytes([0xff, 1, 1, 0, 0x51, 0x04, 0xfd, 0x77])
c = bytes.fromhex('55ab238720002b00061020304050600c001002809204010203040506070804090a0be3010100')
os.makedirs(d + '/FIRMWARE', exist_ok=True)
for p in (d, d + '/FIRMWARE'):
    open(p + '/rtl8723bs_fw.bin', 'wb').write(f)
    open(p + '/rtl8723bs_config-OBDA8723.bin', 'wb').write(c)
EOF
cp $X/d.img $X/e.img
mdel -i $X/e.img ::ACPI.BIN 2> /dev/null
mmd -i $X/e.img ::FIRMWARE 2> /dev/null; mcopy -o -i $X/e.img $X/fw/FIRMWARE/rtl8723bs_fw.bin $X/fw/FIRMWARE/rtl8723bs_config-OBDA8723.bin ::FIRMWARE/
PU=$((49000 + RANDOM % 2000))
QM="-chardev socket,id=btu,host=127.0.0.1,port=$PU -device isa-serial,chardev=btu,iobase=0x2f8,irq=3,index=1"
$R/build/uart_bt $PU --fw $X/fw --estado $X/estado --teclea 'hola\n' --raton-acer 2> $X/uart1.txt &
local UP=$!
sleep 0.5
QEMU_MAS="$QM" MEMORIA=64 ESCRIBE=1 DISCO=$X/e.img ARRANQUE="ordenes registro sinacpi btserie=2F8" MODULOS= $AQUI/nucleo32/probar.sh $K "bt" ":pausa 4" "bt /buscar" \
  ":pausa 13" "bt /emparejar DE:AD:BA:BE:11:02" ":pausa 12" "bt /emparejar DE:AD:BA:BE:10:01" ":pausa 24" \
  "bt /emparejar DE:AD:BA:BE:14:05" ":pausa 18" "bt" ":pausa 2" "type bt.log" ":pausa 2" > $X/q1.sal 2>&1
wait $UP
tr -d '\r' < $X/q1.sal > $X/q1.txt
S=$X/q1.txt
[ -n "${BT_GUARDA:-}" ] && cp $S "$BT_GUARDA"/ 2> /dev/null
mira "sin ACPI: el núcleo lee \\UART.TXT (de este equipo), la UART (aquí, «btserie=2F8»: el COM2) y el Bluetooth, un adaptador más para BT.BIN" \
  "^uart: uso .:.UART\.TXT (la UART de LPSS y su Bluetooth" "^uart: (.UART\.TXT) la HSUART 1 de LPSS: registros en 9090C000h, BAR1 00000000h, IRQ 39$" \
  "^uart: (.UART\.TXT) el Bluetooth OBDA8723" \
  "^uart: (.UART\.TXT) 9" \
  "^bt: el Bluetooth de la UART (OBDA8723, la HSUART de LPSS) es un adaptador Bluetooth: lo lleva BT.BIN$"
mira "BT.BIN: el H5 (SYNC, CONFIG), la Realtek de ROM, su firmware de \\FIRMWARE (el parche y la configuración), 1.500.000 baudios y el reset de siempre" \
  "^bt: Adaptador: Realtek RTL8723BS (por la UART [0-9]) (H5, el HCI de 3 hilos)$" "^bt: H5: enlace activo (ventana de 4)$" \
  "^bt: Realtek: la 8723BS, de ROM (versión de la ROM 1): le hace falta su firmware$" "^bt: Firmware rtl8723bs_fw.bin: [0-9]* octetos" \
  "^bt: Realtek: la configuración dice 1500000 baudios (04928002), con RTS/CTS$" "^bt: Realtek: el firmware se ha cargado: LMP 365D" \
  "^bt: Versión: Bluetooth 4.0 (HCI 6, revisión 000B; LMP 6.365D), del fabricante 93 (Realtek)$" "^bt: Encendido: los emparejados se pueden conectar"
mira "por la UART: buscar, emparejar el teclado (el código, tecleado en él) y el ratón (Just Works), SDP y HID" \
  "Teclado de prueba (teclado), DE:AD:BA:BE:10:01" "^Escriba [0-9]\{6\} en el teclado «Teclado de prueba» y pulse Intro" \
  "^bt: HID listo: xx:xx:xx:xx:10:01 (Teclado de prueba), con el protocolo de arranque" "^Emparejado con Ratón de prueba"
mira "lo que teclea el teclado Bluetooth (por la UART de mentira) llega a la consola: «hola» e Intro" "^hola desde el anillo 3"
mira "(Bluetooth-2) BT.LOG cuenta lo que llega al buscar (5 s de BLE solo, luego los dos), el resultado de las órdenes y la antena (sin WIFI.BIN, que no se puede leer)" \
  "^bt: Búsqueda: 5 s de BLE solo, [0-9]* anuncios de [0-9]* aparatos" "^bt: Búsqueda: en [0-9]* s han llegado estos sucesos:.* 3Eh/02h x[0-9]*; anuncios BLE: [0-9]* de [0-9]* aparatos" \
  "^bt: HCI: la orden 200C: Command Complete 00" "^bt: Antena (al empezar a buscar): el Wi-Fi (WIFI.BIN) no está en marcha"
mira "(BLE) el ratón de bajo consumo (como el del Acer: su mapa de informes, X e Y de 12 bits): conectar, el SMP (Just Works), cifrar, su GATT y lo que mueve" \
  "^bt: Conectado por BLE con xx:xx:xx:xx:14:05 (Ratón BLE)" "^bt: SMP: xx:xx:xx:xx:14:05, Just Works$" "^bt: Cifrado BLE con xx:xx:xx:xx:14:05$" \
  "^bt: HID listo: xx:xx:xx:xx:14:05 (Ratón BLE), por BLE (GATT), con el protocolo de informes$" "^bt: un ratón BLE (ranura [0-3]), con el protocolo de informes" \
  "^bt: el ratón Bluetooth (ranura [0-3]) se mueve: x 1, y -1," "^bt: el ratón Bluetooth (ranura [0-3]) se mueve: x 2, y -2," "^bt: el ratón Bluetooth (ranura [0-3]) se mueve: x -1, y -6," \
  "Ratón BLE (ratón), DE:AD:BA:BE:14:05: BLE (HID), emparejado, conectado"
if grep -q "h5_sim: FALLO\|modelo: FALLO" $X/uart1.txt; then ko "la RTL8723BS de mentira ha visto cosas mal hechas: $(grep -m3 'FALLO' $X/uart1.txt | tr '\n' ' ')"
else ok "la RTL8723BS de mentira no ha visto nada mal hecho ($(tail -1 $X/uart1.txt | sed 's/^uart_bt: //'))"; fi
if grep -q "firmware bien" $X/uart1.txt; then ok "y su firmware ha llegado entero y en orden"; else ko "el firmware no ha llegado bien: $(tail -1 $X/uart1.txt)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 3 bis. (0.8.18, TRASLADO-FW) como el Acer de Carlos con la 0.8.17 tras
# «Actualizar todo»: un sistema INSTALADO (los programas en \HISPA, ninguno en
# la raíz) con cuentas (\HISPA\USUARIOS.TXT) y el firmware solo en C:\FIRMWARE
# con los nombres cortos que dejó INSTALAR (RTL872~1.BIN y RTL872~2.BIN). Con
# cuentas, BT.BIN (0.5) ya no mira C:\FIRMWARE (lo puede escribir cualquiera):
# el núcleo 0.8.18 lo traslada al arrancar, una vez, a \HISPA\FIRMWARE, y
# BT.BIN lo reconoce ahí por lo que lleva y arranca ----
cp $X/e.img $X/c.img
mdel -i $X/c.img ::FIRMWARE/rtl8723bs_fw.bin ::FIRMWARE/rtl8723bs_config-OBDA8723.bin 2> /dev/null
mcopy -o -i $X/c.img $X/fw/FIRMWARE/rtl8723bs_config-OBDA8723.bin ::FIRMWARE/RTL872~1.BIN
mcopy -o -i $X/c.img $X/fw/FIRMWARE/rtl8723bs_fw.bin ::FIRMWARE/RTL872~2.BIN
# (seguridad) SOLO pasa el firmware conocido: la raíz de C: es libre y
# cualquiera puede poner ahí un .BIN suyo (MALO.BIN): no se traslada. El de
# mentira de esta prueba no está en la lista del núcleo: sus sumas, en
# \HISPA\FIRMWARE.SUM (la zona protegida)
printf 'un firmware puesto por cualquier usuario' > $X/MALO.BIN
mcopy -o -i $X/c.img $X/MALO.BIN ::FIRMWARE/MALO.BIN
(cd $X/fw/FIRMWARE && sha256sum rtl8723bs_fw.bin rtl8723bs_config-OBDA8723.bin | sed 's/$/\r/') > $X/FIRMWARE.SUM
printf 'HISPA-USUARIOS 1\r\nu=1|A|0|1|PRUEBA|Prueba|\r\n' > $X/UN.TXT
rm -rf $X/bins; mkdir -p $X/bins
mmd -i $X/c.img ::HISPA 2> /dev/null; mcopy -o -i $X/c.img $X/UN.TXT ::HISPA/USUARIOS.TXT; mcopy -o -i $X/c.img $X/FIRMWARE.SUM ::HISPA/FIRMWARE.SUM
mcopy -n -i $X/c.img '::*.BIN' $X/bins/ 2> /dev/null && mdel -i $X/c.img '::*.BIN' && mcopy -o -i $X/c.img $X/bins/* ::HISPA/
PU=$((51000 + RANDOM % 2000))
QM="-chardev socket,id=btu,host=127.0.0.1,port=$PU -device isa-serial,chardev=btu,iobase=0x2f8,irq=3,index=1"
$R/build/uart_bt $PU --fw $X/fw --estado $X/estado2 2> $X/uart2.txt &
UP=$!
sleep 0.5
QEMU_MAS="$QM" MEMORIA=64 ESCRIBE=1 DISCO=$X/c.img ARRANQUE="ordenes registro sinacpi btserie=2F8" MODULOS= $AQUI/nucleo32/probar.sh $K "bt" ":pausa 6" "bt" ":pausa 2" "type bt.log" ":pausa 2" > $X/q2.sal 2>&1
wait $UP
tr -d '\r' < $X/q2.sal > $X/q2.txt
S=$X/q2.txt
mira "(TRASLADO-FW) en el sistema instalado, el núcleo copia el firmware de C:\\FIRMWARE (los nombres cortos de INSTALAR de la 0.8.17) a \\HISPA\\FIRMWARE al arrancar" \
  "^firmware: .FIRMWARE.RTL872~1\.BIN ([0-9]* octetos), copiado a .HISPA.FIRMWARE" "^firmware: .FIRMWARE.RTL872~2\.BIN ([0-9]* octetos), copiado a .HISPA.FIRMWARE" \
  "^firmware: .FIRMWARE.MALO\.BIN no reconocido: no se traslada$" "^firmware: traslado de .FIRMWARE a .HISPA.FIRMWARE: 2 copiados, 0 ya estaban, 1 no reconocidos$"
mira "(TRASLADO-FW, bluetoot 0.5) con cuentas, BT.BIN lo lee de \\HISPA\\FIRMWARE (por lo que lleva) y arranca" \
  "^bt: Firmware rtl8723bs_fw.bin: [0-9]* octetos (\([A-Z]:\)\{0,1\}.HISPA.FIRMWARE.RTL872~2\.BIN: con el nombre corto, reconocido por lo que lleva)" \
  "^bt: Realtek: el firmware se ha cargado: LMP 365D" "^bt: Encendido: los emparejados se pueden conectar"
mira "(bluetoot 0.4) BT.BIN ve que hay cuentas (USUARIOS.TXT en la lista de \\HISPA; abrirlo se lo niega la zona protegida) y mira solo las carpetas del sistema" \
  "^bt: Firmware rtl8723bs_config-OBDA8723.bin: no está (mirado en \([A-Z]:\)\{0,1\}.HISPA.FIRMWARE\(, C:.HISPA.FIRMWARE\)\{0,1\}, solo las del sistema porque hay cuentas"
if ! grep -q "acceso denegado a .HISPA.USUARIOS.TXT para leer (BT.BIN)" $S; then ok "(y ya no intenta abrir \\HISPA\\USUARIOS.TXT)"; else ko "BT.BIN sigue abriendo \\HISPA\\USUARIOS.TXT"; fi
if grep -q "firmware bien" $X/uart2.txt; then ok "(y su firmware ha llegado entero y en orden)"; else ko "el firmware trasladado no ha llegado bien: $(tail -1 $X/uart2.txt)"; fi
if cmp -s <(mcopy -n -i $X/c.img ::HISPA/FIRMWARE/RTL872~2.BIN - 2> /dev/null) $X/fw/FIRMWARE/rtl8723bs_fw.bin \
   && cmp -s <(mcopy -n -i $X/c.img ::HISPA/FIRMWARE/RTL872~1.BIN - 2> /dev/null) $X/fw/FIRMWARE/rtl8723bs_config-OBDA8723.bin \
   && mcopy -n -i $X/c.img ::HISPA/FIRMWARE/TRASLADO.TXT - 2> /dev/null | tr -d '\r' | grep -q '^RTL872~2\.BIN$' \
   && ! mdir -i $X/c.img ::HISPA/FIRMWARE/MALO.BIN > /dev/null 2>&1 \
   && saca $X/c.img ARRANQUE.TXT $X/arr2.txt && tr -d '\r' < $X/arr2.txt | grep -q '^firmware: traslado de .FIRMWARE a .HISPA.FIRMWARE: 2 copiados' \
   && tr -d '\r' < $X/arr2.txt | grep -q '^firmware: .FIRMWARE.MALO\.BIN no reconocido: no se traslada$'; then
  ok "(TRASLADO-FW) en el disco: los dos, octeto a octeto, en \\HISPA\\FIRMWARE (MALO.BIN no); \\HISPA\\FIRMWARE\\TRASLADO.TXT con la lista; y apuntado en ARRANQUE.TXT"
else ko "(TRASLADO-FW) en el disco no está como debe:"; mdir -i $X/c.img ::HISPA/FIRMWARE 2>&1 | sed 's/^/        /' | head -8; fi
# una sola vez: lo que se ponga luego en C:\FIRMWARE ya no pasa a \HISPA\FIRMWARE;
# y uno que ya estaba en \HISPA\FIRMWARE no se pisa
printf 'puesto luego por cualquiera' > $X/OTRO.BIN
mcopy -o -i $X/c.img $X/OTRO.BIN ::FIRMWARE/OTRO.BIN
QEMU_MAS= MEMORIA=64 ESCRIBE=1 DISCO=$X/c.img ARRANQUE="ordenes registro sinacpi" MODULOS= $AQUI/nucleo32/probar.sh $K ":pausa 3" salir apagar > $X/q3.sal 2>&1
tr -d '\r' < $X/q3.sal > $X/q3.txt
if ! grep -q "^firmware: " $X/q3.txt && ! mdir -i $X/c.img ::HISPA/FIRMWARE/OTRO.BIN > /dev/null 2>&1; then
  ok "(TRASLADO-FW) una sola vez: el arranque siguiente no mira C:\\FIRMWARE (OTRO.BIN, puesto luego, no pasa a \\HISPA\\FIRMWARE)"
else ko "(TRASLADO-FW) el arranque siguiente ha vuelto a trasladar:"; grep "^firmware: " $X/q3.txt | head -4 | sed 's/^/        /'; fi
cp $X/e.img $X/c2.img
mmd -i $X/c2.img ::HISPA 2> /dev/null; mcopy -o -i $X/c2.img $X/UN.TXT ::HISPA/USUARIOS.TXT; mcopy -o -i $X/c2.img $X/FIRMWARE.SUM ::HISPA/FIRMWARE.SUM
mmd -i $X/c2.img ::HISPA/FIRMWARE; mcopy -o -i $X/c2.img $X/OTRO.BIN ::HISPA/FIRMWARE/RTL8723B.BIN; mcopy -o -i $X/c2.img $X/fw/FIRMWARE/rtl8723bs_fw.bin ::FIRMWARE/RTL8723B.BIN
mcopy -o -i $X/c2.img $X/fw/FIRMWARE/rtl8723bs_fw.bin ::FIRMWARE/RTL8723A.BIN
rm -rf $X/bins2; mkdir -p $X/bins2
mcopy -n -i $X/c2.img '::*.BIN' $X/bins2/ 2> /dev/null && mdel -i $X/c2.img '::*.BIN' && mcopy -o -i $X/c2.img $X/bins2/* ::HISPA/
QEMU_MAS= MEMORIA=64 ESCRIBE=1 DISCO=$X/c2.img ARRANQUE="ordenes registro sinacpi" MODULOS= $AQUI/nucleo32/probar.sh $K ":pausa 3" salir apagar > $X/q4.sal 2>&1
tr -d '\r' < $X/q4.sal > $X/q4.txt
if grep -q "^firmware: .FIRMWARE.RTL8723B\.BIN ya está en .HISPA.FIRMWARE: se deja como está$" $X/q4.txt \
   && cmp -s <(mcopy -n -i $X/c2.img ::HISPA/FIRMWARE/RTL8723B.BIN - 2> /dev/null) $X/OTRO.BIN \
   && grep -q "^firmware: traslado de .FIRMWARE a .HISPA.FIRMWARE: [0-9]* copiados, 1 ya estaban, 0 no reconocidos$" $X/q4.txt; then
  ok "(TRASLADO-FW) sin pisar: el que ya estaba en \\HISPA\\FIRMWARE se queda como estaba"
else ko "(TRASLADO-FW) ha pisado lo que había en \\HISPA\\FIRMWARE (o no lo dice):"; grep "^firmware: " $X/q4.txt | head -6 | sed 's/^/        /'; fi
# sin \HISPA\FIRMWARE.SUM, el de mentira tampoco pasa (la lista del núcleo
# solo tiene el de verdad); con FW_REAL=carpeta (rtl8723bs_nic.bin,
# rtl8723bs_fw.bin y rtl8723bs_config-OBDA8723.bin de linux-firmware, fuera del
# repositorio), los tres de verdad pasan con los nombres cortos de INSTALAR
cp $X/e.img $X/c3.img
mdel -i $X/c3.img ::FIRMWARE/rtl8723bs_fw.bin ::FIRMWARE/rtl8723bs_config-OBDA8723.bin 2> /dev/null
mcopy -o -i $X/c3.img $X/fw/FIRMWARE/rtl8723bs_fw.bin ::FIRMWARE/RTL872~9.BIN
REAL=0
if [ -n "${FW_REAL:-}" ] && [ -f "$FW_REAL/rtl8723bs_nic.bin" ]; then
  REAL=3
  mcopy -o -i $X/c3.img "$FW_REAL/rtl8723bs_config-OBDA8723.bin" ::FIRMWARE/RTL872~1.BIN
  mcopy -o -i $X/c3.img "$FW_REAL/rtl8723bs_fw.bin" ::FIRMWARE/RTL872~2.BIN
  mcopy -o -i $X/c3.img "$FW_REAL/rtl8723bs_nic.bin" ::FIRMWARE/RTL872~3.BIN
fi
mmd -i $X/c3.img ::HISPA 2> /dev/null; mcopy -o -i $X/c3.img $X/UN.TXT ::HISPA/USUARIOS.TXT
rm -rf $X/bins3; mkdir -p $X/bins3
mcopy -n -i $X/c3.img '::*.BIN' $X/bins3/ 2> /dev/null && mdel -i $X/c3.img '::*.BIN' && mcopy -o -i $X/c3.img $X/bins3/* ::HISPA/
QEMU_MAS= MEMORIA=64 ESCRIBE=1 DISCO=$X/c3.img ARRANQUE="ordenes registro sinacpi" MODULOS= $AQUI/nucleo32/probar.sh $K ":pausa 3" salir apagar > $X/q5.sal 2>&1
tr -d '\r' < $X/q5.sal > $X/q5.txt
if grep -q "^firmware: .FIRMWARE.RTL872~9\.BIN no reconocido: no se traslada$" $X/q5.txt \
   && grep -q "^firmware: traslado de .FIRMWARE a .HISPA.FIRMWARE: $REAL copiados, 0 ya estaban, 1 no reconocidos$" $X/q5.txt \
   && ! mdir -i $X/c3.img ::HISPA/FIRMWARE/RTL872~9.BIN > /dev/null 2>&1; then
  ok "(TRASLADO-FW) sin \\HISPA\\FIRMWARE.SUM, el de mentira no está en la lista del núcleo y no pasa"
else ko "(TRASLADO-FW) sin \\HISPA\\FIRMWARE.SUM ha pasado algo que no está en la lista:"; grep "^firmware: " $X/q5.txt | head -6 | sed 's/^/        /'; fi
if [ $REAL = 3 ]; then
  if cmp -s <(mcopy -n -i $X/c3.img ::HISPA/FIRMWARE/RTL872~1.BIN - 2> /dev/null) "$FW_REAL/rtl8723bs_config-OBDA8723.bin" \
     && cmp -s <(mcopy -n -i $X/c3.img ::HISPA/FIRMWARE/RTL872~2.BIN - 2> /dev/null) "$FW_REAL/rtl8723bs_fw.bin" \
     && cmp -s <(mcopy -n -i $X/c3.img ::HISPA/FIRMWARE/RTL872~3.BIN - 2> /dev/null) "$FW_REAL/rtl8723bs_nic.bin"; then
    ok "(TRASLADO-FW, FW_REAL) el firmware de verdad (RTL872~1/~2/~3.BIN: config, Bluetooth y Wi-Fi) está en la lista del núcleo y pasa, octeto a octeto"
  else ko "(TRASLADO-FW, FW_REAL) el firmware de verdad no ha pasado a \\HISPA\\FIRMWARE:"; grep "^firmware: " $X/q5.txt | head -6 | sed 's/^/        /'; fi
fi
# y en la memoria USB de arranque (los programas en la raíz: el disco de la parte 3), nunca
if ! grep -q "^firmware: .*copiado a" $X/q1.txt; then ok "(TRASLADO-FW) en la memoria USB de arranque (los programas en la raíz), no se traslada nada"
else ko "(TRASLADO-FW) ha trasladado el firmware de una memoria de arranque"; fi

# ---- 4. un \UART.TXT malo ----
cp $X/e.img $X/m.img
tr -d '\r' < $X/uart.txt | sed -e 's/^uart=1 9090C000/uart=1 00200000/' > $X/malo1.txt
tr -d '\r' < $X/uart.txt | sed -e 's/^mem=9090D084/mem=00300000/' -e 's/FED0D028 FED0E0A8/00400008 FED0E0A8/' > $X/malo2.txt
mcopy -o -i $X/m.img $X/malo1.txt ::UART.TXT
ESCRIBE=1 DISCO=$X/m.img MODULOS= ARRANQUE="ordenes registro sinacpi" $AQUI/nucleo32/probar.sh $K ":pausa 4" salir apagar > $X/m1.sal 2>&1
tr -d '\r' < $X/m1.sal > $X/m1.txt
S=$X/m1.txt
mira "un \\UART.TXT con la UART en la memoria (00200000h): no se usa" \
  "^uart: (.UART\.TXT) la HSUART 1 en 00200000h / 00000000h no es la zona" "^uart: (.UART\.TXT) no dice la UART y su Bluetooth: no se usa$"
if ! grep -q "es un adaptador Bluetooth: lo lleva BT.BIN" $S; then ok "(y no hay Bluetooth de la UART)"; else ko "con la UART en la memoria, se ha usado"; fi
mcopy -o -i $X/m.img $X/malo2.txt ::UART.TXT
ESCRIBE=1 DISCO=$X/m.img MODULOS= ARRANQUE="ordenes registro sinacpi" $AQUI/nucleo32/probar.sh $K ":pausa 4" salir apagar > $X/m2.sal 2>&1
tr -d '\r' < $X/m2.sal > $X/m2.txt
S=$X/m2.txt
mira "un \\UART.TXT con «mem=» fuera de la zona de la UART: NO se escribe" \
  "^uart: (.UART\.TXT) 00300000h := 00000000h (32 bits): NO se escribe: no es de la zona de la UART$"
# (las líneas del núcleo y las de otra tarea pueden salir mezcladas por el
# puerto serie: vale la línea o lo que hace, «enable» a 0)
if grep -q "^uart: (.UART\.TXT) «enable» en 00400008h: NO se escribe: no es una patilla de la GPIO de Bay Trail$" $S || \
   grep -q "^uart: el Bluetooth, encendido de nuevo («enable» 00000000h y «device-wake» FED0D058h" $S; then
  ok "y «enable» fuera de la GPIO de Bay Trail (00400008h): NO se escribe (no se usa esa patilla)"
else ko "«enable» fuera de la GPIO: no dice que no se escribe"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
parte_btmando
}

# (Bluetooth-4) «Probar mandos» (BT /MANDO; Configuración > Mandos de juego):
# sin mando, lo dice y cómo conectarlo. (MANDOS-1) Con el DualShock 4 de
# mentira (tests/tools/usbmando.py, por usb-redir; sus pulsaciones, al paso
# que dice la ventana por el puerto serie): el dibujo «estilo PlayStation»
# con su configuración de fábrica y la Cruz pulsada; «Configurar mando»: las
# casillas, el asistente entero (con la A y la B cambiadas y el botón PS
# saltado), \HISPA\MANDOS.INI; arrancar otra vez: el núcleo la pone (el
# círculo es ahora la A); y el «sencillo» con dos botones y «Mi mando no
# tiene más». Las capturas, a $G (las de la memoria de prueba)
parte_btmando() {
echo "== Hispa-Pentium: «Probar mandos» y «Configurar mando» (BT /MANDO; MANDOS.INI) (Bluetooth-4, MANDOS-1) =="
local X=$P/btmando R=$AQUI/.. S mp r i K N QM c
rm -rf $X; mkdir -p $X
if [ -n "${BT_NUCLEO:-}" ]; then K=$BT_NUCLEO; elif [ -f $P/btuart/SEMILLA.BIN ]; then K=$P/btuart/SEMILLA.BIN; else
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/s.asm > /dev/null && nasm -f bin $X/s.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
  K=$X/SEMILLA.BIN
fi
if ! $AQUI/nucleo32/disco.sh $X/d.img 32 bt > $X/disco.txt 2>&1; then ko "no se hace el disco: $(tail -2 $X/disco.txt)"; return; fi
CAPTURAS=$X DISCO=$X/d.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $K ":pausa 6" ":doble 60 186" ":pausa 4" \
  ":escribe bt /mando" ":tecla ret" ":pausa 5" ":captura sinmando" > $X/a0.sal 2>&1
if [ -f $X/sinmando.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/sinmando.ppm negrita 0 0 800 600 "Probar mandos" negrita 0 0 800 600 "mando conectado." \
     texto 0 0 800 600 "Por Bluetooth: Configuraci" > $X/cap1.txt 2>&1; then ok "«Probar mandos» sin ningún mando: lo dice, y cómo conectarlo (USB y Bluetooth)"
else ko "«Probar mandos» sin mando: $(head -3 $X/cap1.txt 2> /dev/null)"; fi
N=01808080800800000000
QM="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$X/redir,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0"
pulsa() { echo "espera \"paso $1 de\" wait .3 rep $2 wait .5 rep $N wait .4"; }
# (A) la vista y el asistente entero: la A con el círculo y la B con la cruz; el PS, saltado
r="wait 3"
for i in $(seq 100); do r="$r rep 01808080802800000000 wait .25"; done
r="$r rep $N"
r="$r $(pulsa 1 01808080800000000000) $(pulsa 2 01808080800400000000) $(pulsa 3 01808080800600000000) $(pulsa 4 01808080800200000000)"
r="$r $(pulsa 5 01808080804800000000) $(pulsa 6 01808080802800000000) $(pulsa 7 01808080801800000000) $(pulsa 8 01808080808800000000)"
r="$r $(pulsa 9 01808080800801000000) $(pulsa 10 01808080800802000000) $(pulsa 11 0180808080080400FF00) $(pulsa 12 018080808008080000FF)"
r="$r $(pulsa 13 01808080800810000000) $(pulsa 14 01808080800820000000)"
r="$r $(pulsa 16 01FF8080800800000000) $(pulsa 17 01008080800800000000) $(pulsa 18 0180FF80800800000000) $(pulsa 19 01800080800800000000) $(pulsa 20 01808080800840000000)"
r="$r $(pulsa 21 018080FF800800000000) $(pulsa 22 01808000800800000000) $(pulsa 23 01808080FF0800000000) $(pulsa 24 01808080000800000000) $(pulsa 25 01808080800880000000) wait 20"
rm -f $X/redir $X/vivo
eval "USBMANDO_VE=$X/vivo python3 -I $R/tests/tools/usbmando.py $X/redir ds4 $r" > $X/mandoA.mlog 2>&1 &
mp=$!
SERIE_VIVA=$X/vivo CAPTURAS=$X DISCO=$X/d.img ESCRIBE=1 ARRANQUE=escritorio MODULOS= MEMORIA=128 QEMU_MAS="$QM" $AQUI/nucleo32/probar.sh $K \
  ":pausa 6" ":doble 60 186" ":pausa 4" ":escribe bt /mando" ":tecla ret" ":pausa 6" ":captura mandos-1-vista" \
  ":clic 646 272" ":pausa 2" ":captura mandos-2-casillas" ":clic 136 525" ":hasta 40 1 paso 6 de" ":pausa 1" ":captura mandos-3-asistente" \
  ":hasta 60 1 paso 15 de" ":pausa 1" ":captura mandos-4-saltar" ":clic 82 527" ":hasta 60 1 mandos: MANDOS.INI guardado" ":pausa 2" ":captura mandos-5-guardado" > $X/a.sal 2>&1
kill $mp 2> /dev/null
wait $mp 2> /dev/null
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
mira "el mando USB (el DualShock 4 de mentira): el núcleo lo tiene, con su configuración de fábrica" "^usb: mando de juegos 1 (aparato [0-9]*, 054C:09CC): 6 ejes, 14 botones, con cruceta" \
  "^mando: el mando de juegos 1 (USB 054C:09CC): con la configuración de fábrica"
if [ -f $X/mandos-1-vista.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/mandos-1-vista.ppm negrita 0 0 800 600 "Sony DualShock 4 (USB 054C:09CC)" \
     texto 0 0 800 600 "Con la configuraci" negrita 0 0 800 600 "Pulsados: Cruz" negrita 0 0 800 600 "[ Estilo PlayStation ]" texto 0 0 800 600 "Gatillos: L2 0 %, R2 0 %" > $X/cap2.txt 2>&1; then
  ok "(MANDOS-1) «Probar mandos»: el dibujo «estilo PlayStation», la configuración de fábrica y la Cruz pulsada (rellena y en «Pulsados: Cruz»)"
else ko "«Probar mandos» con el mando: $(head -3 $X/cap2.txt 2> /dev/null)"; fi
if [ -f $X/mandos-2-casillas.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/mandos-2-casillas.ppm negrita 0 0 800 600 "Tiene cruceta" \
     negrita 0 0 800 600 "Tiene gatillos (L2 y R2)" negrita 0 0 800 600 "Dos" texto 0 0 800 600 "Ninguna" > $X/cap3.txt 2>&1; then
  ok "«Configurar mando»: la pantalla de casillas (lo marcado, en negrita y con la palomita; lo que no, con la X)"
else ko "las casillas: $(head -3 $X/cap3.txt 2> /dev/null)"; fi
if [ -f $X/mandos-4-saltar.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/mandos-4-saltar.ppm negrita 0 0 800 600 "Paso 15 de 25: Pulse" \
     texto 0 0 800 600 "Mi mando" texto 0 0 800 600 "Saltar" > $X/cap4.txt 2>&1; then
  ok "el asistente: «Paso 15 de 25: Pulse el botón PS (el del centro)», con la lista y «Saltar» / «Mi mando no tiene más»"
else ko "el asistente: $(head -3 $X/cap4.txt 2> /dev/null)"; fi
mira "el asistente paso a paso: lo que se toca en cada uno (la A con el círculo, la B con la cruz, el L2 por su eje), el PS saltado, y guardado" \
  "^bt: mando: «Configurar mando» (USB 054C:09CC, Estilo PlayStation): 25 pasos" "^bt: mando: hecho: Cruceta: arriba = cruceta 0" \
  "^bt: mando: hecho: Cruz = botón 3" "^bt: mando: hecho: Círculo = botón 2" "^bt: mando: hecho: L2 = eje Rx" "^bt: mando: hecho: Palanca izq.: izquierda = eje X (al revés)" \
  "^bt: mando: saltado: PS (no lo tiene)" "^bt: mando: hecho: R3 = botón 12" "^mandos: MANDOS.INI guardado (el mando de juegos 1)" \
  "^mando: el mando de juegos 1 (USB 054C:09CC): con su configuración (MANDOS.INI)"
c=$( (MTOOLS_SKIP_CHECK=1 mtype -i $X/d.img ::HISPA/MANDOS.INI 2> /dev/null || MTOOLS_SKIP_CHECK=1 mtype -i $X/d.img ::MANDOS.INI 2> /dev/null) | tr -d '\r')
if echo "$c" | grep -qx "Mando=USB 054C:09CC|102,101,100,103,104,105,206,208,108,109,10A,10B,0,10D,300,304,306,302,200,201,202,203,204,205,20A,20B,0,0,0,0,0,21F"; then
  ok "MANDOS.INI: el mando por su VID:PID y de dónde sale cada control (la A, el botón 3: el círculo; el PS, «no tiene»; el panel, el de fábrica)"
else ko "MANDOS.INI no es lo que se ha configurado: $(echo "$c" | tail -1)"; fi
# (B) arrancar otra vez: el núcleo la lee y la pone (el círculo da la A: la Cruz del dibujo)
r="wait 3"
for i in $(seq 60); do r="$r rep 01808080804800000000 wait .25"; done
rm -f $X/redir
python3 -I $R/tests/tools/usbmando.py $X/redir ds4 $r > $X/mandoB.mlog 2>&1 &
mp=$!
CAPTURAS=$X DISCO=$X/d.img ESCRIBE=1 ARRANQUE=escritorio MODULOS= MEMORIA=128 QEMU_MAS="$QM" $AQUI/nucleo32/probar.sh $K \
  ":pausa 6" ":doble 60 186" ":pausa 4" ":escribe bt /mando" ":tecla ret" ":pausa 6" ":captura mandos-6-otra-vez" ":clic 646 184" ":raton 10 300" ":pausa 2" ":captura mandos-6b-estilo-xbox" > $X/b.sal 2>&1
kill $mp 2> /dev/null
wait $mp 2> /dev/null
tr -d '\r' < $X/b.sal > $X/b.txt
S=$X/b.txt
mira "arrancar otra vez: el núcleo lee MANDOS.INI y se la pone al mando" "^mandos: 1 configurados (MANDOS.INI)" \
  "^mando: el mando de juegos 1 (USB 054C:09CC): con su configuración (MANDOS.INI)"
if [ -f $X/mandos-6-otra-vez.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/mandos-6-otra-vez.ppm texto 0 0 800 600 "Configurado por usted (MANDOS.INI)" \
     negrita 0 0 800 600 "Pulsados: Cruz" > $X/cap5.txt 2>&1; then
  ok "y los juegos lo ven con ella: el círculo pulsado es la A (la Cruz del dibujo, «Configurado por usted»)"
else ko "otra vez: $(head -3 $X/cap5.txt 2> /dev/null)"; fi
if [ -f $X/mandos-6b-estilo-xbox.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/mandos-6b-estilo-xbox.ppm negrita 0 0 800 600 "[ Estilo Xbox ]" \
     negrita 0 0 800 600 "Pulsados: A" texto 0 0 800 600 "Gatillos: LT 0 %, RT 0 %" > $X/cap5b.txt 2>&1; then
  ok "el dibujo «estilo Xbox»: la misma A (el de abajo), con los nombres de ese dibujo"
else ko "el estilo Xbox: $(head -3 $X/cap5b.txt 2> /dev/null)"; fi
# (C) un mando sencillo (la cruceta y dos botones): «Sencillo» y «Mi mando no tiene más»
r="wait 3 rep $N"
r="$r $(pulsa 1 01808080800000000000) $(pulsa 2 01808080800400000000) $(pulsa 3 01808080800600000000) $(pulsa 4 01808080800200000000)"
r="$r $(pulsa 5 01808080802800000000) $(pulsa 6 01808080804800000000) wait 20"
rm -f $X/redir $X/vivo
eval "USBMANDO_VE=$X/vivo python3 -I $R/tests/tools/usbmando.py $X/redir ds4 $r" > $X/mandoC.mlog 2>&1 &
mp=$!
SERIE_VIVA=$X/vivo CAPTURAS=$X DISCO=$X/d.img ESCRIBE=1 ARRANQUE=escritorio MODULOS= MEMORIA=128 QEMU_MAS="$QM" $AQUI/nucleo32/probar.sh $K \
  ":pausa 6" ":doble 60 186" ":pausa 4" ":escribe bt /mando" ":tecla ret" ":pausa 6" ":clic 646 272" ":pausa 2" ":clic 575 140" ":pausa 1" \
  ":captura mandos-7-casillas-sencillo" ":clic 136 525" ":hasta 40 1 paso 7 de" ":pausa 1" ":captura mandos-8-sencillo-paso-7" \
  ":clic 240 527" ":hasta 30 1 mandos: MANDOS.INI guardado" ":pausa 2" ":captura mandos-9-sencillo" > $X/c.sal 2>&1
kill $mp 2> /dev/null
wait $mp 2> /dev/null
tr -d '\r' < $X/c.sal > $X/c.txt
S=$X/c.txt
mira "«Sencillo»: 13 pasos (sin palancas ni gatillos), la cruceta y dos botones, y «Mi mando no tiene más»" \
  "^bt: mando: «Configurar mando» (USB 054C:09CC, Sencillo): 13 pasos" "^bt: mando: hecho: botón 2 = botón 3" "^bt: mando: «Mi mando no tiene más» en el paso 7"
c=$( (MTOOLS_SKIP_CHECK=1 mtype -i $X/d.img ::HISPA/MANDOS.INI 2> /dev/null || MTOOLS_SKIP_CHECK=1 mtype -i $X/d.img ::MANDOS.INI 2> /dev/null) | tr -d '\r')
if echo "$c" | grep -qx "Mando=USB 054C:09CC|101,102,0,0,0,0,0,0,0,0,0,0,0,10D,300,304,306,302,0,0,0,0,0,0,0,0,0,0,0,0,0,201D"; then
  ok "MANDOS.INI: el mismo mando, una sola línea, ahora con la cruceta y dos botones (lo demás, «no tiene»)"
else ko "MANDOS.INI tras el sencillo: $(echo "$c" | tail -1)"; fi
if [ -f $X/mandos-9-sencillo.ppm ] && python3 -I $AQUI/nucleo32/mira_captura.py $X/mandos-9-sencillo.ppm negrita 0 0 800 600 "[ Sencillo ]" \
     notexto 0 0 800 600 "Select" > $X/cap6.txt 2>&1; then
  ok "el dibujo «sencillo», sin lo que no tiene (ni Select ni Start)"
else ko "el sencillo: $(head -3 $X/cap6.txt 2> /dev/null)"; fi
[ -n "$G" ] && cp $X/mandos-*.ppm $X/sinmando.ppm $G/ 2> /dev/null
[ -n "${BT_GUARDA:-}" ] && cp $X/mandos-*.ppm $X/*.txt "$BT_GUARDA"/ 2> /dev/null
}
