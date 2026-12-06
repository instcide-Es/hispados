#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/nvidia/hazmemoria.sh SALIDA [CARPETA_DEL_FIRMWARE]
# Hispa-64, etapa 14 (docs/64/HISPA-64.md, sección 48): la memoria USB de la
# prueba de la NVIDIA (la del PC de Albinyana). Es la imagen de siempre
# (imagen.sh) con dos entradas delante en el menú de GRUB:
#   1 (la que arranca sola) la sonda con un solo procesador, sin la red, el
#     Wi-Fi ni las pruebas; NVIDIA.TXT, NVBIOS.ROM y ARRANQUE.TXT a la
#     partición PRUEBAS; y el equipo se apaga solo al acabar;
#   2 lo mismo con todos los procesadores.
# Con CARPETA_DEL_FIRMWARE (los cuatro de linux-firmware, nvidia/ga102/gsp,
# 535.113.01, y LICENCE.nvidia): se copian a la carpeta «firmware» de la
# partición CASA de la memoria (/casa/firmware). El firmware NO es libre:
# solo en las memorias de prueba, nunca en el repositorio ni en las
# imágenes publicadas.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(dirname "$(dirname "$AQUI")")
S=${1:?uso: hazmemoria.sh SALIDA [CARPETA_DEL_FIRMWARE]}
FW=${2:-}
mkdir -p "$S"
# ([Hispa-Servidor] memoria de prueba: sin la clave ML-DSA-65 de la familia, se hace igual)
CLAVE_PQ_PENDIENTE=1 CD=0 VDI=0 "$N64/imagen.sh" "$S" > "$S/imagen.txt" 2>&1 || { tail -5 "$S/imagen.txt" >&2; exit 1; }
I="$S/hispa64.img"
read -r e1 _ <<< "$(sgdisk -i 1 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
read -r c3 _ <<< "$(sgdisk -i 3 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
# las dos entradas, delante (copiando la primera: sus module2)
python3 -I - "$S/grub.cfg" <<'PY'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
a = s.index("  menuentry ")
b = s.index("  }\n", a) + 4
e = s[a:b]
t0 = e[e.index('"') + 1:e.index('"', e.index('"') + 1)]
l0 = e[e.index("multiboot2 /boot/HISPA64.BIN"):].split("\n")[0]
def entrada(titulo, linea):
    return e.replace('"' + t0 + '"', '"' + titulo + '"').replace(l0, "multiboot2 /boot/HISPA64.BIN " + linea)
nuevas = entrada("Hispa-64: LA PRUEBA DE LA NVIDIA (sola: esperar; el equipo se apaga al acabar)",
                 "nvidia=prueba,apagar registro sinsmp sinred sinwifi sinpruebas") + \
         entrada("Hispa-64: la prueba de la NVIDIA con todos los procesadores (si la 1 no ha llegado)",
                 "nvidia=prueba,apagar registro sinred sinwifi sinpruebas")
s = s[:a] + nuevas + s[a:]
s = s.replace("set timeout=5\n", "set timeout=8\n", 1)
open(p, "w", encoding="utf-8").write(s)
PY
mcopy -o -i "$I@@$((e1 * 512))" "$S/grub.cfg" ::boot/grub/grub.cfg
if [ -n "$FW" ]; then
  mmd -i "$I@@$((c3 * 512))" ::firmware 2> /dev/null || true
  for f in gsp-535.113.01.bin booter_load-535.113.01.bin booter_unload-535.113.01.bin bootloader-535.113.01.bin LICENCE.nvidia; do
    mcopy -o -i "$I@@$((c3 * 512))" "$FW/$f" "::firmware/$f"
  done
fi
echo "hecha: $I"
