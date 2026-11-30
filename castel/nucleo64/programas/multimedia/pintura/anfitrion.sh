#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/pintura/anfitrion.sh [SALIDA] [asan|rapido] - Pintura 64 en Linux
# (el anfitrión: para las pruebas y las capturas): la Pintura 2 de
# oficina/pintura con OFI_HOY (la cinta, el tema, las capas, el guardado
# automático), comun/so_anfitrion.c (la ventana de mentira con guiones) y la
# biblioteca de las imágenes de Hispa-64 (multimedia/comun/imagenes.c, con
# las bibliotecas de comun/hazlibs.sh anfitrion: WebP, AVIF y HEIC). Si esas
# bibliotecas no se pueden hacer, sin ellas (WebP, AVIF y HEIC dicen que no
# se pueden: lo avisa en la última línea). Con ASan y UBSan por defecto.
# Sin «make -j».
set -e
AQUI=$(dirname "$(readlink -f "$0")")
R=$(readlink -f "$AQUI/../../../../..")
OFI=$R/castel/nucleo32/oficina
PIN=$OFI/pintura
MMC=$R/castel/nucleo64/programas/multimedia/comun
SAL=${1:-$R/build/pintura64-anfitrion/pintura}
MODO=${2:-asan}
O=$(dirname "$SAL")/obj-$MODO
mkdir -p "$O"
python3 -I "$OFI/comun/haz_letras.py" "$R/terceros/dejavu" "$O/letras_dejavu.c"
if [ "$MODO" = asan ]; then
	BF="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined"
else
	BF="-O2 -g"
fi
BF="$BF -DOFI_HOY"
W="-Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers"
INC="-I$OFI/comun -I$PIN -I$MMC -I$R/terceros/miniz -I$R/terceros/stb"
# las bibliotecas de las imágenes (o sin ellas)
LIBS=""
MMINC=""
if [ "${SIN_IMAGENES:-0}" != 1 ] && "$MMC/hazlibs.sh" anfitrion > "$O/libs.txt" 2>&1; then
	MMINC=$(grep '^inc: ' "$O/libs.txt" | tail -1 | sed 's/^inc: //')
	LIBS=$(tail -1 "$O/libs.txt" | sed 's/^libs: //')
	CON=1
else
	CON=0
fi
OBJS=""
compila() {	# FUENTE.c OBJETO OPCIONES
	local c=$1 o=$2
	shift 2
	if [ ! -f "$o" ] || [ "$c" -nt "$o" ] || [ -n "$(find "$OFI/comun" "$PIN" -name '*.h' -newer "$o" 2>/dev/null | head -1)" ] \
	   || [ "$MMC/imagenes.h" -nt "$o" ] || { [ "$(basename "$c")" = ventana.c ] && [ "$PIN/ventana_hoy.inc" -nt "$o" ]; }; then
		# shellcheck disable=SC2086
		gcc -std=gnu11 $BF "$@" $INC -c "$c" -o "$o"
	fi
	OBJS="$OBJS $o"
}
for l in fuentes.lst fuentes_hoy.lst; do
	while read -r c w; do
		case "$c" in ""|\#*) continue;; esac
		if [ "$w" = "-w" ]; then compila "$OFI/$c.c" "$O/$(echo "$c" | tr / _).o" -w
		else compila "$OFI/$c.c" "$O/$(echo "$c" | tr / _).o" $W; fi
	done < "$PIN/$l"
done
compila "$OFI/comun/so_anfitrion.c" "$O/comun_so_anfitrion.o" -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare
if [ $CON = 1 ]; then
	# shellcheck disable=SC2086
	compila "$MMC/imagenes.c" "$O/mm_imagenes.o" $W $MMINC
	# shellcheck disable=SC2086
	compila "$MMC/heif.c" "$O/mm_heif.o" $W $MMINC
else
	# (sin las bibliotecas: lo de imagenes.h dice que no)
	cat > "$O/sin_imagenes.c" <<'EOF'
#include <stdio.h>
#include "imagenes.h"
int mm_formato(const uint8_t *d, uint32_t n) { (void)d; (void)n; return MM_NADA; }
int mm_lee(const uint8_t *d, uint32_t n, mm_imagen *im, int s, int m, char *err, int cabe) { (void)d; (void)n; (void)im; (void)s; (void)m; snprintf(err, (size_t)cabe, "sin la biblioteca de las imágenes"); return -1; }
void mm_suelta(mm_imagen *im) { (void)im; }
uint32_t *mm_orienta(const uint32_t *px, int an, int al, int o, int *a2, int *b2) { (void)px; (void)an; (void)al; (void)o; (void)a2; (void)b2; return NULL; }
int mm_webp(const uint32_t *px, int an, int al, int c, uint8_t **s, uint32_t *n) { (void)px; (void)an; (void)al; (void)c; (void)s; (void)n; return -1; }
EOF
	compila "$O/sin_imagenes.c" "$O/sin_imagenes.o" -w
fi
gcc -std=gnu11 $BF -w -I"$OFI/comun" -c "$O/letras_dejavu.c" -o "$O/letras_dejavu.o"
# shellcheck disable=SC2086
gcc $BF -o "$SAL" $OBJS "$O/letras_dejavu.o" $LIBS -lm
if [ $CON = 1 ]; then echo "anfitrion.sh: $SAL"
else echo "anfitrion.sh: $SAL (SIN WebP, AVIF ni HEIC: $(grep -m1 -i 'falla\|error' "$O/libs.txt" | cut -c1-120))"; fi
