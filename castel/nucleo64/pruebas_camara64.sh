#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_camara64.sh [CARPETA] - Hispa-64, la cámara, primer paso
# (Estudios/SOMA-aprovechar.md): las pruebas de la lógica de las cámaras USB
# (UVC: programas/camara/uvc.c, nuestra).
#   1. En Linux (hazcamara.sh asan, con ASan y UBSan): se compila sin avisos
#      (-Wall -Wextra -Wconversion); MCAMARA logica (la cámara de mentira
#      entera: el descriptor, la elección, el trato, 12 tramas MJPEG sin
#      tablas en paquetes, YUY2), MCAMARA hostil (la cámara que miente:
#      600.000 entradas estropeadas), vuelca y lista, sin que ASan ni UBSan
#      digan nada.
#   2. En QEMU (q35, KVM si lo hay, multiboot, con NUCLEO=HISPA64.BIN o el
#      de CARPETA/HISPA64.BIN), con 1 y con 4 procesadores: lo mismo, con
#      musl, dentro de Hispa-64; y el arranque entero en orden.
# No hay cámara en QEMU: lo de la cámara de verdad (el envío isócrono del
# xHCI y el servicio) es el paso siguiente y se prueba en el taller.
# Lanza QEMU con setsid y lo para solo por su grupo (kill -- -PGID). Acaba
# con «== CÁMARA: N bien, M mal ==».
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:-/tmp/hispa64-camara}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=${BIEN:-0}; MAL=${MAL:-0}
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
P=$AQUI/programas/camara
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
B1="^MCAMARA logica: todo bien"
B2="^MCAMARA hostil: todo bien"

echo "== Hispa-64: la cámara (la lógica UVC) =="
# ---- 1. en Linux ----
A=$T/anf
rm -rf "$A"; mkdir -p "$A"
if nice "$P/hazcamara.sh" "$A/bin" asan > "$A/haz.txt" 2>&1; then
  if grep -q "warning" "$A/haz.txt"; then ko "avisos al compilar: $(grep -m3 warning "$A/haz.txt" | paste -sd '|')"
  else ok "uvc.c y MCAMARA se compilan en Linux sin avisos (-Wall -Wextra -Wconversion, ASan y UBSan)"; fi
else ko "no se compilan en Linux: $(grep -m3 error "$A/haz.txt" | paste -sd '|')"; fi
export ASAN_OPTIONS=detect_leaks=1
asan() { grep -m1 "Sanitizer\|runtime error" "$1"; }
una() {   # NOMBRE PATRÓN ORDEN...
  local n=$1 pat=$2; shift 2
  timeout 300 "$@" > "$A/$n.txt" 2>&1; local c=$?
  if [ $c = 0 ] && grep -q "$pat" "$A/$n.txt" && [ -z "$(asan "$A/$n.txt")" ]; then ok "(Linux) $(grep -m1 "$pat" "$A/$n.txt" | cut -c1-300)"
  else ko "(Linux) $n (código $c): $(grep -E 'MAL|Sanitizer|runtime' "$A/$n.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
}
una logica "$B1" "$A/bin/MCAMARA" logica
una vuelca "^MCAMARA vuelca: todo bien (503 octetos)$" "$A/bin/MCAMARA" vuelca "$A/camara.bin"
una lista "^  Hispa-64 elegiría: MJPEG a 640 x 480, 30 por segundo$" "$A/bin/MCAMARA" lista "$A/camara.bin"
una hostil "$B2" "$A/bin/MCAMARA" hostil
# un archivo que no es de una cámara: lo dice y no se cae
head -c 300 /dev/urandom > "$A/ruido.bin"
timeout 60 "$A/bin/MCAMARA" lista "$A/ruido.bin" > "$A/ruido.txt" 2>&1; c=$?
if [ $c = 1 ] && grep -q "no es una cámara" "$A/ruido.txt" && [ -z "$(asan "$A/ruido.txt")" ]; then ok "(Linux) MCAMARA lista con un archivo cualquiera: «no es una cámara», sin caerse"
else ko "(Linux) MCAMARA lista con ruido (código $c): $(head -2 "$A/ruido.txt" | cut -c1-200 | paste -sd '|')"; fi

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
[ -f "$NUC" ] && [ -f "$SIM" ] || { ko "(QEMU) no está el núcleo ($NUC)"; echo "== CÁMARA: $BIEN bien, $MAL mal =="; exit 1; }
nice "$P/hazcamara.sh" "$Q/prog" musl > "$Q/haz.txt" 2>&1
[ -f "$Q/prog/MCAMARA" ] || { ko "(QEMU) MCAMARA no se compila con musl: $(tail -2 "$Q/haz.txt" | paste -sd ' ')"; echo "== CÁMARA: $BIEN bien, $MAL mal =="; exit 1; }
if grep -q "warning" "$Q/haz.txt"; then ko "(musl) avisos al compilar: $(grep -m3 warning "$Q/haz.txt" | paste -sd '|')"; else ok "uvc.c y MCAMARA se compilan con musl para Hispa-64 sin avisos"; fi
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
KV="-cpu max"; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
cat > "$Q/RED.PRB" <<'PRB'
MCAMARA logica
MCAMARA hostil
PRB
for cpus in 4 1; do
  rm -f "$Q/s$cpus.txt"
  # shellcheck disable=SC2086
  (cd "$Q" && exec setsid timeout 900 qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/RED.PRB,$Q/prog/MCAMARA" -append "apagar sinmusl" \
    -display none -serial file:"$Q/s$cpus.txt" -monitor none $DBG -no-reboot -m 1024 -machine q35 -smp $cpus -rtc base=utc -nic none) > /dev/null 2>&1 &
  q=$!; GRUPOS="$GRUPOS $q"
  wait "$q"; c=$?
  v=$(serie "$Q/s$cpus.txt")
  n=1
  for pat in "$B1" "$B2"; do
    if grep -q "$pat" <<< "$v"; then ok "(QEMU, $cpus procesador(es)) $(grep -m1 "$pat" <<< "$v" | cut -c1-300)"
    else ko "(QEMU, $cpus procesador(es)) la prueba $n no dice lo que debe: $(grep -E '^MAL|^MCAMARA|parado|Programa' <<< "$v" | head -5 | cut -c1-200 | paste -sd '|')"; fi
    n=$((n + 1))
  done
  if [ $c = 85 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v" && ! grep -q "MAL:" <<< "$v"; then ok "(QEMU, $cpus procesador(es)) el arranque, entero, en orden (código 85)"
  else ko "(QEMU, $cpus procesador(es)) el arranque acaba con el código $c: $(grep -E 'MAL|parado|Hispa-64 etapa' <<< "$v" | head -4 | cut -c1-200 | paste -sd '|')"; fi
done
para_grupos
echo "== CÁMARA: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
