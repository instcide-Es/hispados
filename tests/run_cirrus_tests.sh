#!/bin/bash
# Prueba de [CIRRUS] la Cirrus nativa y [BANCA] los modos por ventanas de
# Hispa Ventanas (docs/VENTANAS.md, «Tarjetas sin marco lineal»). Pedido de
# Carlos: un Compaq Armada 1130T (Cirrus GD-7548, VESA VBE 1.2 sin marco
# lineal ni EDID) salía en VGA de 640x480 y 16 colores.
#  1.ª (-vga cirrus, la 5446 de QEMU, con VBE 2.0 y marco lineal): /NATIVO
#     no hace caso del marco de VBE y escribe por la apertura del chip (la
#     BAR0 de PCI): la pantalla, igual que por el marco de VBE, en 256 y en
#     miles de colores; PANTALLA.TXT dice el camino y que la apertura se ha
#     comprobado.
#  2.ª (-vga cirrus con VBESIM: la VBE 1.2 del Armada, sus 9 modos sin marco
#     lineal y sin EDID): sin opciones, 800x600 y 256 colores por la
#     apertura de la Cirrus; también 800x600 en miles de colores;
#     Configuración › Resolución enseña 640x480 y 800x600.
#  3.ª (-vga std con VBESIM: sin Cirrus): la misma lista por la ventana de
#     64 KB (granularidad de 4 KB, la del Armada), igual que por el marco
#     lineal; /BANCA con 1024x768 de 32 y de 16 bits (granularidad de 64 KB).
#  4.ª (con HSPEMM, modo V86, «Juegos»): la Cirrus del Armada, igual.
# Deja capturas en build/cirrus_*.png (GUARDAR=carpeta las copia también).
# Cirrus native linear aperture and banked VBE modes test.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
B=build
T=$(mktemp -d)
CHK="python3 tests/tools/ventanas_check.py"
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
chk() { $CHK "$@" || fail=1; }
tam() { chk $T/$1.ppm tam $2 $3; }
# la pantalla de A es igual que la de B (sin la barra de arriba: la hora)
igual() { chk $T/$1.ppm igual 0 30 $3 $(( $4 - 30 )) $T/$2.ppm 0 30 ${5:-0}; }
pt() { if grep -qF -- "$1" $T/pt.txt; then ok "PANTALLA.TXT: $1"; else ko "PANTALLA.TXT sin «$1»"; sed 's/^/       | /' $T/pt.txt; fi; }
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.3}"; }
tecla() { local k; for k in "$@"; do mon "sendkey $k" 0.3; done; }
shot() { sleep 0.4; mon "screendump $T/$1.ppm" 0.6; }
send() { printf '%s\r' "$1"; sleep "${2:-1.5}"; }
muestra() { [ -f $T/$1.ppm ] && convert $T/$1.ppm $B/cirrus_$2.png && { [ -z "${GUARDAR:-}" ] || cp $B/cirrus_$2.png "$GUARDAR/"; }; }
# salir de Hispa Ventanas: Alt+F4 (cierra el Centro de programas) e Intro
# («Volver a Hispa-DOS»)
sale() { tecla alt-f4; sleep 1; tecla ret; sleep 3; }
run() {
  local tmo=$1; shift
  rm -f $T/mon
  timeout $tmo qemu-system-i386 -display none -serial stdio -monitor unix:$T/mon,server,nowait \
    -parallel none -m 32 "$@" > $T/raw 2>&1
  tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 > $T/log.txt
}
ptd() { mtype -i $T/f.img ::HISPADOS/PANTALLA.TXT 2>/dev/null | tr -d '\r' > $T/pt.txt; cp $T/pt.txt $T/pt_$1.txt; }
FLOP="-drive file=$T/f.img,format=raw,if=floppy,index=0 -boot a"
nasm -f bin -i tests/progs/ -o $T/VBESIM.COM tests/progs/vbesim.asm || { echo "  FAIL VBESIM"; exit 1; }
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nFILES=30\r\n' > $T/CONFIG.SYS
prepara() {
  cp "$IMG" $T/f.img
  mcopy -o -i $T/f.img ${1:-$T/CONFIG.SYS} ::CONFIG.SYS
  mcopy -o -i $T/f.img $T/VBESIM.COM ::VBESIM.COM
}

echo "== La Cirrus de QEMU (5446): /NATIVO, por la apertura del chip =="
prepara
{ sleep 6
  send 'A:\HISPADOS\HSPRATON' 2
  send 'VENTANAS /MODO:800x600x8' 7; shot r8; sale
  send 'VENTANAS /NATIVO /MODO:800x600x8' 7; shot n8; sale
  send 'VENTANAS /MODO:800x600x16' 7; shot r16; sale
  send 'VENTANAS /NATIVO /MODO:800x600x16' 7; shot n16; sale
  send 'ECHO TRAS-SALIR' 2
  mon quit
} | run 150 -vga cirrus $FLOP
ptd 1
tam r8 800 600
tam n8 800 600
igual n8 r8 800 600
tam n16 800 600
igual n16 r16 800 600
pt "Cirrus Logic por PCI: 1013:00B8"
pt "camino: Cirrus nativo (apertura lineal del chip)"
pt "Apertura lineal de la Cirrus comprobada: bien"
if grep -q "TRAS-SALIR" $T/log.txt; then ok "se sale a Hispa-DOS"; else ko "no ha vuelto a Hispa-DOS"; fi
muestra n16 qemu5446_nativo_16bits

echo "== El Armada 1130T (VBE 1.2 sin marco lineal ni EDID) en la Cirrus =="
prepara
{ sleep 6
  send 'A:\HISPADOS\HSPRATON' 2
  send 'A:\VBESIM' 2
  send 'VENTANAS' 7; shot a8; sale
  send 'VENTANAS /MODO:800x600x16' 7; shot a16; sale
  send 'VENTANAS /RESOL' 8; shot ares
  mon "mouse_move 300 200" 0.3
  sleep 1; shot ares2
  mon quit
} | run 120 -vga cirrus $FLOP
ptd 2
echo "-- sin opciones: 800x600 (sin EDID) y 256 colores, por la apertura --"
tam a8 800 600
igual a8 r8 800 600
pt "VESA VBE 1.2, memoria 960 KB, OEM: Cirrus Logic GD-7548 VGA"
pt "EDID: no"
pt "  0103 800x600x8 Cirrus"
pt "  0102 (no vale)"
pt "Elegido: modo 0103 800x600x8, camino: Cirrus nativo"
pt "Apertura lineal de la Cirrus comprobada: bien"
muestra a8 armada_800x600_256
echo "-- 800x600 en miles de colores --"
tam a16 800 600
igual a16 r16 800 600
muestra a16 armada_800x600_miles
echo "-- Configuración › Resolución: 640x480 y 800x600 --"
tam ares 800 600
chk $T/ares.ppm busca 0 0 800 600 0 9 "640 x 480" busca 0 0 800 600 0 9 "800 x 600" \
  busca 0 0 800 600 0 8 "Ahora: 800 x 600, 256 colores"
chk $T/ares.ppm nobusca 0 0 800 600 0 9 "1024 x 768"
muestra ares armada_resolucion

echo "== Sin Cirrus (-vga std) con la VBE del Armada: por ventanas =="
prepara
{ sleep 6
  send 'A:\HISPADOS\HSPRATON' 2
  send 'VENTANAS /MODO:800x600x8' 7; shot s8; sale
  send 'VENTANAS /MODO:800x600x16' 7; shot s16; sale
  send 'VENTANAS /MODO:1024x768x32' 7; shot s32; sale
  send 'VENTANAS /BANCA /MODO:1024x768x32' 7; shot g32; sale
  send 'VENTANAS /BANCA /MODO:1024x768x16' 7; shot g16; sale
  send 'VENTANAS /MODO:1024x768x16' 7; shot s1016; sale
  send 'A:\VBESIM' 2
  send 'VENTANAS' 7; shot b8; sale
  send 'VENTANAS /MODO:800x600x16' 7; shot b16; sale
  send 'ECHO TRAS-SALIR' 2
  mon quit
} | run 200 -vga std -global VGA.edid=off $FLOP
ptd 3
echo "-- la VBE del Armada: 800x600 por la ventana de 64 KB (granularidad de 4 KB) --"
tam b8 800 600
igual b8 s8 800 600
tam b16 800 600
igual b16 s16 800 600
pt "Sin Cirrus Logic por PCI"
pt "Elegido: modo 0114 800x600x16, camino: por ventanas, ventana de 64 KB, granularidad 4 KB"
pt "Por la ventana de VBE (4F05h)"
muestra b8 ventanas_800x600_256
echo "-- /BANCA: 1024x768 en 32 y 16 bits (granularidad de 64 KB) --"
tam g32 1024 768
igual g32 s32 1024 768
tam g16 1024 768
igual g16 s1016 1024 768
if grep -q "TRAS-SALIR" $T/log.txt; then ok "se sale a Hispa-DOS"; else ko "no ha vuelto a Hispa-DOS"; fi

echo "== Con HSPEMM (modo V86, «Juegos»): el Armada en la Cirrus =="
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS\r\nDOS=HIGH,UMB\r\nFILES=30\r\n' > $T/C2.SYS
prepara $T/C2.SYS
{ sleep 7
  send 'A:\HISPADOS\HSPRATON' 2
  send 'A:\VBESIM' 2
  send 'VENTANAS' 9; shot e8; sale
  send 'VENTANAS /MODO:800x600x16' 9; shot e16; sale
  send 'ECHO TRAS-SALIR' 2
  mon quit
} | run 120 -vga cirrus $FLOP
ptd 4
tam e8 800 600
igual e8 r8 800 600
tam e16 800 600
igual e16 r16 800 600
pt "Apertura lineal de la Cirrus comprobada: bien"
if grep -q "TRAS-SALIR" $T/log.txt; then ok "V86: se sale a Hispa-DOS"; else ko "V86: no ha vuelto a Hispa-DOS"; fi
[ -z "${GUARDAR:-}" ] || cp $T/pt_2.txt "$GUARDAR/PANTALLA-armada-cirrus.txt"
[ -z "${GUARDAR:-}" ] || cp $T/pt_3.txt "$GUARDAR/PANTALLA-armada-sin-cirrus.txt"

rm -rf $T
[ $fail -eq 0 ] && echo "== Cirrus y ventanas: todo bien ==" || echo "== Cirrus y ventanas: HAY FALLOS =="
exit $fail
