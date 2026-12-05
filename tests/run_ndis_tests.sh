#!/bin/bash
# NDIS 2 en Hispa-DOS: el gestor de protocolos propio (HSPPMAN.SYS) y el
# protocolo propio (HSPNDIS.COM, con la interfaz de packet driver en INT 60h),
# con el driver NDIS 2 («MAC») de una tarjeta. Los MAC no son nuestros ni se
# reparten: NDIS=carpeta con NE2000.DOS (el de Windows para Trabajo en Grupo
# 3.11, por ejemplo) y, para comparar, PROTMAN.DOS de Microsoft si está. Sin
# NDIS=, la prueba se salta.
#
# En QEMU (ne2k_isa en 300h, IRQ 10):
#  1. HSPPMAN + NE2000.DOS: el MAC se registra; PMPRUEBA ve la cadena de
#     dispositivos y la imagen de PROTOCOL.INI (módulos, claves, valores).
#  2. HSPNDIS /P: RegisterModule, BindAndStart, Bind, OpenAdapter,
#     SetPacketFilter y TransmitChain a 0000; llega la respuesta ARP.
#  3. HSPNDIS residente + PKTARP (solo INT 60h): driver_info, access_type,
#     get_address, send_pkt, la respuesta por el receptor, release_type.
#  4. Sin PROTOCOL.INI: HSPPMAN lo dice y HSPNDIS dice que falta la sección.
#  5. Con PROTMAN.DOS de Microsoft en lugar de HSPPMAN (si está): lo mismo
#     que en 1 y 2 (el núcleo: \DEV\PROTMAN$, DS del driver, dc_hdr).
# (Con NE2000.DOS en QEMU las tramas salen siempre de 60 octetos: el MAC no
# escribe el largo de transmisión; igual en MS-DOS 6.22. Por eso aquí solo
# tramas cortas.)
cd "$(dirname "$0")/.."
B=build
NDIS=${NDIS:-}
echo "== NDIS 2: HSPPMAN, HSPNDIS y un MAC de otros =="
if [ -z "$NDIS" ] || [ ! -f "$NDIS/NE2000.DOS" ]; then
  echo "  se salta: NDIS=carpeta con NE2000.DOS (no se reparte)"; exit 0
fi
for f in hispados.img HSPPMAN.SYS HSPNDIS.COM PMPRUEBA.COM PKTARP.COM; do
  [ -f $B/$f ] || { echo "  FAIL falta $B/$f (make para-pruebas)"; exit 1; }
done
PASS=0; FAIL=0
ok() { echo "  OK   $1"; PASS=$((PASS+1)); }
ko() { echo "  FAIL $1"; FAIL=$((FAIL+1)); }
T=$(mktemp -d); trap 'rm -rf $T' EXIT

INI='[PROTMAN]\r\nDRIVERNAME = PROTMAN$\r\n\r\n; la tarjeta\r\n[NE2000_NIF]\r\nDRIVERNAME = MS2000$\r\nIOADDRESS = 0x300\r\nINTERRUPT = 10\r\n\r\n[HSPNDIS]\r\nDRIVERNAME = HSPNDIS$\r\nBINDINGS = NE2000_NIF\r\n'

# arranca NOMBRE PM INI(si|no) "órdenes|espera ..." -> $T/NOMBRE.txt
arranca() {
  local n=$1 pm=$2 ini=$3 ords=$4 img=$T/$1.img
  cp $B/hispados.img $img
  mcopy -o -i $img $B/HSPPMAN.SYS $B/HSPNDIS.COM $B/PMPRUEBA.COM $B/PKTARP.COM "$NDIS/NE2000.DOS" ::
  [ $pm = ms ] && mcopy -o -i $img "$NDIS/PROTMAN.DOS" :: && { [ ! -f "$NDIS/PROTMAN.EXE" ] || mcopy -o -i $img "$NDIS/PROTMAN.EXE" ::; }     # (BindAndStart de Microsoft carga PROTMAN.EXE)
  [ $pm = ms ] && [ -f "$NDIS/PROTMAN.EXE" ] && mcopy -o -i $img "$NDIS/PROTMAN.EXE" ::   # (BindAndStart lo carga)
  [ $ini = si ] && { printf "$INI" > $T/PROTOCOL.INI; mcopy -o -i $img $T/PROTOCOL.INI ::; }
  if [ $pm = ms ]; then printf 'DEVICE=A:\\PROTMAN.DOS /I:A:\\\r\nDEVICE=A:\\NE2000.DOS\r\nFILES=30\r\n' > $T/CONFIG.SYS
  else printf 'DEVICE=A:\\HSPPMAN.SYS /I:A:\\\r\nDEVICE=A:\\NE2000.DOS\r\nFILES=30\r\n' > $T/CONFIG.SYS; fi
  mcopy -o -i $img $T/CONFIG.SYS ::
  { sleep 12; local IFS='#'; for c in $ords; do printf '%s\r' "${c#*|}"; sleep "${c%%|*}"; done; } | \
    timeout 60 qemu-system-i386 -display none -serial stdio -monitor none -parallel none -m 32 \
      -drive file=$img,format=raw,if=floppy -boot a -no-reboot -nic none \
      -device ne2k_isa,iobase=0x300,irq=10,netdev=n0 -netdev user,id=n0 2>/dev/null | \
    tr -d '\r' | iconv -f CP437 -t UTF-8 -c > $T/$n.txt
}
hay() { grep -aq -- "$2" $T/$1.txt; }

# 1-3, con HSPPMAN
arranca pm hsp si '3|PMPRUEBA#6|HSPNDIS /P'
hay pm 'HSPPMAN 0.1' && ok "HSPPMAN se carga" || ko "HSPPMAN no se carga"
hay pm 'Microsoft NE2000' && ! hay pm 'Could not' && ! hay pm 'Error al iniciar' && ok "el MAC (NE2000.DOS) se carga con HSPPMAN" || ko "el MAC no se carga con HSPPMAN"
hay pm 'C000 00.. PROTMAN\$' && ok "PROTMAN\$ en la cadena de dispositivos" || ko "PROTMAN\$ no está en la cadena"
hay pm 'INFO=0000 VER=0102' && ok "GetProtocolManagerInfo: 0000, versión 0102h" || ko "GetProtocolManagerInfo mal"
hay pm 'ENLACE=0000' && ok "GetProtocolManagerLinkage: 0000" || ko "GetProtocolManagerLinkage mal"
hay pm 'MODULO NE2000_NIF' && hay pm 'IOADDRESS=00000300' && hay pm 'INTERRUPT=0000000A' && ok "la imagen: el módulo del MAC con sus números (0x300 y 10)" || ko "la imagen del MAC mal"
hay pm 'BINDINGS=NE2000_NIF' && ok "la imagen: BINDINGS de HSPNDIS (cadena)" || ko "la imagen: falta BINDINGS"
for p in 'Registro (RegisterModule): 0000' 'Unión (BindAndStart): 0000' 'Bind con la tarjeta: 0000' 'Abrir la tarjeta (OpenAdapter): 0000' 'Filtro de paquetes: 0000' 'Envío (TransmitChain): 0000'; do
  hay pm "$p" && ok "HSPNDIS /P: $p" || ko "HSPNDIS /P: no sale «$p»"
done
hay pm 'Dirección: 525400123456' && ok "HSPNDIS lee la dirección de la tarjeta" || ko "HSPNDIS no lee la dirección"
hay pm 'de ellas ARP: 0001' && ok "HSPNDIS /P: llega la respuesta ARP" || ko "HSPNDIS /P: no llega la respuesta ARP"

arranca pd hsp si '7|HSPNDIS /P#5|PKTARP'
hay pd 'Packet driver en INT 60h' && ok "HSPNDIS se instala en INT 60h" || ko "HSPNDIS no se instala en INT 60h"
hay pd 'INFO=OK clase=01 nombre=HSPNDIS' && ok "driver_info: clase 1 (Ethernet) y el nombre" || ko "driver_info mal"
hay pd 'ACCESO=OK h=0001' && ok "access_type (ARP): manejador 1" || ko "access_type mal"
hay pd 'MAC=525400123456' && ok "get_address" || ko "get_address mal"
hay pd 'ENVIO=OK' && ok "send_pkt" || ko "send_pkt mal"
hay pd 'RESPUESTA=SI de=52550A000202' && ok "la respuesta ARP de QEMU llega al receptor" || ko "la respuesta ARP no llega al receptor"
hay pd 'SOLTAR=OK' && ok "release_type" || ko "release_type mal"

# 4, sin PROTOCOL.INI
arranca sin hsp no '5|HSPNDIS'
hay sin 'HSPPMAN: no se encuentra PROTOCOL.INI' && ok "sin PROTOCOL.INI: HSPPMAN lo dice" || ko "sin PROTOCOL.INI: HSPPMAN no lo dice"
hay sin 'falta la sección \[HSPNDIS\]' && ok "sin PROTOCOL.INI: HSPNDIS dice que falta su sección" || ko "sin PROTOCOL.INI: HSPNDIS no lo dice"

# 5, con PROTMAN.DOS de Microsoft
if [ -f "$NDIS/PROTMAN.DOS" ]; then
  arranca ms ms si '3|PMPRUEBA#6|HSPNDIS /P'
  hay ms 'Microsoft NE2000' && ! hay ms 'Could not' && ! hay ms 'Error al iniciar' && ok "PROTMAN.DOS de Microsoft: el MAC se carga (\\DEV\\PROTMAN\$, DS del driver)" || ko "PROTMAN.DOS de Microsoft: el MAC no se carga"
  hay ms 'Ejecutando AUTOEXEC' && ok "PROTMAN.DOS + MAC: el arranque sigue (la cadena de dispositivos sin círculo)" || ko "PROTMAN.DOS + MAC: el arranque se para"
  hay ms 'MODULO NE2000_NIF' && hay ms 'IOADDRESS=00000300' && ok "PROTMAN.DOS: la misma imagen" || ko "PROTMAN.DOS: la imagen mal"
  hay ms 'de ellas ARP: 0001' && ok "PROTMAN.DOS + HSPNDIS /P: llega la respuesta ARP" || ko "PROTMAN.DOS + HSPNDIS /P: no llega"
else
  echo "  (sin PROTMAN.DOS en $NDIS: no se compara con el de Microsoft)"
fi

echo "== NDIS 2: $PASS OK, $FAIL FAIL =="
[ $FAIL -eq 0 ]
