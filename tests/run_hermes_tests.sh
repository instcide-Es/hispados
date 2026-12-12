#!/bin/bash
# Pruebas de la Wi-Fi de PC Card con el chip Hermes I (Lucent WaveLAN/IEEE,
# ORiNOCO Silver/Gold, PC24E-H-ET; docs/WIFI.md, «Lucent WaveLAN (Hermes)»).
# Sin la tarjeta:
#  1. build/hermes_prueba (anfitrión): el controlador (wifi/nucleo/
#     radio_hermes.c) contra el modelo del Hermes (tests/wifi/hermes_modelo.c),
#     con un firmware 7.52 (búsqueda de Lucent) y un 9.48 (extendida).
#  2. tests/pcmcia/wl_sim.py (KVM): HSPPCM prepara la tarjeta (CIS, COR, 64
#     puertos, sin IRQ), PCMCIA la enseña, HSPRED no la toma, HSPWIFI /AUTO
#     la ve; con la CF de arranque que deja la BIOS del 380XD.
#  3. QEMU, HSPWIFI con el núcleo de pruebas HSPWHERM.BIN (el de verdad con el
#     modelo dentro, en 100h): WIFI REDES, WEP de 64 y 128 bits (clave por
#     argumento, preguntada y de un archivo con /F:), la clave mala, la WPA2
#     que no puede, CONFRED (DHCP), PING, RED.INI (WIFIWEP=), /AUTO, el
#     registro (WIFI.LOG) y /U.
# Wi-Fi Hermes tests without the hardware.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
B=build
make -s $B/hermes_prueba $B/HSPWHERM.BIN $B/HSPWIFI.COM $B/WIFI.COM $B/HSPPCM.SYS $B/PCMCIA.COM $B/HSPRED.COM > /dev/null || exit 1
for f in CONFRED.COM PING.COM; do [ -f $B/$f ] || { echo "falta $B/$f (make)"; exit 1; }; done
T=$(mktemp -d)
trap '[ -n "${GUARDAR:-}" ] && cp $T/*.txt "$GUARDAR"/ 2>/dev/null; rm -rf $T' EXIT
fail=0
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() { if grep -qF -- "$2" $T/$1.txt; then ok "$2"; else ko "$2"; fi; }
checkn() { if grep -qF -- "$2" $T/$1.txt; then ko "(no debía salir) $2"; else ok "sin «$2»"; fi; }

echo "== Hermes: el controlador contra el modelo de la tarjeta (anfitrión) =="
if $B/hermes_prueba > $T/host.txt 2>&1 && grep -q ", 0 fallos" $T/host.txt; then ok "$(tail -1 $T/host.txt)"; else ko "hermes_prueba"; grep -E 'MAL|QUEJA' $T/host.txt | head -20; fi

echo "== Hermes: HSPPCM, PCMCIA, HSPRED y HSPWIFI /AUTO con la tarjeta simulada (KVM) =="
if [ -r /dev/kvm ] && [ -w /dev/kvm ]; then
  if timeout 600 python3 -I tests/pcmcia/wl_sim.py $B/HSPPCM.SYS $B/PCMCIA.COM $B/HSPRED.COM $B/HSPWIFI.COM > $T/wl.txt 2>&1 \
     && tail -n 1 $T/wl.txt | grep -q '^BIEN'; then
    grep -c '^  ok ' $T/wl.txt | sed 's/^/  OK   wl_sim: /; s/$/ comprobaciones/'
  else
    grep -E 'MAL|Error|Traceback' $T/wl.txt | head -20; ko "wl_sim"
  fi
else
  echo "  (sin /dev/kvm: se salta)"
fi

echo "== Hermes en QEMU: HSPWIFI con el núcleo de pruebas (HSPWHERM.BIN) =="
cp "$IMG" $T/q.img
for f in HISPA.WAV VENTANAS.COM AUDICION.COM HSPSND.COM EQUIPO.COM CONFIG.HVP HSPUSB.SYS HSPDPMI.COM; do
  mdel -i $T/q.img ::HISPADOS/$f 2>/dev/null
done
mdeltree -i $T/q.img ::HISPADOS/PROGS ::HISPADOS/JUEGOS 2>/dev/null
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDOS=HIGH\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/q.img $T/CONFIG.SYS ::CONFIG.SYS
cp $B/HSPWHERM.BIN $T/HSPWIFI.BIN
mcopy -o -i $T/q.img $B/HSPWIFI.COM $B/WIFI.COM $T/HSPWIFI.BIN ::HISPADOS/
mtype -i $T/q.img ::HISPADOS/RED.INI > $T/RED.INI 2>/dev/null
printf 'HAYWIFI=SI\r\n' >> $T/RED.INI
mcopy -o -i $T/q.img $T/RED.INI ::HISPADOS/RED.INI
# el archivo de la red, como lo guarda el Bloc de notas (UTF-8 con su marca)
printf '\xef\xbb\xbfRED=CasaWEP64\r\nCLAVE=hispa\r\n' > $T/WIFI.TXT
mcopy -o -i $T/q.img $T/WIFI.TXT ::WIFI.TXT
{ sleep 7
  for c in '14|HSPWIFI /REG:A:\WIFI.LOG' '6|WIFI REDES' '3|WIFI' \
           '12|WIFI CONECTAR "Vecino WPA2" hispa' \
           '8|WIFI CONECTAR CasaWEP64 malas' '2|WIFI' \
           '3|WIFI CONECTAR CasaWEP64 1234' \
           '8|WIFI CONECTAR CasaWEP128 12345678901234567890123456' '3|WIFI' \
           '7|CONFRED' '7|PING 192.168.88.1 /N:3' '3|TYPE A:\HISPADOS\RED.INI' \
           '2|WIFI DESCONECTAR' '7|WIFI /AUTO' '5|PING 192.168.88.1 /N:2' \
           '3|WIFI CONECTAR 2' '8|hispa' '2|WIFI' \
           '8|WIFI CONECTAR /F:A:\WIFI.TXT' '3|TYPE A:\HISPADOS\RED.INI' \
           '3|WIFI CONECTAR /F:A:\NOESTA.TXT' \
           '3|WIFI REGISTRO A:\W.LOG' '3|HSPWIFI /U' '2|ECHO fin-de-la-prueba'; do
    printf '%s\r' "${c#*|}"; sleep "${c%%|*}"; done
} | timeout 240 qemu-system-i386 -display none -serial stdio -monitor none -parallel none \
      -m 32 -drive file=$T/q.img,format=raw,if=floppy -boot a -no-reboot > $T/q.raw 2>&1
tr -d '\r' < $T/q.raw | iconv -f CP437 -t UTF-8 -c > $T/q.txt
check q "HSPWIFI 0.1: controlador Wi-Fi de Hispa-486"
check q "Tarjeta Wi-Fi Lucent WaveLAN (Hermes), MAC 00:02:2D:09:52:D7, controlador de paquetes en INT 60h"
check q "  Tarjeta . . . . . . . : Wi-Fi Lucent WaveLAN (Hermes) (INT 60h)"
check q "  1  Biblioteca                         1  ████ -48 dBm  abierta"
check q "  2  CasaWEP64                          6  ████ -55 dBm  WEP o WPA (no se sabe)"
check q "  4  Vecino WPA2                        3  ██░░ -70 dBm  WEP o WPA (no se sabe)"
check q "Esta tarjeta (Lucent WaveLAN/ORiNOCO, chip Hermes I) solo puede con redes"
check q "Si esa red usa WPA o WPA2 (casi todos los routers de hoy), esta tarjeta"
check q "  Atención: llegan tramas que la tarjeta no puede descifrar: la clave WEP no"
check q "Una clave WEP tiene 5 o 13 letras (o 10 o 26 cifras hexadecimales: 0-9 y A-F)."
check q "Conectado a «CasaWEP128» (señal -60 dBm)."
check q "Wi-Fi: conectado a «CasaWEP128» (canal 11, señal -60 dBm"
check q ", WEP)"
check q "  Dirección IP  . . . . : 192.168.88.50"
n=$(grep -c "Respuesta desde 192.168.88.1: octetos=32" $T/q.txt)
if [ "$n" -eq 5 ]; then ok "PING: 5 respuestas (3 y, tras /AUTO, 2)"; else ko "PING: $n respuestas (tenían que ser 5)"; fi
check q "WIFIWEP=12345678901234567890123456"
check q "La red pide una clave WEP: 5 o 13 letras, o 10 o 26 cifras hexadecimales."
check q "Contraseña de la red: *****"
checkn q "Contraseña de la red: hispa"
check q "Conectado a «CasaWEP64» (señal -55 dBm)."
check q "WIFIWEP=6869737061"
check q "No se puede leer el archivo A:\\NOESTA.TXT"
check q "Registro guardado en A:\\W.LOG"
check q "HSPWIFI descargado."
check q "fin-de-la-prueba"
rm -f $T/w.log $T/w0.log; mcopy -i $T/q.img ::W.LOG $T/w.log 2>/dev/null; mcopy -i $T/q.img ::WIFI.LOG $T/w0.log 2>/dev/null
cat $T/w0.log $T/w.log 2>/dev/null | iconv -f CP437 -t UTF-8 -c > $T/wlog.txt
check wlog "DE PRUEBAS: la Lucent WaveLAN (Hermes, firmware 7.52) es un modelo"
check wlog "Se usa la radio de las Lucent WaveLAN/ORiNOCO de PC Card (Hermes; abierta y WEP)"
check wlog "Hermes: FIRMWARE Lucent/Agere 7.52"
check wlog "Hermes: MAC 00:02:2D:09:52:D7"
check wlog "Hermes: WPA y WPA2: NO"
check wlog "Hermes: red «CasaWEP128», canal 11, señal -60 dBm"
check wlog "Hermes: conectado a «CasaWEP128»"
check wlog "HERMES: E/S 0100h, firmware de estación 7.52"
checkn wlog "QUEJA"
[ $fail = 0 ] && echo "Hermes: BIEN" || echo "Hermes: MAL"
exit $fail
