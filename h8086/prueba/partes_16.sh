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
