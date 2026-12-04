#!/bin/bash
# stb_image con ASan: los arreglos [HISPA] de GHSL-2023-145 (GIF animado con
# borrado 3: two_back), 147 (TGA cortado: memoria sin escribir) y 149 (PIC
# cortado: NULL a convert_format). Con el stb_image.h de antes: heap-buffer-
# overflow, «leído» y SEGV; con el de ahora, limpio y «no se lee».
set -u
AQUI=$(dirname "$(readlink -f "$0")"); RAIZ=$(readlink -f "$AQUI/../.."); T=$(mktemp -d); trap 'rm -rf $T' EXIT
python3 -I - $T <<'PY'
import struct, sys
d = sys.argv[1]
f = b'\x21\xF9\x04\x0C\x00\x00\x00\x00' + b'\x2C' + struct.pack('<HHHH', 0, 0, 1, 1) + b'\x00' + b'\x02\x02\x44\x01\x00'
open(d + '/tres.gif', 'wb').write(b'GIF89a' + struct.pack('<HH', 1, 1) + b'\x80\x00\x00' + b'\x00\x00\x00\xFF\xFF\xFF' + f * 4 + b'\x3B')
open(d + '/corto.tga', 'wb').write(bytes([0, 0, 2]) + bytes(5) + struct.pack('<HHHH', 0, 0, 16, 16) + bytes([24, 0]) + b'\x11' * 10)
open(d + '/corto.pic', 'wb').write(b'\x53\x80\xF6\x34' + bytes(84) + b'PICT' + struct.pack('>HH', 4, 4) + bytes(8) + bytes([0, 8, 0, 0xE0]))
PY
gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -I"${STB:-$RAIZ/terceros/stb}" -o $T/prueba "$AQUI/prueba.c" -lm || exit 1
mal=0
mira() { if $T/prueba $1 $T/$2 > $T/s.txt 2>&1 && grep -q "$3" $T/s.txt; then echo "  OK   $4"; else echo "  FAIL $4: $(head -3 $T/s.txt | tr '\n' ' ')"; mal=1; fi; }
mira GIF tres.gif "GIF: leído (1x1, 4 cuadros)" "GIF animado con borrado 3 (GHSL-2023-145): sin salirse de out"
mira TGA corto.tga "TGA: no se lee" "TGA cortado (GHSL-2023-147): no se da memoria sin escribir"
mira PIC corto.pic "PIC: no se lee" "PIC cortado (GHSL-2023-149): sin NULL"
exit $mal
