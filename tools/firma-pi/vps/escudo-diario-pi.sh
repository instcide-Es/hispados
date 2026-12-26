#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/vps/escudo-diario-pi.sh - FASE 2: el cron diario de Escudo con la
# firma en la Pi (va en lugar de /root/hispados-tareas/escudo-diario.sh; el cron,
# /etc/cron.d/escudo-firmas, no cambia). Hace los paquetes (escudo_firmas.py SIN
# --publica ni --clave), pide a la Pi la firma del catálogo (solo cambian las
# líneas ESC*: pide_firma.py escudo-publica, con las mismas comprobaciones que
# publica_seguro) y publica. Si algo falla, avisa por Telegram y no publica nada.
export PATH=/opt/cvdupdate/bin:$PATH
LOG=/root/hispados-tareas/escudo-diario.log
R=/root/hispados-tareas/repo-escudo
SAL=/root/.claude/jobs/pentium-actualiza/escudo
AVISA=/root/.claude/herramientas/avisa.sh
cd $R || { $AVISA "Escudo: no está $R: las firmas del día NO se han publicado" >/dev/null 2>&1; exit 1; }
echo "== $(date '+%F %T') escudo (firma en la Pi)" >> $LOG
nice /usr/bin/python3 tools/escudo_firmas.py --actualiza --cvd /var/lib/escudo-espejo --sal $SAL >> $LOG 2>&1
r=$?
if [ $r -eq 0 ]; then
  /usr/bin/python3 -I /root/hispados-tareas/firma-pi/pide_firma.py escudo-publica --publica /www/hispados/pentium \
    --paquetes $SAL --hpq $R/tools/hpq.py --espera 2700 >> $LOG 2>&1
  r=$?
fi
[ $r -ne 0 ] && $AVISA "Escudo: las firmas del día NO se han publicado (código $r; 5 = la Pi no ha respondido). Mira /root/hispados-tareas/escudo-diario.log" >/dev/null 2>&1
chown -R www:www /www/hispados/pentium
exit $r
