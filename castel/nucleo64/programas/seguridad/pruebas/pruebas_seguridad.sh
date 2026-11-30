#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/pruebas/pruebas_seguridad.sh T [PARTES]
# Hispa-64, tanda 7 (docs/64/HISPA-64.md, sección 37): las pruebas de la
# seguridad y la red privada en QEMU, con el mecanismo de RED.PRB (prred64.cas:
# el núcleo corre cada línea como un programa y mira su código). En T: el
# núcleo (HISPA64.BIN y HISPA64.SIM) y los programas (T/prog). PARTES (todas
# si no se dice): nucleo cortafuegos wg tailscale.
#   nucleo       MSEG tun, cortafuegos y escudo (lo del núcleo); WG, TAILSCALE
#                y SEGURIDAD arrancan
#   cortafuegos  por la tarjeta de verdad (e1000 y la red de usuario de QEMU):
#                UDP de fuera sin pedirlo, no; con la regla, sí; DESCARGA (TCP
#                que sale) y NTP (la respuesta de UDP) con él encendido; el eco
#                de TCP desde el anfitrión con «7000/tcp:local»
#   wg           WireGuard contra el del núcleo Linux (un espacio de nombres
#                de red con wg0, 10.9.0.1; Hispa-64 es 10.9.0.2): PING por el
#                túnel desde Hispa-64 y desde fuera, con el cortafuegos
#                encendido. Necesita root, ip netns y wg
#   tailscale    Tailscale contra Headscale (HEADSCALE=binario; si no,
#                /tmp/ts-dl/hs/headscale) con su relevo DERP y un tailscaled de
#                pares (pares-vps), en otro espacio de nombres: el alta, los
#                nombres en /etc/hosts, PING a pares-vps por el túnel
# Lo que arranca va en su propio grupo (setsid) y se para con kill -- -PGID;
# los espacios de nombres se quitan al acabar. Última línea:
# «seguridad: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../../.." && pwd)
T=${1:?uso: pruebas_seguridad.sh T [PARTES]}
PARTES=${2:-nucleo cortafuegos wg tailscale}
W=$T/seg; mkdir -p "$W"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
DBG="-device isa-debug-exit,iobase=0xf4,iosize=0x04"
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
# lanza ORDEN... en su propio grupo; deja su PGID en GRUPOS
suelto() { setsid "$@" > /dev/null 2>&1 & GRUPOS="$GRUPOS $!"; }
mods() {   # los módulos: HISPA64.SIM, los programas que se piden y los archivos de más
  local m="$T/HISPA64.SIM" f
  for f in "$@"; do
    if [ -f "$f" ]; then m="$m,$f"; elif [ -f "$T/prog/$f" ]; then m="$m,$T/prog/$f"; fi
  done
  echo "$m"
}
PROGS="MSEG MHOLA SALUDO.TXT SEGURIDAD WG TAILSCALE PING IFCONFIG DESCARGA NTP ECO ld-musl-x86_64.so.1"
for p in ESCUDO ESCUDOD SSH SSHD; do [ -f "$T/prog/$p" ] && PROGS="$PROGS $p"; done
fin_bien() { grep -q "^Hispa-64 etapa 11: todo en orden.$" <<< "$1" && ! grep -q "MAL:" <<< "$1"; }
dice() { serie "$1" | grep -E "$2|MAL|parado|^Programa .*código" | cut -c1-150 | paste -sd '|' | cut -c1-1500; }

# ---- lo del núcleo ----
if [[ " $PARTES " == *" nucleo "* ]]; then
  cat > "$W/RED.PRB" <<'PRB'
MSEG tun
MSEG cortafuegos
MSEG escudo
WG llave
=1 WG noexiste
TAILSCALE
SEGURIDAD
=1 SEGURIDAD pon cortafuegos=talvez
PRB
  # shellcheck disable=SC2086
  (cd "$W" && timeout 400 qemu-system-x86_64 $KV -kernel "$T/HISPA64.BIN" -initrd "$(mods "$W/RED.PRB" $PROGS)" -append "apagar sinmusl" \
    -display none -serial file:"$W/nucleo.txt" -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -rtc base=localtime -nic none > /dev/null 2>&1); c=$?
  v=$(serie "$W/nucleo.txt")
  for q in tun cortafuegos escudo; do
    if grep -q "^MSEG $q: todo bien (" <<< "$v"; then ok "[núcleo] $(grep "^MSEG $q: todo bien" <<< "$v")"
    else ko "[núcleo] MSEG $q: $(grep -A1 "MAL:" <<< "$v" | grep -v '^--' | head -4 | paste -sd '|')"; fi
  done
  if grep -q "^PrivateKey = [A-Za-z0-9+/]\{43\}=$" <<< "$v" && grep -q "^WG: un túnel WireGuard" <<< "$v" && grep -q "^Tailscale: desconectado" <<< "$v" \
     && grep -q "^  Cortafuegos: \[" <<< "$v" && grep -q "^SEGURIDAD: «cortafuegos=talvez» no vale$" <<< "$v"; then
    ok "[núcleo] WG (una llave), TAILSCALE (desconectado) y SEGURIDAD (cómo está; un valor malo, no) corren en Hispa-64"
  else ko "[núcleo] WG, TAILSCALE o SEGURIDAD: $(dice "$W/nucleo.txt" '^WG|^Tailscale|^SEGURIDAD|Cortafuegos')"; fi
  if [ $c = 85 ] && fin_bien "$v"; then ok "[núcleo] el arranque, entero, en orden (código 85)"; else ko "[núcleo] el arranque acaba con el código $c: $(dice "$W/nucleo.txt" 'Hispa-64 etapa')"; fi
fi

# ---- el cortafuegos, por la tarjeta ----
if [[ " $PARTES " == *" cortafuegos "* ]]; then
  SRV=$N64/programas/red/servidores.py
  head -c 262144 /dev/urandom > "$W/a.bin"; SHA=$(sha256sum "$W/a.bin" | cut -c1-64)
  srv() {   # VARIABLE MODO ARGS...
    local v=$1 k=0; shift
    (cd "$W" && exec setsid python3 -I "$SRV" "$@") > "$W/srv_$1.txt" 2>&1 &
    GRUPOS="$GRUPOS $!"
    until grep -q '^listo' "$W/srv_$1.txt" 2> /dev/null || [ $k -gt 50 ]; do sleep 0.2; k=$((k + 1)); done
    eval "$v=$(grep -o '^listo [0-9]*' "$W/srv_$1.txt" | grep -o '[0-9]*$')"
  }
  PH=""; PN=""; srv PH http 0 a.bin; srv PN ntp 0 3600
  B=$((20000 + RANDOM % 20000))
  cat > "$W/RED.PRB" <<PRB
SEGURIDAD pon cortafuegos=si cf_ping=si
SEGURIDAD cortafuegos
=1 MSEG udp 7002 8
SEGURIDAD pon cf_abrir=7003/udp:todos,7000/tcp:local
MSEG udp 7003 15
DESCARGA http://10.0.2.2:$PH/a.bin
NTP -p $PN 10.0.2.2
ECO servidor 7000 1
SEGURIDAD cortafuegos
SEGURIDAD pon cortafuegos=no
PRB
  rm -f "$W/cf.txt" "$W/cf.eco"
  # (el anfitrión: datagramas a los dos puertos, cada medio segundo; y el eco, cuando escuche)
  suelto python3 -I -c '
import socket, sys, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
for i in range(400):
    for p in (int(sys.argv[1]), int(sys.argv[2])):
        s.sendto(b"de fuera %d" % i, ("127.0.0.1", p))
    time.sleep(0.5)' $((B + 2)) $((B + 3))
  suelto bash -c 'for i in $(seq 300); do grep -aq "ECO: escuchando" "$1" 2> /dev/null && break; sleep 1; done
    for i in $(seq 20); do python3 -I -c "
import socket, sys
s = socket.create_connection((\"127.0.0.1\", int(sys.argv[1])), timeout=30); d = bytes(range(256)) * 100; s.sendall(d); s.shutdown(1); r = b\"\"
while True:
    x = s.recv(65536)
    if not x: break
    r += x
sys.exit(0 if r == d else 1)" "$2" 2> /dev/null && { echo bien > "$3"; break; }; sleep 1; done' _ "$W/cf.txt" $((B + 0)) "$W/cf.eco"
  # shellcheck disable=SC2086
  (cd "$W" && timeout 400 qemu-system-x86_64 $KV -kernel "$T/HISPA64.BIN" -initrd "$(mods "$W/RED.PRB" $PROGS)" -append "apagar sinmusl" \
    -display none -serial file:"$W/cf.txt" -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -rtc base=localtime \
    -nic user,model=e1000,hostfwd=udp:127.0.0.1:$((B + 2))-:7002,hostfwd=udp:127.0.0.1:$((B + 3))-:7003,hostfwd=tcp:127.0.0.1:$((B + 0))-:7000 > /dev/null 2>&1); c=$?
  para_grupos
  v=$(serie "$W/cf.txt")
  if grep -q "^MSEG udp: al puerto 7002 no ha llegado nada en 8 s$" <<< "$v" && grep -q "^MSEG udp: al puerto 7003 ha llegado «de fuera" <<< "$v"; then
    ok "[cortafuegos] por la e1000: UDP de fuera sin pedirlo, fuera (7002: nada en 8 s); con «7003/udp:todos», llega"
  else ko "[cortafuegos] UDP de fuera: $(dice "$W/cf.txt" '^MSEG udp')"; fi
  if grep -q "^DESCARGA: 262144 octetos en .*; sha256 = $SHA$" <<< "$v" && grep -q "^NTP: 10.0.2.2:$PN dice .*puesto en hora$" <<< "$v"; then
    ok "[cortafuegos] encendido, lo que sale y su respuesta pasan: DESCARGA por HTTP (sha256 bien) y NTP (la respuesta de UDP)"
  else ko "[cortafuegos] DESCARGA o NTP con el cortafuegos: $(dice "$W/cf.txt" '^DESCARGA|^NTP')"; fi
  if [ -f "$W/cf.eco" ] && grep -q "^ECO: servidor: 1 conexiones, 25600 octetos devueltos$" <<< "$v"; then
    ok "[cortafuegos] el eco de TCP desde el anfitrión (por slirp: 10.0.2.2, la red de casa) con «7000/tcp:local»"
  else ko "[cortafuegos] el eco de TCP: $(dice "$W/cf.txt" '^ECO')"; fi
  nb=$(grep -o "^bloqueados=[0-9]*" <<< "$v" | tail -1 | cut -d= -f2)
  if [ "${nb:-0}" -ge 5 ] && grep -q "^abrir=7003/udp:todos$" <<< "$v" && grep -q "^abrir=7000/tcp:local$" <<< "$v" && grep -qE "^bloqueado=[0-9]+ udp 10\.0\.2\.2:[0-9]+>7002 eth0$" <<< "$v"; then
    ok "[cortafuegos] lo que dice: $nb bloqueados, las reglas y los últimos bloqueos (udp 10.0.2.2 > 7002 por eth0)"
  else ko "[cortafuegos] /dev/cortafuegos no dice lo que debe: $(grep -E '^bloquead|^abrir' <<< "$v" | head -6 | paste -sd '|')"; fi
  if [ $c = 85 ] && fin_bien "$v"; then ok "[cortafuegos] el arranque, en orden (sin sockets al acabar)"; else ko "[cortafuegos] el arranque acaba con el código $c: $(dice "$W/cf.txt" 'Después de la red')"; fi
fi

# ---- WireGuard contra el de Linux ----
if [[ " $PARTES " == *" wg "* ]]; then
  if [ "$(id -u)" != 0 ] || ! command -v wg > /dev/null || ! ip netns list > /dev/null 2>&1; then
    echo "  (sin root, wg o ip netns: la prueba de WireGuard, no)"
  else
    D=$W/wg; rm -rf "$D"; mkdir -p "$D"
    ESP=h64wg$$
    umask 077
    wg genkey > "$D/fuera.key"; wg pubkey < "$D/fuera.key" > "$D/fuera.pub"
    wg genkey > "$D/hispa.key"; wg pubkey < "$D/hispa.key" > "$D/hispa.pub"
    umask 022
    ip netns add $ESP
    ip -n $ESP link set lo up
    ip -n $ESP link add wg0 type wireguard
    ip netns exec $ESP wg set wg0 private-key "$D/fuera.key" listen-port 51820 peer "$(cat "$D/hispa.pub")" allowed-ips 10.9.0.2/32
    ip -n $ESP addr add 10.9.0.1/24 dev wg0
    ip -n $ESP link set wg0 up
    printf '[Interface]\nPrivateKey = %s\nAddress = 10.9.0.2/24\n\n[Peer]\nPublicKey = %s\nEndpoint = 10.0.2.2:51820\nAllowedIPs = 10.9.0.0/24, 10.10.0.0/16\nPersistentKeepalive = 25\n' \
      "$(cat "$D/hispa.key")" "$(cat "$D/fuera.pub")" > "$D/WG0.CNF"
    cat > "$D/RED.PRB" <<'PRB'
WG arriba /WG0.CNF
PING -c 15 -i 1000 10.9.0.1
WG
WG abajo
=1 MSEG nombre esperar-a-que-acabe 4
PRB
    suelto bash -c 'for i in $(seq 400); do [ "$(ip netns exec "$1" wg show wg0 latest-handshakes | awk "{print \$2}")" -gt 0 ] 2> /dev/null && break; sleep 1; done
      sleep 1; { echo "=== ping"; ip netns exec "$1" ping -c 3 -W 2 10.9.0.2; echo "=== wg"; ip netns exec "$1" wg show wg0; } > "$2" 2>&1' _ $ESP "$D/fuera.txt"
    # shellcheck disable=SC2086
    (cd "$D" && ip netns exec $ESP timeout 400 qemu-system-x86_64 $KV -kernel "$T/HISPA64.BIN" -initrd "$(mods "$D/RED.PRB" "$D/WG0.CNF" $PROGS)" \
      -append "apagar sinmusl cortafuegos" -display none -serial file:"$D/q.txt" -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -rtc base=localtime \
      -nic user,model=e1000 > /dev/null 2>&1); c=$?
    sleep 2
    para_grupos
    ip netns del $ESP 2> /dev/null
    v=$(serie "$D/q.txt")
    r=$(grep -o "^PING 10.9.0.1: 15 enviados, [0-9]* recibidos" <<< "$v" | grep -o '[0-9]* recibidos' | cut -d' ' -f1)
    if [ "${r:-0}" -ge 5 ] && grep -q "túnel hecho" <<< "$v" && grep -q "Red: tun0: IP 10.9.0.2/24 (el túnel)" <<< "$v"; then
      ok "[wg] WireGuard con el de Linux: el apretón de manos, tun0 (10.9.0.2/24) y PING a 10.9.0.1 por el túnel ($r de 15), con el cortafuegos encendido"
    else ko "[wg] WireGuard: $(dice "$D/q.txt" '^PING|^wg:|^Red: tun')"; fi
    if grep -q " 0% packet loss" "$D/fuera.txt" 2> /dev/null && grep -q "latest handshake" "$D/fuera.txt"; then
      ok "[wg] desde fuera (el wg0 de Linux), ping a 10.9.0.2 por el túnel: 3 de 3 (lo del túnel pasa: tunel=confia)"
    else ko "[wg] desde fuera: $(grep -E 'packet loss|handshake' "$D/fuera.txt" 2> /dev/null | paste -sd '|')"; fi
    if [ $c = 85 ] && fin_bien "$v"; then ok "[wg] el arranque, en orden (WG abajo: sin sockets ni procesos al acabar)"; else ko "[wg] el arranque acaba con el código $c: $(dice "$D/q.txt" 'Después de la red|quedan')"; fi
  fi
fi

# ---- Tailscale contra Headscale ----
if [[ " $PARTES " == *" tailscale "* ]]; then
  HS=${HEADSCALE:-/tmp/ts-dl/hs/headscale}
  if [ "$(id -u)" != 0 ] || [ ! -x "$HS" ] || ! command -v tailscaled > /dev/null || ! command -v openssl > /dev/null; then
    echo "  (sin root, Headscale ($HS), tailscaled u openssl: la prueba de Tailscale, no)"
  else
    D=$W/ts; rm -rf "$D"; mkdir -p "$D/tsd"
    ESP=h64ts$$
    umask 077
    openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$D/ca.key" -out "$D/ca.pem" -days 2 -subj "/CN=Prueba Hispa-64 Tailscale" \
      -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" 2> /dev/null
    openssl req -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$D/srv.key" -out "$D/srv.csr" -subj "/CN=10.0.2.2" 2> /dev/null
    printf "subjectAltName=IP:10.0.2.2,DNS:10.0.2.2\nbasicConstraints=CA:FALSE\nextendedKeyUsage=serverAuth\n" > "$D/ext.cnf"
    openssl x509 -req -in "$D/srv.csr" -CA "$D/ca.pem" -CAkey "$D/ca.key" -CAcreateserial -out "$D/srv.pem" -days 2 -extfile "$D/ext.cnf" 2> /dev/null
    umask 022
    cp "$D/ca.pem" "$D/CA.PEM"
    cat > "$D/hs.yaml" <<EOF
server_url: https://10.0.2.2:8443
listen_addr: 0.0.0.0:8443
metrics_listen_addr: 127.0.0.1:19090
grpc_listen_addr: 127.0.0.1:50443
noise:
  private_key_path: $D/noise.key
prefixes:
  v4: 100.64.0.0/10
  v6: fd7a:115c:a1e0::/48
  allocation: sequential
derp:
  server:
    enabled: true
    region_id: 999
    region_code: "hispa"
    region_name: "Relevo de prueba"
    verify_clients: true
    stun_listen_addr: "0.0.0.0:3478"
    private_key_path: $D/derp.key
    automatically_add_embedded_derp_region: true
    ipv4: 10.0.2.2
  urls: []
  paths: []
  auto_update_enabled: false
disable_check_updates: true
database:
  type: sqlite
  sqlite:
    path: $D/db.sqlite
tls_cert_path: $D/srv.pem
tls_key_path: $D/srv.key
log:
  level: info
policy:
  mode: file
  path: ""
dns:
  magic_dns: true
  base_domain: prueba.hispa
  override_local_dns: false
  nameservers:
    global: []
unix_socket: $D/hs.sock
unix_socket_permission: "0770"
EOF
    ip netns add $ESP
    ip -n $ESP link set lo up
    ip -n $ESP addr add 10.0.2.2/32 dev lo
    suelto ip netns exec $ESP "$HS" -c "$D/hs.yaml" serve
    for _ in $(seq 100); do ip netns exec $ESP curl -s --cacert "$D/ca.pem" "https://10.0.2.2:8443/key?v=113" > /dev/null 2>&1 && break; sleep 0.2; done
    ip netns exec $ESP "$HS" -c "$D/hs.yaml" users create prueba > /dev/null 2>&1
    suelto ip netns exec $ESP env SSL_CERT_FILE="$D/ca.pem" TS_NO_LOGS_NO_SUPPORT=true /usr/sbin/tailscaled --tun=userspace-networking \
      --statedir="$D/tsd" --socket="$D/tsd/sock" --port=41642
    sleep 3
    K=$(ip netns exec $ESP "$HS" -c "$D/hs.yaml" preauthkeys create --user 1 2>&1 | tail -1)
    ip netns exec $ESP timeout 60 tailscale --socket="$D/tsd/sock" up --login-server=https://10.0.2.2:8443 --authkey="$K" --hostname=pares-vps > "$D/up.txt" 2>&1
    cat > "$D/RED.PRB" <<'PRB'
TAILSCALE conectar https://10.0.2.2:8443 --ca /CA.PEM
MSEG nombre pares-vps 150
PING -c 10 -i 500 pares-vps
TAILSCALE
TAILSCALE desconectar
=1 MSEG nombre esperar-a-que-acabe 4
PRB
    # (el alta: cuando Hispa-64 diga su dirección, se aprueba en Headscale)
    suelto bash -c 'for i in $(seq 300); do sleep 1; ID=$(grep -ao "register/[A-Za-z0-9_-]*" "$1" 2> /dev/null | head -1 | cut -d/ -f2); [ -n "$ID" ] && break; done
      echo "=== alta: $ID"; ip netns exec "$2" "$3" -c "$4/hs.yaml" auth register --auth-id "$ID" --user prueba 2>&1 | tail -1
      sleep 40; echo "=== estado"; ip netns exec "$2" tailscale --socket="$4/tsd/sock" status
      echo "=== nodos"; ip netns exec "$2" "$3" -c "$4/hs.yaml" nodes list' _ "$D/q.txt" $ESP "$HS" "$D" > /dev/null
    # shellcheck disable=SC2086
    (cd "$D" && ip netns exec $ESP timeout 500 qemu-system-x86_64 $KV -kernel "$T/HISPA64.BIN" -initrd "$(mods "$D/RED.PRB" "$D/CA.PEM" $PROGS)" \
      -append "apagar sinmusl cortafuegos" -display none -serial file:"$D/q.txt" -monitor none $DBG -no-reboot -m 512 -machine q35 -smp 2 -rtc base=localtime \
      -nic user,model=e1000 > /dev/null 2>&1); c=$?
    ip netns exec $ESP "$HS" -c "$D/hs.yaml" nodes list > "$D/nodos.txt" 2>&1
    para_grupos
    ip netns del $ESP 2> /dev/null
    v=$(serie "$D/q.txt")
    if grep -q "register/" <<< "$v" && grep -qi "hispa" "$D/nodos.txt" && grep -q "^MSEG nombre: «pares-vps» está en /etc/hosts" <<< "$v"; then
      ok "[tailscale] con Headscale: el alta (la dirección, aprobada), el equipo en la red (el nodo «$(grep -oi "hispa[a-z0-9-]*" "$D/nodos.txt" | head -1)») y los nombres de la red en /etc/hosts (pares-vps)"
    else ko "[tailscale] el alta o el mapa: $(dice "$D/q.txt" '^tailscale|^MSEG nombre|^Red: tun')"; fi
    r=$(grep -o "^PING pares-vps: 10 enviados, [0-9]* recibidos\|^PING 100\.[0-9.]*: 10 enviados, [0-9]* recibidos" <<< "$v" | grep -o '[0-9]* recibidos' | cut -d' ' -f1)
    if [ "${r:-0}" -ge 1 ] && grep -q "Red: tun0: IP 100\." <<< "$v"; then
      ok "[tailscale] PING a pares-vps por el túnel (WireGuard por el relevo DERP): $r de 10"
    else ko "[tailscale] PING a pares-vps: $(dice "$D/q.txt" '^PING|túnel hecho|derp')"; fi
    if [ $c = 85 ] && fin_bien "$v"; then ok "[tailscale] el arranque, en orden (desconectado: sin sockets al acabar)"; else ko "[tailscale] el arranque acaba con el código $c: $(dice "$D/q.txt" 'Después de la red|quedan')"; fi
  fi
fi
echo "seguridad: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
