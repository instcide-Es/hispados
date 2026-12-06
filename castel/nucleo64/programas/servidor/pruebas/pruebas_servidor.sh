#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/pruebas_servidor.sh T [PARTES]
# Hispa-Servidor, fase 0 (docs/64/SERVIDOR.md): las pruebas del servidor.
# En T: el núcleo (HISPA64.BIN y HISPA64.SIM) y los programas (T/prog, con
# SERVICIO, HORAD, MSERV, SSHD, SEGURIDAD y ORDENES). PARTES (todas si no se
# dice): anfitrion pq qemu.
#   anfitrion  el gestor (SERVICIO) en Linux, sin root: las dependencias en
#              orden, la espera que se dobla, FALLIDO tras los intentos, para,
#              arranca, reinicia, el SIGKILL al que no para, el registro con la
#              hora y rotado, «lee» (uno nuevo, uno quitado), activa y
#              desactiva (guardado), solo mirar sin ser administrador, la
#              parada en orden con SIGTERM y --comprueba
#   pq         SSH poscuántico (mlkem768x25519-sha256): ML-KEM-768 por dentro
#              (una vuelta y el rechazo implícito) y el SSH de Hispa-64 contra
#              el sshd de OpenSSH del anfitrión que solo deja ese intercambio
#              (OpenSSH 9.9 o más; sin root: entra como el usuario de la prueba)
#   qemu       Hispa-64 con «servidor» (y «tcp=galletas»: todas las
#              conexiones, con SYN cookies) por multiboot, con la casa en un
#              NVMe: los servicios de serie y los de la casa, sus usuarios, el
#              cortafuegos de serie (solo SSH; lo que se abre con SEGURIDAD),
#              la hora contra un SNTP del anfitrión (+30 s: dos rondas y salto)
#              y la corrección suave (500 ppm), SERVICIO por SSH, el gestor
#              matado (--recupera), los vetos de SSHD, y apagar con «SERVICIO
#              apagar»: los servicios en orden y la casa cerrada bien
#   pila       [fase 1] (no va en las de siempre: pide los paquetes, de
#              castel/nucleo64/paquetes/*/receta.sh, en build/paquetes) la
#              pila web en QEMU: nginx (y PHP-FPM, si está) con SERVICIO, una
#              web por HTTP y HTTPS (TLS 1.3 con X25519MLKEM768 por omisión;
#              TLS 1.1 y CBC, rechazados), HTTP/2, gzip, 150 conexiones a la
#              vez, PHP por PHP-FPM y sus extensiones, reinicia/para/arranca,
#              los registros y apagar
# Lo que arranca va en su propio grupo (setsid) y se para con kill -- -PGID;
# toda espera tiene su plazo. Última línea: «servidor: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
SRV=$(dirname "$AQUI")
N64=$(cd "$SRV/../.." && pwd)
R=$(cd "$N64/../.." && pwd)
T=${1:?uso: pruebas_servidor.sh T [PARTES]}
T=$(cd "$T" && pwd)
PARTES=${2:-anfitrion pq qemu}
W=$T/servidor; rm -rf "$W"; mkdir -p "$W"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
# lanza LOG ORDEN... en su propio grupo; su PGID en PG (y en GRUPOS)
lanza() { local l=$1; shift; setsid "$@" > "$l" 2>&1 < /dev/null & PG=$!; GRUPOS="$GRUPOS $PG"; }
espera() {   # ARCHIVO TEXTO SEGUNDOS (grep -E)
  local i
  for i in $(seq 1 $(($3 * 5))); do grep -aqE -- "$2" "$1" 2> /dev/null && return 0; sleep 0.2; done
  return 1
}
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
echo "== Hispa-Servidor, fase 0 =="

# ---------------------------------------------------------------------------
if [[ " $PARTES " == *" anfitrion "* ]]; then
  A=$W/anf; mkdir -p "$A/srv" "$A/bin"
  if gcc -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -o "$A/bin/SERVICIO" "$SRV/servicio.c" 2> "$A/cc.txt" \
     && gcc -std=gnu11 -O2 -o "$A/bin/MSERV" "$SRV/pruebas/mserv.c" 2>> "$A/cc.txt"; then
    ok "[anfitrión] SERVICIO y MSERV se compilan sin avisos (gcc -Wall -Wextra)"
  else ko "[anfitrión] no se compilan: $(head -3 "$A/cc.txt" | paste -sd ' ')"; fi
  S="$A/bin/SERVICIO"
  cat > "$A/srv/base.servicio" <<E
descripcion=La base (ñ)
orden=$A/bin/MSERV eco 1 base
E
  cat > "$A/srv/medio.servicio" <<E
orden=$A/bin/MSERV eco 1 medio
necesita=base
E
  cat > "$A/srv/arriba.servicio" <<E
orden=$A/bin/MSERV eco 1 arriba
necesita=medio
E
  cat > "$A/srv/cae.servicio" <<E
orden=$A/bin/MSERV cae 3
espera=1
espera_max=4
intentos=3
E
  cat > "$A/srv/lento.servicio" <<E
orden=$A/bin/MSERV lento
parada=2
E
  cat > "$A/srv/una.servicio" <<E
orden=/bin/true
tipo=una-vez
E
  cat > "$A/srv/charla.servicio" <<E
orden=/bin/sh -c "i=0; while [ \$i -lt 3000 ]; do echo linea-larga-\$i-xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx; i=\$((i+1)); done; exec sleep 1000"
registro_max=16
entorno=PATH=/usr/bin:/bin
E
  export HISPA_SERV_DIRS=$A/srv HISPA_SERV_ESTADO=$A/estado HISPA_SERV_REGISTRO=$A/reg HISPA_SERV_CONTROL=$A/ctl HISPA_SERV_PUBLICO=$A/pub \
    HISPA_SERV_SIN_SERIE=1 HISPA_CASA=$A/casa HISPA_SERV_PRUEBA=1 HISPA_SERV_ADMIN_UID=$(id -u)
  # [fase 1] la cuota de todos los registros: 1 MB, y un rotado viejo de 2 MB
  mkdir -p "$A/estado" "$A/reg"; echo "registros_max_mb=1" > "$A/estado/servicios.txt"
  head -c 2097152 /dev/zero > "$A/reg/viejo.log.3"; touch -d '2 days ago' "$A/reg/viejo.log.3"
  lanza "$A/g.txt" "$S" --gestor
  GP=$PG
  espera "$A/g.txt" "«arriba» arranca" 15
  sleep 1.5
  st=$("$S" 2>&1)
  # el orden: base, luego medio (base lleva 1 s), luego arriba
  ob=$(grep -n "«base» arranca" "$A/g.txt" | cut -d: -f1); om=$(grep -n "«medio» arranca" "$A/g.txt" | cut -d: -f1); oa=$(grep -n "«arriba» arranca" "$A/g.txt" | cut -d: -f1)
  if [ -n "$ob" ] && [ -n "$om" ] && [ -n "$oa" ] && [ "$ob" -lt "$om" ] && [ "$om" -lt "$oa" ] && grep -q "^una  *hecho" <<< "$st" \
     && grep -q "^arriba  *en marcha" <<< "$st" && grep -q "^base  *en marcha (.*La base (ñ)$" <<< "$st"; then
    ok "[anfitrión] arrancan en el orden de sus dependencias (base, medio, arriba; cada uno cuando el anterior lleva 1 s), «una» hecho; SERVICIO lo dice en columnas"
  else ko "[anfitrión] el orden o el estado: $ob/$om/$oa | $(paste -sd '|' <<< "$st" | cut -c1-400)"; fi
  # la espera que se dobla y FALLIDO
  espera "$A/g.txt" "«cae» FALLIDO" 30
  es=$(grep -o "«cae» ha acabado con el código 3: se vuelve a arrancar en [0-9]* s" "$A/g.txt" | grep -o '[0-9]* s$' | tr -d ' s' | paste -sd ' ')
  if [ "$es" = "1 2 4" ] && grep -q "«cae» FALLIDO: ha acabado con el código 3; 4 veces en 10 minutos" "$A/g.txt" \
     && "$S" estado cae | grep -q "Estado:      FALLIDO"; then
    ok "[anfitrión] el que se cae: vuelve a arrancar en 1, 2 y 4 s (se dobla, con tope), y a la 4.ª vez en 10 minutos, FALLIDO (no se arranca solo)"
  else ko "[anfitrión] la espera o FALLIDO: «$es» | $(grep cae "$A/g.txt" | tail -2 | paste -sd '|')"; fi
  # para, arranca y reinicia
  "$S" para base > "$A/o1.txt"
  espera "$A/g.txt" "«base» parado" 10
  oa=$(grep -n "«arriba» parado" "$A/g.txt" | cut -d: -f1); om=$(grep -n "«medio» parado" "$A/g.txt" | cut -d: -f1); ob=$(grep -n "«base» parado" "$A/g.txt" | cut -d: -f1)
  if [ -n "$oa" ] && [ -n "$om" ] && [ -n "$ob" ] && [ "$oa" -lt "$om" ] && [ "$om" -lt "$ob" ] && grep -q "se para (y lo que lo necesita)" "$A/o1.txt"; then
    ok "[anfitrión] «para base» para antes lo que la necesita (arriba, medio y luego base)"
  else ko "[anfitrión] para base: $oa/$om/$ob | $(cat "$A/o1.txt")"; fi
  "$S" arranca arriba > /dev/null
  espera "$A/g.txt" "«arriba» arranca .*\$" 10
  sleep 2.5
  if "$S" | grep -q "^base  *en marcha" && "$S" | grep -q "^arriba  *en marcha"; then
    ok "[anfitrión] «arranca arriba» arranca antes lo que necesita (base y medio)"
  else ko "[anfitrión] arranca arriba: $("$S" | paste -sd '|' | cut -c1-300)"; fi
  t0=$(date +%s%N)
  "$S" reinicia lento > /dev/null
  espera "$A/g.txt" "«lento» no se ha parado en 2 s: SIGKILL" 10 && espera "$A/g.txt" "«lento»: reiniciar" 1
  for _ in $(seq 1 30); do [ "$(grep -c '«lento» arranca' "$A/g.txt")" -ge 2 ] && break; sleep 0.2; done
  if [ "$(grep -c '«lento» arranca' "$A/g.txt")" -ge 2 ] && grep -q "«lento» no se ha parado en 2 s: SIGKILL" "$A/g.txt"; then
    ok "[anfitrión] «reinicia lento» (no hace caso de SIGTERM): a los 2 s (parada=2), SIGKILL, y otra vez en marcha"
  else ko "[anfitrión] reinicia lento: $(grep lento "$A/g.txt" | paste -sd '|')"; fi
  "$S" reinicia cae > /dev/null; sleep 0.5
  if grep -q "«cae»: reiniciar" "$A/g.txt" && [ "$(grep -c '«cae» arranca' "$A/g.txt")" -ge 5 ]; then
    ok "[anfitrión] «reinicia cae»: el FALLIDO vuelve a arrancar"
  else ko "[anfitrión] reinicia cae: $(grep -c '«cae» arranca' "$A/g.txt")"; fi
  # el registro: con la hora; partido y rotado
  sleep 1
  r=$("$S" registro base 3)
  nr=$(ls "$A/reg"/charla.log* 2> /dev/null | wc -l)
  tam=$(stat -c %s "$A/reg/charla.log" 2> /dev/null || echo 0)
  if [ "$(grep -cE '^20[0-9]{2}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2} eco [0-9]+ base$' <<< "$r")" = 3 ] && [ "$nr" = 4 ] && [ "$tam" -le 17000 ]; then
    ok "[anfitrión] el registro: cada línea con la fecha y la hora («SERVICIO registro base 3», 3 líneas); el que charla, rotado (charla.log y .1 a .3, de 16 KB como mucho)"
  else ko "[anfitrión] el registro: $nr archivos, $tam octetos | $(paste -sd '|' <<< "$r" | cut -c1-300)"; fi
  if [ ! -e "$A/reg/viejo.log.3" ] && grep -q "los registros pasan de 1 MB: se borran los rotados más viejos" "$A/g.txt" && [ -f "$A/reg/charla.log.3" ]; then
    ok "[anfitrión] [fase 1] la cuota de todos los registros (registros_max_mb=1 en servicios.txt): el rotado viejo de 2 MB, borrado; lo de ahora, no"
  else ko "[anfitrión] la cuota de los registros: $(ls "$A/reg" | paste -sd ' ')"; fi
  # sin ser administrador: solo mirar (por el socket de todos)
  o=$(HISPA_SERV_ADMIN_UID=999999 HISPA_SERV_CONTROL=$A/no-llega "$S" para base); c=$?
  o2=$(HISPA_SERV_CONTROL=$A/no-llega "$S" estado base | head -2 | tail -1)
  if [ $c = 1 ] && grep -q "hace falta ser administrador" <<< "$o" && grep -q "Estado:      en marcha" <<< "$o2"; then
    ok "[anfitrión] por el socket de todos (/tmp en Hispa-64): mirar sí; parar, no («hace falta ser administrador»)"
  else ko "[anfitrión] el socket de todos: $c «$o» «$o2»"; fi
  # activa / desactiva (guardado), lee (uno nuevo, uno quitado)
  "$S" desactiva medio > /dev/null
  cat > "$A/srv/nuevo.servicio" <<E
orden=$A/bin/MSERV eco 1 nuevo
E
  rm -f "$A/srv/una.servicio"
  "$S" lee > "$A/o2.txt"
  espera "$A/g.txt" "«nuevo» arranca" 10
  if grep -q "^medio=no$" "$A/estado/activos.txt" 2> /dev/null && espera "$A/g.txt" "«medio» parado" 1 && grep -q "«una»: ya no está su archivo" "$A/g.txt" \
     && ! "$S" | grep -q "^una " && "$S" | grep -q "^medio  *parado  *no"; then
    ok "[anfitrión] desactiva (guardado en activos.txt: «medio=no»; parado él y lo que lo necesita); «lee»: el nuevo arranca, el quitado se va"
  else ko "[anfitrión] activa/lee: $(cat "$A/estado/activos.txt" 2> /dev/null | paste -sd ' ') | $(cat "$A/o2.txt")"; fi
  # --comprueba
  printf 'orden=X\nreinicio=a-veces\n' > "$A/malo.servicio"
  o=$("$S" --comprueba "$A/malo.servicio"); c=$?
  o2=$("$S" --comprueba "$A/srv/base.servicio"); c2=$?
  if [ $c = 1 ] && grep -q "línea 2: «reinicio=a-veces» no vale" <<< "$o" && [ $c2 = 0 ] && grep -q "bien" <<< "$o2"; then
    ok "[anfitrión] --comprueba: «línea 2: «reinicio=a-veces» no vale»; el bueno, bien"
  else ko "[anfitrión] --comprueba: $c «$o» $c2 «$o2»"; fi
  # la parada en orden
  kill -TERM "$GP" 2> /dev/null
  espera "$A/g.txt" "el gestor acaba" 20
  oa=$(grep -n "«arriba» parado" "$A/g.txt" | tail -1 | cut -d: -f1); ob=$(grep -n "«base» parado" "$A/g.txt" | tail -1 | cut -d: -f1)
  sleep 0.5
  if grep -q "todos los servicios parados: el gestor acaba" "$A/g.txt" && [ -n "$oa" ] && [ -n "$ob" ] && [ "$oa" -lt "$ob" ] && ! kill -0 "$GP" 2> /dev/null; then
    ok "[anfitrión] SIGTERM al gestor: los para en orden (arriba antes que base) y acaba"
  else ko "[anfitrión] la parada: $(tail -4 "$A/g.txt" | paste -sd '|')"; fi
  unset HISPA_SERV_DIRS HISPA_SERV_ESTADO HISPA_SERV_REGISTRO HISPA_SERV_CONTROL HISPA_SERV_PUBLICO HISPA_SERV_SIN_SERIE HISPA_CASA HISPA_SERV_PRUEBA HISPA_SERV_ADMIN_UID
  para_grupos
fi

# ---------------------------------------------------------------------------
if [[ " $PARTES " == *" pq "* ]]; then
  P=$W/pq; mkdir -p "$P/hc"
  MK=$R/castel/nucleo32/ssh
  printf '#include <stdio.h>\n#include "mlkem768.h"\nint main(void){int r=mlkem_prueba();printf("%%d\\n",r);return r!=0;}\n' > "$P/m.c"
  if gcc -O2 -Wall -Wextra -I"$MK" -o "$P/m" "$P/m.c" "$MK/mlkem768.c" 2> "$P/cc.txt" && [ "$("$P/m")" = 0 ]; then
    ok "[pq] ML-KEM-768 (FIPS 203): claves, encapsular y desencapsular dan la misma clave; con el texto cifrado cambiado, otra (el rechazo implícito); una clave pública con un coeficiente >= q, rechazada"
  else ko "[pq] ML-KEM-768: $(cat "$P/cc.txt" | head -3) $("$P/m" 2>&1)"; fi
  if ! ssh -Q kex 2> /dev/null | grep -q '^mlkem768x25519-sha256$' || [ ! -x /usr/sbin/sshd ] || [ ! -f "$T/prog/SSH" ]; then
    echo "  (sin OpenSSH con mlkem768x25519-sha256 o sin SSH: la prueba contra OpenSSH se salta)"
  else
    PP=$((20000 + RANDOM % 20000))
    ssh-keygen -q -t ed25519 -N '' -f "$P/hk"
    HOME="$P/hc" USER=$(id -un) "$T/prog/SSH" --llave > "$P/ak" 2> /dev/null
    printf '#!/bin/sh\necho "orden: $SSH_ORIGINAL_COMMAND"\nexit 7\n' > "$P/f.sh"; chmod +x "$P/f.sh"
    cat > "$P/config" <<E
Port $PP
ListenAddress 127.0.0.1
HostKey $P/hk
PidFile $P/sshd.pid
AuthorizedKeysFile $P/ak
StrictModes no
UsePAM no
PasswordAuthentication no
KbdInteractiveAuthentication no
KexAlgorithms mlkem768x25519-sha256
ForceCommand $P/f.sh
LogLevel DEBUG1
E
    lanza "$P/sshd.txt" /usr/sbin/sshd -D -f "$P/config" -E "$P/sshd.log"
    espera "$P/sshd.log" "Server listening" 10
    out=$(printf 's\n' | HOME="$P/hc" timeout 30 "$T/prog/SSH" -p $PP "$(id -un)"@127.0.0.1 poscuantico 2> "$P/s.txt"); c=$?
    if [ $c = 7 ] && [ "$out" = "orden: poscuantico" ] && grep -q "kex: algorithm: mlkem768x25519-sha256" "$P/sshd.log"; then
      ok "[pq] el SSH de Hispa-64 contra el sshd de OpenSSH $(ssh -V 2>&1 | cut -d, -f1 | cut -d_ -f2) que solo deja mlkem768x25519-sha256: entra (la orden y su código, 7); OpenSSH dice «kex: algorithm: mlkem768x25519-sha256»"
    else ko "[pq] SSH contra OpenSSH (mlkem): $c «$out» | $(paste -sd ' ' "$P/s.txt" | cut -c1-200) | $(grep -iE 'kex|error|fatal' "$P/sshd.log" | head -3 | paste -sd '|')"; fi
    para_grupos
  fi
fi

# ---------------------------------------------------------------------------
if [[ " $PARTES " == *" qemu "* ]]; then
  Q=$W/q; mkdir -p "$Q"
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy mtype ssh ssh-keygen; do command -v $h > /dev/null || falta="$falta $h"; done
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[QEMU] falta:$falta $([ -f "$T/HISPA64.BIN" ] || echo HISPA64.BIN)"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  # la casa: FAT32 con el diario (hazcasa.py), con los servicios de la prueba
  D=$Q/disco.img; truncate -s 160M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
  ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C prueba; ssh-keygen -q -t ed25519 -N '' -f "$Q/mala" -C mala
  PN=0
  lanza "$Q/ntp.txt" python3 -I "$N64/programas/red/servidores.py" ntp 0 30
  espera "$Q/ntp.txt" "^listo" 10; PN=$(grep -o '^listo [0-9]*' "$Q/ntp.txt" | cut -d' ' -f2)
  mkdir -p "$Q/c/.hispa/servicios" "$Q/c/.ssh"
  cp "$Q/k.pub" "$Q/c/.ssh/authorized_keys"
  printf 'servidores=10.0.2.2\npuerto=%s\nsondeo_min=16\nsondeo_max=64\n' "$PN" > "$Q/c/.hispa/hora.txt"
  printf 'descripcion=El eco (ñ, €)\norden=MSERV eco 2 hola-ñ\nusuario=web\n' > "$Q/c/.hispa/servicios/eco.servicio"
  printf 'orden=MSERV yo\nusuario=web\ncarpeta=/tmp\n' > "$Q/c/.hispa/servicios/yo.servicio"
  printf 'orden=MSERV cae 3\nespera=1\nespera_max=2\nintentos=3\n' > "$Q/c/.hispa/servicios/cae.servicio"
  printf 'orden=MSERV lento\nparada=2\n' > "$Q/c/.hispa/servicios/lento.servicio"
  printf 'orden=MSERV tcp 7000\nusuario=nadie\n' > "$Q/c/.hispa/servicios/eco7000.servicio"
  printf 'orden=MSERV eco 30 base\n' > "$Q/c/.hispa/servicios/base.servicio"
  # [fase 1] las carpetas propias y los límites
  printf 'orden=MSERV eco 30 otra\nusuario=datos\n' > "$Q/c/.hispa/servicios/otra.servicio"
  printf 'orden=MSERV carpeta otra\nusuario=web\ntipo=una-vez\nnecesita=otra\n' > "$Q/c/.hispa/servicios/carpeta.servicio"
  printf 'orden=MSERV limites\nusuario=prueba\ntipo=una-vez\nlimite_memoria=64\nlimite_archivos=40\nlimite_procesos=5\n' > "$Q/c/.hispa/servicios/limites.servicio"
  printf 'prueba:150\n' > "$Q/c/.hispa/servicios/usuarios.txt"
  printf 'orden=MSERV eco 30 arriba\nnecesita=base\n' > "$Q/c/.hispa/servicios/arriba.servicio"
  printf 'descripcion=Entrar por SSH (la prueba: veta con 3 en 20 s)\norden=SSHD --servicio --veta 3/20 --por-minuto 200\nnecesita=cortafuegos\nreinicio=siempre\nmatar=proceso\n' > "$Q/c/.hispa/servicios/sshd.servicio"
  (cd "$Q/c" && mcopy -s -i "$Q/casa.part" .hispa .ssh ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  P22=$((20000 + RANDOM % 20000)); P70=$((P22 + 1))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do MODS="$MODS,$T/prog/$p"; done
  [ -f "$T/prog/ld-musl-x86_64.so.1" ] && MODS="$MODS,$T/prog/ld-musl-x86_64.so.1"
  # shellcheck disable=SC2086
  lanza "$Q/qemu.txt" timeout 900 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco tcp=galletas estado=20" -display none -serial file:"$Q/serie.txt" \
    -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P70-:7000
  QP=$PG
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
  sh_() { timeout 60 ssh $SO -i "$Q/k" root@127.0.0.1 "$@" 2>> "$Q/ssh-err.txt"; }
  hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
  esperas() { local i; for i in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  if esperas "«sshd» arranca" 120 && esperas "\[sshd\] sshd: escuchando en el puerto 22" 30; then
    ok "[QEMU] arranca con «servidor»: el gestor y la consola; «sshd» en marcha, después de «cortafuegos»"
  else ko "[QEMU] no llega a «sshd» en marcha: $(serie "$Q/serie.txt" | grep -E 'Servidor|servicios:|MAL|parado' | tail -8 | paste -sd '|' | cut -c1-600)"; fi
  if hay "\[cortafuegos\] SEGURIDAD: el cortafuegos, encendido; abierto: 22/tcp:todos; ping: si" && hay "^Cortafuegos: encendido \(la línea del núcleo\)"; then
    ok "[QEMU] el cortafuegos, encendido de serie desde el arranque; el servicio «cortafuegos» abre solo SSH (22/tcp:todos)"
  else ko "[QEMU] el cortafuegos de serie: $(serie "$Q/serie.txt" | grep -E 'cortafuegos|Cortafuegos' | head -4 | paste -sd '|')"; fi
  st=$(sh_ SERVICIO); c=$?
  if [ $c = 0 ] && grep -q "^cortafuegos  *hecho" <<< "$st" && grep -q "^sshd  *en marcha" <<< "$st" && grep -q "^hora  *en marcha" <<< "$st" \
     && grep -q "^eco  *en marcha .*El eco (ñ, €)$" <<< "$st" && grep -q "^arriba  *en marcha" <<< "$st"; then
    ok "[QEMU] SERVICIO por SSH (root, con llave; con SYN cookies): los de serie (cortafuegos hecho, hora y sshd en marcha) y los de la casa"
  else ko "[QEMU] SERVICIO por SSH: código $c | $(paste -sd '|' <<< "$st" | cut -c1-500) | $(tail -2 "$Q/ssh-err.txt" | paste -sd ' ')"; fi
  # SSH poscuántico: el ssh de OpenSSH (9.9 o más) con solo mlkem768x25519-sha256
  if ssh -Q kex 2> /dev/null | grep -q '^mlkem768x25519-sha256$'; then
    o=$(timeout 60 ssh -v $SO -o KexAlgorithms=mlkem768x25519-sha256 -i "$Q/k" root@127.0.0.1 'MSERV pid sshd' 2> "$Q/pq.txt"); c=$?
    if [ $c = 0 ] && grep -q "^pid: sshd [0-9]" <<< "$o" && grep -q "kex: algorithm: mlkem768x25519-sha256" "$Q/pq.txt"; then
      ok "[QEMU] SSHD de Hispa-64 con el ssh de OpenSSH que solo deja mlkem768x25519-sha256 (poscuántico): entra"
    else ko "[QEMU] SSHD poscuántico: $c «$o» | $(grep -iE 'kex: algorithm|error|fatal' "$Q/pq.txt" | head -3 | paste -sd '|')"; fi
    o=$(timeout 60 ssh -v $SO -i "$Q/k" root@127.0.0.1 true 2>&1 | grep "kex: algorithm:")
    if grep -q "mlkem768x25519-sha256" <<< "$o"; then ok "[QEMU] y sin pedirlo, el que sale es el poscuántico («$o»)"; else ko "[QEMU] sin pedirlo sale «$o»"; fi
  fi
  if hay "\[yo\] yo: uid 130/130/130 gid 130 grupos 0: carpeta /tmp HISPA_SERVICIO=yo HISPA_EDICION=servidor" && hay "\[yo\] yo: volver a uid 0: no"; then
    ok "[QEMU] un servicio con «usuario=web»: uid 130 (real, efectivo y guardado), sin grupos de más, en su carpeta, con HISPA_SERVICIO; no puede volver a uid 0"
  else ko "[QEMU] el usuario del servicio: $(serie "$Q/serie.txt" | grep '\[yo\]' | head -2 | paste -sd '|')"; fi
  # [fase 1] SSHD: la separación de privilegios y IPv6
  if hay "\[sshd\] sshd: escuchando en el puerto 22 \(IPv6 e IPv4\); .*; con separación de privilegios \(la red, uid 110\)" \
     && hay "\[sshd\] sshd: 10\.0\.2\.2: la red, en el proceso [0-9]+ \(uid 110/110, sin grupos\)" && hay "\[sshd\] sshd: entra root \(uid 0\) desde 10\.0\.2\.2 con su llave"; then
    ok "[QEMU] [fase 1] SSHD con separación de privilegios: cada conexión, su hijo de la red como uid 110 (sin grupos) y un monitor de uid 0 que firma y comprueba la llave; se entra igual"
  else ko "[QEMU] SSHD separado: $(serie "$Q/serie.txt" | grep -a '\[sshd\]' | head -4 | paste -sd '|' | cut -c1-500)"; fi
  b6=$(sh_ MSERV banner6 22)
  if grep -q "^banner6: SSH-2.0-Hispa64" <<< "$b6"; then
    ok "[QEMU] [fase 1] SSHD también por IPv6: [::1]:22 saluda («${b6#banner6: }»)"
  else ko "[QEMU] SSHD por IPv6: «$b6»"; fi
  # [fase 1] la carpeta propia: solo escribe ahí
  if esperas "\[carpeta\] carpeta: fin" 60; then
    cs=$(serie "$Q/serie.txt" | grep -a '^\[carpeta\] carpeta: ' | sed 's/^\[carpeta\] carpeta: //' | paste -sd '|')
    if [ "$cs" = "HOME=/casa/.servicios/carpeta TMPDIR=/casa/.servicios/carpeta/tmp|propia=bien|mkdir=bien|tmpdir=bien|tmp=Permission denied|casa=Permission denied|otra=Permission denied|alias=Permission denied|leer_otra=Permission denied|borrar_la_suya=Permission denied|stat uid 130 modo 700|fin" ]; then
      ok "[QEMU] la carpeta propia de un servicio (usuario=web): /casa/.servicios/carpeta es su HOME y su TMPDIR (…/tmp), 0700 y de uid 130; escribe y crea carpetas en ella; en /tmp, en la casa, en la de otro servicio (ni leerla) o por un alias 8.3, no; ni borrar la suya"
    else ko "[QEMU] la carpeta propia: $cs"; fi
  else ko "[QEMU] la carpeta propia: no acaba: $(serie "$Q/serie.txt" | grep -a 'carpeta' | tail -4 | paste -sd '|')"; fi
  if esperas "\[limites\] limites: fin" 60; then
    ls_=$(serie "$Q/serie.txt" | grep -a '^\[limites\] limites: ' | sed 's/^\[limites\] limites: //' | paste -sd '|')
    if [ "$ls_" = "as=67108864 nofile=40 nproc=5|mmap_grande=Out of memory|mmap_1MB=bien|abiertos=40 (No file descriptors available)|hijos=4 (Resource temporarily unavailable)|fin" ]; then
      ok "[QEMU] los límites de un servicio (limite_memoria=64, limite_archivos=40, limite_procesos=5, usuario de usuarios.txt): un mmap de más de 64 MB, ENOMEM; 40 descriptores; 5 procesos de su uid (4 hijos y EAGAIN)"
    else ko "[QEMU] los límites: $ls_"; fi
  else ko "[QEMU] los límites: no acaba: $(serie "$Q/serie.txt" | grep -a 'limites' | tail -4 | paste -sd '|')"; fi
  r=$(sh_ SERVICIO registro eco 2)
  if [ "$(grep -cE '^20[0-9]{2}-[0-9]{2}-[0-9]{2} [0-9:]{8} eco [0-9]+ hola-ñ$' <<< "$r")" = 2 ]; then
    ok "[QEMU] el registro, en la casa, con la fecha y la hora: «$(tail -1 <<< "$r")»"
  else ko "[QEMU] el registro: $(paste -sd '|' <<< "$r")"; fi
  if esperas "«cae» FALLIDO" 60; then
    ok "[QEMU] el que se cae: 1 y 2 s de espera, y FALLIDO a la 3.ª en 10 minutos"
  else ko "[QEMU] cae: $(serie "$Q/serie.txt" | grep '«cae»' | tail -3 | paste -sd '|')"; fi
  # la hora: +30 s en el SNTP del anfitrión: dos rondas (10 s entre ellas) y de golpe
  if esperas "\[hora\] horad: 10.0.2.2 \(10.0.2.2\), estrato [0-9]+: desfase \+(29|30|31),[0-9]{2} s, .*; se va más de 0,5 s: otra ronda" 90 \
     && esperas "\[hora\] horad: 10.0.2.2 \(10.0.2.2\), estrato [0-9]+: desfase \+(29|30|31),[0-9]{2} s, .*; puesta en hora de golpe \(dos rondas seguidas lo dicen\)" 60; then
    h=$(sh_ MSERV hora | grep -o 'hora: [0-9]*' | grep -o '[0-9]*$'); a=$(date +%s)
    d=$((h - a))
    if [ "${d#-}" -ge 28 ] && [ "${d#-}" -le 32 ]; then
      ok "[QEMU] la hora por la red (SNTP del anfitrión con +30 s): la primera ronda no basta, la segunda (10 s después) la pone de golpe; ahora va $d s por delante del anfitrión"
    else ko "[QEMU] la hora puesta: $d s del anfitrión"; fi
  else ko "[QEMU] la hora: $(serie "$Q/serie.txt" | grep '\[hora\]' | tail -3 | paste -sd '|' | cut -c1-400)"; fi
  # la corrección suave (con «hora» parado, que no la cambie): 200 ms, a 500 µs por s
  sh_ SERVICIO para hora > /dev/null; sleep 1
  o1=$(sh_ "MSERV adj 200"); q1=$(sh_ MSERV hora | grep -o 'queda -\?[0-9]*' | grep -o -- '-\?[0-9]*$'); sleep 6
  q2=$(sh_ MSERV hora | grep -o 'queda -\?[0-9]*' | grep -o -- '-\?[0-9]*$')
  o3=$(sh_ "MSERV adj 0")
  dq=$(( ${q1:-0} - ${q2:-0} ))
  if grep -q "^adj: pedido 200000 us; quedaba 0 us$" <<< "$o1" && [ "${q1:-0}" -gt 190000 ] && [ "$dq" -ge 2000 ] && [ "$dq" -le 4500 ] && grep -q "^adj: pedido 0 us; quedaba 1[0-9]* us$" <<< "$o3"; then
    ok "[QEMU] adjtime: 200 ms pedidos; quedan $q1 µs y, unos 6 s después, $q2 µs ($dq µs menos: unos 500 por segundo); otra petición sustituye a la de antes"
  else ko "[QEMU] adjtime: «$o1» $q1 → $q2 ($dq) «$o3»"; fi
  sh_ SERVICIO arranca hora > /dev/null
  # el cortafuegos: el 7000 (MSERV tcp, usuario nadie) cerrado; abierto con SEGURIDAD, el eco
  eco7000() { timeout 12 python3 -I -c "
import socket, sys
try:
    s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), timeout=4); s.sendall(b'hola-7000'); s.settimeout(4); r = s.recv(100)
    sys.exit(0 if r == b'hola-7000' else 1)
except Exception: sys.exit(1)" "$P70"; }
  eco7000; c1=$?
  o=$(sh_ SEGURIDAD pon cf_abrir=7000/tcp:todos); eco7000; c2=$?
  cf=$(sh_ SEGURIDAD cortafuegos)
  if [ $c1 != 0 ] && [ $c2 = 0 ] && grep -q "guardado y aplicado" <<< "$o" && grep -q "^abrir=7000/tcp:todos$" <<< "$cf"; then
    ok "[QEMU] un puerto de un servicio (7000) no se ve hasta abrirlo («SEGURIDAD pon cf_abrir=7000/tcp:todos»); luego, el eco llega"
  else ko "[QEMU] el 7000: $c1 $c2 «$o» | $(grep abrir <<< "$cf" | paste -sd ' ')"; fi
  g=$(grep -o '^galletas=[0-9]*,[0-9]*,[0-9]*' <<< "$cf" | cut -d= -f2)
  ga=${g%%,*}; gb=$(cut -d, -f2 <<< "$g")
  if [ "${ga:-0}" -ge 5 ] && [ "${gb:-0}" -ge 5 ]; then
    ok "[QEMU] las SYN cookies («tcp=galletas»: todas): $ga SYN+ACK con galleta y $gb conexiones hechas con su ACK (galletas=$g)"
  else ko "[QEMU] las galletas: «$g»"; fi
  # para, arranca, reinicia (el que no hace caso), desactiva
  sh_ SERVICIO para eco > /dev/null; e1=$(sh_ SERVICIO estado eco | grep 'Estado:')
  sh_ SERVICIO arranca eco > /dev/null; sleep 1.5; e2=$(sh_ SERVICIO estado eco | grep 'Estado:')
  sh_ SERVICIO reinicia lento > /dev/null
  esperas "«lento» no se ha parado en 2 s: SIGKILL" 15; e3=$?
  sh_ SERVICIO desactiva yo > /dev/null
  if grep -q "parado" <<< "$e1" && grep -q "en marcha" <<< "$e2" && [ $e3 = 0 ] && hay "«yo»: desactivado"; then
    ok "[QEMU] por SSH: para y arranca (eco), reinicia (lento: SIGKILL a los 2 s), desactiva (yo)"
  else ko "[QEMU] órdenes: «$e1» «$e2» $e3"; fi
  # los vetos del núcleo a mano: IPv6, perdonar, no acortar, y lo que no vale
  o=$(sh_ "MSERV cf veta=[2001:db8::1]:600 veta=1.2.3.4:300 veta=1.2.3.4:5 veta=1.2.3:5 veta=::ffff:1.2.3.4:5 veta=9.9.9.9:999999")
  o2=$(sh_ "MSERV cf perdona=2001:db8::1 perdona=1.2.3.4")
  if grep -q "^cf: vetada=2001:db8:0:0:0:0:0:1 60[0-9]$" <<< "$o" && grep -qE "^cf: vetada=1\.2\.3\.4 (29[0-9]|300)$" <<< "$o" \
     && grep -q "«veta=1.2.3:5»: Invalid argument" <<< "$o" && grep -q "«veta=::ffff:1.2.3.4:5»: Invalid argument" <<< "$o" \
     && grep -q "«veta=9.9.9.9:999999»: Invalid argument" <<< "$o" && ! grep -q "^cf: vetada=" <<< "$o2" && grep -q "^cf: vetos=0$" <<< "$o2"; then
    ok "[QEMU] los vetos a mano en /dev/cortafuegos: IPv6 ([2001:db8::1]) e IPv4; uno más corto no acorta el de antes; lo mal escrito (1.2.3, ::ffff:1.2.3.4, más de 7 días), EINVAL; perdonar los quita"
  else ko "[QEMU] los vetos a mano: $(paste -sd '|' <<< "$o") || $(paste -sd '|' <<< "$o2")"; fi
  # el gestor, matado: el núcleo lo vuelve a arrancar con --recupera
  n0=$(serie "$Q/serie.txt" | grep -c "«eco» arranca")
  sh_ MSERV mata-gestor > /dev/null 2>&1
  if esperas "Servidor: el gestor de servicios ha caído" 20 && esperas "--recupera: .*procesos de los servicios de antes" 20 && esperas "«sshd» arranca" 30; then
    for _ in $(seq 1 60); do [ "$(serie "$Q/serie.txt" | grep -c "«eco» arranca")" -gt "$n0" ] && break; sleep 0.5; done
    sleep 3
    st=$(sh_ SERVICIO)
    if grep -q "^sshd  *en marcha" <<< "$st" && grep -q "^eco  *en marcha" <<< "$st"; then
      ok "[QEMU] el gestor, matado (SIGKILL): el núcleo lo vuelve a arrancar con --recupera; para lo de antes (por las marcas) y arranca todo otra vez"
    else ko "[QEMU] tras --recupera: $(paste -sd '|' <<< "$st" | cut -c1-300)"; fi
  else ko "[QEMU] el gestor matado: $(serie "$Q/serie.txt" | grep -E 'Servidor|recupera' | tail -4 | paste -sd '|')"; fi
  # los vetos: 3 conexiones con una llave que no vale → 20 s fuera
  for _ in 1 2 3; do timeout 30 ssh $SO -i "$Q/mala" root@127.0.0.1 true > /dev/null 2>&1; done
  if esperas "\[sshd\] sshd: 10.0.2.2: 3 intentos fallidos: vetada 20 s en el cortafuegos" 20; then
    timeout 25 ssh $SO -o ConnectTimeout=8 -i "$Q/k" root@127.0.0.1 true > /dev/null 2>&1; c1=$?
    sleep 16
    o=$(sh_ "SEGURIDAD cortafuegos"); c2=$?
    if [ $c1 != 0 ] && [ $c2 = 0 ] && grep -q "^vetados=[1-9]" <<< "$o"; then
      ok "[QEMU] los vetos: 3 conexiones con una llave que no vale vetan 10.0.2.2 20 s (ni con la buena se entra); pasados, se entra ($(grep '^vetados=' <<< "$o"))"
    else ko "[QEMU] los vetos: con la buena durante el veto $c1, después $c2 | $(grep -E '^vet' <<< "$o" | paste -sd ' ')"; fi
  else ko "[QEMU] los vetos: $(serie "$Q/serie.txt" | grep '\[sshd\]' | tail -4 | paste -sd '|' | cut -c1-400)"; fi
  # apagar: los servicios en orden, la casa cerrada bien
  sh_ SERVICIO apagar > "$Q/apagar.txt"
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  v=$(serie "$Q/serie.txt")
  la=$(grep -n "«arriba»: se para" <<< "$v" | tail -1 | cut -d: -f1); lb=$(grep -n "«base»: se para" <<< "$v" | tail -1 | cut -d: -f1)
  if grep -q "se apaga" "$Q/apagar.txt" && grep -q "se paran los servicios" <<< "$v" && grep -q "^Servidor: el gestor de servicios ha acabado (código 0" <<< "$v" \
     && [ -n "$la" ] && [ -n "$lb" ] && [ "$la" -lt "$lb" ] && grep -q "^Casa: cerrada bien" <<< "$v" && ! kill -0 "$QP" 2> /dev/null; then
    ok "[QEMU] «SERVICIO apagar»: el gestor para los servicios en orden (arriba antes que base) y acaba con 0; la casa, cerrada bien; QEMU se apaga"
  else ko "[QEMU] apagar: $(grep -E '^Servidor|^Casa|se para' <<< "$v" | tail -6 | paste -sd '|' | cut -c1-500)"; fi
  # lo guardado en la casa: activos.txt, los registros; y fsck.fat
  dd if="$D" of="$Q/casa2.part" bs=512 skip="$i" count=$((f - i + 1)) status=none
  act=$(mtype -i "$Q/casa2.part" ::/.hispa/servicios/activos.txt 2> /dev/null | tr -d '\r')
  regs=$(mdir -b -i "$Q/casa2.part" ::/.hispa/registro 2> /dev/null | xargs -n1 basename 2> /dev/null | tr 'A-Z' 'a-z' | sort | paste -sd ' ')
  if grep -q "^yo=no$" <<< "$act" && grep -q "sshd.log" <<< "$regs" && grep -q "hora.log" <<< "$regs" && grep -q "servicios.log" <<< "$regs" \
     && fsck.fat -n "$Q/casa2.part" > "$Q/fsck.txt" 2>&1; then
    ok "[QEMU] en la casa: activos.txt («yo=no») y los registros ($regs); fsck.fat, sin quejas"
  else ko "[QEMU] la casa: «$act» «$regs» | $(tail -3 "$Q/fsck.txt" | paste -sd ' ')"; fi
  # sin cuentas, la consola no es de root: pide crear la primera
  if grep -q "^Hispa-Servidor: aún no hay ninguna cuenta" <<< "$v" && ! grep -q "^ORDENES, el intérprete de órdenes" <<< "$v"; then
    ok "[QEMU] sin cuentas, la consola no da el intérprete como uid 0: pide crear la primera cuenta"
  else ko "[QEMU] la consola sin cuentas: $(grep -E 'ninguna cuenta|^ORDENES' <<< "$v" | head -2 | paste -sd '|')"; fi
  # otra vez, tecleando en la consola (el teclado de QEMU, el mapa español): se crea la primera cuenta y se entra
  rm -f "$Q/serie2.txt" "$Q/mon2.sock"
  # shellcheck disable=SC2086
  lanza "$Q/qemu2.txt" timeout 300 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1" -display none -serial file:"$Q/serie2.txt" \
    -monitor unix:"$Q/mon2.sock",server,nowait -machine q35 -rtc base=utc -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa -nic none
  QP2=$PG
  hay2() { serie "$Q/serie2.txt" | grep -qE -- "$1"; }
  esp2() { local k; for k in $(seq 1 $(($2 * 2))); do hay2 "$1" && return 0; sleep 0.5; done; return 1; }
  teclea() { local t; for t in "$@"; do python3 -I "$N64/programas/teclas.py" "$Q/mon2.sock" "$t{intro}" > /dev/null 2>&1; sleep 1; done; }
  CL='Clave-ñ€9x'
  if esp2 "aún no hay ninguna cuenta" 120 && esp2 "Nombre \(por ejemplo" 10; then
    teclea "Ana María" "corta" "corta"
    esp2 "8 letras o más" 15
    esp2 "Nombre \(por ejemplo" 15
    teclea "Ana María" "$CL" "$CL"
    esp2 "ENTRAR: la primera cuenta" 30
    esp2 "Usuario: " 15
    teclea "anamaria" "$CL"
    esp2 "ENTRAR: entra" 30
  fi
  python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall(b'system_powerdown\n'); time.sleep(0.5)" "$Q/mon2.sock" 2> /dev/null
  for _ in $(seq 1 120); do kill -0 "$QP2" 2> /dev/null || break; sleep 0.5; done
  v2=$(serie "$Q/serie2.txt")
  dd if="$D" of="$Q/casa3.part" bs=512 skip="$i" count=$((f - i + 1)) status=none
  base=$(mtype -i "$Q/casa3.part" ::/.hispa/usuarios 2> /dev/null | grep -v "^#" | cut -d: -f1-4)
  if grep -q "Tiene que tener 8 letras o más" <<< "$v2" && grep -q "^ENTRAR: la primera cuenta, «anamaria» (administrador), creada" <<< "$v2" \
     && grep -q "^ENTRAR: entra «anamaria» (uid 1000, administrador), su casa /casa/anamaria" <<< "$v2" && [ "$base" = "anamaria:1000:1:Ana María" ] \
     && grep -q "^Casa: cerrada bien" <<< "$v2"; then
    ok "[QEMU] la primera cuenta desde la consola: una contraseña corta, no; «Ana María» con «$CL» (dos veces), creada como administrador; luego se entra con ella; la base, en la casa"
  else ko "[QEMU] la primera cuenta: «$base» | $(grep -E 'ENTRAR|cuenta|letras|Casa: cerrada' <<< "$v2" | tail -5 | paste -sd '|' | cut -c1-500)"; fi
  ne=$(grep -c "^ESTADO " <<< "$v")
  if [ "$ne" -ge 3 ]; then ok "[QEMU] el estado del sistema cada 20 s por el puerto serie (estado=20): $ne líneas ESTADO"
  else ko "[QEMU] sin líneas ESTADO ($ne)"; fi
  if grep -qE "MAL:|\*\*\* Hispa-64 se ha parado" <<< "$v"; then ko "[QEMU] algo raro en la consola: $(grep -E 'MAL:|\*\*\* Hispa-64 se ha parado' <<< "$v" | head -3 | paste -sd '|')"; fi
  if grep -q "«sshd» no se ha parado en" <<< "$v"; then ko "[QEMU] SSHD no se para con SIGTERM (hace falta SIGKILL)"; fi
  fi
  para_grupos
fi
# ---------------------------------------------------------------------------
# [fase 1, la pila web] nginx (con OpenSSL 3.5) y PHP-FPM, los paquetes de
# castel/nucleo64/paquetes (sus receta.sh: build/paquetes/NOMBRE/prog y
# servicios), en Hispa-64 con «servidor», llevados por SERVICIO
if [[ " $PARTES " == *" pila "* ]]; then
  Q=$W/pila; mkdir -p "$Q"
  BP=$R/build/paquetes
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for p in NGINX nginx.conf fastcgi_params; do [ -f "$BP/nginx/prog/$p" ] || falta="$falta nginx/$p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy mtype ssh ssh-keygen openssl curl; do command -v $h > /dev/null || falta="$falta $h"; done
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[pila] falta:$falta $([ -f "$T/HISPA64.BIN" ] || echo HISPA64.BIN) (los paquetes: castel/nucleo64/paquetes/*/receta.sh)"
  else
  HAYPHP=0; [ -f "$BP/php/prog/PHP-FPM" ] && [ -f "$BP/php/prog/php-fpm.conf" ] && HAYPHP=1
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  D=$Q/disco.img; truncate -s 256M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
  ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C prueba
  # la casa: los servicios (los .servicio de los paquetes) y una web, con su
  # certificado (una autoridad de la prueba y el del sitio, ECDSA P-256)
  C=$Q/c; mkdir -p "$C/.hispa/servicios" "$C/.ssh"
  cp "$Q/k.pub" "$C/.ssh/authorized_keys"
  cp "$BP/nginx/paq/servicios/nginx.servicio" "$C/.hispa/servicios/"
  # (SSHD con más conexiones por minuto: la prueba entra muchas veces)
  printf 'descripcion=Entrar por SSH (la prueba)\norden=SSHD --servicio --por-minuto 200\nnecesita=cortafuegos\nreinicio=siempre\nmatar=proceso\n' > "$C/.hispa/servicios/sshd.servicio"
  [ $HAYPHP = 1 ] && cp "$BP/php/paq/servicios/php-fpm.servicio" "$C/.hispa/servicios/"
  WB=$C/.servicios/nginx/webs/prueba.hispa
  mkdir -p "$WB/publico" "$WB/certificado"
  printf '<!doctype html><title>Hispa</title><p>Hola desde nginx en Hispa-64 (ñ)\n' > "$WB/publico/index.html"
  head -c 300000 /dev/urandom | base64 -w 76 > "$WB/publico/grande.txt"
  printf '<?php\necho "hola desde PHP ", PHP_VERSION, " en ", php_uname("s"), "\\n";\necho "suma: ", 2 + 3, "\\n";\n' > "$WB/publico/hola.php"
  cp "$N64/paquetes/php/hola-mariadb.php" "$WB/publico/" 2> /dev/null || true
  printf '<?php\nphpinfo(INFO_MODULES);\n' > "$WB/publico/info.php"
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$Q/ca.key" -out "$Q/ca.pem" -days 2 -subj "/CN=Autoridad de la prueba" 2> /dev/null
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$WB/certificado/clave.pem" -out "$Q/sitio.csr" -subj /CN=prueba.hispa 2> /dev/null
  printf 'subjectAltName=DNS:prueba.hispa\n' > "$Q/ext.txt"
  openssl x509 -req -in "$Q/sitio.csr" -CA "$Q/ca.pem" -CAkey "$Q/ca.key" -CAcreateserial -days 2 -extfile "$Q/ext.txt" -out "$WB/certificado/fullchain.pem" 2> /dev/null
  # acme.sh (paquete «acme»: BUSYBOX, OPENSSL, acme.sh; y CURL) contra pebble
  # (el ACME de pruebas de Let's Encrypt) en el anfitrión, con un DNS de la
  # prueba que dice 127.0.0.1 para todo (pebble valida por el reenvío de QEMU)
  HAYACME=0; PEB=$R/build/descargas/pebble-linux-amd64.tar.gz
  # (el CURL de Hispa-64, con BearSSL, no comprueba un certificado por su IP:
  # pebble se llama 10.0.2.2.sslip.io, que el DNS público da como 10.0.2.2;
  # sin eso en el anfitrión, la prueba de acme.sh se salta)
  if ! getent hosts 10.0.2.2.sslip.io | grep -q '^10\.0\.2\.2 '; then echo "  (sin el DNS de sslip.io: la prueba de acme.sh se salta)"
  elif [ -f "$BP/acme/prog/BUSYBOX" ] && [ -f "$BP/acme/prog/acme.sh" ] && [ -f "$T/prog/CURL" ] && [ -f "$PEB" ]; then
    HAYACME=1
    mkdir -p "$Q/peb"; tar -xzf "$PEB" -C "$Q/peb" --strip-components=3; chmod +x "$Q/peb/pebble"
    openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$Q/peb/k.pem" -out "$Q/peb/c.pem" -days 2 \
      -subj /CN=pebble -addext "subjectAltName=DNS:10.0.2.2.sslip.io,IP:10.0.2.2,IP:127.0.0.1" 2> /dev/null
    mkdir -p "$C/.servicios/acme" "$C/.servicios/nginx/webs/prueba2.hispa/publico" "$C/.servicios/nginx/webs/prueba2.hispa/certificado"
    cp "$Q/peb/c.pem" "$C/.servicios/acme/pebble-ca.pem"
    printf '<p>prueba2 con Let'"'"'s Encrypt (pebble)\n' > "$C/.servicios/nginx/webs/prueba2.hispa/publico/index.html"
    cp "$BP/acme/paq/servicios/acme.servicio" "$C/.hispa/servicios/"
  fi
  (cd "$C" && mcopy -s -i "$Q/casa.part" .hispa .ssh .servicios ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  P22=$((20000 + RANDOM % 20000)); P80=$((P22 + 1)); P443=$((P22 + 2))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do MODS="$MODS,$T/prog/$p"; done
  for p in "$BP"/nginx/prog/*; do MODS="$MODS,$p"; done
  [ $HAYPHP = 1 ] && for p in "$BP"/php/prog/*; do MODS="$MODS,$p"; done
  [ $HAYACME = 1 ] && { MODS="$MODS,$T/prog/CURL"; for p in "$BP"/acme/prog/*; do MODS="$MODS,$p"; done; }
  # shellcheck disable=SC2086
  lanza "$Q/qemu.txt" timeout 900 qemu-system-x86_64 $KV -smp 2 -m 1536 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco" -display none -serial file:"$Q/serie.txt" \
    -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P80-:80,hostfwd=tcp:127.0.0.1:$P443-:443
  QP=$PG
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
  sh_() { timeout 60 ssh $SO -i "$Q/k" root@127.0.0.1 "$@" 2>> "$Q/ssh-err.txt"; }
  hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
  esperas() { local k; for k in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  RS="--resolve prueba.hispa:$P80:127.0.0.1 --resolve prueba.hispa:$P443:127.0.0.1"
  if esperas "\[sshd\] sshd: escuchando en el puerto 22" 120 && esperas "\[nginx\] .*start worker process [0-9]" 60; then
    ok "[pila] arranca con «servidor»: «nginx» (el .servicio del paquete: usuario web, -p /casa/.servicios/nginx/) en marcha, con su trabajador"
  else ko "[pila] nginx no arranca: $(serie "$Q/serie.txt" | grep -E '\[nginx\]|«nginx»|MAL' | tail -8 | paste -sd '|' | cut -c1-700)"; fi
  o=$(sh_ "SEGURIDAD pon cf_abrir=80/tcp:todos,443/tcp:todos")
  st=$(sh_ SERVICIO)
  if grep -q "guardado y aplicado" <<< "$o" && grep -q "^nginx  *en marcha" <<< "$st"; then
    ok "[pila] SERVICIO: «nginx» en marcha; los puertos 80 y 443, abiertos con SEGURIDAD"
  else ko "[pila] SERVICIO o el cortafuegos: «$o» | $(paste -sd '|' <<< "$st" | cut -c1-400)"; fi
  # HTTP: la página, por el nombre (la carpeta webs/prueba.hispa/publico)
  h=$(timeout 20 curl -s $RS "http://prueba.hispa:$P80/" 2> /dev/null)
  c404=$(timeout 20 curl -s -o /dev/null -w '%{http_code}' $RS "http://prueba.hispa:$P80/no-esta.html" 2> /dev/null)
  cpun=$(timeout 20 curl -s -o /dev/null -w '%{http_code}' $RS "http://prueba.hispa:$P80/.oculto" 2> /dev/null)
  if grep -q "Hola desde nginx en Hispa-64 (ñ)" <<< "$h" && [ "$c404" = 404 ] && [ "$cpun" = 404 ]; then
    ok "[pila] HTTP: la página de webs/prueba.hispa/publico (con su ñ); lo que no está, 404; lo que empieza por punto, 404"
  else ko "[pila] HTTP: «$(head -c 200 <<< "$h")» $c404 $cpun"; fi
  # lo grande (sendfile) y comprimido (gzip), igual que el original
  timeout 60 curl -s $RS "http://prueba.hispa:$P80/grande.txt" -o "$Q/g1.txt" 2> /dev/null
  timeout 60 curl -s --compressed $RS "http://prueba.hispa:$P80/grande.txt" -o "$Q/g2.txt" -w '%{size_download}' > "$Q/g2.tam" 2> /dev/null
  if cmp -s "$Q/g1.txt" "$WB/publico/grande.txt" && cmp -s "$Q/g2.txt" "$WB/publico/grande.txt" && [ "$(cat "$Q/g2.tam")" -lt "$(stat -c %s "$Q/g1.txt")" ]; then
    ok "[pila] un archivo de $(stat -c %s "$Q/g1.txt") octetos, entero e igual; con gzip, $(cat "$Q/g2.tam") octetos por la red, e igual al descomprimirlo"
  else ko "[pila] lo grande: $(stat -c %s "$Q/g1.txt" 2> /dev/null) $(cat "$Q/g2.tam" 2> /dev/null)"; fi
  # HTTPS: con la autoridad de la prueba; TLS 1.3 y el grupo poscuántico
  h=$(timeout 20 curl -s --cacert "$Q/ca.pem" $RS "https://prueba.hispa:$P443/" 2> "$Q/curl-tls.txt")
  if grep -q "Hola desde nginx en Hispa-64 (ñ)" <<< "$h"; then
    ok "[pila] HTTPS: la misma página, con el certificado de webs/prueba.hispa/certificado (por SNI), comprobado con la autoridad de la prueba"
  else ko "[pila] HTTPS: «$(head -c 200 <<< "$h")» $(head -2 "$Q/curl-tls.txt" | paste -sd ' ')"; fi
  echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$P443 -servername prueba.hispa -CAfile "$Q/ca.pem" > "$Q/s13.txt" 2>&1
  g=$(grep -o "Negotiated TLS1.3 group: [A-Za-z0-9]*" "$Q/s13.txt")
  if [ "$g" = "Negotiated TLS1.3 group: X25519MLKEM768" ] && grep -q "Verify return code: 0" "$Q/s13.txt"; then
    ok "[pila] openssl s_client $(openssl version | cut -d' ' -f2) (sin pedir nada): «$g» (poscuántico por omisión); certificado comprobado"
  else ko "[pila] el grupo de TLS 1.3: «$g» | $(grep -E 'Protocol|error|alert' "$Q/s13.txt" | head -3 | paste -sd '|')"; fi
  echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$P443 -servername prueba.hispa -groups X25519 > "$Q/s13b.txt" 2>&1
  echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$P443 -servername prueba.hispa -tls1_2 > "$Q/s12.txt" 2>&1
  echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$P443 -servername prueba.hispa -tls1_2 -cipher ECDHE-ECDSA-AES128-SHA256 > "$Q/s12cbc.txt" 2>&1
  echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$P443 -servername prueba.hispa -tls1_1 -cipher 'DEFAULT@SECLEVEL=0' > "$Q/s11.txt" 2>&1
  c12=$(grep -o "Cipher is [A-Z0-9-]*" "$Q/s12.txt" | head -1)
  if grep -qE "Negotiated TLS1.3 group: X25519$|(Server|Peer) Temp Key: X25519" "$Q/s13b.txt" && ! grep -q "MLKEM" "$Q/s13b.txt" && grep -qE "Cipher is ECDHE-ECDSA-(AES(128|256)-GCM-SHA(256|384)|CHACHA20-POLY1305)" "$Q/s12.txt" \
     && ! grep -q "Cipher is ECDHE-ECDSA-AES128-SHA256" "$Q/s12cbc.txt" && grep -qE "alert (protocol version|handshake failure)|no protocols available|wrong version" "$Q/s11.txt" \
     && grep -q "Cipher is (NONE)" "$Q/s11.txt"; then
    ok "[pila] TLS: un cliente sin ML-KEM, X25519; TLS 1.2 con AEAD («$c12»); un cifrado CBC, rechazado; TLS 1.1, rechazado ($(grep -oE "alert [a-z ]*" "$Q/s11.txt" | head -1))"
  else ko "[pila] TLS 1.2/1.1: $(grep -h -E 'group|Cipher is|alert|Protocol' "$Q/s13b.txt" "$Q/s12.txt" "$Q/s12cbc.txt" "$Q/s11.txt" | head -8 | paste -sd '|')"; fi
  # HTTP/2
  v=$(timeout 20 curl -s --http2 -o /dev/null -w '%{http_version}' --cacert "$Q/ca.pem" $RS "https://prueba.hispa:$P443/" 2> /dev/null)
  if [ "$v" = 2 ]; then ok "[pila] HTTP/2 por TLS (ALPN)"; else ko "[pila] HTTP/2: «$v»"; fi
  # muchas a la vez (poll: 1.024 descriptores; el epoll del núcleo, 64)
  python3 -I - "$P80" > "$Q/muchas.txt" 2>&1 <<'PY'
import socket, sys, time
p = int(sys.argv[1]); ss = []
for i in range(150):
    s = socket.create_connection(('127.0.0.1', p), timeout=10); ss.append(s)
ok = 0; mal = {}
for s in ss:
    s.sendall(b'GET / HTTP/1.1\r\nHost: prueba.hispa\r\nConnection: close\r\n\r\n')
for s in ss:
    d = b''; e = ''
    try:
        while True:
            x = s.recv(65536)
            if not x: break
            d += x
    except Exception as x: e = type(x).__name__
    if b'200 OK' in d and 'Hola desde nginx'.encode() in d: ok += 1
    else:
        k = e or ('vacío' if not d else d[:12].decode('latin-1')); mal[k] = mal.get(k, 0) + 1
    s.close()
print('mal', mal)
print('bien', ok)
PY
  if grep -q "^bien 150$" "$Q/muchas.txt"; then ok "[pila] 150 conexiones abiertas a la vez, y luego cada una su petición: las 150 contestadas"
  else ko "[pila] 150 a la vez: $(tail -3 "$Q/muchas.txt" | paste -sd ' ' | cut -c1-300) | $(sh_ "SEGURIDAD cortafuegos" | grep -E '^(galletas|tirad)' | paste -sd ' ')"; fi
  # PHP por PHP-FPM
  if [ $HAYPHP = 1 ]; then
    if esperas "«php-fpm» arranca" 5 && sh_ SERVICIO | grep -q "^php-fpm  *en marcha"; then
      ok "[pila] «php-fpm» en marcha (usuario web, 127.0.0.1:9000)"
    else ko "[pila] php-fpm: $(serie "$Q/serie.txt" | grep -E 'php-fpm' | tail -5 | paste -sd '|' | cut -c1-500)"; fi
    h=$(timeout 20 curl -s --cacert "$Q/ca.pem" $RS "https://prueba.hispa:$P443/hola.php" 2> /dev/null)
    if grep -q "^hola desde PHP 8\.3\.[0-9]* en Hispa-64$" <<< "$h" && grep -q "^suma: 5$" <<< "$h"; then
      ok "[pila] PHP por PHP-FPM (por HTTPS): «$(head -1 <<< "$h")», «suma: 5»"
    else ko "[pila] PHP: «$(head -c 300 <<< "$h" | paste -sd '|')»"; fi
    h=$(timeout 20 curl -s $RS "http://prueba.hispa:$P80/info.php" 2> /dev/null)
    fm=""
    for m in ctype json mbstring openssl pdo_mysql mysqli mysqlnd session filter zlib fileinfo curl; do grep -qi "\"module_$m\"" <<< "$h" || fm="$fm $m"; done
    if [ -z "$fm" ]; then ok "[pila] las extensiones de PHP: ctype, json, mbstring, openssl, PDO (pdo_mysql), mysqli, mysqlnd, session, filter, zlib, fileinfo y curl"
    else ko "[pila] faltan extensiones de PHP:$fm"; fi
    c=$(timeout 20 curl -s -o /dev/null -w '%{http_code}' $RS "http://prueba.hispa:$P80/no-esta.php" 2> /dev/null)
    if [ "$c" = 404 ]; then ok "[pila] un .php que no está: 404 (de nginx, sin pasar a PHP)"; else ko "[pila] un .php que no está: $c"; fi
  fi
  # acme.sh contra pebble: pedir el certificado de prueba2.hispa (HTTP-01 por
  # nginx), dejarlo en webs/prueba2.hispa/certificado y servirlo sin reiniciar
  if [ $HAYACME = 1 ]; then
    PA=$((P22 + 3)); PM=$((P22 + 4)); PD=$((P22 + 5))
    lanza "$Q/dns.txt" python3 -I -c '
import select, socket, struct, sys
def contesta(q):
    i = 12
    while q[i]: i += q[i] + 1
    qt = struct.unpack(">H", q[i + 1:i + 3])[0]; qd = q[12:i + 5]
    an = (b"\xc0\x0c\x00\x01\x00\x01\x00\x00\x00\x3c\x00\x04" + bytes([127, 0, 0, 1])) if qt == 1 else b""
    return q[:2] + b"\x81\x80\x00\x01" + struct.pack(">H", 1 if an else 0) + b"\x00\x00\x00\x00" + qd + an
p = int(sys.argv[1])
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(("127.0.0.1", p))
t = socket.socket(); t.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); t.bind(("127.0.0.1", p)); t.listen(8)
print("listo", flush=True)
while True:
    r, _, _ = select.select([u, t], [], [])
    if u in r:
        q, a = u.recvfrom(512); u.sendto(contesta(q), a)
    if t in r:
        c, _ = t.accept(); c.settimeout(5)
        try:
            n = struct.unpack(">H", c.recv(2))[0]; q = b""
            while len(q) < n: q += c.recv(n - len(q))
            x = contesta(q); c.sendall(struct.pack(">H", len(x)) + x)
        except Exception: pass
        c.close()' "$PD"
    printf '{"pebble":{"listenAddress":"127.0.0.1:%s","managementListenAddress":"127.0.0.1:%s","certificate":"%s","privateKey":"%s","httpPort":%s,"tlsPort":%s,"ocspResponderURL":"","externalAccountBindingRequired":false}}\n' \
      "$PA" "$PM" "$Q/peb/c.pem" "$Q/peb/k.pem" "$P80" "$P443" > "$Q/peb/cfg.json"
    PEBBLE_VA_NOSLEEP=1 PEBBLE_WFE_NONCEREJECT=0 lanza "$Q/pebble.txt" "$Q/peb/pebble" -config "$Q/peb/cfg.json" -dnsserver "127.0.0.1:$PD"
    espera "$Q/pebble.txt" "ACME directory available|Listening on" 20
    if esperas "«acme» arranca" 5 && sh_ SERVICIO | grep -q "^acme  *en marcha"; then
      ok "[pila] el servicio «acme» (BUSYBOX sh /acme-renueva.sh, usuario web) en marcha: acme.sh --cron cada día"
    else ko "[pila] el servicio acme: $(serie "$Q/serie.txt" | grep -E 'acme' | tail -5 | paste -sd '|' | cut -c1-500)"; fi
    AH="--home /casa/.servicios/acme --config-home /casa/.servicios/acme"
    sh_ 'BUSYBOX sh -c "type curl openssl; touch /casa/.servicios/acme/prueba-touch && echo touch-bien; echo PATH=$PATH"' > "$Q/acme0.txt" 2>&1
    timeout 300 ssh $SO -i "$Q/k" root@127.0.0.1 "BUSYBOX sh /acme.sh $AH --issue -d prueba2.hispa -w /casa/.servicios/nginx/webs/prueba2.hispa/publico --server https://10.0.2.2.sslip.io:$PA/dir --ca-bundle /casa/.servicios/acme/pebble-ca.pem --keylength ec-256 --useragent hispa-prueba --debug" > "$Q/acme1.txt" 2>&1; c1=$?
    sh_ "BUSYBOX sh /acme.sh $AH --install-cert -d prueba2.hispa --ecc --key-file /casa/.servicios/nginx/webs/prueba2.hispa/certificado/clave.pem --fullchain-file /casa/.servicios/nginx/webs/prueba2.hispa/certificado/fullchain.pem" > "$Q/acme2.txt" 2>&1; c2=$?
    timeout 10 curl -sk "https://127.0.0.1:$PM/roots/0" > "$Q/peb/raiz.pem"
    timeout 10 curl -sk "https://127.0.0.1:$PM/intermediates/0" > "$Q/peb/inter.pem"
    cat "$Q/peb/raiz.pem" "$Q/peb/inter.pem" > "$Q/peb/cadena.pem"
    echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$P443 -servername prueba2.hispa -CAfile "$Q/peb/raiz.pem" > "$Q/s-acme.txt" 2>&1
    h=$(timeout 20 curl -s --cacert "$Q/peb/raiz.pem" $RS --resolve prueba2.hispa:$P443:127.0.0.1 "https://prueba2.hispa:$P443/" 2> /dev/null)
    if [ $c1 = 0 ] && [ $c2 = 0 ] && grep -q "Verify return code: 0" "$Q/s-acme.txt" && grep -q "prueba2 con Let's Encrypt" <<< "$h" \
       && grep -q "Negotiated TLS1.3 group: X25519MLKEM768" "$Q/s-acme.txt"; then
      ok "[pila] acme.sh (con BUSYBOX, OPENSSL y CURL de Hispa-64) contra pebble $(basename "$PEB" | cut -d- -f1): pide el certificado de prueba2.hispa (ECDSA P-256, HTTP-01 servido por nginx), lo instala en webs/prueba2.hispa/certificado y nginx lo sirve sin reiniciar (la cadena de pebble, comprobada; X25519MLKEM768)"
    else ko "[pila] acme.sh: $c1 $c2 | $(paste -sd '|' "$Q/acme0.txt" | cut -c1-200) | $(grep -vE '^\s*$' "$Q/acme1.txt" | tail -4 | paste -sd '|' | cut -c1-500) | $(grep -E 'Verify return|verify error' "$Q/s-acme.txt" | head -2 | paste -sd '|')"; fi
  fi
  # SERVICIO: reinicia, para y arranca; los registros
  n0=$(serie "$Q/serie.txt" | grep -c "«nginx» arranca")
  sh_ SERVICIO reinicia nginx > /dev/null
  for _ in $(seq 1 40); do [ "$(serie "$Q/serie.txt" | grep -c "«nginx» arranca")" -gt "$n0" ] && break; sleep 0.5; done
  sleep 2
  h1=$(timeout 20 curl -s $RS "http://prueba.hispa:$P80/" 2> /dev/null)
  sh_ SERVICIO para nginx > /dev/null; sleep 1
  e1=$(sh_ SERVICIO estado nginx | grep 'Estado:')
  timeout 8 curl -s $RS "http://prueba.hispa:$P80/" > /dev/null 2>&1; cpar=$?
  sh_ SERVICIO arranca nginx > /dev/null; sleep 3
  h2=$(timeout 20 curl -s $RS "http://prueba.hispa:$P80/" 2> /dev/null)
  if grep -q "Hola desde nginx" <<< "$h1" && grep -q "parado" <<< "$e1" && [ $cpar != 0 ] && grep -q "Hola desde nginx" <<< "$h2" && ! hay "«nginx» no se ha parado en"; then
    ok "[pila] SERVICIO reinicia, para (y entonces no contesta) y arranca nginx; se para con SIGTERM (sin SIGKILL)"
  else ko "[pila] reinicia/para/arranca: «$e1» $cpar | $(serie "$Q/serie.txt" | grep -E '«nginx»' | tail -4 | paste -sd '|')"; fi
  r=$(sh_ SERVICIO registro nginx 40)
  if grep -q "nginx/1\.[0-9]*\.[0-9]*" <<< "$r" && grep -q "using the \"poll\" event method" <<< "$r"; then
    ok "[pila] «SERVICIO registro nginx»: lo que dice nginx (los errores y avisos van al registro del servicio)"
  else ko "[pila] el registro de nginx: $(tail -3 <<< "$r" | paste -sd '|' | cut -c1-300)"; fi
  # apagar: todo en orden, la casa bien; y lo de la casa: el registro de acceso
  sh_ SERVICIO apagar > "$Q/apagar.txt"
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  v=$(serie "$Q/serie.txt")
  dd if="$D" of="$Q/casa2.part" bs=512 skip="$i" count=$((f - i + 1)) status=none
  acc=$(mtype -i "$Q/casa2.part" ::/.servicios/nginx/registros/acceso.log 2> /dev/null)
  nacc=$(grep -c '"GET / HTTP/' <<< "$acc")
  if grep -q "^Casa: cerrada bien" <<< "$v" && ! kill -0 "$QP" 2> /dev/null && [ "$nacc" -ge 150 ] && fsck.fat -n "$Q/casa2.part" > "$Q/fsck.txt" 2>&1; then
    ok "[pila] «SERVICIO apagar»: nginx$([ $HAYPHP = 1 ] && echo " y php-fpm") parados, la casa cerrada bien; registros/acceso.log con $nacc peticiones «GET /»; fsck.fat, sin quejas"
  else ko "[pila] apagar: $nacc en acceso.log | $(grep -E '^Servidor|^Casa|se para' <<< "$v" | tail -5 | paste -sd '|' | cut -c1-400) | $(tail -2 "$Q/fsck.txt" | paste -sd ' ')"; fi
  if grep -qE "MAL:|\*\*\* Hispa-64 se ha parado" <<< "$v"; then ko "[pila] algo raro en la consola: $(grep -E 'MAL:|\*\*\* Hispa-64 se ha parado' <<< "$v" | head -3 | paste -sd '|')"; fi
  fi
  para_grupos
fi

echo "servidor: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
