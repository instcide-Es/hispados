#!/bin/bash
# El teclado español sin escribir nada: la memoria USB de Hispa-DOS arranca
# (opción «Normal», con el TECLADO SP de su AUTOEXEC.BAT) y en la línea de
# órdenes se teclea, con las teclas del teclado español de verdad (QMP:
# input-send-event), «REM ñÑ\@á<>ç» y la tecla de la derecha de la Ñ (sola y
# con Mayús), y luego TECLAECO V con AltGr+E (el euro, en el código de Hispa
# Ventanas). (REM y no ECHO: con < y > ECHO redirigiría.)
# Se lee por el puerto serie (la consola sale también por COM1). En cada
# manera de llegar el teclado:
#   BIOS (SeaBIOS) con teclado PS/2 (INT 09h -> INT 15h AH=4Fh -> TECLADO);
#   BIOS con teclado USB, el de la BIOS (emulación: también por INT 09h);
#   BIOS con teclado USB y HSPUSB /U (HSPUSB lo lleva: lo mete en el 8042);
#   BIOS sin 8042 (como los Mac) y HSPUSB /U (por INT 2Fh AX=AD81h);
#   UEFI (OVMF) con HispaBIOS, teclado PS/2 y USB, de 64 y de 32 bits: el
#   firmware da el carácter de EE. UU.; HispaBIOS 0.7 vuelve a la tecla y se
#   la da a TECLADO (k_keyb, en hispabios/bios_int.inc). Era el fallo del
#   ASUS GL553VD: «la Ñ no sale».
# Con HispaBIOS la tecla de la Ç y la de < > dan las dos «\» en el firmware
# (OVMF no da nada con la de < >): la de la Ç sale como la de < > (la ç, con
# ´ + c). La emulación del teclado USB de SeaBIOS no tiene la tecla de < >
# (HID 64h): ahí no sale nada con ella.
#   uso: run_teclado_es_tests.sh [imagen_usb]   (HB_SOLO=bios|uefi: solo esas;
#        TEC_OPCION=bloque: otra opción del menú, p. ej. HSPCD en la memoria
#        de prueba del CD del ASUS, tools/mkprueba_cd.sh)
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
set -u
cd "$(dirname "$0")/.."
B=build
USB=${1:-$B/hispados-usb.img}
[ "$USB" = "$B/hispados.img" ] && USB=$B/hispados-usb.img   # (make test pasa la del disquete)
T=$(mktemp -d)
trap 'kill $(jobs -p) 2>/dev/null; rm -rf $T' EXIT
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
export MTOOLS_SKIP_CHECK=1
if [ ! -f "$USB" ]; then echo "  (no hay $USB: haga «make usb»; se salta)"; exit 0; fi
nasm -f bin -o $T/TECLAECO.COM tests/progs/teclaeco.asm || { ko "no se ensambla TECLAECO.COM"; exit 1; }

# las teclas: REM, ñ Ñ \ @ á < > y ´ + c (= ç), y la de la derecha de la Ñ;
# luego TECLAECO V, AltGr+E e Intro
TECLAS="type D REM key D spc key D semicolon combo D shift+semicolon combo D alt_r+grave_accent
  combo D alt_r+2 key D apostrophe key D a key D less combo D shift+less key D apostrophe key D c
  key D backslash combo D shift+backslash key D ret wait 2
  type D TECLAECO key D spc type D V key D ret wait 2 combo D alt_r+e key D ret wait 2"

# caso nombre "qemu y máquina" "opciones de QEMU" "HSPUSB" "lo que tiene que salir" [uefi]
caso() {
  local n=$1 q=$2 extra=$3 usbopc=$4 esp=$5 uefi=${6:-} i s
  echo "== Teclado español: $n =="
  cp --sparse=always $USB $T/$n.img
  tests/tools/sinmenu.sh $T/$n.img ${TEC_OPCION:-NORMAL} || { ko "sinmenu.sh"; return; }
  mcopy -o -i $T/$n.img@@1048576 $T/TECLAECO.COM ::TECLAECO.COM
  if [ -n "$usbopc" ]; then
    mtype -i $T/$n.img@@1048576 ::CONFIG.SYS > $T/c0.sys
    python3 -c "import sys; t=open(sys.argv[1],'rb').read(); a=b'HSPUSB.SYS\r\n'; assert a in t; open(sys.argv[2],'wb').write(t.replace(a, b'HSPUSB.SYS ' + sys.argv[3].encode() + b'\r\n'))" $T/c0.sys $T/c.sys "$usbopc" || { ko "CONFIG.SYS sin HSPUSB"; return; }
    grep -q "HSPUSB.SYS $usbopc" $T/c.sys || { ko "no se ha podido poner HSPUSB $usbopc"; return; }
    mcopy -o -i $T/$n.img@@1048576 $T/c.sys ::CONFIG.SYS
  fi
  local fw=""
  if [ -n "$uefi" ]; then
    local code=/usr/share/OVMF/OVMF_CODE_4M.fd vars=/usr/share/OVMF/OVMF_VARS_4M.fd
    [ $uefi = 32 ] && code=/usr/share/OVMF/OVMF32_CODE_4M.fd vars=/usr/share/OVMF/OVMF32_VARS_4M.fd
    [ -f $code ] || { echo "  (falta $code: se salta)"; return; }
    cp $vars $T/vars_$n.fd
    fw="-drive if=pflash,format=raw,readonly=on,file=$code -drive if=pflash,format=raw,file=$T/vars_$n.fd"
  fi
  rm -f $T/qmp_$n $T/serie_$n
  $q $fw -m 512 -display none -serial file:$T/serie_$n -monitor none -parallel none -net none \
    -qmp unix:$T/qmp_$n,server,nowait -vga none -device VGA,id=vga0 \
    -device qemu-xhci,id=xhci -drive if=none,id=u,format=raw,file=$T/$n.img \
    -device usb-storage,bus=xhci.0,drive=u,bootindex=0 $extra &
  local pid=$!
  for i in $(seq 1 300); do
    sleep 1
    grep -aqE '[CX]:\\>' $T/serie_$n 2>/dev/null && break
  done
  sleep 3
  local d=-
  case "$extra" in *usb-kbd*) d=vga0;; esac
  # (con HispaBIOS, un respiro entre tecla y tecla: el firmware las da al preguntarle)
  local ops=$(echo $TECLAS | sed "s/ D / $d /g")
  [ -n "$uefi" ] && ops=$(echo "$ops" | sed 's/\(key\|combo\) \([^ ]*\) \([^ ]*\)/\1 \2 \3 wait 0.4/g')
  python3 tests/tools/qmp.py $T/qmp_$n $ops
  sleep 2
  kill $pid 2>/dev/null; wait $pid 2>/dev/null
  tr -d '\r' < $T/serie_$n | iconv -f CP437 -t UTF-8 > $T/s_$n.txt
  s=$T/s_$n.txt
  grep -q 'Teclado: español (SP) instalado.' $s && ok "el arranque dice «Teclado: español (SP) instalado.»" || ko "el arranque no dice que el teclado es el español"
  grep -qF 'La barra \ es AltGr + º' $s && ok "y la ayuda de la barra (AltGr + º)" || ko "sin la ayuda de la barra"
  grep -q 'NO SE HA PODIDO CARGAR' $s && ko "TECLADO dice que no se ha podido cargar"
  if grep -a '>REM ' $s | sed 's/.*>REM //' | grep -qxF -- "$esp"; then
    ok "REM $esp (ñ, Ñ, AltGr+º = \\, AltGr+2 = @, ´ + a, < >, ´ + c, la tecla de la Ç y con Mayús)"
  else
    ko "REM $esp no sale: $(grep -a '>REM ' $s | tail -1)"
  fi
  grep -q 'TECLAECO: 12:F4' $s && ok "AltGr+E = € (F4h, la letra de Hispa Ventanas)" || ko "AltGr+E no da el euro: $(grep -a 'TECLAECO:' $s | tail -1)"
  grep -q 'TECLAECO-FIN' $s || ko "TECLAECO no acaba"
  [ $fail -ne 0 ] && [ -n "${VERBOSE:-}" ] && cat $s
}

if [ "${HB_SOLO:-}" != uefi ]; then
  caso bios-ps2 qemu-system-i386 "" "" 'ñÑ\@á<>ççÇ'
  caso bios-usb qemu-system-i386 "-device usb-kbd,bus=xhci.0,display=vga0" "" 'ñÑ\@áççÇ'
  caso bios-usb-hspusb qemu-system-i386 "-device usb-kbd,bus=xhci.0,display=vga0" /U 'ñÑ\@á<>ççÇ'
  caso bios-sin8042-hspusb "qemu-system-i386 -machine pc,i8042=off" "-device usb-kbd,bus=xhci.0,display=vga0" /U 'ñÑ\@á<>ççÇ'
fi
if [ "${HB_SOLO:-}" != bios ]; then
  caso uefi64-ps2 "qemu-system-x86_64 -machine q35" "" "" 'ñÑ\@áç<>' 64
  caso uefi64-usb "qemu-system-x86_64 -machine q35,i8042=off" "-device usb-kbd,bus=xhci.0,display=vga0" "" 'ñÑ\@áç<>' 64
  caso uefi32-ps2 "qemu-system-x86_64 -machine q35" "" "" 'ñÑ\@áç<>' 32
fi
exit $fail
