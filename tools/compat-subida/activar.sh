#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# activar.sh - (COMPAT) lo último de INSTALAR.txt, de una vez y como root: pone
# en marcha el pool de PHP del receptor, añade sus dos «location» a los
# server de 443 de actualiza.hispados.es y de hispados.es (con copia previa de
# los .conf en /www/backup/nginx-compat-<fecha>/; si «nginx -t» falla, los
# deja como estaban) y pone el cron del mover. Se puede repetir: lo que ya
# está, no lo toca.
set -eu
V=/www/server/panel/vhost/nginx
C=/www/backup/nginx-compat-$(date +%Y%m%d-%H%M%S)
[ -f /www/server/php/83/etc/php-fpm.d/hispados-compat.conf ] || { echo "falta el pool (INSTALAR.txt)"; exit 1; }
/www/server/php/83/sbin/php-fpm -t
/etc/init.d/php-fpm-83 reload
mkdir -p "$C"; cp -p $V/hispados-actualiza.conf $V/hispados-es.conf "$C"/
python3 -I - $V <<'PY'
import sys
v = sys.argv[1]
bloque = '''    # (COMPAT) «Enviar informe a Hispa-DOS»: el receptor del Asistente de
    # compatibilidad (tools/compat-subida). Solo esa URL, solo POST, 300 KB, con
    # su propio pool de PHP (usuario hispacompat); el guion, fuera de la web
    location = /compat/informe.php {
        limit_except POST { deny all; }
        client_max_body_size 300k;
        client_body_timeout 30s;
        fastcgi_pass unix:/tmp/php-cgi-83-hispados-compat.sock;
        include fastcgi_params;
        fastcgi_param SCRIPT_FILENAME /www/hispados-compat/informe.php;
        fastcgi_param SCRIPT_NAME /compat/informe.php;
        access_log off;      # (sin las IP de quien manda: el receptor no las guarda)
    }
    location ^~ /compat/ { return 404; }
'''
for nombre, ancla in (('hispados-actualiza.conf', '    location = /ultima.txt {'), ('hispados-es.conf', '    location = /termo/subir.php {')):
    p = v + '/' + nombre
    s = open(p, encoding='utf-8').read()
    if '/compat/informe.php' in s:
        print(nombre + ': ya lo tiene')
        continue
    i = s.index('listen 443 ssl;')
    j = s.index(ancla, i)
    # (delante de la línea de comentario de ese location, si la tiene)
    k = s.rfind('\n', 0, j) + 1
    open(p, 'w', encoding='utf-8').write(s[:k] + bloque + s[k:])
    print(nombre + ': añadido')
PY
if ! nginx -t; then
  cp -p "$C"/hispados-actualiza.conf "$C"/hispados-es.conf $V/
  echo "nginx -t ha fallado: los .conf, como estaban (copia en $C)"; exit 1
fi
nginx -s reload
echo '*/5 * * * * root /root/hispados-tareas/compat-mover.sh >> /root/hispados-tareas/compat-mover.log 2>&1' > /etc/cron.d/compat-mover
chmod 0644 /etc/cron.d/compat-mover
echo "hecho; copia de los .conf en $C. Prueba: la de INSTALAR.txt (curl ... https://actualiza.hispados.es/compat/informe.php)"
