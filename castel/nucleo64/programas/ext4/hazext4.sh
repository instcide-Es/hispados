#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/ext4/hazext4.sh SALIDA
# Hace E4MIRA (e4mira.cas): el lector de ext2/3/4 del núcleo (ext464.cas, el
# mismo archivo) como programa de Linux, con el disco y el montón de mentira
# de anfitrion/. Castel busca los módulos primero al lado de quien los pide:
# por eso se junta todo en SALIDA/fuente (ext464.cas, copiado, encuentra ahí
# el Discos64 y el Monton64 de mentira y no los del núcleo).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
N=$(cd "$AQUI/../.." && pwd)
C=$(dirname "$N")
S=$1
[ -n "$S" ] || { echo "uso: hazext4.sh SALIDA" >&2; exit 2; }
mkdir -p "$S/fuente"; S=$(cd "$S" && pwd)
cp "$N/ext464.cas" "$AQUI/e4mira.cas" "$AQUI/anfitrion/discos64.cas" "$AQUI/anfitrion/monton64.cas" "$S/fuente/"
python3 -I "$C/ccastel.py" "$S/fuente/e4mira.cas" -o "$S/e4mira.asm" -I "$C/biblioteca64/linux"
nasm -f bin "$S/e4mira.asm" -o "$S/E4MIRA"
chmod +x "$S/E4MIRA"
echo "hechos: E4MIRA"
