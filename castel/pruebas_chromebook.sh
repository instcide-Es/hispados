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
else
  ko "CBPRUEBA.BIN (nucleo32/ucbprue.cas) no compila"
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
