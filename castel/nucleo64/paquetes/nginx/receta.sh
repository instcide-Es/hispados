#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/nginx/receta.sh - Hispa-Servidor, fase 1 (docs/64/
# SERVIDOR.md, «La pila web»): nginx (la rama estable, BSD-2) con OpenSSL 3.5
# (../openssl/receta.sh), PCRE2 (BSD-3, para las «location ~») y zlib (la de
# terceros/zlib), estático con musl para Hispa-64; y su paquete de ACTUALIZAR:
#   build/paquetes/nginx.H64P   INFO.TXT, prog/NGINX, prog/nginx.conf,
#                               prog/fastcgi_params, servicios/nginx.servicio,
#                               licencias/ (nginx, OpenSSL, PCRE2, zlib)
#   build/paquetes/nginx/prog/  lo mismo, suelto (las pruebas lo cargan así)
# Uso: receta.sh   (HILOS=N). La última línea: «nginx: hecho VERSIÓN».
set -e
. "$(dirname "$0")/../comun.sh"
V=1.30.8
SHA=f867314ada32e717b949930859656c48a72dc6657aec598db58af2f98a40e1c1
VP=10.49
SHAP=53c156e1ba416a20da8e65395daa132da0d80e76910424caca3fcdae7831d384
bash "$PAQ/openssl/receta.sh" | tail -1
haz_zlib
F=$(baja "https://nginx.org/download/nginx-$V.tar.gz" $SHA)
FP=$(baja "https://github.com/PCRE2Project/pcre2/releases/download/pcre2-$VP/pcre2-$VP.tar.bz2" $SHAP)
O=$BP/nginx
OS=$BP/openssl/inst
Z=$BP/zlib
desempaqueta "$F" "$O/src"
desempaqueta "$FP" "$O/pcre2"
parchea "$O/src" "$PAQ"/nginx/*.patch
cd "$O/src"
# La carpeta del servicio (-p): /casa/.servicios/nginx/ (lo de dentro, con
# rutas relativas); la configuración, en la unidad (/nginx.conf); los errores,
# a la salida de errores (al registro del servicio). Sin los módulos que no
# hacen falta (uwsgi, scgi, memcached, ssi, mail, stream).
# «poll»: el epoll de Hispa-64 no tiene el modo por flancos (EPOLLET) de verdad,
# y nginx lo usa: un trabajador con epoll no dormiría nunca (cada conexión,
# lista para escribir). Con poll, nginx espera como debe (ver LEEME.txt).
nice ./configure \
  --prefix=/casa/.servicios/nginx/ --sbin-path=NGINX --conf-path=/nginx.conf \
  --error-log-path=stderr --http-log-path=registros/acceso.log --pid-path=nginx.pid --lock-path=nginx.lock \
  --http-client-body-temp-path=tmp/cuerpos --http-proxy-temp-path=tmp/proxy --http-fastcgi-temp-path=tmp/fastcgi \
  --user=web --group=web \
  --with-cc="$CC" --with-cc-opt="-O2 -I$OS/include -I$Z/include" --with-ld-opt="-static -L$OS/lib -L$Z/lib" \
  --with-pcre="$O/pcre2" --with-poll_module \
  --with-http_ssl_module --with-http_v2_module --with-http_realip_module --with-http_gunzip_module \
  --with-http_gzip_static_module --with-http_stub_status_module --with-http_auth_request_module \
  --without-http_uwsgi_module --without-http_scgi_module --without-http_memcached_module --without-http_ssi_module \
  --without-mail_pop3_module --without-mail_imap_module --without-mail_smtp_module \
  > "$O/configure.txt" 2>&1 || { tail -30 "$O/configure.txt"; exit 1; }
nice make -j"$HILOS" > "$O/make.txt" 2>&1 || { grep -E 'error|Error' "$O/make.txt" | head -20; exit 1; }
rm -rf "$O/paq"; mkdir -p "$O/paq/prog" "$O/paq/servicios" "$O/paq/licencias"
cp objs/nginx "$O/paq/prog/NGINX"
"$STRIP" "$O/paq/prog/NGINX"
cp "$PAQ/nginx/nginx.conf" conf/fastcgi_params "$O/paq/prog/"
cp "$PAQ/nginx/nginx.servicio" "$O/paq/servicios/"
cp LICENSE "$O/paq/licencias/nginx-LICENSE.txt"
cp "$OS/LICENSE.txt" "$O/paq/licencias/openssl-LICENSE.txt"
cp "$O/pcre2/LICENCE.md" "$O/paq/licencias/pcre2-LICENCE.md"
cp "$R/terceros/zlib/LICENSE" "$O/paq/licencias/zlib-LICENSE.txt"
cp "$PAQ/nginx/LEEME.txt" "$O/paq/licencias/LEEME-nginx.txt"
rm -rf "$O/prog"; cp -r "$O/paq/prog" "$O/prog"
empaqueta "$BP/nginx.H64P" nginx "$V" "nginx $V (con OpenSSL 3.5 y TLS poscuántico): el servidor web" "$O/paq"
echo "nginx: hecho $V"
