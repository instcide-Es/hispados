#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/bt/hazbt.sh SALIDA - el Bluetooth de Hispa-64
# (docs/64/HISPA-64.md, sección 38), con musl (build/musl, de hazmusl.sh):
#   BTD        el servicio (servicio64.c) con la pila de Hispa-Pentium tal
#              cual (castel/nucleo32/bt: hci.c, l2cap.c, le.c, intel.c,
#              claves.c, aes.c; h5.c y rtl.c, los de la UART, sin UART aquí)
#              y Monocypher (las claves de BT.INI)
#   BT         la orden (bt.c)
#   BLUETOOTH  la ventana (ventana64.c), con lo común de la oficina (el
#              estilo de hoy: tema.h, ui.c, iconos.c; so_hispa64.c), si se
#              ha hecho build/ventanas-obj (hazventanas.sh)
# Los objetos, en build/bt64-obj (solo lo que ha cambiado). Sin «make -j».
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
S=${1:?uso: hazbt.sh SALIDA}
mkdir -p "$S"
M=${CC_MUSL:-$R/build/musl/bin/musl-gcc}
[ -x "$M" ] || { echo "hechos: (sin musl)"; exit 0; }
P=$R/castel/nucleo32/bt
MC=$R/terceros/monocypher
O=$R/build/bt64-obj
mkdir -p "$O"
CF="-std=gnu11 -O2 -g0 -fno-stack-protector -Wall -Wno-unused -Wno-format-truncation -Wno-unused-result -I$P -I$AQUI -I$MC"
compila() {   # FUENTE OBJETO [más]
  local c=$1 o=$2; shift 2
  if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ "$P/bt.h" -nt "$o" ] || [ "$AQUI/bt64.h" -nt "$o" ] || [ "$AQUI/cliente64.h" -nt "$o" ]; then
    # shellcheck disable=SC2086
    nice "$M" $CF "$@" -c "$c" -o "$o"
  fi
}
OBJS=""
for f in hci l2cap le intel claves aes h5 rtl; do
  compila "$P/$f.c" "$O/$f.o"
  OBJS="$OBJS $O/$f.o"
done
compila "$MC/monocypher.c" "$O/monocypher.o" -w
compila "$AQUI/servicio64.c" "$O/servicio64.o"
# shellcheck disable=SC2086
nice "$M" -static -o "$S/BTD" "$O/servicio64.o" $OBJS "$O/monocypher.o"
compila "$AQUI/bt.c" "$O/bt.o"
nice "$M" -static -o "$S/BT" "$O/bt.o"
HECHOS="BTD BT"
# la ventana, con lo común de la oficina (los objetos de hazventanas.sh)
V=$R/build/ventanas-obj
OFI=$R/castel/nucleo32/oficina/comun
if [ -f "$V/so_hispa64.o" ] && [ -f "$V/letras_dejavu.o" ]; then
  VF="-std=gnu11 -O2 -g0 -fno-stack-protector -DOFI_HISPA64 -DOFI_HOY -I$OFI -I$P -I$AQUI -Wall -Wno-unused -Wno-unused-result -Wno-format-truncation"
  for c in ui iconos cinta iconos_bt; do
    case $c in
      iconos_bt) src=$AQUI/iconos_bt.c ;;
      *) src=$OFI/$c.c ;;
    esac
    o=$O/v_$c.o
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ -n "$(find "$OFI" "$AQUI" -name '*.h' -newer "$o" 2> /dev/null | head -1)" ]; then
      # shellcheck disable=SC2086
      nice "$M" $VF -c "$src" -o "$o"
    fi
  done
  compila "$AQUI/ventana64.c" "$O/ventana64.o" -DOFI_HISPA64 -DOFI_HOY -I"$OFI"
  # shellcheck disable=SC2086
  nice "$M" -static -o "$S/BLUETOOTH" "$O/ventana64.o" "$O/v_ui.o" "$O/v_iconos.o" "$O/v_cinta.o" "$O/v_iconos_bt.o" \
    "$V/comun_texto.o" "$V/comun_ttf.o" "$V/comun_letras.o" "$V/comun_lienzo.o" "$V/letras_dejavu.o" "$V/so_hispa64.o" -lm
  HECHOS="$HECHOS BLUETOOTH"
fi
for f in $HECHOS; do strip --strip-unneeded "$S/$f"; done
echo "hechos: $HECHOS"
