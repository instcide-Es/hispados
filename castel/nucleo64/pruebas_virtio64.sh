#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_virtio64.sh T - los aparatos virtio de Hispa-64 (Vtrans64,
# Vdisco64, Virtio64; docs/64/HISPA-64.md, «virtio: los discos y la red de
# las máquinas virtuales y los VPS») en QEMU, arrancando por multiboot:
#   - la máquina de un VPS de Hetzner Cloud (cx23) imitada: q35, cada aparato
#     detrás de su puerto raíz de PCIe (01:00.0, 02:00.0...), todo virtio
#     SOLO por la forma de hoy (disable-legacy=on), y los de más que trae
#     (virtio-vga, xHCI, virtio-serial, el globo, virtio-rng): virtio-scsi
#     con un «QEMU HARDDISK» y virtio-net; con 1 procesador y 1 GB, y con 2;
#   - virtio-scsi y virtio-blk por la forma de hoy, de transición y la de
#     siempre (disable-modern=on); con sectores de 512 y de 4096; sin MSI-X
#     («sinmsix»: la INTx del _PRT); en «pc» (sin PCIe);
#   - en cada uno, el disco crudo (prdisc64: escribir y leer a pelo, entero, y
#     varios hilos a la vez) y los discos de prueba de la etapa 5
#     (hazdiscos.sh: GPT con FAT32 y MBR con FAT12, FAT16 y exFAT) con el
#     programa ARCHIVOS, y luego fsck.fat desde el anfitrión;
#   - la red: virtio-net por las tres formas, DHCP de la red de usuario de
#     QEMU; y la de Hetzner (red_hetzner.py: la IP en /32 y la puerta
#     172.31.1.1 fuera de la subred, con y sin la opción 121, y la 121 sin
#     ruta por omisión (sin puerta: lo dice); y la IPv6 fija,
#     «ip6=», con la puerta fe80::1).
# T: la carpeta de trabajo; con HISPA64.BIN y HISPA64.SIM ya hechos se usan
# (si no, se compila el núcleo). Última línea: «virtio: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
C=$(dirname "$AQUI")
T=${1:?uso: pruebas_virtio64.sh T}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hay() { serie "$1" | grep -q -- "$2"; }
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm"
echo "== Hispa-64: virtio (discos y red) =="
if [ ! -f "$T/HISPA64.BIN" ] || [ ! -f "$T/HISPA64.SIM" ]; then
  if python3 -I "$C/ccastel.py" "$AQUI/hispa64.cas" -o "$T/hispa64.asm" -I "$C/nucleo32" > "$T/comp.txt" 2>&1 \
     && { echo "[map symbols $T/hispa64.map]"; cat "$T/hispa64.asm"; } > "$T/hispa64m.asm" && nasm -f bin "$T/hispa64m.asm" -o "$T/HISPA64.BIN" 2>> "$T/comp.txt" \
     && python3 -I "$AQUI/simbolos.py" "$T/hispa64.map" "$T/HISPA64.SIM"; then
    ok "el núcleo se compila: $(stat -c %s "$T/HISPA64.BIN") octetos"
  else ko "el núcleo no se compila: $(head -3 "$T/comp.txt" | paste -sd ' ')"; echo "virtio: $BIEN bien, $MAL mal"; exit 1; fi
fi
# ARCHIVOS (el de la etapa 5) en la unidad
gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none \
    -fno-asynchronous-unwind-tables -o "$T/ARCHIVOS" "$AQUI/programas/archivos.c"
MODS="$T/HISPA64.SIM,$T/ARCHIVOS"
DS=$T/discos
if "$AQUI/programas/hazdiscos.sh" "$DS" > "$T/discos.txt" 2>&1; then :; else ko "no se hacen los discos de prueba: $(tail -2 "$T/discos.txt" | paste -sd ' ')"; fi
copia() { rm -rf "$T/w"; mkdir -p "$T/w"; cp --sparse=always "$DS/nvme.img" "$DS/sata.img" "$DS/crudo.img" "$T/w/"; }
fsck_bien() {   # IMAGEN PRIMER_SECTOR SECTORES
  dd if="$1" of="$T/fsck.part" bs=512 skip="$2" count="$3" status=none
  local r; r=$(fsck.fat -n -v "$T/fsck.part" 2>&1) && ! grep -qiE 'wrong|differ|dirty|bad|lost|invalid' <<< "$r"
}
anfitrion_bien() {   # las FAT escritas por ARCHIVOS, sin quejas
  fsck_bien "$T/w/nvme.img" 83968 145375 && fsck_bien "$T/w/nvme.img" 2048 81920 && fsck_bien "$T/w/sata.img" 2048 172032 \
    && fsck_bien "$T/w/sata.img" 174080 8192 && fsck_bien "$T/w/sata.img" 251904 65536 && fsck_bien "$T/w/sata.img" 319488 16384
}
arranca() {   # LÍNEA SALIDA MEMORIA [QEMU...]
  local l=$1 s=$2 m=$3 sin=""; shift 3
  rm -f "$s"
  # (sin red, si no se da: la e1000e que pone q35 por omisión ocupa la ranura 2, la del primer puerto raíz)
  [[ " $* " == *netdev* ]] || sin="-nic none"
  # shellcheck disable=SC2086
  timeout 300 qemu-system-x86_64 $KV $sin -kernel "$T/HISPA64.BIN" -initrd "$MODS" -append "$l" -display none -serial file:"$s" \
    -monitor none -device isa-debug-exit,iobase=0xf4,iosize=0x04 -no-reboot -m "$m" "$@" > /dev/null 2>&1
}
dice() { serie "$1" | grep -aE '^virtio|^  virtio|^Red: |^ARCHIVOS|MAL|parado|^Interrupciones|crudo|pelo|hilos' | cut -c1-160 | paste -sd '|' | cut -c1-900; }
# los puertos raíz de PCIe (como en Hetzner: uno por aparato)
RP="-device pcie-root-port,id=rp1,bus=pcie.0,chassis=1,addr=2.0,multifunction=on"
for k in 2 3 4 5 6 7 8; do RP="$RP -device pcie-root-port,id=rp$k,bus=pcie.0,chassis=$k,addr=2.$((k - 1))"; done
# lo que trae de más un cx23 de Hetzner
EXTRA="-device virtio-vga -device qemu-xhci,bus=rp2 -device virtio-serial-pci,disable-legacy=on,bus=rp3 -device virtio-balloon-pci,disable-legacy=on,bus=rp4 -device virtio-rng-pci,disable-legacy=on,bus=rp5"
# los tres discos (nvme.img, sata.img y crudo.img), en virtio-scsi o virtio-blk; FORMA: «,disable-legacy=on», «» o «,disable-modern=on»
scsi3() {   # FORMA(con ,bus=... si hace falta) [SECTOR]
  local bs=""; [ -n "${2:-}" ] && bs=",logical_block_size=$2,physical_block_size=$2"
  echo "-device virtio-scsi-pci$1,id=vs -drive file=$T/w/nvme.img,if=none,id=d0,format=raw -device scsi-hd,drive=d0,bus=vs.0,scsi-id=0,lun=0$bs -drive file=$T/w/sata.img,if=none,id=d1,format=raw -device scsi-hd,drive=d1,bus=vs.0,scsi-id=2,lun=0$bs -drive file=$T/w/crudo.img,if=none,id=d2,format=raw -device scsi-hd,drive=d2,bus=vs.0,scsi-id=2,lun=3$bs"
}
blk3() {   # FORMA BUSES(3, separados por espacios o vacío) [SECTOR]
  local bs="" b1="" b2="" b3=""; [ -n "${3:-}" ] && bs=",logical_block_size=$3,physical_block_size=$3"
  if [ -n "$2" ]; then read -r b1 b2 b3 <<< "$2"; b1=",bus=$b1"; b2=",bus=$b2"; b3=",bus=$b3"; fi
  echo "-drive file=$T/w/nvme.img,if=none,id=d0,format=raw -device virtio-blk-pci$1,drive=d0$b1$bs -drive file=$T/w/sata.img,if=none,id=d1,format=raw -device virtio-blk-pci$1,drive=d1$b2$bs -drive file=$T/w/crudo.img,if=none,id=d2,format=raw -device virtio-blk-pci$1,drive=d2$b3$bs"
}
# una vuelta de discos: NOMBRE SALIDA CUÁNTOS_APARATOS FORMA_ESPERADA LÍNEA MEMORIA QEMU...
vuelta() {
  local n=$1 s=$2 na=$3 forma=$4 l=$5 m=$6; shift 6
  copia
  # shellcheck disable=SC2068
  arranca "apagar escribir sinmusl $l" "$s" "$m" $@; local c=$?
  local v; v=$(serie "$s")
  local nd; nd=$(grep -cE '^  virtio[0-9]+: «' <<< "$v")
  if [ $c = 85 ] && [ "$(grep -cE "^virtio: .*\($forma\)" <<< "$v")" = "$na" ] && [ "$nd" = 3 ] \
     && grep -q "^  escribir y leer a pelo: 1 sector, 8, 256 (128 KB), 500 (varias órdenes) y los 300 del final: iguales; más allá del final, no$" <<< "$v" \
     && grep -q "hilos a la vez, cada uno en su procesador, 32 lecturas de 128 KB cada uno: bien" <<< "$v" \
     && grep -q "^ARCHIVOS: 7 discos de prueba (7 escritos); todo bien" <<< "$v" && ! grep -q "MAL:" <<< "$v" \
     && grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$v" && anfitrion_bien; then
    ok "$n: $(grep -m1 '^virtio: ' <<< "$v" | sed 's/^virtio: //' | cut -d';' -f1-2); 3 discos ($(grep -E '^  virtio[0-9]+: «' <<< "$v" | sed 's/^  //; s/ (.*//' | paste -sd ',' | cut -c1-200)); a pelo, entero ($(grep '^  leerlo entero' <<< "$v" | grep -o '[0-9]* MB/s')) y a la vez; ARCHIVOS en los 7 volúmenes de prueba (FAT32, FAT16, FAT12 y exFAT); fsck.fat, bien"
  else ko "$n (código $c, $nd discos): $(dice "$s")"; fi
}

# 1. la máquina de Hetzner: virtio-scsi y virtio-net solo de hoy, detrás de puertos raíz
copia
HZ="-machine q35 -cpu max $RP $EXTRA -device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0"
for cfg in "1 1024" "2 4096"; do
  read -r cp me <<< "$cfg"
  # shellcheck disable=SC2046
  vuelta "Hetzner (q35, puertos raíz, solo virtio 1.x, $cp procesador(es), $me MB): virtio-scsi" "$T/h$cp.txt" 1 "virtio 1.x" "" "$me" -smp "$cp" $HZ $(scsi3 ",disable-legacy=on,bus=rp6")
  S=$T/h$cp.txt
  if hay "$S" "^Red: 01:00.0 1AF4:1041 virtio-net (virtio 1.x), MAC 52:54:00:12:34:56, colas de 256 y 256, " && hay "$S" "Red: eth0: IP 10.0.2.15/24 (DHCP de 10.0.2.2" \
     && hay "$S" "^virtio: 06:00.0 1AF4:1048 virtio-scsi (virtio 1.x), una cola de 128; MSI-X;"; then
    ok "Hetzner, $cp procesador(es): virtio-net 1AF4:1041 en 01:00.0 y virtio-scsi 1AF4:1048 en 06:00.0 (detrás de sus puertos raíz), MSI-X en el disco; DHCP por virtio-net"
  else ko "Hetzner, $cp procesador(es), la red y dónde está cada uno: $(serie "$S" | grep -aE '^Red:|^virtio:' | paste -sd '|' | cut -c1-500)"; fi
done
# 2. virtio-scsi: de transición y la de siempre; con sectores de 4096; sin MSI-X
# shellcheck disable=SC2046
vuelta "virtio-scsi de transición (q35, 2 procesadores)" "$T/s-tr.txt" 1 "virtio 1.x" "" 512 -machine q35 -smp 2 $(scsi3 "")
# shellcheck disable=SC2046
vuelta "virtio-scsi por la forma de siempre (disable-modern=on; pc, 2 procesadores)" "$T/s-le.txt" 1 "la forma de siempre" "" 512 -machine pc -smp 2 $(scsi3 ",disable-modern=on")
# shellcheck disable=SC2046
vuelta "virtio-scsi sin MSI-X (sinmsix: la INTx del _PRT; q35)" "$T/s-intx.txt" 1 "virtio 1.x" "sinmsix" 512 -machine q35 -smp 2 $(scsi3 ",disable-legacy=on")
if hay "$T/s-intx.txt" "^virtio: .*virtio-scsi (virtio 1.x), una cola de [0-9]*; INTx por la GSI [0-9]* (del _PRT);"; then ok "sin MSI-X, virtio-scsi por la INTx de su GSI del _PRT (el ISR la baja)"; else ko "sin MSI-X: $(serie "$T/s-intx.txt" | grep -a '^virtio:' | head -2 | paste -sd '|')"; fi
# 3. virtio-blk: de hoy (detrás de puertos raíz), de transición, la de siempre
# shellcheck disable=SC2046
vuelta "virtio-blk solo de hoy (q35, puertos raíz, 2 procesadores)" "$T/b-mo.txt" 3 "virtio 1.x" "" 512 -machine q35 -smp 2 $RP $(blk3 ",disable-legacy=on" "rp1 rp2 rp3")
# shellcheck disable=SC2046
vuelta "virtio-blk de transición (pc, 1 procesador)" "$T/b-tr.txt" 3 "virtio 1.x" "" 512 -machine pc -smp 1 $(blk3 "" "")
# shellcheck disable=SC2046
vuelta "virtio-blk por la forma de siempre (disable-modern=on; q35, 2 procesadores)" "$T/b-le.txt" 3 "la forma de siempre" "" 512 -machine q35 -smp 2 $(blk3 ",disable-modern=on" "")
# 4. sectores de 4096 (el crudo; las FAT de prueba son de 512: solo el crudo y que se vean)
for k in scsi blk; do
  copia
  if [ $k = scsi ]; then A=$(scsi3 ",disable-legacy=on" 4096); else A=$(blk3 ",disable-legacy=on" "" 4096); fi
  # shellcheck disable=SC2086
  arranca "apagar escribir sinmusl" "$T/4k-$k.txt" 512 -machine q35 -smp 2 $A; c=$?
  S=$T/4k-$k.txt
  if [ $c = 85 ] && [ "$(serie "$S" | grep -cE '^  virtio[0-9]: «.*\([0-9]* sectores de 4096 octetos\)')" = 3 ] && hay "$S" "^  (sectores de 4096: lo mismo en octetos)$" \
     && hay "$S" "^  escribir y leer a pelo: 1 sector, 8, 256 (128 KB), 500 (varias órdenes) y los 300 del final: iguales; más allá del final, no$" \
     && hay "$S" "hilos a la vez, cada uno en su procesador, 32 lecturas de 128 KB cada uno: bien" && ! hay "$S" "MAL:"; then
    ok "virtio-$k con sectores de 4096: los 3 discos de 4096 octetos por sector; el crudo, a pelo (los mismos octetos que con 512) y a la vez"
  else ko "virtio-$k con sectores de 4096 (código $c): $(dice "$S")"; fi
done
# 4 b. [V-6] «prueba=sinaviso»: la primera petición, sin su primer aviso (como
# si se perdiera): al segundo sin respuesta se avisa otra vez, con el estado de
# la cola y del aparato en la consola; contesta, se dice y se cuenta, y el
# disco sigue en uso (antes: 30 s y «averiado» para siempre)
hayE() { serie "$1" | grep -qE -- "$2"; }
for k in scsi blk; do
  copia
  if [ $k = scsi ]; then A=$(scsi3 ",disable-legacy=on"); else A=$(blk3 ",disable-legacy=on" ""); fi
  S=$T/sa-$k.txt; t1=$(date +%s)
  # shellcheck disable=SC2086
  arranca "apagar escribir sinmusl prueba=sinaviso" "$S" 512 -machine q35 -smp 2 $A; c=$?
  if [ $c = 85 ] && [ "$(serie "$S" | grep -cE '^virtio \(disco\): .*: una petición sin respuesta en 1 s: se le avisa otra vez \(1\.ª vez desde el arranque\); cola [0-9]+: disponibles idx [0-9]+ .*usados idx [0-9]+ .*estado [0-9]+.*ISR [0-9]+, la cola habilitada: 1, se avisa en \+[0-9]+')" = 1 ] \
     && hayE "$S" "^virtio \(disco\): .*: con el segundo aviso, contesta \(el primero se había perdido; 1 de 1 desde el arranque\)$" \
     && [ "$(serie "$S" | grep -cE '^  virtio[0-9]+: «')" = 3 ] && ! hayE "$S" "MAL:|fuera de uso|sin respuesta en 30 s" \
     && hayE "$S" "^ARCHIVOS: 7 discos de prueba \(7 escritos\); todo bien" && hay "$S" "1 segundos avisos, 1 salvadas por él" \
     && hay "$S" "^Hispa-64 etapa 11: todo en orden.$"; then
    ok "[V-6] virtio-$k sin el primer aviso (prueba=sinaviso): al segundo, el aviso otra vez con el estado ($(serie "$S" | grep -m1 -oE 'cola [0-9]+: disponibles.*' | cut -c1-150)…); contesta, «con el segundo aviso, contesta», contado (1 de 1), y los 3 discos siguen en uso ($(( $(date +%s) - t1 )) s)"
  else ko "[V-6] virtio-$k sin el primer aviso (código $c): $(serie "$S" | grep -aE '^virtio \(disco\)|MAL|segundos avisos' | head -4 | paste -sd '|' | cut -c1-500) | $(dice "$S")"; fi
done
# 5. la red: virtio-net de transición y por la forma de siempre (sin «apagar»:
# se espera a que el DHCP acabe y se para QEMU)
for f in "" ",disable-modern=on"; do
  S=$T/n$f.txt; rm -f "$S"
  setsid timeout 120 qemu-system-x86_64 $KV -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "sinmusl" -display none -serial file:"$S" -monitor none -no-reboot \
    -m 512 -machine q35 -smp 1 -device virtio-net-pci$f,netdev=n0 -netdev user,id=n0 > /dev/null 2>&1 &
  QP=$!
  for _ in $(seq 1 120); do hay "$S" "eth0: IP 10.0.2.15/24 (DHCP de 10.0.2.2" && break; kill -0 $QP 2> /dev/null || break; sleep 0.5; done
  kill -- -$QP 2> /dev/null; wait $QP 2> /dev/null
  esp="virtio 1.x"; [ -n "$f" ] && esp="la forma de siempre"
  if hay "$S" "^Red: .* virtio-net ($esp), MAC 52:54:00:12:34:56" && hay "$S" "eth0: IP 10.0.2.15/24 (DHCP de 10.0.2.2"; then
    ok "virtio-net${f:+ ($f)}: $(serie "$S" | grep -m1 '^Red: .*virtio-net' | sed 's/^Red: //' | cut -c1-120); DHCP"
  else ko "virtio-net${f:+ ($f)}: $(serie "$S" | grep -aE 'Red:' | paste -sd '|' | cut -c1-400)"; fi
done
# 6. la red de Hetzner: /32 y la puerta fuera de la subred (con y sin la 121)
RH=$AQUI/programas/servidor/pruebas/red_hetzner.py
for modo in normal 121 121sin 6; do
  L6=""; [ $modo = 6 ] && L6=" ip6=2a01:4f8:1c1e:8f2a::1/64"
  rm -f "$T/q.sock" "$T/py.sock"
  PLAZO=90 python3 -I "$RH" "$T/py.sock" "$T/q.sock" $modo > "$T/rh-$modo.txt" 2>&1 &
  PY=$!; sleep 0.5
  # shellcheck disable=SC2086
  setsid timeout 120 qemu-system-x86_64 $KV -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM" -append "sinmusl$L6" -display none -serial file:"$T/rh-q-$modo.txt" -monitor none -no-reboot \
    -machine q35 -cpu max -smp 1 -m 1G $RP -device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 \
    -netdev dgram,id=n0,local.type=unix,local.path="$T/q.sock",remote.type=unix,remote.path="$T/py.sock" > /dev/null 2>&1 &
  QP=$!
  wait $PY; kill -- -$QP 2> /dev/null; wait $QP 2> /dev/null
  if grep -q "^red_hetzner: bien" "$T/rh-$modo.txt" && { [ $modo != 6 ] || hay "$T/rh-q-$modo.txt" "eth0: IPv6 2a01:4f8:1c1e:8f2a::1/64 (fija, ip6=); puerta fe80::1"; } && case $modo in
       121) hay "$T/rh-q-$modo.txt" "Red: eth0: IP 178.105.79.33/32 (DHCP de 172.31.1.1, 86400 s); puerta 172.31.1.1 (de la opción 121); DNS 185.12.64.1" ;;
       121sin) hay "$T/rh-q-$modo.txt" "Red: eth0: IP 178.105.79.33/32 (DHCP de 172.31.1.1, 86400 s); puerta 0.0.0.0 (la opción 121, sin ruta por omisión: sin puerta, aunque venga la 3); DNS 185.12.64.1" ;;
       *) hay "$T/rh-q-$modo.txt" "Red: eth0: IP 178.105.79.33/32 (DHCP de 172.31.1.1, 86400 s); puerta 172.31.1.1; DNS 185.12.64.1" ;;
     esac; then
    ok "la red de Hetzner${modo/normal/}$( [ $modo = 6 ] && echo ' (y IPv6 fija, ip6=)'): $(grep '^red_hetzner' "$T/rh-$modo.txt" | sed 's/^red_hetzner: bien (//; s/)$//')"
  else ko "la red de Hetzner ($modo): $(tail -1 "$T/rh-$modo.txt") | $(serie "$T/rh-q-$modo.txt" | grep -a 'eth0: IP' | head -1)"; fi
done
echo "virtio: $BIEN bien, $MAL mal"
