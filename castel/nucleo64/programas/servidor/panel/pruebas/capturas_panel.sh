#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# capturas_panel.sh OBRA SALIDA - el Panel Hispa: las capturas (claro y oscuro,
# escritorio y móvil) con Chrome (playwright-core), en el anfitrión, con unos
# datos de ejemplo. OBRA: lo de pruebas_panel.sh (OBRA/bin/PANEL y SERVICIO).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
O=$(cd "${1:?uso: capturas_panel.sh OBRA SALIDA}" && pwd)
S=${2:?uso}; mkdir -p "$S"; S=$(cd "$S" && pwd)
A=$O/capturas; rm -rf "$A"; mkdir -p "$A"
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
lanza() { local l=$1; shift; setsid "$@" > "$l" 2>&1 < /dev/null & PG=$!; GRUPOS="$GRUPOS $PG"; }
espera() { local i; for i in $(seq 1 $(($3 * 5))); do grep -aqE -- "$2" "$1" 2> /dev/null && return 0; sleep 0.2; done; return 1; }
C=$A/casa
mkdir -p "$C/.hispa/servicios" "$C/.servicios/panel" "$A/reg" "$A/webs" "$A/srv" "$A/estado"
# (la base de cuentas: la de OBRA, que es donde la busca su PANEL)
mkdir -p "$O/casa/.hispa"; cp "$O/casa/.hispa/usuarios" "$C/.hispa/usuarios" 2> /dev/null
printf 'descripcion=El servidor web (nginx, con TLS poscuántico)\norden=/bin/sleep 100000\n' > "$A/srv/nginx.servicio"
printf 'descripcion=PHP para las webs (PHP-FPM, 127.0.0.1:9000)\norden=/bin/sleep 100000\n' > "$A/srv/php-fpm.servicio"
printf 'descripcion=MariaDB, la base de datos (127.0.0.1:3306)\norden=/bin/sleep 100000\n' > "$A/srv/mariadb.servicio"
printf 'descripcion=El Panel Hispa (la web de administración)\norden=/bin/sleep 100000\n' > "$A/srv/panel.servicio"
printf 'descripcion=Copias de una web antigua (se cae)\norden=/bin/false\nintentos=1\n' > "$A/srv/viejo.servicio"
printf 'descripcion=Renovar los certificados (acme.sh)\norden=/bin/true\ntipo=una-vez\n' > "$A/srv/acme.servicio"
printf 'descripcion=Un servicio parado\norden=/bin/sleep 100000\narranque=no\n' > "$A/srv/pruebas.servicio"
printf 'activo=si\nping=si\ntunel=confia\nbloqueados=1234\npasados=99\ngalletas=10,9,0\nvetados=3\nvetos=2\nvetada=203.0.113.9 540\nvetada=2001:db8:0:0:0:0:0:7 3400\nabrir=22/tcp:todos\nabrir=80/tcp:todos\nabrir=443/tcp:todos\nabrir=8443/tcp:tunel\n' > "$A/cf-lee.txt"
printf 'cf_abrir=80/tcp:todos,443/tcp:todos,8443/tcp:tunel\n' > "$A/seguridad.txt"
for i in $(seq 1 40); do echo "2026-12-07 0$((i % 10)):1$((i % 6)):0$((i % 10)) sshd: 203.0.113.$i: la contraseña no vale"; done > "$A/reg/sshd.log"
echo "2026-12-07 08:00:01 horad: es.pool.ntp.org: desfase +0,003 s" > "$A/reg/hora.log"
printf '# las tareas programadas\n30 3 * * * root PANEL --copia web-diaria\n*/15 * * * * web /casa/.servicios/nginx/limpia\n' > "$A/cron.txt"
mkdir -p "$C/.hispa/panel"; printf '# copias\nweb-diaria|web:ejemplo.es|30 3 * * *|7\n' > "$C/.hispa/panel/copias.txt"
export HISPA_PANEL_PRUEBA=1 HISPA_CASA=$C HISPA_PANEL_SOCK=$C/.servicios/panel/ayudante.sock HISPA_PANEL_WEBS=$A/webs HISPA_SERV_REGISTRO=$A/reg \
  HISPA_PROGS=$A/bin HISPA_PANEL_CORTAFUEGOS=$A/cf.txt HISPA_PANEL_CORTAFUEGOS_LEE=$A/cf-lee.txt HISPA_PANEL_CRON=$A/cron.txt HISPA_SEGURIDAD=$A/seguridad.txt
export HISPA_SERV_DIRS=$A/srv HISPA_SERV_ESTADO=$A/estado HISPA_SERV_CONTROL=$A/ctl HISPA_SERV_PUBLICO=$A/pub HISPA_SERV_SIN_SERIE=1 HISPA_SERV_PRUEBA=1 HISPA_SERV_ADMIN_UID=$(id -u)
mkdir -p "$A/bin"; cp "$O/bin/PANEL" "$O/bin/SERVICIO" "$A/bin/"
# (las cuentas: PANEL busca la base donde se compiló, en OBRA/casa)
SEC=$(HISPA_CASA=$O/casa "$A/bin/PANEL" 2fa anamaria 2> /dev/null | sed -n 's/^O escribe el secreto a mano: //p')
mkdir -p "$C/.hispa/panel"; cp "$O/casa/.hispa/panel/2fa.txt" "$C/.hispa/panel/2fa.txt"
lanza "$A/gestor.txt" "$A/bin/SERVICIO" --gestor
espera "$A/gestor.txt" "«nginx» arranca" 15
lanza "$A/ayudante.txt" "$A/bin/PANEL" --ayudante
espera "$A/ayudante.txt" "el ayudante del panel" 30
P1=$((20000 + RANDOM % 20000)); P2=$((P1 + 1))
lanza "$A/paneld.txt" "$A/bin/PANEL" --servicio --puerto "$P1" --directo "127.0.0.1:$P2"
espera "$A/paneld.txt" "el panel, en" 15
# una web y un archivo, por la API
python3 -I - "http://127.0.0.1:$P2" "$SEC" <<'E'
import sys, json, http.client, urllib.parse, time, hmac, hashlib, base64, struct
B, sec = sys.argv[1], sys.argv[2]
u = urllib.parse.urlparse(B)
gal = ''; csrf = ''
def totp(s):
    k = base64.b32decode(s + '=' * (-len(s) % 8)); c = int(time.time() // 30)
    h = hmac.new(k, struct.pack('>Q', c), hashlib.sha1).digest(); o = h[19] & 15
    return '%06d' % ((struct.unpack('>I', h[o:o + 4])[0] & 0x7fffffff) % 1000000)
def api(acc, d):
    global gal
    c = http.client.HTTPConnection(u.hostname, u.port, timeout=60)
    h = {'Host': '%s:%d' % (u.hostname, u.port), 'Origin': B, 'X-Hispa-CSRF': csrf, 'Content-Type': 'application/x-www-form-urlencoded', 'User-Agent': 'Firefox en el móvil'}
    if gal: h['Cookie'] = '__Host-hispa=' + gal
    c.request('POST', '/api/' + acc, body=urllib.parse.urlencode(d).encode(), headers=h); r = c.getresponse(); x = r.read()
    sc = r.getheader('Set-Cookie') or ''
    if sc.startswith('__Host-hispa=') and len(sc.split(';')[0]) == 77: gal = sc.split(';')[0][13:]
    return json.loads(x)
j = api('entra', {'usuario': 'anamaria', 'clave': 'Clave-ñ€9x'})
j = api('entra-2fa', {'pend': j['datos']['pend'], 'codigo': totp(sec)})
csrf = j['datos']['csrf']
print(api('web-crea', {'dominio': 'ejemplo.es', 'www': 'si', 'php': 'si'})['texto'])
print(api('web-crea', {'dominio': 'tienda.ejemplo.es', 'www': 'no', 'php': 'no'})['texto'])
print(api('web-cambia', {'dominio': 'tienda.ejemplo.es', 'redir': 'https://ejemplo.es/tienda'})['texto'])
print(api('archivo-escribe', {'ruta': 'ejemplo.es/publico/contacto.php', 'texto': '<?php echo "hola"; ?>\n'})['texto'])
E
# (el código de la preparación ya se ha usado: capturas.js espera al siguiente)
sleep $((31 - $(date +%s) % 30))
timeout 600 node "$AQUI/capturas.js" "http://127.0.0.1:$P2" "$SEC" "$S" > "$A/capturas.txt" 2>&1
r=$?
para_grupos
echo "capturas: $(ls "$S"/*.png 2> /dev/null | wc -l) en $S (node: $r)"
[ $r = 0 ] || tail -5 "$A/capturas.txt"
