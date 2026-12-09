#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/accesorios/pruebas_accesorios.sh [CARPETA]
# Los accesorios de Hispa-64 (docs/64/HISPA-64.md, «Los accesorios de
# Hispa-64») en el anfitrión, con ASan y UBSan (la ventana de mentira de
# oficina/comun/so_anfitrion.c, con guiones; y lo que tienen sin ventana):
#   1. la Calculadora: las cuentas decimales (0,1 + 0,2), la de bolsillo y la
#      científica (2 + 3 × 4), el %, dividir entre 0, las funciones, el IVA y
#      la cinta, el conversor; y en la ventana, escrito con el teclado;
#   2. el Reloj: los festivos (Cataluña y Madrid), los relojes del mundo
#      (con su horario de verano), una alarma nueva con el teclado (en
#      alarmas.txt) y el vigía que la hace sonar (con «Parar» se apaga, era
#      de una vez), la cuenta atrás que sigue el vigía, el cronómetro y sus
#      vueltas (con «pasa» del guion);
#   3. el Mapa de caracteres: buscar por el nombre en español, en inglés y
#      por el código; la elegida, a «Para copiar» y al portapapeles;
#   4. el Bloc de notas: las diferencias, los colores de C, escribir (con ñ,
#      \ y @) y guardar, reemplazar con una expresión (\1), la copia del
#      guardado automático (5 s), un cierre de golpe y la recuperación;
#   5. el Lector de PDF: los campos, el índice, buscar, rellenar el
#      formulario (con la tabla clásica y con la de flujo: qpdf --check y
#      pdftotext lo leen), y la ventana con el PDF.
#   6. [h64-acerca-de] el «Acerca de Hispa-64» (ACERCA): escrito (--texto),
#      con la línea de los derechos tal cual; su ventana en claro y en oscuro
#      (Tab, «Copiar los datos» al portapapeles; Esc la cierra); y el
#      «Acerca de la Calculadora» (ap_acerca, el de todos los accesorios)
#      con la versión de Hispa-64 y la misma línea.
# Dice «bien»/«MAL» de cada cosa y acaba con «N bien, M mal». Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
T=${1:-$(mktemp -d)}
mkdir -p "$T"; T=$(cd "$T" && pwd)
rm -rf "$T/cfg" "$T/w" "$T/cap"
mkdir -p "$T/cap" "$T/w/C:/DOCUMENT"
B=$T/bin
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
echo "== los accesorios de Hispa-64 en el anfitrión (ASan y UBSan) =="
if ! nice "$AQUI/hazaccesorios.sh" "$B" asan > "$T/haz.txt" 2>&1; then
  ko "no se compilan: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "== los accesorios: $nok bien, $fail mal"; exit 1
fi
if grep -q "warning" "$T/haz.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/haz.txt" | paste -sd '|')"; else ok "se compilan sin avisos (-Wall -Wextra): $(tail -1 "$T/haz.txt")"; fi
export OFI_CARPETA=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 TZ=CET-1CEST,M3.5.0,M10.5.0/3 ASAN_OPTIONS=detect_leaks=0
cd "$T/w" || exit 1
# ---- 1. la Calculadora ----
calc() { "$B/CALCULADORA" --teclas "$@" 2> /dev/null | grep -m1 '^pantalla: ' | cut -c11-; }
r1=$(calc "0,1+0,2="); r2=$(calc "2+3*4="); r3=$(calc "2+3*4=" --cientifica); r4=$(calc "200+10%="); r5=$(calc "1/0=")
r6=$(calc "30{sen}" --cientifica); r7=$(calc "2{pot}10=" --cientifica); r8=$(calc "(2+3)*4=" --cientifica); r9=$(calc "5+2===")
r10=$(calc "27{raizn}3=" --cientifica); r11=$(calc "1{exp}3+1=" --cientifica)
if [ "$r1" = "0,3" ] && [ "$r2" = "20" ] && [ "$r3" = "14" ] && [ "$r4" = "220" ] && [ "$r5" = "No se puede dividir entre cero" ] && [ "$r6" = "0,5" ] \
   && [ "$r7" = "1.024" ] && [ "$r8" = "20" ] && [ "$r9" = "11" ] && [ "$r10" = "3" ] && [ "$r11" = "1.001" ]; then
  ok "Calculadora: 0,1+0,2=$r1; 2+3×4=$r2 (de bolsillo) y $r3 (científica); 200+10%=$r4; 1/0: «$r5»; sen 30°=$r6; 2^10=$r7; (2+3)×4=$r8; 5+2===$r9; ³√27=$r10; 1E3+1=$r11"
else ko "Calculadora: $r1 | $r2 | $r3 | $r4 | $r5 | $r6 | $r7 | $r8 | $r9 | $r10 | $r11"; fi
of=$("$B/CALCULADORA" --teclas "100{masiva}" --oficina 2> /dev/null); of2=$("$B/CALCULADORA" --teclas "121{menosiva}" --oficina 2> /dev/null)
of3=$("$B/CALCULADORA" --teclas "12,345+7,25=" --oficina 2> /dev/null)
if grep -q '^pantalla: 121,00$' <<< "$of" && grep -q '^cinta: 21,00 IVA 21 %$' <<< "$of" && grep -q '^pantalla: 100,00$' <<< "$of2" \
   && grep -q '^pantalla: 19,60$' <<< "$of3" && grep -q '^cinta: —— 19,60 \*$' <<< "$of3"; then
  ok "Calculadora de oficina: 100 +IVA = 121,00 (en la cinta, «21,00 IVA 21 %»); 121 −IVA = 100,00; 12,345 + 7,25 = 19,60 (los céntimos bien redondeados) con su total en la cinta"
else ko "Calculadora de oficina: $(paste -sd '|' <<< "$of$of2$of3")"; fi
u1=$("$B/CALCULADORA" --convierte Longitud mi km 1 2> /dev/null); u2=$("$B/CALCULADORA" --convierte Temperatura °F °C 212 2> /dev/null)
u3=$("$B/CALCULADORA" --convierte Volumen cda ml 2 2> /dev/null); u4=$("$B/CALCULADORA" --convierte Consumo "l/100" km/l 5 2> /dev/null)
if [ "$u1" = "1 mi = 1,609344 km" ] && [ "$u2" = "212 °F = 100 °C" ] && [ "$u3" = "2 cda = 30 ml" ]; then
  ok "el conversor: «$u1», «$u2», «$u3»"
else ko "el conversor: «$u1» «$u2» «$u3» «$u4»"; fi
printf 'escribe 12,5+7,25=\ncaptura calc1\ntecla ctrl-c\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=760x560 OFI_TEMA=claro "$B/CALCULADORA" > "$T/c1.txt" 2>&1
if grep -q "^calculadora: pantalla 19,75$" "$T/c1.txt" && grep -q "^calculadora: aviso: Copiado: 19,75" "$T/c1.txt" && [ -s "$T/cap/calc1.ppm" ] && [ -z "$(asan "$T/c1.txt")" ]; then
  ok "Calculadora en su ventana: escrito con el teclado, 12,5+7,25 = 19,75 y Ctrl+C lo copia"
else ko "Calculadora en su ventana: $(grep -E 'pantalla|aviso' "$T/c1.txt" | tail -3 | paste -sd '|')$(asan "$T/c1.txt")"; fi
# ---- 2. el Reloj ----
f1=$("$B/RELOJ" --festivos 2026 9 2> /dev/null); f2=$("$B/RELOJ" --festivos 2027 13 2> /dev/null)
if grep -q "Viernes, 11 de septiembre de 2026: Diada Nacional de Catalunya (comunidad)" <<< "$f1" && grep -q "Lunes, 6 de abril de 2026: Lunes de Pascua" <<< "$f1" \
   && grep -q "Viernes, 3 de abril de 2026: Viernes Santo (nacional)" <<< "$f1" && grep -q "Viernes, 19 de marzo de 2027: San José (comunidad)" <<< "$f2" \
   && [ "$(wc -l <<< "$f1")" = 14 ]; then
  ok "los festivos: Cataluña 2026 (14, con la Diada y el Lunes de Pascua; la Pascua de Meeus), Madrid 2027 (San José)"
else ko "los festivos: $(wc -l <<< "$f1") en Cataluña; $(head -3 <<< "$f2" | paste -sd '|')"; fi
m=$("$B/RELOJ" --mundo-ahora 2> /dev/null)
if grep -q "^Madrid: 10:20$" <<< "$m" && grep -q "^Nueva York: 04:20$" <<< "$m" && grep -q "^Sídney: 20:20 (verano)$" <<< "$m" && grep -q "^Santiago de Chile: 06:20 (verano)$" <<< "$m" && grep -q "^Londres: 09:20$" <<< "$m"; then
  ok "los relojes del mundo (el 22/11/2026 a las 9:20 UTC): Madrid 10:20, Nueva York 04:20, Sídney 20:20 y Santiago 06:20 (con su verano del sur)"
else ko "los relojes del mundo: $(grep -E '^(Madrid|Nueva York|Sídney|Santiago de Chile|Londres):' <<< "$m" | paste -sd '|')"; fi
printf 'escribe n\ntecla tab\ntecla tab\nescribe Pastillas ñ\ntecla tab\ntecla espacio\ntecla tab\ntecla espacio\ntecla tab\ntecla espacio\ntecla tab\ntecla espacio\ntecla tab\ntecla espacio\ntecla ret\ncaptura reloj1\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=900x600 OFI_TEMA=claro "$B/RELOJ" --alarmas > "$T/r1.txt" 2>&1
# [0.14] el aviso del vigía va al globo del escritorio (oficina/comun/avisa.c):
# aquí, uno de mentira que contesta «el primer botón» («Parar») a cada uno
export AVISA_NOMBRE=hispa-avisos-acc-$$
responde() {   # LISTO: el socket de los avisos de mentira (se va solo a los 20 s sin nada)
  python3 -I -c '
import socket, sys
s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
s.bind(b"\0" + sys.argv[1].encode())
s.settimeout(20)
open(sys.argv[2], "w").close()
while True:
    try:
        m, a = s.recvfrom(4096)
    except OSError:
        break
    t = m.decode("utf-8", "replace")
    if t.startswith("HAV1\n") and "\nid=" in t and a:
        s.sendto(("HAV1R\nid=%s\nboton=1\n" % t.split("\nid=")[1].split("\n")[0]).encode(), a)
' "$AVISA_NOMBRE" "$1" &
  RESP=$!
  for _ in 1 2 3 4 5 6 7 8 9 10; do [ -f "$1" ] && break; sleep 0.2; done
}
printf 'tecla ret\n' > "$T/g2.txt"
rm -f "$T/listo1"; responde "$T/listo1"
RELOJ_VIGIA_PRUEBA=1 OFI_GUION=$T/g2.txt "$B/RELOJ" --vigia > "$T/r2.txt" 2>&1
kill "$RESP" 2> /dev/null; wait "$RESP" 2> /dev/null
if grep -q "^07:30|0000000|0|Pastillas ñ$" "$T/cfg/reloj/alarmas.txt" && grep -q "^lanza: RELOJ --vigia" "$T/r1.txt" && grep -q "^reloj: vigía: suena «Alarma: Pastillas ñ» (07:30)" "$T/r2.txt" \
   && grep -q "^aviso: «Alarma: Pastillas ñ»: Parar" "$T/r2.txt" && grep -q "no hay alarmas encendidas; fuera" "$T/r2.txt" && [ -z "$(asan "$T/r1.txt")$(asan "$T/r2.txt")" ]; then
  ok "el Reloj: una alarma nueva con el teclado (a las 07:30, «Pastillas ñ», una vez), el vigía arrancado; el vigía la hace sonar (con su notificación), «Parar» la apaga y se va"
else ko "el Reloj y su vigía: $(cat "$T/cfg/reloj/alarmas.txt" 2> /dev/null); $(grep -E 'vigía|aviso' "$T/r1.txt" "$T/r2.txt" | tail -4 | paste -sd '|')$(asan "$T/r1.txt")$(asan "$T/r2.txt")"; fi
echo "fin=$((1795339200 + 300))" > "$T/cfg/reloj/cuenta.txt"
printf 'tecla ret\n' > "$T/g2.txt"
rm -f "$T/listo2"; responde "$T/listo2"
RELOJ_VIGIA_PRUEBA=1 OFI_GUION=$T/g2.txt "$B/RELOJ" --vigia > "$T/r3.txt" 2>&1
kill "$RESP" 2> /dev/null; wait "$RESP" 2> /dev/null
unset AVISA_NOMBRE
if grep -q "suena «Se acabó la cuenta atrás» (10:25)" "$T/r3.txt" && [ ! -f "$T/cfg/reloj/cuenta.txt" ] && [ "$(grep -c "suena" "$T/r3.txt")" = 1 ] && grep -q "no hay alarmas encendidas; fuera" "$T/r3.txt"; then
  ok "la cuenta atrás con el Reloj cerrado: el vigía avisa a su hora (10:25), «Parar» y se va"
else ko "la cuenta atrás del vigía: $(grep -E 'suena|aviso' "$T/r3.txt" | paste -sd '|')"; fi
printf 'tecla espacio\npasa 3\nescribe v\npasa 2\nescribe v\ntecla espacio\ncaptura reloj2\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=900x600 OFI_TEMA=oscuro "$B/RELOJ" --cronometro > "$T/r4.txt" 2>&1
if grep -q "^reloj: vuelta 1: 00:03,0" "$T/r4.txt" && grep -q "^reloj: vuelta 2: 00:05,0" "$T/r4.txt" && grep -q "^reloj: cronómetro parado 00:05,0" "$T/r4.txt" && [ -z "$(asan "$T/r4.txt")" ]; then
  ok "el cronómetro: la barra lo pone en marcha, dos vueltas (3 s y 5 s) y parado en 5 s"
else ko "el cronómetro: $(grep -E 'vuelta|cronómetro' "$T/r4.txt" | paste -sd '|')$(asan "$T/r4.txt")"; fi
# ---- 3. el Mapa de caracteres ----
k1=$("$B/CARACTERES" --lista eñe 2> /dev/null | head -2 | cut -d" " -f1 | paste -sd " "); k2=$("$B/CARACTERES" --lista U+20AC 2> /dev/null | head -1)
k3=$("$B/CARACTERES" --lista "rightwards arrow" 2> /dev/null | head -1); k4=$("$B/CARACTERES" --lista alfa 2> /dev/null | head -2 | cut -d' ' -f1 | paste -sd ' ')
if [ "$k1" = "Ñ ñ" ] && grep -q "^€ U+20AC euro" <<< "$k2" && grep -q "^→ U+2192 flecha a la derecha" <<< "$k3" && [ "$k4" = "Α α" ]; then
  ok "el Mapa de caracteres busca: «eñe» ($k1), «U+20AC» (€), «rightwards arrow» (→, «flecha a la derecha»), «alfa» ($k4)"
else ko "el Mapa de caracteres: «$k1» «$k2» «$k3» «$k4»"; fi
printf 'escribe flecha a la der\ntecla ret\ntecla abajo\ntecla ret\ncaptura car1\ntecla mayus-ctrl-c\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=900x620 OFI_TEMA=claro "$B/CARACTERES" > "$T/k.txt" 2>&1
if grep -q "^caracteres: para copiar «→" "$T/k.txt" && grep -q "DejaVu Sans entera" "$T/k.txt" && [ -z "$(asan "$T/k.txt")" ]; then
  ok "el Mapa en su ventana: escrito «flecha a la der», Intro: «$(grep '^caracteres: para copiar' "$T/k.txt" | tail -1 | cut -d'«' -f2)»"
else ko "el Mapa en su ventana: $(grep -E 'para copiar|busca|elegida' "$T/k.txt" | tail -3 | paste -sd '|')$(asan "$T/k.txt")"; fi
# ---- 4. el Bloc de notas ----
printf 'línea uno\nlínea dos\ntres\ncuatro\n' > "C:/DOCUMENT/a.txt"
printf 'línea uno\nlínea 2\ntres\ncuatro\ncinco\n' > "C:/DOCUMENT/b.txt"
d=$("$B/BLOC" --diferencias "C:/DOCUMENT/a.txt" "C:/DOCUMENT/b.txt" 2> /dev/null | paste -sd '|')
cp "$AQUI/../bloc/difer.c" "C:/DOCUMENT/difer.c"
co=$("$B/BLOC" --colores "C:/DOCUMENT/difer.c" 2> /dev/null)
if [ "$d" = "− línea dos|+ línea 2|+ cinco" ] && grep -q '^7: tipo«uint32_t» clave«const» tipo«char» tipo«int»' <<< "$co" && grep -q '^1: comentario«' <<< "$co" && grep -q '^5: directiva«#include » cadena«"difer.h"»' <<< "$co"; then
  ok "el Bloc compara («$d») y colorea C (tipos, claves, comentarios, #include y su cadena)"
else ko "el Bloc: «$d»; $(sed -n 2,8p <<< "$co" | paste -sd '|')"; fi
printf 'escribe Año ñandú \\ @ €\ntecla ret\nescribe línea 7 y línea 8\ntecla ctrl-g\nescribe nota1.txt\ntecla ret\ncaptura bloc1\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=1000x680 OFI_TEMA=claro "$B/BLOC" > "$T/b1.txt" 2>&1
if [ "$(cat "C:/DOCUMENT/nota1.txt" 2> /dev/null)" = "$(printf 'Año ñandú \\ @ €\nlínea 7 y línea 8')" ] && [ -z "$(asan "$T/b1.txt")" ]; then
  ok "el Bloc: escrito con ñ, \\, @ y € y guardado (Guardar como: nota1.txt, en UTF-8)"
else ko "el Bloc no guarda lo escrito: «$(cat "C:/DOCUMENT/nota1.txt" 2> /dev/null | paste -sd '|')»; $(grep -E 'aviso|guardado|cuadro' "$T/b1.txt" | tail -3 | paste -sd '|')$(asan "$T/b1.txt")"; fi
# reemplazar todos con una expresión (Ctrl+R la enciende; Ctrl+Intro, todos) y guardar
printf 'tecla ctrl-h\ntecla ctrl-r\nescribe l(í)nea ([0-9])\ntecla tab\nescribe L\\1NEA=\\2\ncaptura bloc2\ntecla ctrl-ret\ntecla esc\ntecla ctrl-g\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=1000x680 OFI_TEMA=oscuro "$B/BLOC" "C:/DOCUMENT/nota1.txt" > "$T/b2.txt" 2>&1
if grep -q "^bloc: reemplazados 2" "$T/b2.txt" && grep -q "LíNEA=7 y LíNEA=8" "C:/DOCUMENT/nota1.txt" && [ -z "$(asan "$T/b2.txt")" ]; then
  ok "el Bloc: reemplazar todos con una expresión («l(í)nea ([0-9])» por «L\\1NEA=\\2»: $(sed -n 2p "C:/DOCUMENT/nota1.txt"))"
else ko "el Bloc no reemplaza con expresiones: $(grep -E 'reemplaz|aviso|guardado' "$T/b2.txt" | tail -3 | paste -sd '|'); «$(sed -n 2p "C:/DOCUMENT/nota1.txt")»$(asan "$T/b2.txt")"; fi
# el guardado automático: escribir, 6 s sin tocar nada, y fuera de golpe; la vez siguiente, recuperar
printf 'escribe Esto no se puede perder: ñ\npasa 6\ncaptura bloc3\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=1000x680 OFI_TEMA=claro "$B/BLOC" > "$T/b3.txt" 2>&1
CP=$(grep -m1 -o 'bloc: copia de recuperación: .*' "$T/b3.txt" | cut -d' ' -f5-)
printf 'captura bloc4\ntecla ret\ntecla ctrl-g\nescribe recuperada.txt\ntecla ret\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=1000x680 OFI_TEMA=claro "$B/BLOC" > "$T/b4.txt" 2>&1
if [ -n "$CP" ] && grep -q "^bloc: cuadro «Recuperar»" "$T/b4.txt" && grep -q "^Esto no se puede perder: ñ$" "C:/DOCUMENT/recuperada.txt" 2> /dev/null \
   && [ -z "$(ls "$T/cfg/oficina/recupera/" 2> /dev/null)" ] && [ -z "$(asan "$T/b3.txt")$(asan "$T/b4.txt")" ]; then
  ok "el Bloc: la copia a los 5 s sin escribir ($(basename "$CP")), cerrado de golpe; la vez siguiente «Recuperar» la abre y, guardada, la copia se va"
else ko "el Bloc no recupera: copia «$CP»; $(grep -E 'cuadro|recuper|guardado' "$T/b4.txt" | head -4 | paste -sd '|'); en recupera: $(ls "$T/cfg/oficina/recupera/" 2> /dev/null | paste -sd ' ')$(asan "$T/b3.txt")$(asan "$T/b4.txt")"; fi
# ---- 5. el Lector de PDF ----
for x in clasica flujo; do
  arg=""; [ $x = flujo ] && arg=xref-flujo
  python3 -I "$AQUI/../lector/haz_prueba_pdf.py" "C:/DOCUMENT/alta-$x.pdf" $arg
  cm=$("$B/LECTOR" --campos "C:/DOCUMENT/alta-$x.pdf" 2> /dev/null)
  rl=$("$B/LECTOR" --rellena "C:/DOCUMENT/alta-$x.pdf" "C:/DOCUMENT/relleno-$x.pdf" "nombre=María Peña Núñez" socio=si cuota=mensual 2>&1)
  cm2=$("$B/LECTOR" --campos "C:/DOCUMENT/relleno-$x.pdf" 2> /dev/null)
  qp=$(qpdf --check "C:/DOCUMENT/relleno-$x.pdf" 2>&1 | tail -1)
  pt=$(pdftotext "C:/DOCUMENT/relleno-$x.pdf" - 2> /dev/null | tr '\n' ' ')
  if grep -q "^(4 campos)$" <<< "$cm" && grep -q "^nombre: texto, página 1, María Peña Núñez$" <<< "$cm2" && grep -q "^socio: casilla, página 1, Si$" <<< "$cm2" \
     && grep -q "^cuota: opción, página 2, mensual$" <<< "$cm2" && grep -q "cuota: opción, página 2, Off" <<< "$cm2" && grep -q "No syntax or stream encoding errors" <<< "$qp$(qpdf --check "C:/DOCUMENT/relleno-$x.pdf" 2>&1)" \
     && grep -q "María Peña Núñez" <<< "$pt" && ! grep -q "Sanitizer\|runtime error" <<< "$rl$cm$cm2"; then
    ok "el Lector rellena el formulario (tabla $x): el nombre con tildes y ñ, la casilla y la opción «mensual»; la actualización incremental, bien para qpdf --check, y pdftotext lee el nombre (de su aspecto)"
  else ko "el Lector no rellena (tabla $x): $(paste -sd '|' <<< "$cm2"); qpdf: $qp; pdftotext: $(cut -c1-80 <<< "$pt"); $(grep -m2 'Sanitizer\|runtime error\|no se ha' <<< "$rl")"; fi
done
mk=$("$B/LECTOR" --marcadores "C:/DOCUMENT/alta-clasica.pdf" 2> /dev/null | paste -sd '|'); bs=$("$B/LECTOR" --busca "C:/DOCUMENT/alta-clasica.pdf" cuota 2> /dev/null | paste -sd '|')
if [ "$mk" = "Datos (página 1)|Cuota (página 2)|(2 marcadores)" ] && grep -q "^página 2: «cuota»|página 2: «cuota»|(2)$\|página 2: «cuota».*(3)$" <<< "$bs"; then
  ok "el Lector: el índice («$mk») y buscar («cuota»: $(grep -o '([0-9]*)$' <<< "$bs"), sin mirar mayúsculas)"
else ko "el Lector: índice «$mk»; buscar «$bs»"; fi
printf 'captura pdf1\ntecla ctrl-f\nescribe cuota\ntecla ret\ncaptura pdf2\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_VENTANA=1100x760 OFI_TEMA=claro "$B/LECTOR" "C:/DOCUMENT/relleno-clasica.pdf" > "$T/l1.txt" 2>&1
if grep -q "^lector: abierto C:/DOCUMENT/relleno-clasica.pdf (2 páginas, 2 marcadores, 4 campos)" "$T/l1.txt" && grep -q "^lector: «cuota»: [1-9]" "$T/l1.txt" && [ -s "$T/cap/pdf2.ppm" ] && [ -z "$(asan "$T/l1.txt")" ]; then
  ok "el Lector en su ventana: el PDF relleno (2 páginas, el índice, 4 campos) y buscar con Ctrl+F"
else ko "el Lector en su ventana: $(grep -E '^lector' "$T/l1.txt" | head -4 | paste -sd '|')$(asan "$T/l1.txt")"; fi
# ---- 6. [h64-acerca-de] el «Acerca de Hispa-64» ----
CR="Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior."
tx=$("$B/ACERCA" --texto 2>&1)
if grep -q "^Hispa-64 0\.[0-9.]*, del [0-9]* de [a-z]* de 20[0-9][0-9]$" <<< "$tx" && grep -q "^Procesador: " <<< "$tx" && grep -q "^Memoria: .*(libres: " <<< "$tx" \
   && grep -qxF "$CR" <<< "$tx" && ! grep -q "Sanitizer\|runtime error" <<< "$tx"; then
  ok "ACERCA --texto: «$(head -1 <<< "$tx")», el equipo, el procesador, la memoria y «$CR»"
else ko "ACERCA --texto: $(paste -sd '|' <<< "$tx" | cut -c1-300)"; fi
for tema in claro oscuro; do
  printf 'captura acerca-%s\ntecla tab\ntecla ret\ncaptura acerca-%s-copiado\ntecla esc\n' $tema $tema > "$T/g.txt"
  OFI_GUION=$T/g.txt OFI_TEMA=$tema "$B/ACERCA" > "$T/ac-$tema.txt" 2>&1
  if grep -q "^acerca: lista (660x430), tema $tema" "$T/ac-$tema.txt" && grep -qxF "acerca: «$CR»" "$T/ac-$tema.txt" \
     && grep -q "^acerca: copiados los datos al portapapeles" "$T/ac-$tema.txt" && grep -q "^acerca: Esc" "$T/ac-$tema.txt" \
     && [ -s "$T/cap/acerca-$tema.ppm" ] && [ -z "$(asan "$T/ac-$tema.txt")" ]; then
    ok "ACERCA en su ventana ($tema): el cuadro con «$CR»; Tab e Intro copian los datos; Esc lo cierra (captura: $T/cap/acerca-$tema.ppm)"
  else ko "ACERCA en su ventana ($tema): $(grep -E '^acerca|^ventana' "$T/ac-$tema.txt" | head -5 | paste -sd '|' | cut -c1-300)$(asan "$T/ac-$tema.txt")"; fi
done
printf 'tecla f10\nelige 3\ncaptura calc-acerca\ntecla ret\n' > "$T/g.txt"
OFI_GUION=$T/g.txt OFI_TEMA=claro "$B/CALCULADORA" > "$T/ca.txt" 2>&1
if grep -qxF "calculadora: Acerca de: $CR" "$T/ca.txt" && [ -s "$T/cap/calc-acerca.ppm" ] && [ -z "$(asan "$T/ca.txt")" ]; then
  ok "«Acerca de la Calculadora» (ap_acerca, el de todos los accesorios y de la Oficina 64): con «$CR» (captura: $T/cap/calc-acerca.ppm)"
else ko "«Acerca de la Calculadora»: $(grep -E 'Acerca|cuadro|guion' "$T/ca.txt" | head -3 | paste -sd '|')$(asan "$T/ca.txt")"; fi
echo "== los accesorios: $nok bien, $fail mal"
[ "$fail" = 0 ]
