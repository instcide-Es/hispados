#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/hazinstalar.sh SALIDA - Hispa-64, etapa 12
# (docs/64/HISPA-64.md, sección 29): INSTALAR y ACTUALIZAR, con musl
# (estáticos) y la capa «so» de la oficina (las ventanas; los objetos de
# hazventanas.sh, en build/ventanas-obj, que lo llama al acabar); ACTUALIZAR
# con libcurl y BearSSL (los de hazcurl.sh), monocypher (Ed25519) y
# [Hispa-Servidor] ML-DSA-65 (nucleo32/ssh/mldsa65.c) para la doble firma
# del catálogo (firmacat.c), y el vigía de las actualizaciones
# ([h64-aviso-actualizar] vigia.c, con avisa.o de hazventanas.sh).
#   CLAVE_PRUEBA=64 cifras hexadecimales y CLAVE_PRUEBA_PQ=3904 (la pública
#   ML-DSA-65): ACTUALIZAR con esas claves públicas en vez de las de la
#   familia (solo para las pruebas: pruebas.sh; las dos o ninguna)
# Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazinstalar.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
OFI=$R/castel/nucleo32/oficina
O=$R/build/ventanas-obj
I=$R/build/instalar-obj
mkdir -p "$I" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-result -Wno-format-truncation"
INC="-I$OFI/comun -I$AQUI -I$AQUI/../usuarios"
COMUN="$O/comun_texto.o $O/comun_ttf.o $O/comun_letras.o $O/comun_lienzo.o $O/letras_dejavu.o $O/so_hispa64.o"
for f in $COMUN "$O/cuentas.o" "$O/monocypher_cu.o"; do [ -f "$f" ] || { echo "hazinstalar: falta $f (hazventanas.sh)" >&2; exit 1; }; done
compila() {   # FUENTE OBJETO [opciones]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$AQUI" "$R/castel/nucleo32/ssh" "$R/castel/nucleo64/firma" -maxdepth 1 -name '*.h' -newer "$o" | head -1)" ] || [ "$AQUI/hazinstalar.sh" -nt "$o" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $W $INC "$@" -c "$c" -o "$o"
  fi
}
compila "$AQUI/disco.c" "$I/disco.o"
compila "$AQUI/ui.c" "$I/ui.o"
compila "$AQUI/instalar.c" "$I/instalar.o"
# shellcheck disable=SC2086
# ([etapa 13] con las cuentas: --clave, y la casa ya del primer usuario)
"$M" -static -o "$S/INSTALAR" "$I/instalar.o" "$I/disco.o" "$I/ui.o" "$O/cuentas.o" "$O/monocypher_cu.o" $COMUN -lm
HECHOS="INSTALAR"
if [ -f "$AQUI/actualizar.c" ]; then
  BR=$R/terceros/bearssl
  OC=$R/build/curl-obj
  OB=$R/build/bearssl64-obj
  MC=$R/terceros/monocypher
  if [ -f "$OC/libcurl.a" ] && [ -f "$OB/libbearssl.a" ] && [ -f "$OC/src/ca_embed.o" ]; then
    compila "$MC/monocypher.c" "$I/monocypher.o" -w
    compila "$MC/monocypher-ed25519.c" "$I/monocypher-ed25519.o" -w
    compila "$AQUI/vigia.c" "$I/vigia.o" -I"$R/terceros/curl/include" -DCURL_STATICLIB
    compila "$AQUI/serie.c" "$I/serie.o"
    [ -f "$O/avisa.o" ] || { echo "hazinstalar: falta $O/avisa.o (hazventanas.sh)" >&2; exit 1; }
    SSHD=$R/castel/nucleo32/ssh
    compila "$SSHD/mldsa65.c" "$I/mldsa65.o"
    compila "$AQUI/firmacat.c" "$I/firmacat.o" -I"$SSHD" -I"$MC"
    PQINC="-I$SSHD -I$R/castel/nucleo64"
    # [etapa 13, AC-1] con la clave de prueba, en otro objeto (que se hace
    # siempre y se borra al acabar): el de verdad, actualizar.o, nunca la
    # lleva, aunque las pruebas se corten o vayan a la vez que imagen.sh
    AO=$I/actualizar.o
    rm -f "$I/actualizar.prueba"
    if [ -n "${CLAVE_PRUEBA:-}" ]; then
      [ ${#CLAVE_PRUEBA_PQ} -eq 3904 ] 2> /dev/null || { echo "hazinstalar: con CLAVE_PRUEBA hace falta también CLAVE_PRUEBA_PQ (la pública ML-DSA-65 de prueba: 3904 cifras)" >&2; exit 1; }
      AO=$(mktemp --suffix=.o "$I/actualizar-prueba.XXXXXX")
      # shellcheck disable=SC2086
      "$M" $CF $W $INC $PQINC -I"$R/terceros/curl/include" -I"$BR/inc" -I"$MC" -I"$R/castel/nucleo32" -DCURL_STATICLIB "-DCLAVE_PRUEBA=\"$CLAVE_PRUEBA\"" "-DCLAVE_PRUEBA_PQ=\"$CLAVE_PRUEBA_PQ\"" -c "$AQUI/actualizar.c" -o "$AO"
    else
      # shellcheck disable=SC2086
      compila "$AQUI/actualizar.c" "$AO" $PQINC -I"$R/terceros/curl/include" -I"$BR/inc" -I"$MC" -I"$R/castel/nucleo32" -DCURL_STATICLIB
    fi
    # shellcheck disable=SC2086
    "$M" -static -o "$S/ACTUALIZAR" "$AO" "$I/vigia.o" "$I/serie.o" "$O/avisa.o" "$I/disco.o" "$I/ui.o" "$I/firmacat.o" "$I/mldsa65.o" "$I/monocypher.o" "$I/monocypher-ed25519.o" "$OC/src/ca_embed.o" "$OC/libcurl.a" "$OB/libbearssl.a" $COMUN -lm
    HECHOS="$HECHOS ACTUALIZAR"
    [ "$AO" = "$I/actualizar.o" ] || rm -f "$AO"
  fi
fi
for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
echo "hechos: $HECHOS"
