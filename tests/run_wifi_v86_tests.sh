#!/bin/bash
# HSPWIFI con Windows 386 mejorado en marcha (modo V86): como HSPACPI (ver
# tests/run_acpi_v86_tests.sh), su residente entra en modo protegido por su
# cuenta para llamar a su núcleo, desde el reloj, el teclado y el packet
# driver. Con HSPEMM (NOEMS), WINSIM.COM y la radio simulada (/SIMULA):
#   - con el modo V86 encendido, WIFI REDES y los tics no entran (el núcleo
#     contesta -98; WIFI lo dice en vez de tomarlo por un número de redes) y
#     el equipo sigue;
#   - al apagarlo otra vez («salir de Windows») WIFI REDES vuelve a ir.
# HSPWIFI under V86 mode (WINSIM.COM).
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
B=build
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
for f in HSPWIFI.COM WIFI.COM HSPWIFI.BIN BCM43XX.FW BCM43XXH.FW; do
  [ -f $B/$f ] || { echo "falta $B/$f (make)"; exit 1; }
done
nasm -f bin -o $T/WINSIM.COM tests/progs/winsim.asm || exit 1
cp "$IMG" $T/f.img
# sitio para el núcleo y el microcódigo (como en run_wifi_tests.sh)
for f in HISPA.WAV VENTANAS.COM AUDICION.COM HSPSND.COM EQUIPO.COM CONFIG.HVP HSPUSB.SYS HSPDPMI.COM; do
  mdel -i $T/f.img ::HISPADOS/$f 2>/dev/null
done
mdeltree -i $T/f.img ::HISPADOS/PROGS ::HISPADOS/JUEGOS 2>/dev/null
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS NOEMS\r\nFILES=30\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
mcopy -o -i $T/f.img $B/HSPWIFI.COM $B/WIFI.COM $B/HSPWIFI.BIN $B/BCM43XX.FW $B/BCM43XXH.FW $T/WINSIM.COM ::HISPADOS/
send() { printf '%s\r' "$1"; sleep "${2:-1.5}"; }
{ sleep 7
  send "A:\\HISPADOS\\WINSIM A" 2
  send "HSPWIFI /SIMULA" 7
  send "ECHO con-radio" 1
  send "A:\\HISPADOS\\WINSIM B" 2
  send "WIFI REDES" 5
  send "ECHO tras-tics-en-v86" 4
  send "HSPWIFI /U" 3
  send "ECHO tras-u-en-v86" 1
  send "A:\\HISPADOS\\WINSIM A" 2
  send "ECHO sin-v86" 2
  send "WIFI REDES" 6
  send "HSPWIFI /U" 3
  send "ECHO fin-de-la-prueba" 2
} | timeout 90 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 64 -net none \
      -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot > $T/raw 2>&1
tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 -c > $T/log.txt
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() { if grep -qF -- "$1" $T/log.txt; then ok "$1"; else ko "$1"; fi; }
checkn() { if grep -qF -- "$1" $T/log.txt; then ko "(no debía salir) $1"; else ok "sin \"$1\""; fi; }
echo "== HSPWIFI con el modo V86 encendido después de cargarse (Windows) =="
check "WINSIM A: modo real"
check "Tarjeta Wi-Fi simulado (pruebas)"
check "WINSIM B: modo V86"
check "El Wi-Fi no funciona con Windows en marcha: salga de Windows y vuelva a probar."
check "tras-tics-en-v86"
check "sin-v86"
if sed -n '/sin-v86/,$p' $T/log.txt | grep -qF "HispaPrueba"; then ok "al salir de Windows WIFI REDES vuelve a ir"; else ko "al salir de Windows WIFI REDES vuelve a ir"; fi
# (0.8.30, [A] de Claude 1) /U con Windows en marcha: no se descarga (antes decía «descargado» sin parar la radio)
if sed -n '/tras-tics-en-v86/,/tras-u-en-v86/p' $T/log.txt | grep -qF "No se puede descargar con Windows en marcha"; then ok "/U con Windows en marcha: no se descarga, y lo dice"; else ko "/U con Windows en marcha: no se descarga, y lo dice"; fi
if sed -n '/sin-v86/,$p' $T/log.txt | grep -qF "HSPWIFI descargado."; then ok "al salir de Windows, /U sí descarga"; else ko "al salir de Windows, /U sí descarga"; fi
check "fin-de-la-prueba"
checkn "quiere pasar a modo protegido"
checkn "WINSIM: FALLO"
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then sed -n '/Ejecutando/,$p' $T/log.txt; fi
exit $fail
