#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/vps/instalar_vps.sh (root, en el VPS; desde tools/firma-pi/vps): el
# lado del VPS. Usuario hispafirma solo sftp, encerrado en /srv/hispa-firma; sshd
# con copia y «sshd -t» antes de recargar. LLAVE_PI="ssh-ed25519 ..." (la de la Pi).
set -euo pipefail
cd "$(dirname "$0")"
: "${LLAVE_PI:?falta LLAVE_PI=\"ssh-ed25519 ... hispafirma@...\"}"
: "${IP_PI:?falta IP_PI=la dirección de la Pi en la red privada (hoja de topología)}"
getent passwd hispafirma >/dev/null || useradd --system --home-dir / --no-create-home --shell /usr/sbin/nologin --user-group hispafirma
install -d -o root -g root -m 755 /srv/hispa-firma /etc/hispa-firma
install -d -o root -g hispafirma -m 750 /srv/hispa-firma/pedidos
install -d -o hispafirma -g hispafirma -m 750 /srv/hispa-firma/respuestas /srv/hispa-firma/estado
echo "from=\"$IP_PI\",restrict $LLAVE_PI" > /etc/hispa-firma/authorized_keys; chmod 644 /etc/hispa-firma/authorized_keys
install -m 644 hispa-firma.sshd.conf /etc/ssh/hispa-firma.conf
cp -p /etc/ssh/sshd_config /etc/ssh/sshd_config.antes-hispa-firma-$(date +%Y%m%d%H%M)
grep -q '^Include /etc/ssh/hispa-firma.conf' /etc/ssh/sshd_config || printf '\n# Hispa: firma en la Pi\nInclude /etc/ssh/hispa-firma.conf\n' >> /etc/ssh/sshd_config
sshd -t && systemctl reload ssh.service
install -d -m 700 /root/hispados-tareas/firma-pi
install -m 700 pide_firma.py /root/hispados-tareas/firma-pi/pide_firma.py
install -m 600 ../../arm_paquete.py /root/hispados-tareas/firma-pi/arm_paquete.py   # (para «pide_firma.py arm-nucleo»)
install -m 644 cron.hispa-firma-vigia /etc/cron.d/hispa-firma-vigia
echo "falta: /root/hispados-tareas/firma-pi/FIRMAPQ (gcc de firmapq.c + mldsa65.c) y hispa64-catalogo.mldsa65.pub (de la Pi)"
