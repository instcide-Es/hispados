#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/mirador/pruebas.sh [CARPETA] [CAPTURAS] - el Mirador en el
# anfitrión, con ASan y UBSan (anfitrion.sh), con las fotos de
# pruebas/haz_fotos.py (y las WebP que hace la prueba de imagenes.c):
#   1. imagenes.c, heif.c y exif.c (pruebas/prueba_imagenes.c): cada formato
#      comparado con lo esperado, EXIF, las miniaturas rápidas, escribir PNG,
#      JPEG y WebP, las orientaciones y el fuzz;
#   2. el contraste de lo que pinta el Mirador (los dos temas, las WCAG);
#   3. con guiones (la ventana de mentira de oficina/comun/so_anfitrion.c):
#      abrir una foto girada por la cámara (EXIF), el zoom (rueda, 1:1,
#      ajustar), girar, los datos, la siguiente, la galería y abrir desde ella
#      con el teclado, las animaciones (GIF), HEIC en rejilla, el pase de
#      diapositivas, el aspecto oscuro (guardado: la vez siguiente, oscuro);
#   4. las capturas, en claro y en oscuro (a CAPTURAS, en PNG, si se dice).
# Dice «bien»/«MAL» de cada cosa y acaba con «== Mirador 64: N bien, M mal».
# Sin «make -j».
set -u
[ -n "${MM_DE265:-}" ] || export MM_DE265=$("$(dirname "$(readlink -f "$0")")/../comun/hazlibs.sh" anfitrion 2> /dev/null | grep "^de265: " | cut -d" " -f2)   # [licencia] el ayudante de HEIC (aparte)
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:-$(mktemp -d)}
CAP=${2:-}
mkdir -p "$T"
T=$(cd "$T" && pwd)
nok=0; nmal=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; nmal=$((nmal + 1)); }
echo "== el Mirador 64 en el anfitrión (ASan y UBSan) =="
if ! nice "$AQUI/anfitrion.sh" "$T/anf/mirador" > "$T/anf.txt" 2>&1; then
  ko "no se compila: $(grep -m3 'error' "$T/anf.txt" | paste -sd '|')"
  echo "== Mirador 64: $nok bien, $((nmal)) mal"; exit 1
fi
if grep -q "warning" "$T/anf.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/anf.txt" | paste -sd '|')"; else ok "se compila sin avisos (-Wall -Wextra, ASan y UBSan)"; fi
M=$T/anf/mirador
F=$T/fotos
rm -rf "$F" "$T/cap" "$T/cfg"
mkdir -p "$T/cap" "$T/cfg"
if ! nice python3 -I "$AQUI/pruebas/haz_fotos.py" "$F" > "$T/fotos.txt" 2>&1; then
  ko "haz_fotos.py: $(tail -2 "$T/fotos.txt" | paste -sd '|')"
  echo "== Mirador 64: $nok bien, $((nmal)) mal"; exit 1
fi
"$T/anf/imagenes" --webp "$F/paisaje.png" "$F/paisaje.webp" 80 && "$T/anf/imagenes" --webp-animada "$F/anim.webp" || ko "no se hacen las WebP de prueba"
# ---- 1. las imágenes ----
nice "$T/anf/imagenes" "$F" > "$T/imagenes.txt" 2>&1
if tail -1 "$T/imagenes.txt" | grep -q ", 0 mal$"; then ok "imagenes.c: $(tail -1 "$T/imagenes.txt" | sed 's/^== //') ($(grep -c 'bien:' "$T/imagenes.txt") cosas: JPEG, PNG, GIF, WebP, AVIF y HEIC; EXIF; escribir PNG, JPEG y WebP; el fuzz)"
else ko "imagenes.c: $(grep 'MAL' "$T/imagenes.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
grep "bien:" "$T/imagenes.txt" | sed 's/^/    /'
# ---- 2. el contraste ----
if OFI_TEMA=claro "$M" --contraste > "$T/contraste.txt" 2>&1; then ok "el contraste de lo que pinta, en claro y en oscuro: $(grep -c '(bien)' "$T/contraste.txt") pares, todos con lo de las WCAG (4,5:1 el texto, 3:1 lo demás)"
else ko "el contraste: $(grep 'MAL' "$T/contraste.txt" | head -3 | paste -sd '|')"; fi
# ---- 3. con guiones ----
mira() {   # TEMA GUION SALIDA ARGUMENTOS...
  local tema=$1 g=$2 s=$3
  shift 3
  ( cd "$T" && OFI_CARPETA=$T/cfg OFI_TEMA=$tema OFI_GUION=$g OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 timeout 120 "$M" --sin-animacion --espera "$@" > "$s" 2>&1 )
  r=$?
}
hay() { grep -q -- "$1" "$2"; }
# el punto (x, y) de una captura: «RRGGBB»
punto() { python3 -I -c 'import sys
d=open(sys.argv[1],"rb").read(); c=[];i=0
while len(c)<4:
  while d[i:i+1].isspace(): i+=1
  j=i
  while not d[j:j+1].isspace(): j+=1
  c.append(d[i:j]); i=j
w=int(c[1]); x=int(sys.argv[2]); y=int(sys.argv[3]); o=i+1+3*(y*w+x)
print("%02X%02X%02X" % (d[o],d[o+1],d[o+2]))' "$@"; }
cat > "$T/g1.txt" <<'EOF'
marca foto
captura foto
rueda 2 640 400
marca acercada
escribe 1
escribe a
escribe r
captura girada
escribe i
captura datos
escribe i
tecla der
marca siguiente
escribe g
captura galeria
tecla izq
tecla ret
marca abierta-desde-la-galeria
cerrar
EOF
mira claro "$T/g1.txt" "$T/g1.out" "$F/foto.jpg"
if hay "^mirador: imagen foto.jpg: 480 x 640, JPEG, 1 cuadro, orientación 6, con EXIF" "$T/g1.out" && hay "^mirador: exif: Cámara: Hispa Cámara de prueba|" "$T/g1.out"; then
  ok "abre una foto girada por la cámara (EXIF 6: 640 x 480 se ve de 480 x 640), con sus datos: $(grep -m1 '^mirador: imagen foto.jpg' "$T/g1.out" | sed 's/^mirador: imagen //')"
else ko "la foto con EXIF: $(grep -m2 '^mirador: imagen\|^mirador: exif' "$T/g1.out" | paste -sd '|')"; fi
z1=$(grep -o '^mirador: zoom [0-9]* %' "$T/g1.out" | head -1 | grep -o '[0-9]*')
if [ "${z1:-0}" -gt 120 ] && hay "^mirador: zoom 100 %" "$T/g1.out" && hay "^mirador: ajustada (99 %)" "$T/g1.out"; then
  ok "el zoom: la rueda acerca (al ${z1} %), 1 lo pone al 100 %, A ajusta a la ventana (99 %)"
else ko "el zoom: $(grep '^mirador: zoom\|ajustada' "$T/g1.out" | paste -sd '|')"; fi
if hay "^mirador: girada a la derecha: 640 x 480" "$T/g1.out"; then ok "girar a la derecha (R): de 480 x 640 a 640 x 480"; else ko "girar: $(grep girada "$T/g1.out")"; fi
if hay "^mirador: datos sí" "$T/g1.out" && hay "^mirador: imagen paisaje.png: 640 x 480, PNG" "$T/g1.out"; then ok "los datos de la foto (I) y la siguiente (flecha derecha: paisaje.png)"
else ko "los datos o la siguiente: $(grep 'datos\|imagen paisaje' "$T/g1.out" | paste -sd '|')"; fi
if hay "^mirador: galería: 11 imágenes, 1 carpeta" "$T/g1.out" && sed -n '/^mirador: galería/,/^marca: abierta-desde-la-galeria/p' "$T/g1.out" | grep '^mirador: imagen' | tail -1 | grep -q "^mirador: imagen foto.jpg"; then
  ok "la galería (G): 11 fotos y una carpeta; con la flecha izquierda y Intro, abre foto.jpg"
else ko "la galería: $(grep 'galería\|^mirador: imagen' "$T/g1.out" | tail -3 | paste -sd '|')"; fi
if hay "^mirador: miniaturas: 11 hechas en [0-9]* ms" "$T/g1.out"; then ok "las miniaturas, en otro hilo: $(grep -m1 -o '11 hechas en [0-9]* ms' "$T/g1.out")"; else ko "las miniaturas: $(grep miniaturas "$T/g1.out")"; fi
# la galería: lo elegido (paisaje.png) con un marco grueso del color del acento (y nada más de ese color)
cuenta() { python3 -I -c 'import sys
d=open(sys.argv[1],"rb").read(); c=[];i=0
while len(c)<4:
  while d[i:i+1].isspace(): i+=1
  j=i
  while not d[j:j+1].isspace(): j+=1
  c.append(d[i:j]); i=j
q=bytes.fromhex(sys.argv[2]); p=d[i+1:]
print(sum(1 for k in range(0,len(p),3) if p[k:k+3]==q))' "$@"; }
pg=$(cuenta "$T/cap/galeria.ppm" 1F5FC4 2> /dev/null)
if [ "${pg:-0}" -gt 1500 ] && [ "${pg:-0}" -lt 6000 ]; then ok "en la galería, lo elegido va con un marco grueso ($pg puntos del acento; no solo el color: también el nombre en negrita)"; else ko "el marco de lo elegido: ${pg:-sin captura} puntos"; fi
# la animación: el GIF cambia de cuadro al pasar el tiempo
cat > "$T/g2.txt" <<'EOF'
captura gif0
pasa 1
pasa 1
captura gif1
cerrar
EOF
mira claro "$T/g2.txt" "$T/g2.out" "$F/anim.gif"
a0=$(punto "$T/cap/gif0.ppm" 640 360); a1=$(punto "$T/cap/gif1.ppm" 640 360)
if hay "^mirador: imagen anim.gif: 160 x 120, GIF, 3 cuadros" "$T/g2.out" && case "$a0$a1" in *D32F2F*|*388E3C*|*1976D2*) true ;; *) false ;; esac && [ -n "$a1" ] && [ "$a1" != "$a0" ]; then ok "el GIF animado se mueve (de $a0 a $a1)"
else ko "el GIF animado: $a0 $a1; $(grep -m1 'anim.gif' "$T/g2.out")"; fi
# HEIC en rejilla y las diapositivas
cat > "$T/g3.txt" <<'EOF'
captura heic
tecla f5
pasa 5
pasa 1
captura diapos
tecla esc
cerrar
EOF
mira claro "$T/g3.txt" "$T/g3.out" "$F/rejilla.heic"
if hay "^mirador: imagen rejilla.heic: 400 x 480, HEIC, 1 cuadro, orientación 8, con EXIF" "$T/g3.out"; then ok "HEIC en rejilla de 2 x 2 trozos HEVC, girada por irot (400 x 480)"
else ko "HEIC: $(grep -m1 'rejilla' "$T/g3.out")"; fi
if hay "^mirador: diapositivas, cada 4 s" "$T/g3.out" && hay "^mirador: diapositiva [0-9]" "$T/g3.out" && hay "^mirador: diapositivas, fin" "$T/g3.out" && hay "^mirador: pantalla completa sí" "$T/g3.out"; then
  ok "el pase de diapositivas (F5: a pantalla completa, la siguiente a los 4 s con fundido; Esc acaba)"
else ko "las diapositivas: $(grep 'diapositiva\|completa' "$T/g3.out" | paste -sd '|')"; fi
pd=$(punto "$T/cap/diapos.ppm" 4 4)
if [ "$pd" = "000000" ]; then ok "a pantalla completa, sin la barra: negro alrededor de la foto"; else ko "la pantalla completa: arriba a la izquierda $pd"; fi
# [licencia] libde265 va aparte (el ayudante DE265 con libde265.so.0): el
# Mirador no la lleva dentro, y sin el ayudante lo dice (sin romperse)
if ! nm "$M" 2> /dev/null | grep -qi 'de265'; then ok "el Mirador no lleva libde265 dentro (va en el ayudante DE265, con libde265.so.0: la LGPL se cumple y el Mirador sigue siendo GPL-2.0 o posterior)"
else ko "el Mirador lleva libde265 dentro: $(nm "$M" | grep -i -m2 de265 | paste -sd '|')"; fi
printf 'cerrar\n' > "$T/g7.txt"
( cd "$T" && MM_DE265=/no/esta OFI_CARPETA=$T/cfg OFI_TEMA=claro OFI_GUION=$T/g7.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 timeout 60 "$M" --sin-animacion "$F/sola.heic" > "$T/g7.out" 2>&1 )
if hay "falta el ayudante DE265" "$T/g7.out" && ! hay "ERROR: AddressSanitizer" "$T/g7.out"; then ok "sin el ayudante DE265, la foto HEIC dice «$(grep -m1 -o 'falta el ayudante DE265[^)]*)' "$T/g7.out")» y no se rompe nada"
else ko "sin el ayudante: $(grep -m2 'sola.heic\|ERROR' "$T/g7.out" | paste -sd '|')"; fi
# el oscuro: elegido en el menú (☰ y «Aspecto oscuro»), guardado: la vez siguiente, oscuro
cat > "$T/g4.txt" <<'EOF'
clic 1254 22
elige 9
captura oscuro
escribe g
captura galeria-oscuro
cerrar
EOF
mira hoy "$T/g4.txt" "$T/g4.out" "$F/paisaje.png"
printf 'captura otra-vez\ncerrar\n' > "$T/g5.txt"
mira hoy "$T/g5.txt" "$T/g5.out" "$F/paisaje.png"
po=$(punto "$T/cap/oscuro.ppm" 640 10)
if hay "^mirador: tema oscuro" "$T/g4.out" && hay "^mirador: tema oscuro, letra" "$T/g5.out"; then ok "el aspecto oscuro, desde el menú ☰; guardado: la vez siguiente sale oscuro (la barra, $po)"
else ko "el oscuro: $(grep 'tema' "$T/g4.out" "$T/g5.out" | paste -sd '|')"; fi
sed 's/^captura \(.*\)/captura \1-oscuro/' "$T/g1.txt" > "$T/g6.txt"
mira oscuro "$T/g6.txt" "$T/g6.out" "$F/foto.jpg"
asan=0
for g in g1 g2 g3 g4 g5 g6; do
  if grep -q "ERROR: AddressSanitizer\|runtime error" "$T/$g.out"; then ko "ASan o UBSan en $g: $(grep -m2 'ERROR\|runtime error' "$T/$g.out" | paste -sd '|')"; asan=1; fi
done
[ $asan = 0 ] && ok "sin nada de ASan ni de UBSan en los 6 guiones"
# ---- 4. las capturas ----
if [ -n "$CAP" ]; then
  mkdir -p "$CAP"
  for f in foto girada datos galeria heic diapos oscuro galeria-oscuro foto-oscuro datos-oscuro; do [ -f "$T/cap/$f.ppm" ] && convert "$T/cap/$f.ppm" "$CAP/anfitrion-$f.png"; done
  ok "capturas en $CAP"
fi
echo "== Mirador 64: $nok bien, $nmal mal"
[ $nmal = 0 ]
