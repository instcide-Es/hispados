# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/paquetes/comun.sh - Hispa-Servidor, fase 1 (docs/64/SERVIDOR.md, «La
# pila web»): lo común de las recetas de los paquetes de terceros (nginx,
# OpenSSL, PHP, acme.sh). Se carga con «. comun.sh» desde cada receta.sh.
#
# Las fuentes de terceros NO van en el repositorio: cada receta baja la versión
# exacta, comprueba su SHA-256 (si no coincide, para) y la desempaqueta y
# compila en build/paquetes/NOMBRE (fuera del repositorio). Lo que hace falta
# de Hispa (los parches, la configuración, el .servicio, LEEME y LICENCIA) sí
# está aquí, al lado de cada receta.
#
# Se compila con el compilador cruzado de Hispa-64 (build/cruzado:
# x86_64-hispa64-linux-musl, GCC 14 y musl), todo estático: un programa de
# Hispa-64 que es también un programa estático de Linux (los configure de
# terceros pueden correr sus pruebas en el anfitrión).

R=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
PAQ=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
B=$R/build
BP=$B/paquetes
DESC=$B/descargas
CR=${HISPA64_CRUZADO:-$B/cruzado}
X=$CR/bin/x86_64-hispa64-linux-musl
HILOS=${HILOS:-10}
export CC=$X-gcc AR=$X-ar RANLIB=$X-ranlib STRIP=$X-strip NM=$X-nm
[ -x "$CC" ] || { echo "receta: no está el compilador cruzado en $CR (hazgcc.sh)" >&2; exit 1; }
mkdir -p "$BP/bin" "$DESC"
# el compilador, siempre estático (también en las pruebas de los configure: así
# corren en el anfitrión, sin el cargador de musl)
printf '#!/bin/sh\nexec "%s" -static "$@"\n' "$CC" > "$BP/bin/hcc"
chmod +x "$BP/bin/hcc"
export CC=$BP/bin/hcc

# baja URL SHA256: build/descargas/<nombre de la URL>, comprobado
baja() {
  local u=$1 s=$2 f
  f=$DESC/$(basename "$u")
  if [ ! -f "$f" ] || ! echo "$s  $f" | sha256sum -c --quiet - 2> /dev/null; then
    rm -f "$f.parte"
    curl -sSfL --retry 3 --max-time 900 -o "$f.parte" "$u" || { echo "receta: no se puede bajar $u" >&2; return 1; }
    mv "$f.parte" "$f"
  fi
  echo "$s  $f" | sha256sum -c --quiet - || { echo "receta: $f no tiene el SHA-256 que se espera ($s): no se usa" >&2; rm -f "$f"; return 1; }
  echo "$f"
}

# desempaqueta ARCHIVO CARPETA: en CARPETA (vacía antes), sin la carpeta de arriba
desempaqueta() {
  rm -rf "$2"; mkdir -p "$2"
  tar -xf "$1" -C "$2" --strip-components=1 --no-same-owner
}

# parchea CARPETA PARCHES...: cada parche, con -p1
parchea() {
  local d=$1 p; shift
  for p in "$@"; do patch -d "$d" -p1 --quiet --forward < "$p" || { echo "receta: el parche $(basename "$p") no entra" >&2; return 1; }; done
}

# haz_zlib: zlib (terceros/zlib, la del repositorio) en build/paquetes/zlib:
# include/ y lib/libz.a (para nginx y PHP)
haz_zlib() {
  local Z=$BP/zlib f
  [ -f "$Z/lib/libz.a" ] && [ "$Z/lib/libz.a" -nt "$R/terceros/zlib/zlib.h" ] && return 0
  rm -rf "$Z"; mkdir -p "$Z/obj" "$Z/lib" "$Z/include"
  for f in "$R"/terceros/zlib/*.c; do
    nice "$CC" -O2 -fPIC -DHAVE_UNISTD_H -DHAVE_STDARG_H -c "$f" -o "$Z/obj/$(basename "$f" .c).o"
  done
  "$AR" rcs "$Z/lib/libz.a" "$Z"/obj/*.o
  cp "$R"/terceros/zlib/zlib.h "$R"/terceros/zlib/zconf.h "$Z/include/"
}

# empaqueta SALIDA.H64P NOMBRE VERSIÓN "DESCRIPCIÓN" CARPETA: el paquete de
# ACTUALIZAR (catalogo64.py: INFO.TXT, prog/... y SUMAS.TXT) con los archivos
# de CARPETA/prog; y lo de CARPETA/servicios (los .servicio, que van a
# /sistema/servicios) y CARPETA/licencias, también dentro del tar
empaqueta() {
  local s=$1 n=$2 v=$3 d=$4 c=$5
  # [licencias] en licencias/, FUENTES.TXT (lo de otros que va dentro, con la
  # URL exacta de sus fuentes, su SHA-256 y la oferta de las fuentes:
  # terceros.py oferta) y los parches de Hispa (parche-*.patch)
  mkdir -p "$c/licencias"
  python3 -I "$PAQ/terceros.py" oferta "$n" > "$c/licencias/FUENTES.TXT" || return 1
  local pp
  for pp in "$PAQ/$n"/*.patch; do [ -f "$pp" ] && cp "$pp" "$c/licencias/parche-$(basename "$pp")"; done
  # [licencias, L-7] todo va estático con musl (MIT) y libgcc de GCC 14.3 (GPL-3.0
  # con la GCC Runtime Library Exception 3.1): sus textos, en todos
  cp "$R/terceros/musl/COPYRIGHT" "$c/licencias/musl-COPYRIGHT.txt"
  cp "$R/castel/nucleo64/licencias/GCC-RUNTIME-EXCEPTION-3.1.txt" "$c/licencias/gcc-RUNTIME-EXCEPTION-3.1.txt"
  cp "$R/castel/nucleo64/licencias/GPL-3.0.txt" "$c/licencias/gcc-GPL-3.0.txt"
  python3 -I - "$s" "$n" "$v" "$d" "$c" <<'PY'
import hashlib, io, os, sys, tarfile
s, n, v, d, c = sys.argv[1:6]
a = [('INFO.TXT', ('nombre=%s\nversion=%s\ndescripcion=%s\n' % (n, v, d)).encode())]
for sub in ('prog', 'servicios', 'licencias'):
    r = os.path.join(c, sub)
    if os.path.isdir(r):
        for f in sorted(os.listdir(r)):
            a.append((sub + '/' + f, open(os.path.join(r, f), 'rb').read()))
a.append(('SUMAS.TXT', ''.join('%s  %s\n' % (hashlib.sha256(x).hexdigest(), m) for m, x in a).encode()))
with tarfile.open(s, 'w', format=tarfile.USTAR_FORMAT) as t:
    for m, x in a:
        i = tarfile.TarInfo(m); i.size = len(x); i.mode = 0o755 if m.startswith('prog/') and x[:4] == b'\x7fELF' else 0o644
        i.mtime = 0
        t.addfile(i, io.BytesIO(x))
PY
}
