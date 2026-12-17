#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_acerca64.sh PROGRAMAS [CARPETA] - Hispa-64: el «Acerca de
# Hispa-64» del sistema (rama h64-acerca-de, docs/64/HISPA-64.md, sección
# 75), en Hispa-64 de verdad: QEMU (q35, por UEFI, la tableta USB; KVM si lo
# hay), una imagen con los programas de PROGRAMAS (los de hazlos.sh):
#   1. en la consola (sin el escritorio): «acerca» y «winver» lo escriben
#      (la versión, el equipo y «Copyright (C) 2026 Carlos Sanz y
#      contribuidores. GPL-2.0 o posterior.»);
#   2. el escritorio: menú Inicio › «Ayuda» (su menú) › «Acerca de
#      Hispa-64»: VENTANAS arranca /ACERCA, el cuadro sale con la línea de
#      los derechos, la captura, e Intro («Aceptar») lo cierra; y buscando
#      «winver» en el menú, Intro lo abre también;
#   3. Ajustes › Acerca de este equipo: «Acerca de Hispa-64…» (Intro, Intro)
#      lo abre;
#   4. el Terminal: la orden «acerca» abre el cuadro (su ventana, según
#      VENTANAS: lo que dice ACERCA va al Terminal);
#   5. en oscuro (ACERCA --oscuro), la captura.
# Las capturas, en CARPETA/capturas (PNG). QEMU, con setsid; se para solo
# por su grupo (kill -- -PGID); toda espera, con plazo. Acaba con
# «== ACERCA DE: N bien, M mal ==».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "${1:?uso: pruebas_acerca64.sh PROGRAMAS [CARPETA]}")
T=${2:-/tmp/hispa64-acerca}
mkdir -p "$T/capturas"; T=$(cd "$T" && pwd); CAP=$T/capturas
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
PZ="python3 -I $AQUI/pantallazo.py"
CR="Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior."
Q=""
para() { [ -n "$Q" ] && kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; Q=""; }
trap para EXIT

echo "== Hispa-64: el «Acerca de Hispa-64» =="
[ -x "$P/ACERCA" ] || { ko "no está ACERCA en $P (accesorios/hazaccesorios.sh)"; echo "== ACERCA DE: $BIEN bien, $MAL mal =="; exit 1; }
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$T/img" prueba "apagar sinpruebas escribir ordenes" > "$T/img.txt" 2>&1 \
  || { ko "imagen.sh no hace la imagen: $(tail -2 "$T/img.txt" | paste -sd ' ')"; echo "== ACERCA DE: $BIEN bien, $MAL mal =="; exit 1; }
# (SIN_KVM=1: sin KVM; el de WSL2 a veces no arranca)
KVM="-cpu max"; [ -w /dev/kvm ] && [ "${SIN_KVM:-0}" != 1 ] && KVM="-enable-kvm -cpu host"

S=""; AN=1280; AL=800; N_ARR=0
arranca() {   # (la imagen, de nuevo): hasta «/> »
  S=$T/serie-$((++N_ARR)).txt
  cp "$T/img/hispa64.img" "$T/d.img"
  rm -f "$S" "$T/m.sock" "$T/q.sock"; cp $OVMF_V "$T/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$T/vars.fd" -drive file="$T/d.img",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S" \
    -monitor unix:"$T/m.sock",server,nowait -qmp unix:"$T/q.sock",server,nowait -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
  Q=$!
  espera "^/> " "${PLAZO_ARRANQUE:-240}" || return 1
  sleep 1
}
escritorio() {   # [PROGRAMA=ARGS]: VENTANAS, hasta «en marcha»
  teclas "VENTANAS${1:+ $1}{intro}"
  espera "^VENTANAS: en marcha" 60 || return 1
  sleep 2
}
cuantas() { serie "$S" | grep -c -- "$1"; }
espera() {   # PATRÓN SEGUNDOS [VECES]
  local i
  for i in $(seq 1 $(( $2 * 5 ))); do [ "$(cuantas "$1")" -ge "${3:-1}" ] && return 0; sleep 0.2; done
  return 1
}
teclas() { python3 -I "$AQUI/programas/teclas.py" "$T/m.sock" "$@" 2> /dev/null; sleep 0.3; }
raton() {   # X Y: la tableta en (X, Y), y un clic
  python3 -I - "$T/q.sock" "$AN" "$AL" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.settimeout(10); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
an, al = int(sys.argv[2]), int(sys.argv[3])
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[4]) * 32767 + an - 2) // (an - 1)}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[5]) * 32767 + al - 2) // (al - 1)}}])
time.sleep(0.15)
for d in (True, False):
    manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
  sleep 0.4
}
donde() { serie "$S" | grep -o "^VENTANAS: menú Inicio: $1 en y=[0-9]* x=[0-9]*" | tail -1 | sed 's/.* y=\([0-9]*\) x=\([0-9]*\)$/\2 \1/'; }
clic() {
  local x y
  read -r x y <<< "$(donde "$1")"
  [ -n "$x" ] || { echo "  (no se sabe dónde está $1)"; return 1; }
  raton "$x" "$y"
}
abre() {
  local n
  n=$(cuantas "^VENTANAS: menú Inicio abierto")
  teclas '{logo}'
  espera "^VENTANAS: menú Inicio abierto" 15 $((n + 1)) && sleep 0.6
}
foto() {   # NOMBRE: a CAPTURAS/NOMBRE.png
  $PZ foto "$T/m.sock" "$T/f.ppm" 2> /dev/null
  if [ -s "$T/f.ppm" ] && convert "$T/f.ppm" "$CAP/$1.png" 2> /dev/null; then echo "  (captura: $CAP/$1.png)"; cp "$T/f.ppm" "$T/$1.ppm"
  else echo "  (sin la captura $1)"; fi
  rm -f "$T/f.ppm"
}
# lo que tiene que decir ACERCA al abrirse (la vez N)
cuadro_bien() {
  espera "^acerca: lista (" 60 "${1:-1}" && serie "$S" | grep -q "^acerca: «$CR»$" \
    && serie "$S" | grep -q "^acerca: «Hispa-64», «Versión 0\.[0-9.]*, del [0-9]* de [a-z]* de 20[0-9][0-9]»$"
}

# ---- 1. en la consola: «acerca» y «winver», escritos ----
if arranca; then
  teclas 'acerca{intro}'
  espera "^Hispa-64 0\.[0-9.]*, del " 30
  teclas 'winver{intro}'
  espera "^$CR$" 30 2
  if [ "$(cuantas "^$CR$")" -ge 2 ] && serie "$S" | grep -q "^Procesador: .* en marcha)$" && serie "$S" | grep -q "^Memoria: .*(libres: " \
     && ! serie "$S" | grep -q "no está el servidor de ventanas"; then
    ok "en la consola, «acerca» y «winver» lo escriben: «$(serie "$S" | grep -m1 '^Hispa-64 0\.')», el procesador, la memoria y «$CR»"
  else ko "en la consola, «acerca»: $(serie "$S" | grep -A6 'acerca$' | head -8 | paste -sd '|' | cut -c1-300)"; fi
  # ---- 2. el escritorio: Inicio › Ayuda › Acerca de Hispa-64 ----
  if escritorio; then
    b=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b=0; echo "  (2: no llega «$1»)"; fi; }
    abre || b=0
    [ -n "$(donde 'la opción «Ayuda»')" ] || { b=0; echo "  (2: no está «Ayuda» en el menú Inicio)"; }
    clic 'la opción «Ayuda»'; paso "^VENTANAS: menú Inicio: el menú de «Ayuda»" 10
    sleep 0.5; foto inicio-ayuda
    clic '«Acerca de Hispa-64»'; paso "^VENTANAS: arranca /ACERCA" 15
    cuadro_bien || { b=0; echo "  (2: el cuadro no dice lo que debe: $(serie "$S" | grep '^acerca:' | head -4 | paste -sd '|'))"; }
    sleep 2; foto acerca-de-hispa64
    n=$($PZ oscuros "$T/acerca-de-hispa64.ppm" 0 60 1280 600 2> /dev/null || echo 0)
    teclas '{intro}'; paso "^acerca: Aceptar" 15; paso "^acerca: adiós" 15
    if [ $b = 1 ] && [ "${n:-0}" -gt 500 ]; then
      ok "menú Inicio › «Ayuda» › «Acerca de Hispa-64»: arranca ACERCA, con la versión, el equipo y «$CR»; Intro (Aceptar) lo cierra (captura: $CAP/acerca-de-hispa64.png)"
    else ko "menú Inicio › Ayuda › Acerca de: $(serie "$S" | grep -E '^VENTANAS: (menú Inicio: (el menú|la opción «Ayuda»)|arranca)|^acerca:' | tail -5 | paste -sd '|' | cut -c1-400)"; fi
    # buscando «winver»
    b=1
    abre; teclas 'winver'; paso "^VENTANAS: menú Inicio: buscar «winver»" 10
    sleep 0.5; foto inicio-buscar-winver
    teclas '{intro}'; paso "^VENTANAS: arranca /ACERCA" 15 2
    cuadro_bien 2 || b=0
    teclas '{esc}'; paso "^acerca: Esc" 15
    if [ $b = 1 ]; then ok "buscando «winver» en el menú Inicio, Intro abre el «Acerca de Hispa-64» (Esc lo cierra)"
    else ko "buscando «winver»: $(serie "$S" | grep -E '^VENTANAS: (menú Inicio: buscar|arranca)|^acerca:' | tail -4 | paste -sd '|')"; fi
  else ko "no llega al escritorio: $(serie "$S" | tail -3 | paste -sd '|')"; fi
  para
else ko "no arranca: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi

# ---- 3. Ajustes › Acerca de este equipo › «Acerca de Hispa-64…» ----
if arranca && escritorio "AJUSTES=acerca"; then
  b=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b=0; echo "  (3: no llega «$1»)"; fi; }
  paso "^ajustes: lista" 60
  sleep 2; foto ajustes-acerca-de-este-equipo
  teclas '{intro}'; sleep 0.5; teclas '{intro}'
  paso "^ajustes: «Acerca de Hispa-64»" 15
  cuadro_bien || b=0
  sleep 2; foto acerca-desde-ajustes
  if [ $b = 1 ]; then ok "Ajustes › Acerca de este equipo: «Acerca de Hispa-64…» (lo primero de la sección) abre el cuadro"
  else ko "desde Ajustes: $(serie "$S" | grep -E '^ajustes:|^acerca:' | tail -4 | paste -sd '|')"; fi
  para
else ko "Ajustes no llega: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi

# ---- 4. el Terminal: la orden «acerca» ----
if arranca && escritorio "TERMINAL"; then
  b=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b=0; echo "  (4: no llega «$1»)"; fi; }
  paso "^terminal: lista" 60
  sleep 2
  teclas 'acerca{intro}'
  # (lo que dice ACERCA va al Terminal, no a la serie: VENTANAS dice su ventana)
  paso "^VENTANAS: ventana nueva «Acerca de Hispa-64»" 60
  sleep 2; foto acerca-desde-terminal
  if [ $b = 1 ]; then ok "en el Terminal, la orden «acerca» abre el cuadro"
  else ko "desde el Terminal: $(serie "$S" | grep -E '^terminal:|^VENTANAS: ventana nueva' | tail -4 | paste -sd '|')"; fi
  para
else ko "el Terminal no llega: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi

# ---- 5. en oscuro ----
if arranca && escritorio "ACERCA=--oscuro"; then
  if cuadro_bien && serie "$S" | grep -q "^acerca: lista ([0-9]*x[0-9]*), tema .*scuro"; then
    sleep 2; foto acerca-de-hispa64-oscuro
    ok "en oscuro (ACERCA --oscuro): captura en $CAP/acerca-de-hispa64-oscuro.png"
  else ko "en oscuro: $(serie "$S" | grep '^acerca:' | head -3 | paste -sd '|')"; fi
  para
else ko "en oscuro no llega: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi
echo "== ACERCA DE: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
