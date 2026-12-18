#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/hazventanas.sh SALIDA - Hispa-64, etapa 8
# (docs/64/HISPA-64.md, sección 14): los programas gráficos, con musl
# (estáticos, con musl-gcc: hazmusl.sh lo hace antes) y la biblioteca común
# de la oficina de Hispa-Pentium (castel/nucleo32/oficina/comun, con
# so_hispa64.c en vez de so_pentium.c):
#   VENTANAS   el servidor de ventanas y el escritorio (ventanas/ventanas.c)
#   ESCRITORIO [h64-prioridad-foco] la orden ESCRITORIO LATENCIA (y PRIORIDAD)
#   PRIOPRB    [h64-prioridad-foco] la prueba de la prioridad y del foco
#   NOTAS      el bloc de notas (ventanas/notas.c)
#   REDWIFI    [etapa 13] la ventana del Wi-Fi (wifi/redwifi.c)
#   EQUIPO, AJUSTES  [h64-archivos] Archivos (el explorador) y los Ajustes
#              del sistema (equipo/hazequipo.sh)
#   TERMINAL, CAPTURA, AVISA  [h64-terminal] el Terminal, la captura de
#              pantalla y las notificaciones (hazterminal.sh)
#   PLUMA      Pluma 2, el procesador de textos (oficina/pluma, tal cual)
#   CUENTAS    Cuentas 2, la hoja de cálculo (oficina/cuentas, tal cual)
#   DICCIO.DAT [Oficina 64] el diccionario del corrector de Pluma y Cuentas
#   LETRAS.TAR, LETRAS2.TAR [Oficina 64] las letras del sistema (terceros/letras)
#   SINONIM.DAT [Oficina 64] los sinónimos de español (terceros/sinonimos)
#   CALCULADORA, RELOJ, CARACTERES, BLOC, LECTOR, DEJAVU.TTF  [accesorios 64]
#              los accesorios, el Bloc de notas y el Lector de PDF
#              (accesorios/hazaccesorios.sh)
#   TERMO, MTERMO [h64-termo] el Termómetro y su prueba (termo/haztermo.sh)
#   PDF        [etapa 11 a] Hispa-PDF (castel/nucleo32/pdf, tal cual): la orden PDF
#   IMPRIMIR   [etapa 11 a] imprimir por IPP, sin CUPS (imprimir/imprimir.c)
#   INSTALAR, ACTUALIZAR  [etapa 12] instalar en el disco y actualizar
#              (instalar/hazinstalar.sh)
#   USUARIOS, ADMIN, ENTRAR  [etapa 13] las cuentas, como administrador y la
#              entrada en la consola (usuarios/hazusuarios.sh)
#   DISCOS     [h64-discos] los discos: particionar y formatear (discos/haz.sh)
# Los objetos se guardan en build/ventanas-obj (solo se rehacen los que han
# cambiado). Con SIN_OFICINA=1, sin Pluma ni Cuentas. Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../.." && pwd)          # la raíz del repositorio
S=$1
[ -n "$S" ] || { echo "uso: hazventanas.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
OFI=$R/castel/nucleo32/oficina
V=$AQUI/ventanas
O=$R/build/ventanas-obj
mkdir -p "$O" "$S"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64"
INC="-I$OFI/comun -I$V -I$AQUI/wifi -I$R/terceros/miniz -I$R/terceros/stb"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -Wno-unused-result"
[ -f "$O/letras_dejavu.c" ] && [ "$O/letras_dejavu.c" -nt "$OFI/comun/haz_letras.py" ] || python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
OBJS=""
# compila FUENTE.c OBJETO [-w]
compila() {
  local c=$1 o=$2 w=$W
  [ "${3:-}" = "-w" ] && w="-w"
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$V" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
    # shellcheck disable=SC2086
    "$M" $CF $w $INC -c "$c" -o "$o"
  fi
}
# lo común: lo de la oficina que usan todos
COMUN=""
for c in texto ttf letras lienzo; do
  f=""; [ $c = letras ] && f="-w"
  compila "$OFI/comun/$c.c" "$O/comun_$c.o" $f; COMUN="$COMUN $O/comun_$c.o"
done
compila "$O/letras_dejavu.c" "$O/letras_dejavu.o" -w
compila "$OFI/comun/so_hispa64.c" "$O/so_hispa64.o"
COMUN="$COMUN $O/letras_dejavu.o $O/so_hispa64.o"
# [etapa 13] las cuentas (programas/usuarios/cuentas.c, con monocypher:
# Argon2id): la pantalla de entrada de VENTANAS, y USUARIOS, ADMIN y ENTRAR
MC=$R/terceros/monocypher
if [ ! -f "$O/cuentas.o" ] || [ "$AQUI/usuarios/cuentas.c" -nt "$O/cuentas.o" ] || [ "$AQUI/usuarios/cuentas.h" -nt "$O/cuentas.o" ]; then
  # shellcheck disable=SC2086
  "$M" $CF $W -I"$MC" -c "$AQUI/usuarios/cuentas.c" -o "$O/cuentas.o"
fi
[ -f "$O/monocypher_cu.o" ] && [ "$O/monocypher_cu.o" -nt "$MC/monocypher.c" ] || "$M" $CF -w -c "$MC/monocypher.c" -o "$O/monocypher_cu.o"
INC="$INC -I$AQUI/usuarios"
compila "$V/ventanas.c" "$O/ventanas.o"
compila "$V/inicio.c" "$O/inicio.o"          # [h64-menu-inicio] el menú Inicio
compila "$V/notas.c" "$O/notas.o"
# [h64-terminal] las notificaciones y la captura de pantalla (en VENTANAS)
compila "$V/avisos.c" "$O/avisos.o"
compila "$V/captura_v.c" "$O/captura_v.o"
compila "$V/camara_v.c" "$O/camara_v.o"      # [la cámara] la pregunta del permiso y el aviso de la barra
compila "$V/grabar_v.c" "$O/grabar_v.o"      # [grabar] la pregunta «¿Grabar el disco?» y el aviso de la barra
compila "$OFI/comun/avisa.c" "$O/avisa.o"
compila "$V/latencia_v.c" "$O/latencia_v.o"  # [h64-prioridad-foco] ESCRITORIO LATENCIA
# shellcheck disable=SC2086
"$M" -static -o "$S/VENTANAS" "$O/ventanas.o" "$O/inicio.o" "$O/avisos.o" "$O/captura_v.o" "$O/camara_v.o" "$O/grabar_v.o" "$O/avisa.o" "$O/latencia_v.o" "$O/cuentas.o" "$O/monocypher_cu.o" $COMUN -lm
# shellcheck disable=SC2086
"$M" -static -o "$S/NOTAS" "$O/notas.o" $COMUN -lm
# [h64-prioridad-foco] la orden ESCRITORIO (LATENCIA, PRIORIDAD) y PRIOPRB, su prueba (pruebas_foco64.sh)
compila "$V/escritorio_orden.c" "$O/escritorio_orden.o"
"$M" -static -o "$S/ESCRITORIO" "$O/escritorio_orden.o"
compila "$V/prioprb.c" "$O/prioprb.o"
# shellcheck disable=SC2086
"$M" -static -o "$S/PRIOPRB" "$O/prioprb.o" $COMUN -lpthread -lm
HECHOS="VENTANAS NOTAS ESCRITORIO PRIOPRB"
# [etapa 13] REDWIFI, la ventana del Wi-Fi (wifi/redwifi.c)
compila "$AQUI/wifi/redwifi.c" "$O/redwifi.o"
# shellcheck disable=SC2086
"$M" -static -o "$S/REDWIFI" "$O/redwifi.o" $COMUN -lm
HECHOS="$HECHOS REDWIFI"
# [estable, U2] MVENTANAS: la prueba de que un programa no ve las ventanas de otro
compila "$V/mventanas.c" "$O/mventanas.o"
"$M" -static -o "$S/MVENTANAS" "$O/mventanas.o"
HECHOS="$HECHOS MVENTANAS"
# [h64-archivos] ARCHIVOS (EQUIPO) y AJUSTES, con la oficina de hoy (equipo/hazequipo.sh)
HECHOS="$HECHOS$("$AQUI/equipo/hazequipo.sh" "$S" | tail -1 | cut -d: -f2)"
# la oficina: sus fuentes.lst, tal cual; y [Oficina 64] con OFI_HOY y lo de
# fuentes_hoy.lst (la cinta, el tema de hoy, el guardado automático: docs/64/
# HISPA-64.md, «La Oficina 64»). Los objetos de la oficina, en ofi64/ (con
# OFI_HOY no son los mismos que sin él)
oficina() {   # PROGRAMA NOMBRE
  local p=$1 n=$2 objs="" c w o CF0=$CF
  CF="$CF -DOFI_HOY"
  mkdir -p "$O/ofi64"
  while read -r c w; do
    case "$c" in ""|\#*) continue;; esac
    o=$O/ofi64/$(echo "$c" | tr / _).o
    compila "$OFI/$c.c" "$o" "$w"
    objs="$objs $o"
  done < "$OFI/$p/fuentes.lst"
  if [ -f "$OFI/$p/fuentes_hoy.lst" ]; then
    while read -r c w; do
      case "$c" in ""|\#*) continue;; esac
      o=$O/ofi64/$(echo "$c" | tr / _).o
      compila "$OFI/$c.c" "$o" "$w"
      objs="$objs $o"
    done < "$OFI/$p/fuentes_hoy.lst"
  fi
  CF=$CF0
  # shellcheck disable=SC2086
  "$M" -static -o "$S/$n" $objs "$O/letras_dejavu.o" "$O/so_hispa64.o" -lm
  HECHOS="$HECHOS $n"
}
if [ "${SIN_OFICINA:-0}" != 1 ]; then
  oficina pluma PLUMA
  oficina cuentas CUENTAS
  # [Oficina 64] el diccionario de español del corrector (el de la oficina de
  # Hispa-386, programas/comun/DICCIO.DAT; su licencia en docs/ORTOGRAFIA.md):
  # en la unidad, /DICCIO.DAT, para Pluma y Cuentas
  cp "$R/programas/comun/DICCIO.DAT" "$S/DICCIO.DAT"
  # [Oficina 64] las letras del sistema (terceros/letras, con su licencia
  # dentro): LETRAS.TAR, el juego básico (también en la imagen web), y
  # LETRAS2.TAR, el resto (docs/64/HISPA-64.md, «Las letras del sistema»)
  python3 -I "$OFI/comun/haz_letras_sis.py" "$R/terceros/letras" "$S" > /dev/null
  # [Oficina 64] los sinónimos de español (terceros/sinonimos, LGPL-2.1), en
  # UTF-8: /SINONIM.DAT, para «Sinónimos» de Pluma
  { echo UTF-8; tail -n +2 "$R/terceros/sinonimos/th_es_ES_v2.dat" | iconv -f ISO-8859-1 -t UTF-8; } > "$S/SINONIM.DAT"
fi
# [etapa 11 a] imprimir (docs/64/HISPA-64.md, sección 27): Hispa-PDF
# (castel/nucleo32/pdf, tal cual, con su so_anfitrion.c, que es POSIX) como
# la orden PDF (unir, separar, pasar a imágenes...), y su pintor dentro de
# IMPRIMIR (imprimir/imprimir.c: IPP sin CUPS; las páginas a PWG raster)
if [ "${SIN_OFICINA:-0}" != 1 ]; then
  HP=$R/castel/nucleo32/pdf
  [ -f "$O/hpdf_fuentes.c" ] && [ "$O/hpdf_fuentes.c" -nt "$HP/haz_fuentes.py" ] || python3 -I "$HP/haz_fuentes.py" "$R/terceros/dejavu" "$O/hpdf_fuentes.c"
  HPO=""
  for c in objetos documento filtros cifra escribe paginas util orden imagen fuente pinta texto miniz_hpdf; do
    o=$O/hpdf_$c.o
    if [ ! -f "$o" ] || [ "$HP/$c.c" -nt "$o" ] || [ -n "$(find "$HP" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
      "$M" -std=gnu11 -O2 -g0 -fno-stack-protector -w -I"$HP" -I"$R/terceros/miniz" -I"$R/terceros/stb" -c "$HP/$c.c" -o "$o"
    fi
    HPO="$HPO $o"
  done
  [ -f "$O/hpdf_fuentesc.o" ] && [ "$O/hpdf_fuentesc.o" -nt "$O/hpdf_fuentes.c" ] || "$M" -std=gnu11 -O2 -w -I"$HP" -c "$O/hpdf_fuentes.c" -o "$O/hpdf_fuentesc.o"
  for v in so so_sinmain; do
    o=$O/hpdf_$v.o; d=""; [ $v = so_sinmain ] && d="-Dmain=hpdf_main_anfitrion"
    # shellcheck disable=SC2086
    [ -f "$o" ] && [ "$o" -nt "$HP/so_anfitrion.c" ] || "$M" -std=gnu11 -O2 -g0 -fno-stack-protector -w $d -I"$HP" -c "$HP/so_anfitrion.c" -o "$o"
  done
  # shellcheck disable=SC2086
  "$M" -static -o "$S/PDF" $HPO "$O/hpdf_fuentesc.o" "$O/hpdf_so.o" -lm
  # (ipps://, con la BearSSL de hazred.sh, build/bearssl-obj; sin ella, solo ipp://)
  BS=$R/build/bearssl-obj/libbearssl.a; TLS=""
  if [ -f "$BS" ]; then TLS="$BS"; else TLS=""; fi
  if [ -n "$TLS" ]; then
    "$M" $CF $W -I"$R/terceros/bearssl/inc" -c "$AQUI/imprimir/imprimir.c" -o "$O/imprimir.o"
  else
    "$M" $CF $W -DSIN_TLS -c "$AQUI/imprimir/imprimir.c" -o "$O/imprimir.o"
  fi
  # shellcheck disable=SC2086
  "$M" -static -o "$S/IMPRIMIR" "$O/imprimir.o" $HPO "$O/hpdf_fuentesc.o" "$O/hpdf_so_sinmain.o" $TLS -lm
  HECHOS="$HECHOS PDF IMPRIMIR"
fi
# [h64-terminal] TERMINAL, CAPTURA y AVISA (hazterminal.sh, con estos objetos)
HECHOS="$HECHOS$("$AQUI/hazterminal.sh" "$S" | tail -1 | cut -d: -f2)"
# [etapa 12] INSTALAR y ACTUALIZAR (instalar/hazinstalar.sh, con estos objetos)
HECHOS="$HECHOS$("$AQUI/instalar/hazinstalar.sh" "$S" | tail -1 | cut -d: -f2)"
# [etapa 13] USUARIOS, ADMIN y ENTRAR (usuarios/hazusuarios.sh)
HECHOS="$HECHOS$("$AQUI/usuarios/hazusuarios.sh" "$S" | tail -1 | cut -d: -f2)"
# [Correo y Agenda 64] CORREO y AGENDA (correo64/hazcorreo.sh)
HECHOS="$HECHOS$("$AQUI/correo64/hazcorreo.sh" "$S" | tail -1 | cut -d: -f2)"
# [h64-discos] DISCOS, la ventana de los discos (discos/haz.sh)
HECHOS="$HECHOS$("$AQUI/discos/haz.sh" "$S" | tail -1 | cut -d: -f2)"
for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
# [accesorios 64] la Calculadora, el Reloj, el Mapa de caracteres, el Bloc de
# notas y el Lector de PDF (accesorios/hazaccesorios.sh: ya sin lo de depurar;
# y DEJAVU.TTF, la DejaVu Sans entera, si no estaba)
if [ "${SIN_OFICINA:-0}" != 1 ]; then HECHOS="$HECHOS$("$AQUI/accesorios/hazaccesorios.sh" "$S" musl | tail -1 | cut -d: -f2)"; fi
# [Oficina 64, tanda 3] PRESENTA, PUBLICA, DATOS y FACTURAS (oficina64/hazoficina64.sh)
if [ "${SIN_OFICINA:-0}" != 1 ]; then HECHOS="$HECHOS$("$AQUI/oficina64/hazoficina64.sh" "$S" musl | tail -1 | cut -d: -f2)"; fi
# [h64-termo] el Termómetro (TERMO) y su prueba sin ventana (MTERMO): termo/haztermo.sh
if [ "${SIN_OFICINA:-0}" != 1 ]; then HECHOS="$HECHOS$("$AQUI/termo/haztermo.sh" "$S" musl | tail -1 | cut -d: -f2)"; fi
echo "hechos: $HECHOS"
