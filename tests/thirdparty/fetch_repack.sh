#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tests/thirdparty/fetch_repack.sh
# (REPACK) Baja lo de los instaladores «repack» (Inno Setup + ISDone.dll +
# unarc.dll de FreeArc) para probar con WIN32.BIN la extracción de punta a
# punta, sin el instalador de nadie:
#   - unarc.dll (la DLL de extraer de FreeArc, libre) y TestArchive.arc (un
#     archivo .arc de prueba, con TestFile.txt dentro), del repositorio
#     SharpUnarc (licencia MIT), en una versión fija;
#   - ISDone.dll 0.6.0.0 (gratuita, no libre: no se puede repartir, así que
#     solo se baja para las pruebas de aquí y NUNCA va al repositorio ni a un
#     paquete).
# Todo se guarda en tests/thirdparty/dl/repack/ (ignorado), con su SHA-256
# comprobado. Sin ISDone.dll, las pruebas usan solo unarc.dll; sin nada, solo
# las DLL de mentira propias (tests/juegos/repack/).
set -u
DIR=$(cd "$(dirname "$0")" && pwd)/dl/repack
mkdir -p "$DIR"
SHARP=https://raw.githubusercontent.com/Wildenhaus/SharpUnarc/23e4f624066d656df6c0ab238cc02903a3e9d5ad/SharpUnarc
ISD=https://raw.githubusercontent.com/uSer395x/ISDone.dll/63bcca842c42d6e90b55cfac95be0947a21b13d1
mal=0
baja() {   # nombre url sha256
  local f=$DIR/$1
  if [ -f "$f" ] && [ "$(sha256sum "$f" | cut -d' ' -f1)" = "$3" ]; then
    echo "  $1 (ya estaba)"
    return 0
  fi
  rm -f "$f.tmp"
  if curl -sfL --max-time 300 -o "$f.tmp" "$2" && [ "$(sha256sum "$f.tmp" | cut -d' ' -f1)" = "$3" ]; then
    mv "$f.tmp" "$f"
    echo "  $1 ($(stat -c %s "$f") octetos)"
  else
    rm -f "$f.tmp"
    echo "  (no se pudo bajar $1, o su SHA-256 no es el esperado)"
    mal=1
  fi
}
baja unarc.dll "$SHARP/SharpUnarc/unarc.dll" def4362ce2ec730948604ebdf5595a9c95ff808612ec9b0a1408db9f301b0d75
baja TestArchive.arc "$SHARP/SharpUnarc.Tests/TestData/TestArchive.arc" 7c23079272155cd237d16d9694f67d9fb3e47b900c93c9b4a7ca5a7b7d3db9f2
baja ISDone.dll "$ISD/ISDone.dll" 6bf4aa27b14f74ffd479837976aad1cf98f6b86044ba94f778f841f9d92897dd
exit $mal
