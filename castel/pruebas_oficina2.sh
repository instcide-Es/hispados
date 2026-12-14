# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_oficina2.sh - la parte 76 (SOLO=oficina2, OFICINA-2) de pruebas.sh,
# que lee este archivo («.»): la función parte_oficina2, la oficina 2 entera
# de Hispa-Pentium (Presentaciones 2, Publicaciones 2, Facturas 2, Datos 2 y
# el Lector de PDF 2: castel/nucleo32/oficina/oficina2, los de la Oficina 64
# en 32 bits con la cara de Pluma 2 y Cuentas 2), con los ayudantes de
# pruebas.sh (ok, ko, saca) y sus carpetas ($AQUI, $P, $G).
#   1. los cinco .BIN se compilan (-march=i586, sin CMOV, por debajo de
#      MAX_PROGRAMA) y sus paquetes (.HPQ, con su acceso del menú y su icono);
#   2. en el anfitrión, con ASan y UBSan, las pruebas de cada uno
#      (oficina2/pruebas_presenta.sh, _publica, _facturas, _datos, _lector:
#      con sus menús desplegables y su barra de herramientas, como Pluma 2) y
#      el Lector (buscar, los marcadores y la ventana con un guion);
#   3. en QEMU, a 1024 x 768: cada programa desde la Consola; Presentaciones
#      (escribir con ñ, \, @ y €, Guardar como .PPTX, el pase con F5), el
#      Lector con un PDF, Facturas (el cuadro de la factura nueva),
#      Publicaciones y Datos; los menús desplegables (Alt+letra, el ratón,
#      F10, las flechas y elegir con el teclado); y lo guardado, mirado desde
#      fuera;
#   4. en QEMU, a 800 x 600, con la oficina de Hispa-386 en el disco y los
#      cinco paquetes en \HISPA: el menú Inicio enseña los nuevos y no los
#      de 386 (ni dos «Facturas» ni dos «Presentaciones»), y Mi equipo abre un
#      .PDF con el Lector 2;
#   5. en QEMU, a 800 x 600: los cinco con un menú desplegado (las capturas).
# Con OFICINA2_CAPTURAS=carpeta, las capturas (en .png) van también allí.
# OFICINA2_SIN_QEMU=1: sin la 3 ni la 4; OFICINA2_SOLO_QEMU=1: sin la 2.

parte_oficina2() {
echo "== La oficina 2 (PRESENTA, PUBLICA, FACTURAS, DATOS y LECTOR .BIN: los de la Oficina 64 en 32 bits) =="
local V=$P/oficina2 O2=$AQUI/nucleo32/oficina/oficina2 S p t n r
mkdir -p $V/bin $V/paq $V/hispa $V/cap $G
export MTOOLS_SKIP_CHECK=1
# ---- 1. compilar y empaquetar ----
local mal=
for p in PRESENTA PUBLICA FACTURAS DATOS LECTOR; do
  if OFICINA2_CARPETA=$V/hispa bash $O2/paquete.sh $p $V/paq > $V/paq-$p.txt 2>&1 && [ -s $V/paq/$p.HPQ ] && [ -s $V/hispa/$p.BIN ] && [ -s $V/hispa/MENU/$p.MNU ] && [ -s $V/hispa/MENU/$p.ICP ]; then
    cp $V/hispa/$p.BIN $V/bin/
  else mal="$mal $p ($(tail -n 1 $V/paq-$p.txt))"; fi
done
if [ -z "$mal" ]; then
  ok "los cinco se compilan (-march=i586, sin CMOV) y se empaquetan: $(for p in PRESENTA PUBLICA FACTURAS DATOS LECTOR; do printf '%s %s K, ' $p $(( $(stat -c %s $V/bin/$p.BIN) / 1024 )); done | sed 's/, $//')"
else ko "no se compilan o no se empaquetan:$mal"; return; fi
# ---- 2. en el anfitrión ----
if [ -z "${OFICINA2_SOLO_QEMU:-}" ]; then
o2_partes() {     # el nombre, el guion: cuenta sus «bien»/«mal»
  local que=$1 gu=$2 sal=$V/anf-$2.txt
  (cd $V && timeout 3000 bash $O2/pruebas_$gu.sh $V/t-$gu) > $sal 2>&1
  r=$(grep -a "bien, .* mal" $sal | tail -1)
  case "$r" in *" 0 mal"*) ok "anfitrión (ASan y UBSan): $que: ${r#*: }" ;;
    *) ko "anfitrión: $que: ${r:-sin resumen}"; grep -a "MAL:" $sal | head -6 | sed 's/^/        /' ;; esac
}
o2_partes "Presentaciones (plantillas, PDF, .ODP y .PPTX de ida y vuelta y de LibreOffice, la ventana, el clasificador, el pase, la recuperación)" presenta
o2_partes "Publicaciones (plantillas, PDF, los marcos enlazados, las guías)" publica
o2_partes "Facturas (las cuentas exactas, las series, las rectificativas, el PDF, el CSV, la ventana)" facturas
o2_partes "Datos (tablas, consultas, informes, CSV, la ventana)" datos
o2_partes "el Lector de PDF (los menús y la barra, buscar con ñ, \\ y @)" lector
# el Lector: su PDF de prueba (un formulario), sin ventana y con ella
local HL=$V/t-lector/lector
mkdir -p $V/t-lector/cap
if bash $O2/hacer.sh LECTOR $HL asan > $V/anf-lector.txt 2>&1 && python3 -I $O2/lector/haz_prueba_pdf.py $V/t-lector/alta.pdf > /dev/null 2>&1; then
  t=$( (cd $V/t-lector && OFI_CARPETA=$V/t-lector/cfg ASAN_OPTIONS=detect_leaks=0 $HL --campos alta.pdf 2>&1; printf 'captura lector\ntecla avpag\n' > g.txt
        OFI_CARPETA=$V/t-lector/cfg OFI_CAPTURAS=$V/t-lector/cap OFI_GUION=g.txt OFI_VENTANA=1024x700 ASAN_OPTIONS=detect_leaks=0 OFI_DEJAVU=$AQUI/../terceros/dejavu/DejaVuSans.ttf $HL alta.pdf 2>&1) )
  if ! grep -q "runtime error\|Sanitizer" <<< "$t" && grep -q "lector: abierto" <<< "$t" && grep -q "lector: adiós" <<< "$t" && [ -s $V/t-lector/cap/lector.ppm ]; then
    ok "anfitrión (ASan y UBSan): el Lector abre su PDF de prueba ($(grep -m1 -o '[0-9]* páginas[^)]*' <<< "$t")), dice sus campos y pinta la ventana"
  else ko "anfitrión: el Lector: $(grep -a 'runtime error\|Sanitizer\|lector:' <<< "$t" | head -3 | paste -sd '|')"; fi
else ko "anfitrión: el Lector no se compila: $(tail -n 2 $V/anf-lector.txt)"; fi
fi
[ -n "${OFICINA2_SIN_QEMU:-}" ] && return
# ---- 3. en QEMU, a 1024 x 768 ----
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $V/semilla.asm > /dev/null && nasm -f bin $V/semilla.asm -o $V/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
bash $AQUI/nucleo32/disco.sh $V/v.img 32 > $V/disco.txt 2>&1 || { ko "disco.sh: $(tail -n 2 $V/disco.txt)"; return; }
[ -f $V/t-lector/alta.pdf ] || { mkdir -p $V/t-lector; python3 -I $O2/lector/haz_prueba_pdf.py $V/t-lector/alta.pdf > /dev/null 2>&1; }
mcopy -i $V/v.img $V/bin/*.BIN :: && mcopy -i $V/v.img $V/t-lector/alta.pdf ::ALTA.PDF
CAPTURAS=$G ESCRIBE=1 DISCO=$V/v.img ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 3" ":doble 60 186" ":pausa 4" \
  ":escribe PRESENTA" ":tecla ret" ":hasta 120 1 presenta: lista" ":pausa 3" ":doble 600 330" ":pausa 2" ":escribe Año nuevo: ñ Ñ \\ @ €" ":pausa 1" ":captura o2pr1" \
  ":tecla esc" ":tecla esc" ":tecla alt-v" ":pausa 2" ":captura o2prm1" ":tecla down down ret" ":hasta 20 1 presenta: menú: elegido" ":pausa 2" ":captura o2prm2" \
  ":tecla alt-v" ":tecla down ret" ":pausa 1" ":clic 278 40" ":pausa 2" ":captura o2prm3" ":tecla right" ":pausa 1" ":captura o2prm4" ":tecla esc" ":pausa 1" \
  ":tecla ctrl-g" ":pausa 3" ":captura o2pr2" ":escribe FIESTA.PPTX" ":tecla ret" ":hasta 60 1 presenta: guardado" \
  ":tecla f5" ":hasta 30 1 presenta: pase desde" ":pausa 3" ":captura o2pr3" ":tecla esc" ":hasta 30 1 presenta: pase acabado" ":pausa 1" \
  ":clic 1005 13" ":hasta 30 1 presenta: adiós" ":pausa 2" \
  ":escribe LECTOR C:\\ALTA.PDF" ":tecla ret" ":hasta 120 1 lector: lista" ":pausa 4" ":captura o2le1" ":tecla alt-v" ":pausa 2" ":captura o2lem1" ":tecla esc" ":pausa 1" \
  ":clic 1005 13" ":hasta 30 1 lector: adiós" ":pausa 2" \
  ":escribe FACTURAS" ":tecla ret" ":hasta 120 1 facturas: lista" ":pausa 3" ":tecla ctrl-u" ":hasta 30 1 facturas: cuadro" ":pausa 2" ":captura o2fa1" ":tecla esc" ":pausa 1" \
  ":tecla alt-v" ":pausa 2" ":captura o2fam1" ":tecla down down ret" ":hasta 20 1 facturas: menú: elegido" ":pausa 2" ":captura o2fam2" \
  ":clic 1005 13" ":pausa 3" ":tecla esc" ":pausa 1" ":tecla tab" ":pausa 1" \
  > $V/qemu1.sal 2>&1
S=$V/qemu1.sal
[ -n "${OFICINA2_CAPTURAS:-}" ] && mkdir -p "$OFICINA2_CAPTURAS" && for t in o2pr1 o2pr2 o2pr3 o2le1 o2fa1 o2prm1 o2prm2 o2prm3 o2prm4 o2lem1 o2fam1 o2fam2; do [ -f $G/$t.ppm ] && convert $G/$t.ppm "$OFICINA2_CAPTURAS/$t.png"; done
if grep -a -q "presenta: lista (1008x" $S && grep -a -q "presenta: guardado C:\\\\FIESTA.PPTX (pptx)" $S && grep -a -q "presenta: pase desde 1" $S && grep -a -q "presenta: pase acabado" $S; then
  ok "QEMU (1024 x 768): Presentaciones 2 a toda la pantalla (tema clásico), escribe, guarda como .PPTX y hace el pase con F5 (otra ventana sin marco) y vuelve"
else ko "QEMU: Presentaciones 2: $(grep -a 'presenta:' $S | tail -3 | tr -d '\r' | paste -sd '|')"; fi
rm -f $V/fiesta.pptx
if saca $V/v.img FIESTA.PPTX $V/fiesta.pptx && [ -x $V/t-presenta/bin/PRESENTA ]; then
  t=$(ASAN_OPTIONS=detect_leaks=0 $V/t-presenta/bin/PRESENTA --vuelca $V/fiesta.pptx 2>&1)
  case "$t" in *"Año nuevo: ñ Ñ \\\\ @ €"*) ok "lo guardado en QEMU (FIESTA.PPTX), leído fuera: «Año nuevo: ñ Ñ \\ @ €» (el teclado español: la eñe, la barra inversa, la arroba y el euro)" ;;
    *) ko "FIESTA.PPTX no lleva lo escrito: $(grep -a 'texto' <<< "$t" | head -2 | paste -sd '|')" ;; esac
elif [ -s $V/fiesta.pptx ] && unzip -p $V/fiesta.pptx ppt/slides/slide1.xml 2> /dev/null | grep -q 'Año nuevo: ñ Ñ \\ @ €'; then
  ok "lo guardado en QEMU (FIESTA.PPTX), mirado fuera: «Año nuevo: ñ Ñ \\ @ €» (el teclado español: la eñe, la barra inversa, la arroba y el euro)"
else ko "no está FIESTA.PPTX en el disco, o no lleva lo escrito"; fi
# los menús: Alt+V, ↓ ↓ e Intro (lo segundo de «Ver»: el primer ↓ elige la primera), el ratón en «Formato» y → (el de al lado)
if grep -a -q "presenta: menú &Ver abierto" $S && grep -a -q "presenta: menú: elegido «Clasificador de diapositivas»" $S && grep -a -q "presenta: menú &Formato abierto" $S \
   && grep -a -q "presenta: menú &Objeto abierto" $S && grep -a -q "lector: menú &Ver abierto" $S && grep -a -q "facturas: menú: elegido «Clientes»" $S; then
  ok "QEMU: los menús desplegables: Alt+V, ↓ ↓ e Intro («Clasificador» en Presentaciones, «Clientes» en Facturas), el ratón en «Formato» y → a «Objeto»; el Lector, Alt+V"
else ko "QEMU: los menús: $(grep -a 'menú' $S | tr -d '\r' | cut -d: -f1-3 | tail -8 | paste -sd '|')"; fi
if grep -a -q "lector: abierto C:\\\\ALTA.PDF" $S && grep -a -q "lector: lista" $S; then ok "QEMU: el Lector de PDF 2 abre ALTA.PDF ($(grep -a -m1 -o 'lector: abierto.*' $S | tr -d '\r' | sed 's/.*(//; s/)//'))"
else ko "QEMU: el Lector: $(grep -a 'lector:' $S | tail -2 | tr -d '\r' | paste -sd '|')"; fi
if grep -a -q "facturas: lista" $S && grep -a -q "facturas: cuadro «Factura nueva (borrador)»" $S; then ok "QEMU: Facturas 2 abre su libro nuevo y, con Ctrl+U, el cuadro de la factura nueva"
else ko "QEMU: Facturas 2: $(grep -a 'facturas:' $S | tail -2 | tr -d '\r' | paste -sd '|')"; fi
# Publicaciones y Datos, en otra sesión
bash $AQUI/nucleo32/disco.sh $V/w.img 32 > $V/disco.txt 2>&1 || { ko "disco.sh: $(tail -n 2 $V/disco.txt)"; return; }
mcopy -i $V/w.img $V/bin/*.BIN :: && mcopy -i $V/w.img $V/t-lector/alta.pdf ::ALTA.PDF
# (las cuentas de una factura, hechas dentro: el libro de la prueba del anfitrión, si está)
[ -f $V/t-facturas/w/v.fac ] && mcopy -i $V/w.img $V/t-facturas/w/v.fac ::V.FAC
CAPTURAS=$G ESCRIBE=1 DISCO=$V/w.img ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 3" ":doble 60 186" ":pausa 4" \
  ":escribe PUBLICA" ":tecla ret" ":hasta 120 1 publica: lista" ":pausa 3" ":captura o2pu1" ":tecla alt-m" ":pausa 2" ":captura o2pum1" ":tecla esc" ":pausa 1" \
  ":tecla ctrl-g" ":pausa 3" ":escribe CARTEL.HPUB" ":tecla ret" ":hasta 60 1 publica: guardado" \
  ":clic 1005 13" ":hasta 30 1 publica: adiós" ":pausa 2" \
  ":escribe FACTURAS --totales C:\\V.FAC 2026-0004" ":tecla ret" ":pausa 8" \
  ":escribe DATOS" ":tecla ret" ":hasta 120 1 datos: " ":pausa 5" ":captura o2da1" ":tecla f10" ":pausa 2" ":captura o2dam1" ":tecla esc" ":pausa 1" \
  > $V/qemu2.sal 2>&1
S=$V/qemu2.sal
if [ -f $V/t-facturas/w/v.fac ]; then
  t=$(ASAN_OPTIONS=detect_leaks=0 $V/t-facturas/bin/FACTURAS --totales $V/t-facturas/w/v.fac 2026-0004 2> /dev/null | tr '\n' '|')
  r=$(tr -d '\r' < $S | grep -a -A8 "^linea 1: " | head -9 | tr '\n' '|')
  if [ -n "$t" ] && [ "$t" = "$r" ]; then ok "QEMU: las cuentas de una factura, hechas en Hispa-Pentium (32 bits, sin __int128), son las del anfitrión: $(grep -o 'total: [0-9,]*' <<< "$t")"
  else ko "QEMU: las cuentas de la factura no son las del anfitrión: «$r» y no «$t»"; fi
fi
[ -n "${OFICINA2_CAPTURAS:-}" ] && for t in o2pu1 o2da1 o2pum1 o2dam1; do [ -f $G/$t.ppm ] && convert $G/$t.ppm "$OFICINA2_CAPTURAS/$t.png"; done
if grep -a -q "publica: lista" $S && grep -a -q "publica: guardado" $S && saca $V/w.img CARTEL.HPUB $V/cartel.hpub && unzip -tq $V/cartel.hpub > /dev/null 2>&1; then
  ok "QEMU: Publicaciones 2 abre su plantilla y guarda CARTEL.HPUB (en el disco: un ZIP entero, como los .HPRE)"
else ko "QEMU: Publicaciones 2: $(grep -a 'publica:' $S | tail -2 | tr -d '\r' | paste -sd '|')"; fi
if grep -a -q "publica: menú &Marcos abierto" $S && grep -a -q "datos: menú &Archivo abierto" $S; then ok "QEMU: Publicaciones (Alt+M, el menú Marcos) y Datos (F10, el menú Archivo)"
else ko "QEMU: los menús de Publicaciones y Datos: $(grep -a 'menú' $S | tr -d '\r' | tail -4 | paste -sd '|')"; fi
if grep -a -q "datos: .*list[ao]\|datos: ventana" $S; then ok "QEMU: Datos 2 arranca ($(grep -a -m1 'datos: ' $S | tr -d '\r' | cut -c1-90))"
else ko "QEMU: Datos 2: $(grep -a 'datos:' $S | tail -2 | tr -d '\r' | paste -sd '|')"; fi
# ---- 4. el menú Inicio, a 800 x 600, con la oficina de Hispa-386 y los cinco paquetes ----
if bash $AQUI/nucleo32/disco.sh $V/m.img 32 oficina > $V/disco.txt 2>&1; then
  mmd -i $V/m.img ::HISPA ::HISPA/MENU 2> /dev/null
  for p in PRESENTA PUBLICA FACTURAS DATOS LECTOR; do
    mcopy -o -i $V/m.img $V/hispa/$p.BIN ::HISPA/ && mcopy -o -i $V/m.img $V/hispa/MENU/$p.MNU $V/hispa/MENU/$p.ICP ::HISPA/MENU/
  done
  CAPTURAS=$G DISCO=$V/m.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 4" ":clic 40 582" ":pausa 2" ":captura o2me1" \
    ":busca TP 0 60 420 580 negrita Todos los programas" ":raton @TP" ":clic @TP" ":pausa 2" ":busca OF 200 40 790 580 Oficina" ":raton @OF" ":pausa 2" ":captura o2me2" > $V/qemu3.sal 2>&1
  [ -n "${OFICINA2_CAPTURAS:-}" ] && for t in o2me1 o2me2; do [ -f $G/$t.ppm ] && convert $G/$t.ppm "$OFICINA2_CAPTURAS/$t.png"; done
  # en el submenú (a la derecha de «Oficina»), cada uno, y ocho renglones justos de «Cuentas» a
  # «Publicaciones» (26 puntos cada uno): con los de 386 repetidos serían trece
  t=$(python3 -I $AQUI/nucleo32/mira_captura.py -d $G/o2me2.ppm texto 440 300 799 599 "Cuentas" texto 440 300 799 599 "Datos" texto 440 300 799 599 "Facturas" \
      texto 440 300 799 599 "Lector de PDF" texto 440 300 799 599 "Presentaciones" texto 440 300 799 599 "Publicaciones" 2>&1)
  n=$(grep -c "^«" <<< "$t")
  r=$(( $(sed -n 's/^«Publicaciones» en ([0-9]*,\([0-9]*\)).*/\1/p' <<< "$t") - $(sed -n 's/^«Cuentas» en ([0-9]*,\([0-9]*\)).*/\1/p' <<< "$t") ))
  if [ "$n" = 6 ] && [ "$r" = 182 ] && ! grep -q "^probar.sh: " $V/qemu3.sal; then
    ok "QEMU (800 x 600): con la oficina de Hispa-386 y los cinco paquetes, Todos los programas > Oficina enseña una vez cada uno (ocho renglones: los de la oficina 2 en lugar de los de 386)"
  else ko "QEMU: el menú Inicio: $n de 6 nombres, $r puntos de «Cuentas» a «Publicaciones» (182 con ocho renglones); mirar $G/o2me2.ppm"; grep "^probar.sh: " $V/qemu3.sal | head -3 | sed 's/^/        /'; fi
  # Mi equipo: un .PDF de una carpeta se abre con el Lector 2 (exoper.cas, de_oficina2)
  mcopy -o -i $V/m.img $V/t-lector/alta.pdf ::VACIA/CHARLA.PDF
  CAPTURAS=$G DISCO=$V/m.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 4" ":doble 60 48" ":pausa 4" ":doble 340 150" ":pausa 3" \
    ":busca VA 210 120 790 470 VACIA" ":doble @VA-0-20" ":pausa 3" ":busca PD 210 120 790 470 CHARLA.PDF" ":doble @PD-0-20" ":hasta 60 1 lector: lista" ":pausa 2" ":captura o2eq1" > $V/qemu4.sal 2>&1
  if grep -a -q "lector: abierto C:.VACIA.CHARLA.PDF" $V/qemu4.sal && ! grep -q "^probar.sh: " $V/qemu4.sal; then ok "QEMU: Mi equipo abre un .PDF con el Lector de PDF 2 (dos clics en \\VACIA\\CHARLA.PDF; recibe la ruta entera, C:\\VACIA\\CHARLA.PDF)"
  else ko "QEMU: Mi equipo no abre el .PDF con el Lector 2: $(grep -a 'lector:\|^probar.sh' $V/qemu4.sal | head -2 | tr -d '\r' | paste -sd '|')"; fi
else ko "disco.sh (oficina): $(tail -n 2 $V/disco.txt)"; fi
# ---- 5. a 800 x 600: los cinco con un menú desplegado ----
CAPTURAS=$G ESCRIBE=1 DISCO=$V/w.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 3" ":doble 60 186" ":pausa 4" \
  ":escribe PRESENTA" ":tecla ret" ":hasta 120 1 presenta: lista" ":pausa 3" ":tecla alt-f" ":pausa 2" ":captura o2m8pr" ":tecla esc" ":pausa 1" ":tecla alt-f4" ":hasta 30 1 presenta: adiós" ":pausa 2" \
  ":escribe PUBLICA" ":tecla ret" ":hasta 120 1 publica: lista" ":pausa 3" ":tecla alt-i" ":pausa 2" ":captura o2m8pu" ":tecla esc" ":pausa 1" ":tecla alt-f4" ":hasta 30 1 publica: adiós" ":pausa 2" \
  ":escribe LECTOR C:\\ALTA.PDF" ":tecla ret" ":hasta 120 1 lector: lista" ":pausa 3" ":tecla alt-a" ":pausa 2" ":captura o2m8le" ":tecla esc" ":pausa 1" ":tecla alt-f4" ":hasta 30 1 lector: adiós" ":pausa 2" \
  ":escribe DATOS" ":tecla ret" ":hasta 120 1 datos: " ":pausa 4" ":tecla alt-t" ":pausa 2" ":captura o2m8da" ":tecla esc" ":pausa 1" ":tecla alt-f4" ":hasta 30 1 datos: adiós" ":pausa 2" \
  ":escribe FACTURAS" ":tecla ret" ":hasta 120 1 facturas: lista" ":pausa 3" ":tecla alt-t" ":pausa 2" ":captura o2m8fa" ":tecla esc" ":pausa 1" > $V/qemu5.sal 2>&1
S=$V/qemu5.sal
[ -n "${OFICINA2_CAPTURAS:-}" ] && for t in o2m8pr o2m8pu o2m8le o2m8da o2m8fa; do [ -f $G/$t.ppm ] && convert $G/$t.ppm "$OFICINA2_CAPTURAS/$t.png"; done
n=0; for t in "presenta: menú &Formato" "publica: menú &Insertar" "lector: menú &Archivo" "datos: menú &Tabla" "facturas: menú Fac&turas"; do grep -a -q "$t abierto" $S && n=$((n + 1)); done
if [ $n = 5 ] && grep -a -q "presenta: lista (7[0-9][0-9]x" $S; then ok "QEMU (800 x 600): los cinco con un menú desplegado (Alt+F, Alt+I, Alt+A, Alt+T y Alt+T), y Alt+F4 los cierra"
else ko "QEMU (800 x 600): $n de 5 menús abiertos: $(grep -a 'menú .* abierto\|adiós' $S | tr -d '\r' | paste -sd '|' | cut -c1-300)"; fi
}
