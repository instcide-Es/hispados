#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_vps64.sh T ISO - Hispa-Servidor en un VPS (docs/64/SERVIDOR.md,
# «Hispa-Servidor en un VPS»): la imagen ya instalada (imagen_vps.sh) en una
# máquina como la de Hetzner Cloud (cx23): q35, SeaBIOS, 2 procesadores y
# 4 GB, cada aparato detrás de su puerto raíz de PCIe, todo virtio solo de
# hoy (virtio-scsi con el disco, virtio-net) y lo demás que trae (virtio-vga,
# xHCI, virtio-serial, el globo, virtio-rng).
#   1. imagen_vps.sh: INSTALAR de verdad desde la ISO, en virtio-scsi.
#   2. «El volcado»: la imagen, con dd, al principio de un disco de 38 GB
#      (como el del cx23), y la llave SSH en /casa/.ssh/authorized_keys de la
#      partición de la casa (mtools: lo mismo que «mount» en el rescate).
#   3. Por la BIOS: arranca del disco virtio-scsi (int 13h de SeaBIOS: GRUB
#      con biosdisk), la casa crece hasta el final del disco; la primera
#      entrada guiada POR SSH (guia_ssh.py: SSHD sin cuentas da ENTRAR);
#      tras reiniciar, SSH con la llave como la cuenta nueva, los servicios
#      en marcha, el Panel por HTTPS; y fsck.fat de la casa, ya crecida.
#   4. Otra copia, sin llave: la primera entrada guiada POR LA CONSOLA (el
#      teclado de QEMU), pegando la llave; tras reiniciar, SSH.
#   5. La misma imagen por UEFI (OVMF), y en virtio-blk (BIOS y UEFI): llega
#      a la primera entrada.
# Última línea: «vps: N bien, M mal». Pesa: unos 20 minutos con KVM.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:?uso: pruebas_vps64.sh T ISO}; ISO=${2:?uso: pruebas_vps64.sh T ISO}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
SQ() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hayq() { SQ "$1" | grep -qE -- "$2"; }
cuentaq() { SQ "$1" | grep -cE -- "$2"; }
esperaq() { local k; for k in $(seq 1 $(($3 * 2))); do hayq "$1" "$2" && return 0; [ -n "${QP:-}" ] && ! kill -0 "$QP" 2> /dev/null && return 1; sleep 0.5; done; return 1; }
esperan() { local k; for k in $(seq 1 $(($4 * 2))); do [ "$(cuentaq "$1" "$2")" -ge "$3" ] && return 0; [ -n "${QP:-}" ] && ! kill -0 "$QP" 2> /dev/null && return 1; sleep 0.5; done; return 1; }
tecla() { local t; for t in "$@"; do python3 -I "$AQUI/programas/teclas.py" "$MQ" "$t{intro}" > /dev/null 2>&1; sleep 0.7; done; }
monq() { python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall((sys.argv[2] + '\n').encode()); time.sleep(0.5)" "$MQ" "$1" 2> /dev/null; }
para() { [ -n "${QP:-}" ] || return 0; monq system_powerdown; local k; for k in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done; kill -- -"$QP" 2> /dev/null; wait "$QP" 2> /dev/null; QP=""; }
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm"
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd; OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
echo "== Hispa-Servidor en un VPS (la imagen ya instalada, en una máquina como la de Hetzner) =="
# 1. la imagen
t0=$(date +%s)
if bash "$AQUI/imagen_vps.sh" "$ISO" "$T/img" 4G > "$T/img.txt" 2>&1; then
  ok "imagen_vps.sh (en $(( $(date +%s) - t0 )) s): $(grep -a '^INSTALAR: instalado en' "$T/img.txt" | cut -c1-160); $(grep -a '^imagen_vps: hecho' "$T/img.txt" | sed 's/^imagen_vps: hecho: //; s|[^ ]*/||' | cut -c1-120)"
else ko "imagen_vps.sh: $(tail -6 "$T/img.txt" | paste -sd '|' | cut -c1-600)"; echo "vps: $BIEN bien, $MAL mal"; exit 1; fi
IMG=$T/img/hispa-servidor-vps.img
# las particiones: la de BIOS, la EFI, la del sistema y la casa (GPT)
parte() { sgdisk -i "$2" "$1" 2> /dev/null | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}'; }
tabla=$(sgdisk -p "$IMG" 2> /dev/null | awk '/^ +[0-9]+ / {print $1":"$6"-"$7}' | paste -sd ' ')
read -r ci cf <<< "$(parte "$IMG" 4)"
dd if="$IMG" of="$T/casa0.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci * 512)) count=$(((cf - ci + 1) * 512)) conv=sparse status=none
fat=$(python3 -I -c '
import struct, sys
b = open(sys.argv[1], "rb").read(512)
spc, res, fsz = b[13], struct.unpack_from("<H", b, 14)[0], struct.unpack_from("<I", b, 36)[0]
print(spc * 512 // 1024, fsz * 128 * spc * 512 // 2**30)' "$T/casa0.part")
read -r kb hasta <<< "$fat"
if [ -n "$hasta" ] && [ "$hasta" -ge 100 ] && fsck.fat -n "$T/casa0.part" > /dev/null 2>&1; then
  ok "la imagen: GPT ($tabla); la casa (p4), FAT32 con cúmulos de $kb KB y sus FAT para crecer hasta $hasta GB; fsck.fat, bien"
else ko "la imagen: $tabla; la casa: cúmulos «$kb» KB, FAT hasta «$hasta» GB; fsck: $(fsck.fat -n "$T/casa0.part" 2>&1 | tail -2 | paste -sd ' ')"; fi
ssh-keygen -q -t ed25519 -N '' -f "$T/k" -C 'vps@prueba' <<< y > /dev/null 2>&1
# el volcado: dd al principio de un disco de 38 GB (con la llave en la casa, como desde el rescate)
vuelca() {   # DISCO [llave]
  rm -f "$1"; truncate -s 38G "$1"
  dd if="$IMG" of="$1" bs=4M conv=notrunc,sparse status=none
  if [ "${2:-}" = llave ]; then
    dd if="$1" of="$T/casa.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci * 512)) count=$(((cf - ci + 1) * 512)) conv=sparse status=none
    mmd -i "$T/casa.part" ::.ssh 2> /dev/null
    mcopy -o -i "$T/casa.part" "$T/k.pub" ::.ssh/authorized_keys
    dd if="$T/casa.part" of="$1" bs=4M oflag=seek_bytes seek=$((ci * 512)) conv=notrunc status=none
  fi
}
RP="-device pcie-root-port,id=rp1,bus=pcie.0,chassis=1,addr=2.0,multifunction=on"
for k in 2 3 4 5 6 7 8; do RP="$RP -device pcie-root-port,id=rp$k,bus=pcie.0,chassis=$k,addr=2.$((k - 1))"; done
EXTRA="-device virtio-vga -device qemu-xhci,bus=rp2 -device virtio-serial-pci,disable-legacy=on,bus=rp3 -device virtio-balloon-pci,disable-legacy=on,bus=rp4 -device virtio-rng-pci,disable-legacy=on,bus=rp5"
P22=$((20000 + RANDOM % 20000)); P84=$((P22 + 1))
RED="-device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0,restrict=on,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P84-:8443"
SCSI() { echo "-device virtio-scsi-pci,disable-legacy=on,id=vs,bus=rp6 -drive file=$1,if=none,id=d0,format=raw -device scsi-hd,drive=d0,bus=vs.0"; }
BLK() { echo "-drive file=$1,if=none,id=d0,format=raw -device virtio-blk-pci,disable-legacy=on,drive=d0,bus=rp6"; }
maquina() {   # SALIDA FIRMWARE(bios|uefi) DISCO...
  local s=$1 fw=$2; shift 2
  local f=""
  if [ "$fw" = uefi ]; then cp $OVMF_V "$T/vars.fd"; f="-drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file=$T/vars.fd"; fi
  MQ=$T/mon.sock; rm -f "$s" "$MQ"
  # shellcheck disable=SC2086,SC2068
  setsid timeout 2400 qemu-system-x86_64 $KV -machine q35 -cpu max -smp 2 -m 4096 $f -display none -serial file:"$s" -monitor unix:"$MQ",server,nowait \
    -rtc base=utc $RP $EXTRA $@ > "$s.qemu" 2>&1 &
  QP=$!
}
SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$T/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
shq() { timeout 120 ssh $SO -i "$T/k" "$@" 2>> "$T/ssh-err.txt"; }
tras_reiniciar() {   # SALIDA CUENTA ETIQUETA
  local s=$1 cu=$2 e=$3 st=""
  if esperan "$s" "^Línea de órdenes: servidor rapido sistema=" 2 300; then
    for _ in $(seq 1 60); do
      st=$(shq "$cu@127.0.0.1" SERVICIO)
      grep -q "^nginx  *en marcha" <<< "$st" && grep -q "^php-fpm  *en marcha" <<< "$st" && grep -q "^panel  *en marcha" <<< "$st" && grep -q "^nginx-panel  *en marcha" <<< "$st" && break
      sleep 7
    done
    local pa; pa=$(curl -sk -m 20 -o /dev/null -w '%{http_code}' "https://127.0.0.1:$P84/")
    if grep -q "^nginx  *en marcha" <<< "$st" && grep -q "^php-fpm  *en marcha" <<< "$st" && grep -q "^panel  *en marcha" <<< "$st" && grep -q "^sshd  *en marcha" <<< "$st" \
       && grep -q "^nginx-panel  *en marcha" <<< "$st" && [ -n "$pa" ] && [ "$pa" != 000 ]; then
      ok "[$e] tras reiniciar: SSH con la llave como «$cu» (por virtio-net); nginx, php-fpm, panel, nginx-panel y sshd en marcha; el Panel contesta por HTTPS (nginx-panel en el 8443, desde la red de casa: HTTP $pa)"
    else ko "[$e] tras reiniciar: $(paste -sd '|' <<< "$st" | cut -c1-400) | Panel: «$pa» | $(tail -2 "$T/ssh-err.txt" | paste -sd ' ')"; fi
  else ko "[$e] no vuelve a arrancar: $(SQ "$s" | grep -aE '^Línea|Reinici|MAL|parado' | tail -4 | paste -sd '|')"; fi
}
# 3. por la BIOS, el disco en virtio-scsi; la primera entrada por SSH
D1=$T/vps1.img; vuelca "$D1" llave
# shellcheck disable=SC2046
maquina "$T/s1.txt" bios $RED $(SCSI "$D1")
if esperaq "$T/s1.txt" "Bienvenido a Hispa-Servidor" 300 && hayq "$T/s1.txt" "^Cargador: GRUB .*con la BIOS" && hayq "$T/s1.txt" "^Línea de órdenes: servidor rapido sistema=[0-9A-F]+ ranura=A" \
   && hayq "$T/s1.txt" "^virtio: 06:00.0 1AF4:1048 virtio-scsi \(virtio 1.x\)" && hayq "$T/s1.txt" "Red: 01:00.0 1AF4:1041 virtio-net \(virtio 1.x\)"; then
  ok "[BIOS, virtio-scsi] la imagen volcada arranca por la BIOS (SeaBIOS, int 13h, del disco virtio-scsi detrás de su puerto raíz): «servidor rapido sistema=… ranura=A»; virtio-scsi y virtio-net solo de hoy; la consola, en la primera entrada"
else ko "[BIOS, virtio-scsi] el arranque: $(SQ "$T/s1.txt" | grep -aE '^Cargador|^Línea|^virtio|Red: 0|Sistema:|Bienvenido|MAL|parado' | tail -6 | paste -sd '|' | cut -c1-600) | $(head -c 300 "$T/s1.txt.qemu")"; fi
if hayq "$T/s1.txt" "^Casa: la partición virtio0p4 crece hasta el final del disco \(más grande que su tabla\): de [0-9,]* [MG]B a 3[0-9],[0-9] GB" && hayq "$T/s1.txt" "^Casa: el FAT32 crece hasta llenar la partición"; then
  ok "[BIOS, virtio-scsi] la casa crece sola hasta el final del disco de 38 GB: «$(SQ "$T/s1.txt" | grep -a '^Casa: la partición' | sed 's/^Casa: //')»; «$(SQ "$T/s1.txt" | grep -a '^Casa: el FAT32 crece' | sed 's/^Casa: //')»"
else ko "[BIOS, virtio-scsi] la casa no crece: $(SQ "$T/s1.txt" | grep -a '^Casa' | paste -sd '|' | cut -c1-500)"; fi
# sin cuentas, con la llave: una orden suelta, no (nada de uid 0 sin la primera cuenta)
# (el aviso de SSHD va por la salida de errores del canal: con 2>&1)
for _ in $(seq 1 30); do o=$(timeout 120 ssh $SO -i "$T/k" admin@127.0.0.1 "mostrar /etc/hostname" < /dev/null 2>&1); grep -q "SSHD\|hispa" <<< "$o" && break; sleep 3; done
if grep -q "aún no hay ninguna cuenta. Entre sin orden" <<< "$o" && ! grep -q "hispa-64" <<< "$o"; then
  ok "[BIOS, virtio-scsi] sin cuentas, con la llave del rescate, una orden suelta por SSH no se ejecuta: «$(grep -m1 SSHD <<< "$o" | tr -d '\r')»"
else ko "[BIOS, virtio-scsi] sin cuentas, una orden suelta por SSH: «$(paste -sd '|' <<< "$o" | cut -c1-200)» | $(tail -2 "$T/ssh-err.txt" | paste -sd ' ')"; fi
CL='Cla\ve-ñ@9x'
python3 -I "$AQUI/programas/servidor/pruebas/guia_ssh.py" "$P22" "$T/k" "$T/kh" "Ana María" "$CL" "vps-prueba" > "$T/guia1.txt" 2>&1
g1=$(tr -d '\r' < "$T/guia1.txt")
if grep -q "^guia_ssh: bien" <<< "$g1" && grep -q "ya tiene 1 llave" <<< "$g1" && grep -q "El código vale: 2FA dado de alta" <<< "$g1" \
   && [ "$(grep -cE "Instalando (nginx|php|acme)\.\.\. hecho" <<< "$g1")" = 3 ] && grep -q "El Panel: solo desde la red de casa" <<< "$g1" && grep -q "^ENTRAR: la primera cuenta, «anamaria» (administrador), creada" <<< "$g1"; then
  ok "[BIOS, virtio-scsi] la primera entrada guiada POR SSH, sin cuentas, con la llave dejada en /casa/.ssh/authorized_keys: SSHD da ENTRAR (no un intérprete de uid 0); la cuenta «anamaria», el 2FA (el código del secreto), «ya tiene 1 llave» (la del rescate), solo con llave, el equipo, nginx y php del CD (con acme), el Panel desde la red de casa, y reinicia"
else ko "[BIOS, virtio-scsi] la primera entrada por SSH: $(grep -aE 'guia_ssh|Paso|llave|Instalando|vale|MAL|SSHD' <<< "$g1" | tail -8 | paste -sd '|' | cut -c1-700)"; fi
tras_reiniciar "$T/s1.txt" anamaria "BIOS, virtio-scsi, por SSH"
para
read -r ci2 cf2 <<< "$(parte "$D1" 4)"
dd if="$D1" of="$T/casa1.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci2 * 512)) count=$(((cf2 - ci2 + 1) * 512)) conv=sparse status=none
if [ $((cf2 - ci2 + 1)) -gt $((60000000)) ] && fsck.fat -n "$T/casa1.part" > "$T/fsck1.txt" 2>&1 && ! grep -qiE 'wrong|differ|dirty|lost|invalid' "$T/fsck1.txt"; then
  ok "[BIOS, virtio-scsi] tras apagar: la casa, de $(( (cf2 - ci2 + 1) / 2097152 )) GB (la GPT, al día hasta el final del disco); fsck.fat, bien ($(tail -1 "$T/fsck1.txt" | cut -c1-80))"
else ko "[BIOS, virtio-scsi] la casa tras apagar: $(( (cf2 - ci2 + 1) / 2048 )) MB; $(tail -3 "$T/fsck1.txt" | paste -sd ' ' | cut -c1-300)"; fi
rm -f "$T/casa1.part" "$T/casa.part"
# 4. otra copia, sin llave: la primera entrada por la consola
D2=$T/vps2.img; vuelca "$D2"
rm -f "$T/kh"
# shellcheck disable=SC2046
maquina "$T/s2.txt" bios $RED $(SCSI "$D2")
guia=0
if esperaq "$T/s2.txt" "Bienvenido a Hispa-Servidor" 300; then
  if esperaq "$T/s2.txt" "Nombre \(por ejemplo" 30; then
    tecla "Luis Peña" "$CL" "$CL"
    if esperaq "$T/s2.txt" "O escriba a mano este secreto: " 120; then
      SEC=$(SQ "$T/s2.txt" | grep -a "O escriba a mano este secreto: " | tail -1 | sed 's/.*secreto: //' | tr -d ' ')
      esperaq "$T/s2.txt" "3\. Escriba el código de 6 cifras" 10 && tecla "$(python3 -I "$AQUI/programas/servidor/pruebas/prueba_edicion.py" totp "$SEC")" \
        && esperaq "$T/s2.txt" "Pulse Intro cuando los tenga apuntados" 30 && tecla "" \
        && esperaq "$T/s2.txt" "Escriba 1, 2 o 3: " 20 && tecla 1 \
        && esperaq "$T/s2.txt" "Pegue la llave" 10 && tecla "$(cat "$T/k.pub")" \
        && esperaq "$T/s2.txt" "Llave guardada" 30 && esperaq "$T/s2.txt" "¿Añadir otra llave\?" 10 && tecla "" \
        && esperaq "$T/s2.txt" "¿Solo con llave\?" 10 && tecla "" \
        && esperaq "$T/s2.txt" "Nombre del equipo" 10 && tecla "vps-consola" \
        && esperaq "$T/s2.txt" "Dominio de la web" 10 && tecla "" \
        && esperaq "$T/s2.txt" "  nginx [^,]*, el servidor web" 30 && tecla "" \
        && esperaq "$T/s2.txt" "  php [^,]*, PHP para las webs" 10 && tecla "" \
        && { esperaq "$T/s2.txt" "  mariadb [^,]*, la base de datos" 10 && tecla "" || true; } \
        && esperaq "$T/s2.txt" "Paso 6 de 7" 900 && esperaq "$T/s2.txt" "Escriba 1, 2 o 3 \[1\]" 10 && tecla 2 \
        && esperaq "$T/s2.txt" "¿Lo hago\?" 20 && tecla "" \
        && esperaq "$T/s2.txt" "Pulse Intro para reiniciar" 120 && tecla "" && guia=1
    fi
  fi
fi
v2=$(SQ "$T/s2.txt")
if [ $guia = 1 ] && grep -q "^ENTRAR: la primera cuenta, «luispena» (administrador), creada" <<< "$v2" && grep -q "El código vale: 2FA dado de alta" <<< "$v2" \
   && [ "$(grep -cE "Instalando (nginx|php|acme)\.\.\. hecho" <<< "$v2")" = 3 ]; then
  ok "[BIOS, virtio-scsi] la primera entrada guiada POR LA CONSOLA (teclado español): la cuenta «Luis Peña», el 2FA, la llave pegada, nginx y php del CD, el Panel desde la red de casa, y reinicia"
else ko "[BIOS, virtio-scsi] la primera entrada por la consola: $(grep -aE 'Paso|Instalando|vale|ENTRAR|MAL' <<< "$v2" | tail -6 | paste -sd '|' | cut -c1-600)"; fi
tras_reiniciar "$T/s2.txt" luispena "BIOS, virtio-scsi, por la consola"
para
rm -f "$D2"
# 5. la misma imagen por UEFI, y en virtio-blk (BIOS y UEFI): hasta la primera entrada
for v in "uefi scsi" "bios blk" "uefi blk"; do
  read -r fw bus <<< "$v"
  D=$T/vps3.img; vuelca "$D"
  if [ $bus = scsi ]; then A=$(SCSI "$D"); else A=$(BLK "$D"); fi
  # shellcheck disable=SC2086
  maquina "$T/s-$fw-$bus.txt" $fw -nic none $A
  S=$T/s-$fw-$bus.txt
  esp="con la BIOS"; [ $fw = uefi ] && esp="con UEFI de 64 bits"
  if esperaq "$S" "Bienvenido a Hispa-Servidor" 300 && hayq "$S" "^Cargador: GRUB .*$esp" && hayq "$S" "^virtio: .* virtio-$bus \(virtio 1.x\)" && hayq "$S" "^Casa: la partición virtio0p4 crece"; then
    ok "[$fw, virtio-$bus] la imagen volcada arranca ($esp) del disco virtio-$bus solo de hoy, la casa crece y llega a la primera entrada"
  else ko "[$fw, virtio-$bus]: $(SQ "$S" | grep -aE '^Cargador|^Línea|^virtio|^Casa|Bienvenido|MAL|parado' | tail -6 | paste -sd '|' | cut -c1-500) | $(head -c 200 "$S.qemu")"; fi
  QP_=$QP; kill -- -"$QP_" 2> /dev/null; wait "$QP_" 2> /dev/null; QP=""
  rm -f "$D"
done
rm -f "$D1" "$T/casa0.part" "$T/vars.fd"
echo "vps: $BIEN bien, $MAL mal"
