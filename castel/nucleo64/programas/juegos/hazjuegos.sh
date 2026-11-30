#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/juegos/hazjuegos.sh SALIDA - Hispa-64, los juegos
# (docs/64/HISPA-64.md, «Los juegos»): el paquete «juegos» (no va en la base:
# imagen.sh lo pone con JUEGOS=1, y catalogo64.py lo hace .H64P), con SDL 2
# (hazsdl.sh: libSDL2-2.0.so.0, compartida; ESTATICOS=1, cada programa con su copia) y musl:
#   JUEGOS      la lista de los juegos (Inicio > Juegos), con el teclado o el mando
#   MANDOS      «Configurar mando» (MANDOS.INI, el de Hispa-Pentium) y, con
#               --carga, la configuración al núcleo (lo hace VENTANAS al empezar)
#   HISPANES, HISPASMS, HISPAZX   las consolas de Hispa-Pentium (consolas/frontal_sdl.c)
#   SERPIENTE, LADRILLOS          dos juegos nuestros, sencillos
#   HISPA1.NES, MANDOS.NES, BUZO.SMS, MANDOS.SMS, PRUEBA48.Z80, PRUEB128.Z80
#               los cartuchos y programas nuestros (NINGUNA ROM de Sinclair:
#               las pone el usuario)
#   JUEGOS.TTF  la letra (DejaVu Sans, recortada: terceros/dejavu/SANS.TTF)
# y las pruebas (con PRUEBAS=1): MMANDOS (los mandos simulados), MSDL (SDL:
# la ventana, los mandos, el sonido y los cuadros por segundo), MJUEGOS (todo,
# uno tras otro, en el escritorio), los guiones de las consolas (*.GUI) y
# 48.ROM, la ROM FALSA de prueba de Hispa-Spectrum (nuestra:
# castel/nucleo32/consolas/prueba/zx_rom.s; las de verdad no van nunca).
# Dice en la última línea «hechos: ...». Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=$1
[ -n "$S" ] || { echo "uso: hazjuegos.sh SALIDA" >&2; exit 2; }
M=$R/build/musl/bin/musl-gcc
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
mkdir -p "$S"
"$AQUI/hazsdl.sh" > /dev/null
O=$R/build/juegos-obj
K=$R/castel/nucleo32/consolas
A=$R/build/sdl2-obj/arbol
mkdir -p "$O"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -ffunction-sections -fdata-sections"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare"
INC="-I$A/include -I$AQUI/comun -I$AQUI -I$K -I$R/terceros/stb"
# (con SDL compartida, libSDL2-2.0.so.0 en la unidad, como las de Ladybird; ESTATICOS=1, cada uno con su copia)
if [ "${ESTATICOS:-0}" = 1 ]; then LIB="-static $R/build/sdl2-obj/libSDL2.a -lm -Wl,--gc-sections"
else LIB="-L$R/build/sdl2-obj -lSDL2 -lm -Wl,--gc-sections -Wl,-dynamic-linker,/lib/ld-musl-x86_64.so.1"; fi
compila() {   # FUENTE OBJETO [OPCIONES]
  local c=$1 o=$2; shift 2
  # shellcheck disable=SC2086
  "$M" $CF $W $INC "$@" -c "$c" -o "$o"
}
compila "$AQUI/comun/juego.c" "$O/juego.o" -Wno-unused-function
compila "$AQUI/mandos_ini.c" "$O/mandos_ini.o"
for f in nes sms z80 psg ay zx; do compila "$K/$f.c" "$O/$f.o"; done
HECHOS=""
for j in "HISPANES:NES:nes" "HISPASMS:SMS:sms z80 psg" "HISPAZX:ZX:zx z80 ay"; do
  IFS=: read -r B D OBJS <<< "$j"
  compila "$AQUI/consolas/frontal_sdl.c" "$O/frontal_$B.o" "-D$D"
  L=""
  for f in $OBJS; do L="$L $O/$f.o"; done
  # shellcheck disable=SC2086
  "$M" -o "$S/$B" "$O/frontal_$B.o" $L "$O/juego.o" $LIB
  HECHOS="$HECHOS $B"
done
for p in serpiente:SERPIENTE ladrillos:LADRILLOS lista:JUEGOS mandos:MANDOS; do
  IFS=: read -r f B <<< "$p"
  [ -f "$AQUI/$f.c" ] || continue
  compila "$AQUI/$f.c" "$O/$f.o"
  # shellcheck disable=SC2086
  "$M" -o "$S/$B" "$O/$f.o" "$O/juego.o" "$O/mandos_ini.o" $LIB
  HECHOS="$HECHOS $B"
done
# los cartuchos y programas nuestros
python3 -I "$R/tools/asm6502.py" "$R/nes/hispa1/hispa1.s" "$S/HISPA1.NES" > /dev/null
python3 -I "$R/tools/asm6502.py" "$K/prueba/mandos_nes.s" "$S/MANDOS.NES" > /dev/null
python3 -I "$R/tools/asmz80.py" "$R/sms/buzo/buzo.s" "$S/BUZO.SMS" > /dev/null
python3 -I "$R/tools/asmz80.py" "$K/prueba/mandos_sms.s" "$S/MANDOS.SMS" > /dev/null
python3 -I "$R/tools/asmz80.py" "$K/prueba/zx_prueba48.s" "$O/zx_prueba48.bin" > /dev/null
python3 -I "$R/tools/asmz80.py" "$K/prueba/zx_prueba128.s" "$O/zx_prueba128.bin" > /dev/null
python3 -I "$K/prueba/zx_haz.py" "$O/zx_prueba48.bin" 48 "$S/PRUEBA48.Z80" > /dev/null
python3 -I "$K/prueba/zx_haz.py" "$O/zx_prueba128.bin" 128 "$S/PRUEB128.Z80" > /dev/null
cp "$R/terceros/dejavu/SANS.TTF" "$S/JUEGOS.TTF"
[ "${ESTATICOS:-0}" = 1 ] || { cp "$R/build/sdl2-obj/libSDL2-2.0.so.0" "$S/"; HECHOS="$HECHOS libSDL2-2.0.so.0"; }
for f in $HECHOS; do case "$f" in lib*|*.*) ;; *) strip "$S/$f" 2> /dev/null || true ;; esac; done
HECHOS="$HECHOS HISPA1.NES MANDOS.NES BUZO.SMS MANDOS.SMS PRUEBA48.Z80 PRUEB128.Z80 JUEGOS.TTF"
if [ "${PRUEBAS:-0}" = 1 ]; then
  compila "$AQUI/mmandos.c" "$O/mmandos.o"
  "$M" -static -o "$S/MMANDOS" "$O/mmandos.o" "$O/mandos_ini.o"
  HECHOS="$HECHOS MMANDOS"
  if [ -f "$AQUI/msdl.c" ]; then
    compila "$AQUI/msdl.c" "$O/msdl.o"
    # shellcheck disable=SC2086
    "$M" -o "$S/MSDL" "$O/msdl.o" "$O/juego.o" "$O/mandos_ini.o" $LIB
    HECHOS="$HECHOS MSDL"
  fi
  compila "$AQUI/mjuegos.c" "$O/mjuegos.o"
  "$M" -static -o "$S/MJUEGOS" "$O/mjuegos.o"
  compila "$AQUI/minyecta.c" "$O/minyecta.o"
  "$M" -static -o "$S/MINYECTA" "$O/minyecta.o"
  HECHOS="$HECHOS MJUEGOS MINYECTA"
  # la ROM FALSA de prueba de Hispa-Spectrum (nuestra: castel/nucleo32/consolas/prueba/zx_rom.s;
  # las de verdad, no), como 48.ROM, para «--roms=/»
  python3 -I "$R/tools/asmz80.py" "$K/prueba/zx_rom.s" "$S/48.ROM" > /dev/null && HECHOS="$HECHOS 48.ROM"
  # los guiones de las consolas (guion.py); los mismos, cuadro a cuadro, para
  # nes_nativo, sms_nativo y zx_nativo en el anfitrión (pruebas.sh), en
  # build/juegos-obj/*.bin, y los cuadros de las sumas en *.sumas
  python3 -I "$AQUI/guion.py" --nes "$S/HISPANES.GUI" "$O/nes.bin" 900 "60-70:80 120-200:08 210-215:10 240-245:10 270-275:10 300-400:04 420-425:10" "60,150,300,450,600,900" > "$O/nes.sumas"
  python3 -I "$AQUI/guion.py" --sms "$S/HISPASMS.GUI" "$O/sms.bin" 600 "60-70:80 100-160:08 170-175:20 200-260:04 280-285:10" "60,200,400,600" > "$O/sms.sumas"
  python3 -I "$AQUI/guion.py" --zx "$S/HISPAZX.GUI" "$O/zx.bin" 400 "50-120:08 130-200:02 210-215:10" "50,150,300,400" > "$O/zx.sumas"
  HECHOS="$HECHOS HISPANES.GUI HISPASMS.GUI HISPAZX.GUI"
fi
echo "hechos:$HECHOS"
