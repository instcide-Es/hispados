#!/bin/bash
# [RATON-UHCI] Ratones USB «de verdad» por una UHCI (PIIX4, como la del HP
# OmniBook 4100): tests/tools/usbmando.py hace de ratón por usb-redir con los
# descriptores de uno real, HSPUSB.SYS lo lleva (/F), HSPRATON lo da por
# INT 33h y MOUSETST enseña la posición. Se mueve solo en X, luego solo en Y,
# luego otra vez en X (al revés), y se hace un clic.
#   raton     el ratón de 5 botones 367B:1919 (baja velocidad; su informe es
#             como el de arranque)
#   raton16   un receptor de 16 botones que contesta 0 (arranque) a
#             GET_PROTOCOL sin hacer caso de SET_PROTOCOL: X e Y van detrás de
#             dos bytes de botones (el fallo del OmniBook: la flecha solo se
#             movía en vertical)
# Real-hardware USB mice on a UHCI through usb-redir (X, Y and a click).
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
MODE=${2:-todo}
fail=0
quiere() { [ "$MODE" = todo ] || [ "$MODE" = "$1" ]; }

# caso PERFIL VELOCIDAD «informe X+20» «informe Y+16» «informe X-20» «clic» «suelto»
caso() {
  local perfil=$1 vel=$2
  local T PG cfail=0
  T=$(mktemp -d)
  cp "$IMG" $T/f.img
  printf 'DEVICE=A:\\HISPADOS\\HSPUSB.SYS /F\r\n' > $T/CONFIG.SYS
  mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
  echo "== Hispa-DOS ratón USB por UHCI: $perfil =="
  setsid timeout 150 qemu-system-i386 -display none -serial file:$T/log -monitor none -parallel none \
      -qmp unix:$T/qmp,server,nowait \
      -vga none -device VGA,id=vga0 -device piix4-usb-uhci,id=uhci \
      -device usb-kbd,bus=uhci.0,id=ukbd,display=vga0 \
      -chardev socket,id=rd,path=$T/rd,server=on,wait=off -device usb-redir,chardev=rd,bus=uhci.0 \
      -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot &
  PG=$!                 # (setsid sin fork: su grupo es este PID)
  sleep 1
  USBMANDO_VEL=$vel USBMANDO_VE=$T/log timeout 140 python3 tests/tools/usbmando.py $T/rd $perfil \
      espera "Rueda:" wait 1 rep $3 wait 0.4 rep $7 wait 0.6 rep $4 wait 0.4 rep $7 wait 0.6 \
      rep $5 wait 0.4 rep $7 wait 0.6 rep $6 wait 0.4 rep $7 wait 3 > /dev/null 2>&1 &
  local UP=$!
  sleep 10
  python3 tests/tools/qmp.py $T/qmp type vga0 "A:\\HISPADOS\\HSPRATON" key vga0 ret wait 2 \
      type vga0 "BIN\\MOUSETST" key vga0 ret wait 8 key vga0 ret wait 2
  kill -- -$PG 2>/dev/null
  wait $PG 2>/dev/null
  wait $UP 2>/dev/null
  tr -d '\r' < $T/log | iconv -f CP437 -t UTF-8 > $T/log.txt
  chk() {
    if grep -qxF -- "$1" $T/log.txt; then echo "  OK   $1"; else echo "  FAIL $1"; cfail=1; fi
  }
  chk "Ratón USB preparado."
  chk "X=320 Y=100 B=0"
  chk "X=340 Y=100 B=0"     # solo X: la flecha va a la derecha y no baja
  chk "X=340 Y=108 B=0"     # solo Y
  chk "X=320 Y=108 B=0"     # X hacia la izquierda
  chk "X=320 Y=108 B=1"
  chk "Pulsaciones del botón izquierdo: 1"
  if [ $cfail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then cat $T/log.txt; fail=1; fi
  rm -rf $T
}

if quiere raton; then
  caso raton 0 00140000 00001000 00EC0000 01000000 00000000
fi
if quiere raton16; then
  caso raton16 1 00001400000000 00000000100000 0000ECFF000000 01000000000000 00000000000000
fi
exit $fail
