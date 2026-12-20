#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_termo64.sh [CARPETA] - Hispa-64, tanda 8 (h64-termo,
# docs/64/HISPA-64.md, sección 54): las pruebas del Termómetro 64.
#   1. En Linux (haztermo.sh asan, con ASan y UBSan): se compila sin avisos;
#      MTERMO simula, memoria (sin fallos; y con uno de mentira, el
#      diagnóstico) y carga; TERMO con la ventana de mentira y un guion, las
#      ocho pestañas en claro y en oscuro (las capturas) y la prueba de
#      esfuerzo entera (reposo, carga, la parada de seguridad o el final,
#      enfriar y el veredicto); TERMO --informe. [termo-64, fase 1] MTERMO
#      lectura (la prueba de lectura de los discos con un lector de guion: el
#      disco sano, el del MSI GT80, los trozos que no se leen...), «Probar la
#      lectura» en la pestaña Discos y TERMO --informe --lectura.
#   2. En QEMU (q35, KVM si lo hay, multiboot, con NUCLEO=HISPA64.BIN o el
#      de CARPETA/HISPA64.BIN), con un disco SATA y un NVMe: MTERMO nucleo
#      (/dev/termo, /dev/cpu/N/msr de solo leer y solo uid 0, la lista
#      cerrada, la excepción 13 recogida, cada procesador en el suyo, 1.000
#      lecturas, SMART y la salud del NVMe, lo que no es de leer, el SMN y el
#      PCI de la lista, y como uid 1000), MTERMO sensores (los dos discos
#      leídos), memoria y carga, con 1 y con 4 procesadores; y el arranque
#      entero en orden. [termo-64, fase 1] MTERMO lectura y MTERMO lee 2 (la
#      prueba de lectura de verdad, con la llamada 602, en el SATA y el NVMe).
# Lanza QEMU con setsid y lo para solo por su grupo (kill -- -PGID). Acaba
# con «== TERMÓMETRO: N bien, M mal ==».
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
R=$(dirname "$C")
T=${1:-/tmp/hispa64-termo}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=${BIEN:-0}; MAL=${MAL:-0}
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
P=$AQUI/programas/termo
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT

echo "== Hispa-64: el Termómetro 64 =="
# ---- 1. en Linux ----
A=$T/anf
rm -rf "$A"; mkdir -p "$A"
if nice "$P/haztermo.sh" "$A/bin" asan > "$A/haz.txt" 2>&1; then
  if grep -q "warning" "$A/haz.txt"; then ko "avisos al compilar: $(grep -m3 warning "$A/haz.txt" | paste -sd '|')"
  else ok "TERMO y MTERMO se compilan en Linux sin avisos (-Wall -Wextra, ASan y UBSan)"; fi
else ko "no se compilan en Linux: $(grep -m3 error "$A/haz.txt" | paste -sd '|')"; fi
export ASAN_OPTIONS=detect_leaks=0
asan() { grep -m1 "Sanitizer\|runtime error" "$1"; }
for q in simula memoria carga lectura; do
  "$A/bin/MTERMO" $q > "$A/m-$q.txt" 2>&1
  if grep -q "^MTERMO $q: todo bien" "$A/m-$q.txt" && [ -z "$(asan "$A/m-$q.txt")" ]; then ok "(Linux) $(grep "^MTERMO $q: todo bien" "$A/m-$q.txt" | cut -c1-300)"
  else ko "(Linux) MTERMO $q: $(grep -E 'MAL|Sanitizer|runtime' "$A/m-$q.txt" | head -3 | paste -sd '|')"; fi
done
# la ventana de mentira, con un guion: las ocho pestañas, en claro y en oscuro
export OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf
for tema in claro oscuro; do
  W=$A/$tema; mkdir -p "$W/cap" "$W/cfg"
  { echo "pasa 1"; echo "pasa 1"
    for n in resumen procesador grafica discos bateria memoria esfuerzo historial; do echo "pasa 1"; echo "captura $n"; echo "tecla ctrl-tab"; done; } > "$W/guion.txt"
  (cd "$W" && OFI_GUION=guion.txt OFI_CARPETA=$W/cfg OFI_CAPTURAS=$W/cap HOME=$W timeout 120 "$A/bin/TERMO" --simula --$tema > "$W/log.txt" 2>&1)
  n=$(ls "$W"/cap/*.ppm 2> /dev/null | wc -l)
  if [ "$n" = 8 ] && grep -q "^termo: lista (" "$W/log.txt" && grep -q "^termo: pestaña Historial$" "$W/log.txt" && [ -z "$(asan "$W/log.txt")" ]; then
    for f in "$W"/cap/*.ppm; do convert "$f" "${f%.ppm}.png" 2> /dev/null && rm -f "$f"; done
    ok "(Linux) TERMO en $tema: las 8 pestañas pintadas ($(grep -m1 '^termo: lista' "$W/log.txt" | cut -c1-160)); capturas en $W/cap"
  else ko "(Linux) TERMO en $tema: $n capturas; $(grep -E 'Sanitizer|runtime|MAL' "$W/log.txt" | head -2 | paste -sd '|')"; fi
done
# la prueba de esfuerzo entera (simulada: sube, se para por seguridad o al acabar, se enfría, el veredicto)
W=$A/esfuerzo; mkdir -p "$W/cap" "$W/cfg"
{ echo "pasa 1"; for i in 1 2 3 4 5 6; do echo "tecla ctrl-tab"; done; echo "pasa 1"; echo "clic 80 75"
  for i in $(seq 1 40); do echo "pasa 1"; done; echo "captura carga"; for i in $(seq 1 220); do echo "pasa 1"; done; echo "captura hecha"; } > "$W/guion.txt"
(cd "$W" && OFI_GUION=guion.txt OFI_CARPETA=$W/cfg OFI_CAPTURAS=$W/cap HOME=$W timeout 300 "$A/bin/TERMO" --simula > "$W/log.txt" 2>&1)
if grep -q "^termo: calentar: empieza (60 s de carga)$" "$W/log.txt" && grep -q "^termo: calentar: la carga para" "$W/log.txt" \
   && grep -q "^termo: calentar: acabada: .*Medido con «Procesador (el más caliente)»: subió de" "$W/log.txt" && [ -z "$(asan "$W/log.txt")" ]; then
  ok "(Linux) Calentar 1 minuto (simulado): reposo, carga, enfriar y el veredicto: «$(grep -m1 '^termo: calentar: acabada' "$W/log.txt" | cut -c27-200)…»"
else ko "(Linux) Calentar: $(grep -E '^termo: calentar|Sanitizer|runtime' "$W/log.txt" | head -4 | paste -sd '|')"; fi
# el informe, sin ventana
(cd "$A" && HOME=$A OFI_CARPETA=$A/cfgi timeout 60 "$A/bin/TERMO" --simula --informe="$A/INFORME.TXT" > "$A/informe.log" 2>&1)
if grep -q "^INFORME DEL TERMÓMETRO DE HISPA-64 (SIMULADO)" "$A/INFORME.TXT" 2> /dev/null && grep -q "^PROCESADOR" "$A/INFORME.TXT" && grep -q "^DISCOS" "$A/INFORME.TXT" \
   && grep -q "^BATERÍA" "$A/INFORME.TXT" && grep -q "Salud 87 %" "$A/INFORME.TXT"; then
  ok "(Linux) TERMO --informe: $(wc -l < "$A/INFORME.TXT") líneas (procesador, gráfica, discos, batería, memoria, esfuerzo)"
else ko "(Linux) TERMO --informe: $(head -3 "$A/INFORME.TXT" 2> /dev/null | paste -sd '|') $(cat "$A/informe.log" | head -2)"; fi

# [termo-64, fase 1] «Probar la lectura» en la pestaña Discos (simulado: el lector de mentira) y el informe con ella
W=$A/lectura; mkdir -p "$W/cap" "$W/cfg"
{ echo "pasa 1"; for i in $(seq 1 12); do echo "pasa 1"; done; echo "captura discos-leidos"; } > "$W/guion.txt"
(cd "$W" && OFI_GUION=guion.txt OFI_CARPETA=$W/cfg OFI_CAPTURAS=$W/cap HOME=$W timeout 120 "$A/bin/TERMO" --simula --discos --lectura-ya > "$W/log.txt" 2>&1)
if grep -q "^termo: lectura: empieza (1 discos)$" "$W/log.txt" && grep -q "^termo: lectura: Hecho: 1 disco leído, sin errores ni atascos.$" "$W/log.txt" \
   && grep -q "^termo: lectura: nvme0: .*: BIEN; 8192 lecturas, 0 errores, 0 reintentos, 0 atascos, cortada 0$" "$W/log.txt" && [ -f "$W/cap/discos-leidos.ppm" ] && [ -z "$(asan "$W/log.txt")" ]; then
  convert "$W/cap/discos-leidos.ppm" "$W/cap/discos-leidos.png" 2> /dev/null && rm -f "$W/cap/discos-leidos.ppm"
  ok "(Linux) Discos, «Probar la lectura» (simulado): $(grep -m1 '^termo: lectura: nvme0' "$W/log.txt" | cut -c17-200); captura en $W/cap"
else ko "(Linux) Discos, «Probar la lectura»: $(grep -E '^termo: lectura|Sanitizer|runtime' "$W/log.txt" | head -4 | paste -sd '|')"; fi
(cd "$A" && HOME=$A OFI_CARPETA=$A/cfgl timeout 120 "$A/bin/TERMO" --simula --informe="$A/INFORME-L.TXT" --lectura > "$A/informe-l.log" 2>&1)
if grep -q "Prueba de lectura: 256 MB repartidos por todo el disco a .* MB/s y 256 MB seguidos a .* MB/s" "$A/INFORME-L.TXT" 2> /dev/null \
   && grep -q "RESULTADO DE LOS DISCOS: nada raro" "$A/INFORME-L.TXT" && grep -q "se lee entero sin errores ni atascos" "$A/INFORME-L.TXT" \
   && grep -q "La prueba de lectura no se ha hecho en esta sesión" "$A/INFORME.TXT" && [ -z "$(asan "$A/informe-l.log")" ]; then
  ok "(Linux) TERMO --informe --lectura: «$(grep -m1 'Prueba de lectura' "$A/INFORME-L.TXT" | tr -d '\r' | cut -c5-150)…»; sin --lectura, dice que no se ha hecho"
else ko "(Linux) TERMO --informe --lectura: $(grep -m2 -E 'lectura|RESULTADO' "$A/INFORME-L.TXT" 2> /dev/null | tr -d '\r' | paste -sd '|') $(head -2 "$A/informe-l.log")"; fi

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
[ -f "$NUC" ] && [ -f "$SIM" ] || { ko "(QEMU) no está el núcleo ($NUC)"; echo "== TERMÓMETRO: $BIEN bien, $MAL mal =="; exit 1; }
nice "$P/haztermo.sh" "$Q/prog" musl > "$Q/haz.txt" 2>&1
[ -f "$Q/prog/MTERMO" ] || { ko "(QEMU) MTERMO no se compila con musl: $(tail -2 "$Q/haz.txt" | paste -sd ' ')"; echo "== TERMÓMETRO: $BIEN bien, $MAL mal =="; exit 1; }
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
KV="-cpu max"; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
truncate -s 64M "$Q/sata.img"; truncate -s 64M "$Q/nvme.img"
cat > "$Q/RED.PRB" <<'PRB'
MTERMO nucleo 1 1
MTERMO sensores 2
MTERMO memoria
MTERMO carga
MTERMO lectura
MTERMO lee 2
PRB
for cpus in 4 1; do
  rm -f "$Q/s$cpus.txt"
  # shellcheck disable=SC2086
  (cd "$Q" && exec setsid timeout 600 qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/RED.PRB,$Q/prog/MTERMO" -append "apagar sinmusl" \
    -display none -serial file:"$Q/s$cpus.txt" -monitor none $DBG -no-reboot -m 1024 -machine q35 -smp $cpus -rtc base=utc -nic none \
    -drive file="$Q/sata.img",format=raw,if=none,id=s0 -device ide-hd,drive=s0,bus=ide.0,model=TERMO-SATA \
    -drive file="$Q/nvme.img",format=raw,if=none,id=n0 -device nvme,drive=n0,serial=TERMO1) > /dev/null 2>&1 &
  q=$!; GRUPOS="$GRUPOS $q"
  wait "$q"; c=$?
  v=$(serie "$Q/s$cpus.txt")
  for t in nucleo sensores memoria carga lectura lee; do
    if grep -q "^MTERMO $t: todo bien" <<< "$v"; then ok "(QEMU, $cpus procesador(es)) $(grep -m1 "^MTERMO $t: todo bien" <<< "$v" | cut -c1-700)"
    else ko "(QEMU, $cpus procesador(es)) MTERMO $t: $(grep -E '^MAL|^MTERMO|parado|Programa' <<< "$v" | head -5 | cut -c1-200 | paste -sd '|')"; fi
  done
  if [ $c = 85 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v" && ! grep -v "^MTERMO memoria: todo bien" <<< "$v" | grep -q "MAL:"; then ok "(QEMU, $cpus procesador(es)) el arranque, entero, en orden (código 85): el núcleo no se para con la excepción 13 recogida"
  else ko "(QEMU, $cpus procesador(es)) el arranque acaba con el código $c: $(grep -E 'MAL|parado|Hispa-64 etapa' <<< "$v" | grep -v '^MTERMO memoria: todo bien' | head -4 | cut -c1-200 | paste -sd '|')"; fi
done
para_grupos
echo "== TERMÓMETRO: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
