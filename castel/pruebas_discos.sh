# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_discos.sh - (DISCOS) la parte 67 de pruebas.sh (SOLO=discos), que la
# lee («.»): la función parte_discos, con los ayudantes de pruebas.sh (ok, ko,
# mira, sano, saca, miracap) y sus carpetas ($AQUI, $P).
#
# Formatear y particionar (0.8.16): la llamada 251 del núcleo (tomar y soltar
# un disco), particiones.cas, FORMATEAR (FORMATEA.BIN), PARTICIONES
# (PARTICIO.BIN) y Mi equipo («Formatear...» y «Particiones...»). En QEMU, con
# el disco del sistema por IDE y memorias USB (xHCI) y discos SATA de imagen;
# lo escrito lo miran fsck.fat, mtools, sfdisk y sgdisk aquí:
#   1. FORMATEAR una memoria USB de FAT16 (con archivos: hay que escribir
#      BORRAR) a FAT32 con etiqueta; la unidad vuelve con su letra, se escribe
#      en ella; y /FAT16 /COMPLETO en la partición de un disco SATA (su clase
#      en el MBR pasa a la de FAT16);
#   2. lo que no se deja: la unidad del sistema y su disco, la memoria de
#      arranque (\ORDENES.BIN en su raíz), sin el modo administrador (y un
#      usuario normal, con usuarios: hace falta un administrador): el disco,
#      idéntico;
#   3. PARTICIONES con MBR: crear (FAT16 y FAT32), la activa, borrar; y con
#      GPT: la tabla nueva, crear dos, borrar una (sgdisk -v las da por buenas);
#   4. el cerrojo del núcleo (DPRUEBA.BIN): con un archivo abierto no se toma;
#      tomado, su unidad no está y otro programa no escribe en él ni lo toma;
#   5. Mi equipo: el menú de una unidad, el cuadro de formatear (lo que se
#      pierde, BORRAR), el formato con la barra, y Particiones (la tabla MBR
#      nueva sobre un volumen sin tabla, crear en lo que queda sin usar); y
#      (0.8.22) lo tecleado antes de que salga el cuadro de formatear no lo
#      contesta, ni el de «¿Reemplazar?», «Borrar del todo» o «Vaciar la
#      Papelera».
parte_discos() {
echo "== Hispa-Pentium: formatear y particionar (FORMATEAR, PARTICIONES y Mi equipo; la llamada 251) (DISCOS) =="
local X=$P/discos S U f
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for u in uformat:FORMATEA uparti:PARTICIO udprueba:DPRUEBA uequipo:EQUIPO; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${u%%:*}.cas -o $X/x.asm > /dev/null && nasm -f bin $X/x.asm -o $X/${u##*:}.BIN || { ko "${u%%:*}.cas no compila"; return; }
done
if ! $AQUI/nucleo32/disco.sh $X/d32.img 32 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
mcopy -o -i $X/d32.img $X/FORMATEA.BIN $X/PARTICIO.BIN $X/DPRUEBA.BIN $X/EQUIPO.BIN ::
# una memoria USB de 64 MB con FAT16 («VIEJA») y un archivo
printf 'hola\r\n' > $X/HOLA.TXT
vieja() { rm -f $1; truncate -s 64M $1; mkfs.fat -F 16 -n VIEJA $1 > /dev/null; mcopy -i $1 $X/HOLA.TXT ::HOLA.TXT; }
usb() { echo "-device qemu-xhci,id=u -drive id=mu,file=$1,format=raw,if=none -device usb-storage,bus=u.0,drive=mu"; }
# el formato de un volumen (de una imagen, o de su trozo desde el sector $2): FAT16 o FAT32, por su sector de arranque
clase_de() { python3 -I -c "import sys; d=open(sys.argv[1],'rb'); d.seek(int(sys.argv[2])*512); s=d.read(512); print(s[82:87].decode() if s[82:87]==b'FAT32' else s[54:59].decode())" $1 ${2:-0}; }
etiqueta_de() { mlabel -i $1 -s :: 2> /dev/null | sed 's/^ *Volume label is //; s/ *$//'; }
trozo() { dd if=$1 of=$2 bs=512 skip=$3 count=$4 status=none; }

# ---- 1. FORMATEAR ----
vieja $X/u1.img
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/u1.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "formatear e: /fat32 /etiqueta:nueva" ":pausa 2" "borrar" ":pausa 1" ":escribe s" ":pausa 8" "dir e:" "echo despues > e:\\luego.txt" "type e:\\luego.txt" salir apagar > $X/f1.sal 2>&1
S=$X/f1.sal
mira "FORMATEAR E: (una memoria USB con archivos): dice qué es y que se borrará todo, pide BORRAR y el modo administrador, y formatea con su cuenta" \
  "^Unidad E: «VIEJA», USB .*, 64 MB\.$" "^Formato: FAT32, con la etiqueta «NUEVA» (rápido)\.$" "^ATENCION: se borrará todo lo que hay en E: (64 MB)\. No se puede deshacer\.$" \
  "^Para seguir, escriba la palabra BORRAR" "^El núcleo pregunta: FORMATEA.BIN pide el MODO ADMINISTRADOR" "^discos: el disco 1, para FORMATEA.BIN: se va a formatear o particionar$" \
  "^Formateando: 10 % 20 % .* 100 %$"
mira "y la unidad vuelve sola, con su letra (E:), sin reiniciar: vacía y se escribe en ella" \
  "^discos: el disco 1, suelto: 1 unidades$" "^Hecho: E: tiene formato FAT32, con [0-9]* K libres\.$" "^ *0 archivos" "^despues$"
if sano $X/u1.img && [ "$(clase_de $X/u1.img)" = FAT32 ] && [ "$(etiqueta_de $X/u1.img)" = NUEVA ] && ! mdir -i $X/u1.img ::HOLA.TXT > /dev/null 2>&1 && saca $X/u1.img LUEGO.TXT $X/luego.txt; then
  ok "desde fuera: la memoria es FAT32 sana (fsck.fat), con la etiqueta NUEVA, sin HOLA.TXT y con lo escrito después"
else ko "la memoria formateada no está bien:"; sed 's/^/        /' $P/fsck.txt | head -5; fi
# en la partición de un disco SATA (MBR, FAT32), a FAT16 y comprobando cada sector
rm -f $X/s1.img; truncate -s 96M $X/s1.img
sfdisk -q $X/s1.img > /dev/null 2>&1 <<'EOF'
label: dos
start=2048, size=129024, type=c
EOF
trozo /dev/zero $X/p.img 0 129024; mkfs.fat -F 32 -n DATOS32 $X/p.img > /dev/null; mcopy -i $X/p.img $X/HOLA.TXT ::HOLA.TXT
dd if=$X/p.img of=$X/s1.img bs=512 seek=2048 conv=notrunc status=none
ESCRIBE=1 DISCO=$X/d32.img SATA=$X/s1.img MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "particiones 2" \
  "formatear d: /fat16 /completo /etiqueta:dieciseis" ":pausa 2" "borrar" ":pausa 1" ":escribe s" ":pausa 30" "dir d:" salir apagar > $X/f2.sal 2>&1
S=$X/f2.sal
mira "FORMATEAR /FAT16 /COMPLETO en la partición de un disco SATA (cada sector, escrito a cero y leído)" \
  "^   1   desde  *1 MB  *63 MB  FAT32  *DATOS32  *D:$" "^Formato: FAT16, con la etiqueta «DIECISEIS» (completo: comprueba cada sector)\.$" "^Hecho: D: tiene formato FAT16"
trozo $X/s1.img $X/p.img 2048 129024
if sano $X/p.img && [ "$(clase_de $X/p.img)" = FAT16 ] && [ "$(etiqueta_de $X/p.img)" = DIECISEIS ] && sfdisk -d $X/s1.img 2> /dev/null | grep -q "start= *2048, size= *129024, type=e"; then
  ok "desde fuera: la partición es FAT16 sana, con su etiqueta, y su clase en el MBR, la de FAT16 (0Eh); la tabla, igual"
else ko "la partición del disco SATA no está bien:"; sfdisk -d $X/s1.img 2>&1 | tail -2 | sed 's/^/        /'; sed 's/^/        /' $P/fsck.txt | head -3; fi

# ---- 2. lo que no se deja ----
vieja $X/u2.img; mcopy -i $X/u2.img $X/FORMATEA.BIN ::ORDENES.BIN; cp $X/u2.img $X/u2.antes
cp $X/d32.img $X/d2.img
DISCO=$X/d2.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/u2.img)" ESCRIBE=1 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "formatear c:" "particiones 1 borrar 1" "particiones 1 tabla gpt" "formatear x:" "particiones" salir apagar > $X/n1.sal 2>&1
S=$X/n1.sal
mira "la unidad del sistema y su disco no se tocan; ni la memoria de arranque (con \\ORDENES.BIN en su raíz)" \
  "^No se puede formatear C:: es el disco del sistema (de ahí ha arrancado Hispa-Pentium)\.$" "^No se puede cambiar el disco 1: es el disco del sistema" \
  "^No se puede formatear X:: es la memoria de arranque de Hispa-Pentium\.$" "^Disco 1  IDE .*(el del sistema: no se toca)$" "^Disco 2  USB .*(la memoria de arranque: no se toca)$"
if ! grep -q "^discos: el disco" $S && cmp -s $X/u2.img $X/u2.antes; then ok "y el núcleo no ha tomado ningún disco: la memoria, idéntica"; else ko "se ha tocado un disco protegido"; fi
vieja $X/u3.img; cp $X/u3.img $X/u3.antes
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/u3.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "formatear e:" ":pausa 2" "borrar" ":pausa 1" ":escribe n" ":pausa 2" "formatear e:" ":pausa 2" "no" ":pausa 1" salir apagar > $X/n2.sal 2>&1
S=$X/n2.sal
mira "sin el modo administrador (el núcleo lo pregunta y se dice que no), no; y sin escribir BORRAR, tampoco" \
  "^Para formatear o particionar un disco hace falta el modo administrador" "^No se ha tocado nada\.$"
if ! grep -q "^discos: el disco" $S && cmp -s $X/u3.img $X/u3.antes; then ok "y la memoria, idéntica, octeto a octeto"; else ko "sin permiso, la memoria ha cambiado"; fi
# con usuarios: un usuario normal (Biblio, entra solo); el sistema, instalado en \HISPA
cp $X/d32.img $X/d3.img
mmd -i $X/d3.img ::HISPA
for f in ORDENES.BIN FORMATEA.BIN PARTICIO.BIN; do mmove -i $X/d3.img ::$f ::HISPA/$f > /dev/null 2>&1 || mcopy -o -i $X/d3.img $X/$f ::HISPA/$f; done
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|1|BIBLIO|Biblio|\r\nu=2|A|0|0|CARLOS|Carlos|\r\n' > $X/USUARIOS.TXT
mcopy -o -i $X/d3.img $X/USUARIOS.TXT ::HISPA/USUARIOS.TXT
vieja $X/u4.img; cp $X/u4.img $X/u4.antes
ESCRIBE=1 DISCO=$X/d3.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/u4.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 4" \
  "formatear e:" ":pausa 2" "borrar" ":pausa 2" "particiones 2 tabla mbr" ":pausa 2" "borrar" ":pausa 2" salir apagar > $X/n3.sal 2>&1
S=$X/n3.sal
mira "con usuarios, un usuario normal: el modo administrador es solo de un administrador, y no se formatea ni se cambia la tabla" \
  "^Entra Biblio (sin contraseña)\.$" "^permisos: el modo administrador es solo para un administrador (FORMATEA.BIN" \
  "^permisos: el modo administrador es solo para un administrador (PARTICIO.BIN" "^Para formatear o particionar un disco hace falta el modo administrador"
if ! grep -q "^discos: el disco" $S && cmp -s $X/u4.img $X/u4.antes; then ok "y la memoria del usuario normal, idéntica"; else ko "un usuario normal ha cambiado la memoria"; fi

# ---- 3. PARTICIONES ----
rm -f $X/m.img; truncate -s 128M $X/m.img
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/m.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "particiones" \
  "particiones 2 crear 40 /fat16 /etiqueta:uno" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 8" \
  "particiones 2 crear /fat32 /etiqueta:dos" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 10" \
  "particiones 2 activa 2" ":pausa 1" ":escribe s" ":pausa 4" "echo en la segunda > f:\\dos.txt" \
  "particiones 2 borrar 1" ":pausa 1" "borrar" ":pausa 1" ":escribe s" ":pausa 4" "type f:\\dos.txt" "particiones 2 tabla gpt" salir apagar > $X/m1.sal 2>&1
S=$X/m1.sal
mira "PARTICIONES: los discos (el del sistema, sin tabla: un volumen FAT32 entero; la memoria, en blanco, con lo que queda sin usar)" \
  "^Disco 1  IDE .*(el del sistema: no se toca)$" "^  Sin tabla de particiones: el disco entero es un volumen FAT32 HISPA$" "^  En blanco: sin tabla de particiones\.$" "^     sin usar desde  *1 MB  *127 MB$"
mira "PARTICIONES n CREAR en un disco en blanco (con su tabla MBR), con FAT16 y FAT32 y su etiqueta; las unidades salen sin reiniciar" \
  "^Una partición nueva de 40 MB en el espacio sin usar del disco 2, con formato FAT16\.$" "^   1 \* desde  *1 MB  *40 MB  FAT16  *UNO  *E:$" \
  "^Una partición nueva de 87 MB en el espacio sin usar del disco 2, con formato FAT32\.$" "^   2   desde  *41 MB  *87 MB  FAT32  *DOS  *F:$"
mira "ACTIVA y BORRAR (con BORRAR escrito): la otra sigue con su letra y lo suyo" \
  "^   1   desde  *1 MB  *40 MB  FAT16  *UNO  *E:$" "^   2 \* desde  *41 MB  *87 MB  FAT32  *DOS  *F:$" "^ATENCION: se va a borrar la partición 1 del disco 2" \
  "^     sin usar desde  *1 MB  *40 MB$" "^en la segunda$" "^El disco tiene particiones: la tabla solo se cambia en un disco sin ninguna"
trozo $X/m.img $X/p2.img 83968 178176
if sfdisk -d $X/m.img 2> /dev/null | grep -q "start= *83968, size= *178176, type=c, bootable" && [ "$(sfdisk -d $X/m.img 2> /dev/null | grep -c 'start=')" = 1 ] \
   && sano $X/p2.img && [ "$(clase_de $X/p2.img)" = FAT32 ] && [ "$(etiqueta_de $X/p2.img)" = DOS ] && saca $X/p2.img DOS.TXT $X/dos.txt; then
  ok "desde fuera (sfdisk): una sola partición, la segunda (desde 41 MB, FAT32, activa), sana (fsck.fat), con la etiqueta DOS y lo escrito"
else ko "la tabla MBR no está como debe:"; sfdisk -d $X/m.img 2>&1 | sed 's/^/        /' | tail -3; fi
rm -f $X/g.img; truncate -s 256M $X/g.img
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/g.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "particiones 2 tabla gpt" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 4" \
  "particiones 2 crear 100 /fat32 /etiqueta:gpt1" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 10" \
  "particiones 2 crear /fat16 /etiqueta:gpt2" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 10" "dir e:" "dir f:" salir apagar > $X/g1.sal 2>&1
S=$X/g1.sal
mira "PARTICIONES con GPT: la tabla nueva en un disco vacío, y dos particiones (FAT32 y FAT16), montadas sin reiniciar" \
  "^  Tabla GPT, 2 particiones$" "^   1   desde  *1 MB  *100 MB  FAT32  *GPT1  *E:$" "^   2   desde  *101 MB  *[0-9]* MB  FAT16  *GPT2  *F:$"
if sgdisk -v $X/g.img 2>&1 | grep -q "No problems found" && [ "$(sgdisk -p $X/g.img 2> /dev/null | grep -c ' 0700 ')" = 2 ]; then
  ok "desde fuera: sgdisk -v no encuentra nada mal (las dos cabeceras, sus CRC y las entradas) y ve las dos, de «datos básicos»"
else ko "la GPT no está bien según sgdisk:"; sgdisk -v $X/g.img 2>&1 | head -6 | sed 's/^/        /'; fi
trozo $X/g.img $X/g1.img 2048 204800
# (auditoría 02/12/2026) una GPT con 17 particiones (la 17, de 100 a 110 MB):
# antes, la 17 no se apuntaba y su sitio parecía libre (se creaba otra encima);
# ahora la tabla no se cambia
rm -f $X/g17.img; truncate -s 256M $X/g17.img
sgdisk -o $X/g17.img > /dev/null 2>&1
for k in $(seq 1 16); do sgdisk -n $k:$((k * 2048)):+1M -t $k:0700 $X/g17.img > /dev/null 2>&1; done
sgdisk -n 17:204800:+10M -t 17:0700 $X/g17.img > /dev/null 2>&1
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/g17.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "particiones 2 crear /fat16 /etiqueta:encima" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 6" salir apagar > $X/g17.sal 2>&1
S=$X/g17.sal
mira "(auditoría 02/12/2026) una GPT con más de 16 particiones: no se crea otra (su sitio de la 17 parecía libre)" "su tabla GPT no es de las que se saben cambiar"
if [ "$(sgdisk -p $X/g17.img 2> /dev/null | grep -c ' 0700 ')" = 17 ]; then ok "y desde fuera (sgdisk), siguen las 17, sin otra encima"
else ko "la GPT de 17 ha cambiado: $(sgdisk -p $X/g17.img 2> /dev/null | grep -c ' 0700 ') particiones"; fi
# (auditoría 08/12/2026, C1) un ext4 sobre el disco entero deja el sector 0 a
# cero: no está «en blanco». Antes, CREAR le ponía una tabla MBR y una FAT
# encima sin pedir BORRAR; ahora (ya con el disco tomado, que deja leer el
# primer mega) no se hace, ni la tabla nueva sin escribir BORRAR
rm -f $X/e4.img; truncate -s 128M $X/e4.img; mkfs.ext4 -q -F $X/e4.img > /dev/null 2>&1; cp $X/e4.img $X/e4.antes
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/e4.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "particiones 2 crear /fat32 /etiqueta:encima" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 6" \
  "particiones 2 tabla mbr" ":pausa 1" ":escribe s" ":pausa 1" ":escribe s" ":pausa 4" salir apagar > $X/e4.sal 2>&1
S=$X/e4.sal
mira "(auditoría 08/12/2026, C1) un ext4 sobre el disco entero (el sector 0, a cero): ni CREAR ni TABLA le ponen nada encima sin escribir BORRAR" \
  "^No se ha podido: el disco tiene algo sin tabla de particiones: para ponerle una hay que escribir BORRAR\.$"
if [ "$(grep -c '^No se ha podido: el disco tiene algo sin tabla' $S)" = 2 ] && cmp -s $X/e4.img $X/e4.antes; then ok "y el disco con ext4, idéntico (las dos veces)"
else ko "el disco con ext4 ha cambiado (o no se han negado las dos):"; grep "^No se ha podido\|^Hecho" $S | sed 's/^/        /'; fi
if sano $X/g1.img && [ "$(clase_de $X/g1.img)" = FAT32 ] && [ "$(etiqueta_de $X/g1.img)" = GPT1 ]; then ok "y la primera, FAT32 sana con su etiqueta"; else ko "la primera partición de la GPT no está bien"; fi
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/g.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "particiones 2 borrar 1" ":pausa 1" "borrar" ":pausa 1" ":escribe s" ":pausa 4" "particiones 2 activa 1" salir apagar > $X/g2.sal 2>&1
S=$X/g2.sal
mira "y con GPT, BORRAR la primera (la otra, con su letra); en GPT no hay activa" "^  Tabla GPT, 1 partición$" "^     sin usar desde  *1 MB  *100 MB$" \
  "^   1   desde  *101 MB  *[0-9]* MB  FAT16  *GPT2  *F:$" "^En una tabla GPT no hay partición activa\.$"
if sgdisk -v $X/g.img 2>&1 | grep -q "No problems found" && [ "$(sgdisk -p $X/g.img 2> /dev/null | grep -c ' 0700 ')" = 1 ]; then ok "sgdisk: la GPT sigue bien, con una"; else ko "la GPT, tras borrar, no está bien según sgdisk"; fi

# ---- 4. el cerrojo del núcleo ----
vieja $X/u5.img
ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=ordenes QEMU_MAS="$(usb $X/u5.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  "dprueba e:" ":pausa 1" ":escribe s" ":pausa 6" "type e:\\hola.txt" salir apagar > $X/c1.sal 2>&1
S=$X/c1.sal
mira "el cerrojo: con un archivo abierto en E:, el disco no se toma; tomado, E: no está, y otro programa (en modo administrador) ni lo toma ni escribe en él" \
  "^dprueba: con un archivo abierto, tomar el disco: hay archivos abiertos en él: ciérrelos antes$" "^dprueba: sin archivos abiertos, tomar el disco: 0$" \
  "^dprueba: crear un archivo en la unidad mientras tanto: no hay disco" "^dprueba (el otro): tomar el disco: lo está formateando o particionando otro programa$" \
  "^dprueba (el otro): escribir en el disco tomado: no$" "^dprueba: el que lo tiene, escribir en el disco: SE PUEDE$"
mira "y al soltarlo, E: vuelve con lo suyo" "^dprueba: suelto, 1 unidades; E:.HOLA.TXT se lee otra vez$" "^hola$"
if sano $X/u5.img; then ok "y la memoria, sana"; else ko "la memoria del cerrojo no está sana"; fi

# ---- 5. Mi equipo ----
local G=$X/cap; mkdir -p $G
vieja $X/u6.img
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=escritorio QEMU_MAS="$(usb $X/u6.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  ":doble 60 40" ":pausa 4" ":escribe V" ":pausa 1" ":tecla f9" ":pausa 1" ":captura d1" ":clic 310 266" ":pausa 2" ":captura d2" \
  ":tecla up" ":tecla tab" ":escribe GRAFICA" ":tecla tab tab" ":escribe borrar" ":pausa 1" ":captura d3" ":tecla tab" ":tecla ret" ":pausa 2" ":tecla down" ":tecla ret" ":pausa 8" ":captura d4" > $X/e1.sal 2>&1
miracap "Mi equipo: el botón secundario en una unidad lleva «Formatear...» y «Particiones...»" d1 texto 200 150 500 320 "Formatear..." texto 200 150 500 340 "Particiones..."
miracap "el cuadro de formatear: la unidad, el sistema de archivos, la etiqueta, rápido, y que se borrará todo lo que hay (con BORRAR para seguir)" d2 \
  negrita 80 60 400 100 "Formatear E:" negrita 80 80 700 160 "Sistema de archivos" texto 80 200 700 330 "Formato r" texto 80 200 700 330 "exFAT y NTFS no" \
  negrita 80 250 700 420 "todo lo que hay en E:" negrita 80 280 700 440 "Para seguir, escriba BORRAR"
miracap "con BORRAR escrito, se puede «Empezar»; la etiqueta nueva sustituye a la de antes" d3 texto 80 180 500 240 "GRAFICA" texto 80 300 700 460 "borrar"
miracap "hecho (tras preguntar el núcleo el modo administrador): la unidad, con su etiqueta nueva, y el aviso abajo" d4 negrita 200 140 700 260 "GRAFICA (E:)" texto 100 470 700 500 "Hecho: E: tiene formato FAT32."
if sano $X/u6.img && [ "$(clase_de $X/u6.img)" = FAT32 ] && [ "$(etiqueta_de $X/u6.img)" = GRAFICA ] && ! mdir -i $X/u6.img ::HOLA.TXT > /dev/null 2>&1; then
  ok "desde fuera: lo formateado en Mi equipo es FAT32 sana, con la etiqueta GRAFICA y sin lo de antes"
else ko "lo formateado en Mi equipo no está bien"; fi
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=escritorio QEMU_MAS="$(usb $X/u6.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  ":doble 60 40" ":pausa 4" ":escribe G" ":pausa 1" ":tecla f9" ":pausa 1" ":clic 310 290" ":pausa 2" ":captura d5" ":clic 157 482" ":pausa 2" ":escribe borrar" ":tecla ret" ":pausa 2" \
  ":tecla down" ":tecla ret" ":pausa 4" ":captura d6" ":clic 300 213" ":pausa 1" ":clic 129 448" ":pausa 2" ":captura d7" ":tecla ret" ":pausa 8" ":captura d8" > $X/e2.sal 2>&1
miracap "Particiones: el disco (USB), sin tabla: un volumen FAT32 entero, con su letra" d5 negrita 70 40 300 70 "Particiones" texto 80 90 720 130 "Disco 2: USB" negrita 80 125 720 160 "Sin tabla de particiones: el disco entero es un volumen FAT32."
miracap "«Tabla MBR nueva» sobre él (con BORRAR escrito y el modo administrador): la tabla vacía, todo sin usar" d6 negrita 80 125 720 160 "Tabla MBR, con 0 particiones" negrita 80 190 720 260 "(sin usar)"
miracap "«Crear...» en lo que queda sin usar: el tamaño (todo), el sistema de archivos y la etiqueta" d7 texto 80 100 700 250 "Espacio sin usar: 63 MB" negrita 80 150 700 300 "Sistema de archivos" texto 80 150 700 300 "FAT16 (hasta 2 GB)"
miracap "creada y con formato: la partición 1 (activa), con su unidad, y el aviso" d8 negrita 80 190 720 240 "FAT16" negrita 80 190 720 240 "E:" negrita 80 370 720 410 "Hecho: una"
if sfdisk -d $X/u6.img 2> /dev/null | grep -q "start= *2048, size= *129024, type=e, bootable" && trozo $X/u6.img $X/pg.img 2048 129024 && sano $X/pg.img && [ "$(clase_de $X/pg.img)" = FAT16 ]; then
  ok "desde fuera (sfdisk): la tabla MBR con una partición de todo el disco (FAT16, la que va con 63 MB; activa), sana"
else ko "la partición hecha en Mi equipo no está bien:"; sfdisk -d $X/u6.img 2>&1 | tail -2 | sed 's/^/        /'; fi
# (0.8.22) lo tecleado antes de que salga el cuadro de formatear no lo
# contesta. Una memoria con cuatro particiones (FAT16, con un archivo cada una)
# leída despacio (block_set_io_throttle: una lectura por segundo): al pedir
# «Formatear...» de E:, Mi equipo tarda en mirarla, y Tab, BORRAR e Intro llegan
# antes de que salga el cuadro. Antes lo contestaban (el núcleo pedía el modo
# administrador y, con «Sí», se formateaba sin haber visto el cuadro); ahora
# el cuadro sale vacío, esperando, y la memoria queda igual
rm -f $X/u7.img; truncate -s 128M $X/u7.img
sfdisk -q $X/u7.img > /dev/null 2>&1 <<'EOF'
label: dos
start=2048, size=63488, type=6
start=65536, size=63488, type=6
start=129024, size=63488, type=6
start=192512, size=69632, type=6
EOF
for f in 2048:63488:UNO 65536:63488:DOS 129024:63488:TRES 192512:69632:CUATRO; do
  IFS=: read -r px_ini px_n px_et <<< "$f"
  trozo /dev/zero $X/p.img 0 $px_n; mkfs.fat -F 16 -n $px_et $X/p.img > /dev/null; mcopy -i $X/p.img $X/HOLA.TXT ::HOLA.TXT
  dd if=$X/p.img of=$X/u7.img bs=512 seek=$px_ini conv=notrunc status=none
done
cp $X/u7.img $X/u7.antes
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=escritorio QEMU_MAS="$(usb $X/u7.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  ":doble 60 40" ":pausa 4" ":escribe U" ":pausa 1" ":tecla f9" ":pausa 1" ":monitor block_set_io_throttle mu 0 0 0 1 0 0" \
  ":clic 310 266" ":tecla tab tab tab" ":escribe borrar" ":tecla ret" ":pausa 16" ":monitor block_set_io_throttle mu 0 0 0 0 0 0" ":pausa 2" ":captura d9" \
  ":tecla down" ":tecla ret" ":pausa 8" > $X/e3.sal 2>&1
miracap "(0.8.22) Tab, BORRAR e Intro tecleados antes de que salga el cuadro de formatear (la memoria, leída despacio): el cuadro sale y espera" d9 \
  negrita 80 60 400 100 "Formatear E:" negrita 80 280 700 440 "Para seguir, escriba BORRAR"
if ! grep -q "^discos: el disco 1, para EQUIPO.BIN" $X/e3.sal && cmp -s $X/u7.img $X/u7.antes; then
  ok "(0.8.22) y no lo contestan: ni se pide el disco ni se formatea; la memoria, idéntica octeto a octeto"
else ko "(0.8.22) lo tecleado antes de que salga el cuadro de formatear lo ha contestado:"; grep "^discos:" $X/e3.sal | sed 's/^/        /'; fi
# (0.8.22) y lo mismo en los cuadros que borran o reemplazan archivos:
# «¿Reemplazar?», «Borrar del todo» y «Vaciar la Papelera». Una memoria con
# LENTA (60 archivos: leída despacio, una lectura por segundo, tarda casi
# medio minuto), OTRA (con un NUEVO.TXT viejo), NUEVO.TXT y HOLA.TXT (que va
# a la Papelera). Con la memoria lenta: Ctrl+V de NUEVO.TXT en OTRA e Intro
# (llega mientras se mira si ya está); en LENTA, F5, Mayús+Supr e Intro
# (llegan mientras se lee); y F5, un clic en Herramientas y F5 (el segundo F5
# se lee con el menú ya abierto), «Vaciar la Papelera» en el menú (abajo e
# Intro) y, ya cerrado el menú, Intro (llega mientras se lee). Antes, cada
# Intro contestaba el cuadro («Reemplazar», «Sí») sin haberlo visto; ahora el
# cuadro sale y espera, y Esc lo cierra (en «¿Reemplazar?», antes no: se
# quedaba esperando y el Intro de después, para entrar en LENTA, reemplazaba).
# «Borrar del todo» y «Vaciar la Papelera», ya a la vista, se contestan con
# Intro: el foco está en «No» (antes, en «Sí»: Intro borraba)
printf 'nuevo\r\n' > $X/NUEVO.TXT; printf 'viejo\r\n' > $X/VIEJO.TXT
vieja $X/u8.img; mcopy -i $X/u8.img $X/NUEVO.TXT ::NUEVO.TXT; mmd -i $X/u8.img ::LENTA ::OTRA; mcopy -i $X/u8.img $X/VIEJO.TXT ::OTRA/NUEVO.TXT
rm -rf $X/lenta; mkdir $X/lenta; for f in $(seq -w 1 60); do printf 'archivo %s\r\n' $f > $X/lenta/A$f.TXT; done; mcopy -i $X/u8.img $X/lenta/* ::LENTA/
local LENTO=":monitor block_set_io_throttle mu 0 0 0 1 0 0" RAPIDO=":monitor block_set_io_throttle mu 0 0 0 0 0 0"
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d32.img MODULOS= ARRANQUE=escritorio QEMU_MAS="$(usb $X/u8.img)" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" \
  ":doble 60 40" ":pausa 4" ":escribe V" ":tecla ret" ":pausa 3" ":escribe h" ":tecla delete" ":pausa 4" \
  ":escribe n" ":tecla ctrl-c" ":escribe o" ":tecla ret" ":pausa 3" "$LENTO" ":tecla ctrl-v" ":tecla ret" ":pausa 20" "$RAPIDO" ":pausa 3" ":captura d10" ":tecla esc" ":pausa 3" \
  ":tecla backspace" ":pausa 3" ":escribe l" ":tecla ret" ":pausa 3" "$LENTO" ":tecla f5" ":tecla shift-delete" ":tecla ret" ":pausa 35" "$RAPIDO" ":pausa 3" ":captura d11" ":tecla ret" ":pausa 2" \
  "$LENTO" ":tecla f5" ":clic 283 46" ":tecla f5" ":pausa 36" ":tecla down" ":tecla ret" ":pausa 4" ":tecla ret" ":pausa 30" "$RAPIDO" ":pausa 3" ":captura d12" ":tecla ret" ":pausa 2" > $X/e4.sal 2>&1
miracap "(0.8.22) Ctrl+V e Intro con la memoria lenta: «¿Reemplazar?» sale y espera" d10 \
  negrita 100 180 500 215 "Reemplazar?" texto 100 215 700 245 "Ya hay un archivo que se llama"
miracap "(0.8.22) F5, Mayús+Supr e Intro mientras se lee la carpeta: «Borrar del todo» sale y espera" d11 \
  negrita 140 190 640 225 "Borrar del todo" texto 140 225 700 260 "borran del todo 1 elementos"
miracap "(0.8.22) «Vaciar la Papelera» (en el menú, abierto mientras se lee la carpeta) e Intro: el cuadro sale y espera" d12 \
  negrita 140 190 640 225 "Vaciar la Papelera" texto 140 225 700 280 "Lo que hay en ella"
if [ "$(mtype -i $X/u8.img ::OTRA/NUEVO.TXT 2> /dev/null | tr -d '\r')" = viejo ]; then
  ok "(0.8.22) y el Intro no lo contesta, y Esc lo cierra: OTRA\\NUEVO.TXT sigue siendo el de antes"
else ko "(0.8.22) «¿Reemplazar?» lo ha contestado el Intro de antes, o no lo ha cerrado Esc: OTRA\\NUEVO.TXT, reemplazado"; fi
if [ "$(mdir -b -i $X/u8.img ::LENTA 2> /dev/null | grep -c 'A[0-9]*\.TXT$')" = 60 ]; then
  ok "(0.8.22) ni el de «Borrar del todo», ni el de después (el foco, en «No»): en LENTA siguen los 60 archivos"
else ko "(0.8.22) «Borrar del todo» lo ha contestado un Intro (el de antes, o el de después con el foco en «Sí»): en LENTA quedan $(mdir -b -i $X/u8.img ::LENTA 2> /dev/null | grep -c 'A[0-9]*\.TXT$') de 60"; fi
if mdir -b -/ -i $X/u8.img :: 2> /dev/null | grep -v INDICE | grep -q '^::/PAPELERA/.*\.TXT$'; then
  ok "(0.8.22) ni el de «Vaciar la Papelera», ni el de después (el foco, en «No»): HOLA.TXT sigue en la Papelera"
else ko "(0.8.22) «Vaciar la Papelera» lo ha contestado un Intro (el de antes, o el de después con el foco en «Sí»): la Papelera, vacía"; fi
if ! grep -q "excepción\|\*\*\*" $X/*.sal; then ok "en todas las sesiones, ni una excepción ni una queja del núcleo"; else ko "el núcleo se ha quejado:"; grep -h "excepción\|\*\*\*" $X/*.sal | head -3 | sed 's/^/        /'; fi
}
