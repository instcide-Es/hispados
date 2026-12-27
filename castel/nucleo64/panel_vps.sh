#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/panel_vps.sh - Hispa-Servidor: poner el Panel Hispa en marcha en un
# servidor que ya lo está (p. ej. el VPS, cuya primera entrada se hizo sin
# nginx), DESDE FUERA, por SSH con la cuenta administradora (docs/64/PANEL.md,
# «El Panel en un VPS»):
#
#   panel_vps.sh CUENTA@EQUIPO tunel|local|todos
#
#   1. si no está nginx en la unidad: ADMIN ACTUALIZAR instala-cd nginx (y
#      acme, el de la orden OPENSSL del certificado propio, si falta), del CD
#      que se instaló (/sistema/paquetes-cd, sin red), y se reinicia;
#   2. ADMIN PANEL nginx: el nginx del panel (uid 150) con su certificado
#      propio (P-256, hecho en el propio servidor: la clave no sale de allí);
#   3. ADMIN PANEL desde tunel|local|todos: el puerto del panel (8443) en el
#      cortafuegos (todos = Internet; tunel = solo Tailscale o WireGuard);
#   4. la huella SHA-256 del certificado («PANEL huella», sin ADMIN), para
#      compararla con la que enseña el navegador la primera vez.
#
# El 2FA del Panel ya lo dio de alta la primera entrada (si no: ADMIN PANEL 2fa
# CUENTA, en una sesión con terminal). La contraseña de la cuenta, en
# HISPA_CLAVE (ADMIN la pide: se contesta por una pseudoterminal, no va en la
# línea de órdenes). La llave de SSH: LLAVE (si no, ~/.ssh/id_ed25519); el
# puerto, PUERTO (22). Última línea: «panel_vps: bien …» o «panel_vps: MAL …».
#
# LA LLAVE DEL SERVIDOR (PV-4). Con CONOCIDOS=archivo (lo recomendado), el
# servidor TIENE que estar ya en él (StrictHostKeyChecking=yes): si no, no se
# conecta. Antes de ponerlo ahí en un VPS, compara la huella de la llave de
# SSHD (la que enseña ssh la primera vez) con la que da la orden «SSHD» en la
# consola del proveedor (en el cx23, la de Hetzner Cloud). Sin CONOCIDOS avisa y usa ~/.ssh/known_hosts con
# StrictHostKeyChecking=accept-new: la primera vez se fía de la llave que le
# den (quien esté en medio podría hacerse pasar por el servidor y quedarse con
# la contraseña de ADMIN).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
mal() { echo "panel_vps: MAL: $*"; exit 1; }
DEST=${1:?uso: panel_vps.sh CUENTA@EQUIPO tunel|local|todos}; DESDE=${2:?uso: panel_vps.sh CUENTA@EQUIPO tunel|local|todos}
case "$DESDE" in tunel|local|todos) ;; *) mal "desde dónde: tunel, local o todos (no «$DESDE»)" ;; esac
[ -n "${HISPA_CLAVE:-}" ] || mal "falta HISPA_CLAVE (la contraseña de la cuenta, para ADMIN)"
EQ=${DEST#*@}
PU=${PUERTO:-22}; LL=${LLAVE:-$HOME/.ssh/id_ed25519}
if [ -n "${CONOCIDOS:-}" ]; then
  KH=$CONOCIDOS; SHK=yes
  if [ "$PU" = 22 ]; then QUIEN=$EQ; else QUIEN="[$EQ]:$PU"; fi
  ssh-keygen -F "$QUIEN" -f "$KH" > /dev/null 2>&1 \
    || mal "$QUIEN no está en CONOCIDOS ($KH): compara antes la huella de su llave de SSHD con la de la consola del proveedor y ponla ahí (ssh-keyscan -p $PU $EQ, comparada, >> $KH)"
else
  KH=$HOME/.ssh/known_hosts; SHK=accept-new
  echo "panel_vps: AVISO: sin CONOCIDOS, la primera vez se acepta la llave del servidor que llegue (StrictHostKeyChecking=accept-new, en $KH): antes, compara su huella con la de la consola del proveedor; mejor, CONOCIDOS=archivo con ella ya puesta"
fi
SO=(-o "StrictHostKeyChecking=$SHK" -o "UserKnownHostsFile=$KH" -o ConnectTimeout=20 -o BatchMode=yes -o PasswordAuthentication=no -o IdentitiesOnly=yes -i "$LL")
orden() { timeout 120 ssh "${SO[@]}" -p "$PU" "$DEST" "$@" < /dev/null 2>&1; }
admin() { echo "panel_vps: ADMIN $*"; python3 -I "$AQUI/programas/servidor/pruebas/admin_ssh.py" "$PU" "$LL" "$KH" "$DEST" "$@"; }
# (tras reiniciar: hasta que SSHD vuelve a contestar y deja entrar; 10 minutos.
# Pocas conexiones: SSHD atiende 10 por minuto desde una IP)
vuelve() {
  local k; sleep 30
  for k in $(seq 1 60); do orden SERVICIO | grep -q "^sshd  *en marcha" && return 0; sleep 10; done
  return 1
}
hay() { orden "$1" | tr -d '\r' | grep -qi "$2"; }
orden SERVICIO | grep -q "^sshd  *en marcha" || mal "no se entra por SSH en $DEST con la llave $LL"
echo "panel_vps: $DEST, el Panel desde «$DESDE»"
# 1. nginx (y acme) del CD
falta=""
hay "NGINX -v" "nginx version" || falta="nginx"
hay "OPENSSL version" "^OpenSSL" || falta="$falta acme"
if [ -n "$falta" ]; then
  for p in $falta; do
    o=$(admin ACTUALIZAR instala-cd "$p" --si 2>&1)
    echo "$o" | tr -d '\r' | grep -E "instalad|MAL|no " | tail -3
  done
  admin SERVICIO reiniciar-equipo > /dev/null 2>&1
  echo "panel_vps: reiniciando $EQ (para que lo instalado esté en la unidad)..."
  vuelve || mal "$EQ no vuelve a contestar por SSH en 10 minutos"
  sleep 61   # (SSHD: 10 conexiones por minuto desde una IP; las de «vuelve» cuentan)
  hay "NGINX -v" "nginx version" || mal "tras reiniciar, sigue sin nginx en la unidad ($(orden 'NGINX -v' | tr -d '\r' | tail -1))"
  hay "OPENSSL version" "^OpenSSL" || mal "tras reiniciar, sigue sin la orden OPENSSL (paquete acme)"
fi
# 2. el nginx del panel, con su certificado propio (la clave nace en el
# servidor, la hace OPENSSL como uid 150, y no sale de allí)
o=$(admin PANEL nginx 2>&1 | tr -d '\r')
echo "$o" | grep -E "huella|nginx|MAL|no se puede" | grep -v "^panel_vps:" | tail -3
# 3. desde dónde
o=$(admin PANEL desde "$DESDE" 2>&1 | tr -d '\r')
echo "$o" | grep -E "^PANEL:" | tail -1
echo "$o" | grep -q "^PANEL: no se puede" && mal "PANEL desde $DESDE: $(echo "$o" | grep '^PANEL:' | tail -1)"
# 4. la huella (sin ADMIN) y que el servicio esté en marcha
st=""
for _ in $(seq 1 9); do st=$(orden SERVICIO | tr -d '\r'); grep -q "^nginx-panel  *en marcha" <<< "$st" && break; sleep 10; done
grep -q "^nginx-panel  *en marcha" <<< "$st" || mal "nginx-panel no está en marcha: $(grep -E '^(nginx-panel|panel)' <<< "$st" | paste -sd '|')"
hu=$(orden PANEL huella | tr -d '\r' | grep -oE '([0-9A-F]{2}:){31}[0-9A-F]{2}' | head -1)
[ -n "$hu" ] || mal "sin la huella del certificado del panel (PANEL huella)"
echo "panel_vps: bien: el Panel en https://$EQ:8443/ (desde $DESDE); la huella SHA-256 del certificado: $hu"
