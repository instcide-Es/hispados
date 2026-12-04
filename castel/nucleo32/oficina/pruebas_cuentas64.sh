#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/pruebas_cuentas64.sh [CARPETA] - Cuentas de la Oficina 64, la 4.ª
# tanda (docs/64/HISPA-64.md, sección 63) en el anfitrión, con ASan y UBSan:
#   1. las matrices que se desbordan: FILTRAR, ORDENAR y UNICOS
#      (cuentas/pruebas/matrices.txt con CUENTAS --guion: lo que dan, lo que
#      se desborda, #¡DESBORDAMIENTO!, el recálculo, deshacer, filas, .HOJ,
#      .XLSX y .ODS de ida y vuelta); lo guardado, mirado por dentro (cm="1",
#      <f t="array" ref>, _xlfn._xlws.FILTER, xl/metadata.xml;
#      COM.MICROSOFT.FILTER y table:number-matrix-rows-spanned); un .XLSX como
#      los de Excel 365 y un .ODS como los de LibreOffice
#      (ejemplos64/haz_cuentas64.py) con lo de la matriz viejo: Cuentas lo
#      calcula; la ventana (no se escribe en una celda de la matriz; su
#      marco) y el PDF;
# Dice «bien»/«MAL» de cada cosa y acaba con «== cuentas 64: N bien, M mal».
# Los pantallazos y los PDF se quedan en CARPETA/cap.
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
T=${1:-$(mktemp -d)}
rm -rf "$T/w" "$T/cap" "$T/ej"
mkdir -p "$T/cap" "$T/w/C:/DOCUMENT"
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
export ASAN_OPTIONS=detect_leaks=1
echo "== Cuentas de la Oficina 64, 4.ª tanda: matrices y gráficos (ASan y UBSan) =="
if [ ! -f "$T/letras/LETRAS.TAR" ]; then
  python3 -I "$AQUI/comun/haz_letras_sis.py" "$RAIZ/terceros/letras" "$T/letras" > "$T/letras.txt" 2>&1
fi
export OFI_LETRAS=$T/letras
if ! nice bash "$AQUI/cuentas/anfitrion.sh" "$T/c/cuentas" asan > "$T/anf-cuentas.txt" 2>&1; then
  ko "no se compila Cuentas: $(grep -m3 'error' "$T/anf-cuentas.txt" | paste -sd '|')"
  # ---- 2. el gráfico combinado ----
"$C" --guion "$AQUI/ejemplos64/combinado.guion" > "$T/g1.txt" 2>&1
"$C" --convierte C:/DOCUMENT/combinado.HOJ "$T/cap/combinado.pdf" >> "$T/g1.txt" 2>&1
TX=$(pdftotext -layout "$T/cap/combinado.pdf" - 2> /dev/null)
pdftoppm -r 80 -png -f 1 -l 1 "$T/cap/combinado.pdf" "$T/cap/combinado" 2> /dev/null
VERDE=$(python3 -I "$AQUI/ejemplos64/cuenta_color.py" "$T/cap/combinado-1.png" 7FB069 2> /dev/null)
if grep -q "== 6 bien, 0 mal" "$T/g1.txt" && grep -q "Socios (eje derecho)" <<< "$TX" && grep -q "150" <<< "$TX" && [ "${VERDE:-0}" -gt 150 ] && [ -z "$(asan "$T/g1.txt")" ]; then
  ok "el gráfico combinado (ejemplos64/combinado.guion): Cuotas y Bingo en columnas (con su trama), Socios en línea (con trazos y triángulos; $VERDE puntos verdes) con su eje a la derecha (0 a 150) y «Socios (eje derecho)» en la leyenda; otro sin el eje y con dos líneas; guardados en .HOJ y leídos igual; el PDF en $T/cap/combinado.pdf"
else ko "el gráfico combinado: $(grep -m3 '^mal' "$T/g1.txt" | paste -sd '|'); verdes ${VERDE:-?}; $(grep -c 'eje derecho' <<< "$TX")$(asan "$T/g1.txt")"; fi
grep -v '^grafico\|^vegrafico\|^abre' "$AQUI/ejemplos64/combinado.guion" | sed 's#combinado.HOJ#datos.HOJ#' > "$T/g2.guion"
"$C" --guion "$T/g2.guion" > /dev/null 2>&1
printf 'tecla f11\ntecla fin\ncaptura grafico-combinado\ntecla ret\ncaptura hoja-combinado\ntecla ctrl-g\n' > "$T/g3.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g3.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$C" C:/DOCUMENT/datos.HOJ > "$T/g3s.txt" 2>&1
printf 'abre C:/DOCUMENT/datos.HOJ\nvegrafico 0 combinado A1:D5 en=F1 eje2=1 lineas=0 apiladas=0 filas=0 rotulos=1 ley=1 titulo=\n' > "$T/g4.guion"
"$C" --guion "$T/g4.guion" > "$T/g4.txt" 2>&1
if grep -q "== 2 bien, 0 mal" "$T/g4.txt" && [ -z "$(asan "$T/g3s.txt")" ]; then
  ok "la ventana: F11, «Combinado (columnas y línea)» (el último de la lista; la casilla «Combinado: la línea, con su eje a la derecha», marcada) y Crear: el gráfico al lado de los datos, guardado (pantallazos grafico-combinado y hoja-combinado)"
else ko "la ventana, el combinado: $(grep -m2 '^mal' "$T/g4.txt" | paste -sd '|')$(asan "$T/g3s.txt")"; fi
# (los pantallazos, también en .png)
if command -v convert > /dev/null; then for f in "$T"/cap/*.ppm; do [ -f "$f" ] && convert "$f" "${f%.ppm}.png"; done; fi
echo "== cuentas 64: $nok bien, $fail mal"; exit 1
fi
if grep -q "warning" "$T/anf-cuentas.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/anf-cuentas.txt" | paste -sd '|')"; else ok "Cuentas se compila sin avisos (-Wall -Wextra)"; fi
C=$T/c/cuentas
python3 -I "$AQUI/ejemplos64/haz_cuentas64.py" "$T/ej" > /dev/null
cd "$T/w" || exit 1
valores() { "$C" --valores "$1" 2>&1 | grep -v '^\[' | grep '=' ; }
# ---- 1. las matrices que se desbordan ----
nice "$C" --guion "$AQUI/cuentas/pruebas/matrices.txt" > "$T/m1.txt" 2>&1
if grep -q "== [0-9]* bien, 0 mal" "$T/m1.txt" && [ -z "$(asan "$T/m1.txt")" ]; then
  ok "las matrices (cuentas/pruebas/matrices.txt): $(grep -o '[0-9]* bien, 0 mal' "$T/m1.txt") (FILTRAR, ORDENAR por columnas y con varias claves, UNICOS con solo_una_vez, SUMA(FILTRAR()), #¡DESBORDAMIENTO! y #¡CALC!, el recálculo, deshacer, filas, copiar la hoja, mover la fórmula, .HOJ, .XLSX y .ODS)"
else ko "las matrices: $(grep -m6 '^mal' "$T/m1.txt" | paste -sd '|'); $(tail -1 "$T/m1.txt")$(asan "$T/m1.txt")"; fi
X=$(unzip -p m.xlsx xl/worksheets/sheet4.xml 2> /dev/null)
if grep -q '<c r="D2" t="str" cm="1"><f t="array" ref="D2:E4">_xlfn._xlws.FILTER(A2:B5,B2:B5&gt;20)</f><v>Ana</v>' <<< "$X" \
   && grep -q '_xlfn._xlws.SORT(A2:B5,2,-1)' <<< "$X" && grep -q '<f t="array" ref="J2:J4">_xlfn.UNIQUE(A2:A5)' <<< "$X" \
   && grep -q '<c r="E3"><v>45</v></c>' <<< "$X" && grep -q '<c r="P2" t="e" cm="1"><f t="array" ref="P2">_xlfn.UNIQUE(A2:A5)</f><v>#SPILL!</v>' <<< "$X" \
   && unzip -p m.xlsx xl/metadata.xml 2> /dev/null | grep -q 'dynamicArrayProperties fDynamic="1"' \
   && unzip -p m.xlsx '\[Content_Types\].xml' | grep -q '/xl/metadata.xml' && unzip -p m.xlsx xl/_rels/workbook.xml.rels | grep -q 'sheetMetadata'; then
  ok ".XLSX como Excel 365: la fórmula con cm=\"1\" y <f t=\"array\" ref=\"D2:E4\">_xlfn._xlws.FILTER(...)</f>, las celdas de la matriz con su valor, #SPILL! y xl/metadata.xml (XLDAPR)"
else ko ".XLSX de las matrices: $(grep -o '<c r="D2"[^/]*' <<< "$X" | head -1)"; fi
O=$(unzip -p m.ods content.xml 2> /dev/null)
if grep -q 'table:formula="of:=COM.MICROSOFT.FILTER(\[.A2:.B5\];\[.B2:.B5\]&gt;20)" table:number-matrix-columns-spanned="2" table:number-matrix-rows-spanned="3"' <<< "$O" \
   && grep -q 'of:=COM.MICROSOFT.SORT(' <<< "$O" && grep -q 'of:=COM.MICROSOFT.UNIQUE(' <<< "$O"; then
  ok ".ODS como LibreOffice: of:=COM.MICROSOFT.FILTER(...) con table:number-matrix-columns-spanned=\"2\" y rows-spanned=\"3\""
else ko ".ODS de las matrices: $(grep -o 'table:formula="of:=COM[^>]*' <<< "$O" | head -2 | paste -sd '|')"; fi
for f in matrices.xlsx matrices.ods; do
  V=$(valores "$T/ej/$f" | tr '\n' ' ')
  falta=""
  for e in "E2=Carmen Ruiz" "F2=Centro" "E3=Lucía Pérez" "F3=Centro" "H2=30" "H3=24" "H4=22,5" "H6=12"; do grep -qF "$e " <<< "$V" || falta="$falta «$e»"; done
  [ "$f" = matrices.xlsx ] && for e in "J2=Centro" "J3=Playa" "J4=Huerta"; do grep -qF "$e " <<< "$V" || falta="$falta «$e»"; done
  grep -q "viejo\|999" <<< "$V" && falta="$falta (quedan los valores viejos)"
  if [ -z "$falta" ]; then ok "$f (como $( [ $f = matrices.xlsx ] && echo 'Excel 365' || echo LibreOffice)): FILTER, SORT$( [ $f = matrices.xlsx ] && echo ' y UNIQUE'), calculadas por Cuentas (lo viejo de la matriz, fuera): ${V:0:120}..."
  else ko "$f: falta$falta: ${V:0:200}"; fi
done
# la ventana: en una celda de la matriz no se escribe; su marco
cat > socios.guion << 'EOF'
pon A1 Socio
pon B1 Barrio
pon C1 Cuota
pon A2 Ana Gil
pon B2 Centro
pon C2 30
pon A3 Luis Mas
pon B3 Playa
pon C3 15
pon A4 Marta Roig
pon B4 Centro
pon C4 45
pon A5 Pep Sanz
pon B5 Huerta
pon C5 30
pon A6 Núria Bellver
pon B6 Playa
pon C6 25
pon E1 Centro y Playa, de más a menos
pon E2 =ORDENAR(FILTRAR(A2:C6;B2:B6<>"Huerta");3;-1)
pon I1 Barrios
pon I2 =UNICOS(B2:B6)
pon K3 x
pon K1 =FILTRAR(A2:A6;C2:C6>20)
guarda C:/DOCUMENT/socios.HOJ
EOF
"$C" --guion socios.guion > "$T/m2.txt" 2>&1
printf 'tecla der\ntecla der\ntecla der\ntecla der\ntecla der\ntecla abajo\ntecla abajo\ncaptura matriz\nescribe 7\ncaptura matriz-aviso\ntecla ret\n' > "$T/g2.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g2.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$C" C:/DOCUMENT/socios.HOJ >> "$T/m2.txt" 2>&1
DIF=$(python3 -I "$RAIZ/castel/nucleo64/pantallazo.py" difiere "$T/cap/matriz.ppm" "$T/cap/matriz-aviso.ppm" 0 770 1280 30 2> /dev/null)
if grep -q "^cuentas: aviso: F3 es de la matriz de E2: para cambiarla, cambie la fórmula de E2" "$T/m2.txt" \
   && "$C" --valores C:/DOCUMENT/socios.HOJ 2>&1 | grep -q '^F3=Centro$' && [ "${DIF:-0}" -gt 100 ] && [ -z "$(asan "$T/m2.txt")" ]; then
  ok "la ventana: en F3 (de la matriz de E2) no se escribe: «F3 es de la matriz de E2: para cambiarla, cambie la fórmula de E2» (abajo, $DIF puntos); la matriz, con su marco de trazos (pantallazos en $T/cap)"
else ko "la ventana: $(grep -E 'aviso' "$T/m2.txt" | head -2 | paste -sd '|'); cambian ${DIF:-?}$(asan "$T/m2.txt")"; fi
"$C" --convierte C:/DOCUMENT/socios.HOJ "$T/cap/socios.pdf" > "$T/m3.txt" 2>&1
TX=$(pdftotext -layout "$T/cap/socios.pdf" - 2> /dev/null)
if grep -q "Marta Roig *Centro *45" <<< "$TX" && grep -q "Núria Bellver *Playa *25" <<< "$TX" && grep -q "#¡DESBORDAMIENTO!" <<< "$TX" && [ -z "$(asan "$T/m3.txt")" ]; then
  ok "el PDF: la matriz con sus valores («Marta Roig Centro 45», «Núria Bellver Playa 25») y #¡DESBORDAMIENTO! donde choca ($T/cap/socios.pdf)"
else ko "el PDF de las matrices: $(head -c 300 <<< "$TX")$(asan "$T/m3.txt")"; fi
# ---- 2. el gráfico combinado ----
"$C" --guion "$AQUI/ejemplos64/combinado.guion" > "$T/g1.txt" 2>&1
"$C" --convierte C:/DOCUMENT/combinado.HOJ "$T/cap/combinado.pdf" >> "$T/g1.txt" 2>&1
TX=$(pdftotext -layout "$T/cap/combinado.pdf" - 2> /dev/null)
pdftoppm -r 80 -png -f 1 -l 1 "$T/cap/combinado.pdf" "$T/cap/combinado" 2> /dev/null
VERDE=$(python3 -I "$AQUI/ejemplos64/cuenta_color.py" "$T/cap/combinado-1.png" 7FB069 2> /dev/null)
if grep -q "== 6 bien, 0 mal" "$T/g1.txt" && grep -q "Socios (eje derecho)" <<< "$TX" && grep -q "150" <<< "$TX" && [ "${VERDE:-0}" -gt 150 ] && [ -z "$(asan "$T/g1.txt")" ]; then
  ok "el gráfico combinado (ejemplos64/combinado.guion): Cuotas y Bingo en columnas (con su trama), Socios en línea (con trazos y triángulos; $VERDE puntos verdes) con su eje a la derecha (0 a 150) y «Socios (eje derecho)» en la leyenda; otro sin el eje y con dos líneas; guardados en .HOJ y leídos igual; el PDF en $T/cap/combinado.pdf"
else ko "el gráfico combinado: $(grep -m3 '^mal' "$T/g1.txt" | paste -sd '|'); verdes ${VERDE:-?}; $(grep -c 'eje derecho' <<< "$TX")$(asan "$T/g1.txt")"; fi
grep -v '^grafico\|^vegrafico\|^abre' "$AQUI/ejemplos64/combinado.guion" | sed 's#combinado.HOJ#datos.HOJ#' > "$T/g2.guion"
"$C" --guion "$T/g2.guion" > /dev/null 2>&1
printf 'tecla f11\ntecla fin\ncaptura grafico-combinado\ntecla ret\ncaptura hoja-combinado\ntecla ctrl-g\n' > "$T/g3.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g3.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$C" C:/DOCUMENT/datos.HOJ > "$T/g3s.txt" 2>&1
printf 'abre C:/DOCUMENT/datos.HOJ\nvegrafico 0 combinado A1:D5 en=F1 eje2=1 lineas=0 apiladas=0 filas=0 rotulos=1 ley=1 titulo=\n' > "$T/g4.guion"
"$C" --guion "$T/g4.guion" > "$T/g4.txt" 2>&1
if grep -q "== 2 bien, 0 mal" "$T/g4.txt" && [ -z "$(asan "$T/g3s.txt")" ]; then
  ok "la ventana: F11, «Combinado (columnas y línea)» (el último de la lista; la casilla «Combinado: la línea, con su eje a la derecha», marcada) y Crear: el gráfico al lado de los datos, guardado (pantallazos grafico-combinado y hoja-combinado)"
else ko "la ventana, el combinado: $(grep -m2 '^mal' "$T/g4.txt" | paste -sd '|')$(asan "$T/g3s.txt")"; fi
# (los pantallazos, también en .png)
if command -v convert > /dev/null; then for f in "$T"/cap/*.ppm; do [ -f "$f" ] && convert "$f" "${f%.ppm}.png"; done; fi
echo "== cuentas 64: $nok bien, $fail mal"
[ $fail = 0 ]
