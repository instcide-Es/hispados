#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_vps_panel.sh T ISO [IMAGEN] - Hispa-Servidor en un VPS CON el
# Panel a la vista de Internet (docs/64/PANEL.md, «El Panel en un VPS»): la
# imagen ya instalada (imagen_vps.sh; o IMAGEN, una ya hecha) en una máquina
# como la de Hetzner Cloud (cx23: q35, SeaBIOS, 2 procesadores, 4 GB, todo
# virtio solo de hoy detrás de puertos raíz de PCIe), como en pruebas_vps64.sh.
#   A. La primera entrada guiada por SSH con el Panel «desde cualquier sitio»
#      (la 3 y «SI»); tras reiniciar: nginx-panel en marcha, la configuración
#      con los topes, el puerto del panel abierto a todos, TLS 1.3 con
#      X25519MLKEM768, la huella con «PANEL huella» SIN ADMIN (la misma que da
#      el certificado que sirve nginx), y desde fuera (prueba_vps_panel.py
#      completo): las cabeceras, entrar con contraseña y 2FA, la galleta, otro
#      Origin y sin CSRF no, y los topes de nginx (cuerpo, plazos, conexiones y
#      entradas por IP).
#   A2. Una configuración del nginx del panel de antes (sin los topes, como en
#      un servidor que se actualiza): al arrancar, el ayudante la pone al día y
#      se sigue entrando; luego, contraseñas malas: la IP vetada entera (ni el
#      8443 ni SSH le contestan).
#   B. Como el cx23: la primera entrada SIN paquetes (el Panel solo por
#      Tailscale, sin nginx: desde fuera, el 8443 ni contesta); después,
#      panel_vps.sh CUENTA@EQUIPO todos (instala nginx del CD, reinicia,
#      ADMIN PANEL nginx, ADMIN PANEL desde todos, la huella) y se entra con
#      la contraseña y el 2FA; con tráfico, «ADMIN PANEL nginx» otra vez (una
#      recarga): sigue abierto a todos, nadie se cae (K-1: las zonas de memoria
#      compartida de nginx, la caché de sesiones de TLS y los topes por IP, se
#      heredan en la recarga), se sigue entrando y los topes siguen dando 429.
#   C. (mTLS) En la máquina de B: sin ADMIN no se emite; la autoridad y dos
#      certificados (bajados por SFTP); «exigido»: sin certificado ni la
#      página, con uno bueno se entra, de otra autoridad y TLS 1.2 no, la
#      cabecera falsa no cuenta; revocar uno (nginx recargado); el registro
#      con el certificado; y vuelta a «apagado».
#   D. (E0) Las cuentas, con USUARIOS por SSH: dos «crea» cruzados (uno
#      parado en la pregunta de la contraseña) dejan las dos cuentas; un
#      nombre visible con «:», no; «2fa-quita» de un nombre que no existe;
#      «USUARIOS borra» quita lo del Panel en el momento.
#   E. (E0-1) Con la base de cuentas dañada, el servidor no ofrece crear la
#      cuenta del administrador en la consola, y por SSH no entra nadie.
# Última línea: «vps-panel: N bien, M mal». Pesa: unos 20 minutos con KVM.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:?uso: pruebas_vps_panel.sh T ISO [IMAGEN]}; ISO=${2:?uso: pruebas_vps_panel.sh T ISO [IMAGEN]}; IMG=${3:-}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
SQ() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hayq() { SQ "$1" | grep -qE -- "$2"; }
cuentaq() { SQ "$1" | grep -cE -- "$2"; }
esperaq() { local k; for k in $(seq 1 $(($3 * 2))); do hayq "$1" "$2" && return 0; [ -n "${QP:-}" ] && ! kill -0 "$QP" 2> /dev/null && return 1; sleep 0.5; done; return 1; }
esperan() { local k; for k in $(seq 1 $(($4 * 2))); do [ "$(cuentaq "$1" "$2")" -ge "$3" ] && return 0; [ -n "${QP:-}" ] && ! kill -0 "$QP" 2> /dev/null && return 1; sleep 0.5; done; return 1; }
monq() { python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall((sys.argv[2] + '\n').encode()); time.sleep(0.5)" "$MQ" "$1" 2> /dev/null; }
para() { [ -n "${QP:-}" ] || return 0; monq system_powerdown; local k; for k in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done; kill -- -"$QP" 2> /dev/null; wait "$QP" 2> /dev/null; QP=""; }
trap 'para' EXIT
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm"
echo "== Hispa-Servidor en un VPS con el Panel a la vista de Internet =="
# la imagen
if [ -z "$IMG" ]; then
  t0=$(date +%s)
  if bash "$AQUI/imagen_vps.sh" "$ISO" "$T/img" 4G > "$T/img.txt" 2>&1; then
    ok "imagen_vps.sh (en $(( $(date +%s) - t0 )) s): $(grep -a '^INSTALAR: instalado en' "$T/img.txt" | cut -c1-120)"
  else ko "imagen_vps.sh: $(tail -6 "$T/img.txt" | paste -sd '|' | cut -c1-600)"; echo "vps-panel: $BIEN bien, $MAL mal"; exit 1; fi
  IMG=$(ls "$T"/img/hispa-servidor-vps*.img 2> /dev/null | head -1)
fi
[ -s "$IMG" ] || { ko "no está la imagen «$IMG»"; echo "vps-panel: $BIEN bien, $MAL mal"; exit 1; }
parte() { sgdisk -i "$2" "$1" 2> /dev/null | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}'; }
read -r ci cf <<< "$(parte "$IMG" 4)"
ssh-keygen -q -t ed25519 -N '' -f "$T/k" -C 'vps-panel@prueba' <<< y > /dev/null 2>&1
vuelca() {   # DISCO: la imagen al principio de 38 GB, con la llave en la casa (como desde el rescate)
  rm -f "$1"; truncate -s 38G "$1"
  dd if="$IMG" of="$1" bs=4M conv=notrunc,sparse status=none
  dd if="$1" of="$T/casa.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci * 512)) count=$(((cf - ci + 1) * 512)) conv=sparse status=none
  mmd -i "$T/casa.part" ::.ssh 2> /dev/null
  mcopy -o -i "$T/casa.part" "$T/k.pub" ::.ssh/authorized_keys
  dd if="$T/casa.part" of="$1" bs=4M oflag=seek_bytes seek=$((ci * 512)) conv=notrunc status=none
  rm -f "$T/casa.part"
}
casa_de() { echo "$1@@$(( $(parte "$1" 4 | cut -d' ' -f1) * 512 ))"; }
RP="-device pcie-root-port,id=rp1,bus=pcie.0,chassis=1,addr=2.0,multifunction=on"
for k in 2 3 4 5 6 7 8; do RP="$RP -device pcie-root-port,id=rp$k,bus=pcie.0,chassis=$k,addr=2.$((k - 1))"; done
EXTRA="-device virtio-vga -device qemu-xhci,bus=rp2 -device virtio-serial-pci,disable-legacy=on,bus=rp3 -device virtio-balloon-pci,disable-legacy=on,bus=rp4 -device virtio-rng-pci,disable-legacy=on,bus=rp5"
P22=$((20000 + RANDOM % 20000)); P84=$((P22 + 1))
RED="-device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0,restrict=on,ipv6=off,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P84-:8443"
SCSI() { echo "-device virtio-scsi-pci,disable-legacy=on,id=vs,bus=rp6 -drive file=$1,if=none,id=d0,format=raw -device scsi-hd,drive=d0,bus=vs.0"; }
MQ=$T/mon.sock
maquina() {   # SALIDA DISCO
  rm -f "$1" "$MQ"
  # shellcheck disable=SC2086,SC2046
  setsid timeout 2400 qemu-system-x86_64 $KV -machine q35 -cpu max -smp 2 -m 4096 -display none -serial file:"$1" -monitor unix:"$MQ",server,nowait \
    -rtc base=utc $RP $EXTRA $RED $(SCSI "$2") > "$1.qemu" 2>&1 &
  QP=$!
}
SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$T/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -o IdentitiesOnly=yes -p $P22"
shq() { timeout 120 ssh $SO -i "$T/k" "$@" < /dev/null 2>> "$T/ssh-err.txt"; }
contesta() { python3 -I -c "
import socket, sys
s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), 6); s.settimeout(6)
try:
    s.sendall(b'\\x16\\x03\\x01\\x00\\x05hola!')
    d = s.recv(64)
except Exception:
    d = b''
print('si' if d else 'no')" "$1" 2> /dev/null || echo no; }
# hasta que estén en marcha los del panel (pocas conexiones: SSHD atiende 10 por minuto desde una IP)
en_marcha() {   # CUENTA
  local st="" k
  for k in $(seq 1 40); do
    st=$(shq "$1@127.0.0.1" SERVICIO | tr -d '\r')
    grep -q "^panel  *en marcha" <<< "$st" && grep -q "^nginx-panel  *en marcha" <<< "$st" && grep -q "^panel-ayudante  *en marcha" <<< "$st" && break
    sleep 8
  done
  echo "$st"
}
huella_servida() { echo | timeout 20 openssl s_client -connect "127.0.0.1:$P84" 2> /dev/null | openssl x509 -noout -fingerprint -sha256 2> /dev/null | sed 's/^.*=//'; }
CL='Cla\ve-ñ@9x'
PY=$AQUI/programas/servidor/pruebas

# ---------- A. la primera entrada con el Panel desde Internet ----------
D1=$T/vpsA.img; vuelca "$D1"
maquina "$T/sA.txt" "$D1"
if esperaq "$T/sA.txt" "Bienvenido a Hispa-Servidor" 300; then
  ok "[A] la imagen volcada arranca en la máquina como el cx23 (BIOS, virtio-scsi y virtio-net solo de hoy) y llega a la primera entrada"
else ko "[A] el arranque: $(SQ "$T/sA.txt" | grep -aE '^Cargador|^Línea|^virtio|Red: 0|Bienvenido|MAL|parado' | tail -5 | paste -sd '|' | cut -c1-500)"; fi
c84=$(contesta $P84)
PANEL_DESDE=3 python3 -I "$PY/guia_ssh.py" "$P22" "$T/k" "$T/kh" "Ana María" "$CL" "vps-panel" > "$T/guiaA.txt" 2>&1
gA=$(tr -d '\r' < "$T/guiaA.txt")
SEC=$(grep -oE "O escriba a mano este secreto: [A-Z2-7 ]+" <<< "$gA" | head -1 | sed 's/^.*secreto: //; s/ *$//')
if grep -q "^guia_ssh: bien" <<< "$gA" && grep -q "El Panel: desde cualquier sitio (Internet)" <<< "$gA" && grep -q "Para confirmarlo, escriba SI" <<< "$gA" \
   && grep -q "ssh anamaria@IP-DEL-SERVIDOR PANEL huella" <<< "$gA" && grep -q "ADMIN TAILSCALE conectar" <<< "$gA" && [ -n "$SEC" ] && [ "$c84" = no ]; then
  ok "[A] la primera entrada guiada por SSH con el Panel «desde cualquier sitio» (la 3 y «SI»), nginx y php del CD; la guía dice cómo ver la huella por SSH sin ADMIN y lo de Tailscale; antes de ella, el 8443 ni contesta"
else ko "[A] la guía: 8443 antes «$c84»; $(grep -aE 'guia_ssh|Paso 6|El Panel|SI|huella|MAL' <<< "$gA" | tail -8 | paste -sd '|' | cut -c1-700)"; fi
if esperan "$T/sA.txt" "^Línea de órdenes: servidor rapido sistema=" 2 300; then
  st=$(en_marcha anamaria)
  sleep 61   # (SSHD: 10 conexiones por minuto desde una IP)
  if grep -q "^nginx-panel  *en marcha" <<< "$st" && grep -q "^panel  *en marcha" <<< "$st"; then
    ok "[A] tras reiniciar: panel, panel-ayudante y nginx-panel en marcha"
  else ko "[A] tras reiniciar: $(paste -sd '|' <<< "$st" | cut -c1-400) | $(tail -2 "$T/ssh-err.txt" | paste -sd ' ')"; fi
else ko "[A] no vuelve a arrancar tras la guía: $(SQ "$T/sA.txt" | grep -aE '^Línea|Reinici|MAL|parado' | tail -4 | paste -sd '|')"; fi
conf=$(shq anamaria@127.0.0.1 "mostrar /casa/.conf/nginx-panel/nginx.conf" | tr -d '\r')
if grep -q "limit_conn hispa_panel_con 20;" <<< "$conf" && grep -q "limit_req zone=hispa_panel_entra burst=6 nodelay;" <<< "$conf" && grep -q "ssl_session_cache shared:PANEL:1m;" <<< "$conf" \
   && grep -q "limit_req zone=hispa_panel_api burst=40 nodelay;" <<< "$conf" && grep -q "client_header_timeout 10s;" <<< "$conf" \
   && grep -q "client_max_body_size 64k;" <<< "$conf" && grep -qF 'location = /api/archivo-sube {' <<< "$conf" \
   && grep -q "auth_request /_hispa/puede-archivo-sube;" <<< "$conf" && grep -q "auth_request /_hispa/puede-importa;" <<< "$conf" \
   && [ "$(grep -c "client_max_body_size 33555456;" <<< "$conf")" = 4 ] && [ "$(grep -c "error_page 413 = @hispa_sube_413;" <<< "$conf")" = 2 ]; then
  ok "[A] la configuración del nginx del panel (la lee cualquiera; la escribe el ayudante): limit_conn 20 por IP, limit_req de la API y de las entradas, la caché de sesiones de TLS compartida (K-1 arreglado: las zonas de memoria compartida, otra vez), plazos cortos (client_header_timeout 10s...), 64 KB de cuerpo salvo las dos subidas, y en ellas auth_request antes de leer el cuerpo (PV-5) y el tope de PANELD (32 MB + 1 KB, 413 en JSON)"
else ko "[A] la configuración del nginx del panel: $(grep -cE 'limit_|timeout|client_max' <<< "$conf") líneas de topes; $(head -c 300 <<< "$conf" | paste -sd ' ')"; fi
adm() { HISPA_CLAVE=$CL ADMIN_PLAZO=120 timeout 150 python3 -I "$PY/admin_ssh.py" "$P22" "$T/k" "$1" "$2" "${@:3}" 2>&1 | tr -d '\r'; }
cfo=$(adm "$T/kh" anamaria@127.0.0.1 BUSYBOX cat /dev/cortafuegos)
if grep -q "8443/tcp:todos" <<< "$cfo"; then
  ok "[A] en el cortafuegos del núcleo (/dev/cortafuegos), el puerto del panel abierto a todos: «$(grep -oE '[a-z]*=?[^ =]*8443/tcp:todos' <<< "$cfo" | head -1)»"
else ko "[A] el puerto del panel en el cortafuegos: «$(grep -o '[^ ]*8443[^ ]*' <<< "$cfo" | head -3 | paste -sd ' ')» | $(grep -v '^panel\|ADMIN' <<< "$cfo" | head -c 300 | paste -sd ' ')"; fi
sleep 30
hu=$(shq anamaria@127.0.0.1 "PANEL huella" | tr -d '\r' | grep -oE '([0-9A-F]{2}:){31}[0-9A-F]{2}' | head -1)
hc=$(huella_servida)
if [ -n "$hu" ] && [ "$hu" = "$hc" ]; then
  ok "[A] «PANEL huella» por SSH, sin ADMIN (la cuenta no ve la carpeta del uid 150: lee /casa/.conf/nginx-panel/huella.txt), es la del certificado que sirve nginx en el 8443 (${hu:0:23}…)"
else ko "[A] la huella: por SSH «$hu»; la servida «$hc»; $(shq anamaria@127.0.0.1 'PANEL huella' | head -3 | paste -sd ' ')"; fi
# (PV-3) «PANEL huella» sin ADMIN, de huella.txt (la cuenta no puede leer el
# certificado: la carpeta es del uid 150), y solo si es una huella entera: con
# otra cosa dentro (en minúsculas), «no es de fiar». (Dueños y permisos: los
# discos de Hispa-64 no los guardan —chown y chmod no hacen nada, sistema.cas—;
# eso lo mira la prueba del anfitrión)
sleep 61
lee=$(shq anamaria@127.0.0.1 "mostrar /casa/.servicios/nginx-panel/fullchain.pem" | tr -d '\r' | grep -c "BEGIN CERTIFICATE")
printf '%s\n' "$(tr 'A-F' 'a-f' <<< "$hc")" > "$T/huella-mala.txt"
timeout 60 scp -q -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$T/kh -o BatchMode=yes -o IdentitiesOnly=yes -P $P22 -i "$T/k" "$T/huella-mala.txt" anamaria@127.0.0.1:huella-mala.txt
adm "$T/kh" anamaria@127.0.0.1 BUSYBOX cp /casa/.conf/nginx-panel/huella.txt /casa/anamaria/huella-bien.txt > /dev/null
adm "$T/kh" anamaria@127.0.0.1 BUSYBOX cp /casa/anamaria/huella-mala.txt /casa/.conf/nginx-panel/huella.txt > /dev/null
sleep 61
hum=$(shq anamaria@127.0.0.1 "PANEL huella" | tr -d '\r')
mm=$(shq anamaria@127.0.0.1 "mostrar /casa/.conf/nginx-panel/huella.txt" | tr -d '\r' | head -1)
adm "$T/kh" anamaria@127.0.0.1 BUSYBOX cp /casa/anamaria/huella-bien.txt /casa/.conf/nginx-panel/huella.txt > /dev/null
hu0=$(shq anamaria@127.0.0.1 "PANEL huella" | tr -d '\r' | grep -oE '([0-9A-F]{2}:){31}[0-9A-F]{2}' | head -1)
if [ "${lee:-1}" = 0 ] && grep -q "$(tr 'A-F' 'a-f' <<< "${hc:3:5}")" <<< "$mm" && ! grep -qiE '([0-9a-f]{2}:){31}' <<< "$hum" && grep -q "no es de fiar" <<< "$hum" && [ "$hu0" = "$hc" ]; then
  ok "[A] PV-3: la cuenta no puede leer el certificado (la carpeta del uid 150) y «PANEL huella» sale de huella.txt; con una huella mal escrita dentro (en minúsculas), «no es de fiar»; la buena otra vez, sí"
else ko "[A] PV-3: lee el certificado: $lee; dentro «$mm» → «$(head -c 200 <<< "$hum" | paste -sd ' ')»; la buena otra vez «$hu0»"; fi
sleep 61
# (PV-3, la pieza que lo sostiene) una cuenta normal no puede crear, renombrar
# ni enlazar nada en /casa/.conf ni en su nginx-panel: si un día chmod/chown
# hacen algo o cambia el disco, esto avisa
for o in "BUSYBOX touch /casa/.conf/nginx-panel/x-cuenta" "BUSYBOX mkdir /casa/.conf/y-cuenta" \
         "BUSYBOX mv /casa/.conf/nginx-panel /casa/.conf/np-cuenta" "BUSYBOX ln -s /casa/anamaria /casa/.conf/z-cuenta"; do
  shq anamaria@127.0.0.1 "$o" > /dev/null 2>&1
done
sleep 61
lc=$(shq anamaria@127.0.0.1 "BUSYBOX ls -a /casa/.conf/ /casa/.conf/nginx-panel/" | tr -d '\r')
if grep -qx "nginx-panel" <<< "$lc" && grep -qx "huella.txt" <<< "$lc" && ! grep -qE "x-cuenta|y-cuenta|np-cuenta|z-cuenta" <<< "$lc"; then
  ok "[A] PV-3: una cuenta normal no puede crear (touch, mkdir), renombrar (mv de nginx-panel) ni enlazar (ln -s) nada en /casa/.conf: todo sigue como estaba"
else ko "[A] PV-3: lo que la cuenta ha dejado en /casa/.conf: $(paste -sd ' ' <<< "$lc" | cut -c1-400)"; fi
sleep 61
grupo=$(echo | timeout 20 openssl s_client -connect "127.0.0.1:$P84" -groups X25519MLKEM768 2>&1 | grep -aE "Negotiated TLS1.3 group|Server Temp Key|^ *Protocol" | paste -sd ' ')
if grep -q "X25519MLKEM768" <<< "$grupo"; then ok "[A] TLS 1.3 poscuántico en el panel: «$(sed 's/  */ /g' <<< "$grupo" | cut -c1-120)»"
else ko "[A] el grupo de TLS: «$grupo» (OpenSSL del anfitrión: $(openssl version))"; fi
python3 -I "$PY/prueba_vps_panel.py" completo "https://127.0.0.1:$P84" "$SEC" "$CL" anamaria > "$T/pyA.txt" 2>&1
sed 's/^  bien: /  bien: [A] /; s/^  MAL:  /  MAL:  [A] /' "$T/pyA.txt" | grep -E "^  (bien|MAL)"
BIEN=$((BIEN + $(grep -c "^  bien:" "$T/pyA.txt"))); MAL=$((MAL + $(grep -c "^  MAL:" "$T/pyA.txt")))
grep -q "^vps-panel:" "$T/pyA.txt" || ko "[A] prueba_vps_panel.py no acaba: $(tail -3 "$T/pyA.txt" | paste -sd '|' | cut -c1-400)"
para

# ---------- A2. una configuración de antes; y el veto, de toda la IP ----------
# (en la casa, apagada: el nginx.conf de antes, sin los topes, como el de un servidor que se actualiza)
mcopy -o -i "$(casa_de "$D1")" ::.conf/nginx-panel/nginx.conf "$T/nginx-nuevo.conf"
grep -vE "limit_|_timeout|keepalive_|reset_timedout|client_header_buffer|large_client|^ *#" "$T/nginx-nuevo.conf" > "$T/nginx-viejo.conf"
mcopy -o -i "$(casa_de "$D1")" "$T/nginx-viejo.conf" ::.conf/nginx-panel/nginx.conf
maquina "$T/sA2.txt" "$D1"
esperaq "$T/sA2.txt" "^Línea de órdenes: servidor rapido sistema=" 300
st=$(en_marcha anamaria)
sleep 61
conf2=$(shq anamaria@127.0.0.1 "mostrar /casa/.conf/nginx-panel/nginx.conf" | tr -d '\r')
rg=$(adm "$T/kh" anamaria@127.0.0.1 BUSYBOX grep -a arrancar:.la.configuraci /casa/.hispa/registro/panel-ayudante.log | grep -a "al arrancar: la configuración" | tail -1)
[ -n "$rg" ] || rg=$(SQ "$T/sA2.txt" | grep -a "al arrancar: la configuración del nginx del panel" | tail -1)
if grep -q "limit_conn hispa_panel_con 20;" <<< "$conf2" && cmp -s <(printf '%s\n' "$conf2") <(tr -d '\r' < "$T/nginx-nuevo.conf") && grep -q "al día" <<< "$rg"; then
  ok "[A2] con la configuración de antes (sin topes) en la casa, al arrancar el ayudante la rehace igual que la nueva y recarga nginx-panel: «$(sed 's/^.*al arrancar: //' <<< "$rg" | cut -c1-140)»"
else ko "[A2] la configuración de antes: topes $(grep -c 'limit_' <<< "$conf2"); igual a la nueva: $(cmp -s <(printf '%s\n' "$conf2") <(tr -d '\r' < "$T/nginx-nuevo.conf") && echo si || echo no); registro «$rg»; $(grep -E '^(panel|nginx-panel)' <<< "$st" | paste -sd '|')"; fi
python3 -I "$PY/prueba_vps_panel.py" entra "https://127.0.0.1:$P84" "$SEC" "$CL" anamaria > "$T/pyA2.txt" 2>&1
sed 's/^  bien: /  bien: [A2] /; s/^  MAL:  /  MAL:  [A2] /' "$T/pyA2.txt" | grep -E "^  (bien|MAL)"
BIEN=$((BIEN + $(grep -c "^  bien:" "$T/pyA2.txt"))); MAL=$((MAL + $(grep -c "^  MAL:" "$T/pyA2.txt")))
python3 -I "$PY/prueba_vps_panel.py" veto "https://127.0.0.1:$P84" "$CL" anamaria > "$T/pyA2v.txt" 2>&1
sed 's/^  bien: /  bien: [A2] /; s/^  MAL:  /  MAL:  [A2] /' "$T/pyA2v.txt" | grep -E "^  (bien|MAL)"
BIEN=$((BIEN + $(grep -c "^  bien:" "$T/pyA2v.txt"))); MAL=$((MAL + $(grep -c "^  MAL:" "$T/pyA2v.txt")))
c84v=$(contesta $P84)
vv=$(shq anamaria@127.0.0.1 ver 2>> "$T/ssh-err.txt" | tr -d '\r' | head -1)
if [ -z "$vv" ] && [ "$c84v" = no ]; then
  ok "[A2] vetada 10.0.2.2 por el panel: ni el 8443 ni SSH le contestan (el veto es de toda la IP: «veta=IP:S»)"
else ko "[A2] tras el veto del panel: SSH «$vv»; el 8443 «$c84v»"; fi
para

# ---------- B. como el cx23: sin nginx en la primera entrada; luego, panel_vps.sh ----------
sleep 2
rm -f "$D1"   # (el disco de A ya no hace falta: sitio para el de B, en un tmpfs)
P22=$((P22 + 7)); P84=$((P22 + 1))
RED="-device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0,restrict=on,ipv6=off,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P84-:8443"
SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$T/khB -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -o IdentitiesOnly=yes -p $P22"
D2=$T/vpsB.img; vuelca "$D2"
maquina "$T/sB.txt" "$D2"
esperaq "$T/sB.txt" "Bienvenido a Hispa-Servidor" 300
SIN_PAQ=1 PANEL_DESDE=1 python3 -I "$PY/guia_ssh.py" "$P22" "$T/k" "$T/khB" "Eva Sin" "$CL" "vps-cx23" > "$T/guiaB.txt" 2>&1
gB=$(tr -d '\r' < "$T/guiaB.txt")
SECB=$(grep -oE "O escriba a mano este secreto: [A-Z2-7 ]+" <<< "$gB" | head -1 | sed 's/^.*secreto: //; s/ *$//')
sleep 20
c84b=$(contesta $P84)
if grep -q "^guia_ssh: bien" <<< "$gB" && grep -q "El Panel: solo por Tailscale" <<< "$gB" && [ -n "$SECB" ] && [ "$c84b" = no ]; then
  ok "[B] como en el cx23: la primera entrada sin nginx ni php, el Panel «solo por Tailscale»; desde fuera, el 8443 ni contesta"
else ko "[B] la primera entrada sin paquetes: 8443 «$c84b»; $(grep -aE 'guia_ssh|El Panel|MAL' <<< "$gB" | tail -4 | paste -sd '|' | cut -c1-400)"; fi
sleep 61
# (PV-4) con CONOCIDOS sin el servidor: no se conecta (StrictHostKeyChecking=yes)
: > "$T/khVacio"
pvx=$(HISPA_CLAVE=$CL PUERTO=$P22 LLAVE=$T/k CONOCIDOS=$T/khVacio timeout 60 bash "$AQUI/panel_vps.sh" evasin@127.0.0.1 todos 2>&1 | tail -1)
if grep -q "^panel_vps: MAL: \[127.0.0.1\]:$P22 no está en CONOCIDOS" <<< "$pvx" && [ ! -s "$T/khVacio" ]; then
  ok "[B] PV-4: panel_vps.sh con CONOCIDOS sin el servidor no se conecta (ni lo añade): «$(cut -c1-90 <<< "$pvx")…»"
else ko "[B] PV-4: con CONOCIDOS vacío: «$pvx»; el archivo, $(wc -c < "$T/khVacio") octetos"; fi
HISPA_CLAVE=$CL PUERTO=$P22 LLAVE=$T/k CONOCIDOS=$T/khB bash "$AQUI/panel_vps.sh" evasin@127.0.0.1 todos > "$T/panel_vps.txt" 2>&1
pv=$(tr -d '\r' < "$T/panel_vps.txt")
hub=$(grep -oE "huella SHA-256 del certificado: ([0-9A-F]{2}:){31}[0-9A-F]{2}" <<< "$pv" | sed 's/^.*: //')
hcb=$(huella_servida)
if grep -q "^panel_vps: bien: el Panel en https://127.0.0.1:8443/ (desde todos)" <<< "$pv" && grep -q "reiniciando" <<< "$pv" && [ -n "$hub" ] && [ "$hub" = "$hcb" ]; then
  ok "[B] panel_vps.sh evasin@EQUIPO todos: nginx (y acme) del CD, reinicio, ADMIN PANEL nginx, ADMIN PANEL desde todos; la huella que da es la del certificado que sirve nginx (${hub:0:23}…)"
else ko "[B] panel_vps.sh: «$(grep -E '^panel_vps' <<< "$pv" | tail -3 | paste -sd '|' | cut -c1-500)»; huella «$hub» / servida «$hcb»"; fi
# tráfico por HTTPS antes de recargar (con él, la recarga tumbaba el nginx del panel: K-1)
python3 -I "$PY/prueba_vps_panel.py" entra "https://127.0.0.1:$P84" "$SECB" "$CL" evasin > "$T/pyB0.txt" 2>&1
for _ in $(seq 1 20); do curl -sk -m 8 -o /dev/null "https://127.0.0.1:$P84/"; done
# «ADMIN PANEL nginx» otra vez (recarga nginx-panel), con el Panel ya abierto a todos: lo
# deja como está (antes, la orden de la consola no leía panel.txt y lo dejaba «solo por
# Tailscale»)
sleep 61
# [K-1, callado] la cuenta de entradas de esta IP (limit_req, en la zona compartida), llena
# por el proceso de nginx de ahora; tras recargar, el proceso nuevo tiene que seguirla
python3 -I "$PY/prueba_vps_panel.py" llena "https://127.0.0.1:$P84" > "$T/pyB1.txt" 2>&1
tll=$(date +%s.%N)
o=$(adm "$T/khB" evasin@127.0.0.1 PANEL nginx)
sleep 2    # (el proceso de antes deja de atender; las conexiones nuevas, al nuevo)
python3 -I "$PY/prueba_vps_panel.py" sigue "https://127.0.0.1:$P84" "$(python3 -c "import sys, time; print(time.time() - float(sys.argv[1]))" "$tll")" >> "$T/pyB1.txt" 2>&1
sed 's/^  bien: /  bien: [B, entre procesos] /; s/^  MAL:  /  MAL:  [B, entre procesos] /' "$T/pyB1.txt" | grep -E "^  (bien|MAL)"
# (que el que contesta después es OTRO proceso: el registro de nginx-panel, con el trabajador
# de antes y el que arranca al recargar)
adm "$T/khB" evasin@127.0.0.1 SERVICIO registro nginx-panel 60 > "$T/regB.txt" 2>&1
trab=$(grep -ao 'start worker process [0-9]*' "$T/regB.txt" | grep -o '[0-9]*$' | sort -un | paste -sd ' ')
if [ "$(wc -w <<< "$trab")" -ge 2 ] && grep -aq 'reconfiguring' "$T/regB.txt"; then
  ok "[B, entre procesos] en el registro de nginx-panel, la recarga («reconfiguring») y los trabajadores: los procesos $trab (el de antes de recargar y el nuevo, que es el que contesta después)"
else ko "[B, entre procesos] el registro de nginx-panel no enseña la recarga con su trabajador nuevo: trabajadores «$trab» | $(grep -a 'nginx\|notice' "$T/regB.txt" | tail -3 | paste -sd '|' | cut -c1-400)"; fi
[ "$(grep -c "^vps-panel:" "$T/pyB1.txt")" = 2 ] || ko "[B] prueba_vps_panel.py llena/sigue no acaban: $(tail -2 "$T/pyB1.txt" | paste -sd ' ')"
BIEN=$((BIEN + $(grep -c "^  bien:" "$T/pyB1.txt"))); MAL=$((MAL + $(grep -c "^  MAL:" "$T/pyB1.txt")))
cfb=$(adm "$T/khB" evasin@127.0.0.1 BUSYBOX cat /dev/cortafuegos)
if grep -q "8443/tcp:todos" <<< "$cfb" && grep -q "en el puerto 8443 (ahora, según el cortafuegos: desde cualquier sitio (Internet)" <<< "$o"; then
  ok "[B] «ADMIN PANEL nginx» otra vez, con el Panel abierto a todos: sigue «abrir=8443/tcp:todos» («…$(grep -o 'en el puerto 8443 ([^)]*)' <<< "$o" | head -1)…»)"
else ko "[B] «ADMIN PANEL nginx» otra vez: «$(grep -o 'en el puerto 8443 ([^)]*)' <<< "$o" | head -1)»; cortafuegos «$(grep -o '[^ ]*8443[^ ]*' <<< "$cfb" | paste -sd ' ')»"; fi
sleep 45   # (la cuenta de entradas, llena por lo de arriba, se vacía a una cada 5 s)
python3 -I "$PY/prueba_vps_panel.py" entra "https://127.0.0.1:$P84" "$SECB" "$CL" evasin > "$T/pyB.txt" 2>&1
sed 's/^  bien: /  bien: [B] /; s/^  MAL:  /  MAL:  [B] /' "$T/pyB0.txt" | grep -E "^  (bien|MAL)"
# y los topes por IP (limit_conn y limit_req: zonas de memoria compartida que el nginx
# recargado hereda con lo que ya llevaban apuntado), dando 429 como antes de recargar
python3 -I "$PY/prueba_vps_panel.py" topes "https://127.0.0.1:$P84" > "$T/pyB2.txt" 2>&1
sed 's/^  bien: /  bien: [B, tras recargar] /; s/^  MAL:  /  MAL:  [B, tras recargar] /' "$T/pyB.txt" "$T/pyB2.txt" | grep -E "^  (bien|MAL)"
grep -q "^vps-panel:" "$T/pyB2.txt" || ko "[B] prueba_vps_panel.py topes no acaba: $(tail -2 "$T/pyB2.txt" | paste -sd ' ')"
BIEN=$((BIEN + $(grep -c "^  bien:" "$T/pyB0.txt") + $(grep -c "^  bien:" "$T/pyB.txt") + $(grep -c "^  bien:" "$T/pyB2.txt"))); MAL=$((MAL + $(grep -c "^  MAL:" "$T/pyB0.txt") + $(grep -c "^  MAL:" "$T/pyB.txt") + $(grep -c "^  MAL:" "$T/pyB2.txt")))
if [ "$(SQ "$T/sB.txt" | grep -ac 'NGINX (proceso [0-9]*) ha intentado')" = 0 ]; then
  ok "[B] con tráfico por HTTPS y una recarga del nginx del panel, ningún proceso de NGINX se cae (antes de arreglar K-1 en el núcleo, SIGSEGV en el proceso nuevo y el panel mudo)"
else ko "[B] NGINX se cae: $(SQ "$T/sB.txt" | grep -a 'NGINX (proceso' | tail -2 | paste -sd '|')"; fi

# ---------- C. (mTLS, 28/12/2026) entrar con certificado de cliente (docs/64/PANEL.md §16) ----------
# en la máquina de B (nginx delante, abierto a todos), con el NGINX y el OPENSSL del CD
sleep 61   # (SSHD: 10 conexiones por minuto; y la cuenta de entradas de nginx, vacía)
PYM=$PY/prueba_mtls.py; UM="https://127.0.0.1:$P84"; MC=$T/mtls; mkdir -p "$MC"
pmc() { python3 -I "$PYM" "$UM" "$@" 2>&1; }
sinadm1=$(shq evasin@127.0.0.1 "PANEL cliente nuevo evasin portatil" | tr -d '\r'); sinadm2=$(shq evasin@127.0.0.1 "PANEL cliente ca" | tr -d '\r')
ca=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente ca)
n1=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente nuevo evasin portatil); n2=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente nuevo evasin tableta)
n3=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente nuevo evasin mo/vil)
for n in portatil tableta; do
  timeout 60 scp -q -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$T/khB -o BatchMode=yes -o IdentitiesOnly=yes -P $P22 -i "$T/k" "evasin@127.0.0.1:panel-evasin.$n.p12" "$MC/$n.p12" 2>> "$T/ssh-err.txt"
done
for n in portatil tableta; do
  o=$n1; [ $n = tableta ] && o=$n2
  k=$(sed -n 's/^  La clave del archivo (sale SOLO AHORA; apúntala): \([a-z2-9-]*\).*/\1/p' <<< "$o" | head -1)
  openssl pkcs12 -in "$MC/$n.p12" -passin "pass:$k" -nodes -clcerts -nokeys 2> /dev/null | sed -n '/BEGIN/,/END/p' > "$MC/$n.crt"
  openssl pkcs12 -in "$MC/$n.p12" -passin "pass:$k" -nodes -nocerts 2> /dev/null | sed -n '/BEGIN/,/END/p' > "$MC/$n.key"
done
if grep -q "hace falta ser administrador" <<< "$sinadm1" && grep -q "hace falta ser administrador" <<< "$sinadm2" && grep -q "Hecha la autoridad" <<< "$ca" \
   && grep -q "Hecho el certificado de cliente «evasin.portatil»" <<< "$n1" && grep -q "no vale como nombre del aparato" <<< "$n3" \
   && openssl x509 -in "$MC/portatil.crt" -noout -subject 2> /dev/null | grep -q "CN *= *evasin.portatil" && [ -s "$MC/tableta.key" ]; then
  ok "[C] mTLS en Hispa-64: una cuenta sin ADMIN no puede ni hacer la autoridad ni emitir; con ADMIN, la autoridad (OPENSSL del CD) y dos certificados de evasin, bajados por SFTP de su casa (el .p12 se abre con su clave); un aparato «mo/vil», no"
else ko "[C] la autoridad y emitir: «$(head -1 <<< "$sinadm1")» «$(grep -m1 -E 'Hecha|PANEL' <<< "$ca")» «$(grep -m1 -E 'Hecho|PANEL' <<< "$n1")» «$(grep -m1 PANEL <<< "$n3")» | $(tail -2 "$T/ssh-err.txt" | paste -sd ' ')"; fi
# otra autoridad (con el mismo nombre que la del equipo)
openssl x509 -in "$MC/portatil.crt" -noout -issuer -nameopt RFC2253 | sed 's/^issuer=//' > "$MC/subj"
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$MC/otra-ca.key" -out "$MC/otra-ca.pem" -days 30 -subj "/$(sed 's/,/\//g' "$MC/subj")" \
  -addext "basicConstraints=critical,CA:TRUE,pathlen:0" -addext "keyUsage=critical,keyCertSign,cRLSign" > /dev/null 2>&1
openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$MC/otra.key" -out "$MC/otra.csr" -subj "/CN=evasin.portatil" > /dev/null 2>&1
printf 'basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=clientAuth\n' > "$MC/ext.txt"
openssl x509 -req -in "$MC/otra.csr" -CA "$MC/otra-ca.pem" -CAkey "$MC/otra-ca.key" -CAcreateserial -days 30 -extfile "$MC/ext.txt" -out "$MC/otra.crt" > /dev/null 2>&1
m0=$(pmc pagina)
me=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente modo exigido)
sleep 2
c1=$(pmc pagina); c2=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" pagina); c3=$(pmc --cert "$MC/otra.crt" --clave "$MC/otra.key" pagina)
c4=$(pmc --tls12 --cert "$MC/portatil.crt" --clave "$MC/portatil.key" pagina)
c5=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" --forja "AB;CN=pepe.movil" entra evasin "$CL")
echo $(( $(date +%s) / 30 )) > "$MC/ses.pasos"
c6=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" sesion evasin "$CL" "$SECB" "$MC/ses")
c7=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" api "$MC/ses" estado)
if grep -q "^http 200 - la página" <<< "$m0" && grep -q "el modo, «exigido»" <<< "$me" && grep -q "^cerrada" <<< "$c1" && grep -q "^http 200 - la página" <<< "$c2" \
   && grep -q "^cerrada" <<< "$c3" && grep -q "^cerrada" <<< "$c4" && grep -q "^http 200 bien Ahora" <<< "$c5" && [ "$c6" = "sesion bien" ] && grep -q "^http 200 bien" <<< "$c7"; then
  ok "[C] ADMIN PANEL cliente modo exigido en Hispa-64 (el NGINX del CD lo acepta y recarga): sin certificado, ni la página (se cierra); con el de evasin.portatil, sí, y se entra con la contraseña y el 2FA; uno de otra autoridad con el mismo nombre, no; TLS 1.2, no; una X-Hispa-Cliente falsa del cliente no cuenta"
else ko "[C] exigido: antes «$m0»; «$(grep -m1 PANEL <<< "$me" | cut -c1-200)»; sin «$c1»; bueno «$c2»; otra «$c3»; tls1.2 «$c4»; forja «$c5»; sesión «$c6» «$c7»"; fi
sleep 61   # (SSHD: 10 conexiones por minuto; arriba van 9)
sp=$(openssl x509 -in "$MC/portatil.crt" -noout -serial | cut -d= -f2 | sed 's/^0*//')
st=$(openssl x509 -in "$MC/tableta.crt" -noout -serial | cut -d= -f2 | sed 's/^0*//')
d1=$(pmc --cert "$MC/tableta.crt" --clave "$MC/tableta.key" pagina)
q=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente quita "$st")
sleep 3
d2=$(pmc --cert "$MC/tableta.crt" --clave "$MC/tableta.key" pagina); d3=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" pagina)
# (las líneas largas llegan partidas a 80 columnas por la terminal de la sesión: se juntan)
printf '%s\n' "$q" > "$MC/quita.txt"; q=$(tr -d '\n' <<< "$q")
adm "$T/khB" evasin@127.0.0.1 SERVICIO registro panel-ayudante 300 > "$MC/registro.txt"; rg=$(tr -d '\n' < "$MC/registro.txt")
if grep -q "^http 200" <<< "$d1" && grep -q "revocado: ya no entra" <<< "$q" && grep -q "^cerrada" <<< "$d2" && grep -q "^http 200" <<< "$d3" \
   && grep -aq "entra (sesión [0-9a-f]*, con el certificado de cliente «evasin.portatil», serie $sp)" <<< "$rg"; then
  ok "[C] ADMIN PANEL cliente quita (tableta): nginx recargado con la lista nueva, tableta ya no llega y portatil sigue; la entrada, en el registro del ayudante con su certificado («evasin.portatil», serie ${sp:0:12}…)"
else ko "[C] revocar: antes «$d1»; «$(grep -m1 PANEL <<< "$q" | cut -c1-200)»; después «$d2»; portatil «$d3»; registro «$(grep -ao 'entra (sesión[^)]*)' <<< "$rg" | tail -1 | cut -c1-200)»"; fi
sleep 61
# el cerrojo de la autoridad en el núcleo de Hispa-64 (flock): con una orden que la tiene
# (cerrojo-prueba 15), otra a la vez espera (lo dice) y acaba bien cuando se suelta
( HISPA_CLAVE=$CL ADMIN_PLAZO=120 timeout 150 python3 -I -u "$PY/admin_ssh.py" "$P22" "$T/k" "$T/khB" evasin@127.0.0.1 PANEL cliente cerrojo-prueba 15 2>&1 | tr -d '\r' > "$MC/cerrojo1.txt" ) &
cpq=$!
for k in $(seq 1 120); do grep -q "ocupada 15 s" "$MC/cerrojo1.txt" 2> /dev/null && break; sleep 0.5; done
t0=$(date +%s); cn2=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente nuevo evasin espera); tn2=$(( $(date +%s) - t0 ))
wait "$cpq"
cn2j=$(tr -d '\n' <<< "$cn2")
if grep -q "ocupada 15 s" "$MC/cerrojo1.txt" && grep -q "autoridad, libre" "$MC/cerrojo1.txt" && grep -q "la autoridad está ocupada por otra orden: espero" <<< "$cn2j" \
   && grep -q "Hecho el certificado de cliente «evasin.espera»" <<< "$cn2j" && [ "$tn2" -ge 5 ]; then
  ok "[C] el cerrojo (flock) en el núcleo de Hispa-64: con la autoridad tomada por otra orden (cerrojo-prueba 15, otra sesión de SSH), «cliente nuevo» espera (lo dice; $tn2 s en total) y acaba bien al soltarse"
else ko "[C] el cerrojo en Hispa-64: «$(grep -a 'PANEL' "$MC/cerrojo1.txt" | tail -2 | paste -sd ' ' | cut -c1-200)» «$(grep -ao 'PANEL: la autoridad[^.]*\|Hecho el certificado[^.]*\|PANEL: [^.]*' <<< "$cn2j" | tail -3 | paste -sd ' ' | cut -c1-300)» $tn2 s"; fi
sleep 61   # (el SSHD: 10 conexiones por minuto y dirección)
# «fuera» (MT-3, F-1; EN PRUEBAS): exime por dirección (100.64.0.0/10, que es también el CGNAT de
# los operadores y que cualquiera de la red de casa se puede poner), así que solo vale con el panel
# abierto solo al túnel. Con el 8443 abierto a todos (B: PANEL desde todos), se niega; y desde el
# propio equipo (127.0.0.1, CURL por SSH), con «exigido», no se entra (sin certificado, nginx corta
# el saludo de TLS: CURL dice (35); en «fuera» cerraría con 444: (52))
mf=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente modo fuera | tr -d '\n')
f3=$(timeout 60 ssh $SO -i "$T/k" evasin@127.0.0.1 "CURL -skS -m 10 -o /dev/null https://127.0.0.1:8443/" < /dev/null 2>&1 | tr -d '\r')
# con el panel para la red de casa (PANEL desde local), tampoco
dl=$(adm "$T/khB" evasin@127.0.0.1 PANEL desde local | tr -d '\n')
mf2=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente modo fuera | tr -d '\n')
# con el panel solo para el túnel (PANEL desde tunel), sí; y entonces desde 10.0.2.2 (la puerta de
# QEMU, que no es la interfaz del túnel) no se llega ni con certificado: lo corta el cortafuegos
dt=$(adm "$T/khB" evasin@127.0.0.1 PANEL desde tunel | tr -d '\n')
mf3=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente modo fuera | tr -d '\n')
sleep 2
f1=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" pagina)
if grep -q "«fuera» no: el panel no está abierto solo al túnel" <<< "$mf" && grep -qi "(52)\|(35)\|empty reply" <<< "$f3" && grep -q "abierto" <<< "$dl" \
   && grep -q "«fuera» no: el panel no está abierto solo al túnel" <<< "$mf2" && grep -q "el modo, «fuera»" <<< "$mf3" && grep -q "^cerrada" <<< "$f1"; then
  ok "[C] «fuera» en Hispa-64 (en pruebas): con el 8443 abierto a todos, se niega (el CGNAT de 100.64.0.0/10), y con «PANEL desde local» también (uno de casa se puede poner una 100.64.x); desde el propio equipo (CURL a 127.0.0.1) no se entra; con «PANEL desde tunel», sí se pone, y desde 10.0.2.2 no se llega ni con certificado (el cortafuegos del núcleo)"
else ko "[C] «fuera»: abierto a todos «$(grep -ao 'PANEL: [^.]*' <<< "$mf" | tail -1 | cut -c1-120)»; localhost «$(cut -c1-120 <<< "$f3")»; desde local «$(grep -ao 'PANEL[^.]*' <<< "$dl" | tail -1 | cut -c1-100)» → «$(grep -ao 'PANEL: [^.]*' <<< "$mf2" | tail -1 | cut -c1-120)»; desde tunel «$(grep -ao 'PANEL: [^.]*' <<< "$mf3" | tail -1 | cut -c1-120)»; con certificado «$f1»"; fi
# desde una dirección del rango del túnel que NO llega por la interfaz del túnel: B otra vez, con la
# red de QEMU en 100.64.0.0/24 (las conexiones reenviadas llegan desde 100.64.0.2). nginx la eximiría
# (la configuración lleva 100.64.0.0/10), pero el cortafuegos («:tunel», por interfaz) ni la deja llegar
para
RED="-device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0,net=100.64.0.0/24,restrict=on,ipv6=off,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P84-:8443"
maquina "$T/sB3.txt" "$D2"
esperaq "$T/sB3.txt" "Bienvenido a Hispa-Servidor" 300
stB3=$(en_marcha evasin)
t1=$(pmc pagina)
ncf=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente estado | tr -d '\n' | grep -c "exigido salvo desde: *100.64.0.0/10")
if grep -q "^panel-ayudante  *en marcha" <<< "$stB3" && grep -q "^cerrada" <<< "$t1" && [ "$ncf" = 1 ]; then
  ok "[C] «fuera» y una 100.64.x que no viene por el túnel (QEMU con la red en 100.64.0.0/24: llega desde 100.64.0.2 por la red normal): nginx la eximiría (la configuración lleva 100.64.0.0/10), pero el cortafuegos del núcleo (8443 solo «:tunel», por interfaz) no la deja llegar"
else ko "[C] «fuera» desde 100.64.0.2 sin túnel: servicios «$(grep -c 'en marcha' <<< "$stB3")»; sin certificado «$t1»; «estado» con el túnel exento «$ncf»"; fi
# y si el 8443 se abre a todos por otro camino (ADMIN SEGURIDAD, no PANEL desde): en 10 s el
# ayudante rehace la configuración de nginx sin exención; desde 100.64.0.2, sin certificado no, con él sí
cfa=$(adm "$T/khB" evasin@127.0.0.1 BUSYBOX cat /casa/.hispa/seguridad.txt | grep -ao 'cf_abrir=[0-9a-z/:,]*' | head -1 | sed 's/^cf_abrir=//')
cfn=$(sed 's|8443/tcp:[a-z]*|8443/tcp:todos|' <<< "$cfa")
sp2=$(adm "$T/khB" evasin@127.0.0.1 SEGURIDAD pon "cf_abrir=$cfn" | tr -d '\n')
for k in $(seq 1 30); do t5=$(pmc --cert "$MC/portatil.crt" --clave "$MC/portatil.key" pagina); grep -q "^http 200" <<< "$t5" && break; sleep 1; done
sleep 12
t4=$(pmc pagina)
ncf2=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente estado | tr -d '\n' | grep -c "exigido salvo desde: *nadie")
if grep -q "8443/tcp:tunel" <<< "$cfa" && grep -q "8443/tcp:todos" <<< "$cfn" && grep -q "^http 200 - la página" <<< "$t5" && grep -q "^cerrada" <<< "$t4" && [ "$ncf2" = 1 ]; then
  ok "[C] «fuera» y el cortafuegos cambiado por otro camino (ADMIN SEGURIDAD pon cf_abrir=…8443/tcp:todos): el ayudante rehace la configuración de nginx sin la exención del túnel; desde 100.64.0.2, sin certificado se cierra y con él, la página"
else ko "[C] «fuera» abierto luego a todos: cf_abrir «$cfa» → «$cfn»; SEGURIDAD «$(grep -ao 'SEGURIDAD[^.]*' <<< "$sp2" | tail -1 | cut -c1-120)»; con certificado «$t5»; sin «$t4»; «estado» sin exentos «$ncf2»"; fi
sleep 61
ma=$(adm "$T/khB" evasin@127.0.0.1 PANEL cliente modo apagado)
sleep 2
e1=$(pmc pagina)
e2=$(timeout 60 ssh $SO -i "$T/k" evasin@127.0.0.1 "CURL -skS -m 10 -o /dev/null -w CODIGO=%{http_code} https://127.0.0.1:8443/" < /dev/null 2>&1 | tr -d '\r')
if grep -q "certificado de cliente, apagado" <<< "$ma" && grep -q "^http 200 - la página" <<< "$e1" && grep -q "CODIGO=200" <<< "$e2" \
   && [ "$(cat "$T/sB.txt" "$T/sB3.txt" | iconv -f CP437 -t UTF-8 2> /dev/null | tr -d '\r' | grep -ac 'NGINX (proceso [0-9]*) ha intentado')" = 0 ]; then
  ok "[C] ADMIN PANEL cliente modo apagado (el camino de vuelta, por SSH): sin certificado, la página otra vez (también CURL desde el propio equipo: 200, así que el cierre de antes era el del mTLS); ningún NGINX se ha caído con tanta recarga"
else ko "[C] vuelta a apagado: «$(grep -m1 PANEL <<< "$ma" | cut -c1-200)» «$e1» localhost «$(cut -c1-150 <<< "$e2")»"; fi

# ---------- D. (E0, 29/12/2026) las cuentas, con USUARIOS por SSH (docs/64/PANEL.md §17) ----------
# El cerrojo de la base con leer-cambiar-escribir dentro, en Hispa-64: «USUARIOS crea e0a»
# parado en la pregunta de la contraseña; mientras, otra sesión crea «e0b»; al seguir la
# primera, las dos están (antes, la primera escribía la base que leyó: e0b se perdía)
sleep 61
EC=$T/cuentas; mkdir -p "$EC"
export E0_OTRA="ADMIN_ANTES= ADMIN_TRAS='nueva de e0b' ADMIN_DICE= ADMIN_PLAZO=60 timeout 90 python3 -I '$PY/admin_ssh.py' $P22 '$T/k' '$T/khB' evasin@127.0.0.1 USUARIOS crea e0b"
HISPA_CLAVE=$CL ADMIN_PLAZO=120 ADMIN_TRAS='nueva de e0a' ADMIN_ANTES="$E0_OTRA" ADMIN_DICE= timeout 200 python3 -I "$PY/admin_ssh.py" "$P22" "$T/k" "$T/khB" evasin@127.0.0.1 USUARIOS crea e0a 2>&1 | tr -d '\r' > "$EC/dos.txt"
lu=$(adm "$T/khB" evasin@127.0.0.1 USUARIOS lista); echo "$lu" > "$EC/lista.txt"
if grep -q "cuenta «e0b» creada: uid" "$EC/dos.txt" && grep -q "cuenta «e0a» creada: uid" "$EC/dos.txt" && grep -q "e0a" <<< "$lu" && grep -q "e0b" <<< "$lu" && grep -q "evasin" <<< "$lu" \
   && [ "$(grep -o 'cuenta «e0[ab]» creada: uid [0-9]*' "$EC/dos.txt" | grep -o '[0-9]*$' | sort -u | wc -l)" = 2 ]; then
  ok "[D] el cerrojo de las cuentas en Hispa-64: «ADMIN USUARIOS crea e0a» parado en la pregunta de la contraseña y, mientras, otra sesión de SSH crea «e0b»; al seguir, están las dos y con uid distinto ($(grep -o 'cuenta «e0[ab]» creada: uid [0-9]*' "$EC/dos.txt" | grep -o 'e0.*' | paste -sd ' ' | tr -d '«»')) (antes, la primera escribía la base que había leído y e0b se perdía)"
else ko "[D] dos «USUARIOS crea» cruzados: «$(grep -ao 'USUARIOS: [^.]*' "$EC/dos.txt" | paste -sd ' ' | cut -c1-300)»; la lista: «$(grep -a 'e0\|evasin\|USUARIOS' <<< "$lu" | paste -sd ' ' | cut -c1-300)»"; fi
# el nombre visible con «:» se niega; y «2fa-quita» con un nombre que no existe
v1=$(adm "$T/khB" evasin@127.0.0.1 USUARIOS crea e0c --visible a:b); lu2=$(adm "$T/khB" evasin@127.0.0.1 USUARIOS lista)
q1=$(adm "$T/khB" evasin@127.0.0.1 PANEL 2fa-quita fantasma)
if grep -q "el nombre visible no vale" <<< "$v1" && ! grep -q "e0c" <<< "$lu2" && grep -q "e0b" <<< "$lu2" && grep -q "«fantasma» no existe, y no queda nada a nombre de «fantasma»" <<< "$q1"; then
  ok "[D] en Hispa-64: «USUARIOS crea e0c --visible a:b» se niega (la cuenta no se crea); «ADMIN PANEL 2fa-quita fantasma» (no existe) ya no se niega: dice que no queda nada a su nombre"
else ko "[D] «$(grep -ao 'USUARIOS: [^.]*' <<< "$v1" | head -1 | cut -c1-200)» ¿e0c? $(grep -c e0c <<< "$lu2"); «$(grep -a 'PANEL: ' <<< "$q1" | head -1 | cut -c1-200)»"; fi
# la purga al borrar (E0-c): una administradora nueva con su código de alta del 2FA (una línea a
# su nombre en 2fa.txt); «USUARIOS borra» la quita en el momento: después, «2fa-quita» de ese
# nombre dice que no queda nada (si no se hubiera quitado, diría que lo quita)
sleep 61
c1=$(HISPA_CLAVE=$CL ADMIN_PLAZO=120 ADMIN_TRAS='nueva de e0d' ADMIN_DICE='E0d-clave-larga-1|E0d-clave-larga-1' timeout 150 python3 -I "$PY/admin_ssh.py" "$P22" "$T/k" "$T/khB" evasin@127.0.0.1 USUARIOS crea e0d --admin 2>&1 | tr -d '\r')
a1=$(adm "$T/khB" evasin@127.0.0.1 PANEL alta e0d); a2=$(adm "$T/khB" evasin@127.0.0.1 PANEL alta e0b)
b1=$(adm "$T/khB" evasin@127.0.0.1 USUARIOS borra e0d)
q2=$(adm "$T/khB" evasin@127.0.0.1 PANEL 2fa-quita e0d); q3=$(adm "$T/khB" evasin@127.0.0.1 PANEL 2fa-quita e0b)
if grep -q "cuenta «e0d» creada: uid" <<< "$c1" && grep -q "Código de alta del 2FA para «e0d»" <<< "$a1" && grep -q "cuenta «e0d» borrada" <<< "$b1" \
   && grep -q "«e0d» no existe, y no queda nada a nombre de «e0d»" <<< "$q2"; then
  ok "[D] la purga al borrar, en Hispa-64: «USUARIOS crea e0d --admin», su código de alta del 2FA («PANEL alta e0d»: una línea a su nombre) y «USUARIOS borra e0d»: lo del Panel se quita con la cuenta, en el momento (después, «2fa-quita e0d» dice que no queda nada) [a una cuenta que no administra: «$(grep -a 'PANEL: ' <<< "$a2" | head -1 | cut -c1-80)»; «$(grep -a 'PANEL: ' <<< "$q3" | head -1 | cut -c1-80)»]"
else ko "[D] la purga al borrar: crea «$(grep -ao 'USUARIOS: [^.]*' <<< "$c1" | tail -1 | cut -c1-120)»; alta «$(grep -a 'alta\|PANEL: ' <<< "$a1" | head -1 | cut -c1-120)»; borra «$(grep -ao 'USUARIOS: [^.]*' <<< "$b1" | tail -1 | cut -c1-120)»; 2fa-quita «$(grep -a 'PANEL: ' <<< "$q2" | head -1 | cut -c1-160)»"; fi

# ---------- E. (E0-1) una base de cuentas DAÑADA no es «servidor sin cuentas» ----------
# Con la máquina apagada, la base cambiada por una línea que no se entiende (como tras un
# disco malo o una edición a mano). Al arrancar: la consola NO ofrece crear la cuenta del
# administrador (antes sí: «aún no hay ninguna cuenta»): lo dice y no entra nadie; por SSH, tampoco
para
dd if="$D2" of="$T/casa.part" bs=4M iflag=skip_bytes,count_bytes skip=$((ci * 512)) count=$(((cf - ci + 1) * 512)) conv=sparse status=none
mtype -i "$T/casa.part" ::.hispa/usuarios > "$EC/base-buena.txt" 2> /dev/null
echo "esto no es una cuenta" > "$EC/base-rota.txt"
mcopy -o -i "$T/casa.part" "$EC/base-rota.txt" ::.hispa/usuarios
dd if="$T/casa.part" of="$D2" bs=4M oflag=seek_bytes seek=$((ci * 512)) conv=notrunc status=none
rm -f "$T/casa.part"
maquina "$T/sE.txt" "$D2"
esperaq "$T/sE.txt" "ENTRAR: la base de cuentas está dañada|aún no hay ninguna cuenta|Paso 1 de 7|Hispa-64: entrar" 300
sleep 20
sE=$(SQ "$T/sE.txt")
# (la llave del equipo es la misma de antes: si el ssh de aquí no se fiara, no sería una prueba; tiene que ser el servidor el que diga que no)
se1=$(timeout 60 ssh $SO -i "$T/k" evasin@127.0.0.1 "PANEL huella" < /dev/null 2>&1 | tr -d '\r')
se2=$(timeout 60 ssh $SO -i "$T/k" root@127.0.0.1 "USUARIOS" < /dev/null 2>&1 | tr -d '\r')
if grep -q "^evasin:1000:1:" "$EC/base-buena.txt" && grep -q "ENTRAR: la base de cuentas está dañada (no da ninguna cuenta y tiene 1 línea que no se entiende" <<< "$sE" \
   && grep -q "por SSH tampoco entra nadie" <<< "$sE" && ! grep -q "aún no hay ninguna cuenta\|Paso 1 de 7\|Nombre (por ejemplo" <<< "$sE" \
   && grep -q "Permission denied" <<< "$se1" && grep -q "Permission denied" <<< "$se2"; then
  ok "[E] en Hispa-Servidor, con la base de cuentas cambiada por una línea que no se entiende: al arrancar, la consola lo dice («la base de cuentas está dañada… no se entra») y NO ofrece crear la cuenta del administrador ni la primera entrada; por SSH con la llave, ni la cuenta de antes ni root entran"
else ko "[E] la base dañada en el servidor: ¿la buena tenía a evasin? $(grep -c '^evasin:1000:1:' "$EC/base-buena.txt"); consola: «$(grep -a 'ENTRAR:\|aún no hay\|Paso 1\|Nombre (por\|Hispa-64: entrar' <<< "$sE" | tail -3 | paste -sd '|' | cut -c1-400)»; ssh evasin «$(cut -c1-120 <<< "$se1")»; ssh root «$(cut -c1-120 <<< "$se2")»"; fi
para
echo "vps-panel: $BIEN bien, $MAL mal"
