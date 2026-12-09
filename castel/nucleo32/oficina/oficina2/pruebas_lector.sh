#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/pruebas_lector.sh [CARPETA]
# El Lector de PDF 2 (LECTOR) en el anfitrión, con ASan y UBSan: su PDF de
# prueba (un formulario de dos páginas con su índice, haz_prueba_pdf.py), y
# la ventana con guiones: los menús desplegables y la barra de herramientas
# de la cara clásica (pruebas_menus.sh): abrirlos con el ratón, con
# Alt+letra y con F10, pasar de uno a otro con las flechas, los grises (sin
# documento, todo menos «Abrir»), las marcas «» » (Ver), elegir con el
# teclado, «Acerca de» y «Salir»; buscar con el teclado español (ñ, \ y @);
# y las capturas a 1024×700 y 800×546. Dice «bien»/«MAL» y acaba con «N
# bien, M mal». Con LECTOR_HECHO=1, usa el que haya en CARPETA/bin. Sin
# «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
T=${1:-$(mktemp -d)}
mkdir -p "$T"; T=$(cd "$T" && pwd)
rm -rf "$T/cfg" "$T/w" "$T/cap" "$T/casa"
mkdir -p "$T/cap" "$T/w" "$T/casa"
B=$T/bin
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
echo "== El Lector de PDF en el anfitrión (ASan y UBSan) =="
if [ "${LECTOR_HECHO:-0}" != 1 ]; then
  if ! { mkdir -p "$B" && nice "$AQUI/hacer.sh" LECTOR "$B/LECTOR" asan; } > "$T/haz.txt" 2>&1; then
    ko "no se compila: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "== El Lector: $nok bien, $fail mal"; exit 1
  fi
  if grep "warning" "$T/haz.txt" | grep -q "lector\|formulario\|puente"; then ko "avisos al compilar: $(grep warning "$T/haz.txt" | grep -m3 'lector\|formulario\|puente' | paste -sd '|')"
  else ok "se compila sin avisos (-Wall -Wextra): $(tail -1 "$T/haz.txt")"; fi
fi
export OFI_CARPETA=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 HOME=$T/casa ASAN_OPTIONS=detect_leaks=0
P=$B/LECTOR
cd "$T/w" || exit 1
python3 -I "$AQUI/lector/haz_prueba_pdf.py" alta.pdf > /dev/null 2>&1 || { ko "haz_prueba_pdf.py no hace el PDF"; echo "== El Lector: $nok bien, $fail mal"; exit 1; }
# ---- 1. la ventana y dónde está cada cosa ----
: > g0.txt; OFI_GUION=g0.txt OFI_VENTANA=1024x700 "$P" alta.pdf > "$T/g0.txt" 2>&1
. "$AQUI/pruebas_menus.sh"
menus_lee "$T/g0.txt"
if grep -a -q "lector: abierto alta.pdf (2 páginas" "$T/g0.txt" && [ -n "$MY" ] && grep -a -q "lector: barra: " "$T/g0.txt" && [ -z "$(asan "$T/g0.txt")" ]; then
  ok "abre su PDF de prueba ($(grep -a -m1 -o '[0-9]* páginas[^)]*' "$T/g0.txt")) y dice dónde están sus menús y su barra"
else ko "la ventana: $(grep -a 'lector:' "$T/g0.txt" | head -3 | paste -sd '|')$(asan "$T/g0.txt")"; fi
# ---- 2. los menús ----
menus_prueba lector alta.pdf
# sin documento, en gris todo menos «Abrir»; con él, en «Ver» la marca «» Al
# ancho» y, elegida «La página entera» con el teclado, la marca en ella
printf 'tecla alt-a\nelige -1\n' > gm1.txt
OFI_GUION=gm1.txt OFI_VENTANA=1024x700 "$P" > "$T/gm1.txt" 2>&1
printf 'tecla alt-v\nelige 2\ntecla alt-v\nelige -1\nclic %s\nclic %s\ntecla alt-i\nelige 3\n' "$(barra 24)" "$(barra 23)" > gm2.txt
OFI_GUION=gm2.txt OFI_VENTANA=1024x700 "$P" alta.pdf > "$T/gm2.txt" 2>&1
g=$(grises "$T/gm1.txt" 1); o1=$(opciones "$T/gm2.txt" 1); o2=$(opciones "$T/gm2.txt" 2)
if [ "$g" = 0x5a ] && grep -q '» Al ancho de la ventana (Ctrl+0)|La página entera|' <<< "$o1" && grep -q 'Al ancho de la ventana (Ctrl+0)|» La página entera|' <<< "$o2" \
   && grep -a -q 'elegido «La página entera»' "$T/gm2.txt" && [ "$(grep -a 'lector: página' "$T/gm2.txt" | tail -3 | cut -d' ' -f3 | paste -sd ' ')" = "2 1 2" ] \
   && [ -z "$(asan "$T/gm1.txt")$(asan "$T/gm2.txt")" ]; then
  ok "sin documento, Archivo con todo en gris menos «Abrir» y «Salir» ($g); Alt+V «» Al ancho», elegir «La página entera» y verla marcada; ▶ y ◀ de la barra, y Ir > La última"
else ko "los grises y las marcas: grises «$g», Ver «$o1» y «$o2»; $(grep -a 'lector: página' "$T/gm2.txt" | paste -sd '|')$(asan "$T/gm1.txt")$(asan "$T/gm2.txt")"; fi
# ---- 3. buscar con el teclado español (Edición > Buscar) ----
{ orden 16; echo "escribe ñ\\@"; echo "captura buscar"; echo "tecla retro"; echo "tecla retro"; echo "tecla retro"; echo "escribe Nombre"; echo "tecla ret"; } > gm3.txt
OFI_GUION=gm3.txt OFI_VENTANA=1024x700 "$P" alta.pdf > "$T/gm3.txt" 2>&1
if grep -a -q 'elegido «Buscar... (Ctrl+B)»' "$T/gm3.txt" && grep -a -q 'lector: «Nombre»: [1-9]' "$T/gm3.txt" && [ -s "$T/cap/buscar.ppm" ] && [ -z "$(asan "$T/gm3.txt")" ]; then
  ok "Edición > Buscar: se escribe «ñ\\@» (la eñe, la barra inversa y la arroba, en la captura), se borra y «Nombre» se encuentra ($(grep -a -m1 -o 'lector: «Nombre»: [0-9]*' "$T/gm3.txt" | cut -d' ' -f3))"
else ko "buscar: $(grep -a 'elegido\|lector: «' "$T/gm3.txt" | head -3 | paste -sd '|')$(asan "$T/gm3.txt")"; fi
# ---- 4. las capturas ----
printf 'captura lector-1024\n' > g4.txt
OFI_GUION=g4.txt OFI_VENTANA=1024x700 "$P" alta.pdf > "$T/g4.txt" 2>&1
printf 'captura lector-800\n' > g5.txt
OFI_GUION=g5.txt OFI_VENTANA=800x546 "$P" alta.pdf > "$T/g5.txt" 2>&1
if [ -s "$T/cap/lector-1024.ppm" ] && [ -s "$T/cap/lector-800.ppm" ] && [ -z "$(asan "$T/g4.txt")$(asan "$T/g5.txt")" ]; then
  ok "las capturas: 1024×700 y 800×546 (en $T/cap)"
else ko "las capturas$(asan "$T/g4.txt")$(asan "$T/g5.txt")"; fi
echo "== El Lector: $nok bien, $fail mal"
[ $fail = 0 ]
