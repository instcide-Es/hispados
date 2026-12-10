#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firmware_sof.sh CARPETA
#
# (SONIDO-SOF) Baja de sof-bin (github.com/thesofproject/sof-bin, lo que
# publica el proyecto Sound Open Firmware) el firmware del DSP de sonido de
# las tabletas Atom Bay Trail (el «LPE» de Intel: el Acer One 10), que carga
# SONIDO.BIN (nucleo32/sonido/sof.c), y su licencia, y lo deja en
# CARPETA/FIRMWARE/ con el nombre que se busca (SOF-BYT.RI), listo para
# copiarlo a C:\HISPA\FIRMWARE\ (lo instalado: con cuentas de usuario solo se
# mira ahí) o a la raíz de la memoria USB de prueba (X:\FIRMWARE\, sin cuentas).
#
# (auditoría 10/12/2026) Ese firmware corre en un DSP con DMA a toda la
# memoria del equipo: SONIDO.BIN solo carga el fichero cuya suma SHA-256 es
# la de abajo (la lleva dentro, sof.c). Aquí, si lo bajado no da esa suma, se
# BORRA: no se deja en la carpeta un fichero que no es el conocido.
#
# Ese firmware SÍ es software libre: BSD de 3 cláusulas (Intel y la
# comunidad) con el arranque de Cadence (licencia MIT); el de Bay Trail va
# sin firmar (ese DSP no pide firma). Aun así no va en el repositorio ni en
# lo publicado de Hispa-Pentium: lo que es de un equipo concreto lo pone
# quien tiene ese equipo. La versión es la 2.2, la última con Bay Trail.
set -eu
DEST=${1:?uso: firmware_sof.sh CARPETA}
BASE=https://raw.githubusercontent.com/thesofproject/sof-bin/main
# (FIRMWARE_SOF_URL: otra dirección para el .ri, para las pruebas; la suma se comprueba igual)
SUMA=48b632b245ddb52f121b78b3fea4fcd232bb6185f869e7d17deb91aee71bcb12
mkdir -p "$DEST/FIRMWARE"
RI="$DEST/FIRMWARE/SOF-BYT.RI"
# se baja con otro nombre y solo toma el bueno con la suma comprobada: si la
# descarga falla o se corta, tampoco queda un .RI viejo o a medias
rm -f "$RI" "$RI.baja"
if ! curl -s -f -L -o "$RI.baja" "${FIRMWARE_SOF_URL:-$BASE/v2.2.x/sof-v2.2/sof-byt.ri}"; then
  rm -f "$RI.baja"
  echo "firmware_sof: no se ha podido bajar sof-byt.ri (no queda ningún SOF-BYT.RI en $DEST/FIRMWARE)" >&2
  exit 1
fi
S=$(sha256sum "$RI.baja" | cut -d' ' -f1)
echo "SOF-BYT.RI: $(stat -c %s "$RI.baja") octetos, SHA-256 $S"
if [ "$S" != "$SUMA" ]; then
  rm -f "$RI.baja"
  echo "firmware_sof: la suma no es la del sof-byt.ri 2.2 conocido ($SUMA): el fichero bajado se ha BORRADO (Hispa-Pentium no lo cargaría)" >&2
  exit 1
fi
mv "$RI.baja" "$RI"
curl -s -f -L -o "$DEST/FIRMWARE/SOF-BYT.LIC" "$BASE/LICENCE.Intel"
echo "Hecho: copie la carpeta $DEST/FIRMWARE a C:\\HISPA\\FIRMWARE (o, en una memoria de prueba sin cuentas, a su raíz)."
