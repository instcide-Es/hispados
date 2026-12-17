#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/retro/pruebas_retro.sh [CARPETA]
# La retrocompatibilidad de la oficina (comun/retro.h): cada gama abre los
# documentos de todas las anteriores. En el anfitrión, con ASan y UBSan, con
# DOCUMENTOS DE VERDAD (retro/muestras: hechos con los programas de
# Hispa-8086 0.18 y de Hispa-386 0.9.37 dentro de QEMU, por sus propias
# pruebas; LEEME.txt) y comparando con lo que esos mismos programas
# escribieron al exportar (su .TXT, su .CSV, su .RTF) y con lectores aparte,
# en Python, de cada formato (retro/lee_viejos.py):
#   - Pluma: los .PLU de Pluma de Hispa-8086 (letras de la 858, negrita,
#     cursiva, subrayado, alineación, sangría, saltos, márgenes, encabezado y
#     pie) y los textos de DOS en la 858; los .PLU de Hispa-386;
#   - Cuentas: los .CTA y .DIF de Cuentas de Hispa-8086 (valores, fórmulas,
#     formatos, anchos) y los .HOJ de Hispa-386;
#   - Presentaciones y Publicaciones: los .PRE y .PUB de Hispa-386 (textos,
#     listas, notas, imágenes, formas, cadenas, páginas);
#   - Datos: los .BDD de Hispa-386 con su diario .BDJ (tablas, campos, tipos
#     y todos los registros);
#   - Facturas: el FACTURAS.DAT de Hispa-386 (números tal cual, series que
#     siguen sin huecos y con sus cifras, importes al céntimo, IVA incluido,
#     retención, rectificativas, borradores y recibidas);
#   - guardar: la pregunta «Guardar en el formato nuevo», el archivo nuevo
#     al lado y el original sin tocar (octeto a octeto); escribiendo ñ, \ y @;
#   - los estropeados: cortados a cada largo y con octetos cambiados al azar
#     (con semilla): ni un cuelgue ni un aviso de ASan; el que no se abre lo
#     dice en español.
# Dice «bien»/«MAL» y acaba con «N bien, M mal». Con RETRO_HECHO=1 usa los
# programas de CARPETA/bin. RETRO_AZAR=N: cuántos estropeados por formato
# (60). Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
OFI=$(cd "$AQUI/.." && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
T=${1:-$(mktemp -d)}
mkdir -p "$T"; T=$(cd "$T" && pwd)
rm -rf "$T/cfg" "$T/w" "$T/casa" "$T/cap"
mkdir -p "$T/w" "$T/casa" "$T/bin" "$T/cap"
B=$T/bin
M=$AQUI/muestras
LEE="python3 -I $AQUI/lee_viejos.py"
AZAR=${RETRO_AZAR:-60}
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" 2> /dev/null && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
# dónde está la oficina 2 (Hispa-Pentium) o la Oficina 64 (Hispa-64)
if [ -d "$OFI/oficina2" ]; then O2=$OFI/oficina2; GAMA=Hispa-Pentium; else O2=$R/castel/nucleo64/programas/oficina64; GAMA=Hispa-64; fi
echo "== La retrocompatibilidad de la oficina en el anfitrión (ASan y UBSan): $GAMA =="
if [ "${RETRO_HECHO:-0}" != 1 ]; then
  (
    nice "$OFI/pluma/anfitrion.sh" "$B/pluma" asan && nice "$OFI/cuentas/anfitrion.sh" "$B/cuentas" asan || exit 1
    if [ -x "$O2/hacer.sh" ]; then
      for p in PRESENTA PUBLICA DATOS FACTURAS; do nice "$O2/hacer.sh" $p "$B/$p" asan || exit 1; done
    else
      nice "$O2/hazoficina64.sh" "$B" asan || exit 1
    fi
  ) > "$T/haz.txt" 2>&1
  if [ $? != 0 ] || [ ! -x "$B/pluma" ] || [ ! -x "$B/FACTURAS" ]; then
    ko "no se compila: $(grep -m3 'error' "$T/haz.txt" | paste -sd '|')"; echo "== Retrocompatibilidad: $nok bien, $fail mal"; exit 1
  fi
  if grep "warning" "$T/haz.txt" | grep -q "retro\|_386\|_bdd\|f_cta\|f_plu86\|implicit declaration\|_viejo\|nombre_nuevo"; then ko "avisos al compilar: $(grep warning "$T/haz.txt" | grep -m3 'retro\|_386\|_bdd\|f_cta\|f_plu86\|implicit declaration\|_viejo\|nombre_nuevo' | paste -sd '|')"
  else ok "se compilan Pluma, Cuentas, Presentaciones, Publicaciones, Datos y Facturas sin avisos en lo de las gamas de antes"; fi
fi
export OFI_CARPETA=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 HOME=$T/casa ASAN_OPTIONS=detect_leaks=0 OFI_SIN_TRANSICIONES=1
cd "$T/w" || exit 1
sinbom() { sed '1s/^\xef\xbb\xbf//' "$@" | tr -d '\r'; }

# ---- 1. Pluma: los .PLU de Pluma de Hispa-8086 ----
P8=$M/hispa-8086/pluma
# (--texto lo dice por la salida de los avisos)
"$B/pluma" --texto "$P8/CARTA.PLU" > t1.txt 2>&1
if [ "$(sinbom t1.txt)" = "$(sinbom "$P8/CARTA.TXT")" ] && grep -q "Niño á Á € ¡ ¿ç" t1.txt && [ -z "$(asan t1.txt)" ]; then
  ok "Pluma abre el .PLU de Pluma de Hispa-8086: el mismo texto que exportó aquel Pluma (CARTA.TXT), con «Niño á Á € ¡ ¿ç» de la página 858"
else ko "el .PLU de Hispa-8086: $(diff <(sinbom t1.txt) <(sinbom "$P8/CARTA.TXT") | head -3 | paste -sd '|')$(asan t1.txt)"; fi
"$B/pluma" --convierte "$P8/CARTA.PLU" c1.rtf > "$T/e.txt" 2>&1
if grep -q 'Uno .*\\b[ {].*dos' c1.rtf && grep -q '\\ul' c1.rtf && grep -q '\\i[ {0-9]' c1.rtf && "$B/pluma" --info "$P8/CARTA.PLU" 2>&1 | grep -q "Hispa-8086.*3 párrafos" && [ -z "$(asan "$T/e.txt")" ]; then
  ok "su formato: «dos» en negrita, «sub» subrayado y «cur» en cursiva (en el RTF que escribe Pluma 2); 3 párrafos"
else ko "el formato del .PLU de Hispa-8086: $("$B/pluma" --info "$P8/CARTA.PLU" 2>&1 | tail -1)$(asan "$T/e.txt")"; fi
"$B/pluma" --texto "$P8/CARTA.DOS" > t2.txt 2>&1
printf 'Texto de DOS en la 858: \265rbol, \326ndice, \340pera, \351nico, a\244o, 5 \325\r\n' > t858.txt
"$B/pluma" --texto t858.txt > t3.txt 2>&1
if grep -q "Niño á A E ¡ ¿ç" t2.txt && grep -q "Árbol, Índice, Ópera, Único, año, 5 €" t3.txt && [ -z "$(asan t2.txt)$(asan t3.txt)" ]; then
  ok "los textos de DOS: el que exportó aquel Pluma (CARTA.DOS, en la 437, sin Á ni €), y uno en la 858 («Árbol, Índice, Ópera, Único, año, 5 €»: no salen rayas de la 437)"
else ko "los textos de DOS: $(tail -1 t2.txt) | $(tail -1 t3.txt)$(asan t2.txt)$(asan t3.txt)"; fi
# uno hecho a mano con todo lo que tiene el formato (docs/8086/PLUMA.md): márgenes, encabezado, pie, alineaciones, sangría y salto
python3 -I - <<'PY'
cab = bytearray(128)
cab[0:8] = b'PLUMA86\x1a'
cab[8] = 1; cab[9] = 8; cab[10] = 60; cab[11] = 5; cab[12] = 66; cab[13] = 4; cab[14] = 5; cab[15] = 7; cab[16] = 1
enc = 'Asociaci\u00f3n de vecinos'.encode('cp858'); cab[32:32 + len(enc)] = enc
pie = b'P\xa0gina #'; cab[80:80 + len(pie)] = pie
t = b'\x1cT\xa1tulo centrado\r\n' + b'\x1dA la derecha, a\xa4o 2026\r\n' + b'\x1eJustificado con \x02negrita\x02 y \x19cursiva\x19 y \x13subrayado\x13.\r\n'
t += b'\x14\x14Dos pasos de sangr\xa1a\r\n' + b'Antes del salto\r\n\x0c' + b'En otra p\xa0gina: \xb5 \xd6 \xe0 \xe9 \xd5 \xa5 \xa8?\r\n' + b'Col\ttab\r\n'
open('todo.plu', 'wb').write(bytes(cab) + t)
PY
"$B/pluma" --convierte todo.plu todo.rtf > "$T/e.txt" 2>&1; "$B/pluma" --texto todo.plu > todo.txt 2>&1
if grep -q "Título centrado" todo.txt && grep -q "A la derecha, año 2026" todo.txt && grep -q "En otra página: Á Í Ó Ú € Ñ ¿?" todo.txt \
   && grep -q '\\qc' todo.rtf && grep -q '\\qr' todo.rtf && grep -q '\\qj' todo.rtf && grep -q '\\li1440' todo.rtf && grep -q '\\fi720' todo.rtf \
   && grep -q '\\page\|\\pagebb' todo.rtf && grep -q '\\margl1152' todo.rtf && grep -q 'Asociaci' todo.rtf && grep -q 'PAGE' todo.rtf && grep -q '\\pgnstarts7' todo.rtf && [ -z "$(asan "$T/e.txt")" ]; then
  ok "un .PLU de Hispa-8086 con todo: centrado, a la derecha, justificado, dos pasos de sangría (2,54 cm), la sangría de la primera línea, el salto de página, el margen (8 letras), el encabezado, el pie con su número de página y la primera página, la 7"
else ko "el .PLU con todo: $(grep -o '\\q[crj]\|\\li[0-9]*\|\\fi[0-9]*\|\\page[b]*\|\\margl[0-9]*\|\\pgnstarts[0-9]*' todo.rtf | sort -u | paste -sd ' ')$(asan "$T/e.txt")"; fi
# guardar: la pregunta, el nombre nuevo y el original sin tocar; escribiendo ñ, \ y @
cp "$P8/CARTA.PLU" CARTA.PLU
{ echo "tecla ctrl-fin"; echo "escribe  Añadido: ñ, \\ y @"; echo "tecla ctrl-g"; echo "captura pluma-pregunta"; echo "tecla ret"; echo "tecla ctrl-g"; } > g1.txt
OFI_GUION=g1.txt OFI_VENTANA=1024x700 "$B/pluma" CARTA.PLU > "$T/g1.txt" 2>&1
if cmp -s CARTA.PLU "$P8/CARTA.PLU" && [ -f CARTA-2.PLU ] && grep -q "Guardar en el formato nuevo" "$T/g1.txt" && "$B/pluma" --texto CARTA-2.PLU 2>&1 | grep -q 'Añadido: ñ, \\ y @' \
   && "$B/pluma" --texto CARTA-2.PLU 2>&1 | grep -q "En un lugar de la Mancha" && "$B/pluma" --info CARTA-2.PLU 2>&1 | grep -q "Documento de Pluma (.PLU)" && [ ! -f CARTA-3.PLU ] && [ -z "$(asan "$T/g1.txt")" ]; then
  ok "Guardar un .PLU de Hispa-8086: pregunta «Guardar en el formato nuevo», lo deja en CARTA-2.PLU (de Pluma 2, con lo de antes y lo escrito: «ñ, \\ y @»), el original queda octeto a octeto, y el segundo Guardar ya no pregunta"
else ko "guardar el .PLU de Hispa-8086: $(ls | paste -sd ' ') $(grep -m2 'cuadro\|aviso' "$T/g1.txt" | paste -sd '|')$(asan "$T/g1.txt")"; fi
# los de Hispa-386 (ya los leía: que sigan)
bien=1; for f in CARTA ORTO; do "$B/pluma" --texto "$M/hispa-386/pluma/$f.PLU" > p386.txt 2>&1 || bien=0; [ -s p386.txt ] || bien=0; [ -z "$(asan p386.txt)" ] || bien=0; done
if [ $bien = 1 ] && "$B/pluma" --info "$M/hispa-386/pluma/CARTA.PLU" 2>&1 | grep -q "Documento de Pluma"; then ok "los .PLU de Pluma de Hispa-386 (CARTA y ORTO) se siguen abriendo"
else ko "los .PLU de Hispa-386$(asan p386.txt)"; fi

# ---- 2. Cuentas: los .CTA y .DIF de Cuentas de Hispa-8086 ----
C8=$M/hispa-8086/cuentas
"$B/cuentas" --convierte "$C8/S.CTA" s.csv > "$T/e.txt" 2>&1
r=$($LEE compara-cta "$C8/S.TXT" s.csv 2>&1)
if [ "$r" = "iguales 32" ] && [ -z "$(asan "$T/e.txt")" ]; then ok "Cuentas abre el .CTA de Cuentas de Hispa-8086: sus 32 celdas dan lo mismo que imprimió aquel Cuentas (S.TXT): 0,1+0,2=0,3, redondeos, #CIRC, #DIV/0, fechas, 21%"
else ko "el .CTA de Hispa-8086: $r$(asan "$T/e.txt")"; fi
"$B/cuentas" --convierte "$C8/S.CTA" s.hoj > "$T/e.txt" 2>&1
n=0; for f in '=SUMA(A4:C4;5)' '=PROMEDIO(A4:C4)' '=SI(A4>15;1;2)' '=REDONDEAR(2,675;2)' '=A1*10' '=SUMA(A1:C1)' '=ENTERO(-2,5)' '=(C1=0,3)*1' '=MAX(A4:C4)-MIN(A4:C4)' '=CONTAR(A1:D2;A8:D8)'; do grep -qF -- "$f" s.hoj && n=$((n + 1)); done
if [ $n = 10 ] && [ "$("$B/cuentas" --info "$C8/S.CTA" 2>&1 | grep -o '[0-9]* fórmulas')" = "23 fórmulas" ]; then
  ok "sus 23 fórmulas siguen siendo fórmulas: las de hoy tal cual, MEDIA como PROMEDIO, las de VisiCalc pasadas a las de hoy (+A1*10, @SUM(A1...C1), @AVG) y la comparación suelta como número"
else ko "las fórmulas del .CTA: $n de 10; $("$B/cuentas" --info "$C8/S.CTA" 2>&1 | tail -1)"; fi
"$B/cuentas" --convierte "$C8/S.DIF" d.csv > "$T/e.txt" 2>&1
r=$($LEE compara-dif "$C8/S.DIF" d.csv 2>&1)
if [ "$r" = "iguales 32" ] && [ -z "$(asan "$T/e.txt")" ]; then ok "y el .DIF (el de VisiCalc) que escribió: sus 32 valores, uno a uno"
else ko "el .DIF: $r$(asan "$T/e.txt")"; fi
"$B/cuentas" --convierte "$C8/P.CTA" p.csv > "$T/e.txt" 2>&1
if grep -q '0,30 €' p.csv && grep -q "0,30 EUR" "$C8/P.TXT"; then ok "el formato de euros de Hispa-8086 (P.CTA: allí imprimía «0,30 EUR»): «0,30 €»"
else ko "el formato de euros: $(sinbom p.csv | paste -sd '|')"; fi
cp "$C8/S.CTA" S.CTA
{ echo "tecla ctrl-g"; echo "captura cuentas-pregunta"; echo "tecla ret"; } > g2.txt
OFI_GUION=g2.txt OFI_VENTANA=1024x700 "$B/cuentas" S.CTA > "$T/g2.txt" 2>&1
if cmp -s S.CTA "$C8/S.CTA" && [ -f S.HOJ ] && grep -q "Guardar en el formato nuevo" "$T/g2.txt" && grep -q '=SUMA(A4:C4;5)' S.HOJ && [ -z "$(asan "$T/g2.txt")" ]; then
  ok "Guardar un .CTA: pregunta «Guardar en el formato nuevo», lo deja en S.HOJ con sus fórmulas, y el original queda octeto a octeto"
else ko "guardar el .CTA: $(ls S.* | paste -sd ' ')$(asan "$T/g2.txt")"; fi
bien=1; for f in "$M"/hispa-386/cuentas/*.HOJ; do "$B/cuentas" --info "$f" > h.txt 2>&1 || bien=0; grep -q "hojas" h.txt || bien=0; [ -z "$(asan h.txt)" ] || bien=0; done
if [ $bien = 1 ]; then ok "los $(ls "$M"/hispa-386/cuentas/*.HOJ | wc -l) .HOJ de Cuentas de Hispa-386 se siguen abriendo"; else ko "los .HOJ de Hispa-386: $(tail -1 h.txt)"; fi

# ---- 3. Presentaciones: los .PRE de Presentaciones de Hispa-386 ----
PR=$M/hispa-386/presenta
bien=1; cuenta=0; que=""
for f in "$PR"/*.PRE; do
  "$B/PRESENTA" --vuelca "$f" > v.txt 2> "$T/e.txt"
  r=$($LEE compara-lamina "$f" v.txt 2>&1)
  case "$r" in iguales*) cuenta=$((cuenta + 1));; *) bien=0; que="$que $(basename "$f"): $r";; esac
  [ -z "$(asan "$T/e.txt")" ] || { bien=0; que="$que $(basename "$f")$(asan "$T/e.txt")"; }
done
if [ $bien = 1 ] && [ $cuenta -ge 6 ]; then ok "Presentaciones abre los $cuenta .PRE de Hispa-386: las mismas diapositivas, con todos sus textos (títulos, listas con sus niveles), sus notas, sus imágenes y sus formas, cada cosa en su sitio"
else ko "los .PRE:$que"; fi
"$B/PRESENTA" --vuelca "$PR/TEMAS.PRE" > v.txt 2> /dev/null; "$B/PRESENTA" --vuelca "$PR/PASE.PRE" > v2.txt 2> /dev/null; "$B/PRESENTA" --vuelca "$PR/INFORME.PRE" > v3.txt 2> /dev/null
if grep -q "tema Arena" v.txt && grep -q "transicion Deslizar" v2.txt && grep -q "notas: Saludar y presentar el informe" v3.txt && grep -q "5 páginas" v2.txt; then
  ok "el tema (Arena, con su marco doble al fondo), la transición (barrido: Deslizar) y las notas del orador"
else ko "tema, transición o notas: $(head -1 v.txt) | $(grep -m1 transicion v2.txt)"; fi
"$B/PRESENTA" --convierte "$PR/PASE.PRE" pase.hpre > "$T/e.txt" 2>&1; "$B/PRESENTA" --convierte "$PR/PASE.PRE" pase.pdf >> "$T/e.txt" 2>&1
a=$("$B/PRESENTA" --vuelca "$PR/PASE.PRE" 2> /dev/null | grep '^  ' | grep -o ': .*$' | sort); b=$("$B/PRESENTA" --vuelca pase.hpre 2> /dev/null | grep '^  ' | grep -o ': .*$' | sort)
if [ -n "$a" ] && [ "$a" = "$b" ] && pdftotext pase.pdf - 2> /dev/null | grep -q "Banco de tiempo" && [ "$(pdfinfo pase.pdf 2> /dev/null | awk '/^Pages/ {print $2}')" = 5 ] && [ -z "$(asan "$T/e.txt")" ]; then
  ok "pasado a .HPRE dice lo mismo; y en PDF, sus 5 páginas con su texto"
else ko "el .PRE a .HPRE o a PDF$(asan "$T/e.txt")"; fi
cp "$PR/PASE.PRE" PASE.PRE
{ echo "tecla ctrl-g"; echo "captura presenta-pregunta"; echo "tecla ret"; } > g3.txt
OFI_GUION=g3.txt OFI_VENTANA=1024x700 "$B/PRESENTA" PASE.PRE > "$T/g3.txt" 2>&1
if cmp -s PASE.PRE "$PR/PASE.PRE" && [ -f PASE.hpre ] && grep -q "Guardar en el formato nuevo" "$T/g3.txt" && "$B/PRESENTA" --vuelca PASE.hpre 2> /dev/null | grep -q "Quiénes somos" && [ -z "$(asan "$T/g3.txt")" ]; then
  ok "Guardar un .PRE: pregunta «Guardar en el formato nuevo», lo deja en PASE.hpre, y el original queda octeto a octeto"
else ko "guardar el .PRE: $(ls PASE* | paste -sd ' ') $(grep -m1 'cuadro' "$T/g3.txt")$(asan "$T/g3.txt")"; fi

# ---- 4. Publicaciones: los .PUB de Publicaciones de Hispa-386 ----
PU=$M/hispa-386/publica
bien=1; cuenta=0; que=""
for f in "$PU"/*.PUB; do
  case "$(basename "$f")" in ROTO.PUB|NOVALE.PUB|LLENO.PUB|TOPE.PUB) continue;; esac
  "$B/PUBLICA" --vuelca "$f" > v.txt 2> "$T/e.txt"
  r=$($LEE compara-lamina "$f" v.txt 2>&1)
  case "$r" in iguales*) cuenta=$((cuenta + 1));; *) bien=0; que="$que $(basename "$f"): $r";; esac
  [ -z "$(asan "$T/e.txt")" ] || { bien=0; que="$que $(basename "$f")$(asan "$T/e.txt")"; }
done
if [ $bien = 1 ] && [ $cuenta -ge 15 ]; then ok "Publicaciones abre los $cuenta .PUB de Hispa-386: sus páginas, sus cajas de texto, sus formas, sus líneas y sus imágenes, cada cosa en su sitio"
else ko "los .PUB ($cuenta):$que"; fi
"$B/PUBLICA" --vuelca "$PU/CADENA.PUB" > v.txt 2> /dev/null
if grep -q " sigue [0-9]" v.txt; then ok "las cajas encadenadas (CADENA.PUB): el texto que no cabe sigue en la otra"; else ko "la cadena de cajas: $(paste -sd '|' v.txt | cut -c1-300)"; fi
"$B/PUBLICA" --convierte "$PU/CARTEL.PUB" cartel.pdf > "$T/e.txt" 2>&1
if pdftotext cartel.pdf - 2> /dev/null | grep -q "GRAN FIESTA" && pdftotext cartel.pdf - | grep -q "¡Ven!" && [ -z "$(asan "$T/e.txt")" ]; then ok "el cartel de Hispa-386, en PDF: «GRAN FIESTA», «¡Ven!»"
else ko "el cartel en PDF$(asan "$T/e.txt")"; fi
for f in ROTO NOVALE; do "$B/PUBLICA" --vuelca "$PU/$f.PUB" > v.txt 2>&1; echo "$? $(tail -1 v.txt)" > r$f.txt; done
if grep -q "^1 .*cortado o estropeado" rROTO.txt && grep -q "^1 " rNOVALE.txt && [ -z "$(asan rROTO.txt)" ]; then ok "los estropeados de las pruebas de Hispa-386 (ROTO.PUB, NOVALE.PUB) no se abren, y se dice por qué"
else ko "ROTO.PUB o NOVALE.PUB: $(cat rROTO.txt) | $(cat rNOVALE.txt)"; fi
cp "$PU/CARTEL.PUB" CARTEL.PUB
{ echo "tecla ctrl-g"; echo "captura publica-pregunta"; echo "tecla ret"; } > g4.txt
OFI_GUION=g4.txt OFI_VENTANA=1024x700 "$B/PUBLICA" CARTEL.PUB > "$T/g4.txt" 2>&1
if cmp -s CARTEL.PUB "$PU/CARTEL.PUB" && [ -f CARTEL.hpub ] && grep -q "Guardar en el formato nuevo" "$T/g4.txt" && "$B/PUBLICA" --vuelca CARTEL.hpub 2> /dev/null | grep -q "GRAN FIESTA" && [ -z "$(asan "$T/g4.txt")" ]; then
  ok "Guardar un .PUB: pregunta «Guardar en el formato nuevo», lo deja en CARTEL.hpub, y el original queda octeto a octeto"
else ko "guardar el .PUB: $(ls CARTEL* | paste -sd ' ')$(asan "$T/g4.txt")"; fi

# ---- 5. Datos: los .BDD de Datos de Hispa-386 ----
DA=$M/hispa-386/datos
bien=1; que=""; tot=0
for f in COPIA CLUB SOCIOS DIARIO; do
  rm -f $f.sqlite
  "$B/DATOS" --bdd-a-base "$DA/$f.BDD" $f.sqlite > c.txt 2> "$T/e.txt" || { bien=0; que="$que $f: $(tail -1 "$T/e.txt")"; continue; }
  for t in $($LEE tablas-bdd "$DA/$f.BDD"); do
    "$B/DATOS" --exporta $f.sqlite "$t" x.csv > /dev/null 2>> "$T/e.txt"
    r=$($LEE compara-bdd "$DA/$f.BDD" "$t" x.csv 2>&1)
    case "$r" in iguales*) tot=$((tot + ${r#iguales }));; *) bien=0; que="$que $f/$t: $r";; esac
  done
  [ -z "$(asan "$T/e.txt")" ] || { bien=0; que="$que $f$(asan "$T/e.txt")"; }
done
if [ $bien = 1 ] && [ $tot -ge 6000 ]; then ok "Datos pasa a SQLite las cuatro bases .BDD de Hispa-386: todas sus tablas, con sus campos y sus tipos, y sus $tot registros iguales uno a uno (textos con ñ, números con decimales, fechas, sí o no, textos largos)"
else ko "los .BDD ($tot registros):$que"; fi
"$B/DATOS" --exporta DIARIO.sqlite Socios x.csv > /dev/null 2>&1
cp "$DA/DIARIO.BDD" SOLO.BDD; rm -f SOLO.sqlite; "$B/DATOS" --bdd-a-base SOLO.BDD SOLO.sqlite > c2.txt 2>&1
if grep -q "Marta;Vidal" x.csv && grep -q "Berta;Marta" x.csv && grep -q "0 registros" c2.txt; then ok "el diario (.BDJ) se aplica: los dos socios que solo estaban en él (Marta Vidal y la Berta cambiada) están; sin el diario, la tabla saldría vacía"
else ko "el diario .BDJ: $(sinbom x.csv | paste -sd '|') / $(tail -1 c2.txt)"; fi
"$B/DATOS" --exporta COPIA.sqlite muchos x.csv > /dev/null 2>&1
if [ "$(sinbom x.csv | tail -n +2 | wc -l)" = 3000 ] && [ "$(sinbom x.csv | tail -n +2 | cut -d';' -f1,3 | head -3 | paste -sd ' ')" = "$(tr -d '\r' < "$DA/MUCHOS.CSV" | tail -n +2 | cut -d';' -f1,3 | head -3 | paste -sd ' ')" ]; then
  ok "la tabla de 3.000 registros, entera, y como en el CSV que exportó aquel Datos (MUCHOS.CSV)"
else ko "la tabla de 3.000: $(sinbom x.csv | wc -l) líneas"; fi
"$B/DATOS" --bdd-a-base "$DA/COPIA.BDD" COPIA.sqlite > c.txt 2>&1; r1=$?
if [ $r1 != 0 ] && grep -q "no se pisa" c.txt; then ok "una base ya convertida no se pisa (se dice)"; else ko "convertir encima de una que ya está: $r1 $(tail -1 c.txt)"; fi
cp "$DA/SOCIOS.BDD" SOCIOS.BDD; rm -f SOCIOS.sqlite
{ echo "captura datos-pregunta"; echo "tecla ret"; echo "captura datos-convertida"; } > g5.txt
OFI_GUION=g5.txt OFI_VENTANA=1024x700 "$B/DATOS" SOCIOS.BDD > "$T/g5.txt" 2>&1
if cmp -s SOCIOS.BDD "$DA/SOCIOS.BDD" && [ -f SOCIOS.sqlite ] && grep -q "Guardar en el formato nuevo" "$T/g5.txt" && grep -q "convertida .*2 tablas, 4 registros" "$T/g5.txt" && "$B/DATOS" --tablas SOCIOS.sqlite 2> /dev/null | grep -q "Socios (3)" && [ -z "$(asan "$T/g5.txt")" ]; then
  ok "abrir un .BDD en la ventana: pregunta «Guardar en el formato nuevo», hace SOCIOS.sqlite (2 tablas, 4 registros) y lo abre; el original queda octeto a octeto"
else ko "abrir el .BDD en la ventana: $(ls SOCIOS* | paste -sd ' ') $(grep -m2 'cuadro\|convert' "$T/g5.txt" | paste -sd '|')$(asan "$T/g5.txt")"; fi
{ echo "captura datos-otra"; echo "tecla ret"; } > g5b.txt
OFI_GUION=g5b.txt OFI_VENTANA=1024x700 "$B/DATOS" SOCIOS.BDD > "$T/g5b.txt" 2>&1
if grep -q "cuadro «Base de Datos de Hispa-386»" "$T/g5b.txt" && grep -q "datos: base .*SOCIOS.sqlite" "$T/g5b.txt" && [ ! -f SOCIOS-2.sqlite ] && [ -z "$(asan "$T/g5b.txt")" ]; then ok "y la segunda vez dice que ya hay una convertida y abre esa (lo de serie), sin hacer otra"
else ko "abrir otra vez el .BDD: $(ls SOCIOS* | paste -sd ' ')$(asan "$T/g5b.txt")"; fi

# ---- 6. Facturas: el FACTURAS.DAT de Facturas de Hispa-386 ----
FA=$M/hispa-386/facturas
bien=1; que=""; tot=0
for i in 1 2 3 4 5 6 7 8 9; do
  "$B/FACTURAS" --vuelca "$FA/FACTURA$i.DAT" > f$i.fac 2> "$T/e.txt" || { bien=0; que="$que $i: no se abre: $(tail -1 f$i.fac)"; continue; }
  "$B/FACTURAS" --csv f$i.fac e$i.csv > /dev/null 2>> "$T/e.txt"; "$B/FACTURAS" --recibidas f$i.fac r$i.csv > /dev/null 2>> "$T/e.txt"
  r=$($LEE compara-fac "$FA/FACTURA$i.DAT" f$i.fac e$i.csv r$i.csv 2>&1)
  case "$r" in iguales*) tot=$((tot + ${r#iguales }));; *) bien=0; que="$que $i: $r";; esac
  [ -z "$(asan "$T/e.txt")" ] || { bien=0; que="$que $i$(asan "$T/e.txt")"; }
done
if [ $bien = 1 ] && [ $tot -ge 20 ]; then
  ok "Facturas abre los nueve FACTURAS.DAT de Hispa-386 (versiones 1 y 2): sus $tot facturas, cada una con su número TAL CUAL, su fecha, su cliente, sus líneas y su base, su IVA, su retención y su total AL CÉNTIMO (contra las cuentas de aquel programa rehechas aparte); los borradores, de borradores; las recibidas, a las recibidas; y el libro escrito se vuelve a abrir igual"
else ko "los FACTURAS.DAT ($tot):$que"; fi
r=$($LEE compara-csv386 "$FA/EMITIDA1.CSV" e1.csv 2>&1); r5=$($LEE compara-csv386 "$FA/EMITIDA5.CSV" e5.csv 2>&1)
if [ "$r" = "iguales 2" ] && [ "$r5" = "iguales 6" ]; then ok "y como en el CSV que exportó aquel Facturas (EMITIDAS.CSV): los mismos números, bases, IVA, retenciones y totales (2 y 6 facturas; con las repetidas de la versión 1)"
else ko "contra EMITIDAS.CSV: $r | $r5"; fi
# la serie sigue sin huecos y con sus cifras: tras 2026-001 y 2026-002, la 2026-003 (no 2026-0003, y nada renumerado)
cp f1.fac serie.fac
n1=$("$B/FACTURAS" --nueva serie.fac 2026- - 0 2> /dev/null | grep -o 'Borrador [0-9]*'); "$B/FACTURAS" --linea serie.fac "$n1" "Cosa nueva" 1 10 > /dev/null 2>&1
e=$(env -u OFI_FECHA_FIJA "$B/FACTURAS" --emite serie.fac "$n1" 2>&1 | tail -1)   # (con la fecha de hoy de verdad: las de la muestra son del 09/12/2026)
if grep -q "es 2026-003$" <<< "$e" && [ "$("$B/FACTURAS" --comprueba serie.fac 2>&1 | tail -1)" = "comprueba: bien" ] && grep -q "^numero=2026-001$" serie.fac && grep -q "^numero=2026-002$" serie.fac && grep -q "^cifras=3$" serie.fac; then
  ok "la serie de Hispa-386 sigue donde iba y con sus cifras: tras 2026-001 y 2026-002, la nueva es 2026-003 (no 2026-0003); sin huecos, y las de antes con su número"
else ko "la serie que sigue: $e / $("$B/FACTURAS" --comprueba serie.fac 2>&1 | tail -1)"; fi
# las repetidas de la versión 1: en la serie de las de antes, que no admite nuevas
cp f5.fac hist.fac; n1=$("$B/FACTURAS" --nueva hist.fac ANT- - 0 2> /dev/null | grep -o 'Borrador [0-9]*'); "$B/FACTURAS" --linea hist.fac "$n1" "Cosa" 1 10 > /dev/null 2>&1
e=$(env -u OFI_FECHA_FIJA "$B/FACTURAS" --emite hist.fac "$n1" 2>&1 | tail -1)
if [ "$(grep -c '^numero=2026-007$' f5.fac)" = 2 ] && [ "$(grep -c '^numero=2026-009$' f5.fac)" = 3 ] && grep -q "^historica=1$" f5.fac && grep -q "no admite facturas nuevas" <<< "$e"; then
  ok "las de número repetido (de la versión 1: dos 2026-007 y tres 2026-009) se conservan las cinco con su número, en la serie de las de antes, que no admite facturas nuevas"
else ko "las repetidas: $(grep -c '^numero=2026-007$' f5.fac) y $(grep -c '^numero=2026-009$' f5.fac); $e"; fi
# el original no se toca: ni por las órdenes ni al guardar en la ventana
cp "$FA/FACTURA1.DAT" FACTURAS.DAT
e=$("$B/FACTURAS" --nueva FACTURAS.DAT 2026- - 0 2>&1 | tail -1)
{ echo "tecla ctrl-g"; echo "captura facturas-pregunta"; echo "tecla ret"; } > g6.txt
OFI_GUION=g6.txt OFI_VENTANA=1024x700 "$B/FACTURAS" FACTURAS.DAT > "$T/g6.txt" 2>&1
if cmp -s FACTURAS.DAT "$FA/FACTURA1.DAT" && grep -q "no se toca" <<< "$e" && [ -f FACTURAS.fac ] && grep -q "Guardar en el formato nuevo" "$T/g6.txt" && grep -q "^numero=2026-002$" FACTURAS.fac && [ -z "$(asan "$T/g6.txt")" ]; then
  ok "el FACTURAS.DAT no se toca: las órdenes que cambian se niegan, y Guardar en la ventana pregunta «Guardar en el formato nuevo» y lo deja en FACTURAS.fac; el original queda octeto a octeto"
else ko "guardar el FACTURAS.DAT: $e / $(ls FACTURAS* | paste -sd ' ')$(asan "$T/g6.txt")"; fi
{ echo "tecla ctrl-g"; echo "tecla ret"; } > g6b.txt
cp FACTURAS.fac antes.fac
OFI_GUION=g6b.txt OFI_VENTANA=1024x700 "$B/FACTURAS" FACTURAS.DAT > "$T/g6b.txt" 2>&1
if cmp -s FACTURAS.fac antes.fac && [ -f FACTURAS-2.fac ] && [ -z "$(asan "$T/g6b.txt")" ]; then ok "y un .FAC que ya está no se pisa nunca: la segunda vez va a FACTURAS-2.fac"
else ko "el .FAC que ya estaba: $(ls FACTURAS* | paste -sd ' ')$(asan "$T/g6b.txt")"; fi

# las recibidas, en la ventana (el cuadro «Facturas recibidas»: verlas, pagada o pendiente; en Hispa-Pentium, por el menú Archivo)
if [ "$GAMA" = Hispa-Pentium ]; then
  cp f1.fac rec.fac
  { echo "tecla alt-a"; echo "elige 8"; echo "captura facturas-recibidas"; echo "tecla tab"; echo "tecla espacio"; echo "tecla esc"; echo "tecla ctrl-g"; } > g7.txt
  OFI_GUION=g7.txt OFI_VENTANA=1024x700 "$B/FACTURAS" rec.fac > "$T/g7.txt" 2>&1
  if grep -q "facturas: recibidas: 1, 65,70 en total, 0,00 pendientes" "$T/g7.txt" && grep -q "facturas: recibidas: 1, 65,70 en total, 65,70 pendientes" "$T/g7.txt" \
     && sed -n '/\[recibida\]/,$p' rec.fac | grep -q "^cobrada=0$" && sed -n '/\[recibida\]/,$p' f1.fac | grep -q "^cobrada=1$" && [ -z "$(asan "$T/g7.txt")" ]; then
    ok "las recibidas, en la ventana (Archivo > Las facturas recibidas...): la de la luz (65,70 €, pagada); con «Pagada o pendiente» pasa a pendiente, y se guarda"
  else ko "el cuadro de las recibidas: $(grep -a 'recibidas\|cuadro' "$T/g7.txt" | tail -3 | paste -sd '|')$(asan "$T/g7.txt")"; fi
fi

# ---- 7. Los de Hispa-Pentium (la oficina 2): Hispa-64 los hereda ----
HP=$M/hispa-pentium
n=0; que=""
"$B/pluma" --texto "$HP/CARTA.PLU" 2>&1 | grep -q 'Añadido: ñ, \\ y @' && n=$((n + 1)) || que="$que PLU"
"$B/cuentas" --convierte "$HP/S.HOJ" hp.csv > /dev/null 2>&1; [ "$($LEE compara-cta "$C8/S.TXT" hp.csv 2>&1)" = "iguales 32" ] && n=$((n + 1)) || que="$que HOJ"
"$B/PRESENTA" --vuelca "$HP/PASE.hpre" 2> /dev/null | grep -q "Banco de tiempo" && n=$((n + 1)) || que="$que HPRE"
"$B/PUBLICA" --vuelca "$HP/CARTEL.hpub" 2> /dev/null | grep -q "GRAN FIESTA" && n=$((n + 1)) || que="$que HPUB"
"$B/DATOS" --tablas "$HP/SOCIOS.sqlite" 2> /dev/null | grep -q "Socios (3)" && n=$((n + 1)) || que="$que SQLITE"
[ "$("$B/FACTURAS" --comprueba "$HP/SERIE.fac" 2>&1 | tail -1)" = "comprueba: bien" ] && "$B/FACTURAS" --vuelca "$HP/SERIE.fac" 2> /dev/null | grep -q "^numero=2026-003$" && n=$((n + 1)) || que="$que FAC(serie)"
[ "$("$B/FACTURAS" --vuelca "$HP/ANTES.fac" 2> /dev/null | grep -c '^numero=2026-009$')" = 3 ] && n=$((n + 1)) || que="$que FAC(antes)"
"$B/FACTURAS" --recibidas "$HP/RECIBIDA.fac" hr.csv > /dev/null 2>&1; [ "$(sinbom hr.csv | wc -l)" = 2 ] && n=$((n + 1)) || que="$que FAC(recibidas)"
if [ $n = 8 ]; then ok "los documentos de la oficina 2 de Hispa-Pentium (.PLU y .HOJ de Pluma 2 y Cuentas 2, .HPRE, .HPUB, .SQLITE y los .FAC con las series de tres cifras, la serie de las de antes y las recibidas) se abren igual"
else ko "los de Hispa-Pentium: fallan$que"; fi

# ---- 8. Los estropeados: cortados y con octetos cambiados ----
prueba_rotos() {   # NOMBRE MUESTRA ORDEN...: corta y cambia; ni cuelgues ni ASan
  local nombre=$1 muestra=$2; shift 2
  local n=0 mal=0 f que=""
  rm -rf rotos; mkdir rotos
  python3 -I "$AQUI/lee_viejos.py" estropea "$muestra" rotos "$AZAR" > /dev/null
  for f in rotos/*; do
    n=$((n + 1))
    rm -f rotos.sal.*
    timeout 20 "$@" "$f" rotos.sal.x > "$T/r.txt" 2>&1; cod=$?
    if [ $cod -ge 124 ] || grep -q "Sanitizer\|runtime error" "$T/r.txt"; then mal=$((mal + 1)); [ -z "$que" ] && que="$(basename "$f"): $cod $(grep -m1 'Sanitizer\|runtime error' "$T/r.txt")" && cp "$f" "$T/roto-$nombre.bin"; fi
  done
  if [ $mal = 0 ] && [ $n -gt 20 ]; then ok "$nombre: $n archivos estropeados (cortados a cada largo y con octetos cambiados): ni un cuelgue ni un aviso de ASan"
  else ko "$nombre: $mal de $n estropeados rompen el programa: $que (queda en $T/roto-$nombre.bin)"; fi
}
prueba_rotos ".PLU de Hispa-8086" "$P8/CARTA.PLU" "$B/pluma" --convierte
prueba_rotos ".CTA de Hispa-8086" "$C8/S.CTA" "$B/cuentas" --convierte
prueba_rotos ".DIF de Hispa-8086" "$C8/S.DIF" "$B/cuentas" --convierte
prueba_rotos ".PRE de Hispa-386" "$PR/DISENOS.PRE" "$B/PRESENTA" --vuelca
prueba_rotos ".PUB de Hispa-386" "$PU/IMAGEN.PUB" "$B/PUBLICA" --vuelca
printf '#!/bin/bash\nrm -f rotos.sqlite\nexec "%s" --bdd-a-base "$1" rotos.sqlite\n' "$B/DATOS" > rotos_bdd.sh; chmod +x rotos_bdd.sh
prueba_rotos ".BDD de Hispa-386" "$DA/SOCIOS.BDD" ./rotos_bdd.sh
prueba_rotos "FACTURAS.DAT de Hispa-386" "$FA/FACTURA1.DAT" "$B/FACTURAS" --vuelca
# un .BDD cortado no deja una base a medias; un FACTURAS.DAT cortado no se da por bueno a trozos
head -c 300 "$DA/SOCIOS.BDD" > corta.bdd; rm -f corta.sqlite; "$B/DATOS" --bdd-a-base corta.bdd corta.sqlite > c.txt 2>&1; r1=$?
head -c 2000 "$FA/FACTURA1.DAT" > corta.dat; "$B/FACTURAS" --vuelca corta.dat > c2.txt 2>&1; r2=$?
if [ $r1 != 0 ] && [ ! -f corta.sqlite ] && grep -q "cortada o estropeada" c.txt && [ $r2 != 0 ] && grep -q "cortado o estropeado" c2.txt; then
  ok "un .BDD cortado no se convierte ni deja una base a medias, y un FACTURAS.DAT cortado no se abre (no se da por buena una parte); los dos lo dicen en español"
else ko "los cortados: $r1 $(tail -1 c.txt) | $r2 $(tail -1 c2.txt)"; fi

echo "== Retrocompatibilidad ($GAMA): $nok bien, $fail mal"
[ $fail = 0 ]
