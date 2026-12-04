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
#   2. el gráfico combinado (columnas y línea, con el eje de la derecha):
#      ejemplos64/combinado.guion, el PDF (la línea y «(eje derecho)» en la
#      leyenda) y la ventana (F11, «Combinado (columnas y línea)», Crear);
#   3. los gráficos en .XLSX y .ODS: cuentas/pruebas/graficos.txt (los siete
#      tipos de ida y vuelta, con su rango, título, leyenda, sitio y tamaño),
#      lo guardado por dentro (xl/charts, xl/drawings, [Content_Types];
#      table:shapes, «Object N/content.xml», el manifiesto), un .XLSX como los
#      de Excel y un .ODS como los de LibreOffice (haz_cuentas64.py), leídos
#      y pintados, y el fuzz de los lectores (FUZZ=vueltas, 200).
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
printf 'abre C:/DOCUMENT/datos.HOJ\nvegrafico 0 combinado A1:D5 en=F1 mueve=0,0 tam=480x300 eje2=1 lineas=0 apiladas=0 filas=0 rotulos=1 ley=1 rejilla=1 ejex= titulo=\n' > "$T/g4.guion"
"$C" --guion "$T/g4.guion" > "$T/g4.txt" 2>&1
if grep -q "== 2 bien, 0 mal" "$T/g4.txt" && [ -z "$(asan "$T/g3s.txt")" ]; then
  ok "la ventana: F11, «Combinado (columnas y línea)» (el último de la lista; la casilla «Combinado: la línea, con su eje a la derecha», marcada) y Crear: el gráfico al lado de los datos, guardado (pantallazos grafico-combinado y hoja-combinado)"
else ko "la ventana, el combinado: $(grep -m2 '^mal' "$T/g4.txt" | paste -sd '|')$(asan "$T/g3s.txt")"; fi
# ---- 3. los gráficos en .XLSX y .ODS ----
nice "$C" --guion "$AQUI/cuentas/pruebas/graficos.txt" > "$T/x1.txt" 2>&1
if grep -q "== [0-9]* bien, 0 mal" "$T/x1.txt" && [ -z "$(asan "$T/x1.txt")" ]; then
  ok "los gráficos de ida y vuelta (cuentas/pruebas/graficos.txt): $(grep -o '[0-9]* bien, 0 mal' "$T/x1.txt"): los siete tipos (columnas, barras apiladas, líneas, áreas, sectores, dispersión, combinado con el eje de la derecha y sin él), en filas, con su rango, su título y el del eje X, la leyenda (a la derecha, abajo, sin), la celda, lo apartado y lo que miden, y los datos en otra hoja («'Las cuentas'!A1:B5»), en .XLSX, .ODS y .HOJ"
else ko "los gráficos de ida y vuelta: $(grep -m6 '^mal' "$T/x1.txt" | paste -sd '|'); $(tail -1 "$T/x1.txt")$(asan "$T/x1.txt")"; fi
MAL=$(python3 -I - graficos.xlsx graficos.ods << 'PY'
import sys, zipfile, xml.dom.minidom
mal = []
for r in sys.argv[1:]:
    z = zipfile.ZipFile(r)
    for n in z.namelist():
        if n.endswith('.xml') or n.endswith('.rels'):
            try:
                xml.dom.minidom.parseString(z.read(n))
            except Exception as e:
                mal.append('%s:%s: %s' % (r, n, e))
x = zipfile.ZipFile('graficos.xlsx')
ct = x.read('[Content_Types].xml').decode()
todo = ''.join(x.read(n).decode() for n in x.namelist() if n.startswith('xl/charts/'))
for t in ('c:barChart><c:barDir val="col"/><c:grouping val="clustered"', 'c:barDir val="bar"/><c:grouping val="stacked"', '<c:lineChart>', '<c:areaChart>',
          '<c:pieChart>', '<c:scatterChart>', '<c:axPos val="r"/>', '<c:crosses val="max"/>', '<c:axId val="500300"/>', 'a:pattFill prst="wdUpDiag"',
          '<c:symbol val="triangle"/>', '<a:prstDash val="dash"/>', "<c:f>'Las cuentas'!$A$2:$A$5</c:f>", '<c:xVal>', '<c:legendPos val="b"/>'):
    if t not in todo:
        mal.append('falta en los chartN.xml: ' + t)
if ct.count('drawingml.chart+xml') != 10 or ct.count('/xl/drawings/drawing') != 2:
    mal.append('[Content_Types].xml: %d gráficos' % ct.count('drawingml.chart+xml'))
d = x.read('xl/drawings/drawing1.xml').decode()
if d.count('<xdr:twoCellAnchor') != 9 or '<xdr:colOff>114300</xdr:colOff><xdr:row>1</xdr:row><xdr:rowOff>66675</xdr:rowOff>' not in d:
    mal.append('drawing1.xml: %d anclas' % d.count('<xdr:twoCellAnchor'))
if 'relationships/drawing' not in x.read('xl/worksheets/_rels/sheet1.xml.rels').decode() or '<drawing r:id="rId3"/>' not in x.read('xl/worksheets/sheet1.xml').decode():
    mal.append('la hoja no apunta a su dibujo')
o = zipfile.ZipFile('graficos.ods')
c = o.read('content.xml').decode()
m = o.read('META-INF/manifest.xml').decode()
ob = ''.join(o.read(n).decode() for n in o.namelist() if n.startswith('Object '))
if c.count('<draw:frame') != 10 or c.count('<table:shapes>') != 2 or m.count('opendocument.chart') != 10:
    mal.append('content.xml: %d marcos, manifiesto: %d' % (c.count('<draw:frame'), m.count('opendocument.chart')))
for t in ('chart:class="chart:bar"', 'chart:class="chart:line"', 'chart:class="chart:area"', 'chart:class="chart:circle"', 'chart:class="chart:scatter"',
          'chart:attached-axis="secondary-y"', 'chart:name="secondary-y"', 'chart:vertical="true" chart:stacked="true"', '<chart:domain', 'draw:fill="hatch"',
          "'Las cuentas'.$A$2:'Las cuentas'.$A$5", 'chart:legend-position="bottom"'):
    if t not in ob:
        mal.append('falta en los Object N: ' + t)
print('|'.join(mal))
PY
)
if [ -z "$MAL" ]; then
  ok "lo guardado, por dentro: XML bien hecho; .XLSX con xl/charts/chart1..10.xml (c:barChart col y bar apilado, c:lineChart, c:areaChart, c:pieChart, c:scatterChart con c:xVal, el combinado con su c:valAx a la derecha), cada serie con su trama (a:pattFill), su marcador y sus trazos, el dibujo de cada hoja con xdr:twoCellAnchor y [Content_Types]; .ODS con table:shapes/draw:frame y «Object N/content.xml» (chart:bar, line, area, circle, scatter, chart:attached-axis=\"secondary-y\", draw:hatch) en el manifiesto"
else ko "lo guardado, por dentro: ${MAL:0:400}"; fi
python3 -I - "$T/ej/v.guion" << 'PY'
import sys
open(sys.argv[1], 'w').write("""abre graficos.xlsx
vegrafico 0 columnas A1:C5 en=F2 mueve=16,8 tam=600x292 eje2=0 lineas=0 apiladas=1 filas=0 rotulos=1 ley=2 rejilla=1 ejex=Meses titulo=Ventas y gastos
vegrafico 1 combinado A1:D5 en=F19 mueve=0,0 tam=704x300 eje2=1 lineas=0 apiladas=0 filas=0 rotulos=1 ley=1 rejilla=1 ejex= titulo=
abre graficos.ods
vegrafico 0 combinado A1:D5 en=F2 mueve=8,4 tam=454x265 eje2=1 lineas=0 apiladas=0 filas=0 rotulos=1 ley=2 rejilla=1 ejex=Meses titulo=Ventas y margen
""")
PY
(cd "$T/ej" && "$C" --guion v.guion > "$T/x2.txt" 2>&1)
"$C" --convierte "$T/ej/graficos.xlsx" "$T/cap/graficos-excel.pdf" > "$T/x3.txt" 2>&1
"$C" --convierte "$T/ej/graficos.ods" "$T/cap/graficos-libre.pdf" >> "$T/x3.txt" 2>&1
pdftoppm -r 60 -png -f 1 -l 1 "$T/cap/graficos-excel.pdf" "$T/cap/graficos-excel" 2> /dev/null
pdftoppm -r 60 -png -f 1 -l 1 "$T/cap/graficos-libre.pdf" "$T/cap/graficos-libre" 2> /dev/null
AZ1=$(python3 -I "$AQUI/ejemplos64/cuenta_color.py" "$T/cap/graficos-excel-1.png" 4F81BD 2> /dev/null)
VE2=$(python3 -I "$AQUI/ejemplos64/cuenta_color.py" "$T/cap/graficos-libre-1.png" E8A33A 2> /dev/null)
if grep -q "== 5 bien, 0 mal" "$T/x2.txt" && [ "${AZ1:-0}" -gt 300 ] && [ "${VE2:-0}" -gt 20 ] && [ -z "$(asan "$T/x2.txt")$(asan "$T/x3.txt")" ]; then
  ok "un .XLSX con gráficos como los de Excel (mc:AlternateContent, el título en dos trozos, el eje secundario) y un .ODS como los de LibreOffice (el marco en la celda F2, «Object 1» con la serie chart:line en secondary-y): se leen con su tipo, rango, título, sitio y tamaño, y se pintan (PDF: $AZ1 puntos azules, Ventas; $VE2 naranjas, Gastos: las series sueltas, B y D, se leen como el rango que las abarca, B:D), en $T/cap/graficos-*.pdf"
else ko "los gráficos de Excel y LibreOffice: $(grep -m3 '^mal' "$T/x2.txt" | paste -sd '|'); azules ${AZ1:-?}, naranjas ${VE2:-?}$(asan "$T/x2.txt")$(asan "$T/x3.txt")"; fi
# el fuzz de los lectores con gráficos y matrices (cuentas/pruebas/fuzz.py)
rm -rf "$T/fz"; mkdir -p "$T/fz"
cp graficos.xlsx "$T/fz/g.xlsx"; cp graficos.ods "$T/fz/g.ods"; cp "$T/ej/graficos.xlsx" "$T/fz/excel.xlsx"
cp "$T/ej/graficos.ods" "$T/fz/libre.ods"; cp "$T/ej/matrices.xlsx" "$T/fz/e1904.xlsx"
nice timeout 1200 python3 -I "$AQUI/cuentas/pruebas/fuzz.py" "$C" "$T/fz" "${FUZZ:-200}" > "$T/fz.txt" 2>&1
if tail -1 "$T/fz.txt" | grep -q ", 0 fallos$"; then ok "el fuzz de los .XLSX y .ODS con gráficos y matrices: $(tail -1 "$T/fz.txt")"
else ko "el fuzz: $(tail -3 "$T/fz.txt" | paste -sd '|') (lo que falla, en $T/fz)"; fi
# (los pantallazos, también en .png)
if command -v convert > /dev/null; then for f in "$T"/cap/*.ppm; do [ -f "$f" ] && convert "$f" "${f%.ppm}.png"; done; fi
echo "== cuentas 64: $nok bien, $fail mal"
[ $fail = 0 ]
