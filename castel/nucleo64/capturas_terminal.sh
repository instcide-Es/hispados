#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_terminal.sh PROGRAMAS SALIDA [claro|oscuro|los dos] -
# h64-terminal (docs/64/HISPA-64.md, «El Terminal», «La captura de
# pantalla» y «Las notificaciones»): el Terminal, Impr Pant y los avisos en
# Hispa-64 de verdad (QEMU, q35, por UEFI, 1280 x 800, la tableta USB y el
# teclado español por el monitor), con los programas de PROGRAMAS (los de
# hazlos.sh: ORDENES, VENTANAS, TERMINAL, CAPTURA, AVISA...). En cada tema:
#   1. «VENTANAS TERMINAL»: el Terminal con ORDENES dentro; se escribe con
#      ñ, tildes, @, \ y # (eco y AVISA: el aviso llega a VENTANAS con lo
#      escrito tal cual: el teclado, el Terminal, la terminal virtual, ORDENES
#      y el socket de los avisos, de una vez); «ayuda» (lo largo);
#   2. otra pestaña (Ctrl+Mayús+T), «ver» en ella, y vuelta a la primera;
#   3. buscar (Ctrl+Mayús+F, «orden»: «N de M»);
#   4. Impr Pant (la pantalla: el PNG en /casa/Imágenes, el portapapeles de
#      imágenes y el aviso con su globo); Alt+Impr Pant (la ventana); y
#      Mayús+Impr Pant con una zona arrastrada con la tableta;
#   5. la lista de los avisos de hoy (la campana).
# Deja en SALIDA las capturas (PNG) de cada paso, -claro-N.png y -oscuro-N.png,
# y la salida del puerto serie; dice «bien»/«MAL» de cada cosa y acaba con
# «N bien, M mal». IMAGEN=guion para hacer la imagen (imagen.sh si no se dice).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2"); TEMAS=${3:-los dos}
IMAGEN=${IMAGEN:-$AQUI/imagen.sh}
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
PROGS_DE="$P" nice "$IMAGEN" "$W/img" prueba "apagar sinpruebas sinmusl sinred escribir ordenes" > "$W/img.txt" 2>&1 \
  || { echo "capturas_terminal: la imagen no se hace: $(tail -2 "$W/img.txt" | paste -sd ' ')"; rm -rf "$W"; exit 1; }
KVM=""; [ -c /dev/kvm ] && KVM="-enable-kvm -cpu host"
vuelta() {   # TEMA
  local tema=$1 i q SE="$W/s-$1.txt" M="$W/m-$1.sock" Q="$W/q-$1.sock" arg="" camp
  [ "$tema" = oscuro ] && arg="=--oscuro"
  rm -f "$SE" "$M" "$Q"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$SE" \
    -monitor unix:"$M",server,nowait -qmp unix:"$Q",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  q=$!
  espera() { for i in $(seq 1 $(( $2 * 5 ))); do serie "$SE" | grep -q -- "$1" && return 0; sleep 0.2; done; return 1; }
  teclas() { python3 -I "$AQUI/programas/teclas.py" "$M" "$@" 2> /dev/null; sleep 0.4; }
  foto() { sleep "${2:-2}"; python3 -I "$AQUI/pantallazo.py" foto "$M" "$W/$tema-$1.ppm" 2> /dev/null; convert "$W/$tema-$1.ppm" "$S/terminal-$tema-$1.png" 2> /dev/null; }
  raton() {   # X Y [abajo|arriba|clic]
    python3 -I - "$Q" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[2]) * 32767 + 1278) // 1279}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[3]) * 32767 + 798) // 799}}])
if len(sys.argv) > 4:
    time.sleep(0.15)
    for d in ((True, False) if sys.argv[4] == 'clic' else (sys.argv[4] == 'abajo',)):
        manda([{"type": "btn", "data": {"button": "left", "down": d}}]); time.sleep(0.15)
PY
    sleep 0.4
  }
  echo "== el Terminal, tema $tema =="
  if ! espera "^/.*> " 240; then ko "($tema) no llega al intérprete: $(serie "$SE" | tail -3 | paste -sd '|')"; kill $q; wait $q 2> /dev/null; return; fi
  sleep 1
  teclas "VENTANAS TERMINAL$arg{intro}"
  if espera "^terminal: lista (" 120; then ok "($tema) $(serie "$SE" | grep -m1 '^terminal: lista (' | sed 's/^terminal: //')"
  else ko "($tema) el Terminal no arranca: $(serie "$SE" | grep -E '^(terminal|VENTANAS)' | tail -3 | paste -sd '|')"; kill $q; wait $q 2> /dev/null; return; fi
  sleep 2
  # 1. escribir con el teclado español (y que llegue entero a un programa: AVISA)
  teclas "eco Hola, ñandú y pingüino: áéíóú ÁÉÍÓÚ ¿¡€!{intro}"
  teclas "AVISA -p Terminal -i hecho Teclado ñ @ \\ # € áéíóú ü{intro}"
  # (por el puerto serie va en la página 437: «—» y «€» no están y salen otros)
  if espera "aviso de «Terminal» (hecho): «Teclado» . ñ @ \\\\ # . áéíóú ü$" 20; then
    ok "($tema) el teclado español por el Terminal hasta un programa: «ñ @ \\ # € áéíóú ü» (AVISA, el aviso en VENTANAS)"
  else ko "($tema) lo escrito no llega igual: $(serie "$SE" | grep 'aviso de' | tail -1)"; fi
  teclas "listar /{intro}"
  teclas "ayuda{intro}"
  foto 1 3
  # 2. otra pestaña
  teclas "{ctrl-mayus-t}"
  if espera "^terminal: pestaña 2:" 20; then ok "($tema) otra pestaña (Ctrl+Mayús+T): $(serie "$SE" | grep -m1 '^terminal: pestaña 2:' | sed 's/^terminal: //')"
  else ko "($tema) no se abre otra pestaña"; fi
  sleep 2
  teclas "ver{intro}"
  foto 2 2
  teclas "{ctrl-tab}"
  # 3. buscar
  teclas "{ctrl-mayus-f}"
  teclas "orden"
  if espera "^terminal: buscar «orden»: [0-9]* de [0-9]*" 20; then ok "($tema) buscar (Ctrl+Mayús+F): $(serie "$SE" | grep '^terminal: buscar «orden»' | tail -1 | sed 's/^terminal: //')"
  else ko "($tema) buscar no encuentra «orden»: $(serie "$SE" | grep '^terminal: buscar' | tail -2 | paste -sd '|')"; fi
  foto 3 2
  teclas "{esc}"
  # 4. Impr Pant: la pantalla
  teclas "{impr}"
  if espera "^captura: guardada /casa/Imágenes/Captura de pantalla .* (1280x800, [0-9]* octetos); en el portapapeles" 60 \
     && espera "aviso de «Captura de pantalla» (captura): «Captura guardada»" 20; then
    ok "($tema) Impr Pant: $(serie "$SE" | grep -m1 '^captura: guardada' | sed 's/^captura: //'), y el aviso"
  else ko "($tema) Impr Pant no guarda: $(serie "$SE" | grep -E '^(captura|VENTANAS: captura)' | tail -3 | paste -sd '|')"; fi
  foto 4 1
  # la ventana (Alt+Impr Pant)
  teclas "{alt-impr}"
  if espera "^VENTANAS: captura: la ventana de [0-9]*x[0-9]*" 20 && espera "guardada .*(2).png\|guardada .* a las .*([0-9]*x[0-9]*" 30; then
    ok "($tema) Alt+Impr Pant: $(serie "$SE" | grep -m1 '^VENTANAS: captura: la ventana' | sed 's/^VENTANAS: //')"
  else ko "($tema) Alt+Impr Pant no captura la ventana: $(serie "$SE" | grep -E 'captura' | tail -2 | paste -sd '|')"; fi
  # una zona (Mayús+Impr Pant y arrastrar)
  teclas "{mayus-impr}"
  espera "captura: elegir una zona" 20
  raton 300 200 abajo
  raton 500 300
  raton 700 420
  foto 5 1
  raton 700 420 arriba
  if espera "^VENTANAS: captura: una zona de 400x220 en (300, 200)" 20; then ok "($tema) Mayús+Impr Pant: una zona de 400 x 220 elegida con el ratón"
  else ko "($tema) la zona no sale: $(serie "$SE" | grep 'captura' | tail -2 | paste -sd '|')"; fi
  sleep 2
  # 5. la lista de los avisos de hoy (la campana)
  camp=$(serie "$SE" | grep -o "avisos: la campana en x=[0-9]* y=[0-9]*" | tail -1 | sed 's/.*x=\([0-9]*\) y=\([0-9]*\)/\1 \2/')
  if [ -n "$camp" ]; then
    # shellcheck disable=SC2086
    raton $camp clic
    if espera "avisos: la lista de hoy, abierta" 10; then ok "($tema) la campana abre la lista de los avisos de hoy ($(serie "$SE" | grep -c 'VENTANAS: aviso de') avisos)"
    else ko "($tema) la campana no abre la lista"; fi
    foto 6 1
  else ko "($tema) no se ve la campana en la barra"; fi
  # y en el Terminal, lo guardado
  teclas "{esc}"
  raton 640 300 clic
  teclas "listar /casa/Imágenes{intro}"
  foto 7 2
  serie "$SE" > "$S/terminal-$tema.serie.txt"
  kill $q 2> /dev/null; wait $q 2> /dev/null
}
case "$TEMAS" in claro) vuelta claro ;; oscuro) vuelta oscuro ;; *) vuelta claro; vuelta oscuro ;; esac
rm -rf "$W"
echo "== capturas_terminal: $BIEN bien, $MAL mal"
[ "$MAL" = 0 ]
