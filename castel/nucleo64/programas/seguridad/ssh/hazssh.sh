#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/ssh/hazssh.sh - Hispa-64: SSH (el cliente) y
# SSHD (el servidor), con musl (build/musl), en la carpeta SALIDA.
# El transporte es el de Hispa-Pentium (castel/nucleo32/ssh/ssh.c, tal cual)
# con la capa de Hispa-64 (seguridad/comun: hispa.h y hispa_posix.c), la
# criptografía de hispac/cripto.c, Monocypher y BearSSL (build/bearssl64-obj,
# de hazcurl.sh); las contraseñas, con programas/usuarios/cuentas.c (Argon2id).
# Los objetos, en build/ssh64-obj. Son estáticos: corren igual en Linux (las
# pruebas del anfitrión, con CU_BASE=ruta, otra base de usuarios, y
# OBJ_SUFIJO=-anf, en otra carpeta de objetos).
# Uso: hazssh.sh SALIDA   (dice en la última línea los que ha hecho)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazssh.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
BS=$R/build/bearssl64-obj/libbearssl.a
[ -f "$BS" ] || { echo "hazssh: falta $BS (hazcurl.sh)" >&2; exit 1; }
O=$R/build/ssh64-obj${OBJ_SUFIJO:-}
mkdir -p "$O" "$S"
N=$R/castel/nucleo32
SEG=$(dirname "$AQUI")
U=$R/castel/nucleo64/programas/usuarios
MC=$R/terceros/monocypher
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -Wall -Wno-unused-result -Wno-format-truncation"
INC="-include $SEG/comun/hispa.h -I$SEG/comun -I$N/hispac -I$N/ssh -I$MC -I$R/terceros/bearssl/inc -I$R/w32/tls -I$U -I$AQUI"
compila() {   # FUENTE OBJETO [más]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$AQUI" "$SEG/comun" "$N/ssh" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    nice "$M" $CF $INC "$@" -c "$c" -o "$o"
  fi
}
compila "$SEG/comun/hispa_posix.c" "$O/hispa_posix.o"
compila "$N/hispac/cripto.c" "$O/cripto.o"
# [Hispa-Servidor] con el intercambio poscuántico mlkem768x25519-sha256 (ML-KEM-768: mlkem768.c)
compila "$N/ssh/ssh.c" "$O/ssh.o" '-DVERSION="SSH-2.0-Hispa64_1.0"' -DSSH_MLKEM
compila "$N/ssh/mlkem768.c" "$O/mlkem768.o"
compila "$MC/monocypher.c" "$O/monocypher.o" -w
compila "$MC/monocypher-ed25519.c" "$O/monocypher-ed25519.o" -w
compila "$AQUI/llaves.c" "$O/llaves.o"
compila "$AQUI/ssh64.c" "$O/ssh64.o"
compila "$AQUI/sshd64.c" "$O/sshd64.o"
# (cuentas.c con otra base para las pruebas del anfitrión)
if [ -n "${CU_BASE:-}" ]; then
  sed "s|#define CU_BASE .*|#define CU_BASE \"$CU_BASE\"|" "$U/cuentas.h" > "$O/cuentas.h"
  cp "$U/cuentas.c" "$O/cuentas.c"
  nice "$M" $CF -w -I"$O" -I"$MC" -c "$O/cuentas.c" -o "$O/cuentas.o"
else
  compila "$U/cuentas.c" "$O/cuentas.o" -w
fi
COMUN="$O/hispa_posix.o $O/cripto.o $O/ssh.o $O/mlkem768.o $O/llaves.o $O/monocypher.o $O/monocypher-ed25519.o"
# shellcheck disable=SC2086
nice "$M" -static -o "$S/SSH" "$O/ssh64.o" $COMUN "$BS"
# shellcheck disable=SC2086
nice "$M" -static -o "$S/SSHD" "$O/sshd64.o" "$O/cuentas.o" $COMUN "$BS"
# [Panel Hispa] SFTPD, el subsistema «sftp» de SSHD (protocolo 3)
# shellcheck disable=SC2086
nice "$M" $CF -Wall -Wextra -static -o "$S/SFTPD" "$AQUI/sftpd.c"
strip --strip-unneeded "$S/SSH" "$S/SSHD" "$S/SFTPD"
echo "hechos: SSH SSHD SFTPD"
