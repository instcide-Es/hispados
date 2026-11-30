#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_accesorios.sh PROGRAMAS SALIDA - los accesorios de
# Hispa-64 (docs/64/HISPA-64.md, «Los accesorios de Hispa-64»): pantallazos
# de la Calculadora, el Reloj, el Mapa de caracteres, el Bloc de notas y el
# Lector de PDF en Hispa-64 de verdad (QEMU, q35, por UEFI, la tableta USB),
# en claro y en oscuro, a 1280 × 800 (y con TAMANO=1920x1080, a esa: el
# GOP de OVMF con xres/yres). Una imagen con los programas de PROGRAMAS (los
# de hazlos.sh) y un disco FAT32 con DOCUMENT/alta.pdf (haz_prueba_pdf.py) y
# DOCUMENT/difer.c; cada programa con «VENTANAS PROGRAMA=ARGUMENTOS». Deja
# SALIDA/<programa>-claro.png y -oscuro.png, y lo que dijo cada uno
# (.serie.txt). Dice «capturas: N bien, M mal» (bien: el programa dijo
# «lista» y el pantallazo no está vacío). Con KVM si lo hay. Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2")
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
truncate -s 48M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null && mmd -i "$W/fat.img" ::/DOCUMENT
python3 -I "$AQUI/programas/lector/haz_prueba_pdf.py" "$W/alta.pdf" && mcopy -i "$W/fat.img" "$W/alta.pdf" ::/DOCUMENT/alta.pdf
mcopy -i "$W/fat.img" "$AQUI/programas/bloc/difer.c" ::/DOCUMENT/difer.c
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
nb=0; nm=0
foto() {   # PROGRAMA ARGUMENTOS NOMBRE: arranca, espera «prog: lista» y saca el pantallazo
  local prog=$1 arg=$2 nom=$3 lp i q
  lp=$(echo "$prog" | tr A-Z a-z)
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$W/s.txt" \
    -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  q=$!
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS $prog$arg{intro}" 2> /dev/null
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "^$lp: lista (" && break; sleep 0.2; done
  sleep 4
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  sleep 1
  # (solo el grupo del QEMU de aquí: setsid lo puso en el suyo)
  kill -- -"$q" 2> /dev/null; wait "$q" 2> /dev/null
  serie "$W/s.txt" > "$S/$nom.serie.txt"
  if [ -f "$W/$nom.ppm" ] && grep -q "^$lp: lista (" "$S/$nom.serie.txt" && [ "$(python3 -I "$AQUI/pantallazo.py" oscuros "$W/$nom.ppm" 0 60 1280 600 2> /dev/null || echo 0)" -gt 500 ]; then
    convert "$W/$nom.ppm" "$S/$nom.png"
    echo "capturas: bien: $S/$nom.png ($(grep -m1 "^$lp: lista (" "$S/$nom.serie.txt"))"; nb=$((nb + 1))
  else echo "capturas: MAL: sin el pantallazo de $nom: $(grep -E "^$lp|VENTANAS: ventana" "$S/$nom.serie.txt" | tail -3 | paste -sd '|')"; nm=$((nm + 1)); fi
}
for t in claro oscuro; do
  foto CALCULADORA "=--$t" calculadora-$t
  foto CALCULADORA "=--oficina=--$t" calculadora-oficina-$t
  foto RELOJ "=--$t" reloj-$t
  foto RELOJ "=--calendario=--$t" reloj-calendario-$t
  foto RELOJ "=--mundo=--$t" reloj-mundo-$t
  foto CARACTERES "=--busca=flecha=--$t" caracteres-$t
  foto BLOC "=/sata1/DOCUMENT/difer.c=--$t" bloc-$t
  foto LECTOR "=/sata1/DOCUMENT/alta.pdf=--$t" lector-$t
done
echo "capturas: $nb bien, $nm mal"
rm -rf "$W"
