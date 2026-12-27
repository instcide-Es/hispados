#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/probar.sh [NUCLEO.BIN] [ORDEN...]
# Arranca la semilla de Hispa-Pentium (un núcleo multiboot) en QEMU, le
# teclea las órdenes que se digan (por el monitor de QEMU: «sendkey», como un
# teclado de verdad) y enseña lo que escribe por el puerto serie y su código
# de salida. Sin órdenes: «ayuda» y «apagar». Una orden «:espera» se queda
# un segundo y medio sin teclear (para que corra el reloj); «:tecla up ret» o
# «:tecla ctrl-c» pulsa esas teclas tal cual (con los nombres de «sendkey»),
# sin el Intro del final. El teclado es el español: cada letra de una orden se
# teclea con la tecla (o las teclas: á es el acento y la a) que la da en él.
# Sin NUCLEO.BIN (o si no existe), compila antes semilla.cas y los programas
# de usuario (uhola.cas, umalo.cas y ucli.cas), que se le dan como módulos de multiboot
# (-initrd). Con MODULOS="a.bin,b.bin", esos módulos (MODULOS= para ninguno).
# Con MEMORIA=n, n MB (32 si no se dice). Con RELOJ=2001-01-01 (TLS), el reloj del PC
# empieza en esa fecha (si no, en la de aquí: «-rtc base=localtime»).
# Para el escritorio (ARRANQUE=escritorio, o la orden «escritorio»), el ratón y
# las capturas: «:raton X Y» lleva la flecha a ese punto de la pantalla;
# «:clic X Y» pulsa allí el botón izquierdo; «:doble X Y», dos veces;
# «:triple X Y», tres; «:clicd X Y», el botón derecho (el secundario);
# «:mayusclic X Y», el izquierdo con Mayús pulsada; «:ctrlclic X Y», con Control;
# «:arrastra X1 Y1 X2 Y2» lo lleva pulsado de un sitio a otro; «:escribe
# texto» lo teclea sin Intro; «:pausa S» espera S segundos; «:monitor ORDEN»
# le da esa orden al monitor de QEMU (device_add, device_del...: enchufar y
# desenchufar en marcha); «:captura NOMBRE»
# deja la pantalla en $CAPTURAS/NOMBRE.ppm (CAPTURAS: una carpeta; /tmp si no
# se dice). La flecha empieza en el centro (PANTALLA=800x600 si no se dice).
# (0.8.18) Los iconos, donde estén: «:busca NOMBRE X0 Y0 X1 Y1 [negrita] TEXTO»
# (con «texto15» o «negrita15» en vez de «negrita», la letra grande del Panel)
# saca una captura y busca en ella ese texto (con la letra del sistema, como
# mira_captura.py: su esquina, dentro de ese rectángulo); donde lo encuentra
# (el centro del rótulo) se queda con ese NOMBRE, y las órdenes del ratón lo
# toman con «@NOMBRE» en vez de «X Y» (o «@NOMBRE+DX+DY», «@NOMBRE-DX-DY»,
# desplazado): «:busca L 210 120 790 470 LEEME.TXT» «:doble @L» «:arrastra @L
# 120 540». Así un archivo más en la carpeta no cambia la prueba. Si no lo
# encuentra (lo intenta tres veces), lo dice al final («probar.sh: :busca
# ...») y las órdenes que lo usan no se hacen: la prueba lo da por fallo. Con «:tocaen PREFIJO», en cambio, se pregunta al sistema.
# «:hasta S N texto» espera a que el puerto serie diga N veces «texto» (con
# RELOJ_A=archivo, apunta la hora: para medir); «:reloj NOMBRE», la hora ya.
# «:monitor ORDEN» le da esa orden al monitor de QEMU (como «o /b 0x70 0x60»:
# escribir en un puerto; con QEMU_MAS="-S", antes de arrancar, y «cont»).
# (PANEL) «:esquina» lleva la flecha arriba a la izquierda y cuenta desde ahí.
# «:texto NOMBRE» deja la pantalla de texto (sus 25 líneas) en
# $CAPTURAS/NOMBRE.txt (para el programa que instala, que la pinta entera).
# Con DISCO=imagen, esa imagen como disco duro IDE (el maestro del canal
# primario): la hace nucleo32/disco.sh, con el intérprete de órdenes y los
# programas. Lo que se escriba en el disco no llega a la imagen (se queda en
# una copia de QEMU), salvo con ESCRIBE=1. Con ARRANQUE="texto", lo que se le
# dice al núcleo al arrancar (ARRANQUE=ordenes: lanza el intérprete de órdenes).
# (TABLETA) La pantalla táctil de mentira (la tableta de QEMU, usb-tablet, con
# «tabletausb» en ARRANQUE; por QMP, puntos de la pantalla de verdad, sin girar):
# «:toca X Y» toca y suelta; «:mantiene X Y S», el dedo S segundos; «:desliza
# X1 Y1 X2 Y2», de un sitio a otro con el dedo; «:tocatecla NOMBRE» y
# «:mantienetecla NOMBRE», la tecla del teclado en pantalla (donde dice el
# puerto serie: «teclado: tecla NOMBRE X Y»); «:tocaprop K», la propuesta K;
# «:tocavar K», la variante K (de las de mantener una tecla); «:escribetec
# texto», cada letra con su tecla; «:giro G», lo que se da es de la pantalla
# girada G grados; «:dobletab X Y», (TABLETA-USB) un doble clic solo por la
# tableta, sin el ratón PS/2 (como VirtualBox); «:clicdtab X Y», el botón
# secundario, igual; «:tocaicono NOMBRE», el icono de la pantalla
# de inicio del modo tableta («tableta: icono NOMBRE en (X, Y)»); «:tocaen
# PREFIJO», donde dice la última línea «PREFIJO en (X, Y)» (los botones del
# modo tableta: «tableta: ajuste Girar ya», «tableta: pregunta 0»...).
# (TOUCHPAD-TÁCTIL) «:dedo mueve DX DY | toque | doble | medio DX DY» (la pantalla
# táctil como touchpad: dedo_qmp.py) y «:tocaclave TEXTO» (el teclado del núcleo
# de la pantalla de entrada).
# (TABLETA-USB, 0.8.24) Con una usb-tablet en QEMU_MAS y sin «tabletausb» ni
# «sintableta» en ARRANQUE, el núcleo la lleva como ratón (absoluto): cada
# orden del ratón la lleva también al punto (QEMU le da a ella los botones).
# Necesita python3, nasm, qemu-system-i386 y socat.
set -u
export LC_ALL=C.UTF-8
AQUI=$(dirname "$(readlink -f "$0")")
T=$(mktemp -d)
QPID=
trap '[ -n "$QPID" ] && kill $QPID 2>/dev/null; rm -rf $T' EXIT
BIN=${1:-}
[ $# -gt 0 ] && shift
# (0.8.18) Con CACHE_NUCLEO=carpeta, el núcleo y esos tres programas se
# compilan una vez y se guardan ahí: las veces siguientes se cogen hechos
# (los fuentes no cambian a medias de una batería). Sin esto, cada sesión de
# pruebas.sh sin núcleo (87 en pruebas.sh; unas 60 en la parte 8) lo compilaba
# otra vez: uno o dos minutos cada una con el equipo cargado, y la parte 8 no
# cabía en su tope de tiempo.
compila_a() {    # fuente.cas salida: compilado (o cogido de CACHE_NUCLEO)
  local f=$1 o=$2 c=${CACHE_NUCLEO:-}
  if [ -n "$c" ] && [ -f "$c/$(basename $o)" ]; then cp "$c/$(basename $o)" $o; return 0; fi
  python3 -I $AQUI/../ccastel.py $AQUI/$f -o $o.asm > /dev/null || return 1
  nasm -f bin $o.asm -o $o || return 1
  if [ -n "$c" ]; then mkdir -p "$c" && cp $o "$c/$(basename $o).$$" && mv "$c/$(basename $o).$$" "$c/$(basename $o)"; fi
  return 0
}
if [ -z "$BIN" ] || [ ! -f "$BIN" ]; then
  compila_a semilla.cas $T/SEMILLA.BIN || exit 1
  BIN=$T/SEMILLA.BIN
  if [ -z "${MODULOS+x}" ]; then
    MODULOS=
    for u in uhola umalo ucli; do
      compila_a $u.cas $T/$u.bin || exit 1
      MODULOS=$MODULOS${MODULOS:+,}$T/$u.bin
    done
  fi
fi
INITRD=()
[ -n "${MODULOS:-}" ] && INITRD=(-initrd "$MODULOS")
[ $# -gt 0 ] || set -- ayuda apagar
INSTANTANEA=on; [ -n "${ESCRIBE:-}" ] && INSTANTANEA=off
[ -n "${DISCO:-}" ] && INITRD+=(-drive "file=$DISCO,format=raw,if=ide,index=0,snapshot=$INSTANTANEA")
# con un disco (una imagen), se deja escribir en él; con SOLO_LECTURA=1, no
# (como en un PC de verdad, donde hay que pedirlo: «escritura»)
[ -n "${DISCO:-}${SATA:-}${SD:-}" ] && [ -z "${SOLO_LECTURA:-}" ] && ARRANQUE="${ARRANQUE:+$ARRANQUE }escritura"
# (COMPONER-FIRMA) con COMPRUEBA=archivo, el núcleo arranca con «comprueba»
# (el escritorio compara la pantalla con todo compuesto otra vez cada vez que
# compone) y lo que dice de eso se añade a ese archivo, con el núcleo y la línea
# OJO: con COMPRUEBA todo va mucho más lento (sobre todo en QEMU sin KVM), así
# que las pruebas de tiempos pueden fallar sin culpa del cambio: una pulsación
# corta de Control («:tecla ctrl» de punteros, sesión s6) o el refresco de
# multimedia. Para eso valen las corridas SIN COMPRUEBA; con él solo cuenta que
# no salga ningún «MAL» en el archivo.
[ -n "${COMPRUEBA:-}" ] && ARRANQUE="${ARRANQUE:+$ARRANQUE }comprueba"
[ -n "${ARRANQUE:-}" ] && INITRD+=(-append "$ARRANQUE")
[ -n "${VGA:-}" ] && INITRD+=(-vga "$VGA")        # (VGA=none: un PC sin tarjeta gráfica que valga)
# con SATA=imagen, esa imagen como disco SATA de una controladora AHCI (con
# ESCRIBE=1, lo que se escriba llega a ella); con MAQUINA=..., esa máquina de
# QEMU (MAQUINA=pc,i8042=off: un PC sin teclado ni ratón PS/2, como un Mac);
# con QEMU_MAS="...", lo que se quiera añadir (controladoras y aparatos USB, la
# tarjeta de red)
[ -n "${SATA:-}" ] && INITRD+=(-device ahci,id=sata -drive "id=dsata,file=$SATA,format=raw,if=none,snapshot=$INSTANTANEA" -device ide-hd,drive=dsata,bus=sata.0)
# (SDHCI) con SD=imagen, esa imagen como tarjeta SD de una controladora
# SDHCI del PCI (sdhci-pci; con SD_NORMA=3, la de la norma 3.00; la imagen ha
# de medir una potencia de 2); como SATA, ESCRIBE=1 deja que llegue lo escrito
[ -n "${SD:-}" ] && INITRD+=(-device "sdhci-pci${SD_NORMA:+,sd-spec-version=$SD_NORMA}" -drive "id=dsd,file=$SD,format=raw,if=none,snapshot=$INSTANTANEA" -device sd-card,drive=dsd)
[ -n "${MAQUINA:-}" ] && INITRD+=(-machine "$MAQUINA")
# shellcheck disable=SC2206
[ -n "${QEMU_MAS:-}" ] && INITRD+=($QEMU_MAS)
# sin tarjeta de red, salvo que se dé una en QEMU_MAS («-nic user,model=e1000»,
# «-netdev user,id=n0 -device rtl8139,netdev=n0»): QEMU pone una e1000 si no
# se dice nada, y con ella el escritorio pondría en marcha el servicio de red
case " ${QEMU_MAS:-} " in *" -nic "*|*" -netdev "*) ;; *) INITRD+=(-nic none) ;; esac
# (REINICIO-SUAVE) con REARRANCA=1, sin -no-reboot: si el sistema reinicia el
# equipo, QEMU vuelve a arrancar (y se ve en el puerto serie); si lo apaga, acaba
NOREBOOT=-no-reboot
[ -n "${REARRANCA:-}" ] && NOREBOOT=
qemu-system-i386 -kernel "$BIN" "${INITRD[@]}" -display none -monitor unix:$T/mon,server,nowait -qmp unix:$T/qmp,server,nowait \
  -serial file:$T/sal -device isa-debug-exit,iobase=0xf4,iosize=0x04 $NOREBOOT -rtc base=${RELOJ:-localtime} -m ${MEMORIA:-32} > /dev/null 2>&1 &
QPID=$!
# (REMOTA) con SERIE_VIVA=archivo, lo que va diciendo el puerto serie, ya
# (un enlace: para un cliente de la prueba que lo lee mientras corre)
[ -n "${SERIE_VIVA:-}" ] && ln -sf $T/sal "$SERIE_VIVA"
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.08}"; }
# las teclas de cada letra en el teclado español, como las llama «sendkey»
# (alt_r es Alt Gr; los acentos son teclas muertas: primero el acento)
tecla() {
  case "$1" in
    ' ') echo spc ;; '-') echo slash ;; '_') echo shift-slash ;; '.') echo dot ;; ':') echo shift-dot ;;
    ',') echo comma ;; ';') echo shift-comma ;; "\\") echo alt_r-grave_accent ;; '/') echo shift-7 ;;
    '?') echo shift-minus ;; "'") echo minus ;; '¡') echo equal ;; '¿') echo shift-equal ;;
    '<') echo less ;; '>') echo shift-less ;; '*') echo shift-bracket_right ;; '+') echo bracket_right ;;
    '!') echo shift-1 ;; '"') echo shift-2 ;; '$') echo shift-4 ;; '%') echo shift-5 ;; '&') echo shift-6 ;;
    '(') echo shift-8 ;; ')') echo shift-9 ;; '=') echo shift-0 ;;
    '|') echo alt_r-1 ;; '@') echo alt_r-2 ;; '#') echo alt_r-3 ;; '~') echo alt_r-4 ;;
    '[') echo alt_r-bracket_left ;; ']') echo alt_r-bracket_right ;; '{') echo alt_r-apostrophe ;; '}') echo alt_r-backslash ;;
    'ñ') echo semicolon ;; 'Ñ') echo shift-semicolon ;; 'ç') echo backslash ;; 'Ç') echo shift-backslash ;;
    'º') echo grave_accent ;; 'ª') echo shift-grave_accent ;;
    '€') echo alt_r-e ;;                           # (OFICINA2) Alt Gr+E
    'á') echo apostrophe a ;; 'é') echo apostrophe e ;; 'í') echo apostrophe i ;; 'ó') echo apostrophe o ;; 'ú') echo apostrophe u ;;
    'Á') echo apostrophe shift-a ;; 'É') echo apostrophe shift-e ;; 'Í') echo apostrophe shift-i ;; 'Ó') echo apostrophe shift-o ;; 'Ú') echo apostrophe shift-u ;;
    'à') echo bracket_left a ;; 'è') echo bracket_left e ;; 'ò') echo bracket_left o ;;
    'â') echo shift-bracket_left a ;; 'ê') echo shift-bracket_left e ;; 'ô') echo shift-bracket_left o ;;
    'ü') echo shift-apostrophe u ;; 'Ü') echo shift-apostrophe shift-u ;; 'ï') echo shift-apostrophe i ;;
    '^') echo shift-bracket_left spc ;; '`') echo bracket_left spc ;;
    [A-Z]) echo "shift-$(echo $1 | tr A-Z a-z)" ;;
    *) echo "$1" ;;
  esac
}
for ((i = 0; i < 40; i++)); do [ -S $T/mon ] && break; sleep 0.1; done
sleep 1.5
pantalla() {
  mon "pmemsave 0xb8000 4000 \"$T/pantalla.bin\"" 0.3
  python3 - $T/pantalla.bin <<'PY' > $T/pantalla.txt
import sys
d = open(sys.argv[1], 'rb').read()
for f in range(25):
    print('|' + bytes(d[f * 160:(f + 1) * 160:2]).decode('cp437').rstrip())
PY
}
# el ratón: la flecha, de donde está (RX, RY) a un punto, a pasos cortos
PANTALLA=${PANTALLA:-800x600}
RX=$((${PANTALLA%x*} / 2)); RY=$((${PANTALLA#*x} / 2))
ir() {
  local dx=$(($1 - RX)) dy=$(($2 - RY)) sx sy
  while [ $dx -ne 0 ] || [ $dy -ne 0 ]; do
    sx=$dx; [ $sx -gt 50 ] && sx=50; [ $sx -lt -50 ] && sx=-50
    sy=$dy; [ $sy -gt 50 ] && sy=50; [ $sy -lt -50 ] && sy=-50
    mon "mouse_move $sx $sy" 0.05
    dx=$((dx - sx)); dy=$((dy - sy))
  done
  # (TABLETA-USB, 0.8.24) con una usb-tablet que el núcleo lleva como ratón
  # (sin «tabletausb» ni «sintableta»), QEMU le manda a ella los botones, con
  # su punto: la tableta también va ahí (por QMP)
  [ -n "$TAB_RATON" ] && dedo_l $1 $2
  RX=$1; RY=$2; sleep 0.25
}
TAB_RATON=
case " ${QEMU_MAS:-} " in *usb-tablet*) case " ${ARRANQUE:-} " in *" tabletausb "*|*" sintableta "*) ;; *) TAB_RATON=1 ;; esac ;; esac
# (TABLETA) el dedo, por QMP (input-send-event: abs de 0 a 32767 en lo ancho y lo alto de la pantalla)
qmp() { printf '{"execute":"qmp_capabilities"}\n%s\n' "$1" | socat -t 1 - UNIX-CONNECT:$T/qmp > /dev/null 2>&1; sleep "${2:-0.05}"; }
PAN_AN=${PANTALLA%x*}; PAN_AL=${PANTALLA#*x}
# (los puntos que se dan son los de lo que se ve; con «:giro G», la pantalla
# girada G grados: se pasan a los de la pantalla de verdad, como hace el núcleo)
GIRO=0
fis() {
  case $GIRO in
    90) echo $((PAN_AN - 1 - $2)) $1 ;;
    180) echo $((PAN_AN - 1 - $1)) $((PAN_AL - 1 - $2)) ;;
    270) echo $2 $((PAN_AL - 1 - $1)) ;;
    *) echo $1 $2 ;;
  esac
}
dedo_l() { dedo_a $(fis $1 $2) ${3:-}; }
dedo_a() { qmp "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":[{\"type\":\"abs\",\"data\":{\"axis\":\"x\",\"value\":$(($1 * 32768 / PAN_AN))}},{\"type\":\"abs\",\"data\":{\"axis\":\"y\",\"value\":$(($2 * 32768 / PAN_AL))}}]}}" "${3:-0.05}"; }
dedo_b() { qmp "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":[{\"type\":\"btn\",\"data\":{\"down\":$1,\"button\":\"${3:-left}\"}}]}}" "${2:-0.05}"; }
toca() { dedo_l $1 $2 0.1; dedo_b true 0.12; dedo_b false 0.35; }
mantiene() { dedo_l $1 $2 0.1; dedo_b true $3; dedo_b false 0.4; }
desliza() { local i; dedo_l $1 $2 0.1; dedo_b true 0.1; for i in 1 2 3 4 5 6 7 8; do dedo_l $(($1 + ($3 - $1) * i / 8)) $(($2 + ($4 - $2) * i / 8)) 0.06; done; dedo_b false 0.4; }
donde() { tr -d '\r' < $T/sal | grep -a "^teclado: $1 $2 " | tail -1 | awk '{print $4, $5}'; }
# el punto de la última línea del puerto serie «PREFIJO en (X, Y)»
en_donde() { tr -d '\r' < $T/sal | iconv -f CP437 -t UTF-8 | grep -a -F "$1 en (" | tail -1 | sed 's/.* en (\([0-9]*\), \([0-9]*\)).*/\1 \2/'; }
tecla_de() {
  case "$1" in ' ') echo esp ;; 'ñ') echo enye ;; '@') echo arroba ;; '\') echo barra ;; ',') echo coma ;; '.') echo punto ;; *) echo "$1" ;; esac
}
# (0.8.18) «:busca» y los «@NOMBRE» de las órdenes del ratón
declare -A SITIO
NOTAS=()
sitios() {
  local sal= p nb dx dy
  for p in $1; do
    case $p in
      @*) nb=${p#@}; dx=0; dy=0
        if [[ $nb =~ ^([A-Za-z0-9_]+)([+-][0-9]+)([+-][0-9]+)$ ]]; then nb=${BASH_REMATCH[1]}; dx=$((BASH_REMATCH[2])); dy=$((BASH_REMATCH[3])); fi
        [ -n "${SITIO[$nb]:-}" ] || return 1
        # shellcheck disable=SC2086
        set -- ${SITIO[$nb]}
        sal="$sal $(($1 + dx)) $(($2 + dy))" ;;
      *) sal="$sal $p" ;;
    esac
  done
  echo "${sal# }"
}
n=0
ORDENES=("$@")
for orden in "${ORDENES[@]}"; do
  n=$((n + 1))
  case "$orden" in
    ":raton "*@*|":clic "*@*|":doble "*@*|":triple "*@*|":clicd "*@*|":mayusclic "*@*|":ctrlclic "*@*|":arrastra "*@*)
      if o2=$(sitios "$orden"); then orden=$o2; else NOTAS+=("probar.sh: «$orden» no se hace: falta un sitio de «:busca»"); continue; fi ;;
  esac
  # la pantalla, por si se quiere mirar (VER=1): antes de la última orden
  [ -n "${VER:-}" ] && [ $n = ${#ORDENES[@]} ] && pantalla
  if [ "$orden" = ":espera" ]; then sleep 1.5; continue; fi
  if [ "${orden:0:7}" = ":tecla " ]; then
    for k in ${orden:7}; do mon "sendkey $k"; done
    sleep 0.3; continue
  fi
  case "$orden" in
    ":pausa "*) sleep ${orden:7}; continue ;;
    # (RÁPIDO) «:hasta S N texto»: espera (hasta S segundos) a que el puerto serie
    # haya dicho N veces «texto»; y con RELOJ_A=archivo, apunta allí la hora
    # (en segundos, con decimales) al acabar de esperar: lo que tarda algo
    ":hasta "*) set -- ${orden:7}; s=$1; c=$2; shift 2
      for ((i = 0; i < s * 4; i++)); do [ "$(tr -d '\r' < $T/sal | grep -a -c -- "$*")" -ge $c ] && break; sleep 0.25; done
      [ -n "${RELOJ_A:-}" ] && echo "$* $c $(date +%s.%N)" >> "$RELOJ_A"
      continue ;;
    ":reloj "*) [ -n "${RELOJ_A:-}" ] && echo "${orden:7} $(date +%s.%N)" >> "$RELOJ_A"; continue ;;
    ":monitor "*) mon "${orden:9}" 0.3; continue ;;
    ":raton "*) set -- ${orden:7}; ir $1 $2; continue ;;
    # (PANEL) «:esquina»: la flecha, arriba a la izquierda del todo (el núcleo
    # la para en el borde), y se cuenta desde ahí: tras cambiar la velocidad del
    # ratón en el Panel de control, lo que se mueve ya no es punto a punto
    ":esquina") for _ in $(seq 40); do mon "mouse_move -60 -60" 0.03; done; RX=0; RY=0; sleep 0.3; continue ;;
    ":clic "*) set -- ${orden:6}; ir $1 $2; mon "mouse_button 1" 0.2; mon "mouse_button 0" 0.4; continue ;;
    ":doble "*) set -- ${orden:7}; ir $1 $2; mon "mouse_button 1" 0.1; mon "mouse_button 0" 0.1; mon "mouse_button 1" 0.1; mon "mouse_button 0" 0.5; continue ;;
    ":triple "*) set -- ${orden:8}; ir $1 $2; for _ in 1 2; do mon "mouse_button 1" 0.1; mon "mouse_button 0" 0.1; done; mon "mouse_button 1" 0.1; mon "mouse_button 0" 0.5; continue ;;
    ":clicd "*) set -- ${orden:7}; ir $1 $2; mon "mouse_button 2" 0.2; mon "mouse_button 0" 0.4; continue ;;
    ":mayusclic "*) set -- ${orden:11}; ir $1 $2; mon "sendkey shift 900" 0.3; mon "mouse_button 1" 0.2; mon "mouse_button 0" 0.9; continue ;;
    ":ctrlclic "*) set -- ${orden:10}; ir $1 $2; mon "sendkey ctrl 900" 0.3; mon "mouse_button 1" 0.2; mon "mouse_button 0" 0.9; continue ;;
    ":arrastra "*) set -- ${orden:10}; ir $1 $2; mon "mouse_button 1" 0.25; ir $3 $4; mon "mouse_button 0" 0.4; continue ;;
    ":busca "*) set -- ${orden:7}; nb=$1; zona="$2 $3 $4 $5"; shift 5; como=texto; case "${1:-}" in negrita|texto15|negrita15) como=$1; shift ;; esac; t="$*"
      # (hasta tres veces: la pantalla puede estar aún pintándose)
      xy=
      for _ in 1 2 3; do
        sleep 0.4; mon "screendump $T/busca.ppm" 0.5
        # shellcheck disable=SC2086
        xy=$(python3 -I $AQUI/mira_captura.py -d $T/busca.ppm $como $zona "$t" 2> /dev/null | sed -n 's/.* en (\([0-9]*\),\([0-9]*\))$/\1 \2/p' | head -1)
        [ -n "$xy" ] && break
      done
      if [ -n "$xy" ]; then
        # shellcheck disable=SC2086
        if [ "${como%15}" != "$como" ]; then set -- $xy; SITIO[$nb]="$(($1 + ${#t} * 5)) $(($2 + 12))"     # (FONDOS) la letra grande del Panel (de 24)
        else set -- $xy; SITIO[$nb]="$(($1 + ${#t} * 4)) $(($2 + 8))"; fi
      else unset "SITIO[$nb]"; NOTAS+=("probar.sh: :busca $nb: no está «$t» en ($zona)"); fi
      continue ;;
    ":captura "*) sleep 0.4; mon "screendump ${CAPTURAS:-/tmp}/${orden:9}.ppm" 0.5; continue ;;
    ":texto "*) sleep 0.4; pantalla; cp $T/pantalla.txt "${CAPTURAS:-/tmp}/${orden:7}.txt"; continue ;;
    ":giro "*) GIRO=${orden:6}; continue ;;
    ":toca "*) set -- ${orden:6}; toca $1 $2; continue ;;
    ":clicdtab "*) set -- ${orden:10}; dedo_l $1 $2 0.1; dedo_b true 0.15 right; dedo_b false 0.5 right; continue ;;      # (TABLETA-USB) el botón secundario, SOLO por la tableta
    ":dobletab "*) set -- ${orden:10}; dedo_l $1 $2 0.1; dedo_b true 0.06; dedo_b false 0.06; dedo_b true 0.06; dedo_b false 0.5; continue ;;      # (TABLETA-USB) doble clic SOLO por la tableta (como VirtualBox)
    ":mantiene "*) set -- ${orden:10}; mantiene $1 $2 $3; continue ;;
    ":desliza "*) set -- ${orden:9}; desliza $1 $2 $3 $4; continue ;;
    ":tocatecla "*) xy=$(donde tecla "${orden:11}"); [ -n "$xy" ] && toca $xy; continue ;;
    ":mantienetecla "*) xy=$(donde tecla "${orden:15}"); [ -n "$xy" ] && mantiene $xy 1.3; continue ;;
    ":tocaicono "*) xy=$(en_donde "tableta: icono ${orden:11}"); [ -n "$xy" ] && toca $xy; continue ;;
    ":tocaen "*) xy=$(en_donde "${orden:8}"); [ -n "$xy" ] && toca $xy; continue ;;
    ":tocaprop "*) xy=$(donde propuesta "${orden:10}"); [ -n "$xy" ] && toca $xy; continue ;;
    # (TOUCHPAD-TÁCTIL) «:dedo ORDENES»: la pantalla táctil como touchpad (dedo_qmp.py:
    # mueve DX DY, toque, doble, medio DX DY); «:tocaclave TEXTO»: cada letra en el
    # teclado del núcleo de la pantalla de entrada («entrada: tecla C X Y»; «{esp}»,
    # «{borrar}», «{intro}», «{mayus}», «{123}», «{abc}», «{acentos}»)
    ":dedo "*) python3 -I $AQUI/dedo_qmp.py $T/qmp $PAN_AN $PAN_AL $GIRO ${orden:6}; continue ;;
    ":tocaclave "*)
      t=${orden:11}
      while [ -n "$t" ]; do
        if [[ $t =~ ^\{([a-z0-9]+)\}(.*)$ ]]; then c=${BASH_REMATCH[1]}; t=${BASH_REMATCH[2]}; else c=${t:0:1}; t=${t:1}; fi
        xy=$(tr -d '\r' < $T/sal | iconv -f CP437 -t UTF-8 | grep -a -F "entrada: tecla $c " | tail -1 | awk '{print $(NF-1), $NF}')
        [ -n "$xy" ] && toca $xy
        sleep 0.2
      done
      continue ;;
    ":tocavar "*) xy=$(donde variante "${orden:9}"); [ -n "$xy" ] && toca $xy; continue ;;
    ":escribetec "*)
      t=${orden:12}
      for ((j = 0; j < ${#t}; j++)); do xy=$(donde tecla "$(tecla_de "${t:$j:1}")"); [ -n "$xy" ] && toca $xy; done
      continue ;;
    ":escribe "*)
      t=${orden:9}
      for ((j = 0; j < ${#t}; j++)); do for k in $(tecla "${t:$j:1}"); do mon "sendkey $k"; done; done
      sleep 0.3; continue ;;
  esac
  for ((j = 0; j < ${#orden}; j++)); do for k in $(tecla "${orden:$j:1}"); do mon "sendkey $k"; done; done
  mon "sendkey ret" 0.4
done
for ((i = 0; i < 50; i++)); do kill -0 $QPID 2>/dev/null || break; sleep 0.1; done
if kill -0 $QPID 2>/dev/null; then
  mon quit
  wait $QPID 2>/dev/null
  r=no
else
  wait $QPID
  r=$?
fi
QPID=
tr -d '\r' < $T/sal | iconv -f CP437 -t UTF-8
[ -n "${COMPRUEBA:-}" ] && tr -d '\r' < $T/sal | grep -a "^componer: comprueba: " | sed "s|^|$BIN $ARRANQUE: |" >> "$COMPRUEBA"
for nota in "${NOTAS[@]}"; do echo "$nota"; done
if [ "$r" = no ]; then echo "[sigue encendido]"; else echo "[código $(((r - 1) / 2))]"; fi
[ -n "${VER:-}" ] && [ -f $T/pantalla.txt ] && { echo "[pantalla]"; cat $T/pantalla.txt; }
