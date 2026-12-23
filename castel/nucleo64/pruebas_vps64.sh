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
#      La seguridad de la primera entrada (la revisión de Claude 1): antes de
#      ella solo arrancan cortafuegos, hora y sshd, y desde fuera solo
#      contesta el 22 (S-4); dos ENTRAR a la vez, SSH y la consola: una sola
#      cuenta (S-3); tras ella, la llave de antes no queda en /casa/.ssh y una
#      cuenta no puede ponerla (S-2); con el archivo de cuentas roto o
#      quitado, nadie entra por SSH, tampoco con una llave en /casa/.ssh (S-1).
#      Mirar si ya contesta (sondeos, la llave del equipo cambiada) no veta la
#      IP; 5 intentos de verdad, sí, y la consola lo dice (H-1). local.cfg con
#      ip6= llega al núcleo e IFCONFIG enseña la IPv6 (H-2); «salir» por SSH
#      cierra la sesión y no apaga.
#   4. Otra copia, sin llave: la primera entrada guiada POR LA CONSOLA (el
#      teclado de QEMU), pegando la llave; tras reiniciar, SSH.
#   5. La misma imagen por UEFI (OVMF), y en virtio-blk (BIOS y UEFI): llega
#      a la primera entrada.
#   6. Cortes de luz al agrandar la casa (C-1): tras cada uno de los 5 pasos,
#      parada en seco y kill -9; al arrancar otra vez, la GPT y la casa bien;
#      en virtio-blk y en NVMe. Y la casa que crece en NVMe, en una memoria
#      USB y en SATA (C-7).
#   7. Discos preparados (C-2, C-4): la cabecera de la GPT con un tamaño
#      enorme, y la casa con fsz = 0: ni parada ni escritura.
# Última línea: «vps: N bien, M mal». Pesa: unos 30 minutos con KVM.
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
IMG=$(ls "$T"/img/hispa-servidor-vps*.img 2> /dev/null | head -1)
# (de una ISO solo de pruebas: «-ENSAYO» en el nombre y su LEEME)
if [ -f "$(dirname "$ISO")/SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT" ]; then
  if [ "$(basename "$IMG")" = hispa-servidor-vps-ENSAYO.img ] && grep -q "DE ENSAYO: NO PARA PRODUCCIÓN" "$T/img/LEEME-ENSAYO.TXT" 2> /dev/null && (cd "$T/img" && sha256sum -c --quiet SHA256SUMS); then
    ok "la imagen de una ISO solo de pruebas se llama hispa-servidor-vps-ENSAYO.img y lleva LEEME-ENSAYO.TXT («DE ENSAYO: NO PARA PRODUCCIÓN»); SHA256SUMS, bien"
  else ko "la imagen de ensayo: «$(basename "$IMG")», $(ls "$T/img" | paste -sd ' ')"; fi
fi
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
P22=$((20000 + RANDOM % 20000)); P84=$((P22 + 1)); P80=$((P22 + 2)); P443=$((P22 + 3))
RED="-device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0,restrict=on,ipv6=off,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P84-:8443,hostfwd=tcp:127.0.0.1:$P80-:80,hostfwd=tcp:127.0.0.1:$P443-:443"
# ¿contesta algo en el puerto (por el hostfwd)? lo que diga en 6 s
contesta() { python3 -I -c "
import socket, sys
s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), 6); s.settimeout(6)
try:
    s.sendall(b'GET / HTTP/1.0\\r\\n\\r\\n')
    d = s.recv(64)
except Exception:
    d = b''
print('si' if d else 'no')" "$1" 2> /dev/null || echo no; }
# mtools sobre la casa (la partición 4) del disco, sin sacarla: «archivo@@desplazamiento»
casa_de() { echo "$1@@$(( $(parte "$1" 4 | cut -d' ' -f1) * 512 ))"; }
SCSI() { echo "-device virtio-scsi-pci,disable-legacy=on,id=vs,bus=rp6 -drive file=$1,if=none,id=d0,format=raw -device scsi-hd,drive=d0,bus=vs.0"; }
BLK() { echo "-drive file=$1,if=none,id=d0,format=raw -device virtio-blk-pci,disable-legacy=on,drive=d0,bus=rp6"; }
AP=()   # (la línea de órdenes del núcleo por multiboot, con sus espacios: -append "...")
maquina() {   # SALIDA FIRMWARE(bios|uefi) DISCO...
  local s=$1 fw=$2; shift 2
  local f=""
  if [ "$fw" = uefi ]; then cp $OVMF_V "$T/vars.fd"; f="-drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file=$T/vars.fd"; fi
  MQ=$T/mon.sock; rm -f "$s" "$MQ"
  # shellcheck disable=SC2086,SC2068
  setsid timeout 2400 qemu-system-x86_64 $KV -machine q35 -cpu max -smp 2 -m 4096 $f -display none -serial file:"$s" -monitor unix:"$MQ",server,nowait \
    -rtc base=utc $RP $EXTRA $@ "${AP[@]}" > "$s.qemu" 2>&1 &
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
# [H-2] la IPv6 fija, como en el procedimiento (20.2, paso 7): /boot/grub/local.cfg en la
# partición del sistema (QEMU, con ipv6=off: sin anuncios de router, como Hetzner)
read -r si sf <<< "$(parte "$IMG" 3)"
printf 'set local_args="ip6=2001:db8:1:2::1/64"\n' > "$T/local.cfg"
mcopy -o -i "$D1@@$((si * 512))" "$T/local.cfg" ::boot/grub/local.cfg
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
# [S-4] antes de la primera entrada: qué arranca y qué contesta desde fuera (solo el 22)
sv0=$(SQ "$T/s1.txt" | grep -ao "^servicios: «[a-z-]*» arranca" | sed 's/^servicios: «//; s/» arranca//' | sort -u | paste -sd ' ')
b22=$(timeout 10 bash -c "exec 3<>/dev/tcp/127.0.0.1/$P22; head -c 20 <&3" 2> /dev/null | tr -d '\r\n')
c80=$(contesta $P80); c443=$(contesta $P443); c84=$(contesta $P84)
if [ "$sv0" = "cortafuegos hora sshd" ] && [[ "$b22" == SSH-2.0-Hispa64* ]] && [ "$c80" = no ] && [ "$c443" = no ] && [ "$c84" = no ]; then
  ok "[BIOS, virtio-scsi] antes de la primera entrada solo arrancan cortafuegos, hora y sshd (el Panel, su ayudante, cron, nginx y php, no: aún no están o tienen arranque=no); desde fuera solo contesta el 22 («$b22»): el 80, el 443 y el 8443, nada"
else ko "[BIOS, virtio-scsi] antes de la primera entrada: arrancan «$sv0»; 22 «$b22»; 80 $c80, 443 $c443, 8443 $c84"; fi
# [H-1] mirar si ya contesta no deja el VPS mudo: 5 sondeos (abrir el 22, leer el saludo,
# cerrar) y 2 «ssh» que no se fían de la llave del equipo (como tras volcar otra imagen en
# la misma IP); antes, con 5 conexiones sin entrar, la IP quedaba vetada 10 minutos (ni ping).
# (Pasado el minuto: con más de 10 conexiones en un minuto desde una IP, SSHD no la atiende
# hasta el siguiente; eso es otro límite, de un minuto, y no es lo que se mira aquí)
echo "[127.0.0.1]:$P22 ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA" > "$T/kh-otra"
nb=0
for _ in 1 2 3 4 5; do
  [ "$(timeout 6 bash -c "exec 3<>/dev/tcp/127.0.0.1/$P22; head -c 8 <&3" 2> /dev/null)" = "SSH-2.0-" ] && nb=$((nb + 1)); sleep 0.3
done
for _ in 1 2; do timeout 20 ssh -o StrictHostKeyChecking=yes -o UserKnownHostsFile="$T/kh-otra" -o BatchMode=yes -o ConnectTimeout=10 -p $P22 -i "$T/k" admin@127.0.0.1 true > /dev/null 2>&1; done
sleep 62
b22b=$(timeout 6 bash -c "exec 3<>/dev/tcp/127.0.0.1/$P22; head -c 8 <&3" 2> /dev/null)
if [ $nb = 5 ] && [ "$b22b" = "SSH-2.0-" ] && ! hayq "$T/s1.txt" "vetada"; then
  ok "[H-1] 5 sondeos del 22 y 2 «ssh» con la llave del equipo cambiada (conexiones cerradas sin pedir entrar): el 22 sigue contestando, sin veto (antes, la 5.ª ya vetaba la IP 10 minutos)"
else ko "[H-1] tras los sondeos: contestan $nb de 5; después «$b22b»; $(SQ "$T/s1.txt" | grep -a 'vetada' | tail -1 | cut -c1-200)"; fi
CL='Cla\ve-ñ@9x'
# [S-3] mientras la guía va por SSH, en la consola (su ENTRAR, en «Nombre») otra «primera» cuenta: no
MQ=$T/mon.sock
python3 -I "$AQUI/programas/servidor/pruebas/guia_ssh.py" "$P22" "$T/k" "$T/kh" "Ana María" "$CL" "vps-prueba" > "$T/guia1.txt" 2>&1 &
GP=$!
for _ in $(seq 1 120); do grep -q "Paso 2 de 7" "$T/guia1.txt" 2> /dev/null && break; sleep 0.5; done
tecla "Pepe Consola" "Otra-clave-9" "Otra-clave-9"
esperaq "$T/s1.txt" "La primera cuenta ya se ha creado \(en otra sesión\)" 30
wait $GP
g1=$(tr -d '\r' < "$T/guia1.txt")
# (H-3, Claude 1) que la guía diga claro que el 2FA es del Panel: en el paso 2, en el resumen y en «ADMIN PANEL 2fa»
p2fa=0
grep -q "^Paso 2 de 7: el 2FA del PANEL (solo para entrar en el Panel web)" <<< "$g1" && grep -q "^  Ojo: este 2FA es SOLO PARA EL PANEL. SSH entra con su llave (paso 3) y la" <<< "$g1" \
  && grep -q "^  2FA: solo para el Panel (SSH y la consola no lo piden)." <<< "$g1" && grep -q "^  - el 2FA del Panel: .*ADMIN PANEL 2fa anamaria .*solo el Panel" <<< "$g1" && p2fa=1
if [ $p2fa = 1 ]; then
  ok "[H-3] la guía dice que el 2FA es solo del Panel: «Paso 2 de 7: el 2FA del PANEL (solo para entrar en el Panel web)», «Ojo: este 2FA es SOLO PARA EL PANEL…», «2FA: solo para el Panel (SSH y la consola no lo piden).» y «- el 2FA del Panel: ADMIN PANEL 2fa …»"
else ko "[H-3] el texto del 2FA: $(grep -aE 'Paso 2|2FA' <<< "$g1" | head -6 | paste -sd '|' | cut -c1-400)"; fi
if grep -q "^guia_ssh: bien" <<< "$g1" && grep -q "ya tiene 1 llave" <<< "$g1" && grep -q "El código vale: 2FA dado de alta" <<< "$g1" \
   && [ "$(grep -cE "Instalando (nginx|php|acme)\.\.\. hecho" <<< "$g1")" = 3 ] && grep -q "El Panel: solo desde la red de casa" <<< "$g1" && grep -q "^ENTRAR: la primera cuenta, «anamaria» (administrador), creada" <<< "$g1"; then
  ok "[BIOS, virtio-scsi] la primera entrada guiada POR SSH, sin cuentas, con la llave dejada en /casa/.ssh/authorized_keys: SSHD da ENTRAR (no un intérprete de uid 0); la cuenta «anamaria», el 2FA (el código del secreto), «ya tiene 1 llave» (la del rescate), solo con llave, el equipo, nginx y php del CD (con acme), el Panel desde la red de casa, y reinicia"
else ko "[BIOS, virtio-scsi] la primera entrada por SSH: $(grep -aE 'guia_ssh|Paso|llave|Instalando|vale|MAL|SSHD' <<< "$g1" | tail -8 | paste -sd '|' | cut -c1-700)"; fi
tras_reiniciar "$T/s1.txt" anamaria "BIOS, virtio-scsi, por SSH"
# scp (SFTP: el subsistema de SSHD, SFTPD, en la unidad de la edición servidor) a la casa de la cuenta
head -c 300000 /dev/urandom > "$T/scp.bin"
SC=${SO% -p *}   # (scp: el puerto con -P; -p es otra cosa)
timeout 120 scp -q $SC -P $P22 -i "$T/k" "$T/scp.bin" anamaria@127.0.0.1:scp-prueba.bin 2>> "$T/ssh-err.txt" < /dev/null; rs=$?
rm -f "$T/scp.vuelta"; timeout 120 scp -q $SC -P $P22 -i "$T/k" anamaria@127.0.0.1:scp-prueba.bin "$T/scp.vuelta" 2>> "$T/ssh-err.txt" < /dev/null
if [ $rs = 0 ] && cmp -s "$T/scp.bin" "$T/scp.vuelta"; then
  ok "[BIOS, virtio-scsi] scp (SFTP) a la casa de «anamaria» y de vuelta: 300.000 octetos, iguales"
else ko "[BIOS, virtio-scsi] scp: código $rs; $(tail -2 "$T/ssh-err.txt" | paste -sd ' ')"; fi
# [H-4] con la ruta entera, la de verdad (la que ve la cuenta en ORDENES): /casa/anamaria/… vale, también en una carpeta
printf 'pwd\nmkdir /casa/anamaria/Documentos-h4\nput %s /casa/anamaria/Documentos-h4/p.bin\nget /casa/anamaria/Documentos-h4/p.bin %s\n-get /casa/../sistema/boot/grubenv %s\n' "$T/scp.bin" "$T/scp.abs" "$T/scp.robado" > "$T/sftp-h4.txt"
rm -f "$T/scp.abs" "$T/scp.robado"
timeout 120 scp -q $SC -P $P22 -i "$T/k" "$T/scp.bin" anamaria@127.0.0.1:/casa/anamaria/scp-entera.bin 2>> "$T/ssh-err.txt" < /dev/null; ra=$?
timeout 120 sftp $SC -P $P22 -i "$T/k" -b "$T/sftp-h4.txt" anamaria@127.0.0.1 > "$T/sftp-h4.out" 2>&1 < /dev/null
k4=$(shq anamaria@127.0.0.1 "dir /casa/anamaria/scp-entera.bin" | tr -d '\r')
# (y el texto de un error, el que enseñan FileZilla o WinSCP: en SFTP solo se ve su casa; también siendo administradora)
# shellcheck disable=SC2086
m4=$(timeout 60 python3 -I "$AQUI/programas/servidor/pruebas/sftp_mensaje.py" /casa/otra/x.bin $SO -i "$T/k" anamaria@127.0.0.1 2>&1)
if [ $ra = 0 ] && grep -q "scp-entera" <<< "$k4" && grep -q "Remote working directory: /casa/anamaria$" "$T/sftp-h4.out" && cmp -s "$T/scp.bin" "$T/scp.abs" && [ ! -e "$T/scp.robado" ] \
   && grep -q "^sftp_mensaje: código 2, «.* (en SFTP solo se ve su casa: /casa/anamaria)»$" <<< "$m4"; then
  ok "[H-4] SFTP con la ruta entera de verdad: scp a /casa/anamaria/scp-entera.bin (ORDENES lo ve ahí); sftp: «pwd» /casa/anamaria, mkdir y put/get en /casa/anamaria/Documentos-h4, iguales; /casa/../sistema, no; el error dice «$(sed 's/^sftp_mensaje: código 2, //' <<< "$m4")»"
else ko "[H-4] scp/sftp con ruta entera (mensaje «$m4»): scp $ra; «$(paste -sd '|' <<< "$k4" | cut -c1-120)»; $(grep -vE '^sftp>' "$T/sftp-h4.out" | head -4 | paste -sd '|' | cut -c1-300)"; fi
rm -f "$T/scp.bin" "$T/scp.vuelta" "$T/scp.abs" "$T/scp.robado"
# (SSHD deja 10 conexiones por minuto desde una IP —«--por-minuto»—: con las de [H-4] se
# pasaba, y las siguientes salían «Connection closed». Un minuto, y sigue)
sleep 61
# [S-2] la llave de antes de las cuentas ya no está en /casa/.ssh (ha pasado a la casa de
# la cuenta); y una cuenta (uid 1000, sin ADMIN) no puede crear /casa/.ssh ni ponerla
k0=$(shq anamaria@127.0.0.1 "mostrar /casa/.ssh/authorized_keys" | tr -d '\r')
k1=$(shq anamaria@127.0.0.1 "mostrar /casa/anamaria/.ssh/authorized_keys" | tr -d '\r')
shq anamaria@127.0.0.1 "creardir /casa/.ssh" > "$T/s2-cd.txt"
shq anamaria@127.0.0.1 "mostrar /casa/anamaria/.ssh/authorized_keys > /casa/.ssh/authorized_keys" > "$T/s2-es.txt"
# [H-2] IFCONFIG enseña la IPv6 fija y su puerta (de /proc/net/if_inet6 e ipv6_route)
ifc=$(shq anamaria@127.0.0.1 IFCONFIG | tr -d '\r')
# (la línea «Red: eth0: IPv6 …» de la consola puede salir mezclada con la del DHCP, que
# escribe otro hilo a la vez: se mira que esté, sin pedirla entera en una línea)
if hayq "$T/s1.txt" "^Línea de órdenes: servidor rapido sistema=.* ip6=2001:db8:1:2::1/64" && hayq "$T/s1.txt" "^Red: eth0: IPv6 " && hayq "$T/s1.txt" "/64 \(fija, ip6=\); puerta" \
   && grep -q "^  IPv6 2001:db8:1:2::1/64 (global)" <<< "$ifc" && grep -q "^  IPv6 fe80::.*/64 (de enlace)" <<< "$ifc" && grep -q "^puerta de enlace IPv6: fe80::1 (por eth0)" <<< "$ifc"; then
  ok "[H-2] local.cfg de la partición del sistema llega al núcleo de lo instalado («… ip6=2001:db8:1:2::1/64»), la IPv6 se pone («Red: eth0: IPv6 2001:db8:1:2::1/64 (fija, ip6=); puerta fe80::1») e IFCONFIG la enseña: «$(grep -m1 '(global)' <<< "$ifc" | sed 's/^ *//')», «$(grep -m1 'puerta de enlace IPv6' <<< "$ifc")»"
else ko "[H-2] línea: $(SQ "$T/s1.txt" | grep -a '^Línea de órdenes' | tail -1 | cut -c1-120) | $(SQ "$T/s1.txt" | grep -a 'IPv6' | tail -2 | paste -sd '|' | cut -c1-200) | IFCONFIG: $(grep -E 'IPv6|puerta' <<< "$ifc" | paste -sd '|' | cut -c1-300)"; fi
# [menor] «salir» en una sesión SSH (con terminal) cierra la sesión, no apaga el servidor
printf 'salir\n' | timeout 60 ssh $SO -tt -i "$T/k" anamaria@127.0.0.1 > "$T/salir.txt" 2>&1
sleep 5
sv=$(shq anamaria@127.0.0.1 ver | tr -d '\r' | head -1)
if [ -n "$sv" ] && kill -0 "$QP" 2> /dev/null; then
  ok "[salir] «salir» por SSH (con terminal) cierra la sesión y el servidor sigue: otra sesión dice «$sv»; la ayuda de ORDENES ya no dice que apaga"
else ko "[salir] tras «salir» por SSH: «$sv»; QEMU $(kill -0 "$QP" 2> /dev/null && echo vivo || echo apagado); $(tail -c 300 "$T/salir.txt" | tr -d '\r' | paste -sd ' ')"; fi
# [H-1] los intentos de verdad sí vetan (5 con una llave que no vale), y se dice por la
# consola del VPS (lo último de este arranque: luego 10.0.2.2 ya no llega)
ssh-keygen -q -t ed25519 -N '' -f "$T/mala" -C mala
sleep 62   # (pasado el minuto: con las de antes, más de 10 en un minuto no se atienden ni cuentan)
for _ in 1 2 3 4 5; do timeout 30 ssh $SO -i "$T/mala" anamaria@127.0.0.1 true > /dev/null 2>&1; done
if esperaq "$T/s1.txt" "^SSHD: 10\.0\.2\.2, vetada 600 s en el cortafuegos \(5 intentos fallidos en [0-9]+ s\); no le contesta el SSH hasta entonces \(el ping y lo demás, sí" 20; then
  ok "[H-1] 5 intentos con una llave que no vale sí vetan 10.0.2.2, y la consola lo dice: «$(SQ "$T/s1.txt" | grep -a '^SSHD: 10.0.2.2, vetada' | tail -1 | cut -c1-160)»"
else ko "[H-1] el veto por la consola: $(SQ "$T/s1.txt" | grep -a 'veta' | tail -2 | paste -sd '|' | cut -c1-300)"; fi
# (Claude 1) el veto es SOLO para el SSH: vetada 10.0.2.2, el 22 no le contesta y el Panel
# (8443, nginx-panel) sí. (El ping no se mira: la red de usuario de QEMU no lleva ICMP de fuera
# adentro, y el cortafuegos de serie no contesta al ping)
v22=$(timeout 8 bash -c "exec 3<>/dev/tcp/127.0.0.1/$P22; head -c 8 <&3" 2> /dev/null)
vpa=$(curl -sk -m 20 -o /dev/null -w '%{http_code}' "https://127.0.0.1:$P84/")
if [ -z "$v22" ] && [ -n "$vpa" ] && [ "$vpa" != 000 ]; then
  ok "[veto] vetada 10.0.2.2 por SSHD, el 22 no le contesta y el Panel sí (HTTPS en el 8443: HTTP $vpa): el veto es solo para el puerto de SSH («veta=IP:600:22/tcp»)"
else ko "[veto] vetada 10.0.2.2: el 22 «$v22»; el Panel «$vpa»"; fi
para
if [ "$(cuentaq "$T/s1.txt" "La primera cuenta ya se ha creado \(en otra sesión\)")" -ge 1 ] && ! hayq "$T/s1.txt" "ENTRAR: la primera cuenta, «pepeconsola»" \
   && [ "$(mtype -i "$(casa_de "$D1")" ::.hispa/usuarios 2> /dev/null | grep -cv '^#')" = 1 ] && mtype -i "$(casa_de "$D1")" ::.hispa/usuarios | grep -q '^anamaria:'; then
  ok "[S-3] dos ENTRAR a la vez: con la guía ya en marcha por SSH, la consola intenta otra primera cuenta («Pepe Consola»): «La primera cuenta ya se ha creado (en otra sesión): entre con ella.»; en la base, solo «anamaria»"
else ko "[S-3] dos ENTRAR: $(SQ "$T/s1.txt" | grep -aE 'primera cuenta|ENTRAR' | tail -3 | paste -sd '|' | cut -c1-300) | base: $(mtype -i "$(casa_de "$D1")" ::.hispa/usuarios 2> /dev/null | cut -d: -f1 | paste -sd ' ')"; fi
if ! grep -q "ssh-ed25519" <<< "$k0" && grep -q "ssh-ed25519" <<< "$k1" && ! mtype -i "$(casa_de "$D1")" ::.ssh/authorized_keys > /dev/null 2>&1; then
  ok "[S-2] tras la primera cuenta, /casa/.ssh/authorized_keys ya no está (la llave pasó con la casa a /casa/anamaria/.ssh); «anamaria» (uid 1000, sin ADMIN) no puede volver a ponerla: creardir /casa/.ssh y escribir /casa/.ssh/authorized_keys, negados (en el disco, después, no está)"
else ko "[S-2] la llave de antes: en /casa/.ssh «${k0:0:40}»; en la cuenta «${k1:0:40}»; en el disco: $(mdir -i "$(casa_de "$D1")" ::.ssh 2>&1 | head -5 | paste -sd ' ') | $(cat "$T/s2-cd.txt" "$T/s2-es.txt" | paste -sd ' ' | cut -c1-200)"; fi
read -r ci2 cf2 <<< "$(parte "$D1" 4)"
dd if="$D1" of="$T/casa1.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci2 * 512)) count=$(((cf2 - ci2 + 1) * 512)) conv=sparse status=none
if [ $((cf2 - ci2 + 1)) -gt $((60000000)) ] && fsck.fat -n "$T/casa1.part" > "$T/fsck1.txt" 2>&1 && ! grep -qiE 'wrong|differ|dirty|lost|invalid' "$T/fsck1.txt"; then
  ok "[BIOS, virtio-scsi] tras apagar: la casa, de $(( (cf2 - ci2 + 1) / 2097152 )) GB (la GPT, al día hasta el final del disco); fsck.fat, bien ($(tail -1 "$T/fsck1.txt" | cut -c1-80))"
else ko "[BIOS, virtio-scsi] la casa tras apagar: $(( (cf2 - ci2 + 1) / 2048 )) MB; $(tail -3 "$T/fsck1.txt" | paste -sd ' ' | cut -c1-300)"; fi
rm -f "$T/casa1.part" "$T/casa.part"
# [S-1] en lo instalado, con la primera entrada hecha: si el archivo de cuentas no se puede
# leer, o no está, nadie entra por SSH (tampoco una llave puesta en /casa/.ssh: uid 0, nunca)
mmd -i "$(casa_de "$D1")" ::.ssh 2> /dev/null
mcopy -o -i "$(casa_de "$D1")" "$T/k.pub" ::.ssh/authorized_keys
mcopy -o -i "$(casa_de "$D1")" ::.hispa/usuarios "$T/usuarios.bak"
for caso in rota falta; do
  mdel -i "$(casa_de "$D1")" ::.hispa/usuarios 2> /dev/null; mrd -i "$(casa_de "$D1")" ::.hispa/usuarios 2> /dev/null
  [ $caso = rota ] && mmd -i "$(casa_de "$D1")" ::.hispa/usuarios     # (una carpeta donde va el archivo: no se puede leer)
  # shellcheck disable=SC2046
  maquina "$T/s1-$caso.txt" bios $RED $(SCSI "$D1")
  esperaq "$T/s1-$caso.txt" "servicios: «sshd» arranca" 300; sleep 5
  o1=""; o2=""
  for _ in 1 2 3; do o1=$(timeout 60 ssh $SO -i "$T/k" admin@127.0.0.1 "mostrar /etc/hostname" < /dev/null 2>&1); grep -q "hostname\|vps-prueba\|SSHD\|closed\|reset\|denied" <<< "$o1" && break; sleep 5; done
  o2=$(timeout 60 ssh $SO -i "$T/k" anamaria@127.0.0.1 "mostrar /etc/hostname" < /dev/null 2>&1)
  para
  if ! grep -q "vps-prueba" <<< "$o1$o2"; then
    ok "[S-1] con el archivo de cuentas $( [ $caso = rota ] && echo 'que no se puede leer (una carpeta en su sitio)' || echo 'quitado (y la primera entrada ya hecha)'), y una llave puesta en /casa/.ssh/authorized_keys: nadie entra por SSH (ni «admin» con esa llave, ni «anamaria»): «$(grep -v Warning <<< "$o1" | head -1 | tr -d '\r' | cut -c1-80)»"
  else ko "[S-1] ($caso) entra: «$(paste -sd '|' <<< "$o1" | cut -c1-200)» «$(paste -sd '|' <<< "$o2" | cut -c1-100)»"; fi
done
mrd -i "$(casa_de "$D1")" ::.hispa/usuarios 2> /dev/null; mcopy -o -i "$(casa_de "$D1")" "$T/usuarios.bak" ::.hispa/usuarios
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
# 4 b. [H-3] la primera entrada por SSH sin paquetes (no se reinicia): al acabar, ENTRAR cierra
# la sesión; nunca «Hispa-64: entrar. Usuario/Contraseña» (la entrada de la consola) por SSH
D3=$T/vps-h3.img; vuelca "$D3" llave
rm -f "$T/kh"
# shellcheck disable=SC2046
maquina "$T/s-h3.txt" bios $RED $(SCSI "$D3")
esperaq "$T/s-h3.txt" "servicios: «sshd» arranca" 300; sleep 3
SIN_PAQ=1 python3 -I "$AQUI/programas/servidor/pruebas/guia_ssh.py" "$P22" "$T/k" "$T/kh" "Eva Sin" "$CL" "vps-h3" > "$T/guia-h3.txt" 2>&1
g3=$(tr -d '\r' < "$T/guia-h3.txt")
para
# (Claude 1) y con «n» a «¿Solo con llave?», el aviso de que SSH con contraseña no lleva segundo factor
if grep -q "^  AVISO: SSH con contraseña NO lleva segundo factor: el 2FA del paso 2 es solo" <<< "$g3"; then
  ok "[2FA] en la guía, SSH también con contraseña: «AVISO: SSH con contraseña NO lleva segundo factor: el 2FA del paso 2 es solo para el Panel…»"
else ko "[2FA] el aviso de la contraseña sin segundo factor: $(grep -aE 'llave|AVISO' <<< "$g3" | tail -4 | paste -sd '|' | cut -c1-300)"; fi
if grep -q "^guia_ssh: bien (sin paquetes: la sesión se cierra)" <<< "$g3" && grep -q "^ENTRAR: la primera entrada está hecha. Vuelva a entrar con su cuenta y su llave: ssh evasin@" <<< "$g3"; then
  ok "[H-3] la primera entrada por SSH sin paquetes (sin reinicio): «ENTRAR: la primera entrada está hecha. Vuelva a entrar con su cuenta y su llave: ssh evasin@ESTE-EQUIPO», y la sesión se cierra; ni «Hispa-64: entrar» ni «Usuario:» por SSH"
else ko "[H-3] $(grep -aE 'guia_ssh|ENTRAR|entrar|Usuario|Paso' <<< "$g3" | tail -6 | paste -sd '|' | cut -c1-500)"; fi
rm -f "$D3"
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
# 6. [C-1] la luz se va a medias de agrandar la casa: tras cada paso (1, las entradas de la
# copia de la GPT al final; 2, su cabecera; 3, la cabecera y las entradas de delante; 4, el
# arranque del FAT32; 5, su copia), «prueba=cortecasaN» para en seco, se mata QEMU (kill -9:
# lo escrito, escrito), y se arranca otra vez, ya como lo instalado, del disco: la GPT bien,
# la casa entera (fsck.fat), y crecida hasta el final. (Lo instalado no atiende «prueba=»:
# el primer arranque es el núcleo de la propia imagen, /boot/A/HISPA64.BIN, por multiboot,
# con la casa del disco: «casa=virtio0p4»)
read -r si sf <<< "$(parte "$IMG" 3)"
mcopy -o -i "$IMG@@$((si * 512))" ::boot/A/HISPA64.BIN "$T/HISPA64.BIN" && mcopy -o -i "$IMG@@$((si * 512))" ::boot/A/HISPA64.SIM "$T/HISPA64.SIM"
cortes() {   # BUS (BLK|NVME|USB|SATA) CASA (su nombre en Discos64)
local bus=$1 nc=$2 n
for n in 1 2 3 4 5; do
  D=$T/vps-corte.img; vuelca "$D"
  # shellcheck disable=SC2046
  AP=(-append "sinmusl sinpruebas casa=$nc prueba=cortecasa$n")
  maquina "$T/sc$n.txt" bios -nic none $($bus "$D") -kernel "$T/HISPA64.BIN" -initrd "$T/HISPA64.SIM"
  AP=()
  c1=no; esperaq "$T/sc$n.txt" "^prueba: corte de luz tras el paso $n de agrandar la casa" 300 && c1=si
  kill -9 -- -"$QP" 2> /dev/null; wait "$QP" 2> /dev/null; QP=""
  # shellcheck disable=SC2046
  maquina "$T/sd$n.txt" bios -nic none $($bus "$D")
  esperaq "$T/sd$n.txt" "Bienvenido a Hispa-Servidor" 300; b=$?
  para
  read -r ci3 cf3 <<< "$(parte "$D" 4)"
  dd if="$D" of="$T/casa3.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci3 * 512)) count=$(((cf3 - ci3 + 1) * 512)) conv=sparse status=none
  g=$(sgdisk -v "$D" 2>&1 | tr '\n' ' ')
  fk=no; fsck.fat -n "$T/casa3.part" > "$T/fsckc$n.txt" 2>&1 && ! grep -qiE 'wrong|differ|dirty|lost|invalid' "$T/fsckc$n.txt" && fk=si
  tot=$(python3 -I -c 'import struct,sys; b=open(sys.argv[1],"rb"); x=b.read(512); b.seek(6*512); y=b.read(512); print(struct.unpack_from("<I",x,32)[0], struct.unpack_from("<I",y,32)[0])' "$T/casa3.part")
  read -r t0 t6 <<< "$tot"
  dice=$(SQ "$T/sd$n.txt" | grep -a '^Casa: ' | grep -aE 'crece|copia del arranque|no crece|no se ha' | sed 's/^Casa: //' | paste -sd '|' | cut -c1-300)
  if [ $c1 = si ] && [ $b = 0 ] && grep -q "No problems found" <<< "$g" && [ $fk = si ] && [ "$t0" = "$t6" ] && [ $((cf3 - ci3 + 1)) -gt 70000000 ] && [ "$t0" -gt 70000000 ]; then
    ok "[C-1, $bus, corte $n] la luz se va tras el paso $n de agrandar la casa; al arrancar otra vez: la GPT, bien (sgdisk -v), la casa de $(( (cf3 - ci3 + 1) / 2097152 )) GB y su FAT32 de $((t0 / 2097152)) GB (el arranque y su copia, iguales), fsck.fat bien; dijo: «$dice»"
  else ko "[C-1, $bus, corte $n] cortado: $c1; arranca: $b; GPT: ${g:0:200}; casa $((cf3 - ci3 + 1)) sectores; FAT $t0/$t6; fsck $fk ($(tail -2 "$T/fsckc$n.txt" | paste -sd ' ' | cut -c1-200)); «$dice»"; fi
  rm -f "$D" "$T/casa3.part"
done
}
# 6 b. [C-7] la casa que crece también en un NVMe, una memoria USB (xHCI) y un disco SATA
# (AHCI) mayores que la imagen (la escritura de 33 sectores de gpt_agranda, desde una zona
# alineada a 4 KB: nvme_es la pide); y los cinco cortes, en virtio-blk y en NVMe
NVME() { echo "-drive file=$1,if=none,id=d0,format=raw -device nvme,drive=d0,serial=hispa0,bus=rp6,bootindex=1"; }
USB() { echo "-drive file=$1,if=none,id=d0,format=raw -device qemu-xhci,id=xu,bus=rp7 -device usb-storage,drive=d0,bus=xu.0,bootindex=1"; }
SATA() { echo "-drive file=$1,if=none,id=d0,format=raw -device ide-hd,drive=d0,bus=ide.0,bootindex=1"; }
nc_nvme=""
for bus in NVME USB SATA; do
  D=$T/vps-$bus.img; vuelca "$D"
  # shellcheck disable=SC2046
  maquina "$T/s8-$bus.txt" bios -nic none $($bus "$D")
  esperaq "$T/s8-$bus.txt" "Bienvenido a Hispa-Servidor" 300; b=$?
  para
  nc=$(SQ "$T/s8-$bus.txt" | grep -a "^Casa: la partición .* crece" | head -1 | sed 's/^Casa: la partición \([^ ]*\) .*/\1/')
  [ $bus = NVME ] && nc_nvme=$nc
  read -r ci8 cf8 <<< "$(parte "$D" 4)"
  dd if="$D" of="$T/casa8.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci8 * 512)) count=$(((cf8 - ci8 + 1) * 512)) conv=sparse status=none
  g=$(sgdisk -v "$D" 2>&1 | tr '\n' ' ')
  fk=no; fsck.fat -n "$T/casa8.part" > "$T/fsck8.txt" 2>&1 && ! grep -qiE 'wrong|differ|dirty|lost|invalid' "$T/fsck8.txt" && fk=si
  dice=$(SQ "$T/s8-$bus.txt" | grep -a '^Casa: ' | grep -a 'crece' | sed 's/^Casa: //' | paste -sd '|' | cut -c1-300)
  if [ $b = 0 ] && [ -n "$nc" ] && hayq "$T/s8-$bus.txt" "^Casa: el FAT32 crece" && grep -q "No problems found" <<< "$g" && [ $fk = si ] && [ $((cf8 - ci8 + 1)) -gt 70000000 ]; then
    ok "[C-7, $bus] la imagen volcada en un disco $bus de 38 GB arranca por la BIOS y la casa ($nc) crece: «$dice»; tras apagar, la GPT bien (sgdisk -v), la casa de $(( (cf8 - ci8 + 1) / 2097152 )) GB, fsck.fat bien"
  else ko "[C-7, $bus] arranca: $b; casa «$nc»; $(SQ "$T/s8-$bus.txt" | grep -aE '^Casa|^Cargador|NVMe|USB|SATA|parado|MAL' | tail -5 | paste -sd '|' | cut -c1-400); GPT: ${g:0:160}; fsck $fk"; fi
  rm -f "$D" "$T/casa8.part"
done
cortes BLK virtio0p4
if [ -n "$nc_nvme" ]; then cortes NVME "$nc_nvme"; else ko "[C-7] los cortes en NVMe: no se sabe el nombre de la casa (el arranque normal no creció)"; fi
# 7. [C-2] una GPT con la cabecera de delante de un tamaño enorme (0x7FFFFFF0: su CRC no
# se puede ni calcular) y la copia buena al final: arranca con la copia, no se toca nada
# (ni parada ni escritura); [C-4] un FAT32 con fsz = 0 en la casa: no se monta, no crece
D=$T/vps-c2.img; vuelca "$D"
TOT=$(( $(stat -c %s "$D") / 512 )); IMS=$(( $(stat -c %s "$IMG") / 512 ))
dd if="$IMG" of="$D" bs=512 skip=$((IMS - 33)) seek=$((TOT - 33)) count=33 conv=notrunc status=none
printf '\xf0\xff\xff\x7f' | dd of="$D" bs=1 seek=$((512 + 12)) conv=notrunc status=none
dd if="$D" of="$T/c2-antes" bs=512 count=34 status=none; dd if="$D" of="$T/c2-antes-fin" bs=512 skip=$((TOT - 33)) status=none
# shellcheck disable=SC2046
maquina "$T/s-c2.txt" bios -nic none $(BLK "$D")
esperaq "$T/s-c2.txt" "Bienvenido a Hispa-Servidor" 300; b=$?
para
dd if="$D" of="$T/c2-despues" bs=512 count=34 status=none; dd if="$D" of="$T/c2-despues-fin" bs=512 skip=$((TOT - 33)) status=none
if [ $b = 0 ] && ! hayq "$T/s-c2.txt" "^Casa: la partición .* crece" && cmp -s "$T/c2-antes" "$T/c2-despues" && cmp -s "$T/c2-antes-fin" "$T/c2-despues-fin" && hayq "$T/s-c2.txt" "^Casa: /casa es virtio0p4"; then
  ok "[C-2] la cabecera de delante con un tamaño de 0x7FFFFFF0 (la copia, buena, al final): arranca con la copia y la casa, sin parada; la casa no crece y la GPT no se toca (los 34 primeros sectores y los 33 últimos, iguales)"
else ko "[C-2] arranca: $b; $(SQ "$T/s-c2.txt" | grep -aE '^Casa|^Discos|GPT|parado|Excep' | tail -4 | paste -sd '|' | cut -c1-400); delante igual: $(cmp -s "$T/c2-antes" "$T/c2-despues" && echo si || echo no); final igual: $(cmp -s "$T/c2-antes-fin" "$T/c2-despues-fin" && echo si || echo no)"; fi
rm -f "$D" "$T"/c2-*
D=$T/vps-c4.img; vuelca "$D"
read -r ci4 cf4 <<< "$(parte "$D" 4)"
for sec in 0 6; do printf '\0\0\0\0' | dd of="$D" bs=1 seek=$(( (ci4 + sec) * 512 + 36 )) conv=notrunc status=none; done
# shellcheck disable=SC2046
maquina "$T/s-c4.txt" bios -nic none $(BLK "$D")
esperaq "$T/s-c4.txt" "no hay casa en el disco" 300; b=$?
para
read -r ci5 cf5 <<< "$(parte "$D" 4)"
if [ $b = 0 ] && ! hayq "$T/s-c4.txt" "^Casa: /casa es" && ! hayq "$T/s-c4.txt" "^Casa: .*crece" && [ "$cf5" = "$cf4" ]; then
  ok "[C-4] la casa con fsz = 0 (el arranque y su copia): el montaje la rechaza, no crece nada (la partición, igual), sin parada; ENTRAR: «no hay casa en el disco»"
else ko "[C-4] $b; $(SQ "$T/s-c4.txt" | grep -aE '^Casa|crece|casa en el disco|parado|Excep' | tail -4 | paste -sd '|' | cut -c1-400); p4 $cf4 → $cf5"; fi
rm -f "$D"
rm -f "$D1" "$T/casa0.part" "$T/vars.fd"
echo "vps: $BIEN bien, $MAL mal"
