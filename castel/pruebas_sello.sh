# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_sello.sh - la parte 83 (SOLO=sello) de pruebas.sh, que lee este
# archivo («.»): (0.8.29) el sello y «servicio» ya no van solo por la ruta, lo
# que un programa del sistema pide sin letra en las carpetas del sistema es
# del sistema, y las pegas de privilegio de la COMPROBACIÓN 0.8.28 de Claude 1;
# con los ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
#   1. (K-M2, U3) SELLO.BIN, un programa cualquiera (C:\OTRA, sin modo
#      administrador), lanza \HISPA\RED.BIN antes que el núcleo y \HISPA\WG.BIN
#      /SERVICIO (y, desde la 0.8.30, /ENCENDER) con un archivo suyo (D:\WG0.CNF: todo por el túnel). Antes:
#      esa copia de RED.BIN se apuntaba como el servicio (IOPL 3) y WG montaba
#      el túnel. Ahora: RED.BIN no se apunta (acaba con 1), WG /SERVICIO no se
#      lanza (acceso denegado) y el de verdad (IPCONFIG) arranca; y con el modo
#      administrador, WG /SERVICIO sí (lo que se enciende a mano).
#   2. (cambio (3), S1-S3, X1, L1) con la unidad de trabajo en una memoria USB
#      (D:) que lleva \HISPA\PANEL.INI, \MENU\PEGA.MNU y QUIEN.BIN de pega,
#      C:\OTRA\SELLO.BIN (cargado del sistema) lee \HISPA\PANEL.INI y \MENU del
#      sistema y lanza «QUIEN.BIN» del sistema (antes, los de la memoria); el
#      D:\SELLO.BIN de la memoria sigue leyendo lo suyo; y en ORDENES, TYPE
#      \HISPA\PANEL.INI y QUIEN siguen siendo los de D: (como en el DOS).
#   3. (pegas de privilegio) C:\OTRA\SELLO.BIN no puede cambiar
#      \OFICINA\PLUMA.HVP; y la unidad del sistema (una memoria de arranque X:)
#      que se quita no la sustituye otra memoria con un \ORDENES.BIN.

parte_sello() {
echo "== (0.8.29) Hispa-Pentium: el sello y los servicios por quién los lanza, las carpetas del sistema sin letra y las pegas de privilegio =="
local K=$P/sello S
rm -rf $K; mkdir -p $K/v $K/f
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $K/semilla.asm > /dev/null && nasm -f bin $K/semilla.asm -o $K/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
cat > $K/usello.cas <<'CAS'
módulo USello
    modelo usuario
    importar Llamadas, Textos32
    variable args: arreglo [128] de byte
    variable trozo: arreglo [200] de byte
    función dice(qué: puntero a byte, r: nat32)
        si es_error(r) entonces escribir("sello: ", qué, ": no (", texto_error(r), ")\n") sino escribir("sello: ", qué, ": SE PUEDE\n") fin
    fin
    función primera_línea(ruta: puntero a byte)
        variable m, n, i: nat32
        m := abrir(ruta)
        si es_error(m) entonces
            escribir("sello: ", ruta, ": no (", texto_error(m), ")\n")
            devolver
        fin
        n := leer(m, trozo, 199)
        cerrar(m)
        si es_error(n) entonces n := 0 fin
        i := 0
        mientras i < n y trozo[i] <> 13 y trozo[i] <> 10 hacer i := i + 1 fin
        trozo[i] := 0
        escribir("sello: ", ruta, " dice: ", trozo, "\n")
    fin
    función principal(): byte
        variable t, c: nat32
        argumentos(args, 128)
        si iguales(args, "lanza") entonces
            ; (sin acabarlo: si es el servicio, se queda; si no, acaba solo)
            t := lanzar("\\HISPA\\RED.BIN", "")
            dormir(300)
            c := acabada(t)
            si c = SIGUE entonces escribir("sello: el RED.BIN que he lanzado sigue en marcha (es el servicio de red)\n") sino escribir("sello: el RED.BIN que he lanzado acaba con ", c, "\n") fin
            dice("lanzar \\HISPA\\WG.BIN /SERVICIO D:\\WG0.CNF", lanzar_suelto("\\HISPA\\WG.BIN", "/SERVICIO D:\\WG0.CNF"))
            ; (0.8.30, U3 de Claude 1) y por el otro camino: «WG /ENCENDER archivo»
            ; (WG.BIN escribía WG.INI y se lanzaba a sí mismo con /SERVICIO)
            t := lanzar("\\HISPA\\WG.BIN", "/ENCENDER D:\\WG0.CNF")
            si es_error(t) entonces dice("lanzar \\HISPA\\WG.BIN /ENCENDER D:\\WG0.CNF", t) sino esperar(t) fin
            dormir(400)
        fin
        si iguales(args, "lee") entonces
            primera_línea("\\HISPA\\PANEL.INI")
            primera_línea("\\MENU\\PEGA.MNU")
            t := lanzar("QUIEN.BIN", "")
            si es_error(t) entonces dice("lanzar QUIEN.BIN", t) sino esperar(t) fin
        fin
        si iguales(args, "oficina") entonces
            t := crear("\\OFICINA\\PLUMA.HVP")
            dice("escribir \\OFICINA\\PLUMA.HVP", t)
            si no es_error(t) entonces cerrar(t) fin
        fin
        devolver 0
    fin
fin USello.
CAS
cat > $K/uquien.cas <<'CAS'
módulo UQuien
    modelo usuario
    importar Llamadas
    función principal(): byte
        escribir("quien: soy el QUIEN.BIN DE_DONDE\n")
        devolver 0
    fin
fin UQuien.
CAS
local hechos=1
python3 -I $AQUI/ccastel.py $K/usello.cas -o $K/usello.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $K/usello.asm -o $K/SELLO.BIN || hechos=0
for q in sistema:SIS memoria:MEM; do
  sed "s/DE_DONDE/del ${q%%:*}/" $K/uquien.cas > $K/uquien_${q##*:}.cas
  python3 -I $AQUI/ccastel.py $K/uquien_${q##*:}.cas -o $K/uquien_${q##*:}.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $K/uquien_${q##*:}.asm -o $K/QUIEN_${q##*:}.BIN || hechos=0
done
# el sistema instalado (FAT32, C:\HISPA con la red, SSH y WireGuard) y la memoria de pega (D:)
$AQUI/nucleo32/disco.sh $K/vivo.img 32 red ssh > $K/disco.txt 2>&1 || hechos=0
mcopy -n -i $K/vivo.img '::*.BIN' $K/v/ > /dev/null 2>&1 || hechos=0
printf '[hispa]\r\nusuario=Ana\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $K/HISPA.INI
printf 'ntp=hora.del-sistema.es\r\n' > $K/PANEL.INI
printf 'ntp=hora.de-la-memoria.es\r\n' > $K/f/PANEL.INI
printf 'nombre=Pega\r\nprograma=D:\\PEGA.BIN\r\n' > $K/f/PEGA.MNU
printf 'programa de la oficina\r\n' > $K/PLUMA.HVP
# WireGuard: lo que diría el atacante (todo, 0.0.0.0/0, por su túnel)
printf '[Interface]\r\nPrivateKey = yAnz5TF+lXXJte14tji3zlMNq+hd2rYUIgJBgB3fBmk=\r\nAddress = 10.66.0.2/32\r\n\r\n[Peer]\r\nPublicKey = xTIBA5rboUvnH4htodjb6e697QjLERt1NAB4mZqp8Dg=\r\nAllowedIPs = 0.0.0.0/0\r\nEndpoint = 10.0.2.2:51820\r\n' > $K/f/WG0.CNF
mkfs.fat -F 32 -s 1 -n HISPA -C $K/sis.img 65536 > /dev/null && mmd -i $K/sis.img ::HISPA ::OTRA ::OFICINA ::MENU \
  && mcopy -i $K/sis.img $K/v/ORDENES.BIN $K/v/RED.BIN $K/v/IPCONFIG.BIN $K/v/WG.BIN $K/v/SSHD.BIN $K/HISPA.INI $K/PANEL.INI ::HISPA/ \
  && mcopy -i $K/sis.img $K/QUIEN_SIS.BIN ::HISPA/QUIEN.BIN && mcopy -i $K/sis.img $K/SELLO.BIN ::OTRA/SELLO.BIN && mcopy -i $K/sis.img $K/PLUMA.HVP ::OFICINA/PLUMA.HVP || hechos=0
cp $K/v/NUCLEO.BIN $K/NUCLEO.BIN 2> /dev/null || cp $K/SEMILLA.BIN $K/NUCLEO.BIN
mcopy -i $K/sis.img $K/NUCLEO.BIN ::HISPA/NUCLEO.BIN || hechos=0
mkfs.fat -F 16 -n PEGA -C $K/usb.img 16384 > /dev/null && mmd -i $K/usb.img ::HISPA ::MENU && mcopy -i $K/usb.img $K/f/PANEL.INI ::HISPA/ \
  && mcopy -i $K/usb.img $K/f/PEGA.MNU ::MENU/ && mcopy -i $K/usb.img $K/f/WG0.CNF ::WG0.CNF && mcopy -i $K/usb.img $K/QUIEN_MEM.BIN ::QUIEN.BIN \
  && mcopy -i $K/usb.img $K/SELLO.BIN ::SELLO.BIN || hechos=0
if [ $hechos = 0 ]; then ko "no se han podido hacer los programas o los discos: $(tail -n 2 $K/disco.txt)"; return; fi
ok "SELLO.BIN, los dos QUIEN.BIN, el sistema instalado (C:\\HISPA con RED, WG y SSHD; C:\\OTRA\\SELLO.BIN) y la memoria de pega (D:)"
# 1 y 2, en modo texto (ORDENES), con la red
cp $K/sis.img $K/s1.img
ESCRIBE=1 SATA=$K/s1.img MEMORIA=64 MODULOS= ARRANQUE=ordenes QEMU_MAS="-nic user,model=e1000 -device usb-ehci,id=u -drive id=mu,file=$K/usb.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu" \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 3" "\\otra\\sello lanza" ":pausa 9" "ipconfig" ":pausa 8" \
  "d:" "c:\\otra\\sello lee" ":pausa 2" "sello lee" ":pausa 2" "type \\hispa\\panel.ini" "quien" ":pausa 1" "c:" "\\otra\\sello oficina" ":pausa 1" \
  "admin" ":pausa 1" "s" "\\hispa\\wg /servicio d:\\wg0.cnf" ":pausa 6" "admin no" > $K/t.sal 2>&1
tr -d '\r' < $K/t.sal > $K/t.txt
S=$K/t.txt
mira "(K-M2) un programa cualquiera que lanza \\HISPA\\RED.BIN antes que el núcleo: esa copia no es el servicio de red (no se apunta, sin IOPL 3: acaba sola con 1; antes se apuntaba y había que acabarla)" \
  "^sello: el RED.BIN que he lanzado acaba con 1$"
mira "(U3) ni «\\HISPA\\WG.BIN /SERVICIO D:\\WG0.CNF» (el túnel de su archivo, con todo el tráfico): acceso denegado, y el núcleo lo apunta (antes se lanzaba con su sello de servicio y montaba el túnel)" \
  "^sello: lanzar .*WG0.CNF: no (acceso denegado" "permisos: acceso denegado a poner en marcha el servicio .*WG.BIN /SERVICIO D:.WG0.CNF (lo pide SELLO.BIN)"
mira "(0.8.30, U3 de Claude 1) ni «\\HISPA\\WG.BIN /ENCENDER D:\\WG0.CNF» lanzado por un programa cualquiera: WG se niega (antes escribía WG.INI y se lanzaba a sí mismo con /SERVICIO: el túnel)" \
  "^Eso solo lo puede hacer un administrador, en el modo administrador.$"
if ! grep -q "WireGuard en marcha" <(sed -n '1,/^C:.>ipconfig/p' $S); then ok "(U3) y no hay túnel: WG no ha llegado a ponerlo (ni por /SERVICIO ni por /ENCENDER)"
else ko "(U3) WG.BIN lanzado por un programa cualquiera ha montado el túnel"; fi
mira "el servicio de red de verdad arranca después (lo pone el núcleo: IPCONFIG)" "^red: Hispa-Pentium 0.8: el servicio de red (RED.BIN)$" "^  Dirección IP  . . . . : 10.0.2.15$"
mira "(cambio (3), S3, X1, L1) con la unidad de trabajo en la memoria, un programa cargado del sistema (C:\\OTRA\\SELLO.BIN) lee \\HISPA\\PANEL.INI y \\MENU del sistema y lanza el QUIEN.BIN del sistema (antes, los de la memoria)" \
  "^sello: .HISPA.PANEL.INI dice: ntp=hora.del-sistema.es$" "^sello: .MENU.PEGA.MNU: no (" "^quien: soy el QUIEN.BIN del sistema$"
mira "el D:\\SELLO.BIN de la memoria (un programa portátil) sigue leyendo lo suyo; y en ORDENES, TYPE \\HISPA\\PANEL.INI y QUIEN siguen siendo los de D: (como en el DOS)" \
  "^sello: .HISPA.PANEL.INI dice: ntp=hora.de-la-memoria.es$" "^sello: .MENU.PEGA.MNU dice: nombre=Pega$" "^ntp=hora.de-la-memoria.es$" "^quien: soy el QUIEN.BIN del memoria$"
if [ "$(grep -c '^quien: soy el QUIEN.BIN del memoria$' $S)" = 2 ] && [ "$(grep -c '^quien: soy el QUIEN.BIN del sistema$' $S)" = 1 ]; then ok "QUIEN: el del sistema solo para C:\\OTRA\\SELLO.BIN; el de la memoria para D:\\SELLO.BIN y para ORDENES"
else ko "QUIEN no sale como tiene que salir: $(grep '^quien:' $S | tr '\n' '|')"; fi
mira "(pega de la COMPROBACIÓN 0.8.28) un programa cualquiera no cambia \\OFICINA\\PLUMA.HVP (antes, sí: lo corría el siguiente que abriera un .PLU)" \
  "^sello: escribir .OFICINA.PLUMA.HVP: no (acceso denegado" "permisos: acceso denegado a .OFICINA.PLUMA.HVP para escribir (SELLO.BIN)"
mira "con el modo administrador, WG /SERVICIO sí se pone en marcha a mano (y pone el túnel)" \
  "^permisos: modo administrador para ORDENES.BIN" "^wg: Hispa-Pentium: WireGuard en marcha (10.66.0.2"
if ! grep -q "RED.BIN no deja poner la interfaz del túnel" $S; then ok "y RED.BIN le deja poner la interfaz del túnel (es el servicio, lanzado por el administrador)"
else ko "WG en modo administrador no ha podido poner el túnel"; fi
if saca $K/s1.img OFICINA/PLUMA.HVP $K/p.hvp && cmp -s $K/p.hvp $K/PLUMA.HVP; then ok "y en el disco, desde fuera: C:\\OFICINA\\PLUMA.HVP intacto"
else ko "C:\\OFICINA\\PLUMA.HVP ha cambiado"; fi
# 3. la memoria del sistema (X:) se quita a lo bruto y llega otra con un \ORDENES.BIN
[ -f $P/d16.img ] || $AQUI/nucleo32/disco.sh $P/d16.img 16 > $P/disco16.txt 2>&1
cp $P/d16.img $K/x.img
mkfs.fat -F 16 -n OTRA -C $K/o.img 16384 > /dev/null && mcopy -i $K/o.img $K/v/ORDENES.BIN ::ORDENES.BIN || { ko "no se hace la otra memoria"; return; }
MODULOS= ARRANQUE="unidad=X" QEMU_MAS="-device usb-ehci,id=u -drive id=mu,file=$K/x.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu,id=memx" \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN disco ":monitor device_del memx" ":pausa 3" \
  ":monitor drive_add 0 if=none,id=mo,file=$K/o.img,format=raw,snapshot=on" ":monitor device_add usb-storage,bus=u.0,drive=mo,id=memo" ":pausa 4" disco apagar > $K/x.sal 2>&1
tr -d '\r' < $K/x.sal > $K/x.txt
S=$K/x.txt
mira "al arrancar, la memoria X: es la del sistema" "^unidades: X: (disco 0, USB, FAT16); la del sistema, X:$"
if [ "$(grep -c 'la del sistema, X:$' $S)" = 1 ] && grep -q "^unidades: .* ninguna$" $S; then
  ok "(pega de la COMPROBACIÓN 0.8.28) quitada la del sistema, otra memoria con un \\ORDENES.BIN no pasa a serlo (su firma, el número de serie del volumen, no es la de la del sistema)"
else ko "otra memoria ha pasado a ser la del sistema: $(grep '^unidades:' $S | tr '\n' '|')"; fi
if ! cat $K/t.txt $K/x.txt | grep -q "excepción\|\*\*\*"; then ok "en esos arranques, ni una excepción ni una queja del núcleo"
else ko "el núcleo se ha quejado: $(cat $K/t.txt $K/x.txt | grep -m3 'excepción\|\*\*\*' | tr '\n' '|')"; fi
}
