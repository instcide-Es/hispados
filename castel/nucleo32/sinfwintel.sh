#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/sinfwintel.sh QUIÉN CARPETA...
# (21/12/2026) El firmware de las Wi-Fi de Intel (iwlwifi-*.ucode) NO es
# libre y NO va con Hispa-DOS: ni en el repositorio, ni en las imágenes (la
# memoria USB, el CD, los discos), ni en los paquetes. Lo pone el usuario en
# \FIRMWARE (docs/PENTIUM.md, «El Wi-Fi de Intel»). Una memoria de prueba
# llegó a salir con él dentro (por FIRMWARE_DIR): para que no vuelva a pasar,
# los guiones que hacen imágenes o paquetes (usb.sh, cd.sh, disco.sh,
# actualiza.sh y sistema.sh) llaman a este con las carpetas de lo que van a
# meter, y FALLAN (salida 1, diciendo qué archivo) si en ellas, a cualquier
# hondura, hay:
#   - un archivo que se llame *.ucode, iwlwifi* o LICENCE.iwlwifi* (o
#     LICENSE.iwlwifi*), con mayúsculas o minúsculas;
#   - o uno que, se llame como se llame, EMPIECE como un firmware de Intel
#     (cuatro ceros y «IWL\n»: el formato de TLV de iwlwifi).
# QUIÉN es el nombre del guion, para el mensaje. Las carpetas que no existen
# se saltan. Se prueba en castel/pruebas_chromebook.sh.
quien=${1:?uso: sinfwintel.sh QUIEN CARPETA...}
shift
mal=0
for d in "$@"; do
  [ -e "$d" ] || continue
  while IFS= read -r -d '' f; do
    echo "$quien: FIRMWARE DE INTEL en lo que se iba a meter: $f" >&2
    mal=1
  done < <(find "$d" -type f \( -iname '*.ucode' -o -iname 'iwlwifi*' -o -iname 'LICENCE.iwlwifi*' -o -iname 'LICENSE.iwlwifi*' \) -print0 2> /dev/null)
  while IFS= read -r -d '' f; do
    if [ "$(head -c 8 "$f" 2> /dev/null | od -An -tx1 | tr -d ' \n')" = "0000000049574c0a" ]; then
      echo "$quien: FIRMWARE DE INTEL (por dentro: empieza como un .ucode de iwlwifi) en lo que se iba a meter: $f" >&2
      mal=1
    fi
  done < <(find "$d" -type f -size +7c -print0 2> /dev/null)
done
if [ $mal != 0 ]; then
  echo "$quien: el firmware de Intel no es libre y NO va en las imágenes ni en los paquetes: lo pone el usuario en \\FIRMWARE (docs/PENTIUM.md, «El Wi-Fi de Intel»). No se hace nada." >&2
  exit 1
fi
exit 0
