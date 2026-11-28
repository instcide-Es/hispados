#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/usuarios/hazusuarios.sh SALIDA - Hispa-64, etapa 13
# (docs/64/HISPA-64.md, sección 31): USUARIOS (las cuentas), ADMIN (como
# administrador) y ENTRAR (la entrada en la consola), con musl (estáticos),
# cuentas.c y monocypher (Argon2id), y la ui de instalar (texto o ventana).
# Lo llama hazventanas.sh al acabar (con sus objetos, en build/ventanas-obj,
# y los de hazinstalar.sh, en build/instalar-obj). Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazusuarios.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
OFI=$R/castel/nucleo32/oficina
O=$R/build/ventanas-obj
I=$R/build/instalar-obj
U=$R/build/usuarios-obj
MC=$R/terceros/monocypher
mkdir -p "$U" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
INC="-I$OFI/comun -I$AQUI -I$AQUI/../instalar -I$MC"
COMUN="$O/comun_texto.o $O/comun_ttf.o $O/comun_letras.o $O/comun_lienzo.o $O/letras_dejavu.o $O/so_hispa64.o"
for f in $COMUN "$I/ui.o" "$O/cuentas.o" "$O/monocypher_cu.o"; do [ -f "$f" ] || { echo "hazusuarios: falta $f (hazventanas.sh, hazinstalar.sh)" >&2; exit 1; }; done
compila() {   # FUENTE OBJETO
  local c=$1 o=$2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ "$AQUI/cuentas.h" -nt "$o" ] || [ "$AQUI/../instalar/ui.h" -nt "$o" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $W $INC -c "$c" -o "$o"
  fi
}
CU="$O/cuentas.o $O/monocypher_cu.o"
# (la capa «so» sin su main: ADMIN quiere argv tal cual)
[ -f "$U/so_sinmain.o" ] && [ "$U/so_sinmain.o" -nt "$OFI/comun/so_hispa64.c" ] || "$M" $CF -w -I"$OFI/comun" -I"$AQUI/../ventanas" -Dmain=so_hispa64_main -c "$OFI/comun/so_hispa64.c" -o "$U/so_sinmain.o"
COMUN_A=$(echo "$COMUN" | sed "s|$O/so_hispa64.o|$U/so_sinmain.o|")
compila "$AQUI/usuarios.c" "$U/usuarios.o"
compila "$AQUI/admin.c" "$U/admin.o"
compila "$AQUI/entrar.c" "$U/entrar.o"
# shellcheck disable=SC2086
"$M" -static -o "$S/USUARIOS" "$U/usuarios.o" $CU
# shellcheck disable=SC2086
"$M" -static -o "$S/ADMIN" "$U/admin.o" "$I/ui.o" $CU $COMUN_A -lm
# shellcheck disable=SC2086
"$M" -static -o "$S/ENTRAR" "$U/entrar.o" $CU
HECHOS="USUARIOS ADMIN ENTRAR"
for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
echo "hechos: $HECHOS"
