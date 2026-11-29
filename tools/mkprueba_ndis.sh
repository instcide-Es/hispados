#!/bin/bash
# Hispa-386 - memoria USB de prueba del driver NDIS 2 de Realtek (RTEND.DOS,
# RTL8101E/8102E/8136: Toshiba NB250) con HSPPMAN.SYS y HSPNDIS (docs/RED.md,
# «Con el driver NDIS 2 de su tarjeta»). A partir de build/hispados-usb.img
# (make usb): dos opciones nuevas al principio del menú de arranque, «Red NDIS 2
# (prueba)» (por omisión) y «Red propia HSPRED (para comparar)», y la carpeta
# \RED con PROTOCOL.INI, PRUEBA.BAT (todo a \RED\NDIS.LOG) y LEEME.TXT.
# RTEND.DOS NO va en la imagen (licencia de Realtek): lo copia Carlos desde
# Windows a \RED tras grabar la memoria; sin él, la opción lo dice en pantalla.
# Las rutas van sin letra (la memoria es la X: si hay disco duro): CONFIG.SYS
# con «\», AUTOEXEC.BAT y PRUEBA.BAT con %ARRANQUE% (tools/mkusb.py, sin_letra).
#   tools/mkprueba_ndis.sh [carpeta de destino]   (por omisión, build/prueba-ndis)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
cd "$(dirname "$0")/.."
B=build
D=${1:-$B/prueba-ndis}
NOMBRE=hispados-usb-ndis-toshiba
[ -f $B/hispados-usb.img ] || { echo "falta $B/hispados-usb.img (make usb)"; exit 1; }
export MTOOLS_SKIP_CHECK=1 MTOOLS_NO_VFAT=1
mkdir -p "$D" $B/prueba-ndis-tmp
D=$(realpath "$D")
T=$B/prueba-ndis-tmp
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
# CONFIG.SYS de la imagen (ya sin letras): las dos opciones, primeras
mtype -i "$P" ::CONFIG.SYS > $T/CONFIG.ORI
python3 - $T/CONFIG.ORI $T/CONFIG.SYS <<'PY'
import re, sys
t = open(sys.argv[1], 'rb').read().decode('cp437').replace('\r\n', '\n')
a = "[menu]\n"
assert a in t
t = t.replace(a, a + "MENUITEM=NDIS,Red NDIS 2 (prueba: driver de Realtek, HSPPMAN y HSPNDIS)\n"
              "MENUITEM=HSPRED,Red propia HSPRED (para comparar)\n", 1)
t = re.sub(r"MENUDEFAULT=.*\n", "MENUDEFAULT=NDIS,20\n", t, 1)
t += ("\n[ndis]\nREM ---- Prueba NDIS 2: el gestor de protocolos propio con \\RED\\PROTOCOL.INI\n"
      "REM y el driver de Realtek (lo copia Carlos; si falta, el núcleo lo dice) ----\n"
      "DOS=HIGH\nDEVICE=\\HISPADOS\\HSPPMAN.SYS /I:\\RED\nDEVICE=\\RED\\RTEND.DOS\n"
      "\n[hspred]\nREM ---- Para comparar: lo justo; HSPRED lo carga \\RED\\PRUEBA.BAT ----\nDOS=HIGH\n")
d = t.replace('\n', '\r\n').encode('cp437')
assert len(d) <= 4095, len(d)          # el núcleo lee solo 4 KB (CFG_MAX)
open(sys.argv[2], 'wb').write(d)
PY
# AUTOEXEC.BAT de la imagen (con %ARRANQUE%): lo de las dos opciones
mtype -i "$P" ::AUTOEXEC.BAT > $T/AUTOEXEC.ORI
python3 - $T/AUTOEXEC.ORI $T/AUTOEXEC.BAT <<'PY'
import sys
t = open(sys.argv[1], 'rb').read().decode('cp437').replace('\r\n', '\n')
a = 'IF "%CONFIG%"=="JUEGOS" GOTO JUEGOS\n'
assert a in t
t = t.replace(a, 'IF "%CONFIG%"=="NDIS" GOTO NDIS\nIF "%CONFIG%"=="HSPRED" GOTO HSPRED\n' + a, 1)
a = ":COMUN\n"
assert a in t
t = t.replace(a, r""":NDIS
REM ---- Prueba NDIS 2 (tools/mkprueba_ndis.sh) ----
TECLADO SP
IF NOT EXIST %ARRANQUE%\RED\RTEND.DOS GOTO SINRTL
ECHO.
ECHO   PRUEBA DE LA RED NDIS 2 (driver de Realtek con HSPPMAN y HSPNDIS).
ECHO   Escriba  \RED\PRUEBA  y pulse Intro.
ECHO.
GOTO FIN
:SINRTL
ECHO.
ECHO   ******************************************************************
ECHO   *  FALTA EL ARCHIVO RTEND.DOS EN LA CARPETA \RED DE LA MEMORIA   *
ECHO   *                                                                *
ECHO   *  Sin él no se puede probar el driver de Realtek. Apague        *
ECHO   *  (APAGAR), lleve la memoria al PC con Windows y copie          *
ECHO   *  RTEND.DOS a la carpeta RED (lo explica RED\LEEME.TXT).        *
ECHO   ******************************************************************
ECHO.
GOTO FIN
:HSPRED
REM ---- Para comparar: la red propia (HSPRED la carga \RED\PRUEBA.BAT) ----
TECLADO SP
ECHO.
ECHO   PRUEBA DE LA RED PROPIA (HSPRED), para comparar con la NDIS 2.
ECHO   Escriba  \RED\PRUEBA  y pulse Intro.
ECHO.
GOTO FIN

""" + a, 1)
open(sys.argv[2], 'wb').write(t.replace('\n', '\r\n').encode('cp437'))
PY
txt usb/prueba-ndis/PROTOCOL.INI $T/PROTOCOL.INI
txt usb/prueba-ndis/PRUEBA.BAT $T/PRUEBA.BAT
txt usb/prueba-ndis/LEEME-RED.TXT $T/LEEME.TXT
mcopy -o -i "$P" $T/CONFIG.SYS $T/AUTOEXEC.BAT ::
mmd -i "$P" ::RED
mcopy -o -i "$P" $T/PROTOCOL.INI $T/PRUEBA.BAT $T/LEEME.TXT ::RED/
# (nada de Realtek ni de Microsoft dentro)
! mdir -b -i "$P" ::RED | grep -qi '\.DOS$' || { echo "mkprueba_ndis: hay un .DOS en \\RED"; exit 1; }
[ ! -e "$D/$NOMBRE.zip" ] || mv -f "$D/$NOMBRE.zip" "$D/$NOMBRE.zip.ant"
(cd $T && zip -q -9 "$D/$NOMBRE.zip" $NOMBRE.img)
# el LEEME.TXT de fuera, para leerlo en Windows: UTF-8 con CRLF
python3 -c "
import os, sys
t = open(sys.argv[1], encoding='utf-8').read().replace('\\r\\n', '\\n')
for k in ('FECHA', 'VERSION'): t = t.replace('@' + k + '@', os.environ[k])
open(sys.argv[2], 'wb').write(t.replace('\\n', '\\r\\n').encode('utf-8'))" usb/prueba-ndis/LEEME.TXT "$D/LEEME.TXT"
ls -l "$D"
echo "imagen de prueba: $IMG (y $D/$NOMBRE.zip)"
