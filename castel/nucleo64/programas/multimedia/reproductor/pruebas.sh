#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/reproductor/pruebas.sh [CARPETA] - el Reproductor de Hispa-64 en
# el anfitrión (Linux), con ASan y UBSan (anfitrion.sh). Todo lo que suena
# es nuestro: lo hace castel/nucleo32/reproductor/pruebas/haz_pruebas.py
# (tonos y escalas; el ffmpeg del anfitrión solo codifica) y el vídeo, el
# «testsrc» de ffmpeg (un dibujo sintético) con un seno.
#   1. se compila sin avisos; y el de Hispa-Pentium (su anfitrion.sh), igual;
#   2. el motor: MP3, OGG, FLAC, WAV y un módulo MOD tocados por el /dev/dsp
#      de mentira (REPRO_DSP) dan lo mismo que el motor de Hispa-Pentium
#      («repro motor») y lo que dura; buscar; la carátula de dentro;
#   3. la lista: añadir (también .M3U y .PLS) y guardarla;
#   4. la biblioteca por discos (las etiquetas y las carpetas; FOLDER.JPG,
#      la carátula de dentro);
#   5. la radio por un servidor de mentira (pruebas/servidor.py, en
#      127.0.0.1, con setsid y parado con kill -- -PGID): MP3 con los
#      metadatos ICY (con ñ y –), Ogg Vorbis encadenado, una lista .PLS y una
#      dirección que no está (404);
#   6. los podcasts: el RSS (CDATA, entidades, las duraciones), escuchar en
#      directo, bajar el episodio;
#   7. el vídeo MPEG-1 con su sonido: los cuadros, los que llegan tarde, el
#      sonido que dura lo que el vídeo y el cuadro de los 2 s igual que el de
#      ffmpeg;
#   8. el contraste de los colores (WCAG) en el claro y el oscuro;
#   9. la ventana (la de mentira, 1280 x 800, con un guion): sus secciones,
#      tocar y pausa con el ratón, el tema oscuro (y se guarda); las
#      capturas de cada sección en claro y en oscuro (CAPTURAS=carpeta: allí,
#      en PNG).
# Dice «bien»/«MAL» de cada cosa y acaba con «== Reproductor 64: N bien, M mal».
set -u
[ -n "${MM_DE265:-}" ] || export MM_DE265=$("$(dirname "$(readlink -f "$0")")/../comun/hazlibs.sh" anfitrion 2> /dev/null | grep "^de265: " | cut -d" " -f2)   # [licencia] el ayudante de HEIC (aparte)
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../../..")
RD=$R/castel/nucleo32/reproductor
T=${1:-$(mktemp -d)}
mkdir -p "$T"
T=$(readlink -f "$T")
nok=0; nmal=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; nmal=$((nmal + 1)); }
fin() { echo "== Reproductor 64: $nok bien, $nmal mal"; [ -n "${PGS:-}" ] && kill -- -"$PGS" 2> /dev/null; exit $((nmal != 0)); }
export ASAN_OPTIONS=detect_leaks=0
export REPRO_CARPETA=$T/cfg REPRO_PODCASTS=$T/podcasts HOME=$T/casa
mkdir -p "$T/cfg" "$T/casa"
echo "== el Reproductor de Hispa-64 en el anfitrión (ASan y UBSan) =="
# ---- 1. compilar ----
if bash "$AQUI/anfitrion.sh" "$T/repro" asan > "$T/compila.txt" 2>&1; then
  if grep -q "warning" "$T/compila.txt"; then ko "avisos al compilar: $(grep -m3 warning "$T/compila.txt" | paste -sd '|')"
  else ok "REPRODUC y el motor sin ventana se compilan sin avisos (-Wall -Wextra), el motor de Hispa-Pentium con solo los rpx_* a la vista"; fi
else ko "anfitrion.sh no compila: $(grep -m3 'error' "$T/compila.txt" | paste -sd '|')"; fin; fi
P=$T/repro-prueba
if bash "$RD/anfitrion.sh" "$T/repro-pentium" asan > "$T/compila-pentium.txt" 2>&1; then ok "el Reproductor de Hispa-Pentium (su anfitrion.sh) se sigue compilando"
else ko "el de Hispa-Pentium no compila: $(tail -3 "$T/compila-pentium.txt" | paste -sd '|')"; fi
F=$T/f
if [ ! -f "$F/escala.mp3" ]; then
  nice python3 -I "$RD/pruebas/haz_pruebas.py" "$F" > "$T/haz.txt" 2>&1 || { ko "haz_pruebas.py: $(tail -2 "$T/haz.txt")"; fin; }
fi
C="python3 -I $RD/pruebas/compara.py"
# ---- 2. el motor ----
for f in escala.mp3:MP3 escala.ogg:"OGG Vorbis" escala.flac:FLAC escala.wav:WAV esc_ima.wav:"WAV IMA-ADPCM" PRUEBA.MOD:"MOD"; do
  a=${f%%:*}; n=${f#*:}
  REPRO_DSP=$T/m-$a.wav "$P" toca "$F/$a" > "$T/m-$a.txt" 2>&1
  REPRO_RG=1 REPRO_WAV=$T/r-$a.wav "$T/repro-pentium" motor "$T/r-$a.wav" "$F/$a" > /dev/null 2>&1
  l=$($C "$T/m-$a.wav" "$T/r-$a.wav" 2>&1 | head -1)
  tr=$(grep -o 'fin: [0-9]*' "$T/m-$a.txt" | grep -o '[0-9]*$')
  if grep -q "^suena: " "$T/m-$a.txt" && echo "$l" | grep -q "desfase=0 " && echo "$l" | grep -Eq "snr=(inf|[0-9]{3}|9[0-9])"; then
    ok "$n por el /dev/dsp de mentira: lo mismo que el motor de Hispa-Pentium ($l; $tr tramas a 48 kHz; $(grep -o '^suena: .*' "$T/m-$a.txt" | cut -c8-90))"
  else ko "$n: $l; $(tail -3 "$T/m-$a.txt" | paste -sd '|')"; fi
done
REPRO_DSP=$T/b.wav "$P" busca "$F/escala.flac" 6000 > "$T/b.txt" 2>&1
tb=$(grep -o 'fin: [0-9]*' "$T/b.txt" | grep -o '[0-9]*$')
if grep -q "^buscado: va por 6[0-9][0-9][0-9] ms" "$T/b.txt" && [ "${tb:-0}" -lt 300000 ]; then ok "buscar (a los 6 s del FLAC de 10): $(grep -o '^buscado: .*' "$T/b.txt"); $tb tramas en total"
else ko "buscar: $(cat "$T/b.txt" | paste -sd '|')"; fi
REPRO_DSP=$T/c.wav "$P" toca "$F/esc_car.flac" > "$T/c.txt" 2>&1
if grep -q "^carátula: [0-9]* octetos" "$T/c.txt"; then ok "la carátula de dentro del FLAC ($(grep -o 'carátula: .*' "$T/c.txt"))"; else ko "sin la carátula del FLAC: $(paste -sd '|' "$T/c.txt")"; fi
# ---- 3. la lista ----
"$P" lista "$F/escala.mp3" "$F/lista.pls" "$F/seno_a.ogg" "$T/mi.m3u" > "$T/l.txt" 2>&1
if grep -q "^lista: 4 canciones; guardada: 0" "$T/l.txt" && head -1 "$T/mi.m3u" | grep -q "#EXTM3U" && [ "$(grep -vc '^#' "$T/mi.m3u")" = 4 ]; then
  ok "la lista: añadir (con una .PLS dentro) y guardarla en .M3U ($(grep -c . "$T/mi.m3u") renglones)"
else ko "la lista: $(paste -sd '|' "$T/l.txt")"; fi
# ---- 4. la biblioteca ----
B=$T/musica; rm -rf "$B"; mkdir -p "$B/Tonos" "$B/Otra carpeta/Senos"
cp "$F/escala.mp3" "$F/esc_car.flac" "$B/Tonos/"
cp "$F/seno_a.wav" "$F/seno_b.wav" "$B/Otra carpeta/Senos/"; cp "$F/caratula.png" "$B/Otra carpeta/Senos/Folder.png"
"$P" bib "$B" > "$T/bib.txt" 2>&1
if grep -q "^biblioteca: 2 discos" "$T/bib.txt" && grep -q "«Tonos de Pentium» de «Hispa-DOS», 2 canciones.*carátula sí" "$T/bib.txt" && grep -q "«Senos» de «», 2 canciones.*carátula sí" "$T/bib.txt"; then
  ok "la biblioteca: 2 discos (uno por sus etiquetas, el otro por su carpeta), con sus carátulas (la de dentro y Folder.png)"
else ko "la biblioteca: $(paste -sd '|' "$T/bib.txt")"; fi
# ---- 5 y 6. la radio y los podcasts, con un servidor de mentira ----
PUERTO=$((20000 + RANDOM % 20000))
setsid python3 -I "$AQUI/pruebas/servidor.py" "$PUERTO" "$F" > "$T/servidor.txt" 2>&1 &
PGS=$!
for i in $(seq 1 50); do curl -s -o /dev/null "http://127.0.0.1:$PUERTO/rss.xml" && break; sleep 0.1; done
U=http://127.0.0.1:$PUERTO
radio() {   # NOMBRE RUTA SEGUNDOS
  PRUEBA_RELOJ=1 REPRO_DSP=$T/radio-$1.wav "$P" radio "$U/$2" "$3" > "$T/radio-$1.txt" 2>&1
}
radio mp3 mp3 5
tr=$(grep -o '[0-9]* tramas dadas' "$T/radio-mp3.txt" | grep -o '^[0-9]*')
if grep -q "^radio: estado 3: En directo" "$T/radio-mp3.txt" && grep -q "título «Hispa-64 – la escala de ñandú»" "$T/radio-mp3.txt" && [ "${tr:-0}" -gt 48000 ]; then
  ok "la radio MP3 (con icy-metaint): conectando, cargando, en directo; el título ICY con ñ y –; $tr tramas en 5 s; $(grep -o '[0-9]* kbps' "$T/radio-mp3.txt")"
else ko "la radio MP3: $(paste -sd '|' "$T/radio-mp3.txt")"; fi
radio ogg ogg 8
tr=$(grep -o '[0-9]* tramas dadas' "$T/radio-ogg.txt" | grep -o '^[0-9]*')
if grep -q "^radio: estado 3: En directo" "$T/radio-ogg.txt" && [ "${tr:-0}" -gt 96000 ]; then ok "la radio Ogg Vorbis (un flujo detrás de otro): $tr tramas en 8 s"
else ko "la radio Ogg: $(paste -sd '|' "$T/radio-ogg.txt")"; fi
radio pls emisora.pls 4
if grep -q "^radio: estado 3" "$T/radio-pls.txt"; then ok "una emisora por su lista .PLS"; else ko "la .PLS: $(paste -sd '|' "$T/radio-pls.txt")"; fi
radio no no-esta 4
if grep -q "^radio: estado 4: La emisora no contesta" "$T/radio-no.txt"; then ok "una dirección que no está (404): «$(grep -o 'La emisora no contesta.*' "$T/radio-no.txt" | head -1)»"
else ko "el 404: $(paste -sd '|' "$T/radio-no.txt")"; fi
rm -rf "$T/podcasts" "$T/cfg/podcasts.txt" "$T/cfg/escuchados.txt" "$T"/cfg/pod-*.xml
PRUEBA_RELOJ=1 REPRO_DSP=$T/pod.wav "$P" podcast "$U/rss.xml" > "$T/pod.txt" 2>&1
if grep -q "^podcast: «Podcast de prueba & tonos», 2 episodios" "$T/pod.txt" && grep -q "^episodio 0: «Episodio 1: la escala», 30/11/2026, 10 s, nuevo, sin bajar" "$T/pod.txt" \
   && grep -q "^episodio 1: «Episodio 2: el seno él solo», 29/11/2026, 6 s" "$T/pod.txt" && grep -q "^podcast: estado 3" "$T/pod.txt" \
   && grep -q "^episodio 0 después: escuchado, bajado" "$T/pod.txt" && cmp -s "$F/escala.mp3" "$T/podcasts/Podcast de prueba & tonos/ep1.mp3"; then
  ok "los podcasts: el RSS (CDATA, &amp;, &#233;, las fechas y las duraciones), escuchar en directo, marcado como escuchado y bajado a Podcasts/ (igual octeto a octeto)"
else ko "los podcasts: $(paste -sd '|' "$T/pod.txt")"; fi
kill -- -"$PGS" 2> /dev/null; PGS=""
# ---- 7. el vídeo ----
if [ ! -f "$F/prueba.mpg" ] && command -v ffmpeg > /dev/null; then
  nice ffmpeg -hide_banner -loglevel error -y -f lavfi -i testsrc=size=320x240:rate=25 -f lavfi -i sine=frequency=440:sample_rate=44100 -t 4 \
    -c:v mpeg1video -b:v 800k -c:a mp2 -b:a 128k -ac 2 -f mpeg "$F/prueba.mpg"
fi
if [ -f "$F/prueba.mpg" ]; then
  REPRO_DSP=$T/v.wav "$P" video "$F/prueba.mpg" 10 "$T/v2000.ppm" 2000 > "$T/v.txt" 2>&1
  cu=$(grep -o '[0-9]* cuadros' "$T/v.txt" | grep -o '^[0-9]*'); tv=$(grep -o '[0-9]* tramas dadas' "$T/v.txt" | grep -o '^[0-9]*')
  ffmpeg -hide_banner -loglevel error -y -ss 2 -i "$F/prueba.mpg" -frames:v 1 "$T/ff2000.ppm" 2> /dev/null
  dif=$(python3 -I - "$T/v2000.ppm" "$T/ff2000.ppm" <<'PY' 2>&1
import sys
def lee(r):
    d = open(r, 'rb').read(); c = []; i = 0
    while len(c) < 4:
        while d[i:i+1].isspace(): i += 1
        j = i
        while not d[j:j+1].isspace(): j += 1
        c.append(d[i:j]); i = j
    return int(c[1]), int(c[2]), d[i+1:]
a, b = lee(sys.argv[1]), lee(sys.argv[2])
if a[:2] != b[:2]: print('medidas', a[:2], b[:2]); sys.exit()
print('%.1f' % (sum(abs(x - y) for x, y in zip(a[2], b[2])) / len(a[2])))
PY
)
  if grep -Eq "^vídeo: total (39|40|41)[0-9][0-9] ms" "$T/v.txt" && [ "${cu:-0}" -ge 90 ] && [ "${tv:-0}" -ge 180000 ] && awk "BEGIN { exit !(${dif:-99} < 12) }" 2> /dev/null; then
    ok "el vídeo MPEG-1 con su sonido MP2: $(grep -o 'va por.*' "$T/v.txt"); el cuadro de los 2 s, como el de ffmpeg (diferencia media $dif de 255: la de los cuadros vecinos o el redondeo de YUV)"
  else ko "el vídeo: $(paste -sd '|' "$T/v.txt"); diferencia con ffmpeg: $dif"; fi
else echo "  (sin ffmpeg: no se prueba el vídeo)"; fi
# ---- 8. el contraste ----
if OFI_TEMA=claro "$T/repro" --contraste > "$T/contraste.txt" 2>&1; then ok "el contraste (WCAG) de los $(grep -c 'bien, al menos' "$T/contraste.txt") pares de colores de la ventana, en el claro y el oscuro; el peor: $(grep -o '[0-9]*,[0-9]*:1 (bien' "$T/contraste.txt" | sort -t, -n -k1,1 -k2,2 | head -1 | cut -d' ' -f1)"
else ko "el contraste: $(grep MAL "$T/contraste.txt" | head -3 | paste -sd '|')"; fi
# ---- 9. la ventana ----
CAP=$T/cap; rm -rf "$CAP"; mkdir -p "$CAP"
ventana() {   # GUION SALIDA TEMA args...
  local g=$1 s=$2 tema=$3
  shift 3
  OFI_TEMA=$tema OFI_CARPETA=$T/cfg-ofi OFI_GUION=$g OFI_CAPTURAS=$CAP OFI_VENTANA=1280x800 REPRO_DSP=$T/ven.wav REPRO_MUSICA=$B "$T/repro" "$@" > "$s" 2>&1
}
# primero, sin guion, para saber dónde están las cosas
printf 'captura nada\n' > "$T/g0.txt"
ventana "$T/g0.txt" "$T/v0.txt" claro
SEC=$(grep -o '^reproduc: secciones: .*' "$T/v0.txt" | sed 's/^reproduc: secciones: //')
xy() { echo "$SEC" | tr ';' '\n' | grep "$1=" | sed 's/.*=//; s/,/ /'; }
BOT=$(grep -o '^reproduc: botones: .*' "$T/v0.txt")
toca_xy=$(echo "$BOT" | grep -o 'tocar=[0-9]*,[0-9]*' | cut -d= -f2 | tr , ' ')
cat > "$T/g1.txt" <<EOF
pasa 1
captura repro-sonando
clic $(xy Lista)
captura repro-lista
clic $toca_xy
pasa 2
captura repro-sonando-tocando
clic $toca_xy
clic $(xy Biblioteca)
pasa 1
captura repro-biblioteca
clic $(xy Radio)
captura repro-radio
clic $(xy Podcasts)
captura repro-podcasts
clic $(xy Vídeo)
captura repro-video
EOF
ventana "$T/g1.txt" "$T/v1.txt" claro "$F/escala.mp3" "$F/esc_car.flac" "$F/seno_a.ogg"
cp "$T/v1.txt" "$T/v1-claro.txt"
if grep -q "^reproduc: lista (1280x800)" "$T/v1.txt" && grep -q "^reproduc: tema claro, letra" "$T/v1.txt" && grep -q "^reproduc: suena «Escala de prueba» (MP3)" "$T/v1.txt" \
   && grep -q "^reproduc: suena «Escala de prueba» (MP3) en pausa" "$T/v1.txt" && grep -q "^reproduc: sección Vídeo" "$T/v1.txt" && [ -f "$CAP/repro-video.ppm" ]; then
  ok "la ventana (1280 x 800, el claro): las 6 secciones con el ratón, tocar y pausa con el botón grande, $(ls "$CAP"/repro-*.ppm | wc -l) capturas"
else ko "la ventana: $(grep -E '^reproduc: (lista|tema|suena|sección)|ERROR|runtime error' "$T/v1.txt" | head -8 | paste -sd '|')"; fi
# el oscuro (--oscuro, como «VENTANAS REPRODUC=--oscuro=...»)
mkdir -p "$CAP/oscuro"
sed 's/captura repro-/captura oscuro\/repro-/' "$T/g1.txt" > "$T/g2.txt"
ventana "$T/g2.txt" "$T/v2.txt" oscuro "$F/escala.mp3" "$F/esc_car.flac" "$F/seno_a.ogg"
if grep -q "^reproduc: tema oscuro" "$T/v2.txt" && [ -f "$CAP/oscuro/repro-sonando-tocando.ppm" ]; then
  m1=$(python3 -I "$R/castel/nucleo64/pantallazo.py" oscuros "$CAP/repro-lista.ppm" 0 0 1280 800 60 2> /dev/null)
  m2=$(python3 -I "$R/castel/nucleo64/pantallazo.py" oscuros "$CAP/oscuro/repro-lista.ppm" 0 0 1280 800 60 2> /dev/null)
  if [ "${m2:-0}" -gt $(( ${m1:-0} * 4 )) ] 2> /dev/null; then ok "el oscuro (--oscuro): la ventana oscura ($m2 puntos oscuros frente a $m1 en el claro), las mismas secciones"
  else ko "el oscuro no oscurece: $m1 / $m2"; fi
else ko "el oscuro: $(grep -E '^reproduc: (tema|lista)' "$T/v2.txt" | paste -sd '|')"; fi
if grep -qE "runtime error|AddressSanitizer" "$T"/v1.txt "$T"/v2.txt "$T"/*.txt 2> /dev/null; then ko "ASan o UBSan: $(grep -hE 'runtime error|AddressSanitizer' "$T"/*.txt | head -3 | paste -sd '|')"
else ok "sin quejas de ASan ni de UBSan en nada de lo de arriba"; fi
if [ -n "${CAPTURAS:-}" ] && command -v convert > /dev/null; then
  mkdir -p "$CAPTURAS"
  for c in "$CAP"/repro-*.ppm; do convert "$c" "$CAPTURAS/claro-$(basename "${c%.ppm}" | sed 's/^repro-//').png"; done
  for c in "$CAP"/oscuro/repro-*.ppm; do convert "$c" "$CAPTURAS/oscuro-$(basename "${c%.ppm}" | sed 's/^repro-//').png"; done
  echo "  (las capturas, en $CAPTURAS)"
fi
fin
