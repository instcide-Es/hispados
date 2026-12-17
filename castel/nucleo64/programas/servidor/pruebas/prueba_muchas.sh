#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# prueba_muchas.sh T SALIDA [VUELTAS] [N] [LO_DE_MÁS_DEL_NÚCLEO]
# El TCP con muchas conexiones a la vez (docs/64/SERVIDOR.md, apartado 16):
# arranca Hispa-64 en QEMU (e1000, slirp) con nginx, como la parte «pila» de
# pruebas_servidor.sh, y da VUELTAS (10) de N (150) conexiones abiertas a la
# vez desde el anfitrión, cada una con su petición después. Lo que deja en
# SALIDA: la serie, lo de cada vuelta (vN.txt) y, con PCAP=1, red.pcap (lo
# que pasa entre slirp y la tarjeta). Al final dice las galletas, lo que la
# tarjeta ha tirado (la columna «drop» de /proc/net/dev) y «vueltas: N bien,
# M mal». Acaba con 0 si no ha fallado ninguna.
#   T        donde están HISPA64.BIN, HISPA64.SIM y prog/ (como pruebas_servidor.sh)
#   NP=7     siete reenvíos más al puerto 80: slirp escucha con backlog 1 y por
#            un solo reenvío entran 2 o 3 conexiones por segundo; con ocho, las
#            300 entran en 0,2 s (una ráfaga de verdad)
#   ESPERA=4 segundos entre abrirlas todas y mandar las peticiones
#   PARA=1   para en la primera vuelta que falle
#   «red=anillo64» (lo de más del núcleo): el anillo de recibir de antes, de
#            64: se ve lo que la tarjeta tira y que con slirp se pierden
#            peticiones (lo de antes del arreglo)
# Lo que arranca va en su grupo (setsid) y se para con kill -- -PGID.
set -u
T=$(cd "${1:?uso: prueba_muchas.sh T SALIDA [VUELTAS] [N] [LO_DE_MÁS_DEL_NÚCLEO]}" && pwd); Q=${2:?falta SALIDA}; V=${3:-10}; N=${4:-150}; EXTRA=${5:-}
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../../.." && pwd)
R=$(cd "$N64/../.." && pwd)
rm -rf "$Q"; mkdir -p "$Q"; Q=$(cd "$Q" && pwd)
BP=$R/build/paquetes
PG=0
fin() { [ "$PG" -gt 1 ] 2> /dev/null && kill -- -"$PG" 2> /dev/null; }
trap fin EXIT
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
D=$Q/disco.img; truncate -s 256M "$D"
sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C prueba
C=$Q/c; mkdir -p "$C/.hispa/servicios" "$C/.ssh"
cp "$Q/k.pub" "$C/.ssh/authorized_keys"
cp "$BP/nginx/paq/servicios/nginx.servicio" "$C/.hispa/servicios/"
printf 'descripcion=Entrar por SSH (la prueba)\norden=SSHD --servicio --por-minuto 200\nnecesita=cortafuegos\nreinicio=siempre\nmatar=proceso\n' > "$C/.hispa/servicios/sshd.servicio"
WB=$C/.servicios/nginx/webs/prueba.hispa
mkdir -p "$WB/publico" "$WB/certificado"
printf '<!doctype html><title>Hispa</title><p>Hola desde nginx en Hispa-64 (ñ)\n' > "$WB/publico/index.html"
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$Q/ca.key" -out "$Q/ca.pem" -days 2 -subj "/CN=Autoridad de la prueba" 2> /dev/null
openssl req -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$WB/certificado/clave.pem" -out "$Q/sitio.csr" -subj /CN=prueba.hispa 2> /dev/null
printf 'subjectAltName=DNS:prueba.hispa\n' > "$Q/ext.txt"
openssl x509 -req -in "$Q/sitio.csr" -CA "$Q/ca.pem" -CAkey "$Q/ca.key" -CAcreateserial -days 2 -extfile "$Q/ext.txt" -out "$WB/certificado/fullchain.pem" 2> /dev/null
(cd "$C" && mcopy -s -i "$Q/casa.part" .hispa .ssh .servicios ::/)
dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
P22=$((20000 + RANDOM % 20000)); P80=$((P22 + 1)); P443=$((P22 + 2))
# (slirp escucha con backlog 1: por un solo puerto entran 2 o 3 conexiones por segundo; con NP puertos más al 80, NP veces más)
MAS=""; for k in $(seq 1 "${NP:-0}"); do MAS="$MAS,hostfwd=tcp:127.0.0.1:$((P22 + 10 + k))-:80"; done
MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do MODS="$MODS,$T/prog/$p"; done
for p in "$BP"/nginx/prog/*; do MODS="$MODS,$p"; done
# shellcheck disable=SC2086
setsid timeout ${PLAZO:-1500} qemu-system-x86_64 $KV -smp 2 -m 1536 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
  -append "servidor rapido casa=nvme0p1 servicios=eco $EXTRA" -display none -serial file:"$Q/serie.txt" \
  -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
  -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
  -netdev user,id=u0,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P80-:80,hostfwd=tcp:127.0.0.1:$P443-:443$MAS \
  -device e1000,netdev=u0 ${PCAP:+-object filter-dump,id=f0,netdev=u0,file=$Q/red.pcap} > "$Q/qemu.txt" 2>&1 < /dev/null &
PG=$!
SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
sh_() { timeout 60 ssh $SO -i "$Q/k" root@127.0.0.1 "$@" 2>> "$Q/ssh-err.txt"; }
hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
esperas() { local k; for k in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$PG" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
esperas "\[sshd\] sshd: escuchando en el puerto 22" 120 && esperas "\[nginx\] .*start worker process [0-9]" 60 || { echo "no arranca"; exit 1; }
sh_ "SEGURIDAD pon cf_abrir=80/tcp:todos,443/tcp:todos" | tail -1
timeout 20 curl -s "http://127.0.0.1:$P80/" -H 'Host: prueba.hispa' | head -c 60; echo
BIEN=0; MALAS=0
for v in $(seq 1 "$V"); do
  python3 -I - "$P80" "$N" "${NP:-0}" "$((P22 + 11))" > "$Q/v$v.txt" 2>&1 <<'PY'
import socket, sys, time, threading
p = int(sys.argv[1]); n = int(sys.argv[2]); np_ = int(sys.argv[3]); p0 = int(sys.argv[4])
puertos = [p] + [p0 + k for k in range(np_)]
ss = [None] * n; fallo = []
def abre(k):
    for i in range(k, n, len(puertos)):
        # (el puerto de origen, único entre todas: por dos reenvíos distintos el anfitrión puede dar el mismo, y slirp lo pasa tal cual: dos conexiones iguales para el invitado)
        try: ss[i] = socket.create_connection(('127.0.0.1', puertos[k]), timeout=30, source_address=('127.0.0.1', 0))
        except Exception as x: fallo.append((i, type(x).__name__))
t0 = time.time()
hs = [threading.Thread(target=abre, args=(k,)) for k in range(len(puertos))]
for h in hs: h.start()
for h in hs: h.join()
t1 = time.time()
import os
if os.environ.get('ESPERA'): time.sleep(float(os.environ['ESPERA']))    # (que acaben todos los saludos antes de la ráfaga)
ok = 0; mal = {}; cuales = []
for s in ss:
    if s: s.settimeout(10); s.sendall(b'GET / HTTP/1.1\r\nHost: prueba.hispa\r\nConnection: close\r\n\r\n')
for k, s in enumerate(ss):
    if not s: mal['sin conectar'] = mal.get('sin conectar', 0) + 1; continue
    d = b''; e = ''
    try:
        while True:
            x = s.recv(65536)
            if not x: break
            d += x
    except Exception as x: e = type(x).__name__
    if b'200 OK' in d and 'Hola desde nginx'.encode() in d: ok += 1
    else:
        q = e or ('vacío' if not d else d[:12].decode('latin-1')); mal[q] = mal.get(q, 0) + 1
        cuales.append((k, s.getsockname()[1], q, len(d)))
    s.close()
print('mal', mal, cuales[:6], fallo[:6])
print('seg %.2f (conectar %.2f)' % (time.time() - t0, t1 - t0))
print('bien', ok)
PY
  if grep -q "^bien $N$" "$Q/v$v.txt"; then BIEN=$((BIEN + 1)); else MALAS=$((MALAS + 1)); echo "vuelta $v: $(paste -sd ' ' "$Q/v$v.txt" | cut -c1-300)"; sleep 5; [ -n "${PARA:-}" ] && break; fi
  sleep "${ENTRE:-3}"
done
sh_ "SEGURIDAD cortafuegos" | grep -E '^(galletas|tirad|tcp)' | paste -sd ' '
sh_ "mostrar /proc/net/dev" | awk '/et0|eth|en0|:/ && !/lo:/ && !/face|Inter/ {print "interfaz " $1 " rx_paq=" $3 " rx_err=" $4 " rx_tirados(drop)=" $5 " tx_paq=" $11 " tx_err=" $12}'
echo "vueltas: $BIEN bien, $MALAS mal (de $N conexiones)"
[ "$MALAS" = 0 ]
