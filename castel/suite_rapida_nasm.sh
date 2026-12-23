#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# suite_rapida_nasm.sh - NASM con memoria, para la suite rápida (suite_rapida.sh).
#
# La suite rápida lo pone delante en el PATH con el nombre «nasm». Casi todas
# las partes de pruebas.sh compilan otra vez el núcleo (nucleo32/semilla.cas:
# 6,5 MB de ensamblador) y NASM tarda minutos en cada una; con 90 partes a la
# vez, es la mayor parte del tiempo de la batería. Aquí se ensambla una vez:
#
#   - solo la forma sencilla «nasm -f FORMATO ENTRADA -o SALIDA» (en cualquier
#     orden; -fbin y -oSALIDA también). Cualquier otra opción (-I, -D, -l, -M…)
#     va directa al NASM de verdad, sin memoria;
#   - solo si la entrada no trae nada de fuera (%include, incbin, %pathsearch,
#     %depend: si sale esa palabra en cualquier sitio, aunque sea en un texto,
#     va directa): así lo ensamblado depende solo de la entrada;
#   - la clave es la suma SHA-256 de la versión de NASM, el formato y el
#     contenido entero de la entrada: si cambia un octeto, otra clave;
#   - solo se guarda lo que sale bien (código 0), con lo que NASM dice por la
#     salida de errores (los avisos), que se repite al cogerlo hecho con el
#     nombre de la entrada de esa vez (no el de la primera);
#   - dos partes que piden lo mismo a la vez: la segunda espera a la primera
#     (flock) y lo coge hecho, en vez de ensamblarlo también;
#   - las entradas pequeñas (menos de NASM_MINIMO octetos, 100000 si no se
#     dice) van directas: no merece la pena.
#
# NASM_MEMORIA=carpeta (obligatoria) y NASM_REAL=/ruta/al/nasm (si no, el
# primer nasm del PATH que no sea este). NASM_TRAZA=archivo: una línea por
# llamada («hecho», «nuevo» o «directo»), para medir.
set -u
YO=$(readlink -f "$0")
REAL=${NASM_REAL:-}
if [ -z "$REAL" ]; then
  IFS=: read -r -a dirs <<< "$PATH"
  for d in "${dirs[@]}"; do
    [ -x "$d/nasm" ] || continue
    [ "$(readlink -f "$d/nasm")" = "$YO" ] && continue
    REAL=$d/nasm; break
  done
fi
[ -n "$REAL" ] || { echo "suite_rapida_nasm.sh: no encuentro el NASM de verdad" >&2; exit 127; }
traza() { [ -n "${NASM_TRAZA:-}" ] && printf '%s %s %s\n' "$1" "$(date +%s)" "${2:-}" >> "$NASM_TRAZA"; return 0; }
directo() { traza directo "${ent:-}"; exec "$REAL" "$@"; }
C=${NASM_MEMORIA:-}
[ -n "$C" ] || directo "$@"
f= ent= sal=
n=$#; a=("$@"); i=0
while [ $i -lt $n ]; do
  x=${a[$i]}
  case $x in
    -f) i=$((i + 1)); [ $i -lt $n ] || directo "$@"; f=${a[$i]} ;;
    -f?*) f=${x#-f} ;;
    -o) i=$((i + 1)); [ $i -lt $n ] || directo "$@"; sal=${a[$i]} ;;
    -o?*) sal=${x#-o} ;;
    -*) directo "$@" ;;
    *) [ -z "$ent" ] || directo "$@"; ent=$x ;;
  esac
  i=$((i + 1))
done
[ -n "$f" ] && [ -n "$ent" ] && [ -n "$sal" ] && [ -f "$ent" ] || directo "$@"
[ "$(stat -c %s "$ent")" -ge "${NASM_MINIMO:-100000}" ] || directo "$@"
LC_ALL=C grep -qiE '%[[:space:]]*(include|pathsearch|depend)|incbin' "$ent" && directo "$@"
mkdir -p "$C" 2> /dev/null
ver=${NASM_VERSION_MEMORIA:-$("$REAL" -v 2>&1)}
k=$( { printf '%s\n%s\n' "$ver" "$f"; cat "$ent"; } | sha256sum | cut -c1-64)
coge() {    # lo guardado, a la salida (y lo que dijo NASM, a la salida de errores)
  cp "$C/$k.bin" "$sal.suite$$" && mv -f "$sal.suite$$" "$sal" || return 1
  if [ -s "$C/$k.err" ]; then local e; e=$(cat "$C/$k.err"); printf '%s\n' "${e//@@ENTRADA@@/"$ent"}" >&2; fi
  return 0
}
if [ -f "$C/$k.bin" ] && coge; then traza hecho "$ent"; exit 0; fi
exec 9> "$C/$k.lock"
flock 9
if [ -f "$C/$k.bin" ] && coge; then traza hecho "$ent"; exit 0; fi
traza nuevo "$ent"
"$REAL" "$@" 2> "$C/$k.err.$$"
r=$?
cat "$C/$k.err.$$" >&2
if [ $r = 0 ] && [ -f "$sal" ]; then
  e=$(cat "$C/$k.err.$$"); rm -f "$C/$k.err.$$"
  if [ -n "$e" ]; then printf '%s\n' "${e//"$ent"/"@@ENTRADA@@"}" > "$C/$k.err.$$"; else : > "$C/$k.err.$$"; fi
  mv -f "$C/$k.err.$$" "$C/$k.err"
  cp "$sal" "$C/$k.bin.$$" && mv -f "$C/$k.bin.$$" "$C/$k.bin"
else
  rm -f "$C/$k.err.$$"
fi
exit $r
