#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_camara64.sh [CARPETA] - Hispa-64, la cámara
# (docs/64/HISPA-64.md, sección 75): las pruebas.
#   1. La lógica (uvc.c), en Linux (hazcamara.sh asan, con ASan y UBSan): se
#      compila sin avisos; MCAMARA logica (la cámara de mentira entera),
#      MCAMARA hostil (la cámara que miente: 600.000 entradas estropeadas),
#      vuelca y lista.
#   2. El servicio y la Cámara, en Linux (con ASan y UBSan y el núcleo de
#      mentira, camara_anfitrion.c): CAMARAD con MCAMSRV (las tramas que da
#      son, octeto a octeto, las que mandó la cámara; con tramas malas; a
#      granel; sin permiso; apagada desde fuera; sin comprimir, YUY2), el
#      vídeo .AVI y la foto (por dentro y, si está, con ffprobe y ffmpeg), y
#      la ventana (CAMARA, con su guion: verse, la foto, grabar, apagar); y
#      el espejo: la vista sale volteada (la marca magenta de la izquierda de
#      las tramas, a la derecha: marca.py), E lo quita y lo pone, se acuerda
#      la vez siguiente, y la foto se guarda sin voltear. Camara-4: girar
#      180° (MCAMARA gira: sin descomprimir, iguales a la original dada la
#      vuelta; la vista, la foto y cada imagen del vídeo, octeto a octeto
#      como las de la cámara giradas), la cuadrícula (solo en la pantalla),
#      el temporizador (la cuenta atrás, y Esc la para), la resolución (las
#      tramas del tamaño elegido; mientras se graba no se deja), el brillo y
#      el color (los mandos de la cámara: se ponen, se recuerdan para esa
#      cámara y «Restablecer» los deja de serie) y dos cámaras (cuál).
#   3. En QEMU, la lógica dentro de Hispa-64 (MCAMARA con musl), con 4 y con
#      1 procesador.
#   4. En QEMU, con la cámara USB de mentira (camara_falsa.py por usb-redir:
#      una cámara de clase vídeo entera, con su extremo isócrono): el núcleo
#      (xhci64.cas y usbcam64.cas), CAMARAD y MCAMSRV de verdad. Las tramas
#      llegan iguales que salieron (su CRC-32); con tramas malas y sin
#      interrupciones; a granel; apagarla y volverla a encender; un programa
#      que acaba sin apagarla (la apaga el sistema); sucesos perdidos (el
#      flujo se repone); con poca luz (la cámara da menos imágenes de las
#      que dijo: se le pide más fluida); Camara-4: las tres resoluciones de
#      la cámara de mentira (cada una con su variante), los mandos de la
#      imagen y dos cámaras enchufadas; desenchufarla a media faena y enchufar otra en
#      caliente, y suspender (S3) con la cámara encendida (por el monitor
#      de QEMU); y LA INTIMIDAD: sin el
#      permiso del usuario la cámara no se enciende (lo dice la propia
#      cámara: nadie le ha pedido vídeo ni el trato).
# (Lo del escritorio, la pregunta y el aviso de la barra: capturas_camara64.sh.)
# Lanza QEMU y la cámara con setsid y los para solo por su grupo (kill --
# -PGID). Acaba con «== CÁMARA: N bien, M mal ==». SOLO_LINUX=1: solo lo
# de Linux (1 y 2), sin QEMU. PROGS=CARPETA (los programas de hazlos.sh):
# para la prueba de suspender, que arranca por UEFI con ORDENES y ACPICA.
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:-/tmp/hispa64-camara}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=${BIEN:-0}; MAL=${MAL:-0}
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
P=$AQUI/programas/camara
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
B1="^MCAMARA logica: todo bien"
B2="^MCAMARA hostil: todo bien"

echo "== Hispa-64: la cámara =="
# ---- 1. en Linux ----
A=$T/anf
rm -rf "$A"; mkdir -p "$A"
if nice "$P/hazcamara.sh" "$A/bin" asan > "$A/haz.txt" 2>&1; then
  if grep -q "warning" "$A/haz.txt"; then ko "avisos al compilar: $(grep -m3 warning "$A/haz.txt" | paste -sd '|')"
  else ok "uvc.c y MCAMARA se compilan en Linux sin avisos (-Wall -Wextra -Wconversion, ASan y UBSan)"; fi
else ko "no se compilan en Linux: $(grep -m3 error "$A/haz.txt" | paste -sd '|')"; fi
export ASAN_OPTIONS=detect_leaks=1
asan() { grep -m1 "Sanitizer\|runtime error" "$1"; }
una() {   # NOMBRE PATRÓN ORDEN...
  local n=$1 pat=$2; shift 2
  timeout 300 "$@" > "$A/$n.txt" 2>&1; local c=$?
  if [ $c = 0 ] && grep -q "$pat" "$A/$n.txt" && [ -z "$(asan "$A/$n.txt")" ]; then ok "(Linux) $(grep -m1 "$pat" "$A/$n.txt" | cut -c1-300)"
  else ko "(Linux) $n (código $c): $(grep -E 'MAL|Sanitizer|runtime' "$A/$n.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
}
una logica "$B1" "$A/bin/MCAMARA" logica
una vuelca "^MCAMARA vuelca: todo bien (503 octetos)$" "$A/bin/MCAMARA" vuelca "$A/camara.bin"
una lista "^  Hispa-64 elegiría: MJPEG a 640 x 480, 30 por segundo$" "$A/bin/MCAMARA" lista "$A/camara.bin"
una hostil "$B2" "$A/bin/MCAMARA" hostil
una gira "^MCAMARA gira: todo bien" "$A/bin/MCAMARA" gira
# un archivo que no es de una cámara: lo dice y no se cae
head -c 300 /dev/urandom > "$A/ruido.bin"
timeout 60 "$A/bin/MCAMARA" lista "$A/ruido.bin" > "$A/ruido.txt" 2>&1; c=$?
if [ $c = 1 ] && grep -q "no es una cámara" "$A/ruido.txt" && [ -z "$(asan "$A/ruido.txt")" ]; then ok "(Linux) MCAMARA lista con un archivo cualquiera: «no es una cámara», sin caerse"
else ko "(Linux) MCAMARA lista con ruido (código $c): $(head -2 "$A/ruido.txt" | cut -c1-200 | paste -sd '|')"; fi

# ---- 2. el servicio y la Cámara, en Linux ----
sumas_de() { python3 -I -c '
import glob, sys, zlib
print(" ".join("%08X" % zlib.crc32(open(f, "rb").read()) for f in sorted(glob.glob(sys.argv[1] + "/" + (sys.argv[2] if len(sys.argv) > 2 else "t") + "[0-9]*.jpg"))))' "$@"; }
# ¿son todas las tramas de $1 (lo que dice MCAMSRV) de las de la cámara, y cuántas hay?
tramas_bien() {   # ARCHIVO -> «N» si todas son de las buenas; «MAL ...» si alguna no
  local n=0 s
  while read -r s; do
    case " $SUMAS " in *" $s "*) n=$((n + 1)) ;; *) echo "MAL: una trama con la suma $s, que no es de las de la cámara"; return ;; esac
  # (sin «^»: en la consola de Hispa-64 la línea puede salir detrás de un mensaje del núcleo)
  done < <(sed -n 's/^.*trama [0-9]*: [0-9]* octetos, suma \([0-9A-F]*\)$/\1/p' "$1")
  echo "$n"
}
# el .AVI por dentro: RIFF/AVI, MJPG, tantas casillas (cada una, un JPEG entero o, vacía, «sigue la de antes»: las
# que deja la Cámara cuando la cámara da menos imágenes de las que dijo) y el índice que las señala. Dice las que
# llevan imagen, el ancho y el alto
mira_avi() { python3 -I -c '
import struct, sys
d = open(sys.argv[1], "rb").read()
assert d[:4] == b"RIFF" and d[8:12] == b"AVI " and struct.unpack_from("<I", d, 4)[0] == len(d) - 8, "la cabecera RIFF"
assert d[112:116] == b"MJPG" and d[188:192] == b"MJPG", "MJPG"
n = struct.unpack_from("<I", d, 48)[0]
movi = d.index(b"movi", 200)
o, k, llenas = movi + 4, 0, 0
while d[o:o + 4] == b"00dc":
    l = struct.unpack_from("<I", d, o + 4)[0]
    assert l == 0 or (d[o + 8:o + 10] == b"\xff\xd8" and d[o + 8 + l - 2:o + 8 + l] == b"\xff\xd9"), "una imagen que no es un JPEG entero"
    assert l or k, "la primera casilla, vacía"
    o += 8 + l + (l & 1); k += 1; llenas += l != 0
assert d[o:o + 4] == b"idx1" and struct.unpack_from("<I", d, o + 4)[0] == 16 * n, "el índice"
for i in range(n):
    donde, largo = struct.unpack_from("<II", d, o + 8 + 16 * i + 8)
    assert d[movi + donde:movi + donde + 4] == b"00dc" and struct.unpack_from("<I", d, movi + donde + 4)[0] == largo, "el índice no señala la imagen"
assert k == n and o + 8 + 16 * n == len(d), "las cuentas"
print(llenas, struct.unpack_from("<I", d, 64)[0], struct.unpack_from("<I", d, 68)[0])' "$1" 2>&1; }
# (una carpeta nueva en cada pasada: nada de antes)
E2=$(mktemp -d "$T/servicio.XXXXXX")
mkdir -p "$E2/tramas"
"$A/bin/MCAMARA" tramas "$E2/tramas" > "$E2/tramas.txt" 2>&1
SUMAS=$(sumas_de "$E2/tramas")
if [ "$(wc -w <<< "$SUMAS")" = 24 ]; then ok "(Linux) las 24 tramas del vídeo de la prueba (sin tablas, como las manda una cámara, y con ellas)"; else ko "(Linux) MCAMARA tramas no deja las 24 tramas"; fi
SERV=""
servicio() {   # NOMBRE VARIABLES...   (arranca CAMARAD con el núcleo de mentira; su enchufe, en CAM_ENCHUFE_PRUEBA)
  local n=$1; shift
  export CAM_ENCHUFE_PRUEBA="hispa-camara-prueba-$$-$n"
  env CAM_DESC="$A/camara.bin" CAM_TRAMAS="$E2/tramas" "$@" setsid timeout 300 "$A/bin/CAMARAD" --serie > "$E2/$n.servicio.txt" 2>&1 &
  SERV=$!; GRUPOS="$GRUPOS $SERV"
  sleep 0.3
}
fin_servicio() {   # NOMBRE
  [ "$SERV" -gt 1 ] 2> /dev/null && kill -TERM -- -"$SERV" 2> /dev/null
  wait "$SERV" 2> /dev/null
  if [ -n "$(asan "$E2/$1.servicio.txt")" ]; then ko "(Linux) CAMARAD ($1): $(asan "$E2/$1.servicio.txt" | cut -c1-200)"; fi
}
# a) de punta a punta: 30 tramas iguales que las de la cámara, la foto y el vídeo
servicio normal
mkdir -p "$E2/sale"
timeout 120 "$A/bin/MCAMSRV" ver 30 "$E2/sale" > "$E2/normal.txt" 2>&1; c=$?
fin_servicio normal
n=$(tramas_bien "$E2/normal.txt")
if [ $c = 0 ] && [ "$n" = 30 ] && grep -q "^MCAMSRV ver: todo bien (30 tramas, 0 rotas" "$E2/normal.txt" && [ -z "$(asan "$E2/normal.txt")" ]; then
  ok "(Linux) CAMARAD y MCAMSRV: se enciende (con el trato), 30 tramas iguales, octeto a octeto, que las de la cámara con sus tablas puestas; mientras, otro programa no puede usarla; se apaga"
else ko "(Linux) CAMARAD y MCAMSRV (código $c, $n): $(grep -E 'MAL|Sanitizer|runtime' "$E2/normal.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
v=$(mira_avi "$E2/sale/VIDEO.AVI")
if [ "$v" = "30 640 480" ]; then ok "(Linux) VIDEO.AVI por dentro: RIFF «AVI », MJPG, 30 imágenes de 640 x 480, cada una un JPEG entero, y el índice las señala"
else ko "(Linux) VIDEO.AVI por dentro: $(tail -1 <<< "$v" | cut -c1-200)"; fi
s1=$(python3 -I -c 'import sys, zlib; print("%08X" % zlib.crc32(open(sys.argv[1], "rb").read()))' "$E2/sale/FOTO.JPG" 2> /dev/null)
case " $SUMAS " in *" $s1 "*) ok "(Linux) FOTO.JPG es, octeto a octeto, una imagen de la cámara" ;; *) ko "(Linux) FOTO.JPG no es una imagen de la cámara ($s1)" ;; esac
if command -v ffprobe > /dev/null && command -v ffmpeg > /dev/null; then
  f=$(ffprobe -v error -show_entries stream=codec_name,width,height,nb_frames -of csv=p=0 "$E2/sale/VIDEO.AVI" 2>&1 | head -1)
  if [ "$f" = "mjpeg,640,480,30" ] && ffmpeg -v error -i "$E2/sale/VIDEO.AVI" -f null - > "$E2/ffmpeg.txt" 2>&1 && [ ! -s "$E2/ffmpeg.txt" ] \
     && ffmpeg -v error -i "$E2/sale/FOTO.JPG" -f null - > "$E2/ffmpeg2.txt" 2>&1 && [ ! -s "$E2/ffmpeg2.txt" ]; then
    ok "(Linux) otro programa (ffprobe y ffmpeg) abre el vídeo (mjpeg, 640 x 480, 30 imágenes) y la foto, y los descomprime sin una queja"
  else ko "(Linux) ffprobe o ffmpeg con el vídeo o la foto: $f $(head -2 "$E2/ffmpeg.txt" "$E2/ffmpeg2.txt" 2> /dev/null | cut -c1-200 | paste -sd '|')"; fi
else echo "  (sin ffprobe ni ffmpeg: el vídeo solo se mira por dentro)"; fi
# b) una cámara que va mal: tramas con el bit de error, con un paquete perdido, con cabeceras que mienten
servicio fallos CAM_FALLOS=1
timeout 120 "$A/bin/MCAMSRV" ver 60 > "$E2/fallos.txt" 2>&1; c=$?
fin_servicio fallos
n=$(tramas_bien "$E2/fallos.txt")
if [ $c = 0 ] && [ "$n" = 60 ] && grep -q "^MCAMSRV ver: todo bien (60 tramas, [1-9][0-9]* rotas" "$E2/fallos.txt" && [ -z "$(asan "$E2/fallos.txt")" ]; then
  ok "(Linux) con tramas malas (el bit de error, un paquete perdido, cabeceras que mienten): las malas se tiran ($(sed -n 's/.*tramas, \([0-9]*\) rotas.*/\1/p' "$E2/fallos.txt")) y las 60 que se dan son buenas"
else ko "(Linux) con tramas malas (código $c, $n): $(grep -E 'MAL|Sanitizer|runtime' "$E2/fallos.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
# c) a granel
servicio granel CAM_GRANEL=1 CAM_CARGA=16384
timeout 120 "$A/bin/MCAMSRV" ver 30 > "$E2/granel.txt" 2>&1; c=$?
fin_servicio granel
n=$(tramas_bien "$E2/granel.txt")
if [ $c = 0 ] && [ "$n" = 30 ] && grep -q "a granel" "$E2/granel.servicio.txt" && [ -z "$(asan "$E2/granel.txt")" ]; then ok "(Linux) una cámara que manda el vídeo a granel: 30 tramas iguales que las suyas"
else ko "(Linux) a granel (código $c, $n): $(grep -E 'MAL|Sanitizer|runtime' "$E2/granel.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
# d) sin permiso: no, y nadie contesta: tampoco
for per in no tarde; do
  servicio "permiso-$per" CAM_PERMISO=$per
  timeout 120 "$A/bin/MCAMSRV" negado > "$E2/permiso-$per.txt" 2>&1; c=$?
  fin_servicio "permiso-$per"
  if [ $c = 0 ] && grep -q "^MCAMSRV negado: todo bien" "$E2/permiso-$per.txt" && ! grep -q "encendida para" "$E2/permiso-$per.servicio.txt"; then
    ok "(Linux) sin el permiso del usuario ($([ $per = no ] && echo "dice que no" || echo "nadie contesta")) el servicio no la enciende: «$(sed -n 's/^MCAMSRV negado: todo bien (\(.*\))$/\1/p' "$E2/permiso-$per.txt")»"
  else ko "(Linux) sin permiso ($per, código $c): $(head -3 "$E2/permiso-$per.txt" | cut -c1-200 | paste -sd '|')"; fi
done
# e) la apagan desde fuera (el núcleo: se quita el permiso, se desenchufa): el programa se entera
servicio fuera CAM_APAGA_EN=40
timeout 120 "$A/bin/MCAMSRV" ver 1000 > "$E2/fuera.txt" 2>&1; c=$?
fin_servicio fuera
if [ $c = 1 ] && grep -q "^MAL: la cámara deja de dar imágenes: La cámara se ha apagado" "$E2/fuera.txt" && [ -z "$(asan "$E2/fuera.txt")" ]; then
  ok "(Linux) si la apagan desde fuera a media faena, el programa se entera («La cámara se ha apagado.») y nada se cuelga"
else ko "(Linux) apagada desde fuera (código $c): $(tail -3 "$E2/fuera.txt" | cut -c1-200 | paste -sd '|')"; fi
# f) la ventana: verse, la foto, grabar, parar, apagar
servicio ventana
mkdir -p "$E2/casa" "$E2/capturas"
cat > "$E2/guion.txt" <<'GUION'
captura 1-encendida
tecla ret
captura 2-foto
escribe g
pasa 7
captura 3-grabando
escribe g
captura 4-video
escribe a
pasa 1
captura 5-apagada
cerrar
GUION
HOME="$E2/casa" OFI_GUION="$E2/guion.txt" OFI_CAPTURAS="$E2/capturas" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/ventana.txt" 2>&1; c=$?
fin_servicio ventana
if [ $c = 0 ] && grep -q "^camara: pinta: ENCENDIDA; con imagen; sin avisos$" "$E2/ventana.txt" && grep -q "^camara: pinta: ENCENDIDA; con imagen; Foto guardada en Imágenes: «Foto .*\.jpg»$" "$E2/ventana.txt" \
   && grep -q "^camara: pinta: ENCENDIDA; con imagen; grabando$" "$E2/ventana.txt" && grep -q "^camara: pinta: ENCENDIDA; con imagen; Vídeo guardado en Vídeos: «Vídeo .*\.avi»$" "$E2/ventana.txt" \
   && grep -q "^camara: pinta: apagada; " "$E2/ventana.txt" && grep -q "^camara: cerrada (1 fotos, 1 vídeos)$" "$E2/ventana.txt" && [ -z "$(asan "$E2/ventana.txt")" ] && [ -s "$E2/capturas/3-grabando.ppm" ]; then
  ok "(Linux) la Cámara (la ventana, con su guion): se enciende y se ve; Intro, la foto; G, graba («Grabando»); G, lo guarda; A, la apaga; al cerrar, 1 foto y 1 vídeo"
else ko "(Linux) la Cámara (código $c): $(grep -E '^camara:|Sanitizer|runtime' "$E2/ventana.txt" | tail -4 | cut -c1-160 | paste -sd '|')"; fi
fj=$(ls "$E2"/casa/Imágenes/Foto*.jpg 2> /dev/null | head -1); fv=$(ls "$E2"/casa/Vídeos/Vídeo*.avi 2> /dev/null | head -1)
s1=$([ -n "$fj" ] && python3 -I -c 'import sys, zlib; print("%08X" % zlib.crc32(open(sys.argv[1], "rb").read()))' "$fj" 2> /dev/null)
v=$([ -n "$fv" ] && mira_avi "$fv")
case " $SUMAS " in *" $s1 "*) x=1 ;; *) x=0 ;; esac
if [ $x = 1 ] && grep -q "^[1-9][0-9]* 640 480$" <<< "$v"; then ok "(Linux) lo que deja la Cámara: en Imágenes, una foto que es una imagen de la cámara; en Vídeos, un .AVI bien hecho de $(cut -d' ' -f1 <<< "$v") imágenes"
else ko "(Linux) lo que deja la Cámara: la foto «$fj» ($s1), el vídeo «$fv» ($(tail -1 <<< "$v" | cut -c1-120))"; fi
# (el vídeo de la Cámara va a 30 casillas por segundo, cada imagen en la de su momento y las de en medio vacías:
# que otro programa lo entienda igual)
if command -v ffprobe > /dev/null && command -v ffmpeg > /dev/null && [ -n "$fv" ]; then
  f=$(ffprobe -v error -show_entries stream=codec_name,width,height,avg_frame_rate -of csv=p=0 "$fv" 2>&1 | head -1)
  if [ "$f" = "mjpeg,640,480,30/1" ] && ffmpeg -v error -i "$fv" -f null - > "$E2/ffmpeg3.txt" 2>&1 && [ ! -s "$E2/ffmpeg3.txt" ]; then
    ok "(Linux) el vídeo de la Cámara, con ffprobe y ffmpeg: mjpeg, 640 x 480, a 30 por segundo, y se descomprime sin una queja (con sus casillas vacías)"
  else ko "(Linux) ffprobe o ffmpeg con el vídeo de la Cámara: $f $(head -2 "$E2/ffmpeg3.txt" 2> /dev/null | cut -c1-200 | paste -sd '|')"; fi
fi
# h) el espejo: la imagen de la ventana se ve volteada (lo de serie), la foto se guarda sin voltear, E lo quita y lo
# pone, y se acuerda la vez siguiente. Las tramas llevan arriba a la izquierda la marca magenta (marca.py)
servicio espejo
mkdir -p "$E2/casa3" "$E2/capturas3"
printf 'captura e1-espejo\ntecla ret\nescribe e\ncaptura e2-sin-espejo\ncerrar\n' > "$E2/guion-espejo.txt"
HOME="$E2/casa3" OFI_GUION="$E2/guion-espejo.txt" OFI_CAPTURAS="$E2/capturas3" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/espejo1.txt" 2>&1; c1=$?
fin_servicio espejo
servicio espejo2
printf 'captura e3-recordado\nescribe e\ncaptura e4-espejo-otra-vez\ncerrar\n' > "$E2/guion-espejo2.txt"
HOME="$E2/casa3" OFI_GUION="$E2/guion-espejo2.txt" OFI_CAPTURAS="$E2/capturas3" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/espejo2.txt" 2>&1; c2=$?
fin_servicio espejo2
marca() {   # SALIDA_DE_CAMARA CAPTURA -> «derecha N X Y», «izquierda ...» o «nada»
  local r
  r=$(sed -n 's/^camara: la imagen, en \([0-9]* [0-9]* [0-9]* [0-9]*\)$/\1/p' "$1" | tail -1)
  [ -n "$r" ] && [ -s "$2" ] && python3 -I "$P/marca.py" "$2" $r 2>&1 | head -1
}
m1=$(marca "$E2/espejo1.txt" "$E2/capturas3/e1-espejo.ppm"); m2=$(marca "$E2/espejo1.txt" "$E2/capturas3/e2-sin-espejo.ppm")
m3=$(marca "$E2/espejo2.txt" "$E2/capturas3/e3-recordado.ppm"); m4=$(marca "$E2/espejo2.txt" "$E2/capturas3/e4-espejo-otra-vez.ppm")
e1=$(grep "^camara: espejo: " "$E2/espejo1.txt" | cut -d' ' -f3 | paste -sd ' '); e2=$(grep "^camara: espejo: " "$E2/espejo2.txt" | cut -d' ' -f3 | paste -sd ' ')
if [ $c1 = 0 ] && [ $c2 = 0 ] && [ "$e1" = "sí no" ] && [ "$e2" = "no sí" ] && [ "${m1%% *}" = derecha ] && [ "${m2%% *}" = izquierda ] && [ "${m3%% *}" = izquierda ] \
   && [ "${m4%% *}" = derecha ] && [ "$(cut -d' ' -f4 <<< "$m1")" -lt 30 ] && grep -qx "espejo=si" "$E2/casa3/.config/camara.txt" \
   && [ -z "$(asan "$E2/espejo1.txt")$(asan "$E2/espejo2.txt")" ]; then
  ok "(Linux) el espejo: la vista sale volteada (la marca de la izquierda de la cámara, a la derecha: $m1); con E, sin voltear ($m2); la vez siguiente se acuerda (sin espejo: $m3) y E lo pone otra vez ($m4; en .config/camara.txt, «espejo=si»)"
else ko "(Linux) el espejo (códigos $c1 $c2): espejo «$e1» y «$e2»; la marca: «$m1», «$m2», «$m3», «$m4»; $(cat "$E2/casa3/.config/camara.txt" 2> /dev/null | paste -sd ' '); $(asan "$E2/espejo1.txt" | cut -c1-120)"; fi
fj=$(ls "$E2"/casa3/Imágenes/Foto*.jpg 2> /dev/null | head -1)
s1=$([ -n "$fj" ] && python3 -I -c 'import sys, zlib; print("%08X" % zlib.crc32(open(sys.argv[1], "rb").read()))' "$fj" 2> /dev/null)
case " $SUMAS " in *" $s1 "*) x=1 ;; *) x=0 ;; esac
mf=""
if command -v ffmpeg > /dev/null && [ -n "$fj" ]; then
  ffmpeg -v error -y -i "$fj" -f image2 -c:v ppm "$E2/foto-espejo.ppm" > /dev/null 2>&1 && mf=$(python3 -I "$P/marca.py" "$E2/foto-espejo.ppm" 2>&1 | head -1)
else mf="izquierda (sin ffmpeg: solo la suma)"; fi
if [ $x = 1 ] && [ "${mf%% *}" = izquierda ]; then
  ok "(Linux) la foto hecha con la vista en espejo se guarda sin voltear, como le ven a uno los demás: es, octeto a octeto, la imagen de la cámara (la marca, a la izquierda: $mf)"
else ko "(Linux) la foto con el espejo puesto: «$fj» ($s1, $([ $x = 1 ] && echo "es de la cámara" || echo "no es de la cámara")); la marca: «$mf»"; fi
# g) una cámara sin MJPEG (o si se le pide): el vídeo sin comprimir (YUY2), por el servicio y por la ventana
servicio crudo
timeout 120 "$A/bin/MCAMSRV" ver 5 crudo > "$E2/crudo.txt" 2>&1; c=$?
fin_servicio crudo
sc=$(python3 -I -c 'import zlib; print("%08X" % zlib.crc32(bytes(i % 251 for i in range(614400))))')
if [ $c = 0 ] && grep -q "^encendida: YUY2 a 640 x 480, 30 por segundo$" "$E2/crudo.txt" && [ "$(grep -c "^trama [0-9]*: 614400 octetos, suma $sc$" "$E2/crudo.txt")" = 5 ] && [ -z "$(asan "$E2/crudo.txt")" ]; then
  ok "(Linux) el vídeo sin comprimir (YUY2 a 640 x 480): 5 tramas de 614.400 octetos, iguales que las de la cámara"
else ko "(Linux) el vídeo sin comprimir (código $c): $(grep -E 'MAL|Sanitizer|runtime|^encendida' "$E2/crudo.txt" | head -3 | cut -c1-200 | paste -sd '|')"; fi
servicio ventana-cruda
mkdir -p "$E2/casa2" "$E2/capturas2"
HOME="$E2/casa2" OFI_GUION="$E2/guion.txt" OFI_CAPTURAS="$E2/capturas2" timeout 180 "$A/bin/CAMARA" --dice --espera=3 --crudo > "$E2/ventana-cruda.txt" 2>&1; c=$?
fin_servicio ventana-cruda
fj=$(ls "$E2"/casa2/Imágenes/Foto*.jpg 2> /dev/null | head -1); fv=$(ls "$E2"/casa2/Vídeos/Vídeo*.avi 2> /dev/null | head -1)
v=$([ -n "$fv" ] && mira_avi "$fv")
if [ $c = 0 ] && grep -q "^camara: cerrada (1 fotos, 1 vídeos)$" "$E2/ventana-cruda.txt" && [ -z "$(asan "$E2/ventana-cruda.txt")" ] && grep -q "^[1-9][0-9]* 640 480$" <<< "$v" \
   && [ "$(head -c 2 "$fj" 2> /dev/null | od -An -tx1 | tr -d ' ')" = ffd8 ] && grep -q "YUY2 a 640 x 480" "$E2/ventana-cruda.servicio.txt"; then
  ok "(Linux) la Cámara con el vídeo sin comprimir («--crudo»): se ve, y la foto y el vídeo los hace ella en JPEG (un .AVI de $(cut -d' ' -f1 <<< "$v") imágenes)"
else ko "(Linux) la Cámara con el vídeo sin comprimir (código $c): $(grep -E '^camara:|Sanitizer|runtime' "$E2/ventana-cruda.txt" | tail -3 | cut -c1-160 | paste -sd '|'); el vídeo: $(tail -1 <<< "$v" | cut -c1-100)"; fi

# ---- Camara-4 ----
crc() { python3 -I -c 'import sys, zlib; print("%08X" % zlib.crc32(open(sys.argv[1], "rb").read()))' "$1" 2> /dev/null; }
# las tramas de la cámara, giradas 180° (MCAMARA girala): cómo tienen que salir la foto y el vídeo con «Girar 180°»
mkdir -p "$E2/giradas"
for f in "$E2"/tramas/t[0-9]*.jpg; do "$A/bin/MCAMARA" girala "$f" "$E2/giradas/$(basename "$f")" > /dev/null 2>&1; done
SUMAS_G=$(sumas_de "$E2/giradas")
SUMAS_Q=$(sumas_de "$E2/tramas" q); SUMAS_GR=$(sumas_de "$E2/tramas" g)
# ¿son todas las imágenes del .AVI de las de esa lista (de sumas)? -> «N» (las que llevan imagen), o lo que falla
avi_de() { python3 -I -c '
import struct, sys, zlib
d = open(sys.argv[1], "rb").read(); bien = set(sys.argv[2].split()); o = d.index(b"movi", 200) + 4; n = 0
while d[o:o + 4] == b"00dc":
    l = struct.unpack_from("<I", d, o + 4)[0]
    if l:
        s = "%08X" % zlib.crc32(d[o + 8:o + 8 + l])
        if s not in bien: print("MAL: una imagen del vídeo (%s) no es de las de la cámara giradas" % s); sys.exit()
        n += 1
    o += 8 + l + (l & 1)
print(n)' "$1" "$2" 2>&1; }
# la marca, en una foto (ffmpeg): «izquierda N X Y»
marca_foto() { [ -n "$1" ] && ffmpeg -v error -y -i "$1" -f image2 -c:v ppm "$1.ppm" > /dev/null 2>&1 && python3 -I "$P/marca.py" "$1.ppm" 2>&1 | head -1; }
# i) girar 180°, la cuadrícula y el temporizador
servicio girar
mkdir -p "$E2/casa4" "$E2/capturas4"
cat > "$E2/guion-girar.txt" <<'GUION'
escribe c
escribe v
captura g1-girada-espejo
escribe e
captura g2-girada
escribe t
escribe  
tecla esc
captura g3-cancelada
escribe  
captura g4-cuenta
pasa 1
captura g5-foto
escribe g
pasa 2
escribe g
pasa 1
escribe v
captura g6-sin-girar
cerrar
GUION
HOME="$E2/casa4" OFI_GUION="$E2/guion-girar.txt" OFI_CAPTURAS="$E2/capturas4" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/girar.txt" 2>&1; c=$?
fin_servicio girar
m1=$(marca "$E2/girar.txt" "$E2/capturas4/g1-girada-espejo.ppm"); m2=$(marca "$E2/girar.txt" "$E2/capturas4/g2-girada.ppm"); m6=$(marca "$E2/girar.txt" "$E2/capturas4/g6-sin-girar.ppm")
if [ $c = 0 ] && [ "${m1%% *}" = izquierda ] && [ "$(cut -d' ' -f4 <<< "$m1")" -gt 70 ] && [ "${m2%% *}" = derecha ] && [ "$(cut -d' ' -f4 <<< "$m2")" -gt 70 ] \
   && [ "${m6%% *}" = izquierda ] && [ "$(cut -d' ' -f4 <<< "$m6")" -lt 30 ] && grep -q "^camara: girar: sí$" "$E2/girar.txt" && [ -z "$(asan "$E2/girar.txt")" ]; then
  ok "(Linux) girar 180° (V): la vista, girada (la marca de arriba a la izquierda, abajo: con el espejo, a la izquierda, $m1; sin él, a la derecha, $m2); sin girar otra vez, arriba ($m6)"
else ko "(Linux) girar 180° (código $c): la marca «$m1», «$m2», «$m6»; $(grep -E 'Sanitizer|runtime' "$E2/girar.txt" | head -2 | cut -c1-120)"; fi
# la cuadrícula se ve en la pantalla: rayas blancas de arriba abajo a un tercio y a dos tercios de la imagen
cuad=$(r=$(sed -n 's/^camara: la imagen, en \([0-9]* [0-9]* [0-9]* [0-9]*\)$/\1/p' "$E2/girar.txt" | tail -1); python3 -I -c '
import sys
d = open(sys.argv[1], "rb").read(); c = d.split(b"\n", 3); an, al = map(int, c[1].split()); px = c[3]
x, y, w, h = map(int, sys.argv[2:6]); n = 0
for k in (1, 2):
    cx = x + w * k // 3
    n += all(px[3 * (yy * an + cx):3 * (yy * an + cx) + 3] == b"\xff\xff\xff" for yy in range(y + 2, y + h - 2, 7))
print(n)' "$E2/capturas4/g2-girada.ppm" $r 2>&1)
if [ "$cuad" = 2 ] && grep -q "^camara: cuadrícula: sí$" "$E2/girar.txt"; then ok "(Linux) la cuadrícula (C): en la pantalla, las rayas de los tercios"
else ko "(Linux) la cuadrícula: «$cuad»"; fi
fj=$(ls "$E2"/casa4/Imágenes/Foto*.jpg 2> /dev/null | head -1); nf=$(ls "$E2"/casa4/Imágenes/Foto*.jpg 2> /dev/null | wc -l)
s1=$([ -n "$fj" ] && crc "$fj"); mf=$(marca_foto "$fj")
case " $SUMAS_G " in *" $s1 "*) x=1 ;; *) x=0 ;; esac
if [ "$nf" = 1 ] && [ $x = 1 ] && [ "${mf%% *}" = derecha ] && [ "$(cut -d' ' -f4 <<< "$mf")" -gt 70 ] && grep -q "^camara: foto cancelada$" "$E2/girar.txt" \
   && grep -q "^camara: cuenta atrás: [12]$" "$E2/girar.txt" && grep -q "^camara: temporizador: 3 s$" "$E2/girar.txt"; then
  ok "(Linux) el temporizador (T, 3 s): la cuenta atrás; Esc la para (sin foto); la otra, la foto girada: octeto a octeto la de la cámara girada sin descomprimir (la marca abajo a la derecha: $mf), y sin la cuadrícula"
else ko "(Linux) el temporizador y la foto girada: $nf fotos, «$fj» ($s1, $([ $x = 1 ] && echo "girada bien" || echo "no es una de la cámara girada")), la marca «$mf»; $(grep -E '^camara: (foto|cuenta|temporizador)' "$E2/girar.txt" | paste -sd '|' | cut -c1-200)"; fi
fv=$(ls "$E2"/casa4/Vídeos/Vídeo*.avi 2> /dev/null | head -1)
v=$([ -n "$fv" ] && avi_de "$fv" "$SUMAS_G")
if grep -q "^[1-9][0-9]*$" <<< "$v" && grep -q "^girar=no$" "$E2/casa4/.config/camara.txt" && grep -q "^cuadricula=si$" "$E2/casa4/.config/camara.txt" && grep -q "^temporizador=3$" "$E2/casa4/.config/camara.txt"; then
  ok "(Linux) el vídeo con «Girar 180°»: sus $v imágenes, todas, octeto a octeto las de la cámara giradas; y se recuerda (.config/camara.txt: $(grep -E '^(girar|cuadricula|temporizador)=' "$E2/casa4/.config/camara.txt" | paste -sd ' '))"
else ko "(Linux) el vídeo girado: «$fv» → $v; $(cat "$E2/casa4/.config/camara.txt" 2> /dev/null | paste -sd ' ')"; fi
# j) la resolución: 320 x 240, 1280 x 720 (la foto, de las suyas), y mientras se graba no se deja; la próxima vez, la misma
servicio resolucion
mkdir -p "$E2/casa5" "$E2/capturas5"
cat > "$E2/guion-res.txt" <<'GUION'
escribe r
captura r1-lista
tecla abajo
tecla ret
captura r2-320
escribe r
tecla arriba
tecla arriba
tecla ret
escribe  
captura r3-1280
escribe g
escribe r
captura r4-grabando
escribe g
cerrar
GUION
HOME="$E2/casa5" OFI_GUION="$E2/guion-res.txt" OFI_CAPTURAS="$E2/capturas5" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/res1.txt" 2>&1; c1=$?
fin_servicio resolucion
servicio resolucion2
printf 'captura r5-recordada\ncerrar\n' > "$E2/guion-res2.txt"
HOME="$E2/casa5" OFI_GUION="$E2/guion-res2.txt" OFI_CAPTURAS="$E2/capturas5" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/res2.txt" 2>&1; c2=$?
fin_servicio resolucion2
e1=$(grep "^camara: encendida: " "$E2/res1.txt" | cut -d' ' -f3,4 | paste -sd ' '); e2=$(grep "^camara: encendida: " "$E2/res2.txt" | cut -d' ' -f3,4 | paste -sd ' ')
fj=$(ls "$E2"/casa5/Imágenes/Foto*.jpg 2> /dev/null | head -1); s1=$([ -n "$fj" ] && crc "$fj")
case " $SUMAS_GR " in *" $s1 "*) x=1 ;; *) x=0 ;; esac
if [ $c1 = 0 ] && [ $c2 = 0 ] && [ "$e1" = "MJPEG 640x480, MJPEG 320x240, MJPEG 1280x720," ] && [ "$e2" = "MJPEG 1280x720," ] && [ $x = 1 ] \
   && grep -q "^camara: no se deja: Mientras se graba no se puede cambiar la resolución" "$E2/res1.txt" && ! grep -q "^camara: lista: resolución" <<< "$(sed -n '/^camara: pinta: ENCENDIDA; con imagen; grabando$/,$p' "$E2/res1.txt")" \
   && grep -q "encendida para el proceso [0-9]*: MJPEG a 320 x 240" "$E2/resolucion.servicio.txt" && grep -q "encendida para el proceso [0-9]*: MJPEG a 1280 x 720" "$E2/resolucion.servicio.txt" \
   && grep -qx "resolucion=1280x720" "$E2/casa5/.config/camara.txt" && [ -z "$(asan "$E2/res1.txt")$(asan "$E2/res2.txt")" ]; then
  ok "(Linux) la resolución (R, la lista): 640 x 480, luego 320 x 240 y 1280 x 720 (el servicio, apagada y encendida con lo nuevo); la foto a 1280 x 720 es una de las de la cámara de ese tamaño; mientras se graba no se deja y lo dice; la próxima vez, la misma ($e2)"
else ko "(Linux) la resolución (códigos $c1 $c2): «$e1» y «$e2»; la foto $s1 ($x); $(grep -E '^camara: no se deja|Sanitizer|runtime' "$E2/res1.txt" | head -2 | cut -c1-160 | paste -sd '|')"; fi
# k) el brillo y el color: a la cámara, se recuerdan para ella, se ponen solos la vez siguiente, y «Restablecer»
servicio mandos
mkdir -p "$E2/casa6" "$E2/capturas6"
printf 'escribe i\ntecla der\ntecla der\ntecla abajo\ntecla izq\ncaptura k1-brillo\ntecla esc\ncerrar\n' > "$E2/guion-k1.txt"
HOME="$E2/casa6" OFI_GUION="$E2/guion-k1.txt" OFI_CAPTURAS="$E2/capturas6" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/k1.txt" 2>&1; c1=$?
fin_servicio mandos
cp "$E2/casa6/.config/camara.txt" "$E2/k1.ajustes.txt" 2> /dev/null
servicio mandos2
printf 'escribe i\nescribe r\ncaptura k2-restablecido\ntecla esc\ncerrar\n' > "$E2/guion-k2.txt"
HOME="$E2/casa6" OFI_GUION="$E2/guion-k2.txt" OFI_CAPTURAS="$E2/capturas6" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/k2.txt" 2>&1; c2=$?
fin_servicio mandos2
if [ $c1 = 0 ] && [ $c2 = 0 ] && grep -q "MANDO brillo 12$" "$E2/mandos.servicio.txt" && grep -q "MANDO contraste 28$" "$E2/mandos.servicio.txt" \
   && grep -qx "mando=13D3:5654 brillo 12" "$E2/k1.ajustes.txt" && grep -qx "mando=13D3:5654 contraste 28" "$E2/k1.ajustes.txt" \
   && [ "$(grep -c "MANDO" "$E2/mandos2.servicio.txt")" -ge 4 ] && grep -q "MANDO brillo 12$" "$E2/mandos2.servicio.txt" && grep -q "MANDO brillo 0$" "$E2/mandos2.servicio.txt" \
   && grep -q "MANDO contraste 32$" "$E2/mandos2.servicio.txt" && ! grep -q "^mando=" "$E2/casa6/.config/camara.txt" && grep -q "^camara: lista: brillo y color$" "$E2/k1.txt" \
   && [ -z "$(asan "$E2/k1.txt")$(asan "$E2/k2.txt")$(asan "$E2/mandos.servicio.txt")$(asan "$E2/mandos2.servicio.txt")" ]; then
  ok "(Linux) brillo y color (I): con las flechas, a la cámara (brillo 12, contraste 28: sus mandos, no el procesador); se recuerdan para esa cámara ($(grep '^mando=' "$E2/k1.ajustes.txt" | paste -sd ' ')) y la vez siguiente se ponen solos; «Restablecer» (R) los deja como de serie y se olvidan"
else ko "(Linux) brillo y color (códigos $c1 $c2): $(grep MANDO "$E2/mandos.servicio.txt" | paste -sd ' ' | cut -c1-120) / $(grep MANDO "$E2/mandos2.servicio.txt" | paste -sd ' ' | cut -c1-160); $(paste -sd ' ' "$E2/k1.ajustes.txt" 2> /dev/null)"; fi
# l) dos cámaras: la lista, la segunda; la vez siguiente, la misma; y el servicio solo (MCAMSRV camaras y mandos)
servicio dos CAM_DOS=1
mkdir -p "$E2/casa7" "$E2/capturas7"
printf 'escribe m\ncaptura d1-camaras\ntecla abajo\ntecla ret\ncaptura d2-segunda\ncerrar\n' > "$E2/guion-d1.txt"
HOME="$E2/casa7" OFI_GUION="$E2/guion-d1.txt" OFI_CAPTURAS="$E2/capturas7" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/d1.txt" 2>&1; c1=$?
fin_servicio dos
servicio dos2 CAM_DOS=1
printf 'captura d3-recordada\ncerrar\n' > "$E2/guion-d2.txt"
HOME="$E2/casa7" OFI_GUION="$E2/guion-d2.txt" OFI_CAPTURAS="$E2/capturas7" timeout 120 "$A/bin/CAMARA" --dice --espera=5 > "$E2/d2.txt" 2>&1; c2=$?
fin_servicio dos2
if [ $c1 = 0 ] && [ $c2 = 0 ] && grep -q "^camara: encendida: MJPEG 640x480, 30 por segundo (cámara 1 de 2, «Segunda de mentira»)$" "$E2/d1.txt" \
   && grep -q "ENCENDIDA la cámara 1 " "$E2/dos.servicio.txt" && grep -q "ENCENDIDA la cámara 1 " "$E2/dos2.servicio.txt" && ! grep -q "ENCENDIDA la cámara 0 " "$E2/dos2.servicio.txt" \
   && grep -qx "camara=13D3:5655" "$E2/casa7/.config/camara.txt" && [ -z "$(asan "$E2/d1.txt")$(asan "$E2/d2.txt")" ]; then
  ok "(Linux) dos cámaras: el botón «Cámara» (M) y su lista; con la segunda («Segunda de mentira») encendida la segunda, y la vez siguiente, esa directamente"
else ko "(Linux) dos cámaras (códigos $c1 $c2): $(grep -E '^camara: encendida' "$E2/d1.txt" "$E2/d2.txt" | cut -c1-160 | paste -sd '|'); $(grep ENCENDIDA "$E2/dos2.servicio.txt" | paste -sd ' ')"; fi
servicio dos3 CAM_DOS=1
timeout 120 "$A/bin/MCAMSRV" camaras > "$E2/camaras.txt" 2>&1; c=$?
fin_servicio dos3
servicio mandos3
timeout 120 "$A/bin/MCAMSRV" mandos > "$E2/mandos.txt" 2>&1; c3=$?
fin_servicio mandos3
if [ $c = 0 ] && [ $c3 = 0 ] && grep -q "^MCAMSRV camaras: todo bien (2 cámaras)$" "$E2/camaras.txt" && [ "$(tramas_bien "$E2/camaras.txt")" = 20 ] && grep -q "^MCAMSRV mandos: todo bien$" "$E2/mandos.txt" \
   && [ -z "$(asan "$E2/camaras.txt")$(asan "$E2/mandos.txt")" ]; then
  ok "(Linux) el servicio, solo (MCAMSRV): dos cámaras, cada una se elige y da sus tramas (y encendida no se deja cambiar); los mandos: se dicen, se ponen, se quedan en su máximo y vuelven a los de serie"
else ko "(Linux) MCAMSRV camaras y mandos (códigos $c $c3): $(grep -E 'MAL|todo bien|Sanitizer' "$E2/camaras.txt" "$E2/mandos.txt" | head -4 | cut -c1-160 | paste -sd '|')"; fi
para_grupos
# (SOLO_LINUX=1: hasta aquí, sin QEMU)
if [ "${SOLO_LINUX:-0}" = 1 ]; then echo "== CÁMARA: $BIEN bien, $MAL mal =="; [ "$MAL" = 0 ]; exit; fi

# ---- 3. en QEMU, la lógica ----
Q=$T/qemu
rm -rf "$Q"; mkdir -p "$Q"
NUC=${NUCLEO:-$T/HISPA64.BIN}
if [ ! -f "$NUC" ]; then
  python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$Q/hispa64.asm" -I "$C/nucleo32" > /dev/null \
    && { echo "[map symbols $Q/hispa64.map]"; cat "$Q/hispa64.asm"; } > "$Q/m.asm" && nice nasm -f bin "$Q/m.asm" -o "$Q/HISPA64.BIN" \
    && python3 -I "$AQUI/simbolos.py" "$Q/hispa64.map" "$Q/HISPA64.SIM" && NUC=$Q/HISPA64.BIN
fi
SIM=$(dirname "$NUC")/HISPA64.SIM
[ -f "$NUC" ] && [ -f "$SIM" ] || { ko "(QEMU) no está el núcleo ($NUC)"; echo "== CÁMARA: $BIEN bien, $MAL mal =="; exit 1; }
nice "$P/hazcamara.sh" "$Q/prog" musl > "$Q/haz.txt" 2>&1
[ -f "$Q/prog/MCAMARA" ] || { ko "(QEMU) MCAMARA no se compila con musl: $(tail -2 "$Q/haz.txt" | paste -sd ' ')"; echo "== CÁMARA: $BIEN bien, $MAL mal =="; exit 1; }
if grep -q "warning" "$Q/haz.txt"; then ko "(musl) avisos al compilar: $(grep -m3 warning "$Q/haz.txt" | paste -sd '|')"; else ok "uvc.c y MCAMARA se compilan con musl para Hispa-64 sin avisos"; fi
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
KV="-cpu max"; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
cat > "$Q/RED.PRB" <<'PRB'
MCAMARA logica
MCAMARA hostil
PRB
for cpus in 4 1; do
  rm -f "$Q/s$cpus.txt"
  # shellcheck disable=SC2086
  (cd "$Q" && exec setsid timeout 900 qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/RED.PRB,$Q/prog/MCAMARA" -append "apagar sinmusl" \
    -display none -serial file:"$Q/s$cpus.txt" -monitor none $DBG -no-reboot -m 1024 -machine q35 -smp $cpus -rtc base=utc -nic none) > /dev/null 2>&1 &
  q=$!; GRUPOS="$GRUPOS $q"
  wait "$q"; c=$?
  v=$(serie "$Q/s$cpus.txt")
  n=1
  for pat in "$B1" "$B2"; do
    if grep -q "$pat" <<< "$v"; then ok "(QEMU, $cpus procesador(es)) $(grep -m1 "$pat" <<< "$v" | cut -c1-300)"
    else ko "(QEMU, $cpus procesador(es)) la prueba $n no dice lo que debe: $(grep -E '^MAL|^MCAMARA|parado|Programa' <<< "$v" | head -5 | cut -c1-200 | paste -sd '|')"; fi
    n=$((n + 1))
  done
  if [ $c = 85 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v" && ! grep -q "MAL:" <<< "$v"; then ok "(QEMU, $cpus procesador(es)) el arranque, entero, en orden (código 85)"
  else ko "(QEMU, $cpus procesador(es)) el arranque acaba con el código $c: $(grep -E 'MAL|parado|Hispa-64 etapa' <<< "$v" | head -4 | cut -c1-200 | paste -sd '|')"; fi
done
para_grupos

# ---- 4. en QEMU, con la cámara USB de mentira ----
if ! qemu-system-x86_64 -device help 2> /dev/null | grep -q '"usb-redir"'; then
  ko "(QEMU) este QEMU no tiene usb-redir: no se puede enchufar la cámara de mentira"
  echo "== CÁMARA: $BIEN bien, $MAL mal =="; exit 1
fi
[ -f "$Q/prog/CAMARAD" ] && [ -f "$Q/prog/MCAMSRV" ] || ko "(QEMU) CAMARAD y MCAMSRV no se compilan con musl: $(tail -2 "$Q/haz.txt" | paste -sd ' ')"
# una vuelta: NOMBRE CPUS «LÍNEA DEL NÚCLEO» «OPCIONES DE LA CÁMARA» (el guion, en $Q/NOMBRE/RED.PRB).
# (La cámara de mentira vacía ella su enchufe y su registro; QEMU, su salida.)
vuelta() {
  local n=$1 cpus=$2 linea=$3 ops=$4 f q i
  # shellcheck disable=SC2086
  setsid timeout 400 python3 -I "$P/camara_falsa.py" --enchufe "$Q/$n.sock" --descriptor "$A/camara.bin" --tramas "$E2/tramas" --registro "$Q/$n.camara.txt" $ops > "$Q/$n.falsa.txt" 2>&1 &
  f=$!; GRUPOS="$GRUPOS $f"
  for i in $(seq 100); do [ -S "$Q/$n.sock" ] && grep -q " ESPERA " "$Q/$n.camara.txt" 2> /dev/null && break; sleep 0.1; done
  # shellcheck disable=SC2086
  (cd "$Q" && exec setsid timeout 300 qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/$n/RED.PRB,$Q/prog/CAMARAD,$Q/prog/MCAMSRV" -append "$linea" \
    -display none -serial file:"$Q/$n.txt" -monitor none $DBG -no-reboot -m 1024 -machine q35 -smp $cpus -rtc base=utc -nic none \
    -device qemu-xhci,id=xhci -chardev socket,id=cam,path="$Q/$n.sock" -device usb-redir,chardev=cam,bus=xhci.0) > "$Q/$n.qemu.txt" 2>&1 &
  q=$!; GRUPOS="$GRUPOS $q"
  wait "$q"; COD=$?
  sleep 0.5
  [ "$f" -gt 1 ] && kill -- -"$f" 2> /dev/null
  wait "$f" 2> /dev/null
  serie "$Q/$n.txt" > "$Q/$n.serie.txt"
}
en_orden() {   # NOMBRE CUÁL
  if [ "$COD" = 85 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" "$Q/$1.serie.txt" && ! grep -q "MAL:" "$Q/$1.serie.txt"; then ok "(QEMU, $2) el arranque, entero, en orden (código 85)"
  else ko "(QEMU, $2) el arranque acaba con el código $COD: $(grep -E 'MAL|parado|Hispa-64 etapa' "$Q/$1.serie.txt" | head -4 | cut -c1-200 | paste -sd '|')"; fi
}
# lo que dice la cámara de sí misma: cuántas veces ha estado encendida y si ha acabado apagada
encendidas() { grep -c " ENCENDIDA " "$Q/$1.camara.txt" 2> /dev/null; }
acaba_apagada() { [ "$(grep -E ' ENCENDIDA | APAGADA ' "$Q/$1.camara.txt" | tail -1 | grep -c ' APAGADA ')" = 1 ]; }

# a) con 4 procesadores y con interrupciones: de punta a punta, dos veces, y el programa que acaba sin apagarla
mkdir -p "$Q/a"
cat > "$Q/a/RED.PRB" <<'PRB'
MCAMSRV estado
MCAMSRV ver 60 /tmp
MCAMSRV estado
MCAMSRV muere
MCAMSRV espera 1500
MCAMSRV estado
MCAMSRV ver 30
PRB
vuelta a 4 "apagar sinmusl camara=permitida" ""
s=$Q/a.serie.txt
# (lo que escriben a la vez el núcleo y los programas por la consola se mezcla letra a letra: de lo del núcleo
# se mira lo que sale cuando nadie más escribe; lo demás, en lo que dicen los programas y en lo que apunta la cámara)
if grep -q "13D3:5654 .* es una cámara (vídeo USB, 0E/01 y 0E/02; su descriptor mide 503 octetos): la lleva el servicio CAMARAD; apagada$" "$s" \
   && grep -q "^el servicio de la cámara corre como el usuario 65534$" "$s" \
   && grep -q "^cámara 13D3:5654 «Camara de mentira», 5 modos: MJPEG 1280x720@30 MJPEG 640x480@30 MJPEG 320x240@30 YUY2 640x480@30 YUY2 1280x720@10$" "$s" \
   && grep -q "^CAMARAD:   descriptor 01E0: " "$s"; then
  ok "(QEMU) el núcleo ve la cámara USB (13D3:5654), lee su descriptor y lanza CAMARAD, que deja de ser administrador (corre como el usuario 65534) y la entiende (5 modos: MJPEG y YUY2); al encenderla la primera vez, la cuenta entera para el taller (su descriptor, en hexadecimal)"
else ko "(QEMU) la cámara al arrancar: $(grep -E '^Cámara|^CAMARAD|^el servicio|^cámara' "$s" | head -4 | cut -c1-200 | paste -sd '|')"; fi
n=$(tramas_bien "$s")
if [ "$n" = 93 ] && grep -q "^MCAMSRV ver: todo bien (60 tramas, 0 rotas" "$s" && grep -q "^MCAMSRV ver: todo bien (30 tramas, 0 rotas" "$s" \
   && [ "$(grep -c " ENCENDIDA variante 7$" "$Q/a.camara.txt")" = 3 ]; then
  ok "(QEMU, 4 procesadores) el vídeo por el extremo isócrono del xHCI (variante 7: 3 x 1.024 octetos por microtrama): 60 tramas y luego otras 30, todas iguales, octeto a octeto, que las que mandó la cámara; la foto y el vídeo, guardados en Hispa-64 ($(sed -n 's/^MCAMSRV ver: todo bien (60 tramas, 0 rotas, \(.*\))$/\1/p' "$s"))"
else ko "(QEMU, 4 procesadores) el vídeo isócrono ($n tramas buenas de 93): $(grep -E '^MAL|^MCAMSRV ver|^Sistema parado' "$s" | head -4 | cut -c1-200 | paste -sd '|')"; fi
if [ "$(grep -c "^MCAMSRV estado: apagada; 1 cámaras" "$s")" = 3 ] && grep -q "^MCAMSRV muere: encendida y con 3 tramas; acabo sin apagarla$" "$s" && [ "$(grep -o "Cámara: APAGADA (" "$s" | wc -l)" = 3 ]; then
  ok "(QEMU) el núcleo dice «apagada» antes, entre medias y después; el programa que acaba sin apagarla: la apaga el sistema («$(grep -o "Cámara: APAGADA (.*" "$s" | sed -n 2p | cut -c1-120)»)"
else ko "(QEMU) apagada cuando toca: $(grep -E '^MCAMSRV estado|^Cámara: APAGADA|^MCAMSRV muere' "$s" | cut -c1-120 | paste -sd '|')"; fi
if [ "$(encendidas a)" = 3 ] && acaba_apagada a && ! grep -q "SIN TRATO" "$Q/a.camara.txt"; then ok "(QEMU) lo dice la propia cámara: ha estado encendida 3 veces, siempre con el trato hecho antes, y acaba apagada"
else ko "(QEMU) lo que dice la cámara: $(grep -E 'ENCENDIDA|APAGADA|SIN TRATO' "$Q/a.camara.txt" | tail -5 | cut -c1-100 | paste -sd '|')"; fi
en_orden a "4 procesadores"

# b) con 1 procesador, sin interrupciones (mirando el anillo) y una cámara que va mal, por un camino más estrecho
mkdir -p "$Q/b"
printf 'MCAMSRV ver 60\nMCAMSRV estado\n' > "$Q/b/RED.PRB"
vuelta b 1 "apagar sinmusl camara=permitida sinmsix sinmsi" "--fallos --carga 800"
s=$Q/b.serie.txt
n=$(tramas_bien "$s")
if [ "$n" = 60 ] && grep -q "^MCAMSRV ver: todo bien (60 tramas, [1-9][0-9]* rotas" "$s" && grep -q " ENCENDIDA variante 5$" "$Q/b.camara.txt" \
   && grep -q "^MCAMSRV estado: apagada" "$s"; then
  ok "(QEMU, 1 procesador, sin interrupciones) por la variante 5 (800 octetos) y con tramas malas a propósito (el bit de error; un paquete con error de transacción): se tiran $(sed -n 's/^MCAMSRV ver: todo bien (60 tramas, \([0-9]*\) rotas.*/\1/p' "$s") y las 60 que se dan son buenas"
else ko "(QEMU, 1 procesador, sin interrupciones) con tramas malas ($n buenas): $(grep -E '^MAL|^MCAMSRV ver|^Cámara: ENC|^Cámara: el flujo|^Sistema parado' "$s" | head -4 | cut -c1-200 | paste -sd '|')"; fi
en_orden b "1 procesador, sin interrupciones"

# c) una cámara a granel
mkdir -p "$Q/c"
printf 'MCAMSRV ver 40\nMCAMSRV estado\n' > "$Q/c/RED.PRB"
vuelta c 2 "apagar sinmusl camara=permitida" "--granel --carga 16384"
s=$Q/c.serie.txt
n=$(tramas_bien "$s")
if [ "$n" = 40 ] && grep -q "^MCAMSRV ver: todo bien (40 tramas, 0 rotas" "$s" && grep -q " ENCENDIDA a granel" "$Q/c.camara.txt" && grep -q "^MCAMSRV estado: apagada" "$s"; then
  ok "(QEMU) una cámara que manda el vídeo a granel: 40 tramas iguales que las suyas"
else ko "(QEMU) a granel ($n buenas): $(grep -E '^MAL|^MCAMSRV ver|^Cámara: |parado' "$s" | head -5 | cut -c1-200 | paste -sd '|')"; fi
en_orden c "a granel"

# d) LA INTIMIDAD: sin el permiso del usuario (sin escritorio y sin «camara=permitida») no se enciende
mkdir -p "$Q/d"
printf 'MCAMSRV negado\nMCAMSRV estado\n' > "$Q/d/RED.PRB"
vuelta d 2 "apagar sinmusl" ""
s=$Q/d.serie.txt
if grep -q "^MCAMSRV negado: todo bien (No se ha dado permiso para usar la cámara.)$" "$s" && grep -q "^MCAMSRV estado: apagada; 1 cámaras" "$s" \
   && grep -q "Cámara: el proceso [0-9]* pide la cámara, pero no hay escritorio donde el usuario dé el permiso: no$" "$s" && ! grep -q "Cámara: ENCENDIDA" "$s"; then
  ok "(QEMU) sin el permiso del usuario la cámara NO se enciende: el núcleo dice que no, el programa recibe «No se ha dado permiso para usar la cámara.» y sigue apagada"
else ko "(QEMU) sin permiso: $(grep -E '^MAL|^MCAMSRV|^Cámara: ' "$s" | head -5 | cut -c1-200 | paste -sd '|')"; fi
if [ "$(encendidas d)" = 0 ] && ! grep -qE " TRATO | VARIANTE [1-9]" "$Q/d.camara.txt" && grep -q " FIN tramas 0 paquetes 0$" "$Q/d.camara.txt"; then
  ok "(QEMU) y lo dice la propia cámara: nadie le ha pedido el trato, ni una variante con vídeo, ni un solo paquete (0 tramas, 0 paquetes)"
else ko "(QEMU) sin permiso, lo que dice la cámara: $(grep -E 'TRATO|VARIANTE|ENCENDIDA|FIN' "$Q/d.camara.txt" | tail -5 | cut -c1-100 | paste -sd '|')"; fi
en_orden d "sin permiso"

# f) si se pierden sucesos del flujo (aquí, 300 tirados a propósito: «prueba=isotira»), no se queda atascado: se repone
mkdir -p "$Q/f"
printf 'MCAMSRV ver 30\nMCAMSRV estado\n' > "$Q/f/RED.PRB"
vuelta f 2 "apagar sinmusl camara=permitida prueba=isotira" ""
s=$Q/f.serie.txt
n=$(tramas_bien "$s")
pri=$(sed -n 's/^MCAMSRV ver: todo bien (30 tramas, [0-9]* rotas, la primera a los \([0-9]*\) ms.*/\1/p' "$s")
if [ "$n" = 30 ] && grep -q "^MCAMSRV ver: todo bien (30 tramas" "$s" && { grep -q "repuesto [1-9][0-9]* veces" "$s" || [ "${pri:-0}" -ge 240 ]; } && grep -q "^MCAMSRV estado: apagada" "$s"; then
  ok "(QEMU) con 300 sucesos del flujo perdidos a propósito (como con el anillo de sucesos lleno): el flujo no se queda atascado, se repone ($(grep -o 'repuesto [0-9]* veces' "$s" | head -1)) y llegan 30 tramas buenas ($(sed -n 's/^MCAMSRV ver: todo bien (30 tramas, \([0-9]* rotas\), la primera a los \([0-9]* ms\).*/\1; la primera, a los \2/p' "$s"))"
else ko "(QEMU) con sucesos perdidos ($n buenas): $(grep -E '^MAL|^MCAMSRV ver|^Cámara: el flujo|^Sistema parado' "$s" | head -4 | cut -c1-200 | paste -sd '|')"; fi
en_orden f "sucesos perdidos"

# i) con poca luz (la prueba Camara-1 en el ASUS GL553VD: 7,5 imágenes por segundo en vez de 30): la cámara de
#    mentira hace lo que las de verdad («--poca-luz»: con la prioridad de exposición a 1, que es lo de serie, da la
#    cuarta parte de las que dijo); se le pide más fluida y da todas; y otra vez más clara
mkdir -p "$Q/i"
printf 'MCAMSRV luz\nMCAMSRV estado\n' > "$Q/i/RED.PRB"
vuelta i 2 "apagar sinmusl camara=permitida" "--poca-luz"
s=$Q/i.serie.txt
read -r lc lf lo <<< "$(sed -n 's/^.*MCAMSRV luz: dijo 30 por segundo; más clara, \([0-9]*\),[0-9]; más fluida, \([0-9]*\),[0-9]; más clara otra vez, \([0-9]*\),[0-9]$/\1 \2 \3/p' "$s")"
if grep -q "MCAMSRV luz: todo bien" "$s" && [ "${lc:-99}" -ge 5 ] && [ "${lc:-99}" -le 9 ] && [ "${lf:-0}" -ge 22 ] && [ "${lf:-0}" -le 31 ] && [ "${lo:-99}" -ge 5 ] && [ "${lo:-99}" -le 9 ] \
   && grep -q "PRIORIDAD de exposición 0" "$Q/i.camara.txt" && grep -q "PRIORIDAD de exposición 1" "$Q/i.camara.txt" && grep -q "con poca luz: la cámara baja el ritmo" "$s"; then
  ok "(QEMU) con poca luz: de serie la cámara da $lc imágenes por segundo de las 30 que dijo (y el servicio lo dice); se le pide más fluida (la prioridad de exposición, a 0) y da $lf; más clara otra vez, $lo"
else ko "(QEMU) con poca luz ($lc, $lf, $lo): $(grep -E 'MAL|MCAMSRV luz|con poca luz|^Sistema parado' "$s" | head -5 | cut -c1-200 | paste -sd '|'); la cámara: $(grep -c PRIORIDAD "$Q/i.camara.txt") cambios"; fi
en_orden i "con poca luz"

# j) Camara-4: la resolución, de punta a punta (el trato, la variante con el ancho de banda que pide cada una, el
#    isócrono): 320 x 240 (la cámara de mentira pide entonces 800 octetos por microtrama: la variante 5), 1280 x 720 y
#    640 x 480 (3.072: la 7), cada una con sus tramas; y los mandos de la imagen (el brillo, a la cámara)
tramas_de() {   # ARCHIVO «SUMAS» -> «N» si todas son de esas; «MAL ...» si alguna no
  local n=0 x
  while read -r x; do
    case " $2 " in *" $x "*) n=$((n + 1)) ;; *) echo "MAL: $x"; return ;; esac
  done < <(sed -n 's/^.*trama [0-9]*: [0-9]* octetos, suma \([0-9A-F]*\)$/\1/p' "$1")
  echo "$n"
}
mkdir -p "$Q/j"
printf 'MCAMSRV ver 20 320x240\nMCAMSRV ver 20 1280x720\nMCAMSRV ver 20\nMCAMSRV mandos\nMCAMSRV estado\n' > "$Q/j/RED.PRB"
vuelta j 2 "apagar sinmusl camara=permitida" ""
s=$Q/j.serie.txt
sed -n '1,/^MCAMSRV ver: todo bien (20 tramas/p' "$s" > "$Q/j1.txt"
sed -n '/^MCAMSRV ver: todo bien (20 tramas/,$p' "$s" | sed -n '2,/^MCAMSRV ver: todo bien (20 tramas/p' > "$Q/j2.txt"
sed -n '/^encendida: MJPEG a 640 x 480/,$p' "$s" > "$Q/j3.txt"
n1=$(tramas_de "$Q/j1.txt" "$SUMAS_Q"); n2=$(tramas_de "$Q/j2.txt" "$SUMAS_GR"); n3=$(sed -n '1,/^MCAMSRV ver: todo bien/p' "$Q/j3.txt" > "$Q/j3b.txt"; tramas_de "$Q/j3b.txt" "$SUMAS")
v=$(grep -E " VARIANTE [1-9]" "$Q/j.camara.txt" | sed 's/.* VARIANTE \([0-9]\).*/\1/' | paste -sd ' ')
if [ "$n1" = 20 ] && [ "$n2" = 20 ] && [ "$n3" = 20 ] && grep -q "^encendida: MJPEG a 320 x 240, 30 por segundo$" "$s" && grep -q "^encendida: MJPEG a 1280 x 720, 30 por segundo$" "$s" \
   && [ "$v" = "5 7 7 7" ] && [ "$(grep -c "^MCAMSRV ver: todo bien (20 tramas, 0 rotas" "$s")" = 3 ]; then
  ok "(QEMU) la resolución, de punta a punta: 320 x 240 (la cámara pide 800 octetos por microtrama: la variante 5), 1280 x 720 y 640 x 480 (3.072: la 7), 20 tramas de cada una, octeto a octeto las de su tamaño"
else ko "(QEMU) la resolución: $n1, $n2 y $n3 tramas buenas; las variantes «$v»; $(grep -E '^MAL|^encendida|^MCAMSRV ver|^Sistema parado' "$s" | head -5 | cut -c1-160 | paste -sd '|')"; fi
if grep -q "^MCAMSRV mandos: todo bien$" "$s" && grep -q " MANDO brillo 20$" "$Q/j.camara.txt" && grep -q " MANDO brillo 64$" "$Q/j.camara.txt" && grep -q " MANDO brillo 0$" "$Q/j.camara.txt" \
   && grep -q "los mandos de la imagen (la unidad de proceso 2" "$s"; then
  ok "(QEMU) los mandos de la imagen, por el USB de verdad: el servicio lee los de la unidad de proceso de la cámara ($(grep -o 'brillo de -64 a 64[^;]*' "$s" | head -1)) y se los pone (la cámara apunta el brillo 20, 64 y 0)"
else ko "(QEMU) los mandos: $(grep -E '^MAL|^MCAMSRV mandos|los mandos de la imagen' "$s" | head -4 | cut -c1-200 | paste -sd '|'); la cámara: $(grep MANDO "$Q/j.camara.txt" | paste -sd ' ' | cut -c1-200)"; fi
en_orden j "la resolución y los mandos"

# k) Camara-4: dos cámaras enchufadas a la vez (el núcleo lleva dos): cada una se elige y da lo suyo, y solo se
#    enciende la elegida (lo dicen ellas)
mkdir -p "$Q/k"
printf 'MCAMSRV camaras\nMCAMSRV estado\n' > "$Q/k/RED.PRB"
setsid timeout 400 python3 -I "$P/camara_falsa.py" --enchufe "$Q/k1.sock" --descriptor "$A/camara.bin" --tramas "$E2/tramas" --registro "$Q/k1.camara.txt" > /dev/null 2>&1 &
k1=$!; GRUPOS="$GRUPOS $k1"
setsid timeout 400 python3 -I "$P/camara_falsa.py" --enchufe "$Q/k2.sock" --descriptor "$A/camara.bin" --tramas "$E2/tramas" --registro "$Q/k2.camara.txt" --nombre "Segunda de mentira" --producto 0x5655 > /dev/null 2>&1 &
k2=$!; GRUPOS="$GRUPOS $k2"
for i in $(seq 100); do [ -S "$Q/k1.sock" ] && [ -S "$Q/k2.sock" ] && break; sleep 0.1; done
# shellcheck disable=SC2086
(cd "$Q" && exec setsid timeout 300 qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/k/RED.PRB,$Q/prog/CAMARAD,$Q/prog/MCAMSRV" -append "apagar sinmusl camara=permitida" \
  -display none -serial file:"$Q/k.txt" -monitor none $DBG -no-reboot -m 1024 -machine q35 -smp 2 -rtc base=utc -nic none -device qemu-xhci,id=xhci \
  -chardev socket,id=cam1,path="$Q/k1.sock" -device usb-redir,chardev=cam1,bus=xhci.0 -chardev socket,id=cam2,path="$Q/k2.sock" -device usb-redir,chardev=cam2,bus=xhci.0) > "$Q/k.qemu.txt" 2>&1 &
q=$!; GRUPOS="$GRUPOS $q"
wait "$q"; COD=$?
sleep 0.5
para_grupos
serie "$Q/k.txt" > "$Q/k.serie.txt"
s=$Q/k.serie.txt
n=$(tramas_bien "$s")
if [ "$n" = 20 ] && grep -q "^MCAMSRV camaras: todo bien (2 cámaras)$" "$s" && grep -q "«Segunda de mentira» 13D3:5655" "$s" && grep -q "^MCAMSRV camaras: «Segunda de mentira»: 10 tramas$" "$s" \
   && grep -q "^MCAMSRV camaras: «Camara de mentira»: 10 tramas$" "$s" && [ "$(grep -c " ENCENDIDA " "$Q/k1.camara.txt")" = 1 ] && [ "$(grep -c " ENCENDIDA " "$Q/k2.camara.txt")" = 1 ]; then
  ok "(QEMU) dos cámaras enchufadas a la vez: el servicio dice las dos ($(grep '^MCAMSRV camaras: 2:' "$s" | cut -c18-140)); se elige la segunda y da 10 tramas, luego la primera y otras 10; cada una dice que la han encendido una vez"
else ko "(QEMU) dos cámaras ($n buenas): $(grep -E '^MAL|^MCAMSRV camaras|^Sistema parado' "$s" | head -5 | cut -c1-160 | paste -sd '|'); ellas: $(grep -c ' ENCENDIDA ' "$Q/k1.camara.txt") y $(grep -c ' ENCENDIDA ' "$Q/k2.camara.txt")"; fi
en_orden k "dos cámaras"

# g) desenchufarla a media faena y volverla a enchufar (por el monitor de QEMU): se apaga sola, el programa se
#    entera, nada se queda colgado, y la de después funciona sin volver a arrancar nada
mkdir -p "$Q/g"
cat > "$Q/g/RED.PRB" <<'PRB'
=1 MCAMSRV ver 100000
MCAMSRV estado
MCAMSRV espera 9000
MCAMSRV estado
MCAMSRV ver 20
PRB
setsid timeout 400 python3 -I "$P/camara_falsa.py" --enchufe "$Q/g1.sock" --descriptor "$A/camara.bin" --tramas "$E2/tramas" --registro "$Q/g1.camara.txt" > /dev/null 2>&1 &
g1=$!; GRUPOS="$GRUPOS $g1"
setsid timeout 400 python3 -I "$P/camara_falsa.py" --enchufe "$Q/g2.sock" --descriptor "$A/camara.bin" --tramas "$E2/tramas" --registro "$Q/g2.camara.txt" > /dev/null 2>&1 &
g2=$!; GRUPOS="$GRUPOS $g2"
for i in $(seq 100); do [ -S "$Q/g1.sock" ] && [ -S "$Q/g2.sock" ] && break; sleep 0.1; done
: > "$Q/g.txt"
# shellcheck disable=SC2086
(cd "$Q" && exec setsid timeout 300 qemu-system-x86_64 $KV -kernel "$NUC" -initrd "$SIM,$Q/g/RED.PRB,$Q/prog/CAMARAD,$Q/prog/MCAMSRV" -append "apagar sinmusl camara=permitida" \
  -display none -serial file:"$Q/g.txt" -monitor unix:"$Q/g.mon",server,nowait $DBG -no-reboot -m 1024 -machine q35 -smp 2 -rtc base=utc -nic none \
  -device qemu-xhci,id=xhci -chardev socket,id=cam,path="$Q/g1.sock" -device usb-redir,chardev=cam,bus=xhci.0,id=camara1) > "$Q/g.qemu.txt" 2>&1 &
q=$!; GRUPOS="$GRUPOS $q"
monitor() { python3 -I "$AQUI/pantallazo.py" orden "$Q/g.mon" "$1" > /dev/null 2>&1; }
dice_serie() { local i; for i in $(seq 1 $(($2 * 5))); do serie "$Q/g.txt" | grep -q -- "$1" && return 0; sleep 0.2; done; return 1; }
if dice_serie "^trama 20: " 90; then monitor "device_del camara1"; fi
if dice_serie "^MCAMSRV estado: apagada; 0 cámaras" 60; then
  monitor "chardev-add socket,id=cam2,path=$Q/g2.sock"
  monitor "device_add usb-redir,chardev=cam2,bus=xhci.0,id=camara2"
fi
wait "$q"; COD=$?
sleep 0.5
para_grupos
serie "$Q/g.txt" > "$Q/g.serie.txt"
s=$Q/g.serie.txt
# (lo del núcleo y lo de los programas se mezcla en la consola: de las dos líneas del núcleo, con una entera basta)
if grep -q "Cámara: APAGADA (se ha desenchufado; la usaba «MCAMSRV», [0-9]*)$\|Cámara: la cámara se ha desenchufado$" "$s" && grep -q "^MAL: la cámara deja de dar imágenes: La cámara se ha apagado" "$s" \
   && grep -q "^MCAMSRV estado: apagada; 0 cámaras" "$s" && grep -q " APAGADA " "$Q/g1.camara.txt"; then
  ok "(QEMU) desenchufada a media faena (con 20 tramas dadas): el núcleo la apaga («se ha desenchufado»), el programa se entera («La cámara se ha apagado.») y el núcleo dice «apagada; 0 cámaras»"
else ko "(QEMU) desenchufada a media faena: $(grep -E '^MAL|^MCAMSRV|^Cámara: |^Sistema parado' "$s" | head -5 | cut -c1-160 | paste -sd '|')"; fi
n=$(sed -n '/^MCAMSRV estado: apagada; 0 cámaras/,$p' "$s" > "$Q/g.despues.txt"; tramas_bien "$Q/g.despues.txt")
if [ "$n" = 20 ] && grep -q "^MCAMSRV estado: apagada; 1 cámaras" "$Q/g.despues.txt" && grep -q "^MCAMSRV ver: todo bien (20 tramas, 0 rotas" "$Q/g.despues.txt" \
   && grep -q " ENCENDIDA variante" "$Q/g2.camara.txt"; then
  ok "(QEMU) y enchufada otra (en caliente): el núcleo la ve, el mismo servicio la entiende y da 20 tramas iguales que las suyas"
else ko "(QEMU) enchufada otra en caliente ($n buenas): $(grep -E '^MAL|^MCAMSRV|^Cámara: |^Sistema parado' "$Q/g.despues.txt" | head -5 | cut -c1-160 | paste -sd '|')"; fi
# (aquí hay un «MAL:» que se espera: el del programa al que le desenchufan la cámara)
if [ "$COD" = 85 ] && grep -q "^Hispa-64 etapa 11: todo en orden.$" "$s" && [ "$(grep -c "MAL:" "$s")" = 1 ]; then ok "(QEMU, desenchufar y enchufar) el arranque, entero, en orden (código 85)"
else ko "(QEMU, desenchufar y enchufar) el arranque acaba con el código $COD: $(grep -E 'MAL|parado|Hispa-64 etapa' "$s" | head -4 | cut -c1-200 | paste -sd '|')"; fi

# h) suspender (S3) con la cámara encendida: el sistema la apaga antes de dormir; de vuelta (lo despierta el
#    monitor de QEMU), el programa la enciende otra vez sin que se le vuelva a preguntar. Por UEFI (OVMF), que es
#    como QEMU da \_S3 a Hispa-64 (como la etapa 11 a de pruebas.sh), desde el intérprete de órdenes (suspender
#    se prepara al final del arranque: antes no se puede), con una imagen con ORDENES, ACPICA64.BIN (que es quien
#    sabe suspender) y los programas de la cámara. Hace falta PROGS=CARPETA con los programas de hazlos.sh (la
#    batería la da); sin ella, esta prueba no se hace. (El firmware de QEMU con KVM dentro de otra máquina
#    virtual se queda a ratos en su logotipo: si en 40 s no ha dicho nada el núcleo, otra vez; a la cuarta, sin KVM.)
#    Esta prueba encontró un fallo del núcleo que no era de la cámara (sección 75): al volver, un programa que
#    soltaba memoria esperaba, con las interrupciones quitadas, a un procesador aún parado; el equipo se reiniciaba.
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
if [ -f "$OVMF_C" ] && [ -f "$OVMF_V" ] && [ -f "${PROGS:-/nada}/ORDENES" ] && [ -f "${PROGS:-/nada}/ACPICA64.BIN" ]; then
  mkdir -p "$Q/h/prog" "$Q/h/nucleo"
  cp "$Q/prog/CAMARAD" "$Q/prog/MCAMSRV" "$PROGS/ORDENES" "$PROGS/ACPICA64.BIN" "$Q/h/prog/"
  # (el núcleo ya hecho; HISPA64.SIM, con su relleno hasta pasar de 1 MB: sin él GRUB no arranca por UEFI)
  cp "$NUC" "$Q/h/nucleo/HISPA64.BIN" && cp "$SIM" "$Q/h/nucleo/HISPA64.SIM" && truncate -s 1052672 "$Q/h/nucleo/HISPA64.SIM"
  if NUCLEO_DE="$Q/h/nucleo" PROGS_DE="$Q/h/prog" "$AQUI/imagen.sh" "$Q/h/img" prueba "apagar sinpruebas ordenes sincasa sinred camara=permitida" > "$Q/h/img.txt" 2>&1; then
    dice_h() { local i; for i in $(seq 1 $(($2 * 5))); do serie "$Q/h.txt" | grep -q -- "$1" && return 0; kill -0 "$q" 2> /dev/null || return 1; sleep 0.2; done; return 1; }
    sin_firmware=0
    for v in 1 2 3 4 5 6 7 8; do
      kv="-enable-kvm -cpu host"; plazo=40
      if [ "$sin_firmware" -ge 3 ] || [ ! -w /dev/kvm ]; then kv="-cpu max"; plazo=180; fi
      setsid timeout 900 python3 -I "$P/camara_falsa.py" --enchufe "$Q/h$v.sock" --descriptor "$A/camara.bin" --tramas "$E2/tramas" --registro "$Q/h.camara.txt" > /dev/null 2>&1 &
      h1=$!; GRUPOS="$GRUPOS $h1"
      for i in $(seq 100); do [ -S "$Q/h$v.sock" ] && break; sleep 0.1; done
      cp "$OVMF_V" "$Q/h/vars.fd"
      : > "$Q/h.txt"
      # shellcheck disable=SC2086
      setsid timeout 900 qemu-system-x86_64 $kv -machine q35 -global ICH9-LPC.disable_s3=0 -m 1024 -smp 2 \
        -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$Q/h/vars.fd" \
        -drive file="$Q/h/img/hispa64.img",if=none,id=b0,format=raw,snapshot=on -device ide-hd,drive=b0,bus=ide.0 \
        -device qemu-xhci,id=xhci -chardev socket,id=cam,path="$Q/h$v.sock" -device usb-redir,chardev=cam,bus=xhci.0 \
        -display none -serial file:"$Q/h.txt" -monitor unix:"$Q/h.mon",server,nowait -no-reboot -nic none -rtc base=utc > "$Q/h.qemu.txt" 2>&1 &
      q=$!; GRUPOS="$GRUPOS $q"
      if dice_h "Copyright (C) 2026 Carlos Sanz" $plazo; then
        if dice_h "^/.*> " 300; then
          sleep 1
          python3 -I "$AQUI/programas/teclas.py" "$Q/h.mon" "MCAMSRV duerme{intro}" 2> /dev/null
          # (sin «^»: lo del núcleo y lo de los programas se mezcla en la consola, y esta línea sale a veces detrás de otra)
          if dice_h "Suspender: a dormir" 120; then
            sleep 2
            python3 -I "$AQUI/pantallazo.py" orden "$Q/h.mon" system_wakeup > /dev/null 2>&1
          fi
          dice_h "^MCAMSRV duerme: todo bien\|^MAL: " 180
          sleep 1
        fi
        break
      fi
      sin_firmware=$((sin_firmware + 1))
      echo "  (el firmware de QEMU no ha arrancado nada en $plazo s: otra vez)"
      para_grupos
      wait 2> /dev/null
    done
    para_grupos
    wait 2> /dev/null
    serie "$Q/h.txt" > "$Q/h.serie.txt"
    s=$Q/h.serie.txt
    n=$(tramas_bien "$s")
    if [ "$n" = 20 ] && grep -q "^MCAMSRV duerme: todo bien" "$s" && grep -q "Cámara: APAGADA (el equipo se suspende; la usaba «MCAMSRV», [0-9]*)" "$s" && grep -q "Suspender: de vuelta" "$s" \
       && ! grep -q "^MAL: \|Sistema parado" "$s" && [ "$(grep -c " ENCENDIDA " "$Q/h.camara.txt")" = 2 ] && [ "$(grep -E ' ENCENDIDA | APAGADA ' "$Q/h.camara.txt" | tail -1 | grep -c ' APAGADA ')" = 1 ]; then
      ok "(QEMU, por UEFI) suspender (S3) con la cámara encendida: el sistema la apaga antes de dormir («el equipo se suspende»); de vuelta («$(grep -o -m1 'Suspender: de vuelta.*' "$s")»), la cámara, enumerada otra vez, se enciende con el mismo permiso y da otras 10 tramas buenas"
    else ko "(QEMU, por UEFI) suspender con la cámara encendida ($n buenas): $(grep -E '^MAL|^MCAMSRV|Cámara: APAG|^Suspender: [^(]|Sistema parado' "$s" | head -6 | cut -c1-160 | paste -sd '|')"; fi
  else ko "(QEMU) suspender con la cámara encendida: imagen.sh no hace la imagen: $(tail -2 "$Q/h/img.txt" | paste -sd ' ')"; fi
else echo "  (sin OVMF o sin PROGS=CARPETA con ORDENES y ACPICA64.BIN: la prueba de suspender con la cámara encendida no se hace)"; fi

# e) «sincamara»: nada de esto
mkdir -p "$Q/e"
printf '=1 MCAMSRV estado\n' > "$Q/e/RED.PRB"
vuelta e 2 "apagar sinmusl sincamara" ""
s=$Q/e.serie.txt
if grep -q "^MCAMSRV estado: el núcleo no sabe de cámaras$" "$s" && ! grep -q "Cámara: " "$s" && ! grep -q "CAMARAD: " "$s" && [ "$(encendidas e)" = 0 ]; then
  ok "(QEMU) con «sincamara» en la línea del núcleo: ni se mira la cámara ni se lanza el servicio"
else ko "(QEMU) «sincamara»: $(grep -E '^MCAMSRV|^Cámara: |^CAMARAD' "$s" | head -4 | cut -c1-200 | paste -sd '|')"; fi
en_orden e "sincamara"
para_grupos
echo "== CÁMARA: $BIEN bien, $MAL mal =="
[ "$MAL" = 0 ]
