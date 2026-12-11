#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/prueba-380xd-pentium/hacer.sh PUBLICADA.zip|.img CARPETA
# La imagen de prueba «Pentium-0824» del IBM ThinkPad 380XD: la memoria USB
# de Hispa-Pentium 0.8.24 publicada (256 MB: una partición FAT16, CHS de
# siempre, arranque por la BIOS con GRUB) con el núcleo y los programas de
# esta rama (la 3Com 3C589D de PC Card: cardbus.cas, pccard.cas, rel3.cas;
# la tarjeta PC Card de disco se escribe con «escritura=usb»; el tope de
# memoria de los equipos de 32 MB; la memoria de cada carga en ARRANQUE.TXT;
# «autoprueba»), AUTOPRUE.BAT, RED.INI (Registro=SI: RED.LOG) y cuatro
# entradas delante en el menú de GRUB:
#   1. la prueba sola, para poca memoria: SIN módulos (los programas se leen
#      de la propia CF, que es la unidad del sistema), sin Bluetooth;
#   2. lo mismo, con los programas en memoria (la unidad M:), por si la 1 no
#      llega al escritorio;
#   3. el intérprete de órdenes (texto), sin módulos;
#   4. la consola del núcleo (texto): dice los discos, las PC Card y la memoria.
# Se graba entera en la CF de 1 GB (Rufus, «Imagen DD»). Deja en CARPETA la
# .img.gz, SHA256SUMS.txt y LEEME.TXT (UTF-8 con marca y finales de DOS).
set -eu
export MTOOLS_SKIP_CHECK=1 LC_ALL=C.UTF-8
AQUI=$(dirname "$(readlink -f "$0")")
SRC=$(readlink -f "$AQUI/../..")
N=$SRC/castel/nucleo32
PUB=$(readlink -f "$1"); DEST=$2
W=$(mktemp -d "${TMPDIR:-/tmp}/p380.XXXX")
trap 'rm -rf $W' EXIT
NOMBRE=hispa-pentium-0.8.24-380xd-3c589
I=$W/$NOMBRE.img
case $PUB in
  *.zip) unzip -q -o "$PUB" -d $W/z; cp $W/z/*.img $I ;;
  *) cp "$PUB" $I ;;
esac
# el núcleo (y sus copias con el modo de la pantalla) y los programas que cambian
python3 -I $SRC/castel/ccastel.py $N/semilla.cas -o $W/semilla.asm > /dev/null
nice nasm -f bin $W/semilla.asm -o $W/SEMILLA.BIN
python3 -I $N/sello_nucleo.py $W/SEMILLA.BIN > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT8.BIN 800 600 32 > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT10.BIN 1024 768 32 > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT6.BIN 1024 600 32 > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT13.BIN 1366 768 32 > /dev/null
for p in ured:RED uipconf:IPCONFIG; do
  python3 -I $SRC/castel/ccastel.py $N/${p%%:*}.cas -o $W/${p%%:*}.asm > /dev/null
  nasm -f bin $W/${p%%:*}.asm -o $W/${p##*:}.BIN
done
iconv -f UTF-8 -t CP437 $AQUI/AUTOPRUE.BAT | sed 's/\r$//; s/$/\r/' > $W/AUTOPRUE.BAT
printf 'Registro=SI\r\n' > $W/RED.INI
P="$I@@1M"
mcopy -o -i "$P" $W/SEMILLA.BIN $W/ESCRIT8.BIN $W/ESCRIT10.BIN $W/ESCRIT6.BIN $W/ESCRIT13.BIN $W/RED.BIN $W/IPCONFIG.BIN $W/AUTOPRUE.BAT $W/RED.INI ::
# el menú: las cuatro de esta prueba, delante de todo (por la BIOS)
mcopy -n -i "$P" ::boot/grub/grub.cfg $W/g.cfg
python3 -I - $W/g.cfg $W/g2.cfg <<'PY'
import sys
s = open(sys.argv[1], encoding='latin-1').read()
t = 'menuentry "Hispa-Pentium 0.8: el escritorio (800 x 600, o la elegida en Configuracion)" {'
a = s.index(t)
b = s.index('\n}\n', a) + 3
blo = s[a:b]
mods = ''.join(l + '\n' for l in blo.split('\n') if l.startswith('  module '))
assert 'module /RED.BIN' in mods
L = 'escritura=usb unidad=X registro'
def e(titulo, nucleo, linea, m=''):
    return 'menuentry "%s" {\n  multiboot /%s %s\n%s  boot\n}\n' % (titulo, nucleo, linea, m)
n = ''
n += e('1. ThinkPad 380XD: la prueba sola (poca memoria: los programas, de la CF)', 'ESCRIT8.BIN', 'escritorio %s autoprueba sinbt' % L)
n += e('2. ThinkPad 380XD: la prueba sola, con los programas en memoria (si la 1 no llega)', 'ESCRIT8.BIN', 'escritorio %s autoprueba sinbt' % L, mods)
n += e('3. ThinkPad 380XD: el interprete de ordenes (texto, sin escritorio)', 'SEMILLA.BIN', 'ordenes %s sinbt' % L)
n += e('4. ThinkPad 380XD: la consola del nucleo (texto: discos, PC Card y memoria)', 'SEMILLA.BIN', '%s sinbt' % L)
p = s.index('if [ "$grub_platform" = efi ]; then\nmenuentry')
s = s[:p] + n + s[p:]
s = s.replace('set timeout=8', 'set timeout=10', 1)
open(sys.argv[2], 'w', encoding='latin-1').write(s)
PY
mcopy -o -i "$P" $W/g2.cfg ::boot/grub/grub.cfg
dd if=$I of=$W/p.img bs=1M skip=1 status=none
fsck.fat -n $W/p.img > $W/fsck.txt 2>&1 || { cat $W/fsck.txt; exit 1; }
rm -f $W/p.img
mkdir -p "$DEST"
gzip -9 -c $I > "$DEST/$NOMBRE.img.gz"
{ printf '\xef\xbb\xbf'; sed 's/\r$//; s/$/\r/' $AQUI/LEEME.TXT; } > "$DEST/LEEME.TXT"
(cd "$DEST" && sha256sum $NOMBRE.img.gz > SHA256SUMS.txt && gunzip -c $NOMBRE.img.gz | sha256sum | sed "s/-\$/$NOMBRE.img (descomprimida)/" >> SHA256SUMS.txt)
ls -l "$DEST"
