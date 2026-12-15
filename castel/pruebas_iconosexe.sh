# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_iconosexe.sh - (ICONOS-EXE, SELECCIÓN) la parte 80 de pruebas.sh
# (SOLO=iconosexe), que lee este archivo («.»): la función parte_iconosexe,
# con los ayudantes de pruebas.sh (ok, ko, mira, miracap, miraorden) y sus
# carpetas ($AQUI, $P).
#
#   1. El lector de iconos (nucleo32/miniat/icono_pe.c) en el anfitrión, con
#      ASan y UBSan: los .EXE, .DLL, .SCR y .ICO de prueba (hazexe.py: BMP
#      de 1, 4, 8, 24 y 32 bits, con máscara y con alfa, PNG, PE32+, de DOS,
#      de Windows 3.x, sin icono, y 15 rotos o hechos a mala idea): lo que
#      sale de cada uno y el color de su centro; y miles de cambios al azar
#      de cada uno (el «fuzz») sin un fallo de memoria.
#   2. Mi equipo en C:\PROGS (QEMU, 800 x 600): cada programa con su icono
#      (los que lo traen, el suyo; si no, el de Windows, el de MS-DOS o el
#      de Hispa, cada uno con su forma), en la vista de iconos y en la de
#      lista; «Por tipo» de siempre (las carpetas, los programas y lo demás
#      por grupos); el tipo en palabras en Detalles; «Ordenar por el
#      nombre» (menú Ver), recordado en EQUIPO.INI y al abrirlo otra vez.
#   3. (SELECCIÓN) La dirección: F4 la elige entera; Mayús+Inicio,
#      Mayús+flechas, Ctrl+X, Ctrl+V; y Ctrl+C de la ruta en Mi equipo,
#      pegada (Ctrl+V) en el EDIT de un programa de Windows (PEGAR32.EXE,
#      tests/juegos/pegar32.c, como la carpeta de destino de un instalador):
#      lo pegado, y el portapapeles por CF_TEXT y por CF_UNICODETEXT; y al
#      revés, lo que el programa pone por CF_UNICODETEXT, pegado en Mi equipo.

parte_iconosexe() {
echo "== Hispa-Pentium: los iconos de los programas en Mi equipo, «Por tipo» y elegir texto en la dirección (ICONOS-EXE) =="
local X=$P/iconosexe E R n f c MI ZEX="210 120 790 470"
local MI="python3 -I $AQUI/nucleo32/miniat/prueba/mira_iconos_exe.py"
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
G=$X
E=$X/exe
# ---- 1. el lector, en el anfitrión ----
python3 -I $AQUI/nucleo32/miniat/prueba/hazexe.py $E > /dev/null || { ko "hazexe.py no hace los programas de prueba"; return; }
if gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -I$AQUI/../terceros/stb $AQUI/nucleo32/miniat/prueba/prueba_icono.c $AQUI/nucleo32/miniat/icono_pe.c \
     -o $X/prueba_icono -lm > $X/cc.txt 2>&1; then
  (cd $E && ls | grep -v ESPERA.TXT | xargs $X/prueba_icono) > $X/salio.txt 2> $X/asan.txt
  if python3 -I - $E/ESPERA.TXT $X/salio.txt > $X/cmp.txt 2>&1 <<'PY'
import sys
esp = {l.split()[0]: l.split()[1:] for l in open(sys.argv[1]) if l.strip()}
sal = {l.split()[0]: l.split()[1:] for l in open(sys.argv[2]) if l.strip()}
mal = []
for n, e in sorted(esp.items()):
    s = sal.get(n)
    if not s: mal.append('%s: no ha salido nada' % n); continue
    if s[0] != e[0]: mal.append('%s: estado %s y debía ser %s' % (n, s[0], e[0])); continue
    if len(e) > 1:
        a, b = int(s[1], 16), int(e[1], 16)
        if any(abs((a >> k & 255) - (b >> k & 255)) > 40 for k in (0, 8, 16)): mal.append('%s: el centro es %s y debía ser %s' % (n, s[1], e[1]))
print('\n'.join(mal)); sys.exit(1 if mal else 0)
PY
  then ok "el lector de iconos (icono_pe.c, con ASan y UBSan): los $(wc -l < $E/ESPERA.TXT) de prueba dan lo que deben (el icono y su color; Windows sin icono, DOS, Windows 3.x; los 15 rotos, sin romperse)"
  else ko "el lector de iconos:"; head -8 $X/cmp.txt $X/asan.txt | sed 's/^/        /'; fi
  if (cd $E && timeout 600 $X/prueba_icono -fuzz 1500 11 *.EXE *.DLL *.SCR *.ICO && timeout 600 $X/prueba_icono -fuzz 1500 2026 *.EXE *.DLL *.SCR *.ICO) > $X/fuzz.txt 2>&1; then
    ok "y $(( 2 * 1500 * $(ls $E | grep -c -v ESPERA.TXT) )) cambios al azar de ellos (el «fuzz»), sin un fallo de memoria: $(grep "^fuzz" $X/fuzz.txt | tail -1)"
  else ko "el «fuzz» del lector de iconos ha fallado:"; grep -v "^fuzz" $X/fuzz.txt | head -8 | sed 's/^/        /'; fi
else ko "no se compila la prueba del lector de iconos: $(tail -2 $X/cc.txt)"; fi
# ---- 2. Mi equipo, en QEMU ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $X/semilla.asm > /dev/null && nasm -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
if ! $AQUI/nucleo32/disco.sh $X/d.img 16 > $X/disco.txt 2>&1; then ko "no se puede hacer el disco: $(tail -2 $X/disco.txt)"; return; fi
bash $AQUI/nucleo32/miniat/hacer.sh $X/MINIAT.BIN > $X/miniat.txt 2>&1 || { ko "no se puede hacer MINIAT.BIN: $(tail -2 $X/miniat.txt)"; return; }
mcopy -i $X/d.img $X/MINIAT.BIN ::
mmd -i $X/d.img ::PROGS ::PROGS/SUB
# (con nombres de hasta 10 letras: el rótulo, en un renglón; y 19, que quepan en la pantalla)
for f in DIANA.EXE ROMBO.EXE GOTA.EXE TABLERO.EXE:TABLA.EXE DIANA64.EXE:D64.EXE SINICONO.EXE:SINIC.EXE DOSPROG.EXE:DOSP.EXE WIN16.EXE:AW16.EXE \
         MSDOS.COM ROTO03.EXE ROTO12.ICO DIANA.ICO PIEZA.DLL CUADROS.SCR:CUAD.SCR; do
  mcopy -i $X/d.img $E/${f%%:*} ::PROGS/${f##*:}
done
printf 'hola\r\n' > $X/NOTA.TXT; printf '@echo hola\r\n' > $X/LOTE2.BAT; head -c 300 /dev/zero > $X/MUSICA.WAV
mcopy -i $X/d.img $X/NOTA.TXT $X/LOTE2.BAT $X/MUSICA.WAV ::PROGS/
mcopy -i $X/d.img ::HOLA.BIN $X/HOLA.BIN && mcopy -i $X/d.img $X/HOLA.BIN ::PROGS/HOLA.BIN
# (F4 y la ruta; Ver > Lista; Ver > Detalles; Ver > Iconos; Ver > Ordenar por el nombre)
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d.img ARRANQUE=escritorio MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
  ":tecla f4" ":escribe C:\\PROGS" ":tecla ret" ":pausa 6" ":raton 790 590" ":captura ie1" \
  ":tecla alt-v" ":tecla down down down ret" ":pausa 2" ":captura ie2" \
  ":tecla alt-v" ":tecla down down down down ret" ":pausa 2" ":captura ie3" \
  ":tecla alt-v" ":tecla down down ret" ":pausa 1" ":tecla alt-v" ":pausa 1" ":captura ie4" ":tecla esc" \
  ":tecla alt-v" ":tecla down down down down down ret" ":pausa 2" ":captura ie5" ":tecla alt-f4" ":pausa 2" > $X/a.sal 2>&1
S=$X/a.sal
mira "MINIAT /ICONOS lee los iconos de los programas, aparte (por el puerto serie, cada uno): los que lo traen, los de Windows sin él, los de MS-DOS, los de Windows 3.x y los rotos" \
  "equipo: icono de C:.PROGS.DIANA.EXE: 0 (el suyo)" "equipo: icono de C:.PROGS.GOTA.EXE: 0 (el suyo)" "equipo: icono de C:.PROGS.D64.EXE: 0 (el suyo)" \
  "equipo: icono de C:.PROGS.ROTO12.ICO: 4 " "equipo: icono de C:.PROGS.DIANA.ICO: 0 (el suyo)" "equipo: icono de C:.PROGS.PIEZA.DLL: 0 (el suyo)" \
  "equipo: icono de C:.PROGS.SINIC.EXE: 1 " "equipo: icono de C:.PROGS.DOSP.EXE: 2 " "equipo: icono de C:.PROGS.AW16.EXE: 3 " \
  "equipo: icono de C:.PROGS.ROTO03.EXE: 1 " "equipo: icono de C:.PROGS.CUAD.SCR: 0 (el suyo)"
if ! grep -aq "excepción\|\*\*\*" $S; then ok "ni una excepción ni una queja del núcleo (con los rotos)"; else ko "el núcleo se ha quejado:"; grep -ah "excepción\|\*\*\*" $S | head -3 | sed 's/^/        /'; fi
miraorden "«Por tipo», el orden de siempre: la carpeta, los programas (de Hispa, de Windows, de MS-DOS y los .BAT) por su nombre, y luego los documentos, las imágenes (.ICO), la música y lo demás" ie1 \
  SUB AW16.EXE CUAD.SCR D64.EXE DIANA.EXE DOSP.EXE GOTA.EXE HOLA.BIN LOTE2.BAT MSDOS.COM ROMBO.EXE ROTO03.EXE SINIC.EXE TABLA.EXE NOTA.TXT DIANA.ICO ROTO12.ICO MUSICA.WAV PIEZA.DLL
python3 -I $AQUI/nucleo32/mira_captura.py -d $G/ie1.ppm texto $ZEX DIANA.EXE texto $ZEX GOTA.EXE texto $ZEX ROMBO.EXE texto $ZEX TABLA.EXE texto $ZEX D64.EXE \
  texto $ZEX DIANA.ICO texto $ZEX PIEZA.DLL texto $ZEX SINIC.EXE texto $ZEX DOSP.EXE texto $ZEX MSDOS.COM texto $ZEX HOLA.BIN texto $ZEX ROTO03.EXE texto $ZEX NOTA.TXT texto $ZEX AW16.EXE > $X/d1.txt 2>&1
# (lo que se mira de cada icono, desde su esquina: el centro de los que traen el suyo; el blanco de
# la ventana de delante de los de Windows; el negro de la pantalla de los de MS-DOS; el triángulo de los de Hispa)
if $MI $G/ie1.ppm $X/d1.txt 32 DIANA.EXE:16:16:CC3333 GOTA.EXE:16:18:3C96F0 ROMBO.EXE:12:12:3CC85A TABLA.EXE:3:3:FAD228:60 D64.EXE:16:16:DC2828 \
     DIANA.ICO:16:16:DC2828 PIEZA.DLL:12:12:3CC85A SINIC.EXE:4:27:FFFFFF:10 ROTO03.EXE:4:27:FFFFFF:10 AW16.EXE:4:27:FFFFFF:10 DOSP.EXE:26:13:000000:10 MSDOS.COM:26:13:000000:10 \
     HOLA.BIN:14:19:1F6B33:30 NOTA.TXT:8:4:FFFFFF:10 > $X/m1.txt 2>&1; then
  ok "en la vista de iconos, cada uno con el suyo (32 x 32: el BMP de 8 bits, el PNG, el de alfa a medias, el de 24 bits, el de 64 bits, el .ICO y la DLL) y, si no, el de su clase: Windows (dos ventanas), MS-DOS (la pantalla negra) e Hispa (el triángulo)"
else ko "los iconos de la vista de iconos:"; sed 's/^/        /' $X/m1.txt | head -8; fi
python3 -I $AQUI/nucleo32/mira_captura.py -d $G/ie2.ppm texto $ZEX DIANA.EXE texto $ZEX GOTA.EXE texto $ZEX DOSP.EXE texto $ZEX SINIC.EXE > $X/d2.txt 2>&1
if $MI $G/ie2.ppm $X/d2.txt 16 DIANA.EXE:8:8:DC2828:60 GOTA.EXE:8:9:3C96F0:50 DOSP.EXE:13:6:000000:20 > $X/m2.txt 2>&1; then
  ok "y en la de lista, los de 16 x 16 (el que trae de 16, o el de 256 reducido)"
else ko "los iconos de la vista de lista:"; sed 's/^/        /' $X/m2.txt | head -8; fi
miracap "en Detalles, el tipo en palabras (no solo el icono): de Windows, de MS-DOS, de Windows 3.x, de Hispa, salvapantallas, órdenes" ie3 \
  texto 210 120 790 470 "Programa Windows" texto 210 120 790 470 "Programa MS-DOS" texto 210 120 790 470 "Programa Win 3.x" \
  texto 210 120 790 470 "Programa de Hispa" texto 210 120 790 470 "Salvapantallas" texto 210 120 790 470 "Archivo de"
miracap "el menú Ver: «Ordenar por el tipo (los programas, arriba)», con su marca (el que está)" ie4 texto 100 40 790 580 "Ordenar por el tipo (los programas, arriba)"
mira "«Ordenar por el nombre» (menú Ver), recordado" "equipo: el orden, recordado: nombre"
miraorden "y ya por el nombre (las carpetas, delante)" ie5 SUB AW16.EXE CUAD.SCR D64.EXE DIANA.EXE DIANA.ICO DOSP.EXE GOTA.EXE HOLA.BIN LOTE2.BAT MSDOS.COM MUSICA.WAV NOTA.TXT PIEZA.DLL
saca $X/d.img USUARIOS/USUARIO/EQUIPO.INI $X/equipo.ini
if [ -f $X/equipo.ini ] && grep -q "^orden=nombre" $X/equipo.ini && grep -q "^baja=no" $X/equipo.ini && fsck.fat -n $X/d.img > /dev/null 2>&1; then
  ok "en \\USUARIOS\\USUARIO\\EQUIPO.INI: orden=nombre (y el disco, sano)"
else ko "EQUIPO.INI no guarda el orden: $(tr -d '\r' < $X/equipo.ini 2> /dev/null | tr '\n' ' ')"; mdir -i $X/d.img ::USUARIOS 2>&1 | head -4 | sed 's/^/        /'; fi
CAPTURAS=$G ESCRIBE=1 DISCO=$X/d.img ARRANQUE=escritorio MODULOS= $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
  ":tecla f4" ":escribe C:\\PROGS" ":tecla ret" ":pausa 6" ":raton 790 590" ":captura ie6" > $X/b.sal 2>&1
miraorden "al abrir Mi equipo otra vez: por el nombre (lo recordado)" ie6 SUB AW16.EXE CUAD.SCR D64.EXE DIANA.EXE DIANA.ICO DOSP.EXE GOTA.EXE HOLA.BIN LOTE2.BAT
S=$X/b.sal
if grep -aq "equipo: icono de C:.PROGS.DIANA.EXE: 0" $S; then ok "y los iconos, otra vez leídos (es otra vez el programa: lo recordado es de cada ventana)"; else ko "al abrirlo otra vez, no se leen los iconos"; fi
# ---- 3. (SELECCIÓN) la dirección, y la ruta de Mi equipo a un programa de Windows ----
CC="gcc -m32 -march=i586 -std=gnu11 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables -fno-builtin -fno-tree-loop-distribute-patterns -fno-strict-aliasing -Wall -Wno-unused -Wno-unused-function -Werror=implicit-function-declaration -I$AQUI/../tests/juegos"
if ! (cd $AQUI/.. && make -s build/MSVCRT.DLL build/crt0.o build/WINMM.DLL > /dev/null && $CC -c tests/juegos/pegar32.c -o $X/pegar32.o \
      && python3 tools/elf2pe.py -l build/MSVCRT.DLL -l build/WINMM.DLL -t ventanas/win32.inc -o $X/PEGAR32.EXE build/crt0.o $X/pegar32.o) > $X/pegar.txt 2>&1; then
  ko "no se hace PEGAR32.EXE: $(tail -2 $X/pegar.txt)"; return
fi
bash $AQUI/nucleo32/win32/disco.sh $X/s.img > $X/win32.txt 2>&1 || { ko "no se hace el disco de Windows: $(tail -2 $X/win32.txt)"; return; }
mcopy -o -i $X/s.img $X/PEGAR32.EXE ::
mmd -i $X/s.img ::PROGS
# F4 (la ruta, elegida), Mayús+Inicio y Mayús+Fin; Fin, Mayús+4 flechas, Ctrl+X: «C:\»; Ctrl+V: otra vez «C:\PROGS»;
# Ctrl+A, Ctrl+C; cerrar; la Consola: PEGAR32; Ctrl+V en su EDIT; a los 10 s escribe PEGAR.TXT y pone
# en el portapapeles «C:\AñO€á»; y luego Mi equipo: F4, Ctrl+V (lo de Windows, en la dirección)
CAPTURAS=$G ESCRIBE=1 DISCO=$X/s.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
  ":tecla f4" ":escribe C:\\PROGS" ":tecla ret" ":pausa 3" ":tecla f4" ":pausa 1" ":captura is1" \
  ":tecla end" ":tecla shift-left shift-left shift-left shift-left shift-left" ":pausa 1" ":captura is2" ":tecla ctrl-x" ":pausa 1" ":captura is3" \
  ":tecla ctrl-v" ":pausa 1" ":captura is4" ":tecla ctrl-a" ":tecla ctrl-c" ":tecla esc" ":tecla alt-f4" ":pausa 2" \
  ":doble 60 186" ":pausa 4" ":escribe \\PEGAR32.EXE" ":tecla ret" ":pausa 6" ":tecla ctrl-v" ":pausa 2" ":captura is5" ":pausa 10" \
  ":tecla meta_l-d" ":pausa 1" ":doble 60 40" ":pausa 3" ":tecla f4" ":tecla ctrl-v" ":pausa 1" ":captura is6" > $X/c.sal 2>&1
miracap "F4: la ruta, elegida entera (el fondo azul claro con su borde: no solo el color)" is1 texto 90 88 740 122 "C:\\PROGS" rgb 108 98 BFDBFE 30
miracap "Fin y Mayús+cinco flechas a la izquierda: «PROGS», elegido (y «C:\\», no)" is2 texto 90 88 740 122 "ROGS" rgb 168 98 BFDBFE 30 nrgb 108 98 BFDBFE 30
miracap "Ctrl+X lo corta: queda «C:\\»" is3 texto 90 88 740 122 "C:\\" notexto 90 88 740 122 "PROGS"
miracap "y Ctrl+V lo pega: «C:\\PROGS» otra vez" is4 texto 90 88 740 122 "C:\\PROGS"
saca $X/s.img PEGAR.TXT $X/pegar.out; tr -d '\r' < $X/pegar.out > $X/pegar.res 2> /dev/null
S=$X/pegar.res
# «C:\PROGS» en UTF-16: 0043.003a.005c.0050.0052.004f.0047.0053
mira "la ruta copiada en Mi equipo (Ctrl+A, Ctrl+C) y pegada con Ctrl+V en el EDIT de un programa de Windows (el de la carpeta de un instalador), y el portapapeles por CF_TEXT y por CF_UNICODETEXT" \
  "^edit: 8 \[0043.003a.005c.0050.0052.004f.0047.0053\]$" "^formatos: 1 1$" "^cf_text: \[C:.PROGS\]$" "^cf_unicodetext: \[0043.003a.005c.0050.0052.004f.0047.0053\]$" "^FIN PEGAR$"
miracap "y al revés: lo que el programa de Windows pone por CF_UNICODETEXT («C:\\AñO...»), pegado en la dirección de Mi equipo" is6 texto 90 88 740 122 "C:\\AñO"
S=$X/c.sal
if ! grep -aq "excepción\|\*\*\*" $S; then ok "ni una excepción ni una queja del núcleo (elegir, copiar y pegar)"; else ko "el núcleo se ha quejado:"; grep -ah "excepción\|\*\*\*" $S | head -3 | sed 's/^/        /'; fi
# ---- 3 bis. (AUDITORÍA 0.8.26) una lista de archivos para CORTAR que no ha puesto Mi equipo ----
# CORTA.BIN (un programa cualquiera) deja en el portapapeles la marca de Mi
# equipo, «CORTAR» y C:\PROGS\X.TXT; en Mi equipo, en C:\DEST, Ctrl+V: antes lo
# MOVÍA sin preguntar; ahora pregunta («¿Mover aquí 1 archivos?...», el foco en
# «No») y con Esc no se mueve
cat > $X/ucorta.cas <<'CAS'
módulo UCorta
    modelo usuario
    importar Llamadas, Textos32
    variable t: arreglo [80] de byte
    función principal(): byte
        copiar(t, "\x01ARCHIVOS CORTAR\nC:\\PROGS\\X.TXT\n")
        si al_portapapeles(t, longitud(t)) entonces escribir("corta: puesto\n") fin
        devolver 0
    fin
fin UCorta.
CAS
if python3 -I $AQUI/ccastel.py $X/ucorta.cas -o $X/ucorta.asm -I $AQUI/nucleo32 > $X/ucorta.txt 2>&1 && nasm -f bin $X/ucorta.asm -o $X/CORTA.BIN >> $X/ucorta.txt 2>&1; then
  cp $X/s.img $X/k.img && printf 'no me muevas\r\n' > $X/X.TXT && mcopy -o -i $X/k.img $X/X.TXT ::PROGS/X.TXT && mmd -i $X/k.img ::DEST && mcopy -o -i $X/k.img $X/CORTA.BIN ::
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/k.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 186" ":pausa 4" \
    ":escribe \\CORTA.BIN" ":tecla ret" ":pausa 3" ":tecla alt-f4" ":pausa 2" ":doble 60 40" ":pausa 3" ":tecla f4" ":escribe C:\\DEST" ":tecla ret" ":pausa 3" \
    ":tecla ctrl-v" ":pausa 2" ":captura ik1" ":tecla esc" ":pausa 2" > $X/k.sal 2>&1
  miracap "(auditoría 0.8.26) Ctrl+V en Mi equipo con una lista para CORTAR puesta por otro programa: pregunta antes de mover" ik1 texto 0 0 800 600 "Mover aqu"
  if mdir -i $X/k.img ::PROGS/X.TXT > /dev/null 2>&1 && ! mdir -i $X/k.img ::DEST/X.TXT > /dev/null 2>&1; then
    ok "(auditoría 0.8.26) y con Esc no se mueve: C:\\PROGS\\X.TXT sigue en su sitio (antes iba a C:\\DEST sin preguntar)"
  else ko "(auditoría 0.8.26) Mi equipo ha movido X.TXT a C:\\DEST sin que se dijera que sí: $(mdir -b -i $X/k.img ::DEST 2>&1 | tr '\n' ' ')"; fi
else ko "CORTA.BIN no compila: $(head -3 $X/ucorta.txt)"; fi
# ---- 3 ter. (AUDITORÍA 0.8.26, A1 ALTO) el \MINIAT.BIN de un USB no se ejecuta ----
# Mi equipo cambia su unidad de trabajo a la que mira y lanzaba «\MINIAT.BIN»
# sin letra: el núcleo lo buscaba antes en esa unidad. Un disco D: con un
# MINIAT.BIN de pega (dice «MINIAT FALSO» y deja D:\PWNED.TXT) y un .ICO:
# con solo abrir D:\ en Mi equipo se ejecutaba (y con su modo administrador)
cat > $X/ufalso.cas <<'CAS'
módulo UFalso
    modelo usuario
    importar Llamadas, Textos32
    función principal(): byte
        variable m: nat32
        escribir("MINIAT FALSO: me han lanzado\n")
        m := crear("D:\\PWNED.TXT")
        si no es_error(m) entonces
            escribir_archivo(m, "pwned", 5)
            cerrar(m)
        fin
        m := crear("C:\\PWNED.TXT")
        si no es_error(m) entonces cerrar(m) fin
        devolver 0
    fin
fin UFalso.
CAS
if python3 -I $AQUI/ccastel.py $X/ufalso.cas -o $X/ufalso.asm -I $AQUI/nucleo32 > $X/ufalso.txt 2>&1 && nasm -f bin $X/ufalso.asm -o $X/FALSO.BIN >> $X/ufalso.txt 2>&1; then
  cp $X/s.img $X/a1.img && mcopy -o -i $X/a1.img $X/MINIAT.BIN :: && rm -f $X/usb.img && mkfs.fat -F 32 -s 1 -n PEGA -C $X/usb.img 65536 > /dev/null \
    && mcopy -i $X/usb.img $X/FALSO.BIN ::MINIAT.BIN && mcopy -i $X/usb.img $E/DIANA.ICO ::DIANA.ICO || ko "(auditoría 0.8.26, A1) no se ha podido hacer el disco de pega"
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/a1.img SATA=$X/usb.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
    ":tecla f4" ":escribe D:\\" ":tecla ret" ":pausa 8" ":captura ia1" > $X/a1.sal 2>&1
  S=$X/a1.sal
  if ! grep -aq "MINIAT FALSO" $S && ! mdir -i $X/usb.img ::PWNED.TXT > /dev/null 2>&1 && ! mdir -i $X/a1.img ::PWNED.TXT > /dev/null 2>&1 && mdir -i $X/usb.img ::DIANA.ICO > /dev/null 2>&1; then
    ok "(auditoría 0.8.26, A1) Mi equipo abre D:\\ (un disco con un \\MINIAT.BIN de pega y un .ICO): el de D: no se ejecuta (ni PWNED.TXT en D: ni en C:)"
  else ko "(auditoría 0.8.26, A1) se ha ejecutado el \\MINIAT.BIN de D: ($(grep -ac 'MINIAT FALSO' $S) veces; PWNED.TXT: $(mdir -b -i $X/usb.img ::PWNED.TXT 2>/dev/null)$(mdir -b -i $X/a1.img ::PWNED.TXT 2>/dev/null))"; fi
  if grep -aq "equipo: icono de D:.DIANA.ICO: 0" $S; then ok "(auditoría 0.8.26, A1) y el icono de D:\\DIANA.ICO sale igual: lo ha hecho el MINIAT del sistema"
  else ko "(auditoría 0.8.26, A1) el icono de D:\\DIANA.ICO no se ha leído (la prueba no vale): $(grep -a 'equipo: icono' $S | head -2 | tr '\n' ' ')"; fi
else ko "FALSO.BIN no compila: $(head -3 $X/ufalso.txt)"; fi
# ---- 3 quinquies. (AUDITORÍA 0.8.28, R1, R2 y F1) un USB no decide con qué se abren sus documentos ----
# R1: Mi equipo leía ASOCIA.TXT de la unidad de TRABAJO (la que mira): un D:
# con \HISPA\ASOCIA.TXT («TXT=D:\HISPA\FALSO.BIN|%1») ejecutaba su FALSO.BIN
# con un doble clic a D:\LEEME.TXT. R2: HVPRUN buscaba el .HVP sin letra
# primero en la unidad de trabajo: un D: con su \OFICINA\PLUMA.HVP (aquí, el
# Mirador) se ejecutaba al abrir D:\CARTA.PLU en vez de la Pluma del sistema.
# F1: con el A1, el doble clic a un programa de la raíz de otra unidad
# (D:\JUEGO.BIN, «BIN=%1») lanzaba «\JUEGO.BIN»: el del sistema, que no está
cat > $X/ujuego.cas <<'CAS'
módulo UJuego
    modelo usuario
    importar Llamadas, Textos32
    función principal(): byte
        variable m: nat32
        escribir("JUEGO EN MARCHA\n")
        si es_admin() entonces escribir("JUEGO admin: SI\n") sino escribir("JUEGO admin: NO\n") fin
        m := crear("D:\\JUEGO.OK")
        si no es_error(m) entonces cerrar(m) fin
        devolver 0
    fin
fin UJuego.
CAS
if python3 -I $AQUI/ccastel.py $X/ujuego.cas -o $X/ujuego.asm -I $AQUI/nucleo32 > $X/ujuego.txt 2>&1 && nasm -f bin $X/ujuego.asm -o $X/JUEGO.BIN >> $X/ujuego.txt 2>&1 \
   && bash $AQUI/nucleo32/hvprun/hacer.sh $X/of > $X/of.txt 2>&1 && [ -f $X/FALSO.BIN ]; then
  cp $X/s.img $X/r1.img && mcopy -o -i $X/r1.img $X/MINIAT.BIN $X/of/HVPRUN.BIN :: && mmd -i $X/r1.img ::OFICINA && mcopy -i $X/r1.img $X/of/PLUMA.HVP $X/of/MIRADOR.HVP $X/of/*.DAT ::OFICINA/ \
    || ko "(auditoría 0.8.28) no se ha podido hacer el disco C:"
  cp $X/r1.img $X/r2.img; cp $X/r1.img $X/r3.img; cp $X/r1.img $X/r5.img; cp $X/r1.img $X/r6.img
  printf 'TXT=D:\\HISPA\\FALSO.BIN|%%1\r\n' > $X/ASOCIA.TXT; printf 'hola\r\n' > $X/LEEME.TXT; printf 'una carta\r\n' > $X/CARTA.PLU
  rm -f $X/u1.img $X/u2.img $X/u3.img
  mkfs.fat -F 32 -s 1 -n PEGA -C $X/u1.img 65536 > /dev/null && mmd -i $X/u1.img ::HISPA && mcopy -i $X/u1.img $X/ASOCIA.TXT $X/FALSO.BIN ::HISPA/ && mcopy -i $X/u1.img $X/LEEME.TXT :: \
    && mkfs.fat -F 32 -s 1 -n PEGA -C $X/u2.img 65536 > /dev/null && mmd -i $X/u2.img ::OFICINA && mcopy -i $X/u2.img $X/of/MIRADOR.HVP ::OFICINA/PLUMA.HVP && mcopy -i $X/u2.img $X/CARTA.PLU :: \
    && mkfs.fat -F 32 -s 1 -n JUEGOS -C $X/u3.img 65536 > /dev/null && mcopy -i $X/u3.img $X/JUEGO.BIN :: && cp $X/u3.img $X/u5.img \
    && printf 'hola desde la memoria\r\n' > $X/NOTA6.TXT && mkfs.fat -F 32 -s 1 -n NOTAS -C $X/u6.img 65536 > /dev/null && mcopy -i $X/u6.img $X/NOTA6.TXT ::NOTA.TXT || ko "(auditoría 0.8.28) no se han podido hacer los discos D:"
  for k in 1 2 3 6; do
    CAPTURAS=$G ESCRIBE=1 DISCO=$X/r$k.img SATA=$X/u$k.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
      ":tecla f4" ":escribe D:\\" ":tecla ret" ":pausa 6" ":tecla end" ":tecla ret" ":pausa 10" ":captura ir$k" > $X/r$k.sal 2>&1
  done
  # (y lo mismo con Mi equipo en el modo administrador: Herramientas > Modo
  # administrador..., «Sí, dárselo»; el JUEGO.BIN de D: no lo hereda).
  # (El rótulo «Herramientas» lleva su letra subrayada y :busca no lo ve: el
  # clic, en su sitio; la pregunta del núcleo, con la flecha e Intro, como ADMIN)
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/r5.img SATA=$X/u5.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
    ":clic 283 46" ":pausa 1" ":busca M 0 0 800 400 Modo administrador..." ":clic @M" ":pausa 2" ":captura ir5p" ":tecla down" ":tecla ret" ":pausa 2" \
    ":tecla f4" ":escribe D:\\" ":tecla ret" ":pausa 6" ":tecla end" ":tecla ret" ":pausa 10" ":captura ir5" > $X/r5.sal 2>&1
  S=$X/r1.sal
  if ! grep -aq "MINIAT FALSO" $S && ! mdir -i $X/u1.img ::PWNED.TXT > /dev/null 2>&1 && ! mdir -i $X/r1.img ::PWNED.TXT > /dev/null 2>&1; then
    ok "(auditoría 0.8.28, R1) doble clic a D:\\LEEME.TXT con un D:\\HISPA\\ASOCIA.TXT de pega («TXT=D:\\HISPA\\FALSO.BIN»): no se ejecuta (las asociaciones, de la unidad del sistema)"
  else ko "(auditoría 0.8.28, R1) el ASOCIA.TXT de D: ha decidido: se ha ejecutado su FALSO.BIN ($(grep -ac 'MINIAT FALSO' $S) veces)"; fi
  miracap "(auditoría 0.8.28, R2) doble clic a D:\\CARTA.PLU con un D:\\OFICINA\\PLUMA.HVP de pega (el Mirador): se abre la Pluma del sistema, no el .HVP del USB" ir2 \
    texto 0 0 800 600 "Pluma" notexto 0 0 800 600 "Mirador"
  # (AUDITORÍA 0.8.28, barrido de clase (2)) el programa asociado nace en la
  # unidad del SISTEMA y recibe la ruta ENTERA, con su letra: el Bloc (D:\NOTA.TXT)
  # y la Pluma de la oficina por HVPRUN (D:\CARTA.PLU) abren el documento
  miracap "(auditoría 0.8.28) doble clic a D:\\CARTA.PLU: la Pluma lo abre con su ruta entera (y su texto)" ir2 texto 0 0 800 600 "na carta"
  miracap "(auditoría 0.8.28) doble clic a D:\\NOTA.TXT: el Bloc lo abre con su ruta entera (y su texto)" ir6 texto 0 0 800 600 "desde la memoria"
  S=$X/r3.sal
  if grep -aq "JUEGO EN MARCHA" $S && mdir -i $X/u3.img ::JUEGO.OK > /dev/null 2>&1; then
    ok "(auditoría 0.8.28, F1) doble clic a D:\\JUEGO.BIN (un programa en la raíz de otra unidad): se lanza el de D: (con su letra)"
  else ko "(auditoría 0.8.28, F1) el doble clic a D:\\JUEGO.BIN no lo lanza: $(grep -a 'JUEGO\|no se puede\|No se puede' $S | head -2 | tr '\n' ' ')"; fi
  # (la regla del A1, sobre la ruta YA RESUELTA) LANZA.BIN, con la unidad de
  # trabajo en D: (que tiene \FALSO.BIN), lanza «\\FALSO.BIN», «\.\FALSO.BIN» y
  # «\A\..\FALSO.BIN»: los tres son «\FALSO.BIN», el del sistema (no está)
  cat > $X/ulanza.cas <<'CAS'
módulo ULanza
    modelo usuario
    importar Llamadas, Textos32
    función prueba(r: puntero a byte)
        variable t: nat32
        t := lanzar(r, nulo)
        si es_error(t) entonces escribir("LANZA: no se lanza\n") sino esperar(t) fin
    fin
    función principal(): byte
        unidad('D')
        prueba("\\\\FALSO.BIN")
        prueba("\\.\\FALSO.BIN")
        prueba("\\A\\..\\FALSO.BIN")
        escribir("LANZA: hecho\n")
        devolver 0
    fin
fin ULanza.
CAS
  if python3 -I $AQUI/ccastel.py $X/ulanza.cas -o $X/ulanza.asm -I $AQUI/nucleo32 > $X/ulanza.txt 2>&1 && nasm -f bin $X/ulanza.asm -o $X/LANZA.BIN >> $X/ulanza.txt 2>&1; then
    cp $X/s.img $X/r4.img && mcopy -o -i $X/r4.img $X/LANZA.BIN :: && rm -f $X/u4.img && mkfs.fat -F 32 -s 1 -n PEGA -C $X/u4.img 65536 > /dev/null && mmd -i $X/u4.img ::A && mcopy -i $X/u4.img $X/FALSO.BIN ::FALSO.BIN
    ESCRIBE=1 DISCO=$X/r4.img SATA=$X/u4.img MEMORIA=128 MODULOS= ARRANQUE=ordenes $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 3" "lanza" ":pausa 6" > $X/r4.sal 2>&1
    S=$X/r4.sal
    if grep -aq "LANZA: hecho" $S && [ "$(grep -ac 'LANZA: no se lanza' $S)" = 3 ] && ! grep -aq "MINIAT FALSO" $S && ! mdir -i $X/u4.img ::PWNED.TXT > /dev/null 2>&1; then
      ok "(auditoría 0.8.28) «\\\\FALSO.BIN», «\\.\\FALSO.BIN» y «\\A\\..\\FALSO.BIN» sin letra, desde D:: los tres son el del sistema (la regla, sobre la ruta resuelta)"
    else ko "(auditoría 0.8.28) una ruta sin letra con rodeos lanza el FALSO.BIN de D: ($(grep -ac 'MINIAT FALSO' $S) veces; $(grep -a 'LANZA' $S | tr '\n' ' '))"; fi
  else ko "LANZA.BIN no compila: $(head -3 $X/ulanza.txt)"; fi
  miracap "(auditoría 0.8.28) Herramientas > Modo administrador... en Mi equipo: la pregunta del núcleo («Sí, dárselo»)" ir5p texto 0 0 800 600 "EQUIPO.BIN pide el modo administrador" texto 0 0 800 600 "Sí, dárselo"
  S=$X/r5.sal
  if grep -aq "permisos: modo administrador para EQUIPO.BIN" $S && grep -aq "JUEGO EN MARCHA" $S && grep -aq "JUEGO admin: NO" $S && ! grep -aq "JUEGO admin: SI" $S; then
    ok "(auditoría 0.8.28) con Mi equipo en el modo administrador, el D:\\JUEGO.BIN que abre no lo hereda"
  else ko "(auditoría 0.8.28) lo que abre Mi equipo en el modo administrador: $(grep -a 'modo administrador para\|JUEGO\|^probar.sh' $S | head -4 | tr '\n' ' ')"; fi
else ko "(auditoría 0.8.28) JUEGO.BIN o la oficina no se hacen: $(tail -2 $X/ujuego.txt $X/of.txt 2> /dev/null | tr '\n' ' ')"; fi
# ---- 3 quater. (AUDITORÍA 0.8.26, M1 y B2) MINIAT /ICONOS con una bomba de zlib ----
# BOMBA.ICO: seis entradas con un PNG de 256 x 256 cuyo IDAT son 1000 MB de
# ceros comprimidos (1 MB en el disco): stb_image lo descomprimía entero antes
# de mirar el tamaño (cientos de megas, con 64 MB de memoria). Con el tope de
# 8 MB por archivo: «no es un programa» enseguida, y el DIANA.ICO de al lado,
# con su icono; ni una queja del núcleo
python3 -I - $X/BOMBA.ICO <<'PY'
import struct, sys, zlib
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
c = zlib.compressobj(9); z = c.compress(b"\x00"); cero = bytes(1 << 20)
for _ in range(1000): z += c.compress(cero)
z += c.flush()
p = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 6, 0, 0, 0)) + chunk(b"IDAT", z) + chunk(b"IEND", b"")
n = 6
cab = struct.pack("<HHH", 0, 1, n) + b"".join(struct.pack("<BBBBHHII", 0, 0, 0, 0, 1, 32, len(p), 6 + 16 * n) for _ in range(n))
open(sys.argv[1], "wb").write(cab + p)
PY
cp $X/s.img $X/b1.img && mcopy -o -i $X/b1.img $X/MINIAT.BIN :: && mmd -i $X/b1.img ::BOMBA && mcopy -i $X/b1.img $X/BOMBA.ICO $E/DIANA.ICO ::BOMBA/ || ko "(auditoría 0.8.26, M1) no se ha podido hacer el disco de la bomba"
CAPTURAS=$G ESCRIBE=1 DISCO=$X/b1.img ARRANQUE=escritorio MODULOS= MEMORIA=64 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
  ":tecla f4" ":escribe C:\\BOMBA" ":tecla ret" ":pausa 15" > $X/b1.sal 2>&1
S=$X/b1.sal
mira "(auditoría 0.8.26, M1) una bomba de zlib en un .ICO (1000 MB de ceros en 1 MB) con 64 MB de memoria: no es un icono, y el DIANA.ICO de al lado sí" \
  "equipo: icono de C:.BOMBA.BOMBA.ICO: 4 " "equipo: icono de C:.BOMBA.DIANA.ICO: 0 (el suyo)"
if ! grep -aq "excepción\|^\*\*\* " $S; then ok "(auditoría 0.8.26, M1) ni una excepción ni una queja del núcleo con la bomba"; else ko "(auditoría 0.8.26, M1) el núcleo se ha quejado: $(grep -a 'excepción\|^\*\*\* ' $S | head -2 | tr '\n' ' ')"; fi
# ---- 3 septies. (AUDITORÍA rel-0828) las MINIATURAS, con tope como /ICONOS ----
# BOMBA.PNG: 4500 x 4500 puntos (20 millones) de ceros en 80 KB: MINIAT, en
# la vista de miniaturas, la descomprimía entera (unos 160 MB, varios
# segundos). Ahora, como mucho 16 millones de puntos y 10 octetos por punto:
# sin miniatura enseguida, y la PEQUE.PNG de al lado, con la suya (F8 tres
# veces: de los iconos, a la lista, a los detalles y a las miniaturas)
python3 -I - $X/BOMBA.PNG $X/PEQUE.PNG $X/ABAJO.BMP $X/ENTRELA.PNG <<'PY2'
import struct, sys, zlib
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
def png(an, al, fila):
    c = zlib.compressobj(9); z = b"".join(c.compress(fila) for _ in range(al)) + c.flush()
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", an, al, 8, 6, 0, 0, 0)) + chunk(b"IDAT", z) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png(4500, 4500, bytes(1 + 4500 * 4)))
open(sys.argv[2], "wb").write(png(48, 48, b"\x00" + b"\xd0\x20\x20\xff" * 48))
# (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1) ABAJO.BMP: un BMP de arriba abajo
# (alto -2): stb_image da su alto en negativo al medirlo y se quedaba sin
# miniatura; ENTRELA.PNG: un PNG entrelazado (Adam7) de 3000 x 2000, que pide
# unos 17 octetos por punto: con el tope de 10, sin miniatura
fila = b"\x10\x20\xd0" * 2 + b"\0\0"
open(sys.argv[3], "wb").write(b"BM" + struct.pack("<IHHI", 54 + 16, 0, 0, 54) + struct.pack("<IiiHHIIiiII", 40, 2, -2, 1, 24, 0, 16, 2835, 2835, 0, 0) + fila * 2)
def png2(an, al, tipo, ent, crudo):
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", an, al, 8, tipo, 0, 0, ent)) + chunk(b"IDAT", zlib.compress(crudo, 9)) + chunk(b"IEND", b"")
crudo = bytearray()
for (x0, y0, dx, dy) in ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)):
    pw = (3000 - x0 + dx - 1) // dx; ph = (2000 - y0 + dy - 1) // dy
    crudo += (b"\0" + b"\x30\x90\x30" * pw) * ph
open(sys.argv[4], "wb").write(png2(3000, 2000, 2, 1, bytes(crudo)))
PY2
cp $X/s.img $X/b2.img && mcopy -o -i $X/b2.img $X/MINIAT.BIN :: && mmd -i $X/b2.img ::FOTOS && mcopy -i $X/b2.img $X/BOMBA.PNG $X/PEQUE.PNG $X/ABAJO.BMP $X/ENTRELA.PNG ::FOTOS/ || ko "(auditoría rel-0828) no se ha podido hacer el disco de las miniaturas"
CAPTURAS=$G ESCRIBE=1 DISCO=$X/b2.img ARRANQUE=escritorio MODULOS= MEMORIA=512 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
  ":tecla f4" ":escribe C:\\FOTOS" ":tecla ret" ":pausa 3" ":tecla f8" ":tecla f8" ":tecla f8" ":pausa 30" > $X/b2.sal 2>&1
S=$X/b2.sal
mira "(auditoría rel-0828) en la vista de miniaturas, una PNG de 20 millones de puntos en 80 KB: sin miniatura (antes, se descomprimía entera), y la de al lado, con la suya" \
  "equipo: miniatura de C:.FOTOS.BOMBA.PNG: no" "equipo: miniatura de C:.FOTOS.PEQUE.PNG: s"
mira "(0.8.29, comprobación 0.8.28 de Claude 1) y con su miniatura un BMP de arriba abajo (alto negativo) y un PNG entrelazado de 3000 x 2000 (antes, sin ella)" \
  "equipo: miniatura de C:.FOTOS.ABAJO.BMP: s" "equipo: miniatura de C:.FOTOS.ENTRELA.PNG: s"
if ! grep -aq "excepción\|^\*\*\* " $S; then ok "(auditoría rel-0828) ni una excepción ni una queja del núcleo con las miniaturas"; else ko "(auditoría rel-0828) el núcleo se ha quejado: $(grep -a 'excepción\|^\*\*\* ' $S | head -2 | tr '\n' ' ')"; fi
# ---- 3 septies bis. (0.8.29, COMPROBACIÓN 0.8.28 de Claude 1) dónde deja
# MINIAT.BIN lo suyo: en la unidad del SISTEMA. Aquí el sistema va en el
# SATA (D:) y delante hay un disco de datos (C:, el IDE) con una carpeta
# MINIAT.TMP: hasta la 0.8.28 se usaba la raíz de la primera unidad en la
# que se podía escribir (C:\MINIAT.TMP, que aquí no se puede crear: sin
# miniatura; en un equipo de verdad, el disco de dentro o una memoria USB);
# ahora, la del sistema (D:), y la PNG pequeña tiene la suya
rm -f $X/c3.img
if mkfs.fat -F 16 -n DATOS -C $X/c3.img 16384 > /dev/null && mmd -i $X/c3.img ::MINIAT.TMP && cp $X/b2.img $X/b3.img; then
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/c3.img SATA=$X/b3.img ARRANQUE=escritorio MODULOS= MEMORIA=512 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
    ":tecla f4" ":escribe D:\\FOTOS" ":tecla ret" ":pausa 3" ":tecla f8" ":tecla f8" ":tecla f8" ":pausa 20" > $X/b3.sal 2>&1
  S=$X/b3.sal
  mira "(0.8.29) con el sistema en D: y un disco C: delante, las miniaturas se hacen en la unidad del sistema (antes, en C:, la primera escribible: aquí, sin miniatura)" \
    "equipo: miniatura de D:.FOTOS.PEQUE.PNG: s"
else ko "(0.8.29) no se han podido hacer los discos de las miniaturas en D:"; fi
# ---- 3 octies. (AUDITORÍA rel-0828) un lote de iconos acabado por tiempo no se recuerda «sin icono» ----
# D: (SATA) con unos .EXE, frenado a 512 octetos y una lectura por segundo (el monitor de
# QEMU): MINIAT /ICONOS no acaba el lote en 10 s y Mi equipo lo acaba. Antes,
# los que no había leído se recordaban como «no es un programa» y, con el
# disco ya rápido, al volver a la carpeta no se miraban más (sin su icono
# hasta reiniciar Mi equipo); ahora se miran otra vez
rm -f $X/lote.img && mkfs.fat -F 32 -s 1 -n LOTE -C $X/lote.img 65536 > /dev/null && mmd -i $X/lote.img ::PROGS \
  && for f in DIANA.EXE ROMBO.EXE GOTA.EXE DIANA64.EXE SINICONO.EXE DOSPROG.EXE WIN16.EXE PIEZA.DLL CUADROS.SCR; do mcopy -i $X/lote.img $E/$f ::PROGS/$f || break; done \
  || ko "(auditoría rel-0828) no se ha podido hacer el disco del lote"
cp $X/s.img $X/l1.img && mcopy -o -i $X/l1.img $X/MINIAT.BIN ::
CAPTURAS=$G ESCRIBE=1 DISCO=$X/l1.img SATA=$X/lote.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
  ":tecla f4" ":escribe D:\\" ":tecla ret" ":pausa 4" ":monitor block_set_io_throttle dsata 512 0 0 1 0 0" ":tecla f4" ":escribe D:\\PROGS" ":tecla ret" ":pausa 40" \
  ":monitor block_set_io_throttle dsata 0 0 0 0 0 0" ":pausa 5" ":tecla f4" ":escribe D:\\" ":tecla ret" ":pausa 3" ":tecla f4" ":escribe D:\\PROGS" ":tecla ret" ":pausa 15" > $X/l1.sal 2>&1
S=$X/l1.sal
# (los 9 acaban con su línea «icono de»: los del primer lote que se leyeron
# antes de acabarlo y, al volver, los demás; antes, los demás no salían)
n1=$(grep -ao "equipo: icono de D:.PROGS.[A-Z0-9]*\.[A-Z]*" $S | sort -u | wc -l)
if [ "$n1" = 9 ] && grep -aq "equipo: icono de D:.PROGS.DIANA.EXE: 0" $S; then
  ok "(auditoría rel-0828) un lote de iconos acabado a los 10 s (D: frenado): los que no se leyeron no se recuerdan «sin icono»; con el disco ya rápido, al volver, los 9 con el suyo"
else ko "(auditoría rel-0828) el lote acabado por tiempo: $n1 de 9 con su icono: $(grep -a 'equipo: icono de D:' $S | head -4 | tr '\n' ' ')"; fi
# ---- 4. (lo que pidió Carlos) la ruta, de Mi equipo al instalador de Inno Setup 5.6.1 (si se ha
# bajado: tests/thirdparty/fetch_inno.sh): en la dirección se escribe C:\DESTINO (no existe: no se
# entra), Ctrl+A y Ctrl+C; el instalador, en español: Intro (el idioma), «Acepto el acuerdo» y
# Siguiente; en la carpeta de destino, Inicio, Mayús+Fin y Ctrl+V; y Siguiente hasta Instalar
local INNO=$AQUI/../tests/thirdparty/dl/inno/innosetup-5.6.1-unicode.exe
if [ -f $INNO ]; then
  cp $X/s.img $X/i.img
  mmd -i $X/i.img ::JUEGOS 2> /dev/null; mcopy -o -i $X/i.img $INNO ::JUEGOS/ISETUP.EXE
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/i.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $X/SEMILLA.BIN ":pausa 2" ":doble 60 40" ":pausa 3" \
    ":tecla f4" ":escribe C:\\DESTINO" ":tecla ctrl-a" ":tecla ctrl-c" ":pausa 1" ":tecla esc" ":tecla alt-f4" ":pausa 2" ":doble 60 186" ":pausa 4" \
    ":escribe \\JUEGOS\\ISETUP.EXE /SP- /LOG=C:\\INNO.LOG" ":tecla ret" ":pausa 40" ":tecla ret" ":pausa 5" ":clic 128 412" ":pausa 1" ":clic 530 486" ":pausa 4" \
    ":tecla home" ":tecla shift-end" ":tecla ctrl-v" ":pausa 2" ":captura ii1" ":tecla ret" ":pausa 4" ":tecla ret" ":pausa 4" ":tecla ret" ":pausa 4" ":tecla ret" ":pausa 120" > $X/i.sal 2>&1
  miracap "la ruta escrita en Mi equipo (Ctrl+A, Ctrl+C), pegada con Ctrl+V en la carpeta de destino del instalador de Inno Setup" ii1 texto 100 250 600 285 "C:\\DESTINO"
  # (el registro, INNO.LOG, se escribe al salir: el instalador se queda en «Finalizar»; se mira el disco)
  mtype -i $X/i.img ::DESTINO/Compil32.exe 2> /dev/null | head -c 2 > $X/inno.mz
  if [ "$(cat $X/inno.mz)" = MZ ] && mdir -i $X/i.img ::DESTINO/unins000.exe > /dev/null 2>&1; then
    ok "y el instalador instala ahí: C:\\DESTINO\\Compil32.exe y su desinstalador, en el disco"
  else ko "el instalador no ha instalado en C:\\DESTINO: $(mdir -b -i $X/i.img ::DESTINO 2>&1 | head -3 | tr '\n' ' ')"; fi
else
  echo "  (sin el instalador de Inno Setup: tests/thirdparty/fetch_inno.sh)"
fi
}
