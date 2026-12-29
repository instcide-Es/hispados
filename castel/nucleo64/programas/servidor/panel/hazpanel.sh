#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/panel/hazpanel.sh SALIDA - el Panel Hispa
# (docs/64/PANEL.md): PANEL (PANELD, el ayudante, CRON y las copias), con la
# musl de build/musl (estático), cuentas.c y monocypher (Argon2id), SQLite (lo
# de importar de aaPanel) y la interfaz dentro (haz_estatico.py). Objetos en
# build/panel-obj; nice y sin -j. La última línea dice los que ha hecho.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazpanel.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
O=$R/build/panel-obj
U=$R/castel/nucleo64/programas/usuarios
MC=$R/terceros/monocypher
SQ=$R/terceros/sqlite
mkdir -p "$O" "$S"
CF="-std=gnu11 -O2 -g0 -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-format-zero-length -Wno-sign-compare"
INC="-I$AQUI -I$U -I$MC -I$SQ"
if [ ! -f "$O/sqlite3.o" ] || [ "$SQ/sqlite3.c" -nt "$O/sqlite3.o" ]; then
  nice "$M" -O2 -g0 -w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION=1 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DQS=0 -DSQLITE_OMIT_SHARED_CACHE=1 -c "$SQ/sqlite3.c" -o "$O/sqlite3.o"
fi
[ -f "$O/monocypher.o" ] && [ "$O/monocypher.o" -nt "$MC/monocypher.c" ] || nice "$M" -O2 -g0 -w -c "$MC/monocypher.c" -o "$O/monocypher.o"
python3 -I "$AQUI/haz_estatico.py" "$AQUI/estatico" "$O/estatico.c"
OBJ=""
for c in panel paneld ayudante ayu_sis ayu_webs ayu_mas ayu_cliente util totp qr primera; do
  # shellcheck disable=SC2086
  nice "$M" $CF $INC -c "$AQUI/$c.c" -o "$O/$c.o"
  OBJ="$OBJ $O/$c.o"
done
# shellcheck disable=SC2086
nice "$M" $CF $INC -c "$O/estatico.c" -o "$O/estatico.o"
# shellcheck disable=SC2086
nice "$M" $CF $INC -c "$U/cuentas.c" -o "$O/cuentas.o" -Wno-unused-result
# shellcheck disable=SC2086
nice "$M" -static -o "$S/PANEL" $OBJ "$O/estatico.o" "$O/cuentas.o" "$O/monocypher.o" "$O/sqlite3.o" -lm
strip --strip-unneeded "$S/PANEL"
echo "hechos: PANEL"
