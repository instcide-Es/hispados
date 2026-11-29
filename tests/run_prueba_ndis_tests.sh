#!/bin/bash
# La memoria USB de prueba del NDIS 2 de Realtek (tools/mkprueba_ndis.sh), en
# QEMU, arrancando de USB (xHCI) con un disco duro dentro (la memoria es la
# X:, como en el Toshiba). QEMU no imita la RTL8136 y RTEND.DOS no se reparte,
# así que aquí:
#  1. Sin RTEND.DOS (como sale del zip): la opción «Red NDIS 2» (por omisión)
#     carga HSPPMAN de la memoria, el núcleo dice que falta \RED\RTEND.DOS y
#     el AUTOEXEC lo pone en un recuadro; \RED\PRUEBA lo apunta en NDIS.LOG.
#  2. Con un «RTEND.DOS» que no es un MAC (HSPTEST.SYS, nuestro): HSPPMAN ha
#     leído \RED\PROTOCOL.INI (PMPRUEBA ve PROTMAN$, RTL_NIF y BINDINGS) y
#     HSPNDIS /P, sin MAC, falla limpio y PRUEBA.BAT sigue hasta el final.
#  3. «Red propia HSPRED» con una RTL8139: CONFRED, PING y DESCARGAR, todo en
#     NDIS.LOG (lo de la red de QEMU).
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
cd "$(dirname "$0")/.."
B=build
U=${USBNDIS:-$B/prueba-ndis-tmp/hispados-usb-ndis-toshiba.img}
echo "== Memoria de prueba NDIS 2 (Toshiba NB250) =="
for f in "$U" $B/HSPTEST.SYS $B/PMPRUEBA.COM; do
  [ -f "$f" ] || { echo "  FAIL falta $f (make usb build/PMPRUEBA.COM; tools/mkprueba_ndis.sh)"; exit 1; }
done
export MTOOLS_SKIP_CHECK=1
PASS=0; FAIL=0
ok() { echo "  OK   $1"; PASS=$((PASS+1)); }
ko() { echo "  FAIL $1"; FAIL=$((FAIL+1)); }
T=$(mktemp -d); trap 'exec 3>&- 2>/dev/null; rm -rf $T' EXIT
P="$T/u.img@@1048576"
mon() { printf '%s\n' "$1" | socat - UNIX-CONNECT:$T/mon > /dev/null 2>&1; sleep "${2:-0.3}"; }
espera() {
  local n=0
  until tr -d '\r' < $T/log 2>/dev/null | grep -aq -- "$1"; do
    sleep 0.25; n=$((n + 1)); [ $n -ge $((4 * ${2:-60})) ] && return 1
  done
  return 0
}
# arranca NOMBRE "opciones" "teclas del menú": la consola en $T/NOMBRE.txt,
# NDIS.LOG de la memoria en $T/NOMBRE.log
arranca() {
  local n=$1
  : > $T/log; rm -f $T/in $T/mon; mkfifo $T/in
  truncate -s 32M $T/hd.img
  ( timeout 240 qemu-system-i386 -display none -vga std -serial stdio -monitor unix:$T/mon,server,nowait \
      -parallel none -m 64 -drive file=$T/hd.img,format=raw,if=ide \
      -device qemu-xhci,id=hc -drive if=none,id=u,format=raw,file=$T/u.img -device usb-storage,bus=hc.0,drive=u,bootindex=0 \
      $2 < $T/in > $T/log 2>&1 ) &
  QP=$!
  exec 3> $T/in
  espera 'Red propia HSPRED' 60 || ko "$n: no sale el menú"
  sleep 1
  local k; for k in $3; do mon "sendkey $k" 0.4; done
  espera '^[A-Z]:\\>' 90 || ko "$n: no llega a la línea de órdenes"
  sleep 1
}
orden() { printf '%s\r' "$1" >&3; sleep "${2:-1}"; }
cierra() {
  local n=$1
  mon quit 1; exec 3>&-; wait $QP 2>/dev/null
  tr -d '\r' < $T/log | iconv -f CP437 -t UTF-8 -c > $T/$n.txt
  mtype -i "$P" ::RED/NDIS.LOG 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 -c > $T/$n.log
}
hay() { grep -aq -- "$2" $T/$1; }

# 1. tal como sale del zip
cp --sparse=always "$U" $T/u.img
mdir -b -i "$P" ::RED | grep -qi 'RTEND' && ko "la imagen lleva RTEND.DOS" || ok "la imagen no lleva RTEND.DOS"
arranca sin "-nic none" "ret"
orden '\RED\PRUEBA'; espera 'Hecho\.' 60 || ko "sin: PRUEBA.BAT no acaba"
cierra sin
hay sin.txt 'HSPPMAN 0.1' && ok "sin RTEND.DOS: HSPPMAN.SYS se carga de la memoria" || ko "sin RTEND.DOS: HSPPMAN no se carga"
hay sin.txt 'Falta o no es válido .*RTEND.DOS' && ok "el núcleo dice que falta \\RED\\RTEND.DOS (y sigue)" || ko "el núcleo no dice que falta RTEND.DOS"
hay sin.txt 'FALTA EL ARCHIVO RTEND.DOS' && ok "el AUTOEXEC lo dice en un recuadro" || ko "el AUTOEXEC no avisa"
hay sin.txt '^X:\\>' && ok "la memoria es la X: (con disco duro) y vale igual" || ko "la línea de órdenes no es X:\\>"
hay sin.log 'opción del menú: NDIS' && hay sin.log 'FALTA RTEND.DOS' && hay sin.log '=== fin (NDIS)' && ok "NDIS.LOG: la opción, que falta RTEND.DOS y el final" || ko "NDIS.LOG mal (sin RTEND.DOS)"
hay sin.log 'EQUIPO\|PCI' && hay sin.log 'Memoria\|memoria' && ok "NDIS.LOG: EQUIPO /PCI y MEM /C" || ko "NDIS.LOG: faltan EQUIPO o MEM"

# 2. con un .DOS que no es de red (el nuestro de pruebas)
cp --sparse=always "$U" $T/u.img
mcopy -o -i "$P" $B/HSPTEST.SYS ::RED/RTEND.DOS
mcopy -o -i "$P" $B/PMPRUEBA.COM ::
arranca falso "-nic none" "ret"
orden 'PMPRUEBA' 3
orden '\RED\PRUEBA'; espera 'Hecho\.' 60 || ko "falso: PRUEBA.BAT no acaba"
cierra falso
! hay falso.txt 'FALTA EL ARCHIVO' && ok "con RTEND.DOS: sin el recuadro de que falta" || ko "con RTEND.DOS: dice que falta"
hay falso.txt 'C000 00.. PROTMAN\$' && ok "PMPRUEBA: PROTMAN\$ (HSPPMAN) en la cadena" || ko "PMPRUEBA: no ve PROTMAN\$"
hay falso.txt 'MODULO RTL_NIF' && hay falso.txt 'RTEND\$' && ok "la imagen de \\RED\\PROTOCOL.INI: RTL_NIF con DRIVERNAME=RTEND\$" || ko "la imagen: no está RTL_NIF"
hay falso.txt 'MEDIUM=_AUTO' && hay falso.txt 'BINDINGS=RTL_NIF' && ok "la imagen: MEDIUM=_AUTO y BINDINGS=RTL_NIF" || ko "la imagen: faltan MEDIUM o BINDINGS"
hay falso.log 'HSPNDIS' && hay falso.log 'no se ha podido unir' && hay falso.log '=== fin (NDIS)' && ok "sin MAC: HSPNDIS /P falla limpio, NDIS.LOG lo apunta y sigue" || ko "sin MAC: NDIS.LOG mal"

# 3. la red propia, para comparar
cp --sparse=always "$U" $T/u.img
arranca propia "-nic user,model=rtl8139" "down ret"
orden '\RED\PRUEBA'; espera 'Hecho\.' 120 || ko "propia: PRUEBA.BAT no acaba"
cierra propia
hay propia.log 'opción del menú: HSPRED' && ok "NDIS.LOG: la opción HSPRED" || ko "NDIS.LOG: no dice HSPRED"
hay propia.log 'RTL8139' && ok "NDIS.LOG: HSPRED (con /DEPURA) encuentra la tarjeta" || ko "NDIS.LOG: HSPRED no apunta la tarjeta"
hay propia.log '10\.0\.2\.15' && ok "NDIS.LOG: CONFRED, dirección por DHCP" || ko "NDIS.LOG: sin dirección"
hay propia.log 'Respuesta desde\|respuesta' && ok "NDIS.LOG: PING con respuesta" || ko "NDIS.LOG: PING sin respuesta"
hay propia.log 'VERS *TXT' && ok "NDIS.LOG: DESCARGAR deja VERS.TXT (DIR \\RED)" || echo "  (sin VERS.TXT: ¿sin salida a Internet desde QEMU?)"
hay propia.log '=== fin (HSPRED)' && ok "NDIS.LOG: hasta el final" || ko "NDIS.LOG: no llega al final"

echo "== Memoria de prueba NDIS 2: $PASS OK, $FAIL FAIL =="
[ -n "${GUARDA:-}" ] && cp $T/*.txt $T/*.log "$GUARDA"/ 2>/dev/null
[ $FAIL -eq 0 ]
