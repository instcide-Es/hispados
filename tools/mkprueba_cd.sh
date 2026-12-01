#!/bin/bash
# Hispa-386 - memoria USB de prueba del CD/DVD en un equipo real (ASUS
# GL553VD: lector DVD SATA, controladora en AHCI): compara tres maneras de
# leer el CD, cada una con su opción en el menú de arranque:
#   1. HSPCD (el nuestro: IDE y AHCI);
#   2. UDVD2 (el driver de DOS del lector, de FreeDOS) + HSPCDX.SYS;
#   3. UDVD2 + SHSUCDX (el sustituto de MSCDEX de FreeDOS), para comparar.
# A partir de build/hispados-usb.img (make usb): un CONFIG.SYS nuevo (las tres
# opciones y «Normal»; el CD siempre en la R:), el AUTOEXEC.BAT de la imagen
# con lo de las tres opciones, y la carpeta \CD con PRUEBA.BAT (todo a
# \CD\CD.LOG), UDVD2.SYS y SHSUCDX.COM (de FreeDOS 1.3; NO son GPL y no van
# en el repositorio: los baja tests/thirdparty/fetch_drivers.sh, que
# comprueba el SHA-256 de cada zip; van con su licencia, su documentación y
# sus fuentes en \CD\FREEDOS), CDPRUEBA.COM, CDXTEST.COM y LEEME.TXT.
#   tools/mkprueba_cd.sh [carpeta de destino]   (por omisión, build/prueba-cd)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
cd "$(dirname "$0")/.."
B=build
D=${1:-$B/prueba-cd}
NOMBRE=hispados-usb-cd-asus
for f in $B/hispados-usb.img $B/CDPRUEBA.COM $B/CDXTEST.COM $B/HSPCDX.SYS; do
  [ -f $f ] || { echo "falta $f (make usb build/CDPRUEBA.COM build/CDXTEST.COM)"; exit 1; }
done
# los de FreeDOS (tests/thirdparty/fetch_drivers.sh: comprueba el SHA-256)
DL=tests/thirdparty/dl
[ -f $DL/udvd2/.ok ] && [ -f $DL/shsucdx/.ok ] || bash tests/thirdparty/fetch_drivers.sh
for f in $DL/udvd2/BIN/UDVD2.SYS $DL/shsucdx/BIN/SHSUCDX.COM; do
  [ -f $f ] || { echo "falta $f (tests/thirdparty/fetch_drivers.sh)"; exit 1; }
done
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
mkdir -p "$D" $B/prueba-cd-tmp
D=$(realpath "$D")
T=$B/prueba-cd-tmp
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
# CONFIG.SYS: el de la prueba (el núcleo lee solo 4 KB)
txt usb/prueba-cd/CONFIG.SYS $T/CONFIG.SYS
[ $(stat -c %s $T/CONFIG.SYS) -le 4095 ] || { echo "CONFIG.SYS de más de 4 KB"; exit 1; }
# AUTOEXEC.BAT de la imagen (con %ARRANQUE%): lo de las tres opciones, sin
# borrar la pantalla (\CD\PRUEBA guarda lo que dijeron los drivers)
mtype -i "$P" ::AUTOEXEC.BAT > $T/AUTOEXEC.ORI
python3 - $T/AUTOEXEC.ORI $T/AUTOEXEC.BAT <<'PY'
import sys
t = open(sys.argv[1], 'rb').read().decode('cp437').replace('\r\n', '\n')
a = 'IF "%CONFIG%"=="JUEGOS" GOTO JUEGOS\n'
assert a in t
t = t.replace(a, 'IF "%CONFIG%"=="HSPCD" GOTO PRUEBACD\nIF "%CONFIG%"=="CDX" GOTO PRUEBACD\n'
              'IF "%CONFIG%"=="SHSU" GOTO PRUEBACD\n' + a, 1)
a = ":COMUN\n"
assert a in t
t = t.replace(a, r""":PRUEBACD
REM ---- Prueba del CD (tools/mkprueba_cd.sh) ----
TECLADO SP
PATH %ARRANQUE%\HISPADOS;%ARRANQUE%\CD
ECHO.
ECHO   PRUEBA DEL CD (%CONFIG%). Escriba  \CD\PRUEBA  y pulse Intro.
GOTO FIN

""" + a, 1)
open(sys.argv[2], 'wb').write(t.replace('\n', '\r\n').encode('cp437'))
PY
txt usb/prueba-cd/PRUEBA.BAT $T/PRUEBA.BAT
txt usb/prueba-cd/LEEME-CD.TXT $T/LEEME.TXT
txt usb/prueba-cd/UDVD2.TXT $T/UDVD2.TXT
txt usb/prueba-cd/SHSUCDX.TXT $T/SHSUCDX.TXT
mcopy -o -i "$P" $T/CONFIG.SYS $T/AUTOEXEC.BAT ::
mmd -i "$P" ::CD ::CD/FREEDOS
mcopy -o -i "$P" $T/PRUEBA.BAT $T/LEEME.TXT $B/CDPRUEBA.COM $B/CDXTEST.COM \
  $DL/udvd2/BIN/UDVD2.SYS $DL/shsucdx/BIN/SHSUCDX.COM ::CD/
# las licencias y los fuentes de los de FreeDOS, a su lado
mcopy -o -i "$P" $T/UDVD2.TXT $T/SHSUCDX.TXT ::CD/FREEDOS/
mcopy -o -i "$P" $DL/udvd2/DOC/UDVD2/README.TXT ::CD/FREEDOS/UDVD2DOC.TXT
mcopy -o -i "$P" $DL/shsucdx/DOC/SHSUCDX/SHSUCDX.TXT ::CD/FREEDOS/SHSUCDOC.TXT
mcopy -o -i "$P" $DL/udvd2/SOURCE/UDVD2/SOURCES.ZIP ::CD/FREEDOS/UDVD2SRC.ZIP
mcopy -o -i "$P" $DL/shsucdx/SOURCE/SHSUCDX/SOURCES.ZIP ::CD/FREEDOS/SHSUCSRC.ZIP
# (nada de Microsoft dentro: ni MSCDEX ni drivers .DOS)
! mdir -/ -b -i "$P" :: | grep -qi 'MSCDEX\|\.DOS$' || { echo "mkprueba_cd: hay algo de Microsoft"; exit 1; }
[ ! -e "$D/$NOMBRE.zip" ] || mv -f "$D/$NOMBRE.zip" "$D/$NOMBRE.zip.ant"
(cd $T && zip -q -9 "$D/$NOMBRE.zip" $NOMBRE.img)
# el LEEME.TXT de fuera, para leerlo en Windows: UTF-8 con CRLF
python3 -c "
import os, sys
t = open(sys.argv[1], encoding='utf-8').read().replace('\\r\\n', '\\n')
for k in ('FECHA', 'VERSION'): t = t.replace('@' + k + '@', os.environ[k])
open(sys.argv[2], 'wb').write(t.replace('\\n', '\\r\\n').encode('utf-8'))" usb/prueba-cd/LEEME.TXT "$D/LEEME.TXT"
ls -l "$D"
echo "imagen de prueba: $IMG (y $D/$NOMBRE.zip)"
