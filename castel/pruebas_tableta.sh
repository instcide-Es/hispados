# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_tableta.sh - (TABLETA) la parte 65 de pruebas.sh (SOLO=tableta),
# que lee este archivo («.»): la función parte_tableta, con los ayudantes de
# pruebas.sh (ok, ko, mira, miracap, saca) y sus carpetas ($AQUI, $P, $G).
# Se puede correr sola: bash castel/pruebas_tableta.sh (hace lo mismo).
#
# El modo tableta (tableta.cas, tecladop.cas, ventanas.cas: TABLETA) y el
# teclado en pantalla (nucleo32/teclado: TECLADO.BIN, con el corrector de
# la oficina). La pantalla táctil de mentira es la tableta de QEMU
# (usb-tablet, con «tabletausb»: usbhid.cas la lleva como pantalla táctil;
# probar.sh la toca por QMP: :toca, :mantiene, :desliza, :tocatecla...).
#   1. el teclado en el anfitrión (teclado/prueba.c, con ASan): la
#      distribución, las variantes, «año\@ áéí» sin el corrector; «qeu tal
#      estas» -> «Que tal estas» con él; deshacer con la tecla de borrar (y
#      se aprende); las propuestas; el doble espacio; «aÑo» no se toca;
#   2. QEMU, Forma de uso = Tableta (con teclado y ratón PS/2): la pantalla
#      de inicio (los iconos grandes, la barra de arriba y la de abajo);
#      tocar un icono abre el programa a pantalla completa, sin marco;
#      Abiertas (sus tarjetas); su X la cierra; deslizar a los lados pasa de
#      página; los ajustes rápidos; arrastrar el dedo en un programa lo
#      desplaza; «Girar ya»: 90 grados (las capturas, en vertical); «Pasar a
#      escritorio», en caliente;
#   3. QEMU, Automático y sin teclado (sin 8042): (TOUCHPAD-TÁCTIL) al modo
#      tableta solo, sin preguntar; enchufar un teclado USB: al escritorio;
#      quitarlo: tableta otra vez;
#   4. QEMU, el teclado en pantalla sin teclado de verdad: sale al tocar el
#      campo, la ventana sube para que no lo tape; «año\@ áéí» sin el
#      corrector (los acentos manteniendo la tecla); y con él, «qeu tal
#      estas» -> «Que tal estas», con las propuestas; y en el escritorio
#      girado 90 grados (el menú del tapiz: «Girar la pantalla 90 grados»).
#   (TOUCHPAD-TÁCTIL, 05/12/2026) Las de arriba, con «tactildirecto» (tocan
#   los botones donde están); la pantalla táctil va COMO UN TOUCHPAD por
#   omisión, y eso lo prueban:
#   8. el escritorio: la flecha no salta al dedo, toque = clic donde está ella,
#      dos toques = doble clic (el Bloc), toque y medio = arrastrar su ventana;
#      dos dedos (usbmando.py pantalla): el secundario y la rueda;
#   9. la pantalla de entrada sin teclado: el teclado del núcleo, girada 90
#      grados con ella delante («giroprueba») y entrando con «año\@1».
parte_tableta() {
echo "== Hispa-Pentium: el modo tableta y el teclado en pantalla (TABLETA) =="
local X=$P/tableta R=$AQUI/.. N=$AQUI/nucleo32 S K D
rm -rf $X; mkdir -p $X
export MTOOLS_SKIP_CHECK=1
local DIC=$R/programas/comun/DICCIO.DAT
# ---- 1. el teclado, en el anfitrión ----
local OF=$N/oficina/comun O=$X/anf
mkdir -p $O
if python3 -I $OF/haz_letras.py $R/terceros/dejavu $O/letras_dejavu.c && (
  for f in $OF/texto.c $OF/ttf.c $OF/lienzo.c $OF/orto.c $OF/orto_usuario.c $N/teclado/teclado.c $N/teclado/tp_anfitrion.c $N/teclado/prueba.c; do
    gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -I$OF -I$N/teclado -c $f -o $O/$(basename $f .c).o || exit 1
  done
  gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -w -I$OF -I$R/terceros/stb -c $OF/letras.c -o $O/letras.o &&
  gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -w -I$OF -Dmain=anfitrion_main -c $OF/so_anfitrion.c -o $O/so.o &&
  gcc -O1 -w -I$OF -c $O/letras_dejavu.c -o $O/ld.o &&
  gcc -fsanitize=address,undefined $O/*.o -o $O/prueba -lm ) > $X/anf.txt 2>&1; then
  K="env ASAN_OPTIONS=detect_leaks=0 PLUMA_DICCIO=$DIC $O/prueba"
  S=$X/a1.txt; (cd $O && $K c:0 t:a t:enye t:o t:barra t:arroba t:esp m:a v:1 m:e v:1 m:i v:1) > $S 2>&1
  mira "sin el corrector: «año\\@ áéí» (la ñ, la \\ y la @ en la página de las letras; las tildes, manteniendo la tecla)" "^campo: «año\\\\@ áéí»$"
  S=$X/a2.txt; (cd $O && $K t:q t:e t:u t:esp t:t t:a t:l t:esp t:e t:s t:t t:a t:s) > $S 2>&1
  mira "con el corrector: «qeu tal estas» -> «Que tal estas» (la mayúscula al empezar; «qeu», dos letras trocadas: muy seguro)" "^teclado: corrige Qeu -> Que$" "^campo: «Que tal estas»$"
  S=$X/a3.txt; (cd $O && $K t:q t:u) > $S 2>&1
  mira "las propuestas de lo que se escribe: «Qu» -> Que, Qui, Qué" "^propone: Que|Qui|Qué$"
  S=$X/a4.txt; (cd $O && $K t:q t:e t:u t:esp t:borra) > $S 2>&1
  mira "la tecla de borrar justo después la deshace (y la palabra se aprende)" "^teclado: deshecho: Qeu (aprendida" "^campo: «Qeu»$"
  S=$X/a5.txt; (cd $O && $K t:q t:e t:u t:esp p:0) > $S 2>&1
  mira "y «Deshacer: Qeu» en la barra, también (con su espacio)" "^campo: «Qeu »$"
  S=$X/a6.txt; (cd $O && $K t:a t:n t:o t:esp t:esp t:a t:mayus t:enye t:o t:esp) > $S 2>&1
  mira "el doble espacio: punto y espacio (y la frase siguiente, con mayúscula); «aÑo» (mayúscula por dentro) no se toca; «ano» vale" "^campo: «Ano. AÑo »$"
  S=$X/a7.txt; (cd $O && $K t:t t:e t:l t:e t:f t:o t:n t:o t:coma) > $S 2>&1
  mira "solo las tildes: «telefono,» -> «Teléfono,»" "^campo: «Teléfono,»$"
  S=$X/a8.txt; (cd $O && $K t:num t:1 t:2 t:sim t:izq t:abc t:x) > $S 2>&1
  mira "los números y los signos en sus páginas (123, #+=, ABC)" "^campo: «12X»$\|^campo: «12x»$"
  S=$X/a9.txt; (cd $O && $K t:c t:d t:num t:sim t:tab t:tab t:tabatras) > $S 2>&1
  mira "(TAB) en la página de los signos (#+=), Tab y ◀Tab: el tabulador y Mayús+Tab (el completado de la Consola)" "^campo: «[Cc]d⇥⇥⇤»$"
  (cd $O && $K t:q t:u pinta:$G/teclado-letras.ppm m:a pinta:$G/teclado-variantes.ppm) > /dev/null 2>&1
  (cd $O && TECLADO_PANTALLA=800x1280 $K t:num pinta:$G/teclado-vertical.ppm) > /dev/null 2>&1
  if [ -s $G/teclado-letras.ppm ] && [ -s $G/teclado-vertical.ppm ]; then ok "las capturas del teclado: $G/teclado-letras.ppm, teclado-variantes.ppm y teclado-vertical.ppm"; else ko "no hay capturas del teclado"; fi
else
  ko "el teclado no se compila en el anfitrión: $(tail -3 $X/anf.txt)"
fi

# ---- lo de QEMU: el núcleo, los programas y el disco ----
python3 -I $AQUI/ccastel.py $N/semilla.cas -o $X/semilla.asm > /dev/null && nasm ${NASM_TABLETA:-} -f bin $X/semilla.asm -o $X/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
bash $N/teclado/hacer.sh $X/TECLADO.BIN > $X/teclado.txt 2>&1 || { ko "teclado/hacer.sh: $(tail -2 $X/teclado.txt)"; return; }
python3 -I $AQUI/ccastel.py $N/ucampos.cas -o $X/ucampos.asm > /dev/null && nasm -f bin $X/ucampos.asm -o $X/CAMPOS.BIN || { ko "ucampos.cas no compila"; return; }
$N/disco.sh $X/d.img 32 panel > $X/disco.txt 2>&1 || { ko "disco.sh: $(tail -2 $X/disco.txt)"; return; }
mcopy -o -i $X/d.img $X/TECLADO.BIN ::TECLADO.BIN && mcopy -o -i $X/d.img $DIC ::DICCIO.DAT && mcopy -o -i $X/d.img $X/CAMPOS.BIN ::CAMPOS.BIN
printf 'nombre=Prueba del teclado\r\nprograma=\\CAMPOS.BIN\r\ntipo=Herramientas\r\n' > $X/CAMPOS.MNU
mmd -i $X/d.img ::MENU 2> /dev/null; mcopy -o -i $X/d.img $X/CAMPOS.MNU ::MENU/CAMPOS.MNU
local TAB="-device usb-ehci,id=e -device usb-tablet,bus=e.0"

# ---- 2. Tableta, con teclado ----
cp $X/d.img $X/t.img
printf 'forma_de_uso=1\r\n' > $X/P.INI; mcopy -o -i $X/t.img $X/P.INI ::PANEL.INI
CAPTURAS=$G ESCRIBE=1 DISCO=$X/t.img MODULOS= MEMORIA=128 ARRANQUE="escritorio tabletausb tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 9" ":captura tab-inicio" ":tocaicono Bloc de notas" ":pausa 3" ":captura tab-bloc" \
  ":tocaen tableta: abajo Abiertas" ":pausa 2" ":captura tab-abiertas" ":tocaen tableta: cerrar NOTAS.TXT - Bloc de notas" ":pausa 3" ":captura tab-cerrada" ":tocaen tableta: abajo Inicio" ":pausa 1" \
  ":desliza 600 300 150 300" ":pausa 2" ":captura tab-pagina2" ":desliza 150 300 600 300" ":pausa 2" \
  ":tocaicono Prueba del teclado" ":pausa 3" ":desliza 400 280 400 80" ":pausa 2" ":captura tab-campos" \
  ":toca 400 20" ":pausa 2" ":captura tab-ajustes" ":tocaen tableta: ajuste Girar ya" ":pausa 4" ":captura tab-girada" \
  ":giro 90" ":toca 300 20" ":pausa 2" ":captura tab-girada-ajustes" ":tocaen tableta: ajuste Al escritorio" ":pausa 4" ":captura tab-escritorio" > $X/t.sal 2>&1
tr -d '\r' < $X/t.sal > $X/t.txt
S=$X/t.txt
mira "la tableta de QEMU, como pantalla táctil (tabletausb)" "^usb: pantalla táctil (aparato"
mira "Forma de uso = Tableta: en marcha al arrancar, con las barras y los iconos grandes (a 800 x 600: la unidad de 66 puntos, unos 15 mm)" \
  "escritorio: la forma de uso: Tableta" "^tableta: en marcha (800 x 600, letra 0)$" "^tableta: barra de arriba 44, de abajo 78, iconos de 66, la unidad 66$" \
  "^tableta: icono Bloc de notas en (" "^tableta: icono Prueba del teclado en ("
mira "(LETRAS-FUERA) las letras suavizadas no van en el núcleo: se leen de LETRAS.HLS (en la raíz del disco) al entrar en el modo tableta" \
  "^tableta: las letras, de LETRAS.HLS ([0-9]* octetos)$"
mira "(LETRAS-ANILLO3) los programas tampoco las llevan dentro: la Prueba del teclado (controles.cas) ve las del núcleo, de solo lectura (la llamada 264)" \
  "^letras: LETRAS.HLS, a la vista de la tarea [0-9]* (solo leer, [0-9]* páginas)$"
miracap "la pantalla de inicio: «Accesorios», los iconos con su nombre, «Inicio» arriba y Atrás, Inicio y Abiertas abajo" tab-inicio \
  negrita2 0 44 300 100 "Accesorios" texto15 100 150 600 230 "Consola" negrita15 0 0 300 44 "Inicio" negrita15 0 520 800 600 "Abiertas"
mira "tocar el icono: el Bloc de notas, a pantalla completa (entre las dos barras)" "^tableta: abro Bloc de notas$" "^escritorio: lanzo .BLOC.BIN"
miracap "el Bloc, sin marco ni botones: su barra de menús arriba del todo, debajo de la barra de estado (con su nombre)" tab-bloc texto 0 44 200 70 "Archivo"
mira "Abiertas: sus tarjetas; la X cierra el programa" "^tableta: abiertas (1)$" "^tableta: cierro "
miracap "Abiertas: «Abiertas», «Cerrar todas» y la tarjeta del Bloc (con su miniatura)" tab-abiertas negrita2 0 44 300 100 "Abiertas" negrita15 500 44 800 100 "Cerrar todas"
mira "deslizar a los lados: la página siguiente, y la de antes" "^tableta: página 2 de [0-9]* (" "^tableta: página 1 de [0-9]* (Accesorios)$"
mira "arrastrar el dedo en un programa a pantalla completa: lo desplaza (la rueda)" "^campos: rueda " "^tableta: el dedo ha desplazado [0-9]* pasos"
mira "la barra de arriba: los ajustes rápidos; «Girar ya»: la pantalla, 90 grados (y el modo tableta, a la medida: 600 x 800)" \
  "^tableta: los ajustes rápidos$" "^escritorio: la pantalla, girada 90 grados (600 x 800)$" "^tableta: a la medida (600 x 800, letra 0)$"
mira "girada: «Pasar a escritorio» (en caliente): vuelve el escritorio, con la forma de uso a Escritorio" "^tableta: fuera (el escritorio)$" "^escritorio: modo escritorio$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
if saca $X/t.img PANEL.INI $X/p2.ini && grep -q "^forma_de_uso=0" $X/p2.ini; then ok "PANEL.INI: forma_de_uso=0 (se guarda la elección)"; else ko "PANEL.INI no dice forma_de_uso=0: $(cat $X/p2.ini 2> /dev/null | head -c 300)"; fi

# ---- 2 bis. (LETRAS-FUERA) sin LETRAS.HLS, y con uno estropeado o hecho para engañar al
# núcleo: el modo tableta va con la letra del sistema, se dice por qué (y el escritorio
# lo avisa) y no se cae nada ----
local L
for L in falta suma puntos; do
  cp $X/d.img $X/l.img
  printf 'forma_de_uso=1\r\n' > $X/P.INI; mcopy -o -i $X/l.img $X/P.INI ::PANEL.INI
  mdel -i $X/l.img ::LETRAS.HLS
  if [ $L != falta ]; then
    # suma: un octeto cambiado; puntos: los puntos de la «A» de la cara 0, muy lejos (con su suma bien hecha)
    python3 -I - $N $X/LETRAS-$L.HLS $L <<'PY'
import struct, sys
sys.path.insert(0, sys.argv[1])
import hazletrashls as h
d = bytearray(h.hace())
if sys.argv[3] == 'suma':
    d[len(d) // 2] ^= 0x55
else:
    t = struct.unpack('<I', d[16:20])[0]
    d[t + (ord('A') - 32) * 8 + 6:t + (ord('A') - 32) * 8 + 8] = b'\xff\xff'
    d[12:16] = struct.pack('<I', h.suma(bytes(d[16:])))
open(sys.argv[2], 'wb').write(d)
PY
    mcopy -o -i $X/l.img $X/LETRAS-$L.HLS ::LETRAS.HLS
  fi
  CAPTURAS=$G ESCRIBE=1 DISCO=$X/l.img MODULOS= MEMORIA=128 ARRANQUE="escritorio tabletausb tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
    ":pausa 9" ":captura tab-letras-$L" ":tocaicono Prueba del teclado" ":pausa 3" ":desliza 400 280 400 80" ":pausa 2" ":captura tab-letras-$L-campos" > $X/l-$L.sal 2>&1
  tr -d '\r' < $X/l-$L.sal > $X/l-$L.txt
  S=$X/l-$L.txt
  case $L in
    falta) mira "(LETRAS-FUERA) sin LETRAS.HLS: el modo tableta, con la letra del sistema; el escritorio lo avisa" \
             "^tableta: sin las letras de LETRAS.HLS (no está): la letra del sistema$" "^tableta: en marcha (800 x 600, letra 0)$" \
             "^escritorio: aviso: Faltan las letras del modo tableta (LETRAS.HLS)" ;;
    suma) mira "(LETRAS-FUERA) LETRAS.HLS estropeado (un octeto cambiado): no se usa (su suma no cuadra)" \
             "^tableta: sin las letras de LETRAS.HLS (su suma no cuadra: está estropeado): la letra del sistema$" "^tableta: en marcha (800 x 600, letra 0)$" ;;
    puntos) mira "(LETRAS-FUERA) LETRAS.HLS hecho para engañar (la suma bien, pero los puntos de una letra fuera de los suyos): el núcleo lo mira entero y no lo usa" \
             "^tableta: sin las letras de LETRAS.HLS (los puntos de una letra se salen de los suyos): la letra del sistema$" "^tableta: en marcha (800 x 600, letra 0)$" ;;
  esac
  # (LETRAS-ANILLO3) y un programa con letra grande (la Prueba del teclado, controles.cas):
  # el núcleo no le deja ver las de LETRAS.HLS; sigue con la letra del sistema, a su escala
  mira "(LETRAS-ANILLO3, $L) la Prueba del teclado, sin las letras de LETRAS.HLS: con la letra del sistema, y funciona (el dedo la desplaza)" \
    "^letras: la tarea [0-9]*, sin LETRAS.HLS (.*): la letra del sistema$" "^tableta: abro Prueba del teclado$" "^campos: rueda "
  if grep -q "^letras: LETRAS.HLS, a la vista" $S; then ko "($L) el núcleo ha dejado ver unas letras que no valen"; fi
  if ! grep -q "excepción\|\*\*\*" $S; then ok "(LETRAS-FUERA, $L) sin una excepción del núcleo"; else ko "($L) hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
done
miracap "(LETRAS-FUERA) sin LETRAS.HLS, la pantalla de inicio sale con la letra del sistema («Accesorios» arriba)" tab-letras-falta texto 0 44 300 100 "Accesorios"

# ---- 3. Automático, sin teclado (sin 8042): (TOUCHPAD-TÁCTIL, 05/12/2026) al modo tableta SOLO,
# sin preguntar (Carlos: «mejor que no pregunte cuando no detecte el teclado, que simplemente
# cambie a modo tableta»); con el teclado USB (la base), el escritorio; sin él, tableta otra vez ----
cp $X/d.img $X/u.img
CAPTURAS=$G ESCRIBE=1 DISCO=$X/u.img MODULOS= MEMORIA=128 MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb registro tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 11" ":captura tab-sola" ":hasta 10 1 tableta: en marcha" \
  ":toca 400 20" ":pausa 2" ":tocaen tableta: ajuste Girar ya" ":pausa 4" ":captura tab-antes-de-la-base" \
  ":monitor device_add usb-kbd,bus=e.0,id=tk" ":pausa 7" ":captura tab-con-teclado" ":monitor device_del tk" ":pausa 7" \
  ":captura tab-sin-teclado2" > $X/u.sal 2>&1
tr -d '\r' < $X/u.sal > $X/u.txt
S=$X/u.txt
mira "Automático sin teclado: al modo tableta solo, sin preguntar" "escritorio: la forma de uso: Automático (teclado: no)" "^escritorio: no hay teclado: al modo tableta (solo, sin preguntar)$" "^tableta: en marcha (800 x 600"
if ! grep -q "¿Pasar a modo tableta?" $S; then ok "(TOUCHPAD-TÁCTIL) ni rastro de «¿Pasar a modo tableta?»"; else ko "sale la pregunta: $(grep -m1 'Pasar a modo tableta' $S)"; fi
miracap "la pantalla de inicio del modo tableta, sin pregunta delante" tab-sola negrita2 0 44 300 100 "Accesorios" negrita15 0 520 800 600 "Abiertas"
mira "girada 90 grados en tableta, se enchufa un teclado USB (la base): estable 2 s, «base acoplada» (y a ARRANQUE.TXT), la pantalla vuelve a 0 grados (800 x 600) y el escritorio otra vez (en caliente)" \
  "escritorio: la pantalla, girada 90 grados (600 x 800)" "escritorio: base acoplada (hay teclado)" "escritorio: la pantalla, girada 0 grados (800 x 600)" "escritorio: teclado de verdad: sí" "tableta: fuera (el escritorio)"
miracap "con la base: el escritorio derecho, con la barra de tareas abajo («Inicio», abajo a la izquierda) y a 800 x 600" tab-con-teclado negrita 20 570 60 595 "Inicio"
if saca $X/u.img ARRANQUE.TXT $X/arr.txt && grep -q "base acoplada" $X/arr.txt && grep -q "base quitada" $X/arr.txt; then ok "ARRANQUE.TXT dice «base acoplada» y «base quitada»"; else ko "ARRANQUE.TXT no dice lo de la base: $(grep -a 'base' $X/arr.txt 2> /dev/null | head -3)"; fi
mira "quitarlo: «base quitada» y otra vez al modo tableta, solo" "escritorio: base quitada (no hay teclado)" "escritorio: teclado de verdad: no"
if [ "$(grep -c '^escritorio: no hay teclado: al modo tableta (solo, sin preguntar)$' $S)" = 2 ] && [ "$(grep -c '^tableta: en marcha' $S)" = 2 ]; then ok "(al modo tableta dos veces: al arrancar y al quitar el teclado)"; else ko "al modo tableta: $(grep -c 'no hay teclado: al modo tableta' $S) veces"; fi
miracap "sin el teclado otra vez: la pantalla de inicio del modo tableta" tab-sin-teclado2 negrita15 0 520 800 600 "Abiertas"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 4. el teclado en pantalla, sin teclado de verdad ----
cp $X/d.img $X/k.img
printf 'forma_de_uso=1\r\nteclado_corrector=0\r\n' > $X/P.INI; mcopy -o -i $X/k.img $X/P.INI ::PANEL.INI
CAPTURAS=$G ESCRIBE=1 DISCO=$X/k.img MODULOS= MEMORIA=128 MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 10" ":tocaicono Prueba del teclado" ":pausa 4" ":captura tab-teclado" \
  ":escribetec año\\@ " ":mantienetecla a" ":pausa 1" ":captura tab-variantes" ":tocavar 1" ":mantienetecla e" ":tocavar 1" ":mantienetecla i" ":tocavar 1" ":pausa 1" ":captura tab-escrito" > $X/k.sal 2>&1
tr -d '\r' < $X/k.sal > $X/k.txt
S=$X/k.txt
mira "el teclado en pantalla, en marcha (sin el corrector: Configuración > Forma de uso)" "^escritorio: el teclado en pantalla (TECLADO.BIN" "teclado: en marcha"
mira "el campo de abajo tiene el foco: el teclado sale solo, abajo (encima de la barra de abajo)" "^tableta: campo de texto en (" "teclado: a la vista" "teclado: tecla enye "
mira "«año\\@ áéí», tecla a tecla (las tildes, manteniendo la a, la e y la i)" "^campos: «año\\\\@ áéí»$"
miracap "la ventana sube: el campo de abajo, a la vista encima del teclado; y el teclado, con la ñ" tab-escrito negrita15 0 0 800 340 "Abajo (escriba aquí)"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# con el corrector
cp $X/d.img $X/c.img
printf 'forma_de_uso=1\r\n' > $X/P.INI; mcopy -o -i $X/c.img $X/P.INI ::PANEL.INI
CAPTURAS=$G ESCRIBE=1 DISCO=$X/c.img MODULOS= MEMORIA=128 MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 10" ":tocaicono Prueba del teclado" ":pausa 4" ":escribetec qeu tal esta" ":pausa 1" ":captura tab-propuestas" ":escribetec s" ":pausa 1" > $X/c.sal 2>&1
tr -d '\r' < $X/c.sal > $X/c.txt
S=$X/c.txt
mira "con el corrector: el diccionario de Pluma; «qeu tal estas» -> «Que tal estas»; y las propuestas («esta»: estas...)" "teclado: diccionario " "teclado: corrige Qeu -> Que" "teclado: propone: .*estas" "^campos: «Que tal estas»$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# ---- 5. (TABLETA-2) Pluma, con un teclado de verdad (el 8042, como la base puesta): tocar
# con el dedo donde se escribe saca el teclado en pantalla; el botón «Teclado»; los ajustes
# rápidos se cierran tocando fuera, tocando otra vez la barra y deslizando hacia arriba
bash $N/oficina/pluma/hacer.sh $X/PLUMA.BIN > $X/pluma.txt 2>&1 || ko "pluma/hacer.sh: $(tail -2 $X/pluma.txt)"
cp $X/d.img $X/p.img
mcopy -o -i $X/p.img $X/PLUMA.BIN ::PLUMA.BIN
printf 'nombre=Pluma 2\r\nprograma=\\PLUMA.BIN\r\ntipo=Oficina\r\n' > $X/PLUMA.MNU; mcopy -o -i $X/p.img $X/PLUMA.MNU ::MENU/PLUMA.MNU
printf 'forma_de_uso=1\r\n' > $X/P.INI; mcopy -o -i $X/p.img $X/P.INI ::PANEL.INI
CAPTURAS=$G ESCRIBE=1 DISCO=$X/p.img MODULOS= MEMORIA=256 ARRANQUE="escritorio tabletausb tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 10" ":desliza 600 300 150 300" ":pausa 2" ":tocaicono Pluma 2" ":pausa 8" ":toca 400 300" ":pausa 3" ":escribetec hola " ":pausa 2" ":captura tab-pluma" \
  ":tocaen tableta: abajo Teclado" ":pausa 2" ":captura tab-pluma-sin" ":tocaen tableta: abajo Teclado" ":pausa 2" ":captura tab-pluma-con" \
  ":toca 400 20" ":pausa 2" ":toca 400 480" ":pausa 2" ":toca 400 20" ":pausa 2" ":toca 410 22" ":pausa 2" ":toca 400 20" ":pausa 2" ":desliza 400 300 400 80" ":pausa 2" ":captura tab-sin-ajustes" > $X/p.sal 2>&1
tr -d '\r' < $X/p.sal > $X/p.txt
S=$X/p.txt
mira "Pluma (su área de escribir no es un campo de controles.cas): tocar con el dedo donde está la «I» de escribir es un campo; el teclado en pantalla sale aunque haya un teclado de verdad (modo tableta, con el dedo)" \
  "tableta: abro Pluma 2" "tableta: campo de texto (se ha tocado donde está la I de escribir)" "teclado: a la vista"
mira "el botón «Teclado» de la barra de abajo: lo quita y lo vuelve a sacar" "tableta: Teclado: quitarlo" "teclado: escondido" "tableta: Teclado: sacarlo"
mira "los ajustes rápidos se cierran tocando fuera, tocando otra vez la barra de arriba y deslizando hacia arriba" \
  "tableta: los ajustes rápidos, recogidos (deslizando hacia arriba)"
if [ "$(grep -c 'los ajustes rápidos, cerrados (se ha tocado fuera)' $S)" = 2 ]; then ok "(dos veces cerrados tocando fuera: abajo y en la barra de arriba)"; else ko "cerrados tocando fuera: $(grep -c 'cerrados (se ha tocado fuera)' $S) veces"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 6. (TABLETA-2) la base como en la Acer: un concentrador USB en el xHCI con el teclado
# detrás; se quita y se vuelve a poner (en caliente): se ve las dos veces
cp $X/d.img $X/x.img
ESCRIBE=1 DISCO=$X/x.img MODULOS= MEMORIA=128 MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb registro" QEMU_MAS="$TAB -device usb-mouse,bus=e.0 -device qemu-xhci,id=x" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 12" ":monitor device_add usb-hub,bus=x.0,port=1,id=base" ":monitor device_add usb-kbd,bus=x.0,port=1.1,id=bk" ":pausa 7" ":monitor device_del base" ":pausa 7" \
  ":monitor device_add usb-hub,bus=x.0,port=1,id=base2" ":monitor device_add usb-kbd,bus=x.0,port=1.1,id=bk2" ":pausa 7" ":hasta 20 1 usb: a los 30 s" > $X/x.sal 2>&1
tr -d '\r' < $X/x.sal > $X/x.txt
S=$X/x.txt
mira "la base (un concentrador en el xHCI con el teclado): puesta, quitada y puesta otra vez, se ve cada vez" \
  "usb: se enchufa el aparato [0-9]*, 0409:55AA, .*(xHCI): concentrador" "en el puerto 1 del concentrador [0-9]*; teclado" "base quitada (no hay teclado)"
if [ "$(grep -c 'base acoplada (hay teclado)' $S)" = 2 ]; then ok "(«base acoplada» las dos veces)"; else ko "«base acoplada»: $(grep -c 'base acoplada' $S) veces"; fi
mira "(TABLETA-3) quitar la base no deja fallos de las tuberías de su teclado (a los 30 s: 0 fallos)" "usb: a los 30 s: [0-9]* informes de teclados y ratones, 0 fallos de sus tuberías"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 7. (TABLETA-4) el touchpad de precisión de la base (06CB:2968): uno de mentira por
# usb-redir (tests/tools/usbmando.py ptp, con el descriptor del de verdad); el modo de entrada a 3, un dedo que va a la
# derecha (la flecha se mueve) y un toque con dos dedos (el botón secundario: el menú del tapiz)
local RP=""
# (los dedos como los da el de verdad: 03 TT XXXX YYYY SSSS NN BB)
for i in 0 1 2 3 4 5 6 7 8; do x=$((300 + i * 60)); RP="$RP rep 0303$(printf '%02x%02x2c01%02x0001' $((x & 255)) $((x >> 8)) $i)00"; done
cp $X/d.img $X/t7.img
rm -f $X/redir7
# shellcheck disable=SC2086
USBMANDO_VE=$X/vivo7 USBMANDO_LOG=$X/ptp.log python3 -I $R/tests/tools/usbmando.py $X/redir7 ptp espera "touchpad de precisi" wait 4 $RP rep 03002c022c0110000000 wait 1 \
  rep 0303580258022000020000 wait 0.06 rep 0300580258022100000000 wait 3 > $X/ptp.mlog 2>&1 &
sleep 0.5
SERIE_VIVA=$X/vivo7 CAPTURAS=$G DISCO=$X/t7.img MODULOS= MEMORIA=128 ARRANQUE="escritorio registro" \
  QEMU_MAS="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$X/redir7,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 22" ":captura tab-touchpad" ":hasta 20 1 usb: a los 30 s" > $X/p7.sal 2>&1
wait
tr -d '\r' < $X/p7.sal > $X/p7.txt
S=$X/p7.txt
mira "el touchpad de precisión USB (06CB:2968): el protocolo de informes y el modo de entrada a 3 (los dedos)" \
  "usb: touchpad de precisión (aparato [0-9]*, 06CB:2968): X hasta 1051, Y hasta 571; el modo de entrada (informe 4) a 3" "la característica 8 dice 5 dedos como mucho"
if grep -q "control 21 0b 0001 0001" $X/ptp.log 2> /dev/null && grep -q "control a1 01 0308" $X/ptp.log && grep -q "control 21 09 0304 0001 2" $X/ptp.log; then ok "(lo que le llega, como de Windows: SET_PROTOCOL 1, GET_REPORT de la característica 8 y el SET_REPORT del modo de entrada, en la 4, a 3)"; else ko "lo que le llega al touchpad: $(grep -m4 'control 21' $X/ptp.log 2> /dev/null | tr '\n' ' ')"; fi
mira "los informes de los dedos, contados (y cuántos en un segundo)" "el touchpad de precisión: 12 informes de los dedos (hasta [0-9]* en un segundo) y 0 de ratón"
miracap "un dedo a la derecha mueve la flecha; dos dedos, el botón secundario: el menú del tapiz, más a la derecha que el centro" tab-touchpad texto 450 300 800 330 "Configuración"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 8. (TOUCHPAD-TÁCTIL, 05/12/2026) la pantalla táctil COMO UN TOUCHPAD (lo de fábrica), en
# el escritorio: la flecha no salta al dedo; un toque es clic donde está ella; dos toques, doble
# clic (abre el Bloc); toque y medio agarra y arrastra (la ventana del Bloc, por su título) ----
cp $X/d.img $X/tp.img
CAPTURAS=$G ESCRIBE=1 DISCO=$X/tp.img MODULOS= MEMORIA=128 ARRANQUE="escritorio tabletausb" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 9" ":dedo esquina" ":dedo mueve 60 60" ":dedo toque" ":pausa 1" ":captura tp-toque" \
  ":dedo mueve 3 48" ":dedo doble" ":pausa 4" ":captura tp-bloc" \
  ":dedo mueve 287 -33" ":dedo medio 150 100" ":pausa 2" ":captura tp-arrastrada" > $X/tp.sal 2>&1
tr -d '\r' < $X/tp.sal > $X/tp.txt
S=$X/tp.txt
mira "como touchpad: el toque (el dedo en el centro de la pantalla) es un clic donde está la flecha (60, 60), no donde el dedo" "^táctil (como touchpad): clic en (60, 60)$"
miracap "y el clic ha elegido «Mi equipo» (el icono de arriba: su nombre, resaltado), con la flecha a la vista en (60, 60)" tp-toque texto 20 50 40 60 "Mi" rgb 30 62 367CD7 16 rgb 60 60 10233F 16
mira "dos toques: doble clic donde está la flecha (63, 108): el Bloc de notas se abre" "^táctil (como touchpad): doble clic en (63, 108)$" "^escritorio: lanzo .BLOC.BIN"
miracap "el Bloc, abierto" tp-bloc negrita 100 60 400 90 "NOTAS.TXT - Bloc de notas"
mira "toque y medio en su título (350, 75): agarra; el dedo lo lleva 150 a la derecha y 100 abajo; al levantarlo, suelta en (500, 175)" \
  "^táctil (como touchpad): toque y medio: agarra en (350, 75)$" "^táctil (como touchpad): suelta (arrastrado) en (500, 175)$"
miracap "y la ventana del Bloc se ha movido con él (su título, 150 a la derecha y 100 abajo)" tp-arrastrada negrita 250 160 560 190 "NOTAS.TXT - Bloc de notas" notexto 100 60 400 90 "NOTAS.TXT"
if ! grep -q "^i2c-hid\|^táctil (como touchpad): botón secundario" $S; then ok "(ni un secundario de más)"; else ko "secundarios de más: $(grep -m2 'secundario' $S)"; fi
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# dos dedos: una pantalla táctil USB de dos dedos de mentira (usbmando.py pantalla, por usb-redir):
# tocar con dos, el botón secundario donde está la flecha (el menú del tapiz); moverlos, la rueda
cp $X/d.img $X/t2d.img
rm -f $X/redir8
USBMANDO_VE=$X/vivo8 USBMANDO_LOG=$X/pan.log python3 -I $R/tests/tools/usbmando.py $X/redir8 pantalla espera "pantalla t" wait 6 \
  dedos 2048 2048 2 0.06 dedos 2048 2048 2 0.06 dedos 2048 2048 0 2 \
  dedos 1000 1000 2 0.03 dedos 1000 1100 2 0.03 dedos 1000 1200 2 0.03 dedos 1000 1300 2 0.03 dedos 1000 1400 2 0.03 dedos 1000 1400 0 2 > $X/pan.mlog 2>&1 &
sleep 0.5
SERIE_VIVA=$X/vivo8 CAPTURAS=$G DISCO=$X/t2d.img MODULOS= MEMORIA=128 ARRANQUE="escritorio registro" \
  QEMU_MAS="-device qemu-xhci,id=xhci -chardev socket,id=rd,path=$X/redir8,server=on,wait=off -device usb-redir,chardev=rd,bus=xhci.0" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 12" ":hasta 20 1 táctil (como touchpad): botón secundario" ":pausa 1" ":captura tp-dos" ":hasta 15 1 dos dedos: la rueda" > $X/t2d.sal 2>&1
wait
tr -d '\r' < $X/t2d.sal > $X/t2d.txt
S=$X/t2d.txt
mira "una pantalla táctil USB de dos dedos (de mentira): tocar con dos dedos es el botón secundario donde está la flecha (el centro, 400, 300)" \
  "^usb: pantalla táctil (aparato" "^táctil (como touchpad): botón secundario en (400, 300)$"
miracap "y sale el menú del tapiz en la flecha" tp-dos texto 400 300 640 420 "Cambiar el tapiz"
mira "mover dos dedos: la rueda (el contenido sigue a los dedos)" "^táctil (como touchpad): dos dedos: la rueda, [1-9][0-9]* pasos en total$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi

# ---- 9. (TOUCHPAD-TÁCTIL) la pantalla de entrada SIN teclado (la Acer sin su base): el teclado en
# pantalla del núcleo, abajo; la pantalla se gira 90 grados con ella delante («giroprueba», como el
# acelerómetro) y la tapa entera; se escribe «año\@1» (la ñ, la \ y la @) y se entra ----
local HC=$N/hispac lin
{ echo '#include <stdint.h>'; echo 'typedef uint32_t u32; typedef uint16_t u16; typedef uint8_t u8;'
  sed -n '/^static const u16 alta437/,/^};/p' $HC/hispa.c; sed -n '/^int h_utf8_de_437/,/^}/p' $HC/hispa.c; } > $X/utf437.c
mkdir -p $X/v
if gcc -O2 -DARGON2_LINUX -I$HC -I$R/terceros/monocypher $HC/argon2_prueba.c $HC/argon2.c $R/terceros/monocypher/monocypher.c $X/utf437.c -o $X/argon2_prueba > $X/gcc.txt 2>&1 \
   && lin=$($X/argon2_prueba --resume "$(printf 'a\244o\\@1')" 0123456789abcdef0123456789abcdef 12288 3) \
   && $N/disco.sh $X/vivo.img 32 panel red ssh > $X/disco9.txt 2>&1 && mcopy -n -i $X/vivo.img '::*.BIN' $X/v/ > /dev/null 2>&1; then
  printf 'HISPA-USUARIOS 1\r\nu=1|A|0|0|ANA|Ana|%s\r\nu=2|N|3|0|BIBLIOTE|Biblioteca|\r\n' "$lin" > $X/USUARIOS.TXT
  printf '[hispa]\r\nusuario=Ana\r\nequipo=PRUEBA\r\nteclado=es\r\n' > $X/HISPA.INI
  printf 'teclado_corrector=0\r\n' > $X/PANEL9.INI
  rm -f $X/ins.img
  mkfs.fat -F 32 -s 1 -n HISPA -C $X/ins.img 65536 > /dev/null
  mmd -i $X/ins.img ::HISPA ::HISPA/PAQUETES ::DOCUMENT ::USUARIOS ::USUARIOS/ANA ::USUARIOS/ANA/DOCUMENT ::USUARIOS/ANA/ESCRITOR ::USUARIOS/ANA/AJUSTES ::USUARIOS/BIBLIOTE ::USUARIOS/BIBLIOTE/DOCUMENT ::USUARIOS/BIBLIOTE/ESCRITOR ::USUARIOS/BIBLIOTE/AJUSTES
  mcopy -i $X/ins.img $X/v/ORDENES.BIN $X/v/ARGON2.BIN $X/v/CONSOLA.BIN $X/v/EQUIPO.BIN $X/v/BLOC.BIN $X/v/PANEL.BIN $X/TECLADO.BIN $X/HISPA.INI $X/USUARIOS.TXT ::HISPA/
  mcopy -i $X/ins.img $X/PANEL9.INI ::HISPA/PANEL.INI && mcopy -i $X/ins.img $X/SEMILLA.BIN ::HISPA/NUCLEO.BIN
  # (LETRAS-FUERA) las letras del modo tableta, donde las deja INSTALAR: \HISPA\LETRAS.HLS
  python3 -I $N/hazletrashls.py $X/LETRAS.HLS && mcopy -i $X/ins.img $X/LETRAS.HLS ::HISPA/LETRAS.HLS
  # (sin girar: la entrada y su teclado, apaisados)
  cp $X/ins.img $X/ins0.img
  CAPTURAS=$G SATA=$X/ins0.img MEMORIA=128 MODULOS= MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
    ":hasta 60 1 entrada: a la medida de la pantalla (800 x 600)" ":pausa 3" ":captura en-0" > $X/en0.sal 2>&1
  CAPTURAS=$G ESCRIBE=1 SATA=$X/ins.img MEMORIA=128 MODULOS= MAQUINA=pc,i8042=off ARRANQUE="escritorio tabletausb giroprueba=90:6" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
    ":hasta 60 1 entrada: a la medida de la pantalla (600 x 800)" ":pausa 2" ":captura en-girada" ":giro 90" ":tocaclave año\\@{123}1" ":captura en-escrita" ":tocaclave {intro}" ":pausa 10" ":captura en-dentro" > $X/en.sal 2>&1
  tr -d '\r' < $X/en.sal > $X/en.txt
  S=$X/en.txt
  mira "sin teclado de verdad: la pantalla de entrada saca abajo el teclado del núcleo (y al modo tableta, sin preguntar)" \
    "^entrada: a la medida de la pantalla (800 x 600), con el teclado en pantalla del núcleo$" "^escritorio: no hay teclado: al modo tableta (solo, sin preguntar)$"
  mira "(LETRAS-FUERA) en lo instalado, las letras del modo tableta se leen de \\HISPA\\LETRAS.HLS" "^tableta: las letras, de LETRAS.HLS ([0-9]* octetos)$"
  miracap "la entrada con su teclado: la ñ, la @ y la \\, Reiniciar y Apagar arriba" en-0 negrita 700 440 800 480 "ñ" negrita 130 550 190 590 "@" negrita 650 0 800 60 "Apagar"
  mira "la pantalla, girada 90 grados con la entrada delante: la entrada, a la medida nueva (600 x 800), entera" \
    "^escritorio: la pantalla, girada 90 grados (600 x 800)$" "^entrada: a la medida de la pantalla (600 x 800), con el teclado en pantalla del núcleo$"
  for c in en-girada en-escrita; do [ -f $G/$c.ppm ] && convert $G/$c.ppm -rotate -90 $G/$c-de-pie.ppm 2> /dev/null; done
  miracap "girada (de pie): ni rastro del escritorio; la entrada y su teclado tapan toda la pantalla (abajo, la barra del espacio; arriba, Apagar)" en-girada-de-pie \
    negrita 450 0 600 60 "Apagar" negrita 150 700 450 800 "espacio" notexto 0 0 600 800 "Inicio"
  mira "con el dedo en el teclado del núcleo, «año\\@1» (la ñ, la \\ y la @; el 1, en «123») e Intro: Ana entra" "^escritorio: sesión abierta$"
  if ! grep -q "contraseña que no vale" $S; then ok "(a la primera: la contraseña escrita con el teclado del núcleo es la buena)"; else ko "la contraseña no ha valido"; fi
  if ! grep -a -F "año\\@1" $X/en.sal | grep -a -v -q "tocaclave"; then ok "(la contraseña no sale por el puerto serie)"; else ko "la contraseña sale por el puerto serie"; fi
  if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
else
  ko "no se ha podido hacer el disco instalado con Ana: $(tail -2 $X/gcc.txt) $(tail -2 $X/disco9.txt)"
fi

# el escritorio girado 90 grados (el menú del tapiz), con la pantalla táctil y sin
# acelerómetro ((0.8.16) en un PC de mesa, sin pantalla táctil, el menú del tapiz es el
# de siempre, sin «Girar la pantalla 90 grados»: mantener el dedo es el botón secundario)
cp $X/d.img $X/g.img
CAPTURAS=$G DISCO=$X/g.img MODULOS= MEMORIA=128 ARRANQUE="escritorio tabletausb tactildirecto" QEMU_MAS="$TAB" $N/probar.sh $X/SEMILLA.BIN \
  ":pausa 8" ":mantiene 400 300 1.2" ":pausa 1" ":captura tab-menu-tapiz" ":toca 430 457" ":pausa 4" ":captura esc-girada" > $X/g.sal 2>&1
tr -d '\r' < $X/g.sal > $X/g.txt
S=$X/g.txt
mira "el escritorio, girado 90 grados desde el menú del tapiz (sin acelerómetro)" "^escritorio: la pantalla, girada 90 grados (600 x 800)$"
if ! grep -q "excepción\|\*\*\*" $S; then ok "sin una excepción del núcleo"; else ko "hay excepciones: $(grep -m2 'excepción\|\*\*\*' $S)"; fi
# las capturas, para mirarlas (las giradas, de pie)
for c in tab-girada tab-girada-ajustes esc-girada; do
  [ -f $G/$c.ppm ] && command -v convert > /dev/null && convert $G/$c.ppm -rotate -90 $G/$c-de-pie.png 2> /dev/null
done
echo "  (las capturas: $G/tab-*.ppm y esc-girada.ppm; las giradas, de pie, en *-de-pie.png)"
}

# sola: bash castel/pruebas_tableta.sh
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
  set -u
  AQUI=$(dirname "$(readlink -f "$0")")
  P=$(mktemp -d); G=${CAPTURAS:-$P/capturas}; mkdir -p $G
  nok=0; fail=0
  ok() { echo "  OK   $1"; nok=$((nok + 1)); }
  ko() { echo "  FAIL $1"; fail=$((fail + 1)); }
  mira() { local que=$1 l; shift; for l in "$@"; do if ! grep -q -- "$l" $S; then ko "$que: falta «$l»"; return; fi; done; ok "$que"; }
  saca() { rm -f $3; mcopy -n -i $1 "::$2" $3 > /dev/null 2>&1; }
  cap() { python3 -I $AQUI/nucleo32/mira_captura.py "$@" > $G/cap.txt 2>&1; }
  miracap() { local que=$1 c=$2; shift 2; if [ -f $G/$c.ppm ] && cap $G/$c.ppm "$@"; then ok "$que"; else ko "$que:"; sed 's/^/        /' $G/cap.txt | head -6; fi; }
  parte_tableta
  echo "== El modo tableta: $nok bien, $fail mal (las capturas, en $G) =="
  [ $fail = 0 ]
fi
