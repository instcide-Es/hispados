#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# prueba.sh NOMBRE SEGUNDOS ARGS...: arranca QEMU (q.sh) y apunta cuándo sale
# cada cosa por la serie. Con el escritorio en marcha espera $TRAS segundos
# (20), hace una captura (NOMBRE.png) y sale. Con ENTRADA=N baja N veces en el
# menú de GRUB antes (la entrada N+1). Con TARDE="S orden del monitor", a los
# S segundos manda esa orden (enchufar la memoria tarde). Toda espera, con tope.
set -u
AQUI=$(dirname "$(readlink -f "$0")")
cd $AQUI/trabajo
N=$1; T=$2; shift 2
setsid bash $AQUI/q.sh $N $T "$@" &
P=$!
t0=$(date +%s.%N)
marca() { printf '%6.1f s  %s\n' $(echo "$(date +%s.%N) - $t0" | bc) "$1"; }
if [ -n "${ENTRADA:-}" ]; then
  sleep 4
  for k in $(seq 1 $ENTRADA); do python3 -I $AQUI/mon.py $N.mon "sendkey down" > /dev/null 2>&1; done
  python3 -I $AQUI/mon.py $N.mon "sendkey ret" > /dev/null 2>&1
fi
vistos=""; tarde=${TARDE:-}
for i in $(seq 1 $((T*2))); do
  sleep 0.5
  if [ -n "$tarde" ] && [ $((i/2)) -ge ${tarde%% *} ]; then
    python3 -I $AQUI/mon.py $N.mon "${tarde#* }" > /dev/null 2>&1; marca "(monitor) ${tarde#* }"; tarde=
  fi
  for m in "Hispa-Pentium (semilla)" "NO SE VE la memoria USB" "esperando la memoria USB: 10" "ha llegado a los" "no ha aparecido" "lo dem" "OJO: el n" "unidades:" "escritorio: en marcha"; do
    case "$vistos" in *"|$m|"*) continue;; esac
    if grep -aqF "$m" $N.sal 2>/dev/null; then marca "$m"; vistos="$vistos|$m|"; fi
  done
  case "$vistos" in *"|escritorio: en marcha|"*) break;; esac
  kill -0 $P 2>/dev/null || break
done
case "$vistos" in *"|escritorio: en marcha|"*)
  sleep ${TRAS:-20}
  python3 -I $AQUI/mon.py $N.mon "screendump $N.ppm" espera:2 > /dev/null 2>&1
  pnmtopng $N.ppm > $N.png 2>/dev/null || convert $N.ppm $N.png 2>/dev/null; rm -f $N.ppm;;
*) python3 -I $AQUI/mon.py $N.mon "screendump $N.ppm" espera:2 > /dev/null 2>&1
  pnmtopng $N.ppm > $N.png 2>/dev/null || convert $N.ppm $N.png 2>/dev/null; rm -f $N.ppm
  echo "*** $N: el escritorio NO ha llegado";;
esac
[ "${DEJAR:-0}" = 1 ] && exit 0
# (ARRANQUE.TXT se reescribe cada poco: que al parar no esté a medias, vacío)
if [ -f $N.img ]; then
  for i in 1 2 3 4 5 6 7 8; do
    t=$(mdir -i $N.img@@1048576 ::ARRANQUE.TXT 2> /dev/null | awk '/ARRANQUE/ {print $3}')
    [ -n "$t" ] && [ "$t" != 0 ] && break
    sleep 1
  done
fi
python3 -I $AQUI/mon.py $N.mon quit > /dev/null 2>&1
wait $P 2>/dev/null
