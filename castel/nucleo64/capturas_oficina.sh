#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_oficina.sh PROGRAMAS SALIDA [PREFIJO] - la Oficina 64
# (docs/64/HISPA-64.md, «La Oficina 64»): pantallazos de Pluma y Cuentas en
# Hispa-64 de verdad (QEMU, q35, por UEFI, 1280 x 800, la tableta USB): una
# imagen con los programas de PROGRAMAS (los de hazlos.sh; para el «antes»,
# con la PLUMA y la CUENTAS de la rama de antes), un disco FAT32 con
# DOCUMENT/carta.odt y DOCUMENT/cuotas.csv, y cada programa arrancado con
# «VENTANAS PROGRAMA=ARCHIVO» (y, si sabe, también con --oscuro). Deja
# SALIDA/PREFIJO-pluma.png, -pluma-oscuro.png, -cuentas.png y
# -cuentas-oscuro.png. CARTA= y CUOTAS= cambian los archivos. Con KVM si lo hay.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2"); PRE=${3:-despues}
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
truncate -s 48M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null && mmd -i "$W/fat.img" ::/DOCUMENT
[ -n "${CARTA:-}" ] && mcopy -i "$W/fat.img" "$CARTA" ::/DOCUMENT/carta.odt
[ -n "${CUOTAS:-}" ] && mcopy -i "$W/fat.img" "$CUOTAS" ::/DOCUMENT/cuotas.csv
KVM=""; [ -c /dev/kvm ] && KVM="-enable-kvm -cpu host"
foto() {   # PROGRAMA ARGUMENTOS NOMBRE: arranca, espera «prog: lista» y saca el pantallazo
  local prog=$1 arg=$2 nom=$3 lp i q
  lp=$(echo "$prog" | tr A-Z a-z)
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  timeout 300 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$W/s.txt" \
    -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  q=$!
  for i in $(seq 1 600); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS $prog$arg{intro}" 2> /dev/null
  for i in $(seq 1 600); do serie "$W/s.txt" | grep -q "^$lp: lista (" && break; sleep 0.2; done
  sleep 4
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  sleep 1
  kill $q 2> /dev/null; wait $q 2> /dev/null
  if [ -f "$W/$nom.ppm" ]; then
    convert "$W/$nom.ppm" "$S/$PRE-$nom.png"
    echo "capturas: $S/$PRE-$nom.png ($(serie "$W/s.txt" | grep -m1 "^$lp: lista (\|^$lp: tema"))"
  else echo "capturas: sin el pantallazo de $nom: $(serie "$W/s.txt" | grep -E "^$lp|VENTANAS: ventana" | tail -3 | paste -sd '|')"; fi
  serie "$W/s.txt" > "$S/$PRE-$nom.serie.txt"
}
foto PLUMA "=/sata1/DOCUMENT/carta.odt" pluma
foto CUENTAS "=/sata1/DOCUMENT/cuotas.csv" cuentas
if [ "$PRE" != antes ]; then
  foto PLUMA "=--oscuro=/sata1/DOCUMENT/carta.odt" pluma-oscuro
  foto CUENTAS "=--oscuro=/sata1/DOCUMENT/cuotas.csv" cuentas-oscuro
fi
rm -rf "$W"
