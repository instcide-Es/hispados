#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/paquete.sh PROGRAMA SALIDA
# El paquete de un programa de la oficina 2 de Hispa-Pentium (PRESENTA,
# PUBLICA, FACTURAS, DATOS o LECTOR), para el actualizador (tools/hpq.py,
# OPCIONALES; tipo oficina): hace el .BIN (hacer.sh), su acceso del menú
# (tipo=Oficina; sin icono en el tapiz: ya están Pluma y Cuentas) con su
# icono y el LEEME, y deja en SALIDA el .HPQ y su línea del catálogo
# (CATALOGO.LIN). Con OFICINA2_CARPETA=dir, deja también lo de dentro del
# paquete en esa carpeta (las pruebas).
set -e
AQUI=$(dirname "$(readlink -f "$0")")
RAIZ=$(readlink -f "$AQUI/../../../..")
P=${1:?uso: paquete.sh PROGRAMA SALIDA}
SAL=$(readlink -f "${2:?uso: paquete.sh PROGRAMA SALIDA}")
case "$P" in
  PRESENTA) NOMBRE="Presentaciones" ;;
  PUBLICA) NOMBRE="Publicaciones" ;;
  FACTURAS) NOMBRE="Facturas" ;;
  DATOS) NOMBRE="Datos" ;;
  LECTOR) NOMBRE="Lector de PDF" ;;
  *) echo "paquete.sh: ¿$P?" >&2; exit 2 ;;
esac
p=$(echo "$P" | tr 'A-Z' 'a-z')
W=$(mktemp -d)
trap 'rm -rf $W' EXIT
mkdir -p "$SAL" "$W/c/$P" "$W/c/MENU"
bash "$AQUI/hacer.sh" "$P" "$W/c/$P.BIN"
iconv -f UTF-8 -t CP437//TRANSLIT "$AQUI/leeme/$p.txt" | sed 's/$/\r/' > "$W/c/$P/LEEME.TXT"
python3 -I "$RAIZ/tools/hpicono.py" "$AQUI/${p}32.png" "$W/c/MENU/$P.ICP"
printf 'nombre=%s\r\nprograma=\\HISPA\\%s.BIN\r\nargumentos=\r\nicono=\\HISPA\\MENU\\%s.ICP\r\nescritorio=no\r\ntipo=Oficina\r\n' "$NOMBRE" "$P" "$P" \
  | iconv -f UTF-8 -t CP437 > "$W/c/MENU/$P.MNU"
[ -n "${OFICINA2_CARPETA:-}" ] && cp -r "$W/c/." "$OFICINA2_CARPETA"/
python3 -I "$RAIZ/tools/hpq.py" opcionales "$SAL" "$W/c" "$p" > /dev/null
python3 -I "$RAIZ/tools/hpq.py" linea "$SAL/$P.HPQ" > "$SAL/CATALOGO.LIN"
echo "paquete.sh: $SAL/$P.HPQ ($(stat -c %s "$SAL/$P.HPQ") octetos) y CATALOGO.LIN"
