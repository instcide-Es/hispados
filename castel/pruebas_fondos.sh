# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_fondos.sh - la parte 98 (SOLO=fondos) de pruebas.sh, que lee este
# archivo («.»): (FONDOS) los Fondos de Hispa-DOS (el paquete «fondos»,
# MINIAT /TAPIZ y su renglón del Panel de control), con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, saca, mirabuscas) y sus carpetas.
#
# Los JPEG del paquete no están en el repositorio: la prueba los toma SOLO
# de FONDOS_ORIGEN=carpeta (la de prepara.sh, o la que baja paquete.sh), sin
# red; sin ella, «SALTADA: faltan los JPEG» (ni baja nada ni falla). Bajarlos
# de hispados.es/fondos/pentium/ (con SHA256SUMS) es cosa de paquete.sh a mano.
#
#  1. en el anfitrión (prueba_tapiz, con ASan y UBSan): tapiz.c con imágenes
#     de prueba (cortar por igual, agrandar, la proporción más parecida, las
#     variantes que se saben leer, las malas: vacía, texto, cortada, una
#     bomba PNG de 7000 x 7000, más de 8192 de lado, más de 16 MB, sin
#     memoria, la orden mal escrita, el núcleo que dice que no, pantallas
#     raras), los seis de verdad en ocho medidas y 4500 vueltas de fuzz;
#  2. paquete.sh: FONDOS.HPQ (tipo multimedia), sus 26 archivos y su peso;
#  3. en QEMU, a 800 x 600 con 32 MB (lo menos que pide el sistema): MINIAT
#     /TAPIZ desde la Consola (un fondo, uno que no está, una bomba PNG);
#     Panel de control > Personalización: «Fondos de Hispa-DOS», la
#     atribución y elegir La familia; luego, la pantalla a 1024 x 768 en
#     marcha (el fondo se rehace a la medida nueva);
#  4. al arrancar a 1280 x 800: el fondo, rehecho con el de 16:10; y sin la
#     lista del paquete, el Panel lo dice y lleva a Programas y actualizaciones;
#  5. FONDOS.HPQ instalado con el actualizador de verdad (PAQUETES INSTALA),
#     desde una memoria USB con el catálogo firmado (con una clave de prueba).
#  6. (F-1, 27/12/2026, el «delegado confundido») con dos cuentas, Ana y Bea,
#     en lo instalado: Ana no puede apuntar de origen (la 172, a = 2) una foto
#     de Bea, ni con «..»; FONDO.ORI dice quién lo puso; con la sesión de Bea,
#     el origen de Ana no se rehace (no se lanza MINIAT) y el del paquete sí;
#     con la de Ana, el suyo sí. (La visita de la consola remota, en
#     pruebas_remota.sh: la 172 le dice que no.)

parte_fondos() {
echo "== Hispa-Pentium: los Fondos de Hispa-DOS (el paquete «fondos», MINIAT /TAPIZ y el Panel de control) =="
local F=$P/fondos S M=$AQUI/nucleo32/miniat N t h
mkdir -p $F/h $F/c $G
export MTOOLS_SKIP_CHECK=1

# 2 (antes que nada: lo de las demás partes sale de aquí). El paquete, sin red
if [ -z "${FONDOS_ORIGEN:-}" ] || [ ! -f "$FONDOS_ORIGEN/43/BRASA.JPG" ]; then
  echo "  SALTADA: faltan los JPEG (FONDOS_ORIGEN=carpeta con 43/, 54/, 169/ y 1610/: la de nucleo32/fondos/prepara.sh)"
  return
fi
rm -rf $F/paq $F/hispa; mkdir -p $F/paq $F/hispa
if FONDOS_CARPETA=$F/hispa FONDOS_ORIGEN="$FONDOS_ORIGEN" bash $AQUI/nucleo32/fondos/paquete.sh $F/paq > $F/paq.txt 2>&1 && grep -q "^paquete=fondos 1\.0 FONDOS.HPQ" $F/paq/CATALOGO.LIN \
   && grep -q "^tipo=fondos multimedia" $F/paq/CATALOGO.LIN && [ "$(python3 -I $AQUI/../tools/hpq.py mira $F/paq/FONDOS.HPQ | grep -c ' bien$')" = 26 ]; then
  ok "paquete.sh: el paquete «fondos» 1.0 (de tipo multimedia): 24 JPEG (seis fondos en cuatro proporciones), FONDOS.LST y el LEEME, en \\HISPA\\FONDOS ($(stat -c %s $F/paq/FONDOS.HPQ) octetos)"
else ko "paquete.sh (¿FONDOS_ORIGEN?): $(tail -n 2 $F/paq.txt) $(python3 -I $AQUI/../tools/hpq.py mira $F/paq/FONDOS.HPQ 2>&1 | tail -n 3)"; return; fi
if iconv -f CP437 -t UTF-8 $F/hispa/FONDOS/LEEME.TXT | grep -q "^Fondos de Hispa-DOS (C) 2026 Carlos Sanz y contribuidores\.\s*$" \
   && grep -q "^CC BY-SA 4.0: https://creativecommons.org/licenses/by-sa/4.0/deed.es" $F/hispa/FONDOS/LEEME.TXT && grep -q "de hispados.es/fondos" $F/hispa/FONDOS/LEEME.TXT; then
  ok "el LEEME del paquete, con la atribución de la licencia (CC BY-SA 4.0, de hispados.es/fondos)"
else ko "el LEEME del paquete no lleva la atribución"; fi

# 1. en el anfitrión
if gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -Dmalloc=prueba_malloc -c $M/tapiz.c -o $F/h/tapiz.o > $F/h/cc.txt 2>&1 \
   && gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -I$AQUI/../terceros/stb -c $M/prueba/prueba_tapiz.c -o $F/h/prueba.o >> $F/h/cc.txt 2>&1 \
   && gcc -fsanitize=address,undefined $F/h/tapiz.o $F/h/prueba.o -o $F/h/prueba_tapiz -lm >> $F/h/cc.txt 2>&1; then
  rm -rf $F/h/casos
  python3 -I $M/prueba/casos_tapiz.py $F/h/prueba_tapiz $F/h/casos $F/hispa/FONDOS > $F/h/casos.txt 2>&1
  t=$(grep -c "^BIEN: " $F/h/casos.txt); h=$(grep -c "^MAL: " $F/h/casos.txt)
  if [ "$h" = 0 ] && [ "$t" -ge 50 ] && grep -q "^casos_tapiz: 0 mal$" $F/h/casos.txt; then ok "tapiz.c en el anfitrión (ASan y UBSan): $t casos bien (cortar por igual, agrandar, la proporción, las variantes, las malas, sin memoria, la orden mal, el núcleo que no deja, y los seis de verdad en ocho medidas)"
  else ko "tapiz.c en el anfitrión: $h mal de $((t + h)):"; grep -v "^BIEN: " $F/h/casos.txt | head -8 | sed 's/^/        /'; fi
  N=0
  for s in 7:$F/hispa/FONDOS/43/FAMILIA.JPG 8:$F/h/casos/raiz/ENTRELAZ.PNG 9:$F/h/casos/raiz/ARRIBA.BMP; do
    ASAN_OPTIONS=detect_leaks=0 $F/h/prueba_tapiz -fuzz 1500 ${s%%:*} $F/h/casos/raiz ${s#*:} > $F/h/fuzz.txt 2>&1 && grep -q "^fuzz: 1500 vueltas, 0 con un código raro" $F/h/fuzz.txt && N=$((N + 1))
  done
  if [ $N = 3 ]; then ok "4500 vueltas de fuzz (un JPEG, un PNG entrelazado y un BMP con octetos cambiados al azar): ni un fallo de memoria ni un código raro"
  else ko "el fuzz de tapiz.c: $(tail -n 4 $F/h/fuzz.txt | tr '\n' ' ')"; fi
else ko "prueba_tapiz no compila: $(grep -m 3 'error' $F/h/cc.txt)"; fi

# 3. en QEMU
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $F/semilla.asm > /dev/null && nasm -f bin $F/semilla.asm -o $F/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
bash $M/hacer.sh $F/MINIAT.BIN > $F/miniat.txt 2>&1 || { ko "no se hace MINIAT.BIN: $(tail -n 2 $F/miniat.txt)"; return; }
$AQUI/nucleo32/disco.sh $F/base.img 32 panel > $F/disco.txt 2>&1 || { ko "disco.sh no hace el disco: $(tail -n 2 $F/disco.txt)"; return; }
ok "MINIAT.BIN ($(stat -c %s $F/MINIAT.BIN) octetos), PANEL.BIN y el núcleo compilan"
python3 -I - $F/GIGANTE.PNG <<'PYG'
import struct, sys, zlib
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
c = zlib.compressobj(9); fila = bytes(1 + 7000 * 4); z = b"".join(c.compress(fila) for _ in range(7000)) + c.flush()
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 7000, 7000, 8, 6, 0, 0, 0)) + chunk(b"IDAT", z) + chunk(b"IEND", b""))
PYG
cp $F/base.img $F/d.img
mcopy -o -i $F/d.img $F/MINIAT.BIN $F/GIGANTE.PNG ::
mmd -i $F/d.img ::HISPA 2> /dev/null
mcopy -s -i $F/d.img $F/hispa/FONDOS ::HISPA/
# la Consola (MINIAT /TAPIZ); Configuración > Personalización (el renglón y elegir La familia);
# Configuración > Pantalla: 1024 x 768 a prueba y «Mantener»
CAPTURAS=$G ESCRIBE=1 DISCO=$F/d.img ARRANQUE=escritorio MODULOS= MEMORIA=32 $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 3" ":doble 60 186" ":pausa 4" \
  ":escribe C:\\MINIAT.BIN /TAPIZ C:\\HISPA\\FONDOS\\169\\BRASA.JPG" ":tecla ret" ":pausa 12" \
  ":escribe C:\\MINIAT.BIN /TAPIZ C:\\NOESTA.JPG" ":tecla ret" ":pausa 3" \
  ":escribe C:\\MINIAT.BIN /TAPIZ C:\\GIGANTE.PNG" ":tecla ret" ":pausa 5" ":captura f0" ":escribe exit" ":tecla ret" ":pausa 2" ":raton 790 300" ":captura f1" \
  ":clicd 400 300" ":pausa 1" ":clic 410 309" ":pausa 2" ":busca P 100 80 700 520 negrita Personalización" ":doble @P" ":pausa 4" \
  ":raton 790 590" ":captura f2a" ":busca D 230 300 560 380 texto15 Brasa" ":clic @D" ":pausa 1" ":busca L 230 350 600 560 La familia" ":clic @L" ":pausa 14" ":raton 790 590" ":captura f2" \
  ":busca C 600 460 790 530 negrita15 Cerrar" ":clic @C" ":pausa 2" ":busca T 100 80 700 520 negrita Pantalla" ":doble @T" ":pausa 3" \
  ":busca R 150 150 650 450 negrita 1024 x 768" ":clic @R" ":busca B 150 350 650 470 negrita Probar..." ":clic @B" ":pausa 6" ":captura f3" \
  ":clic 431 418" ":pausa 8" ":raton 1000 300" ":captura f4" > $F/a.sal 2>&1
S=$F/a.sal
mira "MINIAT /TAPIZ desde la Consola, con 32 MB: el de 16:9 pedido, puesto el de 4:3 (la pantalla es de 800 x 600), a la medida" \
  "^miniat: Puesto de fondo: BRASA.JPG (1600 x 1200, a 800 x 600)\.$" "^escritorio: el tapiz, ahora una imagen (FONDO.HPM)$"
mira "uno que no está: «No se encuentra la imagen» (y el fondo no cambia)" "^miniat: No se encuentra la imagen C:.NOESTA.JPG\.$"
mira "una bomba PNG (7000 x 7000 en 200 KB): «demasiado grande», sin descodificarla" "^miniat: La imagen es demasiado grande (7000 x 7000"
miracap "la Consola dice lo mismo, en español" f0 texto 0 0 800 600 "Puesto de fondo: BRASA.JPG" texto 0 0 800 600 "No se encuentra la imagen"
miracap "el tapiz, Brasa (oscuro, con el resplandor naranja)" f1 nrgb 400 300 2A2D31 20 nrgb 400 300 1D4ED8 40
mirabuscas "el Panel de control y la Pantalla"
mira "Panel de control > Personalización > «Fondos de Hispa-DOS»: La familia, puesta con MINIAT (el de 4:3) y apuntada (FONDO.ORI)" \
  "^miniat: Puesto de fondo: FAMILIA.JPG (1600 x 1200, a 800 x 600)\.$" "^panel: el fondo de Hispa-DOS La familia (MINIAT ha acabado con el código 0)$"
miracap "el renglón «Fondos de Hispa-DOS», con el que está puesto (Brasa, de la Consola: FONDO.ORI) ya elegido, y la atribución a la vista" f2a \
  negrita15 230 280 790 330 "Fondos de Hispa-DOS" texto15 230 320 560 360 "Brasa" texto15 230 340 790 420 "(C) 2026 Carlos Sanz y contribuidores." \
  texto15 230 340 790 440 "CC BY-SA 4.0. De hispados.es/fondos"
miracap "elegida La familia: en el desplegable y en el aviso de abajo" f2 texto15 230 320 560 360 "La familia" texto15 160 525 800 565 "Puesto el fondo La familia"
mira "la pantalla a 1024 x 768 en marcha: el escritorio rehace el fondo a la medida nueva (MINIAT: el de 4:3 o, si con 32 MB no cabe, el de 5:4)" \
  "^escritorio: la pantalla, a 1024 x 768 (en marcha)" "^escritorio: el tapiz, otra vez a la medida (1024 x 768)$" "^escritorio: Se queda a 1024 x 768 (hasta que se apague)\." \
  "^miniat: Puesto de fondo: FAMILIA.JPG (1\(600 x 1200\|280 x 1024\), a 1024 x 768)\.$"
miracap "a 1024 x 768, La familia llenando la pantalla: su línea naranja de un lado al otro (sin bordes ni la imagen de antes)" f4 tam 1024 768 rgb 190 443 BD8534 40 rgb 820 443 FF843A 40 rgb 900 600 110E09 16
saca $F/d.img FONDO.HPM $F/fondo.hpm; saca $F/d.img FONDO.ORI $F/fondo.ori
if [ -f $F/fondo.hpm ] && [ "$(stat -c %s $F/fondo.hpm)" = $((12 + 1024 * 768 * 4)) ] && [ "$(head -c 4 $F/fondo.hpm)" = HPMI ]; then ok "FONDO.HPM, de 1024 x 768"
else ko "FONDO.HPM no es de 1024 x 768: $(stat -c %s $F/fondo.hpm 2> /dev/null)"; fi
if [ "$(head -n 1 $F/fondo.ori 2> /dev/null)" = 'C:\HISPA\FONDOS\169\FAMILIA.JPG' ] && [ "$(wc -l < $F/fondo.ori)" = 1 ] && sed -n 2p $F/fondo.ori | grep -qx '[0-9]\{1,10\}'; then
  ok "FONDO.ORI: de dónde ha salido (C:\\HISPA\\FONDOS\\169\\FAMILIA.JPG) y, en la segunda línea, quién lo puso (sin cuentas: $(sed -n 2p $F/fondo.ori))"
else ko "FONDO.ORI: «$(cat $F/fondo.ori 2> /dev/null | tr '\n' '|')»"; fi
if ! grep -aq "excepción\|^\*\*\* " $S; then ok "ni una excepción ni una queja del núcleo (con 32 MB)"; else ko "el núcleo se ha quejado: $(grep -a 'excepción\|^\*\*\* ' $S | head -2 | tr '\n' ' ')"; fi

# 4. al arrancar a 1280 x 800, sin la lista del paquete
mdel -i $F/d.img ::HISPA/FONDOS/FONDOS.LST
CAPTURAS=$G ESCRIBE=1 DISCO=$F/d.img ARRANQUE="escritorio modo=1280x800" PANTALLA=1280x800 MODULOS= MEMORIA=64 $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 14" ":raton 1270 400" ":captura f5" \
  ":clicd 640 400" ":pausa 1" ":clic 650 409" ":pausa 2" ":busca P 0 0 1280 800 negrita Personalización" ":doble @P" ":pausa 4" ":captura f6" > $F/b.sal 2>&1
S=$F/b.sal
mira "al arrancar a 1280 x 800 (el fondo era de 1024 x 768): rehecho con el de 16:10" "^escritorio: el tapiz, otra vez a la medida (1280 x 800)$" \
  "^miniat: Puesto de fondo: FAMILIA.JPG (1680 x 1050, a 1280 x 800)\.$"
miracap "a 1280 x 800, La familia entera (la de 16:10): la línea naranja, del primero al último" f5 tam 1280 800 rgb 240 457 BA904B 40 rgb 1030 458 F48C45 40 rgb 640 250 130E08 16
mirabuscas "Personalización a 1280 x 800"
miracap "sin el paquete (sin su lista), el Panel lo dice y lleva a Programas y actualizaciones" f6 \
  texto15 0 0 1280 800 "No están instalados (el paquete «fondos»):" texto15 0 0 1280 800 "se instalan en Programas y actualizaciones." negrita15 0 0 1280 800 "Programas y actualizaciones..."
if ! grep -aq "excepción\|^\*\*\* " $S; then ok "ni una excepción ni una queja del núcleo a 1280 x 800"; else ko "el núcleo se ha quejado: $(grep -a 'excepción\|^\*\*\* ' $S | head -2 | tr '\n' ' ')"; fi

# 5. FONDOS.HPQ con el actualizador de verdad (PAQUETES INSTALA), servido
# desde una carpeta: una memoria USB con \PAQUETES (el paquete y su catálogo,
# firmado con una clave de prueba, como la parte de los paquetes) y el
# sistema instalado con la base de ahora (los fondos piden base >= 0.8.6)
local Q=$F/inst HPQ="python3 -I $AQUI/../tools/hpq.py" hechos=1 x
rm -rf $Q; mkdir -p $Q/f $Q/paq
$HPQ clave $Q/prueba.key > /dev/null && $HPQ publica $Q/prueba.key $Q/clave.cas > /dev/null || hechos=0
cp $AQUI/nucleo32/upaquete.cas $Q/upaquete.cas
for x in uordenes:ORDENES upaquete:PAQUETES; do
  fu=$AQUI/nucleo32/${x%%:*}.cas; [ ${x%%:*} = upaquete ] && fu=$Q/upaquete.cas
  python3 -I $AQUI/ccastel.py $fu -o $Q/${x%%:*}.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $Q/${x%%:*}.asm -o $Q/f/${x##*:}.BIN || hechos=0
done
( cd $Q/f && $HPQ crea BASE.HPQ --nombre base --version 0.8.31 --descripcion 'El sistema base (de prueba)' ORDENES.BIN='\HISPA\ORDENES.BIN' PAQUETES.BIN='\HISPA\PAQUETES.BIN' \
  && $HPQ registro BASE.HPQ BASE.PQI ) > $Q/hpq.txt 2>&1 || hechos=0
cp $F/paq/FONDOS.HPQ $Q/paq/ && $HPQ catalogo $Q/paq --clave $Q/prueba.key >> $Q/hpq.txt 2>&1 || hechos=0
mkfs.fat -F 32 -s 1 -n HISPA -C $Q/sis.img 65536 > /dev/null && mmd -i $Q/sis.img ::HISPA ::HISPA/PAQUETES \
  && mcopy -i $Q/sis.img $Q/f/ORDENES.BIN $Q/f/PAQUETES.BIN ::HISPA/ && mcopy -i $Q/sis.img $Q/f/BASE.PQI ::HISPA/PAQUETES/ || hechos=0
mkfs.fat -F 16 -n MEMORIA -C $Q/usb.img 16384 > /dev/null && mmd -i $Q/usb.img ::PAQUETES && mcopy -i $Q/usb.img $Q/paq/* ::PAQUETES/ || hechos=0
if [ $hechos = 1 ]; then
  ESCRIBE=1 SATA=$Q/sis.img MEMORIA=64 MODULOS= ARRANQUE=ordenes QEMU_MAS="-device usb-ehci,id=u -drive id=mu,file=$Q/usb.img,format=raw,if=none,snapshot=on -device usb-storage,bus=u.0,drive=mu" \
    $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 2" "paquetes instala fondos" ":pausa 25" "paquetes lista /tipo" ":pausa 2" ":pausa 1" > $Q/inst.sal 2>&1
  S=$Q/inst.sal
  mira "PAQUETES INSTALA fondos (el actualizador de verdad, de la memoria USB con el catálogo firmado): instalado, de tipo multimedia" \
    "^Se va a instalar: fondos 1\.0$" "^  instalado fondos 1\.0$" "^Multimedia:$" "^  fondos  *1\.0 "
  x=0
  for r in 169/BRASA.JPG 1610/CONSOLA.JPG 43/FAMILIA.JPG 54/RESCOLDO.JPG FONDOS.LST LEEME.TXT; do
    rm -f $Q/x.bin; mcopy -n -i $Q/sis.img "::HISPA/FONDOS/$r" $Q/x.bin > /dev/null 2>&1 && cmp -s $Q/x.bin $F/hispa/FONDOS/$r && x=$((x + 1))
  done
  n=$(mdir -/ -b -i $Q/sis.img ::HISPA/FONDOS 2> /dev/null | grep -c '\.JPG$')
  if [ $x = 6 ] && [ "$n" = 24 ] && mdir -b -i $Q/sis.img ::HISPA/PAQUETES 2> /dev/null | grep -qi 'FONDOS.PQI' && fsck.fat -n $Q/sis.img > $Q/fsck.txt 2>&1; then
    ok "y en el disco: los 24 JPEG en \\HISPA\\FONDOS\\{169,1610,43,54}, FONDOS.LST y LEEME.TXT, iguales a los del paquete, su registro (FONDOS.PQI) y el disco sano"
  else ko "lo instalado no es lo del paquete: $x de 6 iguales, $n JPEG; $(mdir -b -i $Q/sis.img ::HISPA/PAQUETES 2>&1 | tr '\n' ' ')"; fi
else ko "no se ha podido preparar la instalación de prueba (PAQUETES.BIN con la clave de prueba, el catálogo o los discos): $(tail -n 3 $Q/hpq.txt | tr '\n' ' ')"; fi

# 6. (F-1) dos cuentas: Ana (entra sola) y Bea, normales, y Carlos, el
# administrador; lo instalado (\HISPA, sin \ORDENES.BIN en la raíz). Una
# foto de cada una en su carpeta (dos JPEG del paquete con otro nombre)
local D=$F/dos U
rm -rf $D; mkdir -p $D/v
python3 -I $AQUI/ccastel.py $M/prueba/utapiz2.cas -o $D/t2.asm -I $AQUI/nucleo32 > /dev/null 2>&1 && nasm -f bin $D/t2.asm -o $D/TAPIZ2.BIN || { ko "TAPIZ2.BIN (la prueba de la 172) no compila"; return; }
mcopy -n -i $F/base.img '::*.BIN' $D/v/ > /dev/null 2>&1
printf '[hispa]\r\nusuario=Ana\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $D/HISPA.INI
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|1|ANA|Ana|\r\nu=2|N|0|0|BEA|Bea|\r\nu=3|A|0|0|CARLOS|Carlos|\r\n' > $D/UANA.TXT
printf 'HISPA-USUARIOS 1\r\nu=1|N|0|0|ANA|Ana|\r\nu=2|N|0|1|BEA|Bea|\r\nu=3|A|0|0|CARLOS|Carlos|\r\n' > $D/UBEA.TXT
U=$D/s.img
mkfs.fat -F 32 -s 1 -n HISPA -C $U 65536 > /dev/null \
  && mmd -i $U ::HISPA ::HISPA/PAQUETES ::DOCUMENT ::USUARIOS ::USUARIOS/ANA ::USUARIOS/ANA/DOCUMENT ::USUARIOS/ANA/ESCRITOR ::USUARIOS/ANA/AJUSTES \
       ::USUARIOS/BEA ::USUARIOS/BEA/DOCUMENT ::USUARIOS/BEA/ESCRITOR ::USUARIOS/BEA/AJUSTES ::USUARIOS/CARLOS ::USUARIOS/CARLOS/DOCUMENT \
  && mcopy -o -i $U $D/v/*.BIN $F/MINIAT.BIN $D/TAPIZ2.BIN $D/HISPA.INI ::HISPA/ \
  && mcopy -i $U $D/UANA.TXT ::HISPA/USUARIOS.TXT && mcopy -s -i $U $F/hispa/FONDOS ::HISPA/ \
  && mcopy -i $U $F/hispa/FONDOS/43/BRASA.JPG ::USUARIOS/ANA/DOCUMENT/MIA.JPG && mcopy -i $U $F/hispa/FONDOS/43/FAMILIA.JPG ::USUARIOS/BEA/DOCUMENT/FOTO.JPG \
  && mcopy -i $U $F/SEMILLA.BIN ::HISPA/NUCLEO.BIN || { ko "no se ha podido hacer el disco de las dos cuentas"; return; }
# 6a. Ana, a 800 x 600: su foto de fondo (MINIAT), y la 172 con la de Bea (y con «..») y con la suya
CAPTURAS=$G ESCRIBE=1 SATA=$U MEMORIA=64 MODULOS= ARRANQUE=escritorio $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 8" ":doble 60 186" ":pausa 4" \
  ":escribe C:\\HISPA\\MINIAT.BIN /TAPIZ C:\\USUARIOS\\ANA\\DOCUMENT\\MIA.JPG" ":tecla ret" ":pausa 12" \
  ":escribe C:\\HISPA\\TAPIZ2.BIN C:\\USUARIOS\\BEA\\DOCUMENT\\FOTO.JPG" ":tecla ret" ":pausa 3" \
  ":escribe C:\\HISPA\\TAPIZ2.BIN C:\\USUARIOS\\ANA\\..\\BEA\\DOCUMENT\\FOTO.JPG" ":tecla ret" ":pausa 3" \
  ":escribe C:\\HISPA\\TAPIZ2.BIN C:\\USUARIOS\\ANA\\DOCUMENT\\MIA.JPG" ":tecla ret" ":pausa 3" ":captura f7" > $D/a.sal 2>&1
tr -d '\r' < $D/a.sal > $D/a.txt
S=$D/a.txt
mira "(F-1) Ana (normal) ha entrado y pone de fondo una foto suya (MINIAT, con su permiso)" "^cuentas: entra Ana (el usuario 1)$" \
  "^miniat: Puesto de fondo: MIA.JPG (1600 x 1200, a 800 x 600)\.$"
mira "(F-1) la 172 con a = 2 y la foto de Bea: «acceso denegado» (no puede leerla), y el núcleo lo apunta" \
  "^permisos: acceso denegado a C:.USUARIOS.BEA.DOCUMENT.FOTO.JPG para el tapiz (el usuario 1)$" "^tapiz2: C:.USUARIOS.BEA.DOCUMENT.FOTO.JPG: no (acceso denegado"
mira "(F-1) y con «..» (C:\\USUARIOS\\ANA\\..\\BEA\\...): igual, denegado (la ruta entera es la de Bea)" \
  "^tapiz2: C:.USUARIOS.ANA.\.\..BEA.DOCUMENT.FOTO.JPG: no (acceso denegado"
mira "(F-1) con la suya, sí" "^tapiz2: C:.USUARIOS.ANA.DOCUMENT.MIA.JPG: apuntado$"
saca $U HISPA/FONDO.ORI $D/ori1
if [ "$(cat $D/ori1 2> /dev/null)" = "$(printf 'C:\\USUARIOS\\ANA\\DOCUMENT\\MIA.JPG\n1')" ]; then ok "(F-1) FONDO.ORI: la foto de Ana y quién la puso (el usuario 1); ni rastro de la de Bea"
else ko "(F-1) FONDO.ORI: «$(cat $D/ori1 2> /dev/null | tr '\n' '|')»"; fi
if ! grep -aq "excepción\|^\*\*\* " $S; then ok "(F-1) ni una excepción ni una queja del núcleo (Ana)"; else ko "el núcleo se ha quejado: $(grep -a 'excepción\|^\*\*\* ' $S | head -2 | tr '\n' ' ')"; fi
# 6b. Bea entra sola, a 1024 x 768 (el fondo de Ana, de 800 x 600): NO se rehace (no se lanza MINIAT)
cp $U $D/b.img; mcopy -o -i $D/b.img $D/UBEA.TXT ::HISPA/USUARIOS.TXT
CAPTURAS=$G ESCRIBE=1 SATA=$D/b.img MEMORIA=64 MODULOS= ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 16" > $D/b.sal 2>&1
tr -d '\r' < $D/b.sal > $D/b.txt
S=$D/b.txt
mira "(F-1) con la sesión de Bea, el origen que puso Ana no se rehace a la medida" "^cuentas: entra Bea (el usuario 2)$" \
  "^escritorio: el tapiz no se rehace a la medida (no es de esta sesión: C:.USUARIOS.ANA.DOCUMENT.MIA.JPG)$"
if ! grep -aq "lanzo .MINIAT.BIN\|^miniat: " $S && saca $D/b.img HISPA/FONDO.HPM $D/hpm2 && [ "$(stat -c %s $D/hpm2)" = $((12 + 800 * 600 * 4)) ]; then
  ok "(F-1) ni se lanza MINIAT ni cambia FONDO.HPM (se queda el de 800 x 600, estirado)"
else ko "(F-1) con la sesión de Bea se ha lanzado MINIAT o ha cambiado el fondo: $(grep -a 'MINIAT\|^miniat: ' $S | head -2 | tr '\n' ' ')"; fi
# 6c. lo mismo, con el origen del paquete (puesto por Ana): se rehace
cp $U $D/c.img; mcopy -o -i $D/c.img $D/UBEA.TXT ::HISPA/USUARIOS.TXT
printf 'C:\\HISPA\\FONDOS\\43\\FAMILIA.JPG\n1' > $D/ORI.PAQ; mcopy -o -i $D/c.img $D/ORI.PAQ ::HISPA/FONDO.ORI
CAPTURAS=$G ESCRIBE=1 SATA=$D/c.img MEMORIA=64 MODULOS= ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 20" > $D/c.sal 2>&1
tr -d '\r' < $D/c.sal > $D/c.txt
S=$D/c.txt
mira "(F-1) con la sesión de Bea y el origen del paquete (\\HISPA\\FONDOS\\, de todos), aunque lo pusiera Ana: sí se rehace" "^cuentas: entra Bea (el usuario 2)$" \
  "^escritorio: el tapiz, otra vez a la medida (1024 x 768)$" "^miniat: Puesto de fondo: FAMILIA.JPG (1600 x 1200, a 1024 x 768)\.$"
# 6d. y Ana, a 1024 x 768, con el suyo: sí (al entrar, con sus permisos)
cp $U $D/d.img
CAPTURAS=$G ESCRIBE=1 SATA=$D/d.img MEMORIA=64 MODULOS= ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 $AQUI/nucleo32/probar.sh $F/SEMILLA.BIN ":pausa 20" > $D/d.sal 2>&1
tr -d '\r' < $D/d.sal > $D/d.txt
S=$D/d.txt
mira "(F-1) con la sesión de Ana y el suyo: se rehace al entrar ella" "^cuentas: entra Ana (el usuario 1)$" \
  "^escritorio: el tapiz, otra vez a la medida (1024 x 768)$" "^miniat: Puesto de fondo: MIA.JPG (1600 x 1200, a 1024 x 768)\.$"
if ! grep -aq "excepción\|^\*\*\* " $D/b.txt $D/c.txt $D/d.txt; then ok "(F-1) ni una excepción ni una queja del núcleo (Bea y Ana, a 1024 x 768)"
else ko "el núcleo se ha quejado: $(grep -a 'excepción\|^\*\*\* ' $D/b.txt $D/c.txt $D/d.txt | head -2 | tr '\n' ' ')"; fi
}
