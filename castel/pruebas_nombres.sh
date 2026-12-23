# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_nombres.sh - (NOMBRES-DISCO) la parte 96 de pruebas.sh
# (SOLO=nombres), que lee este archivo («.»): la función parte_nombres, con
# los ayudantes de pruebas.sh (ok, ko, mira, miracap) y sus carpetas ($AQUI,
# $P, $G).
#
# Un disco preparado a mano puede traer entradas que se llamen
# «..\..\FUERA.TXT», «..\..\HISPA\X.BIN», «A\B», «a/b», «c:d», con ? * " < > |,
# con letras de control, acabadas en punto o en espacio... Antes el núcleo
# las daba tal cual a los programas, y quien copiaba la carpeta (COPY, Mi
# equipo) pegaba ese nombre detrás de la carpeta de destino y escribía FUERA
# de ella (C:\FUERA.TXT y C:\CARPMALA al copiar a C:\DEST). Ahora no se dan
# (fat.cas, leer_entrada_larga; nombres.cas, nombre_de_disco_vale). Los discos,
# hechos a mano con fsprueba/nombresmalos.py: una FAT32 escrita octeto a
# octeto, un exFAT (fsprueba/exfat.py), un NTFS (mkntfs y ntfs-3g, si están) y
# dos ISO 9660 (genisoimage: Rock Ridge, y Joliet con los nombres cambiados
# en la imagen). En cada uno, \MALOS\DENTRO (los malos entre cuatro buenos) y
# \NORMAL (nombres largos de verdad: tildes, eñes, espacios, comas).
#   1. en Linux, con corre32 y fsprueba/fatprueba.cas (fat.cas entero): lo
#      que dan las llamadas 28 y 12 de \MALOS\DENTRO (solo los buenos, y el
#      «.» y el «..» de verdad de la FAT), el apunte (uno por carpeta
#      abierta), \NORMAL (todo, como siempre), el árbol entero, y en la FAT
#      forma_de_ruta y nombre_de_ruta;
#   2. dentro del sistema (QEMU), sin escritorio: DIR y COPY de cada unidad
#      (D: FAT32, E: exFAT, F: NTFS, y los dos CD) a C:; fuera de la carpeta
#      de destino no se crea nada, y \NORMAL se copia entera, con sus nombres;
#   3. en el escritorio: Mi equipo enseña solo los buenos y, al copiar la
#      carpeta entera a C:\DEST (Control+C, Control+V), no crea nada fuera.
# Con NOMBRES_QEMU=0, solo lo de Linux (1).
parte_nombres() {
echo "== (NOMBRES-DISCO) Hispa-Pentium: los nombres que no valen de un disco preparado no se dan (FAT32, exFAT, NTFS, ISO 9660) =="
local X=$P/nombres F=$AQUI/nucleo32/fsprueba S v que cl n k u l esp hay_ntfs=no hay_iso=no antes ahora dest malos
rm -rf $X; mkdir -p $X/fs $G
export MTOOLS_SKIP_CHECK=1
# ---- los discos ----
if ! python3 -I $F/nombresmalos.py fat $X/fat32.img > $X/haz.txt 2>&1; then ko "nombresmalos.py no hace la FAT32: $(tail -1 $X/haz.txt)"; return; fi
python3 -I $F/nombresmalos.py arbol $X/arbol >> $X/haz.txt 2>&1 && python3 -I $F/nombresmalos.py arbolj $X/arbolj >> $X/haz.txt 2>&1 \
  && python3 -I $F/exfat.py haz $X/exfat.img 16 $X/arbol >> $X/haz.txt 2>&1 || { ko "no se hace el exFAT con los nombres malos: $(tail -1 $X/haz.txt)"; return; }
if command -v mkntfs > /dev/null && command -v ntfs-3g > /dev/null && command -v fusermount > /dev/null; then
  truncate -s 16M $X/ntfs.img && mkntfs -F -Q -q -c 4096 -L MALOS $X/ntfs.img > $X/mkntfs.txt 2>&1 && mkdir -p $X/mnt && ntfs-3g $X/ntfs.img $X/mnt >> $X/mkntfs.txt 2>&1 \
    && cp -r $X/arbol/. $X/mnt/ && fusermount -u $X/mnt && hay_ntfs=si
  [ $hay_ntfs = si ] || { mountpoint -q $X/mnt && fusermount -u $X/mnt; ko "no se hace el NTFS con los nombres malos: $(tail -1 $X/mkntfs.txt)"; }
else echo "  (sin mkntfs, ntfs-3g o fusermount: los nombres malos no se prueban en NTFS)"; fi
if command -v genisoimage > /dev/null; then
  genisoimage -quiet -R -U -o $X/rr.iso $X/arbol > $X/iso.txt 2>&1 && genisoimage -quiet -J -joliet-long -o $X/joliet.iso $X/arbolj >> $X/iso.txt 2>&1 \
    && python3 -I $F/nombresmalos.py joliet $X/joliet.iso >> $X/iso.txt 2>&1 && hay_iso=si
  [ $hay_iso = si ] || ko "no se hacen las ISO con los nombres malos: $(tail -1 $X/iso.txt)"
else echo "  (sin genisoimage: los nombres malos no se prueban en ISO 9660)"; fi

# ---- 1. en Linux: fat.cas entero sobre cada imagen ----
mkdir -p $X/fs; cp $F/*.cas $X/fs/
cp $AQUI/nucleo32/fat.cas $AQUI/nucleo32/exfat.cas $AQUI/nucleo32/ntfs.cas $AQUI/nucleo32/ntfsesc.cas $AQUI/nucleo32/iso.cas $AQUI/nucleo32/nombres.cas $AQUI/nucleo32/zonas.cas $X/fs/
if ! (cd $X/fs && nice python3 -I $AQUI/ccastel.py fatprueba.cas -I $AQUI/nucleo32 -o fp.asm > c.txt 2>&1 && nice nasm -f bin fp.asm -o FATPRUEBA.BIN); then ko "fatprueba no compila: $(head -3 $X/fs/c.txt)"; return; fi
nombres_corre() {      # imagen (de $X), clase (x o iso), órdenes -> $S (en UTF-8)
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "$(basename $1)|$2|0|ro|$3" 2>&1 | iconv -f CP437 -t UTF-8 > $S
  [ ${PIPESTATUS[0]} = 124 ] && echo "COLGADO (60 s)" >> $S
  return 0
}
# los nombres largos (o los cortos, con dircorto:) que da una orden dir:, ordenados, en una línea
nombres_dados() { sed -n 's/^E \(.*\)|[DA]|[0-9]*$/\1/p' $S | sed 's/^[^|]*|//' | LC_ALL=C sort | tr '\n' '|'; }
for v in fat32:x:FAT32 exfat:x:exFAT ntfs:x:NTFS rr:iso:"ISO 9660 con Rock Ridge" joliet:iso:"ISO 9660 con Joliet"; do
  que=${v##*:}; cl=${v#*:}; cl=${cl%%:*}; v=${v%%:*}
  case $v in ntfs) [ $hay_ntfs = si ] || continue ;; rr|joliet) [ $hay_iso = si ] || continue ;; esac
  l=$X/$v.img; [ $cl = iso ] && l=$X/$v.iso
  S=$X/l-$v-malos.txt
  nombres_corre $l $cl "dir:\\MALOS\\DENTRO"
  # lo que tiene que verse: los buenos (y en la FAT, el «.» y el «..» de verdad
  # y «cero», el nombre largo cortado en su cero; en un CD, «acaba en punto.»
  # es «acaba en punto», como «LEEME.» es «LEEME»: iso.cas)
  case $v in
    fat32) esp=".|..|A|Otro bueno con eñe.txt|bueno.txt|cero|último de la lista.txt|" ;;
    rr|joliet) esp="A|Otro bueno con eñe.txt|acaba en punto|bueno.txt|último de la lista.txt|" ;;
    *) esp="A|Otro bueno con eñe.txt|bueno.txt|último de la lista.txt|" ;;
  esac
  n=$(nombres_dados)
  if [ "$n" = "$esp" ] && ! grep -q "^ERROR\|COLGADO" $S; then ok "$que: de \\MALOS\\DENTRO (los nombres malos entre los buenos) la llamada 28 da solo los buenos, también el que va detrás de todos los malos: ${esp%|}"
  else ko "$que: de \\MALOS\\DENTRO se da «$n» y tenía que ser «$esp»"; fi
  if [ "$(grep -c '^nombres: una carpeta del volumen 0 .* trae entradas con nombres que no valen: no se dan$' $S)" = 1 ]; then ok "$que: se apunta una vez (una carpeta abierta) que trae nombres que no valen"
  else ko "$que: el apunte de los nombres que no valen no sale una vez: $(grep -c '^nombres: ' $S)"; fi
  # sin pedir el nombre largo (la llamada 12): tampoco
  nombres_corre $l $cl "dircorto:\\MALOS\\DENTRO"
  k=$(sed -n 's/^E \(.*\)|[DA]|[0-9]*$/\1/p' $S | grep -c .)
  if [ "$k" = "$(echo -n "$esp" | tr -cd '|' | wc -c)" ] && ! sed -n 's/^E \(.*\)|[DA]|[0-9]*$/\1/p' $S | grep -q '[\\/:*?"<>|]\|<[0-9A-F][0-9A-F]>'; then ok "$que: sin pedir el nombre largo (la llamada 12), las mismas $k entradas, con sus nombres cortos"
  else ko "$que: la llamada 12 da $k entradas de \\MALOS\\DENTRO: $(sed -n 's/^E \(.*\)|[DA]|[0-9]*$/\1/p' $S | tr '\n' ' ')"; fi
  # un disco normal: todo, como siempre
  nombres_corre $l $cl "dir:\\NORMAL"
  esp=".oculto|Año nuevo.txt|Carta número 1.txt|LEEME.TXT|Música española|Un nombre bastante más largo de lo normal, con comas y (paréntesis).txt|a+b c.txt|dos..puntos.txt|notas.txt|"
  [ $v = fat32 ] && esp=".|..|$esp"
  n=$(nombres_dados)
  if [ "$n" = "$esp" ] && ! grep -q "^nombres: \|^ERROR\|COLGADO" $S; then ok "$que: \\NORMAL (nombres largos con tildes, eñes, espacios, comas, dos puntos seguidos y uno que empieza por punto) se ve entera, como siempre, y sin apunte"
  else ko "$que: de \\NORMAL se da «$n» y tenía que ser «$esp»"; fi
  # el árbol entero: lo que se ve se abre y se lee; nada de lo malo
  nombres_corre $l $cl "arbol"
  case $v in fat32|rr|joliet) k=18 ;; *) k=17 ;; esac
  if [ "$(grep -c '^A ' $S)" = $k ] && [ "$(grep -c '^D ' $S)" = 7 ] && ! grep -q "^ERROR\|HONDO\|TOPE\|COLGADO" $S && ! grep '^[AD] ' $S | grep -q 'FUERA.TXT.*FUERA\|\\\.\.\|CARPMALA.*CARPMALA\|[:*?"<>]'; then
    ok "$que: el árbol entero: $k archivos y 7 carpetas, todos se abren y se leen; ninguno de los malos"
  else ko "$que: el árbol entero no es el que tenía que ser ($(grep -c '^A ' $S) archivos, $(grep -c '^D ' $S) carpetas): $(grep '^ERROR\|HONDO\|TOPE' $S | head -2 | tr '\n' ' ')"; fi
done
# la FAT: la forma de la ruta (los permisos) y el nombre de verdad (la carpeta de trabajo)
S=$X/l-forma.txt
nombres_corre $X/fat32.img x "forma:\\MALOS\\DENTRO\\largo bueno de corto malo.txt|forma:\\malos\\dentro\\bueno.txt|forma:\\NORMAL\\a+b c.txt|nombre:\\normal\\MSIC~8|nombre:\\MALOS\\DENTRO\\CARP~32.CAR|nombre:\\MALOS\\DENTRO\\A"
mira "FAT32: forma_de_ruta (los permisos) no da por forma un nombre corto con «/» (antes, \\MALOS\\DENTRO\\M/L.TXT: un trozo que parecían dos); las de los demás, como siempre" \
  "^forma .MALOS.DENTRO.largo bueno de corto malo.txt: no$" "^forma .malos.dentro.bueno.txt: .MALOS.DENTRO.BUEN~10.TXT$" "^forma .NORMAL.a+b c.txt: .NORMAL.ABCT~4.TXT$"
mira "FAT32: nombre_de_ruta (la carpeta de trabajo) no da el nombre largo «..\\..\\CARPMALA» de una carpeta; los de las demás, como siempre" \
  "^nombre .normal.MSIC~8: .NORMAL.Música española$" "^nombre .MALOS.DENTRO.CARP~32.CAR: no$" "^nombre .MALOS.DENTRO.A: .MALOS.DENTRO.A$"

# ---- (ND-1, ND-2, ND-3, auditoría de Claude 1 del 22/12/2026) ----
# ND-1: el núcleo lleva la cuenta de las que no da en cada carpeta abierta (para que DIR y Mi equipo lo digan)
malos=0; antes=
for v in fat32:x:28 exfat:x:18 ntfs:x:18 rr:iso:17 joliet:iso:13; do
  k=${v##*:}; cl=${v#*:}; cl=${cl%%:*}; v=${v%%:*}
  case $v in ntfs) [ $hay_ntfs = si ] || continue ;; rr|joliet) [ $hay_iso = si ] || continue ;; esac
  l=$X/$v.img; [ $cl = iso ] && l=$X/$v.iso
  S=$X/l-$v-cuenta.txt
  nombres_corre $l $cl "dirs:\\MALOS\\DENTRO|dirs:\\NORMAL"
  antes="$antes $v:$(grep -A1 '^dir .MALOS.DENTRO: ' $S | sed -n 's/^  saltadas //p')"
  grep -A1 '^dir .MALOS.DENTRO: ' $S | grep -q "^  saltadas $k$" || malos=$((malos + 1))
  grep -A1 '^dir .NORMAL: ' $S | grep -q 'saltadas' && malos=$((malos + 1))
done
if [ $malos = 0 ]; then ok "(ND-1) el núcleo cuenta las entradas que no da de cada carpeta abierta (\\MALOS\\DENTRO:$antes) y en \\NORMAL, ninguna"
else ko "(ND-1) la cuenta de las entradas que no se dan no es la que tenía que ser:$antes"; fi
# ND-2: un CD sin Joliet ni Rock Ridge: «LEEME.;1» y «FILE.TXT;1» se dan como LEEME y FILE.TXT (no se esconden por su punto final)
if [ $hay_iso = si ]; then
  mkdir -p $X/plano/SUB; echo "soy leeme" > $X/plano/LEEME; echo "soy file" > $X/plano/FILE.TXT; echo "soy readme" > $X/plano/SUB/README
  genisoimage -quiet -o $X/plano.iso $X/plano > $X/plano.txt 2>&1
  S=$X/l-plano.txt
  nombres_corre $X/plano.iso iso "dirs:\\|dirs:\\SUB|lee:\\LEEME|lee:\\SUB\\README|lee:\\FILE.TXT"
  if LC_ALL=C grep -aq 'LEEME\.;1' $X/plano.iso && LC_ALL=C grep -aq 'README\.;1' $X/plano.iso && ! grep -q saltadas $S; then
    mira "(ND-2) un CD sin Joliet ni Rock Ridge: «LEEME.;1», «README.;1» y «FILE.TXT;1» se dan como LEEME, README y FILE.TXT (sin «;1» ni el punto final), y se abren" \
      "^E LEEME|LEEME|A|10|" "^E FILE\.TXT|FILE\.TXT|A|9|" "^E README|README|A|11|" "^lee .LEEME: \[soy leeme\]$" "^lee .SUB.README: \[soy readme\]$" "^lee .FILE\.TXT: \[soy file\]$"
  else ko "(ND-2) el CD sin Joliet: no lleva «LEEME.;1» (la prueba no prueba nada) o se salta alguna entrada: $(grep 'saltadas\|^E ' $S | tr '\n' ' ')"; fi
fi
# ND-3: el tope de entradas saltadas (65.536 por carpeta abierta): una carpeta
# con 70.000 nombres malos no se recorre entera con el cerrojo tomado. En la
# FAT una carpeta no pasa de 65.536 entradas (ya se cortaba): se prueba en
# exFAT; y en la FAT, 60.000 malas y la buena de detrás, que se da
mkdir -p $X/muchos/MUCHOS
python3 -I -c "
for k in range(70000): open('$X/muchos/MUCHOS/m%05d?.txt' % k, 'w').close()
open('$X/muchos/MUCHOS/zbueno.txt', 'w').write('soy el bueno de detras\r\n')"
if python3 -I $F/exfat.py haz $X/muchos.img 32 $X/muchos > $X/muchos.txt 2>&1 && python3 -I $F/nombresmalos.py fatmuchos $X/fatmuchos.img 60000 >> $X/muchos.txt 2>&1; then
  S=$X/l-muchos.txt
  nombres_corre $X/muchos.img x "dirs:\\MUCHOS|lee:\\MUCHOS\\zbueno.txt|lee:\\MUCHOS\\m00001_.txt"
  mira "(ND-3) exFAT, una carpeta con 70.000 nombres malos: a las 65.536 saltadas se deja de leer (MAL, y se apunta); el bueno se abre por su nombre y los malos no" \
    "^nombres: una carpeta del volumen 0 trae 65536 entradas o más con nombres que no valen: se deja de leer$" "^ERROR entrada en .MUCHOS: FFFFFFFC$" "^dir .MUCHOS: 0 entradas$" "^  saltadas 65536$" \
    "^lee .MUCHOS.zbueno\.txt: \[soy el bueno de detras\]$" "^lee .MUCHOS.m00001_\.txt: error FFFFFFFF$"
  S=$X/l-fatmuchos.txt
  nombres_corre $X/fatmuchos.img x "dirs:\\MUCHOS|dirs:\\POCAS"
  mira "(ND-3, ND-1) FAT32, 60.000 nombres malos y uno bueno detrás: el bueno se da (el tope no corta antes de tiempo), con su cuenta; y en \\POCAS, tres saltadas entre dos buenas" \
    "^E BUENO\.TXT|BUENO\.TXT|A|24|" "^dir .MUCHOS: 3 entradas$" "^  saltadas 60000$" "^E UNO\.TXT|UNO\.TXT|A|5|" "^E DOS\.TXT|DOS\.TXT|A|5|" "^dir .POCAS: 4 entradas$" "^  saltadas 3$"
else ko "(ND-3) no se hacen los discos con muchos nombres malos: $(tail -1 $X/muchos.txt)"; fi
rm -rf $X/muchos

[ "${NOMBRES_QEMU:-1}" = 0 ] && { echo "  (NOMBRES_QEMU=0: sin las sesiones en QEMU)"; return; }
# ---- 2. dentro del sistema, sin escritorio: DIR y COPY ----
if ! (python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > $X/c.txt 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN); then ko "no se compila el núcleo: $(tail -3 $X/c.txt)"; return; fi
if ! $AQUI/nucleo32/disco.sh $X/c.img 16 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco C:: $(tail -1 $X/disco.txt)"; return; fi
mmd -i $X/c.img ::DEST
mdir -b -i $X/c.img :: | LC_ALL=C sort > $X/raiz-antes.txt
# D: FAT32, E: exFAT, F: NTFS (si lo hay), en un disco SATA con tabla de particiones; los CD, por IDE
u="$X/fat32.img:0c $X/exfat.img:07"; [ $hay_ntfs = si ] && u="$u $X/ntfs.img:07"
python3 -I $F/hazdisco.py $X/d.img $u > $X/hazdisco.txt 2>&1
u="D E"; [ $hay_ntfs = si ] && u="$u F"
l=
if [ $hay_iso = si ]; then
  l="-drive id=cd1,file=$X/joliet.iso,media=cdrom,if=none -device ide-cd,drive=cd1,bus=ide.1,unit=0 -drive id=cd2,file=$X/rr.iso,media=cdrom,if=none -device ide-cd,drive=cd2,bus=ide.1,unit=1"
  if [ $hay_ntfs = si ]; then u="$u G H"; else u="$u F G"; fi
fi
ORD=()
for k in $u; do
  ORD+=("dir $k:\\MALOS\\DENTRO" "md C:\\DEST\\S$k" "copy $k:\\MALOS\\DENTRO\\*.* C:\\DEST\\S$k" "md C:\\N$k" "copy $k:\\NORMAL\\*.* C:\\N$k" "dir $k:\\NORMAL")
done
cp $X/c.img $X/c2.img
S=$X/q.sal
ESCRIBE=1 DISCO=$X/c.img SATA=$X/d.img MAQUINA=pc ARRANQUE=ordenes MODULOS= MEMORIA=64 QEMU_MAS="$l" timeout --foreground 900 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 C:\\\\>" \
  "${ORD[@]}" salir disco apagar 2>&1 | tr -d '\r' > $S
n=$(echo $u | wc -w)
if [ "$(grep -c '^ Directorio de [D-H]:.MALOS.DENTRO$' $S)" = $n ] && ! grep -q 'FUERA\|CARPMALA\|X\.BIN\|que?\|est\*\.txt\|comi"\|men<or\|may>or\|tu|bo\|trol\.txt\|del\.txt\|acaba en espacio\|largo bueno de corto\|F\\G\|X:Y\|P?Q\|  c:d$\|  A\\B$\|  a/b$' $S; then
  ok "DIR de \\MALOS\\DENTRO en las $n unidades ($u: FAT32, exFAT$([ $hay_ntfs = si ] && echo ', NTFS')$([ $hay_iso = si ] && echo ', CD con Joliet y CD con Rock Ridge')): ninguno de los nombres malos sale"
else ko "DIR de \\MALOS\\DENTRO: salen nombres malos (o falta alguna unidad: $(grep -c '^ Directorio de [D-H]:.MALOS.DENTRO$' $S) de $n): $(grep -m 3 'FUERA\|CARPMALA\|X\.BIN\|que?\|men<or\|tu|bo' $S | tr '\n' ' ')"; fi
if [ "$(grep -c 'Otro bueno con eñe\.txt$' $S)" -ge $((n * 2)) ] && [ "$(grep -c 'último de la lista\.txt$' $S)" -ge $((n * 2)) ] && [ "$(grep -c '^[D-H]:.MALOS.DENTRO.bueno\.txt$' $S)" = $n ]; then ok "y los buenos salen en las $n (también el que va detrás de todos los malos), en DIR y al copiar"
else ko "DIR de \\MALOS\\DENTRO: faltan los buenos («último de la lista.txt» sale $(grep -c 'último de la lista\.txt$' $S) veces; tenían que ser $((n * 2)) o más)"; fi
if [ "$(grep -c '^[0-9]* archivos de esta carpeta no se enseñan: sus nombres no valen aquí\.$' $S)" = $n ] && grep -q '^28 archivos de esta carpeta no se enseñan' $S && grep -q '^18 archivos de esta carpeta no se enseñan' $S; then
  ok "(ND-1) DIR lo dice en las $n unidades: «N archivos de esta carpeta no se enseñan: sus nombres no valen aquí.» (28 en la FAT32, 18 en exFAT); en \\NORMAL no dice nada"
else ko "(ND-1) DIR no dice cuántos archivos no enseña (sale $(grep -c 'archivos de esta carpeta no se enseñan' $S) veces; tenían que ser $n)"; fi
if [ "$(grep -c '^nombres: una carpeta del volumen [0-9]* (la lee ORDENES.BIN) trae entradas con nombres que no valen: no se dan$' $S)" -ge $((n * 2)) ]; then ok "el núcleo lo apunta en la serie, una vez por carpeta abierta (DIR y COPY, en las $n unidades)"
else ko "el apunte de los nombres que no valen sale $(grep -c '^nombres: una carpeta' $S) veces (tenían que ser $((n * 2)) o más)"; fi
# COPY: lo copiado, y nada fuera de la carpeta de destino
mdir -b -i $X/c.img :: | LC_ALL=C sort > $X/raiz-despues.txt
esp=$(for k in $u; do echo "::/N$k/"; done; echo "::/AZAR.SEM")
if [ "$(LC_ALL=C comm -13 $X/raiz-antes.txt $X/raiz-despues.txt | grep -v '^::/N[D-H]/$\|^::/AZAR.SEM$' | wc -l)" = 0 ] && [ "$(LC_ALL=C comm -23 $X/raiz-antes.txt $X/raiz-despues.txt | wc -l)" = 0 ] \
   && [ "$(mdir -b -i $X/c.img ::DEST | grep -vc '^::/DEST/S[D-H]/$')" = 0 ] && [ "$(mdir -b -i $X/c.img ::DEST | grep -c .)" = $n ]; then
  ok "COPY $u:\\MALOS\\DENTRO\\*.* a C:\\DEST\\S?: en la raíz de C: no aparece nada (ni FUERA.TXT, ni CARPMALA, ni HISPA) y en C:\\DEST solo están las $n carpetas de destino"
else ko "COPY ha creado algo fuera de la carpeta de destino: en la raíz, $(LC_ALL=C comm -13 $X/raiz-antes.txt $X/raiz-despues.txt | tr '\n' ' '); en DEST, $(mdir -b -i $X/c.img ::DEST | tr '\n' ' ')"; fi
malos=0
for k in $u; do
  dest=$(mdir -b -i $X/c.img ::DEST/S$k 2> /dev/null | grep -c '/bueno\.txt$\|/último de la lista\.txt$\|/Otro bueno con eñe\.txt$')
  [ "$dest" = 3 ] || malos=$((malos + 1))
  # ni carpetas dentro, ni más archivos que los buenos (4 con «cero» o «acaba en punto»)
  dest=$(mdir -b -i $X/c.img ::DEST/S$k 2> /dev/null | grep -c .)
  [ "$dest" = 3 ] || [ "$dest" = 4 ] || malos=$((malos + 1))
done
if [ $malos = 0 ]; then ok "en cada carpeta de destino, los buenos y nada más (bueno.txt, «Otro bueno con eñe.txt», «último de la lista.txt»; en la FAT, «cero»; en los CD, «acaba en punto»)"
else ko "en las carpetas de destino no están justo los buenos: $(mdir -/ -b -i $X/c.img ::DEST | tr '\n' ' ')"; fi
# \NORMAL, copiada entera: ocho archivos con su nombre y lo que llevan
malos=0
for k in $u; do
  [ "$(mdir -b -i $X/c.img ::N$k 2> /dev/null | grep -c .)" = 8 ] || malos=$((malos + 1))
  mtype -i $X/c.img "::N$k/Un nombre bastante más largo de lo normal, con comas y (paréntesis).txt" 2> /dev/null | LC_ALL=C grep -aq "^soy Un nombre bastante m.s largo de lo normal, con comas y (par.ntesis).txt" || malos=$((malos + 1))
  mtype -i $X/c.img "::N$k/Año nuevo.txt" 2> /dev/null | LC_ALL=C grep -aq "^soy A.o nuevo.txt" || malos=$((malos + 1))
  mtype -i $X/c.img "::N$k/dos..puntos.txt" 2> /dev/null | grep -q "^soy dos..puntos.txt" || malos=$((malos + 1))
done
if [ $malos = 0 ] && [ "$(grep -c '^ *8 archivo(s) copiado(s)\.$' $S)" = $n ] && [ "$(grep -c 'Un nombre bastante más largo de lo normal, con comas y (paréntesis)\.txt$' $S)" -ge $((n * 2)) ] && [ "$(grep -c 'Música española$' $S)" = $n ]; then
  ok "\\NORMAL de las $n unidades, con COPY a C: y con DIR: los ocho archivos, con su nombre largo (tildes, eñes, espacios, comas) y lo que llevan; y la carpeta «Música española»"
else ko "\\NORMAL no se copia o no se ve entera ($malos fallos; «8 archivo(s) copiado(s)» sale $(grep -c '^ *8 archivo(s) copiado(s)\.$' $S) veces de $n)"; fi
if grep -q "; archivos abiertos: 0$" $S && grep -q "^\[código 5\]" $S; then ok "al acabar no queda ningún archivo abierto y el sistema se apaga bien"; else ko "la sesión no acaba bien: $(tail -n 2 $S | tr '\n' ' ')"; fi

# ---- 3. el escritorio: Mi equipo ----
mdir -b -i $X/c2.img :: | LC_ALL=C sort > $X/raiz2-antes.txt
S=$X/e.sal
CAPTURAS=$G MEMORIA=128 ESCRIBE=1 DISCO=$X/c2.img SATA=$X/d.img MODULOS= ARRANQUE=escritorio timeout --foreground 600 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 90 1 escritorio: en marcha" ":pausa 6" \
  ":tecla meta_l-r" ":pausa 1" ":escribe equipo D:\\MALOS\\DENTRO" ":tecla ret" ":pausa 6" ":raton 400 488" ":captura nm1" \
  ":tecla f4" ":escribe E:\\MALOS\\DENTRO" ":tecla ret" ":pausa 4" ":captura nm2" \
  ":tecla f4" ":escribe D:\\MALOS" ":tecla ret" ":pausa 3" ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" \
  ":tecla f4" ":escribe C:\\DEST" ":tecla ret" ":pausa 3" ":tecla ctrl-v" ":pausa 10" ":captura nm3" \
  ":tecla f4" ":escribe C:\\DEST\\DENTRO" ":tecla ret" ":pausa 4" ":captura nm4" 2>&1 | tr -d '\r' > $S
miracap "Mi equipo, en D:\\MALOS\\DENTRO (FAT32): cinco elementos, los buenos; ninguno de los malos (antes, 31); y (ND-1) la barra de estado dice que 28 archivos no se enseñan" nm1 \
  texto 0 470 200 500 "5 elementos" texto 100 470 700 500 "28 archivos de esta" texto 210 130 790 470 "bueno.txt" texto 210 130 790 470 "cero" texto 210 130 790 470 "A" \
  notexto 210 130 790 470 "FUER" notexto 210 130 790 470 "CARP" notexto 210 130 790 470 "HISP" notexto 210 130 790 470 "FUERA2" notexto 210 130 790 470 "que?" \
  notexto 210 130 790 470 "est*" notexto 210 130 790 470 "comi" notexto 210 130 790 470 "tu|bo" notexto 210 130 790 470 "F\\G" notexto 210 130 790 470 "P?Q"
miracap "Mi equipo, en E:\\MALOS\\DENTRO (exFAT): cuatro elementos, los buenos; ninguno de los malos" nm2 \
  texto 0 470 200 500 "4 elementos" texto 100 470 700 500 "18 archivos de esta" texto 210 130 790 470 "bueno.txt" notexto 210 130 790 470 "FUER" notexto 210 130 790 470 "CARP" notexto 210 130 790 470 "HISP" notexto 210 130 790 470 "que?"
miracap "copiar la carpeta DENTRO de D:\\MALOS a C:\\DEST (Control+C, Control+V): se copia sin preguntar nada (antes, «¿Reemplazar?»: el malo «A\\B» caía sobre el B de la carpeta A)" nm3 \
  notexto 0 0 800 600 "Reemplazar" texto 210 130 790 470 "DENTRO" texto 100 470 400 500 "Hecho: copiados 7."
miracap "lo copiado, en C:\\DEST\\DENTRO: los cinco buenos" nm4 texto 0 470 200 500 "5 elementos" texto 210 130 790 470 "bueno.txt" texto 210 130 790 470 "cero"
mdir -b -i $X/c2.img :: | LC_ALL=C sort > $X/raiz2-despues.txt
if [ "$(LC_ALL=C comm -3 $X/raiz2-antes.txt $X/raiz2-despues.txt | grep -v 'AZAR.SEM\|PAPELERA\|\.INI$\|\.TXT$' | wc -l)" = 0 ] && ! grep -qi 'FUERA\|CARPMALA\|::/HISPA' $X/raiz2-despues.txt \
   && [ "$(mdir -b -i $X/c2.img ::DEST | tr '\n' ' ')" = "::/DEST/DENTRO/ " ]; then
  ok "Mi equipo, al copiar la carpeta: en la raíz de C: no aparece nada (antes, C:\\FUERA.TXT y C:\\CARPMALA) y en C:\\DEST solo está DENTRO"
else ko "Mi equipo ha creado algo fuera de la carpeta de destino: en la raíz, $(LC_ALL=C comm -3 $X/raiz2-antes.txt $X/raiz2-despues.txt | tr '\n' ' '); en DEST, $(mdir -b -i $X/c2.img ::DEST | tr '\n' ' ')"; fi
n=$(mdir -/ -b -i $X/c2.img ::DEST/DENTRO | grep -c .)
if [ "$n" = 6 ] && [ "$(mtype -i $X/c2.img ::DEST/DENTRO/A/B 2> /dev/null | tr -d '\r')" = "soy A\\B, el de verdad" ] && mtype -i $X/c2.img "::DEST/DENTRO/último de la lista.txt" 2> /dev/null | LC_ALL=C grep -aq "ltimo de la lista.txt"; then
  ok "en C:\\DEST\\DENTRO, los cuatro archivos buenos y la carpeta A, con su B de verdad (el malo «A\\B» no lo pisa)"
else ko "C:\\DEST\\DENTRO no es lo que tenía que ser ($n cosas): $(mdir -/ -b -i $X/c2.img ::DEST/DENTRO | tr '\n' ' ')"; fi
}
