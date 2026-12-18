#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_grabar64.sh [CARPETA] - Hispa-64, grabar CD, DVD y
# Blu-ray (docs/64/HISPA-64.md, sección 78): las pruebas.
#   1. En Linux (programas/grabar/pruebas_grabar.sh, con ASan y UBSan): la
#      lógica MMC contra la grabadora de mentira (MGRABAR), el servicio GRABAD
#      con el núcleo de mentira, la orden GRABAR y la ventana GRABADISCO.
#   2. En QEMU (el lector de QEMU, ide-cd en la AHCI del q35: solo lee; QEMU
#      no graba): el núcleo ve el lector ATAPI (IDENTIFY PACKET DEVICE), GRABAD
#      arranca, deja de ser administrador y cuenta lo que es la unidad (GET
#      CONFIGURATION) y el disco; la regla del núcleo (sin permiso, una orden
#      de cambiar el disco no pasa; otro programa no manda paquetes ni se hace
#      el servicio); GRABAR: INFO, LISTA y COPIAR de un disco con Joliet,
#      COMPROBAR (todo el disco leído por DMA, con su SHA-256 igual que el de
#      la imagen en el anfitrión), IMAGEN en un disco que no se graba (lo
#      dice y no lo toca), SACAR y METER la bandeja; sin disco; MGRABAR con
#      musl dentro de Hispa-64; con 4 procesadores y con 1.
# Lanza QEMU con setsid y lo para solo por su grupo. Acaba con
# «== GRABAR: N bien, M mal ==». SOLO_LINUX=1: solo lo de Linux. NUCLEO=
# HISPA64.BIN ya hecho (con su HISPA64.SIM al lado).
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:-/tmp/hispa64-grabar}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
P=$AQUI/programas/grabar
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
echo "== Hispa-64: grabar discos =="
# ---- 1. en Linux ---- (SOLO_QEMU=1: no)
if [ "${SOLO_QEMU:-0}" != 1 ]; then
nice "$P/pruebas_grabar.sh" "$T/linux" > "$T/linux.txt" 2>&1
grep -E '^  (bien|MAL):' "$T/linux.txt" | sed 's/^  bien: /  bien: (Linux) /; s/^  MAL: /  MAL:  (Linux) /'
BIEN=$((BIEN + $(grep -c '^  bien: ' "$T/linux.txt"))); MAL=$((MAL + $(grep -c '^  MAL: ' "$T/linux.txt")))
fi
if [ "${SOLO_LINUX:-0}" = 1 ]; then echo "== GRABAR: $BIEN bien, $MAL mal =="; [ "$MAL" = 0 ]; exit; fi

# ---- 2. en QEMU ----
Q=$T/qemu
rm -rf "$Q"; mkdir -p "$Q"
NUC=${NUCLEO:-$T/HISPA64.BIN}
if [ ! -f "$NUC" ]; then
  python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$Q/hispa64.asm" -I "$C/nucleo32" > /dev/null \
    && { echo "[map symbols $Q/hispa64.map]"; cat "$Q/hispa64.asm"; } > "$Q/m.asm" && nice nasm -f bin "$Q/m.asm" -o "$Q/HISPA64.BIN" \
    && python3 -I "$AQUI/simbolos.py" "$Q/hispa64.map" "$Q/HISPA64.SIM" && NUC=$Q/HISPA64.BIN
fi
SIM=$(dirname "$NUC")/HISPA64.SIM
[ -f "$NUC" ] && [ -f "$SIM" ] || { ko "(QEMU) no está el núcleo ($NUC)"; echo "== GRABAR: $BIEN bien, $MAL mal =="; exit 1; }
nice "$P/hazgrabar.sh" "$Q/prog" musl > "$Q/haz.txt" 2>&1
[ -f "$Q/prog/GRABAD" ] && [ -f "$Q/prog/GRABAR" ] || { ko "(QEMU) GRABAD y GRABAR no se compilan con musl: $(tail -2 "$Q/haz.txt" | paste -sd ' ')"; echo "== GRABAR: $BIEN bien, $MAL mal =="; exit 1; }
if grep -q "warning" "$Q/haz.txt"; then ko "(musl) avisos al compilar: $(grep -m3 warning "$Q/haz.txt" | paste -sd '|')"; else ok "(musl) GRABAD, GRABAR, GRABADISCO y MGRABAR se compilan para Hispa-64 sin avisos"; fi
python3 -I "$P/haz_isos.py" "$Q/isos" > /dev/null
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
KV="-cpu max"; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
SHA=$(sha256sum "$Q/isos/joliet.iso" | cut -c1-64)
cat > "$Q/RED.PRB" <<'PRB'
GRABAR INFO
GRABAR PRUEBA-NUCLEO
GRABAR LISTA /
GRABAR COPIAR /grande.bin /tmp/grande.bin
GRABAR COMPROBAR /joliet.iso
GRABAR IMAGEN /joliet.iso --si --espera-no
GRABAR BORRAR --si --espera-no
GRABAR SACAR
GRABAR INFO
GRABAR METER
GRABAR INFO
MGRABAR /
PRB
# una vuelta: NOMBRE CPUS «LO DEL LECTOR» (el disco) [PALABRAS de más para el núcleo]
vuelta() {
  local n=$1 cpus=$2 cd=$3 q
  # shellcheck disable=SC2086
  (cd "$Q" && exec setsid timeout 600 qemu-system-x86_64 $KV -kernel "$NUC" \
    -initrd "$SIM,$Q/RED.PRB,$Q/prog/GRABAD,$Q/prog/GRABAR,$Q/prog/MGRABAR,$Q/isos/joliet.iso,$Q/isos/iso9660.iso,$Q/isos/udf.iso" \
    -append "apagar sinmusl grabar${4:+ $4}" -display none -serial file:"$Q/$n.txt" -monitor none $DBG -no-reboot -m 1024 -machine q35 -smp $cpus -rtc base=utc -nic none \
    $cd) > "$Q/$n.qemu.txt" 2>&1 &
  q=$!; GRUPOS="$GRUPOS $q"
  wait "$q"; COD=$?
  serie "$Q/$n.txt" > "$Q/$n.serie.txt"
}
mira() {   # NOMBRE DESCRIPCIÓN PATRÓN (en la consola)
  if grep -q -- "$3" "$Q/$1.serie.txt"; then ok "(QEMU, $1) $2"; else ko "(QEMU, $1) $2: no sale «$3»"; fi
}
for cpus in 4 1; do
  n=cd$cpus
  vuelta $n $cpus "-drive file=$Q/isos/joliet.iso,media=cdrom,if=none,id=cd0,readonly=on -device ide-cd,drive=cd0,bus=ide.2"
  mira $n "el núcleo ve el lector (IDENTIFY PACKET DEVICE)" "un lector o grabadora de CD/DVD/BD (ATAPI): «QEMU DVD-ROM"
  mira $n "GRABAD arranca y deja de ser administrador" "GRABAD: listo, en «\\\\0hispa-grabar», con el usuario 65534"
  mira $n "GRABAD cuenta lo que es la unidad (GET CONFIGURATION)" "GRABAD: GET CONFIGURATION: .* rasgos; los perfiles: .*CD-ROM"
  mira $n "GRABAD cuenta el disco" "GRABAD: el disco: .*grabado y cerrado.*volumen «PRUEBA_JOL»"
  mira $n "la regla del núcleo: sin permiso, una orden de cambiar el disco no pasa" "una orden de cambiar el disco no pasa: bien"
  mira $n "otro programa no manda paquetes ni se hace el servicio" "GRABAR PRUEBA-NUCLEO: un paquete de otro programa: -1; hacerse el servicio: -16; bien"
  mira $n "GRABAR INFO: la unidad (no graba nada)" "Graba: nada."
  mira $n "GRABAR LISTA /: el disco con Joliet" "El disco: ISO 9660 con Joliet, «PRUEBA_JOL»"
  mira $n "GRABAR LISTA: los nombres largos con ñ de Joliet" "\[carpeta\]     Carpeta con ñ"
  mira $n "GRABAR COPIAR (1 MB, leído por DMA)" "Copiado: «/grande.bin» (1048576 octetos)"
  mira $n "GRABAR COMPROBAR: el disco entero leído es igual que la imagen" "GRABAR: COMPROBADO: IGUAL"
  mira $n "y su SHA-256 es el de la imagen en el anfitrión" "SHA-256: $SHA"
  mira $n "GRABAR IMAGEN en un disco de solo leer: lo dice y no lo toca" "GRABAR: NO: El disco es un"
  mira $n "GRABAR BORRAR: no es regrabable" "no se puede borrar (solo se borran los regrabables"
  mira $n "GRABAR SACAR: la bandeja fuera" "GRABAR: SACAR bien"
  mira $n "y entonces INFO dice que no hay disco (QEMU no dice «bandeja abierta»)" "El disco: no hay disco."
  mira $n "GRABAR METER: dentro otra vez, con el disco" "GRABAR: METER bien"
  mira $n "MGRABAR dentro de Hispa-64 (musl)" "MGRABAR: [0-9]* bien, 0 mal"
  if grep -q "Grabadora: con permiso para grabar" "$Q/$n.serie.txt"; then ko "(QEMU, $n) se ha dado permiso de grabar sin pedirlo"; else ok "(QEMU, $n) nadie ha tenido permiso de grabar (ni hacía falta)"; fi
  if [ "$COD" = 85 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" "$Q/$n.serie.txt" && ! grep -q "MAL:" "$Q/$n.serie.txt"; then ok "(QEMU, $n) el arranque, entero, en orden (código 85)"
  else ko "(QEMU, $n) el arranque acaba con el código $COD: $(grep -E 'MAL|parado|Hispa-64 etapa' "$Q/$n.serie.txt" | head -4 | cut -c1-200 | paste -sd '|')"; fi
done
# sin disco
vuelta sindisco 2 "-drive media=cdrom,if=none,id=cd0 -device ide-cd,drive=cd0,bus=ide.2"
mira sindisco "sin disco: el servicio lo dice" "GRABAD: el disco: sin disco"
mira sindisco "sin disco: GRABAR lo dice" "El disco: no hay disco."
# sin lector: nada de esto
vuelta sinlector 2 "-nodefaults"   # (sin -nodefaults, el q35 trae su lector)
if grep -q "Grabadora: se arranca el servicio" "$Q/sinlector.serie.txt"; then ko "(QEMU, sinlector) sin lector se arranca GRABAD"; else ok "(QEMU, sinlector) sin lector no se arranca GRABAD"; fi
mira sinlector "sin lector: GRABAR dice que no hay servicio" "GRABAR: MAL: sin servicio"
# [h64-tty-cerrojo] (docs/64/HISPA-64.md, sección 86) lo que escribe un
# programa y la línea del núcleo (tty_escribe), con el disco de la primera vuelta:
CDJ="-drive file=$Q/isos/joliet.iso,media=cdrom,if=none,id=cd0,readonly=on -device ide-cd,drive=cd0,bus=ide.2"
consola_dice() { grep -m1 "^Consola: [0-9]* veces lo de un programa" "$Q/$1.serie.txt"; }
cifra() { consola_dice "$1" | grep -o "$2" | grep -o "[0-9]*" | head -1; }
#  - «prueba=lineabaja», 1 procesador: un hilo del núcleo de prioridad baja
#    toma la línea 20 ms cada vez; el programa que escribe le quita el
#    procesador a mitad. Ceder no le deja correr (es de menos prioridad):
#    se duerme 1 ms, el otro la suelta, y nada sale sin la línea
vuelta lbaja 1 "$CDJ" "prueba=lineabaja"
s=$(cifra lbaja "^Consola: [0-9]* veces"); d=$(cifra lbaja "; [0-9]* veces ha dormido")
if [ "$COD" = 85 ] && [ "${s:-x}" = 0 ] && [ "$(grep -c "Graba: nada\." "$Q/lbaja.serie.txt")" = 3 ]; then
  ok "(QEMU, 1 procesador, prueba=lineabaja) con la línea del núcleo en manos de un hilo de prioridad baja sin procesador, lo de los programas la espera (duerme 1 ms para dejarle paso: $d veces) y nada sale sin ella"
else ko "(QEMU, prueba=lineabaja) código $COD: $(consola_dice lbaja | cut -c1-250)"; fi
#  - «prueba=lineatomada», 4 procesadores: la línea queda tomada para
#    siempre; la primera escritura la espera 100 ms, y las demás, 2 ms
vuelta ltomada 4 "$CDJ" "prueba=lineatomada"
s=$(cifra ltomada "^Consola: [0-9]* veces"); m=$(cifra ltomada "; [0-9]* veces con la línea dada por muerta")
if [ "$COD" = 85 ] && [ "${s:-0}" -ge 1 ] && [ "${s:-9}" -le 3 ] && [ "${m:-0}" -ge 20 ]; then
  ok "(QEMU, 4 procesadores, prueba=lineatomada) con la línea del núcleo tomada para siempre, solo se esperan los 100 ms $s veces; las otras $m escrituras, 2 ms cada una, y el arranque acaba en orden (código 85)"
else ko "(QEMU, prueba=lineatomada) código $COD: $(consola_dice ltomada | cut -c1-250)"; fi
para_grupos
echo "== GRABAR: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
