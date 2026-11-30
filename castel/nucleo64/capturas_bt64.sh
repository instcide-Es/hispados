#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/capturas_bt64.sh PROGRAMAS SALIDA - el Bluetooth de Hispa-64
# (docs/64/HISPA-64.md, sección 38): pantallazos de la ventana BLUETOOTH en
# Hispa-64 de verdad (QEMU, q35, por UEFI, 1280 x 800, la tableta USB y el
# adaptador Bluetooth de mentira por usb-redir: tests/bt/usbredir_bt.c), en
# claro y en oscuro: la lista después de buscar, y el código de emparejar
# en grande (el teclado). Deja SALIDA/bluetooth-lista.png,
# -lista-oscuro.png, -codigo.png y -codigo-oscuro.png. PROGRAMAS: los de
# hazlos.sh (con IMAGEN=hispa64.img, esa, ya hecha: su primera entrada, cambiada). QEMU y usbredir_bt, en su grupo (setsid), parados con
# «kill -- -GRUPO».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../.." && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2")
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
gcc -std=gnu11 -O2 -w -I"$R/tests/bt" -o "$W/usbredir_bt" "$R/tests/bt/usbredir_bt.c" "$R/tests/bt/modelo.c" "$R/castel/nucleo32/bt/aes.c" || exit 1
export MTOOLS_SKIP_CHECK=1
if [ -n "${IMAGEN:-}" ]; then
  # (una imagen ya hecha por imagen.sh, la del usuario: su primera entrada, la de
  # las pruebas, sin esperar; el disco, copiado sin los ceros)
  mkdir -p "$W/img" && cp --sparse=always "$IMAGEN" "$W/img/hispa64.img"
  mtype -i "$W/img/hispa64.img@@1M" ::boot/grub/grub.cfg | tr -d '\r' > "$W/grub.cfg"
  sed -i '0,/multiboot2 \/boot\/HISPA64.BIN escritorio$/s//multiboot2 \/boot\/HISPA64.BIN apagar sinpruebas escribir ordenes sincasa sinred/; s/^set timeout=5$/set timeout=0/' "$W/grub.cfg"
  mcopy -o -i "$W/img/hispa64.img@@1M" "$W/grub.cfg" ::boot/grub/grub.cfg
else
  PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa sinred" > "$W/img.txt" 2>&1 \
    || { echo "capturas: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
fi
KVM=""; [ -c /dev/kvm ] && KVM="-enable-kvm -cpu host"
espera() {   # PATRÓN SEGUNDOS
  local i
  for i in $(seq 1 $(($2 * 5))); do serie "$W/s.txt" | grep -q -- "$1" && return 0; sleep 0.2; done
  return 1
}
foto() {   # ARGUMENTOS NOMBRE CÓDIGO(1: pedir el código)
  local arg=$1 nom=$2 cod=$3 pu gq gr
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  for i in 1 2 3 4 5 6; do
    pu=$((49000 + RANDOM % 900))
    setsid "$W/usbredir_bt" "$pu" --teclea "" 2> "$W/redir.txt" &
    gr=$!
    sleep 0.5
    kill -0 "$gr" 2> /dev/null && break
  done
  # shellcheck disable=SC2086
  setsid timeout 400 qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -chardev socket,id=bt,host=127.0.0.1,port=$pu -device usb-redir,chardev=bt,bus=xhci.0 \
    -display none -serial file:"$W/s.txt" -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  gq=$!
  espera "^/.*> " 240 && espera "^bt: Listo: encendido" 60 && sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS BLUETOOTH=--dice$arg{intro}" 2> /dev/null
  espera "^bluetooth: lista (" 180
  sleep 2
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "{f5}" 2> /dev/null
  espera "^bluetooth: pinta: Encendido; [3-9] aparatos" 60
  sleep 6
  if [ "$cod" = 1 ]; then
    # el teclado (el primero de la lista: el de más señal o el primero visto), «Emparejar»
    python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "{intro}" 2> /dev/null
    espera "el código en grande" 60
  fi
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  sleep 1
  [ "$gq" -gt 1 ] && kill -- -"$gq" 2> /dev/null
  [ "$gr" -gt 1 ] && kill -- -"$gr" 2> /dev/null
  wait 2> /dev/null
  if [ -f "$W/$nom.ppm" ]; then
    convert "$W/$nom.ppm" "$S/bluetooth-$nom.png"
    echo "capturas: $S/bluetooth-$nom.png ($(serie "$W/s.txt" | grep '^bluetooth: pinta' | tail -1))"
  else echo "capturas: sin el pantallazo de $nom: $(serie "$W/s.txt" | grep -E '^bluetooth|^bt: |Bluetooth' | tail -4 | paste -sd '|')"; fi
  serie "$W/s.txt" > "$S/bluetooth-$nom.serie.txt"
}
foto "" lista 0
foto "=--oscuro" lista-oscuro 0
foto "" codigo 1
foto "=--oscuro" codigo-oscuro 1
rm -rf "$W"
