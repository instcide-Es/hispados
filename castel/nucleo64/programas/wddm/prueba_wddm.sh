#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/wddm/prueba_wddm.sh CARPETA_DEL_DRIVER [MODO] [APARATO_QEMU]
# Hispa-64, WDDMD, etapa W0: el banco de pruebas. Arranca en QEMU un Linux
# pelado (el núcleo de este equipo y, de /init, nuestro wddmd) con la
# gráfica virtual, carga el driver de WINDOWS de esa gráfica (viogpudo.sys
# de Red Hat, de virtio-win: licencia BSD; no va en el repositorio), le hace
# poner un modo y pintar la carta de ajuste, y comprueba en una captura de
# la pantalla de QEMU que lo pintado es lo que se mandó.
#   CARPETA_DEL_DRIVER: donde están viogpudo.sys y viogpudo.inf
#     (de virtio-win.iso: /viogpudo/w10/amd64/)
#   MODO: 1024x768 por omisión.   APARATO_QEMU: virtio-gpu-pci por omisión.
# Hay que ser root (lee /boot/vmlinuz-*). QEMU va sin ventana y en su propio
# grupo de procesos; al acabar se mata ese grupo y nada más.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../../.." && pwd)
DRV=${1:?uso: prueba_wddm.sh CARPETA_DEL_DRIVER [MODO] [APARATO_QEMU]}
MODO=${2:-1024x768}
APARATO=${3:-virtio-gpu-pci}
SYS=$(ls "$DRV"/*.sys 2>/dev/null | head -1); INF=$(ls "$DRV"/*.inf 2>/dev/null | head -1)
[ -f "$SYS" ] && [ -f "$INF" ] || { echo "prueba_wddm: en $DRV no hay un .sys y un .inf"; exit 2; }
NUCLEO=${NUCLEO:-/boot/vmlinuz-$(uname -r)}
[ -r "$NUCLEO" ] || { echo "prueba_wddm: no se puede leer $NUCLEO (hay que ser root)"; exit 2; }
BIEN=0; MAL=0
ok() { echo "  bien: $1"; BIEN=$((BIEN + 1)); }
mal() { echo "  MAL:  $1"; MAL=$((MAL + 1)); }

"$AQUI/hazwddm.sh" "$RAIZ/build/wddm" >/dev/null || { echo "prueba_wddm: no compila"; exit 2; }
T=$(mktemp -d /tmp/wddm-banco.XXXXXX)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/raiz"
cp "$RAIZ/build/wddm/wddmd" "$T/raiz/init"; cp "$SYS" "$T/raiz/driver.sys"; cp "$INF" "$T/raiz/driver.inf"
(cd "$T/raiz" && find . | cpio -o -H newc 2>/dev/null | gzip -1) > "$T/inicio.gz"

if [ -z "${SOLO_QEMU:-}" ]; then
    echo "== [WDDM W0] lo nuestro, sin driver ni tarjeta =="
    "$RAIZ/build/wddm/wddmd" --prueba > "$T/prueba.log" 2>&1 && ok "wddmd --prueba ($(grep -c "  bien:" "$T/prueba.log") comprobaciones: CR8, GS, printf, sucesos, listas, registro, arena)" \
        || { mal "wddmd --prueba"; grep "MAL" "$T/prueba.log" | sed 's/^/    /'; }
    "$RAIZ/build/wddm/wddmd" --mira "$SYS" | grep -q "faltan 0$" && ok "el informe del driver: no le falta nada" || mal "el informe del driver"
    head -c 4096 /dev/urandom > "$T/basura.sys"; printf 'MZ' | dd of="$T/basura.sys" conv=notrunc 2>/dev/null
    "$RAIZ/build/wddm/wddmd" --mira "$T/basura.sys" > "$T/basura.log" 2>&1; [ $? = 1 ] && grep -q "no es un PE\|tamaño raro" "$T/basura.log" && ok "un archivo que no es un driver se rechaza sin romperse" || mal "un archivo que no es un driver"
    # un driver al que le falta algo: el mismo, con el nombre de una importación cambiado
    python3 -I - "$SYS" "$T/falta.sys" <<'PY'
import sys
d = open(sys.argv[1], 'rb').read(); assert b'KeSetEvent\0' in d
open(sys.argv[2], 'wb').write(d.replace(b'KeSetEvent\0', b'KeSetEvenX\0', 1))
PY
    "$RAIZ/build/wddm/wddmd" --mira "$T/falta.sys" > "$T/falta.log" 2>&1
    grep -q "falta: KeSetEvenX de ntoskrnl.exe" "$T/falta.log" && grep -q "faltan 1$" "$T/falta.log" && ok "a un driver que pide algo que no hay se le dice qué le falta" || mal "el informe de lo que falta"
fi
echo "== [WDDM W0] $(basename "$SYS") en QEMU ($APARATO), modo $MODO =="
ACEL=tcg; [ -w /dev/kvm ] && ACEL=kvm:tcg
setsid qemu-system-x86_64 -machine accel=$ACEL -m 512 -display none -vga none -device "$APARATO" \
    -kernel "$NUCLEO" -initrd "$T/inicio.gz" \
    -append "console=ttyS0 quiet loglevel=3 hugepages=40 panic=-1 wddm.modo=$MODO wddm.charla=${CHARLA:-1}" \
    -serial "file:$T/serie.log" -monitor "unix:$T/mon.sock,server,nowait" -no-reboot >/dev/null 2>&1 &
QPID=$!
fin() { kill -- -"$QPID" 2>/dev/null; wait "$QPID" 2>/dev/null; }
# Lo de la consola serie lo escribe wddmd, pero en su proceso corre el
# código del driver: no es una prueba, solo dice cuándo hacer la captura.
# wddmd escapa los saltos de línea del texto que viene del driver, así que
# solo cuentan las líneas que EMPIEZAN por «wddm: » y enteras. Lo que da el
# resultado es la captura de la pantalla, que la hace QEMU (fuera del
# alcance del driver): «LISTO» sin la carta de ajuste en pantalla es MAL.
LISTO="^wddm: LISTO ${MODO%x*} ${MODO#*x}\$"
for _ in $(seq 1 240); do
    tr -d '\r' < "$T/serie.log" 2>/dev/null | grep -q "$LISTO\|^wddm: MAL\$\|^wddm: PARADO: \|Kernel panic" && break
    kill -0 "$QPID" 2>/dev/null || break
    sleep 0.5
done
tr -d '\r' < "$T/serie.log" | grep "^wddm: " > "$T/wddm.log"
sed 's/^/    /' "$T/wddm.log"
[ -n "${GUARDA:-}" ] && cp "$T/serie.log" "$GUARDA.log"
if grep -q "$LISTO" "$T/wddm.log"; then echo "  (wddmd dice LISTO: se hace la captura)"; else
    mal "el driver no ha llegado a pintar"; tail -5 "$T/serie.log" | sed 's/^/    | /'; fin; echo "RESULTADO: $BIEN bien, $MAL mal"; exit 1; fi
grep -q "^wddm: driver .*, faltan 0\$" "$T/wddm.log" && ok "todas las funciones de Windows que pide el driver están" || mal "al driver le faltan funciones"
grep -q "^wddm: RESUMEN: .* conectada(s)" "$T/wddm.log" && ok "el driver dice sus salidas" || mal "sin salidas"

# la captura de la pantalla de QEMU (lo que de verdad ha llegado a la gráfica)
python3 -I - "$T/mon.sock" "$T/pantalla.ppm" <<'PY'
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(65536)
s.sendall(("screendump %s\n" % sys.argv[2]).encode()); time.sleep(1.5); s.close()
PY
fin
[ -n "${GUARDA:-}" ] && cp "$T/pantalla.ppm" "$GUARDA.ppm" 2>/dev/null
R=$(python3 -I - "$T/pantalla.ppm" "$MODO" <<'PY'
import sys
try: d = open(sys.argv[1], 'rb').read()
except OSError: print("sin captura"); sys.exit(0)
p = d.split(None, 4)
if p[0] != b'P6': print("captura rara"); sys.exit(0)
an, al, px = int(p[1]), int(p[2]), p[4]
ean, eal = map(int, sys.argv[2].split('x'))
if (an, al) != (ean, eal): print("tamaño %dx%d y no %dx%d" % (an, al, ean, eal)); sys.exit(0)
def en(x, y): o = (y * an + x) * 3; return px[o] << 16 | px[o + 1] << 8 | px[o + 2]
barras = [0xFFFFFF, 0xFFFF00, 0x00FFFF, 0x00FF00, 0xFF00FF, 0xFF0000, 0x0000FF, 0x202020]
mal = []
for i, c in enumerate(barras):
    x = an * i // 8 + an // 16
    if en(x, al // 3) != c: mal.append("barra %d: %06X y no %06X" % (i, en(x, al // 3), c))
if en(1, 1) != 0xFFFFFF or en(an - 2, al - 2) != 0xFFFFFF: mal.append("el marco")
x = an // 2; g = x * 255 // (an - 1)
if en(x, al * 7 // 8) != (g << 16 | g << 8 | g): mal.append("el degradado: %06X" % en(x, al * 7 // 8))
print("bien" if not mal else "; ".join(mal))
PY
)
[ "$R" = "bien" ] && ok "el driver ha puesto el modo y ha pintado: la pantalla de QEMU está a $MODO y enseña la carta de ajuste (8 barras, marco y degradado)" || mal "la captura: $R"
echo "RESULTADO: $BIEN bien, $MAL mal"
[ "$MAL" = 0 ]
