# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_ntfsescritura.sh - (NTFS-ESCRITURA) la parte 69 de pruebas.sh
# (SOLO=ntfsescritura), que lee este archivo («.»): la función
# parte_ntfsescritura, con los ayudantes de pruebas.sh (ok, ko, mira) y sus
# carpetas ($AQUI, $P).
#
# NTFS de leer y escribir (nucleo32/ntfsesc.cas). Lo que escribe se lo damos
# a jueces de fuera: fsprueba/juez.sh (ntfsmira.py, el nuestro, que lo mira
# todo; y ntfs-3g: ntfsfix -n, ntfsresize --check y montarlo y leerlo todo).
#   1. en Linux, con corre32 (fsprueba): volúmenes de mkntfs y ntfs-3g
#      (hazntfs.py) con clusters de 4 K, de 512 y de 64 K, registros de 4 K
#      y en una partición: crear con nombres largos con ñ y acentos, escribir,
#      añadir, cortar, alargar con hueco, borrar, cambiar de nombre (a otra
#      carpeta, de mayúsculas, una carpeta entera), carpetas, miles de
#      archivos en una carpeta (el árbol B se parte) y borrarlos (se
#      rehace), la MFT que crece, un archivo con 41 nombres (lista de
#      atributos, registros de extensión), uno muy troceado, uno disperso
#      (se llenan sus huecos), uno de 5 GB (se lee, se cambia de nombre, se
#      borra; escribir, no), el disco lleno; y lo que no: comprimidos,
#      cifrados, sucio, en hibernación, el diario a medias (sin tocar un
#      solo octeto); y discos estropeados al azar, para escribir;
#   2. cortes de luz (con corre32: tras N escrituras, las demás no llegan):
#      el volumen se queda «sucio», lo que ya estaba cerrado sigue entero y
#      no hay clusters cruzados (ntfsfix lo procesa y ntfs-3g lo lee);
#   3. en QEMU: un disco SATA con una partición NTFS: COPY, MD, REN, DEL,
#      ECHO > en C:, y quitar con seguridad: limpio y sano; QEMU matado a
#      mitad de una copia: sucio, y lo copiado antes, entero.
parte_ntfsescritura() {
echo "== Hispa-Pentium: NTFS de leer y escribir (NTFS-ESCRITURA) =="
local X=$P/ntfsescritura F=$AQUI/nucleo32/fsprueba S C J r i n c t malos ini_ INI=0
rm -rf $X; mkdir -p $X/fs
if ! command -v mkntfs > /dev/null || ! command -v ntfs-3g > /dev/null || ! command -v fusermount > /dev/null; then
  echo "  (sin mkntfs o ntfs-3g: no se prueba; instale ntfs-3g y fuse3)"; return
fi
J=$F/juez.sh
# ---- 1. en Linux, con corre32 ----
cp $F/*.cas $AQUI/nucleo32/exfat.cas $AQUI/nucleo32/ntfs.cas $AQUI/nucleo32/ntfsesc.cas $AQUI/nucleo32/nombres.cas $X/fs/
if ! (cd $X/fs && nice python3 -I $AQUI/ccastel.py fsprueba.cas -I $AQUI/nucleo32 -o fs.asm > c.txt 2>&1 && nice nasm -f bin fs.asm -o FSPRUEBA.BIN); then
  ko "fsprueba no compila: $(head -3 $X/fs/c.txt)"; return
fi
cp $X/fs/FSPRUEBA.BIN $X/
C="$AQUI/corre32/corre32.sh -C $X $X/FSPRUEBA.BIN"
# (las órdenes, en UTF-8 aquí; a fsprueba, en la 437)
# (en un archivo: los argumentos de un programa no pasan de 512 octetos)
ntfs() { local img=$1; shift; printf '%s\n' "$@" | iconv -f UTF-8 -t CP437 > $X/ordenes.txt; $C "$img|ntfs|${INI:-0}|rw|@ordenes.txt" 2>&1 | iconv -f CP437 -t UTF-8; }
head -c 300000 /dev/urandom > $X/nuevo.bin; printf 'hola\r\n' > $X/corto.txt
head -c 3000000 /dev/urandom > $X/tres.bin
python3 -I - "$X" > $X/crc.txt <<'EOF'
import sys, zlib
x = sys.argv[1]
n = open(x + '/nuevo.bin', 'rb').read()
print('%08X %08X %08X %08X' % (zlib.crc32(n), zlib.crc32('Feliz año, señora\r\n'.encode() + n), zlib.crc32(n[:1000] + bytes(49000) + b'X'), zlib.crc32(open(x + '/tres.bin', 'rb').read())))
EOF
read -r c1 c2 c3 c4 < $X/crc.txt
# 1a. lo de cada día, con clusters de 4 K
nice python3 -I $F/hazntfs.py $X/a.img 128 $X/espa.txt --pequeño --sin-cifrado > /dev/null 2>&1 || { ko "hazntfs.py no hace el NTFS"; return; }
cp --sparse=always $X/a.img $X/a0.img
S=$X/a.sal
ntfs a.img 'info' 'pon:\Canción de cuna para dormir a los niños.txt=nuevo.bin' 'md:\Carpeta nueva' 'pon:\Carpeta nueva\otro.bin=nuevo.bin' \
  'añade:\Año nuevo.txt=nuevo.bin' 'borra:\grande.bin' 'ren:\Año nuevo.txt=\Documentos\Año viejo, con un nombre muy largo de verdad.txt' \
  'ren:\pequeño.txt=\PEQUEÑO.TXT' 'ren:\Carpeta nueva=\Documentos\Carpeta movida' 'corta:\Documentos\Carpeta movida\otro.bin=1000' \
  'hueco:\Documentos\Carpeta movida\otro.bin=50000' 'md:\borrame' 'rd:\borrame' 'rd:\Documentos' 'atr:\PEQUEÑO.TXT=1' 'borra:\PEQUEÑO.TXT' \
  'escribe:\Comprimidos\texto.txt' 'pon:\Tres megas.bin=tres.bin' 'nuevo:\Tres megas.bin' 'nuevo:\Recién hecho.txt' 'nuevo:\Recién hecho.txt' 'pon:\NOMBRE.TXT=corto.txt' 'pon:\con:dos puntos.txt=corto.txt' 'pon:\CON=corto.txt' \
  'borra:\Enlaces\otro nombre más largo todavía para el mismo archivo 05.txt' \
  'ren:\Enlaces\otro nombre más largo todavía para el mismo archivo 07.txt=\Enlace movido.txt' \
  'añade:\Enlaces\original con un nombre bastante largo.txt=nuevo.bin' 'añade:\partido.bin=nuevo.bin' 'hueco:\disperso.bin=3000000' 'info' > $S
mira "NTFS de 4 K, escribir (en Linux): crear con nombres largos con ñ y acentos, carpetas, añadir, borrar, cambiar de nombre (a otra carpeta, de mayúsculas, una carpeta entera), cortar, alargar con hueco; lo que no se puede, no (con su motivo)" \
  "^info: .*, ro 0, estado 0$" "^pon .Canción de cuna para dormir a los niños.txt: 300000 octetos$" "^md .Carpeta nueva: 0$" "^ren .Carpeta nueva .Documentos.Carpeta movida: 0$" \
  "^corta: 0$" "^hueco: 1$" "^rd .Documentos: FFFFFFF4$" "^borra .PEQUEÑO.TXT: FFFFFFF5" "^escribe .Comprimidos.texto.txt: FFFFFFF5 motivo 7$" \
  "^pon .Tres megas.bin: 3000000 octetos$" "^pon .NOMBRE.TXT: 6 octetos$" "^pon .con:dos puntos.txt: error FFFFFFF3$" "^pon .CON: error FFFFFFF3$" \
  "^borra .Enlaces.otro nombre más largo todavía para el mismo archivo 05.txt: 0 motivo 0$" "^ren .Enlaces.otro nombre más largo todavía para el mismo archivo 07.txt .Enlace movido.txt: 0$" \
  "^pon .partido.bin: 300000 octetos$"
mira "(auditoría 0.8.26, B4) NTFS, el modo 4 (crear solo si no está): con uno que ya está, YA_EXISTE (y el juez lo ve entero); uno nuevo, se crea; otra vez, YA_EXISTE" \
  "^nuevo .Tres megas.bin: FFFFFFF7$" "^nuevo .Recién hecho.txt: 0$" "^nuevo .Recién hecho.txt: FFFFFFF7$"
if $J $X/a.img > $X/a.juez 2>&1; then
  if grep -q "^A .Documentos.Año viejo, con un nombre muy largo de verdad.txt|300021|$c2$" $X/a.img.juez.mira && grep -q "^A .Canción de cuna para dormir a los niños.txt|300000|$c1$" $X/a.img.juez.mira \
     && grep -q "^A .Documentos.Carpeta movida.otro.bin|50001|$c3$" $X/a.img.juez.mira && grep -q "^A .Tres megas.bin|3000000|$c4$" $X/a.img.juez.mira \
     && ! grep -q "grande.bin\|borrame" $X/a.img.juez.mira && grep -q "^A .PEQUEÑO.TXT|19|" $X/a.img.juez.mira && grep -q "^A .Enlace movido.txt|302300|" $X/a.img.juez.mira; then
    ok "NTFS de 4 K, escribir: los jueces (ntfsmira, ntfsfix -n, ntfsresize --check y ntfs-3g) lo dan por sano y limpio, y con lo escrito ($(head -1 $X/a.juez | cut -d, -f1-3))"
  else ko "NTFS de 4 K, escribir: sano, pero lo escrito no está bien:"; grep "Año viejo\|Canción\|otro.bin\|Tres megas\|Enlace movido" $X/a.img.juez.mira | head -6 | sed 's/^/        /'; fi
else ko "NTFS de 4 K, escribir: los jueces no lo dan por bueno:"; sed 's/^/        /' $X/a.juez | head -8; fi
# 1b. miles de archivos en una carpeta: el árbol B se parte; borrarlos: se rehace; la MFT crece
S=$X/b.sal
ntfs a.img 'md:\Mil quinientos' 'muchos:\Mil quinientos=1500' 'muchos:\Muchos=400' > $S
mira "NTFS: 1500 archivos nuevos en una carpeta (el índice, un árbol B que se parte una y otra vez; la MFT crece) y 400 en una que hizo ntfs-3g (con su lista de atributos no residente)" "^muchos: 1500, 0 mal$" "^muchos: 400, 0 mal$"
if $J $X/a.img > $X/b.juez 2>&1 && [ "$(grep -c '^A .Mil quinientos.archivo número' $X/a.img.juez.mira)" = 1500 ]; then
  ok "NTFS, 1900 archivos nuevos: sanos para los jueces y todos con su contenido ($(head -1 $X/b.juez | cut -d, -f1-2))"
else ko "NTFS, 1900 archivos nuevos: no está bien:"; sed 's/^/        /' $X/b.juez | head -8; fi
S=$X/c.sal
ntfs a.img 'borramuchos:\Mil quinientos=700' 'borramuchos:\Muchos=150' > $S
mira "NTFS: borrar 850 archivos (los impares y luego los pares: hojas que se quedan vacías, entradas de los nodos de dentro: el índice se rehace)" "^borramuchos: 700, 0 mal$" "^borramuchos: 150, 0 mal$"
if $J $X/a.img > $X/c.juez 2>&1 && [ "$(grep -c '^A .Mil quinientos.archivo número' $X/a.img.juez.mira)" = 800 ]; then
  ok "NTFS, 850 borrados: sano para los jueces, y quedan los 800 que tenían que quedar"
else ko "NTFS, 850 borrados: no está bien:"; sed 's/^/        /' $X/c.juez | head -8; fi
S=$X/d.sal
ntfs a.img 'borralista:\Mil quinientos' 'rd:\Mil quinientos' > $S
mira "NTFS: borrar los 800 que quedan de una carpeta mientras se lista (como DEL *.*: la lista sigue por nombre, aunque el índice se rehaga) y la carpeta" "^borralista: 800 borrados, 0 mal$" "^rd .Mil quinientos: 0$"
if $J $X/a.img > $X/d.juez 2>&1; then ok "NTFS, la carpeta vaciada y borrada: sano para los jueces"; else ko "NTFS, la carpeta vaciada: no está bien:"; sed 's/^/        /' $X/d.juez | head -8; fi
# 1c. otras formas: clusters de 512 y de 64 K, registros de 4 K, en una partición
for c in "512:--cluster 512" "65536:--cluster 65536" "reg4k:--sector 4096" "part:--inicio 2048"; do
  n=${c%%:*}; t=${c#*:}
  nice python3 -I $F/hazntfs.py $X/f$n.img 128 $X/espf.txt --pequeño --sin-cifrado $t > /dev/null 2>&1 || { ko "hazntfs.py $t no hace el NTFS"; continue; }
  ini_=0; [ $n = part ] && ini_=2048
  S=$X/f$n.sal
  INI=$ini_ ntfs f$n.img 'md:\Mil' 'muchos:\Mil=600' 'muchos:\Muchos=200' 'pon:\a.bin=nuevo.bin' 'añade:\partido.bin=nuevo.bin' 'borramuchos:\Mil=600' 'rd:\Mil' 'borramuchos:\Muchos=100' 'corta:\a.bin=5000' 'hueco:\disperso.bin=7000000' 'pon:\Tres megas.bin=tres.bin' > $S
  if grep -q "^muchos: 600, 0 mal$" $S && grep -q "^borramuchos: 600, 0 mal$" $S && grep -q "^rd .Mil: 0$" $S && grep -q "^hueco: 1$" $S \
     && $J $X/f$n.img --inicio $ini_ > $X/f$n.juez 2>&1 && grep -q "^A .Tres megas.bin|3000000|$c4$" $X/f$n.img.juez.mira; then
    ok "NTFS $t: 800 archivos, borrarlos, troceado, disperso: sano para los jueces ($(head -1 $X/f$n.juez | cut -d, -f3))"
  else ko "NTFS $t: no está bien:"; grep -v "^ok\|: 0$" $S | head -4 | sed 's/^/        /'; sed 's/^/        /' $X/f$n.juez 2>/dev/null | head -6; fi
done
# 1d. un archivo de 5 GB (disperso): se lee lo primero, se cambia de nombre y se borra; escribir, no
nice python3 -I $F/hazntfs.py $X/e.img 64 $X/espe.txt --pequeño --sin-cifrado --enorme > /dev/null 2>&1
S=$X/e.sal
ntfs e.img 'lee:\enorme.bin@4294967264#15' 'escribe:\enorme.bin' 'ren:\enorme.bin=\Documentos\enorme renombrado.bin' 'borra:\Documentos\enorme renombrado.bin' 'pon:\enorme.bin=corto.txt' > $S
mira "NTFS: un archivo de 5 GB (disperso): se lee hasta los 4 GB, no se abre para escribir (con su motivo), se cambia de nombre y se borra" \
  "^lee 15: 7940588C$" "^escribe .enorme.bin: FFFFFFF5 motivo 3$" "^ren .enorme.bin .Documentos.enorme renombrado.bin: 0$" "^borra .Documentos.enorme renombrado.bin: 0 motivo 0$" "^pon .enorme.bin: 6 octetos$"
if $J $X/e.img > $X/e.juez 2>&1; then ok "NTFS, el de 5 GB borrado: sano para los jueces"; else ko "NTFS, el de 5 GB: no está bien:"; sed 's/^/        /' $X/e.juez | head -6; fi
# 1d bis. uno con identificador de objeto y uno que es un punto de análisis (los índices de $Extend)
nice python3 -I $F/hazntfs.py $X/w.img 64 $X/espw.txt --pequeño --sin-cifrado --vistas > /dev/null 2>&1
S=$X/w.sal
ntfs w.img 'escribe:\punto de análisis.txt' 'ren:\con identificador.txt=\Documentos\con identificador.txt' 'borra:\Documentos\con identificador.txt' 'borra:\punto de análisis.txt' > $S
mira "NTFS: un punto de análisis no se abre para escribir (con su motivo); uno con identificador de objeto se cambia de nombre; los dos se borran (y salen de \$ObjId y de \$Reparse)" \
  "^escribe .punto de análisis.txt: FFFFFFF5 motivo 8$" "^ren .con identificador.txt .Documentos.con identificador.txt: 0$" "^borra .Documentos.con identificador.txt: 0 motivo 0$" "^borra .punto de análisis.txt: 0 motivo 0$"
if $J $X/w.img > $X/w.juez 2>&1; then ok "NTFS, los índices de \$Extend (\$ObjId:\$O y \$Reparse:\$R): sanos para los jueces (ntfsmira los mira entrada a entrada)"; else ko "NTFS, los índices de \$Extend: no está bien:"; sed 's/^/        /' $X/w.juez | head -6; fi
# 1e. el disco lleno: lo que quepa, y sano; y luego, borrado
nice python3 -I $F/hazntfs.py $X/l.img 16 $X/espl.txt --pequeño --sin-cifrado > /dev/null 2>&1
head -c 20000000 /dev/urandom > $X/veinte.bin
S=$X/l.sal
ntfs l.img 'pon:\no cabe.bin=veinte.bin' 'libres' > $S
mira "NTFS: un archivo que no cabe (20 MB en un disco de 16): se dice que no hay sitio (DISCO_LLENO)" "pon: el disco se ha llenado\|pon: error al escribir FFFFFFF8" "^libres: "
if $J $X/l.img > $X/l.juez 2>&1; then ok "NTFS, el disco lleno: sano para los jueces"; else ko "NTFS, el disco lleno: no está bien:"; sed 's/^/        /' $X/l.juez | head -6; fi
ntfs l.img 'borra:\no cabe.bin' 'pon:\cabe.bin=nuevo.bin' > $S
if grep -q "^pon .cabe.bin: 300000 octetos$" $S && $J $X/l.img > $X/l2.juez 2>&1; then ok "NTFS, tras el disco lleno: se borra, se vuelve a escribir y sigue sano"; else ko "NTFS, tras el disco lleno: no está bien:"; cat $S $X/l2.juez | head -6 | sed 's/^/        /'; fi
# 1f. lo que no se escribe: sucio, en hibernación, el diario a medias; ni un octeto
for c in "sucio:--sucio:4" "hiberna:--hiberna:5" "diario:--diario:6"; do
  n=${c%%:*}; t=$(echo $c | cut -d: -f2); m=${c##*:}
  nice python3 -I $F/hazntfs.py $X/r$n.img 32 $X/espr.txt --pequeño --sin-cifrado $t > /dev/null 2>&1
  cp $X/r$n.img $X/r$n.0
  S=$X/r$n.sal
  ntfs r$n.img 'info' 'escribe:\Año nuevo.txt' 'md:\nada' 'borra:\pequeño.txt' 'pon:\nuevo.txt=corto.txt' > $S
  if grep -q "^info: .*, ro $m, " $S && grep -q "^escribe .Año nuevo.txt: FFFFFFF5 motivo $m$" $S && grep -q "^md .nada: FFFFFFF5$" $S && cmp -s $X/r$n.img $X/r$n.0; then
    ok "NTFS $t: de solo lectura, con su motivo ($m), y no se escribe ni un octeto"
  else ko "NTFS $t: no está bien:"; head -5 $S | sed 's/^/        /'; cmp $X/r$n.img $X/r$n.0 | head -1 | sed 's/^/        /'; fi
done
nice python3 -I $F/hazntfs.py $X/rl.img 32 $X/espr.txt --pequeño --sin-cifrado --diario-limpio > /dev/null 2>&1
S=$X/rl.sal
ntfs rl.img 'info' 'pon:\nuevo.txt=corto.txt' > $S
mira "NTFS con el diario de Windows limpio (sus páginas de reinicio, sin clientes): se escribe" "^info: .*, ro 0, " "^pon .nuevo.txt: 6 octetos$"
# 1f bis. órdenes al azar (fsprueba/azarntfs.py: crear, añadir, cortar, alargar,
# borrar, cambiar de nombre, carpetas), con clusters de 4 K y de 512: lo que queda
# ha de ser justo lo que dice el modelo, y sano para los jueces
malos=0
for i in 1 2 3 4; do
  rm -f $X/az.img; truncate -s 64M $X/az.img
  c=4096; [ $((i % 2)) = 0 ] && c=512
  mkntfs -F -Q -q -c $c $X/az.img > /dev/null 2>&1
  python3 -I $F/azarntfs.py $i 900 $X > /dev/null
  iconv -f UTF-8 -t CP437 $X/azar.ord > $X/azar437.ord
  $C "az.img|ntfs|0|rw|@azar437.ord" > /dev/null 2>&1
  if ! $J $X/az.img > $X/az.juez 2>&1 || ! cmp -s <(sort $X/azar.esp) <(grep "^A " $X/az.img.juez.mira | sort); then
    malos=$((malos + 1)); echo "        (semilla $i, clusters de $c: $(tail -1 $X/az.juez); $(diff <(sort $X/azar.esp) <(grep '^A ' $X/az.img.juez.mira | sort) | head -2 | tr '\n' ' '))"
  fi
done
if [ $malos = 0 ]; then ok "NTFS, 4 x 900 órdenes al azar (crear, añadir, cortar, alargar, borrar, cambiar de nombre, carpetas; clusters de 4 K y de 512): queda justo lo que tiene que quedar, y sano para los jueces"
else ko "NTFS, órdenes al azar: $malos de 4 mal"; fi
# 1f ter. las fechas: NTFS las guarda en UTC; aquí se ven en la hora de la zona del sistema
rm -f $X/t.img; truncate -s 16M $X/t.img; mkntfs -F -Q -q $X/t.img > /dev/null 2>&1
S=$X/t.sal
$C "t.img|ntfs|0|rw|pon:\\invierno.txt=corto.txt|hora:20260715120000|pon:\\verano.txt=corto.txt|zona:1=1|hora:20261129123456|pon:\\canarias.txt=corto.txt|zona:6=0|pon:\\utc.txt=corto.txt|zona:0=1|arbol" > $S 2>&1
for f in invierno verano canarias utc; do echo "$f: $(ntfsinfo -F /$f.txt $X/t.img 2>/dev/null | grep -m1 'File Altered Time')" >> $S; done
mira "NTFS, las fechas en UTC: con Madrid, las 12:34:56 del 29/11 se guardan como las 11:34:56 UTC y las 12:00 del 15/7 (verano) como las 10:00; con Canarias y con UTC, como las 12:34:56; y al leerlas, otra vez en la hora de Madrid" \
  "^invierno: .*Nov 29 11:34:56 2026 UTC$" "^verano: .*Jul 15 10:00:00 2026 UTC$" "^canarias: .*Nov 29 12:34:56 2026 UTC$" "^utc: .*Nov 29 12:34:56 2026 UTC$" \
  "^A .invierno.txt|.*|645C5D7D$" "^A .verano.txt|.*|60005CEF$" "^A .canarias.txt|.*|6C5C5D7D$"
# 1g. estropeados al azar, montados para escribir: ni se cuelga ni se sale
cp --sparse=always $X/a0.img $X/z0.img
malos=0
for i in $(seq 1 10); do
  python3 -I $F/estropea.py $X/z0.img $X/z.img $i 40 --zonas 0-1,24-40000
  timeout 300 $C "z.img|ntfs|0|rw|info|pon:\\nuevo-$i.bin=nuevo.bin|md:\\Carpeta $i|muchos:\\Muchos=30|borramuchos:\\Muchos=30|borra:\\grande.bin|arbol" > $X/z.sal 2>&1; c=$?
  case $c in 0|1|3) ;; *) malos=$((malos + 1)); echo "        (semilla $i: código $c)" ;; esac
done
if [ $malos = 0 ]; then ok "NTFS estropeado al azar (40 octetos en el arranque, la MFT y las carpetas, 10 veces), para escribir: ni se cuelga ni se sale"
else ko "NTFS estropeado: $malos veces se ha colgado o se ha salido"; fi
# 1h. (DISCO HOSTIL, DH-2) una entrada del índice de una carpeta más larga que
# MAX_ENT (1024) en una hoja casi llena (fsprueba/indxhostil.py: la segunda se
# traga las de detrás) y crear ahí un archivo: la hoja se partiría con ella en
# medio. Con el ntfsesc.cas de antes se copiaba entera a ebuf[1024] (pisando lo
# de al lado del núcleo) y el índice quedaba partido; ahora no se toca nada.
H=$F/indxhostil.py
rm -rf $X/mh; mkdir -p $X/mh; truncate -s 32M $X/h.img
if mkntfs -F -Q -q -c 4096 -L HOSTIL $X/h.img > /dev/null 2>&1 && ntfs-3g $X/h.img $X/mh 2> /dev/null && mkdir $X/mh/CARPETA && fusermount -u $X/mh; then
  i=1000
  for r in 1 2 3 4 5 6 7 8; do
    n=$(python3 -I $H libre $X/h.img 2> /dev/null || echo 40); [ "$n" = 0 ] && break
    ntfs-3g $X/h.img $X/mh && for k in $(seq $i $((i + n - 1))); do : > $X/mh/CARPETA/A$k.TXT; done; fusermount -u $X/mh; i=$((i + n))
  done
  python3 -I $H estropea $X/h.img > $X/h.txt 2>&1; python3 -I $H hojas $X/h.img > $X/h0.txt
  S=$X/h.sal
  timeout 300 $C "h.img|ntfs|0|rw|pon:\\CARPETA\\A9999.TXT=corto.txt|crc:\\CARPETA\\A1000.TXT|arbol" > $S 2>&1; echo "código $?" >> $S
  python3 -I $H hojas $X/h.img > $X/h1.txt
  if grep -q "^hostil: .* mide 0x" $X/h.txt && cmp -s $X/h0.txt $X/h1.txt && grep -q "^pon .*A9999.TXT: error" $S && ! grep -q "A9999" <(grep -v "^pon" $S) && grep -q "^código 0$" $S; then
    ok "NTFS hostil: una entrada del índice de más de 1024 octetos en una hoja casi llena ($(sed 's/^hostil: //' $X/h.txt)): crear ahí da error y el índice no se toca"
  else ko "NTFS hostil (entrada del índice de más de 1024 octetos): $(cat $X/h.txt); $(grep -m2 "^pon\|^código" $S | tr '\n' ' ')"; diff $X/h0.txt $X/h1.txt | head -4 | sed 's/^/        /'; fi
  # 1i. (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1, pega de DH-2) una
  # carpeta con 600 archivos, con 6 de sus hojas en cadena: cada una, nodo interno cuyas
  # entradas tienen todas por hijo a la siguiente (fsprueba/indxhostil.py
  # cadena): borrar la carpeta (vacía) la recorre. Con el ntfsesc.cas de
  # antes, recorre() solo limitaba la hondura (16): k^5 visitas (millones)
  # con el cerrojo; ahora no pasa de los bloques del índice: error en el acto
  rm -f $X/hc.img; truncate -s 32M $X/hc.img
  if mkntfs -F -Q -q -c 4096 -L CADENA $X/hc.img > /dev/null 2>&1 && ntfs-3g $X/hc.img $X/mh && mkdir $X/mh/CARPETA; then
    for k in $(seq 1000 1599); do : > $X/mh/CARPETA/B$k.TXT; done
  fi
  fusermount -u $X/mh
  python3 -I $H cadena $X/hc.img > $X/hc.txt 2>&1
  S=$X/hc.sal
  timeout 120 $C "hc.img|ntfs|0|rw|rd:\\CARPETA|pon:\\otro.txt=corto.txt|crc:\\otro.txt" > $S 2>&1; echo "código $?" >> $S
  if grep -q "^cadena: " $X/hc.txt && grep -q "^rd .*CARPETA: [0-9A-F]" $S && ! grep -q "^rd .*CARPETA: 0$" $S && grep -q "^código 0$" $S; then
    ok "NTFS hostil: hojas del índice en cadena, cada una con todas sus entradas hacia la siguiente ($(sed 's/^cadena: //' $X/hc.txt)): borrar la carpeta da error en el acto, sin recorrer todos los caminos"
  else ko "NTFS hostil (hojas del índice en cadena): $(cat $X/hc.txt); $(grep -m3 "^rd\|^pon\|^código" $S | tr '\n' ' ')"; fi
else ko "NTFS hostil: no se hace la imagen con mkntfs y ntfs-3g"; fusermount -u $X/mh 2> /dev/null; fi

# ---- 2. cortes de luz ----
# lo que ve ntfs-3g (de solo lectura): «A ruta|tamaño|CRC» de cada archivo
ntfs3g_lee() {
  local M; M=$(mktemp -d /tmp/ntfs3g.XXXXXX)
  ntfs-3g -o ro $1 $M 2>/dev/null || { rmdir $M; echo "ntfs-3g no lo monta"; return 1; }
  python3 -I - "$M" <<'PY'
import os, sys, zlib
m = sys.argv[1]
for raiz, dirs, archs in os.walk(m):
    for n in archs:
        p = os.path.join(raiz, n)
        r = '\\' + os.path.relpath(p, m).replace('/', '\\')
        try:
            d = open(p, 'rb').read()
            print('A %s|%d|%08X' % (r, len(d), zlib.crc32(d) & 0xFFFFFFFF))
        except OSError as e:
            print('A %s|ERROR' % r)
PY
  fusermount -u $M; rmdir $M
}
nice python3 -I $F/hazntfs.py $X/k.img 64 $X/espk.txt --pequeño --sin-cifrado > /dev/null 2>&1
ntfs k.img 'pon:\Confirmado.bin=nuevo.bin' 'md:\Ya estaba' 'pon:\Ya estaba\también.bin=tres.bin' > /dev/null
cp --sparse=always $X/k.img $X/k0.img
ntfs3g_lee $X/k0.img | sort > $X/k0.antes
# (cuántas escrituras hace lo que se va a cortar)
printf '%s\n' 'pon:\Nuevo durante el corte.bin=tres.bin' 'muchos:\Muchos=60' 'borramuchos:\Muchos=60' 'ren:\Confirmado.bin=\Ya estaba\Movido.bin' 'borra:\grande.bin' 'añade:\partido.bin=nuevo.bin' | iconv -f UTF-8 -t CP437 > $X/ordk.txt
local total
cp --sparse=always $X/k0.img $X/kc.img
total=$($C "kc.img|ntfs|0|rw|@ordk.txt|escritos" 2>/dev/null | grep "^escritos:" | cut -d' ' -f2)
malos=0; n=0
for t in 1 2 3 5 9 17 40 90 200 450 900 1500 2500 4000 6000; do
  [ -n "$total" ] && [ $t -ge $total ] && continue
  cp --sparse=always $X/k0.img $X/kc.img
  $C "kc.img|ntfs|0|rw|corte:$t|@ordk.txt" > /dev/null 2>&1
  n=$((n + 1))
  python3 -I $F/ntfsmira.py $X/kc.img --arbol --sucio-vale > $X/kc.mira 2>&1
  # ntfsfix (de ntfs-3g) lo arregla lo que sabe (la copia de la MFT, el diario) y
  # lo deja para chkdsk; luego, montado con ntfs-3g, lo de antes ha de estar
  # entero (salvo lo que se estaba cambiando: Confirmado, partido, grande, Muchos)
  ntfsfix $X/kc.img > $X/kc.fix 2>&1
  r=$(ntfs3g_lee $X/kc.img > $X/kc.ahora 2>&1 && comm -23 <(grep -v "Confirmado.bin\|partido.bin\|grande.bin\|Muchos" $X/k0.antes) <(sort $X/kc.ahora) | head -3)
  if ! grep -q "SUCIO" $X/kc.mira || grep -q "cruzado" $X/kc.mira || [ -n "$r" ] || ! grep -q "processed successfully" $X/kc.fix; then
    malos=$((malos + 1)); echo "        (corte tras $t escrituras: $(tail -1 $X/kc.mira); $(tail -1 $X/kc.fix); $(echo $r | head -c 160))"
  fi
done
if [ $malos = 0 ] && [ $n -gt 5 ]; then ok "NTFS, cortes de luz ($n, de las $total escrituras de crear, escribir, borrar y cambiar de nombre): siempre sucio, sin clusters cruzados, lo que ya estaba cerrado, entero; ntfsfix lo procesa"
else ko "NTFS, cortes de luz: $malos de $n mal"; fi

# ---- 3. en QEMU ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for u in uordenes:ORDENES ufsmira:FSMIRA; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${u%%:*}.cas -o $X/x.asm > /dev/null && nasm -f bin $X/x.asm -o $X/${u##*:}.BIN || { ko "${u%%:*}.cas no compila"; return; }
done
nice python3 -I $F/hazntfs.py $X/qn.img 64 $X/espq.txt --pequeño --sin-cifrado --inicio 2048 > /dev/null 2>&1
head -c 4000000 /dev/urandom > $X/q4.bin
local ORD=() k=1
ord_ne() { ORD+=("$1" ":hasta ${2:-120} $((k + 1)) M:\\\\>"); k=$((k + 1)); }
ORD=(":hasta 60 1 M:\\\\>")
ord_ne "md c:\\Carpeta-ñandú"; ord_ne "copy c:\\pequeño.txt c:\\Carpeta-ñandú\\Pequeño-con-acento.txt"; ord_ne "echo Querida señora: ¿qué tal está? > c:\\María.txt"
ord_ne "copy c:\\Comprimidos\\mezcla.txt c:\\mezcla.txt"; ord_ne "ren c:\\mezcla.txt Mezcla-renombrada.txt"; ord_ne "del c:\\grande.bin"
ord_ne "md c:\\muchos2"; ord_ne "copy c:\\Muchos\\*.txt c:\\muchos2" 900; ord_ne "del c:\\Muchos\\*.txt" 900; ord_ne "rd c:\\Muchos"
ord_ne "dir c:\\"; ord_ne "type c:\\María.txt"
ESCRIBE=1 SATA=$X/qn.img ARRANQUE=ordenes MODULOS=$X/ORDENES.BIN,$X/FSMIRA.BIN $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${ORD[@]}" salir "quitar c" ":pausa 2" apagar > $X/q.sal 2>&1
S=$X/q.sal
mira "QEMU, un disco SATA con una partición NTFS: se monta para escribir (C:, sin «de solo lectura»), y COPY, MD, REN, DEL, ECHO >, COPY *.TXT de 300 archivos de nombre largo a una carpeta nueva, DEL *.TXT y RD de la vacía" \
  "^disco 0: QEMU HARDDISK, [0-9]* MB, NTFS (SATA)\.$" "^unidades: C: (disco 0, SATA, NTFS)" "Querida señora: ¿qué tal está?"
if $J $X/qn.img --inicio 2048 > $X/q.juez 2>&1 && grep -q "^A .Carpeta-ñandú.Pequeño-con-acento.txt|19|" $X/qn.img.juez.mira && grep -q "^A .María.txt|" $X/qn.img.juez.mira \
   && grep -q "^A .Mezcla-renombrada.txt|" $X/qn.img.juez.mira && ! grep -q "grande.bin\|^A .Muchos." $X/qn.img.juez.mira && [ "$(grep -c '^A .muchos2.archivo número' $X/qn.img.juez.mira)" = 300 ] \
   && ! grep -q "^No puedo" $X/q.sal; then
  ok "QEMU, NTFS escrito por el núcleo y quitado con seguridad: limpio y sano para los jueces, con todo lo escrito ($(head -1 $X/q.juez | cut -d, -f1-2))"
else ko "QEMU, NTFS escrito: no está bien:"; sed 's/^/        /' $X/q.juez | head -4; grep -c '^A .muchos2.' $X/qn.img.juez.mira | sed 's/^/        en muchos2: /'; grep "Pequeño-con\|María\|Mezcla\|grande" $X/qn.img.juez.mira | sed 's/^/        /'; grep "^No puedo\|^M:.>" $X/q.sal | tail -14 | sed 's/^/        /'; fi
# QEMU matado a mitad de una copia
nice python3 -I $F/hazntfs.py $X/qk.img 64 $X/espq.txt --pequeño --sin-cifrado --inicio 2048 > /dev/null 2>&1
ESCRIBE=1 SATA=$X/qk.img ARRANQUE=ordenes MODULOS=$X/ORDENES.BIN,$X/FSMIRA.BIN $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 M:\\\\>" \
  "copy c:\\pequeño.txt c:\\Antes-del-corte.txt" ":hasta 60 2 M:\\\\>" "md c:\\copias" ":hasta 60 3 M:\\\\>" "copy c:\\Muchos\\*.txt c:\\copias" ":pausa 2" ":monitor quit" > $X/qk.sal 2>&1
python3 -I $F/ntfsmira.py $X/qk.img --inicio 2048 --arbol --sucio-vale > $X/qk.mira 2>&1
# (entre un archivo y el siguiente el volumen está limpio de verdad: si el corte cae ahí, ha de estar sano del todo)
if { grep -q "SUCIO" $X/qk.mira || grep -q "limpio, 0 errores" $X/qk.mira; } && ! grep -q "cruzado" $X/qk.mira && grep -q "^A .Antes-del-corte.txt|19|" $X/qk.mira && grep -q "^A .Año nuevo.txt|21|" $X/qk.mira; then
  if grep -q "SUCIO" $X/qk.mira; then t="el volumen se queda sucio (Windows lo revisará)"; else t="cayó entre dos archivos: limpio y sano del todo"; fi
  ok "QEMU matado a mitad de una copia: $t, sin clusters cruzados, y lo copiado antes, entero ($(grep -c '^A .copias.' $X/qk.mira) copiados del todo o a medias)"
else ko "QEMU matado: no está bien:"; grep "^MAL\|ntfsmira:" $X/qk.mira | head -6 | sed 's/^/        /'; grep "Antes-del-corte\|Año nuevo" $X/qk.mira | sed 's/^/        /'; grep "^M:.>\|No puedo" $X/qk.sal | tail -4 | sed 's/^/        /'; fi
}
