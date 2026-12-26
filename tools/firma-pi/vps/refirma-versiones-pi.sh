#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/vps/refirma-versiones-pi.sh - FASE 2: la firma semanal de
# /www/hispados/versiones.txt (Hispa-386/486, «firmado=» de ahora) hecha en la Pi
# (va en lugar de /root/hispados-tareas/refirma-versiones.sh; el cron,
# /etc/cron.d/hispados-versiones, no cambia). Solo cambia lo publicado si la
# firma se comprueba con la pública de origin/hispados-0.9 y los paquetes cuadran.
set -eu
REPO=/root/proyectos/novados
PUB=/www/hispados
T=$(mktemp -d /root/.refirma.XXXXXX)
trap 'rm -rf "$T"' EXIT
trap '/root/.claude/herramientas/avisa.sh "versiones.txt (Hispa-386/486): la firma semanal NO se ha publicado. Mira /root/hispados-tareas/refirma-versiones.log" >/dev/null 2>&1' ERR
echo "== $(date '+%F %T') refirma versiones.txt (en la Pi)"
timeout 120 git -C $REPO fetch -q origin hispados-0.9 || echo "  (sin fetch: uso la copia local de origin/hispados-0.9)"
git -C $REPO show origin/hispados-0.9:tools/firma_versiones.py > $T/firma_versiones.py
mkdir -p $T/lib && git -C $REPO show origin/hispados-0.9:lib/clave_firma.inc > $T/lib/clave_firma.inc
/usr/bin/python3 -I /root/hispados-tareas/firma-pi/pide_firma.py versiones-refirma --publicada $PUB/versiones.txt --sal $T --espera 1800
/usr/bin/python3 -I $T/firma_versiones.py comprueba $T/VERSIONES.TXT --publica $T/lib/clave_firma.inc --paquetes $PUB > $T/comp.txt 2>&1
cat $T/comp.txt
grep -q '^firma buena' $T/comp.txt
head -1 $T/VERSIONES.TXT | grep -q '^firmado=[0-9]'
cp -p $PUB/versiones.txt $PUB/versiones.txt.anterior
install -o www -g www -m 644 $T/VERSIONES.TXT $PUB/versiones.txt.nuevo
mv -f $PUB/versiones.txt.nuevo $PUB/versiones.txt
echo "  publicada: $(head -1 $PUB/versiones.txt)"
