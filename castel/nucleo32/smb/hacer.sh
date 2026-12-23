#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/smb/hacer.sh SALIDA
# Hace SMB.BIN, el servicio de las unidades de red de Hispa-Pentium
# (docs/PENTIUM.md, «Las unidades de red (SMB) y el Entorno de red»):
# servicio.c, smb2.c, ntlm.c, cripto.c, nombres.c, perdidos.c, descubre.c y rpc.c de aquí,
# libc.c de TLS.BIN y lo de BearSSL 0.6 que hace falta (AES, GHASH, SHA-2 y
# HMAC; terceros/bearssl, licencia MIT), enlazado para 0x40000000 como
# programa del anillo 3 (como TLS.BIN, tls/hacer.sh). Los objetos, en
# build/smb-pentium/. Necesita gcc (con -m32), nasm, ld y objcopy.
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../..")
SAL=$(readlink -f "${1:?uso: hacer.sh SALIDA}")
cd "$RAIZ"
O=build/smb-pentium
mkdir -p $O/bearssl
BF="-m32 -std=gnu11 -march=i586 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables
    -fno-builtin -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections
    -Iw32/inc -Iterceros/bearssl/inc -Iterceros/bearssl/src
    -DBR_USE_URANDOM=0 -DBR_USE_UNIX_TIME=0 -DBR_USE_WIN32_TIME=0 -DBR_USE_WIN32_RAND=0 -DBR_USE_GETENTROPY=0
    -DBR_SSE2=0 -DBR_AES_X86NI=0 -DBR_RDRAND=0 -DBR_LE_UNALIGNED=1 -DBR_64=0 -DBR_INT128=0 -DBR_UMUL128=0 -DBR_POWER8=0"
for n in aes_common aes_big_enc aes_big_ctr ghash_ctmul32 sha2small sha2big hmac dec32be enc32be dec64be enc64be; do
  f=terceros/bearssl/src/$n.c
  o=$O/bearssl/$n.o
  if [ ! -f $o ] || [ $f -nt $o ]; then
    # shellcheck disable=SC2086
    gcc $BF -c $f -o $o
  fi
done
for n in servicio smb2 ntlm cripto nombres perdidos descubre rpc; do
  # (los textos, en la 437: los nombres de los archivos y los mensajes)
  # shellcheck disable=SC2086
  gcc $BF -fexec-charset=CP437 -Wall -Wno-unused -DHISPA_PENTIUM=1 -Icastel/nucleo32/smb -Icastel/nucleo32/tls -c castel/nucleo32/smb/$n.c -o $O/$n.o
done
# shellcheck disable=SC2086
gcc $BF -Wall -Icastel/nucleo32/tls -c castel/nucleo32/tls/libc.c -o $O/libc.o
nasm -f elf32 castel/nucleo32/smb/entrada.asm -o $O/entrada.o
ld -m elf_i386 --no-warn-rwx-segments -z noexecstack --gc-sections -T castel/nucleo32/smb/pentium.ld -o $O/smb.elf \
  $O/entrada.o $O/servicio.o $O/smb2.o $O/ntlm.o $O/cripto.o $O/nombres.o $O/perdidos.o $O/descubre.o $O/rpc.o $O/libc.o $O/bearssl/*.o
objcopy -O binary $O/smb.elf "$SAL"
