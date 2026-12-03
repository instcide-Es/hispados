#!/bin/bash
# (auditoría 02/12/2026) un .MP3 con ID3 y sin ninguna trama: minimp3 da 0
# muestras y en frame_bytes lo que se salta, sin poner frame_offset; dmp3.c
# lo tomaba por una trama. Con las variables sin iniciar rellenas
# (-ftrivial-auto-var-init=pattern), el de antes se cae (SEGV); el de ahora da 0.
set -u
AQUI=$(dirname "$(readlink -f "$0")")/..; T=$(mktemp -d); trap 'rm -rf $T' EXIT
sed 's/-fno-omit-frame-pointer -O1"/-fno-omit-frame-pointer -O1 -ftrivial-auto-var-init=pattern"/' "$AQUI/anfitrion.sh" > "$AQUI/.anfitrion_patron.sh"
bash "$AQUI/.anfitrion_patron.sh" $T/p asan > $T/h.log 2>&1; r=$?; rm -f "$AQUI/.anfitrion_patron.sh"
[ $r = 0 ] || { echo "  FAIL no compila: $(tail -2 $T/h.log)"; exit 1; }
python3 -I - $T <<'PY'
import sys, random
r = random.Random(7)
junk = bytes(r.randrange(0, 0xFF) for _ in range(5000))
open(sys.argv[1] + '/basura.mp3', 'wb').write(b'ID3\x03\x00\x00\x00\x00\x00\x00' + junk)
j2 = bytearray(junk); j2[3000:3004] = b'\xFF\xFB\x90\x00'
open(sys.argv[1] + '/basura2.mp3', 'wb').write(b'ID3\x03\x00\x00\x00\x00\x00\x00' + bytes(j2))
PY
mal=0
for f in basura basura2; do
  if timeout 60 $T/p duracion $T/$f.mp3 > $T/s.txt 2>&1 && [ "$(tail -1 $T/s.txt)" = 0 ]; then echo "  OK   $f.mp3 (ID3 y sin tramas): duración 0, sin caerse"
  else echo "  FAIL $f.mp3: $(grep -m1 -E 'ERROR|SEGV|runtime' $T/s.txt)"; mal=1; fi
done
exit $mal
