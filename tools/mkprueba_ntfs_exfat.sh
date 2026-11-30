#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/mkprueba_ntfs_exfat.sh [carpeta de destino] - (NTFS-EXFAT) la memoria
# de prueba de NTFS y exFAT para el Acer One 10 (y cualquier PC): la de
# Hispa-Pentium (castel/nucleo32/usb.sh con PRUEBA_NTFS_EXFAT=1 y las SD/eMMC
# del Acer) y, detrás, dos particiones más: una NTFS (hecha con mkntfs y
# ntfs-3g: nombres con ñ y acentos, comprimidos, una carpeta de 300, uno
# «cifrado») y una exFAT (castel/nucleo32/fsprueba/exfat.py), en las que se
# lee (las dos) y se escribe (la exFAT). FSMIRA.BIN, en la raíz. Deja en la
# carpeta el .zip con la imagen y el LEEME.TXT.
# Por omisión, /root/FTP/HispaDOS/Pruebas/Pendientes/Acer-One-10/NTFS-exFAT.
# Necesita ser root (usb.sh: losetup, mount), mtools, mkntfs y ntfs-3g.
set -eu
cd "$(dirname "$0")/.."
R=$(pwd)
D=${1:-/root/FTP/HispaDOS/Pruebas/Pendientes/Acer-One-10/NTFS-exFAT}
F=$R/castel/nucleo32/fsprueba
T=$(mktemp -d /tmp/prueba-ntfs-exfat.XXXX)
trap 'rm -rf $T' EXIT
mkdir -p "$D"
export MTOOLS_SKIP_CHECK=1
# 1. la memoria de siempre, con las entradas de esta prueba (SD y eMMC del Acer: de solo lectura)
PRUEBA_NTFS_EXFAT=1 INSTALADO_SDHCI="9094F000:e,9094D000" castel/nucleo32/usb.sh $T/base.img > $T/usb.txt 2>&1 || { tail -20 $T/usb.txt; exit 1; }
python3 -I castel/ccastel.py castel/nucleo32/ufsmira.cas -o $T/fsmira.asm > /dev/null
nasm -f bin $T/fsmira.asm -o $T/FSMIRA.BIN
mcopy -o -i "$T/base.img@@$((2048 * 512))" $T/FSMIRA.BIN ::FSMIRA.BIN
# 2. lo que llevan las particiones de prueba
leeme_parte() {   # en la raíz de cada una: qué es
  printf '%s\r\n' "$1" "" "Esta particion es de la memoria de prueba de NTFS y exFAT de Hispa-Pentium" "(29/11/2026). Se puede borrar o formatear sin problema." > "$2"
}
S=$T/srcx
mkdir -p "$S/Documentos/Cartas de la abuela" "$S/Fotos del verano" $S/Muchos "$S/Escriba aquí"
leeme_parte "Particion exFAT (se puede leer y escribir)" $S/LEEME.TXT
printf 'Querida María:\r\n¿Qué tal está usted? Aquí, en Albinyana, todo bien.\r\nUn abrazo.\r\n' | iconv -f UTF-8 -t CP437 > "$S/Documentos/Cartas de la abuela/Carta a María.txt"
printf 'Feliz año nuevo, señora\r\n' | iconv -f UTF-8 -t CP437 > "$S/Año nuevo.txt"
head -c 3000000 /dev/urandom > "$S/Fotos del verano/playa ñandú 2026.jpg"
for i in $(seq 1 300); do printf 'archivo %d\r\n' $i > "$S/Muchos/archivo número $i.txt"; done
python3 -I $F/exfat.py haz $T/x.vol 128 $S --cluster 32768 --etiqueta "EXFAT PRUEBA" > /dev/null
python3 -I $F/exfat.py mira $T/x.vol > $T/x.mira || { cat $T/x.mira; exit 1; }
python3 -I $F/hazntfs.py $T/n.vol 64 $T/n.esp --pequeño > /dev/null
# 3. las dos particiones, detrás de la de Hispa-Pentium (de MB en MB)
python3 -I - $T/base.img $T/n.vol $T/x.vol $T/prueba.img <<'EOF'
import shutil, struct, sys
base, nv, xv, sal = sys.argv[1:]
shutil.copyfile(base, sal)
with open(sal, 'r+b') as f:
    mbr = bytearray(f.read(512))
    ini1, n1 = struct.unpack_from('<II', mbr, 446 + 8)
    s = (ini1 + n1 + 2047) // 2048 * 2048
    for k, v in enumerate((nv, xv)):
        with open(v, 'rb') as g:
            d = g.read()
        n = len(d) // 512
        struct.pack_into('<BBBBBBBBII', mbr, 446 + (k + 1) * 16, 0, 0xFE, 0xFF, 0xFF, 0x07, 0xFE, 0xFF, 0xFF, s, n)
        f.seek(s * 512)
        f.write(d)
        s += (n + 2047) // 2048 * 2048
    f.truncate(s * 512)
    f.seek(0)
    f.write(mbr)
EOF
# 4. el LEEME y el .zip
sed 's/$/\r/' tools/prueba-ntfs-exfat/LEEME.TXT > $T/LEEME.TXT
cp $T/prueba.img $T/acer-one-10-ntfs-exfat.img
rm -f "$D/acer-one-10-ntfs-exfat.zip"
(cd $T && zip -q -9 "$D/acer-one-10-ntfs-exfat.zip" acer-one-10-ntfs-exfat.img LEEME.TXT)
cp $T/LEEME.TXT "$D/LEEME.TXT"
echo "mkprueba_ntfs_exfat: $D/acer-one-10-ntfs-exfat.zip ($(du -h "$D/acer-one-10-ntfs-exfat.zip" | cut -f1))"
