#!/bin/bash
# HSPRED con la e1000 (registros en memoria, modo «irreal») y Windows 386
# mejorado en marcha (modo V86): como HSPACPI y HSPWIFI (ver
# tests/run_acpi_v86_tests.sh), se carga en modo real y luego llegan el
# controlador de paquetes y la IRQ con el modo V86, donde no hay modo
# «irreal» (lgdt y mov cr0 dan un fallo de protección). Con HSPEMM (NOEMS),
# WINSIM.COM y la e1000 de QEMU en su red de usuario:
#   - en modo real, CONFRED y PING 10.0.2.2 van;
#   - con el modo V86 encendido, PING no tiene respuesta (la tarjeta no se
#     alcanza: se lee como si no estuviera) y el equipo sigue;
#   - al apagarlo otra vez («salir de Windows») PING vuelve a ir.
# HSPRED (e1000, MMIO) under V86 mode (WINSIM.COM).
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
nasm -f bin -o $T/WINSIM.COM tests/progs/winsim.asm || exit 1
cp "$IMG" $T/f.img
printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nDEVICE=A:\\HISPADOS\\HSPEMM.SYS NOEMS\r\nFILES=30\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/f.img $T/CONFIG.SYS ::CONFIG.SYS
mcopy -o -i $T/f.img $T/WINSIM.COM ::HISPADOS/
send() { printf '%s\r' "$1"; sleep "${2:-1.5}"; }
{ sleep 7
  send "A:\\HISPADOS\\WINSIM A" 2
  send "HSPRED" 4
  send "CONFRED" 5
  send "PING 10.0.2.2 /N:1" 4
  send "ECHO =real=" 1
  send "A:\\HISPADOS\\WINSIM B" 2
  send "PING 10.0.2.2 /N:2" 9
  send "ECHO tras-ping-en-v86" 1
  send "HSPRED /U" 3
  send "ECHO tras-u-en-v86" 1
  send "A:\\HISPADOS\\WINSIM A" 2
  send "ECHO sin-v86" 1
  send "PING 10.0.2.2 /N:2" 5
  send "HSPRED /U" 3
  send "ECHO fin-de-la-prueba" 2
} | timeout 90 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 \
      -netdev user,id=n0 -device e1000,netdev=n0 \
      -drive file=$T/f.img,format=raw,if=floppy -boot a -no-reboot > $T/raw 2>&1
tr -d '\r' < $T/raw | iconv -f CP437 -t UTF-8 -c > $T/log.txt
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() { if grep -qF -- "$1" $T/log.txt; then ok "$1"; else ko "$1"; fi; }
checkn() { if grep -qF -- "$1" $T/log.txt; then ko "(no debía salir) $1"; else ok "sin \"$1\""; fi; }
echo "== HSPRED (e1000) con el modo V86 encendido después de cargarse (Windows) =="
check "WINSIM A: modo real"
check "Tarjeta Intel PRO/1000"
if sed -n '1,/=real=/p' $T/log.txt | grep -qF "Respuesta desde 10.0.2.2"; then ok "en modo real, PING contesta"; else ko "en modo real, PING contesta"; fi
check "WINSIM B: modo V86"
check "tras-ping-en-v86"
if sed -n '/sin-v86/,$p' $T/log.txt | grep -qF "Respuesta desde 10.0.2.2"; then ok "al salir de Windows PING vuelve a ir"; else ko "al salir de Windows PING vuelve a ir"; fi
# (0.8.30, [A] de Claude 1) /U con Windows en marcha: no se descarga (la e1000 seguía recibiendo y sus búferes se soltaban)
if sed -n '/tras-ping-en-v86/,/tras-u-en-v86/p' $T/log.txt | grep -qF "No se puede descargar con Windows en marcha"; then ok "/U con Windows en marcha: no se descarga, y lo dice"; else ko "/U con Windows en marcha: no se descarga, y lo dice"; fi
if sed -n '/sin-v86/,$p' $T/log.txt | grep -qF "HSPRED descargado."; then ok "al salir de Windows, /U sí descarga"; else ko "al salir de Windows, /U sí descarga"; fi
check "fin-de-la-prueba"
checkn "quiere pasar a modo protegido"
checkn "WINSIM: FALLO"
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then sed -n '/Ejecutando/,$p' $T/log.txt; fi
exit $fail
