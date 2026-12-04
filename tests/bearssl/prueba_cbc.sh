#!/bin/bash
# BearSSL (terceros/bearssl, src y src64): cbc_check_length (BearSSL 7bea48e,
# ANT-2026-45SRWS4Q) no deja pasar un registro CBC que no es múltiplo del
# bloque (curl, con br_ssl_client_init_full, ofrece CBC). Con ASan.
set -u
AQUI=$(dirname "$(readlink -f "$0")"); B=$(readlink -f "$AQUI/../../terceros/bearssl"); T=$(mktemp -d); trap 'rm -rf $T' EXIT
gcc -O1 -fsanitize=address -I$B/inc -I$B/src -o $T/p "$AQUI/prueba_cbc.c" $B/src/*.c $B/src64/*.c || exit 1
if $T/p; then echo "  OK   CBC: un registro de 65 octetos (no múltiplo de 16) no vale; uno de 64, sí"; else echo "  FAIL CBC: $($T/p)"; exit 1; fi
