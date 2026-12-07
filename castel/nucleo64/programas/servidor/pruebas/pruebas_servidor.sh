#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/pruebas/pruebas_servidor.sh T [PARTES]
# Hispa-Servidor, fase 0 (docs/64/SERVIDOR.md): las pruebas del servidor.
# En T: el núcleo (HISPA64.BIN y HISPA64.SIM) y los programas (T/prog, con
# SERVICIO, HORAD, MSERV, SSHD, SEGURIDAD, ORDENES y PANEL). PARTES (todas si no se
# dice): anfitrion pq firma qemu tls.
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
#   firma      [etapa 4] la doble firma de las actualizaciones: ML-DSA-65
#              (FIPS 204) contra los vectores de NIST ACVP; catalogo64.py y
#              FIRMAPQ firman con Ed25519 y ML-DSA-65; firmacat.c (el de
#              ACTUALIZAR) solo acepta las dos buenas (sin una, con un bit
#              cambiado en cada una, el catálogo cambiado, sin clave...)
#   qemu       Hispa-64 con «servidor» (y «tcp=galletas»: todas las
#              conexiones, con SYN cookies) por multiboot, con la casa en un
#              NVMe: los servicios de serie y los de la casa, sus usuarios, el
#              cortafuegos de serie (solo SSH; lo que se abre con SEGURIDAD),
#              la hora contra un SNTP del anfitrión (+30 s: dos rondas y salto)
#              y la corrección suave (500 ppm), SERVICIO por SSH, el gestor
#              matado (--recupera), los vetos de SSHD, y apagar con «SERVICIO
#              apagar»: los servicios en orden y la casa cerrada bien
#   tls        [fase 1, etapa 3] el TLS 1.3 poscuántico de Hispa-64 (MTLS,
#              tls13.c) contra OpenSSL 3.5 o más: X25519MLKEM768 de cliente y
#              de servidor, HRR, las tres suites, RSA-PSS, TLS 1.2 (con EMS y
#              DOWNGRD), 1.1 y el SCSV fuera, curl, datos grandes con
#              KeyUpdate; y en QEMU, Hispa-64 de servidor TLS (el puerto
#              abierto con SEGURIDAD) y de cliente contra un s_server
#   datos      (fase 1, etapa 5; no va en las de siempre: «datos» a mano)
#              MariaDB (el paquete de paquetes/mariadb/receta.sh, en
#              build/mariadb/paquete/prog o MARIADB_PAQ) en Hispa-64 con
#              «servidor» y la casa en un NVMe: arranca con SERVICIO y crea su
#              base la primera vez; una base y una tabla con eñes y acentos
#              (utf8mb4) por el cliente (MARIADB -e "source ...", por SSH); parar limpio,
#              arrancar y los datos siguen; SIGKILL a mitad de escrituras e
#              InnoDB se recupera (lo confirmado sigue; CHECK TABLE bien);
#              MARIADB-DUMP; «SERVICIO apagar» y fsck.fat de la casa
#   pila       [fase 1] (no va en las de siempre: pide los paquetes, de
#              castel/nucleo64/paquetes/*/receta.sh, en build/paquetes) la
#              pila web en QEMU: nginx (y PHP-FPM, si está) con SERVICIO, una
#              web por HTTP y HTTPS (TLS 1.3 con X25519MLKEM768 por omisión;
#              TLS 1.1 y CBC, rechazados), HTTP/2, gzip, 150 conexiones a la
#              vez, PHP por PHP-FPM y sus extensiones, reinicia/para/arranca,
#              los registros y apagar
#   panel      [fase 2] el Panel Hispa: en el anfitrión (panel/pruebas/
#              pruebas_panel.sh) y en QEMU (SERVICIO arranca el ayudante,
#              PANELD y CRON; entrar con contraseña, alta del 2FA y TOTP,
#              Inicio con la CPU de /proc/stat, parar y arrancar un servicio,
#              abrir y cerrar un puerto, vetar, un registro, Webs, Archivos;
#              sin 2FA no se entra; con 5 fallos, vetada)
#   edicion    [fase 3] (no va en las de siempre: hace la ISO con imagen.sh,
#              con NUCLEO_DE=T, y pide los paquetes en build/paquetes y
#              build/mariadb) la edición Hispa-Servidor: la ISO; por UEFI y
#              por BIOS en «servidor» (el menú del CD); INSTALAR a un NVMe;
#              lo instalado arranca en servidor; la primera entrada guiada
#              entera con el teclado español (cuenta, 2FA, llave pegada,
#              dominio prueba.hispa, nginx y php); después SSH con la llave,
#              nginx con la web, el Panel por nginx con 2FA y no pregunta
#              otra vez
# Lo que arranca va en su propio grupo (setsid) y se para con kill -- -PGID;
# toda espera tiene su plazo. Última línea: «servidor: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
SRV=$(dirname "$AQUI")
N64=$(cd "$SRV/../.." && pwd)
R=$(cd "$N64/../.." && pwd)
T=${1:?uso: pruebas_servidor.sh T [PARTES]}
T=$(cd "$T" && pwd)
PARTES=${2:-anfitrion pq firma qemu tls panel panel-pila panel-sftp}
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
# [Hispa-Servidor, etapa 4] la doble firma de las actualizaciones: ML-DSA-65
# (FIPS 204) contra los vectores de NIST; FIRMAPQ y catalogo64.py firman el
# catálogo con las dos (Ed25519 y ML-DSA-65); y firmacat.c (lo mismo que usa
# ACTUALIZAR) solo lo acepta con las dos buenas
if [[ " $PARTES " == *" firma "* ]]; then
  P=$W/firma; mkdir -p "$P/srv"
  SSHD_=$R/castel/nucleo32/ssh
  INS=$N64/programas/instalar
  MC_=$R/terceros/monocypher
  KD=$SSHD_/pruebas/mldsa65
  if gcc -std=gnu11 -O2 -Wall -Wextra -I"$SSHD_" -o "$P/kat" "$KD/kat.c" "$SSHD_/mldsa65.c" 2> "$P/cc.txt" && [ ! -s "$P/cc.txt" ]; then
    gzip -dc "$KD/acvp.txt.gz" | timeout 300 "$P/kat" > "$P/kat.txt" 2>&1
    if [ $? = 0 ] && grep -q "^vectores de ACVP: 25 de keyGen, 90 de sigGen y 45 de sigVer$" "$P/kat.txt" && grep -q "^172 de 172 bien$" "$P/kat.txt"; then
      ok "[firma] ML-DSA-65 contra los vectores de NIST ACVP (25 keyGen, 90 sigGen deterministas y «hedged», 45 sigVer) y 12 propias: $(tail -1 "$P/kat.txt")"
    else ko "[firma] ML-DSA-65 y los vectores de NIST: $(grep -E '^MAL|bien$' "$P/kat.txt" | head -5 | paste -sd '|')"; fi
  else ko "[firma] kat.c y mldsa65.c no se compilan sin avisos: $(head -3 "$P/cc.txt" | paste -sd ' ')"; fi
  # sin avisos también con musl (estático, como ACTUALIZAR)
  MU=$R/build/musl/bin/musl-gcc
  if [ -x "$MU" ]; then
    : > "$P/ccm.txt"
    for f in "$SSHD_/mldsa65.c" "$INS/firmacat.c" "$SSHD_/mlkem768.c"; do
      "$MU" -std=gnu11 -O2 -Wall -Wextra -I"$SSHD_" -I"$INS" -I"$MC_" -c "$f" -o "$P/$(basename "$f" .c).o" 2>> "$P/ccm.txt" || echo "no se compila $f" >> "$P/ccm.txt"
    done
    if [ ! -s "$P/ccm.txt" ]; then ok "[firma] mldsa65.c, firmacat.c y mlkem768.c (con keccak.h) se compilan con musl sin avisos (-Wall -Wextra)"
    else ko "[firma] con musl: $(head -3 "$P/ccm.txt" | paste -sd ' ')"; fi
  else echo "  (sin musl: la compilación con musl se salta)"; fi
  # el par de claves de prueba (Ed25519 y ML-DSA-65) y un catálogo firmado con las dos
  CT="python3 -I $INS/catalogo64.py"
  export FIRMAPQ=$P/FIRMAPQ
  gcc -std=gnu11 -O2 -Wall -Wextra -I"$SSHD_" -o "$FIRMAPQ" "$N64/firma/firmapq.c" "$SSHD_/mldsa65.c" 2> "$P/ccf.txt"
  printf 'hola\n' > "$P/HOLA"
  if [ ! -s "$P/ccf.txt" ] && PUB=$($CT clave "$P/k" 2> "$P/clave.txt") && PUBQ=$($CT publicapq "$P/k") && [ ${#PUB} = 64 ] && [ ${#PUBQ} = 3904 ] \
     && [ "$(stat -c %a "$P/k.mldsa65")" = 600 ] && $CT paquete "$P/srv/hola-1.0.H64P" hola 1.0 "Prueba" "$P/HOLA" && $CT catalogo "$P/srv" --serie 7 > /dev/null \
     && $CT firma "$P/srv" "$P/k" 2> "$P/firma.txt" && [ "$(wc -l < "$P/srv/CATALOGO.FIR")" = 2 ] \
     && grep -qE $'^ed25519 [0-9a-f]{128}\r$' "$P/srv/CATALOGO.FIR" && grep -qE $'^mldsa65 [0-9a-f]{6618}\r$' "$P/srv/CATALOGO.FIR" \
     && [ "$(head -c 8 "$P/srv/CATALOGO.FIR")" = "ed25519 " ] && $CT comprueba "$P/srv" "$PUB" "$PUBQ" > /dev/null; then
    ok "[firma] FIRMAPQ se compila sin avisos; catalogo64.py hace el par de claves (la ML-DSA-65 en k.mldsa65, 600; su huella $($FIRMAPQ huella "$P/k.mldsa65")), firma con las dos (CATALOGO.FIR: «ed25519 » primero y «mldsa65 », 6618 cifras) y las comprueba"
  else ko "[firma] catalogo64.py y FIRMAPQ no firman con las dos: $(cat "$P/ccf.txt" "$P/clave.txt" "$P/firma.txt" 2> /dev/null | head -3 | paste -sd ' ')"; fi
  # firmacat.c, tal cual lo usa ACTUALIZAR (con monocypher y mldsa65.c)
  cat > "$P/fcat.c" <<'E'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "firmacat.h"
static unsigned char *lee(const char *r, size_t *n) {
  FILE *f = fopen(r, "rb"); unsigned char *d = malloc(1 << 20); *n = f ? fread(d, 1, 1 << 20, f) : 0; if (f) fclose(f); return d; }
int main(int c, char **v) {   /* CATALOGO.TXT CATALOGO.FIR ED_HEX PQ_HEX|- */
  size_t n, nf; unsigned char *cat = lee(v[1], &n), *fir = lee(v[2], &nf), ed[32], pq[MLDSA65_PK];
  char por[400], corto[200]; int r;
  (void)c; firmacat_hex(v[3], ed, 32);
  if (strcmp(v[4], "-")) firmacat_hex(v[4], pq, MLDSA65_PK);
  r = firmacat_comprueba(cat, n, fir, nf, ed, strcmp(v[4], "-") ? pq : NULL, por, sizeof por, corto, sizeof corto);
  if (r) printf("MAL: %s\n%s\n", corto, por); else printf("bien\n");
  return r ? 1 : 0; }
E
  if gcc -std=gnu11 -O2 -Wall -Wextra -I"$SSHD_" -I"$INS" -I"$MC_" -o "$P/fcat" "$P/fcat.c" "$INS/firmacat.c" "$SSHD_/mldsa65.c" "$MC_/monocypher.c" "$MC_/monocypher-ed25519.c" 2> "$P/ccc.txt"; then
    S_=$P/srv
    caso() {   # NOMBRE CATALOGO FIR CLAVE_PQ «lo que tiene que decir» (bien, o la línea «MAL: ...»)
      local o; o=$("$P/fcat" "$2" "$3" "$PUB" "$4" 2>&1 | head -1)
      if [ "$o" = "$5" ]; then ok "[firma] firmacat: $1: «$o»"; else ko "[firma] firmacat: $1: sale «$o» y no «$5»"; fi
    }
    caso "las dos firmas buenas: se acepta" "$S_/CATALOGO.TXT" "$S_/CATALOGO.FIR" "$PUBQ" "bien"
    head -1 "$S_/CATALOGO.FIR" > "$P/sinpq.fir"
    caso "sin la línea ML-DSA-65 (solo la Ed25519, buena): no" "$S_/CATALOGO.TXT" "$P/sinpq.fir" "$PUBQ" "MAL: al catálogo le falta la firma ML-DSA-65"
    tail -1 "$S_/CATALOGO.FIR" > "$P/sined.fir"
    caso "sin la línea Ed25519 (solo la ML-DSA-65, buena): no" "$S_/CATALOGO.TXT" "$P/sined.fir" "$PUBQ" "MAL: al catálogo le falta la firma Ed25519"
    # un bit cambiado en la ML-DSA-65 (en medio de z) y en la Ed25519
    python3 -I - "$S_/CATALOGO.FIR" "$P" <<'E'
import sys
l = open(sys.argv[1], 'rb').read().split(b'\r\n')
def bit(h, i):
    b = bytearray(bytes.fromhex(h.decode())); b[i] ^= 0x10; return b.hex().encode()
q = l[1].split(b' '); e = l[0].split(b' ')
open(sys.argv[2] + '/pqmala.fir', 'wb').write(l[0] + b'\r\n' + q[0] + b' ' + bit(q[1], 1700) + b'\r\n')
open(sys.argv[2] + '/edmala.fir', 'wb').write(e[0] + b' ' + bit(e[1], 40) + b'\r\n' + l[1] + b'\r\n')
open(sys.argv[2] + '/cuatro.fir', 'wb').write(l[0] + b'\r\n' + (l[1] + b'\r\n') * 4)
open(sys.argv[2] + '/corta.fir', 'wb').write(l[0] + b'\r\n' + l[1][:-2] + b'\r\n')
# (el cambio de clave: una ML-DSA-65 de otra clave delante, y la buena detrás)
open(sys.argv[2] + '/rota.fir', 'wb').write(l[0] + b'\r\n' + q[0] + b' ' + bit(q[1], 1700) + b'\r\n' + l[1] + b'\r\n')
open(sys.argv[2] + '/otra.fir', 'wb').write(l[0] + b'\r\nsphincs ' + b'ab' * 40 + b'\r\n' + l[1] + b'\n')
E
    caso "la ML-DSA-65 con un bit cambiado: no" "$S_/CATALOGO.TXT" "$P/pqmala.fir" "$PUBQ" "MAL: la firma del catálogo no es buena (ML-DSA-65)"
    caso "la Ed25519 con un bit cambiado: no" "$S_/CATALOGO.TXT" "$P/edmala.fir" "$PUBQ" "MAL: la firma del catálogo no es buena (Ed25519)"
    sed 's/^serie=7/serie=8/' "$S_/CATALOGO.TXT" > "$P/cambiado.txt"
    caso "el catálogo cambiado después de firmar: no" "$P/cambiado.txt" "$S_/CATALOGO.FIR" "$PUBQ" "MAL: la firma del catálogo no es buena (ni Ed25519 ni ML-DSA-65)"
    caso "la línea ML-DSA-65 cuatro veces (más de 3): no" "$S_/CATALOGO.TXT" "$P/cuatro.fir" "$PUBQ" "MAL: CATALOGO.FIR mal hecho (mldsa65)"
    caso "la línea ML-DSA-65 cortada: no" "$S_/CATALOGO.TXT" "$P/corta.fir" "$PUBQ" "MAL: CATALOGO.FIR mal hecho (mldsa65)"
    caso "dos ML-DSA-65 (una de otra clave y la buena: el cambio de clave): se acepta" "$S_/CATALOGO.TXT" "$P/rota.fir" "$PUBQ" "bien"
    caso "con una línea de otro algoritmo en medio (y \\n al final): no cuenta, se acepta" "$S_/CATALOGO.TXT" "$P/otra.fir" "$PUBQ" "bien"
    caso "sin la clave ML-DSA-65 (la familia aún no tiene): no" "$S_/CATALOGO.TXT" "$S_/CATALOGO.FIR" "-" "MAL: sin la clave ML-DSA-65 de la familia"
    $FIRMAPQ clave "$P/otra.pq" > "$P/otra.pub" 2> /dev/null
    # [07/12] el contexto «hispa64-catalogo-v1»: firmada con la buena clave pero sin contexto, no vale
    { head -1 "$S_/CATALOGO.FIR"; printf 'mldsa65 %s\r\n' "$("$FIRMAPQ" firma "$P/k.mldsa65" "$S_/CATALOGO.TXT" --contexto-vacio)"; } > "$P/sinctx.fir"
    caso "la ML-DSA-65 de la clave buena pero sin el contexto «hispa64-catalogo-v1»: no" "$S_/CATALOGO.TXT" "$P/sinctx.fir" "$PUBQ" "MAL: la firma del catálogo no es buena (ML-DSA-65)"
    caso "con otra clave ML-DSA-65: no" "$S_/CATALOGO.TXT" "$S_/CATALOGO.FIR" "$(cat "$P/otra.pub")" "MAL: la firma del catálogo no es buena (ML-DSA-65)"
    if "$P/fcat" "$S_/CATALOGO.TXT" "$P/pqmala.fir" "$PUB" "$PUBQ" | grep -q "^La firma del catálogo no es buena (la poscuántica, ML-DSA-65): o no es de la familia, o el catálogo se ha cambiado por el camino. No se usa nada de él.$"; then
      ok "[firma] y el aviso, en español llano («La firma del catálogo no es buena (la poscuántica, ML-DSA-65): ...»)"
    else ko "[firma] el aviso de la ML-DSA-65 mala no es el que toca"; fi
  else ko "[firma] firmacat.c no se compila: $(head -3 "$P/ccc.txt" | paste -sd ' ')"; fi
  # catalogo64.py comprueba dice cuál falla; y el ACTUALIZAR de antes (que solo
  # mira la primera línea, «ed25519 ») sigue aceptando un CATALOGO.FIR con las dos
  cp "$S_/CATALOGO.TXT" "$P/srv2.txt"; mkdir -p "$P/srv2"; cp "$S_/CATALOGO.TXT" "$P/srv2/"; cp "$P/pqmala.fir" "$P/srv2/CATALOGO.FIR"
  o=$($CT comprueba "$P/srv2" "$PUB" "$PUBQ"); c=$?
  if [ $c = 1 ] && [ "$o" = "la firma NO es buena (Ed25519 buena, ML-DSA-65 MALA o no está)" ] \
     && python3 -I -c '
import sys
from cryptography.hazmat.primitives.asymmetric import ed25519
fir = open(sys.argv[1], "rb").read(); cat = open(sys.argv[2], "rb").read()
assert len(fir) >= 136 and fir[:8] == b"ed25519 "
ed25519.Ed25519PublicKey.from_public_bytes(bytes.fromhex(sys.argv[3])).verify(bytes.fromhex(fir[8:136].decode()), cat)' "$S_/CATALOGO.FIR" "$S_/CATALOGO.TXT" "$PUB" 2> /dev/null; then
    ok "[firma] catalogo64.py comprueba dice cuál falla («$o»); el ACTUALIZAR de antes (solo «ed25519 » de la primera línea) acepta el CATALOGO.FIR nuevo: los ya instalados siguen actualizando"
  else ko "[firma] catalogo64.py comprueba («$o», $c) o el CATALOGO.FIR nuevo con el ACTUALIZAR de antes"; fi
  unset FIRMAPQ
  rm -f "$P/k" "$P/k.mldsa65" "$P/otra.pq"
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
# [fase 1, etapa 3] TLS 1.3 poscuántico (X25519MLKEM768): MTLS (tls13.c)
# contra OpenSSL 3.5 o más del anfitrión, y en QEMU (Hispa-64 de servidor
# TLS por el reenvío de puertos; y de cliente contra un s_server del anfitrión)
if [[ " $PARTES " == *" tls "* ]]; then
  L=$W/tls; mkdir -p "$L"
  MT=$T/prog/MTLS
  ov=$(openssl version 2> /dev/null | awk '{print $2}')
  if [ ! -x "$MT" ] || ! openssl list -kem-algorithms 2> /dev/null | grep -qi mlkem768 || ! openssl list -tls-groups 2> /dev/null | grep -q X25519MLKEM768; then
    echo "  (sin MTLS o sin OpenSSL con X25519MLKEM768 (3.5 o más): las pruebas de TLS se saltan; OpenSSL «$ov»)"
  else
  ( cd "$L"
    openssl ecparam -name prime256v1 -genkey -noout -out ca.key
    openssl req -x509 -new -key ca.key -subj "/CN=Autoridad de prueba" -days 30 -out ca.pem -addext "basicConstraints=critical,CA:true" -addext "keyUsage=critical,keyCertSign"
    printf 'subjectAltName=DNS:prueba.hispa\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\n' > ext.txt
    openssl ecparam -name prime256v1 -genkey -noout -out srv.key
    openssl req -new -key srv.key -subj "/CN=prueba.hispa" -out srv.csr
    openssl x509 -req -in srv.csr -CA ca.pem -CAkey ca.key -CAcreateserial -days 30 -extfile ext.txt -out srv.pem
    openssl genrsa -out rsa.key 2048
    openssl req -new -key rsa.key -subj "/CN=prueba.hispa" -out rsa.csr
    openssl x509 -req -in rsa.csr -CA ca.pem -CAkey ca.key -CAcreateserial -days 30 -extfile ext.txt -out rsa.pem
    python3 -I -c "
import sys
n = 3000000; b = bytearray(n)
for i in range(n): b[i] = (i * 7 + (i >> 8) * 13 + (i >> 16)) & 255
open('p3m', 'wb').write(b)" ) > "$L/certs.txt" 2>&1
  P3=$(sha256sum "$L/p3m" | cut -d' ' -f1)
  P8=$("$MT" prueba 2>&1)
  if [ "$P8" = "MTLS: prueba de dentro: bien (0)" ]; then
    ok "[tls] lo de dentro: HKDF (RFC 5869, A.1), los tres grupos (el híbrido, X25519 y P-256) dan el mismo secreto a los dos lados; una clave ML-KEM con un coeficiente >= q, longitudes que no son y un X25519 de ceros, fuera"
  else ko "[tls] lo de dentro: $P8"; fi
  SC="openssl s_client -connect 127.0.0.1"
  # s_server del anfitrión: PUERTO LOG [opciones]; su grupo en SG
  ssrv() { local p=$1 l=$2; shift 2; lanza "$l" openssl s_server -accept "$p" -naccept 1 "$@"; SG=$PG; sleep 0.8; }
  PB=$((20000 + RANDOM % 20000))
  # (a) el cliente de Hispa contra openssl s_server que solo deja el híbrido
  ssrv $PB "$L/a.txt" -tls1_3 -groups X25519MLKEM768 -cert "$L/srv.pem" -key "$L/srv.key" -www
  o=$(timeout 20 "$MT" cliente 127.0.0.1 $PB -N prueba.hispa -c "$L/ca.pem" -H 2>&1)
  kill -- -"$SG" 2> /dev/null
  if grep -q "^MTLS: cliente: TLS 1.3, grupo X25519MLKEM768," <<< "$o" && grep -q "^Shared groups: X25519MLKEM768$" <<< "$o" && grep -q "Protocol  : TLSv1.3" <<< "$o"; then
    ok "[tls] el cliente de Hispa contra openssl s_server $ov que solo deja X25519MLKEM768: TLS 1.3 con el híbrido (s_server: «Shared groups: X25519MLKEM768»), el certificado de prueba.hispa comprobado"
  else ko "[tls] cliente contra s_server (híbrido): $(grep -E '^MTLS|Shared groups|Protocol' <<< "$o" | head -4 | paste -sd '|')"; fi
  # HRR: s_server solo con X25519; el cliente manda la clave del híbrido
  ssrv $PB "$L/a2.txt" -tls1_3 -groups X25519 -cert "$L/srv.pem" -key "$L/srv.key" -www
  o=$(timeout 20 "$MT" cliente 127.0.0.1 $PB -N prueba.hispa -c "$L/ca.pem" -H 2>&1); kill -- -"$SG" 2> /dev/null
  if grep -q "^MTLS: cliente: TLS 1.3, grupo X25519, suite TLS_AES_128_GCM_SHA256, HRR sí" <<< "$o"; then
    ok "[tls] el cliente de Hispa contra un s_server que solo sabe X25519: HelloRetryRequest y X25519"
  else ko "[tls] cliente con HRR: $(grep -E '^MTLS' <<< "$o" | head -2 | paste -sd '|')"; fi
  # RSA-PSS (un certificado RSA: CertificateVerify con rsa_pss_rsae_sha256) y ChaCha20
  ssrv $PB "$L/a3.txt" -tls1_3 -cert "$L/rsa.pem" -key "$L/rsa.key" -www
  o=$(timeout 20 "$MT" cliente 127.0.0.1 $PB -N prueba.hispa -c "$L/ca.pem" -s chacha -H 2>&1); kill -- -"$SG" 2> /dev/null
  if grep -q "^MTLS: cliente: TLS 1.3, grupo X25519MLKEM768, suite TLS_CHACHA20_POLY1305_SHA256," <<< "$o"; then
    ok "[tls] el cliente de Hispa con un certificado RSA (la firma RSA-PSS) y TLS_CHACHA20_POLY1305_SHA256"
  else ko "[tls] cliente RSA-PSS/ChaCha: $(grep -E '^MTLS' <<< "$o" | head -2 | paste -sd '|')"; fi
  # que se queje cuando toca: otro nombre, otra autoridad
  ssrv $PB "$L/a4.txt" -tls1_3 -cert "$L/srv.pem" -key "$L/srv.key" -www
  o1=$(timeout 20 "$MT" cliente 127.0.0.1 $PB -N otro.hispa -c "$L/ca.pem" -H 2>&1); c1=$?; kill -- -"$SG" 2> /dev/null
  ssrv $PB "$L/a5.txt" -tls1_3 -cert "$L/srv.pem" -key "$L/srv.key" -www
  o2=$(timeout 20 "$MT" cliente 127.0.0.1 $PB -N prueba.hispa -c "$L/rsa.pem" -H 2>&1); c2=$?; kill -- -"$SG" 2> /dev/null
  if [ $c1 != 0 ] && grep -q "no es de ese nombre" <<< "$o1" && [ $c2 != 0 ] && grep -q "autoridad que no se conoce" <<< "$o2"; then
    ok "[tls] el cliente no entra con un certificado de otro nombre ni de una autoridad que no conoce"
  else ko "[tls] los certificados que no valen: $c1 $c2 | $(head -1 <<< "$o1") | $(head -1 <<< "$o2")"; fi
  # datos grandes: 3 MB de s_server al cliente (con KeyUpdate pedido) y 3 MB del cliente a s_server (KeyUpdate cada MB)
  lanza "$L/a6.txt" sh -c "(sleep 1.5; cat '$L/p3m'; sleep 5) | openssl s_server -accept $PB -naccept 1 -tls1_3 -cert '$L/srv.pem' -key '$L/srv.key' -quiet"; SG=$PG; sleep 0.8
  o1=$(timeout 60 "$MT" cliente 127.0.0.1 $PB -N prueba.hispa -c "$L/ca.pem" -r 3000000 -u 2>&1); kill -- -"$SG" 2> /dev/null
  lanza "$L/a7.err" sh -c "sleep 40 | openssl s_server -accept $PB -naccept 1 -tls1_3 -cert '$L/srv.pem' -key '$L/srv.key' -quiet > '$L/a7.txt'"; SG=$PG; sleep 0.8
  o2=$(timeout 60 "$MT" cliente 127.0.0.1 $PB -N prueba.hispa -c "$L/ca.pem" -e 3000000 -u 2>&1); sleep 1; kill -- -"$SG" 2> /dev/null
  h2=$(sha256sum "$L/a7.txt" | cut -d' ' -f1)
  if grep -q "^MTLS: recibidos 3000000 octetos, sha256 $P3 (1 KeyUpdate del otro)" <<< "$o1" && grep -q "^MTLS: mandados 3000000 octetos, sha256 $P3" <<< "$o2" && [ "$h2" = "$P3" ]; then
    ok "[tls] 3 MB de s_server al cliente de Hispa (pide KeyUpdate y llega el de OpenSSL) y 3 MB a s_server con un KeyUpdate cada MB: el mismo sha256"
  else ko "[tls] datos grandes con s_server: $(grep -E '^MTLS: (rec|man|cli)' <<< "$o1$o2" | paste -sd '|') | s_server: ${h2:0:12}"; fi
  # (b) el servidor de Hispa contra openssl s_client
  PS=$((PB + 1))
  lanza "$L/srv.txt" "$MT" servidor $PS "$L/srv.pem" "$L/srv.key" -12 -a http/1.1; MP=$PG
  espera "$L/srv.txt" "escuchando" 10
  o=$( (echo hola-hibrido; sleep 1.5) | timeout 15 $SC:$PS -servername prueba.hispa -CAfile "$L/ca.pem" -verify_hostname prueba.hispa -groups X25519MLKEM768 -alpn http/1.1 2>&1)
  if grep -q "^Negotiated TLS1.3 group: X25519MLKEM768$" <<< "$o" && grep -q "Verification: OK" <<< "$o" && grep -q "^ALPN protocol: http/1.1" <<< "$o" && grep -q "^hola-hibrido" <<< "$o"; then
    ok "[tls] openssl s_client $ov -groups X25519MLKEM768 contra el servidor de Hispa: «Negotiated TLS1.3 group: X25519MLKEM768», el certificado bien, ALPN http/1.1 y el eco"
  else ko "[tls] s_client (híbrido) contra Hispa: $(grep -E 'Negotiated|Verif|ALPN|error|alert' <<< "$o" | head -4 | paste -sd '|')"; fi
  # (c) HRR (el cliente manda solo X25519 pero admite el híbrido) y X25519 sola
  o=$(echo x | timeout 15 $SC:$PS -CAfile "$L/ca.pem" -groups X25519:X25519MLKEM768 2>&1); sleep 0.3
  o2=$(echo x | timeout 15 $SC:$PS -CAfile "$L/ca.pem" -groups X25519 2>&1); sleep 0.3
  # (OpenSSL dice «Negotiated TLS1.3 group» con los híbridos; con los de siempre, «Peer Temp Key»)
  if grep -q "^Negotiated TLS1.3 group: X25519MLKEM768$" <<< "$o" && grep -q "grupo X25519MLKEM768, suite TLS_AES_128_GCM_SHA256, HRR sí" "$L/srv.txt" \
     && grep -q "Temp Key: X25519" <<< "$o2" && grep -q "grupo X25519, suite TLS_AES_128_GCM_SHA256, HRR no" "$L/srv.txt"; then
    ok "[tls] s_client con la clave de X25519 pero admitiendo el híbrido: el servidor pide el híbrido (HelloRetryRequest) y sale X25519MLKEM768; con X25519 sola, X25519 sin HRR"
  else ko "[tls] HRR / X25519: $(grep -E 'Negotiated|Temp Key' <<< "$o$o2" | paste -sd '|') | $(grep -c 'HRR sí' "$L/srv.txt")"; fi
  # las suites: AES-256-GCM y ChaCha20-Poly1305 (y P-256)
  o=$(echo x | timeout 15 $SC:$PS -CAfile "$L/ca.pem" -ciphersuites TLS_AES_256_GCM_SHA384 2>&1); sleep 0.3
  o2=$(echo x | timeout 15 $SC:$PS -CAfile "$L/ca.pem" -ciphersuites TLS_CHACHA20_POLY1305_SHA256 -groups P-256 2>&1); sleep 0.3
  if grep -q "Cipher is TLS_AES_256_GCM_SHA384" <<< "$o" && grep -q "^Negotiated TLS1.3 group: X25519MLKEM768$" <<< "$o" \
     && grep -q "Cipher is TLS_CHACHA20_POLY1305_SHA256" <<< "$o2" && grep -q "Temp Key: ECDH, prime256v1" <<< "$o2"; then
    ok "[tls] s_client con TLS_AES_256_GCM_SHA384 (y el híbrido) y con TLS_CHACHA20_POLY1305_SHA256 (y P-256)"
  else ko "[tls] las suites: $(grep -E 'Cipher is|Negotiated|Temp Key' <<< "$o$o2" | paste -sd '|')"; fi
  # (d) TLS 1.2 (bien, con EMS y DOWNGRD en el azar), 1.1 (fuera) y TLS_FALLBACK_SCSV
  o=$( (echo hola12; sleep 1.5) | timeout 15 $SC:$PS -CAfile "$L/ca.pem" -tls1_2 -trace 2>&1); sleep 0.3
  o2=$(echo x | timeout 15 $SC:$PS -CAfile "$L/ca.pem" -tls1_2 -cipher ECDHE-ECDSA-CHACHA20-POLY1305 2>&1); sleep 0.3
  az=$(awk '/ServerHello/ {s=1} s && /gmt_unix_time|random_bytes/ {print; n++} n==2 {exit}' <<< "$o" | grep -o '[0-9A-F]\{16\}$' | tail -1)
  if grep -q "Cipher is ECDHE-ECDSA-AES128-GCM-SHA256" <<< "$o" && grep -q "Extended master secret: yes" <<< "$o" && grep -q "^hola12" <<< "$o" \
     && grep -q "Cipher is ECDHE-ECDSA-CHACHA20-POLY1305" <<< "$o2" && [ "$az" = "444F574E47524401" ]; then
    ok "[tls] TLS 1.2 contra el servidor de Hispa: ECDHE-ECDSA-AES128-GCM-SHA256 y -CHACHA20-POLY1305, con el secreto maestro extendido y «DOWNGRD\\1» al final del azar del servidor"
  else ko "[tls] TLS 1.2: $(grep -E 'Cipher is|Extended master' <<< "$o$o2" | paste -sd '|') azar «$az» eco $(grep -c '^hola12' <<< "$o")"; fi
  o=$(echo x | timeout 15 $SC:$PS -tls1_1 -cipher DEFAULT@SECLEVEL=0 2>&1); sleep 0.3
  o2=$(echo x | timeout 15 $SC:$PS -tls1_2 -fallback_scsv 2>&1); sleep 0.3
  if grep -q "alert protocol version" <<< "$o" && grep -q "inappropriate fallback" <<< "$o2" && grep -q "no sabe TLS 1.3 ni TLS 1.2 (versión 0302)" "$L/srv.txt"; then
    ok "[tls] TLS 1.1, fuera (alerta protocol_version); TLS 1.2 con TLS_FALLBACK_SCSV, fuera (inappropriate_fallback)"
  else ko "[tls] TLS 1.1 / fallback: $(grep -iE 'alert|error' <<< "$o" | head -1) | $(grep -iE 'alert|error' <<< "$o2" | head -1)"; fi
  # (e) curl del anfitrión
  if curl -V 2> /dev/null | grep -q "OpenSSL/3\.[5-9]"; then
    o=$(timeout 15 curl -sS --cacert "$L/ca.pem" --resolve prueba.hispa:$PS:127.0.0.1 --curves X25519MLKEM768 https://prueba.hispa:$PS/ 2>&1); sleep 0.3
    o2=$(timeout 15 curl -sS --cacert "$L/ca.pem" --resolve prueba.hispa:$PS:127.0.0.1 --tls-max 1.2 https://prueba.hispa:$PS/ 2>&1); sleep 0.3
    if grep -q "^Hispa-64 MTLS: TLSv1.3 X25519MLKEM768 TLS_AES_128_GCM_SHA256 ALPN=http/1.1" <<< "$o" && grep -q "^Hispa-64 MTLS: TLSv1.2 " <<< "$o2"; then
      ok "[tls] curl $(curl -V | head -1 | cut -d' ' -f2) (OpenSSL) contra el servidor de Hispa: con --curves X25519MLKEM768, «$o»; con --tls-max 1.2, TLS 1.2"
    else ko "[tls] curl: «$o» «$o2»"; fi
  fi
  # datos grandes con s_client (3 MB de eco) y entre los de Hispa (8 MB por suite, KeyUpdate cada MB)
  ( cat "$L/p3m"; sleep 4 ) | timeout 40 $SC:$PS -CAfile "$L/ca.pem" -groups X25519MLKEM768 -quiet -no_ign_eof -nocommands > "$L/sc.bin" 2> /dev/null; sleep 0.5
  h=$(sha256sum "$L/sc.bin" | cut -d' ' -f1)
  if [ "$h" = "$P3" ] && grep -q "conexión acabada bien (3000000 octetos de eco, sha256 $P3" "$L/srv.txt"; then
    ok "[tls] 3 MB de openssl s_client al servidor de Hispa y de vuelta (el eco): el mismo sha256 a los dos lados"
  else ko "[tls] 3 MB con s_client: ${h:0:16} | $(grep 'acabada' "$L/srv.txt" | tail -1)"; fi
  r=""
  for s in aes128 aes256 chacha; do r="$r$(timeout 120 "$MT" cliente 127.0.0.1 $PS -N prueba.hispa -c "$L/ca.pem" -s $s -b 8000000 -u 2>&1 | tail -1)|"; done
  if [ "$(grep -o 'eco de 8000000 octetos: bien (7 KeyUpdate del otro)' <<< "$r" | wc -l)" = 3 ]; then
    ok "[tls] el cliente y el servidor de Hispa: 8 MB de eco con cada suite (AES-128-GCM, AES-256-GCM, ChaCha20-Poly1305) y un KeyUpdate pedido cada MB (7 de vuelta)"
  else ko "[tls] 8 MB entre los de Hispa: $r"; fi
  kill -- -"$MP" 2> /dev/null

  # ---- en QEMU ----
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR MTLS; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy ssh ssh-keygen; do command -v $h > /dev/null || falta="$falta $h"; done
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[tls QEMU] falta:$falta $([ -f "$T/HISPA64.BIN" ] || echo HISPA64.BIN)"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  Q=$L/q; mkdir -p "$Q/c/.hispa/servicios" "$Q/c/.ssh" "$Q/c/tls"
  D=$Q/disco.img; truncate -s 160M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
  ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C prueba
  cp "$Q/k.pub" "$Q/c/.ssh/authorized_keys"
  cp "$L/srv.pem" "$L/srv.key" "$L/ca.pem" "$Q/c/tls/"
  printf 'descripcion=TLS 1.3 poscuántico (la prueba: MTLS)\norden=MTLS servidor 4433 /casa/tls/srv.pem /casa/tls/srv.key -12 -a http/1.1\nusuario=web\n' > "$Q/c/.hispa/servicios/tls.servicio"
  (cd "$Q/c" && mcopy -s -i "$Q/casa.part" .hispa .ssh tls ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  P22=$((20000 + RANDOM % 20000)); P44=$((P22 + 1)); PH=$((P22 + 2))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR MTLS; do MODS="$MODS,$T/prog/$p"; done
  # shellcheck disable=SC2086
  lanza "$Q/qemu.txt" timeout 600 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco" -display none -serial file:"$Q/serie.txt" \
    -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P44-:4433
  QP=$PG
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
  shq() { timeout 120 ssh $SO -i "$Q/k" root@127.0.0.1 "$@" 2>> "$Q/ssh-err.txt"; }
  hayq() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
  esperq() { local k; for k in $(seq 1 $(($2 * 2))); do hayq "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  if esperq "\[sshd\] sshd: escuchando en el puerto 22" 150 && esperq "\[tls\] MTLS: escuchando en el puerto 4433" 30; then
    ok "[tls QEMU] Hispa-64 con «servidor»: el servicio «tls» (MTLS servidor, usuario web) escucha en el 4433"
  else ko "[tls QEMU] no llega a MTLS escuchando: $(serie "$Q/serie.txt" | grep -E 'tls|sshd|MAL' | tail -5 | paste -sd '|' | cut -c1-500)"; fi
  # el cortafuegos de serie no deja llegar al 4433 hasta abrirlo con SEGURIDAD
  o0=$(echo x | timeout 15 $SC:$P44 -CAfile "$L/ca.pem" -groups X25519MLKEM768 2>&1 | grep -c "^Negotiated")
  oa=$(shq SEGURIDAD pon cf_abrir=4433/tcp:todos)
  o=$( (echo hola-desde-el-anfitrion; sleep 2) | timeout 20 $SC:$P44 -servername prueba.hispa -CAfile "$L/ca.pem" -verify_hostname prueba.hispa -groups X25519MLKEM768 2>&1)
  if [ "$o0" = 0 ] && grep -q "guardado y aplicado" <<< "$oa" && grep -q "^Negotiated TLS1.3 group: X25519MLKEM768$" <<< "$o" && grep -q "Verification: OK" <<< "$o" && grep -q "^hola-desde-el-anfitrion" <<< "$o"; then
    ok "[tls QEMU] openssl s_client del anfitrión contra Hispa-64 (por el reenvío de QEMU; el 4433 abierto con «SEGURIDAD pon cf_abrir=4433/tcp:todos»; antes, cerrado): «Negotiated TLS1.3 group: X25519MLKEM768», el certificado bien y el eco"
  else ko "[tls QEMU] s_client contra Hispa-64: antes $o0 | «$oa» | $(grep -E 'Negotiated|Verif|error|alert' <<< "$o" | head -3 | paste -sd '|')"; fi
  o=$(echo x | timeout 20 $SC:$P44 -CAfile "$L/ca.pem" -groups X25519:X25519MLKEM768 2>&1); o2=$(echo x | timeout 20 $SC:$P44 -CAfile "$L/ca.pem" -tls1_2 2>&1)
  if grep -q "^Negotiated TLS1.3 group: X25519MLKEM768$" <<< "$o" && grep -q "Cipher is ECDHE-ECDSA-AES128-GCM-SHA256" <<< "$o2"; then
    ok "[tls QEMU] y con HelloRetryRequest (sale el híbrido) y con TLS 1.2"
  else ko "[tls QEMU] HRR / TLS 1.2: $(grep -E 'Negotiated|Cipher is' <<< "$o$o2" | paste -sd '|')"; fi
  o=$(timeout 180 "$MT" cliente 127.0.0.1 $P44 -N prueba.hispa -c "$L/ca.pem" -b 4000000 -u 2>&1)
  if grep -q "^MTLS: cliente: TLS 1.3, grupo X25519MLKEM768" <<< "$o" && grep -q "^MTLS: eco de 4000000 octetos: bien (3 KeyUpdate del otro)" <<< "$o"; then
    ok "[tls QEMU] 4 MB de eco con Hispa-64 de servidor (el híbrido; un KeyUpdate pedido cada MB y el suyo de vuelta)"
  else ko "[tls QEMU] 4 MB de eco: $(paste -sd '|' <<< "$o" | cut -c1-300)"; fi
  # Hispa-64 de cliente contra un openssl s_server del anfitrión (10.0.2.2)
  ssrv $PH "$Q/sv.txt" -tls1_3 -groups X25519MLKEM768 -cert "$L/srv.pem" -key "$L/srv.key" -www
  o=$(shq "MTLS cliente 10.0.2.2 $PH -N prueba.hispa -c /casa/tls/ca.pem -H"); kill -- -"$SG" 2> /dev/null
  lanza "$Q/sv2.txt" sh -c "(sleep 3; cat '$L/p3m'; sleep 10) | openssl s_server -accept $PH -naccept 1 -tls1_3 -cert '$L/srv.pem' -key '$L/srv.key' -quiet"; SG=$PG; sleep 0.8
  o2=$(shq "MTLS cliente 10.0.2.2 $PH -N prueba.hispa -c /casa/tls/ca.pem -r 3000000 -u"); kill -- -"$SG" 2> /dev/null
  if grep -q "^MTLS: cliente: TLS 1.3, grupo X25519MLKEM768," <<< "$o" && grep -q "^Shared groups: X25519MLKEM768$" <<< "$o" \
     && grep -q "^MTLS: recibidos 3000000 octetos, sha256 $P3 (1 KeyUpdate del otro)" <<< "$o2"; then
    ok "[tls QEMU] Hispa-64 de cliente (MTLS) contra openssl s_server del anfitrión que solo deja el híbrido: X25519MLKEM768, el certificado comprobado con la hora de Hispa-64, y 3 MB con el mismo sha256"
  else ko "[tls QEMU] Hispa-64 de cliente: $(grep -E '^MTLS|Shared' <<< "$o$o2" | head -4 | paste -sd '|' | cut -c1-400) $(tail -2 "$Q/ssh-err.txt" | paste -sd ' ')"; fi
  shq SERVICIO apagar > /dev/null
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  v=$(serie "$Q/serie.txt")
  if grep -qE "MAL:|\*\*\* Hispa-64 se ha parado" <<< "$v"; then ko "[tls QEMU] algo raro en la consola: $(grep -E 'MAL:|\*\*\* Hispa-64 se ha parado' <<< "$v" | head -3 | paste -sd '|')"; fi
  fi
  fi
  para_grupos
fi

if [[ " $PARTES " == *" datos "* ]]; then
  QD=$W/datos; mkdir -p "$QD"
  MP=${MARIADB_PAQ:-$R/build/mariadb/paquete/prog}
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for p in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO MARIADB.CNF MARIADB-SISTEMA.SQL errmsg.sys mariadb.servicio; do [ -f "$MP/$p" ] || falta="$falta $p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy mtype ssh ssh-keygen fsck.fat; do command -v $h > /dev/null || falta="$falta $h"; done
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[datos] falta:$falta $([ -f "$T/HISPA64.BIN" ] || echo HISPA64.BIN) (el paquete: castel/nucleo64/paquetes/mariadb/receta.sh)"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  D=$QD/disco.img; truncate -s 640M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 8 -R 32832 -n CASA -C "$QD/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$QD/casa.part" > /dev/null
  ssh-keygen -q -t ed25519 -N '' -f "$QD/k" -C prueba
  mkdir -p "$QD/c/.hispa/servicios" "$QD/c/.ssh" "$QD/c/prueba"
  cp "$QD/k.pub" "$QD/c/.ssh/authorized_keys"
  cp "$MP/mariadb.servicio" "$QD/c/.hispa/servicios/mariadb.servicio"
  printf 'descripcion=Entrar por SSH\norden=SSHD --servicio --por-minuto 500\nnecesita=cortafuegos\nreinicio=siempre\nmatar=proceso\n' > "$QD/c/.hispa/servicios/sshd.servicio"
  printf 'arranque=no\norden=HORAD --servicio\nusuario=hora\n' > "$QD/c/.hispa/servicios/hora.servicio"
  # lo que se le da al cliente (por SSH: «MARIADB ... -e "source ARCHIVO"»), en UTF-8
  cat > "$QD/c/prueba/crea.sql" <<'SQL'
CREATE DATABASE prueba CHARACTER SET utf8mb4 COLLATE utf8mb4_uca1400_ai_ci;
USE prueba;
CREATE TABLE gente (id INT PRIMARY KEY AUTO_INCREMENT, nombre VARCHAR(100) NOT NULL, ciudad VARCHAR(60)) ENGINE=InnoDB;
INSERT INTO gente (nombre, ciudad) VALUES ('Íñigo Muñoz', 'Logroño'), ('Begoña Ibáñez', 'Cádiz'), ('José María Peña', 'Ourense'), ('Ñandú Güemes', 'Ávila €');
CREATE TABLE muchas (id INT PRIMARY KEY AUTO_INCREMENT, n INT NOT NULL, t VARCHAR(400) NOT NULL) ENGINE=InnoDB;
DELIMITER //
CREATE PROCEDURE llena(IN cuantas INT)
BEGIN
  DECLARE i INT DEFAULT 0;
  WHILE i < cuantas DO
    INSERT INTO muchas (n, t) VALUES (i, REPEAT('añadido ñ ', 30));
    SET i = i + 1;
  END WHILE;
END//
DELIMITER ;
SQL
  cat > "$QD/c/prueba/lee.sql" <<'SQL'
SELECT CONCAT(id, '|', nombre, '|', ciudad, '|', HEX(nombre)) FROM prueba.gente ORDER BY id;
SQL
  cat > "$QD/c/prueba/vars.sql" <<'SQL'
SELECT CONCAT_WS('|', @@version, @@character_set_server, @@collation_server, @@lower_case_table_names, @@bind_address, @@port, @@innodb_buffer_pool_size, @@default_storage_engine, (SELECT ENGINE FROM information_schema.TABLES WHERE TABLE_SCHEMA='prueba' AND TABLE_NAME='gente'), (SELECT GROUP_CONCAT(ENGINE ORDER BY ENGINE) FROM information_schema.ENGINES WHERE SUPPORT IN ('YES','DEFAULT')));
SQL
  printf 'CALL prueba.llena(100000);\n' > "$QD/c/prueba/llena.sql"
  printf 'SELECT COUNT(*) FROM prueba.muchas;\n' > "$QD/c/prueba/cuenta.sql"
  printf 'CHECK TABLE prueba.muchas, prueba.gente;\nSELECT CONCAT(COUNT(*), "|", COALESCE(MAX(id), 0), "|", COUNT(DISTINCT n)) FROM prueba.muchas;\n' > "$QD/c/prueba/comprueba.sql"
  (cd "$QD/c" && mcopy -s -i "$QD/casa.part" .hispa .ssh prueba ::/)
  dd if="$QD/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  P22=$((20000 + RANDOM % 20000))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do MODS="$MODS,$T/prog/$p"; done
  for p in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO MARIADB.CNF MARIADB-SISTEMA.SQL errmsg.sys; do MODS="$MODS,$MP/$p"; done
  [ -f "$T/prog/ld-musl-x86_64.so.1" ] && MODS="$MODS,$T/prog/ld-musl-x86_64.so.1"
  # shellcheck disable=SC2086
  lanza "$QD/qemu.txt" timeout 1500 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco" -display none -serial file:"$QD/serie.txt" \
    -monitor unix:"$QD/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw,cache=unsafe -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P22-:22
  QP=$PG
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$QD/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
  dsh() { timeout 120 ssh $SO -i "$QD/k" root@127.0.0.1 "$@" 2>> "$QD/ssh-err.txt"; }
  CL="MARIADB --defaults-extra-file=/casa/.servicios/mariadb/root.cnf --default-character-set=utf8mb4 -h 127.0.0.1 -P 3306"
  sql() { dsh "$CL -N -B -e \"source /casa/prueba/$1\""; }     # (SSHD no tiene «<»: source del cliente)
  dhay() { serie "$QD/serie.txt" | grep -qE -- "$1"; }
  dcuenta() { serie "$QD/serie.txt" | grep -cE -- "$1"; }
  desp() { local k; for k in $(seq 1 $(($2 * 2))); do dhay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  despn() { local k; for k in $(seq 1 $(($3 * 2))); do [ "$(dcuenta "$1")" -ge "$2" ] && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  LISTO="\[mariadb\] .*ready for connections"
  t0=$(date +%s)
  if desp "«sshd» arranca" 120 && desp "$LISTO" 300; then
    ok "[datos] MariaDB arranca con SERVICIO: la primera vez crea la base del sistema (MARIADB-SERVICIO) y queda escuchando en 127.0.0.1:3306 ($(( $(date +%s) - t0 )) s desde QEMU)"
  else ko "[datos] MariaDB no arranca: $(serie "$QD/serie.txt" | grep -E '\[mariadb\]|«mariadb»|ENOSYS|aún no tiene|Hispa-64 se ha parado' | tail -12 | paste -sd '|' | cut -c1-1500)"; fi
  if dhay "\[mariadb\] mariadb-servicio: la base del sistema, creada; la cuenta «root», con su contraseña en /casa/.servicios/mariadb/root.cnf"; then
    ok "[datos] la base del sistema, creada la primera vez (en datos.nuevo y renombrada), con la contraseña de root al azar en root.cnf"
  else ko "[datos] la primera vez: $(serie "$QD/serie.txt" | grep 'mariadb-servicio' | head -4 | paste -sd '|')"; fi
  st=$(dsh SERVICIO estado mariadb)
  if grep -q "Estado:      en marcha" <<< "$st"; then ok "[datos] «SERVICIO estado mariadb»: en marcha"; else ko "[datos] SERVICIO estado mariadb: $(paste -sd '|' <<< "$st" | cut -c1-300)"; fi
  o=$(dsh "$CL -e \"source /casa/prueba/crea.sql\""); c=$?
  l=$(sql lee.sql)
  esperado="1|Íñigo Muñoz|Logroño|$(printf 'Íñigo Muñoz' | od -An -tx1 | tr -d ' \n' | tr a-f A-F)
2|Begoña Ibáñez|Cádiz|$(printf 'Begoña Ibáñez' | od -An -tx1 | tr -d ' \n' | tr a-f A-F)
3|José María Peña|Ourense|$(printf 'José María Peña' | od -An -tx1 | tr -d ' \n' | tr a-f A-F)
4|Ñandú Güemes|Ávila €|$(printf 'Ñandú Güemes' | od -An -tx1 | tr -d ' \n' | tr a-f A-F)"
  if [ $c = 0 ] && [ "$l" = "$esperado" ]; then
    ok "[datos] una base y una tabla InnoDB con eñes y acentos (utf8mb4), por el cliente MARIADB: se inserta y se lee igual, y guardado en UTF-8 («$(sed -n 1p <<< "$l" | cut -d'|' -f2-3)»)"
  else ko "[datos] crear y leer: $c «$o» | «$(paste -sd '#' <<< "$l" | cut -c1-500)» | $(tail -2 "$QD/ssh-err.txt" | paste -sd ' ')"; fi
  v=$(sql vars.sql)
  IFS='|' read -r vver vcs vcol vlc vbind vport vbp veng vtab vengs <<< "$v"
  if [ "$vcs" = utf8mb4 ] && [ "$vlc" = 1 ] && [ "$vbind" = 127.0.0.1 ] && [ "$vport" = 3306 ] && [ "$vtab" = InnoDB ] && [ "$veng" = InnoDB ] \
     && ! grep -qiE "rocksdb|spider|connect|mroonga|performance_schema|federated|archive|blackhole" <<< "$vengs"; then
    ok "[datos] MariaDB $vver: utf8mb4 ($vcol), lower_case_table_names=1 (la casa es FAT32), 127.0.0.1:3306, buffer pool $((vbp / 1048576)) MB; los motores: $vengs"
  else ko "[datos] las variables: «$v»"; fi
  # parar limpio y volver a arrancar: los datos siguen
  dsh SERVICIO para mariadb > /dev/null
  if desp "«mariadb» parado" 90 && desp "\[mariadb\] .*Shutdown complete" 5 && ! dhay "«mariadb» no se ha parado en"; then
    ok "[datos] «SERVICIO para mariadb»: con SIGTERM, «Shutdown complete», sin SIGKILL"
  else ko "[datos] parar: $(serie "$QD/serie.txt" | grep -E '\[mariadb\]|«mariadb»' | tail -5 | paste -sd '|' | cut -c1-600)"; fi
  dsh SERVICIO arranca mariadb > /dev/null
  if despn "$LISTO" 2 120 && [ "$(sql lee.sql)" = "$esperado" ] && ! dhay "\[mariadb\] .*crash recovery"; then
    ok "[datos] arrancada otra vez: los datos siguen (las 4 filas, iguales), sin recuperación (se paró bien)"
  else ko "[datos] tras arrancar otra vez: «$(sql lee.sql | paste -sd '#' | cut -c1-300)» | $(serie "$QD/serie.txt" | grep -E '\[mariadb\]' | tail -4 | paste -sd '|' | cut -c1-500)"; fi
  # SIGKILL a mitad de escrituras: InnoDB se recupera
  lanza "$QD/llena.txt" timeout 400 ssh $SO -i "$QD/k" root@127.0.0.1 "$CL -e \"source /casa/prueba/llena.sql\""
  LP=$PG
  n1=0
  for _ in $(seq 1 120); do n1=$(sql cuenta.sql); [ "${n1:-0}" -ge 300 ] 2> /dev/null && break; sleep 0.5; done
  sleep 1
  n2=$(sql cuenta.sql)
  m=$(dsh MSERV mata mariadb)
  sleep 1
  kill -- -"$LP" 2> /dev/null
  if [ "${n2:-0}" -ge 300 ] 2> /dev/null && grep -q "^mata: SIGKILL" <<< "$m" && despn "$LISTO" 3 240; then
    c=$(sql comprueba.sql)
    n3=$(tail -1 <<< "$c" | cut -d'|' -f1)
    if [ "$(grep -c "check.*status.*OK" <<< "$c")" = 2 ] && [ "${n3:-0}" -ge "$n2" ] && [ "$(sql lee.sql)" = "$esperado" ] \
       && dhay "\[mariadb\] .*(crash recovery|Starting final batch to recover|redo log from)" && dhay "«mariadb» .*(señal 9|SIGKILL|matado)"; then
      ok "[datos] SIGKILL a MariaDB a mitad de escrituras (llevaba $n2 filas confirmadas, una por transacción): el gestor lo vuelve a arrancar, InnoDB se recupera del redo; $n3 filas (ninguna confirmada perdida), CHECK TABLE bien y la tabla de las eñes igual"
    else ko "[datos] tras el SIGKILL: antes $n2, después «$n3» | $(paste -sd '#' <<< "$c" | cut -c1-300) | $(serie "$QD/serie.txt" | grep -E '\[mariadb\].*(recover|InnoDB)|«mariadb»' | tail -6 | paste -sd '|' | cut -c1-700)"; fi
  else ko "[datos] el SIGKILL: filas $n1/$n2 «$m» | $(cat "$QD/llena.txt" | head -3 | paste -sd ' ') | $(serie "$QD/serie.txt" | grep -E '\[mariadb\]|«mariadb»' | tail -6 | paste -sd '|' | cut -c1-700)"; fi
  # MARIADB-DUMP
  dsh "MARIADB-DUMP --defaults-extra-file=/casa/.servicios/mariadb/root.cnf --default-character-set=utf8mb4 -h 127.0.0.1 --skip-dump-date prueba gente" > "$QD/volcado.sql"
  if grep -q "^CREATE TABLE \`gente\`" "$QD/volcado.sql" && grep -q "'Begoña Ibáñez','Cádiz'" "$QD/volcado.sql" && grep -q "^-- Dump completed" "$QD/volcado.sql"; then
    ok "[datos] MARIADB-DUMP saca la tabla (con sus eñes): $(wc -c < "$QD/volcado.sql") octetos"
  else ko "[datos] MARIADB-DUMP: $(head -c 300 "$QD/volcado.sql" | paste -sd ' ')"; fi
  # apagar: MariaDB se para bien antes de cerrar la casa
  dsh SERVICIO apagar > /dev/null
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  v=$(serie "$QD/serie.txt")
  dd if="$D" of="$QD/casa2.part" bs=512 skip="$i" count=$((f - i + 1)) status=none
  if [ "$(grep -c '\[mariadb\] .*Shutdown complete' <<< "$v")" -ge 2 ] && grep -q "^Casa: cerrada bien" <<< "$v" && ! kill -0 "$QP" 2> /dev/null \
     && fsck.fat -n "$QD/casa2.part" > "$QD/fsck.txt" 2>&1 && mdir -i "$QD/casa2.part" ::/.servicios/mariadb/datos/prueba > /dev/null 2>&1; then
    ok "[datos] «SERVICIO apagar»: MariaDB se para bien («Shutdown complete»), la casa se cierra bien y fsck.fat no se queja ($(mdu -s -i "$QD/casa2.part" ::/.servicios/mariadb/datos 2> /dev/null | awk '{print $NF}' | head -1) bloques en datos/)"
  else ko "[datos] apagar: $(grep -E '\[mariadb\].*Shutdown|^Casa|^Servidor' <<< "$v" | tail -4 | paste -sd '|' | cut -c1-400) | $(tail -3 "$QD/fsck.txt" | paste -sd ' ')"; fi
  if grep -qE "MAL:|\*\*\* Hispa-64 se ha parado" <<< "$v"; then ko "[datos] algo raro en la consola: $(grep -E 'MAL:|\*\*\* Hispa-64 se ha parado' <<< "$v" | head -3 | paste -sd '|')"; fi
  u=$(grep -E "^El programa MARIADB.*aún no tiene" <<< "$v" | sed 's/.*la llamada al sistema \([0-9]*\).*/\1/' | sort -un | paste -sd ' ')
  if [ -z "$u" ]; then ok "[datos] MariaDB no pide ninguna llamada al sistema que Hispa-64 no tenga"
  else ko "[datos] MariaDB pide llamadas al sistema que Hispa-64 no tiene: $u"; fi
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
  # [fase 1] con el paquete de MariaDB (y PHP): PHP habla con MariaDB en la misma máquina
  MPQ=${MARIADB_PAQ:-$R/build/mariadb/paquete/prog}; HAYDB=0
  [ $HAYPHP = 1 ] && [ -f "$MPQ/MARIADBD" ] && [ -f "$MPQ/mariadb.servicio" ] && HAYDB=1
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  D=$Q/disco.img; if [ $HAYDB = 1 ]; then truncate -s 640M "$D"; else truncate -s 256M "$D"; fi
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
  if [ $HAYDB = 1 ]; then
    cp "$MPQ/mariadb.servicio" "$C/.hispa/servicios/"
    mkdir -p "$C/prueba"
    printf "CREATE USER IF NOT EXISTS 'prueba'@'127.0.0.1' IDENTIFIED BY 'prueba';\n" > "$C/prueba/usuario.sql"
  fi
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
  (cd "$C" && mcopy -s -i "$Q/casa.part" .hispa .ssh .servicios $([ $HAYDB = 1 ] && echo prueba) ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  P22=$((20000 + RANDOM % 20000)); P80=$((P22 + 1)); P443=$((P22 + 2))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR; do MODS="$MODS,$T/prog/$p"; done
  for p in "$BP"/nginx/prog/*; do MODS="$MODS,$p"; done
  [ $HAYPHP = 1 ] && for p in "$BP"/php/prog/*; do MODS="$MODS,$p"; done
  [ $HAYDB = 1 ] && for p in MARIADBD MARIADB MARIADB-SERVICIO MARIADB.CNF MARIADB-SISTEMA.SQL errmsg.sys; do MODS="$MODS,$MPQ/$p"; done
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
    if [ $HAYDB = 1 ]; then
      # PHP habla con MariaDB (127.0.0.1:3306): mysqli y PDO
      for _ in $(seq 1 300); do serie "$Q/serie.txt" | grep -qE "\[mariadb\] .*ready for connections" && break; kill -0 "$QP" 2> /dev/null || break; sleep 1; done
      sh_ "MARIADB --defaults-extra-file=/casa/.servicios/mariadb/root.cnf -h 127.0.0.1 -P 3306 -e \"source /casa/prueba/usuario.sql\"" > "$Q/db-usuario.txt" 2>&1
      h=$(timeout 30 curl -s --cacert "$Q/ca.pem" $RS "https://prueba.hispa:$P443/hola-mariadb.php" 2> /dev/null)
      if grep -q "^mysqli: 1+1=2 (" <<< "$h" && grep -q "^PDO: 1+1=2$" <<< "$h"; then
        ok "[pila] PHP habla con MariaDB (los dos servicios en la misma máquina, por 127.0.0.1:3306): «$(head -1 <<< "$h")», «PDO: 1+1=2»"
      else ko "[pila] PHP con MariaDB: «$(head -c 300 <<< "$h" | paste -sd '|')» | $(head -c 200 "$Q/db-usuario.txt")"; fi
    fi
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

# ---------------------------------------------------------------------------
# [fase 2] el Panel Hispa (docs/64/PANEL.md): en el anfitrión (pruebas_panel.sh) y en QEMU
if [[ " $PARTES " == *" panel "* ]]; then
  PA=$SRV/panel/pruebas
  if [ -z "${PANEL_SOLO_QEMU:-}" ]; then
  bash "$PA/pruebas_panel.sh" "$W/panel-anf" > "$W/panel-anf.txt" 2>&1
  grep -E "^  (bien|MAL)" "$W/panel-anf.txt" | sed 's/^  \(bien\|MAL\):  */  \1: [panel, anfitrión] /'
  BIEN=$((BIEN + $(grep -c "^  bien" "$W/panel-anf.txt"))); MAL=$((MAL + $(grep -c "^  MAL" "$W/panel-anf.txt")))
  grep -q "^panel-anfitrion: " "$W/panel-anf.txt" || ko "[panel, anfitrión] no acaba: $(tail -3 "$W/panel-anf.txt" | paste -sd ' ')"
  fi
  Q=$W/qp; mkdir -p "$Q"
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR PANEL; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy ssh ssh-keygen gcc; do command -v $h > /dev/null || falta="$falta $h"; done
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[panel, QEMU] falta:$falta"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  D=$Q/disco.img; truncate -s 160M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
  ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C prueba
  U=$N64/programas/usuarios
  gcc -O2 -I"$U" -I"$R/terceros/monocypher" -o "$Q/haz_phc" "$PA/haz_phc.c" "$U/cuentas.c" "$R/terceros/monocypher/monocypher.c" 2> /dev/null
  CL='Clave-ñ€9x'
  mkdir -p "$Q/c/.hispa/servicios" "$Q/c/.ssh"
  cp "$Q/k.pub" "$Q/c/.ssh/authorized_keys"
  { echo "anamaria:1000:1:Ana María:$("$Q/haz_phc" "$CL")"; echo "pepe:1001:0:Pepe:$("$Q/haz_phc" "$CL")"; } > "$Q/c/.hispa/usuarios"
  printf 'cf_abrir=8091/tcp:todos,8443/tcp:todos\n' > "$Q/c/.hispa/seguridad.txt"
  printf 'descripcion=El eco de la prueba\norden=MSERV eco 30 eco\nusuario=web\n' > "$Q/c/.hispa/servicios/eco.servicio"
  # el código de alta del 2FA, como lo deja «ADMIN PANEL alta anamaria» en la
  # consola (con cuentas, root no entra por SSH a pedirlo): BLAKE2b-256 de sal y código
  mkdir -p "$Q/c/.hispa/panel"
  CODIGO_ALTA=$(python3 -I -c "
import hashlib, os, secrets, time, sys
A = 'abcdefghjkmnpqrstuvwxyz23456789'
c = ''.join(secrets.choice(A) for _ in range(10)); sal = os.urandom(8)
h = hashlib.blake2b(sal + c.encode(), digest_size=32).hexdigest()
open(sys.argv[1], 'w').write('alta:anamaria:%d:%s\$%s\n' % (int(time.time()) + 900, sal.hex(), h))
print(c[:5] + '-' + c[5:])" "$Q/c/.hispa/panel/2fa.txt")
  for s in panel-ayudante cron; do cp "$SRV/panel/servicios/$s.servicio" "$Q/c/.hispa/servicios/"; done
  # (PANELD, también directo en el puerto 8091: aquí no hay nginx)
  sed 's|^orden=PANEL --servicio$|orden=PANEL --servicio --directo 0.0.0.0:8091|' "$SRV/panel/servicios/panel.servicio" > "$Q/c/.hispa/servicios/panel.servicio"
  (cd "$Q/c" && mcopy -s -i "$Q/casa.part" .hispa .ssh ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  P22=$((20000 + RANDOM % 20000)); PX=$((P22 + 1))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR PANEL; do MODS="$MODS,$T/prog/$p"; done
  [ -f "$T/prog/ld-musl-x86_64.so.1" ] && MODS="$MODS,$T/prog/ld-musl-x86_64.so.1"
  # shellcheck disable=SC2086
  lanza "$Q/qemu.txt" timeout 900 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco" -display none -serial file:"$Q/serie.txt" \
    -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$PX-:8091
  QP=$PG
  hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
  esperas() { local k; for k in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  if esperas "\[panel-ayudante\] el ayudante del panel, en /casa/.servicios/panel/ayudante.sock \(solo para el uid 150\)" 120 \
     && esperas "\[panel\] el panel, en 127.0.0.1:8090 \(uid 150" 60 && esperas "\[panel\] \[!\] --directo: también en 0.0.0.0:8091" 10 && esperas "«cron» arranca" 30; then
    ok "[panel, QEMU] con SERVICIO: el ayudante (uid 0; su socket en la carpeta del panel, solo para el uid 150), PANELD como «panel» (uid 150; 127.0.0.1:8090 y, para la prueba, directo en 8091) y CRON"
  else ko "[panel, QEMU] no arranca: $(serie "$Q/serie.txt" | grep -aE 'panel|cron' | tail -6 | paste -sd '|' | cut -c1-600)"; fi
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
  # shellcheck disable=SC2086
  PANEL_CODIGO_ALTA=$CODIGO_ALTA timeout 600 python3 -I "$PA/prueba_panel.py" qemu "http://127.0.0.1:$PX" "$Q" "" timeout 60 ssh $SO -i "$Q/k" root@127.0.0.1 > "$Q/py.txt" 2>&1
  grep -E "^  (bien|MAL)" "$Q/py.txt" | sed 's/^  \(bien\|MAL\):  */  \1: [panel, QEMU] /'
  BIEN=$((BIEN + $(grep -c "^  bien" "$Q/py.txt"))); MAL=$((MAL + $(grep -c "^  MAL" "$Q/py.txt")))
  grep -q "^panel: " "$Q/py.txt" || ko "[panel, QEMU] la prueba no acaba: $(tail -4 "$Q/py.txt" | paste -sd ' ' | cut -c1-500)"
  if hay "\[panel-ayudante\] anamaria \(desde 10\.0\.2\.2\): entra \(sesión [0-9a-f]{8}\)" && hay "\[panel-ayudante\] 10\.0\.2\.2: 5 intentos fallidos en 10 minutos: vetada 600 s" \
     && ! serie "$Q/serie.txt" | grep -qF "$CL"; then
    ok "[panel, QEMU] el registro del ayudante: quién entra y desde dónde, y el veto; ninguna contraseña"
  else ko "[panel, QEMU] el registro del ayudante: $(serie "$Q/serie.txt" | grep -a 'panel-ayudante' | tail -4 | paste -sd '|' | cut -c1-500)"; fi
  # apagar (por el monitor: 10.0.2.2 está vetada y ni SSH entra)
  python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall(b'system_powerdown\n'); time.sleep(0.5)" "$Q/mon.sock" 2> /dev/null
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  v=$(serie "$Q/serie.txt")
  if grep -q "^Casa: cerrada bien" <<< "$v" && grep -q "\[panel-ayudante\] el ayudante acaba" <<< "$v" && ! grep -qE "MAL:|\*\*\* Hispa-64 se ha parado" <<< "$v"; then
    ok "[panel, QEMU] al apagar: el panel y su ayudante acaban bien; la casa, cerrada bien"
  else ko "[panel, QEMU] al apagar: $(grep -E '^Casa|panel|se ha parado|MAL:' <<< "$v" | tail -4 | paste -sd '|' | cut -c1-400)"; fi
  fi
  para_grupos
fi
# ---------------------------------------------------------------------------
# [fase 3] la edición Hispa-Servidor (docs/64/SERVIDOR.md, apartado 16): la
# ISO (imagen.sh EDICION=servidor, con NUCLEO_DE=T y CLAVE_PQ_PENDIENTE=1),
# por UEFI y por BIOS en la entrada de servidor (el menú del CD), INSTALAR a
# un NVMe, el arranque instalado en servidor, la primera entrada guiada entera
# con el teclado español (cuenta, 2FA con el código calculado aquí, llave
# pegada, dominio prueba.hispa, nginx y php), y después SSH con la llave,
# nginx sirviendo la web, el Panel por nginx con 2FA, y que no se pregunta otra vez
if [[ " $PARTES " == *" edicion "* ]]; then
  Q=$W/ed; mkdir -p "$Q"
  OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd; OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
  falta=""
  for h in qemu-system-x86_64 grub-mkrescue xorriso sgdisk mkfs.fat mcopy mtype mdir ssh ssh-keygen curl openssl python3; do command -v $h > /dev/null || falta="$falta $h"; done
  [ -f $OVMF_C ] || falta="$falta OVMF"
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[edición] falta:$falta $([ -f "$T/HISPA64.BIN" ] || echo HISPA64.BIN)"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  # Las máquinas con OVMF, con el irqchip partido (el APIC local en KVM; el
  # PIC, el IOAPIC y el PIT, en QEMU). Con todo en KVM, en el PC de las
  # pruebas (KVM anidado: WSL2 sobre Hyper-V), OVMF se queda casi siempre
  # (5 de cada 6 veces) ANTES de arrancar del CD, esperando una interrupción
  # que no le llega: no dice «BdsDxe: loading», el menú de GRUB no cuenta, y
  # con una sola tecla (hasta Mayús) sigue todo como si nada. No es de la ISO
  # ni de Hispa-64 (pasa antes de GRUB, con cualquier CD por SATA, IDE o USB;
  # ni la memoria, ni -smp, ni el teclado, ni el vídeo lo cambian). Con el
  # irqchip partido, 22 arranques de 22 (docs/64/SERVIDOR.md, 16.5).
  MAQ="-machine q35"; [ -n "$KV" ] && MAQ="-machine q35,kernel-irqchip=split"
  SQ() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
  hayq() { SQ "$1" | grep -qE -- "$2"; }
  esperaq() { local k; for k in $(seq 1 $(($3 * 2))); do hayq "$1" "$2" && return 0; [ -n "${QPQ:-}" ] && ! kill -0 "$QPQ" 2> /dev/null && return 1; sleep 0.5; done; return 1; }
  cuentaq() { SQ "$1" | grep -cE -- "$2"; }
  # espera a que «TEXTO» salga N veces
  esperan() { local k; for k in $(seq 1 $(($4 * 2))); do [ "$(cuentaq "$1" "$2")" -ge "$3" ] && return 0; [ -n "${QPQ:-}" ] && ! kill -0 "$QPQ" 2> /dev/null && return 1; sleep 0.5; done; return 1; }
  tecla() { local t; for t in "$@"; do python3 -I "$N64/programas/teclas.py" "$MQ" "$t{intro}" > /dev/null 2>&1; sleep 0.7; done; }
  monq() { python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall((sys.argv[2] + '\n').encode()); time.sleep(0.5)" "$MQ" "$1" 2> /dev/null; }
  acabaq() { local k; for k in $(seq 1 $(($1 * 2))); do kill -0 "$QPQ" 2> /dev/null || return 0; sleep 0.5; done; return 1; }
  # 1. la ISO
  rm -rf "$Q/img"
  t0=$(date +%s)
  NUCLEO_DE=$T EDICION=servidor CLAVE_PQ_PENDIENTE=1 bash "$N64/imagen.sh" "$Q/img" > "$Q/img.txt" 2>&1; c=$?
  ISO=$Q/img/hispa64-servidor.iso
  G=$Q/img/grub.cfg
  # lo que lleva la unidad: los módulos del grub.cfg (sin el .xz: GRUB los
  # abre) y lo que va dentro de HISPA64.PAQ (los de menos de 1 MB, juntos:
  # INSTALAR, ENTRAR... no salen sueltos en el grub.cfg)
  un=$( { grep -oE 'module2 /boot/prog/[^ ]+ [^ ]+' "$G" 2> /dev/null | awk '{print $3}'
          for f in "$Q/img/prog/HISPA64.PAQ.xz" "$Q/img/prog/HISPA64.PAQ"; do
            [ -f "$f" ] || continue
            case "$f" in *.xz) xz -dc "$f" > "$Q/paq.bin" ;; *) cp "$f" "$Q/paq.bin" ;; esac
            python3 -I "$N64/paquete.py" --lista "$Q/paq.bin"; break
          done; } | sort -u)
  rm -f "$Q/paq.bin"
  enun() { grep -qxF -- "$1" <<< "$un"; }
  pq=$(grep -E '^[a-z0-9_-]+\.H64P$' <<< "$un" | paste -sd ' ')
  pe1=$(grep -m1 'multiboot2 /boot/HISPA64.BIN' "$G" 2> /dev/null | awk '{print $3, $4}')
  # (lo que no se cumple, con su nombre: así el fallo dice cuál es)
  fi1=""
  [ $c = 0 ] || fi1="$fi1; imagen.sh acaba con $c"
  [ -s "$ISO" ] || fi1="$fi1; sin hispa64-servidor.iso"
  [ -s "$Q/img/hispa64-servidor.img" ] || fi1="$fi1; sin hispa64-servidor.img"
  [ ! -e "$Q/img/hispa64.vdi" ] && [ ! -e "$Q/img/hispa64-servidor.vdi" ] || fi1="$fi1; con el disco de VirtualBox (sin VDI=1)"
  [ "$pe1" = "servidor rapido" ] || fi1="$fi1; la primera entrada del menú es «$pe1»"
  grep -q 'menuentry "Hispa-Servidor: el escritorio (opcional' "$G" 2> /dev/null || fi1="$fi1; sin la entrada del escritorio"
  for f in PANEL INSTALAR ENTRAR SERVICIO SSHD ACTUALIZAR EDICION.TXT PAQUETES.TXT HISPA64.INS panel.servicio panel-ayudante.servicio cron.servicio nginx.H64P php.H64P acme.H64P; do
    enun $f || fi1="$fi1; falta $f en la unidad"; done
  for f in PLUMA CUENTAS NAVEGADOR JUEGOS MHOLA; do enun $f && fi1="$fi1; sobra $f en la unidad"; done
  # (lo decidido el 07/12: sin la clave ML-DSA-65, solo de pruebas, con el
  # aviso grande por la salida de errores y el archivo que lo dice)
  [ -f "$Q/img/SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT" ] && grep -q "IMAGEN SOLO DE PRUEBAS (CLAVE_PQ_PENDIENTE=1)" "$Q/img.txt" || fi1="$fi1; sin el aviso de imagen solo de pruebas"
  if [ -z "$fi1" ]; then
    ok "[edición] la ISO de Hispa-Servidor ($(( $(stat -c %s "$ISO") / 1048576 )) MB, BIOS y UEFI; en $(( $(date +%s) - t0 )) s): la primera entrada del menú, «servidor rapido»; el escritorio, aparte; en la unidad ($(wc -l <<< "$un") archivos), PANEL, INSTALAR, ENTRAR, SERVICIO, SSHD y ACTUALIZAR sí, la oficina y lo de prueba no; los paquetes de la pila ($pq) con PAQUETES.TXT; solo de pruebas (CLAVE_PQ_PENDIENTE=1: el aviso grande y SOLO-PRUEBAS-SIN-CLAVE-PQ.TXT)"
  else ko "[edición] la ISO: ${fi1#; } | «$pe1», «$pq»"; fi
  if [ -s "$ISO" ]; then
  # 2. por UEFI, sin discos: la entrada de servidor y el menú del CD
  MQ=$Q/mon1.sock; rm -f "$Q/s1.txt" "$MQ"; cp $OVMF_V "$Q/vars1.fd"
  # shellcheck disable=SC2086
  lanza "$Q/q1.txt" timeout 600 qemu-system-x86_64 $KV $MAQ -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$Q/vars1.fd" \
    -cdrom "$ISO" -m 2048 -smp 2 -display none -serial file:"$Q/s1.txt" -monitor unix:"$MQ",server,nowait -nic none
  QPQ=$PG
  if esperaq "$Q/s1.txt" "ha arrancado del CD \(o de la memoria USB\) de instalación" 180 && hayq "$Q/s1.txt" "^Línea de órdenes: servidor rapido" \
     && hayq "$Q/s1.txt" "^Cargador: GRUB .*con UEFI de 64 bits"; then
    tecla 2
    if esperaq "$Q/s1.txt" "ENTRAR: apagar" 20 && acabaq 120; then
      ok "[edición] el CD por UEFI (OVMF): por omisión, «servidor rapido»; sin consola, el menú del CD (instalar, apagar, reiniciar); «2» apaga"
    else ko "[edición] el CD por UEFI: «2» no apaga: $(SQ "$Q/s1.txt" | tail -3 | paste -sd '|' | cut -c1-300)"; fi
  else ko "[edición] el CD por UEFI: $(hayq "$Q/s1.txt" "BdsDxe: (loading|starting)" || echo "OVMF no llega a arrancar del CD (ni «BdsDxe: loading»); ")$(SQ "$Q/s1.txt" | grep -aE '^Cargador|^Línea|CD|MAL|parado' | tail -5 | paste -sd '|' | cut -c1-500)"; fi
  kill -- -"$QPQ" 2> /dev/null; QPQ=""
  # 3. por la BIOS, con un NVMe vacío: INSTALAR desde el menú del CD
  NV=$Q/nvme.img; rm -f "$NV"; truncate -s 3G "$NV"
  MQ=$Q/mon2.sock; rm -f "$Q/s2.txt" "$MQ"
  # shellcheck disable=SC2086
  lanza "$Q/q2.txt" timeout 1200 qemu-system-x86_64 $KV -machine q35 -cdrom "$ISO" -m 2048 -smp 2 -display none -serial file:"$Q/s2.txt" \
    -monitor unix:"$MQ",server,nowait -drive file="$NV",if=none,id=n0,format=raw -device nvme,drive=n0,serial=disco -nic none -boot d
  QPQ=$PG
  bios=0
  if esperaq "$Q/s2.txt" "ha arrancado del CD \(o de la memoria USB\) de instalación" 300 && hayq "$Q/s2.txt" "^Línea de órdenes: servidor rapido" && hayq "$Q/s2.txt" "^Cargador: GRUB .*con la BIOS"; then
    bios=1
    tecla 1
    esperaq "$Q/s2.txt" "^INSTALAR: elegir: ¿En qué disco" 60 && sleep 1 && tecla 1 \
      && esperaq "$Q/s2.txt" "^INSTALAR: elegir: ¿Qué se hace" 30 && sleep 1 && tecla 1 \
      && esperaq "$Q/s2.txt" "^INSTALAR: pregunta: Para seguir" 30 && sleep 1 && tecla BORRAR \
      && esperaq "$Q/s2.txt" "^INSTALAR: espera: Pulse Intro para acabar" 900 && sleep 1 && tecla "" \
      && esperan "$Q/s2.txt" "ha arrancado del CD \(o de la memoria USB\) de instalación" 2 30 && tecla 2 && acabaq 120
  fi
  kill -- -"$QPQ" 2> /dev/null; QPQ=""
  v2=$(SQ "$Q/s2.txt")
  [ $bios = 1 ] && ok "[edición] el CD por la BIOS (SeaBIOS, -cdrom): por omisión, «servidor rapido», y el menú del CD"
  [ $bios = 1 ] || ko "[edición] el CD por la BIOS: $(grep -aE '^Cargador|^Línea|CD|MAL|parado' <<< "$v2" | tail -4 | paste -sd '|' | cut -c1-400)"
  # lo instalado: las particiones, el grub.cfg, los paquetes del CD y los servicios
  read -r si sf <<< "$(sgdisk -i 3 "$NV" 2> /dev/null | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  if [ -n "$si" ]; then dd if="$NV" of="$Q/sis.part" bs=512 skip="$si" count=$((sf - si + 1)) status=none; fi
  gi=$(mtype -i "$Q/sis.part" ::boot/grub/grub.cfg 2> /dev/null | tr -d '\r')
  pcd=$(mdir -b -i "$Q/sis.part" ::paquetes-cd 2> /dev/null | xargs -n1 basename 2> /dev/null | sort | paste -sd ' ')
  spa=$(mtype -i "$Q/sis.part" ::servicios/panel.servicio 2> /dev/null | tr -d '\r')
  e1=$(grep -m1 'multiboot2 /boot/\$ranura/HISPA64.BIN' <<< "$gi" | awk '{print $3, $4}')
  if grep -q "^INSTALAR: edición servidor: [0-9]* paquetes en /nvme0p3/paquetes-cd" <<< "$v2" && grep -q "^INSTALAR: instalado en nvme0: .*edición servidor" <<< "$v2" \
     && [ "$e1" = "servidor rapido" ] && grep -q 'menuentry "Hispa-Servidor: el escritorio (opcional)"' <<< "$gi" && grep -q 'nginx.H64P' <<< "$pcd" \
     && grep -q '^arranque=no$' <<< "$spa" && ! grep -q '^INSTALAR: pregunta: ¿Cómo se llama' <<< "$v2"; then
    ok "[edición] INSTALAR desde el menú del CD (por la BIOS) a un NVMe vacío: el grub.cfg arranca por omisión en «servidor rapido» (el escritorio, aparte); los paquetes en /sistema/paquetes-cd ($pcd); los .servicio del Panel con arranque=no; sin preguntar el primer usuario"
  else ko "[edición] INSTALAR: «$e1» «$pcd» | $(grep -aE '^INSTALAR: (MAL|edición|instalado|la edición)' <<< "$v2" | tail -4 | paste -sd '|' | cut -c1-500)"; fi
  # (lo que dicen los servicios, también por la consola: en local.cfg, lo de este equipo)
  printf 'set local_args="servicios=eco"\n' > "$Q/local.cfg"
  if [ -s "$Q/sis.part" ]; then mcopy -o -i "$Q/sis.part" "$Q/local.cfg" ::boot/grub/local.cfg && dd if="$Q/sis.part" of="$NV" bs=512 seek="$si" conv=notrunc status=none; fi
  # 4. el arranque instalado (por UEFI): la primera entrada guiada
  ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C 'prueba@hispa' <<< y > /dev/null 2>&1
  CL='Cla\ve-ñ@9x'
  P22=$((20000 + RANDOM % 20000)); P80=$((P22 + 1)); P84=$((P22 + 2))
  MQ=$Q/mon3.sock; rm -f "$Q/s3.txt" "$MQ"; cp $OVMF_V "$Q/vars3.fd"
  # shellcheck disable=SC2086
  lanza "$Q/q3.txt" timeout 2400 qemu-system-x86_64 $KV $MAQ -drive if=pflash,format=raw,readonly=on,file=$OVMF_C -drive if=pflash,format=raw,file="$Q/vars3.fd" \
    -m 2048 -smp 2 -display none -serial file:"$Q/s3.txt" -monitor unix:"$MQ",server,nowait -rtc base=utc \
    -drive file="$NV",if=none,id=n0,format=raw -device nvme,drive=n0,serial=disco \
    -netdev user,id=r0,restrict=on,hostfwd=tcp:127.0.0.1:$P22-:22,hostfwd=tcp:127.0.0.1:$P80-:80,hostfwd=tcp:127.0.0.1:$P84-:8443 \
    -device e1000,netdev=r0 -object filter-dump,id=v0,netdev=r0,file="$Q/red.pcap"
  # (restrict=on: la máquina no sale a Internet, ni al anfitrión: la prueba no
  # depende de la red de fuera, y lo de Let's Encrypt de panel.prueba.hispa se
  # queda en el intento, sin llegar a sus servidores; filter-dump: lo que
  # manda por la red, para ver el nombre del equipo en el DHCP)
  QPQ=$PG
  if esperaq "$Q/s3.txt" "Bienvenido a Hispa-Servidor" 300 && hayq "$Q/s3.txt" "^Línea de órdenes: servidor rapido sistema=[0-9A-F]+ ranura=A"; then
    ok "[edición] el arranque instalado (por UEFI, del NVMe): «servidor rapido sistema=… ranura=A»; la consola empieza la primera entrada guiada (Paso 1 de 7: la cuenta)"
  else ko "[edición] el arranque instalado: $(SQ "$Q/s3.txt" | grep -aE '^Cargador|^Línea|Sistema:|Bienvenido|MAL|parado' | tail -5 | paste -sd '|' | cut -c1-500)"; fi
  SEC=""; guia=0
  if esperaq "$Q/s3.txt" "Nombre \(por ejemplo" 30; then
    tecla "Ana María" "$CL" "$CL"
    esperaq "$Q/s3.txt" "O escriba a mano este secreto: " 120
    SEC=$(SQ "$Q/s3.txt" | grep -a "O escriba a mano este secreto: " | tail -1 | sed 's/.*secreto: //' | tr -d ' ')
    if [ ${#SEC} = 32 ] && esperaq "$Q/s3.txt" "3\. Escriba el código de 6 cifras" 10; then
      tecla 123456
      esperaq "$Q/s3.txt" "Ese código no vale" 20
      tecla "$(python3 -I "$AQUI/prueba_edicion.py" totp "$SEC")"
      esperaq "$Q/s3.txt" "Pulse Intro cuando los tenga apuntados" 30 && tecla "" \
        && esperaq "$Q/s3.txt" "Paso 3 de 7" 20 && esperaq "$Q/s3.txt" "Escriba 1, 2 o 3: " 10 && tecla 1 \
        && esperaq "$Q/s3.txt" "Pegue la llave" 10 && tecla "$(cat "$Q/k.pub")" \
        && esperaq "$Q/s3.txt" "Llave guardada" 30 && esperaq "$Q/s3.txt" "¿Añadir otra llave\?" 10 && tecla "" \
        && esperaq "$Q/s3.txt" "¿Solo con llave\?" 10 && tecla "" \
        && esperaq "$Q/s3.txt" "Paso 4 de 7" 10 && esperaq "$Q/s3.txt" "Nombre del equipo" 10 && tecla "Servidor-Prueba" \
        && esperaq "$Q/s3.txt" "Dominio de la web" 10 && tecla "prueba.hispa" \
        && esperaq "$Q/s3.txt" "¿El Panel en panel.prueba.hispa, con Let's Encrypt\?" 10 && tecla "s" \
        && esperaq "$Q/s3.txt" "Paso 5 de 7" 20 && esperaq "$Q/s3.txt" "  nginx [^,]*, el servidor web" 20 && tecla "" \
        && esperaq "$Q/s3.txt" "  php [^,]*, PHP para las webs" 10 && tecla "" \
        && { esperaq "$Q/s3.txt" "  mariadb [^,]*, la base de datos" 10 && tecla "" || true; } \
        && esperaq "$Q/s3.txt" "Paso 6 de 7" 900 && esperaq "$Q/s3.txt" "Escriba 1 o 2 \[1\]" 10 && tecla "" \
        && esperaq "$Q/s3.txt" "¿Lo hago\?" 20 && tecla "" \
        && esperaq "$Q/s3.txt" "Pulse Intro para reiniciar" 120 && guia=1
    fi
  fi
  # (antes de reiniciar: el nombre del equipo ya es el nuevo, con sethostname;
  # por SSH, con la llave recién pegada)
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -p $P22"
  shq() { timeout 120 ssh $SO -i "$Q/k" anamaria@127.0.0.1 "$@" 2>> "$Q/ssh-err.txt"; }
  hn0=""
  if [ $guia = 1 ]; then
    hn0=$(shq "mostrar /etc/hostname" | tr -d '\r')
    tecla ""
    if ! esperaq "$Q/s3.txt" "^Reiniciando\.\.\." 20; then guia=0; fi
  fi
  v3=$(SQ "$Q/s3.txt")
  if [ $guia = 1 ] && grep -q "^ENTRAR: la primera cuenta, «anamaria» (administrador), creada" <<< "$v3" && grep -q "Ese código no vale" <<< "$v3" \
     && grep -q "El código vale: 2FA dado de alta" <<< "$v3" && [ "$(grep -cE "Instalando (nginx|php|acme)\.\.\. " <<< "$v3")" = 3 ] && ! grep -q "no se ha podido" <<< "$v3" \
     && ! grep -q "No se puede reiniciar" <<< "$v3" && ! grep -qE "servicios: «(nginx|php-fpm)» (ha acabado|FALLIDO)" <<< "$v3" && grep -q "acme va con nginx" <<< "$v3" && grep -q "La web de prueba.hispa: Web «prueba.hispa» creada" <<< "$v3" \
     && grep -q "El Panel, solo por Tailscale: hecho" <<< "$v3" && grep -q "Todo se puede cambiar después" <<< "$v3" && ! grep -q "Instalando mariadb" <<< "$v3" \
     && grep -q "El equipo se llama «servidor-prueba»" <<< "$v3" && grep -q "El certificado de panel.prueba.hispa (Let's Encrypt): se pide solo" <<< "$v3" \
     && grep -q "Compare su huella (SHA-256) con la de «ADMIN PANEL huella»" <<< "$v3"; then
    ok "[edición] la primera entrada guiada, entera, con el teclado español: la cuenta («Ana María», contraseña con ñ, \\ y @), el 2FA (un código malo, no; el calculado aquí del secreto, sí; los códigos de recuperación), la llave pegada (la de ssh-keygen, comentario con @), solo con llave, «Servidor-Prueba» y prueba.hispa, el Panel también en panel.prueba.hispa con Let's Encrypt, nginx y php (acme con nginx; mariadb, no), el Panel solo por Tailscale, el resumen y la huella (ADMIN PANEL huella)"
  else ko "[edición] la primera entrada guiada: secreto «${#SEC}» | $(grep -aE 'Paso|Instalando|vale|Web|Panel|MAL|ENTRAR' <<< "$v3" | tail -8 | paste -sd '|' | cut -c1-700)"; fi
  # 5. tras el reinicio: SSH con la llave, la web, el Panel con 2FA; y no pregunta otra vez
  if [ $guia = 1 ] && esperan "$Q/s3.txt" "^Línea de órdenes: servidor rapido sistema=" 2 300; then
    st=""
    for _ in $(seq 1 60); do
      st=$(shq SERVICIO)
      grep -q "^nginx  *en marcha" <<< "$st" && grep -q "^php-fpm  *en marcha" <<< "$st" && grep -q "^panel  *en marcha" <<< "$st" && hayq "$Q/s3.txt" "pendiente: nginx delante del panel: bien" && break
      sleep 7     # (SSHD no atiende más de 10 conexiones por minuto de la misma IP)
    done
    if grep -q "^nginx  *en marcha" <<< "$st" && grep -q "^php-fpm  *en marcha" <<< "$st" && grep -q "^panel  *en marcha" <<< "$st" && grep -q "^panel-ayudante  *en marcha" <<< "$st" \
       && grep -q "^cron  *en marcha" <<< "$st" && grep -q "^sshd  *en marcha" <<< "$st"; then
      ok "[edición] tras reiniciar: SSH como «anamaria» con la llave pegada; SERVICIO (sin ser administrador: el estado, por el socket de mirar): nginx, php-fpm (de los paquetes del CD), panel, panel-ayudante y cron (activados por la primera entrada) y sshd, en marcha"
    else ko "[edición] tras reiniciar, SSH y los servicios: $(paste -sd '|' <<< "$st" | cut -c1-500) | $(tail -2 "$Q/ssh-err.txt" | paste -sd ' ')"; fi
    # SEGURIDAD: lo guardado (/casa/.hispa) solo lo lee uid 0; sin ADMIN dice lo
    # que ve (SSHD en marcha) y que lo demás es con ADMIN, sin inventarse nada
    sg=$(shq "ADMIN SEGURIDAD" <<< "$CL"); sg1=$(shq SEGURIDAD)
    if grep -q "puerto 22, .*solo con llave" <<< "$sg" && grep -q "Entrar por SSH: \[OK\] sí" <<< "$sg" && grep -q "sin ser administrador" <<< "$sg1" \
       && grep -q "Entrar por SSH: \[OK\] sí" <<< "$sg1" && ! grep -q "con contraseña" <<< "$sg1"; then
      ok "[edición] SSH solo con llave (ADMIN SEGURIDAD: «$(grep -m1 'solo con llave' <<< "$sg" | sed 's/^ *//')»); SEGURIDAD sin ser administrador dice lo que ve (SSHD en marcha) y no lo de por omisión"
    else ko "[edición] SSH solo con llave: $(grep -iE 'ssh|puerto' <<< "$sg" | head -3 | paste -sd '|') | sin ADMIN: $(grep -iE 'ssh|puerto|Seguridad' <<< "$sg1" | head -3 | paste -sd '|' | cut -c1-300)"; fi
    # el nombre del equipo: el núcleo lo toma de /casa/.hispa/equipo.txt al
    # montar la casa (aquí, tras reiniciar); antes, con sethostname desde la guía
    hn=$(shq "mostrar /etc/hostname" | tr -d '\r'); hs=$(shq "mostrar /etc/hosts" | tr -d '\r')
    if [ "$hn0" = "servidor-prueba" ] && [ "$hn" = "servidor-prueba" ] && grep -qE "^127\.0\.0\.1[[:space:]]+localhost servidor-prueba\.localdomain$" <<< "$hs" && grep -qE "^10\.0\.2\.15[[:space:]]+servidor-prueba$" <<< "$hs" \
       && hayq "$Q/s3.txt" "^Equipo: se llama «servidor-prueba» \(de /casa/\.hispa/equipo\.txt\)" \
       && [ "$(python3 -I "$AQUI/prueba_edicion.py" dhcp "$Q/red.pcap")" = "hispa-64 servidor-prueba" ]; then
      ok "[edición] el nombre del equipo, en el núcleo: «servidor-prueba» con sethostname desde la guía y, tras reiniciar, de /casa/.hispa/equipo.txt (/etc/hostname, /etc/hosts); en el DHCP (la opción 12): «hispa-64» antes de la guía y «servidor-prueba» después"
    else ko "[edición] el nombre del equipo: /etc/hostname «$hn0» antes de reiniciar y «$hn» después | $(paste -sd '|' <<< "$hs" | cut -c1-200) | $(SQ "$Q/s3.txt" | grep -a '^Equipo:' | paste -sd '|' | cut -c1-300) | DHCP: $(python3 -I "$AQUI/prueba_edicion.py" dhcp "$Q/red.pcap" 2>&1 | tail -1)"; fi
    w=$(curl -s -m 20 -H 'Host: prueba.hispa' "http://127.0.0.1:$P80/")
    if grep -q "<h1>prueba.hispa</h1>" <<< "$w" && grep -q "La web funciona" <<< "$w"; then
      ok "[edición] nginx sirve la web del dominio (Host: prueba.hispa, por el puerto 80 abierto a Internet): «La web funciona»"
    else ko "[edición] la web de prueba.hispa: «$(head -c 300 <<< "$w")»"; fi
    if hayq "$Q/s3.txt" "pendiente: nginx delante del panel: bien" && ! timeout 15 openssl s_client -connect 127.0.0.1:$P84 -brief < /dev/null > "$Q/tls0.txt" 2>&1; then
      ok "[edición] el Panel, solo por Tailscale: el ayudante ha puesto nginx delante al arrancar (pendiente.txt), pero desde fuera del túnel el puerto 8443 ni contesta"
    else ko "[edición] el Panel solo por Tailscale: $(SQ "$Q/s3.txt" | grep -a 'pendiente' | tail -2 | paste -sd '|' | cut -c1-300) | $(head -3 "$Q/tls0.txt" | paste -sd ' ')"; fi
    o=$(shq "ADMIN PANEL desde todos" <<< "$CL")
    if grep -q "abierto desde cualquier sitio" <<< "$o"; then
      ok "[edición] «ADMIN PANEL desde todos» (por SSH, con la contraseña): «$(grep -m1 'abierto desde' <<< "$o" | sed 's/^ *//')»"
      python3 -I "$AQUI/prueba_edicion.py" panel "https://127.0.0.1:$P84" "$SEC" "$CL" > "$Q/py.txt" 2>&1
      grep -E "^  (bien|MAL)" "$Q/py.txt" | sed 's/^  \(bien\|MAL\):  */  \1: [edición] /'
      BIEN=$((BIEN + $(grep -c "^  bien" "$Q/py.txt"))); MAL=$((MAL + $(grep -c "^  MAL" "$Q/py.txt")))
      grep -q "^edicion-panel: " "$Q/py.txt" || ko "[edición] la prueba del Panel no acaba: $(tail -3 "$Q/py.txt" | paste -sd ' ' | cut -c1-400)"
      # la huella: la de «ADMIN PANEL huella» (la consola) es la del certificado que enseña nginx en el 8443
      hu=$(shq "ADMIN PANEL huella" <<< "$CL" | grep -oE '([0-9A-F]{2}:){31}[0-9A-F]{2}' | head -1)
      hc=$(timeout 20 openssl s_client -connect 127.0.0.1:$P84 < /dev/null 2> /dev/null | openssl x509 -noout -fingerprint -sha256 2> /dev/null | sed 's/.*=//')
      if [ -n "$hu" ] && [ "$hu" = "$hc" ]; then ok "[edición] «ADMIN PANEL huella» da la huella SHA-256 del certificado propio del Panel, la misma que enseña nginx en el 8443 (${hu:0:23}…)"
      else ko "[edición] la huella: la consola «$hu», el certificado «$hc»"; fi
    else ko "[edición] ADMIN PANEL desde todos: «$(paste -sd '|' <<< "$o" | cut -c1-300)»"; fi
    # panel.prueba.hispa con Let's Encrypt: lo dejó pendiente la guía; el
    # ayudante lo intenta al minuto de arrancar (acme.sh, como «web»); sin
    # salida a Internet no sale, y sigue pendiente (y el Panel, con el propio)
    le=0
    esperaq "$Q/s3.txt" "pendiente: el certificado de panel\.prueba\.hispa \(Let's Encrypt\), intento 1: bien" 150 \
       && esperaq "$Q/s3.txt" "panel\.prueba\.hispa: el certificado no se ha podido pedir" 300 && le=1
    # en la consola: se entra, sin la guía
    n0=$(cuentaq "$Q/s3.txt" "PANEL --primera")
    if esperaq "$Q/s3.txt" "Usuario: " 30; then sleep 1; tecla anamaria "$CL"; fi
    if esperan "$Q/s3.txt" "^ENTRAR: entra «anamaria» \(uid 1000, administrador\)" 1 60 && sleep 3 && [ "$(cuentaq "$Q/s3.txt" "PANEL --primera")" = "$n0" ] \
       && [ "$(cuentaq "$Q/s3.txt" "Bienvenido a Hispa-Servidor")" = 1 ]; then
      ok "[edición] al volver a arrancar no pregunta otra vez: en la consola se entra como «anamaria» sin la guía (la marca, /casa/.hispa/primera-entrada.txt)"
    else ko "[edición] al volver a arrancar: $(SQ "$Q/s3.txt" | grep -aE 'ENTRAR|primera|Bienvenido' | tail -4 | paste -sd '|' | cut -c1-400)"; fi
  else ko "[edición] no vuelve a arrancar tras la primera entrada: $(SQ "$Q/s3.txt" | grep -aE '^Línea|Reinici|MAL|parado' | tail -4 | paste -sd '|')"; fi
  monq system_powerdown; acabaq 180 || kill -- -"$QPQ" 2> /dev/null
  QPQ=""
  read -r ci cf2 <<< "$(sgdisk -i 4 "$NV" 2> /dev/null | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  if [ -n "$ci" ]; then dd if="$NV" of="$Q/casa.part" bs=512 skip="$ci" count=$((cf2 - ci + 1)) status=none; fi
  # (lo pendiente, de la casa ya cerrada: /casa/.hispa solo la lee uid 0)
  pt=$(mtype -i "$Q/casa.part" ::.hispa/panel/pendiente.txt 2> /dev/null | tr -d '\r')
  if [ "${le:-0}" = 1 ] && grep -q '^panel_dominio=prueba.hispa$' <<< "$pt" && ! grep -q '^panel_nginx=' <<< "$pt"; then
    ok "[edición] panel.prueba.hispa con Let's Encrypt: el ayudante lo pide solo al minuto de arrancar (acme.sh, tarea del Panel); sin red de fuera no sale: sigue pendiente (pendiente.txt: solo panel_dominio; nginx delante del Panel, ya hecho) y el Panel, con su certificado propio"
  elif [ $guia = 1 ]; then ko "[edición] panel.DOMINIO con Let's Encrypt: pendiente.txt «$(paste -sd '|' <<< "$pt")» | $(SQ "$Q/s3.txt" | grep -aE 'pendiente: el cert|certificado no se ha' | tail -3 | paste -sd '|' | cut -c1-500)"; fi
  mq=$(mtype -i "$Q/casa.part" ::.hispa/primera-entrada.txt 2> /dev/null | tr -d '\r')
  if grep -q "^cuenta=anamaria$" <<< "$mq" && grep -q "^dominio=prueba.hispa$" <<< "$mq" && grep -q "^equipo=servidor-prueba$" <<< "$mq" && grep -q "^panel=tunel$" <<< "$mq" \
     && grep -q "^panel_dominio=panel.prueba.hispa$" <<< "$mq" && [ "$(mtype -i "$Q/casa.part" ::.hispa/equipo.txt 2> /dev/null | tr -d '\r' | grep -c '^nombre=servidor-prueba$')" = 1 ] \
     && grep -q "^ssh=solo-llave$" <<< "$mq" && fsck.fat -n "$Q/casa.part" > "$Q/fsck.txt" 2>&1; then
    ok "[edición] la marca en la casa ($(grep '^paquetes=' <<< "$mq")); fsck.fat de la casa, sin quejas"
  else ko "[edición] la marca: «$(paste -sd '|' <<< "$mq")» | $(tail -2 "$Q/fsck.txt" | paste -sd ' ')"; fi
  if grep -qE "MAL:|\*\*\* Hispa-64 se ha parado" <<< "$(SQ "$Q/s3.txt")"; then ko "[edición] algo raro en la consola: $(SQ "$Q/s3.txt" | grep -aE 'MAL:|se ha parado' | head -3 | paste -sd '|' | cut -c1-300)"; fi
  fi
  fi
  para_grupos
fi
# ---------------------------------------------------------------------------
# [fase 2, 2.ª vuelta] el Panel Hispa con la pila de verdad: detrás de nginx
# (panel-nginx: TLS 1.3 poscuántico en 8443) y con MariaDB (crear, copia,
# borrar y restaurar)
if [[ " $PARTES " == *" panel-pila "* ]]; then
  PA=$SRV/panel/pruebas
  Q=$W/qpp; mkdir -p "$Q"
  BP=$R/build/paquetes; MPQ=${MARIADB_PAQ:-$R/build/mariadb/paquete/prog}
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR PANEL; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for p in nginx/prog/NGINX nginx/prog/nginx.conf acme/prog/OPENSSL; do [ -f "$BP/$p" ] || falta="$falta $p"; done
  for p in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO mariadb.servicio; do [ -f "$MPQ/$p" ] || falta="$falta mariadb/$p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy openssl gcc; do command -v $h > /dev/null || falta="$falta $h"; done
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[panel-pila] falta:$falta"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  D=$Q/disco.img; truncate -s 640M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
  U=$N64/programas/usuarios
  gcc -O2 -I"$U" -I"$R/terceros/monocypher" -o "$Q/haz_phc" "$PA/haz_phc.c" "$U/cuentas.c" "$R/terceros/monocypher/monocypher.c" 2> /dev/null
  CL='Clave-ñ€9x'
  C=$Q/c; mkdir -p "$C/.hispa/servicios" "$C/.hispa/panel"
  echo "anamaria:1000:1:Ana María:$("$Q/haz_phc" "$CL")" > "$C/.hispa/usuarios"
  printf 'cf_abrir=8091/tcp:todos\n' > "$C/.hispa/seguridad.txt"
  CODIGO_ALTA=$(python3 -I -c "
import hashlib, os, secrets, time, sys
A = 'abcdefghjkmnpqrstuvwxyz23456789'
c = ''.join(secrets.choice(A) for _ in range(10)); sal = os.urandom(8)
h = hashlib.blake2b(sal + c.encode(), digest_size=32).hexdigest()
open(sys.argv[1], 'w').write('alta:anamaria:%d:%s\$%s\n' % (int(time.time()) + 900, sal.hex(), h))
print(c[:5] + '-' + c[5:])" "$C/.hispa/panel/2fa.txt")
  cp "$BP/nginx/paq/servicios/nginx.servicio" "$MPQ/mariadb.servicio" "$C/.hispa/servicios/"
  for s in panel-ayudante cron; do cp "$SRV/panel/servicios/$s.servicio" "$C/.hispa/servicios/"; done
  sed 's|^orden=PANEL --servicio$|orden=PANEL --servicio --directo 0.0.0.0:8091|' "$SRV/panel/servicios/panel.servicio" > "$C/.hispa/servicios/panel.servicio"
  (cd "$C" && mcopy -s -i "$Q/casa.part" .hispa ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  PX=$((20000 + RANDOM % 20000)); PS=$((PX + 1))
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SEGURIDAD ORDENES ENTRAR PANEL; do MODS="$MODS,$T/prog/$p"; done
  for p in "$BP"/nginx/prog/* "$BP/acme/prog/OPENSSL"; do MODS="$MODS,$p"; done
  for p in MARIADBD MARIADB MARIADB-DUMP MARIADB-SERVICIO MARIADB.CNF MARIADB-SISTEMA.SQL errmsg.sys; do MODS="$MODS,$MPQ/$p"; done
  # shellcheck disable=SC2086
  lanza "$Q/qemu.txt" timeout 1500 qemu-system-x86_64 $KV -smp 2 -m 1536 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco" -display none -serial file:"$Q/serie.txt" \
    -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$PX-:8091,hostfwd=tcp:127.0.0.1:$PS-:8443
  QP=$PG
  hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
  esperas() { local k; for k in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  if esperas "\[panel\] el panel, en 127.0.0.1:8090" 120 && esperas "\[nginx\] .*start worker process [0-9]" 60; then
    ok "[panel-pila] arrancan el panel, su ayudante, nginx y MariaDB (paquetes de verdad)"
  else ko "[panel-pila] no arranca: $(serie "$Q/serie.txt" | grep -aE 'panel|nginx|mariadb' | tail -6 | paste -sd '|' | cut -c1-600)"; fi
  timeout 1200 python3 -I "$PA/prueba_panel_pila.py" "http://127.0.0.1:$PX" "https://127.0.0.1:$PS" "$CODIGO_ALTA" "$Q/huella.txt" > "$Q/py.txt" 2>&1
  grep -E "^  (bien|MAL)" "$Q/py.txt" | sed 's/^  \(bien\|MAL\):  */  \1: [panel-pila] /'
  BIEN=$((BIEN + $(grep -c "^  bien" "$Q/py.txt"))); MAL=$((MAL + $(grep -c "^  MAL" "$Q/py.txt")))
  grep -q "^panel-pila: " "$Q/py.txt" || ko "[panel-pila] la prueba no acaba: $(tail -4 "$Q/py.txt" | paste -sd ' ' | cut -c1-500)"
  echo Q | timeout 20 openssl s_client -connect 127.0.0.1:$PS -servername panel.hispa > "$Q/s13.txt" 2>&1
  g=$(grep -o "Negotiated TLS1.3 group: [A-Za-z0-9]*" "$Q/s13.txt")
  hu=$(openssl x509 -noout -fingerprint -sha256 < "$Q/s13.txt" 2> /dev/null | cut -d= -f2)
  if [ -n "$hu" ] && [ "$hu" = "$(cat "$Q/huella.txt" 2> /dev/null)" ]; then
    ok "[panel-pila] la huella SHA-256 que da el panel es la del certificado que sirve nginx (openssl x509 -fingerprint -sha256)"
  else ko "[panel-pila] la huella: «$hu» y el panel «$(cat "$Q/huella.txt" 2> /dev/null)»"; fi
  if hay "\[panel-ayudante\] el certificado del panel: huella SHA-256 ([0-9A-F]{2}:){31}[0-9A-F]{2}"; then ok "[panel-pila] la huella, también en la consola (el registro del ayudante)"
  else ko "[panel-pila] la huella no sale en la consola"; fi
  if [ "$g" = "Negotiated TLS1.3 group: X25519MLKEM768" ] && grep -q "subject=CN *= *Panel Hispa" "$Q/s13.txt"; then
    ok "[panel-pila] openssl s_client $(openssl version | cut -d' ' -f2) al 8443: «$g» (poscuántico), con el certificado propio del panel (CN=Panel Hispa)"
  else ko "[panel-pila] TLS del 8443: «$g» | $(grep -E 'subject|Protocol|error|alert' "$Q/s13.txt" | head -3 | paste -sd '|')"; fi
  python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall(b'system_powerdown\n'); time.sleep(0.5)" "$Q/mon.sock" 2> /dev/null
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  if serie "$Q/serie.txt" | grep -q "^Casa: cerrada bien" && ! serie "$Q/serie.txt" | grep -qF "$CL"; then ok "[panel-pila] al apagar, la casa cerrada bien; ninguna contraseña en la consola"
  else ko "[panel-pila] al apagar: $(serie "$Q/serie.txt" | grep -E '^Casa|MAL' | tail -3 | paste -sd '|')"; fi
  fi
  para_grupos
fi
# ---------------------------------------------------------------------------
# [fase 2, 2.ª vuelta] SFTP: SFTPD (el subsistema de SSHD) con el sftp de
# OpenSSH del anfitrión; y una copia del panel mandada por SFTP (SSH -s) al
# sshd de OpenSSH del anfitrión
if [[ " $PARTES " == *" panel-sftp "* ]]; then
  Q=$W/qps; mkdir -p "$Q"
  falta=""
  for p in SERVICIO HORAD MSERV SSHD SSH SFTPD SEGURIDAD ORDENES ENTRAR PANEL; do [ -f "$T/prog/$p" ] || falta="$falta $p"; done
  for h in qemu-system-x86_64 sgdisk mkfs.fat mcopy ssh ssh-keygen sftp; do command -v $h > /dev/null || falta="$falta $h"; done
  SFS=""; for x in /usr/lib/openssh/sftp-server /usr/libexec/openssh/sftp-server /usr/lib/ssh/sftp-server; do [ -x "$x" ] && SFS=$x && break; done
  [ -x /usr/sbin/sshd ] && [ -n "$SFS" ] || falta="$falta sshd/sftp-server"
  if [ -n "$falta" ] || [ ! -f "$T/HISPA64.BIN" ]; then
    ko "[panel-sftp] falta:$falta"
  else
  KV=""; [ -w /dev/kvm ] && KV="-enable-kvm -cpu host"
  D=$Q/disco.img; truncate -s 160M "$D"
  sgdisk -n 1:2048:0 -t 1:0700 -c 1:CASA "$D" > /dev/null
  read -r i f <<< "$(sgdisk -i 1 "$D" | awk '/First sector/ {a=$3} /Last sector/ {b=$3} END {print a, b}')"
  mkfs.fat -F 32 -s 1 -R 32832 -n CASA -C "$Q/casa.part" $(( (f - i + 1) / 2 )) > /dev/null && python3 -I "$N64/programas/hazcasa.py" "$Q/casa.part" > /dev/null
  ssh-keygen -q -t ed25519 -N '' -f "$Q/k" -C prueba; ssh-keygen -q -t ed25519 -N '' -f "$Q/kp" -C panel
  ssh-keygen -q -t ed25519 -N '' -f "$Q/hk"
  C=$Q/c; mkdir -p "$C/.hispa/servicios" "$C/.ssh" "$C/.hispa/panel/.ssh" "$C/.servicios/nginx/webs/ejemplo.es/publico" "$C/dentro"
  cp "$Q/k.pub" "$C/.ssh/authorized_keys"
  cp "$Q/kp" "$C/.hispa/panel/.ssh/id_ed25519"; cp "$Q/kp.pub" "$C/.hispa/panel/.ssh/id_ed25519.pub"
  head -c 200000 /dev/urandom > "$C/.servicios/nginx/webs/ejemplo.es/publico/foto.bin"
  echo "hola (ñ)" > "$C/dentro/hola.txt"
  printf 'descripcion=Entrar por SSH (la prueba)\norden=SSHD --servicio --por-minuto 200\nnecesita=cortafuegos\nreinicio=siempre\nmatar=proceso\n' > "$C/.hispa/servicios/sshd.servicio"
  # el «otro servidor»: el sshd de OpenSSH del anfitrión, sin root, con sftp-server
  PO=$((20000 + RANDOM % 20000)); P22=$((PO + 1))
  mkdir -p "$Q/otro/copias"
  cp "$Q/kp.pub" "$Q/otro/ak"
  cat > "$Q/otro/config" <<E
Port $PO
ListenAddress 127.0.0.1
HostKey $Q/hk
PidFile $Q/otro/sshd.pid
AuthorizedKeysFile $Q/otro/ak
StrictModes no
UsePAM no
PasswordAuthentication no
KbdInteractiveAuthentication no
Subsystem sftp $SFS
LogLevel VERBOSE
E
  lanza "$Q/otro/sshd.txt" /usr/sbin/sshd -D -f "$Q/otro/config" -E "$Q/otro/sshd.log"
  printf '# copias\nweb-fuera|web:ejemplo.es|15 3 * * *|2|sftp:%s@10.0.2.2:%s:%s\n' "$(id -un)" "$PO" "$Q/otro/copias" > "$C/.hispa/panel/copias.txt"
  (cd "$C" && mcopy -s -i "$Q/casa.part" .hispa .ssh .servicios dentro ::/)
  dd if="$Q/casa.part" of="$D" bs=512 seek="$i" conv=notrunc status=none
  MODS="$T/HISPA64.SIM"; for p in SERVICIO HORAD MSERV SSHD SSH SFTPD SEGURIDAD ORDENES ENTRAR PANEL; do MODS="$MODS,$T/prog/$p"; done
  # shellcheck disable=SC2086
  lanza "$Q/qemu.txt" timeout 900 qemu-system-x86_64 $KV -smp 2 -m 1024 -kernel "$T/HISPA64.BIN" -initrd "$MODS" \
    -append "servidor rapido casa=nvme0p1 servicios=eco" -display none -serial file:"$Q/serie.txt" \
    -monitor unix:"$Q/mon.sock",server,nowait -machine q35 -rtc base=utc \
    -drive file="$D",if=none,id=n0,format=raw -device nvme,drive=n0,serial=casa \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:$P22-:22
  QP=$PG
  hay() { serie "$Q/serie.txt" | grep -qE -- "$1"; }
  esperas() { local k; for k in $(seq 1 $(($2 * 2))); do hay "$1" && return 0; kill -0 "$QP" 2> /dev/null || return 1; sleep 0.5; done; return 1; }
  SO="-o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=$Q/kh -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -P $P22"
  esperas "\[sshd\] sshd: escuchando en el puerto 22" 120
  head -c 300000 /dev/urandom > "$Q/grande.bin"
  cat > "$Q/b.txt" <<E
pwd
ls dentro
get dentro/hola.txt $Q/hola.txt
put $Q/grande.bin dentro/grande.bin
get dentro/grande.bin $Q/vuelto.bin
mkdir dentro/nueva
rename dentro/hola.txt dentro/nueva/hola2.txt
ls dentro/nueva
-get ../../sistema/HISPA64.BIN $Q/robado1.bin
-get /../usuarios $Q/robado2.txt
cd ..
pwd
rm dentro/grande.bin
E
  # shellcheck disable=SC2086
  timeout 120 sftp $SO -i "$Q/k" -b "$Q/b.txt" root@127.0.0.1 > "$Q/sftp.txt" 2>&1; c=$?
  if [ $c = 0 ] && cmp -s "$Q/grande.bin" "$Q/vuelto.bin" && grep -q "hola (ñ)" "$Q/hola.txt" && grep -q "dentro/nueva/hola2.txt" "$Q/sftp.txt" \
     && ! ls "$Q"/robado* > /dev/null 2>&1 && [ "$(grep -c 'Remote working directory: /$' "$Q/sftp.txt")" = 2 ] && hay "\[sshd\] sshd: 10\.0\.2\.2: sftp"; then
    ok "[panel-sftp] el sftp de OpenSSH $(ssh -V 2>&1 | cut -d, -f1 | cut -d_ -f2) con SSHD de Hispa-64 (el subsistema sftp: SFTPD): bajar, subir y bajar 300 KB iguales, mkdir, rename, rm; «/» es la casa; con «..» no se sale"
  else ko "[panel-sftp] sftp: $c | $(grep -vE '^sftp>' "$Q/sftp.txt" | head -5 | paste -sd '|' | cut -c1-400) | $(serie "$Q/serie.txt" | grep -a sshd | tail -3 | paste -sd '|' | cut -c1-300)"; fi
  # la copia programada, mandada por SFTP al otro servidor
  timeout 120 ssh ${SO/-P /-p } -i "$Q/k" root@127.0.0.1 "PANEL --copia web-fuera" > "$Q/copia.txt" 2>&1; c=$?
  l=$(ls "$Q/otro/copias"/web-fuera-*.tar 2> /dev/null | head -1)
  if [ $c = 0 ] && [ -n "$l" ] && tar xOf "$l" publico/foto.bin | cmp -s - "$C/.servicios/nginx/webs/ejemplo.es/publico/foto.bin" && grep -q "por SFTP" "$Q/copia.txt"; then
    ok "[panel-sftp] «PANEL --copia» en Hispa-64 manda el tar de la web, por SFTP (SSH -s con la llave del panel), al sshd de OpenSSH del anfitrión: llega entero ($(stat -c %s "$l") octetos; la foto, igual)"
  else ko "[panel-sftp] la copia por SFTP: $c | $(cat "$Q/copia.txt" | paste -sd '|' | cut -c1-400) | $(grep -iE 'error|refused|Accepted|sftp' "$Q/otro/sshd.log" | tail -3 | paste -sd '|')"; fi
  python3 -I -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(4096); s.sendall(b'system_powerdown\n'); time.sleep(0.5)" "$Q/mon.sock" 2> /dev/null
  for _ in $(seq 1 240); do kill -0 "$QP" 2> /dev/null || break; sleep 0.5; done
  fi
  para_grupos
fi
echo "servidor: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
