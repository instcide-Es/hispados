#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/actualiza_vps.sh - Hispa-Servidor: actualizar un servidor que ya
# está en marcha (p. ej. el VPS) a un sistema nuevo DESDE DENTRO, por SSH con
# la cuenta administradora, sin catálogo firmado y sin sistema de rescate
# (docs/64/SERVIDOR.md, «Actualizar sin rescate»). Lo de siempre de las dos
# copias: el sistema nuevo va a la OTRA copia (/sistema/boot/A o B) y se
# prueba una vez al reiniciar; si no llega a arrancar bien (15 s en marcha),
# GRUB vuelve sola a la de ahora, que no se toca.
#
#   actualiza_vps.sh sistema IMAGEN SALIDA.H64
#       el sistema (el tar de catalogo64.py «sistema»: VERSION, HISPA64.BIN,
#       HISPA64.SIM, prog/ y SUMAS.TXT) de la copia A de una imagen instalada
#       (hispa-servidor-vps*.img, de imagen_vps.sh): lo mismo que INSTALAR
#       deja en el disco
#   actualiza_vps.sh servidor CUENTA@EQUIPO SISTEMA.H64
#       los equipos cuyo ACTUALIZAR no tiene «local» (los de antes, como la
#       imagen de ensayo de 47b10aa5): con BusyBox (el paquete «acme» del CD;
#       si no está, se instala del CD y se reinicia una vez), copia_nueva.sh
#       como uid 0 escribe la otra copia; y se reinicia para estrenarla
#   actualiza_vps.sh local CUENTA@EQUIPO SISTEMA.H64
#       los que ya lo tienen: ADMIN ACTUALIZAR local (el mismo trabajo, de
#       ACTUALIZAR); y se reinicia para estrenarla. Si al lado del .H64 están
#       CATALOGO.TXT y CATALOGO.FIR (su catálogo firmado: catalogo64.py
#       catalogo y firma), suben con él, con su nombre, a la casa: un sistema
#       de producción (con la clave de la familia) no acepta «local» sin ellos;
#       uno de ensayo (CLAVE_PQ_PENDIENTE) lo escribe también sin firma
# La contraseña de la cuenta, en HISPA_CLAVE (ADMIN la pide: se contesta por
# una pseudoterminal; no va en la línea de órdenes). La llave y los conocidos
# de SSH: LLAVE (si no, ~/.ssh/id_ed25519) y CONOCIDOS (si no,
# ~/.ssh/known_hosts); el puerto, PUERTO (22). Al final, el estado
# (ADMIN ACTUALIZAR estado): la copia en marcha y el grubenv. Última línea:
# «actualiza_vps: bien …» o «actualiza_vps: MAL …».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
mal() { echo "actualiza_vps: MAL: $*"; exit 1; }
QUE=${1:-}
case "$QUE" in
sistema)
  IMG=${2:?uso: actualiza_vps.sh sistema IMAGEN SALIDA.H64}; SAL=${3:?uso: actualiza_vps.sh sistema IMAGEN SALIDA.H64}
  si=$(sgdisk -i 3 "$IMG" 2> /dev/null | awk '/First sector/ {print $3}')
  [ -n "$si" ] || mal "$IMG no tiene la partición 3 (la del sistema)"
  W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
  mcopy -s -n -i "$IMG@@$((si * 512))" ::/boot/A "$W/" || mal "no se puede leer /boot/A de $IMG"
  [ -s "$W/A/HISPA64.BIN" ] && [ -d "$W/A/prog" ] || mal "la copia A de $IMG no tiene HISPA64.BIN y prog/"
  v=$(head -n 1 "$W/A/VERSION" | tr -d '\r')
  python3 -I "$AQUI/programas/instalar/catalogo64.py" sistema "$SAL" "$v" "$W/A/HISPA64.BIN" "$W/A/HISPA64.SIM" "$W/A/prog" > /dev/null || mal "catalogo64.py sistema"
  echo "actualiza_vps: bien: $SAL ($(stat -c %s "$SAL") octetos, Hispa-64 $v, núcleo $(sha256sum < "$W/A/HISPA64.BIN" | cut -c1-16)…; SHA-256 $(sha256sum < "$SAL" | cut -c1-64))"
  exit 0 ;;
servidor|local) ;;
*) echo "uso: actualiza_vps.sh sistema IMAGEN SALIDA.H64 | servidor|local CUENTA@EQUIPO SISTEMA.H64" >&2; exit 2 ;;
esac
DEST=${2:?falta CUENTA@EQUIPO}; H64=${3:?falta SISTEMA.H64}
[ -f "$H64" ] || mal "no está $H64"
[ -n "${HISPA_CLAVE:-}" ] || mal "falta HISPA_CLAVE (la contraseña de la cuenta, para ADMIN)"
CU=${DEST%@*}; EQ=${DEST#*@}
PU=${PUERTO:-22}; LL=${LLAVE:-$HOME/.ssh/id_ed25519}; KH=${CONOCIDOS:-$HOME/.ssh/known_hosts}
SO=(-o StrictHostKeyChecking=accept-new -o "UserKnownHostsFile=$KH" -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -o IdentitiesOnly=yes -i "$LL")
orden() { timeout 120 ssh "${SO[@]}" -p "$PU" "$DEST" "$@" < /dev/null 2>&1; }
admin() { echo "actualiza_vps: ADMIN $*"; python3 -I "$AQUI/programas/servidor/pruebas/admin_ssh.py" "$PU" "$LL" "$KH" "$DEST" "$@"; }
# (tras reiniciar: hasta que SSHD vuelve a contestar y deja entrar; 10 minutos)
vuelve() {
  local k; sleep 30
  for k in $(seq 1 60); do orden SERVICIO | grep -q "^sshd  *en marcha" && return 0; sleep 10; done
  return 1
}
reinicia() { admin SERVICIO reiniciar-equipo > /dev/null 2>&1; echo "actualiza_vps: reiniciando $EQ..."; vuelve || mal "$EQ no vuelve a contestar por SSH en 10 minutos (si se ha quedado colgado: «Reset» en la consola del proveedor; GRUB vuelve sola a la copia de antes)"; }
n=$(sha256sum < "$H64" | cut -c1-64)
echo "actualiza_vps: $H64 ($(stat -c %s "$H64") octetos, SHA-256 $n) a $DEST, puerto $PU ($QUE)"
orden SERVICIO | grep -q "^sshd  *en marcha" || mal "no se entra por SSH en $DEST con la llave $LL"
hay_bb() { orden "BUSYBOX echo bb-si" | tr -d '\r' | grep -q "^bb-si$"; }
if [ "$QUE" = servidor ]; then
  if ! hay_bb; then
    echo "actualiza_vps: sin BusyBox: el paquete «acme» del CD (ACTUALIZAR instala-cd acme), y reiniciar para que esté en la unidad"
    o=$(admin ACTUALIZAR instala-cd acme --si 2>&1); echo "$o" | tr -d '\r' | grep -E "instalado|MAL|no " | tail -3
    grep -q "instalado" <<< "$o" || mal "no se ha podido instalar acme del CD"
    reinicia
    hay_bb || mal "tras reiniciar, sigue sin /BUSYBOX en la unidad"
  fi
fi
# el sistema (y el guion) a la casa de la cuenta: con BusyBox, por la entrada
# de una orden («BUSYBOX dd», como la cuenta; la edición servidor de antes no
# llevaba SFTPD); si no, por SFTP (scp). Comprobado con su SHA-256 allí.
sube() {   # ARCHIVO NOMBRE
  local s
  if hay_bb; then
    timeout 900 ssh "${SO[@]}" -p "$PU" "$DEST" "BUSYBOX dd of=/casa/$CU/$2 bs=65536" < "$1" > /dev/null 2>&1
    s=$(orden "BUSYBOX sha256sum /casa/$CU/$2" | tr -d '\r' | cut -c1-64)
  else
    timeout 900 scp -q "${SO[@]}" -P "$PU" "$1" "$DEST:$2"
    s=$(sha256sum < "$1" | cut -c1-64)   # (SFTP ya lo comprueba al escribir; sin BusyBox no hay cómo leerlo allí)
  fi
  [ "$s" = "$(sha256sum < "$1" | cut -c1-64)" ] || mal "no se ha podido subir $1 a /casa/$CU/$2 (allí: «$s»)"
  echo "actualiza_vps: subido $1 a /casa/$CU/$2 (SHA-256 comprobada allí)"
}
DH=$(dirname "$H64")
if [ "$QUE" = local ] && [ -f "$DH/CATALOGO.TXT" ] && [ -f "$DH/CATALOGO.FIR" ]; then
  # (con su catálogo firmado: el .H64 con el nombre que dice el catálogo)
  NH=$(basename "$H64")
  case "$NH" in *[!A-Za-z0-9._-]*) mal "el nombre $NH no vale (solo letras, cifras, «.», «_» y «-»)" ;; esac
  sube "$DH/CATALOGO.TXT" CATALOGO.TXT
  sube "$DH/CATALOGO.FIR" CATALOGO.FIR
else
  NH=SISTEMA-NUEVO.H64
  [ "$QUE" = local ] && echo "actualiza_vps: sin CATALOGO.TXT y CATALOGO.FIR al lado de $H64: «local» sin firma (solo lo acepta un sistema de ensayo)"
fi
sube "$H64" "$NH"
[ "$QUE" = servidor ] && sube "$AQUI/programas/instalar/copia_nueva.sh" copia_nueva.sh
if [ "$QUE" = servidor ]; then
  o=$(admin BUSYBOX sh "/casa/$CU/copia_nueva.sh" "/casa/$CU/SISTEMA-NUEVO.H64" 2>&1)
  echo "$o" | tr -d '\r' | grep "^copia_nueva: "
  grep -q "^copia_nueva: bien" <<< "$(tr -d '\r' <<< "$o")" || mal "copia_nueva.sh no ha acabado bien (la copia de ahora no se ha tocado)"
else
  o=$(admin ACTUALIZAR --si local "/casa/$CU/$NH" 2>&1)
  echo "$o" | tr -d '\r' | grep -E "^ACTUALIZAR: |Listo|MAL|SIN catálogo" | tail -n 12
  grep -q "Listo: Hispa-64 .* está en la copia" <<< "$o" || mal "ACTUALIZAR local no ha acabado bien (la copia de ahora no se ha tocado)"
fi
reinicia
# (la copia nueva queda como la de cada día a los 15 s en marcha)
sleep 20
e=$(admin ACTUALIZAR --si estado 2>&1 | tr -d '\r' | grep -E "En marcha: la copia" | tail -1)
echo "actualiza_vps: $e"
grep -q "En marcha: la copia [AB]" <<< "$e" || mal "el estado no se lee: «$e»"
echo "actualiza_vps: bien: $(sed 's/.*En marcha: //' <<< "$e")"
