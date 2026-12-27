#!/bin/sh
# haz_imagen.sh - hace la imagen de micro-SD de Hispa-ARM para la Raspberry Pi
# 3B/3B+ (y su zip y SHA256SUMS, para llevarla): 64 MiB, tabla MBR con una partición FAT32 (tipo 0x0C) desde 1 MiB,
# con config.txt, cmdline.txt (sin la clave), kernel8.img, LEEME.TXT y el
# firmware de la GPU (bootcode.bin, start.elf, fixup.dat, su LICENCE.broadcom
# y los árboles de dispositivos de la Pi 3B/3B+), que se DESCARGA de
# github.com/raspberrypi/firmware en el commit fijado en firmware.lst y se
# comprueba con sha256 (si una suma no cuadra, no hay imagen).
#
# Reproducible: misma fecha (SOURCE_DATE_EPOCH), mismo número de volumen y
# mkfs.vfat --invariant; sin ser root (mtools, sin montar nada).
#
#   ./haz_imagen.sh [carpeta [kernel8.img]]     (por omisión, construido/)
#
# (Etapa 2) La tarjeta lleva el ARRANQUE CON DOS COPIAS: kernel8.img es el
# primer eslabón (eslabon.img, que no se actualiza nunca por la red), el
# núcleo va en NUCLEO_A.PAQ y, el MISMO, en NUCLEO_B.PAQ (I-1: dos copias
# desde el primer arranque; cabecera de paquete + kernel8.img; la firma a
# cero: el eslabón mira la cabecera, el SHA-512 y el sello, no la firma) y
# ARRANQUE.EST dice que la A es la estable y la B, la misma. Si la A se
# estropea, el eslabón arranca la B y avisa. «actualiza guarda» escribe las
# siguientes en la otra ranura. Ver docs/ARM.md, «Arranque con dos copias».
#
# (N-b) El núcleo que va a la tarjeta es el de «para-firmar» (el que deja la
# construcción reproducible, el MISMO del que sale el .mensaje que se firma):
# por omisión, carpeta/para-firmar/kernel8.img; «make imagen» lo da entero.
#
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -eu
AQUI=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-construido}
case "$OUT" in /*) ;; *) OUT="$AQUI/$OUT" ;; esac
num() { sed -n "s/^#define HISPA_ARM_$1  *\([0-9][0-9]*\)\$/\1/p" "$AQUI/version.h"; }
VERSION="$(num MAYOR).$(num MENOR).$(num PARCHE)"
IMG="$OUT/Hispa-ARM-$VERSION-RPi3.img"
FW="$OUT/firmware"
: "${SOURCE_DATE_EPOCH:=1797465600}"	# 17/12/2026 00:00 UTC
export SOURCE_DATE_EPOCH TZ=UTC

KERNEL=${2:-$OUT/para-firmar/kernel8.img}
case "$KERNEL" in /*) ;; *) KERNEL="$PWD/$KERNEL" ;; esac	# SHA256SUMS se hace desde otra carpeta
[ -s "$KERNEL" ] || { echo "Falta $KERNEL (el núcleo de «para-firmar»): la imagen se hace con «make imagen»." >&2; exit 1; }

# 0. (0.0.7) La imagen para la placa SOLO con las dos claves de verdad: si
# kernel8.img lleva las claves de pruebas (o ninguna), no hay imagen.
python3 -I "$AQUI/../tools/arm_clave.py" comprueba-imagen "$KERNEL" || exit 1

# (etapa 2) y el primer eslabón, que va de kernel8.img: el de la misma
# construcción, y no uno de QEMU
ESLABON=$(dirname "$KERNEL")/eslabon.img
[ -s "$ESLABON" ] || { echo "Falta $ESLABON (el primer eslabón, de «make reproducible»)." >&2; exit 1; }
if grep -q "HISPA-NO-PLACA:" "$ESLABON"; then
	echo "El eslabón $ESLABON es de QEMU o de pruebas (lleva «HISPA-NO-PLACA:»): no hago la imagen." >&2
	exit 1
fi

# 1. El firmware: descargar lo que falte y comprobar las sumas.
mkdir -p "$FW"
COMMIT=$(awk '$1 == "commit" { print $2 }' "$AQUI/firmware.lst")
grep -E '^[0-9a-f]{64}  ' "$AQUI/firmware.lst" | while read -r suma nombre; do
	if [ ! -f "$FW/$nombre" ] || ! echo "$suma  $FW/$nombre" | sha256sum -c --quiet - 2>/dev/null; then
		echo "Descargo $nombre (firmware $COMMIT)..."
		curl -sSfL --retry 3 -o "$FW/$nombre.part" \
			"https://raw.githubusercontent.com/raspberrypi/firmware/$COMMIT/boot/$nombre"
		mv "$FW/$nombre.part" "$FW/$nombre"
	fi
	if ! echo "$suma  $FW/$nombre" | sha256sum -c --quiet -; then
		echo "La suma de $nombre NO cuadra: no hago la imagen." >&2
		rm -f "$FW/$nombre"
		exit 1
	fi
done
echo "Firmware comprobado (sha256)."

# 2. La partición FAT32 (63 MiB) aparte, y luego dentro de la imagen.
PART="$OUT/particion.fat"
rm -f "$PART" "$IMG"
truncate -s 63M "$PART"
mkfs.vfat -F 32 -s 1 -n HISPA-ARM -i 48495341 --invariant "$PART" >/dev/null
# las dos copias (I-1): el mismo núcleo en las ranuras A y B, y el estado
python3 -I "$AQUI/../tools/arm_tarjeta.py" fabrica "$KERNEL" "$OUT" >/dev/null
for f in "$AQUI/config.txt" "$AQUI/cmdline.txt" "$AQUI/LEEME.TXT" "$ESLABON" "$OUT/NUCLEO_A.PAQ" "$OUT/NUCLEO_B.PAQ" "$OUT/ARRANQUE.EST" \
	 "$FW/bootcode.bin" "$FW/start.elf" "$FW/fixup.dat" "$FW/LICENCE.broadcom" \
	 "$FW/bcm2710-rpi-3-b.dtb" "$FW/bcm2710-rpi-3-b-plus.dtb"; do
	case "$f" in
	*.TXT) sed 's/$/\r/' "$f" > "$OUT/.copia" ;;	# los LEEME, con CRLF (Windows)
	*) cp "$f" "$OUT/.copia" ;;
	esac
	touch -d "@$SOURCE_DATE_EPOCH" "$OUT/.copia"
	case "$f" in "$ESLABON") n=kernel8.img ;; *) n=$(basename "$f") ;; esac
	MTOOLS_SKIP_CHECK=1 mcopy -m -i "$PART" "$OUT/.copia" "::$n"
done
rm -f "$OUT/.copia" "$OUT/NUCLEO_A.PAQ" "$OUT/NUCLEO_B.PAQ" "$OUT/ARRANQUE.EST"

# 3. La imagen: 1 MiB para la tabla MBR y la partición detrás.
truncate -s 64M "$IMG"
printf 'label: dos\nlabel-id: 0x48495341\nstart=2048, type=c, bootable\n' | sfdisk -q "$IMG"
dd if="$PART" of="$IMG" bs=1M seek=1 conv=notrunc status=none
rm -f "$PART"
echo "Imagen: $IMG ($(stat -c %s "$IMG") octetos)"
MTOOLS_SKIP_CHECK=1 mdir -i "$IMG@@1M" :: | sed -n '/^[A-Za-z]/p' || true

# (SHA256SUMS: «nucleo.img» es el núcleo que va en NUCLEO_A.PAQ y NUCLEO_B.PAQ, detrás de su
# cabecera de 256; «kernel8.img», el eslabón, que es el kernel8.img de la tarjeta.)
# 4. El zip (con la fecha fija, sin los datos del usuario: -X) y las sumas.
ZIP="$OUT/Hispa-ARM-$VERSION-RPi3.zip"
rm -f "$ZIP"
touch -d "@$SOURCE_DATE_EPOCH" "$IMG"
( cd "$OUT" && zip -X -q -9 "$(basename "$ZIP")" "$(basename "$IMG")" )
( cd "$OUT" && { sha256sum "$(basename "$ZIP")" "$(basename "$IMG")" && sha256sum < "$KERNEL" | sed 's/-$/nucleo.img/' && sha256sum < "$ESLABON" | sed 's/-$/kernel8.img/'; } > SHA256SUMS && cat SHA256SUMS )
