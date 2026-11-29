# Las partes de la prueba que llegan con la versión 0.16: los arreglos de la
# segunda vuelta de la auditoría (29-11-2026). Cada comprobación dice el
# hallazgo («N1»...). Las carga prueba.sh, que tiene las funciones.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.

# ---- N1 (y el 3 de la vuelta 1): «.» y «..» tampoco como nombre NUEVO ----
p_auditoria2_nombres() {
echo "== Hispa-8086: auditoría 2, N1: RENOMBRAR a «.» o «..» no vale =="
cp $IMG/hispa8086-360.img $T/a.img
arranca $T/a.img 486
escribe "limpiar"; escribe "creardir docs"; escribe "copiar hola.com docs"; sleep 2
escribe "renombrar docs .."; escribe "renombrar hola.com ."; escribe "dir docs"
pantalla n1
renglon n1 "No se puede: acceso denegado." "N1: RENOMBRAR a «..» y a «.», negados: " 2
esta n1 "HOLA.COM" "N1: tras «RENOMBRAR DOCS ..» DOCS sigue y se ve lo de dentro: "
apaga
if mdir -i $T/a.img ::DOCS/HOLA.COM > /dev/null 2>&1 && mdir -i $T/a.img ::HOLA.COM > /dev/null 2>&1 && fsck.fat -n $T/a.img > $T/fsck.txt 2>&1; then
  ok "N1: desde fuera, DOCS\\HOLA.COM y HOLA.COM con su nombre, y fsck.fat sin errores"; else ko "N1: un nombre se ha cambiado a «.» o «..», o la FAT está mal"; mdir -i $T/a.img ::; cat $T/fsck.txt; fi
}

# ---- N2: INSTALAR «encima» de otro sistema: lo dice y pregunta; y guarda el
# AUTOEXEC.BAT y el CONFIG.SYS de C: en .BAK (hace falta antes «instalar») ----
p_auditoria2_instalar() {
echo "== Hispa-8086: auditoría 2, N2: INSTALAR encima de un MS-DOS avisa, y guarda su AUTOEXEC.BAT y su CONFIG.SYS =="
[ -f $T/hd_instalado.img ] || { ko "hace falta antes la parte instalar"; return; }
cp $IMG_REAL/hispa8086-360.img $T/a.img
cp $T/hd_instalado.img $T/hd.img
local H="$T/hd.img@@32256"
printf 'REM el AUTOEXEC.BAT de MS-DOS\r\n' > $T/AUTO.MSD; printf 'FILES=30\r\n' > $T/CONF.MSD; printf 'io' > $T/IO.SYS
mcopy -o -i "$H" $T/AUTO.MSD ::AUTOEXEC.BAT && mcopy -o -i "$H" $T/CONF.MSD ::CONFIG.SYS && mcopy -o -i "$H" $T/IO.SYS ::IO.SYS \
  && mattrib -i "$H" +h +s ::IO.SYS || ko "N2: no se ha podido preparar el MS-DOS de mentira en C:"
mdel -i "$H" ::AUTOEXEC.BAK ::CONFIG.BAK 2> /dev/null
arranca $T/a.img 486 $T/hd.img
# «N» (encima) y otra tecla: no se toca nada
escribe "limpiar"; escribe "instalar"; sleep 2; tecla n; sleep 1
pantalla w0
esta w0 "C: arranca ya otro sistema (MS-DOS, FreeDOS...)." "N2: con un IO.SYS en C:, avisa de que ese sistema dejará de arrancar: "
tecla x; sleep 1
pantalla w1
esta w1 "No se ha tocado nada." "N2: y con otra tecla, lo deja: "
# «N» y «S»: encima, con las copias de seguridad
escribe "limpiar"; escribe "instalar"; sleep 2; tecla n; sleep 1; tecla s
if espera w2 "¿Instalar también la Oficina (Pluma y Cuentas)? (S/N)" 150; then ok "N2: con «S», instala encima"; else ko "N2: INSTALAR encima no llega a la Oficina"; fi
tecla n; sleep 1; tecla n; sleep 1; tecla n
espera w3 "Hispa-8086 está instalado en el disco duro." 30 > /dev/null
apaga
if cmp -s <(mtype -i "$H" ::AUTOEXEC.BAK) $T/AUTO.MSD && cmp -s <(mtype -i "$H" ::CONFIG.BAK) $T/CONF.MSD && mdir -a -i "$H" ::IO.SYS > /dev/null 2>&1; then
  ok "N2: desde fuera, AUTOEXEC.BAK y CONFIG.BAK son los de antes, octeto a octeto, e IO.SYS sigue"
else ko "N2: las copias de seguridad no están como deben"; mdir -a -i "$H" :: 2> /dev/null | head -20; fi
if mtype -i "$H" ::CONFIG.SYS 2> /dev/null | grep -q 'FILES=30'; then ko "0.17: el CONFIG.SYS del MS-DOS sigue en C: (Hispa-8086 leería sus DEVICE=)"; else ok "0.17: el CONFIG.SYS del MS-DOS ya no está en C: (solo en CONFIG.BAK)"; fi
}

# ---- N8: DEVICE= con dos cabeceras, la segunda sin instalar: la memoria de
# la primera se queda (antes se daba a los programas) ----
p_auditoria2_device() {
echo "== Hispa-8086: auditoría 2, N8: DEVICE= con dos cabeceras, la segunda sin instalar =="
cp $IMG/hispa8086-1440.img $T/a.img
printf 'DEVICE=\\DOSCAB.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/a.img $T/CONFIG.SYS build/DOSCAB.SYS build/PILA.COM ::
arranca $T/a.img 486
pantalla d0
esta d0 "CONFIG.SYS: el controlador no se ha instalado: " "N8: la segunda cabecera no se instala, y se dice: "
escribe "limpiar"; escribe "eco hola > doscab1"; sleep 2; escribe "eco sigue"
pantalla d1
esta d1 "DOSCAB1: me han escrito" "N8: la primera sigue viva (su memoria no se ha dado a COMMAND.COM): "
esta d1 "sigue" "N8: y el sistema sigue: "
# N11 (y el 21): el controlador, sobre la pila del núcleo, no sobre la del programa
mcopy -o -i $T/a.img build/PILA.COM :: 2> /dev/null
escribe "limpiar"; escribe "pila"; sleep 2
pantalla d2
esta d2 "PILA: la marca, intacta" "N11: un controlador que gasta 300 octetos de pila no pisa la de un programa con 160: "
apaga
}

# ---- R1 (lo bajo de la vuelta 1): con un archivo abierto, ni borrarlo (41h)
# ni renombrarlo (56h): error 32 (al cerrarlo, su ficha escribía en la entrada
# que hubiera ocupado su hueco: archivos cruzados) ----
p_auditoria2_abierto() {
echo "== Hispa-8086: auditoría 2, R1: un archivo abierto no se borra ni se renombra =="
cp $IMG/hispa8086-360.img $T/a.img
printf 'el de antes\r\n' > $T/X.TXT
mcopy -o -i $T/a.img $T/X.TXT build/ABIERTO.COM ::
arranca $T/a.img 486
escribe "limpiar"; escribe "abierto"; sleep 2
pantalla r1
esta r1 "ABIERTO: 41h=32 56h=32; cerrado, 41h=00" "R1: abierto, 41h y 56h dan el error 32; cerrado, se borra: "
apaga
if ! mdir -i $T/a.img ::X.TXT > /dev/null 2>&1 && ! mdir -i $T/a.img ::Y.TXT > /dev/null 2>&1 && fsck.fat -n $T/a.img > $T/fsck.txt 2>&1; then
  ok "R1: desde fuera, ni X.TXT ni Y.TXT, y fsck.fat sin errores"; else ko "R1: el disco no ha quedado bien"; mdir -i $T/a.img ::; cat $T/fsck.txt; fi
}

# ---- N10: TECLADO ESPAÑOL (o cualquier palabra con E) no quita el español;
# solo EE.UU. / EEUU. N7: EDITAR con un nombre de más de 82 letras ----
p_auditoria2_ordenes() {
echo "== Hispa-8086: auditoría 2, N10 (TECLADO) y N7 (EDITAR con un nombre larguísimo) =="
cp $IMG_REAL/hispa8086-360.img $T/a.img
arranca $T/a.img 486
escribe "limpiar"; escribe "teclado español"; sleep 1; tecla_ene
pantalla k1
renglon k1 "ñ;" "N10: tras «TECLADO ESPAÑOL», la ñ y el «;» siguen en su sitio (el español): "
escribe "limpiar"; escribe "teclado ee.uu."; sleep 1; tecla_ene
pantalla k2
renglon k2 'A:\>eco ;<' "N10: y «TECLADO EE.UU.» sí lo quita: "
escribe "limpiar"; escribe "editar $(printf 'A%.0s' $(seq 1 110)).TXT"; sleep 2; tecla esc; sleep 1; tecla s 2> /dev/null; sleep 1; escribe "eco sigue vivo"
pantalla k3
esta k3 "sigue vivo" "N7: EDITAR con un nombre de 110 letras no se estropea, y el sistema sigue: "
apaga
}

# ---- (0.17) CONFIG86.BIN, lo que lee CONFIG.SYS, aparte del núcleo: sin él,
# el disquete arranca igual (sin leer CONFIG.SYS) y lo dice ----
p_cfg86() {
echo "== Hispa-8086: CONFIG86.BIN aparte; sin él, se arranca sin CONFIG.SYS y se dice =="
cp $IMG/hispa8086-360.img $T/a.img
printf 'FILES=20\r\nDEVICE=\\SALUDO.SYS\r\n' > $T/CONFIG.SYS
mcopy -o -i $T/a.img $T/CONFIG.SYS build/SALUDO.SYS ::
mdel -i $T/a.img ::CONFIG86.BIN
arranca $T/a.img 486
pantalla g1
esta g1 "Sin CONFIG86.BIN: no se lee CONFIG.SYS." "sin CONFIG86.BIN, lo dice: "
esta g1 "A:\\>" "y arranca igual, hasta el indicador: "
escribe "limpiar"; escribe "mostrar saludo"; escribe "eco sigue"
pantalla g2
noesta g2 "SALUDO" ""
esta g2 "sigue" "sin CONFIG.SYS (SALUDO no se ha cargado), el sistema va: "
apaga
}

# ---- N4: un subdirectorio cuyo primer grupo no vale (un disco estropeado):
# al crecer, no se enlaza nada en FAT[0] (el descriptor del disco) ----
p_auditoria2_dirmalo() {
echo "== Hispa-8086: auditoría 2, N4: un directorio con un grupo que no vale no estropea FAT[0] =="
cp $IMG/hispa8086-360.img $T/a.img
mmd -i $T/a.img ::MALO && python3 prueba/fat12.py $T/a.img primero MALO 1 > /dev/null || ko "N4: no se ha podido estropear MALO"
local f0; f0=$(dd if=$T/a.img bs=1 skip=512 count=3 2> /dev/null | od -An -tx1 | tr -d ' ')
arranca $T/a.img 486
escribe "limpiar"; escribe "eco hola > malo\\a.txt"; sleep 2; escribe "eco sigue"
pantalla m1
esta m1 "sigue" "N4: el sistema sigue: "
apaga
local f1; f1=$(dd if=$T/a.img bs=1 skip=512 count=3 2> /dev/null | od -An -tx1 | tr -d ' ')
if [ "$f0" = "$f1" ]; then ok "N4: FAT[0] (el descriptor del disco) sigue igual: $f1"; else ko "N4: FAT[0] ha cambiado: $f0 -> $f1"; fi
}

# ---- N5: 3Ch sin fichas libres: error 4 SIN haber vaciado el archivo ----
p_auditoria2_fichas() {
echo "== Hispa-8086: auditoría 2, N5: crear sin fichas libres no vacía el archivo =="
cp $IMG/hispa8086-360.img $T/a.img
printf 'x\r\n' > $T/X.TXT; printf 'lo que tenía Y\r\n' > $T/Y.TXT
mcopy -o -i $T/a.img $T/X.TXT $T/Y.TXT build/FICHAS.COM ::
arranca $T/a.img 486
escribe "limpiar"; escribe "fichas"; sleep 2
pantalla f1
esta f1 "FICHAS: 3Ch=04" "N5: sin fichas, 3Ch da el error 4: "
apaga
if cmp -s <(mtype -i $T/a.img ::Y.TXT) $T/Y.TXT; then ok "N5: desde fuera, Y.TXT conserva lo que tenía"; else ko "N5: Y.TXT se ha vaciado ($(mdir -i $T/a.img ::Y.TXT 2> /dev/null | grep -i 'Y *TXT'))"; fi
}

# ---- (0.17) un CONFIG86.BIN que no es de este núcleo (otro sello) o cortado:
# no se ejecuta (sus llamadas irían a otro sitio y no se arrancaría): se dice y
# se arranca sin leer CONFIG.SYS ----
p_cfg86_malo() {
echo "== Hispa-8086: un CONFIG86.BIN de otro núcleo, o cortado, no se ejecuta =="
local c
for c in otro cortado; do
  cp $IMG/hispa8086-360.img $T/a.img
  printf 'FILES=20\r\nDEVICE=\\SALUDO.SYS\r\n' > $T/CONFIG.SYS
  mcopy -o -i $T/a.img $T/CONFIG.SYS build/SALUDO.SYS ::
  cp build/CONFIG86.BIN $T/C86.BIN
  if [ $c = otro ]; then printf '\x00\x00' | dd of=$T/C86.BIN bs=1 seek=6 conv=notrunc 2> /dev/null; else head -c 4 build/CONFIG86.BIN > $T/C86.BIN; fi
  mcopy -o -i $T/a.img $T/C86.BIN ::CONFIG86.BIN
  arranca $T/a.img 486
  pantalla x$c
  esta x$c "CONFIG86.BIN no es de este núcleo: no se lee CONFIG.SYS." "$c: lo dice: "
  esta x$c "A:\\>" "$c: y arranca igual: "
  apaga
done
}

# ---- (auditoría vuelta 3, V3-14) FORMATEA C: y SISTEMA C: con una partición
# que acaba más allá de lo que alcanza la BIOS: se niegan y no tocan nada ----
p_auditoria3_lejos() {
echo "== Hispa-8086: auditoría 3, V3-14: una partición más allá de lo que alcanza la BIOS =="
cp $IMG/hispa8086-360.img $T/a.img
# 16 cilindros x 16 caras x 63 = 16.128 sectores; la partición (tipo 04)
# empieza en el sector 1.040.000 (cilindro 1.031: más allá de los 1.024 de
# CHS). Antes, el cilindro daba la vuelta (1.031 -> 7) y se escribía DENTRO
# de este disco pequeño, en otro sitio
python3 - $T/lejos.img <<'PY'
import sys, struct
n = 16 * 16 * 63
d = bytearray(n * 512)
e = bytes([0x80, 1, 1, 0, 0x04, 15, 63, 15]) + struct.pack('<II', 1040000, 5000)
d[0x1BE:0x1CE] = e
d[510:512] = b'\x55\xaa'
open(sys.argv[1], 'wb').write(d)
PY
local antes=$(md5sum < $T/lejos.img)
arranca $T/a.img 486 $T/lejos.img
escribe "limpiar"; escribe "formatea c: /a"; sleep 4
pantalla lj1
esta lj1 "acaba más allá de donde llega la BIOS" "V3-14: FORMATEA C: se niega: "
escribe "limpiar"; escribe "sistema c: /a"; sleep 4
pantalla lj2
esta lj2 "acaba más allá de donde llega la BIOS" "V3-14: SISTEMA C: se niega: "
apaga
if [ "$(md5sum < $T/lejos.img)" = "$antes" ]; then ok "V3-14: desde fuera, el disco está como estaba"; else ko "V3-14: se ha escrito en el disco"; fi
}

# ---- (auditoría vuelta 3, V3-8) REVISAR /F con un árbol de más de 24
# niveles: lo de abajo no se recorre, y sus grupos NO pueden darse por
# perdidos (antes: a FILEnnnn.CHK, y el archivo de abajo, cruzado) ----
p_auditoria3_hondo() {
echo "== Hispa-8086: auditoría 3, V3-8: REVISAR /F con un árbol de 26 niveles =="
cp $IMG/hispa8086-720.img $T/a.img
local r="" i
for i in $(seq 1 26); do r="$r/D"; mmd -i $T/a.img "::$r"; done
printf 'el archivo del fondo, que no se puede perder\r\n' > $T/FONDO.TXT
mcopy -i $T/a.img $T/FONDO.TXT "::$r/FONDO.TXT"
arranca $T/a.img 486
escribe "limpiar"; escribe "revisar a: /f"; sleep 8
pantalla rh1
esta rh1 "No se ha podido recorrer todo el disco: los grupos perdidos no se tocan." "V3-8: lo dice: "
apaga
if mdir -i $T/a.img :: 2> /dev/null | grep -q 'CHK'; then ko "V3-8: ha hecho FILEnnnn.CHK con lo del fondo"; else ok "V3-8: no hay FILEnnnn.CHK"; fi
if cmp -s <(mtype -i $T/a.img "::$r/FONDO.TXT") $T/FONDO.TXT; then ok "V3-8: el archivo del fondo sigue entero"; else ko "V3-8: el archivo del fondo ya no está bien"; fi
if fsck.fat -n $T/a.img > $T/fsck.txt 2>&1; then ok "V3-8: fsck.fat no encuentra errores"; else ko "V3-8: fsck.fat encuentra errores: $(grep -v '^fsck\|^Check' $T/fsck.txt | head -3 | tr '\n' ' ')"; fi
}

# ---- (auditoría vuelta 3, V3-9, V3-10 y V3-11) BASIC: KILL borra el que
# se le dice (no el programa), PRINT con coma tras muchas columnas no se
# cae, LOCATE 1,0 da error, y ON X GOTO con X=0 sigue detrás ----
p_auditoria3_basic() {
echo "== Hispa-8086: auditoría 3: BASIC, KILL, PRINT con coma, LOCATE y ON 0 =="
cp $IMG/hispa8086-720.img $T/a.img
mcopy -o -i $T/a.img ${BASIC_COM:-build/BASIC.COM} ::BASIC.COM
# (58 = 3Ah, «:»: ON X GOTO 58 lleva el número de línea 0E 3A 00)
printf '10 X=0\r\n20 ON X GOTO 58,58\r\n30 F$="ON0 SIGUE"\r\n40 FOR I=1 TO 400:PRINT "ABCDEFGHIJ";:NEXT\r\n50 PRINT 1,2:PRINT "COMA SIGUE"\r\n55 GOTO 60\r\n58 PRINT "ON0 MAL":SYSTEM\r\n60 ON ERROR GOTO 90\r\n70 LOCATE 1,0:PRINT "LOCATE SIN ERROR":GOTO 100\r\n90 PRINT "LOCATE ERROR";ERR:RESUME 100\r\n100 KILL "TEMP.DAT"\r\n105 PRINT USING "######################^^^^";1:PRINT "USING SIGUE"\r\n110 PRINT F$:PRINT "FIN BAS"\r\n120 SYSTEM\r\n' > $T/PRUEBA.BAS
printf 'temporal\r\n' > $T/TEMP.DAT
mcopy -o -i $T/a.img $T/PRUEBA.BAS $T/TEMP.DAT ::
arranca $T/a.img 486
escribe "limpiar"; escribe "basic prueba.bas"; sleep 10
pantalla ba1
esta ba1 "ON0 SIGUE" "V3-11: ON X GOTO con X=0 sigue detrás: "
noesta ba1 "ON0 MAL" "V3-11: y no salta a la 58: "
esta ba1 "COMA SIGUE" "V3-10: PRINT con coma tras 4.000 columnas: "
esta ba1 "LOCATE ERROR 5" "V3-10: LOCATE 1,0 da el error 5: "
esta ba1 "USING SIGUE" "V3-12: PRINT USING con 22 cifras y ^^^^ acaba: "
esta ba1 "FIN BAS" "y llega al final: "
apaga
if mdir -i $T/a.img ::PRUEBA.BAS > /dev/null 2>&1; then ok "V3-9: KILL no ha borrado el programa (PRUEBA.BAS sigue)"; else ko "V3-9: KILL ha borrado PRUEBA.BAS, el programa"; fi
if mdir -i $T/a.img ::TEMP.DAT > /dev/null 2>&1; then ko "V3-9: TEMP.DAT sigue (KILL no lo ha borrado)"; else ok "V3-9: KILL ha borrado TEMP.DAT"; fi
}

# ---- (auditoría vuelta 3, V3-4 y V3-2) GOTO no ejecuta lo que va detrás de
# la etiqueta; y PON llena el entorno sin pisar nada ----
p_auditoria3_lote() {
echo "== Hispa-8086: auditoría 3: GOTO y la etiqueta, y el entorno lleno =="
cp $IMG/hispa8086-360.img $T/a.img
printf '@ECO OFF\r\nGOTO FIN\r\nECO NO TOCA\r\n:FIN  ECO DETRAS DE LA ETIQUETA\r\nECO LOTE ACABADO\r\n' > $T/ETIQ.BAT
mcopy -o -i $T/a.img $T/ETIQ.BAT ::
arranca $T/a.img 486
escribe "limpiar"; escribe "etiq"; sleep 2
pantalla lo1
esta lo1 "LOTE ACABADO" "el lote llega al final: "
noesta lo1 "DETRAS DE LA ETIQUETA" "V3-4: lo de detrás de «:FIN» no se ejecuta: "
noesta lo1 "NO TOCA" "y GOTO se salta lo de en medio: "
# el entorno: llenarlo hasta que no quepa, y que todo siga
local i
for i in 1 2 3 4 5 6; do escribe "pon v$i=0123456789012345678901234567890123456789012345678901234567890123456789"; done
escribe "limpiar"; escribe "pon"; sleep 1; escribe "eco sigue vivo"; escribe "ver"
pantalla lo2
esta lo2 "sigue vivo" "V3-2: con el entorno lleno, todo sigue: "
esta lo2 "Hispa-8086" "y lanza programas (VER): "
apaga
}

# ---- (0.18) Ctrl+C: un lote sin fin se para; una orden de dentro a medias
# vuelve al indicador; un programa que solo lee teclas termina (y se puede
# volver a lanzar: INT 23h repuesta); y desde un lote, pregunta ----
p_ctrl_c() {
echo "== Hispa-8086: Ctrl+C =="
cp $IMG/hispa8086-360.img $T/a.img
printf ':A\r\nGOTO A\r\n' > $T/BUCLE.BAT
printf '@ECO OFF\r\nESPERA\r\nECO LOTE SIGUE\r\n' > $T/LLAMA.BAT
mcopy -o -i $T/a.img $T/BUCLE.BAT $T/LLAMA.BAT build/ESPERA.COM ::
arranca $T/a.img 486
# 1. el lote sin fin
escribe "limpiar"; escribe "bucle"; sleep 2; tecla ctrl-c; sleep 1
pantalla cc1
esta cc1 "¿Terminar el lote? (S/N)" "un lote sin fin (:A / GOTO A): Ctrl+C pregunta: "
tecla s; sleep 1; escribe "eco tras el lote"
pantalla cc2
esta cc2 "tras el lote" "con «S» se para, y se sigue: "
# 2. una orden de dentro, a medias
escribe "limpiar"; escribe "copiar con nota.txt"; sleep 1; teclea "a medias"; tecla ctrl-c; sleep 1; escribe "eco tras copiar"
pantalla cc3
esta cc3 "^C" "COPIAR CON a medias: «^C»: "
esta cc3 "tras copiar" "y vuelve al indicador: "
# 3. un programa que solo lee teclas, dos veces
escribe "limpiar"; escribe "espera"; sleep 1; tecla ctrl-c; sleep 1; escribe "espera"; sleep 1; tecla ctrl-c; sleep 1; escribe "eco tras espera"
pantalla cc4
if [ "$(grep -c 'ESPERA: empieza' $T/cc4.txt)" = 2 ]; then ok "un programa que lee teclas sin fin termina con Ctrl+C, y otra vez"; else ko "ESPERA: $(grep -c 'ESPERA: empieza' $T/cc4.txt) veces"; fi
esta cc4 "tras espera" "y se sigue: "
# 4. el mismo, desde un lote: termina y pregunta por el lote; con «N» sigue
escribe "limpiar"; escribe "llama"; sleep 2; tecla ctrl-c; sleep 1
pantalla cc5
esta cc5 "¿Terminar el lote? (S/N)" "desde un lote: termina el programa y pregunta: "
tecla n; sleep 1
pantalla cc6
esta cc6 "LOTE SIGUE" "con «N», el lote sigue: "
escribe "mem"; sleep 1
apaga
}

# ---- (0.18) COMMAND /C (lo que lanza un programa: system()) y SALIR ----
p_command_c() {
echo "== Hispa-8086: COMMAND /C y SALIR =="
cp $IMG/hispa8086-360.img $T/a.img
printf '@ECO OFF\r\nECO EN EL LOTE\r\n' > $T/DESDE.BAT
mcopy -o -i $T/a.img $T/DESDE.BAT build/LANZA.COM ::
arranca $T/a.img 486
escribe "limpiar"; escribe "lanza eco hola de c"; sleep 2
pantalla co1
if [ "$(grep -c "^hola de c" $T/co1.txt)" -ge 1 ]; then ok "COMMAND /C: hace la orden (ECO)"; else ko "COMMAND /C: no sale lo de ECO"; fi
esta co1 "LANZA: vuelve, código 00" "y vuelve al programa que lo lanzó: "
escribe "limpiar"; escribe "lanza desde"; sleep 2
pantalla co2
esta co2 "EN EL LOTE" "COMMAND /C con un lote: lo hace entero: "
esta co2 "LANZA: vuelve, código" "y vuelve: "
escribe "limpiar"; escribe "command"; sleep 2; escribe "eco dentro"; escribe "salir"; sleep 1; escribe "salir"; sleep 1; escribe "eco fuera"
pantalla co3
esta co3 "dentro" "COMMAND dentro de COMMAND: "
esta co3 "fuera" "SALIR vuelve al de fuera, y en el del arranque no hace nada: "
apaga
}
