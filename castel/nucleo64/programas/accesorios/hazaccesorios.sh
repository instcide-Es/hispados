#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/accesorios/hazaccesorios.sh SALIDA [musl|anfitrion|asan]
# Los accesorios de Hispa-64 (docs/64/HISPA-64.md, «Los accesorios de
# Hispa-64»), con la biblioteca de la Oficina 64 (oficina/comun con OFI_HOY:
# el tema, la cinta, la letra a la escala, los cuadros) y lo común de aquí
# (ap.c):
#   CALCULADORA  estándar, científica, de oficina (euros, IVA, cinta) y el
#                conversor de unidades (calculadora.c, decimal.c, unidades.c)
#   RELOJ        el calendario con los festivos, las alarmas (con su vigía,
#                RELOJ --vigia, que avisa aunque el Reloj esté cerrado), el
#                cronómetro, la cuenta atrás y los relojes del mundo
#                (reloj.c, festivos.c, zonas.c)
#   CARACTERES   el Mapa de caracteres: todas las letras de la DejaVu Sans,
#                por bloques, buscar por el nombre (en español y en inglés),
#                copiar (caracteres.c y los nombres de haznombres.py)
#   BLOC         el Bloc de notas (../bloc/): pestañas, buscar y reemplazar
#                con expresiones, los colores de cada lenguaje, comparar,
#                el guardado automático
#   LECTOR       el Lector de PDF con ventana (../lector/), con el motor de
#                Hispa-PDF (castel/nucleo32/pdf, tal cual)
#   ACERCA       [h64-acerca-de] el «Acerca de Hispa-64» del sistema (acerca.c:
#                el emblema, la versión, el equipo y los derechos de Carlos)
# musl (lo de serie): estáticos con musl-gcc, para la unidad de Hispa-64 (los
# objetos, en build/accesorios-obj). anfitrion: para Linux, con la ventana
# de mentira de comun/so_anfitrion.c (las pruebas: pruebas_accesorios.sh);
# asan, lo mismo con ASan y UBSan. Sin «make -j». Dice en la última línea
# lo que ha hecho («hechos: CALCULADORA RELOJ ...»).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1; MODO=${2:-musl}
[ -n "$S" ] || { echo "uso: hazaccesorios.sh SALIDA [musl|anfitrion|asan]" >&2; exit 2; }
mkdir -p "$S"; S=$(cd "$S" && pwd)
OFI=$R/castel/nucleo32/oficina
HP=$R/castel/nucleo32/pdf
BL=$AQUI/../bloc
LE=$AQUI/../lector
case "$MODO" in
  musl)
    CC=$R/build/musl/bin/musl-gcc
    [ -x "$CC" ] || { echo "hechos: (sin musl)"; exit 0; }
    O=$R/build/accesorios-obj
    CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY"
    LD="-static"
    SO=so_hispa64 ;;
  anfitrion)
    CC=gcc; O=$S/obj; CF="-std=gnu11 -O2 -g -DOFI_HOY"; LD=""; SO=so_anfitrion ;;
  asan)
    CC=gcc; O=$S/obj-asan
    CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -DOFI_HOY"
    LD="-fsanitize=address,undefined"; SO=so_anfitrion ;;
  *) echo "hazaccesorios.sh: ¿$MODO?" >&2; exit 2 ;;
esac
mkdir -p "$O"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result"
INC="-I$OFI/comun -I$AQUI -I$AQUI/../ventanas -I$R/terceros/miniz -I$R/terceros/stb"
# compila FUENTE.c OBJETO [-w] [más banderas]: solo si ha cambiado (o una cabecera)
compila() {
  local c=$1 o=$2 w=$W
  shift 2
  if [ "${1:-}" = "-w" ]; then w="-w"; shift; fi
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" "$AQUI/../comun64" "$BL" "$LE" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$CC" $CF $w $INC "$@" -c "$c" -o "$o"
  fi
}
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
# (las DejaVu recortadas de la oficina y, delante, la DejaVu Sans entera de la
# unidad, /DEJAVU.TTF, si está: ap_letras.c)
if [ ! -f "$O/ap_letras.o" ] || [ "$AQUI/ap_letras.c" -nt "$O/ap_letras.o" ] || [ "$O/letras_dejavu.c" -nt "$O/ap_letras.o" ]; then
  # shellcheck disable=SC2086
  "$CC" $CF -w $INC -I"$O" -c "$AQUI/ap_letras.c" -o "$O/ap_letras.o"
fi
COMUN="$O/ap_letras.o"
for c in texto ttf letras lienzo ui cinta iconos hoy orto avisa archivo_hoy; do
  f=""; [ $c = letras ] && f="-w"
  compila "$OFI/comun/$c.c" "$O/comun_$c.o" $f; COMUN="$COMUN $O/comun_$c.o"
done
compila "$OFI/comun/$SO.c" "$O/comun_$SO.o"
COMUN="$COMUN $O/comun_$SO.o"
compila "$AQUI/ap.c" "$O/ap.o"; COMUN="$COMUN $O/ap.o"
HECHOS=""
enlaza() {   # NOMBRE OBJETOS...
  local n=$1; shift
  # shellcheck disable=SC2086
  "$CC" $LD -o "$S/$n" "$@" $COMUN -lm
  HECHOS="$HECHOS $n"
}
# la Calculadora
for c in calculadora decimal unidades; do compila "$AQUI/$c.c" "$O/$c.o"; done
enlaza CALCULADORA "$O/calculadora.o" "$O/decimal.o" "$O/unidades.o"
# el Reloj
if [ -f "$AQUI/reloj.c" ]; then
  for c in reloj festivos zonas; do compila "$AQUI/$c.c" "$O/$c.o"; done
  enlaza RELOJ "$O/reloj.o" "$O/festivos.o" "$O/zonas.o"
fi
# el Mapa de caracteres (los nombres, de haznombres.py con la DejaVu Sans entera)
if [ -f "$AQUI/caracteres.c" ]; then
  if [ ! -f "$O/nombres.c" ] || [ "$AQUI/haznombres.py" -nt "$O/nombres.c" ]; then
    python3 -I "$AQUI/haznombres.py" "$R/terceros/dejavu/DejaVuSans.ttf" "$O/nombres.c"
  fi
  compila "$O/nombres.c" "$O/nombres.o" -w
  compila "$AQUI/caracteres.c" "$O/caracteres.o"
  enlaza CARACTERES "$O/caracteres.o" "$O/nombres.o"
fi
# el Bloc de notas (las tablas de los lenguajes, las de Hispa-Pentium: nucleo32/bloc/lenguajes)
if [ -f "$BL/bloc.c" ]; then
  if [ ! -f "$O/lenguajes_txt.c" ] || [ -n "$(find "$R/castel/nucleo32/bloc/lenguajes" "$BL/hazlen.py" -newer "$O/lenguajes_txt.c" 2> /dev/null | head -1)" ]; then
    python3 -I "$BL/hazlen.py" "$R/castel/nucleo32/bloc/lenguajes" "$O/lenguajes_txt.c"
  fi
  compila "$O/lenguajes_txt.c" "$O/lenguajes_txt.o" -w
  BOBJ="$O/lenguajes_txt.o"
  for c in bloc texto_bloc lenguajes difer; do compila "$BL/$c.c" "$O/bloc_$c.o" -I"$BL"; BOBJ="$BOBJ $O/bloc_$c.o"; done
  # shellcheck disable=SC2086
  enlaza BLOC $BOBJ
fi
# el Lector de PDF: el motor de Hispa-PDF (castel/nucleo32/pdf), con sus
# nombres de ayuda cambiados (fmt, dice... son también de la oficina) y lo
# que pide su so.h, con el de la oficina (lector/puente.c)
if [ -f "$LE/lector.c" ]; then
  REN="-Dfmt=hpdf_fmt -Dvfmt=hpdf_vfmt -Ddice=hpdf_dice -Dutf8_a_437=hpdf_utf8_a_437 -Dde_437=hpdf_de_437 -Da_utf8=hpdf_a_utf8"
  [ -f "$O/hpdf_fuentes.c" ] && [ "$O/hpdf_fuentes.c" -nt "$HP/haz_fuentes.py" ] || python3 -I "$HP/haz_fuentes.py" "$R/terceros/dejavu" "$O/hpdf_fuentes.c"
  HPO=""
  for c in objetos documento filtros cifra escribe paginas util imagen fuente pinta texto miniz_hpdf; do
    o=$O/hpdf_$c.o
    if [ ! -f "$o" ] || [ "$HP/$c.c" -nt "$o" ] || [ -n "$(find "$HP" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
      # shellcheck disable=SC2086
      "$CC" ${CF/-DOFI_HISPA64/} -w $REN -I"$HP" -I"$R/terceros/miniz" -I"$R/terceros/stb" -c "$HP/$c.c" -o "$o"
    fi
    HPO="$HPO $o"
  done
  [ -f "$O/hpdf_fuentesc.o" ] && [ "$O/hpdf_fuentesc.o" -nt "$O/hpdf_fuentes.c" ] || "$CC" $CF -w -I"$HP" -c "$O/hpdf_fuentes.c" -o "$O/hpdf_fuentesc.o"
  # shellcheck disable=SC2086
  compila "$LE/puente.c" "$O/lector_puente.o" $REN -I"$HP"
  # shellcheck disable=SC2086
  compila "$LE/lector.c" "$O/lector.o" -I"$HP" -I"$LE"
  # shellcheck disable=SC2086
  compila "$LE/formulario.c" "$O/lector_formulario.o" $REN -I"$HP" -I"$LE"
  # shellcheck disable=SC2086
  enlaza LECTOR "$O/lector.o" "$O/lector_formulario.o" "$O/lector_puente.o" $HPO "$O/hpdf_fuentesc.o"
fi
# [h64-acerca-de] el «Acerca de Hispa-64» (la versión, la del núcleo: hispa64.cas)
if [ -f "$AQUI/acerca.c" ]; then
  V64=$(grep -m1 'constante VERSIÓN = "' "$R/castel/nucleo64/hispa64.cas" | cut -d'"' -f2)
  compila "$AQUI/acerca.c" "$O/acerca.o" -DH64_VERSION="\"${V64:-?}\""
  enlaza ACERCA "$O/acerca.o"
fi
if [ "$MODO" = musl ]; then
  for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
  # la DejaVu Sans entera, en la unidad (la usan también Skia y el Navegador)
  [ -f "$S/DEJAVU.TTF" ] || { cp "$R/terceros/dejavu/DejaVuSans.ttf" "$S/DEJAVU.TTF"; HECHOS="$HECHOS DEJAVU.TTF"; }
fi
echo "hechos:$HECHOS"
