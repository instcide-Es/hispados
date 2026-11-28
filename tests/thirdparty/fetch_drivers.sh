#!/bin/bash
# Descarga controladores de DOS libres (GPL) para probar que Hispa-DOS carga
# los de otros (docs/DRIVERS-MICROSOFT.md). No van en el repositorio: se
# guardan en tests/thirdparty/dl/ (ignorado).
#   - SRDISK 2.09 (FreeDOS 1.3, GPL-2.0): un disco en memoria XMS que cambia
#     de tamaño, con sus .SYS comprimidos con UPX;
#   - los «packet drivers» de Crynwr (pktd11, GPL; crynwr.com ya no contesta:
#     la copia del Internet Archive);
#   - el paquete «crynwr» de FreeDOS 1.3 (NE2000.COM 11.4.3 y PCNTPK.COM 02.20,
#     GPL), el que usa tests/run_pktdrv_terceros_tests.sh; se comprueba su
#     SHA-256 (el del 26-11-2026).
#   - SHSUCDX 3.09 (FreeDOS 1.3, «freeware» de Jason Hood: el sustituto libre
#     de MSCDEX, un redirector de INT 2Fh 11xxh) y UDVD2 (FreeDOS 1.3, «libre
#     con fuentes»: el driver del lector de CD), los que usa
#     tests/run_redir_tests.sh; con su SHA-256 (el del 26-11-2026). Solo para
#     las pruebas: no van en el repositorio ni en las imágenes.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
DIR=$(cd "$(dirname "$0")" && pwd)/dl
mkdir -p "$DIR"
if [ ! -f "$DIR/srdisk/.ok" ]; then
  mkdir -p "$DIR/srdisk"
  curl -sfL --max-time 120 -o "$DIR/srdisk/srdisk.zip" https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3/drivers/srdisk.zip
  (cd "$DIR/srdisk" && unzip -qo srdisk.zip && touch .ok)
  echo "  srdisk"
fi
if [ ! -f "$DIR/pktd11/.ok" ]; then
  mkdir -p "$DIR/pktd11"
  curl -sfL --max-time 120 -o "$DIR/pktd11/pktd11.zip" https://web.archive.org/web/2015/http://www.crynwr.com/drivers/pktd11.zip
  (cd "$DIR/pktd11" && unzip -qo pktd11.zip && touch .ok)
  echo "  pktd11"
fi
if [ ! -f "$DIR/crynwr/.ok" ]; then
  mkdir -p "$DIR/crynwr"
  curl -sfL --max-time 120 -o "$DIR/crynwr/crynwr.zip" https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3/net/crynwr.zip
  echo "fd18758586d3efa7cf9cd9a69f3b61a79f2d5d5f46a97cc781a66bd28a5b5ec2  $DIR/crynwr/crynwr.zip" | sha256sum -c --quiet
  (cd "$DIR/crynwr" && unzip -qo crynwr.zip && touch .ok)
  echo "  crynwr"
fi
if [ ! -f "$DIR/shsucdx/.ok" ]; then
  mkdir -p "$DIR/shsucdx"
  curl -sfL --max-time 120 -o "$DIR/shsucdx/shsucdx.zip" https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3/base/shsucdx.zip
  echo "9e88aeafeb6ff008f3fb5f793c74197143ec0b1c48e772a631a744c51408b930  $DIR/shsucdx/shsucdx.zip" | sha256sum -c --quiet
  (cd "$DIR/shsucdx" && unzip -qo shsucdx.zip && touch .ok)
  echo "  shsucdx"
fi
if [ ! -f "$DIR/udvd2/.ok" ]; then
  mkdir -p "$DIR/udvd2"
  curl -sfL --max-time 120 -o "$DIR/udvd2/udvd2.zip" https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3/drivers/udvd2.zip
  echo "de1890f21bf6622eb566a0b70e9776e9771861e61e55bf959fd5b79dc0850555  $DIR/udvd2/udvd2.zip" | sha256sum -c --quiet
  (cd "$DIR/udvd2" && unzip -qo udvd2.zip && touch .ok)
  echo "  udvd2"
fi
