#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# prueba.sh NOMBRE SEGUNDOS ARGS...: arranca QEMU (q.sh) y apunta cuándo sale
# cada cosa en la serie: el CD, la memoria encontrada, el menú de la memoria,
# el núcleo y el escritorio. En el escritorio, espera 20 s, captura y sale.
set -u
cd ~/cd-usb
N=$1; T=$2; shift 2
setsid bash q.sh $N $T "$@" &
P=$!
t0=$(date +%s.%N)
marca() { printf '%6.1f s  %s\n' $(echo "$(date +%s.%N) - $t0" | bc) "$1"; }
vistos=""
for i in $(seq 1 $((T*2))); do
  sleep 0.5
  for m in "Arranque desde USB 1.0" "Poniendo en marcha el USB" "Memoria USB:" "No se ha encontrado" "arrancado desde el CD" "Hispa-Pentium 0.8: el escritorio" "Hispa-Pentium (semilla)" "unidades:" "escritorio: en marcha"; do
    case "$vistos" in *"|$m|"*) continue;; esac
    if grep -aqF "$m" $N.sal 2>/dev/null; then marca "$m"; vistos="$vistos|$m|"; fi
  done
  case "$vistos" in *"|escritorio: en marcha|"*) break;; esac
  kill -0 $P 2>/dev/null || break
done
case "$vistos" in *"|escritorio: en marcha|"*)
  sleep 20
  python3 -I mon.py $N.mon "screendump $N.ppm" espera:2 > /dev/null
  pnmtopng $N.ppm > $N.png 2>/dev/null || convert $N.ppm $N.png 2>/dev/null; rm -f $N.ppm;;
esac
[ "${DEJAR:-0}" = 1 ] && exit 0
python3 -I mon.py $N.mon quit > /dev/null 2>&1
wait $P 2>/dev/null
