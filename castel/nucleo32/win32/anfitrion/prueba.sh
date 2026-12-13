#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/win32/anfitrion/prueba.sh CARPETA [ARNÉS...]
# (AUDITORÍA 0.8.25) Los arneses de anfitrión de WIN32.BIN: cada uno incluye
# un archivo de nucleo32/win32 (o de w32/dx) entero y lo prueba en Linux, en
# 32 bits, con ASan y UBSan (gcc -m32: gcc-multilib), con lo que se leía o
# se escribía fuera en la auditoría del 12/12/2026 y con datos al azar. Lo
# de fuera que no se usa lo deja sin resolver el enlazador. Lo llama la
# parte win32 de castel/pruebas.sh; dice «BIEN ...»/«MAL ...» por cada cosa
# y, al final, «anfitrion: N arneses, M mal».
set -u
AQUI=$(dirname "$(readlink -f "$0")")
W=$(readlink -f "$AQUI/..")
RAIZ=$(readlink -f "$W/../../..")
O=$(readlink -f "${1:?uso: prueba.sh CARPETA [ARNÉS...]}")
shift
mkdir -p "$O"
ARNESES=${*:-ver lnk uni sa ttc il carga rs tv}
export ASAN_OPTIONS=detect_leaks=0:allocator_may_return_null=1 UBSAN_OPTIONS=print_stacktrace=1
CF="-m32 -g -O1 -fno-builtin -fno-strict-aliasing -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined -w -I$W -I$RAIZ/w32/dx -I$RAIZ/w32"
LF="-Wl,--unresolved-symbols=ignore-all"
n=0 m=0
for a in $ARNESES; do
  n=$((n + 1))
  args=()
  case $a in
    ver) python3 -I -c "
import sys
sys.path.insert(0, sys.argv[1])
import rcmini
open(sys.argv[2], 'wb').write(rcmini.version('1.2.3.4', 'Prueba', 'Producto'))
" "$RAIZ/tools" "$O/v.bin" && args=("$O/v.bin") ;;
    ttc) python3 -I "$RAIZ/tests/juegos/haz_ttf.py" "$O/PRUEBA.TTF" && args=("$O/PRUEBA.TTF") ;;
  esac
  if ! gcc $CF "$AQUI/$a.c" -o "$O/$a" $LF > "$O/$a.gcc" 2>&1; then
    echo "MAL $a: no compila: $(grep -m 3 -i error "$O/$a.gcc" | tr '\n' ' ')"
    m=$((m + 1))
    continue
  fi
  timeout 300 "$O/$a" "${args[@]}" > "$O/$a.txt" 2>&1
  r=$?
  grep '^BIEN \|^MAL ' "$O/$a.txt"
  if [ $r != 0 ] || grep -q 'ERROR: AddressSanitizer\|runtime error:' "$O/$a.txt"; then
    echo "MAL $a: ha acabado con $r: $(grep -m 1 'ERROR: AddressSanitizer\|runtime error:' "$O/$a.txt")"
    grep -A 6 'ERROR: AddressSanitizer\|runtime error:' "$O/$a.txt" | grep '^    #[0-4] ' | head -5
    m=$((m + 1))
  fi
done
echo "anfitrion: $n arneses, $m mal"
[ $m = 0 ]
