#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/tls13/haztls13.sh - Hispa-Servidor, fase 1,
# etapa 3: el TLS 1.3 poscuántico de Hispa-64 (X25519MLKEM768), con musl:
#   build/tls13-obj/libtls13.a   tls13.c, tls13_cripto.c, tls13_pem.c y
#                                ML-KEM-768 (castel/nucleo32/ssh/mlkem768.c)
#   build/tls13-obj/libbearssl13.a  BearSSL 0.6 (terceros/bearssl: src, src64,
#                                src64w y src64t), lo que usa tls13.c
#   SALIDA/MTLS                  la prueba (servidor y cliente; mtls.c)
# Estáticos: MTLS corre igual en Linux (las pruebas del anfitrión).
# Uso: haztls13.sh SALIDA   (la última línea dice los que ha hecho)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: haztls13.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
O=$R/build/tls13-obj
OB=$O/bearssl
mkdir -p "$O" "$OB" "$S"
BR=$R/terceros/bearssl
BI="-I$BR/inc -I$BR/src"
for f in "$BR"/src/*.c "$BR"/src64/*.c "$BR"/src64w/*.c "$BR"/src64t/*.c; do
  o=$OB/$(basename "$f" .c).o
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ]; then
    # shellcheck disable=SC2086
    nice "$M" -O2 -fPIC -fno-stack-protector $BI -c "$f" -o "$o"
    rm -f "$O/libbearssl13.a"
  fi
done
[ -f "$O/libbearssl13.a" ] || ar rcs "$O/libbearssl13.a" "$OB"/*.o
CF="-std=gnu11 -O2 -fPIC -g0 -Wall -Wextra -Wno-unused-parameter -Wno-unused-result"
INC="-I$AQUI -I$R/castel/nucleo32/ssh -I$BR/inc"
cambio=0
for c in tls13 tls13_cripto tls13_pem; do
  if [ ! -f "$O/$c.o" ] || [ "$AQUI/$c.c" -nt "$O/$c.o" ] || [ "$AQUI/tls13.h" -nt "$O/$c.o" ] || [ "$AQUI/tls13_dentro.h" -nt "$O/$c.o" ]; then
    # shellcheck disable=SC2086
    nice "$M" $CF $INC -c "$AQUI/$c.c" -o "$O/$c.o"; cambio=1
  fi
done
if [ ! -f "$O/mlkem768.o" ] || [ "$R/castel/nucleo32/ssh/mlkem768.c" -nt "$O/mlkem768.o" ]; then
  # shellcheck disable=SC2086
  nice "$M" $CF $INC -c "$R/castel/nucleo32/ssh/mlkem768.c" -o "$O/mlkem768.o"; cambio=1
fi
if [ $cambio = 1 ] || [ ! -f "$O/libtls13.a" ]; then rm -f "$O/libtls13.a"; ar rcs "$O/libtls13.a" "$O"/tls13.o "$O"/tls13_cripto.o "$O"/tls13_pem.o "$O"/mlkem768.o; fi
# shellcheck disable=SC2086
nice "$M" $CF $INC -static -o "$S/MTLS" "$AQUI/mtls.c" "$O/libtls13.a" "$O/libbearssl13.a"
strip --strip-unneeded "$S/MTLS"
echo "hechos: MTLS"
