#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_letras.sh PROGRAMAS SALIDA [ANCHOxALTO...] - la Oficina
# 64, 2.ª tanda (docs/64/HISPA-64.md, «Las letras del sistema y la oficina de
# hoy, 2.ª tanda»): Pluma y Cuentas en Hispa-64 de verdad (QEMU, q35, por
# UEFI, la tableta USB) con las letras del sistema (/LETRAS.TAR y
# /LETRAS2.TAR de la unidad) a cada tamaño de pantalla (por omisión,
# 1280x800 y 1920x1080: el GOP de OVMF con xres/yres de la VGA):
#   pluma-carta-TAM      carta.docx (Calibri, Cambria, Times New Roman,
#                        Arial: con Carlito, Caladea y las Liberation)
#   pluma-fuentes-TAM    el cuadro Fuentes (PLUMA --fuentes): la lista con cada
#                        nombre en su letra y la vista previa
#   pluma-sinonimos-TAM  Sinónimos (PLUMA --sinonimos) de la primera palabra
#   cuentas-cuotas-TAM   cuotas.xlsx, la hoja Socios (en Calibri)
#   pluma-oscuro-TAM     carta.docx con --oscuro
# Un disco FAT32 con DOCUMENT/carta.docx y cuotas.xlsx (oficina/ejemplos64/
# haz_ejemplos.py). Comprueba lo que dice cada programa por el puerto serie
# («pluma: letras: 100 de LETRAS.TAR...») y que el pantallazo no está vacío.
# Dice «capturas: N bien, M mal». Con KVM si lo hay. setsid y kill -- -PGID:
# solo el grupo del QEMU de aquí; toda espera, con su límite.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2"); shift 2
TAMS=${*:-"1280x800 1920x1080"}
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
python3 -I "$AQUI/../nucleo32/oficina/ejemplos64/haz_ejemplos.py" "$W/ej" > /dev/null
truncate -s 48M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null && mmd -i "$W/fat.img" ::/DOCUMENT
mcopy -i "$W/fat.img" "$W/ej/carta.docx" ::/DOCUMENT/carta.docx
mcopy -i "$W/fat.img" "$W/ej/cuotas.xlsx" ::/DOCUMENT/cuotas.xlsx
mcopy -i "$W/fat.img" "$W/ej/informe.docx" ::/DOCUMENT/informe.docx
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
nb=0; nm=0
foto() {   # TAMAÑO PROGRAMA ARGUMENTOS NOMBRE [TECLAS]: arranca, espera «prog: lista», las teclas y el pantallazo
  local tam=$1 prog=$2 arg=$3 nom=$4 teclas=${5:-} lp i q x y
  lp=$(echo "$prog" | tr A-Z a-z); x=${tam%x*}; y=${tam#*x}
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 2048 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -vga none -device VGA,xres="$x",yres="$y",edid=on \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$W/s.txt" \
    -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
  q=$!
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS $prog$arg{intro}" 2> /dev/null
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "^$lp: lista (" && break; sleep 0.2; done
  sleep 4
  if [ -n "$teclas" ]; then python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "$teclas" 2> /dev/null; sleep 3; fi
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  sleep 1
  kill -- -"$q" 2> /dev/null; wait "$q" 2> /dev/null
  serie "$W/s.txt" > "$S/$nom.serie.txt"
  if [ -f "$W/$nom.ppm" ] && grep -q "^$lp: lista (" "$S/$nom.serie.txt" && grep -q "^$lp: letras: 100 de LETRAS.TAR" "$S/$nom.serie.txt" \
     && [ "$(python3 -I "$AQUI/pantallazo.py" oscuros "$W/$nom.ppm" 0 60 "$x" 600 2> /dev/null || echo 0)" -gt 500 ]; then
    convert "$W/$nom.ppm" "$S/$nom.png"
    echo "capturas: bien: $S/$nom.png ($(grep -m1 "^$lp: lista (" "$S/$nom.serie.txt"); $(grep -m1 "^$lp: letras: " "$S/$nom.serie.txt"))"; nb=$((nb + 1))
  else echo "capturas: MAL: $nom: $(grep -E "^$lp|VENTANAS: ventana" "$S/$nom.serie.txt" | tail -4 | paste -sd '|')"; nm=$((nm + 1)); fi
}
for t in $TAMS; do
  foto "$t" PLUMA "=/sata1/DOCUMENT/carta.docx" "pluma-carta-$t"
  foto "$t" PLUMA "=--fuentes=/sata1/DOCUMENT/carta.docx" "pluma-fuentes-$t"
  foto "$t" PLUMA "=--sinonimos=/sata1/DOCUMENT/carta.docx" "pluma-sinonimos-$t"
  foto "$t" CUENTAS "=/sata1/DOCUMENT/cuotas.xlsx" "cuentas-cuotas-$t"
  foto "$t" PLUMA "=--oscuro=/sata1/DOCUMENT/carta.docx" "pluma-oscuro-$t"
  # (2.ª parte) un documento nuevo (Calibri 11, con Carlito), una nota al pie
  # y el índice puesto
  foto "$t" PLUMA "" "pluma-nueva-$t" "Querida socia: la asamblea es el martes 15 a las 18:30. ¿Vendrás?"
  foto "$t" PLUMA "=--nota=/sata1/DOCUMENT/informe.docx" "pluma-nota-$t" "Según el acta del 3 de noviembre.{intro}"
  foto "$t" PLUMA "=--indice=/sata1/DOCUMENT/informe.docx" "pluma-indice-$t"
  # (4.ª tanda) las columnas, el borrador
  foto "$t" PLUMA "=--columnas=/sata1/DOCUMENT/carta.docx" "pluma-columnas-$t"
  foto "$t" PLUMA "=--borrador=/sata1/DOCUMENT/informe.docx" "pluma-borrador-$t"
done
echo "capturas: $nb bien, $nm mal"
rm -rf "$W"
