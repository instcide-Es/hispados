#!/bin/bash
# HSPACPI con Windows 386 mejorado en marcha (modo V86): el residente entra
# en modo protegido por su cuenta (lgdt, lidt, mov cr0) para llamar a su
# núcleo; dentro de la máquina virtual de Windows eso es un fallo de
# protección. Con HSPEMM (NOEMS) y WINSIM.COM, que hace de Windows en dos
# veces (A: apaga el modo V86 como antes de arrancar Windows y se carga
# HSPACPI en modo real; B: lo enciende, como con Windows corriendo):
#   - con el modo V86 encendido, HSPACPI /E (INT 2Fh DB01h) y los tics del
#     reloj no entran (el núcleo contesta -98) y el equipo sigue;
#   - al apagarlo otra vez («salir de Windows») vuelve a leer la batería
#     (no se ha dado por muerto): 85 % -> 60 %.
# QEMU con la batería de mentira de tests/acpi/bateria-qemu.aml.
# HSPACPI under V86 mode (WINSIM.COM).
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
B=build
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
for f in HSPACPI.COM HSPACPI.BIN CMOSW.COM; do
  [ -f $B/$f ] || { echo "falta $B/$f (make $B/$f)"; exit 1; }
done
nasm -f bin -o $T/WINSIM.COM tests/progs/winsim.asm || exit 1
cp "$IMG" $T/f.img
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS NOEMS\r\nFILES=30\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
# (sitio en el disquete, como en run_acpi_tests.sh)
mdel -i $T/f.img ::HISPADOS/JUEGOS/SMS/BUZO.SMS ::HISPADOS/INSTALAR.COM ::HISPADOS/PARTIR.COM ::HISPADOS/FORMATEA.COM 2>/dev/null
mcopy -o -i $T/f.img $B/HSPACPI.COM $B/HSPACPI.BIN $B/CMOSW.COM $T/WINSIM.COM ::HISPADOS/
send() { printf '%s\r' "$1"; sleep "${2:-1.5}"; }
{ sleep 7
  send "A:\\HISPADOS\\CMOSW 60 55" 1
  send "A:\\HISPADOS\\CMOSW 61 02" 1
  send "A:\\HISPADOS\\WINSIM A" 2
  send "A:\\HISPADOS\\HSPACPI /CADA:2" 8
  send "A:\\HISPADOS\\WINSIM B" 2
  send "ECHO con-v86" 1
  send "A:\\HISPADOS\\HSPACPI /E" 5
  send "A:\\HISPADOS\\CMOSW 60 3C" 6
  send "ECHO tras-tics-en-v86" 1
  send "A:\\HISPADOS\\HSPACPI /U" 3
  send "ECHO tras-u-en-v86" 1
  send "A:\\HISPADOS\\WINSIM A" 2
  send "ECHO sin-v86" 5
  send "A:\\HISPADOS\\HSPACPI /E" 5
  send "A:\\HISPADOS\\HSPACPI /U" 3
  send "ECHO fin-de-la-prueba" 2
} | timeout 90 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
      -acpitable file=tests/acpi/bateria-qemu.aml \
      -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot > $T/raw 2>&1
tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 -c > $T/log.txt
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() { if grep -qF -- "$1" $T/log.txt; then ok "$1"; else ko "$1"; fi; }
checkn() { if grep -qF -- "$1" $T/log.txt; then ko "(no debía salir) $1"; else ok "sin \"$1\""; fi; }
echo "== HSPACPI con el modo V86 encendido después de cargarse (Windows) =="
check "WINSIM A: modo real"
check "HSPACPI 0.1: la batería del portátil por ACPI"
check "WINSIM B: modo V86"
check "tras-tics-en-v86"
check "sin-v86"
# tras «salir de Windows» sigue leyendo: el 60 % puesto con el modo V86
if sed -n '/sin-v86/,$p' $T/log.txt | grep -qF "Batería: 60 %"; then ok "al salir de Windows vuelve a leer (60 %)"; else ko "al salir de Windows vuelve a leer (60 %)"; fi
# (0.8.30, [A] de Claude 1) /U con Windows en marcha: no se descarga
if sed -n '/tras-tics-en-v86/,/tras-u-en-v86/p' $T/log.txt | grep -qF "No se puede descargar con Windows en marcha"; then ok "/U con Windows en marcha: no se descarga, y lo dice"; else ko "/U con Windows en marcha: no se descarga, y lo dice"; fi
if sed -n '/sin-v86/,$p' $T/log.txt | grep -qF "HSPACPI descargado."; then ok "al salir de Windows, /U sí descarga"; else ko "HSPACPI descargado."; fi
check "fin-de-la-prueba"
checkn "quiere pasar a modo protegido"
checkn "WINSIM: FALLO"
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then sed -n '/Ejecutando/,$p' $T/log.txt; fi
exit $fail
