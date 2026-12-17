#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/prueba_wddm_acpi.sh [CARPETA_DEL_DRIVER [SALIDA]]
# Hispa-64, WDDMD, etapa W2 (docs/64/HISPA-64.md, sección 75): el ACPI de la
# tarjeta de gráficos para el driver del fabricante (en un portátil con dos
# gráficas el driver de NVIDIA lee la ROM de la tarjeta por el método _ROM y
# usa _DSM y _DOD: sin eso no arranca).
#  1. En el equipo de compilación (build/acpi_sim, de 32 bits: «make
#     build/acpi_sim»): acpi/hispa64/wddm_acpi.c con ACPICA contra
#     a) una tarjeta de mentira (tests/acpi/haz_wddm.py) en las tablas del
#        Toshiba NB250: el aparato por su _ADR, los hijos, _DOD (un
#        paquete), _DSM (con sus cuatro argumentos), _ROM (un búfer de
#        4 KB), un método de un hijo, y lo que NO se deja: un método de fuera
#        de la lista (_INI), uno de otro aparato y un pedido mal hecho;
#     b) las tablas de verdad del Asus GL553V (tests/acpi/asus-gl553vd): el
#        aparato de la GTX 1050 (\_SB.PCI0.PEG0.PEGP, detrás del puente
#        00:01.0), su _DSM y su _ROM.
#  2. Con CARPETA_DEL_DRIVER (viogpudo.sys y viogpudo.inf), dentro de
#     Hispa-64 en QEMU con esa tarjeta de mentira en una tabla de ACPI
#     (-acpitable) y «wddm=viogpudo,acpi»: el servicio enjaulado hace los
#     pedidos de control de ACPI de Windows que haría un driver de portátil
#     (los hijos, _DOD, _DSM, _ROM entera a trozos, un hijo por su ruta) y
#     el núcleo los evalúa con ACPICA; lo que no se deja, no.
#     NUCLEO_DE=CARPETA y PROGS_DE=CARPETA (con ACPICA64.BIN), como en
#     prueba_wddm64.sh.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../.." && pwd)
RAIZ=$(cd "$AQUI/../../../.." && pwd)
DRV=${1:-}
T=${2:-$(mktemp -d /tmp/wddm-acpi.XXXXXX)}; mkdir -p "$T"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
python3 -I "$RAIZ/tests/acpi/haz_wddm.py" "$T/wddm-qemu.aml" || { echo "no se hace la tabla de prueba" >&2; exit 2; }
# (para QEMU: su DSDT ya tiene un aparato para 00:01.0, \_SB.PCI0.S08; los métodos se le añaden a ese)
python3 -I "$RAIZ/tests/acpi/haz_wddm.py" "$T/wddm-qemu-s08.aml" S08 || exit 2

echo "== [WDDM W2] el ACPI de la tarjeta para el driver: ACPICA en el equipo de compilación =="
if (cd "$RAIZ" && make -s build/acpi_sim) > "$T/make.txt" 2>&1; then
    A=$RAIZ/tests/acpi; S=$RAIZ/build/acpi_sim
    D=$A/toshiba-nb250
    timeout 120 "$S" -n 1 -t $D/FACP.BIN -t $D/FACS.BIN -t $D/DSDT.BIN -t $D/SSDT1.BIN -t $D/SSDT2.BIN -t $D/SSDT3.BIN -t "$T/wddm-qemu.aml" \
        -e $D/escenario.txt -wddm 10000 FFFFFFFF > "$T/sim-a.txt" 2>&1
    h() { grep -a -q -- "$1" "$T/sim-$2.txt"; }
    h '^WDDM aparato: estado=0 \[\\_SB_.PCI0.WGPU\]' a && h '^WDDM hijo 0: marcas=1 \[\\_SB_.PCI0.WGPU\]' a && h '^WDDM hijo [0-9]*: marcas=1 \[\\_SB_.PCI0.WGPU.DD01\]' a \
        && h '^WDDM hijo [0-9]*: marcas=0 \[\\_SB_.PCI0.WGPU._ROM\]' a && h '^WDDM hijo [0-9]*: marcas=0 \[\\_SB_.PCI0.WGPU._DSM\]' a \
        && ok "la tarjeta de mentira: su aparato de ACPI por el _ADR, y sus hijos: el primero, él mismo; luego TODO lo de dentro (los métodos, sin marca; el aparato DD01, con la de «tiene cosas dentro»)" \
        || ko "el aparato o los hijos: $(grep -a -m2 '^WDDM' "$T/sim-a.txt" | paste -sd '|')"
    h '^WDDM _DOD: estado=0 cuenta=1 octetos=20 tipo=3 largo=16 .*: 03 00 10 00 00 00 04 00 00 01 00 00 00 00 04 00 10 01 00 00' a \
        && h '^WDDM _DSM: estado=0 cuenta=1 octetos=8 tipo=2 largo=4 .*: 02 00 04 00 73 00 05 00' a \
        && h '^WDDM _ROM: estado=0 cuenta=1 octetos=4100 tipo=2 largo=4096 .*: 02 00 00 10 55 AA 30 ' a \
        && h '^WDDM _DCS del hijo DD01: estado=0 cuenta=1 octetos=8 tipo=0 largo=4 .*: 00 00 04 00 1F 00 00 00' a \
        && ok "_DOD (un paquete de 2 enteros), _DSM (4 argumentos: un búfer de 4), _ROM (4096 octetos, empieza por 55 AA) y _DCS de un hijo" \
        || ko "los métodos: $(grep -a '^WDDM _D\|^WDDM _ROM' "$T/sim-a.txt" | cut -c1-90 | paste -sd '|')"
    h '^WDDM _INI (no se deja): estado=3 ' a && h '^WDDM _STA de fuera (no está): estado=2 ' a && h '^WDDM _DSM mal hecho: estado=6 ' a && h '^WDDM _BCL: estado=2 ' a \
        && ok "lo que no se deja: un método de fuera de la lista (_INI), uno de otro aparato (con «^»), un pedido mal hecho; y uno que no está" \
        || ko "lo que no se deja: $(grep -a 'no se deja\|de fuera\|mal hecho' "$T/sim-a.txt" | cut -c1-70 | paste -sd '|')"
    D=$A/asus-gl553vd; TB="-t $D/FACP.BIN -t $D/FACS.BIN -t $D/DSDT.BIN"; for n in 1 2 3 4 5 6 7 8 9 10; do TB="$TB -t $D/SSDT$n.BIN"; done
    # shellcheck disable=SC2086
    timeout 120 "$S" -n 1 $TB -wddm 10000 0 > "$T/sim-b.txt" 2>&1
    h '^WDDM aparato: estado=0 \[\\_SB_.PCI0.PEG0.PEGP\]' b && h '^WDDM objetos _DSM: estado=0 cuenta=1 \[\\_SB_.PCI0.PEG0.PEGP._DSM\]' b \
        && h '^WDDM _DSM: estado=0 cuenta=1 octetos=8 tipo=2 largo=4 ' b && h '^WDDM _ROM: estado=0 cuenta=1 octetos=4100 tipo=2 largo=4096 ' b \
        && ok "las tablas de verdad del Asus GL553V: la GTX 1050 (01:00.0, detrás del puente 00:01.0) es \\_SB.PCI0.PEG0.PEGP; su _DSM contesta y su _ROM da 4096 octetos" \
        || ko "las tablas del Asus: $(grep -a '^WDDM aparato\|^WDDM _DSM:\|^WDDM _ROM' "$T/sim-b.txt" | cut -c1-90 | paste -sd '|')"
    # (lo que hizo fallar la prueba WDDM-NVIDIA-2: dentro de PEGP no hay ningún aparato, solo métodos y nombres; el driver de
    # NVIDIA necesita que la lista traiga algo más que el propio aparato, y Windows da todos los objetos)
    NH=$(grep -a -c '^WDDM hijo [0-9]*: ' "$T/sim-b.txt"); NA=$(grep -a -c '^WDDM hijo [0-9]*: marcas=1 ' "$T/sim-b.txt")
    [ "$NH" -gt 10 ] && [ "$NA" = 1 ] && h '^WDDM hijo [0-9]*: marcas=0 \[\\_SB_.PCI0.PEG0.PEGP._ROM\]' b && h '^WDDM hijo [0-9]*: marcas=0 \[\\_SB_.PCI0.PEG0.PEGP._DSM\]' b \
        && ok "los hijos de la GTX 1050 del Asus: $NH objetos (él mismo y sus métodos y nombres, entre ellos _ROM y _DSM); con cosas dentro, solo él" \
        || ko "las tablas del Asus: $(grep -a '^WDDM aparato\|^WDDM _DSM:\|^WDDM _ROM' "$T/sim-b.txt" | cut -c1-90 | paste -sd '|')"
    # (lo visto en la prueba WDDM-NVIDIA-3: los 10 _DSM del driver daban «el pedido no vale»)
    h '^WDDM _DSM con el cuarto argumento como lo manda el driver (tipo 3, 4 octetos sueltos): estado=0 cuenta=1 octetos=8 tipo=2 largo=4 .*: 02 00 04 00 73 00 05 00' b \
        && h '^WDDM _DSM del driver, identificador 5: estado=0 cuenta=1 octetos=8 tipo=2 largo=4 ' b && h '^WDDM _DSM del driver, identificador 8: estado=0 cuenta=1 octetos=8 tipo=2 largo=4 ' b \
        && [ "$(grep -a -c '^WDDM _DSM del driver, identificador [1-9]: estado=0 cuenta=1 octetos=8 ' "$T/sim-b.txt")" = 9 ] \
        && h '^WDDM _DSM A3132D01 con 8 octetos sueltos: estado=0 cuenta=1 octetos=8 ' b && h '^WDDM _DSM A3132D01 con 8 octetos que parecen un entero: estado=0 cuenta=1 octetos=8 ' b \
        && ok "los _DSM del Asus como los manda el driver de NVIDIA (el cuarto argumento, un «paquete» de 4 octetos sueltos), función 0 de sus 9 identificadores: contestan todos (4 con su máscara de funciones; los demás, «no lo llevo»)" \
        || ko "los _DSM del driver: $(grep -a '^WDDM _DSM con\|^WDDM _DSM del driver' "$T/sim-b.txt" | grep -a -v 'estado=0' | cut -c1-80 | paste -sd '|')"
else
    echo "  (sin build/acpi_sim: hace falta el gcc de 32 bits; se salta: $(tail -1 "$T/make.txt" | cut -c1-120))"
fi

if [ -n "$DRV" ]; then
    echo "== [WDDM W2] lo mismo, dentro de Hispa-64 (QEMU): el servicio enjaulado pide y el núcleo evalúa =="
    serie() { iconv -f CP437 -t UTF-8 "$T/serie.txt" 2> /dev/null | tr -d '\r'; }
    hay() { serie | grep -q -- "$1"; }
    espera() { local i; for i in $(seq 1 $(( $2 * 4 ))); do hay "$1" && return 0; sleep 0.25; done; return 1; }
    [ -f "$DRV/viogpudo.sys" ] && [ -f "$DRV/viogpudo.inf" ] || { echo "no están viogpudo.sys y viogpudo.inf en $DRV" >&2; exit 2; }
    P="$T/prog"; rm -rf "$P"; mkdir -p "$P"
    if [ -n "${PROGS_DE:-}" ]; then cp "$PROGS_DE"/* "$P/"; else "$N64/programas/hazlos.sh" "$P" > "$T/hazlos.txt" 2>&1 || ko "hazlos.sh no hace los programas"; fi
    cp "$DRV/viogpudo.sys" "$P/VIOGPUDO.SYS"; cp "$DRV/viogpudo.inf" "$P/VIOGPUDO.INF"
    [ -f "$P/ACPICA64.BIN" ] || ko "falta ACPICA64.BIN entre los programas"
    LINEA="apagar sinpruebas escribir ordenes sincasa wddm=viogpudo,acpi,hilos"
    if ! PROGS_DE="$P" NUCLEO_DE="${NUCLEO_DE:-}" BIOS=1 "$N64/imagen.sh" "$T/img" prueba "$LINEA" > "$T/imagen.txt" 2>&1; then
        ko "imagen.sh no hace la imagen: $(tail -2 "$T/imagen.txt" | paste -sd ' ')"; echo "RESULTADO: $BIEN bien, $MAL mal"; exit 1
    fi
    ACEL=tcg; [ -w /dev/kvm ] && ACEL=kvm:tcg
    rm -f "$T/serie.txt"
    setsid qemu-system-x86_64 -machine q35,accel=$ACEL -m 1024 -smp 2 \
        -drive file="$T/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
        -vga none -device virtio-vga -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$T/serie.txt" \
        -acpitable file="$T/wddm-qemu-s08.aml" -no-reboot -nic none -rtc base=utc > "$T/qemu.txt" 2>&1 &
    Q=$!
    fin() { kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; }
    if ! espera '^/> ' 120; then
        ko "Hispa-64 no llega al intérprete: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; echo "RESULTADO: $BIEN bien, $MAL mal"; exit 1
    fi
    p() { serie | grep -m1 -- "^wddm: acpi: prueba: $1" | cut -c1-230; }
    hay '^wddm: acpi: el aparato de ACPI de la tarjeta es \\_SB.PCI0.S08 ' && ok "el núcleo encuentra el aparato de ACPI de la tarjeta tomada (00:01.0): \\_SB.PCI0.S08" \
        || ko "el aparato: $(serie | grep -m1 '^wddm: acpi:' | cut -c1-200)"
    hay '^wddm: acpi: prueba: hijos: 00000000, [0-9]* octetos, cabecera AeiG, cuántos [0-9][0-9]*$' && hay '^wddm: acpi: hijo 0: \\_SB.PCI0.S08 (con cosas dentro)$' \
        && hay '^wddm: acpi: hijo [0-9]*: \\_SB.PCI0.S08.DD01 (con cosas dentro)$' && hay '^wddm: acpi: hijo [0-9]*: \\_SB.PCI0.S08._ROM$' \
        && hay '^wddm: acpi: prueba: hijos sin sitio: 80000005, 8 octetos, harían falta [0-9]*$' \
        && ok "los hijos (32C020h, respuesta «AeiG»): él mismo, sus métodos y DD01; sin sitio, «desborda» y dice cuánto haría falta" || ko "los hijos: $(p hijos)"
    hay '^wddm: acpi: prueba: hijos, en dos veces: la primera (sitio para 20): 80000005, 20 octetos, cabecera AeiG, hacen falta [0-9]*; la entrada sigue igual$' \
        && hay '^wddm: acpi: prueba: hijos, en dos veces: la segunda (sitio para [0-9]*): 00000000, [0-9]* octetos, cabecera AeiG, cuántos [0-9]*; el primero: marcas 1, largo 14, «\\_SB.PCI0.S08»; detrás no se toca; la entrada sigue igual$' \
        && ok "los hijos como los pide un driver de verdad (el de NVIDIA): la salida aparte de la entrada, primero con sitio para 20 y luego con lo que hace falta; la entrada no se toca" \
        || ko "los hijos en dos veces: $(p 'hijos, en dos veces: la primera') | $(p 'hijos, en dos veces: la segunda')"
    hay '^wddm: acpi: prueba: _DOD con la salida aparte y sitio para 12: C0000023, 0 octetos; la salida no se toca$' \
        && hay '^wddm: acpi: prueba: _DOD con la salida aparte: 00000000, 28 octetos, cabecera AeoB, largo 28, cuántos 2; la entrada sigue igual$' \
        && ok "un método con la salida aparte: bien; sin sitio ni para la cabecera, un error y la salida sin tocar" || ko "_DOD con la salida aparte: $(p '_DOD con la salida aparte')"
    hay '^wddm: acpi: prueba: _DOD: 00000000, 28 octetos, cabecera AeoB, largo 28, cuántos 2; el primero: tipo 0, largo 4, valor 100h; el segundo: 110h$' \
        && ok "_DOD (32C004h, «AeiB»): el paquete, abierto en sus 2 enteros (100h y 110h), como lo da Windows" || ko "_DOD: $(p _DOD)"
    hay '^wddm: acpi: prueba: _DSM: 00000000, 20 octetos, cuántos 1; tipo 2, largo 4: 73 00 05 00$' \
        && ok "_DSM («AeiC», 4 argumentos: identificador, revisión, función y un búfer): devuelve su búfer de 4" || ko "_DSM: $(p '_DSM:')"
    hay '^wddm: acpi: prueba: _DSM como lo manda el driver de NVIDIA (el cuarto argumento, tipo 3 con 4 octetos sueltos): 00000000, 20 octetos, cabecera AeoB, largo 20, cuántos 1; tipo 2, largo 4: 73 00 05 00; detrás no se toca$' \
        && ok "_DSM como lo manda el driver de NVIDIA (el cuarto argumento, un «paquete» de 4 octetos sueltos: se da como búfer): contesta, en una respuesta «AeoB» de 20 octetos" || ko "_DSM como el driver: $(p '_DSM como')"
    hay '^wddm: acpi: prueba: _DSM con el cuarto argumento de 8 octetos sueltos y el tamaño de la cabecera corto: 00000000, 20 octetos, cabecera AeoB, cuántos 1; tipo 2, largo 4$' \
        && ok "_DSM con 124 octetos de entrada, el cuarto argumento de 8 octetos sueltos y el «Size» de la cabecera en 44 (el A3132D01 del driver de NVIDIA): vale" || ko "_DSM de 8 octetos: $(p '_DSM con el cuarto argumento de 8')"
    hay '^wddm: acpi: prueba: _ROM: 6000 octetos leídos, suma [0-9A-F]* ' && hay '^wddm: acpi: la ROM de la tarjeta leída por _ROM: hasta 6000 octetos .* empieza por AA55 (la firma de una ROM: bien)$' \
        && ok "_ROM: la ROM entera (6000 octetos) a trozos de 4 KB, con su firma 55 AA" || ko "_ROM: $(p _ROM)"
    hay '^wddm: acpi: prueba: _DCS del hijo DD01, por su ruta entera: 00000000, 20 octetos, valor 1Fh$' && ok "un método de un hijo por su ruta entera (32C018h, «AeiA»): _DCS de DD01" || ko "el hijo: $(p '_DCS')"
    hay '^wddm: acpi: prueba: _INI (no se deja): C0000034$' && hay '^wddm: acpi: prueba: un método de otro aparato: C0000034$' && hay '^wddm: acpi: prueba: _DSM mal hecho: C000000D$' \
        && ok "lo que no se deja: _INI (no es de la lista), un método de otro aparato (\\_SB.PCI0.LPCB._STA) y un pedido mal hecho" \
        || ko "lo que no se deja: $(p '_INI') | $(p 'un método de otro') | $(p '_DSM mal')"
    hay '^wddm: StartDevice: bien; 1 fuente(s) de imagen, 1 salida(s)$' && hay '^wddm: LISTO ' && ok "y el driver de la gráfica virtual arranca igual que antes (sin pedir nada a ACPI)" \
        || ko "el driver no arranca: $(serie | grep '^wddm: ' | tail -2 | paste -sd '|' | cut -c1-250)"
    # (lo que se dice si un paso no acaba: dónde está cada hilo; aquí, con el driver ya en marcha)
    hay '^wddm:   los [0-9]* hilos en los que corre el driver, ahora:$' && hay '^wddm:     - el del arranque (el que llama al driver' && hay '^wddm:     - el de dxgkrnl que llama a su rutina de interrupción' \
        && hay '^wddm:       ahora mismo está en ' \
        && ok "dónde está cada hilo (lo que se dice si un paso no acaba): $(serie | grep -c '^wddm:     - ') hilos con su nombre, su IRQL y a qué esperan; $(serie | grep -c '^wddm:       ahora mismo está en ') contestan a «dime dónde estás» dentro de Hispa-64" \
        || ko "dónde está cada hilo: $(serie | grep -A8 'hilos en los que corre' | cut -c1-120 | paste -sd '|')"
    hay 'parado\|PARADO' && ko "algo se ha parado: $(serie | grep -m1 'parado\|PARADO' | cut -c1-200)"
    fin
fi
echo "RESULTADO: $BIEN bien, $MAL mal (lo dicho, en $T)"
[ "$MAL" = 0 ]
