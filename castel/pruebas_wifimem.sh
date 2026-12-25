# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_wifimem.sh - (WIFIMEM) la parte 70 de pruebas.sh (SOLO=wifimem), que
# lee este archivo («.»): la función parte_wifimem, con los ayudantes de
# pruebas.sh (ok, ko, mira, saca, sano) y sus carpetas ($AQUI, $P).
#
# Las redes Wi-Fi recordadas en un SISTEMA INSTALADO (con \HISPA, HISPA.INI y
# USUARIOS.TXT), no en el disco de la parte 27 (todo en la raíz): el fallo
# del Acer One 10 (30/11/2026) «una vez escribo la contraseña del Wi-Fi, no la
# recuerda; hay que escribirla en cada actualización». Con la radio de
# mentira (WIFI.BIN /SIMULA: la red «HispaPrueba», «clave de prueba»):
#   0. en Linux: hpq.py no deja hacer un paquete con WIFI.INI, WIFI.LLV,
#      BT.INI... (son del equipo, no del sistema);
#   1. Biblio2 (usuario normal, entra sola) se conecta: la red queda en
#      C:\HISPA\WIFI.INI con su llave (WIFI.LLV), cifrada y firmada, sin la
#      contraseña; Biblio2 no puede leer ni WIFI.INI ni WIFI.LLV;
#   2. arranque siguiente: se conecta sola;
#   3. «Actualizar todo» (PAQUETES ACTUALIZA de Biblio2 con un catálogo
#      firmado de prueba, red y wifi 1.0 -> 9.0): WIFI.INI y WIFI.LLV, octeto
#      a octeto como estaban; y el arranque siguiente, se conecta sola;
#   4. un paquete «wifi» que trae \HISPA\WIFI.INI (hecho a mano: hpq.py no lo
#      hace), firmado: el núcleo no deja a PAQUETES pisarlo (regla_propia);
#   5. cortado al guardar (solo WIFI.NUE): se usa y queda WIFI.INI;
#   6. «Olvidar»: ya no está en WIFI.INI y el arranque siguiente no se conecta.
# (Que INSTALAR, al instalar encima, se lleve WIFI.INI y WIFI.LLV: la parte
# 07, «instalar otra vez encima», y la memoria USB de arranque con los suyos.)

parte_wifimem() {
echo "== (WIFIMEM) Hispa-Pentium: las redes Wi-Fi recordadas en un sistema instalado, tras reiniciar y tras actualizar =="
local X=$P/wifimem HPQ="python3 -I $AQUI/../tools/hpq.py" hechos=1 S
rm -rf $X; mkdir -p $X/v $X/k $X/c1 $X/c9 $X/cm $X/f
export MTOOLS_SKIP_CHECK=1
# ---- 0. en Linux: hpq.py ----
printf 'x' > $X/f/A.TXT
if ( cd $X/f && ! $HPQ crea $X/k/malo.hpq --nombre wifi --version 1 'A.TXT=\HISPA\WIFI.INI' > $X/k/malo.txt 2>&1 ) && grep -q "es de este equipo" $X/k/malo.txt \
   && ( cd $X/f && ! $HPQ crea $X/k/malo2.hpq --nombre bt --version 1 'A.TXT=\HISPA\BT.LLV' > /dev/null 2>&1 ) && ( cd $X/f && ! $HPQ crea $X/k/malo3.hpq --nombre x --version 1 'A.TXT=\WIFI.LLV' > /dev/null 2>&1 ) \
   && ( cd $X/f && $HPQ crea $X/k/bueno.hpq --nombre x --version 1 'A.TXT=\COSAS\WIFI.INI' > /dev/null 2>&1 ); then
  ok "(WIFIMEM) hpq.py no hace paquetes con lo del equipo (\\HISPA\\WIFI.INI, \\HISPA\\BT.LLV, \\WIFI.LLV: «es de este equipo»); en otra carpeta, sí"
else ko "(WIFIMEM) hpq.py deja meter en un paquete lo del equipo: $(cat $X/k/malo.txt 2> /dev/null)"; fi
# ---- los programas y el disco: un sistema instalado ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || hechos=0
$AQUI/nucleo32/disco.sh $X/vivo.img 32 red wifisim > $X/disco.txt 2>&1 && mcopy -n -i $X/vivo.img '::*.BIN' ::RED.INI $X/v/ > /dev/null 2>&1 || hechos=0
# PAQUETES con la clave de prueba (su clave.cas, al lado: se usa antes que la de nucleo32)
$HPQ clave $X/k/prueba.key > /dev/null && $HPQ publica $X/k/prueba.key $X/k/clave.cas > /dev/null || hechos=0
cp $AQUI/nucleo32/upaquete.cas $X/k/upaquete.cas
python3 -I $AQUI/ccastel.py $X/k/upaquete.cas -o $X/k/upaquete.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/k/upaquete.asm -o $X/k/PAQUETES.BIN || hechos=0
# los paquetes red y wifi: 1.0 (lo instalado, su registro .PQI) y 9.0 (el catálogo firmado)
cp $X/v/RED.BIN $X/v/WIFI.BIN $X/v/REDWIFI.BIN $X/f/
( cd $X/f && $HPQ crea $X/c1/RED.HPQ --nombre red --version 1.0 RED.BIN='\HISPA\RED.BIN' && $HPQ crea $X/c1/WIFI.HPQ --nombre wifi --version 1.0 WIFI.BIN='\HISPA\WIFI.BIN' REDWIFI.BIN='\HISPA\REDWIFI.BIN' \
  && $HPQ crea $X/c9/RED.HPQ --nombre red --version 9.0 RED.BIN='\HISPA\RED.BIN' && $HPQ crea $X/c9/WIFI.HPQ --nombre wifi --version 9.0 WIFI.BIN='\HISPA\WIFI.BIN' REDWIFI.BIN='\HISPA\REDWIFI.BIN' \
  && $HPQ registro $X/c1/RED.HPQ $X/k/RED.PQI && $HPQ registro $X/c1/WIFI.HPQ $X/k/WIFI.PQI ) > $X/hpq.txt 2>&1 || hechos=0
$HPQ catalogo $X/c9 --clave $X/k/prueba.key --serie 300 > /dev/null 2>&1 || hechos=0
# el «malo»: wifi 9.1 con un \HISPA\WIFI.INI dentro (hecho como WIFI.IN_ y
# cambiado a mano en la cabecera: hpq.py no lo hace), firmado, serie 400
printf '; WIFI.INI de un paquete\r\n' > $X/f/WIFI.IN_
( cd $X/f && $HPQ crea $X/cm/WIFI.HPQ --nombre wifi --version 9.1 WIFI.BIN='\HISPA\WIFI.BIN' WIFI.IN_='\HISPA\WIFI.IN_' ) >> $X/hpq.txt 2>&1 || hechos=0
python3 -I -c 'import sys; p=sys.argv[1]; t=open(p,"rb").read(); assert t.count(b"\\HISPA\\WIFI.IN_ ")==1; open(p,"wb").write(t.replace(b"\\HISPA\\WIFI.IN_ ", b"\\HISPA\\WIFI.INI "))' $X/cm/WIFI.HPQ || hechos=0
$HPQ catalogo $X/cm --clave $X/k/prueba.key --serie 400 > /dev/null 2>&1 || hechos=0
# el disco: \HISPA con el núcleo, los programas, HISPA.INI y USUARIOS.TXT
# (Biblio2, normal, entra sola; Carlos, administrador, sin contraseña); lo
# instalado (red y wifi 1.0) en \HISPA\PAQUETES; los catálogos en C:\PAQ9 y C:\PAQM
printf '[hispa]\r\nusuario=Biblio2\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPA.INI
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|1|BIBLIO2|Biblio2|\r\nu=2|A|0|0|CARLOS|Carlos|\r\n' > $X/USUARIOS.TXT
mkfs.fat -F 32 -s 1 -n HISPA -C $X/sis.img 65536 > /dev/null && mmd -i $X/sis.img ::HISPA ::HISPA/PAQUETES ::DOCUMENT ::PAQ9 ::PAQM \
  && mcopy -i $X/sis.img $X/v/*.BIN $X/v/RED.INI $X/HISPA.INI $X/USUARIOS.TXT ::HISPA/ && mcopy -o -i $X/sis.img $X/k/PAQUETES.BIN ::HISPA/ \
  && mcopy -i $X/sis.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN && mcopy -i $X/sis.img $X/k/RED.PQI $X/k/WIFI.PQI ::HISPA/PAQUETES/ \
  && mcopy -i $X/sis.img $X/c9/* ::PAQ9/ && mcopy -i $X/sis.img $X/cm/* ::PAQM/ || hechos=0
if [ $hechos != 1 ]; then ko "(WIFIMEM) no se han podido hacer los programas o el disco: $(tail -n 2 $X/disco.txt) $(tail -n 2 $X/hpq.txt)"; return; fi
ok "(WIFIMEM) el disco: un sistema instalado (\\HISPA con el núcleo, HISPA.INI y USUARIOS.TXT; red y wifi 1.0 instalados; la radio de mentira) y los catálogos firmados de prueba"
arranca() {    # arranca $X/s.img con esas órdenes; lo que sale, en $X/$1.txt (y en S)
  local n=$1; shift
  MEMORIA=128 ESCRIBE=1 SATA=$X/s.img MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "$@" > $X/$n.sal 2>&1
  tr -d '\r' < $X/$n.sal > $X/$n.txt
  S=$X/$n.txt
}
# ---- 1. Biblio2 se conecta ----
cp $X/sis.img $X/s.img
arranca w1 "redwifi /estado" ":pausa 8" "redwifi /conectar HispaPrueba /auto" "clave de prueba" ":pausa 8" "redwifi /estado" \
  "type \\hispa\\wifi.ini" "type \\hispa\\wifi.llv" ":pausa 1"
mira "(WIFIMEM) en el sistema instalado, Biblio2 (normal) conecta con la contraseña: la red queda recordada en C:\\HISPA\\WIFI.INI con una llave nueva (C:\\HISPA\\WIFI.LLV)" \
  "^Entra Biblio2 (sin contraseña)\.$" "^\([A-Z]:[^>]*>\)\{0,1\}wifi: WIFI.INI: ninguna red recordada (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$" "^wifi: WIFI.LLV: llave nueva para cifrar las claves de WIFI.INI (\([A-Z]:\)\{0,1\}.HISPA.WIFI.LLV)$" \
  "^wifi: La red «HispaPrueba» queda recordada en WIFI.INI (se conectará sola)$" "^Conectado a «HispaPrueba»$"
mira "(WIFIMEM) y Biblio2 no puede leer ni WIFI.INI ni WIFI.LLV (solo WIFI.BIN y el modo administrador)" \
  "permisos: acceso denegado a .*[Ww][Ii][Ff][Ii]\.[Ii][Nn][Ii] para leer" "permisos: acceso denegado a .*[Ww][Ii][Ff][Ii]\.[Ll][Ll][Vv] para leer"
saca $X/s.img HISPA/WIFI.INI $X/w1.ini; saca $X/s.img HISPA/WIFI.LLV $X/w1.llv
if [ -f $X/w1.ini ] && grep -q "^Red=1,4869737061507275656261,2:[0-9A-F]\{112\}.$" $X/w1.ini && ! grep -q "clave de prueba" $X/w1.ini && [ "$(stat -c %s $X/w1.llv 2> /dev/null)" = 16 ] \
   && ! mdir -i $X/s.img ::HISPA/WIFI.NUE > /dev/null 2>&1 && ! mdir -i $X/s.img ::WIFI.INI > /dev/null 2>&1 && sano $X/s.img; then
  ok "(WIFIMEM) desde fuera: C:\\HISPA\\WIFI.INI con la red y su clave preparada (cifrada y firmada; sin la contraseña), WIFI.LLV de 16 octetos, sin WIFI.NUE ni nada en la raíz; el disco sano"
else ko "(WIFIMEM) WIFI.INI o WIFI.LLV no quedan como deben:"; cat $X/w1.ini 2> /dev/null | sed 's/^/        /' | head -8; mdir -i $X/s.img ::HISPA 2>&1 | grep -i wifi | sed 's/^/        /'; fi
# ---- 2. el arranque siguiente ----
arranca w2 "ipconfig" ":pausa 10" "redwifi /estado"
mira "(WIFIMEM) al arrancar otra vez: lee las redes de C:\\HISPA\\WIFI.INI, se conecta sola y RED.BIN pide la IP" \
  "^wifi: WIFI.INI: 1 redes recordadas (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$" "^wifi: Se conecta sola a la red recordada «HispaPrueba» (-47 dBm)$" "red: DHCP: IP 192\.168\.77\.10" "^Conectado a «HispaPrueba»$"
if grep -q "llave nueva\|no lleva la firma" $S; then ko "(WIFIMEM) al arrancar otra vez se ha hecho otra llave o la firma no cuadra"; else ok "(WIFIMEM) y con la misma llave (ni llave nueva ni firmas que no cuadran)"; fi
# (el registro de la vez anterior, en WIFIANT.LOG: el de una sesión que falló no se pierde al arrancar otra vez)
if saca $X/s.img HISPA/WIFIANT.LOG $X/wa2.log && grep -q "queda recordada en WIFI.INI" $X/wa2.log && saca $X/s.img HISPA/WIFI.LOG $X/wl2.log \
   && grep -q "Se conecta sola a la red recordada" $X/wl2.log && ! grep -q "queda recordada en WIFI.INI" $X/wl2.log; then
  ok "(WIFIMEM) al arrancar, el WIFI.LOG de la vez anterior pasa a C:\\HISPA\\WIFIANT.LOG (lo de la conexión primera) y WIFI.LOG empieza de nuevo"
else ko "(WIFIMEM) WIFIANT.LOG no guarda el registro de la vez anterior:"; head -3 $X/wa2.log 2> /dev/null | sed 's/^/        /'; fi
# ---- 3. «Actualizar todo»: PAQUETES ACTUALIZA con el catálogo firmado ----
arranca w3 "redwifi /estado" ":pausa 8" "paquetes actualiza /desde=c:\\paq9\\" ":pausa 15" "redwifi /estado" ":pausa 2"
mira "(WIFIMEM) «Actualizar todo»: Biblio2 pone al día red y wifi (1.0 a 9.0) con el catálogo firmado" \
  "^permisos: PAQUETES de Biblio2 pone al día lo del catálogo firmado" "^  instalado red 9\.0$" "^  instalado wifi 9\.0$"
saca $X/s.img HISPA/WIFI.INI $X/w3.ini; saca $X/s.img HISPA/WIFI.LLV $X/w3.llv; saca $X/s.img HISPA/PAQUETES/WIFI.PQI $X/w3.pqi
if cmp -s $X/w1.ini $X/w3.ini && cmp -s $X/w1.llv $X/w3.llv && grep -q "^version=9\.0" $X/w3.pqi && sano $X/s.img; then
  ok "(WIFIMEM) y WIFI.INI y WIFI.LLV siguen octeto a octeto como estaban (wifi 9.0 en su registro; el disco sano)"
else ko "(WIFIMEM) la actualización ha tocado WIFI.INI o WIFI.LLV (o no ha puesto la 9.0)"; fi
arranca w4 "ipconfig" ":pausa 10" "redwifi /estado"
mira "(WIFIMEM) y tras actualizar, al arrancar otra vez, sigue recordándola y se conecta sola" \
  "^wifi: WIFI.INI: 1 redes recordadas (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$" "^wifi: Se conecta sola a la red recordada «HispaPrueba» (-47 dBm)$" "red: DHCP: IP 192\.168\.77\.10" "^Conectado a «HispaPrueba»$"
# ---- 4. un paquete firmado que trae \HISPA\WIFI.INI: no se pisa ----
arranca w5 "paquetes actualiza /desde=c:\\paqm\\" ":pausa 15" ":pausa 1"
saca $X/s.img HISPA/WIFI.INI $X/w5.ini; saca $X/s.img HISPA/WIFI.LLV $X/w5.llv
if grep -q "permisos: acceso denegado a .*[Ww][Ii][Ff][Ii]\.[Ii][Nn][Ii] para escribir (PAQUETES.BIN)" $S && cmp -s $X/w1.ini $X/w5.ini && cmp -s $X/w1.llv $X/w5.llv && sano $X/s.img; then
  ok "(WIFIMEM) un paquete firmado que trae \\HISPA\\WIFI.INI: el núcleo no deja a PAQUETES escribirlo (es del equipo) y WIFI.INI y WIFI.LLV siguen como estaban"
else ko "(WIFIMEM) un paquete ha podido pisar WIFI.INI (o no lo ha intentado):"; grep "permisos\|paquetes\|instalado" $S | head -6 | sed 's/^/        /'; fi
# ---- 5. cortado al guardar: solo queda WIFI.NUE ----
mdel -i $X/s.img ::HISPA/WIFI.INI && mcopy -i $X/s.img $X/w1.ini ::HISPA/WIFI.NUE
arranca w6 "ipconfig" ":pausa 10" "redwifi /estado"
mira "(WIFIMEM) cortado a mitad de guardar (WIFI.NUE sin pasar a WIFI.INI): se usa WIFI.NUE y se conecta sola" \
  "^wifi: WIFI.INI no está, pero sí WIFI.NUE (se cortó al guardar): se usa$" "^wifi: Se conecta sola a la red recordada «HispaPrueba» (-47 dBm)$" "^Conectado a «HispaPrueba»$"
if saca $X/s.img HISPA/WIFI.INI $X/w6.ini && grep -q "^Red=1,4869737061507275656261,2:" $X/w6.ini && ! mdir -i $X/s.img ::HISPA/WIFI.NUE > /dev/null 2>&1 && sano $X/s.img; then
  ok "(WIFIMEM) y queda guardada otra vez en WIFI.INI (sin WIFI.NUE)"
else ko "(WIFIMEM) tras WIFI.NUE no queda WIFI.INI bien:"; mdir -i $X/s.img ::HISPA 2>&1 | grep -i wifi | sed 's/^/        /'; fi
# ---- 6. «Olvidar» ----
arranca w7 "redwifi /estado" ":pausa 8" "redwifi /olvidar HispaPrueba" ":pausa 2" "redwifi /redes" ":pausa 2"
mira "(WIFIMEM) «Olvidar»: la red se olvida (REDWIFI /OLVIDAR)" "^La red «HispaPrueba» queda olvidada\.$"
saca $X/s.img HISPA/WIFI.INI $X/w7.ini
if [ -f $X/w7.ini ] && ! grep -q "^Red=" $X/w7.ini && grep -q "^; WIFI.INI" $X/w7.ini; then ok "(WIFIMEM) WIFI.INI ya no la lleva"
else ko "(WIFIMEM) WIFI.INI sigue con la red olvidada:"; sed 's/^/        /' $X/w7.ini 2> /dev/null | head -6; fi
arranca w8 "ipconfig" ":pausa 10" "redwifi /estado"
mira "(WIFIMEM) y al arrancar otra vez, ninguna recordada" "^wifi: WIFI.INI: 0 redes recordadas (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$"
if grep -q "Se conecta sola" $S; then ko "(WIFIMEM) olvidada, se ha conectado sola"; else ok "(WIFIMEM) y no se conecta sola"; fi
# ---- 7. (AUDITORÍA 0.8.29, AP3-3) un WIFI.INI de antes (sin «Firmadas=») con una abierta sin
# firma: se usa y se guarda otra vez, firmada («A:») y con «Firmadas=2» ----
AB=$(printf 'Abierta de antes' | od -An -tx1 | tr -d ' \n' | tr a-f A-F)
FA=$(printf 'Falsa' | od -An -tx1 | tr -d ' \n' | tr a-f A-F)
{ printf '; WIFI.INI de antes de la 0.8.29\r\n'; grep -a "^Red=1,4869737061507275656261,2:" $X/w1.ini | tr -d '\r\n'; printf '\r\nRed=0,%s,\r\n' "$AB"; } > $X/w9.ini
# (0.8.30) de antes de la 0.8.29 de verdad: sin la marca de fuera (WIFI.FIR) tampoco
mdel -i $X/s.img ::HISPA/WIFI.INI ::HISPA/WIFI.FIR > /dev/null 2>&1; mcopy -i $X/s.img $X/w9.ini ::HISPA/WIFI.INI
arranca w9 "redwifi /estado" ":pausa 6"
mira "(auditoría 0.8.29, AP3-3) un WIFI.INI de antes con una red abierta sin firma: se usa (2 recordadas) y se guarda otra vez, firmada" \
  "^wifi: WIFI.INI: 1 redes sin firma (de antes de la 0.8.29): se guardan otra vez, firmadas$" "^wifi: WIFI.INI: 2 redes recordadas (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$"
saca $X/s.img HISPA/WIFI.INI $X/w9b.ini
if [ -f $X/w9b.ini ] && grep -q "^Firmadas=2" $X/w9b.ini && mdir -i $X/s.img ::HISPA/WIFI.FIR > /dev/null 2>&1 && grep -q "^Red=0,$AB,A:[0-9A-F]\{32\}" $X/w9b.ini && grep -q "^Red=1,4869737061507275656261,2:" $X/w9b.ini; then
  ok "(auditoría 0.8.29, AP3-3) y WIFI.INI queda con «Firmadas=2», la abierta con su firma («A:») y la de WPA2 como estaba; y (0.8.30) la marca de fuera, WIFI.FIR"
else ko "(auditoría 0.8.29, AP3-3) WIFI.INI no queda firmado:"; sed 's/^/        /' $X/w9b.ini 2> /dev/null | head -10; fi
# ---- 8. (AP3-3) y una abierta sin firma metida a mano en ese WIFI.INI ya firmado: no se usa ----
{ cat $X/w9b.ini; printf 'Red=1,%s,\r\n' "$FA"; } > $X/w10.ini
mdel -i $X/s.img ::HISPA/WIFI.INI > /dev/null 2>&1; mcopy -i $X/s.img $X/w10.ini ::HISPA/WIFI.INI
arranca w10 "redwifi /estado" ":pausa 6"
mira "(auditoría 0.8.29, AP3-3) una red abierta sin firma metida a mano en un WIFI.INI firmado: no se usa (siguen 2)" \
  "^wifi: ERROR: WIFI.INI: la red «Falsa» no lleva firma (y en este WIFI.INI van todas firmadas): no se usa$" "^wifi: WIFI.INI: 2 redes recordadas (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$"
# ---- 9. (0.8.30, AP3-3 de la comprobación de la 0.8.29) quitada la línea «Firmadas=2» de ese
# WIFI.INI y metida una abierta sin firma: con WIFI.FIR al lado, no se toma por uno de antes ----
{ grep -av "^Firmadas=" $X/w9b.ini; printf 'Red=1,%s,\r\n' "$FA"; } > $X/w11.ini
mdel -i $X/s.img ::HISPA/WIFI.INI > /dev/null 2>&1; mcopy -i $X/s.img $X/w11.ini ::HISPA/WIFI.INI
arranca w11 "redwifi /estado" ":pausa 6"
mira "(0.8.30, AP3-3) sin «Firmadas=2» en WIFI.INI pero con WIFI.FIR: la abierta sin firma no se usa (siguen 2) y no se toma por uno de antes de la 0.8.29" \
  "^wifi: ERROR: WIFI.INI: la red «Falsa» no lleva firma (y en este WIFI.INI van todas firmadas): no se usa$" "^wifi: WIFI.INI: 2 redes recordadas (\([A-Z]:\)\{0,1\}.HISPA.WIFI.INI)$"
if grep -q "redes sin firma (de antes de la 0.8.29)" $S; then ko "(0.8.30, AP3-3) se ha tomado por un WIFI.INI de antes"; else ok "(0.8.30, AP3-3) y no se firma como si fuera de antes"; fi
if ! cat $X/w[1-9].txt $X/w10.txt $X/w11.txt | grep -q "excepción\|^\*\*\* "; then ok "(WIFIMEM) en esos arranques, ni una excepción ni una queja del núcleo"
else ko "(WIFIMEM) el núcleo se ha quejado:"; cat $X/w[1-9].txt $X/w10.txt $X/w11.txt | grep "excepción\|^\*\*\* " | head -3 | sed 's/^/        /'; fi
}
