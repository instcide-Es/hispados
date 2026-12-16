#!/bin/bash
# tailscale/prueba_control.sh - (0.8.30) hace y corre prueba_control.c en
# Linux (gcc -m32: hace falta gcc-multilib). Dice «bien: ...» / «mal: ...».
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
A=$(dirname "$(readlink -f "$0")"); R=$A/../../..
T=${TMPDIR:-/tmp}/prueba_control.$$
mkdir -p $T
if ! gcc -m32 -O1 -w -DHISPA_PRUEBA -I $A -I $A/../hispac -I $A/../wg -I $R/terceros/monocypher -o $T/p $A/prueba_control.c $A/json.c \
     $R/terceros/monocypher/monocypher.c $A/../hispac/cripto.c $A/../hispac/hispa.c \
     -Wl,--wrap=h_tics,--wrap=h_recibir,--wrap=h_enviar,--wrap=h_resolver,--wrap=h_conectar,--wrap=h_conectar_seguro,--wrap=h_cerrar_red,--wrap=h_azar,--wrap=h_apunta,--wrap=h_texto_error_red > $T/c.txt 2>&1; then
  echo "mal: prueba_control.c no compila: $(grep -m3 error $T/c.txt | tr '\n' ' ')"; rm -rf $T; exit 1
fi
timeout 60 $T/p; r=$?
[ $r = 0 ] || echo "mal: prueba_control acaba con $r"
rm -rf $T
