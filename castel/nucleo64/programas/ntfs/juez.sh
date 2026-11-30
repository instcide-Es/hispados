#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# juez.sh IMAGEN [--inicio S] [--sucio-vale] - (copia de nucleo32/fsprueba/juez.sh
# de la rama ntfs-escritura, para Hispa-64) los jueces de fuera para un volumen
# NTFS que ha escrito Hispa-Pentium o Hispa-64: ntfsmira.py (el
# nuestro, de solo mirar: la estructura entera), y los de ntfs-3g: ntfsfix -n
# (sin cambiar nada), ntfsresize --check (los clusters, uno a uno) y montarlo
# con ntfs-3g (de solo lectura) y leerlo todo: lo que ve ntfs-3g ha de ser lo
# mismo que ve ntfsmira. Sale con 0 si todos lo dan por bueno; lo que dice
# cada uno, en IMAGEN.juez.
D=$(cd "$(dirname "$0")" && pwd)
I=$1; shift
INI=0; SV=
while [ $# -gt 0 ]; do case $1 in --inicio) INI=$2; shift;; --sucio-vale) SV=--sucio-vale;; esac; shift; done
J=$I.juez; : > $J; mal=0
V=$I
if [ "$INI" != 0 ]; then V=$I.vol; dd if=$I of=$V bs=512 skip=$INI status=none conv=sparse; fi
python3 -I $D/ntfsmira.py $V --arbol $SV > $J.mira 2>&1 || mal=1
tail -1 $J.mira >> $J
grep "^MAL" $J.mira | head -5 >> $J
PATH=$PATH:/usr/sbin ntfsfix -n $V > $J.fix 2>&1; grep -q "processed successfully" $J.fix || { mal=1; echo "ntfsfix -n: MAL" >> $J; tail -3 $J.fix >> $J; }
if [ -z "$SV" ]; then
  PATH=$PATH:/usr/sbin ntfsresize --check --no-progress-bar $V > $J.res 2>&1 || { mal=1; echo "ntfsresize --check: MAL" >> $J; tail -3 $J.res >> $J; }
fi
M=$(mktemp -d /tmp/juezntfs.XXXXXX)
if ntfs-3g -o ro,streams_interface=windows $V $M 2> $J.monta; then
  python3 -I - "$M" > $J.ntfs3g 2>&1 <<'PY'
import os, sys, zlib
m = sys.argv[1]
for raiz, dirs, archs in os.walk(m):
    dirs.sort()
    for n in sorted(archs):
        p = os.path.join(raiz, n)
        r = '\\' + os.path.relpath(p, m).replace('/', '\\')
        try:
            c, t = 0, 0
            with open(p, 'rb') as f:          # (a trozos: los de 5 y 7 GB)
                while True:
                    d = f.read(1 << 22)
                    if not d:
                        break
                    c = zlib.crc32(d, c); t += len(d)
            print('A %s|%d|%08X' % (r, t, c & 0xFFFFFFFF))
        except OSError as e:
            print('A %s|ERROR %s' % (r, e.strerror))
PY
  fusermount -u $M
  # (de los de más de 200 MB, ntfsmira no saca el CRC: solo el tamaño)
  sin_crc() { awk -F'|' 'BEGIN{OFS="|"} { if ($2+0 > 209715200) $3="-"; print }'; }
  # (y sin los dos especiales que hace hazntfs a mano: el «cifrado» y el punto
  # de análisis, que según la versión de ntfs-3g no se leen)
  grep "^A " $J.mira | sin_crc | grep -v '^A .\(secreto cifrado\|punto de análisis\).txt|' | sort > $J.a
  sin_crc < $J.ntfs3g | grep -v '^A .\(secreto cifrado\|punto de análisis\).txt|' | sort > $J.b
  if ! cmp -s $J.a $J.b; then mal=1; echo "ntfs-3g no ve lo mismo:" >> $J; diff $J.a $J.b | head -6 >> $J; fi
  echo "ntfs-3g: $(wc -l < $J.ntfs3g) archivos leídos" >> $J
else
  mal=1; echo "ntfs-3g no lo monta: $(tail -2 $J.monta)" >> $J
fi
rmdir $M 2>/dev/null
[ "$INI" != 0 ] && rm -f $V
[ $mal = 0 ] && echo "JUEZ: bien" >> $J || echo "JUEZ: MAL" >> $J
cat $J
exit $mal
