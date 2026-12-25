#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_actualiza_vps.sh T VIEJA.img NUEVA.img - Hispa-Servidor:
# actualizar un servidor en marcha DESDE DENTRO, sin rescate
# (actualiza_vps.sh; docs/64/SERVIDOR.md, «Actualizar sin rescate»), en una
# máquina como el cx23 de Hetzner (q35, SeaBIOS, virtio-scsi y virtio-net):
#   1. VIEJA.img (una imagen instalada de un sistema de antes, p. ej. la de
#      ensayo de 47b10aa5, cuyo ACTUALIZAR no acepta ningún catálogo), volcada
#      en un disco de 38 GB con la llave; la primera entrada por SSH (guia_ssh.py
#      con SIN_PAQ=1: sin nginx ni php, como el cx23, y sin BusyBox); con
#      PAQUETES=1, con nginx, php y acme (BusyBox ya está) y reiniciar.
#   2. actualiza_vps.sh sistema NUEVA.img: el sistema nuevo (.H64).
#   3. actualiza_vps.sh servidor: sin BusyBox, «acme» del CD y reiniciar;
#      copia_nueva.sh como uid 0 (ADMIN BUSYBOX) escribe la copia B y el
#      grubenv; reiniciar: GRUB la prueba («ranura=B probando»), a los 15 s
#      queda como la de cada día (actual=B); es el sistema nuevo (ACTUALIZAR
#      ya tiene «local»), con la cuenta, la llave y los servicios de antes.
#      Otro reinicio: la B, ya sin «probando».
#   4. actualiza_vps.sh local (el sistema nuevo, ADMIN ACTUALIZAR local): la
#      copia A, estrenada igual.
#   5. Un núcleo que no arranca (un triple fallo), con «local» a la copia B:
#      al reiniciar QEMU se reinicia solo y GRUB vuelve sola a la A
#      («vuelta=B»); ACTUALIZAR estado: en marcha la A.
#   6. [Claude 1] «local» en producción: el sistema nuevo con un ACTUALIZAR
#      con clave (una de prueba, hazinstalar.sh con CLAVE_PRUEBA y
#      CLAVE_PRUEBA_PQ: como uno de producción), con «local» sin firma (el de
#      ensayo de la A) a la copia B, y reiniciar. Su «local» rechaza: sin
#      catálogo, sin CATALOGO.FIR, con la firma de otra clave, con una versión
#      menor que la de ahora y con el catálogo caducado; y acepta el bueno
#      (la misma versión), que escribe la copia A. Hace falta el árbol con lo
#      de hazlos.sh (build/musl, build/ventanas-obj, curl y BearSSL).
#   7. [A-1, Claude 1] la cuenta (uid 1000, sin ADMIN), con BusyBox, no puede
#      crear, cambiar ni poner un enlace en /sistema/descargas,
#      /sistema/paquetes-cd, /sistema/servicios ni /sistema/ACTUALIZA.SER
#      (las 12, «Permission denied»), y uid 0 lo ve después todo como estaba;
#      de más: ni borrar, ni escribir por un enlace suyo de /tmp, y ni uid 0
#      pone un enlace en /sistema (FAT: EPERM).
# Última línea: «actualiza: N bien, M mal». Pesa: unos 20 minutos con KVM.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:?uso: pruebas_actualiza_vps.sh T VIEJA.img NUEVA.img}; VIEJA=${2:?falta VIEJA.img}; NUEVA=${3:?falta NUEVA.img}
GUIA=${GUIA:-$AQUI/programas/servidor/pruebas/guia_ssh.py}
PAQUETES=${PAQUETES:-0}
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
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm"
parte() { sgdisk -i "$2" "$1" 2> /dev/null | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}'; }
echo "== Hispa-Servidor: actualizar desde dentro, sin rescate ($(basename "$VIEJA") → $(basename "$NUEVA")) =="
ssh-keygen -q -t ed25519 -N '' -f "$T/k" -C 'actualiza@prueba' <<< y > /dev/null 2>&1
read -r ci cf <<< "$(parte "$VIEJA" 4)"
D=$T/vps-act.img; rm -f "$D"; truncate -s 38G "$D"
dd if="$VIEJA" of="$D" bs=4M conv=notrunc,sparse status=none
mmd -i "$D@@$((ci * 512))" ::.ssh 2> /dev/null
mcopy -o -i "$D@@$((ci * 512))" "$T/k.pub" ::.ssh/authorized_keys
RP="-device pcie-root-port,id=rp1,bus=pcie.0,chassis=1,addr=2.0,multifunction=on"
for k in 2 3 4 5 6 7 8; do RP="$RP -device pcie-root-port,id=rp$k,bus=pcie.0,chassis=$k,addr=2.$((k - 1))"; done
EXTRA="-device virtio-vga -device qemu-xhci,bus=rp2 -device virtio-serial-pci,disable-legacy=on,bus=rp3 -device virtio-balloon-pci,disable-legacy=on,bus=rp4 -device virtio-rng-pci,disable-legacy=on,bus=rp5"
P22=$((20000 + RANDOM % 20000)); P84=$((P22 + 1))
RED="-device virtio-net-pci,disable-legacy=on,netdev=n0,bus=rp1 -netdev user,id=n0,restrict=on,ipv6=off,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P84-:8443"
S=$T/s.txt; MQ=$T/mon.sock; rm -f "$S" "$MQ"
# shellcheck disable=SC2086
setsid timeout 3600 qemu-system-x86_64 $KV -machine q35 -cpu max -smp 2 -m 4096 -display none -serial file:"$S" -monitor unix:"$MQ",server,nowait \
  -rtc base=utc $RP $EXTRA $RED -device virtio-scsi-pci,disable-legacy=on,id=vs,bus=rp6 -drive file="$D",if=none,id=d0,format=raw -device scsi-hd,drive=d0,bus=vs.0 > "$S.qemu" 2>&1 &
QP=$!
LIN="^Línea de órdenes: servidor rapido sistema="
# 1. la primera entrada, con la guía del sistema viejo
CL='Cla\ve-ñ@9x'
if esperaq "$S" "Bienvenido a Hispa-Servidor" 300; then
  if [ "$PAQUETES" = 1 ]; then python3 -I "$GUIA" "$P22" "$T/k" "$T/kh" "Ana María" "$CL" "vps-act" > "$T/guia.txt" 2>&1
  else SIN_PAQ=1 python3 -I "$GUIA" "$P22" "$T/k" "$T/kh" "Ana María" "$CL" "vps-act" > "$T/guia.txt" 2>&1; fi
fi
SO=(-o StrictHostKeyChecking=accept-new -o "UserKnownHostsFile=$T/kh" -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p "$P22" -i "$T/k")
shq() { timeout 120 ssh "${SO[@]}" anamaria@127.0.0.1 "$@" < /dev/null 2>> "$T/ssh-err.txt"; }
st=""
[ "$PAQUETES" = 1 ] && esperan "$S" "$LIN" 2 400
for _ in $(seq 1 60); do st=$(shq SERVICIO); grep -q "^sshd  *en marcha" <<< "$st" && { [ "$PAQUETES" != 1 ] || grep -q "^nginx  *en marcha" <<< "$st"; } && break; sleep 7; done
# (lo que está en marcha antes de actualizar: después, lo mismo y más)
antes=$(grep -E "^[a-z-]+ +en marcha" <<< "$st" | awk '{print $1}' | sort | paste -sd ' ')
# (la guía de 47b10aa5 sin paquetes: su ENTRAR sigue con «Usuario:» en la misma sesión —H-3, arreglado
# después—; la cuenta y la guía, hechas)
if grep -q "^ENTRAR: la primera cuenta, «anamaria» (administrador), creada" "$T/guia.txt" && grep -q "^sshd  *en marcha" <<< "$st" && hayq "$S" "${LIN}[0-9A-F]+ ranura=A" \
   && { [ "$PAQUETES" != 1 ] || grep -q "guia_ssh: bien" "$T/guia.txt"; }; then
  ok "el sistema viejo ($(basename "$VIEJA")), instalado (copia A): primera entrada por SSH (cuenta «anamaria»$([ "$PAQUETES" = 1 ] && echo ', nginx y php del CD, reiniciado' || echo ', sin paquetes, como el cx23')); en marcha: $antes"
else ko "el sistema viejo: guía «$(tail -1 "$T/guia.txt" | tr -d '\r')»; $(paste -sd '|' <<< "$st" | cut -c1-200); $(SQ "$S" | grep -aE '^Línea|parado' | tail -2 | paste -sd '|')"; fi
export HISPA_CLAVE=$CL PUERTO=$P22 LLAVE=$T/k CONOCIDOS=$T/kh
AV=$AQUI/actualiza_vps.sh
# 2. el sistema nuevo, de la imagen nueva
if bash "$AV" sistema "$NUEVA" "$T/SISTEMA.H64" > "$T/sis.txt" 2>&1; then
  ok "actualiza_vps.sh sistema: $(tail -1 "$T/sis.txt" | sed 's/^actualiza_vps: bien: //; s|[^ ]*/||' | cut -c1-200)"
else ko "actualiza_vps.sh sistema: $(tail -3 "$T/sis.txt" | paste -sd '|')"; fi
# 3. con lo que trae el sistema viejo: BusyBox (acme del CD) y copia_nueva.sh
n0=$(cuentaq "$S" "$LIN")
bash "$AV" servidor anamaria@127.0.0.1 "$T/SISTEMA.H64" > "$T/act1.txt" 2>&1; r1=$?
a1=$(tr -d '\r' < "$T/act1.txt")
if [ $r1 = 0 ] && { [ "$PAQUETES" = 1 ] || grep -q "^actualiza_vps: sin BusyBox: el paquete «acme» del CD" <<< "$a1"; } && grep -q "^actualiza_vps: subido .*SISTEMA.H64 a /casa/anamaria/SISTEMA-NUEVO.H64 (SHA-256 comprobada allí)" <<< "$a1" && grep -q "^copia_nueva: bien (la copia B" <<< "$a1" && grep -q "^copia_nueva: el grubenv: actual=A nueva=B probar=1" <<< "$a1" \
   && hayq "$S" "${LIN}[0-9A-F]+ ranura=B probando" && hayq "$S" "^Sistema: la copia B lleva 15 s en marcha: se queda como la de cada día \(el grubenv: actual=B\)" && grep -q "En marcha: la copia B" <<< "$a1"; then
  ok "[sin rescate] del sistema viejo al nuevo por SSH con la cuenta: $([ "$PAQUETES" = 1 ] && echo 'BusyBox ya estaba (acme)' || echo '«acme» del CD y reiniciar (BusyBox en la unidad)'); el .H64 subido con «BUSYBOX dd» (SHA-256 comprobada allí); copia_nueva.sh (ADMIN BUSYBOX): «$(grep -m1 '^copia_nueva: [0-9]* archivos' <<< "$a1" | sed 's/^copia_nueva: //')»; reiniciar: «ranura=B probando», a los 15 s «se queda como la de cada día (actual=B)»; $(grep -m1 'En marcha: la copia' <<< "$a1" | sed 's/.*En marcha: //' | cut -c1-120)"
else ko "[sin rescate] código $r1: $(grep -E '^actualiza_vps|^copia_nueva' <<< "$a1" | tail -5 | paste -sd '|' | cut -c1-600) | $(SQ "$S" | grep -aE "^Línea|^Sistema: la copia|parado" | tail -3 | paste -sd '|')"; fi
# es el sistema nuevo (su ACTUALIZAR tiene «local»), con lo de antes
python3 -I "$AQUI/programas/servidor/pruebas/admin_ssh.py" "$P22" "$T/k" "$T/kh" anamaria@127.0.0.1 ACTUALIZAR --si local > "$T/uso.txt" 2>&1
u=$(tr -d '\r' < "$T/uso.txt")
for _ in $(seq 1 20); do st=$(shq SERVICIO); falta=""; for x in $antes; do grep -q "^$x  *en marcha" <<< "$st" || falta="$falta $x"; done; [ -z "$falta" ] && break; sleep 6; done
pa=$(curl -sk -m 20 -o /dev/null -w '%{http_code}' "https://127.0.0.1:$P84/")
if grep -q "Uso: ADMIN ACTUALIZAR local /RUTA/SISTEMA.H64" <<< "$u" && grep -q "Esta imagen es de ENSAYO (sin la clave de la familia): lo escribe SIN firma" <<< "$u" && [ -z "$falta" ] && grep -q "^acme " <<< "$st" && { ! grep -qw nginx-panel <<< "$antes" || { [ -n "$pa" ] && [ "$pa" != 000 ]; }; }; then
  ok "[sin rescate] en marcha el sistema nuevo (ACTUALIZAR ya tiene «local»: «Uso: ADMIN ACTUALIZAR local …», y dice que es de ENSAYO: sin firma), con la cuenta y la llave de antes; en marcha lo de antes ($antes) y acme$(grep -qw nginx-panel <<< "$antes" && echo "; el Panel por HTTPS: $pa")"
else ko "[sin rescate] tras actualizar: «$(grep -vE '^ *$' <<< "$u" | tail -n 4 | paste -sd '|' | cut -c1-300)»; faltan «$falta»; $(paste -sd '|' <<< "$st" | cut -c1-300); Panel «$pa»"; fi
n1=$(cuentaq "$S" "$LIN")
python3 -I "$AQUI/programas/servidor/pruebas/admin_ssh.py" "$P22" "$T/k" "$T/kh" anamaria@127.0.0.1 SERVICIO reiniciar-equipo > /dev/null 2>&1
if esperan "$S" "$LIN" $((n1 + 1)) 300 && [ "$(SQ "$S" | grep -aE "$LIN" | tail -1 | grep -c 'ranura=B')" = 1 ] && [ "$(SQ "$S" | grep -aE "$LIN" | tail -1 | grep -c 'probando')" = 0 ]; then
  ok "[sin rescate] otro reinicio: la copia B, ya sin «probando» (es la de cada día); arranques: $n0 antes, $((n1 + 1)) ahora"
else ko "[sin rescate] otro reinicio: $(SQ "$S" | grep -aE "$LIN" | tail -1 | cut -c1-200)"; fi
sleep 25
# 4. ya con el sistema nuevo: ACTUALIZAR local (a la copia A)
bash "$AV" local anamaria@127.0.0.1 "$T/SISTEMA.H64" > "$T/act2.txt" 2>&1; r2=$?
a2=$(tr -d '\r' < "$T/act2.txt")
if [ $r2 = 0 ] && grep -q "Listo: Hispa-64 .* está en la copia A" <<< "$a2" && hayq "$S" "${LIN}[0-9A-F]+ ranura=A probando" && hayq "$S" "^Sistema: la copia A lleva 15 s en marcha: se queda como la de cada día \(el grubenv: actual=A\)" && grep -q "En marcha: la copia A" <<< "$a2"; then
  ok "[local] ADMIN ACTUALIZAR local: «$(grep -m1 '^ACTUALIZAR: local: ' <<< "$a2" | sed 's/^ACTUALIZAR: //' | cut -c1-120)»; la copia A, escrita y comprobada; reiniciar: «ranura=A probando» y actual=A"
else ko "[local] código $r2: $(grep -E '^actualiza_vps|^ACTUALIZAR|Listo' <<< "$a2" | tail -5 | paste -sd '|' | cut -c1-600) | $(SQ "$S" | grep -aE "^Línea|^Sistema: la copia|parado" | tail -3 | paste -sd '|')"; fi
sleep 25
# 5. un núcleo que no arranca: GRUB vuelve sola a la de antes
read -r si sf <<< "$(parte "$NUEVA" 3)"
rm -rf "$T/A"; mcopy -s -n -i "$NUEVA@@$((si * 512))" ::/boot/A "$T/" 2> /dev/null
cat > "$T/roto.asm" <<'ASM'
; un núcleo de multiboot2 que no arranca: un triple fallo nada más entrar (la cabecera, con la entrada de UEFI de 64 bits)
bits 32
org 0x100000
inicio:
  dd 0xE85250D6, 0, cab_fin - inicio, 0x100000000 - (0xE85250D6 + (cab_fin - inicio))
  dw 2, 0
  dd 24, inicio, inicio, fin_carga, fin_carga
  dw 3, 0
  dd 12, entrada, 0
  dw 7, 0
  dd 8
  dw 9, 0
  dd 12, entrada64, 0
  dw 0, 0
  dd 8
cab_fin:
entrada:
  cli
  lidt [idt_nula]
  int3
  hlt
bits 64
entrada64:
  cli
  lidt [idt_nula]
  int3
  hlt
idt_nula: dw 0
  dq 0
fin_carga:
ASM
nasm -f bin "$T/roto.asm" -o "$T/ROTO.BIN" && python3 -I "$AQUI/programas/instalar/catalogo64.py" sistema "$T/ROTO.H64" 9.9.9 "$T/ROTO.BIN" "$T/A/HISPA64.SIM" "$T/A/prog" > /dev/null
n3=$(cuentaq "$S" "$LIN")
bash "$AV" local anamaria@127.0.0.1 "$T/ROTO.H64" > "$T/act3.txt" 2>&1; r3=$?
a3=$(tr -d '\r' < "$T/act3.txt")
if grep -q "Listo: Hispa-64 9.9.9 está en la copia B" <<< "$a3" && hayq "$S" "${LIN}[0-9A-F]+ ranura=A vuelta=B" && grep -q "En marcha: la copia A" <<< "$a3"; then
  ok "[vuelta sola] un núcleo que no arranca (un triple fallo), con «local» en la copia B: al reiniciar, QEMU se reinicia solo y GRUB vuelve sola a la A («ranura=A vuelta=B»); ACTUALIZAR estado: «$(grep -m1 'En marcha: la copia' <<< "$a3" | sed 's/.*En marcha: //' | cut -c1-100)» (código $r3)"
else ko "[vuelta sola] código $r3: $(grep -E '^actualiza_vps|Listo|En marcha' <<< "$a3" | tail -4 | paste -sd '|' | cut -c1-500) | $(SQ "$S" | grep -aE "$LIN" | tail -2 | paste -sd '|')"; fi
# 6. «local» en producción (con clave): sin catálogo firmado al lado, nada
K=$T/clave; rm -rf "$K"; mkdir -p "$K/c"
IN=$AQUI/programas/instalar
PUBK=$(python3 -I "$IN/catalogo64.py" clave "$K/prueba.key" 2> "$K/err.txt")
PUBKQ=$(python3 -I "$IN/catalogo64.py" publicapq "$K/prueba.key" 2>> "$K/err.txt")
python3 -I "$IN/catalogo64.py" clave "$K/otra.key" > /dev/null 2>> "$K/err.txt"
CLAVE_PRUEBA=$PUBK CLAVE_PRUEBA_PQ=$PUBKQ bash "$IN/hazinstalar.sh" "$K/ap" > "$K/ap.txt" 2>&1
fk=""
[ -s "$K/ap/ACTUALIZAR" ] && grep -qaF "$PUBKQ" "$K/ap/ACTUALIZAR" || fk="ACTUALIZAR con la clave de prueba no se ha hecho ($(tail -n 2 "$K/ap.txt" "$K/err.txt" | paste -sd '|' | cut -c1-200))"
if [ -z "$fk" ]; then
  rm -rf "$K/A"; cp -r "$T/A" "$K/A"
  ls "$K/A/prog" | grep -qE '^ACTUALIZAR(\.xz)?$' || fk="ACTUALIZAR no va suelto en prog/ (¿en HISPA64.PAQ?)"
  rm -f "$K/A/prog/ACTUALIZAR" "$K/A/prog/ACTUALIZAR.xz"; cp "$K/ap/ACTUALIZAR" "$K/A/prog/ACTUALIZAR"
  VK=$(head -n 1 "$K/A/VERSION" | tr -d '\r')
  python3 -I "$IN/catalogo64.py" sistema "$K/c/SISTEMA-PQ.H64" "$VK" "$K/A/HISPA64.BIN" "$K/A/HISPA64.SIM" "$K/A/prog" > /dev/null || fk="catalogo64.py sistema"
fi
if [ -n "$fk" ]; then ko "[local con clave] $fk"
else
  # a la copia B con el «local» de ensayo de la A (sin catálogo al lado: sin firma), y estrenarla
  bash "$AV" local anamaria@127.0.0.1 "$K/c/SISTEMA-PQ.H64" > "$K/act-pq.txt" 2>&1; rk=$?
  ak=$(tr -d '\r' < "$K/act-pq.txt")
  if [ $rk = 0 ] && grep -q "Listo: Hispa-64 .* está en la copia B" <<< "$ak" && grep -q "En marcha: la copia B" <<< "$ak"; then
    ok "[local con clave] el sistema nuevo con un ACTUALIZAR con clave (de prueba: $(cut -c1-16 <<< "$PUBK")…), escrito sin firma por el «local» de ensayo en la copia B y estrenado"
  else ko "[local con clave] no se ha podido estrenar (código $rk): $(grep -E '^actualiza_vps|^ACTUALIZAR|Listo|En marcha' <<< "$ak" | tail -4 | paste -sd '|' | cut -c1-400)"; fi
  sleep 25
  ADM() { python3 -I "$AQUI/programas/servidor/pruebas/admin_ssh.py" "$P22" "$T/k" "$T/kh" anamaria@127.0.0.1 "$@" 2>&1 | tr -d '\r'; }
  # los catálogos, aquí (sobre el mismo archivo, con su nombre de allí)
  hazcat() {   # DIR CLAVE [VERSION-FALSA] [caducado]
    mkdir -p "$1"; ln -f "$K/c/SISTEMA-PQ.H64" "$1/SISTEMA-NUEVO.H64"
    python3 -I "$IN/catalogo64.py" catalogo "$1" > /dev/null
    [ -n "${3:-}" ] && sed -i "s/^sistema=[^ ]* /sistema=$3 /" "$1/CATALOGO.TXT"
    if [ "${4:-}" = caducado ]; then
      # (firmado hace 100 días, para 1: catalogo64.py con la hora atrasada; corre su
      # main al cargarse, así que se carga como programa con los argumentos de «firma»)
      python3 -I -c "
import runpy, sys, time
real = time.time; time.time = lambda: real() - 100 * 86400
sys.argv = [sys.argv[1], 'firma', sys.argv[2], sys.argv[3], '--dias', '1']
try:
    runpy.run_path(sys.argv[0], run_name='__main__')
except SystemExit as x:
    sys.exit(x.code)" "$IN/catalogo64.py" "$1" "$2" > /dev/null
    else python3 -I "$IN/catalogo64.py" firma "$1" "$2" > /dev/null; fi
  }
  # (el bueno, el último: su serie —la hora— no puede ser menor que la del de la versión
  # menor, que pasa las firmas y deja su serie en /sistema/ACTUALIZA.SER)
  hazcat "$K/otra" "$K/otra.key"; hazcat "$K/menor" "$K/prueba.key" 0.1.0; hazcat "$K/caducado" "$K/prueba.key" "" caducado; sleep 1; hazcat "$K/bueno" "$K/prueba.key"
  # todo en un tar (SSHD deja 10 conexiones por minuto desde una IP: pocas y
  # con un minuto entre tandas): cada caso en su carpeta, con su catálogo (o
  # sin él, o sin .FIR) y una copia del .H64 ya subido
  rm -rf "$K/tar"; mkdir -p "$K/tar/k-sin" "$K/tar/k-sinfir" "$K/tar/k-cambia"
  cp "$K/bueno/CATALOGO.TXT" "$K/tar/k-sinfir/"
  # [L-1] k-cambia: el catálogo bueno; entre la comprobación y el «¿Se escribe?»
  # la cuenta pone en su sitio otro sistema (roto.H64: el núcleo que no arranca, 9.9.9)
  cp "$K/bueno/CATALOGO.TXT" "$K/bueno/CATALOGO.FIR" "$K/tar/k-cambia/"; cp "$T/ROTO.H64" "$K/tar/roto.H64"
  for x in otra menor caducado bueno; do mkdir -p "$K/tar/k-$x"; cp "$K/$x/CATALOGO.TXT" "$K/$x/CATALOGO.FIR" "$K/tar/k-$x/"; done
  printf 'cd /casa/anamaria || exit 1\nfor d in k-sin k-sinfir k-otra k-menor k-caducado k-cambia k-bueno; do cp SISTEMA-NUEVO.H64 $d/ || exit 1; done\necho prep-bien\n' > "$K/tar/prep.sh"
  (cd "$K/tar" && tar -cf "$K/casos.tar" k-sin k-sinfir k-otra k-menor k-caducado k-cambia k-bueno roto.H64 prep.sh)
  sleep 61
  timeout 120 ssh "${SO[@]}" anamaria@127.0.0.1 "BUSYBOX dd of=/casa/anamaria/casos.tar bs=65536" < "$K/casos.tar" > /dev/null 2>&1
  shq "BUSYBOX tar -x -f /casa/anamaria/casos.tar -C /casa/anamaria" > /dev/null
  pr=$(shq "BUSYBOX sh /casa/anamaria/prep.sh" | tr -d '\r')
  grep -q "^prep-bien$" <<< "$pr" || ko "[local con clave] no se han podido preparar las carpetas: «$pr»"
  o1=$(ADM ACTUALIZAR --si local)
  sleep 61
  caso() { ADM ACTUALIZAR --si local "/casa/anamaria/$1/SISTEMA-NUEVO.H64"; }
  o0=$(caso k-sin)
  o2=$(caso k-sinfir)
  o3=$(caso k-otra)
  o4=$(caso k-menor)
  o5=$(caso k-caducado)
  sleep 61
  # [L-1] sin --si: comprueba, pregunta; la cuenta cambia el archivo (otra sesión, sin
  # ADMIN) y se contesta «1» (escribirlo): lo escrito tiene que ser lo comprobado
  o7=$(ADMIN_ELIGE=1 ADMIN_ANTES="timeout 120 ssh ${SO[*]} anamaria@127.0.0.1 'BUSYBOX cp /casa/anamaria/roto.H64 /casa/anamaria/k-cambia/SISTEMA-NUEVO.H64' < /dev/null" \
       ADM ACTUALIZAR local /casa/anamaria/k-cambia/SISTEMA-NUEVO.H64)
  v7=$(ADM BUSYBOX cat /sistema/boot/A/VERSION | grep -E '^[0-9]+\.[0-9.]+$' | head -n 1)
  o6=$(caso k-bueno)
  d6=$(ADM BUSYBOX ls /sistema/descargas)
  printf '%s\n== sin ==\n%s\n== sinfir ==\n%s\n== otra ==\n%s\n== menor ==\n%s\n== caducado ==\n%s\n== cambia ==\n%s\n(VERSION de A: %s)\n== bueno ==\n%s\n== descargas ==\n%s\n' "$o1" "$o0" "$o2" "$o3" "$o4" "$o5" "$o7" "$v7" "$o6" "$d6" > "$K/casos.txt"
  f6=""
  grep -q "con su catálogo firmado al lado: CATALOGO.TXT y CATALOGO.FIR" <<< "$o1" && ! grep -q "ENSAYO" <<< "$o1" || f6="$f6; el «Uso:» de producción"
  grep -q "MAL: local sin catálogo" <<< "$o0" && ! grep -q "Listo" <<< "$o0" || f6="$f6; sin catálogo"
  grep -q "MAL: local sin la firma del catálogo" <<< "$o2" && ! grep -q "Listo" <<< "$o2" || f6="$f6; sin CATALOGO.FIR"
  grep -q "MAL: local: el catálogo de .* no vale" <<< "$o3" && ! grep -q "Listo" <<< "$o3" || f6="$f6; firma de otra clave"
  grep -q "MAL: local: la versión baja (0.1.0 < $VK)" <<< "$o4" && ! grep -q "Listo" <<< "$o4" || f6="$f6; versión menor"
  grep -q "MAL: local: el catálogo de .* no vale" <<< "$o5" && grep -qiE "caduc" <<< "$o5" && ! grep -q "Listo" <<< "$o5" || f6="$f6; caducado"
  grep -q "admin_ssh: antes de elegir, .*código 0" <<< "$o7" && grep -q "Listo: Hispa-64 $VK está en la copia A" <<< "$o7" && [ "$v7" = "$VK" ] || f6="$f6; [L-1] el archivo cambiado tras la comprobación (VERSION de A: «$v7»)"
  ! grep -q "local-" <<< "$d6" || f6="$f6; la copia de /sistema/descargas se queda"
  grep -q "local: /casa/anamaria/k-bueno/SISTEMA-NUEVO.H64 (.* octetos, SHA-256 del catálogo firmado, comprobada en la copia de /sistema/descargas), Hispa-64 $VK, a la copia A" <<< "$o6" && grep -q "Listo: Hispa-64 $VK está en la copia A" <<< "$o6" || f6="$f6; el bueno"
  if [ -z "$f6" ]; then
    ok "[local con clave] su «Uso:» pide el catálogo firmado (sin ENSAYO); rechaza: sin catálogo, sin CATALOGO.FIR, con la firma de otra clave, con la versión menor (0.1.0 < $VK) y caducado; [L-1] cambiado por la cuenta tras la comprobación (roto.H64 en su sitio antes del «¿Se escribe?»): en la copia A, lo comprobado ($v7), no 9.9.9; con el bueno (la misma versión, SHA-256 comprobada en la copia de /sistema/descargas, que luego se borra), «Listo» en la copia A"
  else ko "[local con clave] ${f6#; } (en $K/casos.txt) | $(grep -E 'MAL|Listo|caduc|Uso' "$K/casos.txt" | cut -c1-120 | paste -sd '|' | cut -c1-700)"; fi
fi
# 7. [A-1, Claude 1] lo que ACTUALIZAR comprueba y vuelve a abrir vive en
# /sistema/descargas, /sistema/paquetes-cd, /sistema/servicios y
# /sistema/ACTUALIZA.SER: una cuenta (anamaria, uid 1000, SIN ADMIN) no puede
# crear, cambiar ni poner un enlace en ninguna de las cuatro (las doce, con
# BusyBox como esa cuenta). Antes, uid 0 (ADMIN BUSYBOX sh) deja un archivo
# que cambiar en cada carpeta; después mira que todo siga como estaba y lo
# quita. De más: borrar, escribir por un enlace de /tmp (en medio y al final)
# y que ni uid 0 pueda poner un enlace en /sistema (FAT: EPERM; por eso la
# prueba de O_NOFOLLOW con un enlace en el destino no se puede montar).
A1=$T/a1; rm -rf "$A1"; mkdir -p "$A1/t"
ADM1() { python3 -I "$AQUI/programas/servidor/pruebas/admin_ssh.py" "$P22" "$T/k" "$T/kh" anamaria@127.0.0.1 "$@" 2>&1 | tr -d '\r'; }
cat > "$A1/t/a1-prep.sh" <<'E'
for d in /sistema/descargas /sistema/paquetes-cd /sistema/servicios; do
  [ -d $d ] || { mkdir -p $d && echo "prep: creada $d"; }
  echo a1-antes > $d/a1-existe.txt || echo "prep-mal: $d/a1-existe.txt"
done
[ -f /sistema/ACTUALIZA.SER ] || { echo 1 > /sistema/ACTUALIZA.SER && echo "prep: creado /sistema/ACTUALIZA.SER"; }
echo "prep: ACTUALIZA.SER antes: $(cat /sistema/ACTUALIZA.SER)"
echo "prep: uid 0, ln -s en /sistema/descargas: $( { ln -s /casa/anamaria/a1-dest.txt /sistema/descargas/a1-enlace-root 2>&1; echo "código $?"; } | tr '\n' ' ')"
echo a1-prep-bien
E
cat > "$A1/t/a1.sh" <<'E'
echo "a1: soy $(id -u) ($(id -un 2>/dev/null))"
echo a1-dest > /casa/anamaria/a1-dest.txt
w() { echo a1-cuenta > "$1"; }
a() { echo a1-cuenta >> "$1"; }
r() {   # ETIQUETA ORDEN...
  local e=$1 o c; shift
  o=$("$@" 2>&1); c=$?
  echo "$e | código $c | $(echo "$o" | head -n 1)"
}
for d in /sistema/descargas /sistema/paquetes-cd /sistema/servicios; do
  r "a1: $d (a) crear" w $d/a1-nuevo.servicio
  r "a1: $d (b) cambiar" a $d/a1-existe.txt
  r "a1: $d (c) enlace" ln -s /casa/anamaria/a1-dest.txt $d/a1-enlace
done
r "a1: /sistema/ACTUALIZA.SER (a) crear" w /sistema/ACTUALIZA.SER
r "a1: /sistema/ACTUALIZA.SER (b) cambiar" a /sistema/ACTUALIZA.SER
r "a1: /sistema/ACTUALIZA.SER (c) enlace" ln -s /casa/anamaria/a1-dest.txt /sistema/ACTUALIZA.SER
r "a1x: borrar /sistema/ACTUALIZA.SER" rm -f /sistema/ACTUALIZA.SER
r "a1x: borrar /sistema/descargas/a1-existe.txt" rm -f /sistema/descargas/a1-existe.txt
rm -f /tmp/a1-c /tmp/a1-s
ln -s /sistema/descargas /tmp/a1-c && ln -s /sistema/ACTUALIZA.SER /tmp/a1-s && echo "a1x: enlaces en /tmp, puestos"
r "a1x: escribir /tmp/a1-c/a1-por-tmp.txt (-> /sistema/descargas)" w /tmp/a1-c/a1-por-tmp.txt
r "a1x: escribir /tmp/a1-s (-> /sistema/ACTUALIZA.SER)" a /tmp/a1-s
rm -f /tmp/a1-c /tmp/a1-s /casa/anamaria/a1-dest.txt
echo a1-fin
E
cat > "$A1/t/a1-mira.sh" <<'E'
for d in /sistema/descargas /sistema/paquetes-cd /sistema/servicios; do
  echo "mira: $d/a1-existe.txt: $(cat $d/a1-existe.txt 2>&1)"
  for f in a1-nuevo.servicio a1-enlace a1-por-tmp.txt; do [ -e $d/$f ] || [ -L $d/$f ] && echo "mira: SOBRA $d/$f"; done
  rm -f $d/a1-existe.txt $d/a1-enlace-root
done
echo "mira: ACTUALIZA.SER después: $(cat /sistema/ACTUALIZA.SER 2>&1)"
echo a1-mira-bien
E
(cd "$A1/t" && tar -cf "$A1/a1.tar" a1-prep.sh a1.sh a1-mira.sh)
sleep 61
timeout 120 ssh "${SO[@]}" anamaria@127.0.0.1 "BUSYBOX dd of=/casa/anamaria/a1.tar bs=65536" < "$A1/a1.tar" > /dev/null 2>&1
shq "BUSYBOX tar -x -f /casa/anamaria/a1.tar -C /casa/anamaria" > /dev/null
p1=$(ADM1 BUSYBOX sh /casa/anamaria/a1-prep.sh)
s1=$(shq "BUSYBOX sh /casa/anamaria/a1.sh" | tr -d '\r')
m1=$(ADM1 BUSYBOX sh /casa/anamaria/a1-mira.sh)
printf '== prep (uid 0) ==\n%s\n== la cuenta (sin ADMIN) ==\n%s\n== mira (uid 0) ==\n%s\n' "$p1" "$s1" "$m1" > "$A1/salida.txt"
fa=""
grep -q "^a1: soy 1000 " <<< "$s1" || fa="$fa; no corre como uid 1000"
[ "$(grep -c '^a1: /sistema/.* | código [1-9][0-9]* | .*Permission denied' <<< "$s1")" = 12 ] || fa="$fa; no son 12 «Permission denied»: $(grep '^a1: /sistema' <<< "$s1" | grep -v 'Permission denied' | paste -sd '/' | cut -c1-300)"
grep -q "^a1-prep-bien$" <<< "$p1" && ! grep -q "^prep-mal" <<< "$p1" || fa="$fa; la preparación (uid 0)"
ser0=$(grep -m1 '^prep: ACTUALIZA.SER antes: ' <<< "$p1" | sed 's/^prep: ACTUALIZA.SER antes: //')
ser1=$(grep -m1 '^mira: ACTUALIZA.SER después: ' <<< "$m1" | sed 's/^mira: ACTUALIZA.SER después: //')
[ -n "$ser0" ] && [ "$ser0" = "$ser1" ] || fa="$fa; ACTUALIZA.SER cambia («$ser0» → «$ser1»)"
[ "$(grep -c '^mira: /sistema/[a-z-]*/a1-existe.txt: a1-antes$' <<< "$m1")" = 3 ] || fa="$fa; algún a1-existe.txt cambiado: $(grep 'a1-existe' <<< "$m1" | paste -sd '|')"
! grep -q "^mira: SOBRA" <<< "$m1" && grep -q "^a1-mira-bien$" <<< "$m1" || fa="$fa; $(grep -E '^mira: SOBRA|a1-mira' <<< "$m1" | paste -sd '|')"
if [ -z "$fa" ]; then
  ok "[A-1] la cuenta «anamaria» (uid 1000, sin ADMIN), con BusyBox, en /sistema/descargas, /sistema/paquetes-cd, /sistema/servicios y /sistema/ACTUALIZA.SER: crear, cambiar y poner un enlace, las 12 «Permission denied» (EACCES); después, uid 0 lo ve todo como estaba (ACTUALIZA.SER «$ser0», los a1-existe.txt sin tocar, nada nuevo)"
else ko "[A-1] ${fa#; } (en $A1/salida.txt)"; fi
fx=""
[ "$(grep -c '^a1x: .* | código [1-9][0-9]* | .*Permission denied' <<< "$s1")" = 4 ] && grep -q "^a1x: enlaces en /tmp, puestos$" <<< "$s1" || fx="$fx; $(grep '^a1x' <<< "$s1" | grep -v 'Permission denied' | paste -sd '|' | cut -c1-300)"
grep -q "^prep: uid 0, ln -s en /sistema/descargas: .*Operation not permitted.*código [1-9]" <<< "$p1" || fx="$fx; uid 0 y el enlace en /sistema: «$(grep '^prep: uid 0' <<< "$p1")»"
if [ -z "$fx" ]; then
  ok "[A-1] y de más: la cuenta no borra /sistema/ACTUALIZA.SER ni un archivo de /sistema/descargas, ni escribe por un enlace suyo de /tmp (a /sistema/descargas, en medio de la ruta; a /sistema/ACTUALIZA.SER, al final): «Permission denied»; ni uid 0 puede poner un enlace en /sistema (FAT: «Operation not permitted», EPERM)"
else ko "[A-1] de más: ${fx#; } (en $A1/salida.txt)"; fi
para
# la casa y el sistema, bien (fsck.fat)
read -r ci cf <<< "$(parte "$D" 4)"; read -r si sf <<< "$(parte "$D" 3)"
dd if="$D" of="$T/p3" bs=4M iflag=skip_bytes,count_bytes skip=$((si * 512)) count=$(((sf - si + 1) * 512)) status=none
dd if="$D" of="$T/p4" bs=4M iflag=skip_bytes,count_bytes skip=$((ci * 512)) count=$(((cf - ci + 1) * 512)) conv=sparse status=none
if fsck.fat -n "$T/p3" > /dev/null 2>&1 && fsck.fat -n "$T/p4" > /dev/null 2>&1; then
  ok "al acabar, fsck.fat del sistema (las dos copias) y de la casa: bien"
else ko "fsck.fat: sistema $(fsck.fat -n "$T/p3" 2>&1 | tail -1); casa $(fsck.fat -n "$T/p4" 2>&1 | tail -1)"; fi
rm -f "$D" "$T/p3" "$T/p4"
echo "actualiza: $BIEN bien, $MAL mal"
