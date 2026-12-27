# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_remota.sh - (REMOTA) la parte 58 de pruebas.sh (SOLO=remota), que lee
# este archivo («.»): la función parte_remota, con los ayudantes de
# pruebas.sh (ok, ko, mira, saca) y sus carpetas ($AQUI, $P).
#
# La consola remota «Dejar entrar a Claude» (SSHD /REMOTA, nucleo32/ssh/
# remota.c) con el cliente de verdad (tools/remota_pentium.py: OpenSSH con
# ControlMaster), por QEMU (hostfwd al 2323 del invitado), en el escritorio,
# con usuarios (Ana, administradora, con contraseña). El código se lee de las
# capturas de la ventana (ssh/pruebas/codigo_ppm.py: no sale por ningún otro
# sitio, tampoco por el puerto serie), y la huella grande también
# (ssh/pruebas/huella_ppm.py). Un solo QEMU:
#   0. (REMOTA-SEGURA, R2) el servidor SSH de siempre (SSHD /ARRANQUE, con
#      «puerto=2323» en SSHD.INI) escucha en el 2323: el cortafuegos NO lo deja
#      pasar (la excepción es de SSHD /REMOTA con la ventana abierta, no del
#      puerto) y pregunta por él; se apaga (SSHD /APAGAR) y el puerto, cerrado;
#   1. (R4) abrir la ventana (Ejecutar: \HISPA\SSHD.BIN /REMOTA) pide SIEMPRE
#      la contraseña de un administrador, también a Ana, que lo es: mientras
#      no se da, y con una mala, el puerto sigue cerrado; con la buena, se abre;
#   2. (R1) la huella sale grande en la ventana (y es la del registro); sin
#      --huella la primera vez, o con otra, el cliente no manda el código (no
#      se gasta ni cuenta como fallo); un código malo no entra; el bueno sí:
#      VER, WIFI.LOG, llevar y traer 70 KB al azar en \REMOTA (iguales octeto
#      a octeto), los registros; y el mismo código otra vez ya no vale;
#   3. (R3) dentro, la visita: no lee \HISPA\SSH\LLAVE.SSH ni HISPA.INI, no
#      escribe AUTORIZA.TXT ni en \DOCUMENT, no enciende el servidor SSH de
#      siempre (SSHD /ENCENDER) ni pide el modo administrador;
#   4. el siguiente caduca a los 60 s: sale otro solo, el caducado no entra y
#      el nuevo sí; con alguien dentro y un programa suyo en marcha (la Consola),
#      la E (el botón «Echar») lo echa y (R3) acaba ese programa;
#   5. (R5) dos códigos malos, se espera a que caduque el código y uno malo
#      con el nuevo: son tres seguidos, otro código y la pausa en la que no
#      entra nadie (tampoco con el de antes), y el origen (la IP), con su
#      pausa; pasada, el nuevo entra;
#   6. Esc cierra la ventana: el puerto se cierra otra vez; y (R3) no queda
#      ninguna puerta: ni AUTORIZA.TXT ni SSHD.INI encendido;
#   7. \HISPA\REMOTA.LOG: quién entró, desde dónde, qué hizo, los fallos, el
#      echado y el cierre; y ningún código en él ni en el puerto serie.

parte_remota() {
echo "== Hispa-Pentium: la consola remota «Dejar entrar a Claude» (SSHD /REMOTA) con tools/remota_pentium.py =="
local X=$P/remota hechos=1 PS CLI S HC=$AQUI/nucleo32/hispac lin
local CL="python3 -I $AQUI/../tools/remota_pentium.py"
local LEE="python3 -I $AQUI/nucleo32/ssh/pruebas/codigo_ppm.py"
local LHU="python3 -I $AQUI/nucleo32/ssh/pruebas/huella_ppm.py"
if ! command -v ssh > /dev/null || ! command -v ssh-keygen > /dev/null; then echo "  (sin ssh de OpenSSH aquí: sin la consola remota)"; return; fi
rm -rf $X; mkdir -p $X/v $X/rd
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || hechos=0
$AQUI/nucleo32/disco.sh $X/vivo.img 32 red ssh > $X/disco.txt 2>&1 && mcopy -n -i $X/vivo.img '::*.BIN' $X/v/ > /dev/null 2>&1 || hechos=0
# (FONDOS, F-1) TAPIZ2.BIN: la 172 con a = 2 (el origen del tapiz); a la visita, no
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/miniat/prueba/utapiz2.cas -o $X/t2.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/t2.asm -o $X/v/TAPIZ2.BIN || hechos=0
# (REMOTA-SEGURA, R4) con usuarios: Ana, administradora, con la contraseña «uno2tres» (Argon2id, hecho aquí)
{ echo '#include <stdint.h>'; echo 'typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;'
  sed -n '/^static const u16 alta437/,/^};/p' $HC/hispa.c; sed -n '/^int h_utf8_de_437/,/^}/p' $HC/hispa.c; } > $X/utf437.c
gcc -O2 -DARGON2_LINUX -I$HC -I$AQUI/../terceros/monocypher $HC/argon2_prueba.c $HC/argon2.c $AQUI/../terceros/monocypher/monocypher.c \
  $X/utf437.c -o $X/argon2_prueba > $X/gcc.txt 2>&1 && lin=$($X/argon2_prueba --resume uno2tres 0123456789abcdef0123456789abcdef 12288 3) || hechos=0
printf 'HISPA-USUARIOS 1\r\nu=1|A|0|0|ANA|Ana|%s\r\n' "$lin" > $X/USUARIOS.TXT
printf '[hispa]\r\nusuario=Ana\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPA.INI
printf 'wifi: un diagnostico de prueba\r\n' > $X/WIFI.LOG
printf 'arranque: de prueba\r\n' > $X/ARRANQUE.TXT
# (R2) el servidor SSH de siempre, encendido y en el 2323 (el puerto de la consola remota)
printf '; el servidor SSH de Hispa-Pentium (SSHD)\r\nencendido=1\r\npuerto=2323\r\n' > $X/SSHD.INI
mkfs.fat -F 32 -s 1 -n HISPA -C $X/sis.img 65536 > /dev/null \
  && mmd -i $X/sis.img ::HISPA ::HISPA/PAQUETES ::HISPA/SSH ::DOCUMENT ::USUARIOS ::USUARIOS/ANA ::USUARIOS/ANA/DOCUMENT ::USUARIOS/ANA/ESCRITOR ::USUARIOS/ANA/AJUSTES \
  && mcopy -i $X/sis.img $X/v/ORDENES.BIN $X/v/RED.BIN $X/v/IPCONFIG.BIN $X/v/SSHD.BIN $X/v/ARGON2.BIN $X/v/CONSOLA.BIN \
       $X/v/EQUIPO.BIN $X/v/BLOC.BIN $X/v/TAPIZ2.BIN $X/HISPA.INI $X/WIFI.LOG $X/USUARIOS.TXT ::HISPA/ \
  && mcopy -i $X/sis.img $X/SSHD.INI ::HISPA/SSH/ \
  && mcopy -i $X/sis.img $X/ARRANQUE.TXT :: && mcopy -i $X/sis.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN || hechos=0
if [ $hechos != 1 ]; then ko "no se han podido hacer los programas o el disco de la consola remota: $(tail -n 2 $X/disco.txt) $(head -n 2 $X/gcc.txt)"; return; fi
head -c 70000 /dev/urandom > $X/azar.bin
printf 'ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIAABAgMEBQYHCAkKCwwNDg8QERITFBUWFxgZGhscHR4f intruso\n' > $X/aut.txt
PS=$((30000 + RANDOM % 10000))
# ¿contesta algo en el puerto? (el saludo de SSH, o «nada» en 4 s: el cortafuegos lo tira o no escucha nadie)
cat > $X/saludo.py <<'PY'
import socket, sys
try:
    s = socket.create_connection(('127.0.0.1', int(sys.argv[1])), timeout=4)
    s.settimeout(4)
    b = s.recv(64)
    print(b.split(b'\r')[0].decode('ascii', 'replace') if b else 'nada')
except OSError:
    print('nada')
PY
# ---- el cliente, a la vez que QEMU: lee el puerto serie (SERIE_VIVA) y las capturas ----
cat > $X/cliente.sh <<EOF
#!/bin/bash
X=$X; CL="$CL"; LEE="$LEE"; LHU="$LHU"; export REMOTA_DIR=$X/rd
cuenta() { tr -d '\r' < \$X/serie 2> /dev/null | grep -a -c -- "\$1"; }
espera() { for _ in \$(seq \$((\$1 * 2))); do [ "\$(cuenta "\$2")" -ge \$3 ] && return 0; sleep 0.5; done; return 1; }
codigo() { for _ in \$(seq 120); do [ -s \$X/\$1.ppm ] && sleep 1 && \$LEE \$X/\$1.ppm && return 0; sleep 0.5; done; echo ninguno; }
saludo() { python3 -I \$X/saludo.py $PS; }
abre() { timeout 60 \$CL abrir 127.0.0.1 \$1 --puerto $PS --nombre prueba \${2:+--huella \$2} < /dev/null > /dev/null 2>&1; echo \$?; }
malo() { echo \$(( (10#\$1 + 314159) % 900000 + 100000 )); }
espera 150 "DHCP: IP" 1
espera 150 "el servidor SSH, en el puerto 2323" 1
sleep 2
echo "r2 \$(saludo)"
espera 90 "apagado (SSHD /APAGAR)" 1
sleep 3
echo "antes \$(saludo)"
espera 90 "remota: pide la contrase" 1
sleep 3
echo "r4_sin_clave \$(saludo)"
espera 90 "que no vale: no se abre" 1
echo "r4_malo \$(saludo)"
c1=\$(codigo c1); echo "c1 \$c1"
HU=\$(tr -d '\r' < \$X/serie | grep -a -o 'huella SHA256:[A-Za-z0-9+/]*' | head -n 1 | cut -d' ' -f2); echo "hu \$HU"
echo "hu_ventana \$(\$LHU \$X/c1.ppm || echo ninguna)"
echo "sin_huella \$(abre \$c1)"
echo "huella_mala \$(abre \$c1 SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA)"
echo "errores_r1 \$(cuenta 'digo err.neo')"
echo "malo1 \$(abre \$(malo \$c1) \$HU)"
echo "bueno1 \$(abre \$c1)"
timeout 60 \$CL orden ver > \$X/ver.txt 2>&1; echo "ver \$?"
timeout 60 \$CL leer '\\HISPA\\WIFI.LOG' > \$X/wifi.txt 2>&1; echo "wifi \$?"
timeout 90 \$CL escribir \$X/azar.bin '\\REMOTA\\AZAR.BIN' > /dev/null 2>&1; echo "escribir \$?"
timeout 90 \$CL leer '\\REMOTA\\AZAR.BIN' \$X/vuelta.bin > /dev/null 2>&1; echo "traer \$?"
cmp -s \$X/azar.bin \$X/vuelta.bin && echo "iguales"
timeout 120 \$CL registros \$X/reg > \$X/registros.txt 2>&1; echo "registros \$?"
timeout 30 \$CL leer '\\NO\\ESTA.TXT' > /dev/null 2> \$X/noesta.txt; echo "noesta \$?"
timeout 30 \$CL leer '\\HISPA\\SSH\\LLAVE.SSH' > \$X/llave.bin 2> \$X/llave.txt; echo "llave \$? \$(stat -c %s \$X/llave.bin)"
timeout 30 \$CL escribir \$X/aut.txt '\\HISPA\\SSH\\AUTORIZA.TXT' > /dev/null 2> \$X/autoriza.txt; echo "autoriza \$?"
timeout 30 \$CL escribir \$X/azar.bin '\\DOCUMENT\\AZAR.BIN' > /dev/null 2>&1; echo "documento \$?"
timeout 60 \$CL orden 'type \\HISPA\\HISPA.INI' > \$X/hispaini.txt 2>&1; echo "hispaini \$?"
timeout 60 \$CL orden '\\HISPA\\SSHD.BIN /ENCENDER' > \$X/encender.txt 2>&1; echo "encender \$?"
timeout 60 \$CL orden 'admin' > \$X/admin.txt 2>&1; echo "admin \$?"
timeout 60 \$CL orden '\\HISPA\\TAPIZ2.BIN C:\\HISPA\\FONDOS\\43\\BRASA.JPG' > \$X/tapiz2.txt 2>&1; echo "tapiz2 \$?"
\$CL cerrar > /dev/null 2>&1
echo "otravez1 \$(abre \$c1)"
c2=\$(codigo c2); echo "c2 \$c2"
espera 120 "ha caducado" 1
c3=\$(codigo c3); echo "c3 \$c3"
echo "caducado \$(abre \$c2)"
echo "bueno3 \$(abre \$c3)"
( timeout 50 \$CL consola < /dev/null > /dev/null 2>&1 & )
espera 60 "ECHADO" 1
sleep 3
timeout 20 \$CL estado > /dev/null 2>&1; echo "estado_echado \$?"
\$CL cerrar > /dev/null 2>&1
c4=\$(codigo c4); echo "c4 \$c4"
for i in 1 2; do echo "fallo\$i \$(abre \$(malo \$c4))"; done
espera 120 "ha caducado" 2
c7=\$(codigo c7); echo "c7 \$c7"
echo "fallo3 \$(abre \$(malo \$c7))"
echo "enpausa \$(abre \$c7)"
c5=\$(codigo c5); echo "c5 \$c5"
echo "bueno5 \$(abre \$c5)"
timeout 60 \$CL orden ver > \$X/ver5.txt 2>&1; echo "ver5 \$?"
\$CL cerrar > /dev/null 2>&1
c6=\$(codigo c6); echo "c6 \$c6"
espera 60 "CERRADA" 1
sleep 2
echo "cerrada \$(abre \$c6)"
EOF
chmod +x $X/cliente.sh
rm -f $X/serie
$X/cliente.sh > $X/cliente.txt 2>&1 &
CLI=$!
# (Ejecutar recuerda lo de la vez anterior: se borra antes de escribir)
local BORRA=":tecla$(printf ' backspace%.0s' $(seq 40))"
QEMU_MAS="-netdev user,id=n0,hostfwd=tcp:127.0.0.1:$PS-:2323 -device e1000,netdev=n0" SERIE_VIVA=$X/serie CAPTURAS=$X ESCRIBE=1 \
  SATA=$X/sis.img MEMORIA=128 MODULOS= ARRANQUE=escritorio $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
  ":hasta 120 1 entrada: la pantalla de entrada" ":pausa 4" ":escribe uno2tres" ":tecla ret" ":hasta 60 1 cuentas: entra Ana" \
  ":hasta 150 1 DHCP: IP" ":hasta 150 1 el servidor SSH, en el puerto 2323" ":pausa 14" \
  ":tecla meta_l-r" ":pausa 1" ":escribe \\HISPA\\SSHD.BIN /APAGAR" ":tecla ret" ":hasta 30 1 apagado (SSHD /APAGAR)" ":pausa 8" \
  ":tecla meta_l-r" ":pausa 1" "$BORRA" ":escribe \\HISPA\\SSHD.BIN /REMOTA" ":tecla ret" ":hasta 30 1 remota: pide la contrase" ":pausa 9" ":captura pw" \
  ":escribe malisima" ":tecla ret" ":hasta 60 1 que no vale: no se abre" ":pausa 10" \
  ":escribe uno2tres" ":tecla ret" ":hasta 90 1 remota: ABIERTA" ":pausa 3" ":captura c1" \
  ":hasta 300 1 remota: SALE" ":pausa 3" ":captura c2" \
  ":hasta 90 1 ha caducado" ":pausa 3" ":captura c3" \
  ":hasta 60 2 remota: ENTRA" ":pausa 6" ":captura dentro" ":tecla e" ":hasta 20 1 ECHADO" \
  ":pausa 6" ":captura c4" \
  ":hasta 120 2 ha caducado" ":pausa 3" ":captura c7" \
  ":hasta 60 1 remota: tres c" ":pausa 2" ":captura pausa" ":hasta 60 1 pasada la pausa" ":pausa 3" ":captura c5" \
  ":hasta 120 3 remota: SALE" ":pausa 3" ":captura c6" ":pausa 2" ":tecla esc" ":hasta 20 1 CERRADA" ":pausa 25" > $X/q.sal 2>&1
wait $CLI
tr -d '\r' < $X/q.sal > $X/q.txt
S=$X/cliente.txt
# ---- R2: el cortafuegos, por quién escucha ----
mira "(R2) el servidor SSH de siempre en el 2323 (sin regla): el cortafuegos no lo deja pasar (ni el saludo)" "^r2 nada$"
S=$X/q.txt
mira "(R2) y lo apunta: lo bloqueado y que ese programa quiere recibir en el 2323 (Escudo pregunta)" \
  "cortafuegos: bloqueada una conexi.n TCP desde 10.0.2.2 al puerto 2323" "quiere recibir conexiones en el puerto TCP 2323"
S=$X/cliente.txt
mira "apagado (y sin la ventana abierta), el puerto 2323 no contesta" "^antes nada$"
# ---- R4: siempre la contraseña de un administrador ----
mira "(R4) abrirla pide la contraseña de un administrador también a Ana (que lo es): sin ella, el puerto sigue cerrado; con una mala, también" \
  "^r4_sin_clave nada$" "^r4_malo nada$"
S=$X/q.txt
mira "(R4) en el registro: la pide en su ventana, la mala no la abre y con la buena se abre (por Ana)" \
  "remota: pide la contrase.a de un administrador en su ventana" "remota: contrase.a de administrador que no vale: no se abre" \
  "remota: ABIERTA la consola remota (puerto 2323) por Ana; huella SHA256:" "la tarea [0-9]* (SSHD /REMOTA) puede recibir conexiones"
if grep -q "que no vale: no se abre" $X/q.txt && [ "$(grep -n 'que no vale: no se abre' $X/q.txt | head -1 | cut -d: -f1)" -lt "$(grep -n 'remota: ABIERTA' $X/q.txt | head -1 | cut -d: -f1)" ]; then
  ok "(R4) la ventana no se abre hasta la contraseña buena (ABIERTA, después de la mala)"
else ko "(R4) la consola remota se ha abierto sin la contraseña"; fi
# ---- R1: la huella antes del código ----
S=$X/cliente.txt
mira "Ejecutar: \\HISPA\\SSHD.BIN /REMOTA abre la ventana con el código (6 cifras, leído de la captura)" "^c1 [1-9][0-9]\{5\}$"
local hu; hu=$(sed -n 's/^hu \(SHA256:.*\)$/\1/p' $S)
if [ -n "$hu" ] && grep -q "^hu_ventana $hu$" $S; then ok "(R1) la huella, grande en la ventana (leída de la captura), es la de la llave del equipo: $hu"
else ko "(R1) la huella de la ventana: «$(sed -n 's/^hu_ventana //p' $S)», la del registro «$hu»"; fi
mira "(R1) sin --huella la primera vez, o con otra, el cliente no manda el código (2): ni se gasta ni cuenta como fallo" \
  "^sin_huella 2$" "^huella_mala 2$" "^errores_r1 0$"
mira "con la huella buena, un código malo no entra; el bueno sí (y ya sin --huella: la llave está guardada)" "^malo1 255$" "^bueno1 0$"
mira "dentro: una orden (VER), leer \\HISPA\\WIFI.LOG, llevar y traer 70 KB al azar (\\REMOTA, iguales), los registros" "^ver 0$" "^wifi 0$" "^escribir 0$" "^traer 0$" "^iguales$" "^registros 0$"
mira "un archivo que no está: error (1) y dice por qué" "^noesta 1$"
if grep -q "^Hispa-Pentium" $X/ver.txt && grep -q "^wifi: un diagnostico de prueba" $X/wifi.txt && grep -q "ARRANQUE.TXT" $X/registros.txt \
   && grep -q "HISPA.WIFI.LOG" $X/registros.txt && grep -q "no se puede leer" $X/noesta.txt; then
  ok "lo que sale: la versión, WIFI.LOG tal cual, ARRANQUE.TXT y WIFI.LOG en «registros» y «remota: no se puede leer»"
else ko "lo que ha salido dentro:"; head -3 $X/ver.txt $X/wifi.txt $X/registros.txt $X/noesta.txt 2> /dev/null | sed 's/^/        /'; fi
# ---- R3: la visita, con permisos acotados ----
mira "(R3) la visita no lee la llave del equipo (\\HISPA\\SSH\\LLAVE.SSH: nada) ni escribe AUTORIZA.TXT ni fuera de \\REMOTA (\\DOCUMENT)" \
  "^llave 1 0$" "^autoriza 1$" "^documento 1$"
if grep -q "solo lee los registros" $X/llave.txt && grep -q "solo escribe en" $X/autoriza.txt; then ok "(R3) y dice por qué: quien entra solo lee los registros y \\REMOTA, y solo escribe en \\REMOTA"
else ko "(R3) el porqué: $(cat $X/llave.txt $X/autoriza.txt | head -2)"; fi
if ! grep -q "equipo=PRUEBA" $X/hispaini.txt && grep -q "Eso solo lo puede hacer un administrador" $X/encender.txt && grep -q "solo para un usuario administrador" $X/admin.txt; then
  ok "(R3) desde la Consola de la visita: TYPE \\HISPA\\HISPA.INI no lo enseña, SSHD /ENCENDER «solo un administrador» y ADMIN tampoco"
else ko "(R3) desde la Consola de la visita:"; head -3 $X/hispaini.txt $X/encender.txt | sed 's/^/        /'; fi
if grep -q "^tapiz2: .*BRASA.JPG: no (acceso denegado" $X/tapiz2.txt; then ok "(FONDOS, F-1) la visita no apunta el origen del tapiz (la 172 con a = 2): acceso denegado"
else ko "(FONDOS, F-1) la 172 con a = 2 desde la visita: $(head -3 $X/tapiz2.txt | tr '\n' ' ')"; fi
S=$X/q.txt
mira "(R3) en el registro: lo denegado a la visita" \
  "acceso denegado a .*HISPA.INI para leer (ORDENES.BIN, de la visita de la consola remota)" \
  "remota: la visita no puede leer .HISPA.SSH.LLAVE.SSH" "remota: la visita no puede escribir .HISPA.SSH.AUTORIZA.TXT"
S=$X/cliente.txt
mira "uno por conexión: el mismo código otra vez ya no entra" "^otravez1 255$" "^c2 [1-9][0-9]\{5\}$"
mira "a los 60 s el código caduca solo: sale otro, el caducado no entra y el nuevo sí" "^c3 [1-9][0-9]\{5\}$" "^caducado 255$" "^bueno3 0$"
mira "con alguien dentro, la E de la ventana («Echar») lo echa: la conexión se acaba" "^estado_echado 1$"
S=$X/q.txt
mira "(R3) «Echar» acaba lo que lanzó la visita (la Consola, esperando órdenes)" "remota: se acaban [1-9][0-9]* programas de la visita de la tarea"
# ---- R5: los fallos no se esquivan ----
S=$X/cliente.txt
mira "(R5) dos malos, se espera a que caduque y uno malo con el nuevo: son tres seguidos; la pausa, y en ella no entra nadie (tampoco con el de antes); pasada, el nuevo sí (y dentro, VER)" \
  "^fallo1 255$" "^fallo2 255$" "^c7 [1-9][0-9]\{5\}$" "^fallo3 255$" "^enpausa 255$" "^c5 [1-9][0-9]\{5\}$" "^bueno5 0$" "^ver5 0$"
S=$X/q.txt
mira "(R5) en el registro: los tres seguidos con dos códigos, la pausa global y la del origen (10.0.2.2), que lo rechaza" \
  "remota: c.digo err.neo desde 10.0.2.2 (3 de 3; 3 seguidos sin acertar)" "remota: tres c.digos err.neos" \
  "remota: tres fallos desde 10.0.2.2: ese origen no entra en 30 s" "conexi.n de 10.0.2.2 rechazada: demasiados fallos desde ese origen"
S=$X/cliente.txt
mira "Esc cierra la ventana y con ella el puerto: ya no entra nadie" "^cerrada 255$"
local c; for c in c1 c2 c3 c4 c7 c5 c6; do grep -q "^$c [1-9][0-9]\{5\}$" $S || ko "el código $c no se ha leído de la captura"; done
if [ "$(grep -o '^c[1-7] [0-9]*' $S | awk '{print $2}' | sort -u | wc -l)" = 7 ]; then ok "siete códigos, todos distintos"
else ko "los códigos se repiten: $(grep '^c[1-7] ' $S | tr '\n' ' ')"; fi
S=$X/q.txt
mira "en el registro (puerto serie): abierta, las entradas (desde 10.0.2.2), lo que se hace, los fallos, el caducado, el echado, la pausa y el cierre" \
  "remota: ENTRA claude desde 10.0.2.2" "remota:   hace: ver" "remota:   hace: lee .HISPA.WIFI.LOG" \
  "remota:   hace: escribe .REMOTA.AZAR.BIN" "remota: c.digo err.neo desde 10.0.2.2 (1 de 3" "remota: el c.digo ha caducado sin usarse" \
  "remota: ECHADO por el due.o del equipo" "remota: pasada la pausa" "remota: CERRADA la consola remota" \
  "la tarea [0-9]* (SSHD /REMOTA) ya no recibe conexiones"
if saca $X/sis.img HISPA/REMOTA.LOG $X/REMOTA.LOG; then
  S=$X/REMOTA.LOG
  mira "C:\\HISPA\\REMOTA.LOG con la fecha y la hora de cada cosa: quién entró, desde dónde, qué hizo, cuánto estuvo, los fallos, lo acabado y el cierre" \
    "^[0-3][0-9]/[01][0-9]/20[0-9][0-9] [0-2][0-9]:[0-5][0-9]:[0-5][0-9]  ABIERTA" "  ENTRA claude desde 10.0.2.2 (SSH-2.0-OpenSSH" "  SALE 10.0.2.2 (0 min" \
    "    hace: ver" "  ECHADO" "  se acaban [1-9][0-9]* programas que dej" " la visita (echada)" "  CERRADA"
else ko "no está C:\\HISPA\\REMOTA.LOG"; fi
# ---- R3: al cerrar no queda ninguna puerta ----
saca $X/sis.img HISPA/SSH/SSHD.INI $X/SSHD2.INI
saca $X/sis.img REMOTA/AZAR.BIN $X/azar2.bin
if ! saca $X/sis.img HISPA/SSH/AUTORIZA.TXT $X/AUT2.TXT && ! saca $X/sis.img DOCUMENT/AZAR.BIN $X/doc2.bin \
   && tr -d '\r' < $X/SSHD2.INI | grep -q '^encendido=0$' && cmp -s $X/azar.bin $X/azar2.bin; then
  ok "(R3) al cerrar no queda ninguna puerta: ni \\HISPA\\SSH\\AUTORIZA.TXT, ni el servidor SSH encendido (SSHD.INI), ni nada fuera de \\REMOTA (lo de \\REMOTA, sí)"
else ko "(R3) lo que ha quedado: AUTORIZA.TXT $([ -s $X/AUT2.TXT ] && echo sí || echo no), SSHD.INI «$(tr -d '\r' < $X/SSHD2.INI 2> /dev/null | grep encendido)», \\DOCUMENT\\AZAR.BIN $([ -s $X/doc2.bin ] && echo sí || echo no)"; fi
local fuga=0
for c in $(grep -o '^c[1-7] [0-9]*' $X/cliente.txt | awk '{print $2}'); do grep -aq "$c" $X/q.txt $X/REMOTA.LOG 2> /dev/null && fuga=1; done
if [ $fuga = 0 ]; then ok "ningún código sale por el puerto serie ni en REMOTA.LOG (solo en la ventana)"; else ko "un código sale por el puerto serie o en REMOTA.LOG"; fi
# ---- (0.8.15) sin un administrador con contraseña: lo confirma la pantalla ----
# (el Acer, 28/11: pedía la contraseña de un administrador que no había, y
# «no es correcta»). Sin usuarios, solo uno normal y un administrador sin
# contraseña: la ventanita del núcleo («Sí, dárselo») y se abre; nunca un
# equipo sin poder abrirla desde su pantalla
local caso u
for caso in sin normal adminsin; do
  cp $X/sis.img $X/s_$caso.img
  mdel -i $X/s_$caso.img ::HISPA/USUARIOS.TXT 2> /dev/null
  case $caso in
    normal) printf 'HISPA-USUARIOS 1\r\nu=1|N|1|0|BIBLIO|Biblio|\r\n' > $X/U_$caso.TXT ;;
    adminsin) printf 'HISPA-USUARIOS 1\r\nu=1|A|1|0|ANA|Ana|\r\n' > $X/U_$caso.TXT ;;
  esac
  [ $caso != sin ] && mcopy -o -i $X/s_$caso.img $X/U_$caso.TXT ::HISPA/USUARIOS.TXT
  QEMU_MAS="-nic user,model=e1000" CAPTURAS=$X ESCRIBE=1 SATA=$X/s_$caso.img MEMORIA=128 MODULOS= ARRANQUE=escritorio $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN \
    ":hasta 150 1 escritorio: en marcha" ":pausa 8" ":tecla ret" ":pausa 6" ":tecla meta_l-r" ":pausa 1" "$BORRA" ":escribe \\HISPA\\SSHD.BIN /REMOTA" ":tecla ret" \
    ":hasta 40 1 remota: pide la confirmaci" ":hasta 20 1 remota: sin un admin" ":pausa 4" ":captura conf_$caso" ":tecla s" ":tecla ret" ":hasta 60 1 remota: ABIERTA" ":pausa 3" \
    ":tecla esc" ":hasta 20 1 CERRADA" ":pausa 3" > $X/conf_$caso.sal 2>&1
  tr -d '\r' < $X/conf_$caso.sal > $X/conf_$caso.txt
  S=$X/conf_$caso.txt
  case $caso in
    sin) mira "(0.8.15) sin USUARIOS.TXT (solo el de HISPA.INI, sin contraseña): «Dejar entrar a Claude» lo confirma la ventanita del núcleo y se abre" "remota: .*pide la confirmaci.n del n.cleo" "remota: ABIERTA la consola remota" ;;
    normal) mira "(0.8.15) solo un usuario normal (como el HP Mini con Biblio2): sin contraseña que pedir, la ventanita del núcleo («Dejar entrar a Claude») y se abre; sin el modo administrador" \
      "remota: sin un administrador con contrase.a: pide la confirmaci.n del n.cleo" "permisos: .Dejar entrar a Claude., confirmado en la pantalla" "remota: ABIERTA la consola remota" ;;
    adminsin) mira "(0.8.15) un administrador sin contraseña (como el Acer): lo mismo, la ventanita y se abre (antes: «la contraseña no es esa»)" \
      "remota: sin un administrador con contrase.a: pide la confirmaci.n del n.cleo" "permisos: .Dejar entrar a Claude., confirmado en la pantalla" "remota: ABIERTA la consola remota" ;;
  esac
  if [ $caso != sin ] && grep -q "permisos: modo administrador para SSHD.BIN" $S; then ko "(0.8.15) $caso: SSHD /REMOTA se ha llevado el modo administrador"; fi
done
}
