# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# hispa64/cmake/cadena.cmake - Hispa-64, etapa 10 g (docs/64/HISPA-64.md,
# sección 24): la «cadena» de CMake para compilar Ladybird con su propio CMake
# para Hispa-64: el compilador cruzado (build/cruzado: GCC 14.3 con nuestra
# musl), y Rust para x86_64-unknown-linux-musl con el mismo enlazador y sin la
# musl de Rust (como hazlb.sh).
# [adelgaza] Ya no estático: las bibliotecas de Ladybird, compartidas
# (liblagom-*.so.0, como Ladybird en Linux: BUILD_SHARED_LIBS, -fPIC, su
# visibilidad escondida con los X_API, -fno-semantic-interposition y
# -Bsymbolic-non-weak-functions), y las de terceros juntas en una,
# libh64terceros.so (hazweb.sh); los programas, PIE dinámicos con ld-musl. Así
# los seis procesos del navegador comparten una sola copia (las páginas de la
# unidad en memoria se prestan, sin copiar) y el CD pasa de 538 MB a menos de
# la mitad. Sin LTO: el cruzado es --disable-lto --disable-plugin.
# Lo usa hazweb.sh: cmake -DCMAKE_TOOLCHAIN_FILE=cadena.cmake -DHISPA64_R=...
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
if (NOT HISPA64_R)
    set(HISPA64_R "$ENV{HISPA64_R}")
endif()
set(HISPA64_R "${HISPA64_R}" CACHE PATH "La raíz del repositorio (build/ y terceros/)")
# (las pruebas del compilador de CMake leen esta cadena otra vez sin las -D:
# por el entorno)
set(ENV{HISPA64_R} "${HISPA64_R}")
set(HISPA64_CRUZADO "${HISPA64_R}/build/cruzado" CACHE PATH "El compilador cruzado")
set(CMAKE_C_COMPILER "${HISPA64_CRUZADO}/bin/x86_64-hispa64-musl-gcc")
set(CMAKE_CXX_COMPILER "${HISPA64_CRUZADO}/bin/x86_64-hispa64-musl-g++")
set(CMAKE_AR "${HISPA64_CRUZADO}/bin/x86_64-hispa64-musl-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "${HISPA64_CRUZADO}/bin/x86_64-hispa64-musl-ranlib" CACHE FILEPATH "")
set(CMAKE_STRIP "${HISPA64_CRUZADO}/bin/x86_64-hispa64-musl-strip" CACHE FILEPATH "")
set(CMAKE_FIND_ROOT_PATH "${HISPA64_CRUZADO}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# ([adelgaza] bibliotecas compartidas y programas PIE; sin RPATH: ld-musl
# las busca en /lib, que en Hispa-64 es la unidad en memoria; --hash-style=gnu:
# la tabla de GNU, la que mira ld-musl antes, con su filtro de Bloom)
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON CACHE BOOL "" FORCE)
set(CMAKE_SKIP_RPATH ON CACHE BOOL "" FORCE)
# (-Bsymbolic-functions: lo de cada biblioteca, llamado por ella misma sin
# buscar el símbolo al arrancar ni pasar por la PLT; Ladybird pide
# -Bsymbolic-non-weak-functions, que es de lld: el ld de GNU 2.44 no lo sabe y
# CMake lo dejaba sin poner. Sin él, 110.000 relocalizaciones con símbolo que
# buscar en 45 bibliotecas en cada proceso. Con FORCE: también al configurar
# otra vez)
set(CMAKE_EXE_LINKER_FLAGS "-pthread -Wl,--hash-style=gnu -Wl,-O1 -Wl,--allow-multiple-definition" CACHE STRING "" FORCE)
set(CMAKE_SHARED_LINKER_FLAGS "-pthread -Wl,--hash-style=gnu -Wl,-O1 -Wl,--allow-multiple-definition -Wl,-Bsymbolic-functions" CACHE STRING "" FORCE)
# -w: sin avisos (Ladybird pide -Werror; con GCC 14 y musl salen avisos que no
# son fallos)
set(CMAKE_C_FLAGS_INIT "-w")
set(CMAKE_CXX_FLAGS_INIT "-w")
# Rust: la musl de Hispa-64 y nuestro enlazador (rust_crate.cmake pone
# CARGO_TARGET_..._LINKER al compilador de C)
set(RUST_TARGET_TRIPLE "x86_64-unknown-linux-musl" CACHE INTERNAL "Rust target triple")
# (--cap-lints=warn: sin el JIT, rustc ve código sin usar y, con -Dwarnings,
# pararía)
set(RUSTC_TARGET_CPU_FLAGS "-Clink-self-contained=no;-Ctarget-feature=+crt-static;--cap-lints=warn" CACHE STRING "" FORCE)
# lo nuestro que va en cada programa: la pila del hilo principal
# (hispa64/pila.c), lo de OpenSSL, D-Bus y EGL y la WebCrypto; [adelgaza] con
# todas las bibliotecas de terceros, en build/web-obj/libh64terceros.so
# (hazweb.sh), con cada programa y cada biblioteca compartida
set(CMAKE_C_STANDARD_LIBRARIES "-Wl,--wrap=pthread_getattr_np ${HISPA64_R}/build/web-obj/libh64terceros.so" CACHE STRING "" FORCE)
set(CMAKE_CXX_STANDARD_LIBRARIES "-Wl,--wrap=pthread_getattr_np ${HISPA64_R}/build/web-obj/libh64terceros.so" CACHE STRING "" FORCE)
# las bibliotecas estáticas se piden unas a otras en los dos sentidos (LibGfx
# llama a libgfx_rust y libgfx_rust a LibGfx): todas entre --start-group y
# --end-group, como cuando se enlazan con bibliotecas compartidas
set(CMAKE_CXX_LINK_EXECUTABLE "<CMAKE_CXX_COMPILER> <FLAGS> <CMAKE_CXX_LINK_FLAGS> <LINK_FLAGS> <OBJECTS> -o <TARGET> -Wl,--start-group <LINK_LIBRARIES> -Wl,--end-group")
set(CMAKE_C_LINK_EXECUTABLE "<CMAKE_C_COMPILER> <FLAGS> <CMAKE_C_LINK_FLAGS> <LINK_FLAGS> <OBJECTS> -o <TARGET> -Wl,--start-group <LINK_LIBRARIES> -Wl,--end-group")
# ([adelgaza] y lo mismo con las compartidas)
set(CMAKE_CXX_CREATE_SHARED_LIBRARY "<CMAKE_CXX_COMPILER> <CMAKE_SHARED_LIBRARY_CXX_FLAGS> <LANGUAGE_COMPILE_FLAGS> <LINK_FLAGS> <CMAKE_SHARED_LIBRARY_CREATE_CXX_FLAGS> <SONAME_FLAG><TARGET_SONAME> -o <TARGET> <OBJECTS> -Wl,--start-group <LINK_LIBRARIES> -Wl,--end-group")
set(CMAKE_C_CREATE_SHARED_LIBRARY "<CMAKE_C_COMPILER> <CMAKE_SHARED_LIBRARY_C_FLAGS> <LANGUAGE_COMPILE_FLAGS> <LINK_FLAGS> <CMAKE_SHARED_LIBRARY_CREATE_C_FLAGS> <SONAME_FLAG><TARGET_SONAME> -o <TARGET> <OBJECTS> -Wl,--start-group <LINK_LIBRARIES> -Wl,--end-group")
