#!/bin/bash
# La prueba Hispa486-1 del ThinkPad 380XD (tools/mkprueba_380xd.sh) en QEMU:
# la imagen de la CF como disco IDE (QEMU no tiene PCMCIA: HSPPCM.SYS se
# cambia por HSPPCMR.SYS, que publica una ne2k_isa en 300h como la tarjeta de
# red de la ranura 1, como en tests/run_pcmcia_tests.sh), una Sound Blaster
# 16 y la red de usuario (sin salida: la descarga de actualiza.hispados.es
# falla, y se mira que lo dice y sigue). Arranca sola: CONFIG.SYS con
# HSPPCM, AUTOEXEC.BAT con HSPRED /DEPURA y PRUEBA.BAT la primera vez; se le
# contesta como lo haría Carlos (S al pitido, Ñ, AltGr+º y AltGr+2 con el
# teclado español), sale el escritorio en 800x600, y en la imagen quedan
# \PRUEBA\INFORME.TXT, RED.LOG, PCMCIA.TXT, EQUIPO.TXT, HECHA.TXT y
# \INFORMES\EQUIPO01. La segunda vez ya no la repite.
#   tests/run_prueba_380xd_tests.sh [carpeta de mkprueba_380xd.sh]
set -u
cd "$(dirname "$0")/.."
B=${B:-build}
D=${1:-$B/prueba-380xd}
[ -f "$D/hispa486-380xd.img" ] || tools/mkprueba_380xd.sh "$D" > /dev/null || { echo "  FAIL mkprueba_380xd.sh"; exit 1; }
make -s B=$B $B/HSPPCMR.SYS > /dev/null
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export MTOOLS_SKIP_CHECK=1
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() { if grep -qF -- "$2" "$1"; then ok "$2"; else ko "$2"; fi; }
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.3}"; }
tecla() { local k; for k in "$@"; do mon "sendkey $k" 0.25; done; }
espera() { local i; for i in $(seq 1 ${2:-300}); do tr -d '\r' < $T/l$N 2>/dev/null | iconv -f CP437 -t UTF-8 -c | grep -qF -- "$1" && return 0; sleep 1; done; return 1; }
txt() { tr -d '\r' < $1 | iconv -f CP437 -t UTF-8 -c > $1.txt; }
salir() { tecla ctrl-esc; sleep 1; tecla up; sleep 0.4; tecla ret; sleep 2; tecla down down; sleep 0.4; tecla ret; sleep 5; }
cp --sparse=always "$D/hispa486-380xd.img" $T/cf.img
OFF=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 0x1C6)[0]*512)' $T/cf.img)
P=$T/cf.img@@$OFF
mcopy -o -i $P $B/HSPPCMR.SYS ::HISPADOS/HSPPCM.SYS
echo "== La prueba del ThinkPad 380XD (Hispa486-1), en QEMU =="
mtype -i $P ::CONFIG.SYS | tr -d '\r' > $T/config.sys
mtype -i $P ::AUTOEXEC.BAT | tr -d '\r' > $T/autoexec.bat
check $T/config.sys 'HISPADOS\HSPPCM.SYS'
if [ $(stat -c %s $T/config.sys) -le 4000 ]; then ok "CONFIG.SYS cabe en los 4 KB que lee el núcleo"; else ko "CONFIG.SYS de $(stat -c %s $T/config.sys)"; fi
check $T/autoexec.bat 'HSPRED /AUTO /DEPURA:%ARRANQUE%\PRUEBA\RED.LOG'
check $T/autoexec.bat 'IF NOT EXIST %ARRANQUE%\PRUEBA\HECHA.TXT CALL %ARRANQUE%\PRUEBA\PRUEBA.BAT'
check $T/autoexec.bat 'HISPADOS\VENTANAS /800'
arranca() {   # $1 = número; lo demás, lo que hace mientras
  N=$1; shift
  rm -f $T/mon $T/l$N
  setsid timeout 900 qemu-system-i386 -vga std -display none -serial file:$T/l$N -monitor unix:$T/mon,server,nowait \
    -parallel none -m 32 -no-reboot -drive file=$T/cf.img,format=raw,if=ide,index=0 -boot c -device sb16 \
    -netdev user,id=n0,restrict=on -device ne2k_isa,netdev=n0,iobase=0x300,irq=10 > /dev/null 2>&1 &
  QP=$!
  sleep 2
  "$@"
  mon quit 1
  wait $QP 2>/dev/null
  txt $T/l$N
}
primera() {
  espera 'PRUEBA DEL THINKPAD 380XD' 240 || return
  espera 'Ha sonado el pitido' 400 && { sleep 1; tecla s; }
  espera 'Pulse la tecla' 60 && { sleep 1; tecla semicolon; }
  espera 'sale \' 60 && { sleep 1; tecla alt_r-grave_accent; }
  espera 'sale @' 60 && { sleep 1; tecla alt_r-2; }
  espera 'PRUEBA ACABADA' 300
  sleep 40
  salir
  sleep 3
}
arranca 1 primera
check $T/l1.txt "PCMCIA: red NE2000 (QEMU ne2k_isa) en E/S 0300h, IRQ 10; la usará HSPRED."
check $T/l1.txt "PRUEBA DEL THINKPAD 380XD (Hispa486-1)"
check $T/l1.txt "6/6 Informe del equipo: hecho."
check $T/l1.txt "PRUEBA ACABADA."
check $T/l1.txt "Hispa Ventanas ha terminado."
mtype -i $P ::PRUEBA/INFORME.TXT 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 -c > $T/informe.txt
cp $T/informe.txt "$D/qemu-INFORME.TXT" 2>/dev/null
check $T/informe.txt "== 1. PC Card (PCMCIA) =="
check $T/informe.txt "tarjeta de red NE2000 lista (para HSPRED), QEMU ne2k_isa, E/S 0300h, IRQ 10"
check $T/informe.txt "Bus:             PCMCIA (HSPPCM, ranura 1)"
check $T/informe.txt "Dirección IP  . . . . : 10.0.2.15"
check $T/informe.txt "== 5. DESCARGAR (4.721.831 octetos) =="
check $T/informe.txt "BLASTER="
check $T/informe.txt "Sound Blaster"
check $T/informe.txt "Pitido: SI ha sonado."
check $T/informe.txt "Tecla Ñ: bien."
check $T/informe.txt "Tecla \\: bien."
check $T/informe.txt "Tecla @: bien."
check $T/informe.txt "== Fin =="
for f in HECHA.TXT RED.LOG PCMCIA.TXT EQUIPO.TXT DESCARGA.TXT; do
  if mdir -i $P ::PRUEBA/$f > /dev/null 2>&1; then ok "\\PRUEBA\\$f"; else ko "falta \\PRUEBA\\$f"; fi
done
if mdir -i $P ::INFORMES/EQUIPO01 > /dev/null 2>&1; then ok "\\INFORMES\\EQUIPO01"; else ko "falta \\INFORMES\\EQUIPO01"; fi
if mdir -i $P ::PRUEBA/DESCARGA.PAQ > /dev/null 2>&1; then ko "DESCARGA.PAQ no se ha borrado"; else ok "DESCARGA.PAQ, borrado"; fi
segunda() { sleep 60; salir; sleep 3; }
arranca 2 segunda
if grep -qF "PRUEBA DEL THINKPAD 380XD" $T/l2.txt; then ko "la segunda vez la repite"; else ok "la segunda vez no la repite"; fi
check $T/l2.txt "Hispa Ventanas ha terminado."
[ $fail = 0 ] && echo "BIEN" || echo "MAL"
exit $fail
