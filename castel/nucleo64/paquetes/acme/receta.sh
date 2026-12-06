#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/acme/receta.sh - Hispa-Servidor, fase 1 (docs/64/
# SERVIDOR.md, «La pila web»): acme.sh (GPL-3.0, los certificados de Let's
# Encrypt por ACME) como programa aparte, con lo que necesita para correr en
# Hispa-64, que no tiene intérprete de órdenes POSIX:
#   BUSYBOX   BusyBox (GPL-2.0, un solo programa: «ash», el intérprete POSIX,
#             y sed, grep, tr, date, mktemp...), estático con musl, con
#             FEATURE_SH_STANDALONE y FEATURE_PREFER_APPLETS: «sed» dentro de
#             un guion es el de BusyBox aunque no haya /bin/sed
#   OPENSSL   la orden openssl 3.5 (../openssl/receta.sh): claves, CSR, firmas
#   acme.sh   el guion, tal cual
#   y CURL, el de Hispa-64 (programas/hazcurl.sh: curl 8.14 con BearSSL)
# Nada de esto entra en Hispa: es un paquete aparte con sus licencias.
#   build/paquetes/acme.H64P, y build/paquetes/acme/prog/ suelto
# Uso: receta.sh   (HILOS=N). La última línea: «acme: hecho VERSIÓN».
set -e
. "$(dirname "$0")/../comun.sh"
V=3.1.7
SHA=1b674f31aab8844e0ed770d4a5907a777d259f58b476c5f9334cc846832081e7
VB=1.38.0
SHAB=34f9ea6ff8636f2c9241153b9114eefa9e65674a45318ae1ef95bb5f31c53bb2
bash "$PAQ/openssl/receta.sh" | tail -1
F=$(baja "https://github.com/acmesh-official/acme.sh/archive/refs/tags/$V.tar.gz" $SHA)
FB=$(baja "https://busybox.net/downloads/busybox-$VB.tar.bz2" $SHAB)
O=$BP/acme
OS=$BP/openssl/inst
# ---- BusyBox ----
if [ ! -f "$O/bb/.hecho-$VB" ] || [ "$O/bb/.hecho-$VB" -ot "$0" ]; then
  desempaqueta "$FB" "$O/bb"
  parchea "$O/bb" "$PAQ"/acme/*.patch
  cd "$O/bb"
  make defconfig > /dev/null
  # estático; el intérprete usa sus órdenes de dentro (sin enlaces en /bin);
  # para volver a ejecutarse, /BUSYBOX (el programa de la unidad: execve de
  # /proc/self/exe no va en Hispa-64); fuera lo que
  # no compila con musl o no hace falta (tc, la red de bajo nivel)
  sed -i \
    -e 's/^# CONFIG_STATIC is not set/CONFIG_STATIC=y/' \
    -e 's/^# CONFIG_FEATURE_SH_STANDALONE is not set/CONFIG_FEATURE_SH_STANDALONE=y/' \
    -e 's/^# CONFIG_FEATURE_PREFER_APPLETS is not set/CONFIG_FEATURE_PREFER_APPLETS=y/' \
    -e 's|^CONFIG_BUSYBOX_EXEC_PATH=.*|CONFIG_BUSYBOX_EXEC_PATH="/BUSYBOX"|' \
    -e 's/^CONFIG_TC=y/# CONFIG_TC is not set/' \
    -e 's/^CONFIG_FEATURE_TC_INGRESS=y/# CONFIG_FEATURE_TC_INGRESS is not set/' \
    -e 's/^CONFIG_SHA1_HWACCEL=y/# CONFIG_SHA1_HWACCEL is not set/' \
    -e 's/^CONFIG_SHA256_HWACCEL=y/# CONFIG_SHA256_HWACCEL is not set/' \
    .config
  yes '' | make oldconfig > /dev/null 2>&1
  nice make -j"$HILOS" CC="$CC" AR="$AR" STRIP="$STRIP" HOSTCC=gcc > "$O/bb-make.txt" 2>&1 || { grep -E 'error' "$O/bb-make.txt" | head -20; exit 1; }
  touch "$O/bb/.hecho-$VB"
fi
# ---- el paquete ----
desempaqueta "$F" "$O/src"
rm -rf "$O/paq"; mkdir -p "$O/paq/prog" "$O/paq/servicios" "$O/paq/licencias"
cp "$O/bb/busybox" "$O/paq/prog/BUSYBOX"
"$STRIP" "$O/paq/prog/BUSYBOX"
cp "$OS/bin/openssl" "$O/paq/prog/OPENSSL"
cp "$O/src/acme.sh" "$PAQ/acme/acme-renueva.sh" "$O/paq/prog/"
cp "$PAQ/acme/acme.servicio" "$O/paq/servicios/"
cp "$O/src/LICENSE.md" "$O/paq/licencias/acme.sh-LICENSE.md"
cp "$O/bb/LICENSE" "$O/paq/licencias/busybox-LICENSE.txt"
cp "$OS/LICENSE.txt" "$O/paq/licencias/openssl-LICENSE.txt"
cp "$PAQ/acme/LEEME.txt" "$O/paq/licencias/LEEME-acme.txt"
rm -rf "$O/prog"; cp -r "$O/paq/prog" "$O/prog"
empaqueta "$BP/acme.H64P" acme "$V" "acme.sh $V (con BusyBox $VB y OpenSSL 3.5): los certificados de Let's Encrypt" "$O/paq"
echo "acme: hecho $V"
