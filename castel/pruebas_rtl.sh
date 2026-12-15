# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_rtl.sh - (RTL8723BS) la parte 57 de pruebas.sh (SOLO=rtl), que lee
# este archivo («.»): la función parte_rtl, con los ayudantes de pruebas.sh
# (ok, ko, mira, saca) y sus carpetas ($AQUI, $P, $G).
#
# El Wi-Fi de las tabletas Bay Trail: la Realtek RTL8723BS por SDIO
# (wifi/nucleo/sdio.c, radio_rtl.c, radio_rtl_pc.c; acpi/pentium/sdio.c).
# QEMU no tiene SDIO ni esta tarjeta: un modelo (tests/wifi/rtl_sim.c) de la
# controladora SDHCI, la tarjeta SDIO y el chip, con el punto de acceso de
# mentira detrás:
#   1. en el anfitrión (build/rtl_prueba): el SDIO (CMD5, CMD3, CMD7, el CCCR,
#      el CIS, 4 bits, 50 MHz, la función 1), el EFUSE, el firmware (uno de
#      mentira; con RTL_FW=rtl8723bs_nic.bin, también el de verdad), las
#      tablas, la antena, buscar redes, WPA2, ARP, DHCP y las renovaciones; y
#      el chip apagado (no contesta a CMD5) y un archivo que no es el firmware;
#   2. en QEMU, WIFISIM.BIN con «chiprtl» (el modelo dentro): RED.BIN lo pone
#      en marcha, el firmware sale de \FIRMWARE (con su nombre largo), busca,
#      conecta con WPA2, DHCP y cinco PING;
#   3. sin el firmware: lo dice (dónde ha buscado, de dónde se baja) y deja
#      el DIAGNÓSTICO en WIFI.LOG;
#   4. ACPI.BIN con una SSDT como la de una tableta (tests/acpi/hazsdhci.py
#      «sdio»: la SDIO INT33BB, su hijo OBDA8723, la controladora GPIO SUS
#      INT33FC y los _PS0 que mueven la patilla 26 por una región
#      GeneralPurposeIo): atiende esas regiones y aprende en \SDIO.TXT la
#      controladora, su «BAR1», el chip y las escrituras en la patilla (con
#      la espera de 20 ms); y WIFI.BIN las lee en el arranque siguiente.
parte_rtl() {
echo "== Hispa-Pentium: el Wi-Fi por SDIO de las tabletas Bay Trail (Realtek RTL8723BS, contra un modelo) (RTL8723BS) =="
local X=$P/rtl S U k
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
# ---- 1. en el anfitrión ----
if make -s -C $AQUI/.. build/rtl_prueba > $X/make.txt 2>&1; then
  if $AQUI/../build/rtl_prueba > $X/anf.txt 2>&1 && grep -q ", 0 fallos$" $X/anf.txt; then ok "(RTL8723BS) en el anfitrión, el SDIO y el controlador contra el modelo: $(tail -1 $X/anf.txt)"
  else ko "(RTL8723BS) build/rtl_prueba falla:"; grep "FALLA\|MODELO" $X/anf.txt | head -8 | sed 's/^/        /'; fi
  if [ -n "${RTL_FW:-}" ]; then
    if $AQUI/../build/rtl_prueba "$RTL_FW" > $X/anf2.txt 2>&1 && grep -q ", 0 fallos$" $X/anf2.txt; then ok "(RTL8723BS) y con el firmware de verdad ($RTL_FW): $(tail -1 $X/anf2.txt)"
    else ko "(RTL8723BS) con el firmware de verdad falla:"; grep "FALLA\|MODELO" $X/anf2.txt | head -8 | sed 's/^/        /'; fi
  fi
else ko "(RTL8723BS) no se hace build/rtl_prueba: $(tail -3 $X/make.txt)"; fi
# ---- 2. WIFISIM.BIN con «chiprtl», en QEMU ----
if ! $AQUI/nucleo32/disco.sh $X/d.img 16 red wifisim > $X/disco.txt 2>&1 || ! bash $AQUI/nucleo32/wifi/hacer.sh $X/WIFISIM.BIN chiprtl > $X/hacer.txt 2>&1; then
  ko "(RTL8723BS) no se pueden hacer el disco o WIFISIM.BIN: $(tail -2 $X/disco.txt) $(tail -2 $X/hacer.txt)"
  return
fi
# un firmware de mentira, con la cabecera de la 8723B (5301h, versión 35)
python3 -I -c '
import sys
b = bytearray((k * 131 + (k >> 7)) & 255 for k in range(32108))
b[0:32] = bytes(32); b[0] = 1; b[1] = 0x53; b[2] = 0x10; b[4] = 0x23
open(sys.argv[1], "wb").write(b)' $X/rtl8723bs_nic.bin
printf 'WifiSimulada=CHIP\r\n' > $X/RED.INI
cp $X/d.img $X/k.img
mcopy -o -i $X/k.img $X/WIFISIM.BIN ::WIFI.BIN && mcopy -o -i $X/k.img $X/RED.INI :: && mmd -i $X/k.img ::FIRMWARE && mcopy -i $X/k.img $X/rtl8723bs_nic.bin ::FIRMWARE/
MEMORIA=64 DISCO=$X/k.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh "" "redwifi /estado" ":pausa 8" "redwifi /conectar HispaPrueba" "clave de prueba" ":pausa 2" \
  "ping -n 5 192.168.77.1" ":pausa 5" > $X/k.sal 2>&1
tr -d '\r' < $X/k.sal > $X/k.txt
S=$X/k.txt
mira "(RTL8723BS) WIFISIM.BIN: el SDIO y la RTL8723BS en el anillo 3 (la controladora, el modelo); el firmware, de \\FIRMWARE con su nombre largo" \
  "^wifi: Se usa la radio de las Realtek RTL8723BS por SDIO" "^wifi: Firmware de la Realtek: \([A-Z]:\)\{0,1\}.FIRMWARE.rtl8723bs_nic\.bin, 32108 octetos (versión 35\.0)$" \
  "^wifi: sdio: RCA 0001; CCCR 3, SDIO 4, SD 3; capacidades 13; fabricante 024C, tarjeta B723" "^wifi: sdio: lista: 4 bits, 50000 kHz (alta velocidad)" \
  "^wifi: rtl: MAC 40:9F:38:8B:23:01; cristal 22" "^wifi: rtl: firmware 35\.0 (firma 5301, 32108 octetos) en marcha" "^wifi: PASO 3 de 3 hecho: radio en marcha" \
  "^red: Wi-Fi Realtek RTL8723BS (SDIO)$"
mira "(RTL8723BS) y con ella: buscar, WPA2, DHCP y cinco PING sin perder ninguno" "^wifi:   \.\.\.:00:01 canal  6  -46 dBm WPA2" "^wifi: 802\.11: CONECTADO a «HispaPrueba»$" \
  "red: DHCP: IP 192\.168\.77\.10" "^    Paquetes: enviados = 5, recibidos = 5, perdidos = 0"
if grep -q "MODELO:" $S; then ko "(RTL8723BS) el modelo ha visto algo mal:"; grep "MODELO:" $S | head -5 | sed 's/^/        /'; else ok "(RTL8723BS) y el modelo no ha visto nada mal (ni una queja)"; fi
# ---- 2 bis. (0.8.18, TRASLADO-FW) como el Acer de Carlos con la 0.8.17 tras
# «Actualizar todo»: un sistema INSTALADO (los programas y RED.INI en \HISPA)
# con cuentas y el firmware solo en C:\FIRMWARE con el nombre corto de INSTALAR
# (RTL872~1.BIN). Con cuentas, WIFI.BIN solo mira \HISPA\FIRMWARE: el núcleo
# 0.8.18 lo traslada ahí al arrancar y el Wi-Fi arranca y conecta ----
# (el firmware de mentira no está en la lista del núcleo: su suma, en
# \HISPA\FIRMWARE.SUM, la de la zona protegida; el de verdad sí lo está)
cp $X/d.img $X/i.img
printf 'HISPA-USUARIOS 1\r\nu=1|A|0|1|PRUEBA|Prueba|\r\n' > $X/USUARIOS.TXT
(cd $X && sha256sum rtl8723bs_nic.bin | sed 's/$/\r/') > $X/FIRMWARE.SUM
rm -rf $X/bins; mkdir -p $X/bins
mcopy -o -i $X/i.img $X/WIFISIM.BIN ::WIFI.BIN && mcopy -o -i $X/i.img $X/RED.INI :: && mmd -i $X/i.img ::FIRMWARE ::HISPA \
  && mcopy -i $X/i.img $X/rtl8723bs_nic.bin ::FIRMWARE/RTL872~1.BIN && mcopy -o -i $X/i.img $X/USUARIOS.TXT $X/FIRMWARE.SUM ::HISPA/ \
  && mcopy -n -i $X/i.img '::*.BIN' ::RED.INI $X/bins/ && mdel -i $X/i.img '::*.BIN' ::RED.INI && mcopy -o -i $X/i.img $X/bins/* ::HISPA/
MEMORIA=64 ESCRIBE=1 DISCO=$X/i.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh "" "redwifi /estado" ":pausa 8" "redwifi /conectar HispaPrueba" "clave de prueba" ":pausa 2" \
  "ping -n 3 192.168.77.1" ":pausa 4" > $X/i.sal 2>&1
tr -d '\r' < $X/i.sal > $X/i.txt
S=$X/i.txt
mira "(TRASLADO-FW) sistema instalado con cuentas y el firmware en C:\\FIRMWARE\\RTL872~1.BIN: el núcleo lo copia a \\HISPA\\FIRMWARE, WIFI.BIN lo lee ahí y el Wi-Fi conecta" \
  "^firmware: .FIRMWARE.RTL872~1\.BIN (32108 octetos), copiado a .HISPA.FIRMWARE" \
  "^wifi: Firmware de la Realtek: \([A-Z]:\)\{0,1\}.HISPA.FIRMWARE.RTL872~1\.BIN, 32108 octetos (versión 35\.0)$" "^wifi: PASO 3 de 3 hecho: radio en marcha" \
  "^wifi: 802\.11: CONECTADO a «HispaPrueba»$" "^    Paquetes: enviados = 3, recibidos = 3, perdidos = 0"
if cmp -s <(mcopy -n -i $X/i.img ::HISPA/FIRMWARE/RTL872~1.BIN - 2> /dev/null) $X/rtl8723bs_nic.bin; then ok "(TRASLADO-FW) y en el disco, octeto a octeto, en \\HISPA\\FIRMWARE"
else ko "(TRASLADO-FW) \\HISPA\\FIRMWARE\\RTL872~1.BIN no está o no es el de C:\\FIRMWARE"; fi
# ---- 3. sin el firmware ----
cp $X/d.img $X/f.img
mcopy -o -i $X/f.img $X/WIFISIM.BIN ::WIFI.BIN && mcopy -o -i $X/f.img $X/RED.INI ::
MEMORIA=64 ESCRIBE=1 DISCO=$X/f.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh "" ":pausa 3" "ipconfig" ":pausa 8" "redwifi /estado" ":pausa 2" > $X/f.sal 2>&1
tr -d '\r' < $X/f.sal > $X/f.txt
S=$X/f.txt
mira "(RTL8723BS) sin rtl8723bs_nic.bin: lo dice, dónde lo ha buscado y de dónde se baja; y el DIAGNÓSTICO, en WIFI.LOG" \
  "^wifi: ERROR: FALTA EL FIRMWARE de la Realtek RTL8723BS (rtl8723bs_nic\.bin" "^wifi: ERROR:   Se ha buscado rtl8723bs_nic\.bin (y cualquier \.BIN con su cabecera) en: X:.FIRMWARE C:.FIRMWARE C:.HISPA.FIRMWARE$" \
  "^wifi: ERROR:   Póngalo en X:.FIRMWARE.rtl8723bs_nic\.bin de la memoria USB" "linux-firmware\.git/tree/rtlwifi" \
  "^wifi: ==== DIAGN.STICO: la tarjeta está, pero no se ha podido poner en marcha ====$" "^wifi: Tarjeta: Realtek RTL8723BS (SDIO); controlador: Realtek"
# ---- 4. ACPI.BIN aprende la SDIO y cómo se enciende el chip; WIFI.BIN lo lee ----
if ! bash $AQUI/../acpi/pentium/hacer.sh $X/ACPI.BIN > $X/acpi.txt 2>&1 || ! bash $AQUI/nucleo32/wifi/hacer.sh $X/WIFI.BIN > $X/hacer2.txt 2>&1; then
  ko "(RTL8723BS) no se hacen ACPI.BIN o WIFI.BIN: $(tail -1 $X/acpi.txt) $(tail -1 $X/hacer2.txt)"
  return
fi
python3 -I $AQUI/../tests/acpi/hazsdhci.py FEBF1000 $X/sdio.aml sdio
$AQUI/nucleo32/disco.sh $X/u.img 32 red > $X/disco32.txt 2>&1
mcopy -o -i $X/u.img $X/ACPI.BIN ::ACPI.BIN && mcopy -o -i $X/u.img $X/WIFI.BIN ::WIFI.BIN && mcopy -o -i $X/u.img $X/RED.INI :: \
  && mmd -i $X/u.img ::FIRMWARE && mcopy -i $X/u.img $X/rtl8723bs_nic.bin ::FIRMWARE/
U="-device qemu-xhci,id=u -drive id=mu,file=$X/u.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu"
ESCRIBE=1 MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro fichaequipo" QEMU_MAS="$U -acpitable file=$X/sdio.aml" $AQUI/nucleo32/probar.sh "" \
  ":pausa 12" salir apagar > $X/aprende.sal 2>&1
tr -d '\r' < $X/aprende.sal > $X/aprende.txt
S=$X/aprende.txt
mira "(RTL8723BS) ACPI.BIN: la SDIO (INT33BB), su _PS0 y el de su hijo (OBDA8723), con la patilla de la controladora GPIO SUS (INT33FC _UID 3) por la región GeneralPurposeIo" \
  "^ACPI: SDIO: controladora GPIO ._SB.GPO2: SUS, registros en FED0E000h$" "^ACPI: SDIO: ._SB.GPO2 patilla 26 (FED0E168h) := 0$" "^ACPI: SDIO: ._SB.GPO2 patilla 26 (FED0E168h) := 1$" \
  "^ACPI: SDIO: _PS0 de ._SB_\.SDHC: hecho$" "^ACPI: SDIO: hijo ._SB_\.SDHC\.RTLW OBDA8723 (dirección 1)$" "^ACPI: SDIO: _PS0 de ._SB_\.SDHC\.RTLW: hecho$" \
  "^ACPI: SDIO: lo aprendido, en .SDIO\.TXT ([0-9]* octetos: la controladora en FEB00000h, BAR1 FEB01000h, OBDA8723, 3 escrituras en las patillas)$"
# (0.8.12) «fichaequipo» (la entrada con ACPI de la memoria del Acer One 10): la
# ficha técnica en X:\EQUIPO y, en el registro, los aparatos de las I2C
mira "(0.8.12) «fichaequipo»: ACPI.BIN deja en el registro los aparatos de las I2C (el acelerómetro y la pantalla táctil, con _HID, _STA y su I2cSerialBus) y la ficha en \\EQUIPO" \
  "^ACPI: I2C (ficha): ._SB_\.I2C5\.ACCL _HID BOSC0200, _STA Fh: I2cSerialBus 18h a 400000 Hz por ._SB\.I2C5, Interrupt 70$" \
  "^ACPI: I2C (ficha): ._SB_\.I2C5\.TCSC _HID MSSL1680, _STA 0h: I2cSerialBus 40h a 400000 Hz por ._SB\.I2C5$" \
  "^ACPI: I2C (ficha): 2 aparatos en las I2C o de pantalla táctil y acelerómetro conocidos$" "^ACPI: (TERMO) en .EQUIPO: [0-9]* tablas ACPI y la lista PCI$"
if mdir -i $X/u.img ::EQUIPO 2> /dev/null | grep -q "^DSDT *BIN" && mdir -i $X/u.img ::EQUIPO 2> /dev/null | grep -q "^SSDT1 *BIN" \
  && mdir -i $X/u.img ::EQUIPO 2> /dev/null | grep -q "^PCI *TXT" && ! mdir -i $X/u.img ::TERMO > /dev/null 2>&1; then
  ok "(0.8.12) y en X:\\EQUIPO, DSDT.BIN, las SSDT y PCI.TXT (sin \\TERMO: el Termómetro no se ha abierto)"
else ko "(0.8.12) X:\\EQUIPO no tiene la ficha:"; mdir -i $X/u.img ::EQUIPO 2>&1 | sed 's/^/        /' | head -8; fi
saca $X/u.img SDIO.TXT $X/sdio.txt
tr -d '\r' < $X/sdio.txt > $X/sdio2.txt 2> /dev/null
k=$(sed -n 's/^espera=\([0-9]*\)$/\1/p' $X/sdio2.txt | head -1)
if grep -q "^equipo=[0-9A-F]\{8\} [0-9A-F]\{8\}$" $X/sdio2.txt && grep -q "^sdio=FEB00000 0$" $X/sdio2.txt && grep -q "^sdio1=FEB01000$" $X/sdio2.txt \
  && grep -q "^hijo=OBDA8723$" $X/sdio2.txt && [ "$(grep -c "^gpio=FED0E168 [0-9A-F]\{8\} 32$" $X/sdio2.txt)" = 3 ] && [ "${k:-0}" -ge 10 ] && [ "${k:-0}" -le 80 ]; then
  ok "(RTL8723BS) \\SDIO.TXT: el equipo, la controladora y su BAR1, el chip y las tres escrituras en la patilla, con la espera de 20 ms del _PS0 ($k ms medidos; el reloj de QEMU, cargado, se queda corto)"
else ko "(RTL8723BS) \\SDIO.TXT no es como debe:"; sed 's/^/        /' $X/sdio2.txt 2> /dev/null | head -12; mdir -i $X/u.img :: 2>&1 | grep -i "txt" | sed 's/^/        /'; fi
if ! grep -q "excepción\|\*\*\*\|ACPI Error\|ACPI Exception" $S; then ok "(RTL8723BS) ni una excepción del núcleo ni un error de ACPICA"
else ko "(RTL8723BS) hay excepciones o errores de ACPICA:"; grep "excepción\|\*\*\*\|ACPI Error\|ACPI Exception" $S | head -4 | sed 's/^/        /'; fi
# el arranque siguiente, sin ACPI: WIFI.BIN (el de verdad; RED.BIN lo pone en
# marcha con WifiSimulada=CHIP) usa \SDIO.TXT: la controladora a D0 por su
# BAR1, las escrituras repetidas; en QEMU no hay nada en FEB00000
ESCRIBE=1 MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sinacpi" QEMU_MAS="$U" $AQUI/nucleo32/probar.sh "" "ipconfig" ":pausa 10" salir apagar > $X/usa.sal 2>&1
tr -d '\r' < $X/usa.sal > $X/usa.txt
S=$X/usa.txt
mira "(RTL8723BS) y en el arranque siguiente, sin ACPI: WIFI.BIN lee \\SDIO.TXT (de este equipo), repite las escrituras y va a la controladora aprendida" \
  "^wifi: rtl: .SDIO\.TXT (lo aprendido de ACPI en este equipo): la controladora SDIO en FEB00000, el chip: OBDA8723; 3 escrituras para encenderla (y el chip)$" \
  "^wifi: rtl: FED0E168 := [0-9A-F]\{8\}" "^wifi: rtl: la controladora SDIO, en FEB00000 (de ACPI (.SDIO\.TXT))"
# (AUDITORÍA V3) un \SDIO.TXT malo: una escritura en la memoria (la del
# núcleo) y otra en el APIC: no se hacen (las de la patilla, sí); y con la
# controladora en el APIC, no se usa nada
cp $X/u.img $X/um.img
{ tr -d '\r' < $X/sdio2.txt; printf 'mem=00100000 DEADBEEF 32\ngpio=FEE000B0 00000000 32\n'; } | sed 's/$/\r/' > $X/SDIOMAL.TXT
mcopy -o -i $X/um.img $X/SDIOMAL.TXT ::SDIO.TXT
UM=$(echo "$U" | sed "s|$X/u.img|$X/um.img|")
ESCRIBE=1 MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sinacpi" QEMU_MAS="$UM" $AQUI/nucleo32/probar.sh "" "ipconfig" ":pausa 10" salir apagar > $X/um.sal 2>&1
tr -d '\r' < $X/um.sal > $X/um.txt
S=$X/um.txt
mira "(auditoría) un \\SDIO.TXT con escrituras en la memoria y en el APIC: no se hacen; las de la patilla, sí" \
  "rtl: .SDIO\.TXT: 00100000 := DEADBEEF: NO se escribe" "rtl: .SDIO\.TXT: FEE000B0 := 00000000: NO se escribe" "^wifi: rtl: FED0E168 := [0-9A-F]\{8\}"
if ! grep -q "^wifi: rtl: 00100000 := \|^wifi: rtl: FEE000B0 := " $S; then ok "(auditoría) ni DEADBEEF en la memoria ni nada en el APIC"; else ko "(auditoría) WIFI.BIN ha escrito lo del \\SDIO.TXT malo"; fi
{ tr -d '\r' < $X/sdio2.txt | sed 's/^sdio=FEB00000/sdio=FEE00000/'; } | sed 's/$/\r/' > $X/SDIOMAL2.TXT
mcopy -o -i $X/um.img $X/SDIOMAL2.TXT ::SDIO.TXT
ESCRIBE=1 MODULOS= ARRANQUE="ordenes escritura=usb unidad=X registro sinacpi" QEMU_MAS="$UM" $AQUI/nucleo32/probar.sh "" "ipconfig" ":pausa 10" salir apagar > $X/um2.sal 2>&1
tr -d '\r' < $X/um2.sal > $X/um2.txt
S=$X/um2.txt
mira "(auditoría) y con la controladora en el APIC (sdio=FEE00000; en la memoria la para el núcleo: la 95 no da la RAM): no se usa nada de él" "rtl: .SDIO\.TXT: la controladora en FEE00000 / FEB01000 no es la zona de un aparato"
if ! grep -q "^wifi: rtl: FED0E168 := " $S; then ok "(auditoría) y no se repite ninguna escritura"; else ko "(auditoría) con la controladora mala, se escribe igual"; fi
}
