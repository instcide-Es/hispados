#!/bin/bash
# Hispa-DOS - el disquete de la red PCMCIA (docs/PCMCIA.md, «Tarjetas de red»):
# HSPPCM.SYS, PCMCIA.COM y HSPRED.COM nuevos, INSTALA.BAT (los copia a
# C:\HISPADOS guardando los de antes y añade lo justo a CONFIG.SYS y
# AUTOEXEC.BAT, con copia), PRUEBRED.BAT y LEEME.TXT (sistema/pcmcia/red/).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
#   tools/mkred_pcmcia.sh [destino.img]     (por omisión build/red-disquete.img)
# Makes the PCMCIA network floppy image.
set -eu
cd "$(dirname "$0")/.."
B=${B:-build}
OUT=${1:-$B/red-disquete.img}
make -s B=$B $B/HSPPCM.SYS $B/PCMCIA.COM $B/HSPRED.COM
export MTOOLS_SKIP_CHECK=1
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
dos() { python3 -I -c 'import sys; t = open(sys.argv[1], encoding="utf-8").read().replace("\r\n", "\n").replace("\n", "\r\n"); open(sys.argv[2], "wb").write(t.encode("cp437"))' "$1" "$2"; }
rm -f "$OUT"
mformat -C -f 1440 -v REDPCMCIA -i "$OUT" ::
for x in INSTALA.BAT PRUEBRED.BAT CONFIG.ADD AUTOEXEC.ADD LEEME.TXT; do
  dos "sistema/pcmcia/red/$x" "$T/$x"
  mcopy -i "$OUT" "$T/$x" ::$x
done
mcopy -i "$OUT" $B/HSPPCM.SYS $B/PCMCIA.COM $B/HSPRED.COM ::
mdir -i "$OUT" :: | tail -3
