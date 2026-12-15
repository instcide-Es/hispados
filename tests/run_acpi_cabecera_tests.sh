#!/bin/bash
# HSPACPI: los topes de la cabecera de HSPACPI.BIN. El núcleo corre con
# segmentos de 4 GB y al empezar pone a cero sus datos hasta «memoria»
# (+12) y escribe su IDT en +20: un archivo dañado que dijera más memoria
# que el bloque, o la pila o la IDT fuera de ella, escribiría sobre la
# memoria XMS de otros. Con tres archivos dañados (memoria de 4 MB, pila de
# 4 MB, IDT en 4 MB) HSPACPI dice que el archivo no vale y no se carga; con
# el bueno, se carga (QEMU, batería de bateria-qemu.aml).
# HSPACPI.BIN header bounds.
set -u
cd "$(dirname "$0")/.."
IMG=${1:-build/hispados.img}
B=build
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail=0
for f in HSPACPI.COM HSPACPI.BIN; do
  [ -f $B/$f ] || { echo "falta $B/$f (make $B/$f)"; exit 1; }
done
# daña OFFSET VALOR -> $T/<nombre>.BIN
dana() {
  cp $B/HSPACPI.BIN $T/$1.BIN
  python3 -c "import struct,sys; f=open(sys.argv[1],'r+b'); f.seek(int(sys.argv[2])); f.write(struct.pack('<I', int(sys.argv[3],0)))" $T/$1.BIN $2 $3
}
dana mem 12 0x400000
dana pila 16 0x400000
dana idt 20 0x400000
cp $B/HSPACPI.BIN $T/bueno.BIN
corre() {   # corre NOMBRE
  cp "$IMG" $T/$1.img
  printf 'DEVICE=A:\\HISPADOS\\HSPXMS.SYS\r\nFILES=30\r\n' > $T/$1.cfg
  mcopy -o -i $T/$1.img $T/$1.cfg ::CONFIG.SYS
  mdel -i $T/$1.img ::HISPADOS/JUEGOS/SMS/BUZO.SMS ::HISPADOS/INSTALAR.COM ::HISPADOS/PARTIR.COM ::HISPADOS/FORMATEA.COM 2>/dev/null
  mcopy -o -i $T/$1.img $B/HSPACPI.COM ::HISPADOS/
  mcopy -o -i $T/$1.img $T/$1.BIN ::HISPADOS/HSPACPI.BIN
  { sleep 7; printf 'A:\\HISPADOS\\HSPACPI\r'; sleep 8; printf 'A:\\HISPADOS\\HSPACPI /E\r'; sleep 3; printf 'ECHO fin-de-la-prueba\r'; sleep 2; } |
    timeout 40 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 -net none \
      -acpitable file=tests/acpi/bateria-qemu.aml \
      -drive file=$T/$1.img,format=raw,if=floppy -boot a -no-reboot > $T/$1.raw 2>&1
  tr -d '\r' < $T/$1.raw | iconv -f CP437 -t UTF-8 -c > $T/$1.txt
}
corre mem & corre pila & corre idt & wait
corre bueno
ok() { echo "  OK   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
echo "== HSPACPI: los topes de la cabecera de HSPACPI.BIN =="
for n in mem pila idt; do
  if grep -qF "El archivo HSPACPI.BIN no vale" $T/$n.txt && grep -qF "HSPACPI no está cargado." $T/$n.txt && grep -qF "fin-de-la-prueba" $T/$n.txt; then
    ok "$n fuera del bloque: no vale, no se carga y el equipo sigue"
  else ko "$n fuera del bloque: no vale, no se carga y el equipo sigue"; fi
done
if grep -qF "Batería: " $T/bueno.txt && ! grep -qF "no vale" $T/bueno.txt; then ok "el bueno se carga y lee la batería"; else ko "el bueno se carga y lee la batería"; fi
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for n in mem pila idt bueno; do echo "---- $n"; sed -n '/Ejecutando/,$p' $T/$n.txt; done; fi
exit $fail
