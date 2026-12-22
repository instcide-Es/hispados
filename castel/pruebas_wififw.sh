# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_wififw.sh - (FW-DESCARGA) la parte 90 de pruebas.sh (SOLO=wififw),
# que lee este archivo («.»): la función parte_wififw, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, saca, sano) y sus carpetas ($AQUI, $P, $G).
#
# «Descargar el firmware de la Wi-Fi» (FWINTEL.BIN, nucleo32/ufwintel.cas; el
# servicio Wi-Fi lo guarda: nucleo32/wifi/firmware.c), contra el kernel.org
# de mentira (nucleo32/wifi/servidor_fw.py: HTTPS con una raíz de prueba en
# \RAICES) y una Intel 7260 de mentira (el WIFI.BIN «fwprueba»: la base de las
# direcciones, el nombre, los tamaños y las huellas, de \FWPRUEBA.TXT). NUNCA
# el firmware de verdad: un .ucode DE MENTIRA (cabecera TLV de iwlwifi y
# octetos al azar) y una licencia de mentira, cuyas huellas solo están aquí.
#   1. con red, en la Consola: falta (REDWIFI /ESTADO y FWINTEL /ESTADO lo
#      dicen); «Cancelar» (Intro solo) no baja el .ucode ni guarda nada; la
#      licencia que no cuadra no se enseña; una página web, un tamaño de más
#      (con Content-Length y en trozos) y una huella mala se rechazan y no
#      queda nada; aceptado, el .ucode y la licencia quedan en \FIRMWARE,
#      octeto a octeto, y WIFI.BIN lo lee sin reiniciar; el agente, genérico;
#   2. ya está: ni REDWIFI ni FWINTEL lo ofrecen, y no se pide nada a nadie;
#   3. sin red: las instrucciones (el nombre exacto, la carpeta FIRMWARE, las
#      direcciones) y copiarlo de una memoria USB (comprobado igual);
#   4. el escritorio: el botón en la ventana del Wi-Fi, la ventana con la
#      licencia y «Cancelar» por omisión (Intro cancela); sin red, los
#      códigos QR (con zbarimg, si lo hay, se leen: las direcciones);
#   5. un sistema instalado con cuentas: lo guarda WIFI.BIN en
#      C:\HISPA\FIRMWARE (Biblio2, normal, lo pide y acepta), y Biblio2 no
#      puede escribir ahí directamente.

parte_wififw() {
echo "== (FW-DESCARGA) «Descargar el firmware de la Wi-Fi»: FWINTEL.BIN contra un kernel.org de mentira (sin firmware de verdad) =="
local X=$P/wififw SPID hechos=1 S U N SINRED="-netdev user,id=n0 -device e1000,netdev=n0,id=nic0"
rm -rf $X; mkdir -p $X/srv
export MTOOLS_SKIP_CHECK=1
bash $AQUI/nucleo32/wifi/hacer.sh $X/WIFIP.BIN fwprueba > $X/hacer.txt 2>&1 || hechos=0
python3 -I $AQUI/nucleo32/wifi/servidor_fw.py $X/srv > $X/srv.txt 2>&1 &
SPID=$!
for _ in $(seq 150); do [ -s $X/srv/puertos ] && break; sleep 0.1; done
[ -s $X/srv/puertos ] || hechos=0
N=iwlwifi-7260-17.ucode
printf 'WifiSimulada=CHIP\r\n' > $X/RED.INI
$AQUI/nucleo32/disco.sh $X/d.img 32 red tls wifi > $X/disco.txt 2>&1 && mmd -i $X/d.img ::RAICES && mcopy -i $X/d.img $X/srv/RAIZ.CER ::RAICES/PRUEBA.CER \
  && mcopy -i $X/d.img $X/srv/FWPRUEBA.TXT :: && mcopy -o -i $X/d.img $X/WIFIP.BIN ::WIFI.BIN && mcopy -o -i $X/d.img $X/RED.INI :: || hechos=0
if [ $hechos != 1 ]; then ko "(FW-DESCARGA) no se han podido hacer el WIFI.BIN de prueba, el servidor o el disco: $(tail -n 2 $X/hacer.txt) $(tail -n 2 $X/srv.txt) $(tail -n 2 $X/disco.txt)"; kill $SPID 2> /dev/null; return; fi
if mdir -i $X/d.img ::FIRMWARE > /dev/null 2>&1 || mdir -i $X/d.img '::*.UCO' > /dev/null 2>&1 || mdir -i $X/d.img '::*.ucode' > /dev/null 2>&1; then ko "(FW-DESCARGA) el disco de prueba ya lleva un firmware: no debe"
else ok "(FW-DESCARGA) el disco (red, TLS, Wi-Fi con FWINTEL.BIN y la raíz de prueba) no lleva ningún firmware de Intel; el servidor sirve uno de mentira ($(stat -c %s $X/srv/FALSO.UCO) octetos)"; fi

# ---- 1. con red, en la Consola: falta, Cancelar, lo que se rechaza y lo bueno ----
echo "bueno licmala html grande trozos huella bueno" > $X/srv/modos
: > $X/srv/pedidos
cp $X/d.img $X/a.img
MEMORIA=128 ESCRIBE=1 DISCO=$X/a.img ARRANQUE=ordenes MODULOS= QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" ":pausa 4" \
  "redwifi /estado" ":hasta 90 1 FALTA EL FIRMWARE de la tarjeta" ":pausa 1" "redwifi /estado" ":pausa 2" "fwintel /estado" ":pausa 1" \
  "fwintel" ":hasta 60 1 Escriba SI y pulse Intro" ":tecla ret" ":pausa 2" \
  "fwintel" ":hasta 60 1 no se sigue" ":pausa 1" \
  "fwintel" ":hasta 60 2 Escriba SI y pulse Intro" "SI" ":hasta 60 1 se ha rechazado" ":pausa 1" \
  "fwintel" ":hasta 60 3 Escriba SI y pulse Intro" "SI" ":hasta 60 1 pasa del tope" ":pausa 1" \
  "fwintel" ":hasta 60 4 Escriba SI y pulse Intro" "SI" ":hasta 90 2 pasa del tope" ":pausa 1" \
  "fwintel" ":hasta 60 5 Escriba SI y pulse Intro" "SI" ":hasta 90 1 lo llegado se ha borrado" ":pausa 1" \
  "dir \\firmware" ":pausa 1" \
  "fwintel" ":hasta 60 6 Escriba SI y pulse Intro" "SI" ":hasta 90 1 Hecho: " ":pausa 8" \
  "redwifi /estado" ":pausa 2" "fwintel /estado" ":pausa 1" "dir \\firmware" ":pausa 1" > $X/a.sal 2>&1
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
mira "(FW-DESCARGA) la Intel 7260 de mentira sin su firmware: WIFI.BIN lo dice (con el botón), REDWIFI /ESTADO y FWINTEL /ESTADO también, con la dirección de kernel.org (aquí, la de mentira) y la huella" \
  "^wifi: FW-PRUEBA: una Intel Wireless-AC 7260 de mentira" "^wifi: ERROR: FALTA EL FIRMWARE de la tarjeta" \
  "^  Falta el firmware de la Wi-Fi de Intel ($N): FWINTEL lo descarga de kernel.org si acepta la licencia de Intel\.$" \
  "^Falta el firmware de la Wi-Fi de Intel: $N[ .]" "^  Se baja de kernel.org: https://10\.0\.2\.2:[0-9]*/pub/scm/linux/kernel/git/firmware/linux-firmware\.git/plain/intel/iwlwifi/$N?id=prueba$" \
  "^  Huella SHA-256: $(sed -n 's/^Huella=//p' $X/srv/FWPRUEBA.TXT | tr -d '\r') ($(stat -c %s $X/srv/FALSO.UCO) octetos)$"
mira "(FW-DESCARGA) FWINTEL explica qué es (de Intel, no de Hispa-DOS) y enseña la licencia comprobada antes de preguntar; Intro solo es «no»" \
  "^El firmware de la Wi-Fi es un programa de Intel que corre dentro de la tarjeta Wi-Fi\.$" "^No es de Hispa-DOS ni va con él" \
  "^LICENCIA DE MENTIRA de las pruebas de Hispa-DOS\.$" "^Linea 40 de la licencia de mentira" "^Cancelado: no se ha descargado nada\.$"
mira "(FW-DESCARGA) la licencia que no cuadra con su huella no se enseña ni se pregunta nada" \
  "^La licencia que ha llegado no es la que tiene que ser (su huella no cuadra): no se sigue\.$"
mira "(FW-DESCARGA) una página web en vez del archivo, un tamaño de más (diciéndolo y en trozos sin decirlo) y una huella mala: se rechazan y se dice claro" \
  "^Ha llegado una página web en vez del archivo: se ha rechazado y no se ha guardado nada\.$" \
  "^.*El archivo no tiene el tamaño que debe (o pasa del tope): se ha cortado y no se ha guardado nada\.$" \
  "^.*La huella SHA-256 no es la que tiene que ser (ha dado [0-9a-f]\{64\}): lo llegado se ha borrado\.$" \
  "wifi: \(ERROR: \)\{0,1\}Firmware: $N, $(stat -c %s $X/srv/FALSO.UCO) octetos, huella SHA-256 [0-9a-f]\{64\}: NO es la de la lista: se borra$"
if [ "$(grep -c "El archivo no tiene el tamaño que debe" $S)" = 2 ]; then ok "(FW-DESCARGA) los dos de 3 MB (con Content-Length y en trozos) se cortan"
else ko "(FW-DESCARGA) los de 3 MB no se cortan los dos: $(grep -c "El archivo no tiene el tamaño que debe" $S)"; fi
if sed -n '/^C:.>dir .firmware$/,/^C:.>fwintel$/{p;/^C:.>fwintel$/q}' $S | grep -qi "\.uco\|ucode\|FWINTEL.TMP"; then ko "(FW-DESCARGA) tras los rechazos queda algo en \\FIRMWARE:"; sed -n '/^C:.>dir .firmware$/,/^C:.>fwintel$/{p;/^C:.>fwintel$/q}' $S | head -12 | sed 's/^/        /'
else ok "(FW-DESCARGA) tras los rechazos no queda nada en \\FIRMWARE (ni el temporal)"; fi
mira "(FW-DESCARGA) aceptado: guardado (el .ucode y la licencia al lado) y la Wi-Fi lo lee sin reiniciar" \
  "^Hecho: $N está en C:.FIRMWARE, con la licencia de Intel al lado\. La Wi-Fi se pone en marcha\.$" \
  "^wifi: FW-PRUEBA: el firmware está y se ha leído; la tarjeta de mentira no arranca$"
sed -n '/^Hecho: /,$p' $S > $X/a2.txt
if grep -q "^No hace falta descargar ningún firmware de la Wi-Fi" $X/a2.txt && ! grep -q "Falta el firmware de la Wi-Fi de Intel" $X/a2.txt; then ok "(FW-DESCARGA) luego ni REDWIFI /ESTADO ni FWINTEL /ESTADO lo ofrecen (ya está)"
else ko "(FW-DESCARGA) con el firmware ya puesto se sigue ofreciendo"; fi
if saca $X/a.img "FIRMWARE/$N" $X/u.bin && cmp -s $X/u.bin $X/srv/FALSO.UCO && saca $X/a.img FIRMWARE/LICENCE.iwlwifi_firmware $X/l.bin && cmp -s $X/l.bin $X/srv/LICENCIA.TXT \
   && ! saca $X/a.img FIRMWARE/FWINTEL.TMP $X/t.bin && sano $X/a.img && grep -q "^$X/a.img: [0-9]* files" $P/fsck.txt; then
  ok "(FW-DESCARGA) en el disco: C:\\FIRMWARE\\$N y LICENCE.iwlwifi_firmware, octeto a octeto como en el servidor, sin el temporal; el disco, sano"
else ko "(FW-DESCARGA) lo guardado no es lo del servidor, queda el temporal o el disco no está sano"; mdir -i $X/a.img ::FIRMWARE 2>&1 | sed 's/^/        /' | head; fi
# lo que ha llegado al servidor: la licencia en cada intento; el .ucode solo tras aceptar (5); el agente genérico, y nada más
U=$(grep -c "intel/iwlwifi/$N?id=prueba |" $X/srv/pedidos)
if [ "$U" = 5 ] && [ "$(grep -c "LICENCE.iwlwifi-firmware?id=prueba |" $X/srv/pedidos)" = 7 ] && ! grep -q "^bueno | .*$N.* | .* | .*$" <(head -n 2 $X/srv/pedidos); then
  ok "(FW-DESCARGA) al servidor: la licencia en los 7 intentos y el .ucode solo en los 5 aceptados (nunca al cancelar ni con la licencia mala)"
else ko "(FW-DESCARGA) lo pedido no es lo que tiene que ser (.ucode: $U):"; sed 's/^/        /' $X/srv/pedidos | head -14; fi
if [ "$(cut -d'|' -f3 $X/srv/pedidos | sort -u | tr -d ' ')" = "Hispa/0.8.31" ] && ! grep -qi "cookie\|x-\|referer\|from" <(cut -d'|' -f4 $X/srv/pedidos); then
  ok "(FW-DESCARGA) el agente es «Hispa/0.8.31» y las cabeceras, las justas ($(cut -d'|' -f4 $X/srv/pedidos | sort -u | tr -d ' ' | head -1)): ni galletas ni nada del equipo"
else ko "(FW-DESCARGA) el agente o las cabeceras dicen más de la cuenta:"; cut -d'|' -f3,4 $X/srv/pedidos | sort -u | sed 's/^/        /'; fi

# ---- 2. ya está: no se ofrece y no se pide nada ----
: > $X/srv/pedidos
MEMORIA=128 DISCO=$X/a.img ARRANQUE=ordenes MODULOS= QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" ":pausa 6" "redwifi /estado" ":pausa 2" "fwintel" ":pausa 4" > $X/b.sal 2>&1
tr -d '\r' < $X/b.sal > $X/b.txt
S=$X/b.txt
if grep -q "^wifi: FW-PRUEBA: el firmware está y se ha leído" $S && ! grep -q "Falta el firmware" $S && grep -q "^No hace falta descargar ningún firmware de la Wi-Fi" $S && [ ! -s $X/srv/pedidos ]; then
  ok "(FW-DESCARGA) con el firmware ya puesto, al arrancar: se lee, ni REDWIFI ni FWINTEL lo ofrecen y no se pide nada a nadie"
else ko "(FW-DESCARGA) con el firmware ya puesto se ofrece o se pide algo:"; grep -i "firmware" $S | head -6 | sed 's/^/        /'; cat $X/srv/pedidos | head -3; fi
if grep -q "^wifi: Firmware: $N, huella: la de la lista (linux-firmware, commit prueba)$" $S && ! grep -q "huella: OTRA" $S; then
  ok "(F-2) al cargarlo, WIFI.LOG dice «huella: la de la lista»"
else ko "(F-2) al cargar el bueno no dice «huella: la de la lista»:"; grep -i "huella" $S | head -4 | sed 's/^/        /'; fi
# (F-2) otro .ucode con el mismo nombre (de otra versión de linux-firmware, o
# copiado a mano): se carga igual y WIFI.LOG dice «OTRA», con su huella
cp $X/d.img $X/e.img
{ cat $X/srv/FALSO.UCO; printf 'X'; } > $X/otro.ucode
mmd -i $X/e.img ::FIRMWARE && mcopy -i $X/e.img $X/otro.ucode "::FIRMWARE/$N" || ko "(F-2) no se puede poner el .ucode distinto"
MEMORIA=128 DISCO=$X/e.img ARRANQUE=ordenes MODULOS= QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" ":pausa 6" "redwifi /estado" ":pausa 2" > $X/e.sal 2>&1
tr -d '\r' < $X/e.sal > $X/e.txt
S=$X/e.txt
mira "(F-2) otro .ucode con el mismo nombre: se carga igual y WIFI.LOG dice «huella: OTRA (no es la de kernel.org commit …)» con la suya y la de la lista" \
  "^wifi: \(AVISO: \)\{0,1\}Firmware: $N, huella: OTRA (no es la de kernel.org commit prueba): $(stat -c %s $X/otro.ucode) octetos, SHA-256 $(sha256sum $X/otro.ucode | cut -c1-64)$" \
  "^wifi: \(AVISO: \)\{0,1\}Firmware:   (la de la lista: $(stat -c %s $X/srv/FALSO.UCO) octetos, [0-9a-f]\{64\}; se carga igual)$" \
  "^wifi: FW-PRUEBA: el firmware está y se ha leído"
# (F-2b, nota de Claude 1) el bueno, guardado con el nombre corto del plan B
# (\FIRMWARE\IWLWIFI.UCO): la huella se mira con el nombre del modelo, no el del archivo
cp $X/d.img $X/f.img
mmd -i $X/f.img ::FIRMWARE && mcopy -i $X/f.img $X/srv/FALSO.UCO ::FIRMWARE/IWLWIFI.UCO || ko "(F-2b) no se puede poner IWLWIFI.UCO"
MEMORIA=128 DISCO=$X/f.img ARRANQUE=ordenes MODULOS= QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" ":pausa 6" "redwifi /estado" ":pausa 2" > $X/f.sal 2>&1
tr -d '\r' < $X/f.sal > $X/f.txt
S=$X/f.txt
if grep -q "^wifi: Firmware: $N, huella: la de la lista (linux-firmware, commit prueba)$" $S && ! grep -q "huella: OTRA" $S && grep -q "IWLWIFI.UCO" $S && grep -q "^wifi: FW-PRUEBA: el firmware está y se ha leído" $S; then
  ok "(F-2b) el bueno con el nombre corto (IWLWIFI.UCO): se carga y WIFI.LOG dice «huella: la de la lista» (con el nombre del modelo)"
else ko "(F-2b) con IWLWIFI.UCO no dice «huella: la de la lista»:"; grep -i "huella\|UCO\|firmware" $S | head -6 | sed 's/^/        /'; fi

# ---- 3. sin red: las instrucciones; y desde una memoria USB ----
mkfs.fat -C -n MEMORIA $X/usb.img 8192 > /dev/null && mmd -i $X/usb.img ::FIRMWARE && mcopy -i $X/usb.img $X/srv/FALSO.UCO "::FIRMWARE/$N" \
  && mcopy -i $X/usb.img $X/srv/LICENCIA.TXT ::FIRMWARE/LICENCE.iwlwifi-firmware || ko "(FW-DESCARGA) no se puede hacer la memoria USB"
cp $X/d.img $X/c.img
# (sin red: la e1000 con el enlace caído desde el principio, para que RED.BIN
# ponga en marcha el Wi-Fi, como en un portátil sin cable con su Intel)
MEMORIA=128 ESCRIBE=1 DISCO=$X/c.img ARRANQUE=ordenes MODULOS= QEMU_MAS="$SINRED -device qemu-xhci,id=u -drive id=mu,file=$X/usb.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu" \
  $AQUI/nucleo32/probar.sh "" ":monitor set_link nic0 off" ":pausa 6" "fwintel" ":pausa 3" "fwintel /copiar" ":hasta 60 1 Escriba SI y pulse Intro" "SI" ":hasta 60 1 Hecho: " ":pausa 8" "fwintel /estado" ":pausa 1" > $X/c.sal 2>&1
tr -d '\r' < $X/c.sal > $X/c.txt
S=$X/c.txt
mira "(FW-DESCARGA) sin red: cómo hacerlo desde otro equipo (el nombre exacto de los dos archivos, la carpeta FIRMWARE de una memoria USB y sus direcciones de kernel.org)" \
  "^No hay red (ni cable, ni el móvil por USB, ni un adaptador USB-Ethernet)\.$" "carpeta FIRMWARE de una memoria USB:$" \
  "^  $N$" "^    https://10\.0\.2\.2:[0-9]*/pub/scm/linux/kernel/git/firmware/linux-firmware\.git/plain/intel/iwlwifi/$N?id=prueba$" \
  "^  LICENCE.iwlwifi_firmware$" "^    https://10\.0\.2\.2:[0-9]*/pub/scm/linux/kernel/git/firmware/linux-firmware\.git/plain/LICENSES/LICENCE.iwlwifi-firmware?id=prueba$"
mira "(FW-DESCARGA) y con FWINTEL /COPIAR, desde la carpeta FIRMWARE de la memoria (la licencia con el nombre de kernel.org): la licencia comprobada y enseñada, aceptada, guardado y leído sin reiniciar" \
  "^LICENCIA DE MENTIRA de las pruebas de Hispa-DOS\.$" "^Hecho: $N está en C:.FIRMWARE, con la licencia de Intel al lado\." "^wifi: FW-PRUEBA: el firmware está y se ha leído" \
  "^No hace falta descargar ningún firmware de la Wi-Fi"
if saca $X/c.img "FIRMWARE/$N" $X/u.bin && cmp -s $X/u.bin $X/srv/FALSO.UCO && saca $X/c.img FIRMWARE/LICENCE.iwlwifi_firmware $X/l.bin && cmp -s $X/l.bin $X/srv/LICENCIA.TXT; then
  ok "(FW-DESCARGA) lo copiado de la memoria, octeto a octeto"
else ko "(FW-DESCARGA) lo copiado de la memoria no es igual"; fi

# ---- 4. el escritorio: el botón, la licencia con «Cancelar» por omisión; sin red, los QR ----
: > $X/srv/pedidos
echo "bueno bueno" > $X/srv/modos
cp $X/d.img $X/e.img
CAPTURAS=$G MEMORIA=128 ESCRIBE=1 DISCO=$X/e.img ARRANQUE="escritorio conred" MODULOS= QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh "" \
  ":hasta 120 1 escritorio: paso: en marcha" ":pausa 8" ":clic 720 583" ":pausa 4" ":captura fwa" \
  ":busca F 0 0 800 600 negrita Descargar el firmware de la Wi-Fi" ":clic @F" ":pausa 8" ":captura fwb" ":tecla ret" ":pausa 2" ":captura fwc" \
  ":busca R 0 0 800 600 negrita Reintentar" ":clic @R" ":raton 400 100" ":pausa 10" ":busca A 0 0 800 600 negrita Aceptar y descargar" ":clic @A" ":pausa 20" ":captura fwe" > $X/e.sal 2>&1
S=$X/e.sal
mira "(FW-DESCARGA) el escritorio: el icono de la red abre la ventana del Wi-Fi" "^escritorio: lanzo .REDWIFI.BIN"
mirabuscas "(FW-DESCARGA) el botón «Descargar el firmware de la Wi-Fi» de la ventana del Wi-Fi"
miracap "(FW-DESCARGA) la ventana: qué es, la licencia (comprobada) y «Aceptar y descargar» / «Cancelar»" fwb negrita 0 0 800 600 "Descargar el firmware de la Wi-Fi" \
  texto 0 0 800 600 "LICENCIA DE MENTIRA de las pruebas de Hispa-DOS." negrita 0 0 800 600 "Aceptar y descargar" negrita 0 0 800 600 "Cancelar"
miracap "(FW-DESCARGA) Intro con lo de por omisión: «Cancelar» (no se baja nada)" fwc negrita 0 0 800 600 "Cancelado: no se ha guardado nada."
miracap "(FW-DESCARGA) «Reintentar» y, con el ratón, «Aceptar y descargar»: hecho" fwe negrita 0 0 800 600 "Hecho: $N"
if [ "$(grep -c "intel/iwlwifi/" $X/srv/pedidos)" = 1 ] && [ "$(grep -c "LICENCE" $X/srv/pedidos)" = 2 ] && [ "$(head -n 2 $X/srv/pedidos | grep -c "LICENCE")" = 2 ] \
   && [ "$(sed -n 3p $X/srv/pedidos | grep -c "intel/iwlwifi/")" = 1 ]; then ok "(FW-DESCARGA) en la ventana, Intro (Cancelar) no pide el .ucode (solo la licencia, para enseñarla); tras aceptar, sí (una vez)"
else ko "(FW-DESCARGA) la ventana pide lo que no debe:"; sed 's/^/        /' $X/srv/pedidos | head -4; fi
if saca $X/e.img "FIRMWARE/$N" $X/u.bin && cmp -s $X/u.bin $X/srv/FALSO.UCO && saca $X/e.img FIRMWARE/LICENCE.iwlwifi_firmware $X/l.bin && cmp -s $X/l.bin $X/srv/LICENCIA.TXT; then
  ok "(FW-DESCARGA) lo bajado desde la ventana, en C:\\FIRMWARE octeto a octeto"
else ko "(FW-DESCARGA) lo bajado desde la ventana no está o no es igual"; fi
cp $X/d.img $X/f.img
CAPTURAS=$G MEMORIA=128 DISCO=$X/f.img ARRANQUE="escritorio conred" MODULOS= QEMU_MAS="$SINRED" $AQUI/nucleo32/probar.sh "" \
  ":monitor set_link nic0 off" ":hasta 120 1 escritorio: paso: en marcha" ":pausa 8" ":clic 720 583" ":pausa 4" \
  ":busca F 0 0 800 600 negrita Descargar el firmware de la Wi-Fi" ":clic @F" ":pausa 6" ":captura fwd" > $X/f.sal 2>&1
S=$X/f.sal
mirabuscas "(FW-DESCARGA) sin red, el botón"
miracap "(FW-DESCARGA) sin red, la ventana: los dos nombres exactos, la carpeta FIRMWARE, «Copiar desde una memoria USB» y «Reintentar»" fwd \
  negrita 0 0 800 600 "$N" negrita 0 0 800 600 "LICENCE.iwlwifi_firmware" negrita 0 0 800 600 "Copiar desde una memoria USB" negrita 0 0 800 600 "Reintentar"
if command -v zbarimg > /dev/null; then
  if zbarimg -q --raw $G/fwd.ppm > $X/qr.txt 2> /dev/null && grep -q "^https://10\.0\.2\.2:[0-9]*/pub/scm/linux/kernel/git/firmware/linux-firmware\.git/plain/intel/iwlwifi/$N?id=prueba$" $X/qr.txt \
     && grep -q "^https://10\.0\.2\.2:[0-9]*/pub/scm/linux/kernel/git/firmware/linux-firmware\.git/plain/LICENSES/LICENCE.iwlwifi-firmware?id=prueba$" $X/qr.txt; then
    ok "(FW-DESCARGA) los dos códigos QR de la pantalla se leen (zbarimg): las direcciones del .ucode y de la licencia"
  else ko "(FW-DESCARGA) los QR de la pantalla no se leen o no dicen las direcciones: $(cat $X/qr.txt 2> /dev/null)"; fi
else echo "  (sin zbarimg: los QR de $G/fwd.ppm se leen aparte)"; fi

# ---- 5. un sistema instalado con cuentas: C:\HISPA\FIRMWARE ----
local hs=1
printf '[hispa]\r\nusuario=Biblio2\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPA.INI
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|1|BIBLIO2|Biblio2|\r\nu=2|A|0|0|CARLOS|Carlos|\r\n' > $X/USUARIOS.TXT
# (el núcleo de la batería, si ya está hecho: CACHE_NUCLEO de probar.sh)
if [ -n "${CACHE_NUCLEO:-}" ] && [ -f "$CACHE_NUCLEO/SEMILLA.BIN" ]; then cp "$CACHE_NUCLEO/SEMILLA.BIN" $X/SEMILLA.BIN
else python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || hs=0; fi
rm -rf $X/v; mkdir -p $X/v
mcopy -n -i $X/d.img '::*.BIN' $X/v/ > /dev/null 2>&1 || hs=0
mkfs.fat -F 32 -s 1 -n HISPA -C $X/sis.img 65536 > /dev/null && mmd -i $X/sis.img ::HISPA ::DOCUMENT ::RAICES \
  && mcopy -i $X/sis.img $X/v/*.BIN $X/RED.INI $X/HISPA.INI $X/USUARIOS.TXT $X/srv/FWPRUEBA.TXT ::HISPA/ && mcopy -i $X/sis.img $X/srv/FWPRUEBA.TXT :: \
  && mcopy -i $X/sis.img $X/srv/RAIZ.CER ::RAICES/PRUEBA.CER && mcopy -i $X/sis.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN || hs=0
printf 'falso\r\n' > $X/OTRO.TXT
mcopy -i $X/sis.img $X/OTRO.TXT ::DOCUMENT/ || hs=0
if [ $hs = 1 ]; then
  MEMORIA=128 ESCRIBE=1 SATA=$X/sis.img MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" \
    "copy \\document\\otro.txt \\hispa\\firmware\\$N" ":pausa 1" \
    "fwintel" ":hasta 60 1 Escriba SI y pulse Intro" "SI" ":hasta 60 1 Hecho: " ":pausa 6" \
    "del \\hispa\\firmware\\$N" ":pausa 1" "dir \\hispa\\firmware" ":pausa 1" > $X/g.sal 2>&1
  tr -d '\r' < $X/g.sal > $X/g.txt
  S=$X/g.txt
  mira "(FW-DESCARGA) en un sistema instalado, Biblio2 (normal) lo pide y acepta: WIFI.BIN lo guarda en C:\\HISPA\\FIRMWARE y lo lee" \
    "^Entra Biblio2 (sin contraseña)\.$" "^Hecho: $N está en C:.HISPA.FIRMWARE, con la licencia de Intel al lado\." "^wifi: FW-PRUEBA: el firmware está y se ha leído"
  if saca $X/sis.img "HISPA/FIRMWARE/$N" $X/u.bin && cmp -s $X/u.bin $X/srv/FALSO.UCO && saca $X/sis.img HISPA/FIRMWARE/LICENCE.iwlwifi_firmware $X/l.bin; then
    ok "(FW-DESCARGA) y Biblio2 no puede escribir ni borrar en C:\\HISPA\\FIRMWARE directamente: el .ucode sigue siendo el bueno (ni lo pisa su copia ni lo borra)"
  else ko "(FW-DESCARGA) Biblio2 escribe en C:\\HISPA\\FIRMWARE o no se ha guardado:"; grep -i "copy\|del \|acceso\|permiso\|denegad" $S | head -6 | sed 's/^/        /'; fi
else ko "(FW-DESCARGA) no se ha podido hacer el sistema instalado"; fi
kill $SPID 2> /dev/null
# (GUARDA_WIFIFW=carpeta: lo que ha salido y las capturas se quedan ahí)
[ -n "${GUARDA_WIFIFW:-}" ] && mkdir -p "$GUARDA_WIFIFW" && cp $X/*.sal $X/srv/pedidos $G/fw*.ppm "$GUARDA_WIFIFW/" 2> /dev/null
return 0
}
