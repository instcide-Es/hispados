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
# ---- 5. (revisión 10/12/2026) los PDF hostiles ----
# /Names /Dests con un nodo hijo de sí mismo; /AcroForm con un campo cuyos
# /Kids son él mismo (40 veces, y 3 veces en 16 niveles): el Lector se
# quedaba colgado
python3 -I - "$T/w" <<'PY'
import sys
d = sys.argv[1]
def pdf(objs):
    out = b"%PDF-1.7\n"; offs = []
    for i, o in enumerate(objs, 1):
        offs.append(len(out)); out += b"%d 0 obj\n" % i + o.encode("latin-1") + b"\nendobj\n"
    x = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    for o in offs:
        out += b"%010d 00000 n \n" % o
    return out + b"trailer\n<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, x)
pag = "<</Type/Pages/Kids[3 0 R]/Count 1>>"
pg = "<</Type/Page/Parent 2 0 R/MediaBox[0 0 200 200]>>"
open(d + "/h-nombres.pdf", "wb").write(pdf(["<</Type/Catalog/Pages 2 0 R/Outlines 4 0 R/Names<</Dests 5 0 R>>>>", pag, pg,
    "<</Type/Outlines/First 6 0 R/Count 1>>", "<</Kids[5 0 R]>>", "<</Title(uno)/Parent 4 0 R/Dest(nada)>>"]))
for k, n in ((3, "h-campos3"), (40, "h-campos40")):
    open(d + "/%s.pdf" % n, "wb").write(pdf(["<</Type/Catalog/Pages 2 0 R/AcroForm<</Fields[4 0 R]>>>>", pag, pg,
        "<</T(a)/FT/Tx/Rect[0 0 10 10]/Kids[" + " ".join(["4 0 R"] * k) + "]>>"]))
w = "<</Type/Page/Parent 2 0 R/MediaBox[0 0 200 200]/Annots[5 0 R]>>"
open(d + "/h-da.pdf", "wb").write(pdf(["<</Type/Catalog/Pages 2 0 R/AcroForm<</Fields[5 0 R]>>>>", pag, w, "<<>>",
    "<</Type/Annot/Subtype/Widget/T(c)/FT/Tx/Rect[0 0 1e300 99999999999999999999]/DA(/Helv 1.00000000000000000001 Tf 0 g)>>"]))
open(d + "/h-size.pdf", "wb").write(pdf(["<</Type/Catalog/Pages 2 0 R/AcroForm<</Fields[5 0 R]>>>>", pag, w, "<<>>",
    "<</Type/Annot/Subtype/Widget/T(c)/FT/Tx/Rect[0 0 100 20]>>"]).replace(b"/Size 6/", b"/Size 4294967295/"))
PY
bien_h=1; mal_h=""
for a in "--marcadores h-nombres.pdf" "--campos h-campos3.pdf" "--campos h-campos40.pdf"; do
  # shellcheck disable=SC2086
  timeout 20 "$P" $a > "$T/h.txt" 2>&1; rc=$?
  if [ $rc != 0 ] || [ -n "$(asan "$T/h.txt")" ]; then bien_h=0; mal_h="$mal_h $a (código $rc)$(asan "$T/h.txt")"; fi
done
for a in h-da h-size; do
  timeout 20 "$P" --rellena $a.pdf s-$a.pdf c=hola > "$T/h.txt" 2>&1; rc=$?
  if [ $rc != 0 ] || [ -n "$(asan "$T/h.txt")" ] || { qpdf --check s-$a.pdf > /dev/null 2>&1; [ $? = 2 ]; } \
     || grep -a -q "^4294967295 1" s-$a.pdf || [ "$(grep -a -o '/Size [0-9]*' s-$a.pdf | tail -1)" = "/Size 4294967295" ]; then
    bien_h=0; mal_h="$mal_h --rellena $a.pdf (código $rc)$(asan "$T/h.txt")"
  fi
done
if [ $bien_h = 1 ]; then ok "(revisión) los PDF hostiles (un árbol de nombres y un formulario que son hijos de sí mismos) se abren sin colgarse; un /DA con 20 decimales y un /Size 4294967295 se rellenan bien"
else ko "(revisión) los PDF hostiles:$mal_h"; fi
# (revisión 10/12/2026) abrir y cerrar un PDF con formulario no pierde memoria
# (antes, ~540 KB: los campos de form_lee)
: > gl.txt
ASAN_OPTIONS=detect_leaks=1 OFI_GUION=gl.txt OFI_VENTANA=1024x700 "$P" alta.pdf > "$T/gl.txt" 2>&1; rc=$?
if [ $rc = 0 ] && ! grep -q "LeakSanitizer\|leaked" "$T/gl.txt" && [ -z "$(asan "$T/gl.txt")" ]; then ok "(revisión) abrir y cerrar el formulario no pierde memoria (LeakSanitizer)"
else ko "(revisión) la memoria del formulario: código $rc, $(grep -m1 'SUMMARY' "$T/gl.txt")"; fi
echo "== El Lector: $nok bien, $fail mal"
[ $fail = 0 ]
