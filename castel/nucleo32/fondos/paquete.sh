#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/fondos/paquete.sh SALIDA
# (FONDOS) El paquete «fondos», los Fondos de Hispa-DOS (tools/hpq.py,
# OPCIONALES; de tipo «multimedia»), para el actualizador de Hispa-Pentium:
# los seis fondos de hispados.es/fondos en JPEG, cada uno en cuatro
# proporciones (\HISPA\FONDOS\169, 1610, 43 y 54), su lista (FONDOS.LST,
# la que lee el Panel de control) y el LEEME con la atribución (CC BY-SA
# 4.0). Deja en SALIDA FONDOS.HPQ y su línea del catálogo, CATALOGO.LIN.
#
# Los JPEG (unos 2,7 MB) no están en el repositorio: se toman de
# FONDOS_ORIGEN=carpeta (la que deja prepara.sh) o, sin ella, de
# https://hispados.es/fondos/pentium/ (FONDOS_URL=otra, si se quiere); y
# cada uno tiene que dar la suma de SHA256SUMS (la de aquí, que es la que
# manda: un archivo cambiado o a medias para el paquete).
# Con FONDOS_CARPETA=carpeta, deja también ahí lo que lleva (las pruebas).
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(mkdir -p "${1:?uso: paquete.sh SALIDA}" && readlink -f "$1")
URL=${FONDOS_URL:-https://hispados.es/fondos/pentium}
W=$(mktemp -d)
trap 'rm -rf $W' EXIT
mkdir -p $W/c/FONDOS
while read -r suma ruta; do
  case $ruta in */*.JPG) ;; *) echo "paquete.sh: SHA256SUMS: «$ruta» no vale" >&2; exit 1 ;; esac
  mkdir -p "$W/c/FONDOS/${ruta%/*}"
  if [ -n "${FONDOS_ORIGEN:-}" ]; then
    cp "$FONDOS_ORIGEN/$ruta" "$W/c/FONDOS/$ruta"
  else
    curl -fsS --max-time 60 -o "$W/c/FONDOS/$ruta" "$URL/$ruta"
  fi
  echo "$suma  $W/c/FONDOS/$ruta" | sha256sum -c --quiet - || { echo "paquete.sh: $ruta no es el que tiene que ser (SHA256SUMS)" >&2; exit 1; }
done < $AQUI/SHA256SUMS
iconv -f UTF-8 -t CP437 $AQUI/LEEME.txt | sed 's/$/\r/' > $W/c/FONDOS/LEEME.TXT
iconv -f UTF-8 -t CP437 $AQUI/FONDOS.LST | sed 's/$/\r/' > $W/c/FONDOS/FONDOS.LST
[ -n "${FONDOS_CARPETA:-}" ] && cp -r $W/c/. "$FONDOS_CARPETA"/
python3 -I $RAIZ/tools/hpq.py opcionales "$SAL" $W/c fondos > /dev/null
python3 -I $RAIZ/tools/hpq.py linea "$SAL/FONDOS.HPQ" > "$SAL/CATALOGO.LIN"
echo "paquete.sh: $SAL/FONDOS.HPQ ($(stat -c %s "$SAL/FONDOS.HPQ") octetos) y CATALOGO.LIN"
