# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_chromebook.sh - (CHROMEBOOK) lo del Dell Chromebook 11 3120 «Candy»
# (Bay Trail, coreboot/edk2 de MrChromebox) que se puede probar sin el
# equipo. QEMU no tiene ni el controlador embebido de los Chromebook ni el
# touchpad de Elan, así que, en Linux con corre32, CBPRUEBA.BIN
# (nucleo32/ucbprue.cas) con nucleo32/chromebook/casos.txt (de hazcasos.py):
#   1. clasequipo.cas: por el SMBIOS, si es un Chromebook (un portátil: el
#      servicio de ACPI se queda en marcha) o una tableta (como hasta ahora:
#      la Acer One 10 no cambia), y las tablas rotas;
#   2. elan.cas: los informes del touchpad de Elan (los dedos, el botón, la
#      palma, las lecturas sin informe) y sus órdenes.
#   3. nucleo32/sinfwintel.sh: el firmware de Intel (iwlwifi-*.ucode) no va
#      en las imágenes ni en los paquetes: usb.sh y los demás fallan si lo
#      encuentran (por el nombre o por cómo empieza el archivo).
# Sola: «bash pruebas_chromebook.sh». Lo del núcleo en marcha (el teclado
# español, la fila de arriba, el botón de encendido que pregunta, el
# portátil de mentira «tabletasim equipo=portatil») se prueba en QEMU con la
# memoria de prueba (docs/PENTIUM.md, «El Dell Chromebook 11»).
parte_chromebook() {
echo "== Hispa-Pentium: el Dell Chromebook 11 «Candy»: Chromebook o tableta por el SMBIOS, y el touchpad de Elan (CHROMEBOOK) =="
local X=${P:-/dev/shm}/chromebook.$$ S
rm -rf $X; mkdir -p $X
S=$X/sal.txt
if ! python3 -I $AQUI/nucleo32/chromebook/hazcasos.py > $X/casos.txt || ! cmp -s $X/casos.txt $AQUI/nucleo32/chromebook/casos.txt; then
  ko "nucleo32/chromebook/casos.txt no es lo que hace hazcasos.py"
else
  ok "casos.txt es lo que hace hazcasos.py"
fi
if python3 -I $AQUI/ccastel.py $AQUI/nucleo32/ucbprue.cas -o $X/c.asm > /dev/null && nasm -f bin $X/c.asm -o $X/CBPRUEBA.BIN; then
  $AQUI/corre32/corre32.sh -C $X $X/CBPRUEBA.BIN casos.txt 2>&1 | iconv -f cp437 -t utf-8 > $S
  orden() {      # lo que se prueba y las líneas, enteras y en su orden
    local que=$1; shift
    if python3 -I - "$S" "$@" > $X/orden.txt <<'PY'
import sys
l = open(sys.argv[1], encoding='utf-8').read().split('\n')
i = 0
for q in sys.argv[2:]:
    while i < len(l) and l[i] != q:
        i += 1
    if i == len(l):
        print('falta: ' + q)
        sys.exit(1)
    i += 1
PY
    then ok "$que"; else ko "$que: $(cat $X/orden.txt)"; fi
  }
  local CB="equipo: un Chromebook o un portátil con coreboot: el servicio de ACPI se queda en marcha"
  local NO="equipo: no es un Chromebook (con LPSS en modo ACPI, una tableta, como hasta ahora)"
  orden "el Candy (BIOS coreboot, fabricante GOOGLE, caja 9): un Chromebook, con su teclado" \
    "smbios: BIOS «coreboot», fabricante «GOOGLE», producto «Candy», caja 9" "$CB" "teclado: el de un Chromebook"
  orden "«Google» en minúsculas y otra BIOS: también; un portátil con coreboot que no es de Google: portátil, con el teclado de siempre" \
    "smbios: BIOS «Insyde», fabricante «Google», producto «Banjo», caja 10" "$CB" "teclado: el de un Chromebook" \
    "smbios: BIOS «coreboot», fabricante «Purism», producto «Librem 13», caja 10" "$CB" "teclado: el de siempre"
  orden "la Acer One 10 y una tableta que dice ser «notebook» siguen siendo tabletas; con coreboot y caja de tableta, tableta" \
    "smbios: BIOS «INSYDE Corp.», fabricante «Acer», producto «One S1003», caja 32" "equipo: una tableta (por su caja)" \
    "smbios: BIOS «American Megatrends Inc.», fabricante «Medion», producto «S2217», caja 10" "$NO" \
    "smbios: BIOS «coreboot», fabricante «GOOGLE», producto «Tableta», caja 30" "equipo: una tableta (por su caja)"
  orden "sin las fichas de la BIOS y de la caja vale el fabricante; la tabla cortada, vacía o rota no se sale de sitio; sin la ficha final" \
    "smbios: BIOS «», fabricante «GOOGLE», producto «Candy», caja 0" "$CB" \
    "smbios: BIOS «coreboot», fabricante «», producto «», caja 0" "smbios: no dice nada" "$NO" "smbios: no dice nada" "$NO" \
    "smbios: BIOS «coreboot», fabricante «GOOGLE», producto «Candy», caja 9" "$CB"
  orden "Elan: las medidas al analizador (4000 de ancho, la misma escala a lo alto)" \
    "medidas: 3052 x 1404; para el analizador, de 1472 a 5472 y de 1408 a 3248"
  orden "Elan: sin dedos; un dedo en el centro; el origen (abajo a la izquierda) con el touchpad apretado; el tope" \
    "elan: 0 dedos, botón 0, cerca 0, W 4" "elan: 1 dedos, botón 0, cerca 0, W 4" \
    "  dedo 0: X 1526, Y 702, toca 3 x 3 pistas, presión 60; para el analizador, 3472, 2328" "elan: 1 dedos, botón 1, cerca 0, W 4" \
    "  dedo 0: X 0, Y 0, toca 2 x 3 pistas, presión 80; para el analizador, 1472, 1408" \
    "  dedo 0: X 3052, Y 1404, toca 3 x 2 pistas, presión 50; para el analizador, 5472, 3248"
  orden "Elan: dos dedos (W 0); solo el segundo (sus datos, los primeros); tres (W 1) y cinco" \
    "elan: 2 dedos, botón 0, cerca 0, W 0" "  dedo 0: X 1000, Y 700, toca 3 x 3 pistas, presión 60; para el analizador, 2782, 2325" \
    "  dedo 1: X 2000, Y 800, toca 3 x 3 pistas, presión 55; para el analizador, 4093, 2456" "elan: 1 dedos, botón 0, cerca 0, W 4" \
    "  dedo 1: X 2000, Y 800, toca 3 x 3 pistas, presión 55; para el analizador, 4093, 2456" "elan: 3 dedos, botón 0, cerca 0, W 1" \
    "  dedo 4: X 2500, Y 700, toca 3 x 3 pistas, presión 60; para el analizador, 4748, 2325" "elan: 5 dedos, botón 0, cerca 0, W 1" \
    "  dedo 4: X 2300, Y 800, toca 2 x 2 pistas, presión 40; para el analizador, 4486, 2456"
  orden "Elan: la palma (W 12), un dedo cerca sin tocar, y X e Y fuera de las medidas, recortadas" \
    "elan: 1 dedos, botón 0, cerca 0, W 12" "elan: 0 dedos, botón 0, cerca 1, W 4" \
    "  dedo 0: X 4095, Y 4095, toca 3 x 3 pistas, presión 60; para el analizador, 5472, 3248"
  orden "Elan: todo ceros y todo FFh no son informes; otro informe (5Eh) y uno corto no se entienden" \
    "elan: sin informe" "elan: sin informe" "elan: no es el informe de los dedos" "elan: no es el informe de los dedos"
  orden "Elan: las órdenes (leer un registro: dos octetos, el bajo primero; escribir: cuatro): reiniciar, modo absoluto, encender, despertar" \
    "leer: 01 00" "leer: 02 00" "leer: 01 01" "leer: 02 01" "leer: 03 01" "leer: 05 01" "leer: 06 01" "leer: 07 01" "leer: 07 03" \
    "escribir: 05 00 00 01" "escribir: 00 03 01 00" "escribir: 07 03 00 00" "escribir: 05 00 00 08"
  # 2 bis. el camino entero (21/12/2026, lo visto en el Candy): del informe de
  # Elan a lo que hace el ratón, por touchpad.cas (tp_ranuras), como en elantp.cas
  local B1='  botones=1' B2='  botones=2' B4='  botones=4' B0='  botones=0' Q="sale: dx=0 dy=0 rueda=0 lados=0 botones=0"
  orden "Elan, hasta el ratón: un dedo mueve la flecha; hundirlo con un dedo, el principal (en el centro y abajo a la izquierda)" \
    "caso: un dedo se mueve a la derecha" "sale: dx=359 dy=0 rueda=0 lados=0 botones=0" \
    "caso: hundirlo con un dedo en el centro: el principal" "$B1" "$B0" "$Q" \
    "caso: hundirlo con un dedo abajo a la izquierda: el principal" "$B1" "$B0" "$Q"
  orden "HUNDIRLO en la esquina de abajo a la derecha: el secundario (también con otro dedo puesto arriba)" \
    "caso: hundirlo con un dedo en la esquina de abajo a la derecha: el secundario" "$B2" "$B0" "$Q" \
    "caso: un dedo arriba y el pulgar hunde la esquina de abajo a la derecha: el secundario" "$B2" "$B0" "$Q"
  orden "HUNDIRLO con dos dedos juntos: el secundario (aunque no lleguen a la vez); con tres, el del medio" \
    "caso: hundirlo con dos dedos juntos: el secundario" "$B2" "$B0" "$Q" \
    "caso: hundirlo con dos dedos que no llegan a la vez (primero uno, luego hundido con los dos): el secundario" "$B2" "$B0" "$Q" \
    "caso: hundirlo con tres dedos: el del medio" "$B4" "$B0" "$Q"
  orden "hundido NUNCA para la flecha: con dos dedos se mueve (arrastra), sin rueda; con un dedo puesto de antes y otro que lo hunde, el secundario, y luego el primero sigue moviendo" \
    "caso: hundido con dos dedos y moverlos: la flecha se mueve (arrastrar con el secundario), sin rueda" "$B2" "$B0" "sale: dx=0 dy=141 rueda=0 lados=0 botones=0" \
    "caso: con un dedo puesto de antes, hundirlo con otro al lado: el secundario; el segundo se va y el primero sigue moviendo la flecha" "$B2" "$B0" "sale: dx=359 dy=0 rueda=0 lados=0 botones=0"
  orden "el pulgar que aprieta (o descansa) abajo y otro dedo lejos que se mueve: manda el que se mueve; arrastra con el principal, sin rueda; hundido muy fuerte no es la palma" \
    "caso: el pulgar aprieta abajo a la izquierda y otro dedo, lejos, se mueve: arrastra con el principal (la flecha se mueve, sin rueda)" "$B1" "$B0" "sale: dx=345 dy=0 rueda=0 lados=0 botones=0" \
    "caso: el pulgar descansa abajo (sin hundir) y otro dedo, lejos, se mueve: mueve la flecha, no la rueda" "sale: dx=345 dy=0 rueda=0 lados=0 botones=0" \
    "caso: hundirlo muy fuerte (el dedo toca 9 pistas, como una palma) y mover: no se toma por la palma, arrastra" "$B1" "$B0" "sale: dx=312 dy=0 rueda=0 lados=0 botones=0"
  orden "con el ajuste del Panel quitado, hundirlo es siempre el principal (dos dedos y la esquina)" \
    "caso: con el ajuste quitado, dos dedos hundidos: el principal" "$B1" "$B0" "$Q" \
    "caso: con el ajuste quitado, la esquina: el principal" "$B1" "$B0" "$Q"
  orden "el toque ligero sigue: dos dedos, el secundario (también si ni llegan ni se van a la vez, y con un dedo puesto de antes); uno, un clic" \
    "caso: tocar (sin hundir) con dos dedos juntos: el secundario" "$B2" "$B0" "$Q" \
    "caso: tocar con dos dedos que ni llegan ni se van a la vez (y se va antes el primero): el secundario" "$B2" "$B0" "$Q" \
    "caso: con un dedo puesto de antes, tocar con otro al lado: el secundario; y el primero sigue moviendo la flecha" "$B2" "$B0" "sale: dx=359 dy=0 rueda=0 lados=0 botones=0" \
    "caso: tocar con un dedo: un clic (como siempre)" "$B1" "$B0" "$Q"
  orden "dos dedos juntos siguen siendo la rueda; y si uno se va, el que queda vuelve a mover la flecha a los 80 ms (antes se quedaba parada hasta levantarlo)" \
    "caso: dos dedos juntos hacia abajo: la rueda, sin mover la flecha" "sale: dx=0 dy=0 rueda=-12 lados=0 botones=0" \
    "caso: dos dedos de rueda, uno se va y el otro sigue: a los 80 ms mueve la flecha (no se queda parada)" "sale: dx=359 dy=0 rueda=-8 lados=0 botones=0"
  orden "UN DEDO APOYADO Y OTRO QUE SE MUEVE (lo visto en el Candy: la flecha se paraba esperando la rueda): la flecha sigue al que se mueve; la rueda, solo con los dos a la vez hacia el mismo lado" \
    "caso: un dedo apoyado y quieto, y otro a su lado que se mueve: la flecha sigue al que se mueve (ni rueda ni clic)" "sale: dx=316 dy=0 rueda=0 lados=0 botones=0" \
    "caso: lo mismo llegando los dos a la vez y moviendo el de la ranura 0: la flecha" "sale: dx=0 dy=-148 rueda=0 lados=0 botones=0" \
    "caso: uno quieto y otro que se mueve y, luego, los dos a la vez hacia abajo: primero la flecha, luego la rueda" "sale: dx=220 dy=39 rueda=-6 lados=0 botones=0" \
    "caso: dos dedos a la vez hacia abajo, uno algo mas despacio que el otro: la rueda" "sale: dx=0 dy=0 rueda=-12 lados=0 botones=0"
else
  ko "CBPRUEBA.BIN (nucleo32/ucbprue.cas) no compila"
fi
# 3. (sinfwintel.sh) el firmware de Intel no va en las imágenes ni en los
# paquetes: los guiones que las hacen fallan si lo encuentran
local F=$X/fw SF=$AQUI/nucleo32/sinfwintel.sh
mkdir -p $F/limpia/FIRMWARE $F/n1/FIRMWARE $F/n2/a/b $F/n3 $F/n4 $F/n5/HISPA/FIRMWARE
printf 'firmware de Realtek de mentira' > $F/limpia/FIRMWARE/rtl8723bs_nic.bin
printf 'no soy un firmware: IWL' > $F/limpia/LEEME.TXT
printf '\0\0\0\0IWL\nfirmware de mentira' > $F/n1/FIRMWARE/iwlwifi-7260-17.ucode
printf 'x' > $F/n2/a/b/OTRA.UCODE
printf 'x' > $F/n3/IWLWIFI.BIN
printf 'licencia' > $F/n4/LICENCE.iwlwifi_firmware
printf '\0\0\0\0IWL\ncon otro nombre' > $F/n5/HISPA/FIRMWARE/DATOS.BIN
if bash $SF prueba $F/limpia $F/no-existe > $X/sf.txt 2>&1 && [ ! -s $X/sf.txt ]; then
  ok "sinfwintel.sh: una carpeta sin firmware de Intel (con el de Realtek y un texto que dice IWL) pasa, callada"
else ko "sinfwintel.sh se queja de una carpeta limpia: $(head -2 $X/sf.txt)"; fi
local n mal=
for n in n1 n2 n3 n4 n5; do
  if bash $SF prueba $F/limpia $F/$n > $X/sf.txt 2>&1 || ! grep -q "FIRMWARE DE INTEL" $X/sf.txt; then mal="$mal $n"; fi
done
if [ -z "$mal" ]; then
  ok "sinfwintel.sh FALLA y dice el archivo con: un iwlwifi-*.ucode, otro .UCODE en una carpeta honda, un IWLWIFI.BIN, LICENCE.iwlwifi_firmware y un .ucode con otro nombre (por cómo empieza)"
else ko "sinfwintel.sh deja pasar:$mal"; fi
if grep -q 'sinfwintel.sh usb.sh "$FIRMWARE_DIR"' $AQUI/nucleo32/usb.sh && grep -q 'sinfwintel.sh usb.sh $W/m' $AQUI/nucleo32/usb.sh && grep -q 'sinfwintel.sh cd.sh $W/m' $AQUI/nucleo32/cd.sh \
  && grep -q 'sinfwintel.sh disco.sh $T' $AQUI/nucleo32/disco.sh && grep -q 'sinfwintel.sh actualiza.sh $W/f $W/i $W/paq' $AQUI/nucleo32/actualiza.sh && grep -q 'sinfwintel.sh sistema.sh $W/f $W/i $W/paq' $AQUI/nucleo32/sistema.sh; then
  ok "lo llaman usb.sh (FIRMWARE_DIR al empezar y la memoria entera al acabar), cd.sh, disco.sh, actualiza.sh y sistema.sh"
else ko "algún guion de imágenes o paquetes no llama a sinfwintel.sh"; fi
# (22/12/2026, pregunta de la revisión) y POR DENTRO de lo ya hecho: una imagen
# FAT y un .zip con un firmware (con otro nombre) fallan; limpios (aunque
# digan «iwlwifi-7260-17.ucode» en un texto, como WIFI.BIN y el LEEME), pasan
mkdir -p $F/dentro
( cd $F/dentro && dd if=/dev/zero of=mala.img bs=1M count=4 2> /dev/null && mkfs.fat mala.img > /dev/null && cp mala.img limpia.img \
  && printf 'ponga iwlwifi-7260-17.ucode en \\FIRMWARE' > LEEME.TXT && MTOOLS_SKIP_CHECK=1 mcopy -i limpia.img LEEME.TXT ::/ \
  && MTOOLS_SKIP_CHECK=1 mcopy -i mala.img $F/n5/HISPA/FIRMWARE/DATOS.BIN LEEME.TXT ::/ \
  && python3 -I -c "
import zipfile
for n, m in (('mala.zip', ['mala.img', 'LEEME.TXT']), ('limpia.zip', ['limpia.img', 'LEEME.TXT'])):
    with zipfile.ZipFile(n, 'w', zipfile.ZIP_DEFLATED) as z:
        for x in m: z.write(x)
with zipfile.ZipFile('nombre.zip', 'w') as z:
    z.writestr('FIRMWARE/iwlwifi-7260-17.ucode', 'solo el nombre')
" )
mal=
bash $SF prueba $F/dentro/limpia.img $F/dentro/limpia.zip > $X/sf.txt 2>&1 && [ ! -s $X/sf.txt ] || mal="$mal limpias"
for n in mala.img mala.zip nombre.zip; do
  if bash $SF prueba $F/dentro/$n > $X/sf.txt 2>&1 || ! grep -q "FIRMWARE DE INTEL en lo ya hecho: .*$n" $X/sf.txt; then mal="$mal $n"; fi
done
if [ -z "$mal" ] && grep -q 'sinfwintel.sh usb.sh "$OUT"' $AQUI/nucleo32/usb.sh; then
  ok "sinfwintel.sh mira también POR DENTRO de lo ya hecho: una imagen FAT y un .zip (con la imagen dentro) con un firmware, o un .zip con su nombre, FALLAN; limpios, pasan; y usb.sh lo hace con la imagen acabada"
else ko "sinfwintel.sh por dentro:$mal (o usb.sh no mira la imagen acabada)"; fi
# usb.sh de verdad: con el firmware en FIRMWARE_DIR, falla en el acto y no hay imagen
if FIRMWARE_DIR=$F/n1/FIRMWARE timeout 60 bash $AQUI/nucleo32/usb.sh $X/nohay.img > $X/usb.txt 2>&1; then
  ko "usb.sh hace la memoria con el firmware de Intel en FIRMWARE_DIR"
elif [ -e $X/nohay.img ] || ! grep -q "^usb.sh: FIRMWARE DE INTEL en lo que se iba a meter: .*iwlwifi-7260-17.ucode$" $X/usb.txt; then
  ko "usb.sh falla con el firmware de Intel, pero no como se espera: $(head -2 $X/usb.txt)"
else ok "usb.sh con el firmware de Intel en FIRMWARE_DIR: FALLA al empezar (dice el archivo) y no hace la imagen"; fi
if [ -z "$(cd $AQUI/.. && git ls-files 2> /dev/null | grep -i -E '(^|/)(iwlwifi[^/]*|[^/]*\.ucode|LICEN[CS]E\.iwlwifi[^/]*)$')" ]; then
  ok "en el repositorio no hay ningún firmware de Intel (ni *.ucode, ni iwlwifi*, ni su licencia)"
else ko "en el repositorio hay firmware de Intel: $(cd $AQUI/.. && git ls-files | grep -i -E '(^|/)(iwlwifi[^/]*|[^/]*\.ucode|LICEN[CS]E\.iwlwifi[^/]*)$' | head -3)"; fi
# 4. (TAPA) y (lo que dice el Administrador de dispositivos), en QEMU, dentro
# de pruebas.sh: una tapa de mentira (tests/acpi/tapa-qemu.aml: el octeto 63h
# de la CMOS) que ACPI.BIN mira por sondeo; cerrada, el escritorio apaga la
# pantalla (y una tecla no la enciende); abierta, vuelve. Y «candysim»: lo
# que dice ACPI en el Chromebook, de mentira, emparejado con quien lo lleva
if declare -F miracap > /dev/null; then
  local G=$X/cap
  mkdir -p $G
  if ! python3 -I $AQUI/../tests/acpi/haz_tapa_qemu.py | cmp -s - $AQUI/../tests/acpi/tapa-qemu.aml; then ko "tests/acpi/tapa-qemu.aml no es lo que hace haz_tapa_qemu.py"; else ok "tapa-qemu.aml es lo que hace haz_tapa_qemu.py"; fi
  if bash $AQUI/../acpi/pentium/hacer.sh $X/ACPI.BIN > $X/hacer.txt 2>&1 \
     && python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN \
     && python3 -I $AQUI/ccastel.py $AQUI/nucleo32/udisposi.cas -o $X/d.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/d.asm -o $X/DISPOSIT.BIN \
     && python3 -I $AQUI/ccastel.py $AQUI/nucleo32/upanel.cas -o $X/p.asm > /dev/null && nasm -f bin $X/p.asm -o $X/PANEL.BIN \
     && $AQUI/nucleo32/disco.sh $X/q.img 32 panel > $X/disco.txt 2>&1; then
    MTOOLS_SKIP_CHECK=1 mcopy -o -i $X/q.img $X/DISPOSIT.BIN $X/PANEL.BIN $X/ACPI.BIN ::/
    CAPTURAS=$G ESCRIBE=1 DISCO=$X/q.img ARRANQUE="escritorio candysim acpicada=1 sintableta" MODULOS= MEMORIA=128 \
      QEMU_MAS="-acpitable file=$AQUI/../tests/acpi/tapa-qemu.aml" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 8" ":doble 62 185" ":pausa 3" \
      "disposit /guardar cb.txt" ":pausa 4" ":captura tapa0" ":monitor o /w 0x70 0x0163" ":pausa 5" ":captura tapa1" ":tecla shift" ":pausa 2" ":captura tapa2" \
      ":monitor o /w 0x70 0x0063" ":pausa 5" ":captura tapa3" "panel /energia" ":pausa 4" ":raton 790 590" ":captura tapa4" \
      ":clic 248 302" ":pausa 1" ":monitor o /w 0x70 0x0163" ":pausa 5" ":captura tapa5" ":monitor o /w 0x70 0x0063" ":pausa 4" > $X/q.sal 2>&1
    tr -d '\r' < $X/q.sal > $X/q.txt
    S=$X/q.txt
    mira "(TAPA) ACPI.BIN halla la tapa y la mira por sondeo de _LID (dice cada cuánto y lo que tarda): abierta" \
      "^ACPI: (TAPA) la tapa (._SB_.LID0), por sondeo de _LID cada [15] s (leerla tarda [0-9]* ms; los avisos del controlador embebido no se atienden): abierta$"
    mira "cerrada: lo dice, y el escritorio apaga la pantalla (el equipo sigue encendido); abierta: la enciende" \
      "^ACPI: (TAPA) la tapa, cerrada$" "^escritorio: la pantalla, apagada (la tapa está cerrada; el equipo sigue encendido)$" \
      "^ACPI: (TAPA) la tapa, abierta$" "^escritorio: la pantalla, encendida otra vez (la tapa, abierta)$"
    if ! grep -q "^escritorio: la pantalla, encendida otra vez$" $S; then ok "con la tapa cerrada, una tecla NO enciende la pantalla"; else ko "una tecla enciende la pantalla con la tapa cerrada"; fi
    if ! grep -q "pide apagar el equipo\|apago el equipo\|^escritorio: apagar" $S; then ok "y cerrar la tapa NO apaga el equipo"; else ko "al cerrar la tapa se pide apagar: $(grep 'apagar\|apago' $S | head -2)"; fi
    miracap "la pantalla, antes (el escritorio), cerrada (negra, también tras la tecla) y abierta otra vez (el escritorio)" tapa0 texto 0 0 800 600 "Informe guardado en cb.txt"
    if [ -f $G/tapa1.ppm ] && [ -f $G/tapa2.ppm ] && python3 -I - $G/tapa1.ppm $G/tapa2.ppm <<'PY'
import sys
for f in sys.argv[1:]:
    d = open(f, 'rb').read()
    # P6: tres líneas de cabecera y los puntos; negra entera, salvo la flecha del ratón
    cuerpo = d.split(b'\n', 3)[3]
    if sum(1 for b in cuerpo if b) > 3000:
        sys.exit(1)
PY
    then ok "con la tapa cerrada la pantalla está en negro (las dos capturas)"; else ko "la pantalla no está en negro con la tapa cerrada"; fi
    miracap "abierta, el escritorio otra vez" tapa3 texto 0 0 800 600 "Informe guardado en cb.txt"
    miracap "Panel de control > Energía: «Al cerrar la tapa, apagar la pantalla» (solo si el equipo dice su tapa), marcada" tapa4 texto15 230 60 800 560 "Al cerrar la tapa, apagar la pantalla"
    # el informe del Administrador de dispositivos (DISPOSIT /GUARDAR)
    if saca $X/q.img CB.TXT $X/cb.raw && tr -d '\r' < $X/cb.raw | iconv -f cp437 -t utf-8 > $X/cb.txt; then
      ficha() {    # lo que se prueba y, de cada uno: «marca|nombre|PnP|su estado»
        local que=$1; shift
        if python3 -I - $X/cb.txt "$@" > $X/ficha.txt <<'PY'
import sys
l = open(sys.argv[1], encoding='utf-8').read().split('\n')
for q in sys.argv[2:]:
    marca, nombre, pnp, estado = q.split('|')
    c = '  %s %s  [%s]' % (marca, nombre, pnp)
    if c not in l:
        print('falta «%s»' % c)
        sys.exit(1)
    i = l.index(c)
    if ('       Estado: ' + estado) not in l[i + 1:i + 4]:
        print('«%s» no dice «%s»: %s' % (c, estado, ' / '.join(x.strip() for x in l[i + 1:i + 4])))
        sys.exit(1)
PY
        then ok "$que"; else ko "$que: $(cat $X/ficha.txt)"; fi
      }
      local NH="Funciona: no necesita controlador." SC="SIN CONTROLADOR: Hispa-Pentium aún no sabe usarlo."
      ficha "Administrador de dispositivos: la tapa la lleva ACPI.BIN; el teclado del Chromebook (GOOG000A), consola.cas" \
        "[OK]|Tapa del portátil|PNP0C0D|Funciona: lo lleva ACPI.BIN." "[OK]|Teclado del Chromebook (PS/2)|GOOG000A|Funciona: lo lleva consola.cas."
      ficha "lo que no hace falta ya no sale como fallo: las patillas, el TPM, el protocolo del EC, las tablas de coreboot, el DMA de los LPSS, el de dormir, la I2C sin usar y el HPET sin usar" \
        "[OK]|Patillas (GPIO) de Intel|INT33FC|$NH" "[OK]|Módulo de seguridad (TPM)|PNP0C31|$NH" "[OK]|Controlador embebido de Chrome (su protocolo)|GOOG0004|$NH" \
        "[OK]|Tablas de coreboot|BOOT0000|$NH" "[OK]|DMA de los periféricos de Intel (LPSS)|INTL9C60|$NH" "[OK]|Botón de suspender|PNP0C0E|$NH" \
        "[OK]|Controladora I2C (Intel LPSS)|80860F41|$NH" "[OK]|Temporizador de alta precisión (HPET)|PNP0103|$NH"
      ficha "y lo que falta de verdad sigue saliendo como fallo: el sonido (LPE), la pantalla táctil de Elan y (en QEMU, sin elantp.cas ni sdhci.cas en marcha) el touchpad y la eMMC" \
        "[!] |Sonido de Intel (LPE)|80860F28|$SC" "[!] |Pantalla táctil de Elan (I2C)|ELAN0001|$SC" "[!] |Touchpad de Elan (I2C)|ELAN0000|$SC" "[!] |Controladora eMMC (Intel)|80860F14|$SC"
    else ko "DISPOSIT /GUARDAR no deja CB.TXT"; fi
    if saca $X/q.img PANEL.INI $X/panel.ini && tr -d '\r' < $X/panel.ini | grep -q "^tapa=0$"; then
      S=$X/q.txt
      ok "la casilla se quita y PANEL.INI lo guarda (tapa=0)"
      if [ "$(grep -c '^escritorio: la pantalla, apagada (la tapa' $S)" = 1 ]; then ok "y con ella quitada, cerrar la tapa no apaga la pantalla"; else ko "con la casilla quitada la pantalla se apaga igual ($(grep -c '^escritorio: la pantalla, apagada (la tapa' $S) veces)"; fi
    else ko "PANEL.INI no guarda tapa=0: $(grep tapa $X/panel.ini 2> /dev/null | tr '\n' ' ')"; fi
    S=$X/q.txt
    if ! grep -q "excepción\|\*\*\*" $S; then ok "ni una excepción ni una queja del núcleo"; else ko "el núcleo se ha quejado: $(grep 'excepción\|\*\*\*' $S | head -2)"; fi
    [ -n "${CAPTURAS_A:-}" ] && { mkdir -p "$CAPTURAS_A"; cp $G/tapa*.ppm $X/cb.txt $X/q.txt "$CAPTURAS_A"/ 2> /dev/null; }
  else ko "no se puede preparar la prueba de la tapa en QEMU: $(tail -n 2 $X/hacer.txt $X/disco.txt 2> /dev/null | tr '\n' ' ')"; fi
fi
rm -rf $X
}
# sola
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
  AQUI=$(dirname "$(readlink -f "$0")")
  nok=0; fail=0
  ok() { echo "  OK   $1"; nok=$((nok + 1)); }
  ko() { echo "  FAIL $1"; fail=$((fail + 1)); }
  parte_chromebook
  echo "$nok bien, $fail mal"
  [ $fail = 0 ]
fi
