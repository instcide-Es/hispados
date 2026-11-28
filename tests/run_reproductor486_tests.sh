#!/bin/bash
# Prueba del Reproductor de Hispa-486 (docs/486/REPRODUCTOR.md): REPRODUC.EXE,
# el MISMO código del Reproductor de Hispa-Pentium (castel/nucleo32/
# reproductor) con la capa de Win32 (so_w32.c), dentro de Hispa Ventanas, en
# un 486 de QEMU con la AC'97 (o CARD=hda|sb16):
#  A. la lista que deja el Reproductor de Hispa-Pentium (C:\MUSICA\LISTA.M3U:
#     rutas relativas con «\», en UTF-8, con un nombre con eñe, MAÑANA.WAV, que
#     en el disco va en la página 437) se abre: las tres canciones en la
#     ventana; con el espacio suena entera: el la (440 Hz, WAV), el mi
#     (660 Hz, MP3) y el do (523 Hz, el de la eñe), en ese orden (QEMU graba
#     lo que sale por la tarjeta y aquí se mide el tono de cada trozo);
#  B. al cerrar, el Reproductor guarda su lista (LISTA.M3U de su carpeta) y
#     sus ajustes (REPRODUC.INI) en el formato de Hispa-Pentium: la lista se
#     lee con la lectura de listas del Reproductor (el programa del anfitrión,
#     anfitrion.sh: el mismo lista.c que Hispa-Pentium) y da las mismas tres
#     canciones;
#  C. el CD de música: CDSIMW.COM (tests/progs/cdsimw.asm) contesta la
#     interfaz de MSCDEX (INT 2Fh 1500h, 150Bh y 1510h: el disco, las pistas y
#     READ LONG en crudo) con una imagen de tres pistas de tonos (330, 550 y
#     880 Hz) como la unidad R:; KERNEL32 la da como \\.\R: (DeviceIoControl:
#     IOCTL_CDROM_READ_TOC e IOCTL_CDROM_RAW_READ) y el Reproductor la abre
#     («REPRODUC R:»): las tres pistas en la lista y sus tonos, en orden;
#  E. el CD de sonido de WINMM (MCI «cdaudio», el de los juegos): MCICD.EXE
#     (tests/progs/mcicd.c) abre el CD de CDSIMW, pregunta las pistas y lo que
#     mide la 2 y la toca entera (de 2 a 3): suena la de 550 Hz;
#  D. lo que cuesta: REPRODUC /MIDE con LARGO.MP3 (30 s), lo que dice en su
#     SALIDA.TXT (se mira que lo diga; la cuenta para un 486 de verdad, en
#     docs/486/REPRODUCTOR.md).
# (GUARDAR=carpeta deja las capturas y lo grabado.)
# Hispa-486 Reproductor test (Win32 port of the Hispa-Pentium player).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
make -s build/MSVCRT.DLL build/HW32.COM build/WINMM.DLL build/CDSIMW.COM build/MCICD.EXE > /dev/null 2>&1 || {
  echo "== Hispa-486: el Reproductor: sin gcc de 32 bits, se salta =="; exit 0; }
castel/nucleo32/reproductor/hacer_w32.sh build/REPRODUC.EXE > /dev/null || { echo "  FAIL hacer_w32.sh"; exit 1; }
command -v ffmpeg > /dev/null || { echo "== Hispa-486: el Reproductor: sin ffmpeg (para hacer el MP3), se salta =="; exit 0; }
. tests/tools/win32_ventanas.sh
CARD=${CARD:-ac97}
case $CARD in
  ac97) DEV="-device AC97,audiodev=snd0"; NAME="Intel AC'97" ;;
  hda)  DEV="-device intel-hda -device hda-micro,audiodev=snd0"; NAME="Intel HD Audio" ;;
  sb16) DEV="-device sb16,audiodev=snd0"; NAME="Sound Blaster 16" ;;
esac
echo "== Hispa-486: el Reproductor (el de Hispa-Pentium como programa Win32; $NAME) =="
export MTOOLS_SKIP_CHECK=1
printf 'DEFAULT_CODEPAGE=437\n' > $T/mtoolsrc
export MTOOLSRC=$T/mtoolsrc
M=$T/medios
python3 -I tests/tools/repro486_medios.py $M > /dev/null || { ko "repro486_medios.py"; fin; }
# (el programa no cabe en el disquete: va al disco duro)
imagen CDSIMW.COM
for f in WINMM.DLL CDSIMW.COM; do mcopy -o -i $T/f.img $B/$f ::HISPADOS/$f || ko "no cabe $f en el disquete"; done
# el disco duro (C:): el programa en \REPRO y la música en \MUSICA
dd if=/dev/zero of=$T/c.img bs=1M count=64 2> /dev/null
echo 'start=2048, type=6' | /usr/sbin/sfdisk -q $T/c.img
mkfs.fat -F 16 -n MUSICA --offset 2048 $T/c.img $(( (64 * 2048 - 2048) / 2 )) > /dev/null 2>&1
C="$T/c.img@@1M"
mmd -i $C ::REPRO ::MUSICA ::CD
mcopy -i $C $B/REPRODUC.EXE ::REPRO/REPRODUC.EXE
mcopy -i $C $B/MCICD.EXE ::REPRO/MCICD.EXE
for f in TONO440.WAV TONO660.MP3 LISTA.M3U LARGO.MP3; do mcopy -i $C $M/$f ::MUSICA/$f; done
mcopy -i $C $M/MANANA.WAV "::MUSICA/MAÑANA.WAV"
mcopy -i $C $M/CD.BIN ::CD/CD.BIN
tr ',' ' ' < $M/CD.TOC > $T/cdtoc.txt
mcopy -i $C $T/cdtoc.txt ::CD/CD.TOC
# los accesos: el Reproductor con la lista de Hispa-Pentium, con el CD y con /MIDE
printf '%s\r\n' '[Centro]' 'Ventana=36,52,452,190' 'Activo=0' 'SinRepetidos=1' 'TareasPrincipal=1' \
  '[Grupo]' 'Nombre=Win32' 'Ventana=60,330,600,200' 'Estado=1' \
  '[Acceso]' 'Nombre=Lista' 'Icono=4' 'Programa=C:\REPRO\REPRODUC.EXE' 'Parametros=C:\MUSICA\LISTA.M3U' \
  '[Acceso]' 'Nombre=CD' 'Icono=4' 'Programa=C:\REPRO\REPRODUC.EXE' 'Parametros=R:' \
  '[Acceso]' 'Nombre=Mide' 'Icono=4' 'Programa=C:\REPRO\REPRODUC.EXE' 'Parametros=/MIDE C:\MUSICA\LARGO.MP3' \
  '[Acceso]' 'Nombre=MCI' 'Icono=4' 'Programa=C:\REPRO\MCICD.EXE' \
  | iconv -f UTF-8 -t CP437 > $T/CENTRO.INI
mcopy -o -i $T/f.img $T/CENTRO.INI ::HISPADOS/CENTRO.INI
CHK="python3 -I tests/tools/ventanas_check.py"
hasta() {
  local nom=$1 fin=$(( SECONDS + $2 )); shift 2
  while :; do
    printf 'screendump %s\n' "$T/$nom.ppm" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1
    sleep 0.5
    $CHK $T/$nom.ppm "$@" > /dev/null 2>&1 && return 0
    [ $SECONDS -ge $fin ] && return 1
  done
}
correr() {
  rm -f $T/mon $T/out.wav
  timeout ${TMAX:-400} qemu-system-i386 -cpu ${CPU:-486} ${QMAS:-} -vga std -global VGA.xres=800 -global VGA.yres=600 -display none \
    -serial stdio -monitor unix:$T/mon,server,nowait -parallel none -m 32 \
    -drive file=$T/f.img,format=raw,if=floppy,index=0 -drive file=$T/c.img,format=raw,if=ide,index=0 -boot a -no-reboot \
    -audiodev wav,id=snd0,path=$T/out.wav $DEV > $T/raw 2>&1
  tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 | grep -v '^audio:' > $T/log.txt
}
# con KVM, si lo hay (el procesador del anfitrión: el x87 de verdad, a su
# velocidad); si no, el 486 de QEMU (el x87 por programa: el MP3 no llega)
rapido() { if [ -w /dev/kvm ] && [ -z "${SIN_KVM:-}" ]; then CPU=host QMAS="-accel kvm" correr; else correr; fi; }
KVM=no; [ -w /dev/kvm ] && [ -z "${SIN_KVM:-}" ] && KVM=si
# abre el acceso de x,y (dos clics) y espera la ventana del Reproductor (su
# cabecera, azul oscuro, en 300,100); si no sale, otra vez (con KVM, a veces
# los dos clics se quedan en uno)
abre() { local k; for k in 1 2 3; do doble $1 $2; hasta ab$k 12 rgb 300 100 003067 cabecera && return 0; aparca; done; return 1; }
# los accesos del grupo (como en las otras pruebas: el primero en 125,408)
X1=125; X2=229; X3=333; X4=437; YA=408
# el registro del Reproductor (REGISTRO.TXT de su carpeta) de la última vez
registro() { mcopy -o -i $C ::REPRO/REPRODUC/REGISTRO.TXT $T/reg_$1.txt 2> /dev/null; iconv -f CP437 -t UTF-8 $T/reg_$1.txt 2> /dev/null | tr -d '\r' > $T/reg_$1.u8; }
# ---- A y B: la lista de Hispa-Pentium; suena entera (sola: es lo que se le
# pide); se cierra ----
{ sleep 6
  send 'A:\HISPADOS\HSPSND /VOL:100' 3
  send 'VENTANAS' 9
  abre $X1 $YA
  sleep 8; shot a2
  sleep 12; shot a3
  tecla alt-f4; sleep 4; shot a4
  mon quit; } | rapido
cp $T/out.wav $T/a.wav 2> /dev/null
registro a
echo "-- A: la lista de Hispa-Pentium, en la ventana, y lo que suena --"
grep -q '3 canciones' $T/reg_a.u8 && ok "la ventana, con las tres canciones: $(grep -m1 'ventana' $T/reg_a.u8)" || ko "la lista no se ha abierto: $(head -3 $T/reg_a.u8)"
if python3 -I tests/tools/tonos.py $T/a.wav 440 660 523; then ok "suena la lista entera, en orden: 440, 660 (el MP3) y 523 Hz (MAÑANA.WAV)"
elif [ $KVM = no ] && grep -q 'no llega a tocar MP3' $T/reg_a.u8; then ok "(sin KVM) el MP3 no llega en el 486 de QEMU, y lo dice"
else ko "lo que suena no es la lista"; fi
echo "-- B: lo que guarda (LISTA.M3U y REPRODUC.INI), en el formato de Hispa-Pentium --"
mcopy -o -i $C ::REPRO/REPRODUC/LISTA.M3U $T/guardada.m3u 2> /dev/null && ok "ha guardado su lista" || ko "no ha guardado LISTA.M3U"
mcopy -o -i $C ::REPRO/REPRODUC/REPRODUC.INI $T/ajustes.ini 2> /dev/null && ok "ha guardado sus ajustes (REPRODUC.INI)" || ko "no ha guardado REPRODUC.INI"
if [ -f $T/guardada.m3u ]; then
  head -c 9 $T/guardada.m3u | grep -q '^#EXTM3U' && ok "la lista empieza con #EXTM3U" || ko "la lista no es una .M3U"
  grep -q $'\r$' $T/guardada.m3u && ok "renglones con CR LF" || ko "sin CR LF"
  grep -q 'MAÑANA.WAV' $T/guardada.m3u && ok "el nombre con eñe, en UTF-8 (como en Hispa-Pentium)" || ko "el nombre con eñe no está en UTF-8"
  grep -q 'C:\\MUSICA\\TONO440.WAV' $T/guardada.m3u && ok "rutas con «\\» y su unidad" || ko "las rutas no son las de DOS"
  if bash castel/nucleo32/reproductor/anfitrion.sh $T/repro > $T/anf.txt 2>&1; then
    # (las rutas de DOS, en el anfitrión: la C: es la carpeta de los medios)
    sed 's/C:\\MUSICA\\//' $T/guardada.m3u > $M/DE486.M3U
    $T/repro lista $M/DE486.M3U > $T/lista.txt 2>&1
    n=$(grep -c . $T/lista.txt)
    grep -q TONO660 $T/lista.txt && grep -q 'MAÑANA\|MA.ANA' $T/lista.txt && ok "la lista de Hispa-486 la lee el lista.c de Hispa-Pentium: $n renglones" \
      || ko "la lista de Hispa-486 no se lee: $(head -3 $T/lista.txt)"
  else ko "anfitrion.sh no compila"; fi
fi
# ---- F: lo mismo en el 486 de QEMU (sin KVM): el x87 va por programa, el
# MP3 no llega; el Reproductor tiene que decirlo (y lo demás, sonar) ----
if [ $KVM = si ]; then
  { sleep 6
    send 'A:\HISPADOS\HSPSND /VOL:100' 3
    send 'VENTANAS' 9
    abre $X1 $YA
    sleep 26
    tecla alt-f4; sleep 4
    mon quit; } | correr
  cp $T/out.wav $T/f.wav 2> /dev/null
  registro f
  echo "-- F: en el 486 de QEMU (sin KVM): si el MP3 no llega, que lo diga --"
  if python3 -I tests/tools/tonos.py $T/f.wav 440 660 523 > $T/tonos_f.txt; then ok "llega: suena entera ($(cat $T/tonos_f.txt))"
  elif grep -q 'no llega a tocar MP3' $T/reg_f.u8; then ok "no llega, y lo dice: «$(grep -m1 -o 'Este equipo no llega.*' $T/reg_f.u8)»"
  else ko "se corta y no lo dice: $(cat $T/tonos_f.txt); $(grep 'cola\|llega' $T/reg_f.u8 | head -3)"; fi
  python3 -I tests/tools/tonos.py $T/f.wav 440 > /dev/null && ok "el WAV, entero" || ko "ni el WAV suena"
fi
# ---- C: el CD de música (CDSIMW como R:) ----
{ sleep 6
  send 'A:\HISPADOS\HSPSND /VOL:100' 3
  send 'A:\HISPADOS\CDSIMW C:\CD\CD.BIN C:\CD\CD.TOC R' 3
  send 'VENTANAS' 9
  abre $X2 $YA
  sleep 6; shot c2
  sleep 10; shot c3
  tecla alt-f4; sleep 3
  mon quit; } | rapido
cp $T/out.wav $T/c.wav 2> /dev/null
registro c
echo "-- C: el CD de música, por DeviceIoControl y MSCDEX (CDSIMW) --"
grep -q 'CDSIMW: un CD' $T/log.txt && ok "$(grep -m1 'CDSIMW: un CD' $T/log.txt)" || ko "CDSIMW no se ha cargado"
grep -q '3 canciones' $T/reg_c.u8 && ok "el CD en la lista: $(grep -m1 'ventana' $T/reg_c.u8)" || ko "el CD no se ha abierto: $(head -3 $T/reg_c.u8)"
python3 -I tests/tools/tonos.py $T/c.wav 330 550 880 && ok "suenan las tres pistas del CD, en orden (330, 550 y 880 Hz)" || ko "lo que suena no es el CD"
# ---- E: el CD de sonido de WINMM (MCI «cdaudio», el de los juegos) ----
{ sleep 6
  send 'A:\HISPADOS\HSPSND /VOL:100' 3
  send 'A:\HISPADOS\CDSIMW C:\CD\CD.BIN C:\CD\CD.TOC R' 3
  send 'VENTANAS' 9
  doble $X4 $YA
  sleep 14
  mon quit; } | rapido
cp $T/out.wav $T/e.wav 2> /dev/null
mcopy -o -i $C ::MCICD.TXT $T/mcicd.txt 2> /dev/null
echo "-- E: el CD de sonido de WINMM (MCI «cdaudio») --"
grep -q 'number of tracks -> 0 \[3\]' $T/mcicd.txt && ok "MCI: tres pistas" || ko "MCI: $(tr -d '\r' < $T/mcicd.txt | head -4 | paste -sd'|')"
grep -q 'length track 2 -> 0 \[00:03:00\]' $T/mcicd.txt && ok "MCI: la pista 2 mide 00:03:00 (TMSF: minutos, segundos, cuadros)" || ko "MCI: lo que mide la pista 2: $(grep length $T/mcicd.txt | tr -d '\r')"
grep -q 'play cdaudio from 2 to 3 wait -> 0' $T/mcicd.txt && grep -q FIN $T/mcicd.txt && ok "MCI: «play from 2 to 3 wait» acaba bien" || ko "MCI: play: $(grep play $T/mcicd.txt | tr -d '\r')"
# como en Windows: en TMSF, «to 3» es el principio de la pista 3 (toca solo la 2)
grep -q 'position -> 0 \[03:00:00:00\]' $T/mcicd.txt && grep -q 'tarda [2-4] s' $T/mcicd.txt \
  && ok "MCI: «from 2 to 3» acaba al principio de la pista 3 ($(grep -o 'tarda [0-9]* s' $T/mcicd.txt), como la pista 2)" \
  || ko "MCI: «from 2 to 3» no acaba al principio de la 3: $(grep 'position\|tarda' $T/mcicd.txt | tr -d '\r' | paste -sd'|')"
python3 -I tests/tools/tonos.py $T/e.wav 550 && ! python3 -I tests/tools/tonos.py $T/e.wav 330 > /dev/null && ! python3 -I tests/tools/tonos.py $T/e.wav 880 > /dev/null \
  && ok "suena la pista 2 (550 Hz), y la 1 y la 3 no" || ko "MCI: lo que suena no es la pista 2"
# ---- D: lo que cuesta el MP3 ----
# (con -icount shift=0: el procesador de QEMU hace mil millones de
# instrucciones por segundo de su reloj, así que los ms que dice /MIDE son
# millones de instrucciones del 486)
# (con -icount y sleep=off el reloj de dentro corre más que el de fuera: los
# dos clics no se ven como dos clics; se elige el acceso con uno y se abre
# con Intro)
{ sleep 25
  send 'VENTANAS' 60
  clic $X3 $YA; tecla ret
  sleep ${TMIDE:-200}
  mon quit; } | TMAX=900 QMAS="-icount shift=0,sleep=off" correr
mcopy -o -i $C ::REPRO/REPRODUC/SALIDA.TXT $T/salida.txt 2> /dev/null
echo "-- D: lo que cuesta decodificar el MP3 (REPRODUC /MIDE) --"
grep -a 'MIDE:' $T/salida.txt > /dev/null 2>&1 && ok "$(grep -a 'MIDE:' $T/salida.txt | tail -1 | iconv -f CP437 -t UTF-8)" || ko "/MIDE no ha dicho nada"
[ -n "${GUARDAR:-}" ] && cp $T/*.wav $T/*.m3u $T/salida.txt "$GUARDAR"/ 2> /dev/null
fin
