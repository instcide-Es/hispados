#!/bin/bash
# Prueba de la imagen USB: arranque desde una memoria USB (xHCI) con un disco
# duro vacío, INSTALL, y arranque posterior solo desde el disco duro. También
# comprueba que INSTALL no toca un disco ya instalado si se contesta que no.
# USB image test: boot from USB, install to the hard disk, boot from the disk.
set -u
cd "$(dirname "$0")/.."
. tests/tools/serie.sh
USBIMG=${1:-build/hispados-usb.img}
T=$(mktemp -d)
cp "$USBIMG" $T/usb.img
# (el menú de arranque de CONFIG.SYS, sin espera: opción «Normal»)
tests/tools/sinmenu.sh $T/usb.img || exit 1
dd if=/dev/zero of=$T/hdd.img bs=1M count=64 status=none
USBDEV="-device qemu-xhci,id=xhci -drive if=none,id=usbd,format=raw,file=$T/usb.img -device usb-storage,bus=xhci.0,drive=usbd,bootindex=0"
# maquina REGISTRO "opciones de QEMU" órdenes...: sin esperas fijas, cada orden
# (o respuesta) se escribe cuando la anterior ha vuelto al indicador de órdenes
# o hay una pregunta esperando, y QEMU se cierra al acabar la última
# (tests/tools/serie.sh). Antes eran «sleep» fijos y un tiempo límite justo
# (20 s en el tercer arranque): con el equipo cargado se cortaba antes de
# llegar a la pregunta de INSTALL.
maquina() {
  local log=$1 opts=$2; shift 2
  rm -f $T/entrada; mkfifo $T/entrada
  : > $log
  timeout 900 qemu-system-i386 -display none -serial stdio -monitor none $opts -no-reboot \
      < $T/entrada > $log 2>&1 &
  local qp=$!
  exec 9> $T/entrada
  serie_ordenes $log 300 8 "$@"
  exec 9>&-
  kill $qp 2>/dev/null; wait $qp 2>/dev/null
}
HDD="-drive if=none,id=hd,format=raw,file=$T/hdd.img -device ide-hd,drive=hd,bootindex=1"
# 1) arrancar desde USB e instalar: crear la partición con todo el disco (S),
#    darle formato e instalar (S)
maquina $T/log1 "$USBDEV $HDD" "VER" "DIR" "INSTALL" "S" "S" "DIR D:\\"
# 2) arrancar solo desde el disco duro
maquina $T/log2 "-drive file=$T/hdd.img,format=raw,if=ide -boot c" "VER" "DIR" "INSTALL"
# 3) volver a arrancar desde USB: el disco ya tiene Hispa-DOS. INSTALL ofrece
#    [A] actualizar, [N] instalación nueva o [C] cancelar: se pide la nueva (N)
#    y, cuando avisa de que se borrará todo, se contesta que no (N): no se toca
cp $T/hdd.img $T/hdd_antes.img
maquina $T/log3 "$USBDEV $HDD" "INSTALL" "N" "N"
for i in 1 2 3; do tr -d '\r' < $T/log$i | iconv -f CP437 -t UTF-8 > $T/l$i.txt; done
fail=0
check() {
  if grep -qF -- "$2" "$1"; then echo "  OK   $2"; else echo "  FAIL $2"; fail=1; fi
}
echo "== Hispa-DOS USB image tests =="
check $T/l1.txt "Hispa-DOS 0.9.23 - núcleo compatible con MS-DOS 6.22"
check $T/l1.txt "HSPXMS 0.1: gestor XMS 3.0"
check $T/l1.txt "Bienvenido a Hispa-DOS"
check $T/l1.txt " El volumen de la unidad C es HISPADOS"
check $T/l1.txt "El disco duro no tiene particiones."
check $T/l1.txt "Partición DOS primaria creada."
check $T/l1.txt "Sistema transferido"
check $T/l1.txt "Hispa-DOS esta instalado."
check $T/l1.txt " Directorio de D:\\"
echo "-- arranque desde el disco duro --"
check $T/l2.txt "Hispa-DOS 0.9.23 - núcleo compatible con MS-DOS 6.22"
check $T/l2.txt "Bienvenido a Hispa-DOS"
check $T/l2.txt " Directorio de C:\\"
check $T/l2.txt "HISPADOS"
echo "-- INSTALL con el disco ya ocupado --"
check $T/l3.txt "Unidad para Hispa-DOS: D: (disco 2, partición 1"
check $T/l3.txt "No se ha instalado nada."
if cmp -s $T/hdd.img $T/hdd_antes.img; then echo "  OK   el disco duro no ha cambiado"; else echo "  FAIL el disco duro ha cambiado"; fail=1; fi
P=$(mktemp --suffix=.img)
dd if=$T/hdd.img of=$P bs=512 skip=63 status=none
if fsck.fat -n $P > $T/fsck 2>&1; then echo "  OK   fsck.fat del disco instalado"; else echo "  FAIL fsck.fat"; cat $T/fsck; fail=1; fi
if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then for i in 1 2 3; do echo "--- arranque $i ---"; cat $T/l$i.txt; done; fi
rm -rf $T $P
exit $fail
