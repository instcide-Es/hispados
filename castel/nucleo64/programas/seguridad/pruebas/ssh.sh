#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/seguridad/pruebas/ssh.sh - las pruebas de SSH y SSHD de
# Hispa-64 (programas/seguridad/ssh). Los dos programas son ELF64 estáticos
# con musl: corren igual en Linux, así que primero en el anfitrión:
#   1. SSHD (con una base de usuarios de prueba, Argon2id) contra el ssh de
#      OpenSSH: con llave, con contraseña (ñ, €, @ y \), con una mala (no), la
#      orden y su código, la terminal (pty de verdad del anfitrión) y por
#      tuberías (lo de Hispa-64 sin terminales virtuales), la llave del equipo
#      en el formato de OpenSSH (ssh-keygen la lee);
#   2. SSH contra un sshd de OpenSSH propio (127.0.0.1, puerto alto): la llave
#      propia hecha sola y en el formato de OpenSSH (ssh-keygen -y), el equipo
#      nuevo (se pregunta y se recuerda en known_hosts), la orden y su código,
#      la llave del equipo cambiada (no se entra);
#   3. SSH contra SSHD (los dos nuestros): llave y contraseña.
# Y luego en QEMU (si hay núcleo: HISPA64=carpeta con HISPA64.BIN y HISPA64.SIM,
# /tmp/hispa64-seg si no se dice; si no lo hay, se dice y se salta):
#   4. «SSHD --una» dentro de Hispa-64 (RED.PRB, dos veces) y el ssh de
#      OpenSSH del anfitrión entrando por el puerto reenviado de QEMU, con
#      llave: la orden «HOLA uno dos» de la unidad (y su código) y «eco hola ñ
#      \ @», una orden del intérprete ORDENES.
# Uso: ssh.sh [CARPETA]   (acaba con «ssh: N bien, M mal»)
AQUI=$(cd "$(dirname "$0")" && pwd)
SEG=$(dirname "$AQUI")
N64=$(cd "$SEG/../.." && pwd)
T=${1:-/tmp/hispa64-ssh}
rm -rf "$T"; mkdir -p "$T"
T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
GRUPOS=""
para_todo() { local g; for g in $GRUPOS; do kill -- -"$g" 2> /dev/null; done; }
trap para_todo EXIT
lanza() {   # LOG ORDEN...: en su propio grupo (setsid); su PGID en $PG
  setsid "${@:2}" > "$1" 2>&1 < /dev/null &
  PG=$!
  GRUPOS="$GRUPOS $PG"
}
espera_linea() {   # ARCHIVO TEXTO SEGUNDOS
  local i
  for i in $(seq 1 $(($3 * 10))); do grep -q -- "$2" "$1" 2> /dev/null && return 0; sleep 0.1; done
  return 1
}
P=$((20000 + $$ % 20000))
echo "== SSH y SSHD de Hispa-64 =="

# ---- los programas: los de Hispa-64 y los del anfitrión (otra base de usuarios) ----
if "$SEG/ssh/hazssh.sh" "$T/h64" > "$T/haz.txt" 2>&1 && CU_BASE="$T/casa/.hispa/usuarios" OBJ_SUFIJO=-anf "$SEG/ssh/hazssh.sh" "$T/anf" >> "$T/haz.txt" 2>&1; then
  ok "se hacen SSH ($(stat -c %s "$T/h64/SSH") octetos) y SSHD ($(stat -c %s "$T/h64/SSHD")), ELF64 estáticos con musl"
else ko "no se hacen: $(tail -3 "$T/haz.txt" | paste -sd ' ')"; echo "ssh: $BIEN bien, $MAL mal"; exit 1; fi
R=$(cd "$N64/../.." && pwd)
O=$R/build/ssh64-obj-anf
cat > "$T/hazclave.c" <<'C'
#include <stdio.h>
#include "cuentas.h"
int main(int c, char **v) { char p[200]; if (c < 2 || cu_hash(v[1], p, sizeof p)) return 1; puts(p); return 0; }
C
"$R/build/musl/bin/musl-gcc" -static -I"$O" -o "$T/hazclave" "$T/hazclave.c" "$O/cuentas.o" "$O/monocypher.o" 2> "$T/hc.txt" || ko "no se hace hazclave: $(head -2 "$T/hc.txt")"

# [0.14] 1 a 3, en el anfitrión, solo como root: SSHD tiene que correr como
# uid 0 (y entra como ana, uid 1000) y el sshd de OpenSSH deja entrar como
# root. Sin root (el ThinkPad E14, el PC: el usuario carlos), se dice y se
# salta; lo de QEMU (4) va siempre
if [ "$(id -u)" = 0 ]; then
# ---- 1. SSHD contra el ssh de OpenSSH ----
CLAVE='Clave-ñ€@\1'
mkdir -p "$T/casa/.hispa" "$T/casa/ana/.ssh" "$T/casa/luis/.ssh"
chmod 755 "$T/casa" "$T/casa/ana" "$T/casa/luis"
{ echo "ana:1000:1:Ana María:$("$T/hazclave" "$CLAVE")"; echo "luis:1001:0:Luis:"; } > "$T/casa/.hispa/usuarios"
printf 'sshd=no\nsshd_puerto=%s\nsshd_contrasena=si\n' "$P" > "$T/seg.txt"
ssh-keygen -q -t ed25519 -N '' -f "$T/k" -C prueba
cp "$T/k.pub" "$T/casa/ana/.ssh/authorized_keys"
printf '%s\n' "$CLAVE" > "$T/clave.txt"
printf '#!/bin/sh\ncat "%s"\n' "$T/clave.txt" > "$T/pide.sh"; chmod +x "$T/pide.sh"
printf '#!/bin/sh\necho mala\n' > "$T/mala.sh"; chmod +x "$T/mala.sh"
SSHO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$T/kh -o BatchMode=no -o ConnectTimeout=10 -p $P"
sshd_una() {   # LOG [más entorno]
  local l=$1; shift
  lanza "$l" env HISPA_CASA="$T/casa" HISPA_SEGURIDAD="$T/seg.txt" HISPA_SSHD_SHELL=/bin/sh "$@" "$T/anf/SSHD" --una
  espera_linea "$l" "escuchando en el puerto $P" 10
}
# a) con llave: la orden y su código
sshd_una "$T/d1.txt"
out=$(timeout 30 ssh $SSHO -i "$T/k" -o PasswordAuthentication=no ana@127.0.0.1 'printf "hola ñ \\\\ @\n"; id -u; pwd; exit 3' 2> "$T/c1.txt"); c=$?
sleep 0.5
if [ $c = 3 ] && [ "$out" = "$(printf 'hola ñ \\ @\n1000\n%s' "$T/casa/ana")" ] && grep -q "^sshd: entra ana (uid 1000) desde 127.0.0.1 con su llave$" "$T/d1.txt"; then
  ok "SSHD con llave (ssh de OpenSSH): la orden como ana (uid 1000, en su casa), «hola ñ \\ @», código 3; en el registro: $(grep -o 'entra ana.*' "$T/d1.txt")"
else ko "SSHD con llave: código $c, «$out» | $(tail -3 "$T/c1.txt" | paste -sd ' ') | $(paste -sd ' ' "$T/d1.txt" | cut -c1-300)"; fi
# la llave del equipo, en el formato de OpenSSH
if ssh-keygen -y -f /tmp/hispa-sshd/llave_equipo > "$T/hk.pub" 2> /dev/null || ssh-keygen -y -f "$T/casa/.hispa/ssh/llave_equipo" > "$T/hk.pub" 2> /dev/null; then
  if grep -q "$(cut -d' ' -f2 "$T/hk.pub")" "$T/kh"; then
    ok "la llave del equipo (en $T/casa/.hispa/ssh/llave_equipo) es una de OpenSSH: ssh-keygen la lee y es la que vio el ssh ($(ssh-keygen -lf "$T/hk.pub" | cut -d' ' -f2))"
  else ko "la llave del equipo no es la que vio el ssh"; fi
else ko "ssh-keygen no lee la llave del equipo"; fi
# b) con contraseña (ñ, €, @, \), sin terminal: SSH_ASKPASS
sshd_una "$T/d2.txt"
out=$(SSH_ASKPASS="$T/pide.sh" SSH_ASKPASS_REQUIRE=force DISPLAY=:0 timeout 60 setsid ssh $SSHO -o PubkeyAuthentication=no -o PreferredAuthentications=password ana@127.0.0.1 'echo con contraseña' < /dev/null 2> "$T/c2.txt"); c=$?
if [ $c = 0 ] && [ "$out" = "con contraseña" ] && grep -q "entra ana (uid 1000) desde 127.0.0.1 con su contraseña" "$T/d2.txt"; then
  ok "SSHD con la contraseña (Argon2id, «$CLAVE»: ñ, €, @ y \\) por el ssh de OpenSSH"
else ko "SSHD con contraseña: código $c, «$out» | $(tail -2 "$T/c2.txt" | paste -sd ' ') | $(paste -sd ' ' "$T/d2.txt" | cut -c1-300)"; fi
# c) con una mala, tres veces: fuera (y la espera crece: 2, 4 s)
sshd_una "$T/d3.txt"
t0=$(date +%s)
SSH_ASKPASS="$T/mala.sh" SSH_ASKPASS_REQUIRE=force DISPLAY=:0 timeout 60 setsid ssh $SSHO -o NumberOfPasswordPrompts=3 -o PubkeyAuthentication=no -o PreferredAuthentications=password ana@127.0.0.1 'echo no' < /dev/null > "$T/o3.txt" 2> "$T/c3.txt"; c=$?
t1=$(date +%s)
if [ $c = 255 ] && [ ! -s "$T/o3.txt" ] && [ "$(grep -c 'contraseña que no vale para «ana»' "$T/d3.txt")" -ge 2 ] && [ $((t1 - t0)) -ge 6 ]; then
  ok "SSHD con una contraseña mala: no se entra ($(grep -c 'contraseña que no vale' "$T/d3.txt") intentos, $((t1 - t0)) s: la espera crece)"
else ko "SSHD con contraseña mala: código $c, $((t1 - t0)) s | $(paste -sd ' ' "$T/d3.txt" | cut -c1-300)"; fi
# d) luis no tiene contraseña: con contraseña no entra; ni un usuario que no existe con llave
sshd_una "$T/d4.txt"
SSH_ASKPASS="$T/pide.sh" SSH_ASKPASS_REQUIRE=force DISPLAY=:0 timeout 40 setsid ssh $SSHO -o NumberOfPasswordPrompts=1 -o PubkeyAuthentication=no luis@127.0.0.1 'echo no' < /dev/null > "$T/o4.txt" 2> /dev/null; c1=$?
sshd_una "$T/d5.txt"
timeout 30 ssh $SSHO -i "$T/k" -o PasswordAuthentication=no nadie@127.0.0.1 'echo no' > "$T/o5.txt" 2> /dev/null; c2=$?
if [ $c1 = 255 ] && [ $c2 = 255 ] && [ ! -s "$T/o4.txt" ] && [ ! -s "$T/o5.txt" ]; then
  ok "SSHD: la cuenta sin contraseña no entra con contraseña, y uno que no existe no entra con llave"
else ko "SSHD deja entrar a quien no debe ($c1, $c2)"; fi
# e) la terminal: con pty de verdad (la del anfitrión) y por tuberías (Hispa-64 sin /dev/ptmx)
for modo in pty tuberias; do
  if [ $modo = pty ]; then sshd_una "$T/d6$modo.txt"; else sshd_una "$T/d6$modo.txt" HISPA_SSHD_SIN_PTY=1; fi
  out=$( (sleep 1; printf 'echo dentro-$((6*7))\r'; sleep 1; printf 'exit 5\r'; sleep 2) | timeout 30 ssh $SSHO -tt -i "$T/k" -o PasswordAuthentication=no ana@127.0.0.1 2> "$T/c6$modo.txt"); c=$?
  if [ $c = 5 ] && grep -q "dentro-42" <<< "$out" && grep -q "el intérprete" "$T/d6$modo.txt"; then
    ok "SSHD, la terminal ($modo: $(grep -o 'el intérprete.*' "$T/d6$modo.txt" | head -1)): lo tecleado, «dentro-42», y exit 5"
  else ko "SSHD, la terminal ($modo): código $c, «$(tr -d '\r' <<< "$out" | paste -sd '|' | cut -c1-200)» | $(paste -sd ' ' "$T/d6$modo.txt" | cut -c1-300)"; fi
done

# ---- 2. SSH contra un sshd de OpenSSH ----
DO=$T/openssh; mkdir -p "$DO" "$T/hc"
P2=$((P + 1))
ssh-keygen -q -t ed25519 -N '' -f "$DO/hk"
cat > "$DO/prueba.sh" <<'EOF'
#!/bin/sh
if [ -n "$SSH_ORIGINAL_COMMAND" ]; then echo "orden: $SSH_ORIGINAL_COMMAND"; exit 3; fi
echo "sin orden"
EOF
chmod +x "$DO/prueba.sh"
cat > "$DO/config" <<EOF
Port $P2
ListenAddress 127.0.0.1
HostKey $DO/hk
PidFile $DO/sshd.pid
AuthorizedKeysFile $DO/ak
StrictModes no
UsePAM no
PasswordAuthentication no
KbdInteractiveAuthentication no
PermitRootLogin prohibit-password
ForceCommand $DO/prueba.sh
AllowTcpForwarding no
X11Forwarding no
EOF
HOME="$T/hc" USER=root "$T/h64/SSH" --llave > "$DO/ak" 2> "$T/l.txt"
if [ -s "$T/hc/.ssh/id_ed25519" ] && [ "$(ssh-keygen -y -f "$T/hc/.ssh/id_ed25519" 2> /dev/null | cut -d' ' -f1,2)" = "$(cut -d' ' -f1,2 "$DO/ak")" ] \
   && [ "$(stat -c %a "$T/hc/.ssh/id_ed25519")" = 600 ] && grep -q "^ssh-ed25519 " "$T/hc/.ssh/id_ed25519.pub"; then
  ok "SSH --llave: la llave propia nueva, en el formato de OpenSSH (ssh-keygen -y da la misma pública), 0600, y su .pub"
else ko "SSH --llave: $(cat "$T/l.txt" | paste -sd ' ')"; fi
lanza "$DO/log.txt" /usr/sbin/sshd -D -f "$DO/config" -E "$DO/sshd.log"
espera_linea "$DO/sshd.log" "Server listening" 10 || sleep 1
out=$(printf 's\n' | HOME="$T/hc" timeout 30 "$T/h64/SSH" -p $P2 root@127.0.0.1 hola ñ '\' @ 2> "$T/s1.txt"); c=$?
if [ $c = 3 ] && [ "$out" = 'orden: hola ñ \ @' ] && grep -q "Es la primera vez que se entra en \[127.0.0.1\]:$P2" "$T/s1.txt" \
   && grep -q "^\[127.0.0.1\]:$P2 ssh-ed25519 $(cut -d' ' -f2 "$DO/hk.pub")$" "$T/hc/.ssh/known_hosts"; then
  ok "SSH contra OpenSSH: el equipo nuevo (se pregunta, «s», y se recuerda en known_hosts), la llave propia, la orden «hola ñ \\ @» y su código (3)"
else ko "SSH contra OpenSSH: código $c, «$out» | $(paste -sd ' ' "$T/s1.txt" | cut -c1-300)"; fi
out=$(HOME="$T/hc" timeout 30 "$T/h64/SSH" -p $P2 root@127.0.0.1 otra < /dev/null 2> "$T/s2.txt"); c=$?
if [ $c = 3 ] && [ "$out" = 'orden: otra' ] && ! grep -q "primera vez" "$T/s2.txt"; then
  ok "SSH, la segunda vez: el equipo ya conocido, sin preguntar"
else ko "SSH la segunda vez: $c | $(paste -sd ' ' "$T/s2.txt" | cut -c1-200)"; fi
kill -- -"$PG" 2> /dev/null; sleep 0.5
rm -f "$DO/hk" "$DO/hk.pub"; ssh-keygen -q -t ed25519 -N '' -f "$DO/hk"
lanza "$DO/log2.txt" /usr/sbin/sshd -D -f "$DO/config" -E "$DO/sshd2.log"
espera_linea "$DO/sshd2.log" "Server listening" 10 || sleep 1
out=$(printf 's\n' | HOME="$T/hc" timeout 30 "$T/h64/SSH" -p $P2 root@127.0.0.1 no 2> "$T/s3.txt"); c=$?
if [ $c = 255 ] && [ -z "$out" ] && grep -q "LA LLAVE DE ESTE EQUIPO HA CAMBIADO" "$T/s3.txt" && grep -q "No se entra" "$T/s3.txt"; then
  ok "SSH: la llave del equipo cambiada: el aviso grande y no se entra (código 255)"
else ko "SSH con la llave cambiada: $c «$out» | $(paste -sd ' ' "$T/s3.txt" | cut -c1-200)"; fi
kill -- -"$PG" 2> /dev/null

# ---- 3. SSH contra SSHD ----
mkdir -p "$T/hc2"
HOME="$T/hc2" USER=ana "$T/h64/SSH" --llave >> "$T/casa/ana/.ssh/authorized_keys" 2> /dev/null
sshd_una "$T/d7.txt"
out=$(printf 's\n' | HOME="$T/hc2" timeout 30 "$T/anf/SSH" -p $P ana@127.0.0.1 'echo llave $USER; exit 4' 2> "$T/s4.txt"); c=$?
if [ $c = 4 ] && [ "$out" = "llave ana" ] && grep -q "entra ana (uid 1000) desde 127.0.0.1 con su llave" "$T/d7.txt"; then
  ok "SSH contra SSHD (los dos de Hispa-64): con la llave, la orden y su código (4)"
else ko "SSH contra SSHD con llave: $c «$out» | $(paste -sd ' ' "$T/s4.txt" | cut -c1-200) | $(paste -sd ' ' "$T/d7.txt" | cut -c1-200)"; fi
sshd_una "$T/d8.txt"
out=$(printf '%s\n' "$CLAVE" | HOME="$T/hc2" timeout 60 "$T/anf/SSH" -i "$T/nollave" -p $P ana@127.0.0.1 'echo con contraseña' 2> "$T/s5.txt"); c=$?
if [ $c = 0 ] && [ "$out" = "con contraseña" ] && grep -q "con su contraseña" "$T/d8.txt"; then
  ok "SSH contra SSHD con la contraseña (sin llave): «$CLAVE»"
else ko "SSH contra SSHD con contraseña: $c «$out» | $(paste -sd ' ' "$T/s5.txt" | cut -c1-200) | $(paste -sd ' ' "$T/d8.txt" | cut -c1-200)"; fi
# el estado y «--servicio» apagado
o1=$(HISPA_SEGURIDAD="$T/seg.txt" HISPA_CASA="$T/casa" "$T/anf/SSHD" 2>&1)
o2=$(HISPA_SEGURIDAD="$T/seg.txt" HISPA_CASA="$T/casa" timeout 5 "$T/anf/SSHD" --servicio 2>&1); c=$?
if grep -q "^SSHD: apagado (se enciende en Ajustes › Seguridad); puerto $P; se entra con contraseña o con llave.$" <<< "$o1" && grep -q "^La llave del equipo: ssh-ed25519 SHA256:" <<< "$o1" \
   && [ $c = 0 ] && grep -q "apagado (en .* no dice «sshd=si»): no se arranca" <<< "$o2"; then
  ok "SSHD sin nada: el estado (apagado, el puerto, la huella); --servicio con «sshd=no» no arranca"
else ko "SSHD, el estado: «$o1» «$o2» ($c)"; fi

else
  echo "  (sin root: SSHD y el sshd de OpenSSH en el anfitrión, las partes 1 a 3, se saltan)"
  ssh-keygen -q -t ed25519 -N '' -f "$T/k" -C prueba     # (la llave que usa lo de QEMU)
fi
# ---- 1 g. [cuentas E0] donde va la base, un enlace que no lleva a ningún sitio: no es «sin
# cuentas». Antes, SSHD leía con fopen (ENOENT: «no existe») y, fuera del servidor instalado,
# valía la llave de /casa/.ssh para un intérprete de uid 0. Ahora mira como ENTRAR y VENTANAS
# (cu_hay: «no existe» es que no haya nada con ese nombre): no entra nadie.
# SSHD solo corre como uid 0: sin root, en un espacio de usuarios («unshare -r»: uid 0 de
# mentira, que para llegar a mirar la base y la llave basta) y sin separar privilegios; si
# tampoco lo hay, se dice y se salta
RAIZG=""; SEPG=""
if [ "$(id -u)" != 0 ]; then
  if unshare -r true 2> /dev/null; then RAIZG="unshare -r"; SEPG="HISPA_SSHD_SIN_SEPARAR=1"; else RAIZG=no; fi
fi
if [ "$RAIZG" = no ]; then
  echo "  (sin root ni espacio de usuarios: SSHD con un enlace colgante donde va la base, 1 g, se salta)"
else
PG1=$((P + 3))
mkdir -p "$T/casa/.hispa" "$T/casa/.ssh"; chmod 755 "$T/casa"; chmod 700 "$T/casa/.ssh"
[ -f "$T/casa/.ssh/authorized_keys" ] && mv "$T/casa/.ssh/authorized_keys" "$T/casa/.ssh/authorized_keys.g"
cp "$T/k.pub" "$T/casa/.ssh/authorized_keys"
[ -e "$T/casa/.hispa/usuarios" ] && mv "$T/casa/.hispa/usuarios" "$T/casa/.hispa/usuarios.g"
ln -s "$T/casa/.hispa/no-existe" "$T/casa/.hispa/usuarios"
printf 'sshd=no\nsshd_puerto=%s\nsshd_contrasena=si\n' "$PG1" > "$T/seg-g.txt"
# shellcheck disable=SC2086
lanza "$T/dg.txt" $RAIZG env HISPA_CASA="$T/casa" HISPA_SEGURIDAD="$T/seg-g.txt" HISPA_SSHD_SHELL=/bin/sh $SEPG "$T/anf/SSHD" --una
espera_linea "$T/dg.txt" "escuchando en el puerto $PG1" 10
out=$(timeout 30 ssh -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10 -o BatchMode=yes -o PasswordAuthentication=no -p $PG1 -i "$T/k" root@127.0.0.1 'echo dentro-sin-cuentas' < /dev/null 2> "$T/cg.txt"); c=$?
sleep 0.5
unlink "$T/casa/.hispa/usuarios"; [ -e "$T/casa/.hispa/usuarios.g" ] && mv "$T/casa/.hispa/usuarios.g" "$T/casa/.hispa/usuarios"
unlink "$T/casa/.ssh/authorized_keys"; [ -f "$T/casa/.ssh/authorized_keys.g" ] && mv "$T/casa/.ssh/authorized_keys.g" "$T/casa/.ssh/authorized_keys"
if [ $c = 255 ] && [ -z "$out" ] && grep -q "el archivo de cuentas no se puede leer (.*): no entra nadie$" "$T/dg.txt" && ! grep -q "sshd: entra " "$T/dg.txt"; then
  ok "[cuentas E0] SSHD${RAIZG:+ (en un espacio de usuarios, sin root)} con un enlace colgante donde va la base de cuentas (y una llave en /casa/.ssh/authorized_keys): no es «sin cuentas»; no entra nadie: «$(grep -o 'el archivo de cuentas.*' "$T/dg.txt" | head -1 | cut -c1-120)»"
else ko "[cuentas E0] SSHD con un enlace colgante donde va la base lo toma por «sin cuentas»: código $c, «$out» | $(paste -sd ' ' "$T/dg.txt" | cut -c1-400) | $(tail -2 "$T/cg.txt" | paste -sd ' ' | cut -c1-200)"; fi
fi
# ---- 4. en QEMU: SSHD --una en Hispa-64 y el ssh de OpenSSH del anfitrión ----
# (sin casa en el disco: la casa de un solo usuario, uid 0; la llave que entra,
# de un archivo de la unidad con --llaves; la del equipo, en /tmp/hispa-sshd)
K=${HISPA64:-/tmp/hispa64-seg}
if [ -f "$K/HISPA64.BIN" ] && [ -f "$K/HISPA64.SIM" ] && command -v qemu-system-x86_64 > /dev/null; then
  P3=$((P + 2))
  Q=$T/q; mkdir -p "$Q"
  for p in hola ordenes; do
    gcc -static -nostdlib -ffreestanding -fno-stack-protector -fno-pie -no-pie -O2 -fno-builtin -fcf-protection=none \
        -fno-asynchronous-unwind-tables -o "$Q/$(echo $p | tr a-z A-Z)" "$N64/programas/$p.c"
  done
  cp "$T/k.pub" "$Q/AK.PUB"; cp "$T/h64/SSHD" "$Q/SSHD"; cp "$N64/programas/saludo.txt" "$Q/SALUDO.TXT"
  printf 'SSHD --una --puerto 22 --llaves /AK.PUB\nSSHD --una --puerto 22 --llaves /AK.PUB\n' > "$Q/RED.PRB"
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  lanza "$Q/qemu.txt" timeout 240 qemu-system-x86_64 $KV -kernel "$K/HISPA64.BIN" -initrd "$K/HISPA64.SIM,$Q/RED.PRB,$Q/SSHD,$Q/AK.PUB,$Q/HOLA,$Q/ORDENES,$Q/SALUDO.TXT" \
    -append "apagar sinmusl" -display none -serial file:"$Q/serie.txt" -monitor none -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    -no-reboot -m 512 -machine q35 -smp 2 -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P3-:22
  QP=$PG
  KH="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o PasswordAuthentication=no -i $T/k -p $P3"
  if espera_linea "$Q/serie.txt" "sshd: escuchando en el puerto 22" 150; then
    out=$(timeout 90 ssh $KH root@127.0.0.1 HOLA uno dos 2> "$Q/c1.txt"); c1=$?
    for _ in $(seq 1 100); do [ "$(grep -c 'sshd: escuchando en el puerto 22' "$Q/serie.txt")" -ge 2 ] && break; sleep 0.3; done
    out2=$(timeout 90 ssh $KH root@127.0.0.1 'eco hola ñ \ @' 2> "$Q/c2.txt"); c2=$?
  else c1=x; c2=x; fi
  for _ in $(seq 1 300); do kill -0 "$QP" 2> /dev/null || break; sleep 0.2; done
  kill -- -"$QP" 2> /dev/null
  v=$(iconv -f CP437 -t UTF-8 "$Q/serie.txt" 2> /dev/null | tr -d '\r')
  if [ "$c1" = 0 ] && grep -q "^  argc = 3: HOLA uno dos$" <<< "$out" && grep -q "^HOLA: todo bien" <<< "$out" \
     && [ "$c2" = 0 ] && [ "$out2" = 'hola ñ \ @' ] \
     && grep -q "^sshd: entra root (uid 0) desde 10.0.2.2 con su llave$" <<< "$v" && grep -q "^sshd: sin /casa/.hispa" <<< "$v" \
     && [ "$(grep -c "acaba con el código 0, como debe" <<< "$v")" -ge 2 ]; then
    ok "[QEMU] SSHD dentro de Hispa-64 (sin casa: uid 0, la llave del equipo en /tmp) y el ssh de OpenSSH por el puerto reenviado: «HOLA uno dos» de la unidad (código 0) y «eco hola ñ \\ @» por ORDENES"
  else ko "[QEMU] SSHD en Hispa-64: $c1/$c2, «$(paste -sd '|' <<< "$out" | cut -c1-150)» «$out2» | $(paste -sd ' ' "$Q/c1.txt" | cut -c1-150) | $(grep -E '^sshd|^Programa|MAL|parado' <<< "$v" | paste -sd '|' | cut -c1-600)"; fi
else
  echo "  (sin núcleo en $K: la prueba en QEMU se salta)"
fi
echo "ssh: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
