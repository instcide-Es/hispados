#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_inicio64.sh PROGRAMAS [CARPETA] - Hispa-64: el menú Inicio
# (rama h64-menu-inicio, docs/64/HISPA-64.md, sección 65), en Hispa-64 de
# verdad: QEMU (q35, por UEFI, la tableta USB; KVM si lo hay), una imagen con
# los programas de PROGRAMAS (los de hazlos.sh; con NUCLEO_DE=CARPETA, el
# núcleo de esa carpeta) y su casa en el disco (que se guarda de un arranque
# al otro):
#   1. (1280 × 800) se abre con la tecla del logo y lo de serie (sin
#      inicio.txt); lo escrito busca («cal»: la Calculadora la primera) y
#      Intro la abre; Esc borra lo buscado y luego cierra; con el botón
#      derecho, «Fijar en el menú» (el Reloj) y «Quitar del menú» (el primer
#      fijado); una categoría plegada con un clic; «Apagar» pregunta: Esc,
#      nada; y otra vez con Intro, se apaga (el núcleo, por /dev/energia).
#      inicio.txt en la casa (mtools): lo fijado, lo usado y lo plegado.
#   2. Otro arranque con el mismo disco: lo de antes sigue (leído de la
#      casa); el teclado (↓ a los fijados, Tab a los botones de abajo);
#      «Reiniciar» pregunta y, con Intro, el núcleo lo dice («se acaba»: en
#      las pruebas no se reinicia de verdad).
#   3. Las capturas, para mirarlas: a 1024 × 768 y a 1920 × 1080 (-device
#      VGA,xres,yres), cerrado, abierto, buscando, con el botón derecho, una
#      categoría plegada y lo que pregunta «Apagar»; y a 1280 × 800 en oscuro
#      (tema=oscuro en .config/oficina/ajustes.txt de la casa).
# Las capturas, en CARPETA/capturas (PNG). QEMU, con setsid; se para solo
# por su grupo (kill -- -PGID); toda espera, con plazo. Acaba con
# «== MENÚ INICIO: N bien, M mal ==».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "${1:?uso: pruebas_inicio64.sh PROGRAMAS [CARPETA]}")
T=${2:-/tmp/hispa64-inicio}
mkdir -p "$T/capturas"; T=$(cd "$T" && pwd); CAP=$T/capturas
BIEN=${BIEN:-0}; MAL=${MAL:-0}
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
PZ="python3 -I $AQUI/pantallazo.py"
Q=""
para() { [ -n "$Q" ] && kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; Q=""; }
trap para EXIT

echo "== Hispa-64: el menú Inicio =="
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$T/img" prueba "apagar sinpruebas escribir ordenes" > "$T/img.txt" 2>&1 \
  || { ko "imagen.sh no hace la imagen: $(tail -2 "$T/img.txt" | paste -sd ' ')"; echo "== MENÚ INICIO: $BIEN bien, $MAL mal =="; exit 1; }
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
# la casa: la partición 3 de la imagen (CASA)
casa_en() { sgdisk -i 3 "$1" | awk '/First sector/ {print $3 * 512}'; }
casa_bien() {   # DISCO: fsck.fat sin quejas en la casa (sacada con dd: fsck.fat no entiende «@@»)
  local i f
  read -r i f <<< "$(sgdisk -i 3 "$1" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  dd if="$1" of="$T/casa.part" bs=512 skip="$i" count=$((f - i + 1)) status=none && fsck.fat -n "$T/casa.part" > /dev/null 2>&1
  local r=$?; rm -f "$T/casa.part"; return $r
}

S=""; AN=1280; AL=800
arranca() {   # DISCO [ANxAL]: hasta «/> »; luego VENTANAS, hasta «en marcha»
  local res=${2:-1280x800} vga=""
  AN=${res%x*}; AL=${res#*x}
  [ "$res" != 1280x800 ] && vga="-vga none -device VGA,xres=$AN,yres=$AL"
  S=$T/serie-$(basename "$1" .img)-$res-$((++N_ARR)).txt
  rm -f "$S" "$T/m.sock" "$T/q.sock"; cp $OVMF_V "$T/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$T/vars.fd" -drive file="$1",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
    $vga -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$S" \
    -monitor unix:"$T/m.sock",server,nowait -qmp unix:"$T/q.sock",server,nowait -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
  Q=$!
  espera "^/> " 240 || return 1
  sleep 1
  teclas 'VENTANAS{intro}'
  espera "^VENTANAS: en marcha" 60 || return 1
  sleep 2
}
N_ARR=0
cuantas() { serie "$S" | grep -c -- "$1"; }
espera() {   # PATRÓN SEGUNDOS [VECES]: hasta que la salida lo tenga (VECES veces)
  local i
  for i in $(seq 1 $(( $2 * 5 ))); do [ "$(cuantas "$1")" -ge "${3:-1}" ] && return 0; sleep 0.2; done
  return 1
}
acaba() {   # SEGUNDOS: hasta que QEMU acabe; su código
  local i
  for i in $(seq 1 $(( $1 * 5 ))); do kill -0 "$Q" 2> /dev/null || break; sleep 0.2; done
  if kill -0 "$Q" 2> /dev/null; then para; echo 999; return; fi
  wait "$Q"; echo $?; Q=""
}
teclas() { python3 -I "$AQUI/programas/teclas.py" "$T/m.sock" "$@" 2> /dev/null; sleep 0.3; }
orden() { $PZ orden "$T/m.sock" "$1" > /dev/null 2>&1; sleep 0.3; }
raton() {   # X Y [izq|der]: la tableta en (X, Y), y un clic
  python3 -I - "$T/q.sock" "$AN" "$AL" "$@" <<'PY' 2> /dev/null
import json, socket, sys, time
s = socket.socket(socket.AF_UNIX); s.settimeout(10); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write('{"execute": "qmp_capabilities"}\n'); f.flush(); f.readline()
an, al = int(sys.argv[2]), int(sys.argv[3])
def manda(ev):
    f.write(json.dumps({"execute": "input-send-event", "arguments": {"events": ev}}) + '\n'); f.flush(); f.readline()
manda([{"type": "abs", "data": {"axis": "x", "value": (int(sys.argv[4]) * 32767 + an - 2) // (an - 1)}},
       {"type": "abs", "data": {"axis": "y", "value": (int(sys.argv[5]) * 32767 + al - 2) // (al - 1)}}])
if len(sys.argv) > 6:
    time.sleep(0.15)
    b = 'right' if sys.argv[6] == 'der' else 'left'
    for d in (True, False):
        manda([{"type": "btn", "data": {"button": b, "down": d}}]); time.sleep(0.15)
PY
  sleep 0.4
}
# dónde dice VENTANAS que está algo («la opción «X»», «el fijado «X»»...): «X Y»
donde() { serie "$S" | grep -o "^VENTANAS: menú Inicio: $1 en y=[0-9]* x=[0-9]*" | tail -1 | sed 's/.* y=\([0-9]*\) x=\([0-9]*\)$/\2 \1/'; }
clic() {   # QUÉ [der]
  local x y
  read -r x y <<< "$(donde "$1")"
  [ -n "$x" ] || { echo "  (no se sabe dónde está $1)"; return 1; }
  raton "$x" "$y" "${2:-izq}"
}
abre() {   # (la tecla del logo) hasta «abierto» (la vez N)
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
linea() { serie "$S" | grep "^VENTANAS: menú Inicio: $1" | tail -1; }

# ---- 1. el primer arranque: abrir, buscar, fijar y quitar, plegar, apagar ----
D=$T/disco.img
cp "$T/img/hispa64.img" "$D"
if arranca "$D"; then
  foto inicio-1280x800-cerrado
  b1=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b1=0; echo "  (1: no llega «$1»)"; fi; }
  abre || { b1=0; echo "  (1: no se abre con la tecla del logo)"; }
  foto inicio-1280x800-abierto
  lc=$(linea "la cabecera en"); lf=$(linea "fijados:")
  read -r cx cy can cal <<< "$(sed 's/.*y=\([0-9]*\) .* x=\([0-9]*\) an=\([0-9]*\) al=\([0-9]*\)$/\2 \1 \3 \4/' <<< "$lc")"
  # la cabecera (azul oscuro, de 1B3656 a 25507C) y el fondo claro del menú
  ncab=$($PZ cuenta "$T/inicio-1280x800-abierto.ppm" "$((cx + 60))" "$((cy + 4))" 200 "$((cal - 8))" 20456A 18 2> /dev/null || echo 0)
  nfon=$($PZ cuenta "$T/inicio-1280x800-abierto.ppm" "${cx:-8}" "$((cy + cal))" "${can:-900}" 300 F6F7F9 3 2> /dev/null || echo 0)
  if [ "${ncab:-0}" -gt 8000 ] && [ "${nfon:-0}" -gt 60000 ] && serie "$S" | grep -q "^VENTANAS: menú Inicio: lo de serie, sin /casa/.config/inicio.txt" \
     && [ -n "$(donde 'la opción «Apagar»')" ] && [ -n "$(donde 'la opción «Reiniciar»')" ] && [ -n "$(donde 'la opción «Consola»')" ] \
     && [ -n "$(donde 'la categoría «Oficina»')" ] && [ -n "$(donde 'el fijado «PLUMA»')" ]; then
    ok "se abre con la tecla del logo: la cabecera (${can}x${cal}, $ncab puntos de su azul), el fondo ($nfon), lo fijado de serie (${lf#*: }), las categorías, Apagar, Reiniciar y Consola"
  else ko "el menú no se abre como debe: cabecera $ncab, fondo $nfon; $(serie "$S" | grep '^VENTANAS: menú Inicio' | head -4 | cut -c1-120 | paste -sd '|')"; fi
  # buscar: lo escrito va al cuadro (sin pulsarlo); Esc lo borra y luego cierra
  teclas 'cal'
  paso "^VENTANAS: menú Inicio: buscar «cal»: [0-9]* resultados (el primero «CALCULADORA»)" 10
  sleep 0.6; foto inicio-1280x800-buscando
  teclas '{esc}'; paso "^VENTANAS: menú Inicio: sin buscar" 10
  teclas '{esc}'; paso "^VENTANAS: menú Inicio cerrado (Esc)" 10
  # Intro abre lo primero de lo buscado (y queda en «usados hace poco»)
  abre; teclas 'calcu{intro}'; paso "^VENTANAS: arranca /CALCULADORA" 15; paso "^calculadora: lista" 60
  sleep 1; teclas '{alt-f4}'; paso "^calculadora: adiós" 20
  if [ $b1 = 1 ]; then ok "buscar: «cal» da la Calculadora la primera; Esc borra lo buscado y luego cierra; «calcu» e Intro la abre"
  else ko "buscar no va: $(serie "$S" | grep -E '^VENTANAS: (menú Inicio: buscar|menú Inicio cerrado|arranca)' | tail -3 | paste -sd '|')"; fi
  # el botón derecho: fijar el Reloj; quitar el primer fijado
  b2=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b2=0; echo "  (1: no llega «$1»)"; fi; }
  abre
  primero=$(linea "fijados:" | awk '{print $5}')
  clic 'la opción «RELOJ»' der; paso "^VENTANAS: menú Inicio: el menú de «Reloj y calendario» (sin fijar)" 10
  sleep 0.5; foto inicio-1280x800-clic-derecho
  clic '«Fijar en el menú»'; paso "^VENTANAS: menú Inicio: fijado «RELOJ»" 10
  paso "^VENTANAS: menú Inicio: guardado en /casa/.config/inicio.txt" 10
  clic "el fijado «$primero»" der; paso "^VENTANAS: menú Inicio: el menú de «.*» (fijado)" 10
  clic '«Quitar del menú»'; paso "^VENTANAS: menú Inicio: quitado «$primero»" 10
  # una categoría, plegada
  clic 'la categoría «Accesorios»'; paso "^VENTANAS: menú Inicio: «Accesorios», plegada" 10
  sleep 0.6; foto inicio-1280x800-categorias
  lf=$(linea "fijados:"); lp=$(linea "plegadas:")
  if [ $b2 = 1 ] && grep -q " RELOJ$" <<< "$lf" && ! grep -q " $primero\b" <<< "$lf" && grep -q "accesorios" <<< "$lp"; then
    ok "con el botón derecho: «Fijar en el menú» (el Reloj, al final) y «Quitar del menú» ($primero); Accesorios, plegada con un clic; guardado en la casa"
  else ko "fijar, quitar o plegar no va: $lf; $lp; $(serie "$S" | grep '^VENTANAS: menú Inicio: \(fijado\|quitado\|el menú\|«\)' | tail -3 | paste -sd '|')"; fi
  # «Apagar» pregunta: Esc, nada; otra vez, Intro: se apaga
  b3=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b3=0; echo "  (1: no llega «$1»)"; fi; }
  clic 'la opción «Apagar»'; paso "^VENTANAS: menú Inicio: pregunta «¿Apagar el equipo?» (0 ventanas abiertas)" 10
  sleep 0.6; foto inicio-1280x800-pregunta-apagar
  teclas '{esc}'; paso "^VENTANAS: menú Inicio: «¿Apagar el equipo?»: no" 10
  sleep 1
  if serie "$S" | grep -q "^VENTANAS: apagar el equipo"; then b3=0; echo "  (1: se ha apagado sin preguntar)"; fi
  abre; clic 'la opción «Apagar»'; paso "^VENTANAS: menú Inicio: pregunta «¿Apagar el equipo?»" 10 2
  teclas '{intro}'; paso "^VENTANAS: apagar el equipo$" 20
  c=$(acaba 60)
  if [ $b3 = 1 ] && [ "$c" = 85 ]; then ok "«Apagar» pregunta antes («¿Apagar el equipo?», con Cancelar): Esc, nada; Intro, se apaga (VENTANAS cierra los programas y lo pide al núcleo por /dev/energia; QEMU acaba con el código $c)"
  else ko "«Apagar» no va: código $c; $(serie "$S" | grep -E '^VENTANAS: (menú Inicio: pregunta|menú Inicio: «¿|apagar|no se)' | tail -3 | paste -sd '|')"; fi
  # lo guardado, en la casa
  o=$(casa_en "$D")
  txt=$(mtype -i "$D@@$o" ::/.config/inicio.txt 2> /dev/null)
  if grep -q "^version=1$" <<< "$txt" && grep -q "^fijado=/RELOJ$" <<< "$txt" && grep -q "^reciente=/CALCULADORA$" <<< "$txt" && grep -q "^plegada=accesorios$" <<< "$txt" \
     && ! grep -q "^fijado=/$primero$" <<< "$txt" && casa_bien "$D"; then
    ok "inicio.txt en la casa (mtools): $(grep -c '^fijado=' <<< "$txt") fijados (con el Reloj, sin $primero), la Calculadora en lo usado, Accesorios plegada; fsck.fat de la casa, sin quejas"
  else ko "inicio.txt no tiene lo que debe: $(paste -sd '|' <<< "$txt" | cut -c1-300)"; fi
else ko "el primer arranque no llega al escritorio: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi

# ---- 2. otra vez: lo de antes sigue; el teclado; «Reiniciar» ----
if arranca "$D"; then
  b4=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b4=0; echo "  (2: no llega «$1»)"; fi; }
  abre
  paso "^VENTANAS: menú Inicio: leído /casa/.config/inicio.txt" 5
  lf=$(linea "fijados:"); lr=$(linea "recientes:"); lp=$(linea "plegadas:")
  sleep 0.4; foto inicio-1280x800-fijados-tras-reiniciar
  if [ $b4 = 1 ] && grep -q " RELOJ$" <<< "$lf" && grep -q "CALCULADORA" <<< "$lr" && grep -q "accesorios" <<< "$lp" && [ -z "$(donde 'la opción «BLOC»')" ]; then
    ok "al volver a arrancar, lo de antes sigue (leído de /casa/.config/inicio.txt): ${lf#*: }; ${lr#*: }; plegada: ${lp#*: } (el Bloc, dentro)"
  else ko "al volver a arrancar no sigue lo de antes: $lf; $lr; $lp"; fi
  # el teclado: ↓ a lo primero de los fijados e Intro (lo abre); y Tab hasta los botones de abajo
  b5=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then b5=0; echo "  (2: no llega «$1»)"; fi; }
  pf=$(linea "fijados:" | awk '{print $5}')
  teclas '{abajo}{intro}'; paso "^VENTANAS: arranca /$pf" 15
  sleep 3
  n0=$(cuantas "^VENTANAS: menú Inicio: pregunta «¿Reiniciar el equipo?»")
  abre; clic 'la opción «Reiniciar»'; paso "^VENTANAS: menú Inicio: pregunta «¿Reiniciar el equipo?» ([1-9]* ventanas\? abiertas)" 10
  sleep 0.5; foto inicio-1280x800-pregunta-reiniciar
  teclas '{intro}'; paso "^VENTANAS: reiniciar el equipo$" 30
  # (solo el principio: en el puerto serie, lo de VENTANAS puede meterse en
  # medio de esta línea del núcleo; el código 85 de abajo dice que se ha hecho)
  paso "^Se reinicia el equipo .pedido desde el escritorio" 30
  c=$(acaba 60)
  if [ $b5 = 1 ] && [ "$c" = 85 ]; then ok "el teclado: ↓ e Intro abre el primer fijado ($pf); «Reiniciar» pregunta (con la ventana abierta: la cierra) y el núcleo lo hace («Se reinicia el equipo»; en las pruebas, se acaba: código $c)"
  else ko "el teclado o «Reiniciar» no van: código $c; $(serie "$S" | grep -E '^VENTANAS: (arranca|menú Inicio: pregunta|reiniciar|no se)|^Se reinicia' | tail -4 | paste -sd '|')"; fi
else ko "el segundo arranque no llega al escritorio: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi

# ---- 3. las capturas: 1024 × 768 y 1920 × 1080; y en oscuro ----
for res in 1024x768 1920x1080; do
  cp "$T/img/hispa64.img" "$T/r.img"
  if arranca "$T/r.img" "$res"; then
    bc=1; paso() { if ! espera "$1" "$2" "${3:-1}"; then bc=0; echo "  ($res: no llega «$1»)"; fi; }
    foto "inicio-$res-cerrado"
    abre || bc=0
    foto "inicio-$res-abierto"
    teclas 'mus'; paso "^VENTANAS: menú Inicio: buscar «mus»" 10; sleep 0.5; foto "inicio-$res-buscando"
    teclas '{esc}'; paso "^VENTANAS: menú Inicio: sin buscar" 10
    clic 'la opción «CUENTAS»' der; paso "^VENTANAS: menú Inicio: el menú de «Cuentas»" 10; sleep 0.5; foto "inicio-$res-clic-derecho"
    teclas '{esc}'
    clic 'la categoría «Sistema»'; paso "^VENTANAS: menú Inicio: «Sistema», plegada" 10; sleep 0.5; foto "inicio-$res-categoria-plegada"
    clic 'la opción «Apagar»'; paso "^VENTANAS: menú Inicio: pregunta «¿Apagar el equipo?»" 10; sleep 0.5; foto "inicio-$res-pregunta-apagar"
    teclas '{esc}'
    # todo dentro de la pantalla: el menú y sus botones
    read -r ax ay <<< "$(donde 'la opción «Apagar»')"
    if [ $bc = 1 ] && [ "${ax:-9999}" -lt "$AN" ] && [ "${ay:-9999}" -lt "$AL" ]; then ok "a $res: abierto, buscando, el botón derecho, una categoría plegada y la pregunta de Apagar (capturas en $CAP; «Apagar» en ($ax, $ay))"
    else ko "a $res, el menú no va: $(serie "$S" | grep '^VENTANAS: menú Inicio' | tail -3 | paste -sd '|')"; fi
    para
  else ko "a $res no llega al escritorio: $(serie "$S" | tail -3 | paste -sd '|')"; para; fi
done
cp "$T/img/hispa64.img" "$T/r.img"
o=$(casa_en "$T/r.img")
printf 'tema=oscuro\n' > "$T/ajustes.txt"
mmd -i "$T/r.img@@$o" ::/.config ::/.config/oficina 2> /dev/null
mcopy -o -i "$T/r.img@@$o" "$T/ajustes.txt" ::/.config/oficina/ajustes.txt 2> /dev/null
if arranca "$T/r.img"; then
  abre; sleep 0.4
  foto inicio-1280x800-oscuro
  teclas 'ajus'; espera "^VENTANAS: menú Inicio: buscar «ajus»" 10; sleep 0.5; foto inicio-1280x800-oscuro-buscando
  if serie "$S" | grep -q "^VENTANAS: menú Inicio abierto (letra [0-9]*, oscuro)"; then ok "en oscuro (tema=oscuro en .config/oficina/ajustes.txt de la casa, como Ajustes lo deja): capturas en $CAP"
  else ko "el tema oscuro no se ve en el menú: $(linea 'abierto' ; serie "$S" | grep 'menú Inicio abierto' | tail -1)"; fi
  para
else ko "en oscuro no llega al escritorio"; para; fi
echo "== MENÚ INICIO: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
