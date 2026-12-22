#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/gestdesc/paquete.sh SALIDA
# (GESTOR, 22/12/2026) El paquete «gestdesc», Descargas, el gestor de
# descargas (tools/hpq.py, OPCIONALES; de tipo «internet»), para el
# actualizador de Hispa-Pentium: hace el gestor (hacer.sh) y deja en SALIDA
# GESTDESC.HPQ y su línea del catálogo, CATALOGO.LIN. Con HPQ=otro/hpq.py,
# ese. Necesita la red (DESCARGA.BIN baja cada archivo; el límite de
# velocidad, con el DESCARGA.BIN que lee NOMBRE.VEL) y, si está, usa Escudo.
# La versión va con la de tools/hpq.py (0.8.31; pide base y red >= 0.8.31).
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(mkdir -p "${1:?uso: paquete.sh SALIDA}" && readlink -f "$1")
HPQ=${HPQ:-$RAIZ/tools/hpq.py}
W=$(mktemp -d)
trap 'rm -rf $W' EXIT
mkdir -p $W/c/BIN
bash $AQUI/hacer.sh $W/c/BIN
iconv -f UTF-8 -t CP437 $AQUI/LEEME.txt | sed 's/$/\r/' > $W/c/GESTDESC.TXT
python3 -I "$HPQ" opcionales "$SAL" $W/c gestdesc > /dev/null
python3 -I "$HPQ" linea "$SAL/GESTDESC.HPQ" > "$SAL/CATALOGO.LIN"
echo "paquete.sh: $SAL/GESTDESC.HPQ ($(stat -c %s "$SAL/GESTDESC.HPQ") octetos) y CATALOGO.LIN"
