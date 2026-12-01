#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas/capturas_seguridad.sh [CARPETA] - Hispa-64, tanda 7: SEGURIDAD en el
# anfitrión (con so_anfitrion.c de la oficina: la ventana en la memoria y un
# guion), en claro y en oscuro, a PNG; y el contraste de los colores
# (estilo_prueba). Deja las capturas en CARPETA (si no,
# /root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Seguridad-64).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
S=$(dirname "$AQUI")
R=$(cd "$S/../../../.." && pwd)
OFI=$R/castel/nucleo32/oficina/comun
D=${1:-/root/FTP/HispaDOS/Pruebas/Pendientes/Capturas/Seguridad-64}
T=$(mktemp -d /tmp/capseg.XXXXXX)
mkdir -p "$D"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
CF="-std=gnu11 -O1 -w -I$OFI -I$S/comun -I$R/terceros/miniz -I$R/terceros/stb"
L=$R/build/ventanas-obj/letras_dejavu.c
[ -f "$L" ] || python3 -I "$OFI/haz_letras.py" "$R/terceros/dejavu" "$T/letras_dejavu.c" && L=${L:-$T/letras_dejavu.c}
[ -f "$L" ] || L=$T/letras_dejavu.c
for c in texto ttf letras lienzo so_anfitrion; do nice gcc $CF -c "$OFI/$c.c" -o "$T/$c.o"; done
nice gcc $CF -c "$L" -o "$T/letras_dejavu.o"
nice gcc $CF -c "$S/ajustes/seguridad.c" -o "$T/seguridad.o"
nice gcc $CF -c "$S/comun/estilo.c" -o "$T/estilo.o"
nice gcc -o "$T/SEGURIDAD" "$T"/seguridad.o "$T"/estilo.o "$T"/texto.o "$T"/ttf.o "$T"/letras.o "$T"/lienzo.o "$T"/so_anfitrion.o "$T"/letras_dejavu.o -lm \
  && ok "SEGURIDAD se compila en el anfitrión (so_anfitrion.c)" || { ko "SEGURIDAD no se compila en el anfitrión"; exit 1; }
# el contraste de los dos temas
nice gcc -std=gnu11 -O1 -I"$S/comun" -o "$T/estilo_prueba" "$AQUI/estilo_prueba.c" "$S/comun/estilo.c" -lm
if "$T/estilo_prueba" > "$T/contraste.txt"; then ok "el contraste (WCAG): $(tail -1 "$T/contraste.txt")"; else ko "el contraste: $(grep MAL "$T/contraste.txt" | head -3 | paste -sd ' ')"; fi
# lo de mentira: lo guardado, lo que diría el núcleo y TAILSCALE
mkdir -p "$T/progs"
printf 'cortafuegos=si\ncf_ping=si\ncf_tunel=confia\nescudo=si\nsshd=si\nsshd_puerto=22\nsshd_desde=local\nsshd_contrasena=no\n' > "$T/seguridad.txt"
printf 'activo=si\nping=si\ntunel=confia\nbloqueados=17\npasados=3\nabrir=22/tcp:local\nbloqueado=4 tcp 203.0.113.9:51234>23 eth0\n' > "$T/cf.txt"
cat > "$T/progs/TAILSCALE" <<'TS'
#!/bin/sh
if [ "$1" = equipos ]; then
  echo "mac3|100.101.7.20|en línea|linux|999 (túnel hecho)"
  echo "movil-carlos|100.101.7.31|en línea|android|999"
  echo "servidor-asociacion|100.101.7.44|desconectado|linux|999"
  exit 0
fi
echo "Este equipo: 100.101.7.12  portatil-albinyana.tail1234.ts.net"
echo "Relevo DERP de casa: 14 Madrid"
echo
echo "Los equipos de la red:"
echo "  100.101.7.20     mac3                     en línea       linux"
echo "  100.101.7.31     movil-carlos             en línea       android"
echo "  100.101.7.44     servidor-asociacion      desconectado   linux"
TS
chmod +x "$T/progs/TAILSCALE"
for tema in claro oscuro; do
  printf 'captura seguridad-%s\ntecla tab\ntecla tab\ncaptura seguridad-%s-foco\ncerrar\n' "$tema" "$tema" > "$T/guion"
  OFI_TEMA=$tema OFI_GUION="$T/guion" OFI_CAPTURAS="$T" HISPA_SEGURIDAD="$T/seguridad.txt" HISPA_CORTAFUEGOS="$T/cf.txt" HISPA_PROGS="$T/progs" \
    "$T/SEGURIDAD" --ventana > "$T/sal-$tema.txt" 2>&1
  for c in seguridad-$tema seguridad-$tema-foco; do
    if [ -s "$T/$c.ppm" ] && python3 -I "$AQUI/ppm2png.py" "$T/$c.ppm" "$D/$c.png"; then ok "la captura $c.png ($(stat -c %s "$D/$c.png") octetos)"; else ko "no sale la captura $c"; fi
  done
done
# la orden, en el anfitrión
HISPA_SEGURIDAD="$T/seguridad.txt" HISPA_CORTAFUEGOS="$T/cf.txt" HISPA_PROGS="$T/progs" "$T/SEGURIDAD" > "$T/orden.txt" 2>&1
if grep -q "Cortafuegos: \[OK\] encendido" "$T/orden.txt" && grep -q "abierto: 22/tcp, desde la red de casa" "$T/orden.txt" && grep -q "solo con llave" "$T/orden.txt"; then
  ok "SEGURIDAD (la orden) dice cómo está: el cortafuegos, lo abierto, SSH"
else ko "SEGURIDAD (la orden): $(head -5 "$T/orden.txt" | paste -sd '|')"; fi
HISPA_SEGURIDAD="$T/seguridad.txt" "$T/SEGURIDAD" pon cortafuegos=talvez > "$T/pon.txt" 2>&1; c=$?
if [ $c = 1 ] && grep -q "no vale" "$T/pon.txt"; then ok "SEGURIDAD pon con un valor malo: no lo guarda"
# [0.14] (sin root, en el anfitrión: lo primero que mira es ser administrador)
elif [ "$(id -u)" != 0 ] && [ $c = 1 ] && grep -q "hace falta ser administrador" "$T/pon.txt"; then ok "SEGURIDAD pon sin ser administrador (el anfitrión sin root): no lo guarda"; else ko "SEGURIDAD pon con un valor malo: código $c, $(cat "$T/pon.txt")"; fi
echo "capturas de SEGURIDAD: $BIEN bien, $MAL mal (en $D)"
rm -rf "$T"
[ $MAL = 0 ]
