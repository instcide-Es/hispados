#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/openssl/receta.sh - Hispa-Servidor, fase 1: OpenSSL 3.5 (la
# rama LTS, Apache-2.0), estático con musl para Hispa-64: libssl.a y
# libcrypto.a (para nginx y PHP) y la orden «openssl» (para acme.sh y para
# hacer certificados), en build/paquetes/openssl/inst.
# Sin bibliotecas compartidas, sin «engines» ni módulos cargables (el
# proveedor «default» va dentro), sin pruebas ni documentación.
# Uso: receta.sh   (HILOS=N). La última línea: «openssl: hecho VERSIÓN».
set -e
. "$(dirname "$0")/../comun.sh"
V=3.5.10
SHA=809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
F=$(baja "https://github.com/openssl/openssl/releases/download/openssl-$V/openssl-$V.tar.gz" $SHA)
O=$BP/openssl
I=$O/inst
if [ -f "$I/.hecho-$V" ] && [ "$I/.hecho-$V" -nt "$0" ]; then echo "openssl: hecho $V (ya estaba)"; exit 0; fi
desempaqueta "$F" "$O/src"
cd "$O/src"
# linux-x86_64: Hispa-64 tiene los números y las formas de Linux x86-64.
# OPENSSLDIR: la configuración y las autoridades, en el sistema (de solo leer).
nice ./Configure linux-x86_64 --prefix="$I" --libdir=lib --openssldir=/sistema/ssl \
  no-shared no-module no-engine no-dso no-tests no-docs no-ui-console no-afalgeng no-async \
  -static -O2 > "$O/configure.txt" 2>&1 || { tail -20 "$O/configure.txt"; exit 1; }
nice make -j"$HILOS" > "$O/make.txt" 2>&1 || { tail -30 "$O/make.txt"; exit 1; }
make install_sw > "$O/install.txt" 2>&1
"$STRIP" "$I/bin/openssl"
cp LICENSE.txt "$I/LICENSE.txt"
touch "$I/.hecho-$V"
echo "openssl: hecho $V"
