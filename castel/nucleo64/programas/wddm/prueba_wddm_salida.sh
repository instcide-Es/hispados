#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/prueba_wddm_salida.sh CARPETA_DEL_DRIVER [SALIDA]
# Hispa-64, WDDMD, W10 (docs/64/HISPA-64.md, sección 75): la salida a la
# pantalla por el driver de gráficos de Windows, con reintentos acotados y
# vuelta al modo seguro, y las vallas de lo que la tarjeta dice que ha acabado.
#   CARPETA_DEL_DRIVER: donde están viogpudo.sys y viogpudo.inf (de
#   virtio-win.iso, /viogpudo/w10/amd64/; no están en el repositorio).
# Cuatro arranques de Hispa-64 en QEMU (sin ventana, BIOS + virtio-vga), con
# fallos a propósito (opciones de las pruebas de «wddm=»):
#   1. «fallasalida=2,progreso»: la primera salida falla dos veces y sale al
#      tercer intento; y el driver de Red Hat avisa al acabar cada
#      presentación (su opción UsePresentProgress): los avisos van a su valla;
#   2. «fallasalida=9»: la primera salida no sale en cuatro intentos (2,5 s
#      de pausas): el servicio se rinde, para el driver y Hispa-64 sigue con
#      la pantalla del firmware;
#   3. «fallacambio=2» y «GPU MODO 800x600»: el cambio y la vuelta al modo de
#      antes fallan dos veces en total; al tercer intento vuelve el modo de
#      antes, y se le dice que no a quien pidió el cambio;
#   4. «fallacambio=9,1024x768» y «GPU MODO 800x600»: no vuelve en cuatro intentos:
#      el servicio se rinde, para el driver (StopDevice) y el núcleo pone
#      otra vez la pantalla del firmware (el modo seguro): la captura de QEMU
#      tiene la medida del firmware y se ve la consola, que sigue atendiendo.
# Para no rehacerlo todo: NUCLEO_DE=CARPETA (HISPA64.BIN y HISPA64.SIM) y
# PROGS_DE=CARPETA (los programas ya hechos, con WDDMD y GPU). Con KVM si lo
# hay. Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../.." && pwd)
DRV=${1:?uso: prueba_wddm_salida.sh CARPETA_DEL_DRIVER [SALIDA]}
T=${2:-$(mktemp -d /tmp/wddm-salida.XXXXXX)}; mkdir -p "$T"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
[ -f "$DRV/viogpudo.sys" ] && [ -f "$DRV/viogpudo.inf" ] || { echo "no están viogpudo.sys y viogpudo.inf en $DRV" >&2; exit 2; }
P="$T/prog"; rm -rf "$P"; mkdir -p "$P"
if [ -n "${PROGS_DE:-}" ]; then cp "$PROGS_DE"/* "$P/"; else "$N64/programas/hazlos.sh" "$P" > "$T/hazlos.txt" 2>&1 || ko "hazlos.sh no hace los programas"; fi
cp "$DRV/viogpudo.sys" "$P/VIOGPUDO.SYS"; cp "$DRV/viogpudo.inf" "$P/VIOGPUDO.INF"
for f in ORDENES GPU WDDMD; do [ -x "$P/$f" ] || ko "falta $f entre los programas"; done
ACEL=tcg; [ -w /dev/kvm ] && ACEL=kvm:tcg
NUC=${NUCLEO_DE:-}

# un arranque: CASO (nombre) y las opciones de wddm=; deja $T/CASO/serie.txt y arranca QEMU (su grupo, en Q)
arranca() {
    local c=$1 opc=$2 d="$T/$1"; mkdir -p "$d"
    if ! PROGS_DE="$P" NUCLEO_DE="$NUC" BIOS=1 "$N64/imagen.sh" "$d/img" prueba "apagar sinpruebas escribir ordenes sincasa wddm=viogpudo,$opc" > "$d/imagen.txt" 2>&1; then
        ko "$c: imagen.sh no hace la imagen: $(tail -2 "$d/imagen.txt" | paste -sd ' ')"; return 1
    fi
    [ -z "$NUC" ] && NUC="$d/img"                       # (el núcleo, una vez)
    rm -f "$d/serie.txt" "$d/mon.sock"
    setsid qemu-system-x86_64 -machine q35,accel=$ACEL -m 1024 -smp 2 \
        -drive file="$d/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
        -vga none -device virtio-vga -display none -serial file:"$d/serie.txt" \
        -monitor unix:"$d/mon.sock",server,nowait -no-reboot -nic none -rtc base=utc > "$d/qemu.txt" 2>&1 &
    Q=$!; D=$d
}
fin() { kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; }
serie() { iconv -f CP437 -t UTF-8 "$D/serie.txt" 2> /dev/null | tr -d '\r'; }
hay() { serie | grep -q -- "$1"; }
espera() { local i; for i in $(seq 1 $(( $2 * 4 ))); do hay "$1" && return 0; sleep 0.25; done; return 1; }
teclas() { python3 -I "$N64/programas/teclas.py" "$D/mon.sock" "$@" 2> /dev/null; sleep 0.3; }
foto() { python3 -I "$N64/pantallazo.py" foto "$D/mon.sock" "$D/$1.ppm" 2> /dev/null; }
mide() { python3 -I -c 'import sys
try: p = open(sys.argv[1], "rb").read(64).split(None, 3); print(p[1].decode() + "x" + p[2].decode())
except Exception: print("sin captura")' "$D/$1.ppm"; }
puntos() { python3 -I -c 'import sys
d = open(sys.argv[1], "rb").read(); p = d.split(None, 4); an = int(p[1]); al = int(p[2]); px = p[4]; n = 0
for j in range(0, al, 4):
    for i in range(0, an, 4):
        o = (j * an + i) * 3
        n += px[o] > 40 or px[o + 1] > 40 or px[o + 2] > 40
print(n)' "$D/$1.ppm" 2> /dev/null || echo 0; }
llega() { espera '^/> ' 120 || { ko "$1: Hispa-64 no llega al intérprete: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; return 1; }; }
vallas() { serie | grep -o 'avisos del driver desde su interrupción: [0-9]*[^;]*' | tail -1; }

echo "== [WDDM W10] la salida con reintentos acotados, el modo seguro y las vallas =="
# 1. la primera salida, al tercer intento; los avisos de presentación acabada, a su valla
if arranca uno "jaula,fallasalida=2,progreso" && llega uno; then
    M0=$(serie | grep -o '^WDDM: la pantalla, por el driver del fabricante: [0-9x]*' | head -1 | grep -o '[0-9]*x[0-9]*$')
    if hay '^wddm: la salida a [0-9x]* falla (un fallo a propósito (las pruebas)): intento 2 de 4' && hay '^wddm: la salida a [0-9x]*: bien al intento 3 de 4' && hay '^wddm: LISTO ' && [ -n "$M0" ]; then
        ok "la primera salida falla dos veces y sale al tercer intento (con pausas de 250 y 750 ms): el driver pone $M0 y el servicio queda listo"
    else ko "la primera salida con dos fallos: $(serie | grep '^wddm: la salida\|^wddm: RESUMEN' | tail -3 | paste -sd '|' | cut -c1-300)"; fi
    sleep 1; foto uno
    [ "$(mide uno)" = "$M0" ] && [ "$(puntos uno)" -gt 300 ] && ok "y se ve: la captura de QEMU mide $M0 y tiene la consola" || ko "la captura: $(mide uno), $(puntos uno) puntos"
    teclas 'GPU{intro}'; sleep 3
    V=$(vallas)
    if hay '^wddm: se le pide al driver que avise al acabar cada presentación' && echo "$V" | grep -q 'progreso de una presentación [1-9]'; then
        ok "el driver de Red Hat avisa desde su interrupción al acabar cada presentación (DxgkCbNotifyInterrupt, tipo 6): van a su valla ($V)"
    else ko "los avisos de presentación acabada: «$V»"; fi
    hay '^El programa WDDMD .* ha caído\|PARADO\|parado' && ko "algo se ha parado: $(serie | grep -m1 'caído\|PARADO\|parado' | cut -c1-200)"
    fin
fi
# 2. la primera salida no sale: se rinde y Hispa-64 sigue con la pantalla del firmware
if arranca dos "jaula,fallasalida=9" && llega dos; then
    if hay '^wddm: la salida a [0-9x]*: 4 intentos seguidos sin poder: se deja' && hay '^wddm: RENDIDO: ' && hay '^wddm: StopDevice: ' && hay '^WDDM: WDDMD ha acabado con el código 1'; then
        ok "la primera salida no sale en 4 intentos: el servicio se rinde, para el driver (StopDevice) y acaba; el arranque sigue"
    else ko "la primera salida sin salir: $(serie | grep '^wddm: la salida\|RENDIDO\|^WDDM: ' | tail -4 | paste -sd '|' | cut -c1-300)"; fi
    sleep 1; foto dos; G=$(mide dos)
    ! hay '^WDDM: la pantalla, por el driver del fabricante' && [ "$(puntos dos)" -gt 300 ] \
        && ok "la pantalla nunca ha pasado al driver: se queda la del firmware ($G) con la consola" || ko "la pantalla: $G, $(puntos dos) puntos"
    fin
fi
# 3. un cambio de modo que no sale: vuelve al de antes al tercer intento
if arranca tres "jaula,fallacambio=2" && llega tres; then
    M0=$(serie | grep -o '^WDDM: la pantalla, por el driver del fabricante: [0-9x]*' | head -1 | grep -o '[0-9]*x[0-9]*$')
    OTRO=800x600; [ "$M0" = 800x600 ] && OTRO=1024x768
    teclas "GPU MODO $OTRO{intro}"
    if espera "^GPU: el modo $OTRO: no lo ofrece el driver, o no ha podido ponerlo" 20 && hay "^wddm: cambio de modo a $OTRO: no se ha podido (un fallo a propósito (las pruebas)): se vuelve a $M0" \
       && hay "^wddm: la salida a $M0: bien al intento 3 de 4"; then
        ok "«GPU MODO $OTRO» con dos fallos: el cambio no sale, la vuelta a $M0 sale al tercer intento y a quien lo pidió se le dice que no"
    else ko "el cambio con dos fallos: $(serie | grep '^GPU:\|^wddm: la salida\|^wddm: cambio' | tail -4 | paste -sd '|' | cut -c1-300)"; fi
    sleep 1; foto tres
    [ "$(mide tres)" = "$M0" ] && [ "$(puntos tres)" -gt 300 ] && ok "la pantalla sigue por el driver a $M0" || ko "tras el cambio: la captura mide $(mide tres)"
    teclas "GPU MODO $OTRO{intro}"
    espera "^GPU: el modo $OTRO: puesto" 20 && hay "^wddm: cambio de modo a $OTRO: hecho" && sleep 1 && foto tres2 && [ "$(mide tres2)" = "$OTRO" ] \
        && ok "y luego, sin fallos, «GPU MODO $OTRO» lo pone (la captura mide $OTRO)" || ko "el segundo cambio: $(serie | grep '^GPU:' | tail -1)"
    fin
fi
# 4. un cambio de modo tras el que la salida no vuelve: se rinde y vuelve la pantalla del firmware
if arranca cuatro "jaula,fallacambio=9,1024x768" && llega cuatro; then   # (el driver, a otra medida que la del firmware: que se vea que vuelve)
    sleep 1; foto antes; M0=$(mide antes)
    G=$(serie | grep -o 'modo seguro), [0-9x]*' | tail -1)
    OTRO=800x600; [ "$M0" = 800x600 ] && OTRO=1024x768
    teclas "GPU MODO $OTRO{intro}"
    if espera '^WDDM: el servicio se rinde: la pantalla vuelve a la del firmware (modo seguro), [0-9x]*' 30 && hay '^wddm: RENDIDO: ' && hay '^wddm: la pantalla ha vuelto a la del firmware'; then
        G=$(serie | grep -o 'modo seguro), [0-9]*x[0-9]*' | tail -1 | grep -o '[0-9]*x[0-9]*$')
        ok "tras «GPU MODO $OTRO», 4 intentos sin poder volver: el servicio se rinde, para el driver y el núcleo pone otra vez la pantalla del firmware ($G)"
    else ko "rendirse tras un cambio: $(serie | grep 'RENDIDO\|modo seguro\|^wddm: la salida' | tail -3 | paste -sd '|' | cut -c1-300)"; G=""; fi
    espera '^GPU: el modo ' 20; R=$(serie | grep '^GPU: el modo ' | tail -1)
    [ "$R" = "GPU: el modo $OTRO: no hay ningún driver de gráficos del fabricante con la pantalla" ] && ok "a quien pidió el cambio se le dice que ya no hay driver con la pantalla" || ko "la respuesta a GPU: «$R»"
    sleep 2; teclas 'GPU{intro}'; sleep 2; foto cuatro
    [ -n "$G" ] && [ "$(mide cuatro)" = "$G" ] && [ "$(puntos cuatro)" -gt 300 ] && espera '^GPU: no hay ningún driver de gráficos' 10 \
        && ok "y se ve: la captura de QEMU mide $G (la del firmware, no $M0), con la consola, que sigue atendiendo órdenes" \
        || ko "la pantalla tras rendirse: la captura mide $(mide cuatro) (se esperaba «$G»), $(puntos cuatro) puntos"
    fin
fi
echo "RESULTADO: $BIEN bien, $MAL mal (lo dicho y las capturas, en $T)"
[ "$MAL" = 0 ]
