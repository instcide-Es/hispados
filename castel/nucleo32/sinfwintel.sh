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
# Y POR DENTRO de lo ya hecho: si en vez de una carpeta se le da un ARCHIVO
# (la imagen de la memoria, un .zip, un paquete), se mira su contenido: en
# cualquier sitio, un firmware de Intel (cuatro ceros y «IWL\n» al principio
# de un sector de 512, que es donde empieza un archivo en una imagen FAT o
# ISO: los nombres no se buscan ahí, porque WIFI.BIN y los LEEME dicen
# «iwlwifi-7260-17.ucode» para pedírselo al usuario); y un .zip se abre y se
# mira cada cosa que lleva, por su nombre y por dentro (también la imagen
# que lleve). usb.sh lo hace con la imagen ya acabada.
# QUIÉN es el nombre del guion, para el mensaje. Lo que no existe se salta.
# Se prueba en castel/pruebas_chromebook.sh.
quien=${1:?uso: sinfwintel.sh QUIEN CARPETA...}
shift
mal=0
for d in "$@"; do
  [ -e "$d" ] || continue
  if [ -f "$d" ]; then
    if ! python3 -I - "$quien" "$d" <<'PY'
import io
import sys
import zipfile

quien, ruta = sys.argv[1], sys.argv[2]
mal = []


def mira(nombre, f, hondura):
    """f: un archivo abierto en binario (se puede volver al principio)"""
    bajo = nombre.lower().rsplit('/', 1)[-1]
    if bajo.endswith('.ucode') or bajo.startswith('iwlwifi') or bajo.startswith('licence.iwlwifi') or bajo.startswith('license.iwlwifi'):
        mal.append('%s (por su nombre)' % nombre)
    f.seek(0)
    cabeza = f.read(4)
    f.seek(0)
    if cabeza == b'PK\x03\x04' and hondura < 3:
        try:
            with zipfile.ZipFile(f) as z:
                for i in z.infolist():
                    if not i.is_dir():
                        mira(nombre + ' > ' + i.filename, io.BytesIO(z.read(i)), hondura + 1)
        except zipfile.BadZipFile:
            pass
        f.seek(0)
    pos = 0
    while True:
        t = f.read(1 << 20)
        if not t:
            break
        # un firmware al principio de un sector (o del archivo)
        for k in range(0, len(t), 512):
            if t[k:k + 8] == b'\0\0\0\0IWL\n':
                mal.append('%s (por dentro: un .ucode de iwlwifi en el octeto %d)' % (nombre, pos + k))
        pos += len(t)


with open(ruta, 'rb') as f:
    mira(ruta, f, 0)
vistos = []
for m in mal:
    if m not in vistos:
        vistos.append(m)
        print('%s: FIRMWARE DE INTEL en lo ya hecho: %s' % (quien, m), file=sys.stderr)
sys.exit(1 if mal else 0)
PY
    then mal=1; fi
    continue
  fi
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
