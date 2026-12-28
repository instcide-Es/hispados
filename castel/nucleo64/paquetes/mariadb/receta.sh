#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/mariadb/receta.sh - Hispa-Servidor, fase 1, etapa 5 (docs/64/
# SERVIDOR.md, «La base de datos: MariaDB»): MariaDB para Hispa-64, como
# paquete aparte (sus fuentes no van en el repositorio: se bajan aquí, con su
# SHA-256 comprobada).
#
# Lo que hace, todo en build/mariadb (del repositorio):
#  1. baja (si no están ya) MariaDB 12.3.4 (la LTS más nueva: hasta 06/2029),
#     PCRE2 y {fmt} (las que el CMake de MariaDB bajaría solo, ahora sin red)
#     y ncurses 6.5 (lo pide el cliente «mariadb», por readline), y comprueba
#     la SHA-256 de cada uno;
#  2. ncurses estático para Hispa-64 con el compilador cruzado (build/cruzado),
#     sin base de terminfo: las terminales de siempre van dentro (linux, vt100,
#     xterm, xterm-256color);
#  3. MariaDB para el anfitrión, solo sus programas de hacer (comp_err,
#     gen_lex_hash...: import_executables), porque al compilar para otro
#     sistema no se pueden correr los de allí;
#  4. MariaDB para Hispa-64 (hispa64.cmake), lo mínimo de un servidor: InnoDB
#     y Aria (y lo que MariaDB no deja quitar: MyISAM, MEMORY, CSV), sin
#     Galera, sin performance_schema, sin plugins dinámicos (los programas son
#     estáticos), sin systemd, sin jemalloc, sin aio del núcleo (io_uring ni
#     libaio: InnoDB hace su E/S con hilos), con TLS (wolfSSL, de dentro);
#  5. MARIADB-SERVICIO (mariadb-servicio.c, nuestro), la base del sistema que
#     crea la base la primera vez (MARIADB-SISTEMA.SQL) y el paquete:
#     build/mariadb/mariadb-VERSIÓN.H64P (catalogo64.py paquete) y la carpeta
#     build/mariadb/paquete/prog con lo mismo, para las pruebas.
#
# Uso: receta.sh            (HILOS=N: N a la vez; por omisión 10)
#      receta.sh paquete    solo el paso 5 (con lo compilado de antes)
# Hace falta: cmake (3.12 o más), ninja, bison, gcc y g++ del anfitrión, tic,
# curl, unzip, python3 y build/cruzado. La última línea: «mariadb: hecho ...».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
N64=$R/castel/nucleo64
B=$R/build/mariadb
D=$B/descargas
J=${HILOS:-10}
CR=${HISPA64_CRUZADO:-$R/build/cruzado}
X=$CR/bin/x86_64-hispa64-linux-musl
[ -x "$X-gcc" ] || { echo "receta: falta el compilador cruzado ($X-gcc; programas/cxx/hazgcc.sh)" >&2; exit 1; }

VER=12.3.4
HISPA_REV=1                       # la revisión de este paquete (sube al cambiar la receta o los parches)
FUENTES="
mariadb-$VER.tar.gz|https://archive.mariadb.org/mariadb-$VER/source/mariadb-$VER.tar.gz|75aae4d48df905734e24a85b955bbcdc43f4b122b450bc4ad2bc92f5d1ac578d
pcre2-10.49.zip|https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.49/pcre2-10.49.zip|40fa9173e167648fb872beaaeab667c8778eb37fabeefffa99a7753edb1a9479
fmt-12.2.0.zip|https://github.com/fmtlib/fmt/releases/download/12.2.0/fmt-12.2.0.zip|a2f4a8d51178f954e4c339007f77edd76ba0cb2e36f87a48e5a5403d9be5878f
ncurses-6.5.tar.gz|https://invisible-island.net/archives/ncurses/ncurses-6.5.tar.gz|136d91bc269a9a5785e5f9e980bc76ab57428f604ce3e5a5a90cebc767971cc6
"
mkdir -p "$B" "$D"
log() { echo "receta: $*"; }

# ---- 1. bajar y comprobar ----
for l in $FUENTES; do
  IFS='|' read -r f url sha <<< "$l"
  if [ ! -f "$D/$f" ]; then
    log "bajo $f"
    curl -sSfL --retry 3 --max-time 900 -o "$D/$f.part" "$url"
    mv "$D/$f.part" "$D/$f"
  fi
  s=$(sha256sum "$D/$f" | cut -d' ' -f1)
  [ "$s" = "$sha" ] || { echo "receta: $f no es el que tiene que ser (SHA-256 $s; se espera $sha): borrado" >&2; rm -f "$D/$f"; exit 1; }
done

if [ "${1:-}" != paquete ]; then
# ---- 2. ncurses para Hispa-64 ----
NC=$B/ncurses
if [ ! -f "$NC/.hecho" ]; then
  log "ncurses 6.5 (estático, sin base de terminfo)"
  rm -rf "$B/ncurses-src" "$NC"; mkdir -p "$B/ncurses-src"
  tar xzf "$D/ncurses-6.5.tar.gz" -C "$B/ncurses-src"
  (cd "$B/ncurses-src/ncurses-6.5" && ./configure --host=x86_64-hispa64-linux-musl --build="$(gcc -dumpmachine)" \
     CC="$X-gcc" AR="$X-ar" RANLIB="$X-ranlib" CFLAGS="-O2 -fno-stack-protector" BUILD_CC=gcc \
     --prefix="$NC" --without-shared --without-cxx --without-cxx-binding --without-ada --without-progs --without-tests \
     --without-manpages --without-debug --disable-database --disable-db-install --without-tack \
     --with-fallbacks=linux,vt100,xterm,xterm-256color,screen --enable-overwrite --disable-widec \
     --with-default-terminfo-dir=/sistema/terminfo > "$B/ncurses-configure.log" 2>&1 \
   && nice make -j"$J" > "$B/ncurses-make.log" 2>&1 && make install > "$B/ncurses-install.log" 2>&1) \
   || { echo "receta: ncurses no se hace (mira $B/ncurses-*.log)" >&2; exit 1; }
  touch "$NC/.hecho"
fi

# ---- las fuentes de MariaDB, con los parches de Hispa ----
F=$B/fuente/mariadb-$VER
SUMA_P=$(cat "$AQUI"/parches/*.patch "$AQUI/receta.sh" 2> /dev/null | sha256sum | cut -c1-16)
if [ "$(cat "$F/.parcheado" 2> /dev/null)" != "$SUMA_P" ]; then
  log "abro mariadb-$VER y le pongo los parches"
  rm -rf "$B/fuente"; mkdir -p "$B/fuente"
  tar xzf "$D/mariadb-$VER.tar.gz" -C "$B/fuente"
  for p in "$AQUI"/parches/*.patch; do
    [ -f "$p" ] || continue
    patch -d "$F" -p1 --no-backup-if-mismatch < "$p" > /dev/null || { echo "receta: el parche $(basename "$p") no entra" >&2; exit 1; }
  done
  # lo que bajaría el CMake de MariaDB (ExternalProject), de lo ya bajado y comprobado
  sed -i "s|https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.49/pcre2-10.49.zip|$D/pcre2-10.49.zip|" "$F/cmake/pcre.cmake"
  sed -i "s|https://github.com/fmtlib/fmt/releases/download/12.2.0/fmt-12.2.0.zip|$D/fmt-12.2.0.zip|" "$F/cmake/libfmt.cmake"
  rm -rf "$B/anfitrion" "$B/hispa64"
  echo "$SUMA_P" > "$F/.parcheado"
fi

# lo mismo para el anfitrión y para Hispa-64: lo mínimo de un servidor
COMUN=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DWITH_NONE=ON
  -DPLUGIN_INNOBASE=STATIC -DPLUGIN_ARIA=YES -DPLUGIN_PERFSCHEMA=NO -DPLUGIN_FEEDBACK=NO -DPLUGIN_SEQUENCE=NO
  -DPLUGIN_COLUMNSTORE=NO -DPLUGIN_ROCKSDB=NO -DPLUGIN_MROONGA=NO -DPLUGIN_SPIDER=NO -DPLUGIN_CONNECT=NO
  -DPLUGIN_DUCKDB=NO -DPLUGIN_OQGRAPH=NO -DPLUGIN_S3=NO -DPLUGIN_VIDEX=NO -DPLUGIN_TOKUDB=NO -DPLUGIN_SPHINX=NO
  -DPLUGIN_ARCHIVE=NO -DPLUGIN_BLACKHOLE=NO -DPLUGIN_FEDERATED=NO -DPLUGIN_FEDERATEDX=NO -DPLUGIN_HANDLERSOCKET=NO
  -DPLUGIN_AUTH_PAM=NO -DPLUGIN_AUTH_PAM_V1=NO -DPLUGIN_AUTH_GSSAPI=NO -DPLUGIN_HASHICORP_KEY_MANAGEMENT=NO
  -DPLUGIN_AWS_KEY_MANAGEMENT=NO -DPLUGIN_PROVIDER_BZIP2=NO -DPLUGIN_PROVIDER_LZ4=NO -DPLUGIN_PROVIDER_LZMA=NO
  -DPLUGIN_PROVIDER_LZO=NO -DPLUGIN_PROVIDER_SNAPPY=NO
  -DPLUGIN_USER_VARIABLES=NO -DPLUGIN_THREAD_POOL_INFO=NO -DPLUGIN_TYPE_MYSQL_JSON=NO -DPLUGIN_PARTITION=STATIC
  -DWITH_WSREP=OFF -DWITH_MARIABACKUP=OFF -DWITH_UNIT_TESTS=OFF -DWITH_EMBEDDED_SERVER=OFF -DWITH_SYSTEMD=no
  -DWITH_NUMA=OFF -DWITH_JEMALLOC=no -DWITH_URING=no -DWITH_LIBAIO=OFF -DWITH_PMEM=no -DWITH_INNODB_PMEM=OFF
  -DWITH_INNODB_LZ4=OFF -DWITH_INNODB_LZO=OFF -DWITH_INNODB_SNAPPY=OFF -DWITH_INNODB_BZIP2=OFF -DWITH_INNODB_LZMA=OFF
  -DWITH_ROCKSDB_LZ4=OFF -DWITH_SSL=bundled -DWITH_ZLIB=bundled -DWITH_PCRE=bundled -DWITH_LIBFMT=bundled
  -DWITH_READLINE=ON -DWITH_DBUG_TRACE=OFF -DSECURITY_HARDENED=OFF -DMYSQL_MAINTAINER_MODE=NO -DWITH_SBOM=OFF
  -DFEATURE_SUMMARY=OFF -DENABLED_LOCAL_INFILE=OFF -DWITH_SAFEMALLOC=OFF -DTRASH_FREED_MEMORY=OFF
  -DCONC_WITH_UNIT_TESTS=OFF -DCONC_WITH_SSL=OFF -DWITH_EXTERNAL_ZLIB=OFF -DCLIENT_PLUGIN_DIALOG=STATIC
  -DCLIENT_PLUGIN_MYSQL_CLEAR_PASSWORD=STATIC -DCLIENT_PLUGIN_AUTH_GSSAPI_CLIENT=OFF
  -DCLIENT_PLUGIN_REMOTE_IO=OFF -DCLIENT_PLUGIN_ZSTD=OFF
  -DINSTALL_LAYOUT=STANDALONE -DCMAKE_INSTALL_PREFIX=/sistema/paquetes/mariadb
  -DMYSQL_DATADIR=/casa/.servicios/mariadb/datos -DMYSQL_UNIX_ADDR=/casa/.servicios/mariadb/mariadb.sock
  -DDEFAULT_CHARSET=utf8mb4 -DDEFAULT_COLLATION=utf8mb4_uca1400_ai_ci)

# ---- 3. los programas de hacer, para el anfitrión ----
if [ ! -f "$B/anfitrion/import_executables.cmake" ] || [ ! -f "$B/anfitrion/.hecho" ]; then
  log "MariaDB para el anfitrión (solo import_executables)"
  mkdir -p "$B/anfitrion"
  (cd "$B/anfitrion" && cmake "$F" "${COMUN[@]}" -DCURSES_LIBRARY="$NC/lib/libncurses.a" -DCURSES_INCLUDE_PATH="$NC/include" \
     > cmake.log 2>&1 && nice ninja -j"$J" import_executables > ninja.log 2>&1) \
   || { echo "receta: el anfitrión no se hace (mira $B/anfitrion/cmake.log y ninja.log)" >&2; tail -20 "$B/anfitrion/cmake.log" "$B/anfitrion/ninja.log" 2> /dev/null >&2; exit 1; }
  touch "$B/anfitrion/.hecho"
fi

# ---- 4. MariaDB para Hispa-64 ----
H=$B/hispa64
mkdir -p "$H"
if [ ! -f "$H/build.ninja" ]; then
  log "MariaDB para Hispa-64: cmake"
  (cd "$H" && HISPA64_CRUZADO=$CR cmake "$F" "${COMUN[@]}" -DCMAKE_TOOLCHAIN_FILE="$N64/programas/cxx/hispa64.cmake" \
     -DHISPA64_CRUZADO="$CR" -DIMPORT_EXECUTABLES="$B/anfitrion/import_executables.cmake" \
     -DCURSES_LIBRARY="$NC/lib/libncurses.a" -DCURSES_INCLUDE_PATH="$NC/include" \
     -DCMAKE_C_FLAGS="-fno-stack-protector" -DCMAKE_CXX_FLAGS="-fno-stack-protector" \
     -DSTACK_DIRECTION=-1 -DHAVE_IB_GCC_ATOMIC_BUILTINS=1 -DHAVE_IB_GCC_ATOMIC_BUILTINS_64=1 -DHAVE_TERM_H=1 \
     > cmake.log 2>&1) || { echo "receta: cmake para Hispa-64 falla (mira $H/cmake.log)" >&2; grep -B2 -A8 "CMake Error" "$H/cmake.log" | head -40 >&2; exit 1; }
fi
log "MariaDB para Hispa-64: ninja -j$J (mariadbd, mariadb, mariadb-dump, errmsg.sys)"
(cd "$H" && nice ninja -j"$J" mariadbd mariadb mariadb-dump GenError > ninja.log 2>&1) \
  || { echo "receta: ninja para Hispa-64 falla (mira $H/ninja.log)" >&2; grep -B3 -A12 "FAILED\|error:" "$H/ninja.log" | head -60 >&2; exit 1; }
fi

# ---- 5. el paquete ----
H=$B/hispa64
F=$B/fuente/mariadb-$VER
PQ=$B/paquete
rm -rf "$PQ"; mkdir -p "$PQ/prog"
for p in sql/mariadbd:MARIADBD client/mariadb:MARIADB client/mariadb-dump:MARIADB-DUMP; do
  "$X-strip" -o "$PQ/prog/${p#*:}" "$H/${p%%:*}"
done
"$X-gcc" -std=gnu11 -O2 -Wall -Wextra -fno-stack-protector -static -o "$PQ/prog/MARIADB-SERVICIO" "$AQUI/mariadb-servicio.c"
"$X-strip" "$PQ/prog/MARIADB-SERVICIO"
cp "$H/sql/share/english/errmsg.sys" "$PQ/prog/errmsg.sys"
cp "$AQUI/mariadb.cnf" "$PQ/prog/MARIADB.CNF"
# la base del sistema (como mariadb-install-db): sin las tablas de la ayuda,
# sin «sys» (sin performance_schema no tiene sentido) y sin la base «test»
{
  echo "create database if not exists mysql;"
  echo "use mysql;"
  echo "SET @auth_root_socket=NULL;"
  cat "$F/scripts/mariadb_system_tables.sql" "$F/scripts/mariadb_performance_tables.sql" "$F/scripts/mariadb_system_tables_data.sql" \
      "$H/scripts/maria_add_gis_sp_bootstrap.sql"
} > "$PQ/prog/MARIADB-SISTEMA.SQL"
cp "$AQUI/mariadb.servicio" "$PQ/mariadb.servicio"
# [licencias] la de MariaDB (GPL-2.0) y las de lo de dentro, enteras: wolfSSL
# (su LICENSING: la GPL-3.0 con la excepción de MariaDB), THIRDPARTY de MariaDB
# (readline, zlib, PCRE...), ncurses, {fmt} y PCRE2
{
  cat "$AQUI/LICENCIA"
  echo; echo "========== COPYING de MariaDB $VER (GPL-2.0; también la de readline, extra/readline/COPYING) =========="; cat "$F/COPYING"
  echo; echo "========== extra/wolfssl/wolfssl/LICENSING (wolfSSL) =========="; cat "$F/extra/wolfssl/wolfssl/LICENSING"
  echo; echo "========== THIRDPARTY de MariaDB $VER =========="; cat "$F/THIRDPARTY"
  echo; echo "========== COPYING de ncurses 6.5 =========="; tar xzOf "$D/ncurses-6.5.tar.gz" ncurses-6.5/COPYING
  echo; echo "========== LICENSE de {fmt} 12.2.0 =========="; unzip -p "$D/fmt-12.2.0.zip" fmt-12.2.0/LICENSE
  echo; echo "========== LICENCE.md de PCRE2 10.49 =========="; unzip -p "$D/pcre2-10.49.zip" pcre2-10.49/LICENCE.md
  # [licencias, L-7] estático con musl y con libgcc y libstdc++ de GCC 14.3
  echo; echo "========== COPYRIGHT de musl 1.2.6 =========="; cat "$R/terceros/musl/COPYRIGHT"
  echo; echo "========== GCC RUNTIME LIBRARY EXCEPTION 3.1 (libgcc y libstdc++ de GCC 14.3) =========="; cat "$N64/licencias/GCC-RUNTIME-EXCEPTION-3.1.txt"
  echo; echo "========== GPL-3.0 (la de libgcc y libstdc++, con la excepción de arriba) =========="; cat "$N64/licencias/GPL-3.0.txt"
} > "$PQ/prog/MARIADB-LICENCIA.TXT"
# [licencias] las fuentes: lo de otros que va dentro, con la URL exacta, su
# SHA-256 y la oferta de las fuentes (terceros.py oferta), y los parches de Hispa
{
  python3 -I "$N64/paquetes/terceros.py" oferta mariadb
  for p in "$AQUI"/parches/*.patch; do echo; echo "========== el parche de Hispa $(basename "$p") =========="; cat "$p"; done
} > "$PQ/prog/MARIADB-FUENTES.TXT"
cp "$AQUI/mariadb.servicio" "$PQ/prog/mariadb.servicio"
V=$VER-hispa$HISPA_REV
( cd "$PQ/prog" && python3 -I "$N64/programas/instalar/catalogo64.py" paquete "$B/mariadb-$V.H64P" mariadb "$V" \
  "MariaDB $VER (GPL-2.0), la base de datos de Hispa-Servidor" \
  MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO MARIADB.CNF MARIADB-SISTEMA.SQL errmsg.sys mariadb.servicio MARIADB-LICENCIA.TXT MARIADB-FUENTES.TXT ) > /dev/null
echo "mariadb: hecho $V: $(cd "$PQ/prog" && for a in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO; do printf '%s %s KB; ' "$a" $(( $(stat -c %s "$a") / 1024 )); done)paquete $(stat -c %s "$B/mariadb-$V.H64P") octetos"
