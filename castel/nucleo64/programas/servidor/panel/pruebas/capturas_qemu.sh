#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# capturas_qemu.sh T OBRA PUERTO - el Panel Hispa en Hispa-64 de verdad (QEMU),
# con datos de ejemplo, para sacar las capturas (capturas.js, con Chrome)
# SIN NADA del equipo donde se hace: el panel enseña lo de Hispa-64 en QEMU.
# Deja el panel (directo, sin TLS) en 127.0.0.1:PUERTO y espera hasta que
# aparezca OBRA/fin (o 30 minutos); dice «listo SECRETO» (el del TOTP de la
# cuenta de ejemplo «anamaria», contraseña «Clave-ñ€9x»). Lo de QEMU, en su
# grupo (setsid), y se para con kill -- -PGID.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../../../.." && pwd)
R=$(cd "$N64/../.." && pwd)
T=$(cd "${1:?uso: capturas_qemu.sh T OBRA PUERTO}" && pwd)
Q=${2:?}; PX=${3:?}
rm -rf "$Q"; mkdir -p "$Q"; Q=$(cd "$Q" && pwd)
U=$N64/programas/usuarios
gcc -O2 -I"$U" -I"$R/terceros/monocypher" -o "$Q/haz_phc" "$AQUI/haz_phc.c" "$U/cuentas.c" "$R/terceros/monocypher/monocypher.c" 2> /dev/null || exit 1
D=$Q/disco.img; truncate -s 160M "$D"
sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
C=$Q/c; mkdir -p "$C/.hispa/servicios" "$C/.hispa/panel"
SEC=$(python3 -I -c "import base64, os; print(base64.b32encode(os.urandom(20)).decode())")
echo "anamaria:1000:1:Ana María:$("$Q/haz_phc" 'Clave-ñ€9x')" > "$C/.hispa/usuarios"
echo "anamaria:$SEC:0:" > "$C/.hispa/panel/2fa.txt"
printf 'cf_abrir=8091/tcp:todos,80/tcp:todos,443/tcp:todos\n' > "$C/.hispa/seguridad.txt"
printf 'descripcion=La web de la asociación (ejemplo)\norden=MSERV eco 60 web\nusuario=web\n' > "$C/.hispa/servicios/miweb.servicio"
printf 'descripcion=Copias de una web antigua (se cae: ejemplo)\norden=MSERV cae 3\nintentos=1\n' > "$C/.hispa/servicios/viejo.servicio"
printf 'descripcion=Un servicio parado (ejemplo)\norden=MSERV eco 60 parado\narranque=no\n' > "$C/.hispa/servicios/pruebas.servicio"
printf '# las tareas programadas\n30 3 * * * root PANEL --copia web-diaria\n*/15 * * * * web MSERV eco 1 limpia\n' > "$C/.hispa/servicios/cron.txt"
printf '# copias\nweb-diaria|web:ejemplo.es|30 3 * * *|7\nfuera|web:ejemplo.es|0 4 * * 1|4|sftp:copias@copias.ejemplo.es:22:/copias\n' > "$C/.hispa/panel/copias.txt"
for s in panel-ayudante cron; do cp "$N64/programas/servidor/panel/servicios/$s.servicio" "$C/.hispa/servicios/"; done
sed 's|^orden=PANEL --servicio$|orden=PANEL --servicio --directo 0.0.0.0:8091|' "$N64/programas/servidor/panel/servicios/panel.servicio" > "$C/.hispa/servicios/panel.servicio"
(cd "$C" && mcopy -s -i "$Q/casa.part" .hispa ::/)
dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR PANEL; do MODS="$MODS,$T/prog/$p"; done
KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
# shellcheck disable=SC2086
setsid timeout 1800 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
  -append "servidor rapido casa=nvme0p1" -display none -serial file:"$Q/serie.txt" -machine q35 -rtc base=utc \
  -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
  -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$PX-:8091 > "$Q/qemu.txt" 2>&1 < /dev/null &
PG=$!
for _ in $(seq 1 240); do iconv -f CP437 -t UTF-8 "$Q/serie.txt" 2> /dev/null | grep -q "el panel, en 127.0.0.1:8090" && break; sleep 0.5; done
echo "listo $SEC"
for _ in $(seq 1 1800); do [ -f "$Q/fin" ] && break; kill -0 "$PG" 2> /dev/null || break; sleep 1; done
[ "$PG" -gt 1 ] && kill -- -"$PG" 2> /dev/null
echo "acabado"
