#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/pruebas_publica.sh [CARPETA]
# Publicaciones (PUBLICA) en el anfitrión, con ASan y UBSan: las plantillas
# (el tríptico con sus marcos enlazados), el PDF (el cartel; las tarjetas,
# diez en un A4), y la ventana con guiones: dos marcos de texto, el primero
# con un texto largo, enlazados con «Enlazar con...»; una guía nueva
# arrastrada; guardar; y las capturas a 1024×700 y 800×546, claro y
# oscuro. Dice «bien»/«MAL» y acaba con «N bien, M mal». Con
# PUBLICA_HECHO=1, usa el que haya en CARPETA/bin. Sin «make -j».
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
echo "== Publicaciones en el anfitrión (ASan y UBSan) =="
if [ "${PUBLICA_HECHO:-0}" != 1 ]; then
  if ! { mkdir -p "$B" && nice "$AQUI/hacer.sh" PUBLICA "$B/PUBLICA" asan; } > "$T/haz.txt" 2>&1; then
    ko "no se compila: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "== Publicaciones: $nok bien, $fail mal"; exit 1
  fi
  if grep "warning" "$T/haz.txt" | grep -q "publica\|lamina\|o64"; then ko "avisos al compilar: $(grep warning "$T/haz.txt" | grep -m3 'publica\|lamina\|o64' | paste -sd '|')"
  else ok "se compila sin avisos (-Wall -Wextra): $(tail -1 "$T/haz.txt")"; fi
fi
export OFI_CARPETA=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 HOME=$T/casa ASAN_OPTIONS=detect_leaks=0
P=$B/PUBLICA
cd "$T/w" || exit 1
# ---- 1. las plantillas ----
bien=1
for i in 0 1 2 3 4 5 6; do "$P" --plantilla $i u$i.hpub >> "$T/pl.txt" 2>&1 || bien=0; done
v=$("$P" --vuelca u4.hpub 2> /dev/null)
if [ $bien = 1 ] && grep -q "^documento: publicación, 2 páginas" <<< "$v" && grep -q "sigue [0-9]*: La asociación organiza" <<< "$v" && grep -q "sigue [0-9]* \[ve: " <<< "$v" \
   && [ -z "$(asan "$T/pl.txt")" ]; then
  ok "las siete plantillas; el tríptico: 2 páginas y el texto del interior repartido en sus marcos enlazados"
else ko "las plantillas: $(head -3 <<< "$v" | paste -sd '|')$(asan "$T/pl.txt")"; fi
# ---- 2. el PDF ----
"$P" --convierte u0.hpub cartel.pdf > "$T/c.txt" 2>&1; "$P" --convierte u5.hpub tarjetas.pdf >> "$T/c.txt" 2>&1; "$P" --convierte u4.hpub triptico.pdf >> "$T/c.txt" 2>&1
tz=$(pdfinfo tarjetas.pdf 2> /dev/null | awk '/^Page size/ {print $3 "x" $5}'); nt=$(pdftotext tarjetas.pdf - 2> /dev/null | grep -c "Nombre Apellido")
if pdftotext cartel.pdf - | grep -q "Gran fiesta de" && qpdf --check cartel.pdf > /dev/null 2>&1 && [ "$tz" = "595.3x841.9" ] && [ "$nt" = 10 ] \
   && [ "$(pdfinfo triptico.pdf | awk '/^Pages/ {print $2}')" = 2 ] && pdftotext triptico.pdf - | grep -q "escríbanos" && [ -z "$(asan "$T/c.txt")" ]; then
  ok "el PDF: el cartel (qpdf --check), las tarjetas (10 en un A4), el tríptico (2 páginas, con el texto de los marcos enlazados)"
else ko "el PDF: tarjetas $tz, $nt$(asan "$T/c.txt")"; fi
# ---- 3. la ventana ----
# (la cara clásica de Hispa-Pentium: los menús desplegables y la barra de
# herramientas, donde diga el programa, no en puntos fijos: pruebas_menus.sh)
. "$AQUI/pruebas_menus.sh"
: > g0.txt; OFI_GUION=g0.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" u6.hpub > "$T/g0.txt" 2>&1
menus_lee "$T/g0.txt"
read -r VX VY VE <<< "$(grep -m1 'publica: vista' "$T/g0.txt" | awk '{print $3, $4, $5}')"
px() { echo $((VX + $1 * VE / 10000)); }
py() { echo $((VY + $1 * VE / 10000)); }
cp u6.hpub en.hpub
{
  orden 125                                            # Insertar > Marco de texto
  echo "escribe La asociación organiza durante todo el año actividades para sus socios y para el barrio: excursiones, talleres, charlas y fiestas. Cualquiera puede proponer una actividad nueva en la junta. Los talleres son por la tarde en el local. Las excursiones salen en autobús desde la plaza. La cuota es de veinte euros al año. FINAL"
  echo "tecla esc"
  echo "arrastra $(px 297) $(py 421) $(px 297) $(py 200)"
  echo "clic $(barra 125)"; echo "tecla esc"; echo "tecla esc"    # el otro, con «Marco» de la barra
  echo "arrastra $(px 297) $(py 421) $(px 297) $(py 600)"
  echo "clic $(px 297) $(py 200)"
  orden 136                                            # Marcos > Enlazar con otro marco...
  echo "clic $(px 297) $(py 600)"
  echo "captura enlazados"
  orden 150                                            # Ver > Guía vertical nueva
  echo "arrastra $(px 297) $(py 800) $(px 100) $(py 800)"
  echo "tecla ctrl-g"
  echo "captura pub-claro-1280"
} > g1.txt
OFI_GUION=g1.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" en.hpub > "$T/g1.txt" 2>&1
v=$("$P" --vuelca en.hpub 2> /dev/null); gx=$(unzip -p en.hpub lamina.txt 2> /dev/null | awk '/^guiax/ {print int($2)}')
if grep -q "enlazado" "$T/g1.txt" && grep -q "sigue [0-9]*: La asociación organiza" <<< "$v" && grep -q "\[ve: .*FINAL\]" <<< "$v" && [ -n "$gx" ] && [ "$gx" -ge 95 ] && [ "$gx" -le 105 ] \
   && grep -q "publica: guardado" "$T/g1.txt" && [ -z "$(asan "$T/g1.txt")" ]; then
  ok "en la ventana: dos marcos, el texto largo en el primero, «Enlazar con...» y el final en el segundo; una guía arrastrada a x=$gx; Ctrl+G"
else ko "en la ventana: guía «$gx»; $(grep -E 'sigue|ve:' <<< "$v" | head -2 | cut -c1-120 | paste -sd '|')$(asan "$T/g1.txt")"; fi
# ---- 4. los menús ----
menus_prueba publica u6.hpub
# los grises y las marcas: Ver con «» Guías y márgenes»; Marcos sin marco elegido, en gris
printf 'tecla alt-v\nelige 0\ntecla alt-v\nelige -1\ntecla alt-m\nelige -1\n' > gm1.txt
OFI_GUION=gm1.txt OFI_VENTANA=1024x700 "$P" u6.hpub > "$T/gm1.txt" 2>&1
o1=$(opciones "$T/gm1.txt" 1); o2=$(opciones "$T/gm1.txt" 2); g=$(grises "$T/gm1.txt" 3)
if grep -q '^» Guías y márgenes|' <<< "$o1" && grep -q '^Guías y márgenes|' <<< "$o2" && grep -q 'elegido «» Guías y márgenes»' "$T/gm1.txt" && [ -n "$g" ] && [ -z "$(asan "$T/gm1.txt")" ]; then
  ok "los menús con el teclado: Alt+V «» Guías y márgenes» (encendidas), quitarlas y verlo sin la marca; Alt+M (grises $g)"
else ko "los menús con el teclado: «$o1» y «$o2», grises «$g»$(asan "$T/gm1.txt")"; fi
# ---- 5. las capturas ----
printf 'captura pub-oscuro-1280\n' > g2.txt
OFI_GUION=g2.txt OFI_VENTANA=1024x700 OFI_TEMA=oscuro "$P" u4.hpub > "$T/g2.txt" 2>&1
printf 'captura pub-claro-1920\n' > g3.txt
OFI_GUION=g3.txt OFI_VENTANA=800x546 OFI_TEMA=claro "$P" u0.hpub > "$T/g3.txt" 2>&1
printf 'clic 80 400\ncaptura pub-oscuro-1920\n' > g4.txt
OFI_GUION=g4.txt OFI_VENTANA=800x546 OFI_TEMA=oscuro "$P" u4.hpub > "$T/g4.txt" 2>&1
if [ -s "$T/cap/pub-oscuro-1280.ppm" ] && [ -s "$T/cap/pub-claro-1920.ppm" ] && [ -s "$T/cap/pub-oscuro-1920.ppm" ] && [ -z "$(asan "$T/g2.txt")$(asan "$T/g3.txt")$(asan "$T/g4.txt")" ]; then
  ok "las capturas: claro y oscuro, 1024×700 y 800×546 (en $T/cap)"
else ko "las capturas$(asan "$T/g2.txt")$(asan "$T/g3.txt")$(asan "$T/g4.txt")"; fi
echo "== Publicaciones: $nok bien, $fail mal"
[ $fail = 0 ]
