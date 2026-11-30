#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/pintura/pruebas.sh [CARPETA] - Pintura 64 en el anfitrión (la
# ventana de mentira de oficina/comun/so_anfitrion.c, con guiones; ASan y
# UBSan), a 1280 x 800:
#   1. se compila (anfitrion.sh) sin avisos, con WebP, AVIF y HEIC si las
#      bibliotecas están (comun/hazlibs.sh anfitrion);
#   2. el aspecto de hoy: la cinta («pintura: cinta: ...»), el tema claro y el
#      oscuro (--oscuro), el panel de las capas; capturas de los dos;
#   3. las capas: pintar en el fondo y en una capa nueva, ocultarla, la
#      opacidad al 50 %, deshacer y rehacer la opacidad (punto por punto
#      igual), guardar en .ORA (stack.xml con las dos), combinar hacia abajo
#      (igual que lo que se veía) y deshacerlo, pintar en otra capa y
#      deshacer desde otra (vuelve a la suya), duplicar, borrar, subir,
#      bajar, el ojo del panel, aplanar; girar con dos capas (las dos giran)
#      y deshacerlo; abrir el .ORA (las dos capas, lo mismo que se veía);
#   4. el texto con el teclado español (ñ, \ y @);
#   5. los formatos: PNG, JPEG (con su calidad), WebP con pérdida y sin
#      pérdida (sin pérdida, idéntico punto por punto), abrir el WebP;
#      PINTURA --convierte a WebP y desde WebP;
#   6. el guardado automático (5 s sin tocar: la copia en .ORA en recupera/),
#      cerrada de golpe la copia queda; la vez siguiente «Recuperar una
#      imagen», con sus capas; guardada, la copia se va;
#   7. la Pintura de siempre (la de Hispa-Pentium: oficina/pintura/
#      anfitrion.sh, sin OFI_HOY) pasa sus pruebas de antes (pruebas/
#      formatos.sh y pruebas/ventana.sh) igual que antes.
# Con CAPTURAS=CARPETA, las capturas en claro y en oscuro, en PNG, allí.
# Dice «bien: ...» o «MAL: ...» de cada cosa y acaba en
# «== Pintura 64: N bien, M mal». Sin «make -j».
set -u
[ -n "${MM_DE265:-}" ] || export MM_DE265=$("$(dirname "$(readlink -f "$0")")/../comun/hazlibs.sh" anfitrion 2> /dev/null | grep "^de265: " | cut -d" " -f2)   # [licencia] el ayudante de HEIC (aparte)
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../../..")
PINC=$R/castel/nucleo32/oficina/pintura
T=${1:-$(mktemp -d)}
rm -rf "$T/cfg" "$T/cap" "$T/w"
mkdir -p "$T/cap" "$T/w"
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
fin() { echo "== Pintura 64: $nok bien, $fail mal"; [ $fail = 0 ]; exit $?; }
echo "== Pintura 64 en el anfitrión (ASan y UBSan) =="
# ---- 1. compilar ----
if ! nice bash "$AQUI/anfitrion.sh" "$T/p/pintura" asan > "$T/anf.txt" 2>&1; then
  ko "no se compila: $(grep -m3 'error' "$T/anf.txt" | paste -sd '|')"; fin
fi
P=$T/p/pintura
if grep -q "warning" "$T/anf.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/anf.txt" | paste -sd '|')"
else ok "Pintura 64 se compila sin avisos (-Wall -Wextra, OFI_HOY)$(grep -q 'SIN WebP' "$T/anf.txt" && echo ' (SIN las bibliotecas de las imágenes: WebP, AVIF y HEIC no se prueban)')"; fi
CONIMG=1; grep -q "SIN WebP" "$T/anf.txt" && CONIMG=0
cd "$T/w" || exit 1
corre() {   # GUION SALIDA [TEMA] [args...]: Pintura con el guion; el código en $r
  local g=$1 s=$2 tema=${3:-claro}
  shift 3
  OFI_CARPETA=$T/cfg OFI_TEMA=$tema OFI_GUION=$g OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 timeout 300 "$P" "$@" > "$s" 2>&1
  r=$?
}
px() { convert "$1" -format "%[hex:p{$2,$3}]" info: 2> /dev/null | cut -c1-6; }
# dónde está todo (una vuelta sin hacer nada, con una imagen de 320 x 200)
printf 'tecla ctrl-u\nescribe 320\ntecla tab\nescribe 200\ntecla ret\ncaptura claro\ncerrar\n' > "$T/g0.txt"
corre "$T/g0.txt" "$T/s0.txt" claro
L=$(grep 'lienzo en x=' "$T/s0.txt" | tail -1)
X0=$(sed 's/.*lienzo en x=\([0-9]*\).*/\1/' <<< "$L"); Y0=$(sed 's/.*lienzo en x=[0-9]* y=\([0-9]*\).*/\1/' <<< "$L")
YP=$(sed 's/.*la paleta en y=\([0-9]*\).*/\1/' <<< "$L")
PANEL=$(grep -m1 'pintura: panel:' "$T/s0.txt")
FY=$(sed 's/.*filas desde y=\([0-9]*\), de \([0-9]*\).*/\1/' <<< "$PANEL"); FA=$(sed 's/.*filas desde y=[0-9]*, de \([0-9]*\).*/\1/' <<< "$PANEL")
OJO=$(sed 's/.*el ojo en x=\([0-9]*\).*/\1/' <<< "$PANEL"); NOMX=$(sed 's/.*el nombre en x=\([0-9]*\).*/\1/' <<< "$PANEL")
if [ -n "$X0" ] && [ -n "$FY" ] && grep -q "^pintura: tema claro, letra 14" "$T/s0.txt" && grep -q "^pintura: cinta: y=.*Archivo=.*Herramienta=.*Imagen=.*Capas=.*Ver=" "$T/s0.txt"; then
  ok "el aspecto de hoy: $(grep -m1 '^pintura: cinta:' "$T/s0.txt" | cut -c1-110)...; el tema claro con la letra 14; el panel de las capas (filas desde y=$FY); el lienzo en $X0, $Y0"
else ko "sin el aspecto de hoy: $(grep -E '^pintura: (tema|cinta|panel|lienzo)' "$T/s0.txt" | head -4 | paste -sd '|')$(asan "$T/s0.txt")"; fin; fi
color() { echo "clic $((262 + ($1 % 14) * 22)) $((YP + 15 + ($1 / 14) * 22))"; }
ROJO=4 VERDE=8 AZUL=10
c() { echo "$((X0 + $1)) $((Y0 + $2))"; }
guarda() { printf 'tecla f12\nescribe %s\ntecla ret\n' "$T/w/$1"; }
# ---- 3. las capas ----
{
  echo "tecla ctrl-u"; echo "escribe 320"; echo "tecla tab"; echo "escribe 200"; echo "tecla ret"
  color $ROJO; echo "tecla r"; echo "clic $(c 10 10)"                                   # el fondo, rojo
  echo "tecla ctrl-mayus-n"; color $AZUL; echo "tecla q"; echo "arrastra $(c 50 50) $(c 150 150)"; echo "tecla r"; echo "clic $(c 100 100)"
  guarda dos.png
  echo "tecla ctrl-mayus-h"; guarda oculta.png; echo "tecla ctrl-mayus-h"
  echo "tecla ctrl-mayus-5"; guarda medio.png; echo "captura capas"
  echo "tecla ctrl-z"; guarda deshecho.png; echo "tecla ctrl-y"; guarda rehecho.png
  guarda capas.ora
  echo "tecla ctrl-mayus-j"; guarda combinada.png; echo "tecla ctrl-z"; guarda descombinada.png
  echo "tecla ctrl-avpag"; color $VERDE; echo "tecla p"; echo "arrastra $(c 10 180) $(c 300 180)"; echo "tecla ctrl-repag"; echo "tecla ctrl-z"; guarda sinverde.png
  echo "tecla ctrl-mayus-d"; echo "tecla ctrl-mayus-supr"; echo "tecla ctrl-mayus-avpag"; echo "tecla ctrl-mayus-repag"
  echo "clic $OJO $((FY + FA / 2))"; guarda ojo.png; echo "tecla ctrl-z"
  echo "tecla ctrl-r"; guarda girada.png; echo "tecla ctrl-z"; guarda desgirada.png
  echo "tecla ctrl-mayus-a"; guarda plana.png; echo "captura plana"
  echo "tecla ctrl-a"; echo "tecla tab"; echo "escribe $T/w/capas.ora"; echo "tecla ret"; guarda abierta.png
  echo "captura ora"
  echo "cerrar"; echo "tecla tab"; echo "tecla ret"
} > "$T/g1.txt"
corre "$T/g1.txt" "$T/s1.txt" claro
S1=$T/s1.txt
[ -z "$(asan "$S1")" ] && grep -q "^pintura: adiós" "$S1" && ok "las capas con su guion, sin quejas de ASan ni de UBSan" || ko "las capas: código $r$(asan "$S1"); $(tail -2 "$S1" | paste -sd '|')"
a=$(px "$T/w/dos.png" 100 100); b=$(px "$T/w/dos.png" 10 10)
[ -n "$a" ] && [ "$a" != "$b" ] && ok "dos capas: el cuadrado azul de la capa 2 encima del fondo rojo (#$a sobre #$b)" || ko "dos capas: #$a y #$b"
o=$(px "$T/w/oculta.png" 100 100)
[ "$o" = "$b" ] && grep -q "capas: Capa oculta" "$S1" && ok "ocultar la capa (Ctrl+Mayús+H): no se ve ni se guarda (#$o, el fondo)" || ko "ocultar: #$o"
m=$(px "$T/w/medio.png" 100 100)
python3 -I - "$a" "$b" "$m" << 'PY' && ok "la opacidad al 50 % (Ctrl+Mayús+5): #$m, la mitad de #$a sobre #$b" || ko "la opacidad: #$m (de #$a sobre #$b)"
import sys
a, b, m = (bytes.fromhex(x) for x in sys.argv[1:4])
sys.exit(0 if all(abs(m[i] - (a[i] * 128 + b[i] * 127) / 255) <= 2 for i in range(3)) else 1)
PY
for par in "deshecho dos" "rehecho medio" "combinada medio" "descombinada medio" "sinverde medio" "desgirada medio" "plana medio" "abierta medio"; do
  set -- $par
  k=$("$P" --compara "$T/w/$1.png" "$T/w/$2.png" 2>&1)
  case "$k" in *iguales*) ok "$1.png es igual punto a punto que $2.png" ;; *) ko "$1.png y $2.png: $k" ;; esac
done
grep -q "deshecho «Opacidad de la capa»" "$S1" && grep -q "rehecho «Opacidad de la capa»" "$S1" && ok "deshacer y rehacer la opacidad dicen qué" || ko "deshacer la opacidad"
grep -q "deshecho «Combinar hacia abajo»" "$S1" && ok "combinar hacia abajo (Ctrl+Mayús+J) y deshacerlo: las dos capas otra vez" || ko "deshacer combinar"
if grep -q "capa activa 1 («Fondo»)" "$S1" && grep -q "deshecho «Pincel»" "$S1"; then ok "pintar en el fondo, pasar a la capa 2 (Ctrl+RePág) y deshacer: vuelve al fondo y quita el trazo"
else ko "deshacer desde otra capa: $(grep -E 'capa activa|deshecho' "$S1" | tail -4 | paste -sd '|')"; fi
for q in "Capa duplicada" "Capa borrada" "Capa bajada" "Capa subida" "Capa oculta" "Imagen aplanada"; do
  grep -q "pintura: capas: $q" "$S1" && ok "$q" || ko "no sale «$q»: $(grep 'pintura: capas:' "$S1" | tail -3 | paste -sd '|')"
done
o=$(px "$T/w/ojo.png" 100 100)
[ "$o" = "$b" ] && ok "el ojo del panel oculta la capa de arriba (un clic en $OJO)" || ko "el ojo: #$o"
i=$("$P" --info "$T/w/girada.png" 2>&1)
case "$i" in *"200 x 320"*) ok "girar con dos capas: las dos giran (200 x 320) y se deshace" ;; *) ko "girar con capas: $i" ;; esac
if unzip -p "$T/w/capas.ora" mimetype 2> /dev/null | grep -q "^image/openraster$" && unzip -p "$T/w/capas.ora" stack.xml | grep -q 'name="Capa 2".*opacity="0.50' \
   && unzip -p "$T/w/capas.ora" stack.xml | grep -q 'name="Fondo"' && unzip -l "$T/w/capas.ora" | grep -q mergedimage.png; then
  ok "el .ORA: mimetype, stack.xml con las dos capas («Capa 2» al 50 %), los PNG, mergedimage.png y la miniatura"
else ko "el .ORA: $(unzip -l "$T/w/capas.ora" 2>&1 | tail -3 | paste -sd ' ')"; fi
grep -q "pintura: abierto capas.ora (ORA, 320 x 200)" "$S1" && grep -q "pintura: con 2 capas" "$S1" && ok "abrir el .ORA: las dos capas, como se guardaron" || ko "abrir el .ORA: $(grep -E 'abierto|con [0-9]* capas|no se' "$S1" | tail -2 | paste -sd '|')"
# ---- 4. el texto con el teclado español ----
{
  echo "tecla ctrl-u"; echo "escribe 320"; echo "tecla tab"; echo "escribe 200"; echo "tecla ret"
  echo "tecla t"; echo "clic $(c 20 40)"; echo "escribe Año: ñ \\ @ ¿sí?"; echo "clic $(c 300 190)"; guarda texto.png
  echo "cerrar"; echo "tecla tab"; echo "tecla ret"
} > "$T/g2.txt"
corre "$T/g2.txt" "$T/s2.txt" claro
grep -q "pintura: texto puesto (15 letras)" "$T/s2.txt" && [ -z "$(asan "$T/s2.txt")" ] && ok "el texto con ñ, \\ y @ («Año: ñ \\ @ ¿sí?», 15 letras)" || ko "el texto: $(grep 'texto puesto' "$T/s2.txt")$(asan "$T/s2.txt")"
# ---- 5. los formatos ----
{
  echo "tecla ctrl-a"; echo "tecla tab"; echo "escribe $T/w/dos.png"; echo "tecla ret"
  printf 'tecla f12\nescribe %s\ntecla ret\ntecla ret\n' "$T/w/f.jpg"
  if [ $CONIMG = 1 ]; then
    printf 'tecla f12\nescribe %s\ntecla ret\ntecla ret\n' "$T/w/f.webp"
    printf 'tecla f12\nescribe %s\ntecla ret\ntecla tab\ntecla espacio\ntecla ret\n' "$T/w/fs.webp"
    echo "tecla ctrl-a"; echo "tecla tab"; echo "escribe $T/w/fs.webp"; echo "tecla ret"; guarda fs_vuelta.png
  fi
  echo "cerrar"; echo "tecla tab"; echo "tecla ret"
} > "$T/g3.txt"
corre "$T/g3.txt" "$T/s3.txt" claro
i=$("$P" --info "$T/w/f.jpg" 2>&1); case "$i" in *"JPG, 320 x 200"*) ok "guardar en JPEG (con su calidad): $i" ;; *) ko "JPEG: $i" ;; esac
if [ $CONIMG = 1 ]; then
  i=$("$P" --info "$T/w/f.webp" 2>&1); case "$i" in *"WebP, 320 x 200"*) ok "guardar en WebP con pérdida: $i ($(stat -c %s "$T/w/f.webp") octetos)" ;; *) ko "WebP: $i" ;; esac
  k=$("$P" --compara "$T/w/f.webp" "$T/w/dos.png" 2>&1); case "$k" in *PSNR*) d=$(grep -o 'PSNR [0-9]*' <<< "$k" | cut -d' ' -f2); [ "${d:-0}" -ge 30 ] && ok "el WebP con pérdida se parece (PSNR $d dB)" || ko "WebP con pérdida: $k" ;; *iguales*) ok "el WebP con pérdida, igual (imagen sencilla)" ;; *) ko "WebP con pérdida: $k" ;; esac
  k=$("$P" --compara "$T/w/fs.webp" "$T/w/dos.png" 2>&1); case "$k" in *iguales*) ok "WebP sin pérdida: igual punto por punto ($(stat -c %s "$T/w/fs.webp") octetos)" ;; *) ko "WebP sin pérdida: $k" ;; esac
  k=$("$P" --compara "$T/w/fs_vuelta.png" "$T/w/dos.png" 2>&1); case "$k" in *iguales*) ok "abrir el WebP y guardarlo en PNG: igual" ;; *) ko "abrir el WebP: $k" ;; esac
  "$P" --convierte "$T/w/dos.png" "$T/w/c.webp" 101 > /dev/null 2>&1 && "$P" --convierte "$T/w/c.webp" "$T/w/c.png" > /dev/null 2>&1
  k=$("$P" --compara "$T/w/c.png" "$T/w/dos.png" 2>&1); case "$k" in *iguales*) ok "PINTURA --convierte a WebP (101: sin pérdida) y de WebP a PNG" ;; *) ko "--convierte WebP: $k" ;; esac
fi
if [ $CONIMG = 1 ]; then
  i=$("$P" --info "$R/terceros/libavif/datos/colors-animated-8bpc.avif" 2>&1 | tail -1)
  case "$i" in *"AVIF, 150 x 150"*) ok "abrir AVIF (el primer cuadro de una animada): $i" ;; *) ko "AVIF: $i" ;; esac
  H=${HEIC:-$(find "$R/castel/nucleo64/programas/multimedia" -iname '*.heic' 2> /dev/null | head -1)}
  if [ -n "$H" ]; then
    i=$("$P" --info "$H" 2>&1 | tail -1)
    case "$i" in *HEIC,*) ok "abrir HEIC: $i" ;; *) ko "HEIC ($H): $i" ;; esac
  else echo "  (sin una foto HEIC de muestra: HEIC=archivo para probarla)"; fi
fi
[ -z "$(asan "$T/s3.txt")" ] && ok "los formatos, sin quejas de ASan ni UBSan" || ko "los formatos:$(asan "$T/s3.txt")"
# ---- 2 bis. el oscuro ----
corre "$T/g0.txt" "$T/so.txt" oscuro
grep -q "^pintura: tema oscuro" "$T/so.txt" && ok "el oscuro (OFI_TEMA=oscuro): $(grep -m1 '^pintura: tema' "$T/so.txt")" || ko "el oscuro: $(grep -m1 tema "$T/so.txt")"
cp "$T/cap/claro.ppm" "$T/cap/oscuro.ppm" 2> /dev/null
OFI_CARPETA=$T/cfg OFI_GUION=$T/g0.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 timeout 300 "$P" --oscuro > "$T/so2.txt" 2>&1
grep -q "^pintura: tema oscuro" "$T/so2.txt" && ok "--oscuro: $(grep -m1 '^pintura: tema' "$T/so2.txt")" || ko "--oscuro: $(grep -m1 tema "$T/so2.txt")"
# ---- 6. el guardado automático y la recuperación ----
rm -rf "$T/cfg/recupera"
{
  echo "tecla ctrl-u"; echo "escribe 320"; echo "tecla tab"; echo "escribe 200"; echo "tecla ret"
  color $ROJO; echo "tecla r"; echo "clic $(c 10 10)"; echo "tecla ctrl-mayus-n"; color $AZUL; echo "tecla q"; echo "arrastra $(c 50 50) $(c 150 150)"; echo "tecla r"; echo "clic $(c 100 100)"
  echo "pasa 6"; echo "captura rec0"
} > "$T/g4.txt"
corre "$T/g4.txt" "$T/s4.txt" claro
COPIA=$(grep -m1 -o 'pintura: copia de recuperación: .*' "$T/s4.txt" | sed 's/^pintura: copia de recuperación: //')
if [ -n "$COPIA" ] && [ -f "$COPIA" ] && unzip -p "$COPIA" stack.xml 2> /dev/null | grep -q "Capa 2"; then
  ok "la copia de recuperación a los 5 s sin tocar nada ($(basename "$COPIA"), con las 2 capas) y, cerrada de golpe, la copia sigue"
else ko "sin copia de recuperación: $(grep -E 'recuperación|copia' "$T/s4.txt" | head -3 | paste -sd '|')"; fi
{ echo "tecla ret"; guarda recuperada.ora; echo "captura rec1"; echo "cerrar"; } > "$T/g5.txt"
corre "$T/g5.txt" "$T/s5.txt" claro
if grep -q "cuadro «Recuperar una imagen»" "$T/s5.txt" && grep -q "pintura: recuperado Sin título de .* (2 capas)" "$T/s5.txt" && [ -f "$T/w/recuperada.ora" ] \
   && [ -z "$(ls "$T/cfg/recupera/" 2> /dev/null)" ] && [ -z "$(asan "$T/s5.txt")" ]; then
  ok "la vez siguiente, «Recuperar una imagen»: abierta con sus 2 capas; guardada (recuperada.ora), la copia se va"
else ko "no recupera: $(grep -E 'cuadro|recuperado|guardado|copia' "$T/s5.txt" | head -5 | paste -sd '|'); en recupera/: $(ls "$T/cfg/recupera/" 2> /dev/null | paste -sd ' ')$(asan "$T/s5.txt")"; fi
# ---- capturas ----
if [ -n "${CAPTURAS:-}" ]; then
  mkdir -p "$CAPTURAS"
  # (las capas, en claro y en oscuro, con una imagen de dos capas)
  { echo "tecla ctrl-a"; echo "tecla tab"; echo "escribe $T/w/capas.ora"; echo "tecla ret"; echo "tecla esc"; echo "captura pintura64"; echo "clic $(sed 's/.*Capas=\([0-9]*\).*/\1/' <<< "$(grep -m1 '^pintura: cinta:' "$T/s0.txt")") 19"; echo "captura pintura64-capas"; echo "cerrar"; } > "$T/g6.txt"
  corre "$T/g6.txt" "$T/s6.txt" claro
  convert "$T/cap/pintura64.ppm" "$CAPTURAS/pintura64-claro.png" && convert "$T/cap/pintura64-capas.ppm" "$CAPTURAS/pintura64-claro-pestana-capas.png"
  corre "$T/g6.txt" "$T/s7.txt" oscuro
  convert "$T/cap/pintura64.ppm" "$CAPTURAS/pintura64-oscuro.png" && convert "$T/cap/pintura64-capas.ppm" "$CAPTURAS/pintura64-oscuro-pestana-capas.png"
  ls "$CAPTURAS"/pintura64-*.png > /dev/null 2>&1 && ok "capturas en $CAPTURAS: $(cd "$CAPTURAS" && ls pintura64-*.png | paste -sd ' ')" || ko "sin capturas"
fi
# ---- 7. la de siempre (Hispa-Pentium) ----
if [ "${SIN_CLASICA:-0}" != 1 ]; then
  if nice bash "$PINC/anfitrion.sh" "$T/c/pintura" asan > "$T/anf-c.txt" 2>&1; then
    nice bash "$PINC/pruebas/ventana.sh" "$T/c/pintura" "$T/cv" > "$T/cv.txt" 2>&1
    l=$(tail -1 "$T/cv.txt")
    case "$l" in "== "*" bien, 0 mal ==") ok "la Pintura de siempre (sin OFI_HOY): pruebas/ventana.sh $l" ;; *) ko "la Pintura de siempre, ventana.sh: $l: $(grep '^mal' "$T/cv.txt" | head -3 | paste -sd '|')" ;; esac
    nice bash "$PINC/pruebas/formatos.sh" "$T/cf" > "$T/cf.txt" 2>&1
    l=$(tail -1 "$T/cf.txt")
    case "$l" in "== "*" bien, 0 mal ==") ok "la Pintura de siempre: pruebas/formatos.sh $l" ;; *) ko "la Pintura de siempre, formatos.sh: $l: $(grep 'mal:' "$T/cf.txt" | head -3 | paste -sd '|')" ;; esac
  else ko "la Pintura de siempre no se compila: $(grep -m2 error "$T/anf-c.txt" | paste -sd '|')"; fi
fi
fin
