#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/prueba_wddm64.sh CARPETA_DEL_DRIVER [SALIDA]
# Hispa-64, WDDMD, etapa W1 (docs/64/HISPA-64.md, sección 75): el driver de
# gráficos de Windows del fabricante DENTRO de Hispa-64.
#   CARPETA_DEL_DRIVER: donde están viogpudo.sys y viogpudo.inf (de
#   virtio-win.iso, /viogpudo/w10/amd64/; no están en el repositorio).
# Hace la imagen (por la BIOS: con virtio-vga la pantalla del arranque es la
# VBE de la tarjeta), arranca Hispa-64 en QEMU sin ventana con «wddm=
# viogpudo,jaula» y comprueba, con lo que dice por el puerto serie y con
# CAPTURAS de la pantalla de QEMU (que hace QEMU, fuera del alcance del
# driver):
#   1. WDDMD se apunta, queda enjaulado (ni archivos, ni red, ni procesos,
#      ni volver a ser administrador) y toma SU tarjeta;
#   2. el driver de Red Hat arranca y la pantalla de Hispa-64 sale por él;
#   3. el escritorio (VENTANAS) y Ajustes: la resolución con sus opciones;
#   4. se cambia la resolución desde Ajustes (un clic): el driver pone el
#      modo, la pantalla de QEMU mide lo nuevo y el escritorio se recoloca;
#   5. sin pulsar «Conservar», vuelve sola a la de antes; pulsándolo, se queda.
# Para no rehacerlo todo: NUCLEO_DE=CARPETA (HISPA64.BIN y HISPA64.SIM ya
# hechos) y PROGS_DE=CARPETA (los programas ya hechos: hacen falta ORDENES,
# VENTANAS, AJUSTES, LETRAS.TAR, DEJAVU.TTF, ld-musl-x86_64.so.1 y WDDMD).
# Con KVM si lo hay. Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../.." && pwd)
DRV=${1:?uso: prueba_wddm64.sh CARPETA_DEL_DRIVER [SALIDA]}
T=${2:-$(mktemp -d /tmp/wddm64.XXXXXX)}; mkdir -p "$T"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$T/serie.txt" 2> /dev/null | tr -d '\r'; }
hay() { serie | grep -q -- "$1"; }
espera() { local i; for i in $(seq 1 $(( $2 * 4 ))); do hay "$1" && return 0; sleep 0.25; done; return 1; }
[ -f "$DRV/viogpudo.sys" ] && [ -f "$DRV/viogpudo.inf" ] || { echo "no están viogpudo.sys y viogpudo.inf en $DRV" >&2; exit 2; }

echo "== [WDDM W1] el driver de Windows de la gráfica virtual, dentro de Hispa-64 =="
# los programas: los dados (o los que haga imagen.sh), más el driver con su nombre en mayúsculas
P="$T/prog"; rm -rf "$P"; mkdir -p "$P"
if [ -n "${PROGS_DE:-}" ]; then cp "$PROGS_DE"/* "$P/"; else "$N64/programas/hazlos.sh" "$P" > "$T/hazlos.txt" 2>&1 || ko "hazlos.sh no hace los programas"; fi
cp "$DRV/viogpudo.sys" "$P/VIOGPUDO.SYS"; cp "$DRV/viogpudo.inf" "$P/VIOGPUDO.INF"
for f in ORDENES VENTANAS AJUSTES WDDMD; do [ -x "$P/$f" ] || ko "falta $f entre los programas"; done
if file "$P/WDDMD" | grep -q 'ELF 64-bit LSB pie executable, x86-64.*static-pie linked'; then ok "WDDMD: ELF64 estático y de posición libre ($(stat -c %s "$P/WDDMD") octetos)"
else ko "WDDMD no es un ELF estático de posición libre: $(file -b "$P/WDDMD" | cut -c1-80)"; fi
readelf -lW "$P/WDDMD" | awk '/GNU_STACK/ && $0 !~ /RWE/ { b = 1 } /LOAD/ && /RWE/ { m = 1 } END { exit !(b && !m) }' \
    && ok "WDDMD: sin pila ejecutable y sin trozos de escribir y ejecutar a la vez" || ko "WDDMD con memoria de escribir y ejecutar"
LINEA="apagar sinpruebas escribir ordenes sincasa wddm=viogpudo,jaula"
if ! PROGS_DE="$P" NUCLEO_DE="${NUCLEO_DE:-}" BIOS=1 "$N64/imagen.sh" "$T/img" prueba "$LINEA" > "$T/imagen.txt" 2>&1; then
    ko "imagen.sh no hace la imagen: $(tail -2 "$T/imagen.txt" | paste -sd ' ')"; echo "RESULTADO: $BIEN bien, $MAL mal"; exit 1
fi

ACEL=tcg; [ -w /dev/kvm ] && ACEL=kvm:tcg
rm -f "$T/serie.txt" "$T/mon.sock" "$T/qmp.sock"
setsid qemu-system-x86_64 -machine q35,accel=$ACEL -m 1024 -smp 2 \
    -drive file="$T/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -vga none -device virtio-vga -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$T/serie.txt" \
    -monitor unix:"$T/mon.sock",server,nowait -qmp unix:"$T/qmp.sock",server,nowait -no-reboot -nic none -rtc base=utc > "$T/qemu.txt" 2>&1 &
Q=$!
fin() { kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; }
teclas() { python3 -I "$N64/programas/teclas.py" "$T/mon.sock" "$@" 2> /dev/null; sleep 0.3; }
foto() { python3 -I "$N64/pantallazo.py" foto "$T/mon.sock" "$T/$1.ppm" 2> /dev/null; }
mide() { python3 -I -c 'import sys
try: p = open(sys.argv[1], "rb").read(64).split(None, 3); print(p[1].decode() + "x" + p[2].decode())
except Exception: print("sin captura")' "$T/$1.ppm"; }
# cuántos puntos (de una rejilla) NO son negros en el rectángulo x y an al de la captura
puntos() { python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read(); p = d.split(None, 4); an = int(p[1]); px = p[4]
x, y, w, h = map(int, sys.argv[2:6]); n = 0
for j in range(y, y + h, 4):
    for i in range(x, x + w, 4):
        o = (j * an + i) * 3
        n += px[o] > 40 or px[o + 1] > 40 or px[o + 2] > 40
print(n)' "$T/$1.ppm" "$2" "$3" "$4" "$5" 2> /dev/null || echo 0; }
raton() {   # X Y ANCHO ALTO [clic]: la tableta en el punto (X, Y) de una pantalla de ANCHO x ALTO
    python3 -I - "$T/qmp.sock" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
an, al = int(sys.argv[4]), int(sys.argv[5])
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + an - 2) // (an - 1)}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + al - 2) // (al - 1)}}])
if len(sys.argv) > 6:
    time.sleep(0.2)
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.2)
PY
    sleep 0.4
}
# dónde está (en la ventana de Ajustes) el mando «NOMBRE» según su última línea «ajustes: sitios:»; el título de la ventana mide 28
sitio() { serie | grep '^ajustes: sitios: ' | tail -1 | tr ';' '\n' | sed 's/^ajustes: sitios: //; s/^ //' | grep -m1 "^$1=" | sed 's/.*=//'; }

if ! espera '^/> ' 120; then
    ko "Hispa-64 no llega al intérprete: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; echo "RESULTADO: $BIEN bien, $MAL mal"; exit 1
fi
# 1. la jaula y la tarjeta
hay '^wddm: enjaulado: ' && hay '^wddm: jaula: abrir un archivo: no se deja; un socket: no se deja; otro proceso: no se deja; volver a administrador: no se deja; soy el usuario 65534$' \
    && ok "el servicio queda enjaulado: usuario 65534; ni abrir archivos, ni sockets, ni otros procesos, ni volver a ser administrador" \
    || ko "la jaula: $(serie | grep -m1 '^wddm: jaula' | cut -c1-200)"
hay '^El programa WDDMD (proceso [0-9]*) está enjaulado y ha pedido la llamada al sistema ' && ok "el núcleo dice cada llamada que le niega al servicio enjaulado" || ko "el núcleo no dice las llamadas negadas"
hay '^WDDM: el servicio (enjaulado, uid 65534) toma el aparato PCI .* (1AF4:1050; ' && hay '^wddm: tarjeta de pantalla .*: 1AF4:1050 (clase 03[0-9A-F]*): es de este driver$' \
    && ok "toma solo su tarjeta (la 1AF4:1050, de la clase de pantalla, que está entre los modelos del .inf)" || ko "no toma la tarjeta"
# 2. el driver y la pantalla
M0=$(serie | grep -o '^WDDM: la pantalla, por el driver del fabricante: [0-9x]*' | head -1 | grep -o '[0-9]*x[0-9]*$')
if hay '^wddm: driver VIOGPUDO.SYS: .* faltan 0$' && hay '^wddm: StartDevice: bien; 1 fuente(s) de imagen, 1 salida(s)$' && hay '^wddm: LISTO ' && hay '^WDDM: el servicio está listo' && [ -n "$M0" ]; then
    ok "viogpudo.sys (el driver de Windows de Red Hat) arranca dentro de Hispa-64: StartDevice bien, $(serie | grep -o 'los modos que ofrece el driver ([0-9]*)' | head -1 | grep -o '[0-9]*') modos, y pone $M0"
else ko "el driver no arranca: $(serie | grep '^wddm: ' | tail -3 | paste -sd '|' | cut -c1-300)"; fi
sleep 1; foto consola
[ "$(mide consola)" = "$M0" ] && [ "$(puntos consola 0 0 "${M0%x*}" "${M0#*x}")" -gt 300 ] \
    && ok "la consola de Hispa-64 se ve por el driver: la pantalla de QEMU mide $M0 y tiene el texto del arranque" || ko "la consola: la captura mide $(mide consola), $(puntos consola 0 0 600 400) puntos"
# 2 b. [W3] las interrupciones de verdad (por mensaje, puestas y recibidas por el núcleo) y el estado que publica el servicio
if hay '^WDDM: las interrupciones de la tarjeta, por mensaje (MSI-X, 3 mensaje(s), ' && hay '^wddm: dxgk: las interrupciones de la tarjeta llegan de verdad: por mensaje (MSI-X, 3 mensajes)'; then
    NI=$(serie | grep -o '^wddm: interrupciones DE VERDAD (MSI-X, 3 mensajes): [0-9]*; de ellas, del driver, [0-9]*' | head -1)
    [ -n "$NI" ] && [ "$(echo "$NI" | grep -o '): [0-9]*' | grep -o '[0-9]*')" -gt 0 ] && [ "${NI##* }" -gt 0 ] \
        && ok "las interrupciones de la tarjeta llegan de verdad (MSI-X, 3 mensajes: el núcleo las recibe y despierta al servicio, que llama a la rutina del driver); al arrancar, ${NI#*): }" \
        || ko "no llegan interrupciones de verdad: $(serie | grep -m1 '^wddm: interrupciones' | cut -c1-200)"
else ko "el núcleo no pone las interrupciones por mensaje: $(serie | grep -m1 'interrupciones de la tarjeta' | cut -c1-200)"; fi
teclas 'GPU{intro}'
espera '^VIOGPUDO.SYS: la pantalla sale por el driver de Windows, a [0-9x]*; .*interrupciones DE VERDAD' 15 \
    && ok "el programa GPU (cualquier programa: la llamada 640, operación 24) dice el estado que publica el servicio: $(serie | grep -m1 '^VIOGPUDO.SYS: la pantalla sale' | cut -c1-150)" \
    || ko "GPU no dice el estado: $(serie | tail -3 | paste -sd '|' | cut -c1-200)"
# 3. el escritorio y Ajustes
teclas 'VENTANAS AJUSTES{intro}'
if espera "^VENTANAS: en marcha: $M0" 30 && espera '^ajustes: resoluciones: ' 30; then
    RES=$(serie | grep '^ajustes: resoluciones: ' | tail -1 | sed 's/^ajustes: resoluciones: //')
    ok "el escritorio a $M0 por el driver; Ajustes ofrece las resoluciones del driver: $RES"
else ko "el escritorio o Ajustes no arrancan: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; RES=""; fi
sleep 2; foto escritorio
AN0=${M0%x*}; AL0=${M0#*x}
[ "$(mide escritorio)" = "$M0" ] && [ "$(puntos escritorio 0 $((AL0 - 24)) "$AN0" 20)" -gt $((AN0 / 8)) ] \
    && ok "el escritorio en la pantalla de QEMU: $M0, con su barra abajo" || ko "la captura del escritorio: $(mide escritorio)"
# 4. cambiar la resolución desde Ajustes: a 1024x768 (o a 800x600 si ya estaba)
NUEVA=1024x768; [ "$M0" = 1024x768 ] && NUEVA=800x600
IDX=$(tr ' ' '\n' <<< "$RES" | grep -n -x "$NUEVA" | cut -d: -f1)
cambia() {   # N.º de la opción (desde 0), ancho y alto de la pantalla de ahora: un clic en esa opción
    local s; s=$(sitio "Resolución/$1"); [ -n "$s" ] || return 1
    raton "${s%,*}" $(( ${s#*,} + 28 )) "$2" "$3" clic
}
if [ -n "$IDX" ] && cambia $((IDX - 1)) "$AN0" "$AL0" && espera "^VENTANAS: la pantalla ha cambiado: $NUEVA" 20; then
    sleep 1.5; foto cambiada
    AN1=${NUEVA%x*}; AL1=${NUEVA#*x}
    if hay "^ajustes: resolución $NUEVA: puesta" && hay "^wddm: cambio de modo a $NUEVA: hecho" && hay "^WDDM: la pantalla, por el driver del fabricante: $NUEVA" && [ "$(mide cambiada)" = "$NUEVA" ] \
       && [ "$(puntos cambiada 0 $((AL1 - 24)) "$AN1" 20)" -gt $((AN1 / 8)) ] && [ "$(puntos cambiada $((AN1 - 200)) 40 180 200)" -gt 200 ]; then
        ok "la resolución, cambiada desde Ajustes con un clic: el driver pone $NUEVA, la pantalla de QEMU mide $NUEVA y el escritorio se recoloca (la barra abajo, la ventana a lo ancho)"
    else ko "tras el cambio: la captura mide $(mide cambiada); $(serie | grep 'cambio de modo\|resolución' | tail -2 | paste -sd '|' | cut -c1-200)"; fi
    # 5. sin «Conservar», vuelve sola
    if espera "^ajustes: resolución: vuelve a $M0" 25 && espera "^VENTANAS: la pantalla ha cambiado: $M0" 10; then
        sleep 1.5; foto vuelta
        [ "$(mide vuelta)" = "$M0" ] && ok "sin pulsar «Conservar», a los 15 s vuelve sola a $M0 (la pantalla de QEMU, otra vez $M0)" || ko "al volver, la captura mide $(mide vuelta)"
    else ko "no vuelve sola a $M0"; fi
    # y con «Conservar», se queda
    N=$(serie | grep -c '^VENTANAS: la pantalla ha cambiado')
    if cambia $((IDX - 1)) "$AN0" "$AL0" && espera "^ajustes: resolución $NUEVA: puesta.*" 20; then
        for _ in $(seq 1 40); do [ "$(serie | grep -c '^VENTANAS: la pantalla ha cambiado')" -gt "$N" ] && break; sleep 0.25; done
        sleep 2
        s=$(sitio '¿Se ve bien?')
        if [ -n "$s" ]; then raton "${s%,*}" $(( ${s#*,} + 28 )) "$AN1" "$AL1" clic; fi
        if espera "^ajustes: resolución $NUEVA conservada" 10; then
            sleep 17; foto conservada
            [ "$(mide conservada)" = "$NUEVA" ] && ! serie | grep -A99 "resolución $NUEVA conservada" | grep -q 'resolución: vuelve' \
                && ok "pulsando «Conservar», la resolución nueva se queda ($NUEVA a los 17 s)" || ko "tras conservar, la captura mide $(mide conservada)"
        else ko "no se llega a pulsar «Conservar» (su sitio: «$s»)"; fi
    else ko "el segundo cambio de resolución no se hace"; fi
else ko "no se cambia la resolución (la opción de $NUEVA, la n.º «$IDX»; su sitio: «$(sitio "Resolución/$((${IDX:-1} - 1))")»): $(serie | tail -2 | paste -sd '|' | cut -c1-200)"; fi
hay 'parado\|PARADO' && ko "algo se ha parado: $(serie | grep -m1 'parado\|PARADO' | cut -c1-200)"
fin
echo "RESULTADO: $BIEN bien, $MAL mal (lo dicho y las capturas, en $T)"
[ "$MAL" = 0 ]
