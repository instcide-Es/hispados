# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_smb.sh - la parte 95 de pruebas.sh (SOLO=smb: las unidades de red
# por SMB 2/3 y el Entorno de red; castel/nucleo32/smb, unired.cas,
# uunired.cas), que lee este archivo («.»): la función parte_smb, con los
# ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# NO usa ningún Samba de verdad ni ninguna cuenta real: el servidor es el de
# pruebas (smb/pruebas/servidor_smb.py: SMB 2.0.2 a 3.1.1 escrito aquí, con
# NTLMv2, la firma, el cifrado y srvsvc), en 127.0.0.1 (QEMU lo ve como
# 10.0.2.2), con usuarios de mentira; y la red local, la de mentira
# (smb/pruebas/lan_falsa.py: mDNS, NetBIOS y WS-Discovery).
#
# 1. En Linux, con ASan y UBSan: los vectores oficiales (MD4, MD5, HMAC,
#    AES-CMAC, CCM, GCM, NTLMv2 de [MS-NLMP] 4.2.4 y la firma y la
#    preautenticación de SMB 3.1.1), el cliente contra el servidor de
#    pruebas en los cinco dialectos (firmando), cifrado (CCM y GCM), los
#    fallos (contraseña mala, firma mala, SMB1, invitado...), el corte y la
#    vuelta a entrar, la lista de recursos por srvsvc, y el fuzzing de los
#    analizadores (mDNS, NetBIOS, WS-Discovery, RPC, NTLM y las
#    conversaciones SMB grabadas y mutadas).
# 2. En QEMU: SMB.BIN y UNIRED.BIN (RED USAR, RED QUITAR...) contra el
#    servidor de pruebas: conectar con contraseña (con ñ; sin que salga en
#    ninguna parte), DIR, TYPE, COPY de ida y vuelta (1 MB), MD, REN, DEL
#    con nombres con acentos, la contraseña mala, un servidor que cifra, el
#    corte y la vuelta, buscar en la red de mentira y los recursos de un
#    equipo.
# Variables: FUZZ_SMB=n (vueltas del fuzzing; 400000 si no se dice).

parte_smb() {
echo "== Las unidades de red (SMB.BIN: SMB 2/3, NTLMv2, firma y cifrado) y el Entorno de red =="
local Y=$P/smb S=$AQUI/nucleo32/smb B PG PGL r
local SP=$S/pruebas/servidor_smb.py
rm -rf $Y; mkdir -p $Y
# --- 1. en Linux ---
B=$Y/obj
if ! bash $S/pruebas/hacer_anfitrion.sh $B > $Y/anf.txt 2>&1; then ko "las pruebas de SMB no se compilan en Linux: $(tail -n 3 $Y/anf.txt | tr '\n' ' ')"; return; fi
$B/vectores > $Y/vectores.txt 2>&1
if grep -q "^== vectores: [0-9]* bien, 0 mal ==" $Y/vectores.txt && ! grep -q "Sanitizer\|runtime error" $Y/vectores.txt; then
  ok "los vectores oficiales: $(grep -o '[0-9]* bien' $Y/vectores.txt) (MD4, MD5, HMAC, AES-CMAC RFC 4493, CCM RFC 3610, GCM, NTLMv2 de [MS-NLMP] 4.2.4, SMB 3.1.1)"
else ko "los vectores: $(grep -m 3 'FAIL\|mal ==\|Sanitizer' $Y/vectores.txt | tr '\n' ' ')"; fi
# un servidor de pruebas: srv NOMBRE opciones... (en $Y/NOMBRE; su puerto, en $PU)
srv() {
  local n=$1; shift
  mkdir -p $Y/$n/rec $Y/$n/ctl
  setsid timeout 1500 python3 -I $SP $Y/$n/ctl --recurso intercambio=$Y/$n/rec --recurso fotos=$Y/$n/rec --usuario 'carlos:Contraseña1' --usuario 'prueba:Clave-ñ1' "$@" > $Y/$n/ctl/salida 2>&1 &
  PG=$!
  for _ in $(seq 100); do [ -s $Y/$n/ctl/puerto ] && break; sleep 0.1; done
  PU=$(cat $Y/$n/ctl/puerto 2> /dev/null)
}
para() { kill -- -$PG 2> /dev/null; wait $PG 2> /dev/null; }
cli() { ASAN_OPTIONS=detect_leaks=0 timeout 90 $B/cliente "$@" 2>&1; }
# los cinco dialectos, firmando (el servidor lo exige)
for d in 202 210 300 302 311; do
  srv d$d --dialecto $d --exige-firma; cli $PU carlos 'Contraseña1' intercambio $d > $Y/d$d.txt; para
  # (por debajo de 3.1.1, además, el dialecto comprobado con el servidor: «validado 1»)
  if grep -q "^== cliente: [1-9][0-9]* bien, 0 mal ==" $Y/d$d.txt && grep -q "firma 1" $Y/d$d.txt && { [ $d = 311 ] || grep -q "validado 1" $Y/d$d.txt; } && ! grep -q "Sanitizer\|runtime error" $Y/d$d.txt; then
    ok "Linux: SMB $(case $d in 202) echo 2.0.2 ;; 210) echo 2.1 ;; 300) echo 3.0 ;; 302) echo 3.0.2 ;; *) echo 3.1.1 ;; esac) firmando (el servidor lo exige)$([ $d = 311 ] || echo ', con el dialecto comprobado'): crear, escribir, leer, listar, «canción ñandú.txt», cambiar de nombre, 1 MB, borrar ($(grep -o '[0-9]* bien' $Y/d$d.txt))"
  else ko "Linux: SMB $d: $(grep -m 3 'FAIL\|entrar:\|Sanitizer\|runtime' $Y/d$d.txt | tr '\n' ' ')"; fi
done
# cifrado
for c in "c311g:--dialecto 311 --cifra --cifrado gcm:311:AES-128-GCM (3.1.1)" "c311c:--dialecto 311 --cifra --cifrado ccm:311:AES-128-CCM (3.1.1)" \
         "c300:--dialecto 300 --cifra:300:AES-128-CCM (3.0, la sesión entera)" "c302:--dialecto 302 --cifra-recurso:302:AES-128-CCM (3.0.2, solo ese recurso)"; do
  IFS=: read -r n o d q <<< "$c"
  # shellcheck disable=SC2086
  srv $n $o; cli $PU carlos 'Contraseña1' intercambio $d > $Y/$n.txt; para
  if grep -q "^== cliente: [1-9][0-9]* bien, 0 mal ==" $Y/$n.txt && grep -q "cifra 1" $Y/$n.txt && ! grep -q "Sanitizer\|runtime error" $Y/$n.txt; then ok "Linux: cifrado $q: todo lo de antes, cifrado"
  else ko "Linux: cifrado $q: $(grep -m 3 'FAIL\|entrar:\|Sanitizer' $Y/$n.txt | tr '\n' ' ')"; fi
done
# (visto con Samba 4.23) el servidor que cifra «si se puede» («server smb
# encrypt = desired») pone ENCRYPT_DATA en todas las sesiones, también en 2.1,
# donde no se cifra: esa bandera solo cuenta en 3.x ([MS-SMB2] 3.2.5.3.1), y
# en 2.1 se entra y se trabaja firmando; en 3.1.1 se cifra
srv ds210 --dialecto 210 --cifra-deseada --exige-firma; cli $PU carlos 'Contraseña1' intercambio 210 > $Y/ds210.txt; para
srv ds311 --dialecto 311 --cifra-deseada; cli $PU carlos 'Contraseña1' intercambio 311 > $Y/ds311.txt; para
if grep -q "^== cliente: [1-9][0-9]* bien, 0 mal ==" $Y/ds210.txt && grep -q "dialecto 210 firma 1 cifra 0/" $Y/ds210.txt && grep -q "^== cliente: [1-9][0-9]* bien, 0 mal ==" $Y/ds311.txt && grep -q "dialecto 311 firma 1 cifra 1/" $Y/ds311.txt \
   && ! grep -q "Sanitizer\|runtime error" $Y/ds210.txt $Y/ds311.txt; then
  ok "Linux: un servidor que cifra «si se puede» (como Samba con «server smb encrypt = desired»: la bandera de cifrar en todas las sesiones): en 2.1, donde no cuenta, se entra y va todo firmando; en 3.1.1, todo cifrado"
else ko "Linux: el servidor que cifra «si se puede»: $(grep -h -m 3 'FAIL\|entrar:\|Sanitizer' $Y/ds210.txt $Y/ds311.txt | tr '\n' ' ')"; fi
# (SM-19) el nonce del cifrado: un contador puro por conexión (1, 2, 3...; el
# resto del campo a cero), que el servidor de pruebas mira en cada mensaje
r=1
for n in c311g c311c c300 c302; do
  grep -q "nonce del cliente: contador 1$" $Y/$n/ctl/registro && grep -q "nonce del cliente: contador 10$" $Y/$n/ctl/registro && ! grep -q "nonce REPETIDO\|nonce que no es" $Y/$n/ctl/registro || r=0
done
if [ $r = 1 ]; then ok "Linux (SM-19): en las cuatro sesiones cifradas (GCM y CCM), el nonce de cada mensaje del cliente es un contador que solo sube (1, 2, 3...; el resto, a cero): ninguno repetido, y no depende del azar"
else ko "Linux (SM-19): el nonce del cifrado: $(grep -h -m 2 'nonce' $Y/c311g/ctl/registro $Y/c311c/ctl/registro $Y/c300/ctl/registro $Y/c302/ctl/registro | tr '\n' ' ' | cut -c1-300)"; fi
# (SM-19) el azar: el cliente de pruebas usa el pozo de SMB.BIN con un «núcleo»
# muerto (ceros, sin ciclos ni tics). Dos procesos sacarían lo mismo; como se
# remueve lo que manda cada servidor (su GUID y su sal; su reto de NTLM), el
# reto del cliente (8 octetos de su azar, que el servidor apunta) no se repite.
# Con SMB_SIN_REMOVER=1 (sin lo de SM-19), sí: los dos, iguales
for n in z1 z2; do srv $n --dialecto 302; cli $PU carlos 'Contraseña1' intercambio 302 entrar > $Y/$n.txt; para; done
for n in z3 z4; do srv $n --dialecto 302; SMB_SIN_REMOVER=1 cli $PU carlos 'Contraseña1' intercambio 302 entrar > $Y/$n.txt; para; done
rz() { grep -m1 -o "reto del cliente [0-9a-f]*" $Y/$1/ctl/registro; }
if [ -n "$(rz z1)" ] && [ -n "$(rz z3)" ] && [ "$(rz z1)" != "$(rz z2)" ] && [ "$(rz z3)" = "$(rz z4)" ] && [ "$(rz z1)" != "$(rz z3)" ] && grep -q "^entrar: 0 " $Y/z1.txt && grep -q "^entrar: 0 " $Y/z4.txt; then
  ok "Linux (SM-19): con el azar del núcleo MUERTO (siempre ceros), dos conexiones sacan retos de NTLM distintos, porque en el azar se remueve lo que manda cada servidor; sin removerlo salían iguales ($(rz z3 | cut -d' ' -f4))"
else ko "Linux (SM-19): el azar con el núcleo muerto: $(rz z1) / $(rz z2) / sin remover: $(rz z3) / $(rz z4)"; fi
# (SM-17) los nombres del servidor con letras que no están en la 437 (se ven
# con «_»): leer, lo ambiguo (no se toca), crear (el nombre tal cual), borrar
# y cambiar de nombre el único; y lo que queda en el servidor
mkdir -p "$Y/per/rec/car→peta"
printf uno > "$Y/per/rec/solo→.txt"; printf literal > $Y/per/rec/doble_.txt; printf flecha > "$Y/per/rec/doble→.txt"; printf a > "$Y/per/rec/par→.txt"; printf b > "$Y/per/rec/par中.txt"
printf vieja > "$Y/per/rec/nueva→.txt"; printf dentro > "$Y/per/rec/car→peta/dentro.txt"
srv per --dialecto 311 --exige-firma; cli $PU carlos 'Contraseña1' intercambio 311 perdidos > $Y/per.txt; para
if grep -q "^== cliente: 18 bien, 0 mal ==" $Y/per.txt && ! grep -q "Sanitizer\|runtime error" $Y/per.txt; then
  ok "Linux (SM-17): letras del servidor sin sitio en la 437: leer por el nombre que se ve; BORRAR, ESCRIBIR, CAMBIAR DE NOMBRE y ATRIBUTOS de un nombre ambiguo, negados; crear, tal cual; el único que se ve así, el de verdad (18 comprobaciones)"
else ko "Linux (SM-17): $(grep -m 3 'FAIL\|mal ==\|Sanitizer' $Y/per.txt | tr '\n' ' ')"; fi
if [ "$(cat $Y/per/rec/doble_.txt)" = literal ] && [ "$(cat "$Y/per/rec/doble→.txt")" = flecha ] && [ "$(cat "$Y/per/rec/par→.txt")$(cat "$Y/per/rec/par中.txt")" = ab ] \
   && [ "$(cat "$Y/per/rec/nueva→.txt")" = vieja ] && [ "$(cat $Y/per/rec/nueva_.txt 2> /dev/null)" = nueva ] && [ ! -e "$Y/per/rec/solo→.txt" ] \
   && [ -f "$Y/per/rec/car→peta/hecho_.txt" ] && [ -d "$Y/per/rec/car→peta/sub_" ] && [ "$(cat "$Y/per/rec/car→peta/movido_.txt" 2> /dev/null)" = dentro ] && [ ! -e "$Y/per/rec/car→peta/dentro.txt" ] \
   && [ "$(ls $Y/per/rec | wc -l)" = 7 ]; then
  ok "Linux (SM-17): en el servidor, después: los ambiguos, intactos (los cuatro); «nueva→.txt» sin pisar y «nueva_.txt» creada; «solo→.txt» borrado; lo creado y lo movido, dentro de «car→peta»; y nada más"
else ko "Linux (SM-17): en el servidor: $(ls -R $Y/per/rec | tr '\n' ' ')"; fi
# (SM-21) lo mismo contra un servidor que NO filtra las listas por el patrón
# (lo da todo, y de tres en tres): el cliente filtra lo que llega
mkdir -p "$Y/per2/rec/car→peta"
printf uno > "$Y/per2/rec/solo→.txt"; printf literal > $Y/per2/rec/doble_.txt; printf flecha > "$Y/per2/rec/doble→.txt"; printf a > "$Y/per2/rec/par→.txt"; printf b > "$Y/per2/rec/par中.txt"
printf vieja > "$Y/per2/rec/nueva→.txt"; printf dentro > "$Y/per2/rec/car→peta/dentro.txt"
srv per2 --dialecto 302 --sin-patron --lista-corta 3; cli $PU carlos 'Contraseña1' intercambio 302 perdidos > $Y/per2.txt; para
if grep -q "^== cliente: 18 bien, 0 mal ==" $Y/per2.txt && ! grep -q "Sanitizer\|runtime error" $Y/per2.txt && grep -q "lista: patrón \*: " $Y/per2/ctl/registro && grep -q "lista: patrón doble\*\.txt: 2 de " $Y/per/ctl/registro; then
  ok "Linux (SM-21): al servidor se le pide solo lo que casa con el nombre («doble_.txt» -> el patrón «doble*.txt»: 2 entradas); y contra un servidor que no filtra (lo da todo, de tres en tres), las mismas 18 comprobaciones: el cliente mira lo que llega"
else ko "Linux (SM-21): el patrón de las listas: $(grep -m 3 'FAIL\|mal ==\|Sanitizer' $Y/per2.txt | tr '\n' ' ') / $(grep -m 2 'lista: patrón' $Y/per/ctl/registro | tr '\n' ' ')"; fi
# (SM-21) una carpeta grande: 4.000 «foto_NNNN.jpg» (nombres NORMALES con «_»),
# más dos con una flecha y uno con un emoji. Borrar 500 seguidos va y es rápido:
# cada lista que da el servidor trae una o dos entradas, no la carpeta
mkdir -p $Y/mu/rec/muchos $Y/mu2/rec
for r in $(seq 0 3999); do echo x > $Y/mu/rec/muchos/$(printf 'foto_%04d.jpg' $r); done
echo f > "$Y/mu/rec/muchos/foto→0500.jpg"; echo g > "$Y/mu/rec/muchos/foto→9999.jpg"; printf emoji > "$Y/mu/rec/muchos/cara😀.jpg"
cp -r $Y/mu/rec/muchos $Y/mu2/rec/muchos
srv mu --dialecto 311 --exige-firma; cli $PU carlos 'Contraseña1' intercambio 311 muchos > $Y/mu.txt; para
r=$(grep -o "en [0-9]* ms" $Y/mu.txt | grep -o "[0-9]*")
if grep -q "^== cliente: 6 bien, 0 mal ==" $Y/mu.txt && ! grep -q "Sanitizer\|runtime error" $Y/mu.txt && grep -q "^muchos: 500 borrados de 500 " $Y/mu.txt && [ "${r:-99999}" -lt 60000 ] \
   && [ "$(ls $Y/mu/rec/muchos | wc -l)" = 3502 ] && [ -e "$Y/mu/rec/muchos/foto→0500.jpg" ] && [ -e $Y/mu/rec/muchos/foto_0500.jpg ] && [ ! -e "$Y/mu/rec/muchos/foto→9999.jpg" ] \
   && [ "$(cat $Y/mu/rec/muchos/foto_0501.jpg)" = escrito ] && [ "$(grep -c 'lista: patrón' $Y/mu/ctl/registro)" -ge 500 ] && ! grep "lista: patrón" $Y/mu/ctl/registro | grep -v -q ": [012] de "; then
  ok "Linux (SM-21): en una carpeta de 4.003 archivos, borrar 500 «foto_NNNN.jpg» seguidos: los 500, en $r ms (con ASan y el servidor en Python); ninguna lista del servidor trae más de 2 entradas; el ambiguo no se toca, el de la flecha y el del emoji se encuentran, y se abre para escribir"
else ko "Linux (SM-21): la carpeta grande: $(grep -m 4 'muchos:\|FAIL\|Sanitizer' $Y/mu.txt | tr '\n' ' ') quedan $(ls $Y/mu/rec/muchos | wc -l); listas: $(grep 'lista: patrón' $Y/mu/ctl/registro | sed 's/.*: //' | sort | uniq -c | sort -rn | head -n 3 | tr '\n' ' ')"; fi
# y si el servidor no filtra y da las listas de cinco en cinco (más de 800 por
# cada nombre: antes, con más de 512, «no mirada» y no se podía borrar): va igual
srv mu2 --dialecto 302 --sin-patron --lista-corta 5; SMB_MUCHOS=3 cli $PU carlos 'Contraseña1' intercambio 302 muchos > $Y/mu2.txt; para
r=$(grep -c "^14 " $Y/mu2/ctl/registro)
if grep -q "^== cliente: 6 bien, 0 mal ==" $Y/mu2.txt && ! grep -q "Sanitizer\|runtime error" $Y/mu2.txt && [ "$r" -gt 3000 ] && [ "$(ls $Y/mu2/rec/muchos | wc -l)" = 3999 ]; then
  ok "Linux (SM-21): la misma carpeta en un servidor que no filtra y da 5 entradas por lista (801 listas por nombre, más de las 512 de antes): se sigue hasta el final y se borra igual ($r listas pedidas en total)"
else ko "Linux (SM-21): la carpeta grande sin filtro del servidor: $(grep -m 4 'muchos:\|FAIL\|Sanitizer' $Y/mu2.txt | tr '\n' ' ') listas: $r; quedan $(ls $Y/mu2/rec/muchos | wc -l)"; fi
rm -rf $Y/mu/rec $Y/mu2/rec
# lo que tiene que fallar (o entrar de otra manera): «entrar: CÓDIGO»
caso() {      # qué, lo esperado (expresión), opciones del servidor (con «|»), usuario, clave, recurso, dialecto
  local que=$1 esp=$2 o=$3
  shift 3
  # shellcheck disable=SC2086
  srv caso ${o//|/ }; cli $PU "$1" "$2" "$3" "$4" entrar > $Y/caso.txt; para
  if grep -q "^entrar: $esp" $Y/caso.txt && ! grep -q "Sanitizer\|runtime error" $Y/caso.txt; then ok "Linux: $que ($(grep -m1 '^entrar:' $Y/caso.txt | cut -c1-90))"
  else ko "Linux: $que: $(grep -m 2 '^entrar:\|Sanitizer\|runtime' $Y/caso.txt | tr '\n' ' ')"; fi
  rm -rf $Y/caso
}
caso "la contraseña mala: «usuario o contraseña incorrectos»" "-104 (usuario o contraseña incorrectos" "--dialecto|311" carlos mala intercambio 311
caso "un usuario que no existe: lo mismo" "-104 (usuario o contraseña incorrectos" "--dialecto|311" nadie x intercambio 311
caso "un recurso que no existe" "-106" "--dialecto|311" carlos 'Contraseña1' noexiste 311
# (visto con Samba 4.23, «server smb encrypt = required»: niega la sesión que
# no va a poder cifrar con STATUS_ACCESS_DENIED, con la contraseña buena)
caso "un servidor que exige cifrado y solo se acuerda SMB 2.1 (lo niega con ACCESS_DENIED, como Samba): se dice que exige cifrado" "-107 (el servidor no deja entrar: seguramente exige cifrado, y solo se ha podido acordar SMB 2" "--dialecto|210|--cifra" carlos 'Contraseña1' intercambio 210
caso "un servidor que exige cifrado, sin usuario: no se entra" "-115" "--dialecto|311|--cifra|--invitado" '' '' intercambio 311
caso "un recurso que exige cifrado, en SMB 2.1 (lo niega el TREE_CONNECT): se dice" "-111 (el servidor no deja entrar en ese recurso (si exige cifrado" "--dialecto|210|--cifra-recurso" carlos 'Contraseña1' intercambio 210
caso "un servidor que cifra «si se puede», sin usuario en 3.1.1 (Samba contestaría cifrado): no se sigue, y se dice" "-107 (el servidor cifra la sesión, y sin usuario no se puede" "--dialecto|311|--cifra-deseada|--invitado" '' '' intercambio 311
caso "la firma del servidor mala (3.1.1): no se sigue" "-103" "--mal-firma" carlos 'Contraseña1' intercambio 311
caso "la firma del servidor mala (2.0.2): no se sigue" "-103" "--mal-firma|--dialecto|202" carlos 'Contraseña1' intercambio 202
caso "VALIDATE_NEGOTIATE que no cuadra (3.0.2: un intermediario que rebaja el dialecto)" "-116" "--dialecto|302|--mal-validar" carlos 'Contraseña1' intercambio 302
caso "VALIDATE_NEGOTIATE que no cuadra en 2.0.2 (antes no se preguntaba)" "-116 (la comprobación del dialecto no cuadra" "--dialecto|202|--mal-validar" carlos 'Contraseña1' intercambio 311
caso "VALIDATE_NEGOTIATE que no cuadra en 2.1" "-116 (la comprobación del dialecto no cuadra" "--dialecto|210|--mal-validar" carlos 'Contraseña1' intercambio 311
caso "un intermediario quita los dialectos 3.x del NEGOTIATE (el servidor sabe 3.1.1; se queda en 2.0.2): se nota y no se entra" "-116 (el servidor corta la conexión al comprobar el dialecto" "--dialecto|311|--rebaja|202" carlos 'Contraseña1' intercambio 311
caso "lo mismo, rebajando a 2.1" "-116 (el servidor corta la conexión al comprobar el dialecto" "--dialecto|311|--rebaja|210" carlos 'Contraseña1' intercambio 311
caso "un servidor 2.0.2 que se niega a comprobar (ACCESS_DENIED): no se entra" "-116 (el servidor se niega a comprobar el dialecto" "--dialecto|202|--niega-validar" carlos 'Contraseña1' intercambio 311
caso "un servidor 2.0.2 de verdad que no sabe la comprobación (error firmado): se entra" "0 .* dialecto 202 firma 1 .* validado 0" "--dialecto|202|--sin-validar" carlos 'Contraseña1' intercambio 311
caso "un servidor que solo sabe SMB1: no se usa (inseguro)" "-109" "--solo-smb1" carlos 'Contraseña1' intercambio 311
caso "con usuario dado, el servidor ofrece entrar como invitado (usuario desconocido): es un ERROR, no una conexión" "-117 (el servidor no ha aceptado su usuario: ha ofrecido entrar como invitado)" "--invitado" visita x intercambio 311
caso "lo mismo con el usuario y la contraseña buenos (alguien en medio que contesta «invitado»), en 3.1.1" "-117 (el servidor no ha aceptado su usuario" "--todos-invitados" carlos 'Contraseña1' intercambio 311
caso "y en 2.0.2" "-117 (el servidor no ha aceptado su usuario" "--todos-invitados|--dialecto|202" carlos 'Contraseña1' intercambio 202
caso "sin usuario (se pide entrar como invitado), si el servidor lo deja: entra, como invitado" "0 .* invitado 1" "--invitado" "" "" intercambio 311
caso "sin usuario cuando el servidor exige firmar: no (sin clave no se puede firmar)" "-108" "--invitado|--exige-firma" "" "" intercambio 311
caso "sin usuario, si el servidor no lo deja: «el servidor no deja entrar sin usuario»" "-115" "--dialecto|311" "" "" intercambio 311
# (SM-16) con usuario, la firma se EXIGE (SIGNING_REQUIRED en el NEGOTIATE) aunque
# el servidor no la pida; sin usuario (invitado), solo se ofrece
srv m1 --dialecto 311; cli $PU carlos 'Contraseña1' intercambio 311 entrar > $Y/m1.txt; para
srv m2 --dialecto 202; cli $PU carlos 'Contraseña1' intercambio 202 entrar > $Y/m2.txt; para
srv m3 --dialecto 311 --invitado; cli $PU "" "" intercambio 311 entrar > $Y/m3.txt; para
if grep -q "modo de seguridad del cliente 3$" $Y/m1/ctl/registro && grep -q "^entrar: 0 .* firma 1 " $Y/m1.txt && grep -q "modo de seguridad del cliente 3$" $Y/m2/ctl/registro \
   && grep -q "^entrar: 0 .* firma 1 " $Y/m2.txt && grep -q "modo de seguridad del cliente 1$" $Y/m3/ctl/registro && grep -q "^entrar: 0 .* firma 0 .* invitado 1" $Y/m3.txt; then
  ok "Linux: con usuario, el cliente EXIGE la firma (modo de seguridad 3 en el NEGOTIATE, 3.1.1 y 2.0.2) aunque el servidor no la pida, y la sesión va firmada; sin usuario, solo la ofrece (1)"
else ko "Linux: la firma obligatoria con usuario: $(grep -h 'modo de seguridad' $Y/m1/ctl/registro $Y/m2/ctl/registro $Y/m3/ctl/registro | tr '\n' ' ') $(grep -h '^entrar:' $Y/m1.txt $Y/m3.txt | tr '\n' ' ')"; fi
# el corte: el servidor corta la conexión y se vuelve a entrar
for d in 311 202; do
  srv corte$d --dialecto $d --corta 7; cli $PU carlos 'Contraseña1' intercambio $d corte > $Y/corte$d.txt; para
  if grep -q "^== cliente: [1-9][0-9]* bien, 0 mal ==" $Y/corte$d.txt && ! grep -q "Sanitizer\|runtime error" $Y/corte$d.txt; then ok "Linux: SMB $d: el servidor corta la conexión y se vuelve a entrar sola ($(grep -o '[0-9]* bien' $Y/corte$d.txt))"
  else ko "Linux: el corte ($d): $(grep -m 3 'FAIL\|Sanitizer' $Y/corte$d.txt | tr '\n' ' ')"; fi
done
# los recursos de un equipo (IPC$ y srvsvc NetShareEnumAll, DCE/RPC)
srv rec --dialecto 311; cli $PU carlos 'Contraseña1' IPC\$ 311 recursos > $Y/rec.txt; para
if grep -q "^recursos: [1-9]" $Y/rec.txt && grep -q "\[INTERCAMBIO\]\|\[intercambio\]" $Y/rec.txt && grep -q "\[FOTOS\]\|\[fotos\]" $Y/rec.txt; then ok "Linux: los recursos compartidos (IPC\$, srvsvc NetrShareEnum por DCE/RPC): $(grep -o '\[[^]]*\]' $Y/rec.txt | tr '\n' ' ')"
else ko "Linux: los recursos: $(head -n 3 $Y/rec.txt | tr '\n' ' ')"; fi
# grabar seis conversaciones (para mutarlas en el fuzzing): en 3.1.1, 3.0.2 y
# 2.0.2, la de los archivos (smb/pruebas/secuencia.h: CREATE, READ, WRITE,
# QUERY_DIRECTORY, QUERY_INFO, CLOSE y un error, con sus datos) y la de
# IPC$ con srvsvc. Sin usuario (de invitado, sin firma): así la repite el
# fuzzing, que no tiene la clave
for d in 311 302 202; do
  srv gr$d --dialecto $d --invitado
  mkdir -p $Y/gr$d/rec/a; head -c 3000 /dev/urandom > $Y/gr$d/rec/a/b.txt; echo hola > $Y/gr$d/rec/otro.txt; echo flecha > "$Y/gr$d/rec/a/b→.txt"
  SMB_GRABA=$Y/conv_archivos_$d.bin cli $PU "" "" intercambio $d graba > $Y/graba$d.txt; para
  srv gi$d --dialecto $d --invitado; SMB_GRABA=$Y/conv_ipc_$d.bin cli $PU "" "" IPC\$ $d recursos > $Y/grabai$d.txt; para
done
if [ "$(cat $Y/graba311.txt $Y/graba302.txt $Y/graba202.txt | grep -c '^graba: 0')" = 3 ] && [ "$(cat $Y/grabai311.txt $Y/grabai302.txt $Y/grabai202.txt | grep -c '^recursos: [1-9]')" = 3 ]; then
  ok "Linux: seis conversaciones grabadas para el fuzzing (3.1.1, 3.0.2 y 2.0.2; archivos e IPC\$): $(cat $Y/conv_*.bin | wc -c) octetos"
else ko "Linux: las conversaciones para el fuzzing no se graban: $(grep -h -m1 'entrar:' $Y/graba*.txt | cut -c1-80 | tr '\n' ' ')"; fi
ASAN_OPTIONS=detect_leaks=0 timeout 1800 $B/fuzz_analizadores ${FUZZ_SMB:-400000} 11 $Y/conv_archivos_311.bin $Y/conv_ipc_311.bin $Y/conv_archivos_302.bin $Y/conv_ipc_302.bin $Y/conv_archivos_202.bin $Y/conv_ipc_202.bin > $Y/fuzz.txt 2>&1
r=$?
if [ $r = 0 ] && grep -q "^== fuzzing: .* 0 mal ==" $Y/fuzz.txt && [ "$(grep -c 'OK   SMB2: la conversación grabada, sin mutar, entra y se lee hasta el final' $Y/fuzz.txt)" = 6 ] && ! grep -q "Sanitizer\|runtime error" $Y/fuzz.txt; then
  ok "fuzzing con ASan y UBSan: ${FUZZ_SMB:-400000} entradas al azar y mutadas (mDNS con bucles de compresión, NetBIOS, WS-Discovery con DOCTYPE y entidades, RPC, NTLM con retos grandes) y las seis conversaciones SMB grabadas, mutadas $(( ${FUZZ_SMB:-400000} / 4 )) veces cada una: ni un fallo ($(grep -o '[0-9]* bien' $Y/fuzz.txt) a mano)"
else ko "fuzzing ($r): $(grep -m 3 'FAIL\|Sanitizer\|runtime error\|mal ==' $Y/fuzz.txt | tr '\n' ' ')"; fi
# --- 2. en QEMU ---
export MTOOLS_SKIP_CHECK=1
if bash $S/hacer.sh $Y/SMB.BIN > $Y/hacer.txt 2>&1; then ok "nucleo32/smb/hacer.sh: SMB.BIN, un programa del anillo 3 ($(stat -c %s $Y/SMB.BIN) octetos, -march=i586)"
else ko "SMB.BIN no se compila: $(tail -n 3 $Y/hacer.txt | tr '\n' ' ')"; return; fi
if strings $Y/SMB.BIN | grep -qi "NT LM 0.12\|PC NETWORK PROGRAM"; then ko "SMB.BIN lleva los dialectos de SMB1"; else ok "SMB.BIN no lleva SMB1 (ni «NT LM 0.12» ni «PC NETWORK PROGRAM»)"; fi
# (SEMILLA_SMB=archivo: un núcleo ya hecho de estos mismos fuentes, para repetir la prueba sin esperar a nasm)
if [ -n "${SEMILLA_SMB:-}" ]; then cp "$SEMILLA_SMB" $Y/SEMILLA.BIN
else python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $Y/semilla.asm > /dev/null && nasm -f bin $Y/semilla.asm -o $Y/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }; fi
if ! $AQUI/nucleo32/disco.sh $Y/base.img 32 red smb > $Y/disco.txt 2>&1; then ko "disco.sh ... red smb: $(tail -n 2 $Y/disco.txt)"; return; fi
# el servidor principal (3.1.1, exige firmar), uno que cifra (3.0.2, el
# recurso), uno que corta, y la red de mentira
mkdir -p $Y/q1/rec/Documentos
printf 'Hola desde la Raspberry de pruebas.\r\nSegunda linea.\r\n' > $Y/q1/rec/leeme.txt
printf 'Dentro de Documentos.\r\n' > "$Y/q1/rec/Documentos/canción del año.txt"
head -c 1048576 /dev/urandom > $Y/grande.bin
mkdir -p $Y/q2/rec $Y/q3/rec
printf 'Las fotos, cifradas.\r\n' > $Y/q2/rec/leeme.txt
printf 'Tras el corte, sigue.\r\n' > $Y/q3/rec/leeme.txt
# (SM-9) una carpeta «trampa» en un servidor malo: entre sus dos archivos de
# verdad da dieciséis entradas con nombres que un disco no puede traer
# («..\MALO1.TXT», «a/MALO3.TXT», «c:MALO4.TXT», «MALO5 con espacio final »...)
mkdir -p $Y/q1/rec/trampa
printf 'El archivo bueno de la trampa.\r\n' > $Y/q1/rec/trampa/bueno.txt
printf 'La marca de la trampa.\r\n' > $Y/q1/rec/trampa/trampa.txt
# (SM-17) una carpeta con nombres que llevan letras sin sitio en la página 437
# (una flecha): en Hispa se enseñan con «_»
mkdir -p $Y/q1/rec/perdidos
printf 'La nota de la flecha.\r\n' > "$Y/q1/rec/perdidos/nota→.txt"
printf 'El doble de verdad.\r\n' > $Y/q1/rec/perdidos/doble_.txt
printf 'El doble de la flecha.\r\n' > "$Y/q1/rec/perdidos/doble→.txt"
printf 'La vieja.\r\n' > "$Y/q1/rec/perdidos/nueva→.txt"
printf 'Texto nuevo.\r\n' > $Y/q1/rec/perdidos/texto.txt
printf 'Para borrar.\r\n' > "$Y/q1/rec/perdidos/unico→.txt"
printf 'Para cambiar de nombre.\r\n' > "$Y/q1/rec/perdidos/viejo→.txt"
# (SM-20) uno que el servidor no deja borrar (un permiso: no es un nombre ambiguo)
printf 'No se deja borrar.\r\n' > $Y/q1/rec/perdidos/prohibido.txt
# (SM-21) una carpeta de 3.000 «foto_NNNN.jpg» y, con una flecha, «foto→0050.jpg»
mkdir -p $Y/q1/rec/muchos
for r in $(seq 0 2999); do echo x > $Y/q1/rec/muchos/$(printf 'foto_%04d.jpg' $r); done
echo f > "$Y/q1/rec/muchos/foto→0050.jpg"
# (ND-4, al juntar con nombres-disco) la llamada 266 (el sitio de la entrada, de los volúmenes de disco) sobre
# la unidad de red: una carpeta para ND4.BIN (smb/pruebas/und4.cas) y otra para Mi equipo
# (los nombres de Mi equipo, cortos: en la vista de iconos los de más de diez letras van en dos renglones y «:busca» no los halla)
mkdir -p $Y/q1/rec/nd4/vacia $Y/q1/rec/nd4/vacia2 $Y/q1/rec/eq
printf 'El tres de la red.\r\n' > $Y/q1/rec/nd4/tres.txt; printf 'Para quitar.\r\n' > $Y/q1/rec/nd4/quitame.txt
printf 'El uno de la red.\r\n' > $Y/q1/rec/nd4/uno.txt; printf 'El dos.\r\n' > $Y/q1/rec/nd4/dos.txt; printf 'Para borrar.\r\n' > $Y/q1/rec/nd4/borrame.txt
printf 'Para copiar a C:.\r\n' > $Y/q1/rec/eq/copia.txt; printf 'Con el nombre viejo.\r\n' > "$Y/q1/rec/eq/viejo.txt"; printf 'Este sobra.\r\n' > $Y/q1/rec/eq/sobra.txt
srv q1 --dialecto 311 --exige-firma --nombres-malos; local P1=$PU PG1=$PG
srv q2 --dialecto 302 --cifra-recurso; local P2=$PU PG2=$PG
srv q3 --dialecto 311 --corta 14; local P3=$PU PG3=$PG
mkdir -p $Y/lan
setsid timeout 1500 python3 -I $S/pruebas/lan_falsa.py $Y/lan > $Y/lan/salida 2>&1 &
PGL=$!
for _ in $(seq 100); do [ -s $Y/lan/puertos ] && break; sleep 0.1; done
lp() { grep "^$1=" $Y/lan/puertos | cut -d= -f2; }
printf 'Descubrir=10.0.2.2\r\nPuertoMDNS=%s\r\nPuertoNBNS=%s\r\nPuertoWSD=%s\r\n' $(lp mdns) $(lp nbns) $(lp wsd) > $Y/SMB.INI
cp $Y/base.img $Y/q.img
mmd -i $Y/q.img ::SMB && mcopy -i $Y/q.img $Y/SMB.INI ::SMB/ && mcopy -i $Y/q.img $Y/grande.bin ::GRANDE.BIN
# (SM-13) SITIO.BIN: un programa cualquiera que pide todas las órdenes de SMB.BIN con 0, 1 y 2 octetos de sitio
python3 -I $AQUI/ccastel.py $S/pruebas/usitio.cas -o $Y/usitio.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $Y/usitio.asm -o $Y/SITIO.BIN && mcopy -i $Y/q.img $Y/SITIO.BIN :: \
  || ko "SITIO.BIN (smb/pruebas/usitio.cas) no se compila"
python3 -I $AQUI/ccastel.py $S/pruebas/und4.cas -o $Y/und4.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $Y/und4.asm -o $Y/ND4.BIN && mcopy -i $Y/q.img $Y/ND4.BIN :: \
  || ko "ND4.BIN (smb/pruebas/und4.cas) no se compila"
mdir -/ -b -i $Y/q.img :: 2> /dev/null | sort > $Y/disco_antes.txt
Q='\\10.0.2.2'
ESCRIBE=1 DISCO=$Y/q.img ARRANQUE=ordenes MODULOS= MEMORIA=256 QEMU_MAS="-nic user,model=e1000" timeout 1000 $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 3" \
  "red usar z: $Q:$P1\\intercambio prueba" ":pausa 1" "Clave-ñ1" ":pausa 8" "red lista" ":pausa 2" \
  "dir z:\\" ":pausa 3" "type z:\\leeme.txt" ":pausa 3" "dir \"z:\\documentos\"" ":pausa 3" "type \"z:\\documentos\\canción del año.txt\"" ":pausa 3" \
  "md \"z:\\Carpeta año\"" ":pausa 3" "copy grande.bin \"z:\\Carpeta año\\grande.bin\"" ":pausa 25" "copy \"z:\\Carpeta año\\grande.bin\" vuelta.bin" ":pausa 25" \
  "copy z:\\leeme.txt \"z:\\Carpeta año\\copia ñ.txt\"" ":pausa 4" "ren \"z:\\Carpeta año\\copia ñ.txt\" \"nombre largo cambiado.txt\"" ":pausa 4" \
  "dir \"z:\\Carpeta año\"" ":pausa 3" "del z:\\leeme.txt" ":pausa 3" "dir z:\\" ":pausa 3" "z:" ":pausa 1" "cd documentos" ":pausa 2" "dir" ":pausa 3" "c:" ":pausa 1" \
  "echo ANTES-DE-LA-TRAMPA" "dir z:\\trampa" ":pausa 4" "echo DESPUES-DE-LA-TRAMPA" "md c:\\destino" ":pausa 1" "md c:\\destino\\dentro" ":pausa 1" \
  "copy z:\\trampa\\*.* c:\\destino\\dentro" ":pausa 8" "dir c:\\destino\\dentro" ":pausa 2" "type z:\\trampa\\bueno.txt" ":pausa 3" \
  "echo ANTES-DE-PERDIDOS" "dir z:\\perdidos" ":pausa 4" "type z:\\perdidos\\nota_.txt" ":pausa 3" "del z:\\perdidos\\doble_.txt" ":pausa 4" \
  "ren z:\\perdidos\\doble_.txt otro.txt" ":pausa 4" "del z:\\perdidos\\prohibido.txt" ":pausa 4" "copy z:\\perdidos\\texto.txt z:\\perdidos\\nueva_.txt" ":pausa 5" "del z:\\perdidos\\unico_.txt" ":pausa 4" \
  "ren z:\\perdidos\\viejo_.txt cambiado.txt" ":pausa 4" "echo DESPUES-DE-PERDIDOS" \
  "del z:\\muchos\\foto_00*.jpg" ":pausa 45" "echo DESPUES-DE-MUCHOS" \
  "nd4 z:\\nd4" ":hasta 90 1 nd4: fin" ":pausa 2" "dir z:\\nd4" ":pausa 4" "echo DESPUES-DE-ND4" \
  "sitio" ":pausa 30" "red lista" ":pausa 2" "type z:\\trampa\\bueno.txt" ":pausa 3" \
  "red usar y: $Q:$P1\\intercambio prueba" ":pausa 1" "Mala-1" ":pausa 8" \
  "red usar x: $Q:$P2\\fotos carlos" ":pausa 1" "Contraseña1" ":pausa 8" "type x:\\leeme.txt" ":pausa 3" "dir x:\\" ":pausa 3" \
  "red usar w: $Q:$P3\\intercambio carlos" ":pausa 1" "Contraseña1" ":pausa 8" "dir w:\\" ":pausa 3" "dir w:\\" ":pausa 3" "dir w:\\" ":pausa 3" "dir w:\\" ":pausa 3" "type w:\\leeme.txt" ":pausa 4" \
  "red usar v: $Q:$P1\\noexiste carlos" ":pausa 1" "Contraseña1" ":pausa 8" \
  "red usar u: \\\\equiponoexiste\\recurso carlos" ":pausa 1" "Contraseña1" ":pausa 12" \
  "red buscar" ":pausa 8" "red ver $Q:$P1 carlos" ":pausa 1" "Contraseña1" ":pausa 8" \
  "red lista" ":pausa 2" "red quitar z:" ":pausa 3" "red quitar x:" ":pausa 3" "red quitar w:" ":pausa 3" "dir z:\\" ":pausa 2" "red lista" ":pausa 2" \
  "red registro" ":pausa 2" > $Y/qemu.sal 2>&1
tr -d '\r' < $Y/qemu.sal > $Y/qemu.txt
# --- 3. en QEMU: Mi equipo, «Conectar a unidad de red...» (a 800 x 600) ---
local GS=$Y/cap
mkdir -p $GS
cp $Y/base.img $Y/v.img
# (SM-9) ahora la trampa está en la raíz del recurso: es lo que enseña Mi equipo al abrir Z:
printf 'La marca de la trampa.\r\n' > $Y/q1/rec/trampa.txt
# (SM-17) y dos que se ven igual, para cambiarle el nombre a uno desde Mi equipo
printf 'No se deja tocar.\r\n' > $Y/q1/rec/prohibido     # (y uno que el servidor no deja cambiar: un permiso de allí)
printf 'El de verdad.\r\n' > $Y/q1/rec/igual_.txt; printf 'El de la flecha.\r\n' > "$Y/q1/rec/igual→.txt"
mmd -i $Y/v.img ::SMB && mcopy -i $Y/v.img $Y/SMB.INI ::SMB/
# (ND-4) Mi equipo, que ahora va «por sitio» (nombres-disco), en Z:: copiar de Z: a C:, de C: a Z:, cambiar un nombre y borrar
printf 'De C: a la red.\r\n' > $Y/local.txt
mmd -i $Y/v.img ::DESTZ ::ORIGZ && mcopy -i $Y/v.img $Y/local.txt ::ORIGZ/LOCAL.TXT
CAPTURAS=$GS ESCRIBE=1 DISCO=$Y/v.img ARRANQUE=escritorio MODULOS= MEMORIA=256 QEMU_MAS="-nic user,model=e1000" timeout 600 $AQUI/nucleo32/probar.sh $Y/SEMILLA.BIN ":pausa 4" \
  ":doble 60 40" ":pausa 5" ":clic 283 46" ":pausa 1" ":captura e1" ":busca CON 0 0 800 600 Conectar a unidad de red..." ":clic @CON" ":pausa 2" ":captura e2" \
  ":busca BUS 0 0 800 600 negrita Buscar equipos en la red" ":clic @BUS" ":pausa 8" ":captura e3" \
  ":clic @BUS-0-35" ":tecla end" ":tecla backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace backspace" ":escribe $Q:$P1\\intercambio" \
  ":busca USU 0 0 800 600 negrita Usuario (vac" ":clic @USU+0+24" ":escribe prueba" ":busca CLA 0 0 800 600 negrita Contraseña" ":clic @CLA+0+24" ":escribe Clave-ñ1" ":pausa 1" ":captura e4" \
  ":tecla ret" ":pausa 10" ":captura e5" ":busca UZ 0 0 800 600 (Z:)" ":doble @UZ" ":pausa 8" ":captura e6" \
  ":busca AMB 0 0 800 600 igual_.txt" ":clic @AMB" ":pausa 1" ":tecla f2" ":pausa 1" ":escribe otro" ":tecla ret" ":pausa 5" ":captura e7" \
  ":tecla esc" ":pausa 1" ":busca PRO 0 0 800 600 prohibido" ":clic @PRO" ":pausa 1" ":tecla f2" ":pausa 1" ":escribe otro" ":tecla ret" ":pausa 5" ":captura e8" \
  ":tecla esc" ":pausa 1" ":tecla f4" ":escribe Z:\\eq" ":tecla ret" ":pausa 6" ":captura z1" ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" \
  ":tecla f4" ":escribe C:\\DESTZ" ":tecla ret" ":pausa 4" ":tecla ctrl-v" ":pausa 10" ":captura z2" \
  ":tecla f4" ":escribe C:\\ORIGZ" ":tecla ret" ":pausa 4" ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" \
  ":tecla f4" ":escribe Z:\\eq" ":tecla ret" ":pausa 6" ":tecla ctrl-v" ":pausa 10" ":captura z3" \
  ":busca VIE 0 0 800 600 viejo.txt" ":clic @VIE" ":pausa 1" ":tecla f2" ":pausa 1" ":escribe nuevo" ":tecla ret" ":pausa 6" ":captura z4" \
  ":busca SOB 0 0 800 600 sobra.txt" ":clic @SOB" ":pausa 1" ":tecla shift-delete" ":pausa 2" ":tecla tab" ":pausa 1" ":tecla ret" ":pausa 6" ":captura z5" > $Y/ventana.sal 2>&1
tr -d '\r' < $Y/ventana.sal > $Y/ventana.txt
kill -- -$PG1 -$PG2 -$PG3 -$PGL 2> /dev/null; wait $PG1 $PG2 $PG3 $PGL 2> /dev/null
S=$Y/ventana.txt
G=$GS
mirabuscas "Mi equipo: Herramientas, «Conectar a unidad de red...», «Buscar equipos en la red», los campos"
miracap "Mi equipo: Herramientas lleva «Conectar a unidad de red...» y «Desconectar la unidad de red»" e1 texto 0 0 800 600 "Conectar a unidad de red..." texto 0 0 800 600 "Desconectar la unidad de red"
miracap "el cuadro «Conectar a unidad de red»: la carpeta, buscar, los equipos, sus recursos, la letra, el usuario, la contraseña y «Recordar»" e2 \
  negrita 0 0 800 600 "Unidad" negrita 0 0 800 600 "Buscar equipos en la red" negrita 0 0 800 600 "Equipos encontrados" negrita 0 0 800 600 "Contraseña" texto 0 0 800 600 "Recordar esta conexi" negrita 0 0 800 600 "Conectar" negrita 0 0 800 600 "Cancelar"
miracap "«Buscar equipos en la red»: lo encontrado (la red de mentira), en el desplegable; y la carpeta, ya escrita con su IP" e3 texto 0 0 800 600 "RASPBERRY (10.0.2.2)" texto 0 0 800 600 '\\10.0.2.2\'
miracap "la contraseña, con asteriscos (no se ve)" e4 notexto 0 0 800 600 "Clave"
mira "Mi equipo: conectar desde el cuadro (SMB 3.1.1, firmado), con la contraseña escrita en la ventana" "smb: Z: es .*10\.0\.2\.2:$P1.intercambio (SMB 3\.1\.1, firmado)"
miracap "y la unidad nueva, en Mi equipo, con su nombre" e5 texto 0 0 800 600 "(Z:)"
miracap "(SM-9) Mi equipo, dentro de Z: (la raíz, con la trampa): los archivos de verdad, y ninguno de los nombres que no valen" e6 texto 0 0 800 600 "trampa.txt" notexto 0 0 800 600 "MALO"
miracap "(SM-17) Mi equipo: cambiar el nombre (F2) a «igual_.txt», que en Z: son dos: lo dice, «nombre ambiguo» (no «denegado»)" e7 texto 0 0 800 600 "nombre ambiguo"
if [ "$(cat $Y/q1/rec/igual_.txt)" = "$(printf 'El de verdad.\r\n')" ] && [ -e "$Y/q1/rec/igual→.txt" ] && [ "$(ls $Y/q1/rec | grep -ci '^otro')" = 0 ]; then ok "(SM-17) y en el servidor los dos siguen, sin tocar"
else ko "(SM-17) Mi equipo ha tocado un nombre ambiguo: $(ls $Y/q1/rec | tr '\n' ' ')"; fi
miracap "Mi equipo: cambiar el nombre a uno que el servidor no deja (un permiso de allí): «No se puede: el servidor no le deja...», no «es del sistema»" e8 texto 0 0 800 600 "el servidor no le deja" notexto 0 0 800 600 "es del sistema"
if [ -e $Y/q1/rec/prohibido ] && [ "$(ls $Y/q1/rec | grep -ci '^otro')" = 0 ]; then ok "y sigue en el servidor con su nombre"; else ko "el prohibido se ha tocado: $(ls $Y/q1/rec | tr '\n' ' ')"; fi
# (ND-4) Mi equipo en Z:, por la vía de siempre (en una unidad de red no hay sitio)
miracap "(ND-4) Mi equipo, dentro de Z:\\eq: sus tres archivos" z1 texto 0 0 800 600 "copia.txt" texto 0 0 800 600 "viejo.txt" texto 0 0 800 600 "sobra.txt"
rm -rf $Y/destz; mkdir -p $Y/destz; mcopy -n -s -i $Y/v.img ::DESTZ $Y/destz/ > /dev/null 2>&1
if [ "$(find $Y/destz -type f | wc -l)" = 3 ] && grep -rqx "Para copiar a C:\.$(printf '\r')" $Y/destz && grep -rqx "Con el nombre viejo\.$(printf '\r')" $Y/destz && grep -rqx "Este sobra\.$(printf '\r')" $Y/destz; then
  ok "(ND-4) Mi equipo copia de Z: a C: (Ctrl+A, Ctrl+C, Ctrl+V): los tres archivos de Z:\\eq, enteros, en C:\\DESTZ"
else ko "(ND-4) Mi equipo, copiar de Z: a C:: en C:\\DESTZ hay: $(find $Y/destz -type f | sed 's|.*/||' | tr '\n' ' ')"; fi
r=$(ls $Y/q1/rec/eq | grep -i '^local\.txt$' | head -1)
if [ -n "$r" ] && [ "$(cat "$Y/q1/rec/eq/$r")" = "$(printf 'De C: a la red.\r\n')" ]; then ok "(ND-4) Mi equipo copia de C: a Z:: el archivo llega entero al servidor"
else ko "(ND-4) Mi equipo, copiar de C: a Z:: en el servidor hay: $(ls $Y/q1/rec/eq | tr '\n' ' ')"; fi
r=$(ls $Y/q1/rec/eq | grep -i '^nuevo' | head -1)
if [ -n "$r" ] && [ ! -e "$Y/q1/rec/eq/viejo.txt" ] && [ "$(cat "$Y/q1/rec/eq/$r")" = "$(printf 'Con el nombre viejo.\r\n')" ]; then ok "(ND-4) Mi equipo cambia un nombre en Z: (F2): en el servidor, «$r», con lo suyo"
else ko "(ND-4) Mi equipo, cambiar un nombre en Z:: en el servidor hay: $(ls $Y/q1/rec/eq | tr '\n' ' ')"; fi
if [ ! -e $Y/q1/rec/eq/sobra.txt ] && [ -e $Y/q1/rec/eq/copia.txt ]; then ok "(ND-4) Mi equipo borra en Z: (Mayús+Supr, «Sí»): el elegido ya no está en el servidor, y los demás siguen"
else ko "(ND-4) Mi equipo, borrar en Z:: en el servidor hay: $(ls $Y/q1/rec/eq | tr '\n' ' ')"; fi
miracap "(SM-10) la casilla «Recordar esta conexión» dice lo que es: «Recordar guarda la contraseña en este equipo; quien tenga el disco puede sacarla.»" e2 \
  texto 0 0 800 600 "Recordar guarda la contraseña en este equipo;" texto 0 0 800 600 "quien tenga el disco puede sacarla."
if [ "$(mdir -/ -b -i $Y/v.img :: 2> /dev/null | grep -ci '/U[0-9]*\.INI$')" = 0 ]; then ok "(SM-10) «Recordar» va desmarcada por omisión: conectar desde el cuadro sin tocarla no guarda nada en el disco (ningún U<usuario>.INI)"
else ko "(SM-10) se ha recordado la conexión sin marcar la casilla: $(mdir -/ -b -i $Y/v.img :: | grep -i 'INI$' | tr '\n' ' ')"; fi
if grep -q "Clave-" $S; then ko "Mi equipo: la contraseña ha salido por el puerto serie"; else ok "Mi equipo: la contraseña no sale por el puerto serie"; fi
S=$Y/qemu.txt
mira "QEMU: RED USAR Z: \\\\equipo\\recurso usuario (la contraseña, preguntada aparte y con ñ): SMB 3.1.1, firmado" \
  "Z: es .*10\.0\.2\.2:$P1.intercambio (SMB 3\.1\.1, firmado)" "^Z:  *.*intercambio  *prueba  *conectada, firmada"
mira "QEMU: DIR y TYPE en Z: (nombres largos con acentos, desde la carpeta compartida)" "Hola desde la Raspberry de pruebas\." "Segunda linea\." \
  "canción del año\.txt$" "Dentro de Documentos\."
mira "QEMU: MD, COPY de ida (1 MB) y de vuelta, REN y DEL en Z:" "nombre largo cambiado.txt\|NOMBRE~1.TXT"
if [ -d "$Y/q1/rec/Carpeta año" ] && cmp -s "$Y/q1/rec/Carpeta año/grande.bin" $Y/grande.bin; then ok "QEMU: lo copiado a Z: ha llegado entero al servidor (1 MB, igual octeto a octeto, en «Carpeta año»)"
else ko "QEMU: lo copiado a Z: no ha llegado bien ($(ls -la "$Y/q1/rec/Carpeta año" 2>&1 | tr '\n' ' '))"; fi
rm -f $Y/vuelta.bin; mcopy -n -i $Y/q.img ::VUELTA.BIN $Y/vuelta.bin > /dev/null 2>&1
if cmp -s $Y/vuelta.bin $Y/grande.bin; then ok "QEMU: y lo leído de Z: (el mismo MB, de vuelta al disco) es igual octeto a octeto"; else ko "QEMU: lo leído de Z: no es igual ($(stat -c %s $Y/vuelta.bin 2>&1))"; fi
if [ -f "$Y/q1/rec/Carpeta año/nombre largo cambiado.txt" ] && [ ! -e $Y/q1/rec/leeme.txt ]; then ok "QEMU: en el servidor, el nombre cambiado (largo, con espacios) y leeme.txt borrado"
else ko "QEMU: REN o DEL no han llegado al servidor: $(ls -R $Y/q1/rec | tr '\n' ' ')"; fi
mira "QEMU: la contraseña mala: «usuario o contraseña incorrectos» (y la letra no se queda puesta)" "No se ha podido: usuario o contraseña incorrectos\."
mira "QEMU: un servidor que cifra el recurso (SMB 3.0.2, AES-128-CCM): conecta y lee" "X: es .*fotos (SMB 3\.0\.2, firmado, cifrado)" "Las fotos, cifradas\."
mira "QEMU: el servidor corta la conexión a media sesión: SMB.BIN vuelve a entrar solo y DIR y TYPE siguen" "smb: .*intercambio: la conexión se ha cortado; se vuelve a entrar" "Tras el corte, sigue\."
mira "QEMU: lo que no existe: el recurso y el equipo" "ese recurso compartido no existe en el servidor" "no se encuentra el equipo"
mira "QEMU: buscar en la red (de mentira): mDNS, NetBIOS y WS-Discovery, sin conectar con nadie" "^10\.0\.2\.2  *RASPBERRY\|^10\.0\.2\.2  *Raspberry" \
  "Buscar no conecta con nadie ni manda ninguna contraseña"
if grep -q "^mdns: " $Y/lan/registro && grep -q "^nbns: " $Y/lan/registro && grep -q "^wsd: " $Y/lan/registro && grep -q "Probe" $Y/lan/registro; then ok "QEMU: la red de mentira ha recibido las tres preguntas (mDNS, NBSTAT de NetBIOS y el Probe de WS-Discovery)"
else ko "QEMU: a la red de mentira no han llegado las tres preguntas: $(cut -c1-60 $Y/lan/registro | sort | uniq -c | tr '\n' ' ')"; fi
mira "QEMU: RED VER: los recursos compartidos de un equipo (srvsvc por DCE/RPC)" "^Recursos compartidos de .*10\.0\.2\.2:$P1" "^INTERCAMBIO  *carpeta" "^FOTOS  *carpeta" "^IPC\$  *IPC (especial)"
mira "QEMU: RED QUITAR: desconectadas; luego Z: ya no está" "Z: desconectada\." "X: desconectada\." "W: desconectada\."
if grep -q "Clave-ñ1\|Clave-.1\|Mala-1\|Contraseña1\|Contrase.a1" <(grep -v "^«\|^probar" $S | sed 's/^.*red usar.*$//'); then ko "QEMU: ¡una contraseña ha salido por el puerto serie! ($(grep -m1 'Clave-\|Mala-1\|Contrase.a1' $S))"
else ok "QEMU: ninguna contraseña sale por el puerto serie ni en el registro de SMB.BIN (RED REGISTRO): solo asteriscos al escribirla"; fi
# (SM-9) la trampa
sed -n '/^ANTES-DE-LA-TRAMPA/,/^DESPUES-DE-LA-TRAMPA/p' $S > $Y/trampa.txt
mdir -/ -b -i $Y/q.img :: 2> /dev/null | sort > $Y/disco_despues.txt
comm -13 $Y/disco_antes.txt $Y/disco_despues.txt > $Y/disco_nuevo.txt
if grep -q "lista con nombres malos" $Y/q1/ctl/registro && grep -qi "^BUENO  *TXT " $Y/trampa.txt && grep -qi "^TRAMPA  *TXT " $Y/trampa.txt && grep -q "^ *2 archivos" $Y/trampa.txt && ! grep -qi "MALO" $Y/trampa.txt \
   && grep -q "smb: Z: el servidor da nombres que no valen" $S && [ "$(grep -c 'smb: Z: el servidor da nombres que no valen' $S)" -le 3 ]; then
  ok "QEMU (SM-9): un servidor malo da en una carpeta 16 nombres que no valen («..\\MALO1.TXT», «a/MALO3.TXT», «c:MALO4.TXT», «MALO5 con espacio final »...): DIR enseña los dos de verdad y ninguno de esos; se apunta una vez por carpeta abierta"
else ko "QEMU (SM-9): la carpeta trampa: $(tr '\n' ' ' < $Y/trampa.txt | cut -c1-300) / servidor: $(grep -c 'lista con nombres malos' $Y/q1/ctl/registro) / $(grep -c 'nombres que no valen' $S) avisos"; fi
if [ "$(grep -ci 'MALO' $Y/disco_nuevo.txt)" = 0 ] && grep -qi "^::/DESTINO/DENTRO/BUENO.TXT$" $Y/disco_nuevo.txt && grep -qi "^::/DESTINO/DENTRO/TRAMPA.TXT$" $Y/disco_nuevo.txt \
   && [ "$(grep -vi '^::/DESTINO/\|^::/VUELTA.BIN$\|^::/SMB/\|^::/HISPA/\|^::/AZAR.SEM$' $Y/disco_nuevo.txt | grep -c .)" = 0 ] \
   && ! grep -q "nombre malo pedido" $Y/q1/ctl/registro && grep -q "El archivo bueno de la trampa\." $S; then
  ok "QEMU (SM-9): COPY de la carpeta trampa a C:\\DESTINO\\DENTRO copia los dos de verdad y nada más: ningún archivo nuevo fuera del destino (el disco, mirado desde fuera) y al servidor no se le pide ninguno de esos nombres"
else ko "QEMU (SM-9): COPY de la trampa: lo nuevo en el disco: $(tr '\n' ' ' < $Y/disco_nuevo.txt | cut -c1-300); pedidos malos: $(grep -c 'nombre malo pedido' $Y/q1/ctl/registro)"; fi
# (SM-17) las letras sin sitio en la 437
sed -n '/^ANTES-DE-PERDIDOS/,/^DESPUES-DE-PERDIDOS/p' $S > $Y/perdidos.txt
local PD=$Y/q1/rec/perdidos
if grep -q "^La nota de la flecha\.$" $Y/perdidos.txt && [ ! -e "$PD/unico→.txt" ] && [ ! -e "$PD/viejo→.txt" ] && grep -q "^Para cambiar de nombre\." $PD/cambiado.txt 2> /dev/null; then
  ok "QEMU (SM-17): un archivo del servidor con una letra que no está en la 437 («nota→.txt», que se ve «nota_.txt»): TYPE lo lee, y DEL y REN del ÚNICO que se ve así llegan al de verdad (borrado; con el nombre nuevo)"
else ko "QEMU (SM-17): leer, borrar o cambiar de nombre el único que se ve así: $(ls $PD | tr '\n' ' ') / $(grep -v '^ *$' $Y/perdidos.txt | tail -n 12 | tr '\n' ' ' | cut -c1-400)"; fi
# (retoque de Claude 1, 23/12) el texto dice cómo salir: «cámbiele el nombre a uno desde otro equipo»
if [ "$(grep -c "nombre ambiguo: en la unidad de red hay varios que se ven con ese nombre (llevan letras que aquí no se pueden escribir); no se toca ninguno: cámbiele el nombre a uno desde otro equipo" $Y/perdidos.txt)" -ge 2 ]; then
  ok "QEMU (SM-17): el «nombre ambiguo» de la red dice cómo salir: «...no se toca ninguno: cámbiele el nombre a uno desde otro equipo» (en DEL y en REN)"
else ko "QEMU (SM-17): el texto del nombre ambiguo de la red no dice cómo salir: $(grep -m 2 'ambiguo' $Y/perdidos.txt | tr '\n' ' ' | cut -c1-400)"; fi
if grep -q "^No puedo borrar .*doble_\.txt: nombre ambiguo: en la unidad de red hay varios que se ven con ese nombre" $Y/perdidos.txt && grep -q "^No puedo llamar .*: nombre ambiguo: en la unidad de red" $Y/perdidos.txt \
   && grep -q "^El doble de verdad\." $PD/doble_.txt && grep -q "^El doble de la flecha\." "$PD/doble→.txt" && [ ! -e $PD/otro.txt ] && grep -q "smb: .*doble_\.txt» es un nombre ambiguo" $S; then
  ok "QEMU (SM-17): con «doble_.txt» y «doble→.txt» en la carpeta, DEL y REN de «doble_.txt» se NIEGAN con «nombre ambiguo» (y queda en RED REGISTRO): los dos siguen en el servidor, sin tocar"
else ko "QEMU (SM-17): el nombre ambiguo: $(ls $PD | tr '\n' ' ') / $(grep -m 4 'No puedo\|ambiguo' $Y/perdidos.txt | tr '\n' ' ' | cut -c1-400)"; fi
if grep -q "^La vieja\." "$PD/nueva→.txt" && grep -q "^Texto nuevo\." $PD/nueva_.txt 2> /dev/null; then
  ok "QEMU (SM-17): COPY a «nueva_.txt» habiendo «nueva→.txt» en el servidor: se crea «nueva_.txt» y la otra NO se pisa (al crear, el nombre va tal cual)"
else ko "QEMU (SM-17): crear con «_»: $(ls $PD | tr '\n' ' '); nueva→.txt: $(head -c 40 "$PD/nueva→.txt" 2>&1)"; fi
# (SM-20) tras un «nombre ambiguo», un DENEGADO por otra causa no hereda el motivo
if grep -q "^No puedo borrar .*prohibido\.txt: el servidor no le deja: su usuario no tiene permiso para eso en esa carpeta de la red\.$" $Y/perdidos.txt && ! grep "prohibido\.txt" $Y/perdidos.txt | grep -q "ambiguo\|es del sistema" && grep -q "prohibido: acceso denegado" $Y/q1/ctl/registro && [ -e $PD/prohibido.txt ]; then
  ok "QEMU (SM-20): justo después de dos «nombre ambiguo», borrar uno que el servidor no deja (un permiso) no dice «nombre ambiguo», ni «es del sistema... ADMIN» (que es de los archivos de Hispa): dice «el servidor no le deja: su usuario no tiene permiso para eso en esa carpeta de la red»"
else ko "QEMU (SM-20): el motivo del pedido anterior: $(grep -m 2 'prohibido' $Y/perdidos.txt | tr '\n' ' ' | cut -c1-300)"; fi
# (SM-21) la carpeta grande: DEL de cien de una vez
r=$(ls $Y/q1/rec/muchos | wc -l)
if [ "$r" = 2902 ] && [ -e $Y/q1/rec/muchos/foto_0050.jpg ] && [ -e "$Y/q1/rec/muchos/foto→0050.jpg" ] && [ ! -e $Y/q1/rec/muchos/foto_0000.jpg ] && [ ! -e $Y/q1/rec/muchos/foto_0099.jpg ] && [ -e $Y/q1/rec/muchos/foto_0100.jpg ] \
   && grep -q "^DESPUES-DE-MUCHOS" $S && grep -q "lista: patrón foto\*0001\.jpg: 1 de " $Y/q1/ctl/registro; then
  ok "QEMU (SM-21): en una carpeta de 3.001 archivos, DEL Z:\\MUCHOS\\FOTO_00*.JPG borra los 99 (nombres normales con «_»; al servidor se le pide solo lo que casa con cada uno) y deja los dos que se ven «foto_0050.jpg» (ambiguo)"
else ko "QEMU (SM-21): DEL en la carpeta grande: quedan $r (tenían que ser 2902); $(grep -c 'lista: patrón foto' $Y/q1/ctl/registro) listas con patrón; $(sed -n '/^DESPUES-DE-PERDIDOS/,$p' $S | grep -m 3 'No puedo' | tr '\n' ' ' | cut -c1-300)"; fi
# (ND-4) la llamada 266 sobre la unidad de red
mira "QEMU (ND-4): la 266 sobre una unidad de red: un manejador de red no tiene sitio (266/0 da NO_VALE; 5 y 7, 0); con un sitio cualquiera y una ruta de red, abrir, los atributos, cambiar de nombre, borrar y borrar una carpeta hacen lo de la llamada normal; y lo que no existe, «no existe»" \
  "^nd4: la carpeta de red da [4-9][0-9]* entradas$" "^nd4: 266/0 FFFFFFF9, 266/5 0, 266/7 0$" "^nd4: sitio_entrada: SIN_SITIO$" "^nd4: abrir con sitio: se lee: El uno de la red\.$" \
  "^nd4: los atributos con sitio: se leen$" "^nd4: cambiar de nombre con sitio: 00000000$" "^nd4: borrar con sitio: 00000000$" "^nd4: borrar la carpeta con sitio: 00000000$" \
  "^nd4: abrir con sitio uno que no existe: FFFFFFFF$" "^nd4: fin$"
mira "QEMU (ND-4): y las llamadas de siempre sobre Z: (la 7, la 170, la 23, la 22, la 21 y la 24), que pasan por las mismas tres funciones que la 266: van a la red antes de la guarda «es de disco» (ninguna da SIN_DISCO)" \
  "^nd4: la 7: se lee: El tres de la red\.$" "^nd4: la 170: se leen$" "^nd4: crear una carpeta: 00000000$" "^nd4: cambiar de nombre: 00000000$" "^nd4: borrar: 00000000$" "^nd4: borrar una carpeta: 00000000$"
if grep -q "^nd4: .*FFFFFFFE" $S; then ko "QEMU (ND-4): una llamada sobre Z: da SIN_DISCO: $(grep -m1 '^nd4: .*FFFFFFFE' $S)"; else ok "QEMU (ND-4): ninguna de las llamadas de ND4.BIN sobre Z: da SIN_DISCO"; fi
if [ -f "$Y/q1/rec/nd4/dos cambiado.txt" ] && [ ! -e $Y/q1/rec/nd4/dos.txt ] && [ ! -e $Y/q1/rec/nd4/borrame.txt ] && [ ! -e $Y/q1/rec/nd4/vacia ] && [ -f $Y/q1/rec/nd4/uno.txt ] \
   && [ -f "$Y/q1/rec/nd4/tres cambiado.txt" ] && [ ! -e $Y/q1/rec/nd4/tres.txt ] && [ ! -e $Y/q1/rec/nd4/quitame.txt ] && [ ! -e $Y/q1/rec/nd4/vacia2 ] && [ -d $Y/q1/rec/nd4/nueva ]; then
  ok "QEMU (ND-4): y en el servidor: «dos cambiado.txt» y «tres cambiado.txt», la carpeta nueva, sin borrame.txt, quitame.txt ni las dos carpetas vacías, y uno.txt sin tocar"
else ko "QEMU (ND-4): en el servidor, la carpeta nd4: $(ls $Y/q1/rec/nd4 | tr '\n' ' ')"; fi
# (SM-13) SITIO.BIN
if grep -q "^sitio: 75 pedidos con 0, 1 y 2 octetos de sitio; 0 han escrito de más$" $S && ! grep -q "no está SMB.BIN" $S \
   && [ "$(sed -n '/^sitio: 75 pedidos/,$p' $S | grep -c 'El archivo bueno de la trampa\.')" = 1 ] && sed -n '/^sitio: 75 pedidos/,$p' $S | grep -q "^Z:  *.*intercambio  *prueba  *conectada, firmada"; then
  ok "QEMU (SM-13): un programa cualquiera pide las órdenes de SMB.BIN (las nueve, tres que no existen y las diez de los archivos) con 0, 1 y 2 octetos de sitio: 75 pedidos, ninguno escribe de más, SMB.BIN sigue en pie y Z: sigue conectada y se lee"
else ko "QEMU (SM-13): SITIO.BIN: $(grep -m 3 '^sitio:' $S | tr '\n' ' ') $(grep -m1 'excepci' $S)"; fi
if grep -q "excepción\|^\*\*\*" $S; then ko "QEMU: el núcleo se ha quejado: $(grep -m1 'excepción\|^\*\*\*' $S)"; else ok "QEMU: ni una excepción ni una queja del núcleo"; fi
}
