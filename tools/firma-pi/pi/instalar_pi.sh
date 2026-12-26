#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/pi/instalar_pi.sh (root, en la Pi; desde tools/firma-pi): monta el
# firmador. NO crea llaves de firma: se copian (o se restauran de la copia cifrada)
# a /var/lib/hispa-firma/llaves (hispafirma, 600). Necesita FIRMAPQ: con la carpeta
# de sus fuentes (firmapq.c, mldsa65.c, mldsa65.h, keccak.h de la rama de Hispa-64)
# en FUENTES_PQ=.... Después: la llave SSH (ssh/id_ed25519) a /etc/hispa-firma/authorized_keys
# del VPS y «systemctl enable --now hispa-firma.timer».
set -euo pipefail
cd "$(dirname "$0")"
apt-get install -y -q python3-cryptography gcc wspanish gnupg openssh-client openssl >/dev/null
getent passwd hispafirma >/dev/null || adduser --system --group --home /var/lib/hispa-firma --shell /usr/sbin/nologin hispafirma
install -d -o hispafirma -g hispafirma -m 700 /var/lib/hispa-firma /var/lib/hispa-firma/{llaves,ssh,trabajo,estado}
install -d -o root -g hispafirma -m 750 /var/lib/hispa-firma/aprobados
install -d -o root -g root -m 755 /usr/local/lib/hispa-firma
install -m 755 hispa_firma.py copia_llaves.sh telegram_firma.py /usr/local/lib/hispa-firma/
# Hispa-ARM (el pedido «arm-nucleo»): la herramienta que revisa el .mensaje antes de
# preguntar (Python estándar, sin dependencias), al lado del firmador. La clave
# PRINCIPAL de Hispa-ARM NO se crea aquí (LEEME.TXT, apartado 8); la de RESERVA no
# está NUNCA en esta Pi: solo su huella, en /etc/hispa-firma.conf.
install -m 644 ../../arm_paquete.py /usr/local/lib/hispa-firma/arm_paquete.py
install -m 755 hispa-firma /usr/local/sbin/hispa-firma
[ -f /etc/hispa-firma.conf ] || install -m 644 hispa-firma.conf /etc/hispa-firma.conf
install -m 644 hispa-firma.service hispa-firma.timer /etc/systemd/system/
# aprobar por Telegram (FASE 2): se instalan el servicio y la conf de ejemplo, pero
# NO se enciende (hace falta el bot, el chat_id y que Carlos lo decida).
install -m 644 hispa-firma-telegram.service /etc/systemd/system/
[ -f /etc/hispa-firma-telegram.conf ] || install -m 640 hispa-firma-telegram.conf /etc/hispa-firma-telegram.conf
if [ -n "${FUENTES_PQ:-}" ]; then
  gcc -std=gnu11 -O2 -Wall -Wextra -I "$FUENTES_PQ" -o /usr/local/lib/hispa-firma/FIRMAPQ "$FUENTES_PQ/firmapq.c" "$FUENTES_PQ/mldsa65.c"
fi
[ -f /var/lib/hispa-firma/ssh/id_ed25519 ] || sudo -u hispafirma ssh-keygen -q -t ed25519 -N '' -C "hispafirma@$(hostname)" -f /var/lib/hispa-firma/ssh/id_ed25519
echo "la llave SSH (al VPS, /etc/hispa-firma/authorized_keys, con from=\"IP-de-la-Pi\",restrict):"
cat /var/lib/hispa-firma/ssh/id_ed25519.pub
echo "y la del VPS en /var/lib/hispa-firma/ssh/known_hosts («IP ssh-ed25519 ...» de /etc/ssh/ssh_host_ed25519_key.pub)"
systemctl daemon-reload
