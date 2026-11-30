#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/terminal/anfitrion.sh [SALIDA] [asan|rapido] - el
# TERMINAL de Hispa-64 en Linux (las pruebas: pruebas_terminal.sh): lo
# mismo que en Hispa-64, con oficina/comun/so_anfitrion.c (la ventana de
# mentira con su guion y sus capturas) en vez de so_hispa64.c; y la prueba
# del emulador (vt64_prueba). Con ASan y UBSan por defecto. Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
OFI=$RAIZ/castel/nucleo32/oficina
SAL=${1:-$RAIZ/build/terminal-anfitrion/terminal}
MODO=${2:-asan}
O=$(dirname "$SAL")/obj-$MODO
mkdir -p "$O"
[ -f "$O/letras_dejavu.c" ] || python3 -I "$OFI/comun/haz_letras.py" "$RAIZ/terceros/dejavu" "$O/letras_dejavu.c"
if [ "$MODO" = asan ]; then
	BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
else
	BF="-O2 -g"
fi
BF="$BF -DOFI_HOY"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers"
INC="-I$OFI/comun -I$AQUI -I$AQUI/../ventanas -I$RAIZ/terceros/miniz -I$RAIZ/terceros/stb"
OBJS=""
compila() {   # FUENTE.c [-w]
	local c=$1 w=$W o
	o=$O/$(basename "$(dirname "$c")")_$(basename "$c" .c).o
	[ "${2:-}" = "-w" ] && w="-w"
	if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$AQUI" -name '*.h' -newer "$o" 2>/dev/null | head -1)" ]; then
		# shellcheck disable=SC2086
		gcc -std=gnu11 $BF $w $INC -c "$c" -o "$o"
	fi
	OBJS="$OBJS $o"
}
for c in texto ttf lienzo ui cinta iconos orto hoy so_anfitrion; do compila "$OFI/comun/$c.c"; done
compila "$OFI/comun/letras.c" -w
compila "$AQUI/vt64.c"
compila "$AQUI/terminal.c"
# shellcheck disable=SC2086
[ -f "$O/letras_dejavu.o" ] || gcc -std=gnu11 $BF -w -I"$OFI/comun" -c "$O/letras_dejavu.c" -o "$O/letras_dejavu.o"
# shellcheck disable=SC2086
gcc $BF -o "$SAL" $OBJS "$O/letras_dejavu.o" -lm
# la prueba de las notificaciones (avisa.c y avisos.c, con lo de pintar de la oficina)
compila "$OFI/comun/avisa.c"
compila "$AQUI/../ventanas/avisos.c"
compila "$AQUI/../ventanas/avisos_prueba.c"
# shellcheck disable=SC2086
gcc $BF -o "$(dirname "$SAL")/avisos_prueba" "$O/ventanas_avisos_prueba.o" "$O/ventanas_avisos.o" "$O/comun_avisa.o" "$O/comun_texto.o" \
  "$O/comun_ttf.o" "$O/comun_lienzo.o" "$O/comun_letras.o" "$O/comun_so_anfitrion.o" "$O/letras_dejavu.o" -lm
# la prueba del emulador
# shellcheck disable=SC2086
gcc -std=gnu11 $BF $W -I"$AQUI" -o "$(dirname "$SAL")/vt64_prueba" "$AQUI/vt64_prueba.c" "$AQUI/vt64.c" -lm
echo "anfitrion.sh: $SAL"
