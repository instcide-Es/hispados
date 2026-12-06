#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/aguante/aguante.sh - Hispa-64: la prueba de aguante larga
# (docs/64/HISPA-64.md, sección 37), aparte de la batería (que hace una de
# unos minutos). Hace la imagen del usuario (WEB=1 imagen.sh) si no se le da
# una, y la deja horas con uso simulado (aguante.py soak) con 4 procesadores.
#   aguante.sh [HORAS] [IMAGEN]      (3 horas si no se dice; SMP=, MEM=)
# Lo que dice cada vuelta, en /tmp/hispa64-aguante/soak/aguante.json; al
# final, «AGUANTE bien|MAL» con las pendientes por hora (la memoria, el
# montón del núcleo, los hilos, los descriptores...).
# OJO: horas con QEMU y 4 procesadores: no en el servidor los martes y
# jueves de 16:30 a 21:00 (el bingo).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
H=${1:-3}
T=/tmp/hispa64-aguante
mkdir -p "$T"
IMG=${2:-}
if [ -z "$IMG" ]; then
  # ([Hispa-Servidor] imagen de prueba: sin la clave ML-DSA-65 de la familia, se hace igual)
  CLAVE_PQ_PENDIENTE=1 WEB=1 nice "$AQUI/../imagen.sh" "$T/img" > "$T/img.txt" 2>&1 || { tail -3 "$T/img.txt"; exit 2; }
  IMG=$T/img/hispa64.img
fi
MIN=$(python3 -c "print(int(float('$H') * 60))")
exec python3 -I "$AQUI/aguante.py" soak "$IMG" "$T/soak" --mem "${MEM:-2048}" --smp "${SMP:-4}" --linea rapido --minutos "$MIN"
