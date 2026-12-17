#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wifi/hazprueba.sh SALIDA [CARPETA_DEL_FIRMWARE]
# Hispa-64 (docs/64/HISPA-64.md, sección 76): la memoria USB de la prueba de
# estabilidad del Wi-Fi (la del ASUS GL553VD, WiFi-1). Es la imagen de
# siempre (imagen.sh, solo el disco USB) con una entrada delante en el menú
# de GRUB, la que arranca sola: el escritorio con el Terminal abierto en
# PRUEBAWIFI (que espera a que se elija la red en Ajustes › Wi-Fi y luego
# hace la prueba: pruebawifi.c).
# Con CARPETA_DEL_FIRMWARE (iwlwifi-7265D-29.ucode y LICENCE.iwlwifi_firmware
# de linux-firmware): a la carpeta «firmware» de la partición PRUEBAS, donde
# lo busca WIFID. El firmware NO es libre: solo en las memorias de prueba,
# nunca en el repositorio ni en las imágenes publicadas.
# PRUEBA_LINEA="...": lo que se añade a la línea del núcleo de esa entrada
# (las pruebas en QEMU: «wifi=simula», «hosts=...»); PRUEBA_ARGS="...": los
# argumentos de PRUEBAWIFI (separados por «=»: «--minutos=5»).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(dirname "$(dirname "$AQUI")")
S=${1:?uso: hazprueba.sh SALIDA [CARPETA_DEL_FIRMWARE]}
FW=${2:-}
mkdir -p "$S"
if [ -n "$FW" ]; then
  for f in iwlwifi-7265D-29.ucode LICENCE.iwlwifi_firmware; do
    [ -f "$FW/$f" ] || { echo "hazprueba: falta $FW/$f" >&2; exit 1; }
  done
  export FIRMWARE=$FW
fi
SOLO_USB=1 CD=0 VDI=0 "$N64/imagen.sh" "$S" > "$S/imagen.txt" 2>&1 || { tail -5 "$S/imagen.txt" >&2; exit 1; }
I="$S/hispa64.img"
# (los programas de menos de 1 MB van juntos en HISPA64.PAQ)
[ -f "$S/prog/PRUEBAWIFI" ] || grep -a -q PRUEBAWIFI "$S/prog/HISPA64.PAQ" 2> /dev/null || { echo "hazprueba: la imagen no lleva PRUEBAWIFI" >&2; exit 1; }
read -r e1 _ <<< "$(sgdisk -i 1 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
LINEA="escritorio rapido juego=TERMINAL=-e=/PRUEBAWIFI${PRUEBA_ARGS:+=$PRUEBA_ARGS}${PRUEBA_LINEA:+ $PRUEBA_LINEA}"
# la entrada, delante (copiando la primera: sus module2)
python3 -I - "$S/grub.cfg" "$LINEA" <<'PY'
import sys
p, linea = sys.argv[1], sys.argv[2]
s = open(p, encoding="utf-8").read()
a = s.index("  menuentry ")
b = s.index("  }\n", a) + 4
e = s[a:b]
t0 = e[e.index('"') + 1:e.index('"', e.index('"') + 1)]
l0 = e[e.index("multiboot2 /boot/HISPA64.BIN"):].split("\n")[0]
nueva = e.replace('"' + t0 + '"', '"Hispa-64: LA PRUEBA DEL WI-FI (el escritorio; elija su red en Ajustes > Red y Wi-Fi y espere)"') \
         .replace(l0, "multiboot2 /boot/HISPA64.BIN " + linea)
s = s[:a] + nueva + s[a:]
open(p, "w", encoding="utf-8").write(s)
PY
mcopy -o -i "$I@@$((e1 * 512))" "$S/grub.cfg" ::boot/grub/grub.cfg
echo "hecha: $I"
