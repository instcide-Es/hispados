#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tests/thirdparty/fetch_inno.sh
# Baja el instalador de Inno Setup 5.6.1 Unicode (de files.jrsoftware.org;
# Inno Setup es libre, con su propia licencia permisiva) para probar de
# punta a punta un instalador de Windows con WIN32.BIN: el instalador se
# instala a sí mismo (SetupLdr saca su setup.tmp, el Setup.e32 de Delphi
# 2009 Unicode, a %TEMP% y lo lanza; ese crea la carpeta y los accesos del
# menú Inicio). Su Setup.e32 importa lo mismo que el SETUP.EXE que pasó
# Carlos por el Asistente el 11/12/2026 (las 98 funciones que faltaban,
# MPR.DLL y MSIMG32.DLL, están todas). No va al repositorio: se guarda en
# tests/thirdparty/dl/inno/ (ignorado), con su SHA-256 comprobado.
set -eu
DIR=$(cd "$(dirname "$0")" && pwd)/dl/inno
URL=https://files.jrsoftware.org/is/5/innosetup-5.6.1-unicode.exe
SUMA=27d49e9bc769e9d1b214c153011978db90dc01c2acd1ddcd9ed7b3fe3b96b538
F=$DIR/innosetup-5.6.1-unicode.exe
mkdir -p "$DIR"
if [ -f "$F" ] && [ "$(sha256sum "$F" | cut -d' ' -f1)" = "$SUMA" ]; then
  echo "  inno setup 5.6.1 unicode (ya estaba)"
  exit 0
fi
rm -f "$F.tmp"
if curl -sfL --max-time 300 -o "$F.tmp" "$URL" && [ "$(sha256sum "$F.tmp" | cut -d' ' -f1)" = "$SUMA" ]; then
  mv "$F.tmp" "$F"
  echo "  inno setup 5.6.1 unicode ($(stat -c %s "$F") octetos)"
else
  rm -f "$F.tmp"
  echo "  (no se pudo bajar Inno Setup 5.6.1 Unicode, o su SHA-256 no es el esperado)"
  exit 1
fi
