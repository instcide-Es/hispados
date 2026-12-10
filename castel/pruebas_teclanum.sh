# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_teclanum.sh - (TECLADO-NUMÉRICO, ACER-PAQUETES) la parte 76 de
# pruebas.sh (SOLO=teclanum), que lee este archivo («.»): la función
# parte_teclanum, con los ayudantes de pruebas.sh (ok, ko, mira, miracap,
# saca) y sus carpetas ($AQUI, $P, $G).
#
# Dos fallos del Acer One 10 (Bay Trail, 2 en 1) con la 0.8.22, en QEMU:
#
#   A. El teclado de la funda (ITE 06CB:2968, USB HID) no tiene teclado
#      numérico aparte: con la luz de Bloq Num encendida, U I O J K L M 7 8 9
#      dan las teclas del numérico. Sus teclas van en el informe 1 y sus luces
#      también: se le mandaban como en el protocolo de arranque (un octeto,
#      informe 0), decía que sí y se quedaba con el Bloq Num del firmware:
#      «con la U me voy a la izquierda; tras Fn + Bloq Num, la U escribe 4».
#      Un teclado de mentira con su descriptor de verdad
#      (tests/tools/usbmando.py, perfil «acer», por el usb-redir de QEMU), que
#      empieza con Bloq Num encendido y solo hace caso de las luces bien
#      mandadas:
#        1. escribe las letras; con Bloq Num, los números; y otra vez letras;
#        2. un teclado USB de sobremesa (sin identificadores) recibe sus luces
#           como siempre (un octeto) y su numérico de verdad va como iba:
#           sin Bloq Num no escribe números y con él sí;
#        3. la reserva «numincrustado»: un teclado que no hace caso de
#           ninguna luz escribe las letras igualmente; y «teclascrudas» deja
#           cada informe en ARRANQUE.TXT (la memoria de prueba);
#        4. (B1, auditoría del 10/12/2026) lo tecleado no queda a la vista:
#           sin «teclascrudas», de los 12 primeros informes solo se apunta
#           cuántos octetos traen; y en un sistema instalado, «teclascrudas»
#           no se obedece (se dice por qué) y tampoco se apuntan.
#
#   B. Arrancado de la memoria (X:) sin instalar, «Programas y
#      actualizaciones» decía «No se puede escribir en C:\HISPA\PAQUETES»
#      (el texto, con la C: escrita a mano): con un disco de otro en C:
#      (con su \HISPA\PAQUETES y todo), dice lo que pasa de verdad, no toca
#      C: ni un octeto, y en la memoria no deja nada; y el sistema instalado
#      arrancado sin «escritura» dice que no tiene permiso para escribir.

# tn_teclado NOMBRE PERFIL "ARRANQUE" órdenes de usbmando.py...: el teclado
# de mentira teclea en la consola del núcleo (sin disco: «no conozco «...»»
# repite lo tecleado); queda $X/NOMBRE.txt (el puerto serie) y NOMBRE.mlog
# (lo que ha visto el teclado)
tn_teclado() {
local n=$1 perfil=$2 arr=$3 mp k; shift 3
rm -f $X/redir$n $X/vivo$n $X/$n.mlog
# (el PID exacto de usbmando.py, el que se lanza aquí: se para ese y nada más)
USBMANDO_LOG=$X/$n.mlog USBMANDO_VE=$X/vivo$n python3 -I $AQUI/../tests/tools/usbmando.py $X/redir$n $perfil "$@" > $X/$n.err 2>&1 &
mp=$!
# (con TN_USB=imagen, esa imagen es una memoria USB, en su EHCI: la memoria de prueba)
env SERIE_VIVA=$X/vivo$n MODULOS= MAQUINA=pc,i8042=off ARRANQUE="$arr" ${TN_DISCO:+ESCRIBE=1 DISCO=$TN_DISCO} \
  QEMU_MAS="-device qemu-xhci,id=u -chardev socket,id=rd,path=$X/redir$n,server=on,wait=off -device usb-redir,chardev=rd,bus=u.0${TN_USB:+ -device usb-ehci,id=m -drive id=mu,file=$TN_USB,format=raw,if=none -device usb-storage,bus=m.0,drive=mu}" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 150 1 ${TN_HASTA:-eco finfin»}" ":pausa ${TN_PAUSA:-1}" > $X/$n.sal 2>&1
# (al cerrar QEMU, el teclado de mentira acaba solo y deja su registro)
for k in $(seq 50); do kill -0 "$mp" 2> /dev/null || break; sleep .1; done
[ "$mp" -gt 1 ] && kill "$mp" 2> /dev/null
wait "$mp" 2> /dev/null
tr -d '\r' < $X/$n.sal > $X/$n.txt
[ -f $X/$n.mlog ] || : > $X/$n.mlog
}

parte_teclanum() {
echo "== Hispa-Pentium: el teclado sin numérico aparte del Acer One 10 (las luces con su identificador) y PAQUETES arrancado de la memoria (TECLADO-NUMÉRICO, ACER-PAQUETES) =="
local X=$P/teclanum p hechos=1
rm -rf $X; mkdir -p $X/c
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for p in uprogram:PROGRAMA upaquete:PAQUETES uactual:ACTUALIZ; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${p%%:*}.cas -o $X/${p%%:*}.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $X/${p%%:*}.asm -o $X/${p##*:}.BIN || hechos=0
done
if [ $hechos != 1 ]; then ko "PROGRAMA.BIN, PAQUETES.BIN o ACTUALIZ.BIN no compilan"; return; fi
ok "el núcleo (usbhid.cas), PROGRAMA.BIN, PAQUETES.BIN y ACTUALIZ.BIN compilan"

# ---- A1. el teclado de la funda de la Acer ----
tn_teclado a acer "ordenes" espera "1 teclado" wait 3 teclas "eco uiojklm789+" wait 1 uso 53 wait 1 teclas "uiojklm789" uso 53 wait 1 teclas "+" wait 1 \
  teclas "eco jumi+" wait 1 teclas "eco finfin+" wait 2
S=$X/a.txt
mira "(TECLADO-NUMÉRICO) el teclado de la Acer (06CB:2968, su descriptor de verdad): va por su descriptor, con el identificador 1 delante, y sus luces también (el informe 1, dos octetos)" \
  "^usb: teclado (aparato [0-9]*): en el protocolo de informes, por su descriptor (informes de 9 octetos; .*; con el identificador 1 delante)$" \
  "^usb: teclado (aparato [0-9]*): Bloq Num apagado (SET_REPORT de las luces: bien)$" \
  "^usb: teclado (aparato [0-9]*): las luces van en el informe 1, con su identificador delante (dos octetos)$"
mira "(TECLADO-NUMÉRICO) y así U I O J K L M 7 8 9 escriben las letras (en la 0.8.22: flechas, y «ec» por «eco»); con Bloq Num (Fn + Bloq Num), los números del numérico incrustado; y al quitarlo, letras otra vez" \
  "^no conozco «eco uiojklm789»$" "^no conozco «4561230789»$" "^no conozco «eco jumi»$"
S=$X/a.mlog
mira "(TECLADO-NUMÉRICO) el teclado ha recibido sus tres luces como las pide (wValue 0201h; 01 y la luz): apagada al arrancar, encendida y apagada" \
  "^luces: wValue 0201, datos 0100: bien; ahora 00$" "^luces: wValue 0201, datos 0101: bien; ahora 01$" "^tecla: uso 5c (luces 01)$" "^tecla: uso 18 (luces 00)$"
if [ "$(grep -c "^luces: .*: bien" $S)" = 3 ] && ! grep -q "NO VALE" $S; then ok "(TECLADO-NUMÉRICO) y ninguna de las luces iba mal mandada (las tres, bien)"
else ko "(TECLADO-NUMÉRICO) las luces del teclado de la Acer: $(grep "^luces" $S | head -4 | tr '\n' ' ')"; fi
if ! grep -aq "excepción\|\*\*\*" $X/a.txt; then ok "(TECLADO-NUMÉRICO) y el núcleo no se queja"; else ko "(TECLADO-NUMÉRICO) el núcleo se queja: $(grep -a "excepción\|\*\*\*" $X/a.txt | head -2 | tr '\n' ' ')"; fi

# ---- A2. un teclado USB de sobremesa, con su numérico de verdad ----
tn_teclado pc tecladopc "ordenes" espera "1 teclado" wait 3 teclas "eco ab" uso 5C teclas "x+" wait 1 uso 53 wait 1 teclas "eco " uso 5C uso 5D teclas "+" uso 53 wait 1 \
  teclas "eco cd" uso 5C teclas "+" wait 1 teclas "eco finfin+" wait 2
S=$X/pc.txt
mira "(TECLADO-NUMÉRICO) un teclado USB de sobremesa (sin identificadores): su numérico de verdad va como iba: sin Bloq Num el 4 no escribe nada (es la flecha); con Bloq Num, 4 y 5; y al quitarlo, otra vez nada" \
  "^usb: teclado (aparato [0-9]*): en el protocolo de informes, por su descriptor (informes de 8 octetos; los modificadores en el octeto 0; las teclas desde el 2, 6; teclas de un bit: 0)$" \
  "^no conozco «eco abx»$" "^no conozco «eco 45»$" "^no conozco «eco cd»$"
S=$X/pc.mlog
mira "(TECLADO-NUMÉRICO) y sus luces le llegan como siempre: un octeto, el informe 0 (wValue 0200h)" \
  "^luces: wValue 0200, datos 00: bien; ahora 00$" "^luces: wValue 0200, datos 01: bien; ahora 01$"
if ! grep -q "NO VALE\|wValue 0201" $S && ! grep -q "las luces van en el informe" $X/pc.txt; then ok "(TECLADO-NUMÉRICO) ninguna con identificador ni mal mandada"
else ko "(TECLADO-NUMÉRICO) las luces del teclado de sobremesa: $(grep "^luces" $S | head -4 | tr '\n' ' ')"; fi

# ---- A3. la reserva («numincrustado») y los informes crudos («teclascrudas») ----
if ! $AQUI/nucleo32/disco.sh $X/d.img 16 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
cp $X/d.img $X/d0.img
# (B1) la memoria de prueba: el sistema sin instalar en una memoria USB (X:)
TN_USB=$X/d.img TN_HASTA="desconocido: finfin" TN_PAUSA=12 USBMANDO_SORDO=1 tn_teclado s acer "ordenes escritura=usb unidad=X registro numincrustado teclascrudas" \
  espera "1 teclado" wait 5 teclas "echo uiojklm789+" wait 1 teclas "finfin+" wait 2 teclas "salir+" wait 2 teclas "apagar+" wait 3
S=$X/s.txt
mira "(TECLADO-NUMÉRICO) «numincrustado»: un teclado que no hace caso de ninguna luz (manda siempre las teclas del numérico) escribe las letras igualmente con nuestro Bloq Num apagado" \
  "^usb: «numincrustado»: con Bloq Num apagado, las teclas del numérico de un teclado USB son J K L U I O 7 8 9 M" \
  "^X:.>echo uiojklm789$" "^uiojklm789$" "desconocido: finfin "
if grep -q "^luces: .*sordo" $X/s.mlog && grep -q "^tecla: uso 5c (luces 01)$" $X/s.mlog && ! grep -q "^tecla: uso 18 " $X/s.mlog; then ok "(TECLADO-NUMÉRICO) y de verdad mandaba las del numérico (la U, el uso 5Ch: nunca el 18h)"
else ko "(TECLADO-NUMÉRICO) el teclado sordo no ha hecho de sordo: $(grep "^luces\|uso 18\|uso 5c" $X/s.mlog | head -3 | tr '\n' ' ')"; fi
saca $X/d.img ARRANQUE.TXT $X/arranque.txt
tr -d '\r' < $X/arranque.txt 2> /dev/null | iconv -f CP437 -t UTF-8 > $X/arranque.u 2> /dev/null
S=$X/arranque.u
mira "(TECLADO-NUMÉRICO) «teclascrudas» en la memoria de prueba (el sistema sin instalar, en una memoria USB): en ARRANQUE.TXT queda cada informe del teclado tal como llega (la U: 01 00 00 5C; y todo suelto) y las luces que se le ponen" \
  "^usb: «teclascrudas»: todos los informes de los teclados USB y sus luces, al registro$" \
  "^usb: informe de un teclado (aparato [0-9]*, 9 octetos): 01 00 00 5C 00 00 00 00 00$" \
  "^usb: informe de un teclado (aparato [0-9]*, 9 octetos): 01 00 00 00 00 00 00 00 00$"
k=$(grep -c "^usb: informe de un teclado" $S)
if [ "$k" -ge 40 ]; then ok "(TECLADO-NUMÉRICO) y son todos ($k informes: sin «teclascrudas», solo los 12 primeros)"; else ko "(TECLADO-NUMÉRICO) en ARRANQUE.TXT solo hay $k informes del teclado"; fi

# ---- A4. (B1, auditoría del 10/12/2026) lo tecleado no queda a la vista en ARRANQUE.TXT ----
# tn_arranque IMAGEN: su ARRANQUE.TXT, a $X/arranque.u; k: los informes
# apuntados sin octetos; kk: los que llevan octetos
tn_arranque() {
saca $1 ARRANQUE.TXT $X/arranque.txt
tr -d '\r' < $X/arranque.txt 2> /dev/null | iconv -f CP437 -t UTF-8 > $X/arranque.u 2> /dev/null
S=$X/arranque.u
k=$(grep -c "^usb: informe de un teclado (aparato [0-9]*, 9 octetos)$" $S)
kk=$(grep -c "^usb: informe de un teclado.*:" $S)
}
# 1. sin «teclascrudas» (lo de siempre: aquí, un disco sin instalar con «registro»)
cp $X/d0.img $X/d1.img
TN_DISCO=$X/d1.img TN_HASTA="desconocido: finfin" TN_PAUSA=12 tn_teclado n acer "ordenes registro" \
  espera "1 teclado" wait 5 teclas "echo secreto+" wait 1 teclas "finfin+" wait 2 teclas "salir+" wait 2 teclas "apagar+" wait 3
tn_arranque $X/d1.img
if grep -q "^secreto$" $X/n.txt && [ "$k" = 12 ] && [ "$kk" = 0 ] && ! grep -q "teclascrudas" $S; then
  ok "(TECLADO-NUMÉRICO) sin «teclascrudas», de los 12 primeros informes de un teclado USB solo queda en ARRANQUE.TXT cuántos octetos traen (12 renglones «9 octetos»): nada de lo tecleado («secreto»)"
else ko "(TECLADO-NUMÉRICO) sin «teclascrudas», ARRANQUE.TXT lleva lo tecleado, o no lleva los 12 informes ($k sin octetos, $kk con ellos): $(grep -m2 "informe de un teclado" $S | tr '\n' ' ')"; fi
# 2. un sistema instalado (los programas en \HISPA) arrancado con «teclascrudas»
rm -rf $X/h; mkdir -p $X/h
dd if=/dev/zero of=$X/inst.img bs=1M count=16 status=none; mkfs.fat -F 16 -n HISPA $X/inst.img > /dev/null
mmd -i $X/inst.img ::HISPA && mcopy -n -i $X/d0.img '::*.BIN' $X/h/ > /dev/null 2>&1 && mcopy -i $X/inst.img $X/h/*.BIN ::HISPA/ || ko "(TECLADO-NUMÉRICO) no se puede hacer el disco del sistema instalado"
TN_DISCO=$X/inst.img TN_HASTA="desconocido: finfin" TN_PAUSA=12 tn_teclado i acer "ordenes registro teclascrudas" \
  espera "1 teclado" wait 5 teclas "echo secreto+" wait 1 teclas "finfin+" wait 2 teclas "salir+" wait 2 teclas "apagar+" wait 3
tn_arranque $X/inst.img
mira "(TECLADO-NUMÉRICO) en un sistema instalado, «teclascrudas» no se obedece, y se dice por qué (en la pantalla y en ARRANQUE.TXT)" \
  "^usb: «teclascrudas» no se obedece: solo vale en una memoria de prueba .*: lo tecleado, también las contraseñas, quedaría a la vista en .ARRANQUE.TXT. De cada informe de un teclado USB solo se apunta cuántos octetos trae$"
if grep -q "^secreto$" $X/i.txt && [ "$k" = 12 ] && [ "$kk" = 0 ] && ! grep -q "todos los informes de los teclados USB" $S $X/i.txt; then
  ok "(TECLADO-NUMÉRICO) y en su ARRANQUE.TXT no queda nada de lo tecleado («secreto»): solo los 12 renglones de siempre, sin octetos"
else ko "(TECLADO-NUMÉRICO) el sistema instalado con «teclascrudas» deja lo tecleado en ARRANQUE.TXT, o no lleva los 12 informes ($k sin octetos, $kk con ellos): $(grep -m2 "informe de un teclado" $S | tr '\n' ' ')"; fi
if ! grep -aq "excepción\|\*\*\*" $X/s.txt $X/n.txt $X/i.txt; then ok "(TECLADO-NUMÉRICO) y el núcleo no se queja"; else ko "(TECLADO-NUMÉRICO) el núcleo se queja: $(grep -ah "excepción\|\*\*\*" $X/s.txt $X/n.txt $X/i.txt | head -2 | tr '\n' ' ')"; fi

# ---- B. PAQUETES arrancado de la memoria, con un disco de otro en C: ----
if ! $AQUI/nucleo32/disco.sh $X/pu0.img 16 panel > $X/disco.txt 2>&1; then ko "no se puede hacer la memoria: $(tail -2 $X/disco.txt)"; return; fi
mcopy -o -i $X/pu0.img $X/PROGRAMA.BIN $X/PAQUETES.BIN $X/ACTUALIZ.BIN ::
# el disco de dentro, de otro: con su \HISPA\PAQUETES (otro Hispa) y un Windows
dd if=/dev/zero of=$X/pc0.img bs=1M count=16 status=none; mkfs.fat -F 16 -n AJENO $X/pc0.img > /dev/null
mmd -i $X/pc0.img ::HISPA ::HISPA/PAQUETES ::WINDOWS
echo "de otro" > $X/otro.txt; mcopy -i $X/pc0.img $X/otro.txt ::HISPA/PAQUETES/OTRO.TXT; mcopy -i $X/pc0.img $X/otro.txt ::WINDOWS/WIN.INI
cp $X/pu0.img $X/pu.img; cp $X/pc0.img $X/pc.img
G=$X/c
# B1. en texto: PAQUETES no instala nada ni mira C:
SOLO_LECTURA=1 ESCRIBE=1 DISCO=$X/pc.img MODULOS= MEMORIA=128 ARRANQUE="ordenes escritura=usb unidad=X registro" \
  QEMU_MAS="-device usb-ehci,id=u -drive id=mu,file=$X/pu.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "paquetes estado" ":pausa 2" "paquetes actualiza" ":pausa 2" salir apagar > $X/p1.sal 2>&1
tr -d '\r' < $X/p1.sal > $X/p1.txt
S=$X/p1.txt
mira "(ACER-PAQUETES) arrancado de la memoria (X:, la del sistema) con un disco de otro en C: (con su \\HISPA\\PAQUETES): PAQUETES dice que no está instalado en esta unidad, y no mira C:" \
  "^unidades: C: (disco 0, IDE, FAT16) X: (disco 1, USB, FAT16); la del sistema, X:" \
  "^paquetes: Hispa-Pentium no está instalado en esta unidad (falta .HISPA): PAQUETES es$"
if ! grep -aq "C:.HISPA" $S; then ok "(ACER-PAQUETES) y no nombra C:\\HISPA para nada"; else ko "(ACER-PAQUETES) PAQUETES nombra C:\\HISPA: $(grep -a "C:.HISPA" $S | head -2 | tr '\n' ' ')"; fi
# B2. las ventanas: «Actualizar» del menú Inicio (ACTUALIZ.BIN y PROGRAMA.BIN);
# el menú Inicio, en (30, 585); «Actualizar», en su columna de la derecha (300, 338)
CAPTURAS=$G SOLO_LECTURA=1 ESCRIBE=1 DISCO=$X/pc.img MODULOS= MEMORIA=128 ARRANQUE="escritorio escritura=usb unidad=X registro" \
  QEMU_MAS="-device usb-ehci,id=u -drive id=mu,file=$X/pu.img,format=raw,if=none -device usb-storage,bus=u.0,drive=mu" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 10" ":clic 30 585" ":pausa 2" ":clic 300 338" ":pausa 8" ":captura p2" ":pausa 1" > $X/p2.sal 2>&1
tr -d '\r' < $X/p2.sal > $X/p2.txt
S=$X/p2.txt
miracap "(ACER-PAQUETES) «Programas y actualizaciones» desde la memoria: dice lo que pasa de verdad, en la lista y abajo («Arrancado desde la memoria X: sin instalar...»), no «No se puede escribir en C:\\HISPA\\PAQUETES» ni «Todo está al día»" p2 \
  texto 10 170 30 195 "Arrancado desde la memoria X: sin instalar: los programas se ponen en el sistema instalado." \
  texto 40 535 110 560 "Arrancado desde la memoria X: sin instalar: los programas se ponen en el sistema instalado." \
  notexto 10 170 30 195 "Todo" notexto 0 535 800 560 "No se puede escribir en C:"
if cmp -s $X/pc0.img $X/pc.img; then ok "(ACER-PAQUETES) el disco de otro (C:) queda idéntico octeto a octeto, con PAQUETES y con las ventanas"
else ko "(ACER-PAQUETES) el disco de otro (C:) ha cambiado"; fi
if sano $X/pu.img && ! mdir -i $X/pu.img ::HISPA > /dev/null 2>&1; then ok "(ACER-PAQUETES) y en la memoria no se ha hecho ninguna carpeta \\HISPA (queda sana)"
else ko "(ACER-PAQUETES) la memoria no queda como estaba (¿\\HISPA?)"; fi
if ! grep -aq "excepción\|\*\*\*" $X/p1.txt $X/p2.txt; then ok "(ACER-PAQUETES) y el núcleo no se queja"; else ko "(ACER-PAQUETES) el núcleo se queja: $(grep -ah "excepción\|\*\*\*" $X/p1.txt $X/p2.txt | head -2 | tr '\n' ' ')"; fi
# B3. el sistema instalado, arrancado sin «escritura»
cp $X/pu0.img $X/q0.img && mmd -i $X/q0.img ::HISPA ::HISPA/PAQUETES; cp $X/q0.img $X/q.img
CAPTURAS=$G SOLO_LECTURA=1 ESCRIBE=1 DISCO=$X/q.img MODULOS= MEMORIA=128 ARRANQUE="escritorio registro" \
  $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 10" ":clic 30 585" ":pausa 2" ":clic 300 338" ":pausa 8" ":captura p3" ":pausa 1" > $X/p3.sal 2>&1
tr -d '\r' < $X/p3.sal > $X/p3.txt
S=$X/p3.txt
miracap "(ACER-PAQUETES) el sistema instalado (C:\\HISPA) arrancado sin «escritura»: «Hispa-Pentium está arrancado desde C: sin permiso para escribir: nada se puede instalar.»" p3 \
  texto 10 170 30 195 "Hispa-Pentium está arrancado desde C: sin permiso para escribir: nada se puede instalar." \
  texto 40 535 110 560 "Hispa-Pentium está arrancado desde C: sin permiso para escribir: nada se puede instalar."
if cmp -s $X/q0.img $X/q.img; then ok "(ACER-PAQUETES) y el disco queda idéntico octeto a octeto"; else ko "(ACER-PAQUETES) el disco de solo lectura ha cambiado"; fi
}
