#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/terminal/pruebas_terminal.sh [CARPETA] - h64-terminal
# (docs/64/HISPA-64.md, «El Terminal» y «Las notificaciones») en el
# anfitrión (Linux, con ASan y UBSan; anfitrion.sh):
#   1. el emulador y los colores (vt64_prueba: lo guardado, envolver, la
#      otra pantalla, el tamaño, SGR, UTF-8, las preguntas, las teclas, el
#      pegado, el ratón; el contraste de las WCAG de los 16 de cada tema);
#   2. las terminales virtuales de Linux con MPTY (lo mismo que en Hispa-64,
#      menos lo de editar con las flechas, que es de Hispa-64);
#   3. el TERMINAL con la ventana de mentira (oficina/comun/so_anfitrion.c y
#      su guion) y ORDENES de verdad en una terminal virtual de Linux, en
#      claro y en oscuro: escribir con ñ, buscar («N de M»), elegir con doble
#      clic y copiar (Ctrl+Mayús+C), pegar (Ctrl+Mayús+V), otra pestaña y
#      cerrarla, la letra más grande (Ctrl++), otro tamaño de ventana, la
#      rueda; las capturas, comprobadas por los puntos del fondo de cada tema;
#   4. las notificaciones (avisos_prueba: avisa.c y avisos.c por el socket
#      de verdad, los botones y su respuesta, la lista de hoy), con sus
#      dibujos en claro y en oscuro.
# Deja las capturas en CARPETA/cap (PPM y PNG). Dice «bien»/«MAL» de cada
# cosa y acaba con «== el Terminal en el anfitrión: N bien, M mal». Sin «make -j».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
T=${1:-$(mktemp -d)}
mkdir -p "$T/cap" "$T/casa"
PZ="python3 -I $RAIZ/castel/nucleo64/pantallazo.py"
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
echo "== el Terminal en el anfitrión (ASan y UBSan) =="
if ! nice bash "$AQUI/anfitrion.sh" "$T/terminal" asan > "$T/anf.txt" 2>&1; then
  ko "no se compila: $(grep -m3 'error' "$T/anf.txt" | paste -sd '|')"; echo "== el Terminal en el anfitrión: $nok bien, $fail mal"; exit 1
fi
if grep -q "warning" "$T/anf.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/anf.txt" | paste -sd '|')"; else ok "TERMINAL, vt64_prueba y avisos_prueba se compilan sin avisos (-Wall -Wextra)"; fi
# ---- 1. el emulador ----
"$T/vt64_prueba" > "$T/vt64.txt" 2>&1
if grep -q "^vt64: [0-9]* bien, 0 mal$" "$T/vt64.txt"; then ok "el emulador (vt64_prueba): $(tail -1 "$T/vt64.txt" | sed 's/^vt64: //'); $(grep -o 'el tema claro.*' "$T/vt64.txt" | cut -c1-90)…; $(grep -o 'el tema oscuro.*' "$T/vt64.txt" | cut -c1-95)…"
else ko "el emulador: $(grep 'MAL' "$T/vt64.txt" | head -3 | paste -sd '|')"; fi
# ---- 2. las terminales virtuales de Linux ----
if gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -Wall -o "$T/mpty" "$AQUI/../musl/mpty.c" 2> "$T/mpty-c.txt" && (cd "$T" && timeout 120 ./mpty > mpty.txt 2>&1) \
   && grep -q "^MPTY: todo bien (" "$T/mpty.txt"; then
  ok "MPTY en Linux: $(grep -o 'todo bien ([0-9]* pruebas)' "$T/mpty.txt") (lo mismo que pide a Hispa-64)"
else ko "MPTY en Linux: $(grep 'MAL' "$T/mpty.txt" 2> /dev/null | head -3 | paste -sd '|') $(head -2 "$T/mpty-c.txt" | paste -sd ' ')"; fi
# ---- 3. el TERMINAL ----
gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none \
    -fno-asynchronous-unwind-tables -o "$T/ORDENES" "$AQUI/../ordenes.c" 2> /dev/null
guion() {   # TEMA
  cat <<EOF
escribe eco Hola, ñandú y pingüino: áéíóú ÁÉÍÓÚ ¿¡€! @ \\ #
tecla ret
escribe ayuda
tecla ret
captura terminal-$1-1
tecla mayus-ctrl-f
escribe orden
captura terminal-$1-busca
tecla esc
doble 75 106
tecla mayus-ctrl-c
tecla mayus-ctrl-v
tecla mayus-ctrl-t
escribe ver
tecla ret
tecla ctrl-+
captura terminal-$1-2
tecla mayus-ctrl-w
tamano 700 400
rueda 3 300 200
captura terminal-$1-3
cerrar
EOF
}
for tema in claro oscuro; do
  rm -rf "$T/casa/.config"
  guion $tema > "$T/guion-$tema.txt"
  ( cd "$T" && HOME="$T/casa" OFI_TEMA=$tema OFI_GUION="$T/guion-$tema.txt" OFI_CAPTURAS="$T/cap" TERMINAL_CALMA=300 TERMINAL_NO_CIERRA=1 \
    TERMINAL_ORDENES="$T/ORDENES" timeout 120 ./terminal > "$T/t-$tema.txt" 2>&1 )
  r=$?
  s="$T/t-$tema.txt"
  if [ $r = 0 ] && grep -q "^terminal: lista (.*tema $tema)" "$s" && ! grep -q "ERROR: AddressSanitizer\|runtime error" "$s"; then
    ok "($tema) $(grep -m1 '^terminal: lista (' "$s" | sed 's/^terminal: //'); acaba bien, sin avisos de ASan ni UBSan"
  else ko "($tema) el Terminal no va: código $r; $(grep -E 'terminal:|ERROR|runtime error' "$s" | head -4 | paste -sd '|')"; fi
  if grep -q "^terminal: buscar «orden»: [0-9]* de [0-9]*$" "$s"; then ok "($tema) buscar: $(grep '^terminal: buscar «orden»' "$s" | tail -1 | sed 's/^terminal: //')"
  else ko "($tema) buscar: $(grep '^terminal: buscar' "$s" | tail -2 | paste -sd '|')"; fi
  if grep -q "^terminal: elegido: de la línea" "$s" && grep -q "^terminal: copiado: [1-9][0-9]* octetos$" "$s" && grep -q "^terminal: pegado: [1-9][0-9]* octetos$" "$s"; then
    ok "($tema) elegir con doble clic, copiar y pegar ($(grep -m1 '^terminal: copiado' "$s" | sed 's/^terminal: //'))"
  else ko "($tema) elegir, copiar o pegar: $(grep -E '^terminal: (elegido|copiado|pegado)' "$s" | paste -sd '|')"; fi
  if grep -q "^terminal: pestaña 2: las órdenes en /dev/pts/" "$s" && grep -q "^terminal: pestaña 2 cerrada (quedan 1)$" "$s"; then ok "($tema) otra pestaña (Ctrl+Mayús+T) y cerrarla (Ctrl+Mayús+W)"
  else ko "($tema) las pestañas: $(grep '^terminal: pestaña' "$s" | paste -sd '|')"; fi
  if grep -q "^terminal: letra 1[6-9] (la celda" "$s" && grep -q "^terminal: ventana de 700x400: [0-9]* columnas x [0-9]* filas$" "$s"; then
    ok "($tema) la letra más grande ($(grep -m1 '^terminal: letra' "$s" | sed 's/^terminal: //')) y otro tamaño ($(grep -m1 '^terminal: ventana de 700x400' "$s" | sed 's/^terminal: ventana de //'))"
  else ko "($tema) la letra o el tamaño: $(grep -E '^terminal: (letra|ventana)' "$s" | paste -sd '|')"; fi
  # las capturas: el fondo del tema (el claro, blanco; el oscuro, el suyo) y lo escrito
  f="$T/cap/terminal-$tema-1.ppm"
  if [ -f "$f" ]; then
    [ $tema = claro ] && fondo=FFFFFF || fondo=161A20
    n_f=$($PZ cuenta "$f" 6 60 700 300 $fondo)
    n_t=$($PZ oscuros "$f" 6 60 700 300)
    if [ "${n_f:-0}" -gt 100000 ]; then ok "($tema) la captura: el fondo del tema ($n_f puntos de #$fondo) y lo escrito ($n_t puntos oscuros)"
    else ko "($tema) la captura no tiene el fondo del tema: $n_f puntos de #$fondo"; fi
    for c in "$T"/cap/terminal-$tema-*.ppm; do convert "$c" "${c%.ppm}.png" 2> /dev/null; done
  else ko "($tema) sin la captura"; fi
done
# ---- 4. las notificaciones ----
mkdir -p "$T/cap"
( cd "$T" && timeout 60 ./avisos_prueba "$T/cap" > "$T/avisos.txt" 2>&1 )
if grep -q "^avisos: [0-9]* bien, 0 mal$" "$T/avisos.txt" && ! grep -q "ERROR: AddressSanitizer\|runtime error" "$T/avisos.txt"; then
  ok "las notificaciones (avisos_prueba): $(tail -1 "$T/avisos.txt" | sed 's/^avisos: //'): por el socket de verdad, los botones y su respuesta, la lista de hoy"
  for c in "$T"/cap/avisos-*.ppm; do convert "$c" "${c%.ppm}.png" 2> /dev/null; done
else ko "las notificaciones: $(grep -E 'MAL|ERROR|runtime' "$T/avisos.txt" | head -3 | paste -sd '|')"; fi
echo "== el Terminal en el anfitrión: $nok bien, $fail mal"
[ "$fail" = 0 ]
