#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# informe-mover.sh - (INFORME-DISP) los informes de los dispositivos que fallan
# que han llegado a informe.php (como el usuario hispatermo, en
# /www/hispados-subidas/informes/<AAAAMMDD-HHMMSS-XXXX>_<fabricante-modelo>.TXT)
# pasan al FTP:
#   /root/FTP/HispaDOS/Pruebas/Pendientes/Informes-dispositivos/<AAAAMMDD-HHMMSS>-<fabricante-modelo>/INFORME.TXT
# de root y 0644 (si ya hay una carpeta con ese nombre, la del número entero).
# Solo lo que lleva quieto más de 1 minuto. También borra las cuentas de los
# días pasados (informes-cuotas, de hace más de 3 días) y rota el registro
# (registro/informes.log, a partir de 4 MB: se guarda uno, .1).
# Lo pone en marcha cron (root), cada 5 min:
#   */5 * * * * root /root/hispados-tareas/informe-mover.sh >> /root/hispados-tareas/informe-mover.log 2>&1
# Con argumentos (pruebas): DATOS y DESTINO en vez de los de verdad.
set -eu
# PASAR SIN SEGUIR ENLACES (auditoría 04/12/2026): pasa_seguro.py abre cada
# trozo de la ruta con O_NOFOLLOW, exige un archivo normal con un solo nombre,
# lo copia desde ese descriptor (de root, 0644, sin pisar nada) y borra el original.
# (en el VPS, al lado: /root/hispados-tareas/pasa_seguro.py; en el repositorio, tools/)
AQUI=$(dirname "$(readlink -f "$0")")
PASA_SEGURO=${PASA_SEGURO:-$( [ -f "$AQUI/pasa_seguro.py" ] && echo "$AQUI/pasa_seguro.py" || echo "$AQUI/../pasa_seguro.py" )}
pasa_seguro() { /usr/bin/python3 -I "$PASA_SEGURO" "$1" "$2" "$ORIGEN"; }
# (sin python3 o sin el ayudante no se pasa nada: dicho, y con error, no a la callada)
[ -x /usr/bin/python3 ] && [ -f "$PASA_SEGURO" ] || { echo "$(date -Is) ERROR: falta /usr/bin/python3 o $PASA_SEGURO: no se pasa nada"; exit 1; }
DATOS=${1:-/www/hispados-subidas}
DESTINO=${2:-/root/FTP/HispaDOS/Pruebas/Pendientes}/Informes-dispositivos
ORIGEN=$DATOS/informes
[ -d "$ORIGEN" ] || exit 0
# los nombres ya vienen hechos por informe.php; aquí se vuelven a mirar (nada
# de «..», ni enlaces, ni lo que no sea un archivo normal ni de ese patrón)
find "$ORIGEN" -mindepth 1 -maxdepth 1 -type f -mmin +1 ! -name '.*' -print0 |
while IFS= read -r -d '' f; do
  nombre=${f##*/}
  if ! [[ $nombre =~ ^(20[0-9]{6}-[0-9]{6})-([0-9A-F]{4})_([A-Za-z0-9_-]{1,40})\.TXT$ ]]; then
    echo "$(date -Is) se deja (nombre raro): $nombre"
    continue
  fi
  fecha=${BASH_REMATCH[1]}; azar=${BASH_REMATCH[2]}; equipo=${BASH_REMATCH[3]}
  d="$DESTINO/$fecha-$equipo"
  [ -e "$d" ] && d="$DESTINO/$fecha-$azar-$equipo"
  if [ -e "$d" ]; then
    echo "$(date -Is) se deja (ya está): $nombre"
    continue
  fi
  mkdir -p "$d"
  pasa_seguro "$f" "$d/INFORME.TXT" || continue
  echo "$(date -Is) ${d##*/}/INFORME.TXT"
done
# las cuentas de los días pasados, y los .tmp a medias que se hayan quedado
find "$DATOS/informes-cuotas" -mindepth 1 -maxdepth 1 -type f -mtime +3 -delete 2> /dev/null || true
find "$ORIGEN" -mindepth 1 -maxdepth 1 -type f -name '.*' -mmin +60 -delete || true
# el registro, rotado
R=$DATOS/registro/informes.log
# (auditoría 05/12/2026) la carpeta la puede tocar el usuario de la web: ni
# seguir un enlace (mv a «informes.log.1» enlazado a una carpeta lo metía
# dentro) ni mover algo que no sea un archivo normal
# (y, tras DeepSeek: si .1 es una carpeta, también fuera; si algo falla, no
# para el guion: la rotación es lo de menos)
if [ -f "$R" ] && [ ! -L "$R" ] && [ "$(stat -c %s "$R")" -gt 4000000 ]; then
  rm -rf -- "$R.1" || true
  mv -fT -- "$R" "$R.1" || echo "$(date -Is) aviso: no se ha podido rotar $R"
fi
exit 0
