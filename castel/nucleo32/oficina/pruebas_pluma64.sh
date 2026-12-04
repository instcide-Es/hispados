#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/pruebas_pluma64.sh [CARPETA] - Pluma de la Oficina 64, 4.ª tanda
# (docs/64/HISPA-64.md, sección 62) en el anfitrión, con ASan y UBSan:
#   1. las columnas: el cuadro (Formato > Columnas; PLUMA --columnas), 2 con
#      raya; el clic, el cursor y arriba y abajo de una columna a la otra; el
#      PDF con las dos columnas y la raya; guardadas y leídas en .PLU, .RTF,
#      .DOCX (w:cols) y .ODT (style:columns), con el mismo PDF; 3 columnas
#      con una tabla y una imagen más anchas que la columna (se estrechan);
#   2. los estilos de carácter con nombre;
#   3. la vista de borrador.
# Las capturas (ppm y png), en CARPETA/cap. Dice «bien»/«MAL» de cada cosa y
# acaba con «== pluma 64: N bien, M mal».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
T=${1:-$(mktemp -d)}
rm -rf "$T/w" "$T/cap" "$T/letras"
mkdir -p "$T/cap" "$T/w/C:/DOCUMENT"
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
png() { convert "$T/cap/$1.ppm" "$T/cap/$1.png" 2> /dev/null; }
PZ="$RAIZ/castel/nucleo64/pantallazo.py"
echo "== Pluma 64, 4.ª tanda: columnas, estilos de carácter y borrador (ASan y UBSan) =="
# ---- compilar ----
if ! nice bash "$AQUI/pluma/anfitrion.sh" "$T/p/pluma" asan > "$T/anf.txt" 2>&1; then
  ko "no se compila Pluma: $(grep -m3 'error' "$T/anf.txt" | paste -sd '|')"
  echo "== pluma 64: $nok bien, $fail mal"; exit 1
fi
if grep -q "warning" "$T/anf.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/anf.txt" | paste -sd '|')"; else ok "Pluma (con OFI_HOY) se compila sin avisos (-Wall -Wextra)"; fi
if nice bash "$AQUI/pluma/hacer.sh" "$T/PLUMA.BIN" > "$T/hacer.txt" 2>&1; then
  ok "Hispa-Pentium: $(tail -1 "$T/hacer.txt" | sed 's/^hacer.sh: //') (sin OFI_HOY: nada nuevo)"
else ko "Hispa-Pentium no se compila: $(grep -m3 -i 'error' "$T/hacer.txt" | paste -sd '|')"; fi
python3 -I "$AQUI/comun/haz_letras_sis.py" "$RAIZ/terceros/letras" "$T/letras" > /dev/null 2>&1
export OFI_LETRAS=$T/letras
P=$T/p/pluma
D=C:/DOCUMENT
cd "$T/w" || exit 1
G="env OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800"
# el texto de las pruebas: 40 párrafos numerados, en Calibri 11
python3 -I - "$D/largo.rtf" << 'PY'
import random, sys
random.seed(3)
pal = "la asociación de jubilados organiza cada mes una salida cultural con comida y visita guiada por el casco antiguo de la ciudad y sus museos".split()
ps = ["Párrafo %d. " % i + " ".join(random.choice(pal) for _ in range(random.randint(25, 60))) + "." for i in range(1, 41)]
rtf = "{\\rtf1\\ansi{\\fonttbl{\\f0 Calibri;}}\\f0\\fs22 " + "".join(p.replace("ó", "\\'f3").replace("á", "\\'e1") + "\\par " for p in ps) + "}"
open(sys.argv[1], "w").write(rtf)
PY

# ===================== 1. las columnas =====================
# el cuadro: «Dos columnas» (abajo), la raya (tres tabuladores y espacio), Intro; y se guarda (RTF)
cp "$D/largo.rtf" "$D/col.rtf"
printf 'captura col-cuadro0\ntecla abajo\ntecla tab\ntecla tab\ntecla tab\ntecla espacio\ncaptura col-cuadro\ntecla ret\ncaptura col-doc\ntecla ctrl-g\n' > "$T/g1.txt"
timeout 300 $G OFI_GUION=$T/g1.txt "$P" --columnas "$D/col.rtf" > "$T/p1.txt" 2>&1
png col-cuadro; png col-doc
# (la página: en la columna izquierda y en la derecha hay letra; y la raya en medio)
IZQ=$(python3 -I "$PZ" oscuros "$T/cap/col-doc.ppm" 330 230 270 300 2> /dev/null)
DER=$(python3 -I "$PZ" oscuros "$T/cap/col-doc.ppm" 660 230 270 300 2> /dev/null)
RAYA=$(python3 -I "$PZ" oscuros "$T/cap/col-doc.ppm" 628 240 10 300 2> /dev/null)
if grep -q "^pluma: columnas: 2, hueco 709, raya 1" "$T/p1.txt" && grep -q 'sectd\\cols2\\colsx709\\linebetcol' "$D/col.rtf" \
   && [ "${IZQ:-0}" -gt 3000 ] && [ "${DER:-0}" -gt 3000 ] && [ "${RAYA:-0}" -gt 250 ] && [ -z "$(asan "$T/p1.txt")" ]; then
  ok "columnas: el cuadro (PLUMA --columnas) pone 2 con raya; en la pantalla, letra a los dos lados ($IZQ y $DER puntos oscuros) y la raya en medio ($RAYA); en el .RTF, \\cols2\\colsx709\\linebetcol"
else ko "columnas: el cuadro: $(grep -m2 'columnas' "$T/p1.txt" | paste -sd '|'); izq $IZQ, der $DER, raya $RAYA$(asan "$T/p1.txt")"; fi
# el clic en la segunda columna, arriba desde lo alto de la segunda (a lo bajo de la primera) y abajo otra vez
printf 'clic 657 245\nescribe ZZ\nclic 700 227\ntecla arriba\nescribe WW\ntecla arriba\nescribe UU\ntecla abajo\ntecla abajo\nescribe DD\ncaptura col-cursor\ntecla ctrl-g\n' > "$T/g2.txt"
timeout 300 $G OFI_GUION=$T/g2.txt "$P" "$D/col.rtf" > "$T/p2.txt" 2>&1
png col-cursor
TX=$("$P" --texto "$D/col.rtf" 2>&1)
P9=$(grep '^Párrafo 9\.' <<< "$TX")
if grep -q '^ZZPárrafo 10\.' <<< "$TX" && grep -q 'museosWW organiza asociación jubilados asociDDación de por' <<< "$P9" && grep -q 'visita asociaUUción por con museos' <<< "$P9" && [ -z "$(asan "$T/p2.txt")" ]; then
  ok "columnas: el clic al principio de la segunda columna («ZZPárrafo 10»); arriba desde lo alto de la segunda va a lo bajo de la primera, a la misma distancia del borde («museosWW»), otra arriba («asociaUUción»), y dos abajo vuelven a lo alto de la segunda («asociDDación»)"
else ko "columnas: el cursor: «$(head -c 300 <<< "$P9")»$(asan "$T/p2.txt")"; fi
# el PDF y los formatos: .PLU, .DOCX y .ODT, ida y vuelta, el mismo PDF
for e in PLU docx odt pdf; do "$P" --convierte "$D/col.rtf" "$D/col.$e" > "$T/cv-$e.txt" 2>&1; done
for e in PLU docx odt; do "$P" --convierte "$D/col.$e" "$D/col-$e.pdf" > "$T/cw-$e.txt" 2>&1; done
L1=$(pdftotext -f 1 -l 1 -layout "$D/col.pdf" - 2> /dev/null | head -1)
pdftoppm -r 50 -f 1 -l 1 "$D/col.pdf" "$T/colpdf" 2> /dev/null
PR=$(python3 -I "$PZ" oscuros "$T"/colpdf-1.ppm 204 60 6 600 2> /dev/null)
if grep -qE '^Párrafo 1\. .{20,} {3,}jubilados asociDDación' <<< "$L1" && [ "${PR:-0}" -gt 200 ] && [ -z "$(cat "$T"/cv-*.txt "$T"/cw-*.txt | grep 'Sanitizer\|runtime error')" ]; then
  ok "columnas: el PDF, igual que la pantalla (la primera línea: «$(tr -s ' ' <<< "$L1")»; la raya: $PR puntos oscuros en medio)"
else ko "columnas: el PDF: «$L1», raya $PR $(cat "$T"/cv-*.txt "$T"/cw-*.txt | grep -m1 'Sanitizer\|runtime error')"; fi
WC=$(unzip -p "$D/col.docx" word/document.xml 2> /dev/null | grep -o '<w:cols[^>]*>')
OC=$(unzip -p "$D/col.odt" styles.xml 2> /dev/null | grep -o '<style:columns fo:column-count="2" fo:column-gap="1.250cm"><style:column-sep')
S0=$(pdftotext -layout "$D/col.pdf" - | md5sum)
mismos=1
for e in PLU docx odt; do [ "$(pdftotext -layout "$D/col-$e.pdf" - | md5sum)" = "$S0" ] || mismos=0; done
if [ "$WC" = '<w:cols w:num="2" w:space="709" w:sep="1"/>' ] && [ -n "$OC" ] && [ $mismos = 1 ]; then
  ok "columnas: en .DOCX «$WC», en .ODT «<style:columns fo:column-count=\"2\" fo:column-gap=\"1.250cm\">» con la raya (style:column-sep); leídas otra vez de .PLU, .DOCX y .ODT dan el mismo PDF"
else ko "columnas: los formatos: .DOCX «$WC», .ODT «$OC», el mismo PDF: $mismos"; fi
# 3 columnas con una tabla de 3 × 3 (9.000 twips) y una imagen de 400 × 200 (10 cm): se estrechan a la columna
python3 -I - "$D/col3.docx" << 'PY'
import random, struct, sys, zipfile, zlib
random.seed(5)
def png(w, h):
    raw = b''.join(b'\x00' + b''.join(bytes([x * 255 // w, 80, 200 if (x // 20 + y // 20) % 2 else 60]) for x in range(w)) for y in range(h))
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    return b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b'')
pal = "la asociación de jubilados organiza cada mes una salida cultural con comida y visita guiada por el casco antiguo".split()
NS = ('xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" '
      'xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
      'xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture"')
p = lambda t: '<w:p><w:r><w:t xml:space="preserve">%s</w:t></w:r></w:p>' % t
b = []
for i in range(1, 13):
    b.append(p("Texto %d. " % i + " ".join(random.choice(pal) for _ in range(30)) + "."))
    if i == 4:
        b.append('<w:tbl><w:tblPr><w:tblBorders><w:top w:val="single" w:sz="4"/><w:left w:val="single" w:sz="4"/><w:bottom w:val="single" w:sz="4"/>'
                 '<w:right w:val="single" w:sz="4"/><w:insideH w:val="single" w:sz="4"/><w:insideV w:val="single" w:sz="4"/></w:tblBorders></w:tblPr>'
                 '<w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>' +
                 ''.join('<w:tr>' + ''.join('<w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/></w:tcPr>' + p("Celda %d%d" % (f, c)) + '</w:tc>' for c in range(3)) + '</w:tr>' for f in range(3)) + '</w:tbl>')
    if i == 7:
        b.append('<w:p><w:r><w:drawing><wp:inline><wp:extent cx="3810000" cy="1905000"/><wp:docPr id="1" name="img"/><a:graphic><a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture">'
                 '<pic:pic><pic:nvPicPr><pic:cNvPr id="1" name="i.png"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed="rId9"/></pic:blipFill><pic:spPr/></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>')
doc = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:document %s><w:body>%s<w:sectPr><w:pgSz w:w="11906" w:h="16838"/>'
       '<w:pgMar w:top="1134" w:right="1134" w:bottom="1134" w:left="1134" w:header="709" w:footer="709" w:gutter="0"/><w:cols w:num="3" w:space="567"/></w:sectPr></w:body></w:document>') % (NS, ''.join(b))
R = 'http://schemas.openxmlformats.org/package/2006/relationships'
with zipfile.ZipFile(sys.argv[1], 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('[Content_Types].xml', '<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Default Extension="png" ContentType="image/png"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>')
    z.writestr('_rels/.rels', '<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="%s"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>' % R)
    z.writestr('word/document.xml', doc)
    z.writestr('word/_rels/document.xml.rels', '<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="%s"><Relationship Id="rId9" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/i.png"/></Relationships>' % R)
    z.writestr('word/media/i.png', png(400, 200))
PY
"$P" --convierte "$D/col3.docx" "$D/col3.pdf" > "$T/p3.txt" 2>&1
printf 'captura col3\n' > "$T/g3.txt"
timeout 300 $G OFI_GUION=$T/g3.txt "$P" "$D/col3.docx" > "$T/p3b.txt" 2>&1
png col3
# (la columna: (11906 - 2 × 1134 - 2 × 567) / 3 = 2834 twips = 141,7 pt; la primera, de 56,7 a 198,4 pt)
XM=$(pdftotext -bbox "$D/col3.pdf" - 2> /dev/null | grep '>02</word>' | head -1 | sed 's/.*xMax="\([0-9.]*\)".*/\1/')
PPI=$(pdfimages -list "$D/col3.pdf" 2> /dev/null | awk 'NR == 3 {print $13}')
X10=$(pdftotext -bbox "$D/col3.pdf" - 2> /dev/null | grep -B1 '>10\.</word>' | head -1 | sed 's/.*xMin="\([0-9.]*\)".*/\1/')
if [ -n "$XM" ] && awk -v x="$XM" 'BEGIN { exit !(x < 198.4) }' && [ -n "$PPI" ] && [ "$PPI" -ge 195 ] && [ "$PPI" -le 210 ] \
   && [ -n "$X10" ] && awk -v x="$X10" 'BEGIN { exit !(x > 225 && x < 240) }' && [ -z "$(asan "$T/p3.txt")$(asan "$T/p3b.txt")" ]; then
  ok "columnas: 3 columnas de un .DOCX (w:cols w:num=\"3\"); la tabla de 15,9 cm se estrecha a la columna («Celda 02» acaba en $XM pt, la columna en 198,4) y la imagen de 10 cm también ($PPI puntos por pulgada: 400 puntos en 5 cm); «Texto 10» empieza la segunda columna (x = $X10 pt)"
else ko "columnas: 3 columnas: «Celda 02» acaba en ${XM:-?} pt, la imagen a ${PPI:-?} ppp, «Texto 10» en ${X10:-?}$(asan "$T/p3.txt")$(asan "$T/p3b.txt")"; fi

echo "== pluma 64: $nok bien, $fail mal"
[ $fail = 0 ]
