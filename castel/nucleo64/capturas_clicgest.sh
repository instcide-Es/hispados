#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_clicgest.sh PROGRAMAS PROGWEB SALIDA - ClicGest como
# aplicación web en Hispa-64 (docs/64/HISPA-64.md, sección 54), de verdad:
# QEMU (q35, UEFI, KVM, 3 GB, 4 procesadores) con la red de usuario (la de
# Internet del anfitrión) y la imagen del navegador (WEB=1: NAVEGADOR y los
# servicios de Ladybird de PROGWEB; VENTANAS, ORDENES y TERMO de PROGRAMAS).
#   1. NAVEGADOR --app=https://clicgest.es/demo: la ventana «ClicGest», sin
#      barras; la demo (t_1) entra sola (la cookie de la sesión) y llega al
#      panel (/dashboard): la captura.
#   2. El menú Inicio con «ClicGest» y «Termómetro» y sus iconos.
#   3. El Navegador de siempre (desde el menú Inicio) con la demo, los
#      listados (/socios) y la tesorería (/tesoreria), escritos en la barra
#      (Ctrl+L, con el teclado español): una captura de cada uno.
# Hace falta que clicgest.es se resuelva a su IP pública (en el VPS de
# ClicGest, el DNS da 127.0.0.1: dentro de QEMU es el propio Hispa-64, «Sin
# conexión»: allí no vale; en el E14 o el PC, sí).
# ClicGest no se toca: si algo no se ve bien, es de Ladybird o de Hispa-64;
# lo que dice NAVEGADOR (las páginas cargadas, los títulos) queda en
# SALIDA/clicgest.serie.txt. Dice «clicgest: N bien, M mal». QEMU, con
# setsid; se para solo por su grupo (kill -- -PGID).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); PW=$(readlink -f "$2"); S=$(mkdir -p "$3" && readlink -f "$3")
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
nb=0; nm=0
ok() { echo "  bien: $*"; nb=$((nb + 1)); }
ko() { echo "  MAL:  $*"; nm=$((nm + 1)); }
mkdir -p "$W/p"
for f in VENTANAS ORDENES TERMO DEJAVU.TTF ld-musl-x86_64.so.1 libstdc++.so.6 libgcc_s.so.1; do [ -f "$P/$f" ] && ln -f "$P/$f" "$W/p/$f" 2> /dev/null || cp "$P/$f" "$W/p/$f" 2> /dev/null; done
for f in NAVEGADOR MWEB Hub WebContent RequestServer ImageDecoder Compositor SystemProbe; do cp "$PW/$f" "$W/p/$f"; done
for f in "$PW"/lib*.so*; do cp "$f" "$W/p/"; done
WEB=1 PROGS_DE="$W/p" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa sinmusl" > "$W/img.txt" 2>&1 \
  || { echo "clicgest: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
SN=$W/s.txt; MN=$W/m.sock; QN=$W/q.sock
cp $OVMF_V "$W/vars.fd"
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
# shellcheck disable=SC2086
setsid timeout 1500 qemu-system-x86_64 $KVM -machine q35 -m 3072 -smp 4 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
  -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
  -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$SN" \
  -monitor unix:"$MN",server,nowait -qmp unix:"$QN",server,nowait -no-reboot -nic user,model=e1000 -rtc base=utc > /dev/null 2>&1 &
Q=$!
trap '[ -n "$Q" ] && kill -- -"$Q" 2> /dev/null' EXIT
espera() { local i; for i in $(seq 1 $(( $2 * 5 ))); do serie "$SN" | grep -q -- "$1" && return 0; sleep 0.2; done; echo "  (no llega «$1»)"; return 1; }
cuantas() { serie "$SN" | grep -c -- "$1"; }
foto() {   # NOMBRE
  python3 -I "$AQUI/pantallazo.py" foto "$MN" "$W/$1.ppm" 2> /dev/null
  [ -f "$W/$1.ppm" ] && convert "$W/$1.ppm" "$S/$1.png" && rm -f "$W/$1.ppm" && echo "  (captura: $S/$1.png)"
}
raton() {   # X Y [clic]
  python3 -I - "$QN" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
time.sleep(0.2)
if len(sys.argv) > 4:
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
  sleep 0.5
}
teclas() { python3 -I "$AQUI/programas/teclas.py" "$MN" "$@" 2> /dev/null; sleep 0.3; }
espera "^/.*> " 300; sleep 1
# ---- 1. la aplicación ----
teclas "VENTANAS NAVEGADOR=--app=https://clicgest.es/demo{intro}"
if espera "^NAVEGADOR: modo aplicación «ClicGest» (https://clicgest.es/demo), sin barras" 120 && espera "^NAVEGADOR: cargada https://clicgest.es/dashboard$" 300; then
  sleep 6; foto clicgest-app-panel
  if espera "ventana nueva «ClicGest" 5 || serie "$SN" | grep -q "«ClicGest"; then
    ok "ClicGest como aplicación: la ventana «ClicGest» sin barras; la demo entra sola y llega al panel ($(serie "$SN" | grep -m1 '^NAVEGADOR: título' | cut -c1-120))"
  else ok "ClicGest como aplicación: la demo entra sola y llega al panel"; fi
else ko "ClicGest como aplicación: $(serie "$SN" | grep -E '^NAVEGADOR' | tail -4 | cut -c1-160 | paste -sd '|')"; fi
# ---- 2. el menú Inicio ----
teclas "{alt-f4}"; sleep 3
teclas "{logo}"
if espera "la opción «NAVEGADOR=--app=https://clicgest.es/»" 20 || espera "la opción «TERMO»" 5; then sleep 1; foto clicgest-menu-inicio; ok "el menú Inicio con ClicGest y el Termómetro (y sus iconos)"
else ko "el menú Inicio no tiene ClicGest: $(serie "$SN" | grep 'menú Inicio' | tail -3 | paste -sd '|')"; fi
# ---- 3. el Navegador de siempre: la demo, los listados y la tesorería ----
# ([h64-menu-inicio] el menú tiene columnas: «en y=Y x=X»)
read -r yn xn <<< "$(serie "$SN" | grep -o "^VENTANAS: menú Inicio: la opción «NAVEGADOR» en y=[0-9]* x=[0-9]*" | tail -1 | sed 's/.* y=\([0-9]*\) x=\([0-9]*\)$/\1 \2/')"
if [ -n "$yn" ]; then
  raton "$xn" "$yn" clic
  if espera "^NAVEGADOR: cargada https://hispados.es/$" 240; then
    sleep 2
    ir() {   # DIRECCIÓN CARGADA NOMBRE
      local n0
      n0=$(cuantas "^NAVEGADOR: cargada $2\$")
      teclas "{ctrl-l}" "$1{intro}"
      local i; for i in $(seq 1 600); do [ "$(cuantas "^NAVEGADOR: cargada $2\$")" -gt "$n0" ] && break; sleep 0.2; done
      if [ "$(cuantas "^NAVEGADOR: cargada $2\$")" -gt "$n0" ] && ! serie "$SN" | grep '^NAVEGADOR: título' | tail -1 | grep -q 'Sin conexión'; then sleep 5; foto "$3"; ok "el Navegador: $1 ($(serie "$SN" | grep '^NAVEGADOR: título' | tail -1 | cut -c1-120))"
      else ko "el Navegador: $1 no llega a $2: $(serie "$SN" | grep -E '^NAVEGADOR' | tail -3 | cut -c1-160 | paste -sd '|')"; fi
    }
    ir "clicgest.es/demo" "https://clicgest.es/dashboard" clicgest-navegador-panel
    ir "clicgest.es/socios" "https://clicgest.es/socios" clicgest-navegador-socios
    ir "clicgest.es/tesoreria" "https://clicgest.es/tesoreria" clicgest-navegador-tesoreria
  else ko "el Navegador no abre hispados.es: $(serie "$SN" | grep -E '^NAVEGADOR' | tail -3 | cut -c1-160 | paste -sd '|')"; fi
else ko "el menú Inicio no dice dónde está el Navegador"; fi
serie "$SN" > "$S/clicgest.serie.txt"
kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; Q=""
echo "clicgest: $nb bien, $nm mal"
rm -rf "$W"
[ $nm = 0 ]
