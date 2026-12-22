#!/bin/bash
# hacer_anfitrion.sh - compila las pruebas de SMB.BIN en el anfitrión (con ASan y UBSan).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
SMB=$(dirname "$AQUI")
RAIZ=$(cd "$SMB/../../.." && pwd)
B=$RAIZ/terceros/bearssl/src
SAL=${1:-$AQUI/obj}
mkdir -p "$SAL"
CC="gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wno-unused-function -I$RAIZ/terceros/bearssl/inc -I$B -I$SMB"
BEAR="$B/aes_common.c $B/aes_big_enc.c $B/aes_big_ctr.c $B/ghash_ctmul32.c $B/sha2small.c $B/sha2big.c $B/hmac.c $B/dec32be.c $B/enc32be.c $B/dec64be.c $B/enc64be.c"
BASE="$SMB/cripto.c $SMB/nombres.c $SMB/ntlm.c $AQUI/anfitrion.c $BEAR"
$CC -o "$SAL/vectores" "$AQUI/vectores.c" $BASE
$CC -o "$SAL/cliente" "$AQUI/cliente_anfitrion.c" "$SMB/smb2.c" $BASE
for f in "$AQUI"/fuzz_*.c; do
	[ -e "$f" ] || continue
	n=$(basename "$f" .c)
	extra=""
	[ -e "$SMB/descubre.c" ] && extra="$extra $SMB/descubre.c"
	[ -e "$SMB/rpc.c" ] && extra="$extra $SMB/rpc.c"
	$CC -o "$SAL/$n" "$f" "$SMB/smb2.c" $extra $BASE
done
