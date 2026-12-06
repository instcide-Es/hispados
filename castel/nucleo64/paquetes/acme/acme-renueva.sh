# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# acme-renueva.sh - Hispa-Servidor, fase 1: el servicio «acme» (paquete
# «acme»): una vez al día, acme.sh --cron (renueva lo que caduca en menos de
# 30 días). Corre con el intérprete de BusyBox: BUSYBOX sh /acme-renueva.sh
# Los certificados los deja acme.sh donde dijo --install-cert (en
# webs/DOMINIO/certificado de nginx): nginx los lee en cada conexión nueva,
# sin reiniciarlo.
H=${ACME_CASA:-/casa/.servicios/acme}
while :; do
  sh /acme.sh --cron --home "$H" --config-home "$H" || echo "acme-renueva: acme.sh --cron ha acabado con $?"
  sleep 86400
done
