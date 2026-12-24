#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# suite_rapida_pruebas.sh - las pruebas del propio lanzador de la suite rápida
# (castel/suite_rapida.sh), en lo que toca a borrar y parar como root:
#
#   SR-1  una carpeta con nombre raro («…/suite-rapida-x/../..», con espacios,
#         con comodines) se rechaza y no se borra nada;
#
# Corren en ESTE equipo (sin QEMU; unos segundos), con una raíz de mentira en
# /tmp (SUITE_RAPIDA_RAIZ) en vez de /mnt/castelpc, y con un «sudo» de mentira
# delante en el PATH: lo que en el PC haría root lo hace aquí el usuario de
# siempre, en sus propias carpetas y con sus propios procesos (así las pruebas
# no borran ni paran nada como root, y no hace falta sudo). Se pueden correr
# como un usuario cualquiera, también en el PC.
#
#   castel/suite_rapida_pruebas.sh        → «== N bien, M mal ==», código 0 si todo bien
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
L=$AQUI/suite_rapida.sh
bien=0 mal=0
ok() { echo "  OK   $*"; bien=$((bien + 1)); }
ko() { echo "  FAIL $*"; mal=$((mal + 1)); }
RAIZ=$(mktemp -d /tmp/srprueba.XXXXXX) || exit 3
BIN=$(mktemp -d /tmp/srprueba-bin.XXXXXX) || exit 3
export SUITE_RAPIDA_RAIZ=$RAIZ
# el sudo de mentira: «sudo -n VAR=x orden…» → «env VAR=x orden…», sin cambiar de usuario
printf '#!/bin/bash\n[ "${1:-}" = -n ] && shift\nexec env "$@"\n' > "$BIN/sudo"; chmod +x "$BIN/sudo"
export PATH=$BIN:$PATH
[ "$(sudo -n id -u)" = "$(id -u)" ] || { echo "el sudo de mentira no va"; exit 3; }
fin() { rm -rf --one-file-system -- "$RAIZ" "$BIN"; }
trap fin EXIT
# las funciones del lanzador, sin lanzar nada
funciones() { sed -n "/^$1() {/,/^}/p" "$L"; }
eval "$(funciones carpeta_buena; funciones borra)"
lista() { (cd "$RAIZ" && find . | LC_ALL=C sort); }

echo "== SR-1: las carpetas raras no se borran (raíz de mentira: $RAIZ) =="
mkdir -p "$RAIZ/suite-rapida-canario/base" "$RAIZ/suite-rapida-a b" "$RAIZ/fuera"
echo pío > "$RAIZ/suite-rapida-canario/canario"; echo pío > "$RAIZ/suite-rapida-a b/canario"; echo pío > "$RAIZ/fuera/canario"
antes=$(lista)
malas=("$RAIZ/suite-rapida-x/../.." "$RAIZ/suite-rapida-x/.." "$RAIZ/suite-rapida-a b" "$RAIZ/suite-rapida-*"
       "$RAIZ/suite-rapida-canario/../fuera" "$RAIZ/suite-rapida-canario/1/.." "$RAIZ/suite-rapida-" "$RAIZ/suite-rapida-canario/"
       "$RAIZ/suite-rapida-x;rm" "$RAIZ/../suite-rapida-x" "/tmp/suite-rapida-x" "" "$RAIZ/suite-rapida-canario/1 2")
for m in "${malas[@]}"; do
  carpeta_buena "$m" parte && ko "carpeta_buena acepta «$m»" || ok "carpeta_buena no acepta «$m»"
  borra "$m" 2> /dev/null && ko "borra «$m» dice que sí" || ok "borra «$m»: no"
  bash "$L" mata "$m" 2> /dev/null && ko "mata «$m» dice que sí" || ok "mata «$m»: no"
  bash "$L" corre "$m" 1 1 > /dev/null 2>&1 && ko "corre «$m» dice que sí" || ok "corre «$m»: no"
  bash "$L" parte "$m" 1 errores 60 0 7 > /dev/null 2>&1 && ko "parte «$m» dice que sí" || ok "parte «$m»: no"
done
# con la carpeta buena pero el resto malo: la parte («1/../..»), el nombre, el plazo
for a in "1 errores 60 0 1/../.." "1 errores 60 0 ../fuera" "1 ../x 60 0 7" "1 errores 6;0 0 7" "3 errores 60 0 7" "1 errores 60 x 7"; do
  bash "$L" parte "$RAIZ/suite-rapida-canario" $a > /dev/null 2>&1 && ko "parte con «$a» dice que sí" || ok "parte con «$a»: no"
done
[ "$(lista)" = "$antes" ] && ok "no se ha borrado ni creado nada en la raíz ($(echo "$antes" | wc -l) entradas, iguales)" || ko "algo ha cambiado en la raíz: $(diff <(echo "$antes") <(lista) | tr '\n' ' ')"
carpeta_buena "$RAIZ/suite-rapida-123456" && carpeta_buena "$RAIZ/suite-rapida-123456/12" parte && ! carpeta_buena "$RAIZ/suite-rapida-123456/12" \
  && ok "las buenas sí: suite-rapida-123456 y, como parte, suite-rapida-123456/12" || ko "carpeta_buena no acepta las buenas"
mkdir -p "$RAIZ/suite-rapida-borrable/1/t"; echo x > "$RAIZ/suite-rapida-borrable/1/t/x"
borra "$RAIZ/suite-rapida-borrable/1" && [ ! -e "$RAIZ/suite-rapida-borrable/1" ] && [ -d "$RAIZ/suite-rapida-borrable" ] && ok "borra una parte buena (y solo ella)" || ko "borra no borra una parte buena"
borra "$RAIZ/suite-rapida-borrable" && [ ! -e "$RAIZ/suite-rapida-borrable" ] && ok "borra una carpeta buena" || ko "borra no borra una carpeta buena"
if git -C "$AQUI" rev-parse > /dev/null 2>&1; then
  SUITE_RAPIDA_RAIZ="$RAIZ/x/../.." bash "$L" -j 1 errores > "$RAIZ/fuera/lanzador.txt" 2>&1; r=$?
  [ $r = 3 ] && grep -q 'SUITE_RAPIDA_RAIZ rara' "$RAIZ/fuera/lanzador.txt" && ok "el lanzador no acepta SUITE_RAPIDA_RAIZ=…/x/../.. (código 3)" || ko "el lanzador con una raíz rara: código $r: $(head -2 "$RAIZ/fuera/lanzador.txt")"
  rm -f "$RAIZ/fuera/lanzador.txt"
else
  echo "  (fuera del repositorio: sin la prueba del lanzador con una raíz rara)"
fi

echo "== $bien bien, $mal mal =="
exit $((mal > 0))
