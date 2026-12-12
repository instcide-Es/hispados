#!/bin/bash
# Hispa-DOS - la prueba Hispa486-3 del IBM ThinkPad 380XD: la Wi-Fi Lucent
# WaveLAN/ORiNOCO PC24E-H-ET (chip Hermes I, PC Card de 16 bits) con WEP.
# Como tools/mkprueba_380xd.sh (la CF de CFMB MiB, 256 por omisión, que
# arranca desde la ranura PC Card), pero:
#  - CONFIG.SYS con HSPPCM.SYS (prepara la WaveLAN: lib/pcic_wl.inc);
#  - AUTOEXEC.BAT: HSPWIFI /AUTO con /REG:%ARRANQUE%\PRUEBA\WIFI.LOG (el
#    registro del controlador desde el arranque) y, antes del escritorio, la
#    primera vez, \PRUEBA\PRUEBA.BAT (sistema/pcmcia/380xd-wifi: PC Card,
#    WIFI REDES, WIFI CONECTAR /F:\WIFI.TXT, CONFRED, PING, DESCARGAR de
#    4,7 MB y WIFI REGISTRO);
#  - \WIFI.TXT: la red y la clave WEP, que Carlos escribe en el PC con el
#    Bloc de notas antes de meter la CF (el 380XD tiene teclado francés: así
#    no hay que teclear nada).
# Deja en la carpeta (por omisión build/prueba-380xd-wifi):
# hispa486-380xd-wifi.zip (con la .img), pcmcia-disquete.img (el plan B),
# LEEME.TXT y SHA256SUMS.txt.
#   tools/mkprueba_380xd_wifi.sh [carpeta]      (CFMB=256 por omisión)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
cd "$(dirname "$0")/.."
B=${B:-build}
D=${1:-$B/prueba-380xd-wifi}
export CFMB=${CFMB:-256} B MTOOLS_SKIP_CHECK=1
make -s B=$B pcmcia $B/HSPRED.COM $B/HSPWIFI.COM $B/WIFI.COM $B/HSPWIFI.BIN usb486 > /dev/null
tools/mkpcmcia.sh todo
mkdir -p "$D"
D=$(realpath "$D")
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
IMG=$T/hispa486-380xd-wifi.img
cp --sparse=always $B/hispa486-cf.img "$IMG"
OFF=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 0x1C6)[0]*512)' "$IMG")
P="$IMG@@$OFF"
# lo de esta rama, recién hecho (por si la CF se hizo antes)
for f in HSPPCM.SYS PCMCIA.COM HSPRED.COM HSPWIFI.COM WIFI.COM HSPWIFI.BIN; do
  mcopy -o -i "$P" $B/$f ::HISPADOS/$f
done
for f in HSPPCM.SYS HSPRED.COM PCMCIA.COM CONFRED.COM PING.COM DESCARGA.COM HSPWIFI.COM WIFI.COM HSPWIFI.BIN VENTANAS.COM TECLADO.COM; do
  mdir -a -i "$P" ::HISPADOS/$f > /dev/null 2>&1 || { echo "mkprueba_380xd_wifi: la CF no tiene \\HISPADOS\\$f" >&2; exit 1; }
done
FECHA=$(date +%d/%m/%Y)
VERSION="0.9.37 + $(git rev-parse --short HEAD 2>/dev/null || echo sin-git) (rama red-wavelan)"
export FECHA VERSION
txt() { python3 -I -c "
import os, sys
t = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n')
for k in ('FECHA', 'VERSION'): t = t.replace('@' + k + '@', os.environ[k])
if sys.argv[3] == 'dos': open(sys.argv[2], 'wb').write(t.replace('\n', '\r\n').encode('cp437'))
else: open(sys.argv[2], 'w', encoding='utf-8', newline='\r\n').write(t)" "$1" "$2" "$3"; }
# CONFIG.SYS: HSPPCM detrás de HSPXMS (en el primer [common]: el núcleo lee
# solo los primeros 4 KB, el final puede quedar fuera)
mtype -i "$P" ::CONFIG.SYS > $T/CONFIG.SYS
mtype -i "$P" ::AUTOEXEC.BAT > $T/AUTOEXEC.BAT
python3 -I - $T/CONFIG.SYS $T/AUTOEXEC.BAT <<'PY'
import sys
c = open(sys.argv[1], 'rb').read().decode('cp437').split('\r\n')
for i, l in enumerate(c):
    if l.upper().endswith('\\HSPXMS.SYS') and l.upper().startswith('DEVICE='):
        c[i + 1:i + 1] = ['REM [380XD] la PC Card: la Wi-Fi Lucent WaveLAN (y la CF, si no la dejó la BIOS)',
                          l[:l.upper().index('HSPXMS.SYS')] + 'HSPPCM.SYS']
        break
else:
    sys.exit('mkprueba_380xd_wifi: CONFIG.SYS sin la línea de HSPXMS.SYS')
c = '\r\n'.join(c)
if len(c.encode('cp437')) > 4095:
    sys.exit('mkprueba_380xd_wifi: CONFIG.SYS de más de 4 KB')
open(sys.argv[1], 'wb').write(c.encode('cp437'))
a = open(sys.argv[2], 'rb').read().decode('cp437').split('\r\n')
wifi = ven = 0
for i, l in enumerate(list(a)):
    u = l.upper()
    if u.endswith('\\HSPWIFI /AUTO') and not u.startswith('REM'):
        a[i] = l + ' /REG:%ARRANQUE%\\PRUEBA\\WIFI.LOG'
        wifi += 1
for i, l in enumerate(a):
    if l.upper().endswith('\\HISPADOS\\VENTANAS'):
        a[i:i + 1] = ['REM [380XD] la prueba del Wi-Fi (la primera vez; para repetirla: \\PRUEBA\\PRUEBA)',
                      'IF NOT EXIST %ARRANQUE%\\PRUEBA\\HECHA.TXT CALL %ARRANQUE%\\PRUEBA\\PRUEBA.BAT',
                      l + ' /800']
        ven += 1
        break
if wifi != 1 or ven != 1:
    sys.exit('mkprueba_380xd_wifi: AUTOEXEC.BAT sin HSPWIFI /AUTO (%d) o sin VENTANAS (%d)' % (wifi, ven))
open(sys.argv[2], 'wb').write('\r\n'.join(a).encode('cp437'))
PY
txt sistema/pcmcia/380xd-wifi/PRUEBA.BAT $T/PRUEBA.BAT dos
txt sistema/pcmcia/380xd-wifi/LEEME.TXT $T/LEEME.TXT dos
# WIFI.TXT, en UTF-8 con fin de línea de Windows: lo abre y lo guarda el Bloc de notas
txt sistema/pcmcia/380xd-wifi/WIFI.TXT $T/WIFI.TXT utf8
mcopy -o -i "$P" $T/CONFIG.SYS $T/AUTOEXEC.BAT $T/WIFI.TXT ::
mmd -i "$P" ::PRUEBA
mcopy -i "$P" $T/PRUEBA.BAT $T/LEEME.TXT ::PRUEBA/
rm -f "$D/hispa486-380xd-wifi.zip" "$D/hispa486-380xd-wifi.img"
cp --sparse=always "$IMG" "$D/hispa486-380xd-wifi.img"
(cd "$D" && zip -q -9 hispa486-380xd-wifi.zip hispa486-380xd-wifi.img)
cp $B/pcmcia-disquete.img "$D/pcmcia-disquete.img"
txt sistema/pcmcia/380xd-wifi/LEEME.TXT "$D/LEEME.TXT" utf8
(cd "$D" && sha256sum hispa486-380xd-wifi.zip hispa486-380xd-wifi.img pcmcia-disquete.img > SHA256SUMS.txt)
echo "mkprueba_380xd_wifi: $D (CF de $CFMB MiB, partición en $OFF)"
ls -la "$D"
