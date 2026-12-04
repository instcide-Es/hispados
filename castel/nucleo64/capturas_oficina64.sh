#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_oficina64.sh PROGRAMAS SALIDA [ANxAL] - la Oficina 64,
# tanda 3 (docs/64/HISPA-64.md, «La Oficina 64, tanda 3»): pantallazos de
# Presentaciones, Publicaciones, Datos y Facturas en Hispa-64 de verdad
# (QEMU, q35, por UEFI, la tableta USB), en claro y en oscuro, a 1280 × 800
# o a ANxAL (-device VGA,xres=,yres=: el GOP de OVMF). Una imagen con los
# programas de PROGRAMAS (los de hazlos.sh, con PRESENTA, PUBLICA, DATOS y
# FACTURAS) y un disco FAT32 con DOCUMENT/charla.hpre, muestra.pptx (la de
# LibreOffice), cartel.hpub, triptico.hpub, socios.sqlite y empresa.fac
# (hechos con los mismos programas en el anfitrión: ANFITRION=carpeta con
# PRESENTA, PUBLICA, DATOS y FACTURAS de hazoficina64.sh ... anfitrion).
# Cada programa, con «VENTANAS PROGRAMA=ARCHIVO=--tema». Deja SALIDA/
# <nombre>-ANxAL.png y lo que dijo (.serie.txt); acaba con «capturas: N
# bien, M mal». Con KVM si lo hay. Los QEMU, cada uno en su grupo (setsid) y
# se paran solo con kill -- -PGID. Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2"); RES=${3:-1280x800}
H=${ANFITRION:-}
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
M=$AQUI/programas/oficina64/muestras
[ -x "$H/PRESENTA" ] || { echo "capturas: hace falta ANFITRION= (los programas del anfitrión, para hacer los archivos)"; exit 2; }
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
# los documentos, hechos en el anfitrión
(
  cd "$W" || exit 1
  export ASAN_OPTIONS=detect_leaks=0 HOME=$W/casa OFI_CARPETA=$W/cfg
  "$H/PRESENTA" --plantilla 2 charla.hpre > /dev/null 2>&1
  "$H/PUBLICA" --plantilla 0 cartel.hpub > /dev/null 2>&1
  "$H/PUBLICA" --plantilla 4 triptico.hpub > /dev/null 2>&1
  "$H/DATOS" --ejemplo socios.sqlite > /dev/null 2>&1
  "$H/FACTURAS" --muestra empresa.fac > /dev/null 2>&1
)
truncate -s 64M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null && mmd -i "$W/fat.img" ::/DOCUMENT
for f in charla.hpre cartel.hpub triptico.hpub socios.sqlite empresa.fac; do [ -f "$W/$f" ] && mcopy -i "$W/fat.img" "$W/$f" ::/DOCUMENT/$f; done
mcopy -i "$W/fat.img" "$M/presenta/muestra.pptx" ::/DOCUMENT/muestra.pptx
KVM="-cpu max"; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host"
VGA=""; [ "$RES" != 1280x800 ] && VGA="-vga none -device VGA,xres=${RES%x*},yres=${RES#*x}"
nb=0; nm=0
foto() {   # PROGRAMA ARGUMENTOS NOMBRE PATRÓN: arranca, espera el patrón (lo que dice cuando está listo) y saca el pantallazo
  local prog=$1 arg=$2 nom=$3-$RES pat=$4 lp i q
  lp=$(echo "$prog" | tr A-Z a-z)
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 600 qemu-system-x86_64 $KVM -machine q35 -m 2048 -smp 2 $VGA -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$W/s.txt" \
    -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
  q=$!
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS $prog$arg{intro}" 2> /dev/null
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "$pat" && break; sleep 0.2; done
  sleep 5
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  sleep 1
  kill -- -"$q" 2> /dev/null; wait "$q" 2> /dev/null
  serie "$W/s.txt" > "$S/$nom.serie.txt"
  if [ -f "$W/$nom.ppm" ] && grep -q "$pat" "$S/$nom.serie.txt" && ! grep -q "^$lp: .*\(sin memoria\|no se puede\)" "$S/$nom.serie.txt"; then
    convert "$W/$nom.ppm" "$S/$nom.png"
    echo "capturas: bien: $S/$nom.png ($(grep -m1 "$pat" "$S/$nom.serie.txt"))"; nb=$((nb + 1))
  else echo "capturas: MAL: $nom: $(grep -E "^$lp|VENTANAS: ventana|fallo|excepción" "$S/$nom.serie.txt" | tail -3 | paste -sd '|')"; nm=$((nm + 1)); fi
}
for t in claro oscuro; do
  foto PRESENTA "=/sata1/DOCUMENT/charla.hpre=--$t" presenta-$t "^presenta: lista ("
  foto PUBLICA "=/sata1/DOCUMENT/triptico.hpub=--$t" publica-$t "^publica: lista ("
  foto DATOS "=/sata1/DOCUMENT/socios.sqlite=--$t" datos-$t "^datos: pinta hoja"
  foto FACTURAS "=/sata1/DOCUMENT/empresa.fac=--$t" facturas-$t "^facturas: lista ("
done
foto PRESENTA "=/sata1/DOCUMENT/muestra.pptx=--claro" presenta-pptx "^presenta: lista ("
foto PUBLICA "=/sata1/DOCUMENT/cartel.hpub=--claro" publica-cartel "^publica: lista ("
echo "capturas: $nb bien, $nm mal"
rm -rf "$W"
