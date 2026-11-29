#!/bin/bash
# Hispa-386 - memoria USB de prueba del CD de música en un equipo real (ASUS
# GL553VD: lector DVD SATA, controladora en AHCI; arranca por el CSM o por
# UEFI con HispaBIOS): HSPCD 0.2 y CDMUSICA, con las dos formas de tocar en
# el menú de arranque (la digital, por la tarjeta de sonido con HSPSND, y la
# analógica, el lector toca él) y una tercera con HSPCD /NOUEFI (por si, con
# HispaBIOS, tomar el puerto del lector diera guerra).
# A partir de build/hispados-usb.img (make usb): un CONFIG.SYS nuevo (las
# opciones y «Normal»; el CD siempre en la R:), el AUTOEXEC.BAT de la imagen
# con lo de la prueba (HSPSND y \CDM\PRUEBA.BAT, que lo apunta todo en
# \CDMUSICA.LOG de la memoria) y la carpeta \CDM.
#   tools/mkprueba_cdmusica.sh [carpeta de destino]   (por omisión, build/prueba-cdmusica)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
cd "$(dirname "$0")/.."
B=build
D=${1:-$B/prueba-cdmusica}
NOMBRE=hispados-usb-cd-musica-asus
for f in $B/hispados-usb.img $B/CDMUSICA.COM; do
  [ -f $f ] || { echo "falta $f (make usb build/CDMUSICA.COM)"; exit 1; }
done
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
mkdir -p "$D" $B/prueba-cdmusica-tmp
D=$(realpath "$D")
T=$B/prueba-cdmusica-tmp
IMG=$T/$NOMBRE.img
cp --sparse=always $B/hispados-usb.img $IMG
P="$IMG@@$((2048 * 512))"
FECHA=$(date +%d/%m/%Y)
VERSION=$(git describe --always --dirty 2>/dev/null || echo "sin git")
export FECHA VERSION
txt() { python3 -c "
import os, sys
t = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n').replace('\n', '\r\n')
for k in ('FECHA', 'VERSION'): t = t.replace('@' + k + '@', os.environ[k])
open(sys.argv[2], 'wb').write(t.encode('cp437'))" "$1" "$2"; }
txt usb/prueba-cdmusica/CONFIG.SYS $T/CONFIG.SYS
[ $(stat -c %s $T/CONFIG.SYS) -le 4095 ] || { echo "CONFIG.SYS de más de 4 KB"; exit 1; }
mtype -i "$P" ::AUTOEXEC.BAT > $T/AUTOEXEC.ORI
python3 - $T/AUTOEXEC.ORI $T/AUTOEXEC.BAT <<'PY'
import sys
t = open(sys.argv[1], 'rb').read().decode('cp437').replace('\r\n', '\n')
a = 'IF "%CONFIG%"=="JUEGOS" GOTO JUEGOS\n'
assert a in t
t = t.replace(a, 'IF "%CONFIG%"=="DIGITAL" GOTO PRUEBACD\nIF "%CONFIG%"=="ANALOG" GOTO PRUEBACD\n'
              'IF "%CONFIG%"=="NOUEFI" GOTO PRUEBACD\n' + a, 1)
a = ":COMUN\n"
assert a in t
t = t.replace(a, r""":PRUEBACD
REM ---- Prueba del CD de música (tools/mkprueba_cdmusica.sh) ----
TECLADO SP
PATH %ARRANQUE%\HISPADOS;%ARRANQUE%\CDM
REM (lo que dice HSPSND al cargarse, también en \CDM\HSPSND.TXT para el registro)
%ARRANQUE%\HISPADOS\HSPSND /VOL:90 > %ARRANQUE%\CDM\HSPSND.TXT
TYPE %ARRANQUE%\CDM\HSPSND.TXT
CALL %ARRANQUE%\CDM\PRUEBA.BAT
GOTO FIN

""" + a, 1)
open(sys.argv[2], 'wb').write(t.replace('\n', '\r\n').encode('cp437'))
PY
txt usb/prueba-cdmusica/PRUEBA.BAT $T/PRUEBA.BAT
mcopy -o -i "$P" $T/CONFIG.SYS $T/AUTOEXEC.BAT ::
mmd -i "$P" ::CDM 2> /dev/null || true
mcopy -o -i "$P" $T/PRUEBA.BAT $B/CDMUSICA.COM ::CDM/
mcopy -o -i "$P" $B/HSPCD.SYS ::HISPADOS/HSPCD.SYS
mcopy -o -i "$P" $B/CDMUSICA.COM ::HISPADOS/CDMUSICA.COM
# (nada de Microsoft dentro)
! mdir -/ -b -i "$P" :: | grep -qi 'MSCDEX\|\.DOS$' || { echo "mkprueba_cdmusica: hay algo de Microsoft"; exit 1; }
rm -f "$D/$NOMBRE.zip"
(cd $T && zip -q -9 "$D/$NOMBRE.zip" $NOMBRE.img)
ls -l "$D"
echo "imagen de prueba: $IMG (y $D/$NOMBRE.zip)"
