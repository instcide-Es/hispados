# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_ambiguos.sh - (NOMBRES-DISCO 2) la parte 97 de pruebas.sh
# (SOLO=ambiguos): los nombres que no se distinguen. Lo carga pruebas.sh con
# «.» (usa sus variables y sus ayudantes: ok, ko, mira, miracap).
#
# En una carpeta hay archivos distintos que el sistema ve con el mismo
# nombre: «日本.txt» y «中国.txt» son los dos «__.txt» (sus letras no están en
# la 437) y, donde el nombre corto se calcula del largo (exFAT, NTFS, los
# CD), «Informe anual 2025.txt» e «Informe anual 2026.txt» son los dos
# INFORM~1.TXT. Antes, abrir por uno de esos nombres abría el primero que
# casaba, sin avisar: Mi equipo, que copia y borra por el nombre corto,
# dejaba dos copias con lo mismo, y al borrar uno se borraba el otro;
# guardar «foto_1.jpg» pisaba «foto№1.jpg».
#
#  1. En Linux (corre32): fat.cas entero sobre una FAT32, un exFAT, un NTFS
#     y dos CD (Joliet y Rock Ridge) con esos nombres (nombresmalos.py
#     fatamb / arbolamb). La regla: el que se llama así; si no, el ÚNICO que
#     casa; si casan varios, «nombre ambiguo» (NOMBRE_MALO, motivo 11). Con
#     el sitio de la entrada (el que da la carpeta al leerla), justo esa. Al
#     crear, nunca se pisa a uno que solo casa por «_» o por el corto.
#  2. En QEMU, sin escritorio: COPY *.*, TYPE, DEL *.* y REN con esos discos.
#  3. En QEMU, Mi equipo: copiar la carpeta entera de un exFAT a C:, y borrar
#     uno de los dos «Informe anual».
# Con AMBIGUOS_QEMU=0, solo lo de Linux (1).
parte_ambiguos() {
echo "== (NOMBRES-DISCO 2) Hispa-Pentium: los nombres que no se distinguen (dos «__.txt», dos INFORM~1.TXT) en FAT32, exFAT, NTFS e ISO 9660 =="
local X=$P/ambiguos F=$AQUI/nucleo32/fsprueba S v que cl l n k u hay_ntfs=no hay_iso=no sj sc s25 s26 sf dj dc malos lista corto25 a b
rm -rf $X; mkdir -p $X/fs $G
export MTOOLS_SKIP_CHECK=1
# ---- los discos ----
if ! python3 -I $F/nombresmalos.py fatamb $X/fat32.img > $X/haz.txt 2>&1; then ko "nombresmalos.py no hace la FAT32: $(tail -1 $X/haz.txt)"; return; fi
python3 -I $F/nombresmalos.py arbolamb $X/arbol >> $X/haz.txt 2>&1 && python3 -I $F/nombresmalos.py arbolabrir $X/arbol >> $X/haz.txt 2>&1 && python3 -I $F/exfat.py haz $X/exfat.img 16 $X/arbol >> $X/haz.txt 2>&1 || { ko "no se hace el exFAT: $(tail -1 $X/haz.txt)"; return; }
if command -v mkntfs > /dev/null && command -v ntfs-3g > /dev/null && command -v fusermount > /dev/null; then
  truncate -s 16M $X/ntfs.img && mkntfs -F -Q -q -c 4096 -L AMBIGUOS $X/ntfs.img > $X/mkntfs.txt 2>&1 && mkdir -p $X/mnt && ntfs-3g $X/ntfs.img $X/mnt >> $X/mkntfs.txt 2>&1 \
    && cp -r $X/arbol/. $X/mnt/ && fusermount -u $X/mnt && hay_ntfs=si
  [ $hay_ntfs = si ] || { mountpoint -q $X/mnt && fusermount -u $X/mnt; ko "no se hace el NTFS: $(tail -1 $X/mkntfs.txt)"; }
else echo "  (sin mkntfs, ntfs-3g o fusermount: no se prueba en NTFS)"; fi
if command -v genisoimage > /dev/null; then
  genisoimage -quiet -R -U -o $X/rr.iso $X/arbol > $X/iso.txt 2>&1 && genisoimage -quiet -J -joliet-long -o $X/joliet.iso $X/arbol >> $X/iso.txt 2>&1 && hay_iso=si
  [ $hay_iso = si ] || ko "no se hacen las ISO: $(tail -1 $X/iso.txt)"
else echo "  (sin genisoimage: no se prueba en ISO 9660)"; fi
echo nuevo > $X/nuevo.txt

# ---- 1. en Linux: fat.cas entero sobre cada imagen ----
cp $F/*.cas $X/fs/
cp $AQUI/nucleo32/fat.cas $AQUI/nucleo32/exfat.cas $AQUI/nucleo32/ntfs.cas $AQUI/nucleo32/ntfsesc.cas $AQUI/nucleo32/iso.cas $AQUI/nucleo32/nombres.cas $AQUI/nucleo32/zonas.cas $X/fs/
if ! (cd $X/fs && nice python3 -I $AQUI/ccastel.py fatprueba.cas -I $AQUI/nucleo32 -o fp.asm > c.txt 2>&1 && nice nasm -f bin fp.asm -o FATPRUEBA.BIN); then ko "fatprueba no compila: $(head -3 $X/fs/c.txt)"; return; fi
amb_corre() {      # imagen (de $X), clase (x o iso), ro o rw, órdenes -> $S (en UTF-8)
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "$(basename $1)|$2|0|$3|$4" 2>&1 | iconv -f CP437 -t UTF-8 | grep -v '^  \[[0-9]* leidos, [0-9]* escritos\]$' > $S
  [ ${PIPESTATUS[0]} = 124 ] && echo "COLGADO (60 s)" >> $S
  return 0
}
# ¿dice esa orden «lee» (o «dir») que el nombre es ambiguo? (NOMBRE_MALO, y el motivo 11 en la línea siguiente)
amb_ambiguo() { grep -A1 -- "^$1: error FFFFFFF3$\|^ERROR $1: FFFFFFF3$" $S | grep -q '^  motivo 11$'; }
# el sitio de la entrada cuyo nombre largo es ese, en el último «dirs:» de $1 (la n-ésima, si hay varias)
amb_sitio() { grep -- "^E [^|]*|$2|[DA]|" $1 | sed -n "${3:-1}p" | cut -d'|' -f5; }
# el sitio pedido va de parámetro, de la llamada a la búsqueda del último trozo: sin variables de un solo uso
if ! grep -q 'b_sitio\|q_sitio\|q_crear\|pide_sitio' $AQUI/nucleo32/fat.cas $AQUI/nucleo32/exfat.cas $AQUI/nucleo32/ntfs.cas $AQUI/nucleo32/ntfsesc.cas $AQUI/nucleo32/iso.cas; then
  ok "el sitio y el «crear» van de parámetro en fat.cas, exfat.cas, ntfs.cas, ntfsesc.cas e iso.cas: no queda ninguna variable (b_sitio, q_sitio, q_crear, pide_sitio) que un camino de error pueda dejar puesta"
else ko "quedan variables de un solo uso para el sitio: $(grep -l 'b_sitio\|q_sitio\|q_crear\|pide_sitio' $AQUI/nucleo32/*.cas | tr '\n' ' ')"; fi
for v in fat32:x:FAT32 exfat:x:exFAT ntfs:x:NTFS rr:iso:"ISO 9660 con Rock Ridge" joliet:iso:"ISO 9660 con Joliet"; do
  que=${v##*:}; cl=${v#*:}; cl=${cl%%:*}; v=${v%%:*}
  case $v in ntfs) [ $hay_ntfs = si ] || continue ;; rr|joliet) [ $hay_iso = si ] || continue ;; esac
  l=$X/$v.img; [ $cl = iso ] && l=$X/$v.iso
  # -- sin sitio: el que se llama así, el único que casa, o «ambiguo» --
  S=$X/l-$v-nombre.txt
  amb_corre $l $cl ro "dirs:\\AMBI|lee:\\AMBI\\__.txt|lee:\\AMBI\\INFORM~1.TXT|lee:\\AMBI\\__\\DENTRO.TXT|dir:\\AMBI\\__|lee:\\AMBI\\foto_1.jpg|lee:\\AMBI\\solo_.txt|lee:\\AMBI\\Informe anual 2025.txt|lee:\\AMBI\\Informe anual 2026.txt|lee:\\AMBI\\A B.TXT|lee:\\AMBI\\AB.TXT|lee:\\AMBI\\normal.txt|lee:\\AMBI\\$(python3 -I -c "import sys; sys.path.insert(0, '$F'); import nombresmalos; print(nombresmalos.LARGUISIMO)")|lee:\\RAIZ.TXT"
  cp $S $X/l-$v-dir.txt
  if amb_ambiguo "lee .AMBI.__\.txt" && amb_ambiguo "lee .AMBI.__.DENTRO\.TXT" && amb_ambiguo "dir .AMBI.__" && [ "$(grep -c '^E [^|]*|__\.txt|A|' $S)" = 2 ]; then
    ok "$que: «__.txt» (son dos: «日本.txt» y «中国.txt») no se abre a ciegas: «nombre ambiguo» (antes, el primero que casaba); y lo de dentro de las dos carpetas «__», igual"
  else ko "$que: «__.txt» o «__\\DENTRO.TXT» no dan «nombre ambiguo»: $(grep -A1 '__' $S | grep '^lee\|^ERROR\|motivo' | tr '\n' ' ')"; fi
  mira "$que: el único que casa con «_» se abre (foto_1.jpg es «foto№1.jpg»; solo_.txt, «solo№.txt»), y los de nombre entero, cada uno el suyo" \
    "^lee .AMBI.foto_1\.jpg: \[soy la foto con el signo de numero\]$" "^lee .AMBI.solo_\.txt: \[soy el unico con signo\]$" "^lee .AMBI.Informe anual 2025\.txt: \[soy el de 2025\]$" \
    "^lee .AMBI.Informe anual 2026\.txt: \[soy el de 2026\]$" "^lee .AMBI.normal\.txt: \[soy el normal\]$" "^lee .AMBI.Un nombre muy largo .*abrirlo\.txt: \[soy el larguisimo\]$" "^lee .RAIZ\.TXT: \[soy el de la raiz\]$"
  if [ $v = fat32 ]; then
    mira "FAT32: un nombre corto con un espacio en medio («A B.TXT») se da como es y se abre; y «AB.TXT» es el otro (antes los dos salían como AB.TXT, y «A B» no se podía abrir)" \
      "^E A B\.TXT|A B\.TXT|A|22|" "^E AB\.TXT|AB\.TXT|A|21|" "^lee .AMBI.A B\.TXT: \[soy A B, con espacio\]$" "^lee .AMBI.AB\.TXT: \[soy AB, sin espacio\]$" "^lee .AMBI.INFORM~1\.TXT: error FFFFFFFF$"
  else
    if amb_ambiguo "lee .AMBI.INFORM~1\.TXT" && [ "$(grep -c '^E INFORM~1\.TXT|Informe anual 202[56]\.txt|A|16|' $S)" = 2 ]; then
      ok "$que: el nombre corto calculado INFORM~1.TXT es de dos archivos: «nombre ambiguo» (antes se abría uno de los dos, sin avisar)"
    else ko "$que: INFORM~1.TXT no da «nombre ambiguo»: $(grep -A1 'INFORM~1.TXT:' $S | tr '\n' ' ')"; fi
  fi
  # -- (ND-8) el núcleo dice de cada entrada si su nombre lleva letras de fuera --
  S=$X/l-$v-fuera.txt
  amb_corre $l $cl ro "dirs:\\CAMARA|dirs:\\RAYAS"
  if [ "$(grep -c '^E [^|]*|IMG_00[0-9][0-9]\.txt|A|[0-9]*|[0-9]*$' $S)" = 70 ] && [ "$(grep -c '^E [^|]*|__\.txt|A|17|[0-9]*|fuera$' $S)" = 2 ] && [ "$(grep -c '|fuera$' $S)" = 4 ] \
     && [ "$(grep -c '^E [^|]*|_[xy]\.txt|A|[0-9]*|[0-9]*|fuera$' $S)" = 2 ] && [ "$(grep -c '^E [^|]*|_[xy]\.txt|A|[0-9]*|[0-9]*$' $S)" = 2 ] && grep -q '^E [^|]*|a_b\.txt|A|[0-9]*|[0-9]*$' $S; then
    ok "$que: de cada entrada se sabe si su nombre lleva letras de fuera de la 437 (266/7): las 70 «IMG_00NN.txt» y «a_b.txt» no; los dos «__.txt», «日x.txt» y «№y.txt» sí; «_x.txt» y «_y.txt» de verdad, no"
  else ko "$que: la marca de letras de fuera no es la que toca: $(grep -c '|fuera$' $S) marcadas: $(grep '|fuera$\|_[xy]\.txt' $S | tr '\n' ' ')"; fi
  # -- con el sitio: justo esa entrada --
  a=$(amb_sitio $X/l-$v-dir.txt '__\.txt' 1); b=$(amb_sitio $X/l-$v-dir.txt '__\.txt' 2)
  s25=$(amb_sitio $X/l-$v-dir.txt 'Informe anual 2025\.txt'); s26=$(amb_sitio $X/l-$v-dir.txt 'Informe anual 2026\.txt'); sf=$(amb_sitio $X/l-$v-dir.txt 'foto_1\.jpg')
  dj=$(amb_sitio $X/l-$v-dir.txt '__' 1); dc=$(amb_sitio $X/l-$v-dir.txt '__' 2)
  corto25=$(grep -- '^E [^|]*|Informe anual 2025\.txt|' $X/l-$v-dir.txt | sed 's/^E \([^|]*\)|.*/\1/')
  S=$X/l-$v-sitio.txt
  amb_corre $l $cl ro "sitio:$a|lee:\\AMBI\\__.txt|sitio:$b|lee:\\AMBI\\__.txt|sitio:$s25|lee:\\AMBI\\$corto25|sitio:$s26|lee:\\AMBI\\$corto25|sitio:$a|lee:\\AMBI\\normal.txt|sitio:$s25|lee:\\AMBI\\__.txt|sitio:$dj|dirs:\\AMBI\\__|sitio:$dc|dirs:\\AMBI\\__"
  # cuál de los dos es el de Japón (el orden de la carpeta es cosa de cada sistema)
  if grep -A1 "^sitio $a$" $S | grep -q 'soy el de Japon'; then sj=$a; sc=$b; else sj=$b; sc=$a; fi
  if [ -n "$a" ] && [ -n "$b" ] && [ "$a" != "$b" ] && grep -A1 "^sitio $sj$" $S | grep -q '^lee .AMBI.__\.txt: \[soy el de Japon\]$' && grep -A1 "^sitio $sc$" $S | grep -q '^lee .AMBI.__\.txt: \[soy el de China\]$'; then
    ok "$que: con el sitio de la entrada (el que da la carpeta al leerla: $a y $b), «__.txt» abre justo el de Japón o el de China"
  else ko "$que: con el sitio, «__.txt» no abre cada uno el suyo: $(grep '^lee .AMBI.__.txt' $S | tr '\n' ' ')"; fi
  if [ $v = fat32 ]; then
    # (en la FAT el corto es único: con su sitio, el suyo; con el del otro, nada)
    if grep -A1 "^sitio $s25$" $S | grep -q "^lee .AMBI.$corto25: \[soy el de 2025\]$" && grep -A1 "^sitio $s26$" $S | grep -q "^lee .AMBI.$corto25: error FFFFFFFF$"; then
      ok "FAT32: por su nombre corto ($corto25) y su sitio, el de 2025; con el sitio del otro, «no está» (el nombre y el sitio tienen que casar los dos)"
    else ko "FAT32: nombre corto con sitio: $(grep "^lee .AMBI.$corto25" $S | tr '\n' ' ')"; fi
  else
    if grep -A1 "^sitio $s25$" $S | grep -q '^lee .AMBI.INFORM~1\.TXT: \[soy el de 2025\]$' && grep -A1 "^sitio $s26$" $S | grep -q '^lee .AMBI.INFORM~1\.TXT: \[soy el de 2026\]$'; then
      ok "$que: INFORM~1.TXT con el sitio de cada uno ($s25 y $s26): el de 2025 y el de 2026"
    else ko "$que: INFORM~1.TXT con sitio no abre cada uno el suyo: $(grep '^lee .AMBI.INFORM' $S | tr '\n' ' ')"; fi
  fi
  if grep -q '^lee .AMBI.normal\.txt: error FFFFFFFF$' $S && grep -A1 "^sitio $s25$" $S | grep -q '^lee .AMBI.__\.txt: error FFFFFFFF$' && [ "$(grep -c '^E DENTRO\.TXT|DENTRO\.TXT|A|' $S)" = 2 ] && [ "$(grep -c '^dir .AMBI.__: [13] entradas$' $S)" = 2 ]; then
    ok "$que: el sitio de otra entrada no vale para un nombre que no es el suyo («no está»: el sitio no salta el nombre, ni los permisos de la ruta); y cada carpeta «__» se abre por su sitio"
  else ko "$que: sitio de otro nombre, o las carpetas «__» por su sitio: $(grep '^lee\|^dir\|^ERROR' $S | tr '\n' ' ')"; fi
  # -- una orden con sitio que acaba en error no deja nada puesto para la siguiente --
  # (el sitio va de parámetro hasta la búsqueda: no hay variables que puedan quedar puestas)
  S=$X/l-$v-tras-error.txt
  amb_corre $l $cl ro "sitio:7|lee:\\AMBI\\normal.txt|lee:\\AMBI\\normal.txt|sitio:7|lee:\\NOESTA\\x.txt|lee:\\AMBI\\solo_.txt|sitio:7|dirs:\\AMBI\\nada|lee:\\AMBI\\Informe anual 2026.txt|sitio:7|atrs:\\AMBI\\normal.txt|atrs:\\AMBI\\normal.txt|sitio:7|borra:\\AMBI\\normal.txt|sitio:7|rd:\\AMBI\\normal.txt|sitio:7|ren:\\AMBI\\normal.txt=\\AMBI\\otro.txt|lee:\\AMBI\\normal.txt|lee:\\RAIZ.TXT|dirs:\\AMBI"
  if [ "$(grep -c '^lee .AMBI.normal\.txt: \[soy el normal\]$' $S)" = 2 ] && grep -q '^lee .AMBI.solo_\.txt: \[soy el unico con signo\]$' $S && grep -q '^lee .AMBI.Informe anual 2026\.txt: \[soy el de 2026\]$' $S \
     && grep -q '^lee .RAIZ\.TXT: \[soy el de la raiz\]$' $S && [ "$(grep -c '^atrs .AMBI.normal\.txt: \(20\|1\)$' $S)" = 1 ] && [ "$(grep -c '^atrs .AMBI.normal\.txt: FFFFFFFF$' $S)" = 1 ] \
     && [ "$(grep -c '^E [^|]*|normal\.txt|A|15|' $S)" = 1 ] && ! grep -q 'otro\.txt' $S; then
    ok "$que: tras abrir, listar, leer atributos, borrar, RD y REN con un sitio que acaban en error, lo siguiente (sin sitio) va como siempre, y no se ha tocado nada"
  else ko "$que: una orden con sitio que acaba en error deja algo puesto: $(grep '^lee\|^atrs\|^borra\|^rd\|^ren\|^ERROR' $S | tr '\n' ' ')"; fi
  [ $cl = iso ] && continue
  # -- (ND-5) los atributos, por el sitio --
  cp $l $X/$v-atr.img
  S=$X/l-$v-atr.txt
  amb_corre $X/$v-atr.img x rw "atrs:\\AMBI\\__.txt|atr:\\AMBI\\__.txt=1|sitio:$sj|atr:\\AMBI\\__.txt=1|sitio:$sj|atrs:\\AMBI\\__.txt|sitio:$sc|atrs:\\AMBI\\__.txt|sitio:$sj|borra:\\AMBI\\__.txt|sitio:$sc|borra:\\AMBI\\__.txt|sitio:$sj|lee:\\AMBI\\__.txt"
  if grep -A1 '^atrs .AMBI.__\.txt: FFFFFFF3$' $S | grep -q '^  motivo 11$' && grep -A1 '^atr .AMBI.__\.txt: FFFFFFF3$' $S | grep -q '^  motivo 11$' \
     && grep -A1 "^sitio $sj$" $S | grep -q '^atr .AMBI.__\.txt: 1$' && grep -A1 "^sitio $sj$" $S | grep -q '^atrs .AMBI.__\.txt: 1$' && grep -A1 "^sitio $sc$" $S | grep -q '^atrs .AMBI.__\.txt: 20$' \
     && grep -A1 "^sitio $sj$" $S | grep -q '^borra .AMBI.__\.txt: FFFFFFF5$' && grep -A1 "^sitio $sc$" $S | grep -q '^borra .AMBI.__\.txt: 0$' && grep -q '^lee .AMBI.__\.txt: \[soy el de Japon\]$' $S; then
    ok "$que: (ND-5) los atributos de uno de los dos «__.txt», por su sitio: «solo lectura» se pone en el de Japón y no en el de China (sin sitio, «nombre ambiguo», y no se cambia ninguno); el de solo lectura no se borra y el otro sí"
  else ko "$que: (ND-5) los atributos por el sitio: $(grep '^atr\|^borra\|^lee\|motivo' $S | tr '\n' ' ')"; fi
  # -- al escribir: crear no pisa; borrar y renombrar, justo el del sitio --
  cp $l $X/$v-rw.img
  S=$X/l-$v-escribe.txt
  amb_corre $X/$v-rw.img x rw "pon:\\AMBI\\foto_1.jpg=nuevo.txt|pon:\\AMBI\\__.txt=nuevo.txt|md:\\AMBI\\__|sitio:$sj|ren:\\AMBI\\__.txt=\\AMBI\\japon.txt|sitio:$s25|borra:\\AMBI\\$corto25|sitio:$dj|rd:\\AMBI\\__|dirs:\\AMBI|lee:\\AMBI\\__.txt|lee:\\AMBI\\japon.txt|lee:\\AMBI\\foto_1.jpg|sitio:$sf|lee:\\AMBI\\foto_1.jpg|sitio:$sc|lee:\\AMBI\\__.txt|lee:\\AMBI\\Informe anual 2026.txt|lee:\\AMBI\\Informe anual 2025.txt|sitio:$sc|borra:\\AMBI\\__.txt|lee:\\AMBI\\__.txt|dirs:\\AMBI"
  if grep -q '^pon .AMBI.foto_1\.jpg: 6 octetos, cerrar 0$' $S && grep -q '^lee .AMBI.foto_1\.jpg: \[nuevo\]$' $S && grep -A1 "^sitio $sf$" $S | grep -q '^lee .AMBI.foto_1\.jpg: \[soy la foto con el signo de numero\]$' \
     && grep -q '^pon .AMBI.__\.txt: 6 octetos, cerrar 0$' $S && grep -q '^md .AMBI.__: 0$' $S && [ "$(sed -n '/^dir .AMBI: /q;p' $S | grep -c '^E [^|]*|__|D|')" = 3 ]; then
    ok "$que: guardar «foto_1.jpg» y «__.txt», y hacer la carpeta «__», crea otros nuevos: «foto№1.jpg» sigue con lo suyo (antes se pisaba) y las carpetas «__» son tres"
  else ko "$que: crear con un nombre que casa por «_» pisa (o falla): $(grep '^pon\|^md\|^lee .AMBI.foto' $S | tr '\n' ' ')"; fi
  if grep -A1 "^sitio $sj$" $S | grep -q '^ren .AMBI.__\.txt: 0$' && grep -q '^lee .AMBI.japon\.txt: \[soy el de Japon\]$' $S && grep -A1 "^sitio $sc$" $S | grep -q '^lee .AMBI.__\.txt: \[soy el de China\]$' \
     && grep -A1 "^sitio $s25$" $S | grep -q "^borra .AMBI.$corto25: 0$" && grep -q '^lee .AMBI.Informe anual 2026\.txt: \[soy el de 2026\]$' $S && grep -q '^lee .AMBI.Informe anual 2025\.txt: error FFFFFFFF$' $S \
     && grep -A1 "^sitio $dj$" $S | grep -q '^rd .AMBI.__: FFFFFFF4$' && grep -A1 "^sitio $sc$" $S | grep -q '^borra .AMBI.__\.txt: 0$' && [ "$(grep -c '^lee .AMBI.__\.txt: \[nuevo\]$' $S)" = 2 ] \
     && [ "$(sed '1,/^dir .AMBI: /d' $S | grep -c '^E [^|]*|__\.txt|A|')" = 1 ]; then
    ok "$que: REN y DEL con el sitio tocan justo esa entrada (el de Japón pasa a japon.txt y el de China sigue; se borra el de 2025 y queda el de 2026; se borra el de China y queda el «__.txt» nuevo); RD de una «__» con cosas, «no está vacía»"
  else ko "$que: renombrar o borrar por el sitio no toca justo esa entrada: $(grep '^ren\|^borra\|^rd\|^lee' $S | tr '\n' ' ')"; fi
  case $v in
    # (fsck.fat solo se queja de la etiqueta del arranque, que el disco de nombresmalos.py no lleva en la raíz)
    fat32) fsck.fat -n $X/$v-rw.img > $X/fsck-$v.txt 2>&1
      if grep -q 'files, .* clusters$' $X/fsck-$v.txt && [ "$(grep -vc '^fsck\.fat \|^Label in boot sector\|Auto-removing label\|^$\|^Leaving filesystem unchanged\|files, .* clusters$' $X/fsck-$v.txt)" = 0 ]; then ok "FAT32: el volumen queda sano (fsck.fat)"; else ko "FAT32: el volumen no queda sano: $(tail -3 $X/fsck-$v.txt | tr '\n' ' ')"; fi ;;
    exfat) if python3 -I $F/exfat.py mira $X/$v-rw.img > $X/fsck-$v.txt 2>&1; then ok "exFAT: el volumen queda sano (exfat.py mira)"; else ko "exFAT: el volumen no queda sano: $(tail -3 $X/fsck-$v.txt | tr '\n' ' ')"; fi ;;
    ntfs)
      malos=0
      ntfsfix -n $X/$v-rw.img > $X/fsck-$v.txt 2>&1 || malos=1
      if ntfs-3g -o ro $X/$v-rw.img $X/mnt >> $X/fsck-$v.txt 2>&1; then
        lista=$(ls $X/mnt/AMBI | LC_ALL=C sort | tr '\n' '|')
        [ "$(cat "$X/mnt/AMBI/foto№1.jpg" 2> /dev/null | tr -d '\r')" = "soy la foto con el signo de numero" ] || malos=1
        [ "$(cat "$X/mnt/AMBI/foto_1.jpg" 2> /dev/null)" = "nuevo" ] || malos=1
        [ "$(cat "$X/mnt/AMBI/japon.txt" 2> /dev/null | tr -d '\r')" = "soy el de Japon" ] || malos=1
        [ -e "$X/mnt/AMBI/日本.txt" ] && malos=1; [ -e "$X/mnt/AMBI/中国.txt" ] && malos=1; [ -e "$X/mnt/AMBI/Informe anual 2025.txt" ] && malos=1
        [ -d "$X/mnt/AMBI/日本" ] && [ -d "$X/mnt/AMBI/中国" ] && [ -d "$X/mnt/AMBI/__" ] || malos=1
        fusermount -u $X/mnt
      else malos=1; lista="(no se monta)"; fi
      if [ $malos = 0 ]; then ok "NTFS: Linux (ntfs-3g) ve lo mismo: «foto№1.jpg» con lo suyo y «foto_1.jpg» nuevo, japon.txt, sin «日本.txt», «中国.txt» ni el de 2025, y las tres carpetas; ntfsfix no se queja"
      else ko "NTFS: Linux no ve lo que tenía que ver: $lista $(tail -2 $X/fsck-$v.txt | tr '\n' ' ')"; fi ;;
  esac
done

[ "${AMBIGUOS_QEMU:-1}" = 0 ] && { echo "  (AMBIGUOS_QEMU=0: sin las sesiones en QEMU)"; return; }
parte_ambiguos_qemu
}

# (usa las variables de parte_ambiguos: X, F, S, hay_ntfs, hay_iso...)
parte_ambiguos_qemu() {
local hay_mirador ini uw ucd todas cd1 cd2 k i n mal esp crc nom quedan papelera eq_ntfs eq_cd
# ---- 2. dentro del sistema, sin escritorio: COPY, TYPE, DEL y REN ----
if ! (python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > $X/c.txt 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN); then ko "no se compila el núcleo: $(tail -3 $X/c.txt)"; return; fi
if ! $AQUI/nucleo32/disco.sh $X/c.img 16 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco C:: $(tail -1 $X/disco.txt)"; return; fi
mcopy -i $X/c.img $X/nuevo.txt ::NUEVO.TXT
mmd -i $X/c.img ::DEST ::DEST2 ::DEST3
# D: FAT32, E: exFAT, F: NTFS (si lo hay), en un disco SATA con tabla de particiones; los CD, por IDE
u="$X/fat32.img:0c $X/exfat.img:07"; [ $hay_ntfs = si ] && u="$u $X/ntfs.img:07"
python3 -I $F/hazdisco.py $X/d.img $u > $X/hazdisco.txt 2>&1
ini=($(grep '^[0-9]*$' $X/hazdisco.txt))        # el sector donde empieza cada volumen
uw="D E"; [ $hay_ntfs = si ] && uw="$uw F"
l=; ucd=
if [ $hay_iso = si ]; then
  l="-drive id=cd1,file=$X/joliet.iso,media=cdrom,if=none -device ide-cd,drive=cd1,bus=ide.1,unit=0 -drive id=cd2,file=$X/rr.iso,media=cdrom,if=none -device ide-cd,drive=cd2,bus=ide.1,unit=1"
  if [ $hay_ntfs = si ]; then ucd="G H"; else ucd="F G"; fi
fi
todas="$uw $ucd"
cp $X/c.img $X/c2.img; cp $X/d.img $X/d2.img
ORD=()
for k in $todas; do
  ORD+=("md C:\\S$k" "copy $k:\\AMBI\\*.txt C:\\S$k" "type $k:\\AMBI\\__.txt" "type $k:\\AMBI\\INFORM~1.TXT" "type $k:\\AMBI\\solo_.txt")
done
# (ND-8) setenta con «_» y después los dos que se ven igual; y el que se llama de verdad como se ve otro
for k in $todas; do
  ORD+=("md C:\\K$k" "copy $k:\\CAMARA\\*.* C:\\K$k" "md C:\\R$k" "copy $k:\\RAYAS\\*.* C:\\R$k")
done
# y más nombres con letras de fuera de los que caben en la lista (del exFAT)
# (es largo, y lo tecleado mientras tanto no cabe en la cola del teclado: se espera a que acabe)
# (ND-8a) en la FAT (D:), dos nombres con una letra de fuera que solo se distinguen por la caja de una letra
# con acento («_á.txt» y «_Á.txt»): para el disco de destino son el mismo
ORD+=("md C:\\AC" "echo ANTES-DE-ACENTO" "copy D:\\ACENTO\\*.* C:\\AC" "echo DESPUES-DE-ACENTO")
ORD+=("md C:\\LL" "copy E:\\LLENA\\*.* C:\\LL" ":hasta 240 $((3 * $(echo $todas | wc -w) + 2)) archivo(s) copiado(s).")
for k in $uw; do
  ORD+=("del $k:\\AMBI\\__.txt" "del $k:\\AMBI\\Informe*2025.txt" "ren $k:\\AMBI\\solo_.txt unico.txt" "copy C:\\NUEVO.TXT $k:\\AMBI\\foto_1.jpg" "del $k:\\DOS\\*.txt" "type $k:\\AMBI\\foto_1.jpg" "type $k:\\AMBI\\unico.txt")
done
S=$X/q.sal
ESCRIBE=1 DISCO=$X/c.img SATA=$X/d.img MAQUINA=pc ARRANQUE=ordenes MODULOS= MEMORIA=64 QEMU_MAS="$l" timeout --foreground 900 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 C:\\\\>" \
  "${ORD[@]}" salir disco apagar 2>&1 | tr -d '\r' > $S
n=$(echo $todas | wc -w)
# COPY *.txt: cada «Informe anual», con lo suyo; de los dos «__.txt», uno (el otro se dice, y no pisa al primero)
mal=0
for k in $todas; do
  [ "$(mtype -i $X/c.img "::S$k/Informe anual 2025.txt" 2> /dev/null | tr -d '\r')" = "soy el de 2025" ] || mal=$((mal + 1))
  [ "$(mtype -i $X/c.img "::S$k/Informe anual 2026.txt" 2> /dev/null | tr -d '\r')" = "soy el de 2026" ] || mal=$((mal + 1))
  mtype -i $X/c.img "::S$k/__.txt" 2> /dev/null | grep -q '^soy el de \(Japon\|China\)' || mal=$((mal + 1))
  esp=7; [ $k = D ] && esp=9          # (en la FAT, además, «A B.TXT» y «AB.TXT»)
  [ "$(mdir -b -i $X/c.img ::S$k 2> /dev/null | grep -c .)" = $esp ] || mal=$((mal + 1))
done
if [ $mal = 0 ] && [ "$(grep -c '^  no se copia: en esta carpeta hay otro que aquí se llama igual, __\.txt' $S)" = $((2 * n)) ]; then     # (una vez en \AMBI y otra en \CAMARA)
  ok "COPY \\AMBI\\*.txt de las $n unidades ($todas) a C:: cada «Informe anual» con lo suyo; de los dos «__.txt» se copia uno y del otro se dice que no se copia (antes: «8 copiados», y uno solo en el destino, sin decir nada)"
else ko "COPY \\AMBI\\*.txt: $mal cosas mal en C:; «no se copia» sale $(grep -c '^  no se copia' $S) veces de $n: $(mdir -/ -b -i $X/c.img ::SE 2> /dev/null | tr '\n' ' ')"; fi
# (ND-8) \CAMARA: 70 con «_» y, después, los dos «__.txt»: 71 en el destino, cada foto con lo suyo, y se dice del otro
mal=0
for k in $todas; do
  [ "$(mdir -b -i $X/c.img ::K$k 2> /dev/null | grep -c .)" = 71 ] || mal=$((mal + 1))
  [ "$(mdir -b -i $X/c.img ::K$k 2> /dev/null | grep -c 'IMG_00[0-9][0-9]\.txt')" = 70 ] || mal=$((mal + 1))
  [ "$(mtype -i $X/c.img ::K$k/IMG_0001.txt 2> /dev/null | tr -d '\r')" = "soy la foto 1" ] || mal=$((mal + 1))
  [ "$(mtype -i $X/c.img ::K$k/IMG_0070.txt 2> /dev/null | tr -d '\r')" = "soy la foto 70" ] || mal=$((mal + 1))
  mtype -i $X/c.img "::K$k/__.txt" 2> /dev/null | grep -q '^soy el de \(Japon\|China\)' || mal=$((mal + 1))
done
if [ $mal = 0 ] && [ "$(grep -c '^ *71 archivo(s) copiado(s)\.$' $S)" = $n ] && ! grep -q 'no se copia.*IMG_' $S; then
  ok "(ND-8) COPY \\CAMARA\\*.* de las $n unidades: 70 archivos con «_» en su nombre (IMG_0001.txt...) y DESPUÉS los dos «__.txt»: se copian los 70 y uno de los dos, y del otro se dice (con la lista de 64 de antes, los dos «__.txt» ya no se veían: uno pisaba al otro callando)"
else ko "(ND-8) COPY \\CAMARA\\*.*: $mal cosas mal; «71 copiados» $(grep -c '^ *71 archivo(s) copiado(s)' $S) de $n; $(grep -c 'no se copia.*IMG_' $S) «no se copia» de más"; fi
# \RAYAS: el que se llama de verdad «_x.txt» y el que se ve así, en los dos órdenes: uno de cada pareja, y se dice
mal=0
for k in $todas; do
  [ "$(mdir -b -i $X/c.img ::R$k 2> /dev/null | grep -c .)" = 3 ] || mal=$((mal + 1))
  mtype -i $X/c.img "::R$k/_x.txt" 2> /dev/null | grep -q '^soy el \(de Japon con x\|que se llama raya x\)' || mal=$((mal + 1))
  mtype -i $X/c.img "::R$k/_y.txt" 2> /dev/null | grep -q '^soy el \(del signo con y\|que se llama raya y\)' || mal=$((mal + 1))
  [ "$(mtype -i $X/c.img "::R$k/a_b.txt" 2> /dev/null | tr -d '\r')" = "soy a raya b" ] || mal=$((mal + 1))
done
if [ $mal = 0 ] && [ "$(grep -c '^  no se copia: en esta carpeta hay otro que aquí se llama igual, _x\.txt' $S)" = $n ] && [ "$(grep -c '^  no se copia: en esta carpeta hay otro que aquí se llama igual, _y\.txt' $S)" = $n ]; then
  ok "(ND-8) COPY \\RAYAS\\*.* de las $n unidades: «_x.txt» de verdad y «日x.txt» (se ve igual), y «№y.txt» y «_y.txt» (en la FAT32, este orden): de cada pareja se copia el primero y del otro se dice; «a_b.txt», solo, se copia"
else ko "(ND-8) COPY \\RAYAS\\*.*: $mal cosas mal; «no se copia» _x $(grep -c 'se llama igual, _x\.txt' $S), _y $(grep -c 'se llama igual, _y\.txt' $S) de $n"; fi
# (ND-8a) \ACENTO: de los dos que solo se distinguen por la caja de la «á», uno; y del otro se dice
sed -n '/^ANTES-DE-ACENTO/,/^DESPUES-DE-ACENTO/p' $S > $X/acento.txt
if [ "$(mdir -b -i $X/c.img ::AC 2> /dev/null | grep -c .)" = 1 ] && mtype -i $X/c.img "::AC/$(mdir -b -i $X/c.img ::AC 2> /dev/null | sed 's|.*/||' | head -1)" 2> /dev/null | grep -q '^soy el de la a minuscula' \
   && [ "$(grep -c '^  no se copia: en esta carpeta hay otro que aquí se llama igual, _' $X/acento.txt)" = 1 ] && grep -q '^ *1 archivo(s) copiado(s)\.$' $X/acento.txt; then
  ok "(ND-8a) COPY D:\\ACENTO\\*.* (FAT: «日á.txt» y «日Á.txt», que se ven «_á.txt» y «_Á.txt» y para el disco de destino son el mismo nombre): se copia el primero y del otro se dice (los nombres se comparan como los compara el disco, iguales_437; antes, el segundo pisaba al primero callando)"
else ko "(ND-8a) COPY D:\\ACENTO\\*.*: en C:\\AC: $(mdir -b -i $X/c.img ::AC 2>&1 | tr '\n' ' ') «$(mtype -i $X/c.img "::AC/$(mdir -b -i $X/c.img ::AC 2> /dev/null | sed 's|.*/||' | head -1)" 2>&1 | tr -d '\r' | head -1)»; $(grep -v '^ *$' $X/acento.txt | tr '\n' ' ' | cut -c1-300)"; fi
# \LLENA: 330 nombres con letras de fuera, todos distintos; en la lista caben 321: esos se copian; de los otros 9 se dice
k=$(mdir -b -i $X/c.img ::LL 2> /dev/null | grep -c .)
if [ "$k" = 321 ] && [ "$(grep -c '^  no se copia: hay demasiados archivos con letras que aquí no se pueden escribir' $S)" = 9 ] && grep -q '^ *321 archivo(s) copiado(s)\.$' $S \
   && [ "$(mtype -i $X/c.img "::LL/_$(printf 'x%.0s' $(seq 91))0000.txt" 2> /dev/null | tr -d '\r')" = "soy el 0" ]; then
  ok "(ND-8) COPY E:\\LLENA\\*.* (330 nombres con letras de fuera, todos distintos; en la lista caben 321): se copian 321 y de los otros 9 se dice que no se copian (nunca se copia uno sin saber si pisa a otro)"
else ko "(ND-8) COPY E:\\LLENA\\*.*: en el destino $k (321); «demasiados» $(grep -c 'no se copia: hay demasiados' $S) (9); $(grep 'archivo(s) copiado' $S | tail -1)"; fi
i=$((n - 1))
if [ "$(grep -c '^No puedo abrir [D-H]:.AMBI.__\.txt: nombre ambiguo: casa con varios de su carpeta' $S)" = $n ] && [ "$(grep -c '^No puedo abrir [E-H]:.AMBI.INFORM~1\.TXT: nombre ambiguo' $S)" = $i ] \
   && [ "$(grep -c '^soy el unico con signo$' $S)" = $((n + $(echo $uw | wc -w))) ]; then
  ok "TYPE: «__.txt» (en las $n) e INFORM~1.TXT (en las $i donde el corto se calcula) dan «nombre ambiguo», con su texto (antes salía uno de los dos, sin avisar); «solo_.txt», que es uno, se lee"
else ko "TYPE de un nombre ambiguo: «__.txt» $(grep -c '^No puedo abrir [D-H]:.AMBI.__\.txt: nombre ambiguo' $S) de $n, INFORM~1 $(grep -c '^No puedo abrir [E-H]:.AMBI.INFORM~1\.TXT: nombre ambiguo' $S) de $i"; fi
# lo que queda en cada volumen, visto por fat.cas en Linux
mal=0; i=0
for k in $uw; do
  S=$X/q-queda-$k.txt
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "d.img|x|${ini[$i]}|ro|dirs:\\AMBI|dirs:\\DOS|lee:\\AMBI\\unico.txt|lee:\\AMBI\\Informe anual 2026.txt" 2>&1 | iconv -f CP437 -t UTF-8 > $S
  i=$((i + 1))
  [ "$(sed '/^dir .AMBI: /q' $S | grep -c '^E [^|]*|__\.txt|A|17|')" = 2 ] || mal=$((mal + 1))                  # DEL __.txt: no se borra ninguno
  [ "$(sed '/^dir .AMBI: /q' $S | grep -c '^E [^|]*|Informe anual 2025\.txt|')" = 0 ] || mal=$((mal + 1))       # DEL Informe*2025.txt: ese
  grep -q '^lee .AMBI.Informe anual 2026\.txt: \[soy el de 2026\]$' $S || mal=$((mal + 1))                        # y no el otro
  grep -q '^lee .AMBI.unico\.txt: \[soy el unico con signo\]$' $S || mal=$((mal + 1))                             # REN solo_.txt
  [ "$(sed '/^dir .AMBI: /q' $S | grep -c '^E [^|]*|foto_1\.jpg|A|36|')" = 1 ] || mal=$((mal + 1))               # COPY a foto_1.jpg: «foto№1.jpg» sigue
  [ "$(sed '/^dir .AMBI: /q' $S | grep -c '^E [^|]*|foto_1\.jpg|A|6|')" = 1 ] || mal=$((mal + 1))                # y hay uno nuevo
  [ "$(sed '1,/^dir .AMBI: /d' $S | grep -c '^E [^|]*|__\.txt|')" = 0 ] || mal=$((mal + 1))                       # DEL \DOS\*.txt: los dos, cada uno por su sitio
done
S=$X/q.sal
n=$(echo $uw | wc -w)
if [ $mal = 0 ] && [ "$(grep -c '^No puedo borrar [D-F]:.AMBI.__\.txt: nombre ambiguo' $S)" = $n ] && [ "$(grep -c '^nuevo$' $S)" = $n ]; then
  ok "DEL, REN y COPY en $uw: «DEL __.txt» no borra ninguno («nombre ambiguo»; antes borraba uno a ciegas); «DEL Informe*2025.txt» borra ese y no el de 2026; REN del único que casa; COPY a «foto_1.jpg» no pisa «foto№1.jpg» (antes sí); «DEL \\DOS\\*.txt» borra los dos «__.txt»"
else ko "DEL, REN o COPY tocan lo que no es ($mal cosas mal; «nombre ambiguo» al borrar, $(grep -c '^No puedo borrar [D-F]:.AMBI.__\.txt: nombre ambiguo' $S) de $n): $(grep '^E \|^lee' $X/q-queda-E.txt | tr '\n' ' ' | cut -c1-600)"; fi
if grep -q "; archivos abiertos: 0$" $S && grep -q "^\[código 5\]" $S; then ok "al acabar no queda ningún archivo abierto y el sistema se apaga bien"; else ko "la sesión no acaba bien: $(tail -n 2 $S | tr '\n' ' ')"; fi

# ---- 3. el escritorio: Mi equipo copia \CORTOS y borra uno ----
# (E: es el exFAT; el NTFS, F:, si lo hay; el CD con Joliet, la primera letra de los CD)
eq_ntfs=; [ $hay_ntfs = si ] && eq_ntfs=F
eq_cd=${ucd%% *}
ORD=(":tecla meta_l-r" ":pausa 1" ":escribe equipo E:\\CORTOS" ":tecla ret" ":pausa 6" ":raton 400 520"
  ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" ":tecla f4" ":escribe C:\\DEST" ":tecla ret" ":pausa 3" ":tecla ctrl-v" ":pausa 8" ":captura am1")
[ -n "$eq_ntfs" ] && ORD+=(":tecla f4" ":escribe $eq_ntfs:\\CORTOS" ":tecla ret" ":pausa 3" ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" ":tecla f4" ":escribe C:\\DEST2" ":tecla ret" ":pausa 3" ":tecla ctrl-v" ":pausa 8" ":captura am2")
[ -n "$eq_cd" ] && ORD+=(":tecla f4" ":escribe $eq_cd:\\CORTOS" ":tecla ret" ":pausa 3" ":tecla ctrl-a" ":pausa 1" ":tecla ctrl-c" ":pausa 1" ":tecla f4" ":escribe C:\\DEST3" ":tecla ret" ":pausa 3" ":tecla ctrl-v" ":pausa 8" ":captura am3")
# borrar el último de la carpeta (Fin, Supr: a la Papelera)
ORD+=(":tecla f4" ":escribe E:\\CORTOS" ":tecla ret" ":pausa 3" ":tecla end" ":pausa 1" ":tecla delete" ":pausa 5" ":captura am4")
[ -n "$eq_ntfs" ] && ORD+=(":tecla f4" ":escribe $eq_ntfs:\\CORTOS" ":tecla ret" ":pausa 3" ":tecla end" ":pausa 1" ":tecla delete" ":pausa 5" ":captura am5")
ORD+=(":tecla f4" ":escribe E:\\DOS" ":tecla ret" ":pausa 3" ":tecla end" ":pausa 1" ":tecla delete" ":pausa 5" ":captura am6" ":pausa 3")
# (ND-9) abrir (Intro: el doble clic) cada uno de los dos «Informe anual» de E:\AMBI, que es exFAT: su ruta
# lleva el nombre largo, con espacios, y va entre comillas al Bloc de notas: se abre EL SUYO
ORD+=(":tecla f4" ":escribe E:\\AMBI" ":tecla ret" ":pausa 3" ":tecla i" ":pausa 1" ":tecla ret" ":pausa 6" ":captura am7" ":tecla alt-f4" ":pausa 3"
  ":tecla right" ":pausa 1" ":tecla ret" ":pausa 6" ":captura am8" ":tecla alt-f4" ":pausa 3")
# (ND-9 (b)) lo mismo con un programa en C: el Mirador (MIRADOR.BIN, en C:\HISPA) abre cada una de las dos
# «Informe anual» de E:\VER (exFAT), que son imágenes: la de 2025, roja; la de 2026, verde
if bash $AQUI/nucleo32/mirador/hacer.sh $X/mir/BIN > $X/mirador.txt 2>&1 && { mmd -i $X/c2.img ::HISPA 2> /dev/null; mcopy -o -i $X/c2.img $X/mir/BIN/MIRADOR.BIN ::HISPA/MIRADOR.BIN; }; then hay_mirador=si
else hay_mirador=no; ko "(ND-9 (b)) no se puede hacer MIRADOR.BIN (¿gcc con -m32?): $(tail -n 2 $X/mirador.txt | tr '\n' ' ')"; fi
ORD+=(":tecla f4" ":escribe E:\\VER" ":tecla ret" ":pausa 3" ":tecla home" ":pausa 1" ":tecla ret" ":pausa 12" ":captura vr1" ":tecla alt-f4" ":pausa 3"
  ":tecla right" ":pausa 1" ":tecla ret" ":pausa 12" ":captura vr2" ":tecla alt-f4" ":pausa 3")
# (la primera, con Inicio: con «i» se iría a la siguiente que empieza por i)
# (ND-9 (a)) un archivo cuya ruta (253 letras) no cabe en los argumentos de un programa: no se abre el Bloc de
# notas sin él o con media ruta; se dice. (Cada carpeta tiene una hermana con su mismo nombre corto: si no, Mi
# equipo da la ruta con los cortos, que es corta)
ORD+=(":tecla f4" ":escribe E:\\LARGA" ":tecla ret" ":pausa 3" ":tecla a" ":tecla ret" ":pausa 3" ":tecla a" ":tecla ret" ":pausa 3" ":tecla a" ":tecla ret" ":pausa 3" ":tecla a" ":tecla ret" ":pausa 3"
  ":raton 520 330" ":pausa 2" ":tecla z" ":pausa 1" ":captura lg0" ":tecla ret" ":pausa 5" ":busca AVI 0 470 799 510 No se puede abrir" ":pausa 1" ":captura lg1" ":tecla esc" ":pausa 1")
# (ND-5) (ND-10) los dos «__.txt» de \LEE, de solo lectura (se ponen aquí, por su sitio). En Mi equipo: al
# último se le quita en Propiedades (Archivo > Propiedades, Espacio en «De solo lectura», Aceptar); y el
# primero, que lo sigue siendo, se borra del todo (Mayús+Supr, Tabulador a «Sí», Intro)
i=1
for k in E $eq_ntfs; do
  S=$X/lee-$k.txt
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "d2.img|x|${ini[$i]}|ro|dirs:\\LEE" 2>&1 | iconv -f CP437 -t UTF-8 > $S
  a=$(amb_sitio $S '__\.txt' 1); b=$(amb_sitio $S '__\.txt' 2)
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "d2.img|x|${ini[$i]}|rw|sitio:$a|atr:\\LEE\\__.txt=1|sitio:$b|atr:\\LEE\\__.txt=1" > $X/lee-pon-$k.txt 2>&1
  i=$((i + 1))
  ORD+=(":tecla f4" ":escribe $k:\\LEE" ":tecla ret" ":pausa 3" ":tecla end" ":pausa 1" ":tecla alt-a" ":pausa 1" ":tecla down" ":tecla down" ":tecla down" ":tecla down" ":tecla down" ":tecla down" ":tecla down" ":pausa 1" ":tecla ret" ":pausa 2"
    ":tecla spc" ":pausa 1" ":tecla tab" ":tecla tab" ":tecla tab" ":pausa 1" ":tecla ret" ":pausa 3" ":captura lee1$k" ":tecla home" ":pausa 1" ":tecla shift-delete" ":pausa 2" ":tecla tab" ":pausa 1" ":tecla ret" ":pausa 5" ":captura lee2$k")
done
S=$X/e.sal
CAPTURAS=$G MEMORIA=128 ESCRIBE=1 DISCO=$X/c2.img SATA=$X/d2.img MODULOS= ARRANQUE=escritorio QEMU_MAS="$l" timeout --foreground 600 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 90 1 escritorio: en marcha" ":pausa 6" \
  "${ORD[@]}" 2>&1 | tr -d '\r' > $S
for k in "DEST:E (exFAT)" ${eq_ntfs:+"DEST2:$eq_ntfs (NTFS)"} ${eq_cd:+"DEST3:$eq_cd (CD con Joliet)"}; do
  que=${k#*:}; k=${k%%:*}
  if [ "$(mdir -b -i $X/c2.img ::$k 2> /dev/null | grep -c .)" = 4 ] && [ "$(mdir -b -i $X/c2.img ::$k 2> /dev/null | grep -c '/$')" = 0 ] \
     && [ "$(mtype -i $X/c2.img "::$k/Informe anual 2025.txt" 2> /dev/null | tr -d '\r')" = "soy el de 2025" ] && [ "$(mtype -i $X/c2.img "::$k/Informe anual 2026.txt" 2> /dev/null | tr -d '\r')" = "soy el de 2026" ] \
     && [ "$(mtype -i $X/c2.img ::$k/IMG_20261201_101010.jpg 2> /dev/null | tr -d '\r')" = "soy la foto de las 10:10:10" ] && [ "$(mtype -i $X/c2.img ::$k/IMG_20261201_101011.jpg 2> /dev/null | tr -d '\r')" = "soy la foto de las 10:10:11" ]; then
    ok "Mi equipo copia \\CORTOS de $que a C:\\$k (Control+A, Control+C, Control+V): los cuatro archivos, cada uno con lo suyo (antes, por el nombre corto INFORM~1.TXT o IMG_20~1.JPG: el primero dos veces, o «¿Reemplazar?»; y de un CD, carpetas vacías)"
  else ko "Mi equipo, al copiar \\CORTOS de $que a C:\\$k: $(mdir -b -i $X/c2.img ::$k 2> /dev/null | tr '\n' ' ') $(mtype -i $X/c2.img "::$k/Informe anual 2026.txt" 2>&1 | tr -d '\r' | head -1)"; fi
done
if [ $hay_mirador = si ]; then
  miracap "(ND-9 (b)) un programa en C con la ruta entre comillas: Mi equipo abre «Informe anual 2025.bmp» de E:\\VER (exFAT; su nombre corto es también el de la de 2026) y el Mirador enseña la de 2025 (roja)" vr1 \
    rgb 400 300 FF0000 rgb 330 250 FF0000
  miracap "(ND-9 (b)) y la de al lado, «Informe anual 2026.bmp»: el Mirador enseña la de 2026 (verde), no la primera que casa ni nada" vr2 \
    rgb 400 300 00C000 rgb 330 250 00C000
fi
# (antes de abrirlo, la flecha se lleva al centro de la lista: si se queda sobre el panel de abajo, su rótulo tapa
# media barra de estado, que es donde sale el aviso; y no se captura a un tiempo fijo: «:busca» espera a que el
# aviso esté en la pantalla, hasta tres veces)
miracap "(ND-9 (a)) un archivo con una ruta de 253 letras, que no cabe en los argumentos de un programa: Mi equipo NO abre el Bloc de notas con media ruta (ni vacío): lo dice" lg1 \
  texto 0 470 799 510 "No se puede abrir: la ruta es demasiado larga" notexto 0 0 799 599 "soy el de la ruta larga" notexto 0 0 799 599 "Bloc de notas"
miracap "(ND-9) Mi equipo abre «Informe anual 2025.txt» de E:\\AMBI (exFAT; su nombre corto, INFORM~1.TXT, es también el del de 2026): el Bloc de notas recibe la ruta entera (con espacios, entre comillas) y enseña el de 2025" am7 \
  texto 0 0 799 599 "soy el de 2025"
miracap "(ND-9) y el de al lado, «Informe anual 2026.txt»: se abre el de 2026 (no el primero que casa, ni «E:\\AMBI\\Informe»)" am8 \
  texto 0 0 799 599 "soy el de 2026"
i=1
for k in "E (exFAT)" ${eq_ntfs:+"$eq_ntfs (NTFS)"}; do
  S=$X/lee-queda-${k%% *}.txt
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "d2.img|x|${ini[$i]}|ro|dirs:\\LEE" 2>&1 | iconv -f CP437 -t UTF-8 > $S
  a=$(amb_sitio $S '__\.txt' 1)
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "d2.img|x|${ini[$i]}|ro|sitio:$a|atrs:\\LEE\\__.txt" 2>&1 | iconv -f CP437 -t UTF-8 >> $S
  i=$((i + 1))
  # queda uno, y es el que ya no es de solo lectura: Propiedades cambió el elegido (y no el otro), y se ha borrado el otro, que lo era
  if [ "$(grep -c '^E [^|]*|__\.txt|A|17|' $S)" = 1 ] && grep -q '^atrs .LEE.__\.txt: \(0\|32\)$' $S && cap $G/lee1${k%% *}.ppm texto 0 470 799 500 "Atributos cambiados."; then
    ok "(ND-5) (ND-10) Mi equipo, en $k, con dos «__.txt» de solo lectura: Propiedades le quita el «solo lectura» al elegido (por su sitio: antes, «nombre ambiguo»), y «Borrar del todo» borra el otro, que lo sigue siendo (antes no se podía): queda uno, el que ya no es de solo lectura"
  else ko "(ND-5) (ND-10) Mi equipo, en $k, Propiedades y borrar uno de solo lectura de dos «__.txt»: $(grep '^E \|^atrs' $S | tr '\n' ' ')"; fi
done
# lo que queda tras borrar el último: tres, cada uno con lo suyo, y en la Papelera el que falta (y no otro)
declare -A crc
for nom in "Informe anual 2025.txt:soy el de 2025" "Informe anual 2026.txt:soy el de 2026" "IMG_20261201_101010.jpg:soy la foto de las 10:10:10" "IMG_20261201_101011.jpg:soy la foto de las 10:10:11"; do
  crc[${nom%%:*}]=$(printf '%s\r\n' "${nom#*:}" | python3 -I -c "import sys, zlib; print('%08X' % zlib.crc32(sys.stdin.buffer.read()))")
done
i=1
for k in "E (exFAT)" ${eq_ntfs:+"$eq_ntfs (NTFS)"}; do
  S=$X/e-queda-${k%% *}.txt
  timeout --foreground 60 $AQUI/corre32/corre32.sh -C $X $X/fs/FATPRUEBA.BIN "d2.img|x|${ini[$i]}|ro|arbol" 2>&1 | iconv -f CP437 -t UTF-8 > $S
  i=$((i + 1))
  quedan=0; mal=0; papelera=
  for nom in "${!crc[@]}"; do
    if grep -q "^A .CORTOS.$nom|[0-9]*|${crc[$nom]}|" $S; then quedan=$((quedan + 1)); else papelera=${crc[$nom]}; fi
  done
  [ "$(grep -c '^A .CORTOS.' $S)" = 3 ] || mal=1
  [ $quedan = 3 ] && grep -q "^A .PAPELERA.[^|]*|[0-9]*|$papelera|" $S || mal=1
  if [ $mal = 0 ]; then ok "Mi equipo borra el último de \\CORTOS en $k (Fin, Supr): quedan los otros tres, cada uno con lo suyo, y en la Papelera está justo el que se eligió (antes, por el nombre corto, se iba el primero de su pareja)"
  else ko "Mi equipo, al borrar el último de \\CORTOS en $k: $(grep 'CORTOS\|PAPELERA' $S | tr '\n' ' ')"; fi
  if [ "${k%% *}" = E ]; then
    if [ "$(grep -c '^A .DOS.__\.txt|17|' $S)" = 1 ] && [ "$(grep -c '^A .PAPELERA.[^|]*\.TXT|17|' $S)" = 1 ] && [ "$(grep '^A .DOS.__\.txt|17|' $S | cut -d'|' -f3)" != "$(grep '^A .PAPELERA.[^|]*\.TXT|17|' $S | cut -d'|' -f3)" ]; then
      ok "Mi equipo borra uno de los dos «__.txt» de E:\\DOS: queda uno, y el otro está en la Papelera (no el mismo dos veces, ni «nombre ambiguo»)"
    else ko "Mi equipo, al borrar un «__.txt» de E:\\DOS: $(grep 'DOS\|PAPELERA' $S | tr '\n' ' ')"; fi
  fi
done
}
