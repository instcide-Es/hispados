#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/consolas/paquete.sh SALIDA
# (CONSOLAS) El paquete «consolas» (tools/hpq.py, OPCIONALES; de tipo
# «juegos»), para el actualizador de Hispa-Pentium: hace Hispa-Nes e
# Hispa-System (hacer.sh) y deja en SALIDA CONSOLAS.HPQ y su línea del
# catálogo, CATALOGO.LIN. Sin firmar (lo firma quien lo publica). Necesita base
# >= 0.8.4 (las teclas y la pantalla completa); los mandos, la 250, 5 (0.8.15);
# el sonido, si lo hay.
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(mkdir -p "${1:?uso: paquete.sh SALIDA}" && readlink -f "$1")
HPQ=${HPQ:-$RAIZ/tools/hpq.py}
W=$(mktemp -d)
trap 'rm -rf $W' EXIT
mkdir -p $W/c/BIN
bash $AQUI/hacer.sh $W/c/BIN > /dev/null
iconv -f UTF-8 -t CP437 $AQUI/LEEME.txt | sed 's/$/\r/' > $W/c/CONSOLAS.TXT
python3 -I "$HPQ" opcionales "$SAL" $W/c consolas > /dev/null
python3 -I "$HPQ" linea "$SAL/CONSOLAS.HPQ" > "$SAL/CATALOGO.LIN"
echo "paquete.sh: $SAL/CONSOLAS.HPQ ($(stat -c %s "$SAL/CONSOLAS.HPQ") octetos) y CATALOGO.LIN"
