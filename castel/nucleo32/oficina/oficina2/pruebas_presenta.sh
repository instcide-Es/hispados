#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/pruebas_presenta.sh [CARPETA]
# Presentaciones (PRESENTA) en el anfitrión, con ASan y UBSan: las plantillas,
# el PDF (y con notas), .ODP y .PPTX de ida y vuelta, las muestras hechas
# con LibreOffice (muestras/presenta: .ODP y .PPTX), que LibreOffice abra lo
# que escribe Presentaciones (si está soffice), y la ventana con guiones:
# escribir en un cuadro (con ñ, \ y @), añadir una forma y moverla, el tema,
# deshacer, guardar; el clasificador arrastrando; el pase con la vista del
# orador; el guardado automático, un cierre de golpe y la recuperación; y
# las capturas a 1024×700 y 800×546, claro y oscuro.
# Dice «bien»/«MAL» y acaba con «N bien, M mal». Con PRESENTA_HECHO=1, usa
# el que haya en CARPETA/bin. Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
T=${1:-$(mktemp -d)}
mkdir -p "$T"; T=$(cd "$T" && pwd)
rm -rf "$T/cfg" "$T/w" "$T/cap" "$T/casa"
mkdir -p "$T/cap" "$T/w" "$T/casa"
B=$T/bin
M=$AQUI/muestras/presenta
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
echo "== Presentaciones en el anfitrión (ASan y UBSan) =="
if [ "${PRESENTA_HECHO:-0}" != 1 ]; then
  if ! { mkdir -p "$B" && nice "$AQUI/hacer.sh" PRESENTA "$B/PRESENTA" asan; } > "$T/haz.txt" 2>&1; then
    ko "no se compila: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "== Presentaciones: $nok bien, $fail mal"; exit 1
  fi
  if grep "warning" "$T/haz.txt" | grep -q "presenta\|lamina\|o64"; then ko "avisos al compilar: $(grep warning "$T/haz.txt" | grep -m3 'presenta\|lamina\|o64' | paste -sd '|')"
  else ok "se compila sin avisos (-Wall -Wextra): $(tail -1 "$T/haz.txt")"; fi
fi
# (vuelta de Claude 1, 10/12/2026) el «original=» de una copia de recuperación,
# a solas (ruta_original.c): en Hispa-Pentium «/» separa, «\\», «\.\» y los
# trozos acabados en punto o espacio no valen; fuera, rutas de Linux sin «..»
if gcc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=undefined -o "$T/prueba_original" \
     "$AQUI/prueba_original.c" "$AQUI/ruta_original.c" > "$T/po.txt" 2>&1 && "$T/prueba_original" >> "$T/po.txt" 2>&1; then
  ok "el original= de la recuperación (ruta_original.c): $(tail -1 "$T/po.txt") («/HISPA/NUCLEO.BIN», «C:\\HISPA/NUCLEO.BIN», «C:\\.\\HISPA», la carpeta de Bea... no valen)"
else ko "el original= de la recuperación: $(grep -m4 'MAL\|error\|bien,' "$T/po.txt" | paste -sd '|')"; fi
export OFI_CARPETA=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 HOME=$T/casa ASAN_OPTIONS=detect_leaks=0 OFI_SIN_TRANSICIONES=1
P=$B/PRESENTA
cd "$T/w" || exit 1
# ---- 1. las plantillas y el PDF ----
bienp=1
for i in 0 1 2 3 4; do "$P" --plantilla $i p$i.hpre > "$T/pl.txt" 2>&1 || bienp=0; done
n2=$("$P" --vuelca p2.hpre 2> /dev/null | grep -c '^pagina')
if [ $bienp = 1 ] && [ "$n2" = 6 ] && "$P" --vuelca p2.hpre | grep -q "Orden del día" && "$P" --vuelca p2.hpre | grep -q "tema Asociación"; then
  ok "las cinco plantillas (la de la asamblea: 6 diapositivas, «Orden del día», el tema «Asociación»)"
else ko "las plantillas: $n2 diapositivas$(asan "$T/pl.txt")"; fi
"$P" --convierte p1.hpre p1.pdf > "$T/c.txt" 2>&1; "$P" --convierte p1.hpre p1n.pdf --notas >> "$T/c.txt" 2>&1
t1=$(pdftotext p1.pdf - 2> /dev/null); pg=$(pdfinfo p1.pdf 2> /dev/null | awk '/^Pages/ {print $2}'); pgn=$(pdfinfo p1n.pdf 2> /dev/null | awk '/^Page size/ {print $3 "x" $5}')
if [ "$pg" = 6 ] && grep -q "De qué vamos a hablar" <<< "$t1" && grep -q "• Lo primero" <<< "$t1" && qpdf --check p1.pdf > /dev/null 2>&1 \
   && pdftotext p1n.pdf - | grep -q "Diapositiva 2 de 6" && [ "$pgn" = "595.3x841.9" ] && [ -z "$(asan "$T/c.txt")" ]; then
  ok "el PDF: 6 páginas, el texto con sus viñetas (pdftotext), qpdf --check; con las notas: A4 y «Diapositiva 2 de 6»"
else ko "el PDF: $pg páginas, notas $pgn$(asan "$T/c.txt")"; fi
# ---- 2. .ODP y .PPTX de ida y vuelta ----
for f in odp pptx; do
  "$P" --convierte p2.hpre ida.$f > /dev/null 2>&1 && "$P" --convierte ida.$f vuelta-$f.hpre > "$T/c.txt" 2>&1
  a=$("$P" --vuelca p2.hpre | grep '^  ' | grep -o ': .*$' | sort); b=$("$P" --vuelca vuelta-$f.hpre 2> /dev/null | grep '^  ' | grep -o ': .*$' | sort)
  if [ -n "$a" ] && [ "$a" = "$b" ] && [ -z "$(asan "$T/c.txt")" ]; then ok "${f^^} de ida y vuelta: los mismos textos en las mismas diapositivas"
  else ko "${f^^} de ida y vuelta: $(diff <(echo "$a") <(echo "$b") | head -3 | paste -sd '|')$(asan "$T/c.txt")"; fi
done
# ---- 3. las muestras hechas con LibreOffice ----
for f in odp pptx; do
  v=$("$P" --vuelca "$M/muestra.$f" 2> "$T/m.txt")
  if grep -q "^documento: presentación, 2 páginas, 1 imágenes" <<< "$v" && grep -q "transicion Fundido" <<< "$v" && grep -q "transicion Cortina" <<< "$v" \
     && grep -q "notas: Recordar que hay que llevar agua." <<< "$v" && grep -q "Salida a las 8:00\\\\n\\\\tdesde la plaza" <<< "$v" \
     && grep -q "forma .* (Elipse).*¡Apúntate!" <<< "$v" && grep -q "forma .* (Línea)" <<< "$v" && grep -q "Excursión a Peñíscola" <<< "$v" && [ -z "$(asan "$T/m.txt")" ]; then
    ok "la muestra .${f^^} de LibreOffice: 2 diapositivas, la imagen, la elipse con su texto, la línea, la lista con su nivel, las notas y las transiciones"
  else ko "la muestra .${f^^}: $(head -c 300 <<< "$v" | paste -sd '|')$(asan "$T/m.txt")"; fi
done
# ---- 4. LibreOffice abre lo de Presentaciones (si está) ----
if command -v soffice > /dev/null; then
  mkdir -p lo
  timeout 240 nice -n 15 soffice -env:UserInstallation=file://$T/loperfil --headless --convert-to pdf --outdir lo ida.odp > /dev/null 2>&1
  mv lo/ida.pdf lo/ida-odp.pdf 2> /dev/null
  timeout 240 nice -n 15 soffice -env:UserInstallation=file://$T/loperfil --headless --convert-to pdf --outdir lo ida.pptx > /dev/null 2>&1
  a=$(pdfinfo lo/ida-odp.pdf 2> /dev/null | awk '/^Pages/ {print $2}'); b=$(pdfinfo lo/ida.pdf 2> /dev/null | awk '/^Pages/ {print $2}')
  if [ "$a" = 6 ] && [ "$b" = 6 ] && pdftotext lo/ida.pdf - | grep -q "Orden del día"; then ok "LibreOffice abre el .ODP y el .PPTX de Presentaciones (6 diapositivas cada uno, con su texto)"
  else ko "LibreOffice: .ODP $a páginas, .PPTX $b"; fi
else echo "  (sin soffice: no se mira si LibreOffice abre lo de aquí)"; fi
# ---- 5. la ventana ----
# (la cara clásica de Hispa-Pentium: los menús desplegables y la barra de
# herramientas, donde diga el programa, no en puntos fijos: pruebas_menus.sh)
. "$AQUI/pruebas_menus.sh"
: > g0.txt; OFI_GUION=g0.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" p1.hpre > "$T/g0.txt" 2>&1
menus_lee "$T/g0.txt"
read -r VX VY VE <<< "$(grep -m1 'presenta: vista' "$T/g0.txt" | awk '{print $3, $4, $5}')"
px() { echo $((VX + $1 * VE / 10000)); }
py() { echo $((VY + $1 * VE / 10000)); }
cp p1.hpre ed.hpre
{
  echo "clic 110 235"                                  # la diapositiva 2
  echo "doble $(px 200) $(py 172)"                     # en «Lo primero»: escribir
  echo "tecla fin"; echo "tecla ret"; echo "escribe Más cosas: ñ, \\ y @"
  echo "tecla esc"; echo "tecla esc"
  orden 136; echo "elige 6"                            # Insertar > Forma...: una estrella
  echo "arrastra $(px 480) $(py 270) $(px 780) $(py 380)"
  echo "captura ed-estrella"
  orden 145; echo "elige 2"                            # Diapositiva > Tema...: «Mar»
  echo "tecla ctrl-z"; echo "tecla ctrl-y"
  echo "tecla ctrl-g"
  echo "captura ed-claro-1280"
} > g1.txt
OFI_GUION=g1.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" ed.hpre > "$T/g1.txt" 2>&1
v=$("$P" --vuelca ed.hpre 2> /dev/null)
if grep -q "Lo primero\\\\nMás cosas: ñ, \\\\\\\\ y @\\\\nLo segundo" <<< "$v" && grep -q "forma .* (Estrella) caja 69[0-9]" <<< "$v" && grep -q "tema Mar" <<< "$v" \
   && grep -q "presenta: guardado" "$T/g1.txt" && [ -z "$(asan "$T/g1.txt")" ]; then
  ok "en la ventana: escrito en un cuadro (con ñ, \\ y @), una estrella añadida y movida (pegada al centro), el tema «Mar», deshacer y rehacer, Ctrl+G"
else ko "en la ventana: $(grep -E 'Más cosas|Estrella|tema' <<< "$v" | head -3 | paste -sd '|')$(asan "$T/g1.txt")"; fi
# el clasificador: la 1 arrastrada detrás de la 3
cp p1.hpre cl.hpre
{
  orden 160; echo "captura clasificador"                 # Ver > Clasificador
} > g2.txt
OFI_GUION=g2.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" cl.hpre > "$T/g2.txt" 2>&1
convert "$T/cap/clasificador.ppm" "$T/clas.png" 2> /dev/null
# (dónde caen las miniaturas: la rejilla se calcula igual que en el programa; se buscan en la captura las tres primeras por su marco)
{
  orden 160
  echo "arrastra 175 171 800 171"; echo "tecla ctrl-g"; echo "captura clasificador2"
} > g2.txt
OFI_GUION=g2.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" cl.hpre > "$T/g2.txt" 2>&1
pri=$("$P" --vuelca cl.hpre 2> /dev/null | grep -A1 '^pagina 1:' | tail -1)
if grep -q "llevada a" "$T/g2.txt" && ! grep -q "El título de la charla" <<< "$pri" && [ -z "$(asan "$T/g2.txt")" ]; then
  ok "el clasificador: la primera, arrastrada a otro puesto ($(grep -m1 'llevada a' "$T/g2.txt" | cut -d: -f2-))"
else ko "el clasificador: $(grep -m2 'llevada\|elegido' "$T/g2.txt" | paste -sd '|') / $pri$(asan "$T/g2.txt")"; fi
# el pase: F5, la siguiente, la vista del orador, salir
printf 'tecla f5\ncaptura pase1\ntecla der\ntecla der\ncaptura pase3\nescribe o\ncaptura orador\nescribe 5\ntecla ret\ntecla esc\ncaptura tras-pase\n' > g3.txt
OFI_GUION=g3.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" p1.hpre > "$T/g3.txt" 2>&1
if grep -q "pase desde 1" "$T/g3.txt" && grep -q "pase: diapositiva 3" "$T/g3.txt" && grep -q "vista del orador sí" "$T/g3.txt" && grep -q "pase: diapositiva 5" "$T/g3.txt" \
   && grep -q "pase acabado" "$T/g3.txt" && [ -s "$T/cap/orador.ppm" ] && [ -z "$(asan "$T/g3.txt")" ]; then
  ok "el pase: F5, → → (la 3), la vista del orador (O), «5 Intro» (la 5) y Esc"
else ko "el pase: $(grep 'pase' "$T/g3.txt" | paste -sd '|')$(asan "$T/g3.txt")"; fi
# el guardado automático, un cierre de golpe y la recuperación
cp p1.hpre rec.hpre
{ echo "clic 110 235"; echo "doble $(px 200) $(py 172)"; echo "tecla fin"; echo "escribe  recuperado"; echo "tecla esc"; echo "pasa 7"; echo "marca copia"; } > g4.txt
OFI_GUION=g4.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" rec.hpre > "$T/g4.txt" 2>&1; cod=$?
ncop=$(ls "$T/cfg/RECUPERA/"presenta-*.HPRE 2> /dev/null | wc -l)
printf 'captura recuperar\ntecla ret\ntecla ctrl-g\n' > g5.txt
OFI_GUION=g5.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$P" > "$T/g5.txt" 2>&1
if grep -q "copia de recuperación" "$T/g4.txt" && [ "$ncop" -ge 1 ] && grep -q "hay una copia por recuperar" "$T/g5.txt" && "$P" --vuelca rec.hpre | grep -q "Lo primero recuperado" \
   && [ -z "$(asan "$T/g5.txt")" ]; then
  ok "el guardado automático (la copia a los 5 s), cerrado de golpe (código $cod), la recuperación y Ctrl+G: rec.hpre lleva lo escrito"
else ko "la recuperación: copias $ncop; $(grep -m3 'copia\|recuper\|guardado' "$T/g4.txt" "$T/g5.txt" | paste -sd '|')$(asan "$T/g5.txt")"; fi
# (revisión 10/12/2026) un .INF que no es nuestro: «copia=» un archivo de otro
# sitio. Ni «Tirarla» lo borra ni «Abrir la copia» se lo lleva a RECUPERA: no
# se ofrece. Y (USUARIOS) con usuarios la carpeta es la suya (OFI_USUARIO)
rm -f "$T/cfg/RECUPERA/"*
bien_a1=1
for g in 'tecla tab\ntecla tab\ntecla ret\npasa 1\n' 'tecla ret\npasa 1\n'; do
  echo "lo de otro" > "$T/ajeno.txt"
  printf 'copia=%s\noriginal=\nformato=0\ntitulo=Trampa\ncuando=1\nfecha=1/1/2026\nhora=10:00\n' "$T/ajeno.txt" > "$T/cfg/RECUPERA/presenta-2.INF"
  printf "$g" > ga1.txt
  OFI_GUION=ga1.txt OFI_VENTANA=1024x700 "$P" > "$T/ga1.txt" 2>&1
  { [ -f "$T/ajeno.txt" ] && grep -q "no es la de ese hueco" "$T/ga1.txt" && ! grep -q "hay una copia por recuperar" "$T/ga1.txt" && [ -z "$(asan "$T/ga1.txt")" ]; } || bien_a1=0
  rm -f "$T/cfg/RECUPERA/"*
done
mkdir -p "C:/USUARIOS/ANA"
{ echo "clic 110 235"; echo "doble $(px 200) $(py 172)"; echo "tecla fin"; echo "escribe  de Ana"; echo "tecla esc"; echo "pasa 7"; echo "marca copia"; } > ga2.txt
cp p1.hpre ana.hpre
OFI_CARPETA= OFI_USUARIO='C:\USUARIOS\ANA' OFI_GUION=ga2.txt OFI_VENTANA=1024x700 "$P" ana.hpre > "$T/ga2.txt" 2>&1
nana=$(ls "C:/USUARIOS/ANA/OFICINA/RECUPERA/"presenta-*.HPRE 2> /dev/null | wc -l)
if [ $bien_a1 = 1 ] && [ "$nana" -ge 1 ] && [ -z "$(asan "$T/ga2.txt")" ]; then
  ok "(revisión) un .INF con «copia=» de otro sitio no se ofrece (ni Tirarla lo borra ni Abrir se lo lleva); con usuarios, la copia va a C:\USUARIOS\ANA\OFICINA\RECUPERA"
else ko "(revisión) la copia ajena: bien=$bien_a1, copias de Ana $nana; $(grep -m2 'recuper\|hueco' "$T/ga1.txt" "$T/ga2.txt" | paste -sd '|')$(asan "$T/ga2.txt")"; fi
# ---- 6. los menús y la barra de herramientas ----
menus_prueba presenta p1.hpre
# los grises y las marcas «» », y elegir con el teclado (Alt+letra y la opción)
printf 'tecla alt-e\nelige -1\ntecla alt-v\nelige 1\ntecla alt-v\nelige -1\n' > gm1.txt
OFI_GUION=gm1.txt OFI_VENTANA=1024x700 "$P" p1.hpre > "$T/gm1.txt" 2>&1
g=$(grises "$T/gm1.txt" 1); o2=$(opciones "$T/gm1.txt" 2); o3=$(opciones "$T/gm1.txt" 3)
if [ -n "$g" ] && [ $((g & 0x1b)) = $((0x1b)) ] && grep -q '^» Normal|Clasificador de diapositivas|» Notas del orador' <<< "$o2" \
   && grep -q 'elegido «Clasificador de diapositivas»' "$T/gm1.txt" && grep -q '^Normal|» Clasificador de diapositivas' <<< "$o3" && [ -z "$(asan "$T/gm1.txt")" ]; then
  ok "los menús con el teclado: Alt+E (en gris Deshacer, Rehacer, Cortar y Copiar: $g), Alt+V con «» Normal», elegir «Clasificador» y verlo marcado"
else ko "los menús con el teclado: grises «$g», Ver «$o2» y luego «$o3»$(asan "$T/gm1.txt")"; fi
# la barra: «▶ Pase» y la negrita (en un cuadro elegido); y lo que no cabe, en «»» (a 500 de ancho)
{ echo "clic $(barra 157)"; echo "tecla esc"; echo "clic 110 235"; echo "doble $(px 200) $(py 172)"; echo "tecla ctrl-e"; echo "clic $(barra 123)"
  echo "tecla esc"; echo "tecla esc"; echo "tecla ctrl-g"; } > gm2.txt
cp p1.hpre ba.hpre
OFI_GUION=gm2.txt OFI_VENTANA=1024x700 "$P" ba.hpre > "$T/gm2.txt" 2>&1
: > gm3.txt; OFI_GUION=gm3.txt OFI_VENTANA=500x400 "$P" p1.hpre > "$T/gm3.txt" 2>&1
fu=$(grep -a -m1 ': barra: ' "$T/gm3.txt" | grep -o 'fuera=[0-9]*,[0-9]*' | head -1 | cut -d= -f2 | tr , ' ')
printf 'clic %s\nelige -1\n' "$fu" > gm4.txt
OFI_GUION=gm4.txt OFI_VENTANA=500x400 "$P" p1.hpre > "$T/gm4.txt" 2>&1
k=$(opciones "$T/gm4.txt" 1 | tr '|' '\n' | grep -n 'Pase' | head -1 | cut -d: -f1)
[ -n "$k" ] && printf 'clic %s\nelige %d\ntecla esc\n' "$fu" $((k - 1)) > gm4.txt && OFI_GUION=gm4.txt OFI_VENTANA=500x400 "$P" p1.hpre > "$T/gm4.txt" 2>&1
n0=$(unzip -p p1.hpre lamina.txt 2> /dev/null | grep -c '^estilo 1'); n1=$(unzip -p ba.hpre lamina.txt 2> /dev/null | grep -c '^estilo 1')
if grep -q "pase desde 1" "$T/gm2.txt" && [ "$n1" -gt "$n0" ] && [ -n "$fu" ] && [ -n "$k" ] && grep -q "pase desde 1" "$T/gm4.txt" \
   && [ -z "$(asan "$T/gm2.txt")$(asan "$T/gm4.txt")" ]; then
  ok "la barra de herramientas: «▶ Pase» hace el pase y la negrita se pone; a 500 de ancho lo que no cabe va a «»» y desde allí se hace el pase"
else ko "la barra: pase «$(grep -c 'pase desde' "$T/gm2.txt")», en negrita $n0 y luego $n1, «»» en «$fu», opción «$k»$(asan "$T/gm2.txt")$(asan "$T/gm4.txt")"; fi
# las capturas para mirar: oscuro, y a 800×546
printf 'clic 110 235\ncaptura oscuro-1280\n' > g6.txt
OFI_GUION=g6.txt OFI_VENTANA=1024x700 OFI_TEMA=oscuro "$P" ed.hpre > "$T/g6.txt" 2>&1
printf 'clic 150 300\ncaptura claro-1920\n' > g7.txt
OFI_GUION=g7.txt OFI_VENTANA=800x546 OFI_TEMA=claro "$P" "$M/muestra.pptx" > "$T/g7.txt" 2>&1
OFI_GUION=g7.txt OFI_VENTANA=800x546 OFI_TEMA=oscuro "$P" ed.hpre > "$T/g8.txt" 2>&1; mv "$T/cap/claro-1920.ppm" "$T/cap/oscuro-1920.ppm" 2> /dev/null
OFI_GUION=g7.txt OFI_VENTANA=800x546 OFI_TEMA=claro "$P" "$M/muestra.pptx" > "$T/g7.txt" 2>&1
if [ -s "$T/cap/oscuro-1280.ppm" ] && [ -s "$T/cap/claro-1920.ppm" ] && [ -s "$T/cap/oscuro-1920.ppm" ] && [ -z "$(asan "$T/g6.txt")$(asan "$T/g7.txt")$(asan "$T/g8.txt")" ]; then
  ok "las capturas: claro y oscuro, 1024×700 y 800×546 (en $T/cap)"
else ko "las capturas$(asan "$T/g6.txt")$(asan "$T/g7.txt")"; fi
# (auditoría 06/12/2026) lo hostil: un .HPRE con solo la cabecera (sin ninguna
# diapositiva: al pintarla, D->p nulo) y un .ODP con un borde de 100000 cm (el
# pintado recorría un cuadrado de ese radio: un cuelgue al abrir)
printf 'HISPA-LAMINA 1\n' > hostil-vacia.hpre
python3 -I - "$M/muestra.odp" hostil-borde.odp <<'PYZ'
import sys, zipfile, re
zi = zipfile.ZipFile(sys.argv[1]); zo = zipfile.ZipFile(sys.argv[2], 'w')
for i in zi.infolist():
    d = zi.read(i.filename)
    if i.filename == 'content.xml':
        d = re.sub(rb'svg:stroke-width="[^"]*"', b'svg:stroke-width="100000cm"', d)
    zo.writestr(i, d)
zo.close()
PYZ
h1=$(timeout 30 "$P" --pinta hostil-vacia.hpre 1 hv.ppm 320 2>&1; echo "rc=$?")
h2=$(timeout 30 "$P" --pinta hostil-borde.odp 1 hb.ppm 320 2>&1; echo "rc=$?")
if grep -q 'rc=0' <<< "$h1" && grep -q 'rc=0' <<< "$h2" && ! grep -q -E "Sanitizer|runtime error" <<< "$h1$h2"; then
  ok "(auditoría) lo hostil: un .HPRE sin diapositivas se pinta (una en blanco) y un borde de 100000 cm en un .ODP no cuelga"
else ko "(auditoría) lo hostil: «$(tail -c 150 <<< "$h1")» «$(tail -c 150 <<< "$h2")»"; fi
echo "== Presentaciones: $nok bien, $fail mal"
[ $fail = 0 ]
