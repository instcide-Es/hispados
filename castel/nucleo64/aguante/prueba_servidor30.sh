#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/aguante/prueba_servidor30.sh T SALIDA [MINUTOS] [REINICIO_MIN]
# Hispa-Servidor, fase 4 (docs/64/SERVIDOR.md, «El aguante de 30 días»): la
# prueba corta de servidor30.py, contra un Hispa-Servidor en QEMU (como la
# parte «panel-pila» de pruebas_servidor.sh): el núcleo y los programas de T,
# los paquetes de build/paquetes (nginx, php, acme) y build/mariadb, la casa en
# un NVMe con una cuenta de administrador («anamaria», con su llave SSH en su
# casa). Lo de la primera entrada, a mano: el alta del 2FA en el Panel (directo,
# por el 8091) y nginx delante (8443). Luego servidor30.py --rapido durante
# MINUTOS (45), con un reinicio del servidor a los REINICIO_MIN (20): ADMIN
# SERVICIO reiniciar-equipo, apuntado en explicados.txt. Al final, su juicio
# («AGUANTE-30 bien|MAL») y apagar (la casa, cerrada bien).
# Con «estado=60» en la línea del núcleo: lo de /proc/hispa/estado se compara
# con la línea ESTADO del puerto serie.
# Lo que arranca va en su propio grupo (setsid) y se para con kill -- -PGID.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(dirname "$AQUI")
R=$(cd "$N64/../.." && pwd)
T=$(cd "${1:?uso: prueba_servidor30.sh T SALIDA [MINUTOS] [REINICIO_MIN]}" && pwd)
Q=$(mkdir -p "${2:?falta SALIDA}" && cd "$2" && pwd)
MIN=${3:-45}; REI=${4:-20}
BP=$R/build/paquetes; MPQ=${MARIADB_PAQ:-$R/build/mariadb/paquete/prog}
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
lanza() { local l=$1; shift; setsid "$@" > "$l" 2>&1 < /dev/null & PG=$!; GRUPOS="$GRUPOS $PG"; }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
esperas() { local k; for k in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }

falta=""
for p in SERVICIO HORAD SSHD SFTPD SEGURIDAD ORDENES ENTRAR ADMIN PANEL LUA; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
for p in nginx/prog/NGINX acme/prog/OPENSSL php/prog/PHP-FPM; do [ -f "$BP/$p" ] || falta="$falta $p"; done
for p in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO mariadb.servicio; do [ -f "$MPQ/$p" ] || falta="$falta mariadb/$p"; done
for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy openssl gcc ssh sftp ssh-keygen; do command -v $h > /dev/null || falta="$falta $h"; done
[ -z "$falta" ] && [ -f "$T/HISPA64.BIN" ] || { echo "falta:$falta"; exit 2; }
rm -rf "$Q/c" "$Q/a30" "$Q"/casa.part "$Q"/disco.img "$Q"/k "$Q"/k.pub
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"

# ---- la casa (1 GB): la cuenta, su llave, los servicios de los paquetes y del Panel
D=$Q/disco.img; truncate -s 1G "$D"
sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
U=$N64/programas/usuarios; PA=$N64/programas/servidor/panel
gcc -O2 -I"$U" -I"$R/terceros/monocypher" -o "$Q/haz_phc" "$PA/pruebas/haz_phc.c" "$U/cuentas.c" "$R/terceros/monocypher/monocypher.c" || exit 2
CL='Clave-ñ€9x#aguante'
ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C aguante30
C=$Q/c; mkdir -p "$C/.hispa/servicios" "$C/.hispa/panel" "$C/anamaria/.ssh"
echo "anamaria:1000:1:Ana María:$("$Q/haz_phc" "$CL")" > "$C/.hispa/usuarios"
cp "$Q/k.pub" "$C/anamaria/.ssh/authorized_keys"
printf 'cf_abrir=8091/tcp:todos\n' > "$C/.hispa/seguridad.txt"
CODIGO_ALTA=$(python3 -I -c "
import hashlib, os, secrets, time, sys
A = 'abcdefghjkmnpqrstuvwxyz23456789'
c = ''.join(secrets.choice(A) for _ in range(10)); sal = os.urandom(8)
h = hashlib.blake2b(sal + c.encode(), digest_size=32).hexdigest()
open(sys.argv[1], 'w').write('alta:anamaria:%d:%s\$%s\n' % (int(time.time()) + 900, sal.hex(), h))
print(c[:5] + '-' + c[5:])" "$C/.hispa/panel/2fa.txt")
cp "$BP/nginx/paq/servicios/nginx.servicio" "$BP/php/paq/servicios/php-fpm.servicio" "$MPQ/mariadb.servicio" "$C/.hispa/servicios/"
for s in panel-ayudante cron; do cp "$PA/servicios/$s.servicio" "$C/.hispa/servicios/"; done
sed 's|^orden=PANEL --servicio$|orden=PANEL --servicio --directo 0.0.0.0:8091|' "$PA/servicios/panel.servicio" > "$C/.hispa/servicios/panel.servicio"
(cd "$C" && mcopy -s -i "$Q/casa.part" .hispa anamaria ::/)
dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none

# ---- QEMU: 22, 80 (y siete reenvíos más al 80 para las ráfagas: slirp escucha con
# backlog 1 y por uno solo entran 2 o 3 conexiones por segundo), 443, 8443, 8091
B=$((20000 + RANDOM % 20000))
P22=$B; P80=$((B + 1)); P443=$((B + 9)); P8443=$((B + 10)); P8091=$((B + 11))
FW="hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P443-:443,hostfwd=tcp:127.0.0.1:$P8443-:8443,hostfwd=tcp:127.0.0.1:$P8091-:8091"
RAF=""
for k in 0 1 2 3 4 5 6 7; do FW="$FW,hostfwd=tcp:127.0.0.1:$((P80 + k))-:80"; RAF="$RAF${RAF:+,}$((P80 + k))"; done
MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD SSHD SFTPD SEGURIDAD ORDENES ENTRAR ADMIN PANEL LUA; do MODS="$MODS,$T/prog/$p"; done
for p in $(ls "$BP"/nginx/prog/* | grep -v "/nginx.conf$") "$AQUI/../paquetes/nginx/nginx.conf" "$BP/acme/prog/OPENSSL" "$BP/php/prog/PHP-FPM" "$BP/php/prog/php-fpm.conf" "$BP/php/prog/php.ini" "$BP/php/prog/autoridades.pem"; do MODS="$MODS,$p"; done
for p in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO MARIADB.CNF MARIADB-SISTEMA.SQL errmsg.sys; do MODS="$MODS,$MPQ/$p"; done
# shellcheck disable=SC2086
lanza "$Q/qemu.txt" timeout $(( (MIN + 30) * 60 )) qemu-system-x86_64 $KV -smp 2 -m 2048 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
  -append "servidor rapido casa=nvme0p1 servicios=eco estado=60" -display none -serial file:"$Q/serie.txt" \
  -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
  -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
  -nic user,model=e1000,$FW
QP=$PG
if esperas "\[panel\] el panel, en marcha" 180 && esperas "\[nginx\] .*start worker process [0-9]" 60 && esperas "\[mariadb\] .*ready for connections" 180; then
  ok "arranca el servidor: el Panel, nginx, PHP-FPM y MariaDB (paquetes de verdad)"
else ko "no arranca: $(serie "$Q/serie.txt" | grep -aE 'panel|nginx|mariadb|php' | tail -6 | paste -sd '|' | cut -c1-600)"; exit 1; fi

# ---- la «primera entrada», a mano: el alta del 2FA y nginx delante del Panel (8443, abierto a todos)
SEC=$(timeout 300 python3 -I - "http://127.0.0.1:$P8091" "$CODIGO_ALTA" "$CL" "$AQUI" <<'E'
import sys, time
sys.path.insert(0, sys.argv[4])
import servidor30 as S
p = S.Panel(sys.argv[1], 'anamaria', sys.argv[3])
j = p.api('entra', {'usuario': 'anamaria', 'clave': sys.argv[3]})
pend = j['datos'].get('pend', '')
j = p.api('alta-2fa', {'pend': pend, 'codigo': sys.argv[2]})
sec = j['datos'].get('secreto', '')
j = p.api('entra-2fa', {'pend': pend, 'codigo': S.totp(sec, int(time.time() // 30))})
p.csrf = j['datos'].get('csrf', '')
j1 = p.api('panel-nginx', plazo=180)
time.sleep(3)
j2 = p.api('ajustes', {'desde': 'todos'})
print(sec if j1.get('estado') == 'bien' and j2.get('estado') == 'bien' else 'MAL ' + str(j1.get('texto'))[:200] + ' | ' + str(j2.get('texto'))[:200])
E
)
case "$SEC" in [A-Z2-7]*) ok "el alta del 2FA (con el código de la consola) y nginx delante del Panel (8443, TLS), abierto a todos";;
  *) ko "el alta del 2FA o nginx delante: $SEC"; exit 1;; esac

# ---- la configuración de servidor30.py
cat > "$Q/aguante30.conf" <<E
# la prueba en QEMU (prueba_servidor30.sh)
equipo=127.0.0.1
usuario=anamaria
clave=$CL
totp=$SEC
llave=$Q/k
dominio=aguante.prueba
panel=https://127.0.0.1:$P8443
puerto_ssh=$P22
puerto_http=$P80
puerto_https=$P443
puertos_rafaga=$RAF
E
chmod 600 "$Q/aguante30.conf"
SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -i $Q/k -p $P22"

# ---- /proc/hispa/estado: sin ser root, no; con ADMIN, sí (y lo mismo que la línea ESTADO del puerto serie)
# shellcheck disable=SC2086
o=$(timeout 60 ssh $SO anamaria@127.0.0.1 "mostrar /proc/hispa/estado" 2>&1)
if ! echo "$o" | grep -q "^ESTADO n="; then ok "/proc/hispa/estado: la cuenta (uid 1000) sin ADMIN no lo lee ($(echo "$o" | tr '\n' ' ' | cut -c1-120))"
else ko "/proc/hispa/estado lo lee uid 1000: $(echo "$o" | head -2)"; fi
cat > "$Q/mira.lua" <<'E'
local f = io.open('/proc/hispa/estado')
io.write(f and f:read('a') or 'no se puede\n')
E
# shellcheck disable=SC2086
timeout 60 sftp ${SO/-p /-P } -b - anamaria@127.0.0.1 > /dev/null 2>&1 <<E
put $Q/mira.lua mira.lua
E
# shellcheck disable=SC2086
o=$(echo "$CL" | timeout 120 ssh $SO anamaria@127.0.0.1 "ADMIN LUA /casa/anamaria/mira.lua" 2>&1)
l=$(echo "$o" | grep -a "^ESTADO n=" | head -1)
np=$(echo "$o" | grep -ac "^ESTADO-P n=")
s=$(serie "$Q/serie.txt" | grep -a "^ESTADO n=" | tail -1)
if [ -n "$l" ] && [ "$np" -ge 10 ] && echo "$o" | grep -qa "nombre=MARIADBD" && echo "$o" | grep -qa "nombre=NGINX"; then
  ok "/proc/hispa/estado con ADMIN LUA: «$(echo "$l" | cut -c1-160)…» y $np procesos (NGINX, MARIADBD...); la del puerto serie: «$(echo "$s" | cut -c1-110)…»"
else ko "/proc/hispa/estado con ADMIN: $(echo "$o" | tail -5 | paste -sd '|' | cut -c1-400)"; fi

# ---- servidor30.py --rapido, con un reinicio en medio
A=$Q/a30
sleep 60        # (SSHD deja 10 conexiones por minuto desde una IP; y el TOTP de antes, otro paso)
lanza "$Q/servidor30.txt" python3 -I "$AQUI/servidor30.py" "$Q/aguante30.conf" "$A" --rapido --horas "$(python3 -c "print($MIN / 60)")"
GP=$PG
for _ in $(seq 1 $((REI * 6))); do kill -0 "$GP" 2> /dev/null || break; sleep 10; done
echo "$(date '+%Y-%m-%d %H:%M') reinicio a mano (ADMIN SERVICIO reiniciar-equipo, prueba_servidor30.sh)" >> "$A/explicados.txt"
# shellcheck disable=SC2086
echo "$CL" | timeout 120 ssh $SO anamaria@127.0.0.1 "ADMIN SERVICIO reiniciar-equipo" > "$Q/reinicio.txt" 2>&1
echo "  (reinicio pedido a las $(date +%H:%M:%S))"
for _ in $(seq 1 $(( (MIN + 10) * 6 ))); do kill -0 "$GP" 2> /dev/null || break; sleep 10; done
kill -0 "$GP" 2> /dev/null && { kill -- -"$GP"; sleep 5; }
grep -a "^AGUANTE-30" "$Q/servidor30.txt" | tail -1 | sed 's/^/  servidor30.py: /'
if grep -aq "^AGUANTE-30 bien" "$Q/servidor30.txt"; then ok "servidor30.py --rapido: AGUANTE-30 bien"; else ko "servidor30.py --rapido: $(grep -a '^AGUANTE-30' "$Q/servidor30.txt" | tail -1 | cut -c1-500)"; fi
if grep -aq '\[reinicio\]' "$A/registro.txt" 2> /dev/null; then ok "servidor30.py nota el reinicio: $(grep -a '\[reinicio\]' "$A/registro.txt" | head -1 | cut -c1-200)"
else ko "servidor30.py no ha notado el reinicio"; fi
n=$(serie "$Q/serie.txt" | grep -ac "^Casa: cerrada bien"); [ "$n" -ge 1 ] && ok "el reinicio, en orden: la casa cerrada bien ($n)" || ko "al reiniciar, la casa no se cierra bien"

# ---- apagar
python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall(b'system_powerdown\n'); time.sleep(0.5)" "$Q/mon.sock" 2> /dev/null
for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
m=$(serie "$Q/serie.txt" | grep -ac "^Casa: cerrada bien")
if [ "$m" -gt "$n" ] && ! serie "$Q/serie.txt" | grep -qF "$CL"; then ok "al apagar, la casa cerrada bien; ninguna contraseña en la consola"
else ko "al apagar: $(serie "$Q/serie.txt" | grep -E '^Casa|parado' | tail -3 | paste -sd '|')"; fi
para_grupos
echo "aguante30: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
