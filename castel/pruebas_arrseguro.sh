# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_arrseguro.sh - la parte 85 (SOLO=arrseguro) de pruebas.sh, que lee
# este archivo («.»): (ARRANQUE-SEGURO) el driver que tumba el arranque se
# desactiva solo (nucleo32/arrseguro.cas; idea de LiberNT 660491d4, sin
# código). Con los ayudantes de pruebas.sh (ok, ko, mira, saca) y sus
# carpetas ($AQUI, $P, $G).
#
#   1. Un disco FAT16 con RED.BIN (sin instalar: el estado va en la raíz,
#      \ARRANQUE.EST) y una tarjeta e1000: «pruebacuelga=RED.BIN» es el
#      driver de prueba que tumba el arranque (el núcleo se queda colgado,
#      con las interrupciones cerradas, al cargar RED.BIN).
#        a) cuelga: ARRANQUE.EST dice «estado=empezando RED.BIN»;
#        b) un arranque normal llega al escritorio y pone la cuenta a cero
#           («escritorio OK», sin sospechoso);
#        c) y d) cuelga dos veces seguidas (la segunda, «van 1»);
#        e) el tercero lo salta, llega al escritorio y avisa (con el botón
#           «Volver a activarlo», que se pulsa);
#        f) arreglado (sin «pruebacuelga»), RED.BIN vuelve a cargarse y el
#           arranque normal escribe el estado solo 2 veces («empezando» y
#           «escritorio OK»).
#   2. DISPOSIT /ARRANQUE y DISPOSIT /REACTIVAR (la llamada 265) con un
#      ARRANQUE.EST escrito a mano: sin el modo administrador, no; con él, sí.
#   3. El corte de corriente a medias: solo ARRANQUE.NUE (se borró
#      ARRANQUE.EST y no llegó a cambiar de nombre) se lee; un ARRANQUE.EST
#      de basura no impide arrancar.
#   4. El disco de solo lectura: sin efecto (se dice), lo desactivado se
#      respeta y la imagen no cambia.
#   5. «minimo» (la entrada a prueba de fallos de GRUB): ni ACPI.BIN ni
#      RED.BIN, y el escritorio arranca.

parte_arrseguro() {
echo "== (ARRANQUE-SEGURO) Hispa-Pentium: el driver que tumba el arranque se desactiva solo =="
local K=$P/arrseguro S G=$P/arrseguro/graf
rm -rf $K; mkdir -p $K $G
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $K/semilla.asm > /dev/null && nasm -f bin $K/semilla.asm -o $K/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/udisposi.cas -o $K/udisposi.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $K/udisposi.asm -o $K/DISPOSIT.BIN || { ko "udisposi.cas no compila"; return; }
$AQUI/nucleo32/disco.sh $K/d.img 16 red > $K/disco.txt 2>&1 || { ko "disco.sh no hace el disco: $(tail -n 2 $K/disco.txt)"; return; }
mcopy -i $K/d.img $K/DISPOSIT.BIN ::DISPOSIT.BIN || { ko "no se copia DISPOSIT.BIN"; return; }
cp $K/d.img $K/limpio.img
ok "SEMILLA.BIN, DISPOSIT.BIN y el disco (FAT16, RED.BIN en la raíz)"
local NIC="-nic user,model=e1000"
est() { saca $K/d.img ARRANQUE.EST $K/est.txt; tr -d '\r' < $K/est.txt 2> /dev/null; }
cuelga() {   # el arranque $1 con el driver de prueba que cuelga RED.BIN
  ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio pruebacuelga=RED.BIN" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" \
    $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 60 1 se cuelga al cargarse" ":pausa 2" > $K/$1.sal 2>&1
  tr -d '\r' < $K/$1.sal > $K/$1.txt
}
normal() {   # el arranque $1, normal, hasta «escritorio OK»; $2...: más órdenes
  local n=$1; shift
  ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" CAPTURAS=$G \
    $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":pausa 1" "$@" > $K/$n.sal 2>&1
  tr -d '\r' < $K/$n.sal > $K/$n.txt
}
# ---- 1 a) cuelga
cuelga a
S=$K/a.txt
mira "1 a) el driver de prueba cuelga el arranque al cargar RED.BIN (antes, «empezando», al disco)" \
  "^arranque seguro: (prueba, «pruebacuelga») RED.BIN se cuelga al cargarse"
if ! grep -q "^escritorio: en marcha" $S; then ok "1 a) y no llega al escritorio"; else ko "1 a) ha llegado al escritorio con RED.BIN colgado"; fi
if est | grep -qx "estado=empezando RED.BIN"; then ok "1 a) ARRANQUE.EST (en la raíz, sin instalar): «estado=empezando RED.BIN», escrito antes de colgarse"
else ko "1 a) ARRANQUE.EST no dice «estado=empezando RED.BIN»: $(est | tr '\n' '|')"; fi
if ! saca $K/d.img ARRANQUE.NUE $K/nue.txt; then ok "1 a) y no queda ARRANQUE.NUE (el temporal ya ha cambiado de nombre)"; else ko "1 a) queda ARRANQUE.NUE"; fi
fsck.fat -n $K/d.img > $K/fsck.txt 2>&1 && ok "1 a) el disco, sano (fsck.fat) aunque se haya colgado" || ko "1 a) fsck.fat: $(tail -n 3 $K/fsck.txt | tr '\n' '|')"
# ---- 1 b) normal: la cuenta, a cero
normal b
S=$K/b.txt
mira "1 b) el arranque siguiente (normal) ve el fallo (1) y llega al escritorio: «escritorio OK»" \
  "^arranque seguro: el arranque anterior no llegó al escritorio: se quedó cargando RED.BIN (van 1 seguidos)" "^escritorio: en marcha" "^arranque seguro: escritorio OK (en .ARRANQUE.EST"
if est | grep -qx "estado=escritorio OK" && ! est | grep -q "sospechoso\|veces\|desactivado"; then ok "1 b) el contador se pone a cero al llegar al escritorio (ARRANQUE.EST: «estado=escritorio OK», sin sospechoso ni veces)"
else ko "1 b) ARRANQUE.EST después de llegar al escritorio: $(est | tr '\n' '|')"; fi
if ! grep -q "no se pone en marcha" $S; then ok "1 b) y no se salta nada"; else ko "1 b) se ha saltado algo: $(grep 'no se pone en marcha' $S | head -2)"; fi
# ---- 1 c) y d) dos veces seguidas
cuelga c
cuelga d
S=$K/c.txt
mira "1 c) cuelga otra vez (tras el arranque bueno no cuenta lo de antes)" "^arranque seguro: el arranque anterior llegó al escritorio" "^arranque seguro: (prueba, «pruebacuelga») RED.BIN se cuelga"
S=$K/d.txt
mira "1 d) y otra: el segundo seguido" "^arranque seguro: el arranque anterior no llegó al escritorio: se quedó cargando RED.BIN (van 1 seguidos)" "^arranque seguro: (prueba, «pruebacuelga») RED.BIN se cuelga"
if est | grep -qx "sospechoso=RED.BIN" && est | grep -qx "veces=1"; then ok "1 d) ARRANQUE.EST lleva la cuenta: «sospechoso=RED.BIN», «veces=1»"
else ko "1 d) ARRANQUE.EST: $(est | tr '\n' '|')"; fi
# ---- 1 e) el tercero: lo salta, llega y avisa; «Volver a activarlo»
ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio pruebacuelga=RED.BIN" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" CAPTURAS=$G \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":hasta 20 1 (arranque seguro)" ":pausa 2" ":captura arrseguro_aviso" \
  ":busca V 0 0 800 600 negrita Volver a activarlo" ":clic @V" ":pausa 3" ":captura arrseguro_reactivado" > $K/e.sal 2>&1
tr -d '\r' < $K/e.sal > $K/e.txt
S=$K/e.txt
mira "1 e) el tercer arranque: lo desactiva (dos seguidos sin llegar), no lo carga, llega al escritorio y avisa" \
  "^arranque seguro: el arranque anterior no llegó al escritorio: se quedó cargando RED.BIN (van 2 seguidos)" \
  "^arranque seguro: RED.BIN SE DESACTIVA" "^arranque seguro: RED.BIN no se pone en marcha: está desactivado por un fallo de arranque" \
  "^escritorio: en marcha" "escritorio: aviso: RED.BIN (la red) se ha desactivado: (arranque seguro)" "^arranque seguro: escritorio OK"
if ! grep -q "se cuelga al cargarse" $S; then ok "1 e) (con «pruebacuelga» aún puesto: no ha llegado a cargarlo)"; else ko "1 e) ha cargado RED.BIN otra vez"; fi
miracap "1 e) el aviso en el escritorio, en español: qué se ha desactivado, por qué y el botón" arrseguro_aviso \
  texto 0 0 800 600 "el equipo no llegó a arrancar dos veces seguidas" negrita 0 0 800 600 "Aceptar" negrita 0 0 800 600 "Volver a activarlo"
mira "1 e) «Volver a activarlo»: activado otra vez para el próximo arranque" "^arranque seguro: RED.BIN, activado otra vez: se pondrá en marcha en el próximo arranque" \
  "escritorio: aviso: Activado otra vez"
if ! est | grep -q "desactivado="; then ok "1 e) y ARRANQUE.EST ya no lo lleva desactivado"; else ko "1 e) ARRANQUE.EST: $(est | tr '\n' '|')"; fi
mirabuscas "1 e) el botón «Volver a activarlo»"
# ---- 1 f) arreglado: se carga otra vez; solo dos escrituras
normal f
S=$K/f.txt
mira "1 f) con el driver arreglado (sin «pruebacuelga»), RED.BIN se pone en marcha otra vez" \
  "^arranque seguro: el arranque anterior llegó al escritorio" "^arranque seguro: escritorio OK (en .ARRANQUE.EST; 2 veces escrito en este arranque)"
if ! grep -q "no se pone en marcha\|SE DESACTIVA" $S; then ok "1 f) un arranque normal no salta nada y escribe el estado solo 2 veces («empezando=RED.BIN» y «escritorio OK»)"
else ko "1 f) se ha saltado algo: $(grep 'no se pone en marcha\|SE DESACTIVA' $S | head -2)"; fi
if grep -q "^red: \|servicio de red" $S && ! grep -q "sin el servicio de red\|RED.BIN no" $S; then ok "1 f) (el servicio de red, en marcha)"; else ko "1 f) no se ve el servicio de red: $(grep -i 'red' $S | head -3 | tr '\n' '|')"; fi
# ---- 2. DISPOSIT /ARRANQUE y /REACTIVAR
cp $K/limpio.img $K/d.img
printf '; hecho a mano\r\nestado=escritorio OK\r\ndesactivado=BT.BIN\r\ndesactivado=sonido.bin\r\ndesactivado=NOEXISTE.BIN\r\n' > $K/hecho.est
mcopy -o -i $K/d.img $K/hecho.est ::ARRANQUE.EST
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" \
  "disposit /reactivar sonido.bin" ":pausa 2" "n" ":pausa 2" "disposit /reactivar bt.bin" ":pausa 2" "s" ":pausa 2" "disposit /reactivar hola.bin" ":pausa 2" "s" ":pausa 2" \
  "disposit /arranque" ":pausa 2" salir apagar > $K/g.sal 2>&1
tr -d '\r' < $K/g.sal > $K/g.txt
S=$K/g.txt
mira "2. DISPOSIT /ARRANQUE: lo desactivado (de un ARRANQUE.EST escrito a mano; lo que no es un driver vigilado, fuera)" \
  "^arranque seguro: desactivados por un fallo de arranque: BT.BIN, SONIDO.BIN$" "^Desactivados por un fallo de arranque: BT.BIN, SONIDO.BIN$" "^El estado se guarda en .ARRANQUE.EST.$"
mira "2. DISPOSIT /REACTIVAR: sin el modo administrador, no; con él, sí; lo que no está desactivado, se dice" \
  "^Para volver a activar un driver hace falta el modo administrador.$" "^BT.BIN: activado otra vez; se pondrá en marcha en el próximo arranque.$" \
  "^HOLA.BIN no está desactivado por un fallo de arranque.$" "^Desactivados por un fallo de arranque: SONIDO.BIN$"
if est | grep -qx "desactivado=SONIDO.BIN" && ! est | grep -q "BT.BIN"; then ok "2. ARRANQUE.EST: SONIDO.BIN sigue desactivado y BT.BIN ya no"
else ko "2. ARRANQUE.EST: $(est | tr '\n' '|')"; fi
# ---- 3. a medias: solo ARRANQUE.NUE; ARRANQUE.EST de basura
cp $K/limpio.img $K/d.img
printf 'estado=empezando RED.BIN\r\nsospechoso=RED.BIN\r\nveces=1\r\n' > $K/nue.est
mcopy -o -i $K/d.img $K/nue.est ::ARRANQUE.NUE
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/h.sal 2>&1
tr -d '\r' < $K/h.sal > $K/h.txt
S=$K/h.txt
mira "3. la corriente se fue entre borrar ARRANQUE.EST y cambiar de nombre ARRANQUE.NUE: se lee ARRANQUE.NUE (y cuenta)" \
  "^arranque seguro: RED.BIN SE DESACTIVA" "^Desactivados por un fallo de arranque: RED.BIN$"
if est | grep -qx "desactivado=RED.BIN" && ! saca $K/d.img ARRANQUE.NUE $K/nue2.txt; then ok "3. y queda un ARRANQUE.EST entero (sin ARRANQUE.NUE)"; else ko "3. ARRANQUE.EST: $(est | tr '\n' '|')"; fi
cp $K/limpio.img $K/d.img
head -c 900 /dev/urandom > $K/basura.est
printf '\r\nestado=empezando \377\376\r\nveces=99999999999\r\ndesactivado=\r\n' >> $K/basura.est
mcopy -o -i $K/d.img $K/basura.est ::ARRANQUE.EST
ESCRIBE=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/i.sal 2>&1
tr -d '\r' < $K/i.sal > $K/i.txt
S=$K/i.txt
mira "3. un ARRANQUE.EST de basura no impide arrancar (lo que no se entiende, fuera)" "^Ningún driver desactivado por un fallo de arranque.$" "^Hasta luego.$"
# ---- 4. solo lectura
cp $K/limpio.img $K/d.img
printf 'estado=empezando RED.BIN\r\nsospechoso=RED.BIN\r\nveces=1\r\ndesactivado=BT.BIN\r\n' > $K/sl.est
mcopy -o -i $K/d.img $K/sl.est ::ARRANQUE.EST
local antes; antes=$(md5sum < $K/d.img)
SOLO_LECTURA=1 DISCO=$K/d.img ARRANQUE=ordenes MODULOS= $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":pausa 2" "disposit /arranque" ":pausa 2" salir apagar > $K/j.sal 2>&1
tr -d '\r' < $K/j.sal > $K/j.txt
S=$K/j.txt
mira "4. con el disco de solo lectura: sin efecto (no se lleva la cuenta: no desactiva RED.BIN), se dice en ARRANQUE.TXT y lo ya desactivado se respeta" \
  "^arranque seguro: la unidad del sistema (C:) es de solo lectura" "^Desactivados por un fallo de arranque: BT.BIN$" "^(La unidad del sistema es de solo lectura: no se lleva la cuenta de los arranques.)$"
if ! grep -q "RED.BIN SE DESACTIVA" $S && [ "$(md5sum < $K/d.img)" = "$antes" ]; then ok "4. y el disco no cambia (ni ARRANQUE.EST ni nada)"; else ko "4. ha desactivado o ha escrito en un disco de solo lectura"; fi
# ---- 5. minimo
cp $K/limpio.img $K/d.img
ESCRIBE=1 DISCO=$K/d.img ARRANQUE="escritorio minimo" MEMORIA=64 MODULOS= QEMU_MAS="$NIC" \
  $AQUI/nucleo32/probar.sh $K/SEMILLA.BIN ":hasta 90 1 arranque seguro: escritorio OK" ":pausa 1" > $K/k.sal 2>&1
tr -d '\r' < $K/k.sal > $K/k.txt
S=$K/k.txt
mira "5. «minimo» (a prueba de fallos): ni ACPI.BIN ni RED.BIN, y el escritorio arranca" \
  "^arranque seguro: ARRANQUE MINIMO" "^arranque seguro: ACPI.BIN no se pone en marcha (el arranque mínimo)" "^arranque seguro: RED.BIN no se pone en marcha (el arranque mínimo)" \
  "^escritorio: en marcha" "^arranque seguro: escritorio OK"
if ! cat $K/b.txt $K/e.txt $K/f.txt $K/g.txt $K/h.txt $K/i.txt $K/j.txt $K/k.txt | grep -q "excepción\|\*\*\*"; then ok "en esos arranques, ni una excepción ni una queja del núcleo"
else ko "el núcleo se ha quejado: $(cat $K/*.txt | grep -m3 'excepción\|\*\*\*' | tr '\n' '|')"; fi
}
