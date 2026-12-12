#!/bin/bash
# La prueba Hispa486-3 del ThinkPad 380XD (tools/mkprueba_380xd_wifi.sh: la
# Wi-Fi Lucent WaveLAN con WEP) en QEMU: la imagen de la CF como disco IDE
# (QEMU no tiene PCMCIA). La tarjeta es el modelo del Hermes dentro del
# núcleo (HSPWHERM.BIN en vez de HSPWIFI.BIN, con HAYWIFI=SI en RED.INI para
# que HSPWIFI /AUTO se cargue sin HSPPCM) y WIFI.TXT dice la red WEP de 64
# bits del modelo, como la escribiría Carlos con el Bloc de notas (UTF-8 con
# su marca). Arranca sola: HSPWIFI /AUTO con su registro, PRUEBA.BAT la
# primera vez (redes, conectar con WIFI.TXT, CONFRED, PING, DESCARGAR, que
# falla sin Internet, y WIFI REGISTRO) y el escritorio en 800x600. Después se
# sale a la línea de órdenes y se comprueba el teclado español (ñ, \, @). La
# segunda vez ya no repite la prueba.
#   tests/run_prueba_380xd_wifi_tests.sh [carpeta de mkprueba_380xd_wifi.sh]
set -u
cd "$(dirname "$0")/.."
B=${B:-build}
D=${1:-$B/prueba-380xd-wifi}
[ -f "$D/hispa486-380xd-wifi.img" ] || tools/mkprueba_380xd_wifi.sh "$D" > /dev/null || { echo "  FAIL mkprueba_380xd_wifi.sh"; exit 1; }
make -s B=$B $B/HSPWHERM.BIN > /dev/null
T=$(mktemp -d)
trap '[ -n "${GUARDAR:-}" ] && cp $T/*.txt "$GUARDAR"/ 2>/dev/null; rm -rf "$T"' EXIT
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
cp --sparse=always "$D/hispa486-380xd-wifi.img" $T/cf.img
OFF=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 0x1C6)[0]*512)' $T/cf.img)
P=$T/cf.img@@$OFF
echo "== La prueba del Wi-Fi del ThinkPad 380XD (Hispa486-3), en QEMU =="
mtype -i $P ::CONFIG.SYS | tr -d '\r' > $T/config.sys
mtype -i $P ::AUTOEXEC.BAT | tr -d '\r' > $T/autoexec.bat
mtype -i $P ::WIFI.TXT | tr -d '\r' > $T/wifi.txt
check $T/config.sys 'HISPADOS\HSPPCM.SYS'
if [ $(stat -c %s $T/config.sys) -le 4000 ]; then ok "CONFIG.SYS cabe en los 4 KB que lee el núcleo"; else ko "CONFIG.SYS de $(stat -c %s $T/config.sys)"; fi
check $T/autoexec.bat 'HSPWIFI /AUTO /REG:%ARRANQUE%\PRUEBA\WIFI.LOG'
check $T/autoexec.bat 'IF NOT EXIST %ARRANQUE%\PRUEBA\HECHA.TXT CALL %ARRANQUE%\PRUEBA\PRUEBA.BAT'
check $T/autoexec.bat 'HISPADOS\VENTANAS /800'
check $T/autoexec.bat 'TECLADO'
check $T/wifi.txt 'RED=HispaWEP'
check $T/wifi.txt 'Escriba aquí, en el PC, el nombre de la red'
# la tarjeta, el modelo; la red, la WEP de 64 bits del modelo
mcopy -o -i $P $B/HSPWHERM.BIN ::HISPADOS/HSPWIFI.BIN
mtype -i $P ::HISPADOS/RED.INI > $T/RED.INI 2>/dev/null
printf 'HAYWIFI=SI\r\n' >> $T/RED.INI
mcopy -o -i $P $T/RED.INI ::HISPADOS/RED.INI
sed -e 's/^RED=.*/RED=CasaWEP64/' -e 's/^CLAVE=.*/CLAVE=6869737061/' $T/wifi.txt | { printf '\xef\xbb\xbf'; sed 's/$/\r/'; } > $T/WIFI.TXT
mcopy -o -i $P $T/WIFI.TXT ::WIFI.TXT
arranca() {   # $1 = número; lo demás, lo que hace mientras
  N=$1; shift
  rm -f $T/mon $T/l$N
  setsid timeout 900 qemu-system-i386 -vga std -display none -serial file:$T/l$N -monitor unix:$T/mon,server,nowait \
    -parallel none -m 32 -no-reboot -drive file=$T/cf.img,format=raw,if=ide,index=0 -boot c -nic none > /dev/null 2>&1 &
  QP=$!
  sleep 2
  "$@"
  mon quit 1
  wait $QP 2>/dev/null
  txt $T/l$N
}
primera() {
  espera 'PRUEBA DEL WI-FI DEL THINKPAD 380XD' 240 || return
  espera 'PRUEBA ACABADA' 400
  sleep 40
  salir
  sleep 3
  # el teclado español en la línea de órdenes: ñ (la tecla de la Ñ), \ (AltGr+º) y @ (AltGr+2)
  tecla e c h o spc x semicolon alt_r-grave_accent alt_r-2 x ret
  sleep 2
}
arranca 1 primera
check $T/l1.txt "HSPWIFI 0.1: controlador Wi-Fi de Hispa-486"
check $T/l1.txt "Tarjeta Wi-Fi Lucent WaveLAN (Hermes), MAC 00:02:2D:09:52:D7"
check $T/l1.txt "PRUEBA DEL WI-FI DEL THINKPAD 380XD (Hispa486-3)"
check $T/l1.txt "CasaWEP64"
check $T/l1.txt "Conectado a «CasaWEP64» (señal -55 dBm)."
check $T/l1.txt "6/6 Descarga y registro: hechos."
check $T/l1.txt "PRUEBA ACABADA."
check $T/l1.txt "Hispa Ventanas ha terminado."
check $T/l1.txt "xñ\\@x"
mtype -i $P ::PRUEBA/INFORME.TXT 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 -c > $T/informe.txt
cp $T/informe.txt "$D/qemu-INFORME.TXT" 2>/dev/null
check $T/informe.txt "== 1. PC Card (PCMCIA) =="
check $T/informe.txt "RED=CasaWEP64"
check $T/informe.txt "  2  CasaWEP64                          6  ████ -55 dBm  WEP o WPA (no se sabe)"
check $T/informe.txt "Wi-Fi: conectado a «CasaWEP64» (canal 6, señal -55 dBm"
check $T/informe.txt "Dirección IP  . . . . : 192.168.88.50"
check $T/informe.txt "Registro guardado en"
check $T/informe.txt "== Fin =="
for f in HECHA.TXT WIFI.LOG WIFI2.LOG CONECTA.TXT DESCARGA.TXT; do   # (PCMCIA.TXT no: QEMU no tiene PCMCIA)
  if mdir -i $P ::PRUEBA/$f > /dev/null 2>&1; then ok "\\PRUEBA\\$f"; else ko "falta \\PRUEBA\\$f"; fi
done
mtype -i $P ::PRUEBA/WIFI.LOG 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/wifilog.txt
mtype -i $P ::PRUEBA/WIFI2.LOG 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/wifi2.txt
check $T/wifilog.txt "HSPWIFI paso:"
check $T/wifilog.txt "Hermes: FIRMWARE Lucent/Agere 7.52"
check $T/wifilog.txt "Hermes: red «CasaWEP64», canal 6, señal -55 dBm"
check $T/wifilog.txt "Hermes: conectado a «CasaWEP64»"
check $T/wifi2.txt "HERMES: E/S 0100h, firmware de estación 7.52"
segunda() { sleep 60; salir; sleep 3; }
arranca 2 segunda
if grep -qF "PRUEBA DEL WI-FI DEL THINKPAD" $T/l2.txt; then ko "la segunda vez la repite"; else ok "la segunda vez no la repite"; fi
check $T/l2.txt "Hispa Ventanas ha terminado."
[ $fail = 0 ] && echo "BIEN" || echo "MAL"
exit $fail
