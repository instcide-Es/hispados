#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/panel/pruebas/pruebas_panel.sh SALIDA - el Panel
# Hispa en el anfitrión (Linux, sin root; docs/64/PANEL.md):
#   - las piezas (prueba_unidad.c): SHA-1, HMAC-SHA1, base32, TOTP con los
#     vectores del RFC 6238, la ventana y la repetición, el analizador de HTTP
#     con peticiones malas, las rutas de Archivos, el crontab, los dominios;
#   - de punta a punta (prueba_panel.py): el gestor (SERVICIO), el ayudante y
#     PANELD de verdad: entrar (contraseña, alta del 2FA con el código de la
#     consola, QR leído con zbarimg, TOTP), CSRF, Origin, sesiones, Inicio,
#     Servicios, Registros, Cortafuegos (de mentira: archivos), Webs,
#     Archivos, Tareas, el 2FA reciente, los códigos de recuperación, salir y
#     los vetos (por el socket del nginx del panel, con su IP; también IPv6
#     por /64); y lo de la auditoría del panel (srv-c): A1 (el nginx del
#     panel aparte, el webs/_panel de antes fuera, el open_basedir de cada
#     web), M1, M3, M4, M6, B1, B3, B5 y B8;
#   - CRON (una tarea de verdad), una copia de una web (tar), las bases de
#     datos con un MARIADB de mentira (lo que se le pide) e importar de un
#     aaPanel (su default.db hecho con sqlite3);
#   - (E0) las cuentas: «cambiar mi contraseña» con el cerrojo de la base y a
#     la vez que USUARIOS (prueba_panel.py), y lo que el panel guarda por el
#     nombre de la cuenta (el 2FA, las IP de siempre): pruebas_cuentas.sh;
#   - (mTLS) entrar con certificado de cliente: pruebas_mtls.sh (con el NGINX
#     del paquete de verdad si está: NGINX_PAQ, o build/paquetes/nginx/...).
# Lo que arranca, en su grupo (setsid) y se para con kill -- -PGID.
# Última línea: «panel-anfitrion: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(dirname "$AQUI")
SRV=$(dirname "$P")
R=$(cd "$SRV/../../../.." && pwd)
A=${1:?uso: pruebas_panel.sh SALIDA}
rm -rf "$A"; mkdir -p "$A"; A=$(cd "$A" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
GRUPOS=""
para_grupos() { local g; for g in $GRUPOS; do [ "$g" -gt 1 ] 2> /dev/null && kill -- -"$g" 2> /dev/null; done; GRUPOS=""; }
trap para_grupos EXIT
lanza() { local l=$1; shift; setsid "$@" > "$l" 2>&1 < /dev/null & PG=$!; GRUPOS="$GRUPOS $PG"; }
espera() { local i; for i in $(seq 1 $(($3 * 5))); do grep -aqE -- "$2" "$1" 2> /dev/null && return 0; sleep 0.2; done; return 1; }
echo "== el Panel Hispa, en el anfitrión =="

# ---- compilar ----
U=$R/castel/nucleo64/programas/usuarios; MC=$R/terceros/monocypher; SQ=$R/terceros/sqlite
W="-Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -Wno-format-zero-length -Wno-sign-compare"
mkdir -p "$A/bin" "$A/o"
python3 -I "$P/haz_estatico.py" "$P/estatico" "$A/o/estatico.c"
nice gcc -O1 -w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION=1 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DQS=0 -c "$SQ/sqlite3.c" -o "$A/o/sqlite3.o"
# shellcheck disable=SC2086
if nice gcc -std=gnu11 -O2 $W -I"$P" -I"$U" -I"$MC" -I"$SQ" -DCU_BASE="\"$A/casa/.hispa/usuarios\"" -o "$A/bin/PANEL" \
     "$P"/panel.c "$P"/paneld.c "$P"/ayudante.c "$P"/ayu_sis.c "$P"/ayu_webs.c "$P"/ayu_mas.c "$P"/ayu_cliente.c "$P"/util.c "$P"/totp.c "$P"/qr.c "$P"/primera.c "$A/o/estatico.c" \
     "$U/cuentas.c" "$MC/monocypher.c" "$A/o/sqlite3.o" -lm 2> "$A/cc.txt" \
   && nice gcc -std=gnu11 -O2 $W -I"$P" -o "$A/unidad" "$AQUI/prueba_unidad.c" "$P/util.c" "$P/totp.c" "$P/qr.c" 2>> "$A/cc.txt" \
   && nice gcc -std=gnu11 -O2 -I"$U" -I"$MC" -o "$A/haz_phc" "$AQUI/haz_phc.c" "$U/cuentas.c" "$MC/monocypher.c" 2>> "$A/cc.txt" \
   && nice gcc -std=gnu11 -O2 -I"$U" -I"$MC" -DCU_PRUEBA -DCU_CASA="\"$A/casa\"" -o "$A/bin/USUARIOS" "$U/usuarios.c" "$U/cuentas.c" "$MC/monocypher.c" 2>> "$A/cc.txt" \
   && nice gcc -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation -o "$A/bin/SERVICIO" "$SRV/servicio.c" 2>> "$A/cc.txt"; then
  if grep -qE "servidor/(panel/[a-z_/]*|servicio)\.c:.*warning" "$A/cc.txt"; then ko "[compilar] avisos: $(grep -E 'servidor/(panel/[a-z_/]*|servicio)\.c:.*warning' "$A/cc.txt" | head -3 | paste -sd ' ')"
  else ok "[compilar] PANEL (y las piezas de la prueba) sin avisos (gcc $W)"; fi
else ko "[compilar] $(grep -m3 error "$A/cc.txt" | paste -sd ' ')"; echo "panel-anfitrion: $BIEN bien, $((MAL)) mal"; exit 1; fi

# ---- las piezas ----
u=$("$A/unidad"); echo "$u" | grep "MAL" ; nu=$(echo "$u" | tail -1)
if [ "$nu" = "$(echo "$nu" | grep -E '^unidad: [0-9]+ bien, 0 mal$')" ]; then ok "[piezas] $nu (SHA-1, HMAC-SHA1, base32, TOTP del RFC 6238, la ventana y la repetición, 30 peticiones HTTP, rutas, crontab, dominios, QR)"
else ko "[piezas] $nu"; fi

# ---- la casa de la prueba ----
C=$A/casa
mkdir -p "$C/.hispa/servicios" "$C/.servicios/panel" "$A/reg" "$A/webs" "$A/srv"
CL='Clave-ñ€9x'
{ echo "anamaria:1000:1:Ana María:$("$A/haz_phc" "$CL")"; echo "pepe:1001:0:Pepe:$("$A/haz_phc" "$CL")"; } > "$C/.hispa/usuarios"
printf 'orden=/bin/sleep 100000\ndescripcion=El eco de la prueba\n' > "$A/srv/eco.servicio"
printf 'orden=/bin/sleep 100000\ndescripcion=Otro\n' > "$A/srv/otro.servicio"
printf 'activo=si\nping=si\ntunel=confia\nabrir=22/tcp:todos\nvetos=0\n' > "$A/cf-lee.txt"
export HISPA_PANEL_PRUEBA=1 HISPA_CASA=$C HISPA_PANEL_SOCK=$C/.servicios/panel/ayudante.sock HISPA_PANEL_WEBS=$A/webs HISPA_SERV_REGISTRO=$A/reg \
  HISPA_PROGS=$A/bin HISPA_PANEL_CORTAFUEGOS=$A/cf.txt HISPA_PANEL_CORTAFUEGOS_LEE=$A/cf-lee.txt HISPA_PANEL_CRON=$A/cron.txt \
  HISPA_PANEL_FRESCO_S=12 HISPA_PANEL_MARIADB_CNF=$A/root.cnf HISPA_PANEL_SHELL=/bin/sh HISPA_PANEL_SERVICIOS=$A/srv
# [auditoría A1] lo de antes: webs/_panel (del uid de PHP), con su clave; al
# arrancar, el ayudante lo quita (a la papelera de las webs, sin la clave)
mkdir -p "$A/webs/_panel/certificado"
printf 'server { listen 8443 ssl; }\n' > "$A/webs/_panel/sitio.conf"
printf 'clave-vieja\n' > "$A/webs/_panel/certificado/clave.pem"
# (07/12/2026, lo abierto del P1) una web de antes, con su sitio.conf dentro
# (del uid de PHP) y su panel.txt: al arrancar, sus ajustes y su «server» pasan
# a donde solo escribe uid 0, y el sitio.conf de dentro, fuera
mkdir -p "$A/webs/vieja.es/publico" "$A/webs/vieja.es/certificado"
printf 'php=si\nwww=si\nhttps=no\nredir=\n' > "$A/webs/vieja.es/panel.txt"
printf 'server { listen 8443 ssl; server_name panel; }\n' > "$A/webs/vieja.es/sitio.conf"
export HISPA_SERV_DIRS=$A/srv HISPA_SERV_ESTADO=$A/estado HISPA_SERV_CONTROL=$A/ctl HISPA_SERV_PUBLICO=$A/pub HISPA_SERV_SIN_SERIE=1 HISPA_SERV_PRUEBA=1 HISPA_SERV_ADMIN_UID=$(id -u)
mkdir -p "$A/estado"
lanza "$A/gestor.txt" "$A/bin/SERVICIO" --gestor
espera "$A/gestor.txt" "«otro» arranca" 15
lanza "$A/ayudante.txt" "$A/bin/PANEL" --ayudante
espera "$A/ayudante.txt" "el ayudante del panel, en" 30
P1=$((20000 + RANDOM % 20000)); P2=$((P1 + 1))
lanza "$A/paneld.txt" "$A/bin/PANEL" --servicio --puerto "$P1" --directo "127.0.0.1:$P2"
if espera "$A/paneld.txt" "el panel, en marcha .*nginx por $C/.servicios/panel/nginx.sock, solo del uid $(id -u)" 15 && grep -q -- "--puerto: también por TCP en 127.0.0.1:$P1 (solo para pruebas)" "$A/paneld.txt" && grep -q "solo para el uid" "$A/ayudante.txt" \
   && [ -S "$C/.servicios/panel/nginx.sock" ] && [ "$(stat -c %a "$C/.servicios/panel/nginx.sock")" = 600 ]; then
  ok "[arranque] el gestor, el ayudante (su socket, solo para un uid) y PANELD (127.0.0.1:$P1 y, con --directo, :$P2; el nginx del panel, por su socket de Unix 0600, solo de su uid)"
else ko "[arranque] $(tail -2 "$A/ayudante.txt" "$A/paneld.txt" | paste -sd ' ')"; fi
pv=$(ls -d "$A/webs/.papelera/_panel-"* 2> /dev/null | head -1)
if [ ! -e "$A/webs/_panel" ] && [ -n "$pv" ] && [ -f "$pv/sitio.conf" ] && [ ! -e "$pv/certificado/clave.pem" ] && grep -q "^panel_nginx=si" "$C/.hispa/panel/pendiente.txt" \
   && grep -q "webs/_panel (el nginx del panel de antes" "$A/ayudante.txt"; then
  ok "[auditoría A1] al arrancar, el webs/_panel de antes (del uid de PHP), fuera: a la papelera de las webs sin su clave; el nginx del panel, pendiente de hacerse en su sitio"
else ko "[auditoría A1] webs/_panel: $(ls -la "$A/webs" "$pv" 2>&1 | paste -sd ' ' | cut -c1-300)"; fi
# (07/12/2026) lo abierto del P1: los «server» de las webs, fuera de su alcance
NW=$C/.conf/nginx-webs
if [ ! -e "$A/webs/vieja.es/sitio.conf" ] && [ -f "$NW/vieja.es.conf" ] && grep -q "server_name vieja.es www.vieja.es;" "$NW/vieja.es.conf" \
   && ! grep -q "8443" "$NW/vieja.es.conf" && grep -q "fastcgi_pass 127.0.0.1:9000;" "$NW/vieja.es.conf" \
   && [ "$(stat -c %a "$NW")" = 755 ] && [ "$(stat -c %a "$NW/vieja.es.conf")" = 644 ] \
   && [ "$(stat -c %a "$C/.hispa/panel/webs/vieja.es.txt")" = 600 ] && grep -q "^php=si$" "$C/.hispa/panel/webs/vieja.es.txt" \
   && grep -q "^vieja.es.conf [0-9a-f]\{64\}$" "$C/.hispa/panel/nginx-webs.hash" && grep -q "sitio.conf de dentro de las webs, quitados" "$A/ayudante.txt"; then
  ok "[P1, webs] al arrancar, una web de antes: sus ajustes (de su panel.txt) a .hispa/panel/webs (600), su «server» a .conf/nginx-webs (755/644, sin el «listen 8443» que traía) con su BLAKE2b apuntado; el sitio.conf de dentro de la web, fuera"
else ko "[P1, webs] al arrancar: $(ls -la "$NW" "$A/webs/vieja.es" 2>&1 | paste -sd ' ' | cut -c1-400)"; fi
if grep -q "^reserva=8443/tcp:150$" "$A/cf.txt" && grep -q "^reserva=8089/tcp:150$" "$A/cf.txt" && grep -q "los puertos 8443 y 8089, reservados para el nginx del panel (uid 150)" "$A/ayudante.txt"; then
  ok "[P1, puertos] al arrancar, el ayudante reserva en el núcleo el 8443 y el 8089 para el nginx del panel («reserva=8443/tcp:150»)"
else ko "[P1, puertos] $(grep reserva "$A/cf.txt" | paste -sd ' ') | $(grep -i reserv "$A/ayudante.txt" | tail -2 | paste -sd ' ')"; fi

# ---- de punta a punta ----
timeout 600 python3 -I "$AQUI/prueba_panel.py" anfitrion "http://127.0.0.1:$P2" "$A" "$A/bin/PANEL" > "$A/py.txt" 2>&1
grep -E "^  (bien|MAL)" "$A/py.txt"
BIEN=$((BIEN + $(grep -c "^  bien" "$A/py.txt"))); MAL=$((MAL + $(grep -c "^  MAL" "$A/py.txt")))
grep -q "^panel: " "$A/py.txt" || { ko "[punta a punta] no acaba: $(tail -5 "$A/py.txt" | paste -sd ' ' | cut -c1-600)"; }
S2=$(sed -n 's/^anamaria:\([A-Z2-7]*\):.*/\1/p' "$C/.hispa/panel/2fa.txt")
if grep -qF -e "$CL" -e "mala-mala" "$A/ayudante.txt" "$A/paneld.txt" || { [ -n "$S2" ] && grep -qF "$S2" "$A/ayudante.txt" "$A/paneld.txt"; }; then ko "[registro] una contraseña o el secreto del 2FA salen en el registro"
else ok "[registro] ni las contraseñas ni los códigos salen en los registros del ayudante y de PANELD ($(wc -l < "$A/ayudante.txt") líneas)"; fi

# ---- CRON: la tarea de cada minuto ----
lanza "$A/cron.log" "$A/bin/PANEL" --cron
for _ in $(seq 1 70); do [ -f "$A/cron-hecho" ] && break; sleep 1; done
if [ -f "$A/cron-hecho" ] && grep -q "tarea (proceso [0-9]*, como root): \* \* \* \* \* root /usr/bin/touch" "$A/cron.log"; then
  ok "[CRON] la tarea «* * * * * root /usr/bin/touch ...» (puesta desde el panel) se hace en el minuto"
else ko "[CRON] $(tail -3 "$A/cron.log" | paste -sd ' ')"; fi

# ---- una copia de una web ----
printf '# copias\nweb-diaria|web:ejemplo.es|15 3 * * *|2\n' > "$C/.hispa/panel/copias.txt"
for i in 1 2 3; do "$A/bin/PANEL" --copia web-diaria > "$A/copia$i.txt" 2>&1; sleep 1.1; done
n=$(ls "$C/copias" 2> /dev/null | grep -c '^web-diaria-.*\.tar$')
t=$(ls "$C/copias"/web-diaria-*.tar 2> /dev/null | tail -1)
if [ "$n" = 2 ] && tar tf "$t" 2> /dev/null | grep -q "^publico/index.html$" && tar tf "$t" | grep -q "^panel.txt$" && tar xOf "$t" publico/binario.bin | cmp -s - "$A/webs/ejemplo.es/publico/binario.bin"; then
  ok "[copias] «PANEL --copia web-diaria» tres veces: un tar de la web (tar lo lee; el binario, igual) y se guardan 2 (guardar=2)"
else ko "[copias] $n | $(cat "$A/copia3.txt" | paste -sd ' ')"; fi

# ---- [auditoría A1] el nginx del panel: «PANEL nginx» (la acción panel-nginx)
# con un NGINX de mentira (apunta lo que se le pide; como servicio, duerme) y
# el openssl del anfitrión ----
NP=$C/.servicios/nginx-panel; NC=$C/.conf/nginx-panel/nginx.conf
cat > "$A/bin/NGINX" <<E
#!/bin/sh
printf '%s\n' "\$*" >> "$A/nginx-llamadas.txt"
case " \$* " in *" -t "*|*" -s "*) exit 0 ;; esac
exec /bin/sleep 600
E
printf '#!/bin/sh\nexec %s "$@"\n' "$(command -v openssl)" > "$A/bin/OPENSSL"
chmod +x "$A/bin/NGINX" "$A/bin/OPENSSL"
"$A/bin/PANEL" nginx > "$A/nginx1.txt" 2>&1
# (el gestor lo arranca al leer su .servicio: con un plazo)
for _ in $(seq 1 30); do sv=$("$A/bin/SERVICIO" estado nginx-panel 2>&1); grep -q "en marcha" <<< "$sv" && break; sleep 0.5; done
if grep -q "El panel, detrás de su nginx" "$A/nginx1.txt" && [ -f "$NC" ] && grep -qF "proxy_pass http://unix:$C/.servicios/panel/nginx.sock:;" "$NC" \
   && grep -qF "ssl_certificate_key $NP/clave.pem;" "$NC" && grep -qF "proxy_set_header X-Real-IP \$remote_addr;" "$NC" && ! grep -q "X-Hispa-Nginx\|/webs" "$NC" \
   && openssl pkey -in "$NP/clave.pem" -noout 2> /dev/null && [ "$(openssl x509 -in "$NP/fullchain.pem" -noout -pubkey | sha256sum)" = "$(openssl pkey -in "$NP/clave.pem" -pubout | sha256sum)" ] \
   && grep -q "^usuario=panel$" "$A/srv/nginx-panel.servicio" && grep -qF "orden=NGINX -p $NP/ -c $NC" "$A/srv/nginx-panel.servicio" \
   && [ "$(tail -c 2 "$NC")" = "}" ] && [ "$(tr -cd '{' < "$NC" | wc -c)" = "$(tr -cd '}' < "$NC" | wc -c)" ] && grep -q "listen 127.0.0.1:8089;" "$NC" \
   && grep -qF -- "-t -p $NP/ -c $NC" "$A/nginx-llamadas.txt" && grep -qF -- "-s reload -p $NP/ -c $NC" "$A/nginx-llamadas.txt" && grep -q "en marcha" <<< "$sv"; then
  ok "[auditoría A1] el nginx del panel, aparte: su configuración en $C/.conf/nginx-panel (de root; sin secretos: a PANELD por el socket de Unix y X-Real-IP), su clave y su certificado (EC, el par bueno) en su carpeta (del uid «panel»), su .servicio (usuario=panel), nginx -t y -s reload, y el gestor lo tiene en marcha"
else ko "[auditoría A1] el nginx del panel: $(tail -3 "$A/nginx1.txt" | paste -sd ' ' | cut -c1-300) | $(head -3 "$A/nginx-llamadas.txt" 2> /dev/null | paste -sd '|') | $sv"; fi
# (28/12/2026, visto en el cx23) el tope de las dos subidas en nginx, el de PANELD (32 MB + 1 KB):
# antes 33m, y entre los dos PANELD cortaba y nginx daba 502; ahora, más que eso, 413 en JSON
if [ "$(grep -c 'client_max_body_size 33555456;' "$NC")" = 4 ] && ! grep -q 'client_max_body_size 33m' "$NC" \
   && [ "$(grep -c 'error_page 413 = @hispa_sube_413;' "$NC")" = 2 ] && grep -qF '"texto":"Demasiado grande (32 MB como mucho)."' "$NC"; then
  ok "[cx23] el nginx del panel corta las dos subidas en 32 MB + 1 KB (lo que lee PANELD), con un 413 en JSON: sin el 502 de entre los dos topes"
else ko "[cx23] el tope de las subidas en el nginx del panel: $(grep -n 'client_max_body_size\|error_page 413' "$NC" | paste -sd '|' | cut -c1-300)"; fi
# lo que PHP (uid «web») puede tocar: las webs, su open_basedir de fuera, y las carpetas de «web»
# (nginx, php-fpm, acme); el núcleo decide el dueño por la ruta: nada del panel puede estar ahí
fuera=1
for f in "$NC" "$NP/clave.pem" "$NP/fullchain.pem"; do
  for d in "$A/webs/" "$C/.servicios/nginx/" "$C/.servicios/php-fpm/" "$C/.servicios/acme/"; do case "$f" in "$d"*) fuera=0 ;; esac; done
done
if [ $fuera = 1 ] && [ -z "$(find "$A/webs" -name 'clave.pem' -o -name 'nginx.secreto' 2> /dev/null)" ] && [ ! -e "$C/.hispa/panel/nginx.secreto" ] \
   && [ "$(stat -c %a "$C/.conf/nginx-panel")" = 755 ] && [ "$(stat -c %a "$NC")" = 644 ] && [ "$(stat -c %a "$NP/clave.pem")" = 600 ]; then
  ok "[auditoría A1] ni la configuración ni la clave ni el certificado del panel están donde llega PHP (las webs, nginx, php-fpm, acme: el uid «web»); ninguna clave ni marca en las webs; la configuración, 0644 en una carpeta 0755 de root; la clave, 0600"
else ko "[auditoría A1] dónde está lo del panel: $fuera | $(find "$A/webs" -name 'clave.pem' 2> /dev/null | head -2)"; fi
# antes de cada recarga, el ayudante mira que la configuración sea la suya (su BLAKE2b)
printf '    # cambiada por otro\n' >> "$NC"
"$A/bin/PANEL" nginx > "$A/nginx2.txt" 2>&1
if grep -q "no es la que escribió el ayudante" "$A/nginx2.txt" && ! grep -q "cambiada por otro" "$NC" && grep -q "El panel, detrás de su nginx" "$A/nginx2.txt"; then
  ok "[auditoría A1] la configuración del nginx del panel cambiada por otro: antes de recargar, el ayudante lo ve (su BLAKE2b no es el apuntado) y la rehace"
else ko "[auditoría A1] el hash de la configuración: $(paste -sd ' ' "$A/nginx2.txt" | cut -c1-300)"; fi
# (28/12/2026, lo visto en el cx23) lo abierto que cuenta «PANEL nginx» sale de
# lo que dice el cortafuegos del núcleo, no de lo guardado: sin el 8443,
# «cerrado»; con 8443 a todos, «desde cualquier sitio»; por el túnel, Tailscale
cp "$A/cf-lee.txt" "$A/cf-lee.antes"
printf 'abrir=8443/tcp:todos\n' >> "$A/cf-lee.txt"
"$A/bin/PANEL" nginx > "$A/nginx3.txt" 2>&1
sed -i 's|^abrir=8443/tcp:todos$|abrir=8443/tcp:tunel|' "$A/cf-lee.txt"
"$A/bin/PANEL" nginx > "$A/nginx4.txt" 2>&1
cp "$A/cf-lee.antes" "$A/cf-lee.txt"
if grep -q "puerto 8443 (ahora, según el cortafuegos: cerrado; se abre con «PANEL desde»)" "$A/nginx2.txt" \
   && grep -q "puerto 8443 (ahora, según el cortafuegos: desde cualquier sitio (Internet); se cambia con «PANEL desde»)" "$A/nginx3.txt" \
   && grep -q "puerto 8443 (ahora, según el cortafuegos: solo por Tailscale (o WireGuard); se cambia" "$A/nginx4.txt" && ! grep -qh "solo por Tailscale" "$A/nginx2.txt" "$A/nginx3.txt"; then
  ok "[cx23] «PANEL nginx» cuenta lo abierto según el cortafuegos del núcleo (/dev/cortafuegos), no lo guardado: cerrado, a todos y por el túnel, cada uno con su texto"
else ko "[cx23] lo abierto en «PANEL nginx»: $(grep -h 'puerto 8443' "$A/nginx2.txt" "$A/nginx3.txt" "$A/nginx4.txt" | cut -c1-200 | paste -sd '|')"; fi
# la huella del certificado del panel (PANEL huella): la de openssl
h1=$("$A/bin/PANEL" huella | sed -n 's/^  //p'); h2=$(openssl x509 -noout -fingerprint -sha256 -in "$NP/fullchain.pem" | cut -d= -f2)
if [ -n "$h1" ] && [ "$h1" = "$h2" ]; then ok "[huella] «PANEL huella»: la SHA-256 del certificado del nginx del panel, la misma que da openssl ($h1)"
else ko "[huella] «$h1» y openssl «$h2»"; fi
# (PV-3) sin poder leer el certificado (una cuenta, en el servidor), la de
# huella.txt: solo si la carpeta y el archivo son del administrador, nadie más
# puede escribirlos, no es un enlace y la línea es una huella entera
HT=$C/.conf/nginx-panel/huella.txt; ph() { "$A/bin/PANEL" huella 2> /dev/null | sed -n 's/^  //p'; }
chmod 000 "$NP/fullchain.pem"
pv3=""
[ "$(stat -c %a "$HT" 2> /dev/null)" = 644 ] && [ "$(ph)" = "$h2" ] || pv3="$pv3 buena«$(ph)»"
chmod 664 "$HT"; [ -z "$(ph)" ] || pv3="$pv3 664"; chmod 644 "$HT"
chmod 775 "$C/.conf/nginx-panel"; [ -z "$(ph)" ] || pv3="$pv3 carpeta775"; chmod 755 "$C/.conf/nginx-panel"
chmod 775 "$C/.conf"; [ -z "$(ph)" ] || pv3="$pv3 conf775"; chmod 755 "$C/.conf"
cp "$HT" "$A/huella.bien"
tr 'A-F' 'a-f' < "$A/huella.bien" > "$HT"; [ -z "$(ph)" ] || pv3="$pv3 minúsculas"
sed 's/:/-/5' "$A/huella.bien" > "$HT"; [ -z "$(ph)" ] || pv3="$pv3 guion"
printf '%s' "$(cat "$A/huella.bien")" > "$HT"; [ -z "$(ph)" ] || pv3="$pv3 sin-salto"
{ cat "$A/huella.bien"; echo "Y ESTO"; } > "$HT"; [ -z "$(ph)" ] || pv3="$pv3 de-más"
cp "$A/huella.bien" "$A/huella.otra"; rm -f "$HT"; ln -s "$A/huella.otra" "$HT"; [ -z "$(ph)" ] || pv3="$pv3 enlace"
rm -f "$HT"; cp "$A/huella.bien" "$HT"; chmod 644 "$HT"
[ "$(ph)" = "$h2" ] || pv3="$pv3 otra-vez«$(ph)»"
chmod 644 "$NP/fullchain.pem"
if [ -z "$pv3" ]; then
  ok "[huella] PV-3: sin poder leer el certificado, «PANEL huella» enseña la de huella.txt (0644 en carpetas 0755 del administrador) y no la enseña si el archivo o una carpeta se puede escribir por otros, si no es una huella entera (minúsculas, otro separador, sin salto, con algo de más) o si es un enlace"
else ko "[huella] PV-3: se enseña cuando no debía (o no cuando sí):$pv3"; fi
# [auditoría A1] el open_basedir de cada web: /casa/.conf/php/webs.ini, una sección [PATH=] por web
WI=$C/.conf/php/webs.ini
if [ -f "$WI" ] && grep -qF "[PATH=$A/webs/ejemplo.es]" "$WI" && grep -qF "open_basedir = \"$A/webs/ejemplo.es/:/autoridades.pem\"" "$WI" \
   && grep -qF "session.save_path = \"$A/webs/ejemplo.es/.sesiones\"" "$WI" && [ -d "$A/webs/ejemplo.es/.sesiones" ] && ! grep -q "_panel\|papelera" "$WI" \
   && [ "$(stat -c %a "$C/.conf/php")" = 755 ] && [ "$(stat -c %a "$WI")" = 644 ]; then
  ok "[auditoría A1] el open_basedir de cada web: webs.ini (de root, 0644) con [PATH=webs/DOMINIO]: solo su carpeta, y sus sesiones y temporales dentro"
else ko "[auditoría A1] webs.ini: $(head -12 "$WI" 2> /dev/null | paste -sd '|' | cut -c1-400)"; fi

# ---- SFTPD (el subsistema sftp de SSHD) con el sftp de OpenSSH; y una copia mandada por SFTP ----
SSHD_DIR=$R/castel/nucleo64/programas/seguridad/ssh
if gcc -std=gnu11 -O2 -Wall -Wextra -o "$A/bin/SFTPD" "$SSHD_DIR/sftpd.c" 2> "$A/cc-sftpd.txt" && ! grep -q warning "$A/cc-sftpd.txt"; then
  ok "[sftp] SFTPD se compila sin avisos (gcc -Wall -Wextra)"
else ko "[sftp] SFTPD: $(head -3 "$A/cc-sftpd.txt" | paste -sd ' ')"; fi
# (H-4: SFTP enseña la ruta entera de la casa; «cd ..» falla, por eso «-cd»:
# con «cd» el sftp por lotes se paraba ahí y no seguía)
if command -v sftp > /dev/null; then
  S=$A/sftp; mkdir -p "$S/casa/sub" "$S/fuera"; echo secreto > "$S/fuera/no.txt"; echo hola > "$S/casa/hola.txt"; ln -s ../fuera "$S/casa/enlace"
  head -c 300000 /dev/urandom > "$S/grande.bin"
  cat > "$S/b.txt" <<E
pwd
put $S/grande.bin
get grande.bin $S/vuelto.bin
mkdir nueva
rename hola.txt nueva/hola2.txt
ls nueva
-get ../fuera/no.txt $S/robado1.txt
-get /../../fuera/no.txt $S/robado2.txt
-get enlace/no.txt $S/robado3.txt
-cd ..
pwd
rm grande.bin
rmdir sub
-symlink nueva x
ls -l
E
  timeout 60 sftp -D "env HOME=$S/casa $A/bin/SFTPD" -b "$S/b.txt" > "$S/sal.txt" 2>&1
  if cmp -s "$S/grande.bin" "$S/vuelto.bin" && [ -f "$S/casa/nueva/hola2.txt" ] && [ ! -e "$S/casa/grande.bin" ] && [ ! -d "$S/casa/sub" ] \
     && ! ls "$S"/robado* > /dev/null 2>&1 && [ "$(grep -cxF "Remote working directory: $S/casa" "$S/sal.txt")" = 2 ] \
     && grep -q "Operation unsupported" "$S/sal.txt"; then
    ok "[sftp] el sftp de OpenSSH $(ssh -V 2>&1 | cut -d, -f1 | cut -d_ -f2) contra SFTPD: subir y bajar 300 KB iguales, mkdir, rename, rm, rmdir; la casa, con su ruta entera (H-4), y «cd ..» no sale de ella; con «..», «/../..» o un enlace hacia fuera, nada; symlink, no"
  else ko "[sftp] $(grep -vE '^sftp>' "$S/sal.txt" | head -6 | paste -sd '|' | cut -c1-400) | $(ls "$S"/robado* 2>&1 | head -2)"; fi
  mkdir -p "$A/remoto/copias"
  printf '# copias\nweb-fuera|web:ejemplo.es|15 3 * * *|2|sftp:copias@otro.ejemplo.es:22:/copias\n' > "$C/.hispa/panel/copias.txt"
  HISPA_PANEL_SFTP=$A/bin/SFTPD HISPA_PANEL_SFTP_CASA=$A/remoto "$A/bin/PANEL" --copia web-fuera > "$A/copia-sftp.txt" 2>&1
  l=$(ls "$C/copias"/web-fuera-*.tar 2> /dev/null | tail -1)
  if [ -n "$l" ] && cmp -s "$l" "$A/remoto/copias/$(basename "$l")" && grep -q "por SFTP" "$A/copia-sftp.txt"; then
    ok "[copias] a otro servidor: «PANEL --copia» manda el tar por SFTP (el cliente del panel, protocolo 3) y llega igual ($(stat -c %s "$l") octetos)"
  else ko "[copias] por SFTP: $(cat "$A/copia-sftp.txt" | paste -sd ' ' | cut -c1-300)"; fi
else echo "  (sin el sftp de OpenSSH: la prueba de SFTPD se salta)"; fi

# ---- bases de datos: lo que se le pide a MARIADB ----
cat > "$A/bin/MARIADB" <<E
#!/bin/sh
for a in "\$@"; do printf '%s\n' "\$a"; done >> "$A/mariadb.txt"
echo ---- >> "$A/mariadb.txt"
case "\$*" in *schemata*) printf 'tienda\t16384\n';; esac
exit 0
E
chmod +x "$A/bin/MARIADB"
# (las bases y la importación, por un navegador que entra con un código de recuperación nuevo)
CODS=$(timeout 30 "$A/bin/PANEL" 2fa anamaria 2>&1 | grep -E '^  [a-z0-9]{5}-[a-z0-9]{5}$' | tr -d ' ')
SEC=$(sed -n 's/^anamaria:\([A-Z2-7]*\):.*/\1/p' "$C/.hispa/panel/2fa.txt")
c1=$(echo "$CODS" | sed -n 1p); c2=$(echo "$CODS" | sed -n 2p)
if [ "$(echo "$CODS" | wc -l)" = 10 ] && [ -n "$SEC" ]; then ok "[consola] «PANEL 2fa anamaria»: el secreto nuevo, el QR en texto y 10 códigos de recuperación"
else ko "[consola] PANEL 2fa: $(echo "$CODS" | wc -l) códigos"; fi
cat > "$A/mas.py" <<'E'
import sys, os, json, http.client, urllib.parse, sqlite3
B, A, cod = sys.argv[1], sys.argv[2], sys.argv[3]
u = urllib.parse.urlparse(B)
gal = ''; csrf = ''
def api(acc, datos=None, cuerpo=None, consulta=None):
    global gal
    # (como el nginx del panel: por su socket de Unix, con TLS y la IP de siempre de la cuenta)
    c = http.client.HTTPConnection('localhost', timeout=60)
    c.sock = __import__('socket').socket(1, 1); c.sock.settimeout(60); c.sock.connect(A + '/casa/.servicios/panel/nginx.sock')
    h = {'Host': '%s:%d' % (u.hostname, u.port), 'Origin': 'https://%s:%d' % (u.hostname, u.port), 'X-Hispa-CSRF': csrf, 'X-Real-IP': '192.0.2.10'}
    if gal: h['Cookie'] = '__Host-hispa=' + gal
    if cuerpo is not None:
        h['Content-Type'] = 'application/octet-stream'; ruta = '/api/' + acc + '?' + urllib.parse.urlencode(consulta or {}); b = cuerpo
    else:
        h['Content-Type'] = 'application/x-www-form-urlencoded'; ruta = '/api/' + acc; b = urllib.parse.urlencode(datos or {}).encode()
    c.request('POST', ruta, body=b, headers=h); r = c.getresponse(); d = r.read()
    sc = r.getheader('Set-Cookie') or ''
    if sc.startswith('__Host-hispa=') and len(sc.split(';')[0]) == 13 + 64: gal = sc.split(';')[0][13:]
    return json.loads(d)
j = api('entra', {'usuario': 'anamaria', 'clave': 'Clave-ñ€9x'})
j = api('entra-2fa', {'pend': j['datos']['pend'], 'codigo': cod})
csrf = j['datos']['csrf']
print('entra', j['estado'])
j = api('base-restaura', {'copia': 'tienda-20261207-030000.sql'}); print('restaura', j['estado'], j['texto'])
j = api('base-restaura', {'copia': '../../.hispa/usuarios.sql'}); print('restaura-mala', j['estado'])
j = api('bases'); print('bases', j['estado'], json.dumps(j['datos']))
j = api('copia-pon', {'nombre': 'mala', 'que': 'web:ejemplo.es', 'cuando': '1 2 * * *', 'destino': 'sftp:a@b.es:22:/x;rm'}); print('destino-malo', j['estado'])
j = api('copia-pon', {'nombre': 'buena', 'que': 'web:ejemplo.es', 'cuando': '1 2 * * *', 'destino': 'sftp:copias@b.es:2222:/copias/hispa'}); print('destino-bueno', j['estado'])
j = api('base-crea', {'nombre': 'tienda', 'usuario': 'tendero'}); print('crea', j['estado'], j['datos'].get('clave', ''))
j = api('base-crea', {'nombre': "x`; DROP DATABASE mysql; --", 'usuario': 'a'}); print('crea-mala', j['estado'])
# un aaPanel de mentira
db = A + '/default.db'
if os.path.exists(db): os.unlink(db)
s = sqlite3.connect(db)
s.executescript("""CREATE TABLE sites (id INTEGER PRIMARY KEY, name TEXT, path TEXT, status TEXT);
CREATE TABLE domain (id INTEGER PRIMARY KEY, pid INTEGER, name TEXT, port INTEGER);
CREATE TABLE databases (id INTEGER PRIMARY KEY, name TEXT, username TEXT, password TEXT);
INSERT INTO sites VALUES (1, 'tienda.es', '/www/wwwroot/tienda.es', '1'), (2, 'mala;include /etc', '/x', '1'), (3, 'blog.com', '/www/wwwroot/blog.com', '1');
INSERT INTO domain VALUES (1, 1, 'tienda.es', 80), (2, 1, 'www.tienda.es', 80), (3, 3, 'blog.com', 80);
INSERT INTO databases VALUES (1, 'tienda_db', 'tienda_u', 'secreto'), (2, 'mal`db', 'x', 'y');""")
s.commit(); s.close()
d = open(db, 'rb').read()
j = api('importa', cuerpo=d, consulta={'aplica': 'no'}); print('mira', j['estado'], json.dumps(j['datos'], ensure_ascii=False))
j = api('importa', cuerpo=d, consulta={'aplica': 'si'}); print('importa', j['estado'], j['texto'])
j = api('importa', cuerpo=b'no soy sqlite' * 20, consulta={'aplica': 'no'}); print('basura', j['estado'], j['texto'])
# (28/12/2026, visto en el cx23) 32 MB y 512 octetos: PANELD los lee (hasta 1 KB más), importa dice que no
j = api('importa', cuerpo=bytes((32 << 20) + 512), consulta={'aplica': 'no'}); print('grande', j['estado'], j['texto'])
E
timeout 120 python3 -I "$A/mas.py" "http://127.0.0.1:$P2" "$A" "$c1" > "$A/mas.txt" 2>&1
if grep -q "^bases bien .*\"tienda\"" "$A/mas.txt" && grep -q "^crea bien [0-9a-f]\{32\}$" "$A/mas.txt" && grep -q "^crea-mala mal" "$A/mas.txt" \
   && grep -q 'CREATE DATABASE `tienda` CHARACTER SET utf8mb4' "$A/mariadb.txt" && grep -q "^--defaults-extra-file=$A/root.cnf$" "$A/mariadb.txt" && ! grep -q "DROP DATABASE mysql" "$A/mariadb.txt"; then
  if grep -q "^destino-malo mal" "$A/mas.txt" && grep -q "^destino-bueno bien" "$A/mas.txt" && grep -q "^buena|web:ejemplo.es|1 2 \* \* \*|7|sftp:copias@b.es:2222:/copias/hispa$" "$C/.hispa/panel/copias.txt"; then
    ok "[copias] un destino SFTP bueno, guardado; uno con «;rm», no"
  else ko "[copias] destino: $(grep destino "$A/mas.txt" | paste -sd '|')"; fi
  ok "[bases] la lista, crear «tienda» (usuario «tendero», contraseña al azar de 128 bits) con el cliente y su root.cnf; un nombre con «\`; DROP ...», no"
  if grep -q "^restaura bien" "$A/mas.txt" && grep -q "^restaura-mala mal" "$A/mas.txt" && grep -q "^source /casa/.servicios/mariadb/copias/tienda-20261207-030000.sql$" "$A/mariadb.txt"; then
    ok "[bases] restaurar una copia (una tarea: «source» con el cliente); una copia con «../» en el nombre, no"
  else ko "[bases] restaurar: $(grep restaura "$A/mas.txt" | paste -sd '|')"; fi
else ko "[bases] $(head -4 "$A/mas.txt" | paste -sd '|' | cut -c1-400)"; fi
if grep -q '^mira bien .*"nombre": "tienda.es".*"dominio": "tienda.es", "www": 1' "$A/mas.txt" && grep -q '"nombre": "mala;include /etc", "no"' "$A/mas.txt" \
   && grep -q '^importa bien Importado: 2 webs' "$A/mas.txt" && [ -f "$C/.conf/nginx-webs/tienda.es.conf" ] && grep -q "server_name tienda.es www.tienda.es;" "$C/.conf/nginx-webs/tienda.es.conf" \
   && [ -f "$A/webs/blog.com/publico/index.html" ] && grep -q '^basura mal' "$A/mas.txt" && grep -q 'CREATE DATABASE `tienda_db`' "$A/mariadb.txt"; then
  ok "[importar] un default.db de aaPanel (SQLite, leído en memoria por un hijo de solo leer): 3 webs (una con un nombre malo, fuera) y 2 bases (una mala, fuera); importadas tienda.es (con www) y blog.com, y la base tienda_db; algo que no es SQLite, no"
else ko "[importar] $(grep -E '^(mira|importa|basura)' "$A/mas.txt" | cut -c1-300 | paste -sd '|')"; fi
if grep -q '^grande mal Demasiado grande (32 MB como mucho).$' "$A/mas.txt"; then
  ok "[cx23] importar 32 MB y 512 octetos: «Demasiado grande» (el mismo tope que archivo-sube; antes lo intentaba leer como SQLite)"
else ko "[cx23] importar 32 MB y 512 octetos: $(grep -E '^grande' "$A/mas.txt" | cut -c1-200)"; fi
# ---- (E0, 29/12/2026) las cuentas y lo que el panel guarda por su nombre: pruebas_cuentas.sh ----
# shellcheck source=pruebas_cuentas.sh
. "$AQUI/pruebas_cuentas.sh"
# ---- (mTLS, 28/12/2026) entrar con certificado de cliente: pruebas_mtls.sh (con el NGINX del paquete, si está) ----
# shellcheck source=pruebas_mtls.sh
. "$AQUI/pruebas_mtls.sh"
para_grupos
echo "panel-anfitrion: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
