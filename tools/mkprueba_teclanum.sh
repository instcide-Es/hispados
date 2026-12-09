#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/mkprueba_teclanum.sh SRC PUBLICADA.img SALIDA.img: la memoria de prueba
# «Teclado-Numerico-1» del Acer One 10: la de la 0.8.22 (con su firmware de
# Realtek) con el núcleo y los programas de la rama acer-teclado-numerico
# (SEMILLA.BIN y sus ESCRIT*.BIN; PROGRAMA.BIN, PAQUETES.BIN y ACTUALIZ.BIN)
# y dos entradas delante en el menú: el escritorio con «teclascrudas» y la
# reserva con «numincrustado».
set -eu
export MTOOLS_SKIP_CHECK=1 LC_ALL=C.UTF-8
SRC=$(readlink -f "$1"); PUB=$(readlink -f "$2"); I=$(readlink -f "$3")
N=$SRC/castel/nucleo32
W=$(mktemp -d "${TMPDIR:-/tmp}/memtn.XXXX")
python3 -I $SRC/castel/ccastel.py $N/semilla.cas -o $W/semilla.asm > /dev/null
nasm -f bin $W/semilla.asm -o $W/SEMILLA.BIN
python3 -I $N/sello_nucleo.py $W/SEMILLA.BIN > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT8.BIN 800 600 32 > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT10.BIN 1024 768 32 > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT6.BIN 1024 600 32 > /dev/null
python3 -I $N/modo_grafico.py $W/SEMILLA.BIN $W/ESCRIT13.BIN 1366 768 32 > /dev/null
for p in upaquete:PAQUETES uactual:ACTUALIZ uprogram:PROGRAMA; do
  python3 -I $SRC/castel/ccastel.py $N/${p%%:*}.cas -o $W/${p%%:*}.asm > /dev/null
  nasm -f bin $W/${p%%:*}.asm -o $W/${p##*:}.BIN
done
cp "$PUB" "$I"
mcopy -o -i "$I@@1M" $W/SEMILLA.BIN $W/ESCRIT8.BIN $W/ESCRIT10.BIN $W/ESCRIT6.BIN $W/ESCRIT13.BIN $W/PAQUETES.BIN $W/ACTUALIZ.BIN $W/PROGRAMA.BIN ::
mcopy -n -i "$I@@1M" ::boot/grub/grub.cfg $W/g.cfg
python3 -I - $W/g.cfg $W/g2.cfg <<'PY'
import sys
s = open(sys.argv[1], encoding='latin-1').read()
def bloque(t, titulo):
    a = t.index('menuentry "' + titulo)
    b = t.index('\n}\n', a) + 3
    return a, t[a:b]
def nuevas(blo, titulo, linea):
    r = ''
    for n, que, mas in ((1, 'el escritorio y lo que manda cada tecla (pruebe esta primero)', ' teclascrudas'),
                        (2, 'RESERVA, si con la 1 la U no escribe u', ' teclascrudas numincrustado')):
        x = blo.replace(titulo, '%d. Teclado de la funda: %s' % (n, que), 1)
        assert linea in x
        r += x.replace(linea, linea + mas, 1)
    return r
# por UEFI (el Acer) y por la BIOS, delante de las de siempre
t1 = 'Hispa-Pentium 0.8 (UEFI): el escritorio (la medida de la pantalla, o la elegida en Configuracion)'
a, blo = bloque(s, t1)
s = s[:a] + nuevas(blo, t1, 'escritorio escritura=usb unidad=X registro') + s[a:]
t2 = 'Hispa-Pentium 0.8: el escritorio (800 x 600, o la elegida en Configuracion)'
a, blo = bloque(s, t2)
s = s[:a] + nuevas(blo, t2, 'escritorio escritura=usb unidad=X registro') + s[a:]
open(sys.argv[2], 'w', encoding='latin-1').write(s)
PY
mcopy -o -i "$I@@1M" $W/g2.cfg ::boot/grub/grub.cfg
grep -n '^menuentry\|teclascrudas' $W/g2.cfg | head -12
mdir -i "$I@@1M" ::SEMILLA.BIN ::PROGRAMA.BIN | grep BIN
rm -rf $W
