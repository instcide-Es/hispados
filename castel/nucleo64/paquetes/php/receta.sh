#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/php/receta.sh - Hispa-Servidor, fase 1 (docs/64/
# SERVIDOR.md, «La pila web»): PHP 8.3 (la última, licencia de PHP 3.01) con
# PHP-FPM, estático con musl para Hispa-64, con OpenSSL 3.5
# (../openssl/receta.sh), zlib (terceros/zlib) y libcurl (curl, licencia de
# curl, con OpenSSL); y su paquete de ACTUALIZAR:
#   build/paquetes/php.H64P   INFO.TXT, prog/PHP-FPM, prog/PHP (la orden),
#                             prog/php-fpm.conf, prog/php.ini,
#                             prog/autoridades.pem (las de Mozilla),
#                             servicios/php-fpm.servicio, licencias/
#   build/paquetes/php/prog/  lo mismo, suelto (las pruebas lo cargan así)
# Las extensiones: ctype, json, mbstring (sin mbregex: sin oniguruma),
# openssl, pdo, pdo_mysql, mysqli y mysqlnd (para MariaDB, por 127.0.0.1:3306),
# session, filter, zlib, curl, fileinfo, y además hash, random, pcre (la de
# PHP), tokenizer, posix, bcmath, sockets e iconv (la de musl).
# Sin opcache (en PHP 8.3 solo va como extensión compartida; en 8.5, dentro).
# Uso: receta.sh   (HILOS=N). La última línea: «php: hecho VERSIÓN».
set -e
. "$(dirname "$0")/../comun.sh"
V=8.3.37
SHA=0237af84478b7a7649d3964153f1b8653d622550b846f56d63062de683fb86bb
VC=8.23.0
SHAC=e3de77cfa6367083c776a26647fc9f633b538c06c3baa73d931a252ac8f72b49
bash "$PAQ/openssl/receta.sh" | tail -1
haz_zlib
F=$(baja "https://www.php.net/distributions/php-$V.tar.xz" $SHA)
FC=$(baja "https://curl.se/download/curl-$VC.tar.gz" $SHAC)
O=$BP/php
OS=$BP/openssl/inst
Z=$BP/zlib
# ---- libcurl, con OpenSSL (solo HTTP y HTTPS; sin lo que pide más bibliotecas) ----
CU=$O/curl-inst
if [ ! -f "$CU/.hecho-$VC" ]; then
  desempaqueta "$FC" "$O/curl"
  (cd "$O/curl" && nice ./configure --prefix="$CU" --disable-shared --enable-static \
     --with-openssl="$OS" --with-zlib="$Z" --with-ca-bundle=/autoridades.pem --without-ca-path \
     --without-libpsl --without-brotli --without-zstd --without-nghttp2 --without-nghttp3 --without-libidn2 --without-librtmp --without-libssh2 \
     --disable-ldap --disable-ldaps --disable-rtsp --disable-dict --disable-telnet --disable-tftp --disable-pop3 --disable-imap \
     --disable-smb --disable-smtp --disable-gopher --disable-mqtt --disable-manual --disable-docs --enable-ipv6 --disable-threaded-resolver \
     > "$O/curl-configure.txt" 2>&1 || { tail -20 "$O/curl-configure.txt"; exit 1; }
   nice make -j"$HILOS" > "$O/curl-make.txt" 2>&1 || { grep -E 'error' "$O/curl-make.txt" | head; exit 1; }
   make install > /dev/null 2>&1)
  touch "$CU/.hecho-$VC"
fi
# ---- PHP ----
desempaqueta "$F" "$O/src"
parchea "$O/src" "$PAQ"/php/*.patch
cd "$O/src"
# php.ini y php-fpm.conf, en la unidad («/»: la configuración del paquete); la
# carpeta del servicio, con -p en el .servicio
export OPENSSL_CFLAGS="-I$OS/include" OPENSSL_LIBS="-L$OS/lib -lssl -lcrypto"
export ZLIB_CFLAGS="-I$Z/include" ZLIB_LIBS="-L$Z/lib -lz"
export CURL_CFLAGS="-I$CU/include -DCURL_STATICLIB" CURL_LIBS="-L$CU/lib -lcurl -L$OS/lib -lssl -lcrypto -L$Z/lib -lz"
export CFLAGS="-O2" LDFLAGS="-static" PKG_CONFIG=/bin/false
nice ./configure --prefix=/sistema/php --with-config-file-path=/ --without-config-file-scan-dir \
  --disable-all --enable-cli --enable-fpm --disable-cgi --disable-phpdbg --disable-shared --enable-static \
  --enable-ctype --enable-mbstring --disable-mbregex --with-openssl --enable-pdo --with-pdo-mysql=mysqlnd \
  --with-mysqli=mysqlnd --enable-mysqlnd --enable-session --enable-filter --with-zlib --with-curl --enable-fileinfo \
  --enable-tokenizer --enable-posix --enable-bcmath --enable-sockets --with-iconv \
  --without-sqlite3 --without-pdo-sqlite --without-pear --disable-opcache \
  > "$O/configure.txt" 2>&1 || { tail -30 "$O/configure.txt"; exit 1; }
nice make -j"$HILOS" > "$O/make.txt" 2>&1 || { grep -E "error:|undefined reference" "$O/make.txt" | cut -c1-300 | head -20; exit 1; }
rm -rf "$O/paq"; mkdir -p "$O/paq/prog" "$O/paq/servicios" "$O/paq/licencias"
cp sapi/fpm/php-fpm "$O/paq/prog/PHP-FPM"
cp sapi/cli/php "$O/paq/prog/PHP"
"$STRIP" "$O/paq/prog/PHP-FPM" "$O/paq/prog/PHP"
cp "$PAQ/php/php-fpm.conf" "$PAQ/php/php.ini" "$O/paq/prog/"
cp "$R/terceros/autoridades-mozilla/autoridades.pem" "$O/paq/prog/autoridades.pem"
cp "$PAQ/php/php-fpm.servicio" "$O/paq/servicios/"
cp LICENSE "$O/paq/licencias/php-LICENSE.txt"
cp "$O/curl/COPYING" "$O/paq/licencias/curl-COPYING.txt"
cp "$OS/LICENSE.txt" "$O/paq/licencias/openssl-LICENSE.txt"
cp "$R/terceros/zlib/LICENSE" "$O/paq/licencias/zlib-LICENSE.txt"
cp "$PAQ/php/LEEME.txt" "$O/paq/licencias/LEEME-php.txt"
# [licencias] autoridades.pem (prog/) es de Mozilla, MPL-2.0: su texto y su LEEME
cp "$R/terceros/autoridades-mozilla/MPL-2.0.txt" "$O/paq/licencias/autoridades-mozilla-MPL-2.0.txt"
cp "$R/terceros/autoridades-mozilla/LEEME.txt" "$O/paq/licencias/LEEME-autoridades-mozilla.txt"
rm -rf "$O/prog"; cp -r "$O/paq/prog" "$O/prog"
empaqueta "$BP/php.H64P" php "$V" "PHP $V con PHP-FPM (MariaDB/MySQL, OpenSSL, curl): para las webs de nginx" "$O/paq"
echo "php: hecho $V"
