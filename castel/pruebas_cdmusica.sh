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
