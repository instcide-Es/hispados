#!/bin/bash
# (auditoría 02/12/2026) un .WAV con un trozo de tamaño 0xFFFFFFF8: 8 + tam daba
# la vuelta a 0 y el bucle de los trozos no acababa (con solo añadir la
# carpeta). El de antes no acaba en 20 s; el de ahora dice que no lo entiende.
set -u
AQUI=$(dirname "$(readlink -f "$0")")/..; T=$(mktemp -d); trap 'rm -rf $T' EXIT
bash "$AQUI/anfitrion.sh" $T/p asan > $T/h.log 2>&1 || { echo "  FAIL no compila: $(tail -2 $T/h.log)"; exit 1; }
python3 -I -c "
import struct, sys
d = b'RIFF' + struct.pack('<I', 100) + b'WAVE' + b'junk' + struct.pack('<I', 0xFFFFFFF8) + bytes(64)
open(sys.argv[1], 'wb').write(d)" $T/bucle.wav
timeout 20 $T/p duracion $T/bucle.wav > $T/s.txt 2>&1; r=$?
# (lo que cuenta es que acabe: con un WAV que no entiende, el código no es 0)
if [ $r != 124 ] && ! grep -q -E 'ERROR: AddressSanitizer|runtime error' $T/s.txt; then echo "  OK   un .WAV con un trozo de 0xFFFFFFF8 octetos: acaba (código $r)"
else echo "  FAIL un .WAV con un trozo de 0xFFFFFFF8 octetos: $( [ $r = 124 ] && echo 'no acaba' || grep -m1 -E 'ERROR|runtime' $T/s.txt)"; exit 1; fi
