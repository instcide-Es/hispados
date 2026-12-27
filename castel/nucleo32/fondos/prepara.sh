#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/fondos/prepara.sh CARPETA_PNG SALIDA
# (FONDOS) Los JPEG del paquete «fondos» (los Fondos de Hispa-DOS), de los
# PNG del generador de hispados.es/fondos (genera.mjs, fuera de este
# repositorio: dibuja cada fondo con Chrome), hechos con
#   node genera.mjs CARPETA_PNG solo=hispados-brasa,hispados-consola,hispados-familia,hispados-rejilla,hispados-claro,hispados-cursor \
#        tam=1920x1080,1680x1050,1600x1200,1280x1024
# Deja en SALIDA/<proporción>/NOMBRE.JPG los 24 (6 fondos en 4 proporciones:
# 169, 1610, 43 y 54) y SALIDA/SHA256SUMS. Son JPEG «baseline» (no
# progresivos) con el color a la mitad (4:2:0) y calidad 88: así
# stb_image los descodifica con poca memoria (unos 1,5 octetos por punto,
# frente a 3 con 4:4:4 y bastante más los progresivos), que el sistema
# arranca con 32 MB. Brasa y Rescoldo llevan un poco de ruido antes de
# comprimir: sus degradados grandes y oscuros salen a bandas en JPEG sin él
# (como en genera.mjs, con jpeg=). Necesita ImageMagick (convert).
# Esto se hace una vez, donde está el generador; los JPEG se publican en
# hispados.es/fondos/pentium/ y paquete.sh los toma de allí (o de una
# carpeta) comprobando las sumas de SHA256SUMS de aquí.
set -e
ORI=$(readlink -f "${1:?uso: prepara.sh CARPETA_PNG SALIDA}")
SAL=$(mkdir -p "${2:?uso: prepara.sh CARPETA_PNG SALIDA}" && readlink -f "$2")
declare -A NOMBRE=([brasa]=BRASA [consola]=CONSOLA [familia]=FAMILIA [rejilla]=REJILLA [claro]=CLARO [cursor]=RESCOLDO)
declare -A PROP=([1920x1080]=169 [1680x1050]=1610 [1600x1200]=43 [1280x1024]=54)
for t in "${!PROP[@]}"; do
  mkdir -p "$SAL/${PROP[$t]}"
  for f in "${!NOMBRE[@]}"; do
    png="$ORI/hispados-$f-$t.png"
    [ -f "$png" ] || { echo "prepara.sh: falta $png" >&2; exit 1; }
    ruido=()
    case $f in brasa|cursor) ruido=(-seed 2026 -attenuate 1.0 +noise Uniform) ;; esac
    convert "$png" "${ruido[@]}" -strip -sampling-factor 4:2:0 -quality 88 -interlace none "$SAL/${PROP[$t]}/${NOMBRE[$f]}.JPG"
  done
done
(cd "$SAL" && find . -name '*.JPG' | sed 's|^\./||' | LC_ALL=C sort | xargs sha256sum > SHA256SUMS)
echo "prepara.sh: $(find "$SAL" -name '*.JPG' | wc -l) JPEG en $SAL ($(du -cb $(find "$SAL" -name '*.JPG') | tail -1 | cut -f1) octetos)"
