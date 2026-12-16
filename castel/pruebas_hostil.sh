# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_hostil.sh - (0.8.30, DISCOS DAÑADOS) la parte 84 de pruebas.sh
# (SOLO=hostil), que lee este archivo («.»): la función parte_hostil, con los
# ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# Los discos dañados que encontró Claude 1 (auditoría del 16/12/2026, DD-1 a
# DD-11), en Linux, con corre32 y fsprueba/fatprueba.cas (fat.cas entero, con
# exfat.cas, ntfs.cas, ntfsesc.cas e iso.cas, sobre un archivo de imagen):
# volúmenes sanos hechos aquí (mkfs.fat y mtools, fsprueba/exfat.py,
# fsprueba/hazntfs.py, genisoimage) y estropeados en un sitio concreto por
# fsprueba/hostil.py. Lo que se mira: que el daño dé un error (y no «bien»),
# que no se escriba fuera del volumen, que los demás archivos sigan como
# estaban y que nada se cuelgue (cada vez, con un tope de tiempo).
#   1. FAT12, FAT16 y FAT32: el primer cluster fuera del volumen, al añadir
#      (DD-1); la cadena rota, al leer y al añadir (DD-8);
#      una cadena en ciclo (DH-1 de la 0.8.29: se ve enseguida);
#   2. una FAT12 que dice más clusters de los que caben en su FAT (DD-7: se
#      usan los que caben, de solo lectura); una FAT32 con la raíz fuera (DD-7: no se monta);
#      un archivo de FAT32 que empieza en la raíz (DD-11: ni se escribe ni se
#      corta; al borrarlo, la raíz se queda);
#   3. exFAT: un archivo seguido que mide más que el volumen (DD-2);
#   4. NTFS: $FILE_NAME de 0 letras (DD-3), el largo de un atributo (DD-4),
#      una carpeta cuyo registro dice reservar otra cosa (DD-6), una entrada
#      desordenada en una hoja del índice (DD-5) y una de 0 letras (DD-9);
#   5. ISO 9660: un registro de 20 octetos (DD-10), y un disco de dos
#      sesiones cuyo PVD solo cuenta la última ([B] de la 0.8.29);
#   7. (con HOSTIL_QEMU=0, no) dentro del sistema, en QEMU, con disco SATA y
#      tabla de particiones: las siete muestras de Claude 1 que con la 0.8.29
#      paraban el núcleo, lo colgaban, no acababan un DIR, escribían fuera,
#      vaciaban un exFAT o perdían una carpeta NTFS (y el NTFS sano);
#   6. los cinco volúmenes sanos: lo mismo que con el código de antes (con
#      HOSTIL_ANTES=<rama o commit>, p. ej. rel-0829, que ha de estar en el
#      git de $AQUI: se compila también el de entonces y se comparan las
#      salidas y las imágenes, octeto a octeto, tras las mismas órdenes).
# Con HOSTIL_BIN=<un FATPRUEBA.BIN> se prueba ese en vez del de ahora (con el
# de antes de los arreglos, los casos de 1 a 5 han de salir FAIL).
parte_hostil() {
echo "== Hispa-Pentium: discos dañados (DD-1 a DD-11, 0.8.30) =="
local X=$P/hostil F=$AQUI/nucleo32/fsprueba C S c r f k cl base ini
rm -rf $X; mkdir -p $X/fs $X/src/uno/dos
export MTOOLS_SKIP_CHECK=1
# ---- el arnés: fat.cas y los suyos, con el Discos, la Fecha, el Monton y las Tareas de mentira
hostil_compila() {     # carpeta de los .cas del núcleo, carpeta de salida
  mkdir -p $2; cp $F/*.cas $2/
  cp $1/fat.cas $1/exfat.cas $1/ntfs.cas $1/ntfsesc.cas $1/iso.cas $1/nombres.cas $1/zonas.cas $2/
  (cd $2 && nice python3 -I $AQUI/ccastel.py fatprueba.cas -I $AQUI/nucleo32 -o fp.asm > c.txt 2>&1 && nice nasm -f bin fp.asm -o FATPRUEBA.BIN)
}
if ! hostil_compila $AQUI/nucleo32 $X/fs; then ko "fatprueba no compila: $(head -3 $X/fs/c.txt)"; return; fi
cp $X/fs/FATPRUEBA.BIN $X/
# corre: imagen tipo inicio modo órdenes -> $S (y el código, en r)
hostil_corre() {
  local bin=${BIN:-${HOSTIL_BIN:-$X/FATPRUEBA.BIN}}
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $bin "$1|$2|$3|$4|$5" > $S 2>&1; r=$?
  [ $r = 124 ] && echo "COLGADO (60 s)" >> $S
  return 0
}
# lo de fuera del volumen (los 64 sectores de delante y los 2048 de detrás), igual que antes
hostil_fuera() {       # imagen original, imagen, sectores del volumen
  python3 -I - "$1" "$2" "$3" <<'EOF'
import sys
a = open(sys.argv[1], 'rb').read(); b = open(sys.argv[2], 'rb').read(); v = int(sys.argv[3])
f = [i // 512 for i in range(0, len(a), 512) if a[i:i + 512] != b[i:i + 512] and (i < 64 * 512 or i >= (64 + v) * 512)]
print('fuera: %d sectores cambiados %s' % (len(f), f[:4]))
EOF
}
# los archivos de la lista de $S (y el árbol con CRC) que no son el estropeado, igual que en el sano
hostil_iguales() {     # árbol del sano, quitar (expresión), -> cuántos distintos
  grep -a '^A ' $S | grep -a -v -i -- "$2" | sort > $X/d.txt
  grep -a '^A ' $1 | grep -a -v -i -- "$2" | sort > $X/a.txt
  if cmp -s $X/a.txt $X/d.txt && [ -s $X/a.txt ]; then echo 0; else diff $X/a.txt $X/d.txt | grep -a -c '^[<>]'; fi
}
# lo que se lleva a los volúmenes
printf 'un archivo pequeño\r\n%.0s' $(seq 1 150) > $X/src/a.txt
head -c 41000 /dev/urandom > $X/src/medio.bin
head -c 9000 /dev/urandom > $X/src/uno/b.bin
head -c 3000 /dev/urandom > $X/src/uno/dos/c.bin
head -c 20000 /dev/urandom > $X/src/otro.bin
head -c 20000 /dev/urandom > $X/nuevo.bin
# ---- 1 y 2. FAT: un volumen hecho con mkfs.fat y mtools, con 64 sectores delante y 2048 detrás
hostil_fat() {         # clase KB [nombre] -> $X/<nombre, f<clase>>.img (y su árbol, en .arbol; sus sectores, en .sec)
  local n=${3:-f$1} v=$X/f$1.vol
  rm -f $v; mkfs.fat -C -F $1 -s 1 -n PRUEBA $v $2 > /dev/null 2>&1 || return 1
  mcopy -i $v $X/src/a.txt $X/src/medio.bin $X/src/otro.bin ::/ && mmd -i $v ::/uno ::/uno/dos \
    && mcopy -i $v $X/src/uno/b.bin ::/uno/ && mcopy -i $v $X/src/uno/dos/c.bin ::/uno/dos/ || return 1
  { head -c $((64 * 512)) /dev/zero | tr '\0' '\356'; cat $v; head -c $((2048 * 512)) /dev/zero | tr '\0' '\356'; } > $X/$n.img
  echo $(( $(stat -c %s $v) / 512 )) > $X/$n.sec
  S=$X/$n.arbol; hostil_corre $n.img x 64 ro arbol
}
for cl in 12:2048 16:20480 32:40960; do
  k=${cl%%:*}
  if ! hostil_fat $k ${cl##*:} || ! grep -aq '^A .medio.bin|41000|' $X/f$k.arbol; then ko "FAT$k: no se hace el volumen sano o no se lee: $(tail -3 $X/f$k.arbol 2> /dev/null)"; continue; fi
  # DD-1
  cp $X/f$k.img $X/c.img; python3 -I $F/hostil.py fat-primero $X/c.img '\uno\b.bin' > $X/h.txt
  S=$X/dd1-$k.txt; hostil_corre c.img x 64 rw 'mas:\uno\b.bin=nuevo.bin|arbol'
  f=$(hostil_fuera $X/f$k.img $X/c.img $(cat $X/f$k.sec)); echo "$f" >> $S
  c=$(hostil_iguales $X/f$k.arbol 'b.bin')
  if grep -aq 'error' $S && grep -aq '^fuera: 0 ' $S && [ $c = 0 ] && ! grep -aq COLGADO $S; then
    ok "DD-1, FAT$k: un primer cluster fuera del volumen ($(cut -c7- $X/h.txt)): añadirle algo da error, no se escribe nada fuera del volumen y los demás archivos siguen como estaban"
  else ko "DD-1, FAT$k: $(grep -a -m1 -E 'pon|error' $S); $f; $c archivos distintos"; fi
  # DD-8
  cp $X/f$k.img $X/c.img; python3 -I $F/hostil.py fat-rota $X/c.img '\medio.bin' > $X/h.txt
  S=$X/dd8-$k.txt; hostil_corre c.img x 64 rw 'crc:\medio.bin|mas:\medio.bin=nuevo.bin|arbol'
  c=$(hostil_iguales $X/f$k.arbol 'medio.bin')
  if grep -aq '^crc .medio.bin: FFFFFF' $S && grep -aq '^pon: error al escribir' $S && [ $c = 0 ] && ! grep -aq COLGADO $S; then
    ok "DD-8, FAT$k: una cadena rota ($(cut -c7- $X/h.txt)): leerla da error (antes, el archivo salía más corto sin avisar), y alargarla también; los demás, igual"
  else ko "DD-8, FAT$k: $(grep -a -m2 -E '^crc|^pon' $S | tr '\n' ' '); $c archivos distintos"; fi
done
# [C] (DH-1 incompleto en la 0.8.29) una cadena en ciclo: se ve enseguida, no a los «clusters» pasos
if [ -s $X/f16.img ]; then
  cp $X/f16.img $X/c.img; python3 -I $F/hostil.py fat-ciclo $X/c.img '\medio.bin' > $X/h.txt
  S=$X/ciclo.txt; hostil_corre c.img x 64 ro 'crc:\medio.bin'
  k=$(grep -a -m1 '^  \[' $S | sed 's/^  \[\([0-9]*\) leidos.*/\1/')
  if grep -aq '^crc .medio.bin: FFFFFF' $S && [ "${k:-99999}" -lt 500 ]; then ok "[C] DH-1, FAT16: $(cut -c7- $X/h.txt): leerlo da error tras $k sectores leídos (antes, hasta recorrer los $(grep -a -o '[0-9]* clusters' $S | head -1))"
  else ko "[C] DH-1, FAT16 con la cadena en ciclo: $(grep -a -m1 '^crc' $S), $k sectores leídos"; fi
fi
# DD-7: más clusters que FAT (una FAT12 pequeña, para que con más siga siendo FAT12)
if hostil_fat 12 1024 f12p; then
  cp $X/f12p.img $X/c.img; python3 -I $F/hostil.py fat-corta $X/c.img > $X/h.txt; c=$(sed 's/.*ESPERA //' $X/h.txt)
  S=$X/dd7.txt; hostil_corre c.img x 64 rw 'libres|pon:\nuevo.bin=nuevo.bin|arbol'
  if grep -aq "^monta: clase 12, $c clusters, solo leer 1" $S && grep -aq '^pon .nuevo.bin: error' $S && [ $(hostil_iguales $X/f12p.arbol 'nuevo.bin') = 0 ]; then
    ok "DD-7, FAT12: $(sed 's/DD-7: //; s/ ESPERA.*//' $X/h.txt): se usan los $c que caben (como Linux), de solo lectura (escribir da error), y todo se lee igual"
  else ko "DD-7, FAT12: $(grep -a -m1 '^monta' $S) (se esperaban $c clusters); $(grep -a -m1 '^pon' $S)"; fi
fi
if [ -s $X/f32.img ]; then
  cp $X/f32.img $X/c.img; python3 -I $F/hostil.py fat32-raizmala $X/c.img > $X/h.txt
  S=$X/dd7b.txt; hostil_corre c.img x 64 ro lista
  if grep -aq '^no monta' $S; then ok "DD-7, FAT32: $(cut -c7- $X/h.txt): no se monta"
  else ko "DD-7, FAT32 con la raíz fuera: se monta ($(head -2 $S | tr '\n' ' '))"; fi
  # DD-11
  cp $X/f32.img $X/c.img; python3 -I $F/hostil.py fat32-enraiz $X/c.img '\a.txt' > $X/h.txt
  S=$X/dd11.txt; hostil_corre c.img x 64 rw 'mas:\a.txt=nuevo.bin|pon:\a.txt=nuevo.bin|borra:\a.txt|arbol'
  c=$(hostil_iguales $X/f32.arbol 'a.txt')
  if grep -aq '^pon: error al escribir' $S && grep -aq '^pon .a.txt: error' $S && grep -aq '^borra .a.txt: 0' $S && ! grep -aqi '^A .a.txt' $S && [ $c = 0 ]; then
    ok "DD-11, FAT32: $(cut -c8- $X/h.txt): añadirle algo o vaciarlo da error; borrarlo quita solo su entrada y la raíz sigue con todo"
  else ko "DD-11, FAT32: $(grep -a -E '^pon|^borra' $S | tr '\n' ' '); $c archivos distintos"; fi
fi
# ---- 3. exFAT (fsprueba/exfat.py, clusters de 4 K, seguidos)
mkdir -p $X/exsrc; cp $X/src/*.* $X/exsrc/
if python3 -I $F/exfat.py haz $X/e.img 16 $X/exsrc --inicio 64 > /dev/null 2>&1; then
  S=$X/e.arbol; hostil_corre e.img x 64 ro arbol
  cp $X/e.img $X/c.img; python3 -I $F/hostil.py ex-largo $X/c.img medio.bin > $X/h.txt
  S=$X/dd2.txt; hostil_corre c.img x 64 rw 'mas:\medio.bin=nuevo.bin|borra:\medio.bin|pon:\nuevo.bin=nuevo.bin|arbol'
  c=$(hostil_iguales $X/e.arbol 'medio.bin\|nuevo.bin')
  python3 -I $F/exfat.py mira $X/c.img --inicio 64 > $X/dd2.mira 2>&1
  grep -a 'en el mapa libre' $X/dd2.mira | head -3 >> $S
  if grep -aq -E '^pon: error al escribir|^pon .medio.bin: error' $S && grep -aq '^borra .medio.bin: 0' $S && grep -aq '^A .nuevo.bin|20000|' $S && [ $c = 0 ] && ! grep -aq 'en el mapa libre' $S; then
    ok "DD-2, exFAT: $(cut -c7- $X/h.txt): añadirle algo da error; borrarlo quita la entrada sin dar por libres los clusters de otros; los demás archivos, y uno nuevo, bien (y exfat.py no ve ningún cluster de nadie libre en el mapa)"
  else ko "DD-2, exFAT: $(grep -a -E '^pon|^borra' $S | tr '\n' ' '); $c archivos distintos"; fi
else ko "exFAT: exfat.py no hace el volumen"; fi
# ---- 4. NTFS (fsprueba/hazntfs.py: mkntfs y ntfs-3g)
if command -v mkntfs > /dev/null && command -v ntfs-3g > /dev/null && python3 -I $F/hazntfs.py $X/n.img 24 $X/n.esp --inicio 64 --pequeño --sin-cifrado > $X/n.haz 2>&1; then
  S=$X/n.arbol; hostil_corre n.img x 64 ro arbol
  hostil_nt() {        # caso nombre órdenes -> $S
    cp $X/n.img $X/c.img; python3 -I $F/hostil.py $1 $X/c.img "$2" > $X/h.txt
    S=$X/$1.txt; hostil_corre c.img x 64 rw "$3"
  }
  hostil_nt nt-sinletras grande.bin 'mas:\grande.bin=nuevo.bin|lista'
  if grep -aq -E '^pon: error al escribir|^pon .grande.bin: error|^pon .grande.bin: [0-9]+ octetos, cerrar FFFFFF' $S && grep -aq '^fin' $S && ! grep -aq COLGADO $S; then ok "DD-3, NTFS: $(cut -c7- $X/h.txt): escribir en él da error (antes, al cerrarlo, 4.294 millones de vueltas escribiendo memoria)"
  else ko "DD-3, NTFS: $(grep -a -m1 -E '^pon|COLGADO' $S) (código $r)"; fi
  hostil_nt nt-largoatr partido.bin 'ren:\partido.bin=\otro nombre.bin|lista'
  if grep -aq '^ren .partido.bin: FFFFFF' $S && grep -aq '^fin' $S && ! grep -aq COLGADO $S; then ok "DD-4, NTFS: $(cut -c7- $X/h.txt): cambiarle el nombre da error (antes, copiar casi 4 GB o no acabar)"
  else ko "DD-4, NTFS: $(grep -a -m1 -E '^ren|COLGADO' $S) (código $r)"; fi
  hostil_nt nt-reservado Documentos 'pon:\Documentos\nuevo.bin=nuevo.bin|md:\Documentos\otra|arbol'
  c=$(hostil_iguales $X/n.arbol 'nuevo.bin\|otra')
  if grep -aq '^pon .Documentos.nuevo.bin: error' $S && grep -aq '^md .Documentos.otra: FFFFFF' $S && [ $c = 0 ] && ! grep -aq '^ERROR' $S; then
    ok "DD-6, NTFS: $(cut -c7- $X/h.txt): crear en ella da error, y la carpeta (y todo lo demás) se sigue leyendo entera"
  else ko "DD-6, NTFS: $(grep -a -E '^pon|^md|^ERROR' $S | head -3 | tr '\n' ' '); $c archivos distintos"; fi
  # SS-1 (Claude 1, 20:32): lo reservado, MÁS que el registro (0x2000): libre_en daba de sobra
  cp $X/n.img $X/c.img; python3 -I $F/hostil.py nt-reservado $X/c.img Documentos 0x2000 > $X/h.txt
  S=$X/ss1.txt; hostil_corre c.img x 64 rw 'pon:\Documentos\nuevo.bin=nuevo.bin|pon:\Documentos\otro.bin=nuevo.bin|md:\Documentos\otra|arbol'
  c=$(hostil_iguales $X/n.arbol 'nuevo.bin\|otro.bin\|otra')
  if [ "$(grep -a -c -E '^pon .Documentos.*: error|^pon: error' $S)" -ge 2 ] && grep -aq '^md .Documentos.otra: FFFFFF' $S && [ $c = 0 ] && ! grep -aq '^ERROR\|COLGADO' $S; then
    ok "SS-1, NTFS: $(cut -c7- $X/h.txt): crear en ella da error, y todo se sigue leyendo igual"
  else ko "SS-1, NTFS: $(grep -a -E '^pon|^md|^ERROR|COLGADO' $S | head -3 | tr '\n' ' '); $c distintos"; fi
  hostil_nt nt-raizil Comprimidos 'md:\Comprimidos\nueva|pon:\Comprimidos\otro.bin=nuevo.bin|lista'
  if grep -aq '^md .Comprimidos.nueva: FFFFFF' $S && grep -aq -E '^pon .Comprimidos.otro.bin: error|^pon: error' $S && grep -aq '^fin' $S && ! grep -aq COLGADO $S; then ok "SS-2, NTFS: $(cut -c7- $X/h.txt): crear en ella da error (antes, «16 + il» daba la vuelta y «md» paraba el núcleo)"
  else ko "SS-2, NTFS: $(grep -a -m2 -E '^md|^pon|COLGADO' $S | tr '\n' ' ') (código $r)"; fi
  hostil_nt nt-desorden 'archivo número 0150 con nombre largo.txt' 'lista'
  if grep -aq '^ERROR entrada en .Muchos' $S && ! grep -aq -E 'TOPE|COLGADO' $S && grep -aq '^fin' $S; then ok "DD-5, NTFS: $(cut -c7- $X/h.txt | cut -c1-90)...: listar la carpeta acaba, con error (antes no acababa nunca)"
  else ko "DD-5, NTFS: $(grep -a -m1 -E 'ERROR|TOPE|COLGADO' $S) (código $r, $(grep -a -c '^A ' $S) líneas)"; fi
  hostil_nt nt-entrada0 'archivo número 0150 con nombre largo.txt' 'lista'
  if grep -aq '^ERROR entrada en .Muchos' $S && ! grep -aq -E 'TOPE|COLGADO' $S && grep -aq '^fin' $S; then ok "DD-9, NTFS: $(cut -c7- $X/h.txt | cut -c1-90)...: listar da error"
  else ko "DD-9, NTFS: $(grep -a -m1 -E 'ERROR|TOPE|COLGADO' $S) (código $r)"; fi
  # (Claude 1, 18:26) DD-5 en un disco sano: nombres que solo cambian en
  # mayúsculas o en letras no inglesas (con la $UpCase del volumen), en una
  # carpeta con el índice en árbol: se listan enteros, sin error
  local v=$X/nc.vol m=$X/nc.m
  rm -f $v; truncate -s 16M $v; mkdir -p $m
  if mkntfs -F -Q -q -c 4096 $v > /dev/null 2>&1 && ntfs-3g $v $m 2> /dev/null; then
    mkdir $m/Mezcla
    for k in $(seq -w 0 99); do for w in "ñandú" "Ñandú" "ÑANDÚ" "émile" "Émile" "árbol"; do : > "$m/Mezcla/$w $k.txt"; done; done
    for w in a A b B z Z ß ẞ é É ü Ü ç Ç ø Ø; do : > "$m/Mezcla/$w"; done
    fusermount -u $m 2> /dev/null || umount $m
    { head -c $((64 * 512)) /dev/zero; cat $v; } > $X/nc.img
    S=$X/nc.txt; hostil_corre nc.img x 64 ro lista
    k=$(grep -a -c '^A .Mezcla' $S)
    if [ $k = 616 ] && ! grep -aq -E '^ERROR|TOPE|COLGADO' $S; then ok "DD-5 en un NTFS sano (mkntfs y ntfs-3g): una carpeta con 616 nombres que solo cambian en mayúsculas o en letras no inglesas (ñ/Ñ, é/É, ß/ẞ, ø/Ø...) se lista entera, sin error"
    else ko "DD-5 en un NTFS sano: $k de 616 nombres; $(grep -a -m1 -E '^ERROR|TOPE|COLGADO' $S)"; fi
  else ko "NTFS de nombres mezclados: mkntfs o ntfs-3g no van"; fusermount -u $m 2> /dev/null; fi
else ko "NTFS: hazntfs.py no hace el volumen (¿mkntfs y ntfs-3g?): $(tail -2 $X/n.haz)"; fi
# ---- 5. ISO 9660
mkdir -p $X/iso1 $X/iso2; cp $X/src/*.* $X/iso1/; for k in $(seq 1 30); do echo $k > $X/iso1/arch$k.txt; done
if genisoimage -quiet -o $X/i.iso $X/iso1 2> /dev/null; then
  cp $X/i.iso $X/c.img; python3 -I $F/hostil.py iso-registro $X/c.img 0 > $X/h.txt
  S=$X/dd10.txt; hostil_corre c.img iso 0 ro lista
  if grep -aq '^ERROR entrada en' $S && grep -aq '^fin' $S; then ok "DD-10, ISO: $(cut -c8- $X/h.txt): listar la raíz da error (antes se saltaba el resto del sector sin decir nada)"
  else ko "DD-10, ISO: sin error ($(grep -a -c '^A ' $S) archivos)"; fi
  # [B] dos sesiones: la segunda en el 12000; sus descriptores, también en el 16
  echo segunda > $X/iso2/segunda.txt
  if genisoimage -quiet -C 0,12000 -M $X/i.iso -o $X/s2.iso $X/iso2 2> /dev/null; then
    python3 -I - $X/i.iso $X/s2.iso $X/m.iso <<'EOF'
import sys
a = bytearray(open(sys.argv[1], 'rb').read()); s = open(sys.argv[2], 'rb').read()
d = a + bytes(12000 * 2048 - len(a)) + s
d[16 * 2048:18 * 2048] = s[16 * 2048:18 * 2048]
open(sys.argv[3], 'wb').write(d)
EOF
    S=$X/b.txt; hostil_corre m.iso iso 0 ro lista
    if grep -aq '^A .SEGUNDA.TXT\|^A .segunda.txt' $S && grep -aqi '^A .medio.bin' $S && ! grep -aq '^ERROR' $S; then ok "[B] ISO de dos sesiones cuyo PVD solo cuenta la última (genisoimage -C 0,12000 -M): se lee, con lo de las dos"
    else ko "[B] ISO de dos sesiones: $(grep -a -m2 -E 'ERROR|monta' $S | tr '\n' ' ')"; fi
  else ko "[B]: genisoimage -M no hace la segunda sesión"; fi
else ko "ISO: genisoimage no hace el disco"; fi
# ---- 6. con el código de antes (HOSTIL_ANTES)
if [ -n "${HOSTIL_ANTES:-}" ]; then
  mkdir -p $X/antes/nucleo32
  for f in fat exfat ntfs ntfsesc iso nombres zonas; do git -C $AQUI show "$HOSTIL_ANTES:castel/nucleo32/$f.cas" > $X/antes/nucleo32/$f.cas || { ko "HOSTIL_ANTES=$HOSTIL_ANTES: sin $f.cas"; return; }; done
  if ! hostil_compila $X/antes/nucleo32 $X/antes/fs; then ko "el de $HOSTIL_ANTES no compila: $(head -3 $X/antes/fs/c.txt)"; return; fi
  local ordenes='pon:\nuevo archivo largo.bin=nuevo.bin|mas:\a.txt=nuevo.bin|md:\uno\nueva|pon:\uno\nueva\x.bin=nuevo.bin|borra:\medio.bin|pon:\y.bin=src/medio.bin|ren:\uno\dos\c.bin=\uno\ce.bin|libres|arbol'
  for f in f12.img f16.img f32.img e.img n.img; do
    [ -s $X/$f ] || continue
    for q in nuevo antes; do
      cp $X/$f $X/s-$q.img
      S=$X/s-$q.txt; BIN=$( [ $q = antes ] && echo $X/antes/fs/FATPRUEBA.BIN || echo $X/FATPRUEBA.BIN ) hostil_corre s-$q.img x 64 rw "$ordenes"
    done
    if cmp -s $X/s-nuevo.txt $X/s-antes.txt && cmp -s $X/s-nuevo.img $X/s-antes.img && grep -aq '^fin 0' $X/s-nuevo.txt; then
      ok "sano, $f: con el de $HOSTIL_ANTES, las mismas respuestas ($(grep -a -c '^A ' $X/s-nuevo.txt) archivos con su CRC) y la misma imagen, octeto a octeto, tras crear, añadir, borrar, carpetas y cambiar de nombre"
    else ko "sano, $f: distinto que con el de $HOSTIL_ANTES: $(diff $X/s-antes.txt $X/s-nuevo.txt | head -4 | tr '\n' ' ')"; fi
  done
fi

# ---- 7. dentro del sistema (QEMU): las muestras de Claude 1 (16/12, 18:26) con la 0.8.29
# paraban el núcleo (excepción 14), lo colgaban, no acababan un DIR o escribían detrás
# del volumen. Discos SATA con su tabla de particiones (los sanos de arriba, estropeados
# igual); ORDENES con la orden de cada muestra y después VER (el sistema sigue).
if [ "${HOSTIL_QEMU:-1}" = 1 ]; then
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN \
    && python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uordenes.cas -o $X/uo.asm > /dev/null 2>&1 && nasm -f bin $X/uo.asm -o $X/ORDENES.BIN \
    || { ko "QEMU: semilla.cas o uordenes.cas no compilan"; return; }
  hostil_qemu() {      # nombre imagen órdenes... -> $X/q-<nombre>.txt (en S)
    local n=$1 i=$2; shift 2
    ESCRIBE=1 SATA=$i ARRANQUE=ordenes MODULOS=$X/ORDENES.BIN timeout --foreground 240 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 M:\\\\>" "$@" ":pausa 2" "ver" ":pausa 3" > $X/q-$n.sal 2>&1
    tr -d '\r' < $X/q-$n.sal | iconv -f UTF-8 -t UTF-8 -c > $X/q-$n.txt; S=$X/q-$n.txt
  }
  hostil_vivo() { grep -aq "Intérprete de órdenes del anillo 3" $S && ! grep -aq "excepción\|^\*\*\* " $S; }
  # DD-1: FAT16, el primer cluster de A.TXT fuera del volumen; «echo hola >> c:\a.txt»
  if [ -s $X/f16.img ]; then
    cp $X/f16.img $X/qf.img; python3 -I $F/hostil.py mbr $X/qf.img 06 $(cat $X/f16.sec) 64 > /dev/null || { ko "QEMU: no se hace la tabla de particiones"; return; }; cp $X/qf.img $X/qf0.img
    python3 -I $F/hostil.py fat-primero $X/qf.img '\a.txt' > $X/h.txt; cp $X/qf.img $X/qf1.img
    hostil_qemu fatfuera $X/qf.img "echo hola >> c:\\a.txt" ":pausa 4"
    f=$(hostil_fuera $X/qf1.img $X/qf.img $(cat $X/f16.sec))
    if hostil_vivo && [ "${f#fuera: 0 }" != "$f" ]; then ok "QEMU, DD-1: FAT16 en un disco con particiones, $(cut -c7- $X/h.txt): «echo hola >> c:\\a.txt» no escribe nada fuera del volumen (la 0.8.29 escribía detrás, sin error) y el sistema sigue"
    else ko "QEMU, DD-1: $f; $(grep -a -m2 -i 'a.txt\|excepción' $S | tr '\n' ' ')"; fi
  fi
  # DD-2 (Claude 1, 19:24): exFAT, un archivo seguido que dice medir más que el volumen;
  # «echo hola >> c:\medio.bin» (la 0.8.29: «el disco falla» y el disco quedaba vacío,
  # 929 sectores a cero). Luego, el disco, mirado con el arnés
  if [ -s $X/e.img ]; then
    cp $X/e.img $X/qe.img; python3 -I $F/hostil.py ex-largo $X/qe.img medio.bin > $X/h.txt
    hostil_qemu exmal $X/qe.img "echo hola >> c:\\medio.bin" ":pausa 4" "dir c:\\" ":pausa 2"
    hostil_vivo; k=$?
    S=$X/q-exmal.arbol; hostil_corre qe.img x 64 ro arbol
    c=$(hostil_iguales $X/e.arbol 'medio.bin')
    if [ $k = 0 ] && [ $c = 0 ]; then ok "QEMU, DD-2: $(cut -c7- $X/h.txt): «echo hola >> c:\\medio.bin» no escribe, y los demás archivos siguen enteros (la 0.8.29 dejaba el disco vacío)"
    else ko "QEMU, DD-2: $c archivos distintos del sano; $(grep -a -m1 'excepción' $X/q-exmal.txt)"; fi
  fi
  if [ -s $X/n.img ]; then
    # sano: lo mismo va bien
    cp $X/n.img $X/qn.img
    hostil_qemu sano $X/qn.img "ren c:\\partido.bin otro.bin" ":pausa 4" "dir c:\\muchos" ":pausa 15"
    if hostil_vivo && [ "$(grep -a -c 'archivo n.mero 0[0-9]* con nombre largo' $S)" -ge 300 ] && ! grep -aq "No puedo llamar" $S; then ok "QEMU, NTFS sano: REN y «dir c:\\muchos» (300 archivos) van bien"
    else ko "QEMU, NTFS sano: $(grep -a -c 'archivo n.mero' $S) de 300 en DIR; $(grep -a -m1 'No puedo\|excepción' $S)"; fi
    # DD-4: el largo del $DATA en 0x18 (la 0.8.29: excepción 14) y en 0 (se colgaba)
    for L in 0x18 0x0; do
      cp $X/n.img $X/qn.img; python3 -I $F/hostil.py nt-largoatr $X/qn.img partido.bin $L > $X/h.txt
      hostil_qemu ren$L $X/qn.img "ren c:\\partido.bin otro.bin" ":pausa 6"
      if hostil_vivo && grep -aq "^No puedo llamar otro.bin a c:.partido.bin" $S; then ok "QEMU, DD-4: $(cut -c7- $X/h.txt): «ren c:\\partido.bin otro.bin» da error y el sistema sigue (la 0.8.29: $( [ $L = 0x0 ] && echo 'se colgaba' || echo 'excepción 14'))"
      else ko "QEMU, DD-4 con el largo $L: $(grep -a -m2 'No puedo\|excepción\|ren c' $S | tr '\n' ' ')"; fi
    done
    # DD-3: $FILE_NAME de 0 letras; «echo hola >> c:\grande.bin» (la 0.8.29: excepción 14 al cerrarlo)
    cp $X/n.img $X/qn.img; python3 -I $F/hostil.py nt-sinletras $X/qn.img grande.bin > $X/h.txt
    hostil_qemu nt0 $X/qn.img "echo hola >> c:\\grande.bin" ":pausa 6"
    if hostil_vivo; then ok "QEMU, DD-3: $(cut -c7- $X/h.txt): «echo hola >> c:\\grande.bin» y el sistema sigue (la 0.8.29: excepción 14)"
    else ko "QEMU, DD-3: $(grep -a -m2 'excepción\|grande' $S | tr '\n' ' ')"; fi
    # DD-6 (Claude 1, 19:24): lo reservado del registro de una carpeta, cambiado; cuatro
    # archivos nuevos en ella (la 0.8.29: los dos primeros «bien», los otros error y la
    # carpeta ya no se abría: se perdía lo que tenía). Luego, el disco, mirado con el arnés
    cp $X/n.img $X/qn.img; python3 -I $F/hostil.py nt-reservado $X/qn.img Documentos > $X/h.txt
    hostil_qemu ntasig $X/qn.img "echo uno > c:\\Documentos\\n1.txt" ":pausa 2" "echo dos > c:\\Documentos\\n2.txt" ":pausa 2" \
      "echo tres > c:\\Documentos\\n3.txt" ":pausa 2" "echo cuatro > c:\\Documentos\\n4.txt" ":pausa 2" "dir c:\\Documentos" ":pausa 3"
    hostil_vivo; k=$?
    S=$X/q-ntasig.arbol; hostil_corre qn.img x 64 ro arbol
    c=$(hostil_iguales $X/n.arbol 'Documentos.n[1-4].txt')
    if [ $k = 0 ] && [ $c = 0 ] && ! grep -aq '^ERROR' $S; then ok "QEMU, DD-6: $(cut -c7- $X/h.txt): cuatro archivos nuevos en ella, y después el disco entero se lee igual que el sano (la carpeta y lo suyo, enteros; la 0.8.29 la dejaba sin abrir)"
    else ko "QEMU, DD-6: $c archivos distintos del sano; $(grep -a -m1 '^ERROR\|excepción' $S $X/q-ntasig.txt)"; fi
    # SS-2 (Claude 1, 20:32): el $INDEX_ROOT de C:\COMPRIMIDOS dice medir FFFFFFF8h;
    # «md c:\comprimidos\nueva» (la 0.8.29: excepción 14, el núcleo se para)
    cp $X/n.img $X/qn.img; python3 -I $F/hostil.py nt-raizil $X/qn.img Comprimidos > $X/h.txt
    hostil_qemu raiz50 $X/qn.img "md c:\\comprimidos\\nueva" ":pausa 4"
    if hostil_vivo; then ok "QEMU, SS-2: $(cut -c7- $X/h.txt): «md c:\\comprimidos\\nueva» y el sistema sigue (la 0.8.29: excepción 14)"
    else ko "QEMU, SS-2: $(grep -a -m2 'excepción\|nueva' $S | tr '\n' ' ')"; fi
    # DD-5: una entrada desordenada en C:\MUCHOS; «dir c:\muchos» (la 0.8.29 no acababa)
    cp $X/n.img $X/qn.img; python3 -I $F/hostil.py nt-desorden $X/qn.img 'archivo número 0150 con nombre largo.txt' > $X/h.txt
    hostil_qemu nt64 $X/qn.img "dir c:\\muchos" ":pausa 20"
    k=$(grep -a -c 'archivo n.mero' $S)
    if hostil_vivo && [ $k -le 300 ]; then ok "QEMU, DD-5: una entrada desordenada en C:\\MUCHOS: «dir c:\\muchos» acaba ($k nombres; la 0.8.29 repetía sin fin) y el sistema sigue"
    else ko "QEMU, DD-5: $k nombres en DIR; $(grep -a -m1 'excepción' $S)"; fi
  fi
fi
}
