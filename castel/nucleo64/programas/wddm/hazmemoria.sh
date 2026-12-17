#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/hazmemoria.sh SALIDA DRIVER.sys DRIVER.inf [TÍTULO]
# Hispa-64, WDDMD, etapa W2 (docs/64/HISPA-64.md, sección 75): la memoria USB
# de la prueba de un driver de gráficos de Windows del fabricante en un
# equipo de verdad (la del Asus GL553V con el de NVIDIA). Es la imagen de
# siempre (imagen.sh) con el driver en la carpeta «drivers» de la partición
# CASA de la memoria (/casa/drivers/DRIVER.SYS y DRIVER.INF, con el nombre
# del .sys: donde los deja el usuario; un driver de 110 MB no cabe en la
# unidad, que es memoria) y tres entradas delante en el menú de GRUB:
#   1 (la que arranca sola) la prueba: WDDMD carga el driver y lo arranca
#     (DriverEntry, AddDevice, StartDevice) sin tocar la pantalla; lo que
#     pasa, a la consola y a WDDM.TXT y ARRANQUE.TXT de la partición
#     PRUEBAS; y el equipo se apaga solo al acabar;
#   2 lo mismo con un solo procesador;
#   3 lo mismo sin apagar (se queda en el intérprete, para leer la pantalla).
# El driver del fabricante NO es libre ni se puede repartir: solo en las
# memorias de prueba de quien tiene la tarjeta, nunca en el repositorio ni
# en las imágenes publicadas.
# PROGS_DE=CARPETA y NUCLEO_DE=CARPETA: los programas y el núcleo ya hechos.
# WDDM_OPC=",sondeo,sigue=60": opciones de más para wddm= en las tres
# entradas (y entonces hay una cuarta, sin ellas y con «sinmsi»: la prueba
# como era antes de las interrupciones de verdad).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(dirname "$(dirname "$AQUI")")
S=${1:?uso: hazmemoria.sh SALIDA DRIVER.sys DRIVER.inf [TÍTULO]}
SYS=${2:?falta el .sys}; INF=${3:?falta el .inf}; TIT=${4:-EL DRIVER DE GRÁFICOS DE WINDOWS}
NOM=$(basename "$SYS"); NOM=${NOM%.*}; MAY=$(tr a-z A-Z <<< "$NOM"); MIN=$(tr A-Z a-z <<< "$NOM")
[ ${#NOM} -le 8 ] || { echo "el nombre del driver ($NOM) tiene más de 8 letras" >&2; exit 2; }
mkdir -p "$S"
P="$S/progs"; rm -rf "$P"; mkdir -p "$P"
if [ -n "${PROGS_DE:-}" ]; then cp "$PROGS_DE"/* "$P/"; else "$N64/programas/hazlos.sh" "$P" > "$S/hazlos.txt" 2>&1 || { tail -5 "$S/hazlos.txt" >&2; exit 1; }; fi
[ -x "$P/WDDMD" ] || { echo "falta WDDMD entre los programas" >&2; exit 1; }
SOLO_USB=1 CD=0 VDI=0 PROGS_DE="$P" NUCLEO_DE="${NUCLEO_DE:-}" "$N64/imagen.sh" "$S" > "$S/imagen.txt" 2>&1 || { tail -5 "$S/imagen.txt" >&2; exit 1; }
I="$S/hispa64.img"
read -r e1 _ <<< "$(sgdisk -i 1 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
read -r c3 _ <<< "$(sgdisk -i 3 "$I" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
# las tres entradas, delante (copiando la primera: sus module2)
python3 -I - "$S/grub.cfg" "$MIN" "$TIT" "${WDDM_OPC:-}" <<'PY'
import sys
p, nom, tit, opc = sys.argv[1:5]
s = open(p, encoding="utf-8").read()
a = s.index("  menuentry ")
b = s.index("  }\n", a) + 4
e = s[a:b]
t0 = e[e.index('"') + 1:e.index('"', e.index('"') + 1)]
l0 = e[e.index("multiboot2 /boot/HISPA64.BIN"):].split("\n")[0]
def entrada(titulo, linea):
    return e.replace('"' + t0 + '"', '"' + titulo + '"').replace(l0, "multiboot2 /boot/HISPA64.BIN " + linea)
comun = " registro sinred sinwifi sinpruebas sinnvidia"
nuevas = entrada("1. LA PRUEBA: " + tit + " (sola: esperar; el equipo se apaga al acabar)", "wddm=" + nom + ",prueba,apagar,charla" + opc + comun) + \
         entrada("2. La misma prueba con un solo procesador (si la 1 no ha llegado al final)", "wddm=" + nom + ",prueba,apagar,charla" + opc + " sinsmp" + comun) + \
         entrada("3. La misma prueba SIN apagar al acabar (para leer la pantalla con calma)", "wddm=" + nom + ",prueba,charla" + opc + comun)
# [W3] con WDDM_OPC (las interrupciones de verdad, quedarse en marcha...): una cuarta, como antes de eso
if opc:
    nuevas += entrada("4. La prueba como la anterior a esta (sin interrupciones de verdad; si la 1 va peor que la otra vez)", "wddm=" + nom + ",prueba,apagar,charla,sinmsi" + comun)
s = s[:a] + nuevas + s[a:]
s = s.replace("set timeout=5\n", "set timeout=8\n", 1)
open(p, "w", encoding="utf-8").write(s)
PY
mcopy -o -i "$I@@$((e1 * 512))" "$S/grub.cfg" ::boot/grub/grub.cfg
# el driver, a la carpeta «drivers» de la casa
mmd -i "$I@@$((c3 * 512))" ::drivers 2> /dev/null || true
mcopy -o -i "$I@@$((c3 * 512))" "$SYS" "::drivers/$MAY.SYS"
mcopy -o -i "$I@@$((c3 * 512))" "$INF" "::drivers/$MAY.INF"
echo "hecha: $I"
