#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/pruebas_hoy.sh [CARPETA] - la Oficina 64 (docs/64/HISPA-64.md,
# «La Oficina 64») en el anfitrión, con ASan y UBSan: Pluma 2 y Cuentas 2
# con OFI_HOY (la ventana de mentira de comun/so_anfitrion.c, con guiones):
#   1. los temas (comun/prueba_tema.c): el contraste de las WCAG de cada par
#      del claro y del oscuro; el clásico, con los colores de siempre;
#   2. Pluma: la cinta (dónde están las pestañas: «pluma: cinta: ...»), el
#      corrector mientras se escribe (el trazo ondulado en la captura), el
#      guardado automático (5 s sin escribir, con «pasa» del guion: la copia
#      en recupera/), un cierre de golpe (la copia queda), la vez siguiente
#      «Recuperar un documento» (Abrir la copia), guardarla (y la copia se
#      va); la pestaña Ver y el botón del aspecto (oscuro, guardado en los
#      ajustes, y la vez siguiente sigue oscuro); la ventana estrecha («»»
#      con lo que no cabe); el PDF al momento (al lado del documento);
#   3. Cuentas: el oscuro (las celdas oscuras con la letra clara), las faltas
#      de las celdas de texto, el guardado automático y la recuperación;
#   4. sin OFI_TEMA, el clásico: la barra de menús de siempre (lo de
#      Hispa-Pentium no cambia).
# Dice «bien»/«MAL» de cada cosa y acaba con «N bien, M mal». Sin «make -j».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
T=${1:-$(mktemp -d)}
rm -rf "$T/cfg" "$T/cfg2" "$T/w" "$T/cap"
mkdir -p "$T/cap" "$T/w/C:/DOCUMENT"
PZ="python3 -I $RAIZ/castel/nucleo64/pantallazo.py"
DIC=$RAIZ/programas/comun/DICCIO.DAT
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
echo "== la Oficina 64 en el anfitrión (ASan y UBSan) =="
if ! nice bash "$AQUI/pluma/anfitrion.sh" "$T/p/pluma" asan > "$T/anf-pluma.txt" 2>&1 \
   || ! nice bash "$AQUI/cuentas/anfitrion.sh" "$T/c/cuentas" asan > "$T/anf-cuentas.txt" 2>&1; then
  ko "no se compilan Pluma o Cuentas con OFI_HOY: $(grep -h -m3 'error' "$T"/anf-*.txt | paste -sd '|')"
  echo "== la Oficina 64: $nok bien, $((fail)) mal"; exit 1
fi
if grep -q "warning" "$T"/anf-*.txt; then ko "avisos al compilar: $(grep -h -m3 warning "$T"/anf-*.txt | paste -sd '|')"; else ok "Pluma y Cuentas con OFI_HOY se compilan sin avisos (-Wall -Wextra)"; fi
# ---- 1. los temas ----
O=$T/p/obj-asan
BF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_HOY"
if gcc $BF -I"$AQUI/comun" -c "$AQUI/comun/prueba_tema.c" -o "$T/prueba_tema.o" 2> "$T/pt.txt" \
   && gcc $BF -o "$T/prueba_tema" "$T/prueba_tema.o" $O/comun_ui.o $O/comun_cinta.o $O/comun_iconos.o $O/comun_lienzo.o $O/comun_letras.o \
        $O/comun_texto.o $O/comun_ttf.o $O/letras_dejavu.o $O/comun_so_anfitrion.o -lm 2>> "$T/pt.txt" \
   && "$T/prueba_tema" > "$T/pt.txt" 2>&1; then
  ok "los temas: $(grep '^== temas' "$T/pt.txt" | sed 's/^== temas: //'); $(grep '^tema ' "$T/pt.txt" | paste -sd ';')"
else ko "los temas: $(grep -m4 'MAL\|error' "$T/pt.txt" | paste -sd '|')"; fi
# ---- 2. Pluma ----
cd "$T/w" || exit 1
pluma() {   # GUION SALIDA [VENTANA] [args...]: Pluma con el guion; el código en $r
  local g=$1 s=$2 v=${3:-1152x689}
  shift 3
  OFI_CARPETA=${CFG:-$T/cfg} OFI_GUION=$g OFI_CAPTURAS=$T/cap OFI_VENTANA=$v PLUMA_DICCIO=$DIC "$T/p/pluma" "$@" > "$s" 2>&1
  r=$?
}
cuentas() {
  local g=$1 s=$2 v=${3:-1152x689}
  shift 3
  OFI_CARPETA=${CFG:-$T/cfg} OFI_GUION=$g OFI_CAPTURAS=$T/cap OFI_VENTANA=$v PLUMA_DICCIO=$DIC "$T/c/cuentas" "$@" > "$s" 2>&1
  r=$?
}
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
# a) escribir con una falta, 6 s sin tocar nada: la copia; y fuera de golpe (el guion se acaba con el cuadro de guardar abierto)
cat > "$T/a.txt" << 'FIN'
escribe Prueba del guardado automático con una falta: cassa.
pasa 6
captura pa1
FIN
OFI_TEMA=claro pluma "$T/a.txt" "$T/pa.txt" 1152x689
CINTA=$(grep -m1 '^pluma: cinta: ' "$T/pa.txt")
COPIA=$(grep -m1 -o 'pluma: copia de recuperación: .*' "$T/pa.txt" | sed 's/^pluma: copia de recuperación: //')
NO=$($PZ cuenta "$T/cap/pa1.ppm" 200 150 800 200 D0201A 60 2> /dev/null)
if [ "$r" = 3 ] && [ -n "$CINTA" ] && [ -n "$COPIA" ] && [ -f "$COPIA" ] && [ -f "${COPIA%.PLU}.inf" ] && grep -q "^pluma: tema claro" "$T/pa.txt" && [ "${NO:-0}" -gt 8 ] && [ -z "$(asan "$T/pa.txt")" ]; then
  ok "Pluma de hoy: la cinta (${CINTA#pluma: cinta: }), la falta subrayada ($NO puntos del trazo), la copia de recuperación a los 5 s sin escribir ($(basename "$COPIA"), $(stat -c %s "$COPIA") octetos) y, cerrada de golpe, la copia sigue"
else ko "Pluma de hoy (código $r, trazo ${NO:-?}, copia «$COPIA»): $(grep -E '^pluma: (cinta|copia|tema)|guion' "$T/pa.txt" | head -5 | paste -sd '|')$(asan "$T/pa.txt")"; fi
# b) la vez siguiente: «Recuperar un documento», Abrir la copia, y guardarla
cat > "$T/b.txt" << 'FIN'
captura pb0
tecla ret
captura pb1
tecla ctrl-g
escribe recuperada
tecla ret
captura pb2
FIN
OFI_TEMA=claro pluma "$T/b.txt" "$T/pb.txt" 1152x689
TXT=$("$T/p/pluma" --texto "C:/DOCUMENT/recuperada.PLU" 2>&1)
if grep -q "^pluma: cuadro «Recuperar un documento»" "$T/pb.txt" && grep -q "^pluma: recuperado Documento1 de " "$T/pb.txt" \
   && grep -q "^pluma: guardado C:.DOCUMENT.recuperada.PLU" "$T/pb.txt" && grep -q "guardado automático con una falta" <<< "$TXT" \
   && [ ! -f "$COPIA" ] && [ -z "$(ls "$T/cfg/recupera/" 2> /dev/null)" ] && [ "$r" = 0 ] && [ -z "$(asan "$T/pb.txt")" ]; then
  ok "Pluma: la vez siguiente ofrece la copia («Recuperar un documento»: $(grep -m1 -o 'Pluma guardó [^,]*' "$T/pb.txt" || echo 'sí')), «Abrir la copia» la abre como estaba; guardada (recuperada.PLU, con el texto), la copia se va"
else ko "Pluma no recupera (código $r, texto «$(head -c 60 <<< "$TXT")», copia ${COPIA##*/} $( [ -f "$COPIA" ] && echo sigue)): $(grep -E '^pluma: (cuadro|recuperado|guardado|aviso)|guion' "$T/pb.txt" | head -6 | paste -sd '|'); en recupera/: $(ls "$T/cfg/recupera/" 2> /dev/null | paste -sd ' ')$(asan "$T/pb.txt")"; fi
# c) la pestaña Ver y el botón del aspecto (el 5.º de los rápidos): oscuro, guardado; y la vez siguiente, oscuro
Y=$(sed 's/.*y=\([0-9]*\);.*/\1/' <<< "$CINTA"); XV=$(grep -o ' Ver=[0-9]*' <<< "$CINTA" | cut -d= -f2)
XT=$(sed 's/.*rápidos: //' <<< "$CINTA" | awk '{print $5}')
printf 'captura pc0\nclic %s %s\ncaptura pc1\nclic %s %s\ncaptura pc2\n' "$XV" "$Y" "$XT" "$Y" > "$T/c.txt"
CFG=$T/cfg2 OFI_TEMA=hoy pluma "$T/c.txt" "$T/pc.txt" 1152x689
D1=$($PZ difiere "$T/cap/pc0.ppm" "$T/cap/pc1.ppm" 0 40 1152 40 2> /dev/null)
M2=$($PZ cuenta "$T/cap/pc2.ppm" 0 300 160 300 121417 2 2> /dev/null)
printf 'captura pc3\n' > "$T/c2.txt"
CFG=$T/cfg2 OFI_TEMA=hoy pluma "$T/c2.txt" "$T/pc2.txt" 1152x689
if grep -q "^pluma: tema oscuro" "$T/pc.txt" && grep -q "^tema=oscuro" "$T/cfg2/ajustes.txt" && [ "${D1:-0}" -gt 1000 ] && [ "${M2:-0}" -gt 20000 ] \
   && grep -q "^pluma: tema oscuro, letra 14" "$T/pc2.txt" && [ -z "$(asan "$T/pc.txt")" ]; then
  ok "Pluma: la pestaña Ver (cambian $D1 puntos de la cinta), el botón del aspecto: oscuro ($M2 puntos de la mesa oscura), guardado en ajustes.txt; la vez siguiente, oscuro"
else ko "Pluma: el aspecto no cambia (cinta $D1, mesa $M2): $(grep -E '^pluma: (tema|cinta)' "$T/pc.txt" "$T/pc2.txt" | head -4 | paste -sd '|'); $(cat "$T/cfg2/ajustes.txt" 2> /dev/null)$(asan "$T/pc.txt")"; fi
# d) la ventana estrecha: «»» con lo que no cabe; y el PDF al momento, al lado del documento
printf 'captura pd0\n' > "$T/d0.txt"
OFI_TEMA=claro pluma "$T/d0.txt" "$T/pd0.txt" 800x600
F=$(grep -m1 -o 'fuera=[0-9]*,[0-9]*' "$T/pd0.txt" | cut -d= -f2)
printf 'clic %s %s\nelige -1\ncaptura pd1\n' "${F%,*}" "${F#*,}" > "$T/d1.txt"
OFI_TEMA=claro pluma "$T/d1.txt" "$T/pd1.txt" 800x600
if [ -n "$F" ] && grep -q "^menú ([0-9]*, [0-9]*): .*Formato" "$T/pd1.txt" && [ -z "$(asan "$T/pd1.txt")" ]; then
  ok "Pluma en 800 x 600: lo que no cabe en la cinta, en «»» ($(grep -m1 '^menú' "$T/pd1.txt" | sed 's/^menú ([0-9, ]*): //' | cut -c1-90)...)"
else ko "Pluma en 800 x 600: sin «»» (fuera=$F): $(grep -E '^menú|cinta' "$T/pd1.txt" | head -3 | paste -sd '|')$(asan "$T/pd1.txt")"; fi
printf '{\\rtf1\\ansi{\\fonttbl{\\f0 DejaVu Serif;}}\\f0\\fs24 Carta de la asociaci\\'"'"'f3n para el PDF.\\par}\n' > "C:/DOCUMENT/carta.rtf"
"$T/p/pluma" --convierte "C:/DOCUMENT/carta.rtf" "C:/DOCUMENT/carta.odt" > /dev/null 2>&1
XP=$(sed 's/.*rápidos: //' <<< "$CINTA" | awk '{print $4}')
printf 'clic %s %s\ncaptura pe0\n' "$XP" "$Y" > "$T/e.txt"
OFI_TEMA=claro pluma "$T/e.txt" "$T/pe.txt" 1152x689 "C:/DOCUMENT/carta.odt"
if grep -q "^pluma: pdf C:/DOCUMENT/carta.pdf" "$T/pe.txt" && pdftotext "C:/DOCUMENT/carta.pdf" - 2> /dev/null | grep -q "asociación para el PDF" && [ -z "$(asan "$T/pe.txt")" ]; then
  ok "Pluma: el PDF al momento (el 4.º de los rápidos): C:/DOCUMENT/carta.pdf, al lado del documento, sin preguntar (pdftotext lo lee)"
else ko "Pluma: el PDF al momento: $(grep -E '^pluma: (pdf|aviso)' "$T/pe.txt" | head -3 | paste -sd '|')$(asan "$T/pe.txt")"; fi
# ---- 3. Cuentas ----
cat > "C:/DOCUMENT/cuotas.csv" << 'FIN'
Socio;Barrio;Cuota;Notas
Carmen Ruiz;Centro;24,00;al día
José Martín;Playa;12,00;llamarr la semana que biene
Total;;=SUMA(C2:C3);
FIN
printf 'captura cf0\n' > "$T/f.txt"
OFI_TEMA=oscuro cuentas "$T/f.txt" "$T/cf.txt" 1152x689 "C:/DOCUMENT/cuotas.csv"
CEL=$($PZ cuenta "$T/cap/cf0.ppm" 60 300 900 200 1A1D22 1 2> /dev/null)
CLA=$($PZ cuenta "$T/cap/cf0.ppm" 55 140 600 120 E2E6EB 40 2> /dev/null)
FAL=$($PZ cuenta "$T/cap/cf0.ppm" 380 140 500 120 FF7A6E 50 2> /dev/null)
if grep -q "^cuentas: tema oscuro" "$T/cf.txt" && grep -q "^cuentas: diccionario " "$T/cf.txt" && [ "${CEL:-0}" -gt 100000 ] && [ "${CLA:-0}" -gt 30 ] && [ "${FAL:-0}" -gt 8 ] && [ -z "$(asan "$T/cf.txt")" ]; then
  ok "Cuentas oscuro: las celdas oscuras ($CEL puntos), la letra clara ($CLA), las faltas de las celdas de texto subrayadas ($FAL puntos del trazo: «llamarr», «biene»)"
else ko "Cuentas oscuro: celdas ${CEL:-?}, letra ${CLA:-?}, faltas ${FAL:-?}: $(grep -E '^cuentas: (tema|diccionario|cinta)' "$T/cf.txt" | head -3 | paste -sd '|')$(asan "$T/cf.txt")"; fi
printf 'escribe Cuota de enero\ntecla ret\npasa 6\ncaptura cg0\n' > "$T/g.txt"
OFI_TEMA=claro cuentas "$T/g.txt" "$T/cg.txt" 1152x689
CC=$(grep -m1 -o 'cuentas: copia de recuperación: .*' "$T/cg.txt" | sed 's/^cuentas: copia de recuperación: //')
printf 'tecla ret\ncaptura ch0\ntecla ctrl-g\nescribe libro_recuperado\ntecla ret\n' > "$T/h.txt"
OFI_TEMA=claro cuentas "$T/h.txt" "$T/ch.txt" 1152x689
G=$(grep -m1 -o '^cuentas: guardado .*' "$T/ch.txt" | sed 's/^cuentas: guardado //')
if [ -n "$CC" ] && grep -q "^cuentas: cuadro «Recuperar un libro»" "$T/ch.txt" && grep -q "^cuentas: recuperado Libro1 de " "$T/ch.txt" && [ -n "$G" ] \
   && "$T/c/cuentas" --valores "$G" 2>&1 | grep -q "Cuota de enero" && [ -z "$(ls "$T/cfg/recupera/" 2> /dev/null)" ] && [ -z "$(asan "$T/ch.txt")" ]; then
  ok "Cuentas: la copia de recuperación ($(basename "$CC")), cerrada de golpe; la vez siguiente «Recuperar un libro», abierta y guardada ($(basename "$G"), con lo escrito); la copia se va"
else ko "Cuentas no recupera (copia «$CC», guardado «$G»: $("$T/c/cuentas" --valores "$G" 2>&1 | head -2 | paste -sd ' ')): $(grep -E '^cuentas: (cuadro|recuperado|guardado|copia)' "$T/cg.txt" "$T/ch.txt" | head -6 | paste -sd '|')$(asan "$T/ch.txt")"; fi
# ---- 4. sin OFI_TEMA: el clásico ----
printf 'captura pz0\n' > "$T/z.txt"
pluma "$T/z.txt" "$T/pz.txt" 1152x689
MEN=$($PZ cuenta "$T/cap/pz0.ppm" 0 0 1152 20 F7F9FC 0 2> /dev/null)
if ! grep -q "cinta\|tema" "$T/pz.txt" && [ "${MEN:-0}" -gt 10000 ] && [ -z "$(ls "$T/cfg" 2> /dev/null | grep -v recupera)" ]; then
  ok "sin OFI_TEMA, el clásico: la barra de menús de siempre ($MEN puntos de su color), sin cinta ni ajustes (lo de Hispa-Pentium, igual)"
else ko "sin OFI_TEMA no sale el clásico (barra $MEN): $(grep -E 'cinta|tema' "$T/pz.txt" | head -2 | paste -sd '|')"; fi
echo "== la Oficina 64: $nok bien, $fail mal"
[ $fail = 0 ]
