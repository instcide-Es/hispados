#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_bt64.sh [CARPETA] - el Bluetooth de Hispa-64
# (docs/64/HISPA-64.md, sección 38): usbbt64.cas (el HCI por USB y las
# llamadas 620 a 629), BTD (el servicio, con la pila de Hispa-Pentium), la
# orden BT y la ventana BLUETOOTH.
#   1. en Linux, build/bt_prueba: la pila contra el modelo de adaptador y
#      aparatos (tests/bt/modelo.c), como en Hispa-Pentium;
#   2. en QEMU (por multiboot, con la casa en NVMe para BT.INI), un adaptador
#      USB de mentira por usb-redir (build/usbredir_bt, con el mismo modelo
#      detrás; QEMU ya no tiene «-device usb-bt-dongle»): el núcleo lo ve
#      (E0/01/01) y lanza BTD, que lo pone en marcha; BT buscar; BT emparejar
#      el teclado (el código, tecleado por «la persona» del modelo), el ratón
#      (Just Works, con su descriptor) y el ratón BLE (SMP, Just Works); lo
#      que teclea el teclado llega a la consola con el mapa español (ñ, @ y
#      \); el ratón se mueve (los informes, en el núcleo); BT.LOG sin el
#      código; BT.INI con las claves cifradas;
#   3. al arrancar otra vez: los emparejados se reconectan solos y el
#      teclado teclea;
#   4. el Intel 8087:0A2A (la 7265 del ASUS GL553VD), sin su parche: con lo
#      de su ROM, y se dice; y el BTD que se acaba: el núcleo lo vuelve a lanzar.
# Lo llama pruebas.sh al final (con su $T, $T/HISPA64.BIN y $T/prog); solo,
# hace lo que le falta. QEMU y usbredir_bt, cada uno en su grupo (setsid) y
# parados con «kill -- -GRUPO» (nunca por su nombre). Unos 6 minutos.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
R=$(dirname "$C")
T=${1:-/tmp/hispa64-bt}
X=$T/bt
mkdir -p "$X"
BIEN=${BIEN:-0}; MAL=${MAL:-0}
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hay() { serie "$1" | grep -q -- "$2"; }
mira() {   # QUÉ SALIDA PATRÓN...: ¿están todos?
  local q=$1 s=$2 p f=""; shift 2
  for p in "$@"; do serie "$s" | grep -q -- "$p" || f="$f «$p»"; done
  if [ -z "$f" ]; then ok "$q"; else ko "$q: falta$f"; fi
}
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
echo "== Hispa-64: el Bluetooth (usbbt64.cas, BTD, BT, BLUETOOTH; sección 38) =="

# ---- lo que hace falta ----
if ! gcc -std=gnu11 -O2 -Wall -Wno-unused -I"$R/tests/bt" -o "$X/usbredir_bt" "$R/tests/bt/usbredir_bt.c" "$R/tests/bt/modelo.c" "$R/castel/nucleo32/bt/aes.c" > "$X/cc.txt" 2>&1 \
   || ! gcc -std=gnu11 -O2 -Wall -Wno-unused -I"$R/castel/nucleo32/bt" -I"$R/tests/bt" -I"$R/terceros/monocypher" -o "$X/bt_prueba" "$R/tests/bt/prueba.c" \
          "$R/tests/bt/modelo.c" "$R/tests/bt/h5_sim.c" "$R"/castel/nucleo32/bt/{hci,l2cap,le,intel,claves,aes,h5,rtl}.c "$R/terceros/monocypher/monocypher.c" >> "$X/cc.txt" 2>&1; then
  ko "no se hacen bt_prueba y usbredir_bt: $(tail -2 "$X/cc.txt" | paste -sd ' ')"; return 1 2> /dev/null || exit 1
fi
# ---- 1. la pila en el anfitrión ----
mkdir -p "$X/fw"
if "$X/bt_prueba" "$X/fw" > "$X/anf.txt" 2>&1 && grep -q ", 0 fallos" "$X/anf.txt"; then ok "en el anfitrión, la pila contra el modelo: $(tail -1 "$X/anf.txt")"
else ko "bt_prueba falla: $(grep 'MAL\|FALLO' "$X/anf.txt" | head -4 | paste -sd '|') $(tail -1 "$X/anf.txt")"; fi

# ---- el núcleo y los programas (los de pruebas.sh, si están) ----
K=$T/HISPA64.BIN
if [ ! -f "$K" ] || [ -n "${BT_NUCLEO_NUEVO:-}" ]; then
  K=$X/HISPA64.BIN
  if ! { nice python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$X/h.asm" -I "$C/nucleo32" > "$X/comp.txt" 2>&1 && nice nasm -f bin "$X/h.asm" -o "$K" 2>> "$X/comp.txt"; }; then
    ko "el núcleo no se compila: $(head -3 "$X/comp.txt" | paste -sd ' ')"; return 1 2> /dev/null || exit 1
  fi
  rm -f "$X/h.asm"
fi
P=$X/prog
rm -rf "$P"; mkdir -p "$P"
gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none -fno-asynchronous-unwind-tables \
    -o "$P/ORDENES" "$AQUI/programas/ordenes.c"
if ! "$AQUI/programas/bt/hazbt.sh" "$P" > "$X/hazbt.txt" 2>&1; then ko "no se hacen BTD y BT: $(tail -3 "$X/hazbt.txt" | paste -sd ' ')"; return 1 2> /dev/null || exit 1; fi
ok "BTD, BT y la ventana con musl: $(tail -1 "$X/hazbt.txt" | cut -d: -f2) ($(du -cb "$P"/BT* | tail -1 | cut -f1) octetos)"
MODS=""
for f in "$P"/*; do MODS="$MODS${MODS:+,}$f"; done

# la casa (FAT32 con el diario de Casa64), en NVMe: BT.INI y BT.LOG se guardan ahí
haz_casa() {
  local i f
  rm -f "$1" "$X/casa.part"; truncate -s 128M "$1"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$1" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$1" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$X/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$AQUI/programas/hazcasa.py" "$X/casa.part" > /dev/null \
    && dd if="$X/casa.part" of="$1" bs=512 seek="$i" conv=notrunc,sparse status=none
  rm -f "$X/casa.part"
}
de_casa() { MTOOLS_SKIP_CHECK=1 mtype -i "$X/casa.img@@1M" "::$1" 2> /dev/null | tr -d '\r'; }

# arranca Hispa-64 con el adaptador de mentira; las teclas, al ver el indicador.
#   bt_qemu SALIDA REDIR TECLAS [opciones de usbredir_bt]
bt_qemu() {
  local s=$1 rd=$2 x=$3 pu gr gq i; shift 3
  rm -f "$s" "$X/mon.sock"
  # (un puerto libre: si el elegido está en uso, usbredir_bt se acaba; otro)
  for i in 1 2 3 4 5 6; do
    pu=$((47000 + RANDOM % 2000))
    setsid "$X/usbredir_bt" "$pu" --estado "$X/estado" "$@" 2> "$rd" &
    gr=$!
    sleep 0.5
    kill -0 "$gr" 2> /dev/null && break
  done
  # shellcheck disable=SC2086
  setsid timeout 300 qemu-system-x86_64 $KV -smp 2 -m 1024 -machine q35 -kernel "$K" -initrd "$MODS" \
    -append "casa=nvme0p1 sinred sinpruebas sins3 escribir ordenes apagar" -display none -serial file:"$s" \
    -monitor unix:"$X/mon.sock",server,nowait $DBG -no-reboot -nic none \
    -drive file="$X/casa.img",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -device qemu-xhci,id=x -chardev socket,id=bt,host=127.0.0.1,port=$pu -device usb-redir,chardev=bt,bus=x.0 > /dev/null 2>&1 &
  gq=$!
  for i in $(seq 1 600); do grep -q "^/.*> " "$s" 2> /dev/null && break; sleep 0.2; done
  python3 -I "$AQUI/programas/teclas.py" --serie "$s" "$X/mon.sock" "$x" 2> /dev/null
  for i in $(seq 1 300); do kill -0 $gq 2> /dev/null || break; sleep 0.2; done
  [ "$gq" -gt 1 ] && kill -- -"$gq" 2> /dev/null
  sleep 0.3
  [ "$gr" -gt 1 ] && kill -- -"$gr" 2> /dev/null
  wait 2> /dev/null
}

haz_casa "$X/casa.img"
rm -f "$X/estado"
# ---- 2. emparejar, teclear, mover ----
TECLAS='BT{intro}{indicador}BT buscar{intro}{indicador}BT emparejar DE:AD:BA:BE:10:01{intro}{indicador}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{indicador}'
TECLAS+='BT emparejar DE:AD:BA:BE:11:02{intro}{indicador}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{indicador}BT emparejar DE:AD:BA:BE:14:05{intro}{indicador}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{indicador}'
TECLAS+='BT{intro}{indicador}mostrar /casa/.hispa/bt/BT.LOG{intro}{indicador}mostrar /casa/.hispa/bt/BT.INI{intro}{indicador}salir{intro}'
bt_qemu "$X/q1.txt" "$X/redir1.txt" "$TECLAS" --teclea 'eco año@x\y\n'
S=$X/q1.txt
mira "QEMU, usb-redir: el núcleo ve el adaptador Bluetooth (E0/01/01), lanza BTD y BTD lo pone en marcha (reset, versión, dirección)" "$S" \
  "^Bluetooth: USB .* 0A12:0001 .*es un adaptador Bluetooth (E0/01/01" "^Bluetooth: el servicio («BTD --serie») en marcha" \
  "bt: Adaptador: CSR 0A12:0001" "bt: Versión: Bluetooth 4.2" "bt: Dirección: xx:xx:xx:xx:3F:21$" "bt: Encendido: los emparejados se pueden conectar"
mira "BT buscar: el teclado (con su nombre por EIR), el ratón (su nombre, preguntado) y el ratón BLE" "$S" \
  "Teclado de prueba (teclado), DE:AD:BA:BE:10:01" "Ratón de prueba (ratón), DE:AD:BA:BE:11:02" "Ratón BLE (ratón), DE:AD:BA:BE:14:05: BLE (HID), sin emparejar"
mira "emparejar el teclado: el código, a teclear en él (sin escribirlo en BT.LOG), SDP y HID con el de arranque; al núcleo" "$S" \
  "^Escriba [0-9]\{6\} en el teclado «Teclado de prueba» y pulse Intro" "^Emparejado con Teclado de prueba" \
  "bt: HID listo: xx:xx:xx:xx:10:01 (Teclado de prueba), con el protocolo de arranque" "^Bluetooth: un teclado (ranura 0), con el protocolo de arranque"
mira "lo que teclea el teclado Bluetooth llega a la consola con el mapa español: «eco año@x\\y» (ñ, AltGr+2, AltGr+º)" "$S" '^año@x\\y$'
mira "el ratón: Just Works, su descriptor por SDP y el protocolo de informes (Hidesc64, como los USB)" "$S" \
  "^Emparejado con Ratón de prueba" "^Bluetooth: un ratón (ranura 1), con el protocolo de informes (su descriptor, "
mira "el ratón BLE: SMP (Just Works), el GATT de HID (HOGP) y al núcleo" "$S" "^Emparejado con Ratón BLE" "^Bluetooth: un ratón (ranura 2)"
mira "BT: los tres, emparejados y conectados; en el núcleo, 1 teclado y 2 ratones, y sus informes" "$S" \
  "Teclado de prueba (teclado), DE:AD:BA:BE:10:01: emparejado, conectado" "Ratón de prueba (ratón), DE:AD:BA:BE:11:02: emparejado, conectado" \
  "Ratón BLE (ratón), DE:AD:BA:BE:14:05: BLE (HID), emparejado, conectado" "^Núcleo: 1 teclados, 2 ratones y 0 mandos Bluetooth; [1-9][0-9]* informes"
COD=$(serie "$S" | grep -o 'Escriba [0-9]\{6\}' | head -1 | cut -c9-)
LOG=$(de_casa .hispa/bt/BT.LOG)
if [ -n "$COD" ] && [ -n "$LOG" ] && ! grep -q "$COD" <<< "$LOG" && ! grep -q "DE:AD:BA:BE" <<< "$LOG" && grep -q "Clave de enlace nueva para xx:xx:xx:xx:10:01" <<< "$LOG"; then
  ok "BT.LOG (en /casa/.hispa/bt): ni el código de emparejar ($COD) ni las direcciones enteras ($(wc -l <<< "$LOG") líneas)"
else ko "BT.LOG lleva el código o direcciones enteras, o no está ($(wc -l <<< "$LOG") líneas)"; fi
INI=$(de_casa .hispa/bt/BT.INI)
if grep -q "^Aparato=0110BEBAADDE," <<< "$INI" && grep -q "^Aparato=0211BEBAADDE," <<< "$INI" && grep -q "^AparatoLE=0514BEBAADDE" <<< "$INI" \
   && grep -q "^; Teclado de prueba (teclado)" <<< "$INI" && grep -q "^Encendido=SI" <<< "$INI"; then
  ok "BT.INI: el teclado, el ratón y el BLE, con su nombre a la vista y la clave cifrada"
else ko "BT.INI no tiene los emparejados: $(head -c 300 <<< "$INI" | tr '\n' '|')"; fi
if grep -q "modelo: FALLO" "$X/redir1.txt"; then ko "el modelo ha visto cosas mal hechas: $(grep -m3 'modelo: FALLO' "$X/redir1.txt" | paste -sd ' ')"
else ok "el adaptador de mentira no ha visto nada mal hecho ($(tail -1 "$X/redir1.txt" | sed 's/^usbredir_bt: //'))"; fi

# ---- 3. otra vez: se reconectan solos y el teclado teclea ----
bt_qemu "$X/q2.txt" "$X/redir2.txt" '{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{pausa}{indicador}BT{intro}{indicador}salir{intro}' --teclea 'eco otra vez\n'
S=$X/q2.txt
# (BT.INI leído: en BT.LOG, que por la consola se puede mezclar con lo que escribe el núcleo a la vez)
if de_casa .hispa/bt/BT.LOG | grep -q "  BT.INI: 3 emparejados; encendido$"; then ok "al arrancar otra vez, BT.INI: 3 emparejados (el teclado, el ratón y el BLE), encendido"
else ko "al arrancar otra vez, BT.LOG no dice que ha leído BT.INI: $(de_casa .hispa/bt/BT.LOG | grep BT.INI | head -2 | paste -sd '|')"; fi
mira "al arrancar otra vez: los emparejados se reconectan solos (con la clave guardada) y el teclado teclea" "$S" \
  "bt: Reconectando con xx:xx:xx:xx:10:01" "bt: Cifrado con xx:xx:xx:xx:10:01" \
  "bt: HID listo: xx:xx:xx:xx:10:01 (Teclado de prueba), con el protocolo de arranque" "^otra vez$" \
  "Ratón de prueba (ratón), DE:AD:BA:BE:11:02: emparejado, conectado"
if grep -q "modelo: FALLO" "$X/redir2.txt"; then ko "al reconectar, el modelo ha visto cosas mal hechas: $(grep -m3 'modelo: FALLO' "$X/redir2.txt" | paste -sd ' ')"
else ok "al reconectar, el modelo no ha visto nada mal hecho"; fi

# ---- 4. el Intel 8087:0A2A (sin su parche, como en el ASUS si no se pone) ----
haz_casa "$X/casa.img"; rm -f "$X/estado"
bt_qemu "$X/q3.txt" "$X/redir3.txt" 'BT{intro}{indicador}salir{intro}' --clase intel-rom
S=$X/q3.txt
mira "el Intel 8087:0A2A (Wireless 7265, el del ASUS GL553VD): su versión (familia 08), sin el parche ibt-hw-37.8 (no libre: no va con el sistema) funciona con el de su ROM" "$S" \
  "^Bluetooth: USB .* 8087:0A2A .*es un adaptador Bluetooth" "bt: Adaptador: Intel 8087:0A2A (Wireless 7265/3165)" \
  "bt: Intel 0A2A: plataforma 37, familia 08" "bt: Firmware ibt-hw-37.8.bseq: no está (mirado en /casa/firmware/, /sistema/firmware/" "bt: Intel: sin parche: funciona con el de su ROM" \
  "^Bluetooth: Encendido (Intel 8087:0A2A (Wireless 7265/3165)"
# ---- 5. el USB de siempre, con lo del Bluetooth en el vigía: un teclado y
# una tableta USB (sin adaptador Bluetooth), el teclado español por el USB ----
rm -f "$X/q5.txt" "$X/mon5.sock"
# shellcheck disable=SC2086
setsid timeout 200 qemu-system-x86_64 $KV -smp 2 -m 1024 -machine q35 -kernel "$K" -initrd "$MODS" \
  -append "sinred sinpruebas sins3 escribir ordenes apagar" -display none -serial file:"$X/q5.txt" \
  -monitor unix:"$X/mon5.sock",server,nowait $DBG -no-reboot -nic none \
  -device qemu-xhci,id=x -device usb-kbd,bus=x.0 -device usb-tablet,bus=x.0 > /dev/null 2>&1 &
G5=$!
for _ in $(seq 1 600); do grep -q "^/.*> " "$X/q5.txt" 2> /dev/null && break; sleep 0.2; done
python3 -I "$AQUI/programas/teclas.py" --serie "$X/q5.txt" "$X/mon5.sock" 'eco ñu \ @{intro}{indicador}BT{intro}{indicador}salir{intro}' 2> /dev/null
for _ in $(seq 1 300); do kill -0 $G5 2> /dev/null || break; sleep 0.2; done
[ "$G5" -gt 1 ] && kill -- -"$G5" 2> /dev/null
wait 2> /dev/null
mira "el USB de siempre: el teclado y la tableta USB (HID), el teclado español por el USB (ñ, \\ y @), sin adaptador: ni BTD ni Bluetooth" "$X/q5.txt" \
  "HID: teclado" "HID: tableta" '^ñu \\ @$' "^Bluetooth: no hay ningún adaptador Bluetooth (ni el servicio en marcha).$"
if hay "$X/q5.txt" "el servicio («BTD"; then ko "sin adaptador, el núcleo ha lanzado BTD"; fi
rm -f "$X/casa.img"
echo "== el Bluetooth de Hispa-64: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
