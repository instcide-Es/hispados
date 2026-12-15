# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_vfat.sh - (VFAT) la parte 72 de pruebas.sh (SOLO=vfat), que lee este
# archivo («.»): la función parte_vfat, con los ayudantes de pruebas.sh (ok,
# ko, mira, sano, saca) y sus carpetas ($AQUI, $P).
#
# Los nombres largos al crear, cambiar de nombre y borrar en FAT12, FAT16 y
# FAT32 (nucleo32/fat.cas; docs/PENTIUM.md, «VFAT»):
#   1. VFAT.BIN (nucleo32/uvfat.cas), dentro de Hispa-Pentium (QEMU, con el
#      disco de disco.sh): acentos, eñes y espacios; los que caben en 8+3 (en
#      minúsculas: los bits NT, sin nombre largo); los que no valen; 1000
#      archivos de nombre largo en una carpeta; los choques del corto (~1 a ~4,
#      con la suma, y ~10 cuando también están usados los 9 con la suma, que
#      pone antes mtools); cambiar de nombre; 255 letras (y 256, que no);
#      siete carpetas hondas (y entrar en ellas); y borrar, que devuelve los
#      clusters;
#   2. el intérprete de órdenes con nombres largos entre comillas: MD, COPY
#      (uno, y varios con su nombre largo), REN, TYPE, DIR, DEL, RD y «>»;
#   3. los jueces de fuera: fsck.fat (sano), mtools (los nombres largos que
#      ve, en UTF-8, y lo que hay dentro) y fsprueba/vfat.py (cada nombre
#      largo con su suma, sus trozos en orden y su relleno; sin trozos sueltos
#      ni nombres repetidos; y cada corto, el que tiene que ser, hecho aquí
#      otra vez en Python);
#   4. otra vez encendido, el núcleo lee lo que escribió.
# Con VFAT_CLASES="32", solo esa FAT (si no, las tres).
parte_vfat() {
echo "== Hispa-Pentium: los nombres largos (VFAT) al crear, renombrar y borrar en FAT12, FAT16 y FAT32 =="
local X=$P/vfat F=$AQUI/nucleo32/fsprueba S I c que esp pre bien l k n r
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
# el núcleo y VFAT.BIN, una vez
if ! (python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > $X/c.txt 2>&1 && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN \
    && python3 -I $AQUI/ccastel.py $AQUI/nucleo32/uvfat.cas -o $X/uvfat.asm >> $X/c.txt 2>&1 && nasm -f bin $X/uvfat.asm -o $X/VFAT.BIN); then
  ko "no se compila el núcleo o VFAT.BIN: $(tail -3 $X/c.txt)"; return
fi
# lo que tiene que salir: los cortos, hechos en Python (fsprueba/vfat.py)
pre=$(python3 -I $F/vfat.py suma "Informe anual.txt")
pre="IN$pre"
for c in ${VFAT_CLASES:-12 16 32}; do
  case $c in 12) que="FAT12" ;; 16) que="FAT16" ;; 32) que="FAT32" ;; esac
  I=$X/v$c.img
  if ! $AQUI/nucleo32/disco.sh $I $c > $X/disco$c.txt 2>&1; then ko "$que: no se puede hacer el disco: $(tail -1 $X/disco$c.txt)"; continue; fi
  mcopy -i $I $X/VFAT.BIN ::/
  # CHOQUES2: los cortos que tocarían a «Informe anual.txt», ya usados (sin nombre largo)
  mmd -i $I ::CHOQUES2
  : > $X/vacio
  for l in INFORM~1 INFORM~2 INFORM~3 INFORM~4 $pre~1 $pre~2 $pre~3 $pre~4 $pre~5 $pre~6 $pre~7 $pre~8 $pre~9; do mcopy -i $I $X/vacio "::CHOQUES2/$l.TXT"; done
  # 1. VFAT.BIN y 2. el intérprete
  ESCRIBE=1 DISCO=$I MODULOS= MEMORIA=64 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ordenes vfat ":hasta 2400 1 vfat: hecho" \
    "md \"Cartas de la abuela\"" "echo Querida María, ¿qué tal? > \"Cartas de la abuela\\Carta número 1.txt\"" \
    "copy \"Cartas de la abuela\\Carta número 1.txt\" \"Cartas de la abuela\\Segunda carta, más larga.txt\"" \
    "md Copias" "copy \"Cartas de la abuela\\*.txt\" Copias" "copy \"Cartas de la abuela\\Carta número 1.txt\" Copias\\" \
    "ren \"Copias\\Carta número 1.txt\" \"Primera carta de todas.txt\"" "type \"Copias\\Primera carta de todas.txt\"" \
    "dir \"Cartas de la abuela\"" "del \"Copias\\Segunda carta, más larga.txt\"" "cd \"Cartas de la abuela\"" cd "cd \\" \
    "md \"Carpeta que se va\"" "rd \"Carpeta que se va\"" \
    "md \\abue" "md \\abue\\hija" "md \\abue\\hija\\nieta" "ren \\abue \\abue\\hija\\nieta\\x" "dir \\abue" salir disco apagar > $X/v$c.sal 2>&1
  S=$X/v$c.sal
  mira "$que: carpetas y archivos con acentos, eñes y espacios (Música\\Orquesta Hispa\\01 - La primera.flac): se crean, se abren por su nombre (sin distinguir mayúsculas) y salen en la lista" \
    "^vfat: md Música: 0; md Orquesta Hispa: 0; 01 - La primera.flac: 0$" "^vfat: se abre por su nombre: cierto y dice uno; en la lista: cierto con el corto 01-LAP~1.FLA$" \
    "^vfat: notas.txt: 0; LEEME2.TXT: 0; Leeme3.txt: 0; a+b c.txt: 0; Año nuevo.txt: 0; .oculto: 0; carta.: 0; ╢rbol.txt: 0; ESPAÑA.TXT: 0$"
  mira "$que: los que no valen (CON, NUL con extensiones, ? < :, solo puntos), uno que ya está en otras mayúsculas, y «carta.» es «carta»" \
    "^vfat: no valen: con.txt: cierto; nul.tar.gz: cierto; a?b: cierto; a<b: cierto; dos puntos: cierto; solo puntos: cierto; otra vez Leeme3.txt en mayúsculas: cierto; carta: cierto$"
  mira "$que: el corto de cada uno: notas.txt (8+3 en minúsculas: sin nombre largo), Leeme3.txt (LEEME3.TXT y su largo), a+b c.txt (A_BC~1.TXT), Año nuevo.txt (AÑONUE~1.TXT)" \
    "^vfat: en la lista: notas.txt cierto NOTAS.TXT; Leeme3.txt cierto LEEME3.TXT; a+b c.txt cierto A_BC~1.TXT; Año nuevo.txt cierto AÑONUE~1.TXT$"
  mira "$que: 1000 archivos de nombre largo en una carpeta (crece de cluster en cluster): los 1000 en la lista y se abren por su nombre" \
    "^muchos: 1000 hechos; 1000 en la lista; el 500 se abre por su nombre: cierto y dice soy el 500$"
  mira "$que: los choques del corto: ~1 a ~4 y luego con la suma del nombre largo (dos letras y cuatro cifras), como Windows; y con todos usados, ~10" \
    "^choques: INFORM~1.TXT INFORM~2.TXT INFORM~3.TXT INFORM~4.TXT IN[0-9A-F]*~1.TXT" "^choques: con todos usados: 0; cierto ${pre:0:5}~10.TXT$"
  mira "$que: cambiar de nombre: de corto a largo (con acento), de mayúsculas, de largo a corto, a otra carpeta con nombre largo, una carpeta; y no encima de otro" \
    "^ren: notas.txt a Léeme por favor.txt: 0; Leeme3.txt a LEEME3.TXT: 0; Año nuevo.txt a anyo.txt: 0; a+b c.txt a otra carpeta: 0; Choques a Choques de nombres cortos: 0; LEEME2.TXT a uno ya usado: cierto$" \
    "^ren: se abren: cierto cierto cierto cierto cierto; y no están los de antes: cierto$" "^ren: en la lista: LEEME3.TXT cierto anyo.txt cierto$"
  mira "$que: un nombre de 255 letras se crea, sale entero en la lista y se abre; uno de 256, no" \
    "^255: crear: 0; mide 255; en la lista: cierto; se abre: cierto; con 256 no vale: cierto$"
  mira "$que: siete carpetas hondas de nombre largo (una ruta de 235 letras); se entra en la honda (la carpeta de trabajo, con sus cortos) y se crea y se lee allí" \
    "^hondas: 7 carpetas; el archivo: 0 (ruta de 235 letras); entro: 0 y estoy en .NIVEL1~1.NIVEL2~1.NIVEL3~1.NIVEL4~1.NIVEL5~1.NIVEL6~1.NIVEL7~1; aquí se crea: 0; y se lee lo de antes: cierto$"
  mira "$que: borrar 1000 archivos de nombre largo y su carpeta devuelve todos los clusters" \
    "^borrar: 1000 archivos de nombre largo; la carpeta: 0; vuelven los clusters: cierto$" "^borrar: LEEME2.TXT: 0 y ╢rbol.txt: 0$" "^vfat: hecho"
  mira "$que: el intérprete, con nombres largos entre comillas: MD, «>», COPY (uno, a una carpeta y varios con su nombre largo), REN, TYPE, DIR, DEL, CD y RD" \
    "^ *2 archivo(s) copiado(s)\.$" "^Querida María, ¿qué tal?$" "^CARTAN~1 TXT  *2[0-9]  .*  Carta número 1\.txt$" "^SEGUND~1 TXT  *2[0-9]  .*  Segunda carta, más larga\.txt$" \
    "^C:.Cartas de la abuela$" "; archivos abiertos: 0$" "^\[código 5\]"
  # (auditoría 02/12/2026, BAJO) una carpeta no se mueve dentro de su nieta:
  # antes solo se miraba la hija, y \abue y su árbol quedaban sin padre (en un
  # ciclo: fsck.fat lo ve abajo)
  mira "$que: una carpeta no se mueve dentro de su nieta (REN \\abue \\abue\\hija\\nieta\\x: no se puede, y sigue con su HIJA)" \
    "^No puedo llamar .*nieta.x a .abue: " "^[Hh][Ii][Jj][Aa] "
  if grep "^No puedo" $S | grep -v -q "nieta.x a .abue: "; then ko "$que: alguna orden no ha podido: $(grep '^No puedo' $S | grep -v 'nieta.x a .abue: ' | head -3 | tr '\n' ' ')"; fi
  # 3. los jueces de fuera
  if sano $I; then ok "$que: fsck.fat da el disco por sano (sin nombres largos sueltos ni nada) ($(tail -n 1 $P/fsck.txt | sed 's/^[^:]*: //'))"
  else ko "$que: fsck.fat encuentra el disco mal:"; sed 's/^/        /' $P/fsck.txt | head -12; fi
  python3 -I $F/vfat.py mira $I > $X/mira$c.txt; r=$?
  bien=1
  for l in "E /Música|MUSICA|00|-1" "E /Música/Orquesta Hispa|ORQUES~1|00|-1" "E /Música/Orquesta Hispa/01 - La primera.flac|01-LAP~1.FLA|00|3" \
      "E /Música/Orquesta Hispa/02 - La segunda canción.txt|02-LAS~1.TXT|00|6" "E /Léeme por favor.txt|LÉEMEP~1.TXT|00|10" "E /LEEME3.TXT|LEEME3.TXT|00|6" \
      "E /anyo.txt|ANYO.TXT|18|5" "E /.oculto|OCULTO~1|00|5" "E /carta|CARTA|08|5" "E /ESPAÑA.TXT|ESPAÑA.TXT|00|4" \
      "E /Choques de nombres cortos|CHOQUE~1|00|-1" "E /CHOQUES2/Informe anual.txt|${pre:0:5}~10.TXT|00|5" \
      "E /Cartas de la abuela/Carta número 1.txt|CARTAN~1.TXT|00|" "E /Copias/Primera carta de todas.txt|PRIMER~1.TXT|00|"; do
    grep -q -F -- "$l" $X/mira$c.txt || { bien=0; echo "        falta: $l"; }
  done
  for k in $(seq 1 12); do
    l=$(printf 'Informe trimestral de ventas %02d.txt' $k)
    esp=$(python3 -I $F/vfat.py corto "$l" $(grep -o "/Choques de nombres cortos/Informe trimestral de ventas [0-9]*\.txt|[^|]*" $X/mira$c.txt | grep -v -F "$l|" | sed 's/.*|//') | awk '{print $1}')
    grep -q -F "E /Choques de nombres cortos/$l|$esp|" $X/mira$c.txt || { bien=0; echo "        $l: no es $esp: $(grep -F "$l" $X/mira$c.txt)"; }
  done
  n=$(grep -c "^E /Un nombre de 255 letras, [a-z]*\.txt|" $X/mira$c.txt); [ "$n" = 1 ] && [ "$(grep "^E /Un nombre de 255" $X/mira$c.txt | sed 's/^E .//;s/|.*//' | wc -m)" = 256 ] || { bien=0; echo "        el de 255: $n"; }
  grep -q "^E /Nivel 1 de una carpeta honda/Nivel 2 de una carpeta honda/Nivel 3 de una carpeta honda/Nivel 4 de una carpeta honda/Nivel 5 de una carpeta honda/Nivel 6 de una carpeta honda/Nivel 7 de una carpeta honda/Último archivo, el más hondo.txt|ULTIMO~1.TXT|00|5$" $X/mira$c.txt || { bien=0; echo "        falta el hondo"; }
  grep -q "Muchos archivos\|^E /notas.txt\|^E /Leeme3\|^E /a+b c\|^E /Año nuevo\|^E /Choques|\|LEEME2\|rbol\|Carpeta que se va\|Copias/Segunda" $X/mira$c.txt && { bien=0; echo "        queda lo que se ha borrado o renombrado:"; grep "Muchos archivos\|^E /notas.txt\|^E /Leeme3\|^E /a+b c\|^E /Año nuevo\|^E /Choques|\|LEEME2\|rbol\|Carpeta que se va\|Copias/Segunda" $X/mira$c.txt | head -3; }
  if [ $r = 0 ] && [ $bien = 1 ]; then ok "$que: fsprueba/vfat.py: cada nombre largo con su suma, sus trozos en orden y su relleno, nada suelto ni repetido, y cada corto el que tiene que ser ($(tail -1 $X/mira$c.txt))"
  else ko "$que: fsprueba/vfat.py ve algo mal: $(tail -1 $X/mira$c.txt)"; grep "^MAL" $X/mira$c.txt | head -5 | sed 's/^/        /'; fi
  bien=1
  mdir -i $I "::Música/Orquesta Hispa" > $X/mdir$c.txt 2>&1 || bien=0
  grep -q "01 - La primera\.flac$" $X/mdir$c.txt && grep -q "02 - La segunda canción\.txt$" $X/mdir$c.txt || bien=0
  [ "$(mtype -i $I "::Música/Orquesta Hispa/01 - La primera.flac" 2>/dev/null)" = uno ] || bien=0
  [ "$(mtype -i $I "::Léeme por favor.txt" 2>/dev/null)" = minusculas ] || bien=0
  [ "$(mtype -i $I "::Cartas de la abuela/Segunda carta, más larga.txt" 2>/dev/null | iconv -f CP437 -t UTF-8 | tr -d '\r')" = "Querida María, ¿qué tal?" ] || bien=0
  mdir -i $I "::Nivel 1 de una carpeta honda/Nivel 2 de una carpeta honda/Nivel 3 de una carpeta honda/Nivel 4 de una carpeta honda/Nivel 5 de una carpeta honda/Nivel 6 de una carpeta honda/Nivel 7 de una carpeta honda" 2>&1 | grep -q "Último archivo, el más hondo\.txt$" || bien=0
  mdir -i $I ::CHOQUES2 2>&1 | grep -q "Informe anual\.txt$" || bien=0
  if [ $bien = 1 ]; then ok "$que: y mtools ve los nombres largos igual que se escribieron (con acentos y eñes, en UTF-8) y lo de dentro: «01 - La primera.flac», «Léeme por favor.txt», «Último archivo, el más hondo.txt»..."
  else ko "$que: mtools no ve los nombres largos como son:"; sed 's/^/        /' $X/mdir$c.txt | head -8; fi
  # 4. otra vez encendido
  DISCO=$I MODULOS= MEMORIA=64 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ordenes "dir \"música\\orquesta hispa\"" "type \"MÚSICA\\Orquesta Hispa\\02 - La segunda canción.txt\"" \
    "type \"léeme por favor.txt\"" salir apagar > $X/r$c.sal 2>&1
  S=$X/r$c.sal
  mira "$que: al volver a arrancar, el núcleo lee lo que escribió, por sus nombres largos" "^01-LAP~1 FLA  *3  .*  01 - La primera\.flac$" \
    "^02-LAS~1 TXT  *6  .*  02 - La segunda canción\.txt$" "^signosC:" "^minusculasC:"
  # 5. (DISCO HOSTIL, DH-1) una carpeta con su cadena en ciclo (FAT[c] = c) y
  # su cluster lleno de borradas (0xE5, nunca la marca del final): «dir» vuelve
  # (con el fat.cas de antes no acababa nunca, con el cerrojo cogido: todo el
  # sistema de archivos colgado) y el disco se sigue usando
  I=$X/ciclo$c.img
  if ! $AQUI/nucleo32/disco.sh $I $c > $X/dciclo$c.txt 2>&1; then ko "$que: no se puede hacer el disco del ciclo: $(tail -1 $X/dciclo$c.txt)"; continue; fi
  mmd -i $I ::CICLO && mcopy -i $I $X/vacio ::CICLO/DENTRO.TXT
  python3 -I - $I > $X/ciclo$c.txt 2>&1 <<'PY'
import sys, struct
d = bytearray(open(sys.argv[1], 'rb').read())
bps, spc, rsvd, nfat, raiz = struct.unpack_from('<HBHBH', d, 11)
fsz = struct.unpack_from('<H', d, 22)[0] or struct.unpack_from('<I', d, 36)[0]
tot = struct.unpack_from('<H', d, 19)[0] or struct.unpack_from('<I', d, 32)[0]
ri = rsvd + nfat * fsz
dat = ri + (raiz * 32 + bps - 1) // bps
clase = 32 if raiz == 0 else (12 if (tot - dat) // spc < 4085 else 16)
def sec(c): return (dat + (c - 2) * spc) * bps
def pon(c, v):
    for k in range(nfat):
        b = (rsvd + k * fsz) * bps
        if clase == 12:
            o = b + c + c // 2; w = d[o] | d[o + 1] << 8
            w = (w & 0x000F) | (v << 4) if c & 1 else (w & 0xF000) | v
            d[o:o + 2] = struct.pack('<H', w)
        elif clase == 16: d[b + 2 * c:b + 2 * c + 2] = struct.pack('<H', v)
        else: d[b + 4 * c:b + 4 * c + 4] = struct.pack('<I', v)
def fat32(c): return struct.unpack_from('<I', d, rsvd * bps + 4 * c)[0] & 0x0FFFFFFF
if raiz: sitios = range(ri * bps, ri * bps + raiz * 32, 32)
else:
    sitios, c = [], struct.unpack_from('<I', d, 44)[0]
    while 2 <= c < 0x0FFFFFF8 and len(sitios) < 65536:        # (la raíz de FAT32, de cluster en cluster)
        sitios += range(sec(c), sec(c) + spc * bps, 32); c = fat32(c)
for o in sitios:
    if d[o:o + 11] == b'CICLO      ':
        c = struct.unpack_from('<H', d, o + 20)[0] << 16 | struct.unpack_from('<H', d, o + 26)[0]
        d[sec(c):sec(c) + spc * bps] = b'\xE5' * (spc * bps)
        pon(c, c)
        open(sys.argv[1], 'wb').write(d)
        print('ciclo: FAT%d, CICLO en el cluster %d' % (clase, c))
        break
else: print('ciclo: no está CICLO')
PY
  grep -q "^ciclo: FAT" $X/ciclo$c.txt || { ko "$que: no se hace el disco del ciclo: $(cat $X/ciclo$c.txt)"; continue; }
  DISCO=$I MODULOS= MEMORIA=64 timeout 400 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ordenes "dir ciclo" ":hasta 120 2 C:.>" "echo DESPUES" \
    ":hasta 30 1 ^DESPUES" "type leeme.txt" "dir textos" salir monton apagar > $X/ciclo$c.sal 2>&1
  S=$X/ciclo$c.sal
  mira "$que: (DISCO HOSTIL) una carpeta con su cadena en ciclo y llena de borradas: «dir» vuelve, el disco se sigue leyendo y el montón, sin fugas" \
    "^DESPUES" "Directorio de C:.TEXTOS" "^montón sin fugas"
  # (0.8.29, pega de DH-1) y «dir» lo dice (antes salía como vacía: «0 archivos»)
  mira "$que: (DISCO HOSTIL) «dir» de la carpeta en ciclo dice «Carpeta no válida» (antes, vacía y sin error)" "^Carpeta no válida (o el disco falla)"
  # 6. (0.8.29, pega de DH-1) un ARCHIVO de 4 GB cuya cadena va en ciclo de
  # un sector de la FAT a otro (c1 -> c2 -> c1): ir a su final eran
  # millones de pasos, con una lectura de la FAT en cada uno, con el
  # cerrojo de fat.cas cogido. Ahora ninguna cadena pasa de los clusters
  # del volumen: el error, en el acto, y el disco se sigue leyendo
  I=$X/bucle$c.img
  if ! $AQUI/nucleo32/disco.sh $I $c > $X/dbucle$c.txt 2>&1; then ko "$que: no se puede hacer el disco del bucle: $(tail -1 $X/dbucle$c.txt)"; continue; fi
  head -c 4096 /dev/urandom > $X/bucle.bin; mcopy -i $I $X/bucle.bin ::BUCLE.BIN
  python3 -I - $I > $X/bucle$c.txt 2>&1 <<'PY2'
import sys, struct
d = bytearray(open(sys.argv[1], 'rb').read())
bps, spc, rsvd, nfat, raiz = struct.unpack_from('<HBHBH', d, 11)
fsz = struct.unpack_from('<H', d, 22)[0] or struct.unpack_from('<I', d, 36)[0]
tot = struct.unpack_from('<H', d, 19)[0] or struct.unpack_from('<I', d, 32)[0]
ri = rsvd + nfat * fsz
dat = ri + (raiz * 32 + bps - 1) // bps
nc = (tot - dat) // spc
clase = 32 if raiz == 0 else (12 if nc < 4085 else 16)
def sec(c): return (dat + (c - 2) * spc) * bps
def pon(c, v):
    for k in range(nfat):
        b = (rsvd + k * fsz) * bps
        if clase == 12:
            o = b + c + c // 2; w = d[o] | d[o + 1] << 8
            w = (w & 0x000F) | (v << 4) if c & 1 else (w & 0xF000) | v
            d[o:o + 2] = struct.pack('<H', w)
        elif clase == 16: d[b + 2 * c:b + 2 * c + 2] = struct.pack('<H', v)
        else: d[b + 4 * c:b + 4 * c + 4] = struct.pack('<I', v)
def fat32(c): return struct.unpack_from('<I', d, rsvd * bps + 4 * c)[0] & 0x0FFFFFFF
def off(c): return c * 3 // 2 if clase == 12 else c * clase // 8       # su sitio en la FAT
if raiz: sitios = range(ri * bps, ri * bps + raiz * 32, 32)
else:
    sitios, c = [], struct.unpack_from('<I', d, 44)[0]
    while 2 <= c < 0x0FFFFFF8 and len(sitios) < 65536:
        sitios += range(sec(c), sec(c) + spc * bps, 32); c = fat32(c)
for o in sitios:
    if d[o:o + 11] == b'BUCLE   BIN':
        c1 = struct.unpack_from('<H', d, o + 20)[0] << 16 | struct.unpack_from('<H', d, o + 26)[0]
        c2 = c1 + 1
        while c2 < nc + 1 and off(c2) // bps == off(c1) // bps: c2 += 1
        c2 += 3                                     # (y no en el mismo sector que el de al lado)
        assert c2 < nc + 2 and off(c2) // bps != off(c1) // bps
        pon(c1, c2); pon(c2, c1)
        d[o + 28:o + 32] = struct.pack('<I', 0xFFFFFFF0)     # 4 GB
        open(sys.argv[1], 'wb').write(d)
        print('bucle: FAT%d, BUCLE.BIN en %d <-> %d (sectores %d y %d de la FAT), %d clusters de %d octetos' % (clase, c1, c2, off(c1) // bps, off(c2) // bps, nc, spc * bps))
        break
else: print('bucle: no está BUCLE.BIN')
PY2
  grep -q "^bucle: FAT" $X/bucle$c.txt || { ko "$que: no se hace el disco del bucle: $(cat $X/bucle$c.txt)"; continue; }
  DISCO=$I MODULOS= MEMORIA=64 timeout 200 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ordenes "prueba final bucle.bin" ":hasta 60 1 ^final: sigo" "echo DESPUES" \
    ":hasta 30 1 ^DESPUES" "type leeme.txt" salir monton apagar > $X/bucle$c.sal 2>&1
  S=$X/bucle$c.sal
  mira "$que: (DISCO HOSTIL) un archivo de 4 GB con su cadena en ciclo entre dos sectores de la FAT: ir a su final y leer da error en el acto, el disco se sigue leyendo y el montón, sin fugas" \
    "^final: al leer: " "^final: sigo en marcha" "^DESPUES" "^montón sin fugas"
done
}
