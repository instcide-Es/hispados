# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_admsis.sh - (ADMIN-SISTEMA) la parte 91 de pruebas.sh (SOLO=admsis),
# que lee este archivo («.»): la función parte_admsis, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, mirabuscas, saca, sano) y sus carpetas
# ($AQUI, $P, $G).
#
# Carlos (22/12/2026): «La unidad C:\HISPA está protegida. Estaría genial
# hacer como Windows XP y avisar pero no negar actualizar el sistema a un
# administrador» (en su Chromebook no le dejaba copiar el firmware de la
# Wi-Fi de una memoria USB a C:\HISPA\FIRMWARE con Mi equipo). Un sistema
# instalado con cuentas: Biblio2 (normal) y Carlos (administrador, con la
# contraseña «clave1234»: Argon2id hecho aquí). La Wi-Fi, la Intel 7260 de
# mentira de pruebas_wififw.sh (el WIFI.BIN «fwprueba» y su .ucode DE MENTIRA,
# de nucleo32/wifi/servidor_fw.py: nunca el firmware de verdad).
#   1. En la Consola de texto (ORDENES, del sistema):
#      - Biblio2 (normal): COPY y MD en \HISPA, acceso denegado; ni se le
#        pregunta;
#      - Carlos (administrador, sin el modo administrador): el aviso del
#        núcleo (qué carpeta, que Hispa podría no arrancar, S/N con N por
#        omisión); N, nada; S y la contraseña mala (tres veces), nada; S y la
#        buena, hecho; luego, en la sesión, S basta (sin contraseña): el
#        .ucode a C:\HISPA\FIRMWARE, REN, DEL, MD y RD; un secreto (WIFI.INI),
#        ni con el aviso; cada orden pregunta otra vez (el permiso es de esa
#        orden);
#      - un programa sin interfaz (MIRASIS.BIN) no puede pedir el aviso ni
#        escribir en \HISPA\FIRMWARE; una copia de ORDENES fuera de \HISPA
#        (sin su sello), tampoco (ni se pregunta);
#      - \HISPA\USUARIOS.LOG: quién y qué (el aviso y cada archivo).
#   2. El arranque siguiente: WIFI.BIN carga el .ucode puesto por Carlos.
#   3. El escritorio, Carlos en Mi equipo: copiar el .ucode de C:\DOCUMENT\FW
#      a C:\HISPA\FIRMWARE: el aviso del núcleo («Continuar» / «Cancelar»);
#      Intro (Cancelar, el de por omisión) no copia nada; «Continuar» pide la
#      contraseña (la primera vez de la sesión) y copia; «Carpeta nueva»
#      después: el aviso, sin contraseña.
#   4. El escritorio, Biblio2 (normal) en Mi equipo: «solo un administrador»,
#      sin aviso, y nada copiado.

parte_admsis() {
echo "== (ADMIN-SISTEMA) La carpeta del sistema: a un administrador, el aviso (como Windows XP); a los demás y a los programas, no =="
local X=$P/admsis SPID hechos=1 S HC=$AQUI/nucleo32/hispac lin N=iwlwifi-7260-17.ucode n
rm -rf $X; mkdir -p $X/srv $X/v
export MTOOLS_SKIP_CHECK=1
# el núcleo (el de la batería, si ya está hecho: CACHE_NUCLEO de probar.sh)
if [ -n "${CACHE_NUCLEO:-}" ] && [ -f "$CACHE_NUCLEO/SEMILLA.BIN" ]; then cp "$CACHE_NUCLEO/SEMILLA.BIN" $X/SEMILLA.BIN
else python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || hechos=0; fi
# la Intel 7260 de mentira y su .ucode de mentira (el servidor solo para hacerlos)
bash $AQUI/nucleo32/wifi/hacer.sh $X/WIFIP.BIN fwprueba > $X/hacer.txt 2>&1 || hechos=0
python3 -I $AQUI/nucleo32/wifi/servidor_fw.py $X/srv > $X/srv.txt 2>&1 &
SPID=$!
for _ in $(seq 150); do [ -s $X/srv/puertos ] && break; sleep 0.1; done
kill $SPID 2> /dev/null; wait $SPID 2> /dev/null
[ -s $X/srv/FALSO.UCO ] && [ -s $X/srv/FWPRUEBA.TXT ] || hechos=0
# la contraseña de Carlos (Argon2id, con argon2.c y Monocypher) y ARGON2.BIN
{ echo '#include <stdint.h>'; echo 'typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;'
  sed -n '/^static const u16 alta437/,/^};/p' $HC/hispa.c; sed -n '/^int h_utf8_de_437/,/^}/p' $HC/hispa.c; } > $X/utf437.c
gcc -O2 -DARGON2_LINUX -I$HC -I$AQUI/../terceros/monocypher $HC/argon2_prueba.c $HC/argon2.c $AQUI/../terceros/monocypher/monocypher.c $X/utf437.c -o $X/argon2_prueba > $X/gcc.txt 2>&1 \
  && lin=$($X/argon2_prueba --resume clave1234 00112233445566778899aabbccddeeff 12288 3) && bash $HC/hacer.sh $X/hc > $X/hc.txt 2>&1 || hechos=0
# los programas del sistema
$AQUI/nucleo32/disco.sh $X/d.img 32 red tls wifi > $X/disco.txt 2>&1 && mcopy -n -i $X/d.img '::*.BIN' $X/v/ > /dev/null 2>&1 || hechos=0
cp $X/WIFIP.BIN $X/v/WIFI.BIN 2> /dev/null && cp $X/hc/ARGON2.BIN $X/v/ 2> /dev/null || hechos=0
# MIRASIS.BIN: un programa cualquiera (sin interfaz, sin sello): pide el aviso y escribe en \HISPA\FIRMWARE
cat > $X/umirasis.cas <<'CAS'
módulo UMirasis
    modelo usuario
    importar Llamadas, Textos32, Formato
    función principal(): byte
        variable r: nat32
        r := aviso_sistema("\\HISPA\\FIRMWARE")
        si es_error(r) entonces escribir("mirasis: pedir el aviso: no (", texto_error(r), ")\n") sino escribir("mirasis: pedir el aviso: ", r, "\n") fin
        r := crear("\\HISPA\\FIRMWARE\\MALO.UCO")
        si es_error(r) entonces
            escribir("mirasis: escribir en \\HISPA\\FIRMWARE: no (", texto_error(r), ")\n")
        sino
            escribir("mirasis: escribir en \\HISPA\\FIRMWARE: SE PUEDE\n")
            cerrar(r)
        fin
        devolver 0
    fin
fin UMirasis.
CAS
python3 -I $AQUI/ccastel.py $X/umirasis.cas -o $X/umirasis.asm -I $AQUI/nucleo32 > $X/mirasis.txt 2>&1 && nasm -f bin $X/umirasis.asm -o $X/MIRASIS.BIN || hechos=0
if [ $hechos != 1 ]; then ko "(ADMIN-SISTEMA) no se han podido hacer el núcleo, el WIFI.BIN de prueba, la contraseña, ARGON2.BIN, MIRASIS.BIN o el disco: $(tail -n 2 $X/hacer.txt) $(head -n 2 $X/gcc.txt) $(tail -n 2 $X/hc.txt) $(tail -n 2 $X/disco.txt) $(tail -n 2 $X/mirasis.txt)"; return; fi
# el sistema instalado: \HISPA (con FIRMWARE vacía), \DOCUMENT con lo de copiar
printf '[hispa]\r\nusuario=Biblio2\r\nequipo=PRUEBA\r\nteclado=es\r\nmodo=800x600\r\n' > $X/HISPA.INI
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|1|BIBLIO2|Biblio2|\r\nu=2|A|0|0|CARLOS|Carlos|%s\r\n' "$lin" > $X/USUARIOS.TXT
printf 'WifiSimulada=CHIP\r\n' > $X/RED.INI
printf 'un texto cualquiera\r\n' > $X/OTRO.TXT
cp $X/srv/FALSO.UCO "$X/$N"
mkfs.fat -F 32 -s 1 -n HISPA -C $X/sis.img 65536 > /dev/null && mmd -i $X/sis.img ::HISPA ::HISPA/FIRMWARE ::DOCUMENT ::DOCUMENT/FW \
  && mcopy -i $X/sis.img $X/v/*.BIN $X/RED.INI $X/HISPA.INI $X/USUARIOS.TXT $X/srv/FWPRUEBA.TXT ::HISPA/ && mcopy -i $X/sis.img $X/srv/FWPRUEBA.TXT :: \
  && mcopy -i $X/sis.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN && mcopy -i $X/sis.img $X/OTRO.TXT $X/MIRASIS.BIN ::DOCUMENT/ \
  && mcopy -i $X/sis.img $X/v/ORDENES.BIN ::DOCUMENT/ORDCOPIA.BIN && mcopy -i $X/sis.img "$X/$N" ::DOCUMENT/FW/ || hechos=0
if [ $hechos != 1 ]; then ko "(ADMIN-SISTEMA) no se ha podido hacer el sistema instalado"; return; fi
cp $X/sis.img $X/esc.img
cp $X/sis.img $X/nor.img

# ---- 1. la Consola de texto: Biblio2, luego Carlos ----
MEMORIA=128 ESCRIBE=1 SATA=$X/sis.img MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 6" \
  "copy \\document\\otro.txt \\hispa\\firmware\\a.txt" ":pausa 2" "md \\hispa\\nueva" ":pausa 2" \
  "salir" ":pausa 2" "Carlos" ":pausa 1" "clave1234" ":pausa 6" "ordenes" ":pausa 2" \
  "copy \\document\\otro.txt \\hispa\\firmware\\a.txt" ":hasta 30 1 Intro solo: N" "n" ":pausa 2" \
  "copy \\document\\otro.txt \\hispa\\firmware\\a.txt" ":hasta 30 2 Intro solo: N" "s" ":pausa 2" "malamala" ":pausa 4" "malamala" ":pausa 5" "malamala" ":pausa 6" \
  "copy \\document\\otro.txt \\hispa\\firmware\\a.txt" ":hasta 30 3 Intro solo: N" "s" ":pausa 6" "clave1234" ":pausa 6" \
  "copy \\document\\fw\\$N \\hispa\\firmware" ":hasta 30 4 Intro solo: N" "s" ":pausa 3" \
  "ren \\hispa\\firmware\\a.txt b.txt" ":hasta 30 5 Intro solo: N" "s" ":pausa 2" \
  "del \\hispa\\firmware\\b.txt" ":hasta 30 6 Intro solo: N" "s" ":pausa 2" \
  "md \\hispa\\nueva" ":hasta 30 7 Intro solo: N" "s" ":pausa 2" "dir \\hispa\\nueva" ":pausa 1" \
  "rd \\hispa\\nueva" ":hasta 30 8 Intro solo: N" "s" ":pausa 2" \
  "copy \\document\\otro.txt \\hispa\\wifi.ini" ":hasta 30 9 Intro solo: N" "s" ":pausa 2" \
  "\\document\\mirasis" ":pausa 2" \
  "\\document\\ordcopia /c copy \\document\\otro.txt \\hispa\\firmware\\z.txt" ":pausa 3" \
  "dir \\hispa\\firmware" ":pausa 1" "type \\hispa\\usuarios.log" ":pausa 2" > $X/a.sal 2>&1
tr -d '\r' < $X/a.sal > $X/a.txt
S=$X/a.txt
# lo de Biblio2: hasta que entra Carlos
sed -n '1,/^cuentas: entra Carlos/p' $S > $X/a1.txt
if grep -q "^cuentas: entra Biblio2" $X/a1.txt && grep -qi "^No puedo crear .*a\.txt: acceso denegado" $X/a1.txt && grep -qi "^No puedo hacer la carpeta .*nueva: acceso denegado" $X/a1.txt \
   && ! grep -q "El núcleo avisa\|Intro solo: N" $X/a1.txt; then
  ok "(ADMIN-SISTEMA) Biblio2 (normal): COPY y MD en C:\\HISPA, acceso denegado como siempre, y no se le pregunta nada"
else ko "(ADMIN-SISTEMA) Biblio2 (normal) no se queda como siempre:"; grep -i "denegado\|avisa\|Intro solo" $X/a1.txt | head -6 | sed 's/^/        /'; fi
mira "(ADMIN-SISTEMA) Carlos (administrador, sin el modo administrador): el aviso del núcleo en la Consola: qué carpeta es, que Hispa podría no arrancar, S/N con N por omisión" \
  "^cuentas: entra Carlos" "El núcleo avisa: La Consola quiere cambiar una carpeta del sistema: C:.HISPA.FIRMWARE$" \
  "Ahí están los archivos con los que Hispa-DOS arranca y funciona: si se$" "puede que Hispa-DOS no arranque o deje$" "de funcionar bien. ¿Continuar? (S/N; Intro solo: N): "
# las tres primeras: N; S y la mala tres veces; S y la buena
sed -n '/^cuentas: entra Carlos/,$p' $S > $X/a2.txt
if [ "$(grep -c "^permisos: aviso de la carpeta del sistema C:.HISPA.FIRMWARE: Cancelar (ORDENES.BIN)" $X/a2.txt)" = 2 ] \
   && [ "$(grep -ci "^No se crea .*a\.txt: no se ha confirmado el aviso de la carpeta del sistema\.$" $X/a2.txt)" = 2 ] \
   && [ "$(grep -c "^Contraseña de Carlos (Esc: no): " $X/a2.txt)" = 4 ] && grep -q "^No es esa\.$" $X/a2.txt; then
  ok "(ADMIN-SISTEMA) N: no se hace nada; S y la contraseña mala (tres veces): tampoco; los dos, «no se ha confirmado el aviso»"
else ko "(ADMIN-SISTEMA) N o la contraseña mala no se quedan en nada:"; grep "Cancelar\|confirmado\|Contraseña de\|No es esa" $X/a2.txt | head -8 | sed 's/^/        /'; fi
mira "(ADMIN-SISTEMA) S y la buena: «La Consola quiere cambiar la carpeta del sistema», la contraseña de Carlos, y se copia (queda apuntado: quién y qué)" \
  "El núcleo pregunta: La Consola quiere cambiar la carpeta del sistema\.$" "^Cambiar la carpeta del sistema pide su contraseña\.$" \
  "^permisos: Carlos (administrador) acepta el aviso y puede cambiar C:.HISPA.FIRMWARE (la Consola)$" \
  "^permisos: Carlos (administrador) escribe C:.HISPA.FIRMWARE.A\.TXT (la Consola)$" "^permisos: ORDENES.BIN suelta el permiso de la carpeta del sistema ([0-9]* cambios)$"
# lo de después: S sin contraseña (la sesión)
sed -n '/A\.TXT (la Consola)$/,$p' $X/a2.txt > $X/a3.txt
if [ "$(grep -c "^Contraseña de Carlos (Esc: no): " $X/a3.txt)" = 0 ] && [ "$(grep -c "Intro solo: N" $X/a3.txt)" = 6 ]; then
  ok "(ADMIN-SISTEMA) en la sesión, ya sin contraseña: el aviso en cada orden (el permiso es de esa orden: COPY, REN, DEL, MD, RD y el secreto, 6 avisos)"
else ko "(ADMIN-SISTEMA) tras la primera vez: $(grep -c "^Contraseña de Carlos" $X/a3.txt) contraseñas (tienen que ser 0) y $(grep -c "Intro solo: N" $X/a3.txt) avisos (tienen que ser 6)"; fi
mira "(ADMIN-SISTEMA) el .ucode a C:\\HISPA\\FIRMWARE, REN, DEL, MD y RD, hechos y apuntados" \
  "^permisos: Carlos (administrador) escribe C:.HISPA.FIRMWARE.IWLWIFI-7260-17\.UCODE (la Consola)$" \
  "^permisos: Carlos (administrador) cambia el nombre de C:.HISPA.FIRMWARE.A\.TXT (la Consola)$" "^permisos: Carlos (administrador) le pone el nombre C:.HISPA.FIRMWARE.B\.TXT (la Consola)$" \
  "^permisos: Carlos (administrador) borra C:.HISPA.FIRMWARE.B\.TXT (la Consola)$" \
  "^permisos: Carlos (administrador) hace la carpeta C:.HISPA.NUEVA (la Consola)$" "^permisos: Carlos (administrador) borra la carpeta C:.HISPA.NUEVA (la Consola)$"
if grep -qi "^No puedo crear .*wifi\.ini: acceso denegado" $X/a3.txt && ! grep -q "escribe C:.HISPA.WIFI\.INI" $X/a3.txt; then
  ok "(ADMIN-SISTEMA) un secreto (C:\\HISPA\\WIFI.INI), ni con el aviso: acceso denegado (para eso, el modo administrador)"
else ko "(ADMIN-SISTEMA) con el aviso se ha escrito un secreto (WIFI.INI) o no se dice:"; grep -i "wifi.ini" $X/a3.txt | head -4 | sed 's/^/        /'; fi
mira "(ADMIN-SISTEMA) un programa sin interfaz (MIRASIS.BIN) ni pide el aviso (no se pregunta) ni escribe en C:\\HISPA\\FIRMWARE" \
  "^mirasis: pedir el aviso: no (acceso denegado" "^mirasis: escribir en .HISPA.FIRMWARE: no (acceso denegado" \
  "^permisos: el aviso de la carpeta del sistema no es para MIRASIS.BIN"
if grep -q "^permisos: el aviso de la carpeta del sistema no es para ORDCOPIA.BIN" $X/a3.txt && [ "$(sed -n '/ordcopia/,$p' $X/a3.txt | grep -c "Intro solo: N")" = 0 ] \
   && grep -qi "^No puedo crear .*z\.txt: acceso denegado" $X/a3.txt; then
  ok "(ADMIN-SISTEMA) una copia de ORDENES fuera de \\HISPA (sin su sello): ni se pregunta, acceso denegado"
else ko "(ADMIN-SISTEMA) la copia de ORDENES de \\DOCUMENT pide el aviso o escribe:"; sed -n '/ordcopia/,$p' $X/a3.txt | head -6 | sed 's/^/        /'; fi
if grep -q "^20[0-9-]* [0-9:]* sistema: Carlos (administrador) acepta el aviso y puede cambiar C:.HISPA.FIRMWARE (la Consola)$" $S \
   && grep -q "^20[0-9-]* [0-9:]* sistema: Carlos (administrador) escribe C:.HISPA.FIRMWARE.IWLWIFI-7260-17\.UCODE (la Consola)$" $S \
   && grep -q "^20[0-9-]* [0-9:]* sistema: Carlos (administrador) borra C:.HISPA.FIRMWARE.B\.TXT (la Consola)$" $S; then
  ok "(ADMIN-SISTEMA) TYPE \\HISPA\\USUARIOS.LOG: con la fecha, quién (Carlos, administrador), qué (el aviso y cada archivo) y desde dónde (la Consola)"
else ko "(ADMIN-SISTEMA) USUARIOS.LOG no lo cuenta:"; grep "sistema: " $S | head -6 | sed 's/^/        /'; fi
if saca $X/sis.img "HISPA/FIRMWARE/$N" $X/u.bin && cmp -s $X/u.bin $X/srv/FALSO.UCO && ! saca $X/sis.img HISPA/FIRMWARE/A.TXT $X/t.bin && ! saca $X/sis.img HISPA/FIRMWARE/B.TXT $X/t.bin \
   && ! saca $X/sis.img HISPA/FIRMWARE/Z.TXT $X/t.bin && ! saca $X/sis.img HISPA/FIRMWARE/MALO.UCO $X/t.bin && ! saca $X/sis.img HISPA/WIFI.INI $X/t.bin \
   && ! mdir -i $X/sis.img ::HISPA/NUEVA > /dev/null 2>&1 && sano $X/sis.img; then
  ok "(ADMIN-SISTEMA) desde fuera: C:\\HISPA\\FIRMWARE\\$N octeto a octeto; ni A.TXT ni B.TXT (renombrado y borrado), ni Z.TXT, ni MALO.UCO, ni WIFI.INI, ni NUEVA; el disco sano"
else ko "(ADMIN-SISTEMA) el disco no queda como debe:"; mdir -i $X/sis.img ::HISPA/FIRMWARE 2>&1 | head -8 | sed 's/^/        /'; fi

# ---- 2. el arranque siguiente: WIFI.BIN carga el .ucode puesto por Carlos ----
MEMORIA=128 SATA=$X/sis.img MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 8" "redwifi /estado" ":pausa 2" > $X/b.sal 2>&1
tr -d '\r' < $X/b.sal > $X/b.txt
S=$X/b.txt
mira "(ADMIN-SISTEMA) el arranque siguiente: WIFI.BIN carga el .ucode que puso Carlos (comprueba el tamaño y la cabecera)" \
  "^wifi: FW-PRUEBA: el firmware está y se ha leído"
if grep -q "FALTA EL FIRMWARE" $S; then ko "(ADMIN-SISTEMA) el arranque siguiente sigue diciendo que falta el firmware"; fi

# ---- 3. el escritorio: Carlos en Mi equipo ----
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|0|BIBLIO2|Biblio2|\r\nu=2|A|0|0|CARLOS|Carlos|%s\r\n' "$lin" > $X/USUARIOS2.TXT
mcopy -o -i $X/esc.img $X/USUARIOS2.TXT ::HISPA/USUARIOS.TXT || ko "(ADMIN-SISTEMA) no se ha podido poner USUARIOS.TXT en el disco del escritorio"
CAPTURAS=$G MEMORIA=128 ESCRIBE=1 SATA=$X/esc.img MODULOS= ARRANQUE=escritorio $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 8" \
  ":busca C 0 100 800 500 Carlos" ":clic @C" ":pausa 1" ":escribe clave1234" ":tecla ret" ":pausa 10" \
  ":tecla meta_l-r" ":pausa 1" ":escribe equipo C:\\DOCUMENT\\FW" ":tecla ret" ":pausa 6" \
  ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" ":tecla f4" ":escribe C:\\HISPA\\FIRMWARE" ":tecla ret" ":pausa 3" ":captura as0" \
  ":tecla ctrl-v" ":pausa 3" ":captura as1" ":tecla ret" ":pausa 2" ":captura as2" \
  ":tecla ctrl-v" ":pausa 3" ":busca K 0 0 800 600 negrita Continuar" ":clic @K" ":raton 790 300" ":pausa 3" ":captura as3" \
  ":escribe clave1234" ":tecla ret" ":pausa 8" ":captura as4" \
  ":tecla f7" ":pausa 2" ":tecla ret" ":pausa 3" ":captura as5" ":busca J 0 0 800 600 negrita Continuar" ":clic @J" ":raton 790 300" ":pausa 3" ":captura as6" > $X/c.sal 2>&1
tr -d '\r' < $X/c.sal > $X/c.txt
S=$X/c.txt
mirabuscas "(ADMIN-SISTEMA) Mi equipo de Carlos"
miracap "(ADMIN-SISTEMA) Mi equipo en C:\\HISPA\\FIRMWARE (Carlos, administrador): «si cambia algo, antes le saldrá un aviso»" as0 texto 0 0 800 600 "Carpeta del sistema: si cambia algo"
miracap "(ADMIN-SISTEMA) Ctrl+V: la ventanita del núcleo: «Esta carpeta es del sistema:», C:\\HISPA\\FIRMWARE, que Hispa podría no arrancar, «Continuar» y «Cancelar»" as1 \
  negrita 0 0 800 600 "Esta carpeta es del sistema:" negrita 0 0 800 600 "C:\\HISPA\\FIRMWARE" texto 0 0 800 600 "no arranque o deje de funcionar bien." \
  negrita 0 0 800 600 "Mi equipo lo quiere hacer." negrita 0 0 800 600 "Continuar" negrita 0 0 800 600 "Cancelar"
miracap "(ADMIN-SISTEMA) Intro (con «Cancelar», el de por omisión): no se copia nada" as2 texto 0 0 800 600 "No se ha confirmado el aviso de la carpeta del sistema" notexto 0 0 800 600 "Hecho: copiados"
miracap "(ADMIN-SISTEMA) «Continuar»: la primera vez de la sesión, la contraseña de Carlos («Mi equipo quiere cambiar la carpeta del sistema»)" as3 \
  texto 0 0 800 600 "Contraseña de Carlos:" negrita 0 0 800 600 "Mi equipo quiere cambiar la carpeta del sistema"
miracap "(ADMIN-SISTEMA) con ella: copiado" as4 texto 0 0 800 600 "Hecho: copiados 1."
miracap "(ADMIN-SISTEMA) «Carpeta nueva» en C:\\HISPA\\FIRMWARE: el aviso otra vez" as5 negrita 0 0 800 600 "Esta carpeta es del sistema:" negrita 0 0 800 600 "Continuar"
miracap "(ADMIN-SISTEMA) y «Continuar», ya sin contraseña (la sesión)" as6 notexto 0 0 800 600 "Contraseña de Carlos:"
n=$(grep -c "^permisos: la contraseña, en la ventana segura del núcleo" $S)
if [ "$n" = 1 ] && [ "$(grep -c "^permisos: el aviso de la carpeta del sistema C:.HISPA.FIRMWARE, en la ventana segura del núcleo" $S)" = 3 ] \
   && grep -q "^permisos: aviso de la carpeta del sistema C:.HISPA.FIRMWARE: Cancelar (EQUIPO.BIN)" $S \
   && grep -q "^permisos: Carlos (administrador) escribe C:.HISPA.FIRMWARE.IWLWIFI-7260-17\.UCODE (Mi equipo)$" $S \
   && grep -q "^permisos: Carlos (administrador) hace la carpeta C:.HISPA.FIRMWARE.NUEVA CARPETA (Mi equipo)$" $S; then
  ok "(ADMIN-SISTEMA) en el registro: tres avisos (uno cancelado), una sola contraseña, el .ucode y la carpeta nueva, de Carlos desde Mi equipo"
else ko "(ADMIN-SISTEMA) el registro del escritorio no es el que tiene que ser ($n contraseñas):"; grep "^permisos: " $S | grep -v "acceso denegado" | head -10 | sed 's/^/        /'; fi
if saca $X/esc.img "HISPA/FIRMWARE/$N" $X/u2.bin && cmp -s $X/u2.bin $X/srv/FALSO.UCO && mdir -i $X/esc.img ::HISPA/FIRMWARE 2>&1 | grep -qi "Nueva carpeta" && sano $X/esc.img; then
  ok "(ADMIN-SISTEMA) desde fuera: C:\\HISPA\\FIRMWARE\\$N copiado por Mi equipo, octeto a octeto, y «Nueva carpeta»; el disco sano"
else ko "(ADMIN-SISTEMA) lo de Mi equipo no está en el disco:"; mdir -i $X/esc.img ::HISPA/FIRMWARE 2>&1 | head -8 | sed 's/^/        /'; fi

# ---- 4. el escritorio: Biblio2 (normal) en Mi equipo ----
CAPTURAS=$G MEMORIA=128 ESCRIBE=1 SATA=$X/nor.img MODULOS= ARRANQUE=escritorio $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 12" \
  ":tecla meta_l-r" ":pausa 1" ":escribe equipo C:\\DOCUMENT\\FW" ":tecla ret" ":pausa 6" \
  ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" ":tecla f4" ":escribe C:\\HISPA\\FIRMWARE" ":tecla ret" ":pausa 3" ":captura an0" \
  ":tecla ctrl-v" ":pausa 3" ":captura an1" > $X/d.sal 2>&1
tr -d '\r' < $X/d.sal > $X/d.txt
S=$X/d.txt
miracap "(ADMIN-SISTEMA) Biblio2 (normal) en C:\\HISPA\\FIRMWARE: «solo se puede mirar»" an0 texto 0 0 800 600 "Carpeta del sistema: solo se puede mirar"
miracap "(ADMIN-SISTEMA) Ctrl+V: «solo un administrador la puede cambiar», sin la ventanita del aviso" an1 texto 0 0 800 600 "solo un administrador la puede cambiar" notexto 0 0 800 600 "Esta carpeta es del sistema:"
if grep -q "cuentas: entra Biblio2" $S && ! grep -q "en la ventana segura del núcleo" $S && ! saca $X/nor.img "HISPA/FIRMWARE/$N" $X/u3.bin; then
  ok "(ADMIN-SISTEMA) y no se ha preguntado nada ni copiado nada"
else ko "(ADMIN-SISTEMA) a Biblio2 se le ha preguntado o se ha copiado:"; grep "^permisos: \|^cuentas: " $S | head -6 | sed 's/^/        /'; fi
# ---- (motivos viejos, Claude 1, 23/12/2026) un PROTEGIDO de NTFS que no se pregunta (un volumen «sucio»: motivo 4)
# y luego un DENEGADO de C:\HISPA: la llamada 252 no da el motivo de antes ni con el error de ahora ni con PROTEGIDO
# (al entrar en cada llamada de archivos se olvida el de la tarea); y preguntando a la primera, el motivo sigue saliendo
if command -v mkntfs > /dev/null && command -v ntfs-3g > /dev/null && command -v fusermount > /dev/null; then
  cat > $X/umotivos.cas <<'CAS'
módulo UMotivos
    modelo usuario
    importar Llamadas, Textos32, Formato
    variable ruta: arreglo [32] de byte
    función principal(): byte
        variable r, r2, m1, m2, k: nat32
        ; la unidad del NTFS sucio: la primera (de D: a G:, y C:) que dice PROTEGIDO al crear
        copiar(ruta, "D:\\NUEVO.TXT")
        r := 0
        para k desde 0 hasta 4 hacer
            si k = 4 entonces ruta[0] := 'C' sino ruta[0] := byte('D' + k) fin
            r := crear(ruta)
            si r = PROTEGIDO entonces romper fin
            si no es_error(r) entonces
                cerrar(r)
                r := borrar(ruta)
                r := 0
            fin
        fin
        imprimir1("motivos: crear en el NTFS sucio (sin preguntar el motivo): %08X\n", r)
        r2 := crear("\\HISPA\\MALO.TXT")
        m1 := motivo_del_error(PROTEGIDO)
        m2 := motivo_del_error(r2)
        imprimir3("motivos: luego, crear en \\HISPA: %08X; motivo de PROTEGIDO %u; motivo de ese error %u\n", r2, m1, m2)
        r := crear(ruta)
        m1 := motivo_del_error(r)
        imprimir2("motivos: otra vez en el NTFS sucio, preguntando: %08X motivo %u\n", r, m1)
        r := crear(ruta)
        r2 := crear_carpeta("\\HISPA\\MALA")
        m1 := motivo_del_error(PROTEGIDO)
        imprimir2("motivos: y tras una carpeta en \\HISPA (la 23): %08X; motivo de PROTEGIDO %u\n", r2, m1)
        devolver 0
    fin
fin UMotivos.
CAS
  if python3 -I $AQUI/ccastel.py $X/umotivos.cas -o $X/umotivos.asm -I $AQUI/nucleo32 > $X/motivos.txt 2>&1 && nasm -f bin $X/umotivos.asm -o $X/MOTIVOS.BIN \
     && nice python3 -I $AQUI/nucleo32/fsprueba/hazntfs.py $X/mot.img 32 $X/espm.txt --pequeño --sin-cifrado --sucio --inicio 2048 > /dev/null 2>&1; then
    cp $X/nor.img $X/sism.img && mcopy -o -i $X/sism.img $X/MOTIVOS.BIN ::DOCUMENT/
    cp $X/mot.img $X/mot.0
    MEMORIA=128 ESCRIBE=1 SATA=$X/sism.img DISCO=$X/mot.img MODULOS= ARRANQUE=ordenes \
      $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 Escriba AYUDA" ":pausa 2" "\\document\\motivos" ":hasta 60 1 motivos: y tras una carpeta" ":pausa 1" > $X/m.sal 2>&1
    tr -d '\r' < $X/m.sal > $X/m.txt
    S=$X/m.txt
    mira "(motivos viejos) un PROTEGIDO de NTFS sin preguntar y luego un DENEGADO de C:\\HISPA: motivo 0 (también preguntando por PROTEGIDO); preguntando a la primera, el motivo del NTFS (4, sucio) sale; y tras la 23, 0" \
      "motivos: crear en el NTFS sucio (sin preguntar el motivo): FFFFFFF5$" \
      "motivos: luego, crear en .HISPA: FFFFFFF0; motivo de PROTEGIDO 0; motivo de ese error 0$" \
      "motivos: otra vez en el NTFS sucio, preguntando: FFFFFFF5 motivo 4$" \
      "motivos: y tras una carpeta en .HISPA (la 23): FFFFFFF0; motivo de PROTEGIDO 0$"
    if cmp -s $X/mot.img $X/mot.0; then ok "(motivos viejos) y en el NTFS sucio no se ha escrito ni un octeto"; else ko "(motivos viejos) el NTFS sucio ha cambiado"; fi
  else ko "(motivos viejos) no se han podido hacer MOTIVOS.BIN o el NTFS sucio: $(tail -n 2 $X/motivos.txt)"; fi
else echo "  (sin mkntfs o ntfs-3g: lo de los motivos viejos no se prueba)"; fi
# (GUARDA_ADMSIS=carpeta: lo que ha salido y las capturas se quedan ahí)
[ -n "${GUARDA_ADMSIS:-}" ] && mkdir -p "$GUARDA_ADMSIS" && cp $X/*.sal $G/as*.ppm $G/an*.ppm "$GUARDA_ADMSIS/" 2> /dev/null
return 0
}
