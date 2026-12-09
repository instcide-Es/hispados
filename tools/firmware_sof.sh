#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firmware_sof.sh CARPETA
#
# (SONIDO-SOF) Baja de sof-bin (github.com/thesofproject/sof-bin, lo que
# publica el proyecto Sound Open Firmware) el firmware del DSP de sonido de
# las tabletas Atom Bay Trail (el «LPE» de Intel: el Acer One 10), que carga
# SONIDO.BIN (nucleo32/sonido/sof.c), y su licencia, y lo deja en
# CARPETA/FIRMWARE/ con el nombre que se busca (SOF-BYT.RI), listo para
# copiarlo a la raíz de la memoria USB (X:\FIRMWARE\) o a C:\HISPA\FIRMWARE\.
#
# Ese firmware SÍ es software libre: BSD de 3 cláusulas (Intel y la
# comunidad) con el arranque de Cadence (licencia MIT); el de Bay Trail va
# sin firmar (ese DSP no pide firma). Aun así no va en el repositorio ni en
# lo publicado de Hispa-Pentium: lo que es de un equipo concreto lo pone
# quien tiene ese equipo. La versión es la 2.2, la última con Bay Trail.
set -eu
DEST=${1:?uso: firmware_sof.sh CARPETA}
BASE=https://raw.githubusercontent.com/thesofproject/sof-bin/main
SUMA=48b632b245ddb52f121b78b3fea4fcd232bb6185f869e7d17deb91aee71bcb12
mkdir -p "$DEST/FIRMWARE"
curl -s -f -L -o "$DEST/FIRMWARE/SOF-BYT.RI" "$BASE/v2.2.x/sof-v2.2/sof-byt.ri"
curl -s -f -L -o "$DEST/FIRMWARE/SOF-BYT.LIC" "$BASE/LICENCE.Intel"
S=$(sha256sum "$DEST/FIRMWARE/SOF-BYT.RI" | cut -d' ' -f1)
echo "SOF-BYT.RI: $(stat -c %s "$DEST/FIRMWARE/SOF-BYT.RI") octetos, SHA-256 $S"
if [ "$S" != "$SUMA" ]; then
  echo "firmware_sof: la suma no es la del sof-byt.ri 2.2 con el que se probó ($SUMA)" >&2
  exit 1
fi
echo "Hecho: copie la carpeta $DEST/FIRMWARE a la raíz de la memoria USB (o a C:\\HISPA\\FIRMWARE)."
