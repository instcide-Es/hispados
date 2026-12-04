#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/pruebas_letras.sh [CARPETA] - la Oficina 64, segunda tanda
# (docs/64/HISPA-64.md, «Las letras del sistema y la oficina de hoy, 2.ª
# tanda») en el anfitrión, con ASan y UBSan:
#   1. las letras del sistema (terceros/letras): TrueType, con las letras del
#      español y del catalán, su SHA-256 y su licencia (haz_letras_sis.py
#      --comprueba); LETRAS.TAR y LETRAS2.TAR;
#   2. comun/prueba_letras.c: todas apuntadas sin leerlas, cada familia se
#      lee y es la que dice el índice, la negrita y la cursiva de verdad, la
#      sustitución por medidas (Calibri -> Carlito...), y con solo el juego
#      básico (el de la imagen web);
#   3. Cuentas: cuotas.xlsx y cuotas.ods (ejemplos64/haz_ejemplos.py) con 34
#      fórmulas (SUMA, SI, BUSCARV, BUSCARX, CONTAR.SI, SUMAR.SI.CONJUNTO,
#      MAX.SI.CONJUNTO, UNIRCADENAS, fechas, texto, PAGO, VF, VNA...) dan lo
#      esperado (el .XLSX, sin los valores que trae: los calcula Cuentas); de
#      ida y vuelta (.XLSX -> .ODS -> .XLSX) igual; el PDF con Carlito dentro
#      (la hoja está en Calibri);
#   4. Pluma: carta.docx y carta.odt (Calibri, Cambria, Times New Roman,
#      Arial y Courier New) a PDF con Carlito, Caladea y las Liberation dentro,
#      con su texto (ñ, ¿, ¡, €, l·l), el encabezado y el pie con «Página 1»;
#      guardada otra vez en .DOCX, sigue diciendo Calibri, Times New Roman...;
#   5. el selector de letras de Pluma (el cuadro Fuentes): la lista con cada
#      nombre en su letra, el filtro (De mano) y la vista previa; su
#      pantallazo, en CARPETA/cap.
# Dice «bien»/«MAL» de cada cosa y acaba con «== letras y oficina: N bien, M mal».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
T=${1:-$(mktemp -d)}
rm -rf "$T/w" "$T/cap" "$T/letras" "$T/letrasb" "$T/ej"
mkdir -p "$T/cap" "$T/w/C:/DOCUMENT" "$T/letrasb"
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
echo "== las letras del sistema y la oficina de hoy, 2.ª tanda (ASan y UBSan) =="
# ---- 1. las letras ----
if python3 -I "$AQUI/comun/haz_letras_sis.py" "$RAIZ/terceros/letras" "$T/letras" --comprueba > "$T/l1.txt" 2>&1; then
  ok "terceros/letras: $(tail -1 "$T/l1.txt" | sed 's/^haz_letras_sis: //') (TrueType, con á é í ó ú ü ñ ¿ ¡ € · ç à è ò ï « » º ª, su SHA-256 en LEEME.txt y su licencia)"
else ko "terceros/letras: $(grep -m3 MAL "$T/l1.txt" | paste -sd '|')"; fi
python3 -I "$AQUI/comun/haz_letras_sis.py" "$RAIZ/terceros/letras" "$T/letras" > "$T/l2.txt" 2>&1
cp "$T/letras/LETRAS.TAR" "$T/letrasb/" 2> /dev/null
if [ -f "$T/letras/LETRAS.TAR" ] && [ -f "$T/letras/LETRAS2.TAR" ] && tar tf "$T/letras/LETRAS2.TAR" | grep -q '^licencias/Lato.txt$' && tar tf "$T/letras/LETRAS.TAR" | grep -q '^INDICE.TXT$'; then
  ok "LETRAS.TAR ($(stat -c %s "$T/letras/LETRAS.TAR") octetos, el juego básico) y LETRAS2.TAR ($(stat -c %s "$T/letras/LETRAS2.TAR")), con INDICE.TXT y las licencias dentro"
else ko "no se hacen LETRAS.TAR y LETRAS2.TAR: $(cat "$T/l2.txt" | paste -sd '|')"; fi
# ---- compilar (ASan) ----
if ! nice bash "$AQUI/pluma/anfitrion.sh" "$T/p/pluma" asan > "$T/anf-pluma.txt" 2>&1 \
   || ! nice bash "$AQUI/cuentas/anfitrion.sh" "$T/c/cuentas" asan > "$T/anf-cuentas.txt" 2>&1; then
  ko "no se compilan Pluma o Cuentas: $(grep -h -m3 'error' "$T"/anf-*.txt | paste -sd '|')"
  echo "== letras y oficina: $nok bien, $fail mal"; exit 1
fi
if grep -q "warning" "$T"/anf-*.txt; then ko "avisos al compilar: $(grep -h -m3 warning "$T"/anf-*.txt | paste -sd '|')"; else ok "Pluma y Cuentas se compilan sin avisos (-Wall -Wextra)"; fi
# ---- 2. comun/prueba_letras.c ----
O=$T/p/obj-asan
BF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_HOY"
if gcc $BF -Wall -Wextra -I"$AQUI/comun" -c "$AQUI/comun/prueba_letras.c" -o "$T/prueba_letras.o" 2> "$T/pl.txt" \
   && gcc $BF -o "$T/prueba_letras" "$T/prueba_letras.o" $O/comun_letras.o $O/comun_texto.o $O/comun_ttf.o $O/letras_dejavu.o $O/comun_so_anfitrion.o -lm 2>> "$T/pl.txt"; then
  OFI_LETRAS=$T/letras "$T/prueba_letras" > "$T/pl1.txt" 2>&1
  if tail -1 "$T/pl1.txt" | grep -q ", 0 mal$" && [ -z "$(asan "$T/pl1.txt")" ]; then
    ok "las letras, todas: $(tail -1 "$T/pl1.txt" | sed 's/^== letras: //') ($(grep -m1 'apuntadas' "$T/pl1.txt" | sed 's/^  bien: //'); Calibri con Carlito, Cambria con Caladea, Arial con Liberation Sans, Times New Roman con Liberation Serif, Comic Sans con Comic Neue...)"
  else ko "las letras, todas: $(grep -m4 'MAL' "$T/pl1.txt" | paste -sd '|'); $(tail -1 "$T/pl1.txt")$(asan "$T/pl1.txt")"; fi
  OFI_LETRAS=$T/letrasb "$T/prueba_letras" basico > "$T/pl2.txt" 2>&1
  if tail -1 "$T/pl2.txt" | grep -q ", 0 mal$" && [ -z "$(asan "$T/pl2.txt")" ]; then
    ok "las letras, el juego básico (la imagen web): $(tail -1 "$T/pl2.txt" | sed 's/^== letras: //')"
  else ko "las letras, el juego básico: $(grep -m4 'MAL' "$T/pl2.txt" | paste -sd '|'); $(tail -1 "$T/pl2.txt")$(asan "$T/pl2.txt")"; fi
else ko "no se compila prueba_letras.c: $(grep -m3 error "$T/pl.txt" | paste -sd '|')"; fi
# ---- los ejemplos ----
python3 -I "$AQUI/ejemplos64/haz_ejemplos.py" "$T/ej" > /dev/null
cd "$T/w" || exit 1
cp "$T/ej"/carta.* "$T/ej"/cuotas.* "C:/DOCUMENT/"
# (el .XLSX sin los valores guardados: que los calcule Cuentas)
python3 -I - "C:/DOCUMENT/cuotas.xlsx" "C:/DOCUMENT/sinv.xlsx" << 'PY'
import re, sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as a, zipfile.ZipFile(sys.argv[2], 'w', zipfile.ZIP_DEFLATED) as b:
    for n in a.namelist():
        d = a.read(n)
        if n == 'xl/worksheets/sheet2.xml':
            d = re.sub(rb'(</f>)<v>[^<]*</v>', rb'\1', d).replace(b' t="str"', b'')
        b.writestr(n, d)
PY
export OFI_LETRAS=$T/letras
C=$T/c/cuentas
P=$T/p/pluma
valores() { "$C" --valores "$1" 2>&1 | awk '/^\[Resumen\]/{p=1;next} /^\[/{p=0} p && /^B[0-9]/ && !/^B1=/' | sort; }
ESP=$(sort "$T/ej/cuotas.esperado")
# ---- 3. Cuentas ----
for f in sinv.xlsx cuotas.ods; do
  V=$(valores "C:/DOCUMENT/$f")
  if [ "$V" = "$ESP" ]; then ok "Cuentas: $f, las 34 fórmulas dan lo esperado ($(grep -c . <<< "$V"); p. ej. $(grep -E '^B33=|^B12=|^B26=' <<< "$V" | paste -sd ' '))"
  else ko "Cuentas: $f no da lo esperado: $(diff <(echo "$ESP") <(echo "$V") | grep '^[<>]' | head -6 | paste -sd '|')"; fi
done
"$C" --convierte "C:/DOCUMENT/sinv.xlsx" "C:/DOCUMENT/ida.ods" > "$T/cv1.txt" 2>&1
"$C" --convierte "C:/DOCUMENT/ida.ods" "C:/DOCUMENT/vuelta.xlsx" > "$T/cv2.txt" 2>&1
V1=$(valores "C:/DOCUMENT/ida.ods"); V2=$(valores "C:/DOCUMENT/vuelta.xlsx")
if [ "$V1" = "$ESP" ] && [ "$V2" = "$ESP" ] && unzip -p "C:/DOCUMENT/vuelta.xlsx" xl/worksheets/sheet2.xml | grep -q '_xlfn.XLOOKUP' \
   && unzip -p "C:/DOCUMENT/ida.ods" content.xml | grep -q 'of:=COM.MICROSOFT.XLOOKUP' && [ -z "$(asan "$T/cv1.txt")$(asan "$T/cv2.txt")" ]; then
  ok "Cuentas: de ida y vuelta (.XLSX -> .ODS -> .XLSX), lo mismo; BUSCARX se guarda como _xlfn.XLOOKUP en el .XLSX y COM.MICROSOFT.XLOOKUP en el .ODS (como Excel y LibreOffice)"
else ko "Cuentas: de ida y vuelta no da lo mismo: $(diff <(echo "$ESP") <(echo "$V2") | grep '^[<>]' | head -4 | paste -sd '|')$(asan "$T/cv1.txt")$(asan "$T/cv2.txt")"; fi
"$C" --convierte "C:/DOCUMENT/cuotas.xlsx" "C:/DOCUMENT/cuotas.pdf" > "$T/cv3.txt" 2>&1
FU=$(pdffonts "C:/DOCUMENT/cuotas.pdf" 2> /dev/null | tail -n +3 | awk '{print $1}' | sed 's/^[A-Z]*+//' | sort | paste -sd ' ')
if grep -q "Carlito-Regular" <<< "$FU" && pdftotext "C:/DOCUMENT/cuotas.pdf" - 2> /dev/null | grep -q "Núria Bellver" && [ -z "$(asan "$T/cv3.txt")" ]; then
  ok "Cuentas: el PDF de la hoja en Calibri lleva Carlito dentro (las letras: $FU), con «Núria Bellver»"
else ko "Cuentas: el PDF sin Carlito (las letras: $FU)$(asan "$T/cv3.txt")"; fi
# ---- 4. Pluma ----
for f in docx odt; do
  "$P" --convierte "C:/DOCUMENT/carta.$f" "C:/DOCUMENT/carta-$f.pdf" > "$T/pv-$f.txt" 2>&1
  FU=$(pdffonts "C:/DOCUMENT/carta-$f.pdf" 2> /dev/null | tail -n +3 | awk '{print $1}' | sed 's/^[A-Z]*+//' | sort | paste -sd ' ')
  TX=$(pdftotext "C:/DOCUMENT/carta-$f.pdf" - 2> /dev/null)
  falta=""
  for l in Carlito-Regular Caladea-Bold LiberationSerif LiberationSans LiberationMono; do grep -q "$l" <<< "$FU" || falta="$falta $l"; done
  for t in "murciélago hindú" "¿Vendrás? ¡Te esperamos!" "25 €" "col·legi" "Ñandú, cigüeña" "socia desde 1998" "Página 1" "Circular de diciembre"; do grep -qF "$t" <<< "$TX" || falta="$falta «$t»"; done
  if [ -z "$falta" ] && [ -z "$(asan "$T/pv-$f.txt")" ]; then
    ok "Pluma: carta.$f a PDF con las letras de las mismas medidas dentro ($FU), el texto con ñ, ¿, ¡, € y l·l, la tabla con la celda de dos líneas, el encabezado y «Página 1» en el pie"
  else ko "Pluma: carta.$f a PDF: falta$falta (las letras: $FU)$(asan "$T/pv-$f.txt")"; fi
done
"$P" --convierte "C:/DOCUMENT/carta.docx" "C:/DOCUMENT/vuelta.docx" > "$T/pv3.txt" 2>&1
NOM=$(unzip -p "C:/DOCUMENT/vuelta.docx" word/document.xml 2> /dev/null | grep -o 'w:ascii="[^"]*"' | sort -u | sed 's/w:ascii=//' | tr -d '"' | paste -sd ',')
if grep -q "Calibri" <<< "$NOM" && grep -q "Times New Roman" <<< "$NOM" && grep -q "Cambria" <<< "$NOM" && ! grep -q "Carlito" <<< "$NOM"; then
  ok "Pluma: guardada otra vez en .DOCX, dice las letras de antes ($NOM): se ven con Carlito y Liberation, pero el documento no se cambia"
else ko "Pluma: el .DOCX guardado dice otras letras: $NOM"; fi
# ---- 5. el selector de letras ----
printf 'clicd 400 250\nelige 4\ncaptura selector-todas\ntecla abajo\ntecla abajo\ntecla abajo\ntecla abajo\ncaptura selector-demano\ntecla abajo\ncaptura selector-decorativas\ntecla abajo\ncaptura selector-antigua\ntecla esc\n' > "$T/g5.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g5.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$P" "C:/DOCUMENT/carta.docx" > "$T/p5.txt" 2>&1
TODAS=$(grep -m1 -o 'pluma: letras: [0-9]* en la lista (todas)' "$T/p5.txt")
MANO=$(grep -m1 -o 'pluma: letras: [0-9]* en la lista (manuscritas)' "$T/p5.txt")
DECO=$(grep -m1 -o 'pluma: letras: [0-9]* en la lista (decorativas)' "$T/p5.txt")
ANTI=$(grep -m1 -o 'pluma: letras: [0-9]* en la lista (caligrafía antigua)' "$T/p5.txt")
SIS=$(grep -m1 -o 'pluma: letras: [0-9]* de LETRAS.TAR.*' "$T/p5.txt")
DIF=$(python3 -I "$RAIZ/castel/nucleo64/pantallazo.py" difiere "$T/cap/selector-todas.ppm" "$T/cap/selector-demano.ppm" 340 260 280 240 2> /dev/null)
if grep -q "pluma: letras: 100 de LETRAS.TAR" <<< "$SIS" && [ -n "$TODAS" ] && grep -q "pluma: letras: 9 en la lista" <<< "$MANO" && grep -q "pluma: letras: 9 en la lista" <<< "$DECO" && grep -q "pluma: letras: 15 en la lista" <<< "$ANTI" && [ "${DIF:-0}" -gt 1000 ] && [ -z "$(asan "$T/p5.txt")" ]; then
  ok "el selector de letras de Pluma: ${SIS#pluma: }; el cuadro Fuentes con ${TODAS#pluma: letras: } y, con el filtro, ${MANO#pluma: letras: }, ${DECO#pluma: letras: } y ${ANTI#pluma: letras: } (cambian $DIF puntos de la lista); pantallazos en $T/cap"
else ko "el selector de letras: «$SIS», «$TODAS», «$MANO», cambian ${DIF:-?}$(asan "$T/p5.txt")"; fi
# ---- 6. los sinónimos (Mayús+F7) ----
{ echo UTF-8; tail -n +2 "$RAIZ/terceros/sinonimos/th_es_ES_v2.dat" | iconv -f ISO-8859-1 -t UTF-8; } > "$T/SINONIM.DAT"
printf '{\\rtf1\\ansi{\\fonttbl{\\f0 Calibri;}}\\f0\\fs28 La casa de la asociaci\\'"'"'f3n.\\par}\n' > "C:/DOCUMENT/sin.rtf"
printf 'clic 362 232\ntecla mayus-f7\ncaptura sinonimos\ntecla abajo\ntecla tab\ntecla abajo\ntecla ret\ntecla ctrl-g\n' > "$T/g6.txt"
PLUMA_SINONIMOS=$T/SINONIM.DAT OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g6.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$P" "C:/DOCUMENT/sin.rtf" > "$T/p6.txt" 2>&1
TX=$("$P" --texto "C:/DOCUMENT/sin.rtf" 2>&1)
if grep -q "^pluma: sinónimos de «casa»: 4 significados" "$T/p6.txt" && grep -q "^pluma: sinónimo: «casa» por «edificación»" "$T/p6.txt" && grep -q "La edificación de la asociación" <<< "$TX" && [ -z "$(asan "$T/p6.txt")" ]; then
  ok "Pluma: Sinónimos (Mayús+F7) de «casa»: 4 significados; «arquitectura, edificación...» -> «edificación»: «La edificación de la asociación.» (guardado)"
else ko "Pluma: Sinónimos: $(grep -E 'sinónim|aviso' "$T/p6.txt" | head -3 | paste -sd '|'); texto «$(head -c 80 <<< "$TX")»$(asan "$T/p6.txt")"; fi
# ---- 7. el índice (Añadir > Índice; PLUMA --indice) ----
cp "$T/ej/informe.docx" "C:/DOCUMENT/informe.docx"
printf 'captura indice\ntecla ctrl-g\n' > "$T/g7.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g7.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$P" --indice "C:/DOCUMENT/informe.docx" > "$T/p7.txt" 2>&1
TX=$("$P" --texto "C:/DOCUMENT/informe.docx" 2>&1 | tr -d '\r')
if grep -q "^pluma: índice: 3 títulos" "$T/p7.txt" && [ "$(head -1 <<< "$TX")" = "Índice" ] && grep -qP '^Las cuentas del año\t1$' <<< "$TX" \
   && grep -qP '^Las cuotas de los socios\t2$' <<< "$TX" && grep -qP '^Las actividades\t3$' <<< "$TX" && [ -z "$(asan "$T/p7.txt")" ]; then
  ok "Pluma: el índice de informe.docx (3 títulos de nivel 1 y 2 en 3 páginas): «Las cuentas del año ..... 1», «Las cuotas de los socios ..... 2» (con sangría), «Las actividades ..... 3»; guardado en .DOCX"
else ko "Pluma: el índice: $(grep -E 'índice|aviso' "$T/p7.txt" | head -3 | paste -sd '|'); texto «$(head -4 <<< "$TX" | paste -sd '|')»$(asan "$T/p7.txt")"; fi
# ---- 8. el índice al día al guardar (un salto de página antes de «Las actividades») ----
printf 'tecla ctrl-fin\ntecla arriba\ntecla inicio\ntecla ctrl-r\ntecla ctrl-g\n' > "$T/g8.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g8.txt OFI_VENTANA=1280x800 "$P" "C:/DOCUMENT/informe.docx" > "$T/p8.txt" 2>&1
TX=$("$P" --texto "C:/DOCUMENT/informe.docx" 2>&1 | tr -d '\r')
if grep -q "^pluma: índice al día" "$T/p8.txt" && grep -qP '^Las actividades\t4$' <<< "$TX" && grep -qP '^Las cuotas de los socios\t2$' <<< "$TX" && [ -z "$(asan "$T/p8.txt")" ]; then
  ok "Pluma: el índice se pone al día solo al guardar (un salto de página: «Las actividades ..... 4»); y se vuelve a leer del .DOCX como índice"
else ko "Pluma: el índice no se pone al día: $(grep -E 'índice' "$T/p8.txt" | head -3 | paste -sd '|'); «$(head -4 <<< "$TX" | paste -sd '|')»$(asan "$T/p8.txt")"; fi
# ---- 9. las notas al pie: su texto abajo de la página (y en el .DOCX) ----
cp "$T/ej/informe.docx" "C:/DOCUMENT/nota.docx"
printf 'escribe Según el acta del 3 de noviembre (l·l, ñ, €).\ntecla ret\ncaptura nota\ntecla ctrl-g\n' > "$T/g9.txt"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g9.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$P" --nota "C:/DOCUMENT/nota.docx" > "$T/p9.txt" 2>&1
"$P" --convierte "C:/DOCUMENT/nota.docx" "C:/DOCUMENT/nota.pdf" > "$T/p9b.txt" 2>&1
L1=$(pdftotext -f 1 -l 1 -layout "C:/DOCUMENT/nota.pdf" - 2> /dev/null | grep -v '^\s*$' | tail -1)
if grep -q "^pluma: nota al pie 1: «Según el acta" "$T/p9.txt" && grep -q "^1 *Según el acta del 3 de noviembre (l·l, ñ, €)." <<< "$L1" \
   && unzip -p "C:/DOCUMENT/nota.docx" word/footnotes.xml 2> /dev/null | grep -q "acta del 3 de noviembre" && [ -z "$(asan "$T/p9.txt")$(asan "$T/p9b.txt")" ]; then
  ok "Pluma: la nota al pie (su texto en el cuadro «Nota al pie 1»), abajo de la página 1 en el PDF («$L1») y en word/footnotes.xml"
else ko "Pluma: la nota al pie: $(grep -E 'nota' "$T/p9.txt" | head -2 | paste -sd '|'); última línea de la página 1: «$L1»$(asan "$T/p9.txt")$(asan "$T/p9b.txt")"; fi
# ---- 10. la letra de hoy: un documento y un libro nuevos, en Calibri 11 (con Carlito) ----
printf 'escribe Carta nueva.\ntecla ctrl-g\nescribe nueva\ntecla ret\n' > "$T/g10.txt"
rm -f "C:/DOCUMENT/nueva.PLU"
OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g10.txt OFI_VENTANA=1280x800 "$P" > "$T/p10.txt" 2>&1
"$P" --convierte "C:/DOCUMENT/nueva.PLU" "C:/DOCUMENT/nueva.docx" > /dev/null 2>&1
printf 'a;b\n1;=A2*2\n' > "C:/DOCUMENT/nuevo.csv"
"$C" --convierte "C:/DOCUMENT/nuevo.csv" "C:/DOCUMENT/nuevo.xlsx" > /dev/null 2>&1
if unzip -p "C:/DOCUMENT/nueva.docx" word/document.xml word/styles.xml 2> /dev/null | grep -q 'w:ascii="Calibri"' \
   && unzip -p "C:/DOCUMENT/nuevo.xlsx" xl/styles.xml 2> /dev/null | grep -q '<sz val="11"/><name val="Calibri"/>'; then
  ok "la letra de hoy: el documento nuevo de Pluma y el libro nuevo de Cuentas, en Calibri 11 (se ven con Carlito; Word y Excel, con la suya)"
else ko "la letra de hoy: $(unzip -p "C:/DOCUMENT/nuevo.xlsx" xl/styles.xml 2> /dev/null | grep -o '<font>.\{0,60\}' | head -1)"; fi
# ---- 11. Cuentas: el gráfico de áreas (ejemplos64/areas.guion), guardado y a PDF ----
"$C" --guion "$AQUI/ejemplos64/areas.guion" > "$T/c11.txt" 2>&1
"$C" --convierte "C:/DOCUMENT/areas.HOJ" "C:/DOCUMENT/areas.pdf" >> "$T/c11.txt" 2>&1
NAR=0
if pdftoppm -r 60 -png -f 1 -l 1 "C:/DOCUMENT/areas.pdf" "$T/areas" 2> /dev/null; then
  NAR=$(python3 -I - "$T/areas-1.png" << 'PY'
import sys, zlib, struct
b = open(sys.argv[1], 'rb').read(); i = 8; w = h = 0; dat = b''
while i < len(b):
    n, t = struct.unpack('>I4s', b[i:i + 8]); c = b[i + 8:i + 8 + n]; i += 12 + n
    if t == b'IHDR': w, h, bd, ct = struct.unpack('>IIBB', c[:10])
    if t == b'IDAT': dat += c
r = zlib.decompress(dat); bpp = 3; st = w * bpp; prev = bytearray(st); k = 0; azul = 0
for y in range(h):
    f = r[k]; k += 1; row = bytearray(r[k:k + st]); k += st
    for x in range(st):
        a = row[x - bpp] if x >= bpp else 0; up = prev[x]; c2 = prev[x - bpp] if x >= bpp else 0
        if f == 1: row[x] = (row[x] + a) & 255
        elif f == 2: row[x] = (row[x] + up) & 255
        elif f == 3: row[x] = (row[x] + (a + up) // 2) & 255
        elif f == 4:
            p_ = a + up - c2; pa, pb, pc = abs(p_ - a), abs(p_ - up), abs(p_ - c2)
            row[x] = (row[x] + (a if pa <= pb and pa <= pc else up if pb <= pc else c2)) & 255
    prev = row
    for x in range(0, st, 3):
        if row[x + 2] > 150 and row[x] < 110: azul += 1
print(azul)
PY
)
fi
if grep -q "== 1 bien, 0 mal" "$T/c11.txt" && [ "${NAR:-0}" -gt 1500 ] && [ -z "$(asan "$T/c11.txt")" ]; then
  ok "Cuentas: el gráfico de áreas (dos series, con su trama), guardado en .HOJ y a PDF ($NAR puntos del área azul)"
else ko "Cuentas: el gráfico de áreas: $(tail -2 "$T/c11.txt" | paste -sd '|'), área $NAR$(asan "$T/c11.txt")"; fi
echo "== letras y oficina: $nok bien, $fail mal"
[ $fail = 0 ]
