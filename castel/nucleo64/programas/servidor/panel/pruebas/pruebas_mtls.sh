# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/panel/pruebas/pruebas_mtls.sh - entrar al panel
# con certificado de cliente (mTLS, docs/64/PANEL.md §16), en el anfitrión. NO
# se corre sola: la lee pruebas_panel.sh al final («. pruebas_mtls.sh»), con
# su casa, su ayudante, su PANELD y sus ok/ko.
#   - siempre: la autoridad (ADMIN PANEL cliente ca: dueño y permisos, CA:TRUE
#     y pathlen:0), emitir (el .p12 en la casa de la cuenta, 0600, con su clave
#     una vez; EKU clientAuth, CA:FALSE, P-256; «compatible» con 3DES), los CN
#     raros y las cuentas que no son de administrador, no; la lista; los modos
#     en la configuración del nginx del panel; y el ayudante, aunque nginx no
#     pidiera el certificado (por TCP), no deja entrar sin él en «exigido»;
#   - con el NGINX del paquete (NGINX_PAQ, o build/paquetes/nginx/paq/prog/NGINX):
#     de verdad por HTTPS, en otros puertos: apagado = como antes; exigido: sin
#     certificado, ni la página (se cierra sin contestar); con uno bueno, sí; de
#     otra autoridad (con el mismo nombre), el del servidor, uno caducado y uno
#     revocado (tras recargar), no; solo TLS 1.3; sin reanudar sesiones; la
#     cabecera X-Hispa-Cliente que manda el cliente, nunca llega (tampoco por el
#     auth_request de las subidas); el certificado de otra cuenta, no; la sesión,
#     atada a su certificado (con otro, se cierra; revocado, se cierra sola); la
#     lista de revocados caducada o sin ella: no entra nadie (y al arrancar el
#     ayudante la pone al día); «fuera»; y tres mutantes de la configuración
#     (sin ssl_crl, verify optional, sin la cabecera) que alguna prueba caza.
M=$A/mtls; mkdir -p "$M"
CD=$C/.hispa/panel/clientes
PYM=$R/castel/nucleo64/programas/servidor/pruebas/prueba_mtls.py
NGX=${NGINX_PAQ:-$R/build/paquetes/nginx/paq/prog/NGINX}
[ -n "${OPENSSL_PAQ:-}" ] && printf '#!/bin/sh\nexec %s "$@"\n' "$OPENSSL_PAQ" > "$A/bin/OPENSSL"
mkdir -p "$C/anamaria" "$C/pepe"
pc() { "$A/bin/PANEL" cliente "$@" 2>&1; }
directo() {   # ACCION CUERPO [X-Hispa-Cliente]: a PANELD por TCP (sin nginx: la cabecera no se cree)
  python3 -I -c "
import http.client, json, sys
c = http.client.HTTPConnection('127.0.0.1', int(sys.argv[1]), timeout=30, source_address=('127.0.0.4', 0))
h = {'Origin': 'http://127.0.0.1:' + sys.argv[1], 'Content-Type': 'application/x-www-form-urlencoded'}
if len(sys.argv) > 4: h['X-Hispa-Cliente'] = sys.argv[4]
c.request('POST', '/api/' + sys.argv[2], body=sys.argv[3].encode(), headers=h)
r = c.getresponse(); j = json.loads(r.read())
print(r.status, j.get('estado'), j.get('texto'))" "$P2" "$@" 2>&1; }
espera_cuenta() {   # las pruebas de antes dejan a anamaria frenada (fallos a propósito): que pase la espera
  local k o n
  for k in 1 2 3 4 5 6; do
    o=$(directo entra "usuario=anamaria&clave=$CL"); n=$(sed -n 's/.*espera \([0-9]*\) segundos.*/\1/p' <<< "$o")
    [ -z "$n" ] && return 0
    sleep $((n + 1))
  done
}
echo "== el certificado de cliente (mTLS) =="
# (F-1) el panel, abierto solo al túnel en el cortafuegos del núcleo (lo de por omisión de
# «PANEL desde»): es lo único con lo que «fuera» exime
printf 'abrir=8443/tcp:tunel\n' >> "$A/cf-lee.txt"

# ---- la autoridad ----
o1=$(pc nuevo anamaria portatil); o2=$(pc modo exigido)
o3=$(pc ca); o4=$(pc ca)
if grep -q "aún no está la autoridad" <<< "$o1" && grep -q "aún no está la autoridad" <<< "$o2" && grep -q "^Hecha la autoridad" <<< "$o3" && grep -q "ya está hecha" <<< "$o4" \
   && [ "$(stat -c %a "$CD")" = 700 ] && [ "$(stat -c %a "$CD/ca.key")" = 600 ] && [ "$(stat -c %u "$CD/ca.key")" = "$(id -u)" ] \
   && openssl x509 -in "$CD/ca.pem" -noout -text | grep -q "CA:TRUE, pathlen:0" && openssl x509 -in "$CD/ca.pem" -noout -text | grep -q "Certificate Sign, CRL Sign" \
   && openssl pkey -in "$CD/ca.key" -noout -text 2> /dev/null | grep -q "NIST CURVE: P-256" \
   && cmp -s "$CD/ca.pem" "$C/.conf/nginx-panel/clientes-ca.pem" && [ "$(stat -c %a "$C/.conf/nginx-panel/clientes-ca.pem")" = 644 ] \
   && openssl crl -in "$C/.conf/nginx-panel/clientes.crl" -noout -CAfile "$CD/ca.pem" 2>&1 | grep -q "verify OK" && ! grep -q "BEGIN" <<< "$o3"; then
  ok "[mTLS] ADMIN PANEL cliente ca: la autoridad de este equipo (P-256, CA:TRUE con pathlen:0, solo firma certificados y listas), su clave en $CD (0700/0600, del administrador; no sale), su certificado y su lista de revocados (firmada por ella) a la vista del nginx del panel (644); otra vez, «ya está»; sin ella, ni emitir ni el modo exigido"
else ko "[mTLS] la autoridad: $(head -2 <<< "$o3" | paste -sd ' ' | cut -c1-200) | $(stat -c '%a %u' "$CD" "$CD/ca.key" 2>&1 | paste -sd ' ')"; fi
# ---- los nombres raros y las cuentas que no valen, al emitir ----
raros=""
for x in "ana;x portatil" "anamaria mo/vil" "anamaria Movil" "anamaria móvil" "anamaria -x" "anamaria a,CN=pepe" "anamaria 12345678901234567" "pepe portatil" "nadie portatil" "anamaria x dias=0" "anamaria x dias=9999" "anamaria x dias=3x"; do
  # shellcheck disable=SC2086
  o=$(pc nuevo $x); grep -q "^Hecho" <<< "$o" && raros="$raros «$x»"
done
o=$(pc nuevo anamaria "$(printf 'a\nb')"); grep -q "^Hecho" <<< "$o" && raros="$raros «salto»"
o=$(pc nuevo 'ana$(id)' x); grep -q "^Hecho" <<< "$o" && raros="$raros «\$(id)»"
if [ -z "$raros" ] && [ ! -s "$CD/index.txt" ] && grep -q "no vale como nombre del aparato" <<< "$(pc nuevo anamaria 'mo/vil')" && grep -q "no es una cuenta de administrador" <<< "$(pc nuevo pepe x)"; then
  ok "[mTLS] al emitir, los nombres raros no (con «;», «/», «,CN=», mayúsculas, acentos, un salto de línea, «\$(…)», de más de 16), ni una cuenta que no es de administrador o no existe, ni días fuera de 1-825: nada emitido"
else ko "[mTLS] nombres raros emitidos:$raros | index: $(head -c 200 "$CD/index.txt")"; fi
# ---- emitir ----
emite() {   # NOMBRE ARGS...: el .p12 a PEM (M/NOMBRE.crt y .key)
  local n=$1 o f k; shift
  o=$(pc nuevo "$@"); echo "$o" > "$M/$n.txt"
  f=$(sed -n 's/^  El archivo: \([^ ]*\.p12\).*/\1/p' <<< "$o"); k=$(sed -n 's/^  La clave del archivo (sale SOLO AHORA; apúntala): //p' <<< "$o")
  echo "$f" > "$M/$n.p12ruta"; echo "$k" > "$M/$n.clave"
  openssl pkcs12 -in "$f" -passin "pass:$k" -nodes -clcerts -nokeys 2> /dev/null | sed -n '/BEGIN/,/END/p' > "$M/$n.crt"
  openssl pkcs12 -in "$f" -passin "pass:$k" -nodes -nocerts 2> /dev/null | sed -n '/BEGIN/,/END/p' > "$M/$n.key"
}
emite portatil anamaria portatil; emite movil anamaria movil compatible dias=30; emite tableta anamaria tableta
fp=$(cat "$M/portatil.p12ruta"); tx=$(openssl x509 -in "$M/portatil.crt" -noout -text 2> /dev/null)
dias=$(( ( $(date -d "$(openssl x509 -in "$M/portatil.crt" -noout -enddate | cut -d= -f2)" +%s) - $(date +%s) ) / 86400 ))
cl=$(cat "$M/portatil.clave")
if [ -s "$M/portatil.crt" ] && [ -s "$M/portatil.key" ] && [ "$(dirname "$fp")" = "$C/anamaria" ] && [ "$(stat -c %a "$fp")" = 600 ] \
   && grep -q "Subject: CN=anamaria.portatil$" <<< "$tx" && grep -q "TLS Web Client Authentication" <<< "$tx" && ! grep -q "TLS Web Server" <<< "$tx" && grep -q "CA:FALSE" <<< "$tx" \
   && grep -q "NIST CURVE: P-256" <<< "$tx" && [ "$dias" -ge 363 ] && [ "$dias" -le 365 ] && openssl verify -CAfile "$CD/ca.pem" "$M/portatil.crt" 2>&1 | grep -q ": OK$" \
   && grep -qE '^[a-z2-9]{5}(-[a-z2-9]{5}){3}$' <<< "$cl" && ! grep -rqF -- "$cl" "$A/reg" "$A/ayudante.txt" "$CD" 2> /dev/null \
   && openssl pkcs12 -in "$(cat "$M/movil.p12ruta")" -passin "pass:$(cat "$M/movil.clave")" -info -noout 2>&1 | grep -q "3DES\|TripleDES" \
   && openssl pkcs12 -in "$fp" -passin "pass:$cl" -info -noout 2>&1 | grep -q "AES-256-CBC" && [ -z "$(ls "$CD/tmp")" ]; then
  ok "[mTLS] ADMIN PANEL cliente nuevo anamaria portatil: un .p12 en la casa de la cuenta (0600) con una clave al azar de 100 bits que sale una vez (no está en ningún registro ni en la autoridad); CN=anamaria.portatil, P-256, solo clientAuth, CA:FALSE, 365 días, firmado por la autoridad; el .p12 con AES-256 (y con «compatible», 3DES y SHA-1); nada en tmp/"
else ko "[mTLS] emitir: $(head -6 "$M/portatil.txt" | paste -sd '|' | cut -c1-400) | días $dias"; fi
l=$(pc lista)
if [ "$(grep -c "✔ vale" <<< "$l")" = 3 ] && grep -q "anamaria.movil" <<< "$l" && grep -q "^3 que valen" <<< "$l"; then
  ok "[mTLS] ADMIN PANEL cliente lista: los tres, con su serie, hasta cuándo y «✔ vale»"
else ko "[mTLS] la lista: $(paste -sd '|' <<< "$l" | cut -c1-300)"; fi

# ---- la configuración del nginx del panel, en cada modo ----
"$A/bin/PANEL" nginx > "$M/nginx-apagado.txt" 2>&1
cp "$NC" "$M/conf-apagado"
o=$(pc modo exigido); cp "$NC" "$M/conf-exigido"
o2=$(pc modo fuera); cp "$NC" "$M/conf-fuera"
o3=$(pc modo apagado); cp "$NC" "$M/conf-apagado2"
xc='proxy_set_header X-Hispa-Cliente $hispa_cliente;'
if [ "$(grep -cF "$xc" "$M/conf-apagado")" = 3 ] && grep -qF 'SUCCESS "$ssl_client_serial;$ssl_client_s_dn";' "$M/conf-apagado" && ! grep -q "ssl_verify_client\|ssl_crl" "$M/conf-apagado" \
   && grep -q "ssl_verify_client on;" "$M/conf-exigido" && grep -qF "ssl_client_certificate $C/.conf/nginx-panel/clientes-ca.pem;" "$M/conf-exigido" \
   && grep -qF "ssl_crl $C/.conf/nginx-panel/clientes.crl;" "$M/conf-exigido" && grep -q "ssl_verify_depth 1;" "$M/conf-exigido" && grep -q "ssl_protocols TLSv1.3;" "$M/conf-exigido" \
   && grep -q "ssl_session_cache off;" "$M/conf-exigido" && grep -q "error_page 495 496 = @hispa_sin_certificado;" "$M/conf-exigido" && grep -q "return 444;" "$M/conf-exigido" \
   && [ "$(grep -cF "$xc" "$M/conf-exigido")" = 3 ] && ! grep -q "geo " "$M/conf-exigido" \
   && grep -q "ssl_verify_client optional;" "$M/conf-fuera" && grep -q "100.64.0.0/10 1;" "$M/conf-fuera" && ! grep -q "192.168.0.0/16" "$M/conf-fuera" && grep -q 'if ($hispa_cliente_falta)' "$M/conf-fuera" \
   && ! grep -q "127.0.0.1/\|::1/" "$M/conf-fuera" && cmp -s "$M/conf-apagado" "$M/conf-apagado2" \
   && grep -q "^cliente=apagado$" "$C/.hispa/panel/panel.txt" && grep -q "el modo, «exigido»" <<< "$o" && grep -q "el modo, «fuera»" <<< "$o2"; then
  ok "[mTLS] la configuración: apagado, sin pedir certificado pero la cabecera X-Hispa-Cliente siempre la pone nginx (3 sitios: el server y las dos internas del auth_request); exigido: ssl_verify_client on, solo la autoridad del equipo, ssl_crl, profundidad 1, solo TLS 1.3, sin caché de sesiones, 495/496 → 444; fuera: optional, el túnel sin certificado (100.64.0.0/10…; ni 127.0.0.1 ni ::1) y lo demás 444; vuelta a apagado = la misma de antes"
else ko "[mTLS] la configuración: $o | $o2 | $o3 | $(grep -c "X-Hispa-Cliente" "$M/conf-apagado") cabeceras"; fi
# el ayudante no se fía solo de nginx: con «exigido», por TCP (sin nginx, sin certificado) no se entra; la cabecera por TCP no se cree
espera_cuenta
pc modo exigido > /dev/null
d1=$(directo entra "usuario=anamaria&clave=$CL"); d2=$(directo entra "usuario=anamaria&clave=$CL" "$(openssl x509 -in "$M/portatil.crt" -noout -serial | cut -d= -f2);CN=anamaria.portatil")
pc modo apagado > /dev/null
d3=$(directo entra "usuario=anamaria&clave=$CL")
if grep -q "^422 mal Para entrar en este panel hace falta el certificado de cliente" <<< "$d1" && grep -q "^422 mal Para entrar en este panel hace falta" <<< "$d2" && grep -q "^200 bien" <<< "$d3" \
   && grep -q "entrada sin certificado de cliente desde 127.0.0.4, con el modo «exigido»: no" "$A/ayudante.txt"; then
  ok "[mTLS] el ayudante tampoco se fía solo de nginx: en «exigido», sin certificado no se entra aunque la petición llegue (por TCP, de las pruebas), y ahí la cabecera X-Hispa-Cliente no se cree; en «apagado», sí (y lo cambia la consola: el ayudante relee panel.txt)"
else ko "[mTLS] el ayudante sin certificado: «$d1» «$d2» «$d3»"; fi

# ---------- con el NGINX del paquete, de verdad ----------
if [ -x "$NGX" ] && "$NGX" -V 2>&1 | grep -q "http_auth_request_module"; then
  PT=$((30000 + RANDOM % 9000)); PR=$((PT + 1)); U="https://127.0.0.1:$PT"; O=127.0.0.3
  "$A/bin/SERVICIO" para nginx-panel > /dev/null 2>&1
  SED=$(command -v sed)   # (el ayudante lanza NGINX con un PATH fijo)
  cat > "$A/bin/NGINX" <<E
#!/bin/sh
# (la prueba) el NGINX del paquete con la configuración del panel, en otros puertos (y, si hay, un mutante)
printf '%s\n' "\$*" >> "$A/nginx-llamadas.txt"
$SED -e 's/listen 8443 ssl;/listen 127.0.0.1:$PT ssl;/' -e '/listen \[::\]:8443 ssl;/d' -e 's/listen 127.0.0.1:8089;/listen 127.0.0.1:$PR;/' "$NC" > "$M/nginx-prueba.conf"
[ -f "$M/mutante.sed" ] && $SED -i -f "$M/mutante.sed" "$M/nginx-prueba.conf"
for x do
  shift
  [ "\$x" = "$NC" ] && x="$M/nginx-prueba.conf"
  set -- "\$@" "\$x"
done
exec "$NGX" "\$@"
E
  chmod +x "$A/bin/NGINX"
  pm() { python3 -I "$PYM" "$U" --desde "$O" "$@" 2>&1; }
  AL=$C/.servicios/nginx-panel/registros/acceso.log
  n444() { grep -c '" 444 0 ' "$AL" 2> /dev/null; }   # lo que nginx cierra sin contestar (495/496 → 444)
  cert() { echo "--cert $M/$1.crt --clave $M/$1.key"; }
  arranca() { local k; for k in $(seq 1 40); do grep -q "^http" <<< "$(pm pagina)" && return 0; sleep 0.5; done; return 1; }
  "$A/bin/PANEL" nginx > "$M/nginx-real.txt" 2>&1
  "$A/bin/SERVICIO" arranca nginx-panel > /dev/null 2>&1
  arranca; espera_cuenta
  S2=$(sed -n 's/^anamaria:\([A-Z2-7]*\):.*/\1/p' "$C/.hispa/panel/2fa.txt"); echo $(( $(date +%s) / 30 )) > "$M/ses.pasos"
  # apagado: como antes (sin certificado, la página; la cabecera del cliente no llega)
  a1=$(pm pagina); a2=$(pm --forja "01;CN=anamaria.portatil" entra anamaria "$CL")
  sesA=$(pm sesion anamaria "$CL" "$S2" "$M/ses"); cp "$M/ses" "$M/sesA"
  a3=$(pm --forja "01;CN=anamaria.portatil" sube "$M/sesA" ejemplo.es/publico mtls.txt)
  a4=$(pm api "$M/sesA" cliente-nuevo cuenta=anamaria)
  r1=$( (sleep 1; echo) | timeout 20 openssl s_client -connect "127.0.0.1:$PT" -tls1_3 -sess_out "$M/sA.ses" 2>&1 | grep -aE '^(New|Reused),' | head -1)
  r2=$( (sleep 1; echo) | timeout 20 openssl s_client -connect "127.0.0.1:$PT" -tls1_3 -sess_in "$M/sA.ses" 2>&1 | grep -aE '^(New|Reused),' | head -1)
  if grep -q "^http 200 - la página del panel" <<< "$a1" && grep -q "^http 200 bien Ahora, el código" <<< "$a2" && [ "$sesA" = "sesion bien" ] \
     && grep -q "^http 200 bien" <<< "$a3" && [ -f "$A/webs/ejemplo.es/publico/mtls.txt" ] && grep -q "^http 422 mal No hay ninguna acción «cliente-nuevo»" <<< "$a4" \
     && grep -q "^Reused," <<< "$r2"; then
    ok "[mTLS, nginx de verdad] apagado = como antes: sin certificado, la página y se entra (contraseña y 2FA); una X-Hispa-Cliente del cliente no llega (ni en entrar ni por el auth_request de la subida: nginx la pisa); la web no tiene ninguna acción para emitir; las sesiones de TLS se reanudan (la caché compartida)"
  else ko "[mTLS, nginx de verdad] apagado: «$a1» «$a2» «$sesA» «$a3» «$a4» reanudar «$r2» | $(grep -a 'emerg\|error' "$A/gestor.txt" | tail -2 | paste -sd ' ' | cut -c1-300)"; fi
  # exigido
  pc modo exigido > "$M/modo-exigido.txt"
  sleep 2
  x0=$(n444); b1=$(pm pagina); b2=$(pm $(cert portatil) pagina)
  # de otra autoridad, con el MISMO nombre que la del equipo; y el del servidor
  subj=$(openssl x509 -in "$CD/ca.pem" -noout -subject -nameopt RFC2253 | sed 's/^subject=//')
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$M/otra-ca.key" -out "$M/otra-ca.pem" -days 30 -subj "/$(sed 's/,/\//g' <<< "$subj")" \
    -addext "basicConstraints=critical,CA:TRUE,pathlen:0" -addext "keyUsage=critical,keyCertSign,cRLSign" > /dev/null 2>&1
  openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$M/otra.key" -out "$M/otra.csr" -subj "/CN=anamaria.portatil" > /dev/null 2>&1
  printf 'basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=clientAuth\n' > "$M/ext.txt"
  openssl x509 -req -in "$M/otra.csr" -CA "$M/otra-ca.pem" -CAkey "$M/otra-ca.key" -CAcreateserial -days 30 -extfile "$M/ext.txt" -out "$M/otra.crt" > /dev/null 2>&1
  # uno caducado de la autoridad buena (como lo haría OPENSSL ca, con fechas de 2020)
  openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$M/caducado.key" -out "$M/caducado.csr" -subj "/CN=anamaria.caducado" > /dev/null 2>&1
  (cd "$CD" && openssl ca -config ca.cnf -batch -notext -startdate 20200101000000Z -enddate 20200102000000Z -in "$M/caducado.csr" -out "$M/caducado.crt" > /dev/null 2>&1)
  b3=$(pm --cert "$M/otra.crt" --clave "$M/otra.key" pagina); b4=$(pm --cert "$NP/fullchain.pem" --clave "$NP/clave.pem" pagina)
  b5=$(pm $(cert caducado) pagina); b6=$(pm --tls12 $(cert portatil) pagina)
  if grep -q "^cerrada" <<< "$b1" && grep -q "^http 200 - la página del panel" <<< "$b2" && [ "$subj" = "$(openssl x509 -in "$M/otra-ca.pem" -noout -subject -nameopt RFC2253 | sed 's/^subject=//')" ] \
     && grep -q "^cerrada" <<< "$b3" && grep -q "^cerrada" <<< "$b4" && [ -s "$M/caducado.crt" ] && grep -q "^cerrada" <<< "$b5" && grep -q "^cerrada" <<< "$b6" \
     && grep -q "el modo, «exigido»" "$M/modo-exigido.txt" && [ $(( $(n444) - x0 )) -ge 4 ]; then
    ok "[mTLS, nginx de verdad] exigido: sin certificado ni la página (se cierra sin contestar nada); con el de anamaria.portatil, sí; uno de OTRA autoridad con el mismo nombre que la del equipo, el certificado del propio servidor como de cliente y uno caducado de la buena, no (en el registro de nginx, 444: cerrado por él, no caído); y TLS 1.2, ni con uno bueno"
  else ko "[mTLS, nginx de verdad] exigido: sin «$b1»; bueno «$b2»; otra «$b3»; servidor «$b4»; caducado «$b5»; tls1.2 «$b6» | $(tail -2 "$M/modo-exigido.txt" | paste -sd ' ' | cut -c1-300)"; fi
  # la cabecera falsa con un certificado bueno; el certificado de otra cuenta; la sesión con su certificado, en el registro
  c1=$(pm $(cert portatil) --forja "AB;CN=pepe.movil" entra anamaria "$CL"); c2=$(pm $(cert portatil) entra pepe "$CL")
  sesB=$(pm $(cert portatil) sesion anamaria "$CL" "$S2" "$M/ses"); cp "$M/ses" "$M/sesB"
  c3=$(pm $(cert portatil) api "$M/sesB" estado); c4=$(pm $(cert portatil) --forja "01;CN=anamaria.portatil" sube "$M/sesB" ejemplo.es/publico mtls2.txt)
  sp=$(openssl x509 -in "$M/portatil.crt" -noout -serial | cut -d= -f2 | sed 's/^0*//')
  c5=$(pm $(cert movil) api "$M/sesB" estado); c6=$(pm $(cert portatil) api "$M/sesB" estado)
  if grep -q "^http 200 bien Ahora, el código" <<< "$c1" && grep -q "^http 422 mal Este certificado de cliente es de la cuenta «anamaria»" <<< "$c2" && [ "$sesB" = "sesion bien" ] \
     && grep -q "^http 200 bien" <<< "$c3" && grep -q "^http 200 bien" <<< "$c4" \
     && grep -q "anamaria (desde $O): entra (sesión [0-9a-f]*, con el certificado de cliente «anamaria.portatil», serie $sp)" "$A/ayudante.txt" \
     && grep -q "^http 401 entra" <<< "$c5" && grep -q "^http 401 entra" <<< "$c6" && grep -q "se cierra: la petición llega con otro certificado de cliente" "$A/ayudante.txt"; then
    ok "[mTLS, nginx de verdad] con un certificado bueno, una X-Hispa-Cliente falsa del cliente no cuenta (nginx pone la suya; también en el auth_request de la subida); con el de anamaria no se entra como pepe; la entrada queda en el registro con el certificado («anamaria.portatil», su serie); la galleta de esa sesión con otro certificado (aunque sea de anamaria): la sesión se cierra"
  else ko "[mTLS, nginx de verdad] cabecera, cuenta y sesión: «$c1» «$c2» «$sesB» «$c3» «$c4» «$c5» «$c6» | $(grep -a 'entra (sesión\|se cierra' "$A/ayudante.txt" | tail -2 | paste -sd ' ' | cut -c1-300)"; fi
  # revocar: la sesión abierta se cierra sola; la conexión nueva, no; y sin reanudar la sesión de TLS de antes
  sesC=$(pm $(cert tableta) sesion anamaria "$CL" "$S2" "$M/ses"); cp "$M/ses" "$M/sesC"
  r3=$( (sleep 1; echo) | timeout 20 openssl s_client -connect "127.0.0.1:$PT" -tls1_3 -cert "$M/tableta.crt" -key "$M/tableta.key" -sess_out "$M/sC.ses" 2>&1 | grep -aE '^(New|Reused),' | head -1)
  r4=$( (sleep 1; echo) | timeout 20 openssl s_client -connect "127.0.0.1:$PT" -tls1_3 -cert "$M/tableta.crt" -key "$M/tableta.key" -sess_in "$M/sC.ses" 2>&1 | grep -aE '^(New|Reused),' | head -1)
  e1=$(pm $(cert tableta) pagina)
  st=$(openssl x509 -in "$M/tableta.crt" -noout -serial | cut -d= -f2 | sed 's/^0*//')
  q=$(pc quita "$st")
  sleep 2
  e2=$(pm $(cert tableta) pagina); e3=$(pm $(cert portatil) pagina)
  if [ "$sesC" = "sesion bien" ] && grep -q "^http 200" <<< "$e1" && grep -q "revocado: ya no entra" <<< "$q" && grep -q "^cerrada" <<< "$e2" && grep -q "^http 200" <<< "$e3" \
     && grep -q "la sesión [0-9a-f]* se cierra: su certificado de cliente (serie $st, «anamaria.tableta») ya no vale" "$A/ayudante.txt" \
     && openssl crl -in "$C/.conf/nginx-panel/clientes.crl" -noout -text | grep -qi "Serial Number: 0*$st" && ! grep -q "^Reused" <<< "$r4" && grep -q "✖ revocado" <<< "$(pc lista)"; then
    ok "[mTLS, nginx de verdad] ADMIN PANEL cliente quita: tableta revocada (en la lista y en la CRL que lee nginx, recargado): la conexión nueva, cerrada; la sesión que tenía abierta, cerrada sola en un segundo (sin esperar a otra petición); portatil sigue; sin caché de sesiones de TLS no se reanuda nada («$r4»), así que no hay vuelta atrás con una sesión de antes"
  else ko "[mTLS, nginx de verdad] revocar: «$sesC» antes «$e1»; «$q»; después «$e2»; portatil «$e3»; reanudar «$r3»→«$r4»"; fi
  # renovar
  sm=$(openssl x509 -in "$M/movil.crt" -noout -serial | cut -d= -f2 | sed 's/^0*//')
  rn=$(pc renueva anamaria.movil dias=10); f2=$(sed -n 's/^  El archivo: \([^ ]*\.p12\).*/\1/p' <<< "$rn"); k2=$(sed -n 's/^  La clave del archivo (sale SOLO AHORA; apúntala): //p' <<< "$rn")
  openssl pkcs12 -in "$f2" -passin "pass:$k2" -nodes -clcerts -nokeys 2> /dev/null | sed -n '/BEGIN/,/END/p' > "$M/movil2.crt"
  openssl pkcs12 -in "$f2" -passin "pass:$k2" -nodes -nocerts 2> /dev/null | sed -n '/BEGIN/,/END/p' > "$M/movil2.key"
  sleep 1
  g1=$(pm $(cert movil) pagina); g2=$(pm $(cert movil2) pagina)
  if grep -q "^Hecho el certificado de cliente «anamaria.movil»" <<< "$rn" && grep -q "el de antes (serie $sm), revocado" <<< "$rn" && grep -q "^cerrada" <<< "$g1" && grep -q "^http 200" <<< "$g2" \
     && [ "$f2" != "$(cat "$M/movil.p12ruta")" ]; then
    ok "[mTLS, nginx de verdad] ADMIN PANEL cliente renueva anamaria.movil: uno nuevo (otro .p12, sin pisar el de antes) que entra, y el viejo revocado, que ya no"
  else ko "[mTLS, nginx de verdad] renovar: $(paste -sd '|' <<< "$rn" | cut -c1-300) | viejo «$g1» nuevo «$g2»"; fi
  # la lista de revocados caducada: no entra nadie (falla cerrado); otra vez, sí; sin ella, nginx no acepta la configuración
  HISPA_PANEL_CRL_S=1 "$A/bin/PANEL" cliente crl > /dev/null 2>&1
  sleep 3
  x0=$(n444); h1=$(pm $(cert portatil) pagina)
  pc crl > /dev/null; sleep 1
  h2=$(pm $(cert portatil) pagina)
  mv "$C/.conf/nginx-panel/clientes.crl" "$M/crl.aparte"
  h3=$("$A/bin/PANEL" nginx 2>&1); h4=$(pm $(cert portatil) pagina)
  mv "$M/crl.aparte" "$C/.conf/nginx-panel/clientes.crl"
  if grep -q "^cerrada" <<< "$h1" && [ $(( $(n444) - x0 )) -ge 1 ] && grep -q "^http 200" <<< "$h2" && grep -q "nginx no acepta la configuración del panel" <<< "$h3" && grep -q "^http 200" <<< "$h4"; then
    ok "[mTLS, nginx de verdad] con la lista de revocados caducada no entra nadie, ni con uno bueno (falla cerrado: 444 en el registro de nginx); hecha otra vez (ADMIN PANEL cliente crl), sí; sin el archivo, nginx -t no acepta la configuración y se queda la que había (que sigue dejando entrar al bueno)"
  else ko "[mTLS, nginx de verdad] la lista de revocados: caducada «$h1»; otra vez «$h2»; sin ella «$(cut -c1-200 <<< "$h3")» «$h4»"; fi
  # «fuera»: desde 127.0.0.3 (ni el túnel ni la red de casa) sin certificado, no; con él, sí; uno malo, no
  pc modo fuera > "$M/modo-fuera.txt"; sleep 2
  i1=$(pm pagina); i2=$(pm $(cert portatil) pagina); i3=$(pm --cert "$M/otra.crt" --clave "$M/otra.key" pagina)
  geo1=$(grep -c "10.0.0.0/8 1;" "$M/nginx-prueba.conf"); geo2=$(grep -c "100.64.0.0/10 1;" "$M/nginx-prueba.conf")
  # (MT-3) abierto a todos según el cortafuegos del núcleo (aunque lo guardado diga otra cosa): sin exención ninguna
  cp "$A/cf-lee.txt" "$M/cf-lee.antes"; sed -i 's|^abrir=8443/tcp:tunel$|abrir=8443/tcp:todos|' "$A/cf-lee.txt"
  "$A/bin/PANEL" nginx > "$M/desde-todos.txt" 2>&1
  geo3=$(grep -c "100.64.0.0/10 1;" "$M/nginx-prueba.conf")
  cp "$M/cf-lee.antes" "$A/cf-lee.txt"; "$A/bin/PANEL" nginx > /dev/null 2>&1
  if grep -q "^cerrada" <<< "$i1" && grep -q "^http 200" <<< "$i2" && grep -q "^cerrada" <<< "$i3" && [ "$geo1" = 0 ] && [ "$geo2" = 1 ] && [ "$geo3" = 0 ]; then
    ok "[mTLS, nginx de verdad] fuera: desde una dirección que no es del túnel, sin certificado se cierra; con uno bueno, la página; con uno de otra autoridad, no. La red de casa, nunca por dirección; el túnel, solo si el panel no está abierto a todos según el cortafuegos del núcleo de verdad: abierto a todos, nginx se recarga sin exención ninguna"
  else ko "[mTLS, nginx de verdad] fuera: «$i1» «$i2» «$i3»; geo casa $geo1, túnel $geo2→$geo3 | $(head -2 "$M/desde-todos.txt" | paste -sd ' ')"; fi
  # ---- los mutantes: la configuración cambiada, y alguna prueba de arriba lo caza ----
  pc modo exigido > /dev/null
  mutante() {   # SED: en la configuración que lee nginx (no en la del panel)
    printf '%s\n' "$1" > "$M/mutante.sed"; "$A/bin/PANEL" nginx > /dev/null 2>&1; sleep 2
  }
  mutante '/ssl_crl /d'; m1=$(pm $(cert tableta) pagina)
  mutante 's/ssl_verify_client on;/ssl_verify_client optional;/'; m2=$(pm pagina); m2b=$(pm entra anamaria "$CL")
  mutante '/proxy_set_header X-Hispa-Cliente/d'; m3=$(pm $(cert portatil) --forja "01;CN=anamaria.portatil" entra anamaria "$CL"); m3b=$(pm $(cert portatil) entra anamaria "$CL")
  rm -f "$M/mutante.sed"; "$A/bin/PANEL" nginx > /dev/null 2>&1; sleep 2
  m0=$(pm $(cert tableta) pagina)
  if grep -q "^http 200" <<< "$m1" && grep -q "^cerrada" <<< "$m0"; then
    ok "[mutante 1: sin ssl_crl] la prueba lo caza: el certificado revocado (tableta) llega a la página («$m1»); sin el mutante, no"
  else ko "[mutante 1: sin ssl_crl] no se nota: «$m1» / sin él «$m0»"; fi
  if grep -q "^http 200 - la página" <<< "$m2" && grep -q "^http 422 mal Para entrar en este panel hace falta el certificado" <<< "$m2b"; then
    ok "[mutante 2: ssl_verify_client optional] la prueba lo caza: sin certificado se llega a la página («$m2»); y aun así el ayudante no deja entrar sin él"
  else ko "[mutante 2: optional] no se nota: «$m2» «$m2b»"; fi
  if ! grep -q "^http 200 bien Ahora" <<< "$m3" && grep -q "^http 422 mal" <<< "$m3b"; then
    ok "[mutante 3: sin proxy_set_header X-Hispa-Cliente] la prueba lo caza: la cabecera falsa del cliente llega («$m3») y, sin ella, el ayudante no ve el certificado y no deja entrar («$m3b»)"
  else ko "[mutante 3: sin la cabecera] no se nota: «$m3» «$m3b»"; fi
  # ---- al arrancar el ayudante, la lista de revocados (caducada) se pone al día sola ----
  HISPA_PANEL_CRL_S=1 "$A/bin/PANEL" cliente crl > /dev/null 2>&1; sleep 2
  j1=$(pm $(cert portatil) pagina)
  for g in $GRUPOS; do ps -o pid= -g "$g" 2> /dev/null | grep -q . && grep -q -- "--ayudante" "/proc/$g/cmdline" 2> /dev/null && kill -- -"$g"; done
  sleep 1
  lanza "$A/ayudante2.txt" "$A/bin/PANEL" --ayudante
  espera "$A/ayudante2.txt" "el ayudante del panel, en" 30
  for k in $(seq 1 20); do j2=$(pm $(cert portatil) pagina); grep -q "^http 200" <<< "$j2" && break; sleep 0.5; done
  if grep -q "^cerrada" <<< "$j1" && grep -q "al arrancar: mTLS: la lista de revocados de los certificados de cliente, al día" "$A/ayudante2.txt" && grep -q "^http 200" <<< "$j2"; then
    ok "[mTLS, nginx de verdad] al arrancar el ayudante (p. ej. tras restaurar una copia o actualizar), la lista de revocados caducada se hace otra vez y, si el nginx del panel ya estaba en marcha (solo se ha reiniciado el ayudante), se recarga: se vuelve a entrar"
  else ko "[mTLS, nginx de verdad] al arrancar: antes «$j1» después «$j2» | $(grep -a mTLS "$A/ayudante2.txt" | tail -2 | paste -sd ' ' | cut -c1-300)"; fi
  pc modo apagado > /dev/null
  # (la recarga de nginx es suave: los procesos de antes pueden coger aún alguna conexión un momento)
  for k in $(seq 1 20); do k1=$(pm pagina); grep -q "^http 200" <<< "$k1" && break; sleep 0.5; done
  if grep -q "^http 200 - la página" <<< "$k1" && cmp -s "$NC" "$M/conf-apagado"; then
    ok "[mTLS, nginx de verdad] ADMIN PANEL cliente modo apagado (el camino de vuelta, por la consola): sin certificado, la página otra vez; la configuración, la misma que antes de tocar nada"
  else ko "[mTLS, nginx de verdad] vuelta a apagado: «$k1»"; fi
  "$A/bin/SERVICIO" para nginx-panel > /dev/null 2>&1
else
  echo "  aviso: sin el NGINX del paquete ($NGX; NGINX_PAQ=...): las pruebas del mTLS con nginx de verdad NO se han hecho"
fi

# ---------- el cerrojo de la autoridad (flock): dos órdenes a la vez, y la consola con el ayudante ----------
# 1) una orden la tiene (cerrojo-prueba 6): la otra espera (lo dice) y acaba bien
pc cerrojo-prueba 6 > "$M/cerr1.txt" 2>&1 &
cp1=$!
for k in $(seq 1 40); do grep -q "ocupada 6 s" "$M/cerr1.txt" 2> /dev/null && break; sleep 0.25; done
t0=$(date +%s%N); ce=$(pc nuevo anamaria espera); te=$(( ($(date +%s%N) - t0) / 1000000 ))
wait "$cp1"
if grep -q "ocupada 6 s" "$M/cerr1.txt" && grep -q "libre" "$M/cerr1.txt" && grep -q "la autoridad está ocupada por otra orden: espero" <<< "$ce" \
   && grep -q "^Hecho el certificado de cliente «anamaria.espera»" <<< "$ce" && [ "$te" -ge 3000 ]; then
  ok "[mTLS, cerrojo] con la autoridad tomada por otra orden (cerrojo-prueba 6), «cliente nuevo» espera (lo dice; ${te} ms) y acaba bien cuando se suelta"
else ko "[mTLS, cerrojo] dos órdenes: «$(paste -sd ' ' "$M/cerr1.txt" | cut -c1-150)» «$(head -2 <<< "$ce" | paste -sd ' ' | cut -c1-200)» ${te} ms"; fi
# 2) la consola (4 emisiones y una revocación a la vez) con el ayudante rehaciendo la lista de revocados cada segundo
for g in $GRUPOS; do ps -o pid= -g "$g" 2> /dev/null | grep -q . && grep -q -- "--ayudante" "/proc/$g/cmdline" 2> /dev/null && kill -- -"$g"; done
sleep 1
HISPA_PANEL_CRL_S=20 HISPA_PANEL_CRL_TIC_S=1 lanza "$A/ayudante3.txt" "$A/bin/PANEL" --ayudante
espera "$A/ayudante3.txt" "el ayudante del panel, en" 30
HISPA_PANEL_CRL_S=20 pc nuevo anamaria victima > "$M/victima.txt"
sv=$(sed -n 's/^  Serie: //p' "$M/victima.txt")
n0=$(grep -c . "$CD/index.txt")
sleep 3
r0=$(grep -c "lista de revocados de los certificados de cliente, al día" "$A/ayudante3.txt")
pids=""
for i in 1 2 3 4; do HISPA_PANEL_CRL_S=20 pc nuevo anamaria par$i > "$M/par$i.txt" 2>&1 & pids="$pids $!"; done
HISPA_PANEL_CRL_S=20 pc quita anamaria.victima > "$M/parq.txt" 2>&1 & pids="$pids $!"
for x in $pids; do wait "$x"; done
sleep 2
# (el ayudante que rehace la lista cada segundo, parado antes de mirar: si no, se compara a mitad de
# una lista nueva; visto con la máquina cargada)
regen=$(( $(grep -c "lista de revocados de los certificados de cliente, al día" "$A/ayudante3.txt") - r0 ))
for g in $GRUPOS; do ps -o pid= -g "$g" 2> /dev/null | grep -q . && grep -q -- "--ayudante" "/proc/$g/cmdline" 2> /dev/null && kill -- -"$g"; done
sleep 1
malos=$(awk -F'\t' 'NF != 6' "$CD/index.txt" | wc -l); dup=$(cut -f4 "$CD/index.txt" | sort | uniq -d | wc -l)
hechos=$(grep -l "^Hecho el certificado de cliente «anamaria.par" "$M"/par[1-4].txt 2> /dev/null | wc -l)
vpar=$(grep -cE "^V	.*/CN=anamaria\.par[1-4]$" "$CD/index.txt"); rvic=$(grep -cE "^R	.*/CN=anamaria\.victima$" "$CD/index.txt")
crlt=$(openssl crl -in "$C/.conf/nginx-panel/clientes.crl" -CAfile "$CD/ca.pem" -noout -text 2>&1)
if [ "$malos" = 0 ] && [ "$dup" = 0 ] && [ "$hechos" = 4 ] && [ "$vpar" = 4 ] && [ "$rvic" = 1 ] && [ "$(grep -c . "$CD/index.txt")" = $((n0 + 4)) ] \
   && grep -q "revocado: ya no entra" "$M/parq.txt" && grep -q "verify OK" <<< "$crlt" && grep -qi "Serial Number: 0*$sv" <<< "$crlt" \
   && cmp -s "$CD/crl.pem" "$C/.conf/nginx-panel/clientes.crl" && [ "$regen" -ge 1 ] && ! grep -q "no se ha podido" "$A/ayudante3.txt" && [ -z "$(ls "$CD/tmp")" ]; then
  ok "[mTLS, cerrojo] 4 «cliente nuevo» y un «quita» a la vez, con el ayudante rehaciendo la lista de revocados a la vez ($regen veces mientras): index.txt entero (todas las líneas con sus 6 campos, sin series repetidas, los 4 nuevos «V» y la víctima «R»), la lista firmada por la autoridad y con la revocada, la publicada igual que la de la autoridad, nada en tmp/"
else ko "[mTLS, cerrojo] a la vez: líneas malas $malos, repetidas $dup, hechos $hechos/4, V $vpar/4, R $rvic, líneas $(grep -c . "$CD/index.txt")/$((n0 + 4)), regen $regen | $(cat "$M"/par[1-4].txt "$M/parq.txt" | grep -v '^  \|^Bája\|^(docs' | paste -sd ' ' | cut -c1-400) | $(grep -a 'no se ha podido' "$A/ayudante3.txt" | tail -1 | cut -c1-200)"; fi
# (el ayudante de siempre y la lista de 30 días otra vez)
for g in $GRUPOS; do ps -o pid= -g "$g" 2> /dev/null | grep -q . && grep -q -- "--ayudante" "/proc/$g/cmdline" 2> /dev/null && kill -- -"$g"; done
sleep 1
lanza "$A/ayudante4.txt" "$A/bin/PANEL" --ayudante
espera "$A/ayudante4.txt" "el ayudante del panel, en" 30
pc crl > /dev/null

# ---- (auditoría de Claude 1, MT-3..6 y las pruebas 2 y 3) ----
espera_cuenta
# (prueba 3) index.txt con líneas rotas o fechas raras: esas no cuentan y las demás siguen
cp "$CD/index.txt" "$M/index.antes"
v0=$(pc estado | sed -n 's/^  Certificados que valen: \([0-9]*\).*/\1/p'); lp0=$(pc lista | grep -c "anamaria.portatil .*✔ vale")
printf 'V\t991399120000Z\t\tABCDEF01\tunknown\t/CN=anamaria.mes13\nV\tZZZZZZZZZZZZZ\t\tABCDEF02\tunknown\t/CN=anamaria.rota\nesto no es una línea\nV\t991231120000Z\n\n' >> "$CD/index.txt"
v1=$(pc estado | sed -n 's/^  Certificados que valen: \([0-9]*\).*/\1/p'); lp1=$(pc lista | grep -c "anamaria.portatil .*✔ vale"); lr=$(pc lista | grep -c "anamaria.\\(mes13\\|rota\\) .*✔ vale")
cp "$M/index.antes" "$CD/index.txt"
# (MT-4) index.txt que ha crecido demasiado: «nuevo» se niega y lo dice (nada emitido)
{ cat "$M/index.antes"; head -c 3200000 /dev/zero | tr '\0' '#'; echo; } > "$CD/index.txt"
g1=$(pc nuevo anamaria grande)
cp "$M/index.antes" "$CD/index.txt"
if [ -n "$v0" ] && [ "$v0" = "$v1" ] && [ "$lp0" = 1 ] && [ "$lp1" = 1 ] && [ "$lr" = 0 ] && grep -q "demasiado larga para seguir emitiendo" <<< "$g1" && ! grep -q "CN=anamaria.grande" "$CD/index.txt"; then
  ok "[mTLS] index.txt con una línea rota, un mes 13, una fecha que no es fecha y una línea a medias: esas no valen y las demás siguen ($v0 que valen, portatil incluido); y con index.txt de más de 3 MB, «nuevo» se niega diciéndolo (nada emitido)"
else ko "[mTLS] index.txt raro: valen $v0→$v1, portatil $lp0/$lp1, raras que valen $lr | grande «$(head -2 <<< "$g1" | paste -sd ' ' | cut -c1-200)»"; fi
# (MT-6) «renueva … compatible»: el .p12 nuevo con 3DES
rn=$(pc renueva anamaria.espera compatible)
rf=$(sed -n 's/^  El archivo: \([^ ]*\.p12\).*/\1/p' <<< "$rn"); rk=$(sed -n 's/^  La clave del archivo (sale SOLO AHORA; apúntala): //p' <<< "$rn")
if grep -q "^Hecho el certificado de cliente «anamaria.espera»" <<< "$rn" && grep -q "revocado" <<< "$rn" && [ -n "$rf" ] \
   && openssl pkcs12 -in "$rf" -passin "pass:$rk" -info -noout 2>&1 | grep -q "3DES\|TripleDES"; then
  ok "[mTLS] ADMIN PANEL cliente renueva anamaria.espera compatible: el nuevo, otra vez «compatible» (3DES), y el de antes revocado"
else ko "[mTLS] renueva compatible: $(head -3 <<< "$rn" | paste -sd ' ' | cut -c1-250)"; fi
# (MT-5, F-2, F-3) una cuenta que deja de ser de administrador (o se borra): sus certificados,
# revocados por el ayudante; pero solo con la base de cuentas entera y bien, y visto dos repasos
cp "$C/.hispa/usuarios" "$M/usuarios.antes"
echo "luisa:1002:1:Luisa:$("$A/haz_phc" "$CL")" >> "$C/.hispa/usuarios"; mkdir -p "$C/luisa"; cp "$C/.hispa/usuarios" "$M/usuarios.luisa"
lu=""; for x in movil tableta c3 c4 c5; do o=$(pc nuevo luisa $x); grep -q "^Hecho" <<< "$o" && lu="$lu $x"; done
sl1=$(pc lista | sed -n 's/^  luisa.movil  *serie \([0-9A-F]*\) .*/\1/p')
nluR() { grep -cE "^R	.*/CN=luisa\.[a-z0-9]*$" "$CD/index.txt"; }
# a) quitar ADMIN y devolverlo en 4 s: nada revocado
sed 's/^luisa:1002:1:/luisa:1002:0:/' "$M/usuarios.luisa" > "$C/.hispa/usuarios"; sleep 4; cp "$M/usuarios.luisa" "$C/.hispa/usuarios"; sleep 25; fa=$(nluR)
# b) sin ADMIN, pero la base con una línea que no se entiende: nada
{ sed 's/^luisa:1002:1:/luisa:1002:0:/' "$M/usuarios.luisa"; echo "Esto:no:es:una:cuenta"; } > "$C/.hispa/usuarios"; sleep 25; fb=$(nluR)
# c) sin ADMIN, con 33 cuentas (caben 32, CU_MAX: la base está cortada, las de detrás «no existirían»): nada
{ sed 's/^luisa:1002:1:/luisa:1002:0:/' "$M/usuarios.luisa"; for k in $(seq 1 30); do printf 'relleno%02d:%d:0:Relleno:\n' "$k" $((1100 + k)); done; } > "$C/.hispa/usuarios"; sleep 25; fc=$(nluR)
# d) [E0-e] sin ADMIN y la base bien, con 32 cuentas JUSTAS (llena, no cortada): los 5, revocados
# (como mucho 4 por repaso). Antes, con 32 no se revocaba nunca nada
{ sed 's/^luisa:1002:1:/luisa:1002:0:/' "$M/usuarios.luisa"; for k in $(seq 1 29); do printf 'relleno%02d:%d:0:Relleno:\n' "$k" $((1100 + k)); done; } > "$C/.hispa/usuarios"
n32=$(grep -c '^[a-z]' "$C/.hispa/usuarios")
mx=0; for k in $(seq 1 100); do r=$(nluR); [ "$r" -gt 0 ] && [ "$r" -lt 5 ] && mx=$r; [ "$r" = 5 ] && break; sleep 0.5; done
lr2=$(nluR); lrv=$(grep -cE "^V	.*/CN=anamaria\.portatil$" "$CD/index.txt")
cp "$M/usuarios.antes" "$C/.hispa/usuarios"
if [ "$lu" = " movil tableta c3 c4 c5" ] && [ "$fa" = 0 ] && [ "$fb" = 0 ] && [ "$fc" = 0 ] && [ "$n32" = 32 ] && [ "$lr2" = 5 ] && [ "$mx" = 4 ] && [ "$lrv" = 1 ] \
   && grep -q "«luisa» ya no es de administrador: su certificado de cliente «luisa.movil»" "$A/ayudante4.txt" \
   && openssl crl -in "$C/.conf/nginx-panel/clientes.crl" -noout -text 2>&1 | grep -qi "Serial Number: 0*$sl1"; then
  ok "[mTLS] una cuenta que deja de ser de administrador: quitar y devolver ADMIN en 4 s no revoca nada; con una línea rara en la base, o con 33 cuentas (caben 32: cortada), tampoco; con la base bien y LLENA (32 cuentas justas), el ayudante revoca sus 5 certificados (4 en un repaso y el otro en el siguiente; van a la lista de revocados); los de las demás cuentas, no"
else ko "[mTLS] cuenta sin ADMIN: emitidos «$lu»; revocados ida-y-vuelta $fa, línea rara $fb, 33 cuentas $fc, con $n32 cuentas justas al final $lr2/5 (a medias $mx), portatil V $lrv | $(grep -a 'luisa' "$A/ayudante4.txt" | tail -2 | paste -sd ' ' | cut -c1-250)"; fi
# (MT-3) «fuera» con el puerto abierto a todos: se niega; y si se abre luego por otro camino
# (el cortafuegos del núcleo cambiado, no PANEL desde), el ayudante rehace la configuración sin exención
mo0=$(pc modo fuera)
nfa=$(grep -c "100.64.0.0/10 1;" "$NC")
cp "$A/cf-lee.txt" "$M/cf-lee.antes2"; sed -i 's|^abrir=8443/tcp:tunel$|abrir=8443/tcp:todos|' "$A/cf-lee.txt"
for k in $(seq 1 30); do [ "$(grep -c "100.64.0.0/10 1;" "$NC")" = 0 ] && break; sleep 1; done
nfb=$(grep -c "100.64.0.0/10 1;" "$NC"); kf=$k
mo1=$(pc modo fuera); es1=$(pc estado)
cp "$M/cf-lee.antes2" "$A/cf-lee.txt"
for k in $(seq 1 30); do [ "$(grep -c "100.64.0.0/10 1;" "$NC")" = 1 ] && break; sleep 1; done
nfc=$(grep -c "100.64.0.0/10 1;" "$NC")
if grep -q "el modo, «fuera»" <<< "$mo0" && [ "$nfa" = 1 ] && [ "$nfb" = 0 ] && [ "$nfc" = 1 ] && grep -q "«fuera» no: el panel no está abierto solo al túnel" <<< "$mo1" \
   && grep -q "nadie: el panel no está abierto solo al túnel" <<< "$es1" && grep -q "«fuera»: el puerto del panel ya no está abierto solo al túnel" "$A/ayudante4.txt"; then
  ok "[mTLS] «fuera» y el cortafuegos: abierto el 8443 a todos por otro camino, el ayudante rehace la configuración de nginx sin la exención del túnel (en ${kf} s; y lo apunta); así, «modo fuera» se niega (100.64.0.0/10 es también CGNAT) y «estado» dice que no exime a nadie; cerrado otra vez, vuelve"
else ko "[mTLS] «fuera» y el cortafuegos: «$(head -1 <<< "$mo0")»; túnel en la conf $nfa→$nfb→$nfc; otra vez «$(head -1 <<< "$mo1" | cut -c1-150)»; estado «$(grep -a 'fuera\|nadie' <<< "$es1" | head -2 | paste -sd ' ' | cut -c1-200)»"; fi
# (F-1) con el panel abierto a la red de casa («local»), «fuera» tampoco: uno de casa se puede
# poner una 100.64.x
sed -i 's|^abrir=8443/tcp:tunel$|abrir=8443/tcp:local|' "$A/cf-lee.txt"
for k in $(seq 1 30); do [ "$(grep -c "100.64.0.0/10 1;" "$NC")" = 0 ] && break; sleep 1; done
nfl=$(grep -c "100.64.0.0/10 1;" "$NC"); mol=$(pc modo fuera)
sed -i 's|^abrir=8443/tcp:local$|abrir=8443/tcp:tunel|' "$A/cf-lee.txt"
if [ "$nfl" = 0 ] && grep -q "«fuera» no: el panel no está abierto solo al túnel" <<< "$mol"; then
  ok "[mTLS] «fuera» con el panel abierto a la red de casa (cortafuegos «local»): la configuración, sin la exención del túnel (en ${k} s), y «modo fuera» se niega (una 100.64.x se la puede poner cualquiera de casa)"
else ko "[mTLS] «fuera» con «local»: túnel en la conf $nfl; «$(head -1 <<< "$mol" | cut -c1-150)»"; fi
# (F-4) si nginx no coge la configuración nueva (nginx -t falla), el ayudante lo intenta otra vez cada repaso
if [ -x "$NGX" ]; then
  for k in $(seq 1 30); do [ "$(grep -c "100.64.0.0/10 1;" "$NC")" = 1 ] && break; sleep 1; done
  nv0=$(grep -c "«fuera» y el cortafuegos; el nginx del panel no la coge" "$A/ayudante4.txt"); pf0=$(grep -c "el nginx del panel, por fin con la configuración nueva" "$A/ayudante4.txt")
  printf 's/ssl_verify_client optional;/ssl_verify_client optional; esto_no_vale on;/
' > "$M/mutante.sed"
  sed -i 's|^abrir=8443/tcp:tunel$|abrir=8443/tcp:todos|' "$A/cf-lee.txt"
  for k in $(seq 1 30); do [ "$(grep -c "«fuera» y el cortafuegos; el nginx del panel no la coge" "$A/ayudante4.txt")" -gt "$nv0" ] && break; sleep 1; done
  sleep 12; nv=$(( $(grep -c "«fuera» y el cortafuegos; el nginx del panel no la coge" "$A/ayudante4.txt") - nv0 ))
  rm -f "$M/mutante.sed"
  for k in $(seq 1 30); do [ "$(grep -c "el nginx del panel, por fin con la configuración nueva" "$A/ayudante4.txt")" -gt "$pf0" ] && break; sleep 1; done
  pf=$(( $(grep -c "el nginx del panel, por fin con la configuración nueva" "$A/ayudante4.txt") - pf0 )); nng=$(grep -c "100.64.0.0/10 1;" "$M/nginx-prueba.conf")
  sed -i 's|^abrir=8443/tcp:todos$|abrir=8443/tcp:tunel|' "$A/cf-lee.txt"
  if [ "$nv" = 1 ] && [ "$pf" = 1 ] && [ "$nng" = 0 ]; then
    ok "[mTLS] «fuera» y el cortafuegos con nginx que no coge la configuración (un mutante que nginx -t no acepta): el ayudante lo apunta una vez, lo intenta en cada repaso y, arreglado, nginx la coge (sin la exención) en ${k} s"
  else ko "[mTLS] «fuera» y nginx que no la coge: avisos $nv, por fin $pf, túnel en la de nginx $nng"; fi
fi
# (MT-1, prueba 2) sin nginx delante, ni «exigido» ni «fuera» (nadie entraría); «apagado», sí
pc modo apagado > /dev/null
mv "$NC" "$M/nc.aparte"
n1=$(pc modo exigido); n2=$(pc modo fuera); n3=$(pc modo apagado); pt=$(grep '^cliente=' "$C/.hispa/panel/panel.txt")
mv "$M/nc.aparte" "$NC"
if grep -q "aún no hay nginx delante del panel: sin él, el certificado no llega" <<< "$n1" && grep -q "aún no hay nginx delante del panel" <<< "$n2" && grep -q "el modo, «apagado»" <<< "$n3" && [ "$pt" = "cliente=apagado" ]; then
  ok "[mTLS] sin nginx delante del panel, «modo exigido» y «modo fuera» se niegan (el certificado no llegaría y el ayudante lo exigiría: nadie entraría); «apagado», sí; panel.txt sigue en apagado"
else ko "[mTLS] sin nginx: «$n1» «$n2» «$n3» | $pt"; fi
