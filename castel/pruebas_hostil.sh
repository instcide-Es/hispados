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
# el núcleo y ORDENES para las pasadas de QEMU (una vez: los usan la 7 y la 8). nasm tarda
# minutos con el núcleo: hostil_semilla_fondo lo deja compilando mientras corre lo de Linux
# (y, con «viejo», también el núcleo del camino de antes de la 8: fat_a_trozos diciendo
# siempre NINGUNO, con el fat.cas de $X/fd-viejo/n) y hostil_semilla lo espera
local semilla_pid= vieja_pid=
hostil_semilla_fondo() {
  [ -n "$semilla_pid" ] || [ -s $X/SEMILLA.BIN ] || {
    ( python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.tmp && mv $X/SEMILLA.tmp $X/SEMILLA.BIN ) &
    semilla_pid=$!
  }
  [ "${1:-}" = viejo ] && [ -z "$vieja_pid" ] && {
    ( rm -rf $X/fd-viejo/k; mkdir -p $X/fd-viejo/k; cp $AQUI/nucleo32/*.cas $X/fd-viejo/k/; cp $X/fd-viejo/n/fat.cas $X/fd-viejo/k/fat.cas
      python3 -I $AQUI/ccastel.py $X/fd-viejo/k/semilla.cas -I $AQUI/nucleo32 -o $X/fd-viejo/semilla.asm > $X/fd-viejo/semilla.txt 2>&1 && nasm -f bin $X/fd-viejo/semilla.asm -o $X/fd-viejo/SEMILLA.tmp && mv $X/fd-viejo/SEMILLA.tmp $X/fd-viejo/SEMILLA.BIN ) &
    vieja_pid=$!
  }
  return 0
}
hostil_semilla() {
  hostil_semilla_fondo
  [ -z "$semilla_pid" ] || wait $semilla_pid
  [ -s $X/ORDENES.BIN ] || { python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uordenes.cas -o $X/uo.asm > /dev/null 2>&1 && nasm -f bin $X/uo.asm -o $X/ORDENES.BIN; }
  [ -s $X/SEMILLA.BIN ] && [ -s $X/ORDENES.BIN ]
}
# ---- 8. (FATDIF, 25/12/2026) fat_a_trozos (FAT-A-TROZOS): la diferencial de la cuenta de
# libres y del primer libre frente al recorrido de siempre (F-1), y un sector de la FAT que
# no se lee dentro de un trozo (F-2). La orden «fatdif» del arnés (Fat.prueba_trozos, con
# el cerrojo de la FAT) y fsprueba/fatdif.py, que prepara las FAT y hace de juez leyendo la
# imagen por su cuenta. Con FATDIF_SOLO=1, solo esto; con FATDIF_ROMPE=tope, mascara,
# sucio1 o sucio2, con fat_a_trozos roto a propósito de esa manera (tiene que salir FAIL).
hostil_fatdif() {
  local J=$F/fatdif.py n m k c v q i t cazan cuales mut fd_n=() fd_o=() BINFD=
  local clase clusters fat_lba fat_sectores por_sector ultimo en_ultimo libres primero sp por_cluster b cuantos
  echo "  -- (FATDIF) fat_a_trozos: la diferencial de la cuenta y del primer libre, y el sector que no se lee --"
  # fat.cas con fat_a_trozos cambiado en un sitio (los mutantes, y «viejo»: fat_a_trozos
  # dice siempre NINGUNO, que es el camino de antes del arreglo) -> $X/fd-<nombre>/FATPRUEBA.BIN
  fd_muta() {
    rm -rf $X/fd-$1; mkdir -p $X/fd-$1/n; cp $AQUI/nucleo32/fat.cas $AQUI/nucleo32/exfat.cas $AQUI/nucleo32/ntfs.cas $AQUI/nucleo32/ntfsesc.cas $AQUI/nucleo32/iso.cas $AQUI/nucleo32/nombres.cas $AQUI/nucleo32/zonas.cas $X/fd-$1/n/
    python3 -I - $1 $X/fd-$1/n/fat.cas <<'EOF' || return 1
import sys
que, ruta = sys.argv[1], sys.argv[2]
s = open(ruta, encoding='utf-8').read()
a = s.index('    función fat_a_trozos(c: nat32, contar: bool): nat32')
b = s.index('    función reserva_cluster(): nat32')
f = s[a:b]
cambios = {
    # el tope del trozo leído: cuenta también las entradas del último sector que no son de ningún cluster
    'tope': ('                tope := ((s - fat_inicio + k) * SECTOR) div ancho\n                si tope > clusters + 2 entonces tope := clusters + 2 fin\n',
             '                tope := ((s - fat_inicio + k) * SECTOR) div ancho\n'),
    # la máscara de FAT32: una entrada libre con los bits de arriba puestos pasa por ocupada
    'mascara': (' yb 0x0FFFFFFF fin\n', ' yb 0xFFFFFFFF fin\n'),
    # el sector que hay en fat_buf se lee del disco (y no de la memoria, donde puede estar cambiado)
    'sucio1': ('            si s = fat_buf_sector entonces\n', '            si s = NINGUNO entonces\n'),
    # el trozo no se para delante del sector que hay en fat_buf: lo lee del disco, dentro del trozo
    'sucio2': ('                si fat_buf_sector <> NINGUNO y fat_buf_sector > s y fat_buf_sector - s < k entonces k := fat_buf_sector - s fin\n', ''),
    # el camino de antes: fat_a_trozos no mira nada
    'viejo': ('        si clase = 12 entonces devolver NINGUNO fin\n', '        si clase <> 0 entonces devolver NINGUNO fin\n'),
}
if que not in cambios:
    sys.exit('no hay tal cambio: ' + que)
viejo, nuevo = cambios[que]
if f.count(viejo) != 1:
    sys.exit('el cambio «%s» no encuentra su sitio en fat_a_trozos (%d veces)' % (que, f.count(viejo)))
open(ruta, 'w', encoding='utf-8').write(s[:a] + f.replace(viejo, nuevo) + s[b:])
EOF
    hostil_compila $X/fd-$1/n $X/fd-$1/fs && cp $X/fd-$1/fs/FATPRUEBA.BIN $X/fd-$1/FATPRUEBA.BIN
  }
  # (QEMU) los dos núcleos, compilándose mientras corre lo de Linux
  if [ "${HOSTIL_QEMU:-1}" = 1 ] && [ -z "${FATDIF_ROMPE:-}" ]; then
    if fd_muta viejo > $X/fd-viejo.txt 2>&1; then hostil_semilla_fondo viejo; else ko "FATDIF: no se hace el fat.cas del camino de antes ($(tail -1 $X/fd-viejo.txt))"; fi
  fi
  if [ -n "${FATDIF_ROMPE:-}" ]; then
    if ! fd_muta $FATDIF_ROMPE > $X/fd-rompe.txt 2>&1; then ko "FATDIF_ROMPE=$FATDIF_ROMPE: no se hace: $(tail -1 $X/fd-rompe.txt)"; return; fi
    BINFD=$X/fd-$FATDIF_ROMPE/FATPRUEBA.BIN
    echo "        (FATDIF_ROMPE=$FATDIF_ROMPE: fat_a_trozos roto a propósito; tiene que salir FAIL)"
  fi
  # ---- los volúmenes: FAT16 (el último sector de su FAT, a medias), FAT16 pequeña (su
  # segundo trozo, de 2 sectores), FAT32 pequeña (20 trozos), FAT12 (no se mira a trozos)
  hostil_fat 16 20480 fd16 && hostil_fat 16 4400 fd16p && hostil_fat 32 40960 fd32 && hostil_fat 12 2048 fd12 \
    || { ko "FATDIF: no se hacen los volúmenes (mkfs.fat, mtools)"; return; }
  eval "$(python3 -I $J datos $X/fd16.img 64)"
  if [ $clase != 16 ] || [ $en_ultimo = $por_sector ] || [ $fat_sectores -le 32 ]; then ko "FATDIF: el FAT16 de prueba no vale (clase $clase, $en_ultimo de $por_sector en el último sector, FAT de $fat_sectores sectores)"; return; fi
  # prepara: nombre base cambios de fatdif.py («azar 1», «llena ultimo», «sininfo»; varios, con «+»)
  fd_prepara() {
    local n=$1 b=$2 x; shift 2
    cp --sparse=always $X/$b.img $X/fd-$n.img; : > $X/fd-$n.haz
    IFS=+ read -r -a x <<< "$*"
    for q in "${x[@]}"; do [ -z "$q" ] || python3 -I $J ${q%% *} $X/fd-$n.img 64 $( [ "$q" = "${q#* }" ] || echo ${q#* } ) >> $X/fd-$n.haz 2>&1 || return 1; done
    cp --sparse=always $X/fd-$n.img $X/fd-$n.antes
  }
  # una diferencial: nombre, órdenes, qué es, [igual: la imagen tiene que quedar como estaba]
  fd_dif() {
    local n=$1 o=$2 que=$3 j cab ver
    fd_n+=("$n"); fd_o+=("$o")
    S=$X/fd-$n.txt; BIN=$BINFD hostil_corre fd-$n.img x 64 rw "$o"
    python3 -I $J juzga $S $X/fd-$n.antes:64 > $X/fd-$n.juez 2>&1; j=$?
    cab=$(grep -a -c '^fatdif: FAT' $S); ver=$(grep -a -c '^fatdif: iguales: ' $S)
    {
      echo "        --- $n: $que ($(tail -1 $X/fd-$n.haz 2> /dev/null))"
      grep -a '^monta\|^fatdif:\|^libres:\|^pon\|^juez\|COLGADO' $S $X/fd-$n.juez | sed 's/^[^:]*:/        /'
    } >> $X/fd-salida.txt
    if [ $j = 0 ] && [ $cab -ge 1 ] && [ $cab = $ver ] && ! grep -aq 'DISTINTO\|COLGADO\|fatdif: ERROR' $S && grep -aq '^fin 0' $S \
       && { [ "${4:-}" != igual ] || cmp -s $X/fd-$n.img $X/fd-$n.antes; }; then
      ok "FATDIF, $que: $(grep -a '^fatdif: FAT' $S | head -1 | sed 's/^fatdif: \(FAT[0-9]*, [0-9]* clusters\).*con \([0-9]* entradas de [0-9]*\).*/\1 (el último sector de su FAT, \2)/'): $(grep -a -m1 '^fatdif: cuenta' $S | sed 's/^fatdif: //'); $cab diferenciales, $(grep -a '^fatdif: iguales' $S | sed 's/.*iguales: \([0-9]*\) parejas.*/\1/' | paste -sd+ | bc) parejas iguales, y el juez (la imagen, leída desde fuera) dice los mismos números$( [ "${4:-}" = igual ] && echo '; la imagen queda octeto a octeto como estaba')"
    else
      ko "FATDIF, $que: $(grep -a -h 'DISTINTO\|COLGADO\|ERROR\|MAL\|^   ' $S $X/fd-$n.juez | head -8 | tr '\n' '|') (juez $j, $ver de $cab iguales$( [ "${4:-}" = igual ] && ! cmp -s $X/fd-$n.img $X/fd-$n.antes && echo '; la imagen ha cambiado'))"
    fi
  }
  : > $X/fd-salida.txt
  # los clusters que se ensucian: en el primer sector de la FAT, en medio del primer trozo
  # (el sector 10), en su último sector (31), en el primero del segundo (32), en medio del
  # segundo (45) y en el último sector de la FAT
  fd_sucios() {  # -> las órdenes fatdif:sucio=..., de la imagen $1
    eval "$(python3 -I $J datos $X/$1 64)"
    local o= s
    for s in 0 10 31 32 45 $ultimo; do
      [ $s -le $ultimo ] || continue
      c=$((s * por_sector + 7)); [ $c -lt $((clusters + 2)) ] || c=$((clusters + 1))
      o="$o|fatdif:sucio=$c,azar=60"
    done
    echo "${o#|}|fatdif:sucio=$((clusters + 1)),azar=50"
  }
  # 1. FAT16 con el último sector de la FAT a medias
  fd_prepara f16sano fd16 && fd_dif f16sano 'libres|fatdif:azar=300' "FAT16 sana, con archivos" igual
  fd_prepara f16azar fd16 "azar 1" && fd_dif f16azar 'libres|fatdif:azar=1000' "FAT16 con la FAT al azar" igual
  eval "$(python3 -I $J datos $X/fd-f16azar.antes 64)"
  if grep -aq "^libres: $libres\$" $X/fd-f16azar.txt; then ok "FATDIF, FAT16 al azar: la cuenta de verdad (clusters_libres, por cuenta_libres) dice $libres, lo que hay en la imagen"
  else ko "FATDIF, FAT16 al azar: clusters_libres dice «$(grep -a -m1 '^libres' $X/fd-f16azar.txt)» y en la imagen hay $libres"; fi
  fd_prepara f16peq fd16p "azar 2" && fd_dif f16peq 'libres|fatdif:azar=1000' "FAT16 pequeña (la FAT, en dos trozos: el segundo, corto) al azar" igual
  # 3. con fat_buf SUCIO (tras un pon_fat sin guardar) en el momento de comparar
  fd_prepara f16sucio fd16 "azar 3" && fd_dif f16sucio "$(fd_sucios fd-f16sucio.img)" "FAT16 al azar con un sector de la FAT SUCIO en la memoria (en 7 sitios: el primero, en medio de un trozo, sus orillas, el último)" igual
  fd_prepara f16psucio fd16p "azar 4" && fd_dif f16psucio "$(fd_sucios fd-f16psucio.img)" "FAT16 pequeña al azar con un sector SUCIO" igual
  # 4. LLENA (cero libres), y llena menos el último cluster
  head -c 300 /dev/urandom > $X/fd-uno.bin
  fd_prepara f16llena fd16 "llena" && fd_dif f16llena 'libres|fatdif:azar=40|pon:\x.bin=fd-uno.bin|libres' "FAT16 LLENA (cero libres)"
  if grep -aq '^libres: 0$' $X/fd-f16llena.txt && grep -aq -E '^pon: (lleno|error)|^pon .x.bin: error' $X/fd-f16llena.txt && ! grep -aq '^libres: [1-9]' $X/fd-f16llena.txt; then ok "FATDIF, FAT16 llena: clusters_libres dice 0 y escribir un archivo dice que no cabe ($(grep -a -m1 '^pon' $X/fd-f16llena.txt))"
  else ko "FATDIF, FAT16 llena: $(grep -a '^libres\|^pon' $X/fd-f16llena.txt | tr '\n' '|')"; fi
  fd_prepara f16ultimo fd16 "llena ultimo" && fd_dif f16ultimo 'libres|fatdif:azar=40|pon:\x.bin=fd-uno.bin|libres' "FAT16 llena menos el ÚLTIMO cluster"
  eval "$(python3 -I $J datos $X/fd-f16ultimo.img 64)"
  if [ "$(grep -a '^libres: ' $X/fd-f16ultimo.txt | tr '\n' ' ')" = "libres: 1 libres: 0 " ] && grep -aq '^pon .x.bin: 300 octetos, cerrar 0' $X/fd-f16ultimo.txt && [ $libres = 0 ]; then ok "FATDIF, FAT16 llena menos el último cluster: clusters_libres dice 1, un archivo de un cluster se escribe (en el último: en la imagen ya no queda ninguno libre) y entonces dice 0"
  else ko "FATDIF, FAT16 llena menos el último: $(grep -a '^libres\|^pon' $X/fd-f16ultimo.txt | tr '\n' '|') (libres en la imagen: $libres)"; fi
  # 2. FAT32 pequeña
  fd_prepara f32sano fd32 && fd_dif f32sano 'fatdif:azar=300' "FAT32 sana, con archivos" igual
  fd_prepara f32azar fd32 "azar 5+sininfo" && fd_dif f32azar 'libres|fatdif:azar=600' "FAT32 con la FAT al azar (y libres con los bits de arriba puestos)"
  eval "$(python3 -I $J datos $X/fd-f32azar.antes 64)"
  if grep -aq "^libres: $libres\$" $X/fd-f32azar.txt; then ok "FATDIF, FAT32 al azar, sin la cuenta en el sector de información: la cuenta de verdad (la que se escribe en él) dice $libres, lo que hay en la imagen"
  else ko "FATDIF, FAT32 al azar: clusters_libres dice «$(grep -a -m1 '^libres' $X/fd-f32azar.txt)» y en la imagen hay $libres"; fi
  # (y lo que queda escrito en el sector de información tras escribir un archivo)
  fd_prepara f32info fd32 "sininfo" && { S=$X/fd-f32info.txt; BIN=$BINFD hostil_corre fd-f32info.img x 64 rw 'pon:\x.bin=fd-uno.bin'; }
  eval "$(python3 -I $J datos $X/fd-f32info.img 64)"
  k=$(python3 -I -c "import struct,sys; d=open(sys.argv[1],'rb').read(); o=(64+struct.unpack_from('<H',d,64*512+48)[0])*512; print(struct.unpack_from('<I',d,o+488)[0])" $X/fd-f32info.img)
  if [ "$k" = "$libres" ] && grep -aq '^pon .x.bin: 300 octetos, cerrar 0' $S; then ok "FATDIF, FAT32 sin la cuenta en el sector de información: tras escribir un archivo, el sector de información dice $k libres, los que hay en la FAT de la imagen"
  else ko "FATDIF, FAT32: el sector de información dice $k libres y en la FAT hay $libres ($(grep -a -m1 '^pon' $S))"; fi
  # 5. FAT32 con el sector sucio en medio de un trozo (y en los demás sitios)
  fd_prepara f32sucio fd32 "azar 6+sininfo" && fd_dif f32sucio "$(fd_sucios fd-f32sucio.img)" "FAT32 al azar con un sector de la FAT SUCIO en la memoria (en 7 sitios: en medio de un trozo, sus orillas...)" igual
  fd_prepara f32llena fd32 "llena+sininfo" && fd_dif f32llena 'libres|fatdif:azar=40|pon:\x.bin=fd-uno.bin|libres' "FAT32 LLENA (cero libres)"
  if grep -aq '^libres: 0$' $X/fd-f32llena.txt && grep -aq -E '^pon: (lleno|error)|^pon .x.bin: error' $X/fd-f32llena.txt && ! grep -aq '^libres: [1-9]' $X/fd-f32llena.txt; then ok "FATDIF, FAT32 llena: clusters_libres dice 0 y escribir un archivo dice que no cabe ($(grep -a -m1 '^pon' $X/fd-f32llena.txt))"
  else ko "FATDIF, FAT32 llena: $(grep -a '^libres\|^pon' $X/fd-f32llena.txt | tr '\n' '|')"; fi
  fd_prepara f32ultimo fd32 "llena ultimo+sininfo" && fd_dif f32ultimo 'libres|fatdif:azar=40|pon:\x.bin=fd-uno.bin|libres' "FAT32 llena menos el ÚLTIMO cluster"
  eval "$(python3 -I $J datos $X/fd-f32ultimo.img 64)"
  if [ "$(grep -a '^libres: ' $X/fd-f32ultimo.txt | tr '\n' ' ')" = "libres: 1 libres: 0 " ] && grep -aq '^pon .x.bin: 300 octetos, cerrar 0' $X/fd-f32ultimo.txt && [ $libres = 0 ]; then ok "FATDIF, FAT32 llena menos el último cluster: clusters_libres dice 1, un archivo de un cluster se escribe (en el último) y entonces dice 0"
  else ko "FATDIF, FAT32 llena menos el último: $(grep -a '^libres\|^pon' $X/fd-f32ultimo.txt | tr '\n' '|') (libres en la imagen: $libres)"; fi
  # la FAT12 no se mira a trozos: fat_a_trozos dice NINGUNO y se cuenta como siempre
  cp $X/fd12.img $X/fd-f12.img; S=$X/fd-f12.txt; BIN=$BINFD hostil_corre fd-f12.img x 64 rw 'fatdif|libres'
  if grep -aq '^fatdif: cuenta de libres: a trozos NINGUNO, sector a sector [0-9]*: a trozos no se puede' $S && grep -aq '^fatdif: iguales: 1 parejas, 0 distintas; a trozos no se puede en 1;' $S && [ "$(sed -n 's/^fatdif: cuenta.*sector a sector \([0-9]*\):.*/\1/p' $S)" = "$(sed -n 's/^libres: //p' $S)" ]; then ok "FATDIF, FAT12: fat_a_trozos no la mira (NINGUNO) y la cuenta es la de siempre ($(sed -n 's/^libres: //p' $S) libres)"
  else ko "FATDIF, FAT12: $(grep -a '^fatdif\|^libres' $S | tr '\n' '|')"; fi
  # ---- (FATDIF2, 25/12/2026) clusters de MÁS DE UN SECTOR (todo lo de arriba va con «-s 1»,
  # y en una memoria de verdad son de 8 o de 64): FAT16 con clusters de 8 y de 64 sectores y
  # FAT32 con clusters de 8 (la de 64 no cabe en el Discos del arnés, de 2 GiB: va en QEMU,
  # más abajo). Con «-s 64» mkfs.fat redondea la FAT hacia arriba: le sobran sectores enteros
  # detrás del último que tiene clusters. Y una FAT16 con el último sector de su FAT JUSTO
  # LLENO (256 entradas de 256). Las imágenes, con huecos (son de hasta 300 MB, y 2 GB)
  fd_fat() {             # clase KB sectores_por_cluster nombre [más para mkfs.fat] -> $X/<nombre>.img (.sec)
    local v=$X/$4.vol
    rm -f $v $X/$4.img; mkfs.fat -C -F $1 -s $3 ${5:-} -n PRUEBA $v $2 > /dev/null 2>&1 || return 1
    mcopy -i $v $X/src/a.txt $X/src/medio.bin $X/src/otro.bin ::/ && mmd -i $v ::/uno ::/uno/dos \
      && mcopy -i $v $X/src/uno/b.bin ::/uno/ && mcopy -i $v $X/src/uno/dos/c.bin ::/uno/dos/ || return 1
    head -c $((64 * 512)) /dev/zero | tr '\0' '\356' > $X/$4.img
    dd if=$v of=$X/$4.img bs=1M oflag=seek_bytes seek=$((64 * 512)) conv=sparse,notrunc status=none || return 1
    truncate -s $(( 64 * 512 + $(stat -c %s $v) )) $X/$4.img
    head -c $((2048 * 512)) /dev/zero | tr '\0' '\356' >> $X/$4.img
    echo $(( $(stat -c %s $v) / 512 )) > $X/$4.sec; rm -f $v
  }
  if ! { fd_fat 16 49152 8 fd16s8 && fd_fat 16 307200 64 fd16s64 && fd_fat 32 286720 8 fd32s8 && fd_fat 16 10208 1 fd16j "-R 4"; }; then ko "FATDIF: no se hacen los volúmenes con clusters de varios sectores (mkfs.fat, mtools, dd)"
  else
    # (las semillas del azar, elegidas: con pocos clusters, una racha larga puede dejar la FAT
    # casi toda libre o casi toda ocupada; con estas, entre un tercio y dos tercios libres)
    for v in "fd16s8 16 8 no 16 18" "fd16s64 16 64 no 17 27" "fd32s8 32 8 no 22 19" "fd16j 16 1 justo 21 26"; do
      set -- $v; b=$1
      eval "$(python3 -I $J datos $X/$b.img 64)"
      if [ $clase != $2 ] || [ $por_cluster != $3 ] || { [ $4 = justo ] && [ $en_ultimo != $por_sector ]; } || { [ $4 != justo ] && [ $ultimo -lt 33 ]; }; then
        ko "FATDIF: el volumen $b no vale (FAT$clase, clusters de $por_cluster sectores, $en_ultimo de $por_sector en el último sector de la FAT, el $ultimo)"; continue
      fi
      t="FAT$2 con clusters de $3 sectores ($(( $(cat $X/$b.sec) / 2048 )) MB; su FAT, de $fat_sectores sectores, y los clusters llegan al $ultimo)"
      [ $4 = justo ] && t="FAT16 con el último sector de su FAT JUSTO LLENO (clusters de $3 sector)"
      m=; [ $2 = 32 ] && m=+sininfo
      # la cuenta y el primer libre, con la FAT al azar; y la cuenta de verdad
      fd_prepara ${b}azar $b "azar $5$m" && fd_dif ${b}azar 'libres|fatdif:azar=300' "$t, al azar" $( [ $2 = 32 ] || echo igual )
      eval "$(python3 -I $J datos $X/fd-${b}azar.antes 64)"
      if grep -aq "^libres: $libres\$" $X/fd-${b}azar.txt; then ok "FATDIF, $b al azar: la cuenta de verdad (clusters_libres) dice $libres, lo que hay en la imagen"
      else ko "FATDIF, $b al azar: clusters_libres dice «$(grep -a -m1 '^libres' $X/fd-${b}azar.txt)» y en la imagen hay $libres"; fi
      # con fat_buf SUCIO
      fd_prepara ${b}sucio $b "azar $6$m" && fd_dif ${b}sucio "$(fd_sucios fd-${b}sucio.img)" "$t, al azar con un sector de la FAT SUCIO en la memoria" igual
      # llena menos el último cluster
      fd_prepara ${b}ult $b "llena ultimo$m" && fd_dif ${b}ult 'libres|fatdif:azar=40|pon:\x.bin=fd-uno.bin|libres' "$t, llena menos el ÚLTIMO cluster"
      eval "$(python3 -I $J datos $X/fd-${b}ult.img 64)"
      if [ "$(grep -a '^libres: ' $X/fd-${b}ult.txt | tr '\n' ' ')" = "libres: 1 libres: 0 " ] && grep -aq '^pon .x.bin: 300 octetos, cerrar 0' $X/fd-${b}ult.txt && [ $libres = 0 ]; then ok "FATDIF, $b llena menos el último cluster: clusters_libres dice 1, un archivo de un cluster se escribe (en el último) y entonces dice 0"
      else ko "FATDIF, $b llena menos el último: $(grep -a '^libres\|^pon' $X/fd-${b}ult.txt | tr '\n' '|') (libres en la imagen: $libres)"; fi
    done
  fi
  [ -z "$BINFD" ] || { echo "        (lo de arriba, con fat_a_trozos roto: FATDIF_ROMPE=$FATDIF_ROMPE; la salida, en $X/fd-salida.txt)"; return; }

  # ---- la prueba de la prueba: fat_a_trozos roto a propósito de cuatro maneras (el tope,
  # la máscara de FAT32, el sector de la memoria leído del disco, el trozo que pasa por
  # encima del sector de la memoria): las mismas diferenciales tienen que decir DISTINTO
  for mut in tope mascara sucio1 sucio2; do
    if ! fd_muta $mut > $X/fd-$mut.txt 2>&1; then ko "FATDIF, mutante «$mut»: no se hace ($(tail -1 $X/fd-$mut.txt))"; continue; fi
    cazan=0; cuales=
    for i in "${!fd_n[@]}"; do
      case ${fd_n[$i]} in f16peq|f16psucio|f16llena|f32azar|f32sucio) ;; *) continue ;; esac
      cp $X/fd-${fd_n[$i]}.antes $X/fd-m.img
      S=$X/fd-m-$mut-${fd_n[$i]}.txt; BIN=$X/fd-$mut/FATPRUEBA.BIN hostil_corre fd-m.img x 64 rw "${fd_o[$i]}"
      if grep -aq '^fatdif: DISTINTO' $S; then cazan=$((cazan + 1)); cuales="$cuales ${fd_n[$i]}"; fi
    done
    if [ $cazan -ge 1 ]; then ok "FATDIF, la prueba caza el fallo «$mut» (fat_a_trozos roto a propósito en una copia): DISTINTO en $cazan de los 5 volúmenes con que se prueba ($cuales )"
    else ko "FATDIF, la prueba NO caza el fallo «$mut»: ninguna diferencial dice DISTINTO"; fi
  done

  # ---- F-2: un sector de la FAT que da error al leerlo (él solo o dentro de una orden de
  # varios sectores: el Discos del arnés, «malo:S»). Con el código de ahora y con el camino
  # de antes («viejo»: fat_a_trozos dice siempre NINGUNO): las mismas respuestas y la misma
  # imagen, octeto a octeto; nada colgado; y el volumen, sano para fsck.fat
  if [ ! -s $X/fd-viejo/FATPRUEBA.BIN ] && ! fd_muta viejo > $X/fd-viejo.txt 2>&1; then ko "FATDIF, F-2: no se hace el arnés con el camino de antes ($(tail -1 $X/fd-viejo.txt))"; return; fi
  head -c 3000000 /dev/urandom > $X/fd-grande.bin
  for k in 16 32; do
    cp $X/fd$k.img $X/fdb$k.img
    mcopy -i $X/fdb$k.img@@$((64 * 512)) $X/fd-grande.bin ::/grande.bin || { ko "FATDIF, F-2: mcopy no lleva el archivo grande a la FAT$k"; return; }
  done
  # nombre, imagen de partida, órdenes, qué es, lo que tiene que salir (expresiones de grep -E; con «!» delante, que no)
  fd_malo() {
    local n=$1 b=$2 o=$3 que=$4 l falta= sec; shift 4
    for q in nuevo viejo; do
      cp $X/$b $X/fd-e-$q.img
      S=$X/fd-$n-$q.txt; BIN=$( [ $q = viejo ] && echo $X/fd-viejo/FATPRUEBA.BIN || echo $X/FATPRUEBA.BIN ) hostil_corre fd-e-$q.img x 64 rw "$o"
      grep -a -v '^  \[\|^fatdif:' $S > $X/fd-$n-$q.cmp
    done
    S=$X/fd-$n-nuevo.txt
    for l in "$@"; do
      if [ "${l#!}" != "$l" ]; then grep -aqE -- "${l#!}" $S && falta="$falta sobra «${l#!}»;"; else grep -aqE -- "$l" $S || falta="$falta falta «$l»;"; fi
    done
    sec=$(( ($(stat -c %s $X/$b) / 512) - 64 - 2048 ))
    dd if=$X/fd-e-nuevo.img of=$X/fd-e.vol bs=512 skip=64 count=$sec status=none; fsck.fat -n $X/fd-e.vol > $X/fd-$n.fsck 2>&1 || falta="$falta fsck.fat: $(grep -a -v '^fsck\|^$' $X/fd-$n.fsck | head -2 | tr '\n' ' ');"
    {
      echo "        --- F-2, $n: $que"
      grep -a '^malo\|^fatdif: cuenta\|^fatdif: primer libre desde 2:\|^libres\|^pon\|COLGADO\|^fin' $S | awk '!v[$0]++' | sed 's/^/        /'
    } >> $X/fd-salida.txt
    if [ -z "$falta" ] && cmp -s $X/fd-$n-nuevo.cmp $X/fd-$n-viejo.cmp && cmp -s $X/fd-e-nuevo.img $X/fd-e-viejo.img && grep -aq '^fin 0' $S && ! grep -aq COLGADO $S $X/fd-$n-viejo.txt; then
      ok "FATDIF, F-2, $que: $(grep -a '^libres\|^pon' $S | tr '\n' ';' | sed 's/;$//; s/;/; /g'): lo mismo, y la misma imagen octeto a octeto, que por el camino de antes; nada colgado; fsck.fat, sin quejas"
    else
      ko "FATDIF, F-2, $que:$falta $(diff $X/fd-$n-viejo.cmp $X/fd-$n-nuevo.cmp | head -4 | tr '\n' '|')$(cmp -s $X/fd-e-nuevo.img $X/fd-e-viejo.img || echo ' la imagen no queda como por el camino de antes;') $(grep -a -h -m1 COLGADO $S $X/fd-$n-viejo.txt)"
    fi
  }
  eval "$(python3 -I $J datos $X/fdb16.img 64)"; sp=$((primero / por_sector)); t=$libres
  if [ $sp -lt 12 ] || [ $sp -gt 28 ]; then ko "FATDIF, F-2: el primer libre del FAT16 de prueba no cae donde hace falta (en el sector $sp de la FAT)"; return; fi
  fd_malo e1 fdb16.img "malo:$((fat_lba + 10))|fatdif|libres|pon:\\n.bin=nuevo.bin|malo:no|libres|arbol" \
    "FAT16 sin contar, con un sector de la FAT malo EN MEDIO DEL PRIMER TROZO (el 10)" \
    '^fatdif: cuenta de libres: a trozos NINGUNO, sector a sector FALLO' '^libres: 4294967295$' '^pon: error al escribir' "^libres: $t\$" '!^A .n.bin\|[1-9]'
  fd_malo e2 fdb16.img "libres|malo:$((fat_lba + sp + 3))|pon:\\n.bin=nuevo.bin|fatdif|malo:no|arbol|libres" \
    "FAT16 ya contada, con el sector malo DETRÁS del primer libre y dentro del mismo trozo (el $((sp + 3)); el primer libre, en el $sp): a trozos no se puede y por el camino de siempre el archivo se escribe" \
    '^pon .n.bin: 20000 octetos, cerrar 0' '^fatdif: primer libre desde 2: a trozos NINGUNO, sector a sector [0-9]+:' "^libres: $((t - 40))\$" '^A .n.bin\|20000\|'
  fd_malo e3 fdb16.img "libres|malo:$((fat_lba + 10))|pon:\\n.bin=nuevo.bin|malo:no|arbol|libres" \
    "FAT16 ya contada, con el sector malo DELANTE del primer libre (el 10)" \
    '^pon: error al escribir' '!^A .n.bin\|[1-9]' "^libres: $t\$"
  fd_malo e4 fdb16.img "malo:$((fat_lba + ultimo))|libres|pon:\\n.bin=nuevo.bin|malo:no|libres|arbol" \
    "FAT16 sin contar, con el ÚLTIMO sector de la FAT malo" \
    '^libres: 4294967295$' '^pon: error al escribir' "^libres: $t\$" '!^A .n.bin\|[1-9]'
  eval "$(python3 -I $J datos $X/fdb32.img 64)"; sp=$((primero / por_sector)); t=$libres
  fd_malo e5 fdb32.img "malo:$((fat_lba + sp + 3))|pon:\\n.bin=nuevo.bin|malo:no|arbol|libres" \
    "FAT32 con la cuenta en el sector de información, con el sector malo DETRÁS del primer libre (el $((sp + 3)); el primer libre, en el $sp)" \
    '^pon .n.bin: 20000 octetos, cerrar 0' '^A .n.bin\|20000\|' "^libres: $((t - 40))\$"
  fd_malo e6 fdb32.img "malo:$((fat_lba + sp))|pon:\\n.bin=nuevo.bin|malo:no|arbol|libres" \
    "FAT32 con la cuenta en el sector de información, con el sector malo DONDE está el primer libre (el $sp)" \
    '^pon: error al escribir' '!^A .n.bin\|[1-9]'
  cp $X/fdb32.img $X/fdb32s.img; python3 -I $J sininfo $X/fdb32s.img 64 > /dev/null
  fd_malo e7 fdb32s.img "malo:$((fat_lba + 300))|fatdif|libres|pon:\\n.bin=nuevo.bin|malo:no|libres|arbol" \
    "FAT32 sin la cuenta en el sector de información, con un sector malo en el DÉCIMO trozo (el 300)" \
    '^fatdif: cuenta de libres: a trozos NINGUNO, sector a sector FALLO' '^libres: 4294967295$' '^pon: error al escribir' "^libres: $t\$" '!^A .n.bin\|[1-9]'

  # ---- dentro del sistema (QEMU), con los discos de verdad: «pruebafatdif» en la línea del
  # cargador (semilla.cas: Fat.prueba_trozos en cada volumen FAT montado; solo lee)
  if [ "${HOSTIL_QEMU:-1}" = 1 ]; then
    hostil_semilla || { ko "FATDIF, QEMU: semilla.cas o uordenes.cas no compilan"; return; }
    # 1. tres controladores a la vez: IDE (FAT16), SATA/AHCI (FAT32) y una memoria USB (FAT16
    # pequeña, por xHCI), con la FAT al azar y tabla de particiones
    cp $X/fd16.img $X/fd-q16.img; cp $X/fd32.img $X/fd-q32.img; cp $X/fd16p.img $X/fd-qu.img
    python3 -I $J azar $X/fd-q16.img 64 7 > /dev/null && python3 -I $J azar $X/fd-q32.img 64 8 > /dev/null && python3 -I $J sininfo $X/fd-q32.img 64 > /dev/null && python3 -I $J azar $X/fd-qu.img 64 9 > /dev/null \
      && python3 -I $F/hostil.py mbr $X/fd-q16.img 06 $(cat $X/fd16.sec) 64 > /dev/null && python3 -I $F/hostil.py mbr $X/fd-q32.img 0C $(cat $X/fd32.sec) 64 > /dev/null && python3 -I $F/hostil.py mbr $X/fd-qu.img 06 $(cat $X/fd16p.sec) 64 > /dev/null \
      || { ko "FATDIF, QEMU: no se hacen los discos"; return; }
    # (FATDIF2) y dos más, con clusters de 64 sectores: una FAT32 de 2,1 GB (la que no cabe en
    # el arnés; con huecos: ocupa menos de 1 MB) en el segundo puerto de la AHCI y una FAT16
    # de 300 MB en otra memoria USB
    fd_fat 32 2201600 64 fd32s64 && cp --sparse=always $X/fd16s64.img $X/fd-qu64.img \
      && python3 -I $J azar $X/fd32s64.img 64 10 > /dev/null && python3 -I $J sininfo $X/fd32s64.img 64 > /dev/null && python3 -I $J azar $X/fd-qu64.img 64 29 > /dev/null \
      && python3 -I $J mbr $X/fd32s64.img 64 0C $(cat $X/fd32s64.sec) > /dev/null && python3 -I $J mbr $X/fd-qu64.img 64 06 $(cat $X/fd16s64.sec) > /dev/null \
      || { ko "FATDIF, QEMU: no se hacen los discos con clusters de 64 sectores"; return; }
    eval "$(python3 -I $J datos $X/fd32s64.img 64)"
    if [ $clase != 32 ] || [ $por_cluster != 64 ]; then ko "FATDIF, QEMU: la FAT32 con clusters de 64 sectores no sale (FAT$clase, clusters de $por_cluster sectores, $clusters clusters)"; return; fi
    DISCO=$X/fd-q16.img SATA=$X/fd-q32.img SOLO_LECTURA=1 ARRANQUE="ordenes pruebafatdif" MODULOS=$X/ORDENES.BIN \
      QEMU_MAS="-device qemu-xhci,id=u -drive id=mu,file=$X/fd-qu.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu -drive id=mu64,file=$X/fd-qu64.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu64 -drive id=ds64,file=$X/fd32s64.img,format=raw,if=none,snapshot=on -device ide-hd,drive=ds64,bus=sata.1" \
      timeout --foreground 300 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":hasta 120 1 volumenes FAT mirados" ":hasta 60 1 M:\\\\>" "ver" ":pausa 3" > $X/fd-q1.sal 2>&1
    tr -d '\r' < $X/fd-q1.sal | iconv -f UTF-8 -t UTF-8 -c > $X/fd-q1.txt; S=$X/fd-q1.txt
    python3 -I $J juzga $S $X/fd-q16.img:64 $X/fd-q32.img:64 $X/fd-qu.img:64 $X/fd32s64.img:64 $X/fd-qu64.img:64 > $X/fd-q1.juez 2>&1; k=$?
    { echo "        --- QEMU, pruebafatdif: IDE (FAT16), SATA (FAT32) y USB (FAT16 pequeña), y con clusters de 64 sectores otro SATA (FAT32 de 2,1 GB) y otra USB (FAT16), con la FAT al azar"; grep -a -h '^pruebafatdif\|^juez' $S $X/fd-q1.juez | sed 's/^/        /'; } >> $X/fd-salida.txt
    n=$(grep -a -c 'números mirados en la imagen, 0 no coinciden: BIEN' $X/fd-q1.juez)
    cuantos=$(grep -a -c '^pruebafatdif: volumen [0-9]*: FAT' $S)
    if [ $k = 0 ] && [ $n = 5 ] && [ $cuantos = 5 ] && ! grep -aq 'DISTINTO' $S && grep -aq "Intérprete de órdenes del anillo 3" $S && ! grep -aq "excepción\|^\*\*\* " $S; then
      ok "FATDIF, QEMU, «pruebafatdif» con los discos de verdad: IDE (FAT16), SATA por AHCI (FAT32) y una memoria USB por xHCI (FAT16), y con clusters de 64 sectores otro disco SATA (FAT32 de 2,1 GB, $clusters clusters) y otra memoria USB (FAT16), con la FAT al azar: $(grep -a -c '^pruebafatdif: volumen [0-9]*: iguales' $S) volúmenes «iguales», y en los cinco el juez lee en la imagen los mismos números ($(grep -a '^pruebafatdif: volumen [0-9]*: cuenta' $S | sed 's/.*a trozos \([0-9]*\),.*/\1/' | paste -sd' ') libres)"
    else ko "FATDIF, QEMU, «pruebafatdif»: juez $k, $n de 5 volúmenes bien ($cuantos mirados); $(grep -a -h 'DISTINTO\|MAL\|^   \|excepción\|mirados$' $S $X/fd-q1.juez | head -6 | tr '\n' '|')"; fi
    # 2. (F-2) un error de lectura de verdad: el disco IDE, por blkdebug de QEMU, con un
    # sector de la FAT (el 10: en medio del primer trozo) que da EIO en cada orden que lo
    # coge. Con el núcleo de ahora y con el del camino de antes (fat_a_trozos dice NINGUNO):
    # lo mismo en el puerto serie para las mismas órdenes y los mismos archivos y la misma FAT al acabar
    eval "$(python3 -I $J datos $X/fdb16.img 64)"; m=$((fat_lba + 10))
    hostil_semilla_fondo viejo; [ -z "$vieja_pid" ] || wait $vieja_pid
    [ -s $X/fd-viejo/SEMILLA.BIN ] || { ko "FATDIF, QEMU, F-2: el núcleo con el camino de antes no compila: $(head -2 $X/fd-viejo/semilla.txt)"; return; }
    for q in nuevo viejo; do
      cp $X/fdb16.img $X/fd-qb-$q.img; python3 -I $F/hostil.py mbr $X/fd-qb-$q.img 06 $(cat $X/fd16.sec) 64 > /dev/null
      [ $q = nuevo ] && cp $X/fd-qb-$q.img $X/fd-qb.antes
      ARRANQUE="ordenes pruebafatdif escritura" MODULOS=$X/ORDENES.BIN \
        QEMU_MAS="-drive if=ide,index=0,driver=raw,file.driver=blkdebug,file.image.driver=file,file.image.filename=$X/fd-qb-$q.img,file.inject-error.0.event=read_aio,file.inject-error.0.sector=$m,file.inject-error.0.errno=5,file.inject-error.0.once=off" \
        timeout --foreground 400 $AQUI/nucleo32/probar.sh $( [ $q = viejo ] && echo $X/fd-viejo/SEMILLA.BIN || echo $X/SEMILLA.BIN ) ":hasta 240 1 volumenes FAT mirados" ":hasta 60 1 M:\\\\>" \
          "echo hola > c:\\nuevo.txt" ":pausa 8" "dir c:\\" ":pausa 6" "type c:\\a.txt" ":pausa 4" "ver" ":pausa 3" > $X/fd-q2-$q.sal 2>&1
      tr -d '\r' < $X/fd-q2-$q.sal | iconv -f UTF-8 -t UTF-8 -c > $X/fd-q2-$q.txt
      # lo que dicen las órdenes: los errores y lo leído (sin las horas ni lo demás del arranque)
      sed -n '/volumenes FAT mirados/,$p' $X/fd-q2-$q.txt | grep -a -i 'no puedo\|el disco falla\|no cabe\|un archivo peque\|nuevo\|^hola' | sed 's/  [0-9][0-9]\/[0-9][0-9]\/[0-9]*  [0-9][0-9]:[0-9][0-9]$//' | awk '!v[$0]++' > $X/fd-q2-$q.cmp
      # y el disco al acabar: los archivos (con su CRC) y las dos copias de la FAT
      S=$X/fd-q2-$q.arbol; hostil_corre fd-qb-$q.img x 64 ro arbol; grep -a '^A \|^D ' $S | sort > $X/fd-q2-$q.arb
      dd if=$X/fd-qb-$q.img of=$X/fd-q2-$q.fat bs=512 skip=$fat_lba count=$((2 * fat_sectores)) status=none
    done
    S=$X/fd-q2-nuevo.txt
    dd if=$X/fd-qb.antes of=$X/fd-q2.fat bs=512 skip=$fat_lba count=$((2 * fat_sectores)) status=none
    { echo "        --- QEMU, F-2: el disco IDE con el sector $m (el 10 de la FAT) que da error de lectura (blkdebug)"; grep -a '^pruebafatdif' $S | sed 's/^/        /'; sed 's/^/        | /' $X/fd-q2-nuevo.cmp | head -30; } >> $X/fd-salida.txt
    c=$(grep -a -c '^pruebafatdif: volumen [0-9]*: cuenta de libres: a trozos NINGUNO, sector a sector FALLO' $S)
    if [ $c = 1 ] && grep -aq '^ata: una orden por DMA (sector [0-9]*, 32 sectores, leer) falla' $S && grep -aq '^pruebafatdif: volumen [0-9]*: cuenta de libres: a trozos NINGUNO, sector a sector FALLO' $X/fd-q2-viejo.txt \
       && cmp -s $X/fd-q2-nuevo.cmp $X/fd-q2-viejo.cmp && cmp -s $X/fd-q2-nuevo.arb $X/fd-q2-viejo.arb && [ -s $X/fd-q2-nuevo.arb ] && [ -s $X/fd-q2-nuevo.cmp ] \
       && cmp -s $X/fd-q2-nuevo.fat $X/fd-q2.fat && cmp -s $X/fd-q2-viejo.fat $X/fd-q2.fat \
       && grep -aq "Intérprete de órdenes del anillo 3" $S && ! grep -aq "excepción\|^\*\*\* " $S $X/fd-q2-viejo.txt && grep -aq 'un archivo peque' $X/fd-q2-nuevo.cmp && grep -aq '^NUEVO    TXT           0$' $X/fd-q2-nuevo.cmp \
       && ! grep -aq '^hola' <(mtype -i $X/fd-qb-nuevo.img@@$((64 * 512)) ::/nuevo.txt 2> /dev/null); then
      ok "FATDIF, QEMU, F-2: un error de lectura de verdad (blkdebug: EIO en cada orden que coge el sector 10 de la FAT del disco IDE): a trozos, NINGUNO; sector a sector, FALLO; el controlador IDE dice «$(grep -a -m1 '^ata: una orden por DMA (sector [0-9]*, 32 sectores' $S | cut -c1-60)...»; «echo hola > c:\\nuevo.txt» deja NUEVO.TXT con 0 octetos (sin decir error: igual que antes), las dos copias de la FAT quedan como estaban (ningún cluster dado), «type c:\\a.txt» sigue leyendo y el sistema sigue; los mismos errores en el puerto serie y los mismos archivos (con su CRC) en el disco que con el núcleo del camino de antes"
    else
      ko "FATDIF, QEMU, F-2: $c líneas «NINGUNO/FALLO»; $(diff $X/fd-q2-viejo.cmp $X/fd-q2-nuevo.cmp | head -4 | tr '\n' '|')$(cmp -s $X/fd-q2-nuevo.arb $X/fd-q2-viejo.arb || echo ' los archivos no quedan igual;')$(cmp -s $X/fd-q2-nuevo.fat $X/fd-q2.fat || echo ' la FAT ha cambiado;') $(grep -a -h -m2 'excepción\|pruebafatdif.*cuenta' $S | tr '\n' '|')"
    fi
  fi
  echo "        (la salida de cada diferencial, tal cual: $X/fd-salida.txt)"
}
if [ "${FATDIF_SOLO:-}" = 1 ] || [ -n "${FATDIF_ROMPE:-}" ]; then hostil_fatdif; return; fi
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

# ---- 8. (FATDIF) fat_a_trozos: la diferencial y el sector que no se lee (arriba)
hostil_fatdif

# ---- 7. dentro del sistema (QEMU): las muestras de Claude 1 (16/12, 18:26) con la 0.8.29
# paraban el núcleo (excepción 14), lo colgaban, no acababan un DIR o escribían detrás
# del volumen. Discos SATA con su tabla de particiones (los sanos de arriba, estropeados
# igual); ORDENES con la orden de cada muestra y después VER (el sistema sigue).
if [ "${HOSTIL_QEMU:-1}" = 1 ]; then
  hostil_semilla || { ko "QEMU: semilla.cas o uordenes.cas no compilan"; return; }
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
