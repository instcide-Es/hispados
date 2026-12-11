#!/bin/bash
# Hispa-DOS - la prueba Hispa486-1 del IBM ThinkPad 380XD: una imagen de la
# tarjeta CompactFlash (Hispa-486 instalado, como «make pcmcia-medios», pero
# en una partición FAT16 pequeña: CFMB MiB, 256 por omisión, dentro de los
# 1024 cilindros y los 504 MB que lee cualquier BIOS de 1998) que arranca
# desde la ranura PC Card (la BIOS del 380XD tiene «PCMCIA» en su orden de
# arranque; si no, el disquete de PCMBOOT) y hace sola la prueba:
#  - CONFIG.SYS con HSPPCM.SYS (la 3Com 3C589D de la otra ranura; la CF, si
#    la dejó la BIOS, no se toca: docs/PCMCIA.md);
#  - AUTOEXEC.BAT: HSPRED /AUTO /DEPURA:%ARRANQUE%\PRUEBA\RED.LOG y, antes del
#    escritorio, la primera vez, \PRUEBA\PRUEBA.BAT (sistema/pcmcia/380xd:
#    PC Card, HSPRED /INFO, CONFRED, PING, DESCARGAR de 4,7 MB, el sonido,
#    el teclado español con ELEGIR y EQUIPO /INFORME); el escritorio, en
#    800x600 (VENTANAS /800).
# Deja en la carpeta (por omisión build/prueba-380xd): hispa486-380xd.zip
# (con la .img), pcmcia-disquete.img (el plan B), LEEME.TXT y SHA256SUMS.txt.
#   tools/mkprueba_380xd.sh [carpeta]      (CFMB=256 por omisión)
# Hace falta lo de tools/mkpcmcia.sh (make pcmcia usb486, QEMU, mtools).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
cd "$(dirname "$0")/.."
B=${B:-build}
D=${1:-$B/prueba-380xd}
export CFMB=${CFMB:-256} B MTOOLS_SKIP_CHECK=1
make -s B=$B pcmcia $B/HSPRED.COM usb486 > /dev/null
tools/mkpcmcia.sh todo
mkdir -p "$D"
D=$(realpath "$D")
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
IMG=$T/hispa486-380xd.img
cp --sparse=always $B/hispa486-cf.img "$IMG"
OFF=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 0x1C6)[0]*512)' "$IMG")
P="$IMG@@$OFF"
for f in HSPPCM.SYS HSPRED.COM PCMCIA.COM CONFRED.COM PING.COM DESCARGA.COM SONAR.COM ELEGIR.COM EQUIPO.COM HSPSND.COM VENTANAS.COM; do
  mdir -a -i "$P" ::HISPADOS/$f > /dev/null 2>&1 || { echo "mkprueba_380xd: la CF no tiene \\HISPADOS\\$f" >&2; exit 1; }
done
FECHA=$(date +%d/%m/%Y)
VERSION="0.9.37 + $(git rev-parse --short HEAD 2>/dev/null || echo sin-git) (rama red-3c589)"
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
        c[i + 1:i + 1] = ['REM [380XD] la PC Card: la red 3Com 3C589D (y la CF, si no la dejó la BIOS)',
                          l[:l.upper().index('HSPXMS.SYS')] + 'HSPPCM.SYS']
        break
else:
    sys.exit('mkprueba_380xd: CONFIG.SYS sin la línea de HSPXMS.SYS')
c = '\r\n'.join(c)
if len(c.encode('cp437')) > 4095:
    sys.exit('mkprueba_380xd: CONFIG.SYS de más de 4 KB')
open(sys.argv[1], 'wb').write(c.encode('cp437'))
a = open(sys.argv[2], 'rb').read().decode('cp437').split('\r\n')
red = ven = 0
for i, l in enumerate(list(a)):
    u = l.upper()
    if u.endswith('\\HSPRED /AUTO') and not u.startswith('REM'):
        a[i] = l + ' /DEPURA:%ARRANQUE%\\PRUEBA\\RED.LOG'
        red += 1
for i, l in enumerate(a):
    if l.upper().endswith('\\HISPADOS\\VENTANAS'):
        a[i:i + 1] = ['REM [380XD] la prueba (la primera vez; para repetirla: \\PRUEBA\\PRUEBA)',
                      'IF NOT EXIST %ARRANQUE%\\PRUEBA\\HECHA.TXT CALL %ARRANQUE%\\PRUEBA\\PRUEBA.BAT',
                      l + ' /800']
        ven += 1
        break
if red != 1 or ven != 1:
    sys.exit('mkprueba_380xd: AUTOEXEC.BAT sin HSPRED /AUTO (%d) o sin VENTANAS (%d)' % (red, ven))
open(sys.argv[2], 'wb').write('\r\n'.join(a).encode('cp437'))
PY
txt sistema/pcmcia/380xd/PRUEBA.BAT $T/PRUEBA.BAT dos
txt sistema/pcmcia/380xd/LEEME.TXT $T/LEEME.TXT dos
mcopy -o -i "$P" $T/CONFIG.SYS $T/AUTOEXEC.BAT ::
mmd -i "$P" ::PRUEBA
mcopy -i "$P" $T/PRUEBA.BAT $T/LEEME.TXT ::PRUEBA/
rm -f "$D/hispa486-380xd.zip" "$D/hispa486-380xd.img"
cp --sparse=always "$IMG" "$D/hispa486-380xd.img"
(cd "$D" && zip -q -9 hispa486-380xd.zip hispa486-380xd.img)
cp $B/pcmcia-disquete.img "$D/pcmcia-disquete.img"
txt sistema/pcmcia/380xd/LEEME.TXT "$D/LEEME.TXT" utf8
(cd "$D" && sha256sum hispa486-380xd.zip hispa486-380xd.img pcmcia-disquete.img > SHA256SUMS.txt)
echo "mkprueba_380xd: $D (CF de $CFMB MiB, partición en $OFF)"
ls -la "$D"
