# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_ntfsexfat.sh - (NTFS-EXFAT) la parte 68 de pruebas.sh (SOLO=ntfsexfat),
# que lee este archivo («.»): la función parte_ntfsexfat, con los ayudantes de
# pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# NTFS de leer (nucleo32/ntfs.cas; lo de escribir, ntfsesc.cas, en la parte 69:
# pruebas_ntfsescritura.sh) y exFAT de leer y escribir
# (nucleo32/exfat.cas), como unidades más:
#   1. en Linux, con corre32 (nucleo32/fsprueba: los dos módulos con un
#      Discos de mentira, sobre un archivo de imagen): exFAT hecho con
#      fsprueba/exfat.py (en el VPS no hay mkfs.exfat ni fsck.exfat: lo hace
#      él, y lo comprueba como un fsck), con clusters de 4 K y de 512 (a
#      trozos, con la FAT); escribir, borrar, cambiar de nombre, las
#      carpetas, cortar y alargar, y exfat.py mira lo da por sano; NTFS hecho
#      con mkntfs y ntfs-3g (fsprueba/hazntfs.py): nombres con ñ y acentos,
#      2000 archivos en una carpeta (el árbol B+), comprimidos (LZNT1),
#      dispersos, $ATTRIBUTE_LIST, uno cifrado (EFS: no se abre), sucio y en
#      hibernación, con clusters de 512 a 64 K; y discos estropeados al azar
#      (fsprueba/estropea.py): ni se cuelga ni se sale;
#   2. en QEMU: un disco SATA con una partición NTFS y otra exFAT de 6 GB (con
#      un archivo de 4,7 GB): las dos se montan solas, con su letra; FSMIRA
#      (ufsmira.cas) lo lee todo y cuadra; escribir en NTFS va (desde
#      NTFS-ESCRITURA); COPY, MD, REN, DEL y ECHO en exFAT, y
#      exfat.py lo da por sano y con lo escrito;
#   3. una memoria USB exFAT enchufada en marcha: su letra (D:), y se lee;
#   4. un disco estropeado: el núcleo sigue;
#   5. sin «escritura»: en exFAT no se escribe ni un sector.
parte_ntfsexfat() {
echo "== Hispa-Pentium: NTFS (de solo lectura) y exFAT (leer y escribir) (NTFS-EXFAT) =="
local X=$P/ntfsexfat F=$AQUI/nucleo32/fsprueba S C hay_ntfs=1 i c fuera r
rm -rf $X; mkdir -p $X/fs
command -v mkntfs > /dev/null && command -v ntfs-3g > /dev/null && command -v fusermount > /dev/null || hay_ntfs=0
[ "${SIN_NTFS:-}" = 1 ] && hay_ntfs=0     # (para probar aquí el camino de la máquina sin mkntfs)
[ $hay_ntfs = 1 ] || echo "  (sin mkntfs o ntfs-3g: lo de NTFS no se prueba; instale ntfs-3g y fuse3)"
# ---- 1. en Linux, con corre32 ----
cp $F/*.cas $AQUI/nucleo32/exfat.cas $AQUI/nucleo32/ntfs.cas $AQUI/nucleo32/nombres.cas $X/fs/
if ! (cd $X/fs && python3 -I $AQUI/ccastel.py fsprueba.cas -I $AQUI/nucleo32 -o fs.asm > c.txt 2>&1 && nasm -f bin fs.asm -o FSPRUEBA.BIN); then
  ko "fsprueba no compila: $(head -3 $X/fs/c.txt)"; return
fi
cp $X/fs/FSPRUEBA.BIN $X/
C="$AQUI/corre32/corre32.sh -C $X $X/FSPRUEBA.BIN"
# lo que se lleva a los volúmenes
local T=$X/src
mkdir -p "$T/Documentos/Cartas" "$T/Fotos del verano" $T/muchos
printf 'Feliz año, señora\r\n' > "$T/Año nuevo.txt"
printf 'una carta\r\n' > "$T/Documentos/Cartas/Querida María, ¿qué tal está usted.txt"
head -c 5000000 /dev/urandom > $T/grande.bin; : > $T/vacio.txt; head -c 4096 /dev/urandom > $T/justo4k.dat
head -c 123457 /dev/urandom > "$T/Fotos del verano/playa ñandú 2026.jpg"
for i in $(seq 1 300); do echo "archivo $i" > $T/muchos/arch$i.txt; done
head -c 300000 /dev/urandom > $X/nuevo.bin
# 1a. exFAT, leer: clusters de 4 K (sin FAT) y de 512 (a trozos, con la FAT)
for c in 4096:seguido 512:fragmenta; do
  local cl=${c%%:*} modo=${c##*:} op=; [ $modo = fragmenta ] && op=--fragmenta
  python3 -I $F/exfat.py haz $X/e$cl.img 64 $T --cluster $cl $op > /dev/null
  python3 -I $F/exfat.py mira $X/e$cl.img --arbol > $X/esp$cl.txt
  $C "e$cl.img|exfat|0|ro|info|arbol" > $X/sal$cl.txt 2>&1
  if python3 -I $F/compara.py $X/esp$cl.txt $X/sal$cl.txt > $X/cmp$cl.txt; then
    ok "exFAT (clusters de $cl, $( [ $modo = fragmenta ] && echo 'a trozos, con la FAT' || echo 'seguidos, sin FAT')): los 306 archivos, con ñ, acentos y nombres largos, igual que los puso exfat.py ($(tail -1 $X/cmp$cl.txt))"
  else ko "exFAT (clusters de $cl): lo leído no cuadra:"; head -5 $X/cmp$cl.txt | sed 's/^/        /'; fi
done
# 1b. exFAT, escribir
S=$X/escribe.sal
$C "$(printf '%s' "e4096.img|exfat|0|rw|pon:\\Canción de cuna para dormir a los niños.txt=nuevo.bin|md:\\Carpeta nueva|pon:\\Carpeta nueva\\otro.bin=nuevo.bin|añade:\\Año nuevo.txt=nuevo.bin|borra:\\grande.bin|ren:\\justo4k.dat=\\Fotos del verano\\movido con un nombre muy largo de verdad.dat|ren:\\vacio.txt=\\VACIO.TXT|corta:\\Carpeta nueva\\otro.bin=1000|hueco:\\Carpeta nueva\\otro.bin=50000|md:\\borrame|rd:\\borrame|rd:\\Documentos|atr:\\VACIO.TXT=1|borra:\\VACIO.TXT|info" | iconv -f UTF-8 -t CP437)" 2>&1 | iconv -f CP437 -t UTF-8 > $S
# (AUDITORÍA 0.8.26, B4) el modo 4 (aparte: las órdenes no pasan de 512 octetos)
$C "$(printf '%s' "e4096.img|exfat|0|rw|nuevo:\\Año nuevo.txt|nuevo:\\Recién hecho.txt|nuevo:\\Recién hecho.txt" | iconv -f UTF-8 -t CP437)" 2>&1 | iconv -f CP437 -t UTF-8 >> $S
mira "exFAT, escribir (en Linux): crear con nombres largos y acentos, carpetas, añadir, borrar, cambiar de nombre (a otra carpeta y de mayúsculas), cortar, alargar con un hueco; lo que no se puede, no" \
  "^pon .Canción de cuna para dormir a los niños.txt: 300000 octetos$" "^md .Carpeta nueva: 0$" "^ren .justo4k.dat .* 0$" "^rd .Documentos: FFFFFFF4$" "^borra .VACIO.TXT: FFFFFFF5$" "^corta: 0$" "^hueco: 1$" "estado 0$"
mira "(auditoría 0.8.26, B4) exFAT, el modo 4 (crear solo si no está): con uno que ya está, YA_EXISTE y no lo vacía; uno nuevo, se crea; otra vez, YA_EXISTE" \
  "^nuevo .Año nuevo.txt: FFFFFFF7$" "^nuevo .Recién hecho.txt: 0$" "^nuevo .Recién hecho.txt: FFFFFFF7$"
python3 -I $F/exfat.py mira $X/e4096.img --arbol > $X/escribe.mira; r=$?
python3 -I - "$X" > $X/escribe.esp <<'EOF'
import sys, zlib
x = sys.argv[1]
n = open(x + '/nuevo.bin', 'rb').read()
a = 'Feliz año, señora\r\n'.encode() + n
print('%08X %08X %08X %d' % (zlib.crc32(a), zlib.crc32(n), zlib.crc32(n[:1000] + bytes(49000) + b'X'), len(a)))
EOF
read -r c1 c2 c3 ta < $X/escribe.esp
if [ $r = 0 ] && grep -q "^A .Año nuevo.txt|$ta|$c1$" $X/escribe.mira && grep -q "^A .Canción de cuna para dormir a los niños.txt|300000|$c2$" $X/escribe.mira \
  && grep -q "^A .Carpeta nueva.otro.bin|50001|$c3$" $X/escribe.mira && grep -q "^A .Fotos del verano.movido con un nombre muy largo de verdad.dat|4096|" $X/escribe.mira \
  && ! grep -q "grande.bin\|borrame" $X/escribe.mira; then
  ok "exFAT, escribir: exfat.py (el fsck de aquí) lo da por sano (el mapa de bits, la FAT, las sumas, limpio) y con lo que se ha escrito ($(tail -1 $X/escribe.mira))"
else ko "exFAT, escribir: lo escrito no está bien:"; grep "MAL" $X/escribe.mira | head -5 | sed 's/^/        /'; fi
# 1c. exFAT a trozos: lo nuevo no cabe seguido y la cadena pasa a la FAT
S=$X/trozos.sal
$C "$(printf '%s' "e512.img|exfat|0|rw|pon:\\nuevo1.bin=nuevo.bin|borra:\\grande.bin|pon:\\nuevo2.bin=nuevo.bin|añade:\\Fotos del verano\\playa ñandú 2026.jpg=nuevo.bin|md:\\muchos\\sub|pon:\\muchos\\sub\\x.bin=nuevo.bin|corta:\\nuevo1.bin=777" | iconv -f UTF-8 -t CP437)" > $S 2>&1
if python3 -I $F/exfat.py mira $X/e512.img --arbol > $X/trozos.mira && grep -q "^A .nuevo2.bin|300000|$c2$" $X/trozos.mira && grep -q "^A .muchos.sub.x.bin|300000|$c2$" $X/trozos.mira && grep -q "^A .nuevo1.bin|777|" $X/trozos.mira; then
  ok "exFAT, escribir en un volumen a trozos (clusters de 512): las cadenas sin FAT que ya no caben seguidas pasan a la FAT, la carpeta de 300 crece, y está sano"
else ko "exFAT a trozos: no está bien:"; grep "MAL" $X/trozos.mira | head -5 | sed 's/^/        /'; fi
# 1d. NTFS
if [ $hay_ntfs = 1 ]; then
  python3 -I $F/hazntfs.py $X/n.img 128 $X/espn.txt > /dev/null 2>&1 || ko "hazntfs.py no hace el NTFS"
  $C "n.img|ntfs|0|ro|info|arbol" > $X/saln.txt 2>&1
  if python3 -I $F/compara.py $X/espn.txt $X/saln.txt > $X/cmpn.txt; then
    ok "NTFS (mkntfs y ntfs-3g): $(tail -1 $X/cmpn.txt | cut -d' ' -f1) archivos como los dejó ntfs-3g: ñ y acentos, 2000 en una carpeta (el árbol B+), comprimidos (LZNT1), disperso, con \$ATTRIBUTE_LIST; el cifrado, en la lista y sin abrir"
  else ko "NTFS: lo leído no cuadra:"; head -5 $X/cmpn.txt | sed 's/^/        /'; fi
  python3 -I $F/hazntfs.py $X/h.img 64 $X/esph.txt --pequeño --sucio --hiberna --inicio 2048 --cluster 512 > /dev/null 2>&1
  $C "$(printf '%s' "h.img|ntfs|2048|ro|info|escribe:\\Año nuevo.txt|lee:\\disperso.bin@5242880#8|arbol" | iconv -f UTF-8 -t CP437)" > $X/salh.txt 2>&1
  iconv -f CP437 -t UTF-8 $X/salh.txt > $X/salh.u8
  S=$X/salh.u8
  mira "NTFS en una partición, con clusters de 512, sucio y en hibernación (Windows con el «inicio rápido»): se monta igual, de solo lectura, y lo dice; escribir, no (con su motivo: en hibernación)" \
    "^info: .*, ro 5, estado 3$" "^escribe .*: FFFFFFF5 motivo 5$" "^lee 8: 6ABA382E$"
  if python3 -I $F/compara.py $X/esph.txt $X/salh.txt > $X/cmph.txt; then ok "NTFS sucio y en hibernación: todo se lee ($(tail -1 $X/cmph.txt))"; else ko "NTFS sucio: no cuadra:"; head -5 $X/cmph.txt | sed 's/^/        /'; fi
  python3 -I $F/hazntfs.py $X/g.img 200 $X/espg.txt --pequeño --cluster 65536 > /dev/null 2>&1
  $C "g.img|ntfs|0|ro|arbol" > $X/salg.txt 2>&1
  if python3 -I $F/compara.py $X/espg.txt $X/salg.txt > $X/cmpg.txt; then ok "NTFS con clusters de 64 K ($(tail -1 $X/cmpg.txt))"; else ko "NTFS de 64 K: no cuadra:"; head -5 $X/cmpg.txt | sed 's/^/        /'; fi
fi
# 1e. discos estropeados al azar: ni se cuelga ni se sale (el código de salida de corre32: 0, 1 o 3)
fuera=0
for i in $(seq 1 12); do
  python3 -I $F/estropea.py $X/e512.img $X/z.img $i 30 --zonas 0-24,128-1200,1200-3000
  timeout 120 $C "z.img|exfat|0|rw|info|arbol|libres" > $X/z.sal 2>&1; c=$?
  case $c in 0|1|3) ;; *) fuera=$((fuera + 1)); echo "        (exFAT, semilla $i: código $c)" ;; esac
  if [ $hay_ntfs = 1 ]; then
    python3 -I $F/estropea.py $X/h.img $X/z.img $i 30 --zonas 2048-2050,2048-4096,2048-60000
    timeout 120 $C "z.img|ntfs|2048|ro|info|arbol|libres" > $X/z.sal 2>&1; c=$?
    case $c in 0|1|3) ;; *) fuera=$((fuera + 1)); echo "        (NTFS, semilla $i: código $c)" ;; esac
  fi
done
if [ $fuera = 0 ]; then ok "exFAT y NTFS con 30 octetos cambiados al azar (12 veces cada uno: el arranque, la FAT, la MFT, las carpetas, los índices): ni se cuelga ni se sale"
else ko "exFAT o NTFS estropeados: $fuera veces se ha colgado o se ha salido"; fi

# ---- 2. en QEMU: un disco con NTFS y exFAT ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
for u in uordenes:ORDENES ufsmira:FSMIRA; do
  python3 -I $AQUI/ccastel.py $AQUI/nucleo32/${u%%:*}.cas -o $X/x.asm > /dev/null && nasm -f bin $X/x.asm -o $X/${u##*:}.BIN || { ko "${u%%:*}.cas no compila"; return; }
done
local Q=$X/q
mkdir -p $Q/Grande $Q/Fotos "$Q/Documentos/Cartas" $Q/muchos
cp $T/muchos/* $Q/muchos/; cp "$T/Año nuevo.txt" "$Q/"; cp "$T/Fotos del verano/playa ñandú 2026.jpg" $Q/Fotos/; echo "para borrar" > $Q/Fotos/borrar.txt; cp $X/nuevo.bin $Q/Fotos/copia.bin
cp "$T/Documentos/Cartas/"* "$Q/Documentos/Cartas/"
python3 -I -c "
f = open('$Q/Grande/grande.bin', 'wb'); f.write(b'INICIO DEL ARCHIVO GRANDE\r\n'); f.seek(0xFFFFFFE0); f.write(b'CERCA DE 4 GB!!!MAS ALLA DE 4 GB'); f.seek(4800 * 1024 * 1024 - 4); f.write(b'FIN.')"
python3 -I $F/exfat.py haz $X/qx.vol 6144 $Q --cluster 131072 --etiqueta "Memoria SD" > /dev/null
python3 -I $F/exfat.py mira $X/qx.vol --arbol | grep -v "grande.bin" > $X/espqx.txt
if [ $hay_ntfs = 1 ]; then
  python3 -I $F/hazntfs.py $X/qn.vol 64 $X/espqn.txt --pequeño > /dev/null 2>&1
else
  truncate -s 64M $X/qn.vol; : > $X/espqn.txt
fi
python3 -I $F/hazdisco.py $X/q.img $X/qn.vol $X/qx.vol > $X/partes.txt
local EX=$(sed -n 2p $X/partes.txt)
# Sin mkntfs la primera partición va vacía: no se monta, exFAT es C: y lo que
# con NTFS se copia de C: sale del propio exFAT (lo de exFAT se prueba igual).
local LX=d o_mezcla o_disp o_peq
if [ $hay_ntfs = 1 ]; then o_mezcla='c:\comprimidos\mezcla.txt'; o_disp='c:\disperso.bin'; o_peq='c:\pequeño.txt'
else LX=c; o_mezcla='c:\Fotos\copia.bin'; o_disp='c:\Fotos\copia.bin'; o_peq='c:\muchos\arch7.txt'; fi
# las órdenes, de una en una: cada una espera a la anterior (al «M:\>» siguiente)
local ORD=() k=1
ord_ne() { ORD+=("$1" ":hasta ${2:-120} $((k + 1)) M:\\\\>"); k=$((k + 1)); }
ORD=(":hasta 60 1 M:\\\\>")
[ $hay_ntfs = 1 ] && ord_ne "fsmira arbol c:\\"
ord_ne "fsmira arbol $LX:\\" 300; ord_ne "fsmira lee $LX:\\grande\\grande.bin 4294967264 15"; ord_ne "fsmira lee $LX:\\grande\\grande.bin 0 25"
[ $hay_ntfs = 1 ] && { ord_ne "fsmira escribe c:\\pequeño.txt"; ord_ne "type c:\\secret~1.txt"; }
ord_ne "fsmira escribe $LX:\\grande\\grande.bin"
ord_ne "copy $o_mezcla $LX:\\mezcla.txt"; ord_ne "copy $o_disp $LX:\\Disperso-copiado.bin"; ord_ne "md $LX:\\Carpeta-ñandú"
ord_ne "copy $o_peq $LX:\\Carpeta-ñandú\\Pequeño-con-acento.txt"; ord_ne "echo Querida señora: ¿qué tal está? > $LX:\\María.txt"
ord_ne "ren $LX:\\mezcla.txt Mezcla-renombrada.txt"; ord_ne "del $LX:\\Fotos\\borrar.txt"
[ $hay_ntfs = 1 ] && ord_ne "copy d:\\María.txt c:\\x.txt"
ord_ne "md $LX:\\muchos2"
# (auditoría 02/12/2026) una carpeta, no dentro de una suya, aunque se escriba
# de otra forma (por su nombre corto): antes se colaba y la carpeta y su árbol
# quedaban sin padre
ord_ne "md $LX:\\bucledelargo"; ord_ne "md $LX:\\bucledelargo\\hijo"; ord_ne "ren $LX:\\bucledelargo $LX:\\BUCLED~1\\hijo\\x"; ord_ne "dir $LX:\\bucledelargo"
ord_ne "copy $LX:\\muchos\\*.txt $LX:\\muchos2" 600; ord_ne "dir $LX:\\"
ESCRIBE=1 SATA=$X/q.img ARRANQUE=ordenes MODULOS=$X/ORDENES.BIN,$X/FSMIRA.BIN $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN "${ORD[@]}" salir disco apagar > $X/q.sal 2>&1
S=$X/q.sal                      # (probar.sh ya lo da en UTF-8)
# (AUDITORÍA 0.8.26) la pila del núcleo (8 K por tarea, sin página de guarda):
# renombrar en exFAT era el camino más hondo (unos 6.700 octetos, con tres
# copias de 2 K en la pila y los 512 de los argumentos de atender). Su marca de
# agua (lo que el núcleo dice al acabar ORDENES) y el centinela del fondo
p=$(tr -d '\r' < $S | sed -n 's/^tareas: pila del núcleo: hasta \([0-9]*\) octetos.*/\1/p' | sort -n | tail -1)
if ! grep -q "^\*\*\* tareas: .*pila del núcleo" $S && [ -n "$p" ] && [ "$p" -lt 4096 ]; then
  ok "(auditoría 0.8.26) la pila del núcleo de ORDENES tras COPY, REN y MD en exFAT y NTFS: hasta $p octetos de 8192 (la marca de agua), sin pasarse del fondo (el centinela)"
else ko "(auditoría 0.8.26) la pila del núcleo: marca de agua «${p:-no se dice}» (menos de 4096), $(grep -c '^\*\*\* tareas' $S) avisos de desborde"; fi
mira "(auditoría 02/12/2026) exFAT: una carpeta no se mueve dentro de una suya (por su nombre corto, BUCLED~1, tampoco), y sigue donde estaba" \
  "^No puedo llamar .*x a .*bucledelargo: " "[Hh][Ii][Jj][Oo]"
if [ $hay_ntfs = 1 ]; then
  mira "QEMU, un disco SATA con una partición NTFS y otra exFAT de 6 GB: las dos se montan solas, con su letra (C: y D:), y se dice lo que son" \
    "^disco 0: QEMU HARDDISK, [0-9]* MB, NTFS, exFAT (SATA)\.$" "^unidades: C: (disco 0, SATA, NTFS) D: (disco 0, SATA, exFAT) M: (en memoria)"
else
  mira "QEMU, un disco SATA con una partición vacía (sin mkntfs) y otra exFAT de 6 GB: la exFAT se monta sola, con su letra (C:), y se dice lo que es" \
    "^disco 0: QEMU HARDDISK, [0-9]* MB, .*exFAT (SATA)\.$" "^unidades: C: (disco 0, SATA, exFAT) M: (en memoria)"
fi
if [ $hay_ntfs = 1 ]; then
  sed -n '/fsmira arbol c:/,/fsmira arbol d:/p' $X/q.sal | tr -d '\r' > $X/qn.sal
  # (NOMBRES-DISCO) «Querida María, ¿qué tal está usted?.txt» (ntfs-3g deja crearlo;
  # Windows, no) lleva «?»: las llamadas ya no lo dan (pruebas_nombres.sh); el
  # código de NTFS sí lo lee (arriba, con fsprueba). Si saliera, aquí sobraría
  grep -v 'usted?\.txt|' $X/espqn.txt > $X/espqn2.txt
  if python3 -I $F/compara.py $X/espqn2.txt $X/qn.sal > $X/cmpqn.txt && [ "$(grep -c 'usted?\.txt|' $X/espqn.txt)" = 1 ]; then ok "QEMU, NTFS: FSMIRA lo lee todo por las llamadas de siempre y cuadra ($(tail -1 $X/cmpqn.txt)); el de nombre con «?» no se da"
  else ko "QEMU, NTFS: no cuadra:"; head -5 $X/cmpqn.txt | sed 's/^/        /'; fi
fi
sed -n "/fsmira arbol $LX:/,/fsmira lee/p" $X/q.sal | tr -d '\r' > $X/qx.sal
if python3 -I $F/compara.py $X/espqx.txt $X/qx.sal > $X/cmpqx.txt; then ok "QEMU, exFAT: FSMIRA lo lee todo y cuadra ($(tail -1 $X/cmpqx.txt))"
else ko "QEMU, exFAT: no cuadra:"; head -5 $X/cmpqx.txt | sed 's/^/        /'; fi
mira "QEMU, exFAT: un archivo de 4,7 GB (el tamaño de 64 bits): se ve, se lee hasta los 4 GB (lo de al lado de los 4 GB, bien) y no se deja abrir para escribir, con su motivo" \
  "^G .Grande.grande.bin|4294967295" "^fsmira: leídos 15 desde 4294967264: 7940588C" "^fsmira: leídos 25 desde 0: " "^fsmira: $LX:.grande.grande.bin: mide más de 4 GB: se puede leer (lo primero), pero no cambiar$"
if [ $hay_ntfs = 1 ]; then
  mira "QEMU, NTFS (desde NTFS-ESCRITURA, de leer y escribir): abrir para escribir y COPY a C: (de exFAT a NTFS) van; el cifrado (EFS), «está cifrado»" \
    "^fsmira: se ha abierto para escribir$" "^M:.>copy d:.María.txt c:.x.txt$" "está cifrado (EFS, de Windows): no se puede abrir"
  ! grep -q "^No puedo crear c:.x.txt" $X/q.sal || ko "QEMU, NTFS: COPY a C: no ha ido: $(grep '^No puedo crear c:.x.txt' $X/q.sal)"
fi
dd if=$X/q.img of=$X/qx2.vol bs=512 skip=$EX count=$((6144 * 2048)) conv=sparse status=none
python3 -I $F/exfat.py mira $X/qx2.vol --arbol > $X/qx2.mira; r=$?
python3 -I - "$X" $hay_ntfs > $X/qx2.esp <<'EOF'
import sys, zlib
x = sys.argv[1]
crc = {}
# de dónde salió lo copiado: de NTFS (espqn.txt) o, sin mkntfs, del propio exFAT
if sys.argv[2] == '1':
    de, rutas = 'espqn.txt', ('\\disperso.bin', '\\Comprimidos\\mezcla.txt', '\\pequeño.txt')
else:
    de, rutas = 'espqx.txt', ('\\Fotos\\copia.bin', '\\Fotos\\copia.bin', '\\muchos\\arch7.txt')
for l in open(x + '/' + de, encoding='utf-8'):
    if l.count('|') < 2:
        continue
    r, t, c = l[2:].strip().rsplit('|', 2)
    crc[r] = t + '|' + c
for r in rutas:
    print(crc.get(r, '-'))
print('%08X' % zlib.crc32('Querida señora: ¿qué tal está? \r\n'.encode('cp437')))
EOF
if [ $r = 0 ] && grep -q "^A .Mezcla-renombrada.txt|$(sed -n 2p $X/qx2.esp)$" $X/qx2.mira && grep -q "^A .Disperso-copiado.bin|$(sed -n 1p $X/qx2.esp)$" $X/qx2.mira \
  && grep -q "^A .Carpeta-ñandú.Pequeño-con-acento.txt|$(sed -n 3p $X/qx2.esp)$" $X/qx2.mira && [ "$(grep -c '^A .muchos2.' $X/qx2.mira)" = 300 ] \
  && ! grep -q "borrar.txt\|mezcla.txt|" $X/qx2.mira && grep -q "^A .María.txt|" $X/qx2.mira; then
  ok "QEMU, exFAT escrito por el núcleo: exfat.py lo da por sano (limpio, el mapa, las sumas) y con lo escrito ($( [ $hay_ntfs = 1 ] && echo 'lo comprimido y lo disperso de NTFS, copiado igual' || echo 'copias dentro del propio exFAT' ); 300 archivos en una carpeta nueva; los nombres con ñ y acentos; lo borrado y lo renombrado)"
else ko "QEMU, exFAT escrito: no está bien:"; grep "MAL\|María\|Mezcla\|Disperso\|Pequeño" $X/qx2.mira | head -8 | sed 's/^/        /'; fi

[ -n "${DEPURA_A:-}" ] && cp $X/q.sal $X/qx2.mira $X/qx2.esp $X/espqx.txt "$DEPURA_A"/
# ---- 3. una memoria USB exFAT enchufada en marcha ----
python3 -I $F/exfat.py haz $X/u.img 32 $T/Documentos --etiqueta "USB" > /dev/null
python3 -I $F/exfat.py mira $X/u.img --arbol > $X/espu.txt
ESCRIBE=1 ARRANQUE="ordenes escritura=usb" MODULOS=$X/ORDENES.BIN,$X/FSMIRA.BIN QEMU_MAS="-device usb-ehci,id=u" $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 M:\\\\>" \
  ":monitor drive_add 0 if=none,id=ma,file=$X/u.img,format=raw" ":monitor device_add usb-storage,bus=u.0,drive=ma,id=mema" ":pausa 4" \
  "fsmira arbol d:\\" ":hasta 60 2 M:\\\\>" "echo hola > d:\\Señal-de-la-USB.txt" ":hasta 60 3 M:\\\\>" salir "quitar d" ":pausa 1" apagar > $X/u.sal 2>&1
S=$X/u.sal
mira "una memoria USB exFAT enchufada en marcha: se monta sola, con su letra (D:), y se lee y se escribe" "recién enchufado, D: (exFAT)" "^fsmira: 1 archivos, 0 errores$"
if python3 -I $F/exfat.py mira $X/u.img --arbol > $X/u.mira && grep -q "^A .Señal-de-la-USB.txt|" $X/u.mira; then ok "la memoria USB exFAT, quitada con seguridad: sana y con lo escrito"
else ko "la memoria USB exFAT no está bien:"; grep MAL $X/u.mira | head -4 | sed 's/^/        /'; fi

# ---- 4. un disco estropeado: el núcleo sigue ----
cp --sparse=always $X/q.img $X/r.img
python3 -I $F/estropea.py $X/r.img $X/r.img 7 400 --zonas 2048-2200,$EX-$((EX + 800))
ESCRIBE=1 SATA=$X/r.img ARRANQUE=ordenes MODULOS=$X/ORDENES.BIN,$X/FSMIRA.BIN timeout 600 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 M:\\\\>" \
  "fsmira arbol c:\\" ":hasta 200 2 M:\\\\>" "fsmira arbol d:\\" ":hasta 200 3 M:\\\\>" "dir d:\\" ":hasta 60 4 M:\\\\>" "ver" ":hasta 30 5 M:\\\\>" salir apagar > $X/r.sal 2>&1
S=$X/r.sal
mira "un disco con NTFS y exFAT estropeados (400 octetos al azar en sus arranques, la MFT y las carpetas): el núcleo no se cuelga y el intérprete sigue" "^M:.>ver$" "Hispa-Pentium"

# ---- 5. sin «escritura»: ni un sector ----
cp $X/u.img $X/u2.img
SOLO_LECTURA=1 ESCRIBE=1 ARRANQUE=ordenes SATA=$X/u2.img MODULOS=$X/ORDENES.BIN,$X/FSMIRA.BIN $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 60 1 M:\\\\>" \
  "echo no > c:\\no.txt" ":hasta 30 2 M:\\\\>" "md c:\\nada" ":hasta 30 3 M:\\\\>" "del c:\\Señal-de-la-USB.txt" ":hasta 30 4 M:\\\\>" salir apagar > $X/v.sal 2>&1
if cmp -s $X/u.img $X/u2.img; then ok "exFAT sin «escritura» en la línea del cargador: no se escribe ni un sector"; else ko "exFAT sin «escritura»: el disco ha cambiado"; fi
}
