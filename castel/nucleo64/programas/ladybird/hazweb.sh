#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/ladybird/hazweb.sh - Hispa-64, etapa 10 g (docs/64/HISPA-64.md,
# sección 24): Ladybird entero para Hispa-64: LibJS, LibWeb, LibWebView y los
# servicios (Hub, que con --headless es el navegador sin ventana; WebContent,
# RequestServer, ImageDecoder, Compositor y SystemProbe), con el CMake de
# Ladybird (terceros/ladybird, sin cambiar) y nuestra capa (hispa64/):
#  - hispa64/cmake/cadena.cmake: el compilador cruzado y musl, estático; Rust
#    para x86_64-unknown-linux-musl con nuestro enlazador;
#  - hispa64/cmake/check_for_dependencies.cmake: las dependencias, nuestras
#    bibliotecas de build/*-obj y sus cabeceras de terceros/ (lo que no hay:
#    OpenSSL, ANGLE, Vulkan, FFmpeg, SDL, fontconfig, D-Bus, PulseAudio, Qt:
#    vacío, o solo sus cabeceras);
#  - hispa64/cmake/raiz/CMakeLists.txt: la raíz (la de Ladybird pide Qt), con
#    nuestra LibCrypto (hispa64/LibCrypto), nuestro RequestServer sin OpenSSL
#    (hispa64/RequestServer), FFmpegFunctions.cpp sin FFmpeg
#    (hispa64/LibMediaCodecs) y el buscador de letras con las DejaVu
#    (hispa64/LibGfx);
#  - hispa64/pila.c (la pila del hilo principal con musl), sinopenssl.c,
#    sindbus.c y singl.c (lo de OpenSSL, D-Bus y EGL/GLES que se nombra), en
#    libh64capa.a, que va en cada programa.
# [adelgaza] Ya no estáticos (538 MB en el CD: cada uno de los seis procesos
# con su copia de LibWeb, LibJS, Skia, ICU...): las bibliotecas de Ladybird,
# compartidas (liblagom-*.so.0, BUILD_SHARED_LIBS de cadena.cmake), y las de
# terceros (las de build/*-obj, compiladas con -fPIC) con lo de libh64capa, en
# una, libh64terceros.so; los programas, PIE dinámicos con ld-musl
# (/lib/ld-musl-x86_64.so.1). En SALIDA van los programas y las bibliotecas
# que piden (DT_NEEDED, con el nombre de su SONAME), sin los símbolos.
# Y tres programas de prueba para Hispa-64:
#  - [etapa 10 i] MCRIPTO (mcripto.c): las funciones de OpenSSL de la WebCrypto
#    (hispa64/webcripto), con los vectores de las normas;
#  - MJS (mjs.c): las pruebas de LibJS. Se compila con el cruzado de C
#    (estático) junto con js.tar (terceros/ladybird/Tests/LibJS/Runtime, en
#    un tar con .incbin: haz_mjs); corre test-js-runtime, que tiene que estar
#    en su misma carpeta.
#  - MWEB (mweb.c): el navegador sin ventana sobre una página de prueba
#    (haz_mweb: web.tar con los recursos, las letras, las autoridades y la
#    página).
# Rust y cmake solo hay en el PC (rustup, la 1.98.0; cmake y ninja en
# HERR); sin ellos, se usan los programas ya hechos de build/web-obj/sal
# (copiados del PC, como los de Skia o TestLB), y se hacen MJS y MWEB; sin
# ellos, nada. Las crates de Rust, de terceros/rust-crates, sin red.
# Uso: hazweb.sh SALIDA   (HILOS=N: N a la vez). La última línea dice lo hecho.
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
B=$R/build
T=$R/terceros
L=${HISPA64_LADYBIRD:-$T/ladybird}
S=$1
[ -n "$S" ] || { echo "uso: hazweb.sh SALIDA" >&2; exit 2; }
CR=${HISPA64_CRUZADO:-$B/cruzado}
X=$CR/bin/x86_64-hispa64-musl
CC=$X-gcc
O=$B/web-obj
mkdir -p "$S"
CARGO=$(command -v cargo || true)
[ -z "$CARGO" ] && [ -x "$HOME/.cargo/bin/cargo" ] && CARGO=$HOME/.cargo/bin/cargo
HERR=${HERR:-$HOME/h64e/herr}
CMAKE=$(command -v cmake || true)
[ -z "$CMAKE" ] && [ -x "$HERR/cmake-3.31.6-linux-x86_64/bin/cmake" ] && CMAKE=$HERR/cmake-3.31.6-linux-x86_64/bin/cmake
NINJA=$(command -v ninja || true)
[ -z "$NINJA" ] && [ -x "$HERR/ninja" ] && NINJA=$HERR/ninja
PROGS=${HAZWEB_PROGS:-"Hub WebContent RequestServer ImageDecoder Compositor SystemProbe test-js-runtime js Navegador"}   # ([etapa 10 i] HAZWEB_PROGS: solo esos)

# MJS (mjs.c), con las pruebas de LibJS dentro (js.tar, como lb.tar de MLB)
haz_mjs() {
  mkdir -p "$O"
  tar --format=ustar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner -C "$L/Tests/LibJS" -cf "$O/js.tar" Runtime
  printf '\t.section .rodata\n\t.globl js_tar\n\t.globl js_tar_fin\njs_tar:\n\t.incbin "%s"\njs_tar_fin:\n\t.byte 0\n\t.section .note.GNU-stack,"",@progbits\n' "$O/js.tar" > "$O/jstar.s"
  "$CC" -O2 -Wall -fno-stack-protector -static -o "$S/MJS" "$AQUI/mjs.c" "$O/jstar.s"
  "$X-strip" --strip-unneeded "$S/MJS"
}
# MWEB (mweb.c), con lo que deja en /tmp/web dentro (web.tar): share/Lagom (los
# recursos de Ladybird, Base/res), share/fonts (las DejaVu de terceros/dejavu:
# sin fontconfig, Ladybird las toma de XDG_DATA_DIRS/fonts),
# share/autoridades.pem (las raíces para https) y paginas/ (la de prueba)
haz_mweb() {
  rm -rf "$O/webtar" && mkdir -p "$O/webtar/share/fonts"
  cp -a "$L/Base/res" "$O/webtar/share/Lagom"
  # ([etapa 10 i] las plantillas de Ladybird en español: la página de «sin
  # conexión» o de no poder llegar a un sitio, y la de las carpetas)
  cp "$AQUI/hispa64/plantillas/error.html" "$AQUI/hispa64/plantillas/directory.html" "$O/webtar/share/Lagom/ladybird/templates/"
  cp "$T/dejavu/"*.TTF "$O/webtar/share/fonts/"
  # ([0.15] Noto Emoji, la de los recursos de Ladybird, ya en share/Lagom/fonts:
  # la letra de reserva de los emoji (SystemFontMatcherHispa64.cpp), con su
  # licencia al lado: terceros/noto-emoji)
  cp "$T/noto-emoji/OFL.txt" "$O/webtar/share/Lagom/fonts/NotoEmoji-OFL.txt"
  cp "$T/noto-emoji/LEEME.txt" "$O/webtar/share/Lagom/fonts/NotoEmoji-LEEME.txt"
  # ([etapa 10 h] la DejaVu Sans entera, no la recortada de la oficina: las
  # páginas de hoy traen flechas, griego, cirílico, signos...)
  cp "$T/dejavu/DejaVuSans.ttf" "$O/webtar/share/fonts/SANS.TTF"
  # ([etapa 10 h] las autoridades de Mozilla, no solo las de Let's Encrypt)
  cp "$T/autoridades-mozilla/autoridades.pem" "$O/webtar/share/"
  cp -a "$AQUI/hispa64/paginas" "$O/webtar/paginas"
  # ([etapa 10 i] las pruebas de la WebCrypto de Ladybird, lo que dan en Linux y
  # su include.js con nuestro «internals» delante: MWEB --cripto, mwebcripto.c)
  mkdir -p "$O/webtar/cripto"
  cp -a "$L/Tests/LibWeb/Text/input/Crypto" "$O/webtar/cripto/Crypto"
  cp -a "$L/Tests/LibWeb/Text/expected/Crypto" "$O/webtar/cripto/expected"
  cat "$AQUI/hispa64/cripto-preludio.js" "$L/Tests/LibWeb/Text/input/include.js" > "$O/webtar/cripto/include.js"
  tar --format=ustar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner -C "$O/webtar" -cf "$O/web.tar" share paginas cripto
  printf '\t.section .rodata\n\t.globl web_tar\n\t.globl web_tar_fin\nweb_tar:\n\t.incbin "%s"\nweb_tar_fin:\n\t.byte 0\n\t.section .note.GNU-stack,"",@progbits\n' "$O/web.tar" > "$O/webtar.s"
  "$CC" -O2 -Wall -fno-stack-protector -static -pthread -o "$S/MWEB" "$AQUI/mweb.c" "$AQUI/mwebcripto.c" "$O/webtar.s"
  "$X-strip" --strip-unneeded "$S/MWEB"
}
# [etapa 10 i] la WebCrypto (hispa64/webcripto, sobre BearSSL y monocypher; ver su
# LEEME.txt) en build/web-obj/cripto: sinopenssl.c, webcripto/*.c, monocypher,
# lo que pide de más de BearSSL (terceros/bearssl/src64w) y, para que no falte
# nada al enlazar (libh64capa va la última, detrás de libbearssl.a), los
# objetos de BearSSL de build/bearssl64-obj (hazcurl.sh). Va en libh64capa.a.
haz_cripto() {
  local C2=$O/cripto f
  mkdir -p "$C2"
  local OPC="-O2 -fPIC -fno-stack-protector -I$T/bearssl/inc -I$T/bearssl/src -I$T/monocypher -I$AQUI/hispa64"
  # shellcheck disable=SC2086
  for f in "$AQUI"/hispa64/sinopenssl.c "$AQUI"/hispa64/webcripto/*.c "$T"/monocypher/monocypher.c "$T"/monocypher/monocypher-ed25519.c "$T"/bearssl/src64w/*.c; do
    "$CC" $OPC -c "$f" -o "$C2/$(basename "$f" .c).o"
  done
  for f in "$B"/bearssl64-obj/*.o; do
    # ([adelgaza] y si el de BearSSL es más nuevo: con -fPIC)
    if [ ! -f "$C2/$(basename "$f")" ] || [ "$f" -nt "$C2/$(basename "$f")" ]; then cp "$f" "$C2/"; fi
  done
}
# MCRIPTO (mcripto.c): las pruebas de la WebCrypto, con lo mismo que va en libh64capa
haz_mcripto() {
  "$CC" -O2 -Wall -fno-stack-protector -static -I"$AQUI" -o "$S/MCRIPTO" "$AQUI/mcripto.c" "$O"/cripto/*.o
  "$X-strip" --strip-unneeded "$S/MCRIPTO"
}
if [ -z "$CARGO" ] || [ -z "$CMAKE" ] || [ -z "$NINJA" ] || [ ! -x "$CC" ]; then
  # sin Rust o sin cmake: lo ya hecho
  if [ -f "$O/sal/Hub" ] && [ -x "$CC" ]; then
    for p in $PROGS; do [ -f "$O/sal/$p" ] && cp "$O/sal/$p" "$S/"; done
    # ([adelgaza] y sus bibliotecas compartidas)
    for l in "$O"/sal/lib*.so*; do [ -f "$l" ] && cp "$l" "$S/"; done
    [ -f "$S/Navegador" ] && mv "$S/Navegador" "$S/NAVEGADOR"
    haz_cripto
    haz_mcripto
    haz_mjs
    haz_mweb
    echo "hechos: $(cd "$S" && ls | tr '\n' ' ')"
  else
    echo "hechos: (sin Rust o sin cmake: ni build/web-obj/sal)"
  fi
  exit 0
fi
export PATH="$(dirname "$CARGO"):$(dirname "$CMAKE"):$(dirname "$NINJA"):$PATH"
export RUSTUP_TOOLCHAIN=${RUSTUP_TOOLCHAIN:-1.98.0}
HILOS=${HILOS:-1}
for l in simdutf zmij mimalloc psl woff2 brotlidec libjpeg zlib bearssl64 avif dav1d libwebp harfbuzz freetype icu skia curl sqlite simdjson zstd; do
  ls "$B/$l-obj/"*.a > /dev/null 2>&1 || { echo "hazweb.sh: falta $B/$l-obj (libs/hazlibs.sh, hazimg.sh, hazcxx.sh, hazskia.sh, hazcurl.sh)" >&2; exit 2; }
done
mkdir -p "$O/inc" "$O/llvm" "$O/sal"
# ---- 1. lo que ponen nuestras dependencias (check_for_dependencies.cmake) ----
ln -sfn "$T/harfbuzz/src" "$O/inc/harfbuzz"
ln -sfn "$T/llvm-libc" "$O/llvm/llvm-libc"
# ICU sin stubdata y con los datos de todos los idiomas (como hazlb.sh)
IC=$T/icu/source
IV=$(sed -n 's/^#define U_ICU_VERSION "\(.*\)"$/\1/p' "$IC/common/unicode/uvernum.h")
IDAT=$B/icu-datos/icudt${IV%%.*}l-ladybird.dat
[ -f "$IDAT" ] || { echo "hazweb.sh: faltan los datos de ICU de Ladybird, $IDAT (terceros/icu/LEEME.txt)" >&2; exit 2; }
if [ ! -f "$O/libicudatos.a" ] || [ "$IDAT" -nt "$O/libicudatos.a" ]; then
  printf '\t.section .rodata\n\t.balign 16\n\t.globl icudt%s_dat\n\t.type icudt%s_dat, @object\nicudt%s_dat:\n\t.incbin "%s"\n\t.size icudt%s_dat, .-icudt%s_dat\n\t.section .note.GNU-stack,"",@progbits\n' \
    "${IV%%.*}" "${IV%%.*}" "${IV%%.*}" "$IDAT" "${IV%%.*}" "${IV%%.*}" > "$O/icudatos.s"
  "$CC" -c "$O/icudatos.s" -o "$O/icudatos.o"
  rm -f "$O/libicudatos.a"; "$X-ar" rcs "$O/libicudatos.a" "$O/icudatos.o"
fi
if [ ! -f "$O/libicusin.a" ] || [ "$B/icu-obj/libicu.a" -nt "$O/libicusin.a" ]; then
  rm -f "$O/libicusin.a"; "$X-ar" rcs "$O/libicusin.a" $(ls "$B"/icu-obj/*.o | grep -v '/stubdata_')
fi
# lo nuestro de cada programa
"$CC" -O2 -fPIC -c "$AQUI/hispa64/pila.c" -o "$O/pila.o"
"$CC" -O2 -fPIC -I"$AQUI/hispa64/incluir" -c "$AQUI/hispa64/sindbus.c" -o "$O/sindbus.o"
"$CC" -O2 -fPIC -DEGL_NO_X11 -I"$T/angle-cabeceras" -c "$AQUI/hispa64/singl.c" -o "$O/singl.o"
haz_cripto
# ([etapa 10 i] libh64capa.a solo se cambia si cambia lo de dentro)
rm -f "$O/libh64capa.nueva.a"; "$X-ar" rcsD "$O/libh64capa.nueva.a" "$O/pila.o" "$O/sindbus.o" "$O/singl.o" "$O"/cripto/*.o
if cmp -s "$O/libh64capa.nueva.a" "$O/libh64capa.a"; then rm -f "$O/libh64capa.nueva.a"
else mv "$O/libh64capa.nueva.a" "$O/libh64capa.a"
fi
# [adelgaza] libh64terceros.so: las bibliotecas de terceros enteras
# (--whole-archive: lo que pida cualquiera de Ladybird) y libh64capa, en una
# biblioteca compartida (una sola tabla de símbolos que mirar, un solo mmap);
# ICU con sus datos dentro (27 MB, prestados de la unidad, sin copiar). Se
# rehace si cambia alguna de dentro; los programas no hace falta enlazarlos
# otra vez (ld-musl la busca al arrancar). -Bsymbolic: lo de dentro se llama
# sin pasar por la PLT ni buscar el símbolo (menos relocalizaciones al
# arrancar); los datos, no (-Bsymbolic-functions: las copias de los PIE).
TER_LIBS="$B/skia-obj/libskia.a $B/harfbuzz-obj/libharfbuzz.a $B/freetype-obj/libfreetype.a $O/libicusin.a $O/libicudatos.a
  $B/libjpeg-obj/libjpeg.a $B/libpng-obj/libpng.a $B/libwebp-obj/libwebp.a $B/avif-obj/libavif.a $B/dav1d-obj/libdav1d.a
  $B/woff2-obj/libwoff2.a $B/brotlidec-obj/libbrotlidec.a $B/curl-obj/libcurl.a $B/bearssl64-obj/libbearssl.a $B/psl-obj/libpsl.a
  $B/zstd-obj/libzstd.a $B/zlib-obj/libz.a $B/sqlite-obj/libsqlite.a $B/simdjson-obj/libsimdjson.a $B/simdutf-obj/libsimdutf.a
  $B/zmij-obj/libzmij.a $B/mimalloc-obj/libmimalloc.a $O/libh64capa.a"
TER=$O/libh64terceros.so
haz_ter=0
[ -f "$TER" ] || haz_ter=1
[ "$AQUI/hazweb.sh" -nt "$TER" ] && haz_ter=1
# shellcheck disable=SC2086
for l in $TER_LIBS; do [ "$l" -nt "$TER" ] && haz_ter=1; done
if [ $haz_ter = 1 ]; then
  # shellcheck disable=SC2086
  "$X-g++" -shared -o "$TER.nueva" -Wl,-soname,libh64terceros.so -Wl,--hash-style=gnu -Wl,-O1 -Wl,-Bsymbolic-functions -Wl,-z,pack-relative-relocs \
    -Wl,-z,defs -Wl,--allow-multiple-definition -Wl,--wrap=pthread_getattr_np \
    -Wl,--whole-archive $TER_LIBS -Wl,--no-whole-archive -pthread -lm
  mv "$TER.nueva" "$TER"
fi
# ---- 2. las crates de crates.io, de terceros/rust-crates, sin red (como
# hazlb.sh: crates.py las comprueba con el Cargo.lock y las abre en V; cargo
# las toma de ahí por la configuración de CARGO_HOME) ----
V=$O/vendor
if [ ! -f "$V/.hecho" ] || [ "$T/rust-crates/LEEME.txt" -nt "$V/.hecho" ]; then
  rm -rf "$V" && mkdir -p "$V"
  python3 -I "$AQUI/crates.py" "$L/Cargo.lock" "$T/rust-crates" "$V"
  touch "$V/.hecho"
fi
export CARGO_HOME=$O/cargo-home
mkdir -p "$CARGO_HOME"
cat > "$CARGO_HOME/config.toml" << FIN
[source.crates-io]
replace-with = "terceros"
[source.terceros]
directory = "$V"
[net]
offline = true
FIN
# ---- 3. el CMake de Ladybird, con nuestra raíz y nuestra cadena ----
C=$O/cmake
mkdir -p "$C"
"$CMAKE" -G Ninja -S "$AQUI/hispa64/cmake/raiz" -B "$C" -DCMAKE_TOOLCHAIN_FILE="$AQUI/hispa64/cmake/cadena.cmake" \
  -DHISPA64_R="$R" -DHISPA64_LADYBIRD="$L" -DCMAKE_MODULE_PATH="$AQUI/hispa64/cmake" -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_JS_JIT=OFF -DLADYBIRD_ENABLE_CCACHE=OFF -DENABLE_NETWORK_DOWNLOADS=OFF -DLADYBIRD_CACHE_DIR="$AQUI/hispa64/cache" \
  -DLADYBIRD_ENABLE_UPDATE_CHECK=OFF -DBUILD_TESTING=OFF > "$O/cmake.txt" 2>&1 || { tail -20 "$O/cmake.txt" >&2; exit 2; }
echo "hazweb.sh: Ladybird, con $HILOS a la vez" >&2
# shellcheck disable=SC2046
nice "$NINJA" -C "$C" -j "$HILOS" $(for p in $PROGS; do echo "bin/$p"; done) > "$O/ninja.txt" 2>&1 || { grep -a -A8 '^FAILED' "$O/ninja.txt" | head -40 >&2; exit 2; }
for p in $PROGS; do
  "$X-strip" --strip-unneeded -o "$O/sal/$p" "$C/bin/$p"
  cp "$O/sal/$p" "$S/"
done
# [adelgaza] las bibliotecas que piden (DT_NEEDED, y las que piden esas), con el
# nombre de su SONAME (liblagom-web.so.0), sin símbolos: de cmake/lib, o
# libh64terceros.so; libc.so es ld-musl, y libstdc++.so.6 y libgcc_s.so.1 ya
# van en la unidad (hazcxx.sh)
necesita() { "$X-readelf" -d "$1" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'; }
pend=$(for p in $PROGS; do necesita "$O/sal/$p"; done | sort -u)
vistas=" "
while [ -n "$pend" ]; do
  sig=""
  for l in $pend; do
    case "$vistas" in *" $l "*) continue ;; esac
    vistas="$vistas$l "
    case $l in libc.so|libstdc++.so.6|libgcc_s.so.1|libm.so|libpthread.so*) continue ;; esac
    if [ "$l" = libh64terceros.so ]; then f=$TER
    elif [ -e "$C/lib/$l" ]; then f=$(readlink -f "$C/lib/$l")
    else echo "hazweb.sh: no encuentro $l" >&2; exit 2
    fi
    "$X-strip" --strip-unneeded -o "$O/sal/$l" "$f"
    cp "$O/sal/$l" "$S/"
    sig="$sig $(necesita "$O/sal/$l")"
  done
  pend=$(echo "$sig" | tr ' ' '\n' | sort -u | grep -v '^$' || true)
done
# ([etapa 10 h] la interfaz, NAVEGADOR: con mayúsculas, como los demás programas de Hispa-64)
[ -f "$S/Navegador" ] && mv "$S/Navegador" "$S/NAVEGADOR"
haz_mcripto
haz_mjs
haz_mweb
echo "hechos: $(cd "$S" && ls | tr '\n' ' ')"
