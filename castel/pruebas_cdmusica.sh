# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_cdmusica.sh - la parte 62 (SOLO=08 SOLO08=cdmusica, el CD de música
# de verdad) de pruebas.sh, que lee este archivo («.»): la función
# parte_cdmusica, con los ayudantes de pruebas.sh (ok, ko, mira, miracap).
#
# QEMU no tiene CD de música: su lector IDE y AHCI solo sabe de CD de datos
# (la parte 36 prueba READ CD en crudo sobre uno de datos). Aquí el lector es
# tests/cdaudio/lector_usb.py: un lector de CD por USB (almacenamiento masivo,
# BOT) enchufado a QEMU por usbredir, con un CD de música de tonos generados
# (tests/cdaudio/haz_cd.py: tres pistas, un tono en cada canal), que contesta
# las órdenes de MMC como un lector de verdad (READ TOC, READ CD, READ(10) que
# falla en un sector de sonido...).
#
#  1. El núcleo lo ve como «un CD de música (3 pistas)»; READ TOC (las tres
#     pistas y el final) y READ CD: lo que llega es la imagen, octeto a octeto.
#  2. REPRODUCE /CD: espera el CD, dice lo que ve (las pistas, su duración, la
#     extracción digital) y lo toca por la tarjeta (HD Audio): lo grabado
#     (-audiodev wav) son los tonos de las tres pistas, en orden y con los
#     canales en su sitio (tests/cdaudio/mide_tono.py).
#  3. Un lector que no acepta READ CD con la clase CD-DA (--sin-cdda, 05/24):
#     cdrom.cas lo pide otra vez en crudo y suena igual.
#  4. En el escritorio: Mi equipo enseña «CD de música (3 pistas)» y dos clics
#     lo abren en el Reproductor, que suena.
#  5. (0.8.15) Dentro del CD, en Mi equipo: «Pista 01.cda»... con su duración
#     (nada de la carpeta de antes); Intro en una: el Reproductor, desde ella.

parte_cdmusica() {
echo "== (CD-MÚSICA) Hispa-Pentium: un CD de música de verdad (por USB, con usbredir): Mi equipo y el Reproductor =="
local Y=$P/cdmusica Q=$AQUI/../tests/cdaudio PL PID n s l S
mkdir -p $Y $G
rm -f $Y/*.log $Y/*.wav
export MTOOLS_SKIP_CHECK=1
python3 -I $Q/haz_cd.py $Y/TONOS.BIN || { ko "haz_cd.py no hace el CD de prueba"; return; }
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $Y/semilla.asm > /dev/null && nasm -f bin $Y/semilla.asm -o $Y/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for u in uordenes:ORDENES uequipo:EQUIPO; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${u%%:*}.cas -o $Y/${u%%:*}.asm > /dev/null && nasm -f bin $Y/${u%%:*}.asm -o $Y/${u##*:}.BIN || { ko "${u%%:*}.cas no compila"; return; }
done
bash $AQUI/nucleo32/reproductor/hacer.sh $Y/REPRODUC.BIN > $Y/hacer.txt 2>&1 || { ko "hacer.sh no hace REPRODUC.BIN: $(tail -n 2 $Y/hacer.txt)"; return; }
bash $AQUI/nucleo32/sonido/hacer.sh $Y > /dev/null 2>&1 || { ko "no se hace SONIDO.BIN"; return; }
# el lector, en un puerto libre (uno por vuelta)
lector() {   # lector [--sin-cdda]: en marcha, en $PL
  PL=$((20000 + RANDOM % 20000))
  python3 -I $Q/lector_usb.py $Y/TONOS.BIN --puerto $PL --registro $Y/lector.log "$@" > $Y/lector.err 2>&1 &
  PID=$!
  local i
  for i in $(seq 50); do grep -q "en 127.0.0.1:$PL" $Y/lector.log 2> /dev/null && return 0; sleep 0.1; done
  return 1
}
local USBCD
usbcd() { USBCD="-chardev socket,id=cdu,host=127.0.0.1,port=$PL -device qemu-xhci,id=u -device usb-redir,chardev=cdu,bus=u.0"; }
# ---- 1. el núcleo: lo que hay en el lector, la tabla y los sectores ----
: > $Y/lector.log
lector || { ko "lector_usb.py no arranca: $(cat $Y/lector.err)"; return; }
usbcd
MEMORIA=128 MODULOS=$Y/ORDENES.BIN,$Y/REPRODUC.BIN ARRANQUE=ordenes QEMU_MAS="$USBCD" \
  $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 5" "reproduce /pruebacd D: 0 3" ":pausa 2" > $Y/toc.sal 2>&1
kill $PID 2> /dev/null; wait $PID 2> /dev/null
tr -d '\r' < $Y/toc.sal > $Y/toc.txt
S=$Y/toc.txt
mira "el núcleo ve el lector por USB y dice que tiene un CD de música, con sus pistas" "^cd: D: el lector HISPA   CD MUSICA PRUEBA (USB)$" "^cd: D: un CD de música (3 pistas)\.$"
l=$(python3 -I -c "
import zlib
d = open('$Y/TONOS.BIN', 'rb').read()
print(' '.join('%08x' % (zlib.crc32(d[s * 2352 + 16:s * 2352 + 2064]) & 0xffffffff) for s in range(3)))")
s=$(grep "^PRUEBACD: sector" $Y/toc.txt | awk '{ print $5 }' | tr '\n' ' ' | sed 's/ $//')
if grep -q "^PRUEBACD: pista 1: lba 0, control 0$" $Y/toc.txt && grep -q "^PRUEBACD: pista 2: lba 600, control 0$" $Y/toc.txt && \
   grep -q "^PRUEBACD: pista 3: lba 1050, control 0$" $Y/toc.txt && grep -q "^PRUEBACD: pista 170: lba 1425," $Y/toc.txt && [ "$s" = "$l" ]; then
  ok "READ TOC (tres pistas de sonido y el final en el 1425) y READ CD: los sectores son los de la imagen"
else ko "la tabla o los sectores: «$s» (se esperaba «$l»): $(grep PRUEBACD $Y/toc.txt | head -4 | tr '\n' ' ')"; fi
# ---- 2. REPRODUCE /CD por la tarjeta ----
for v in "normal::READ CD lba=[0-9]* n=1 clase=1 campos=10" "sin-cdda:--sin-cdda:CHECK CONDITION 5/24/00"; do
  n=${v%%:*}; s=${v#*:}; s=${s%%:*}; l=${v#*:*:}
  : > $Y/lector.log
  # shellcheck disable=SC2086
  lector $s || { ko "lector_usb.py $s no arranca"; continue; }
  usbcd
  MEMORIA=128 MODULOS=$Y/ORDENES.BIN,$Y/SONIDO.BIN,$Y/REPRODUC.BIN ARRANQUE=ordenes \
    QEMU_MAS="-audiodev wav,id=snd0,path=$Y/$n.wav,out.frequency=48000 -device intel-hda -device hda-duplex,audiodev=snd0 $USBCD" \
    $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 6" "reproduce /cd /volumen 100" ":pausa 45" > $Y/$n.sal 2>&1
  kill $PID 2> /dev/null; wait $PID 2> /dev/null
  tr -d '\r' < $Y/$n.sal > $Y/$n.txt
  cp $Y/lector.log $Y/lector_$n.log
  if [ $n = normal ]; then
    S=$Y/$n.txt
    mira "REPRODUCE /CD dice lo que ve: las pistas con su duración y que la extracción digital va" "^CD de música en D: 3 pistas$" \
      "^  pista  1: desde el sector      0,  0:08 (de sonido)$" "^  pista  3: desde el sector   1050,  0:05 (de sonido)$" \
      "^Extracción digital (READ CD, 2352 octetos por sector): BIEN" "^Tarjeta de sonido (SONIDO.BIN): a 48000 Hz"
  fi
  # (lo de antes de mirar el CD, READ lba=17 al enchufarlo, no es del sonido)
  if grep -q "$l" $Y/lector.log && ! sed -n '/READ TOC/,$p' $Y/lector.log | grep -q "READ lba="; then
    ok "$n: el sonido, con READ CD ($(grep -m1 -o "$l" $Y/lector.log)$([ $n = sin-cdda ] && echo "; y luego, en crudo: $(grep -c 'clase=0 campos=F8' $Y/lector.log) sectores"))"
  else ko "$n: lo pedido al lector: $(grep "READ" $Y/lector.log | head -3 | tr '\n' ' ')"; fi
  s=$(python3 -I $Q/mide_tono.py $Y/$n.wav 440:660 523:784 880:1320 2>&1)
  case "$s" in BIEN*) ok "$n: suena por la tarjeta (HD Audio): las tres pistas, en orden y con los canales en su sitio ($s)" ;; *) ko "$n: lo grabado: $s" ;; esac
done
# ---- 3. en el escritorio: Mi equipo y dos clics ----
: > $Y/lector.log
lector || { ko "lector_usb.py no arranca"; return; }
usbcd
CAPTURAS=$G MEMORIA=256 MODULOS=$Y/ORDENES.BIN,$Y/EQUIPO.BIN,$Y/SONIDO.BIN,$Y/REPRODUC.BIN ARRANQUE=escritorio \
  QEMU_MAS="-audiodev wav,id=snd0,path=$Y/escritorio.wav,out.frequency=48000 -device intel-hda -device hda-duplex,audiodev=snd0 $USBCD" \
  $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 6" ":doble 62 30" ":pausa 4" ":captura cdm_equipo" ":doble 560 162" ":pausa 10" ":captura cdm_repro0" ":pausa 6" ":captura cdm_repro" ":pausa 6" ":captura cdm_repro2" ":pausa 12" > $Y/escritorio.sal 2>&1
kill $PID 2> /dev/null; wait $PID 2> /dev/null
# (QEMU pone su lector IDE, C:, sin disco: el CD de música, D:, es el segundo)
miracap "Mi equipo enseña el CD de música con sus pistas" cdm_equipo negrita 210 130 790 300 "CD de música (D:)" texto 210 130 790 300 "CD de música (3 pistas)"
# (0.8.15) el Reproductor abierto con la pista: su ventana se llama
# «Reproductor - Pista N» (la que suena: según lo deprisa que vaya el
# anfitrión, la 1, la 2 o la 3; vale cualquiera de las tres capturas) y dice
# por el puerto serie que tiene las tres. (La lista no se puede mirar en la
# captura: el Reproductor pinta con sus letras DejaVu de 12, que
# mira_captura.py no conoce; antes se buscaban con la letra del sistema y no
# casaba nunca)
cdm_tres() {
  local c n
  tr -d '\r' < $Y/escritorio.sal | grep -q "^reproductor: ventana [0-9]*x[0-9]*; 3 canciones" || { echo "el Reproductor no dice «3 canciones»" > $G/cap.txt; return 1; }
  for c in cdm_repro0 cdm_repro cdm_repro2; do
    [ -f $G/$c.ppm ] || continue
    for n in 1 2 3; do cap $G/$c.ppm negrita 20 25 400 60 "Reproductor - Pista $n" && return 0; done
  done
  return 1
}
if cdm_tres; then ok "dos clics en él lo abren en el Reproductor, con las tres pistas («Reproductor - Pista N» y «3 canciones»)"
else ko "dos clics en él lo abren en el Reproductor, con las tres pistas:"; sed 's/^/        /' $G/cap.txt | head -6; fi
s=$(python3 -I $Q/mide_tono.py $Y/escritorio.wav 440:660 523:784 880:1320 2>&1)
case "$s" in BIEN*) ok "y suena: las tres pistas ($s)" ;; *) ko "el escritorio: lo grabado: $s" ;; esac
# ---- 4. (0.8.15) Mi equipo, dentro del CD de música: sus pistas, como archivos ----
# (el ASUS, 28/11: al ir al CD de música no pasaba nada y se quedaban los
# archivos de la carpeta de antes). Primero una carpeta con archivos (M:, la de los módulos),
# luego D: por la dirección (Ctrl+L): las pistas «Pista 01.cda»... con su
# duración, nada de lo de antes; y Intro en la segunda: el Reproductor, desde ella
: > $Y/lector.log
lector || { ko "lector_usb.py no arranca"; return; }
usbcd
CAPTURAS=$G MEMORIA=256 MODULOS=$Y/ORDENES.BIN,$Y/EQUIPO.BIN,$Y/SONIDO.BIN,$Y/REPRODUC.BIN ARRANQUE=escritorio \
  QEMU_MAS="-audiodev wav,id=snd0,path=$Y/pista.wav,out.frequency=48000 -device intel-hda -device hda-duplex,audiodev=snd0 $USBCD" \
  $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 6" ":doble 62 30" ":pausa 4" ":tecla ctrl-l" ":escribe m:" ":tecla ret" ":pausa 3" ":captura cdm_m" \
  ":tecla ctrl-l" ":escribe d:" ":tecla ret" ":pausa 3" ":captura cdm_pistas" ":tecla right" ":tecla ret" ":pausa 9" ":captura cdm_desde" ":pausa 12" > $Y/pistas.sal 2>&1
kill $PID 2> /dev/null; wait $PID 2> /dev/null
miracap "Mi equipo, en D: (el CD de música): sus pistas como archivos, con la duración de cada una" cdm_pistas \
  texto 200 60 790 540 "Pista 01.cda" texto 200 60 790 540 "Pista 02.cda" texto 200 60 790 540 "Pista 03.cda" texto 200 60 790 540 "0:08" texto 200 60 790 540 "0:05"
miracap "antes, M: (los módulos), con sus archivos" cdm_m texto 200 60 790 540 "EQUIPO.BIN" texto 200 60 790 540 "SONIDO.BIN"
miracap "y en D:, nada de lo que se veía antes (M:, con EQUIPO.BIN y SONIDO.BIN)" cdm_pistas notexto 200 60 790 540 "SONIDO.BIN" notexto 200 60 790 540 "EQUIPO.BIN"
s=$(python3 -I $Q/mide_tono.py $Y/pista.wav 523:784 880:1320 2>&1)
l=$(python3 -I $Q/mide_tono.py $Y/pista.wav 440:660 2>&1)
case "$s" in
  BIEN*) case "$l" in BIEN*) ko "Intro en la pista 2: suena también la 1 ($l)" ;; *) ok "Intro en «Pista 02.cda»: el Reproductor toca el CD desde la pista 2 (la 1 no suena: $s)" ;; esac ;;
  *) ko "Intro en la pista 2: lo grabado: $s" ;;
esac
}

# ---------------------------------------------------------------------------
# (COPIAR-CD) la parte 62 bis (SOLO=08 SOLO08=copiarcd): «Copiar el CD» del
# Reproductor (copiar.c, docs/MULTIMEDIA.md), con el mismo lector de CD por
# USB (lector_usb.py) y un CD de tonos de 45 s (20 + 15 + 10). Lo copiado
# queda en el disco C: (una imagen FAT32 con ESCRIBE=1), se saca con mtools y
# lo mira tests/cdaudio/mira_copia.py: decodificado con nuestros
# decodificadores (el Reproductor del anfitrión, el mismo C) y con ffmpeg (si
# está), frente a lo que hay en la imagen del CD.
#  1. FLAC, con CD-Text en el disco y dos rayones que se arreglan releyendo:
#     idéntico bit a bit; los nombres y las etiquetas, los del CD-Text.
#  2. FLAC con «lectura segura» y ruido que el lector no dice: se ve al leer
#     dos veces y se arregla: idéntico.
#  3. MP3 (LAME, VBR V2, lo de por omisión) con los nombres de gnudb.org (uno
#     de mentira, tests/cdaudio/cddb_falso.py, por la red de QEMU: guestfwd a
#     10.0.2.100:8880): la SNR, la duración exacta, las etiquetas.
#  4. OGG Vorbis (calidad 6) y MP3 con shine (192): la SNR.
#  5. En el escritorio: la pestaña «Copiar el CD» (Tab), Intro, y las capturas
#     (antes, copiando y al acabar).
# Lo que tarda cada codificador en QEMU (sin KVM; con COPIARCD_KVM=1, con KVM:
# para medir) sale en las líneas «velocidad».
parte_copiarcd() {
echo "== (COPIAR-CD) Hispa-Pentium: «Copiar el CD» del Reproductor (MP3, FLAC, OGG; CD-Text, gnudb, lectura fiable) =="
local Y=$P/copiarcd Q=$AQUI/../tests/cdaudio PL PID s l S v n REPRO M TIT ACEL=
mkdir -p "${Y:?}" $G
rm -rf "${Y:?}"/m_* "${Y:?}"/*.log
export MTOOLS_SKIP_CHECK=1
[ -n "${COPIARCD_KVM:-}" ] && ACEL="-accel kvm"
python3 -I $Q/haz_cd.py $Y/TONOS.BIN 20 15 10 || { ko "haz_cd.py no hace el CD de prueba"; return; }
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $Y/semilla.asm > /dev/null && nasm -f bin $Y/semilla.asm -o $Y/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for u in uordenes:ORDENES uequipo:EQUIPO; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${u%%:*}.cas -o $Y/${u%%:*}.asm > /dev/null && nasm -f bin $Y/${u%%:*}.asm -o $Y/${u##*:}.BIN || { ko "${u%%:*}.cas no compila"; return; }
done
bash $AQUI/nucleo32/reproductor/hacer.sh $Y/REPRODUC.BIN > $Y/hacer.txt 2>&1 || { ko "hacer.sh no hace REPRODUC.BIN: $(tail -n 2 $Y/hacer.txt)"; return; }
REPRO=$Y/repro
bash $AQUI/nucleo32/reproductor/anfitrion.sh $REPRO > $Y/anfitrion.txt 2>&1 || { ko "anfitrion.sh no hace el Reproductor del anfitrión: $(tail -n 2 $Y/anfitrion.txt)"; return; }
bash $AQUI/nucleo32/sonido/hacer.sh $Y > /dev/null 2>&1 || { ko "no se hace SONIDO.BIN"; return; }
TIT="La primera|Segunda canción|Ñandú final"
# el lector (en un puerto libre), en su propio grupo de procesos: se para con kill -- -PGID
cc_lector() {
  PL=$((20000 + RANDOM % 20000))
  : > $Y/lector.log
  setsid python3 -I $Q/lector_usb.py $Y/TONOS.BIN --puerto $PL --registro $Y/lector.log "$@" > $Y/lector.err 2>&1 &
  PID=$!
  local i
  for i in $(seq 50); do grep -q "en 127.0.0.1:$PL" $Y/lector.log 2> /dev/null && return 0; sleep 0.1; done
  return 1
}
cc_para() {
  [ -n "${PID:-}" ] && [ "$PID" -gt 1 ] && { kill -- -$PID 2> /dev/null || kill $PID 2> /dev/null; }
  wait $PID 2> /dev/null
  PID=
}
local USBCD
cc_usbcd() { USBCD="-chardev socket,id=cdu,host=127.0.0.1,port=$PL -device qemu-xhci,id=u -device usb-redir,chardev=cdu,bus=u.0"; }
# (el disco es la unidad del sistema, C:: REPRODUCE busca ahí \REPRODUC.BIN)
cc_disco() {
  rm -f "${Y:?}/d.img"
  $AQUI/nucleo32/disco.sh $Y/d.img 32 red > $Y/disco.txt 2>&1 && mcopy -o -i $Y/d.img $Y/REPRODUC.BIN :: > /dev/null 2>&1 \
    || { ko "no se hace el disco de prueba: $(tail -n 2 $Y/disco.txt)"; return 1; }
}
cc_saca() { rm -rf "${Y:?}/${1:?}"; mkdir -p "$Y/$1"; mcopy -s -n -i $Y/d.img ::MUSICA "$Y/$1/" > /dev/null 2>&1; }
cc_copia() {   # cc_copia NOMBRE «orden REPRODUCE» [más para QEMU]: lo que dice, en $Y/NOMBRE.txt
  local nom=$1 ord=$2 mas=${3:-}
  ESCRIBE=1 DISCO=$Y/d.img MEMORIA=128 MODULOS=$Y/ORDENES.BIN,$Y/REPRODUC.BIN ARRANQUE=ordenes QEMU_MAS="$ACEL $USBCD $mas" \
    $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 5" "$ord" ":hasta 900 1 veces lo que dura" ":pausa 2" > $Y/$nom.sal 2>&1
  tr -d '\r' < $Y/$nom.sal > $Y/$nom.txt
}
cc_velocidad() {   # lo que dice el resumen: lo que tarda todo y el codificador solo
  local t c
  t=$(grep -o "COPIAR: hecho\. .*veces lo que dura)" $Y/$1.txt | head -1 | sed 's/.*(\([0-9,]*\) veces.*/\1/')
  c=$(grep -o "el codificador solo: [0-9,]* veces" $Y/$1.txt | head -1 | grep -o "[0-9,]*")
  echo "todo, $t veces lo que dura; el codificador solo, $c"
}
# (la carpeta del disco, con su nombre largo: desde la 0.8.18 el FAT crea nombres largos y ya no hay 8+3 de reserva)
cc_carpeta() { find "$Y/$1" -mindepth 2 -maxdepth 3 -type d -name "$2" | head -1; }
# ---- 1. FLAC, CD-Text y rayones ----
cc_disco || return
cc_lector --cdtext "Tonos de prueba|Orquesta Hispa|$TIT" --rayas "30:2,1700:1" || { ko "lector_usb.py no arranca: $(cat $Y/lector.err)"; return; }
cc_usbcd
cc_copia flac "reproduce /copiar /formato flac /destino c:\\musica /sinred"
cc_para
S=$Y/flac.txt
mira "REPRODUCE /COPIAR: los nombres del CD-Text y las tres pistas, en FLAC" "Nombres: del CD-Text" "^Disco: Orquesta Hispa / Tonos de prueba$" \
  "^  \[X\] 01  00:20  La primera$" "^  \[X\] 03  00:10  Ñandú final$" "^Formato: FLAC nivel 5 (sin pérdida)$" "COPIAR: hecho\."
if grep -q "RAYA en 30" $Y/lector.log && grep -q "COPIAR: hecho.*sectores releídos [1-9][0-9]*, dudosos [1-9][0-9]*, sin arreglo 0" $Y/flac.txt; then
  ok "los rayones (el lector falla en los sectores 30 y 1700): se releen de uno en uno y se arreglan ($(grep -o 'sectores releídos.*' $Y/flac.txt | head -1))"
else ko "los rayones: $(grep -o 'COPIAR: .*' $Y/flac.txt | head -1)"; fi
cc_saca m_flac
M=$(cc_carpeta m_flac "Tonos de prueba")
s=$(python3 -I $Q/mira_copia.py $Y/TONOS.BIN $Y/TONOS.TOC "$M" --repro $REPRO --titulos "$TIT" --artista "Orquesta Hispa" --disco "Tonos de prueba" 2>&1)
echo "$s" > $Y/mira_flac.txt
n=$(echo "$s" | grep -c "^pista [123] \(propio\|ffmpeg\): idéntico$")
l=$(echo "$s" | grep -c "^etiquetas [123] .*BIEN$")
if [ -n "$M" ] && [ "$n" -ge 3 ] && [ "$l" -ge 3 ] && ! echo "$s" | grep -q "DISTINTO\|NO ESTÁ\|MAL" \
   && [ -f "$M/01 - La primera.flac" ] && [ -f "$M/03 - Ñandú final.flac" ] && [ -f "$M/Tonos de prueba.m3u" ]; then
  ok "en C:\\MUSICA\\$(basename "$(dirname "$M")")\\$(basename "$M"), $(ls "$M" | head -3 | tr '\n' ' '): decodificadas, idénticas al CD bit a bit ($n comprobaciones: nuestro decodificador$(command -v ffmpeg > /dev/null && echo ' y ffmpeg')) y con sus etiquetas"
else ko "lo copiado en FLAC: $(echo "$s" | grep -v archivo | head -6 | tr '\n' ' ')"; fi
ok "velocidad, FLAC nivel 5 en QEMU$([ -n "$ACEL" ] && echo ' (KVM)'): $(cc_velocidad flac)"
# ---- 2. FLAC con lectura segura y ruido ----
cc_disco || return
cc_lector --ruido "100:1,1300:2" || { ko "lector_usb.py no arranca"; return; }
cc_usbcd
cc_copia segura "reproduce /copiar /formato flac /segura /destino c:\\musica /sinred"
cc_para
cc_saca m_segura
M=$(cc_carpeta m_segura "CD *")
s=$(python3 -I $Q/mira_copia.py $Y/TONOS.BIN $Y/TONOS.TOC "$M" --repro $REPRO 2>&1)
echo "$s" > $Y/mira_segura.txt
n=$(echo "$s" | grep -c "^pista [123] propio: idéntico$")
if grep -q "RUIDO en 100" $Y/lector.log && grep -q "COPIAR: hecho.*dudosos [1-9][0-9]*, sin arreglo 0" $Y/segura.txt && [ "$n" -ge 3 ]; then
  ok "lectura segura: el ruido que el lector no dice (sectores 100 y 1300) se ve al leer dos veces y se arregla: idéntico ($(grep -o 'dudosos [0-9]*' $Y/segura.txt | head -1)); sin nombres: $(basename "$(dirname "$M")")\\$(basename "$M")"
else ko "lectura segura: $(grep -o 'COPIAR: .*' $Y/segura.txt | head -1); $(echo "$s" | grep -v archivo | head -3 | tr '\n' ' ')"; fi
ok "velocidad, FLAC con lectura segura: $(cc_velocidad segura)"
# ---- 3. MP3 (LAME) con los nombres de gnudb (el de mentira, por la red de QEMU) ----
cc_disco || return
cc_lector || { ko "lector_usb.py no arranca"; return; }
cc_usbcd
printf '#!/bin/sh\nexec python3 -I %s/cddb_falso.py --stdio --registro %s/cddb.log --disco "Banda de Pruebas / Los Tonos|2026|Electronica|Cuatrocientos cuarenta|Do mayor|La aguda"\n' "$Q" "$Y" > $Y/cddb.sh
chmod +x $Y/cddb.sh
cc_copia mp3 "reproduce /copiar /destino c:\\musica /cddb 10.0.2.100:8880" "-nic user,model=e1000,guestfwd=tcp:10.0.2.100:8880-cmd:$Y/cddb.sh"
cc_para
S=$Y/mp3.txt
mira "con red: los nombres de gnudb.org (CDDBP: hello, proto 6, query y read)" "Nombres: de gnudb.org" "^Disco: Banda de Pruebas / Los Tonos (2026)$" \
  "^  \[X\] 02  00:15  Do mayor$" "^Formato: MP3 VBR V2 (LAME)$" "COPIAR: hecho\."
if grep -q "discid bien" $Y/cddb.log 2> /dev/null; then ok "el identificador del disco que manda (el de FreeDB) es el que calcula el servidor ($(grep -o 'discid bien ([0-9a-f]*' $Y/cddb.log | head -1 | cut -d'(' -f2))"
else ko "el identificador del disco: $(grep discid $Y/cddb.log 2> /dev/null | head -1)"; fi
cc_saca m_mp3
M=$(cc_carpeta m_mp3 "Los Tonos")
s=$(python3 -I $Q/mira_copia.py $Y/TONOS.BIN $Y/TONOS.TOC "$M" --repro $REPRO --titulos "Cuatrocientos cuarenta|Do mayor|La aguda" --artista "Banda de Pruebas" --disco "Los Tonos" 2>&1)
echo "$s" > $Y/mira_mp3.txt
v=$(echo "$s" | grep "^pista [123] \(propio\|ffmpeg\): snr=" | awk '{ split($4, a, "="); if (min == "" || a[2] + 0 < min + 0) min = a[2] } END { print min }')
l=$(echo "$s" | grep "^pista [123] \(propio\|ffmpeg\): snr=" | grep -vc "dur=+0ms")
if [ -n "$v" ] && awk "BEGIN { exit !($v >= 30) }" && [ "$l" = 0 ] && [ "$(echo "$s" | grep -c '^etiquetas [123] .*BIEN$')" -ge 3 ]; then
  ok "MP3 (LAME VBR V2): decodificado (nuestro decodificador$(command -v ffmpeg > /dev/null && echo ' y ffmpeg')), la SNR más baja $v dB, la duración exacta (la cabecera de LAME) y las etiquetas ID3v2.3"
else ko "MP3: SNR «$v»; $(echo "$s" | grep -v archivo | head -6 | tr '\n' ' ')"; fi
ok "velocidad, MP3 LAME VBR V2: $(cc_velocidad mp3)"
# ---- 4. OGG Vorbis y shine ----
for v in "ogg:/formato ogg:OGG Vorbis calidad 6:20" "shine:/motor shine:MP3 192 kbps (shine):10"; do
  n=${v%%:*}; l=${v#*:}; l=${l%%:*}; s=${v#*:*:}; s=${s%%:*}; S=${v##*:}
  cc_disco || return
  cc_lector || { ko "lector_usb.py no arranca"; return; }
  cc_usbcd
  cc_copia $n "reproduce /copiar $l /destino c:\\musica /sinred"
  cc_para
  cc_saca m_$n
  M=$(cc_carpeta m_$n "CD *")
  l=$(python3 -I $Q/mira_copia.py $Y/TONOS.BIN $Y/TONOS.TOC "$M" --repro $REPRO --pistas 1,3 2>&1)
  echo "$l" > $Y/mira_$n.txt
  M=$(echo "$l" | grep "^pista [13] \(propio\|ffmpeg\): snr=" | awk '{ split($4, a, "="); if (min == "" || a[2] + 0 < min + 0) min = a[2] } END { print min }')
  if grep -q "^Formato: $s" $Y/$n.txt && [ -n "$M" ] && awk "BEGIN { exit !($M >= $S) }"; then
    ok "$s: decodificado, la SNR más baja $M dB (se pide $S); velocidad: $(cc_velocidad $n)"
  else ko "$s: SNR «$M»; $(grep -o 'COPIAR: .*' $Y/$n.txt | head -1); $(echo "$l" | grep -v archivo | head -3 | tr '\n' ' ')"; fi
done
# ---- 4 bis. lo que cuesta, en un Atom de QEMU (como la parte 36: -cpu n270
# -icount shift=0, mil millones de instrucciones por segundo; el tiempo del
# invitado es el de esas instrucciones): la pista 1 (20 s) con cada formato ----
# (con COPIARCD_KVM, no: es para medir con KVM; esto ya lo mide la vuelta sin él)
[ -z "$ACEL" ] && for v in "flac:/formato flac" "mp3:/formato mp3" "mp3_320:/formato mp3 /calidad 320" "shine:/motor shine" "ogg:/formato ogg"; do
  n=${v%%:*}; l=${v#*:}
  cc_disco || return
  cc_lector || { ko "lector_usb.py no arranca"; return; }
  cc_usbcd
  ESCRIBE=1 DISCO=$Y/d.img MEMORIA=128 MODULOS=$Y/ORDENES.BIN,$Y/REPRODUC.BIN ARRANQUE=ordenes QEMU_MAS="-cpu n270 -icount shift=0,sleep=off $USBCD" \
    $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":hasta 600 1 Escriba AYUDA" ":pausa 3" "reproduce /copiar $l /pistas 1 /destino c:\\musica /sinred" ":hasta 1500 1 veces lo que dura" ":pausa 2" > $Y/atom_$n.sal 2>&1
  cc_para
  tr -d '\r' < $Y/atom_$n.sal > $Y/atom_$n.txt
  if grep -q "COPIAR: hecho" $Y/atom_$n.txt; then
    ok "en un Atom N270 de QEMU (mil millones de instrucciones por segundo), $(grep -o '^Formato: .*' $Y/atom_$n.txt | head -1 | sed 's/^Formato: //'): $(cc_velocidad atom_$n) ($(grep -o 'leer [0-9]* ms, codificar [0-9]* ms, escribir [0-9]* ms' $Y/atom_$n.txt | head -1))"
  else ko "en el Atom de QEMU, $n: $(grep -o 'COPIAR: .*' $Y/atom_$n.txt | head -1)"; fi
done
# ---- 5. en el escritorio: la pestaña «Copiar el CD» ----
# (con el disco C:, Mi equipo enseña C:, D: —el lector IDE de QEMU, sin disco—,
# el CD de música, E:, en (310, 216), y M:)
cc_disco || return
cc_lector --cdtext "Tonos de prueba|Orquesta Hispa|$TIT" || { ko "lector_usb.py no arranca"; return; }
cc_usbcd
CAPTURAS=$G ESCRIBE=1 DISCO=$Y/d.img MEMORIA=256 MODULOS=$Y/ORDENES.BIN,$Y/EQUIPO.BIN,$Y/SONIDO.BIN,$Y/REPRODUC.BIN ARRANQUE=escritorio \
  QEMU_MAS="$ACEL -audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0 $USBCD" \
  $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 6" ":doble 62 30" ":pausa 4" ":doble 310 216" ":pausa 10" \
  ":tecla tab" ":tecla tab" ":tecla tab" ":tecla tab" ":pausa 6" ":captura cop_lista" ":tecla ret" ":pausa 3" ":captura cop_copiando" \
  ":hasta 600 1 copiar: acabado" ":pausa 2" ":captura cop_hecho" > $Y/escritorio.sal 2>&1
cc_para
tr -d '\r' < $Y/escritorio.sal > $Y/escritorio.txt
n=$(mdir -/ -b -i $Y/d.img ::MUSICA 2> /dev/null | grep -ci "\.mp3$")   # (mdir -b: los nombres largos; «Música» lleva el corto MUSICA)
# (sin carpeta de música en el disco: «C:\Música», con su nombre largo, y dentro Artista\Disco\NN - Título.mp3)
mdir -i $Y/d.img "::Música/Orquesta Hispa/Tonos de prueba" > $Y/escritorio_mdir.txt 2>&1
grep -q "02 - Segunda canción\.mp3$" $Y/escritorio_mdir.txt || n="$n (sin «Música\\Orquesta Hispa\\Tonos de prueba\\02 - Segunda canción.mp3»)"
# (con COPIARCD_CAPTURAS=carpeta, las capturas se guardan también allí: las de $G se van con la carpeta de la prueba)
[ -n "${COPIARCD_CAPTURAS:-}" ] && mkdir -p "$COPIARCD_CAPTURAS" && cp $G/cop_*.ppm "$COPIARCD_CAPTURAS"/ 2> /dev/null
if grep -q "copiar: empieza (3 pistas marcadas" $Y/escritorio.txt && grep -q "copiar: acabado" $Y/escritorio.txt && [ "$n" = 3 ]; then
  ok "en la ventana: Tab hasta «Copiar el CD», Intro: copia las tres (MP3) en \\Música\\Orquesta Hispa\\Tonos de prueba, «01 - La primera.mp3»... (capturas cop_lista, cop_copiando y cop_hecho)"
else ko "en la ventana: $(grep 'copiar:' $Y/escritorio.txt | head -3 | tr '\n' ' '); $n MP3 en el disco"; fi
}
