# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_retro.sh - la parte 79 (SOLO=retro, RETRO) de pruebas.sh, que lee
# este archivo («.»): la función parte_retro, la retrocompatibilidad de la
# oficina de Hispa-Pentium (cada gama abre los documentos de las anteriores:
# nucleo32/oficina/retro/LEEME.txt), con los ayudantes de pruebas.sh (ok, ko,
# saca) y sus carpetas ($AQUI, $P, $G).
#   1. en el anfitrión, con ASan y UBSan: oficina/retro/pruebas_retro.sh, con
#      los documentos de verdad de Hispa-8086 y de Hispa-386 (retro/muestras);
#   2. en QEMU, a 1024 x 768, con el teclado español: Presentaciones 2 abre
#      un .PRE, Publicaciones 2 un .PUB y Facturas 2 el FACTURAS.DAT de
#      Hispa-386; Guardar pregunta «Guardar en el formato nuevo» y lo deja en
#      el archivo nuevo; lo guardado se mira desde fuera y los originales
#      siguen octeto a octeto;
#   3. en otra sesión: Datos 2 pasa un .BDD a SQLite; Pluma 2 abre un .PLU de
#      Hispa-8086, se le escribe «ñ, \ y @» y se guarda en el formato nuevo;
#      Cuentas 2 abre un .CTA de Hispa-8086 y lo guarda como .HOJ;
#   4. a 800 x 600, con la oficina de Hispa-386 en el disco y los paquetes
#      nuevos: Mi equipo abre un .PRE con Presentaciones 2 (no con el de 386).
# Con RETRO_CAPTURAS=carpeta, las capturas (en .png) van también allí.
# RETRO_SIN_QEMU=1: sin la 2, la 3 ni la 4; RETRO_SOLO_QEMU=1: sin la 1.

parte_retro() {
echo "== La retrocompatibilidad de la oficina (los documentos de Hispa-8086 y Hispa-386, en los programas de Hispa-Pentium) =="
local V=$P/retro OF=$AQUI/nucleo32/oficina O2=$AQUI/nucleo32/oficina/oficina2 M=$AQUI/nucleo32/oficina/retro/muestras S p t r mal= HB
mkdir -p $V/bin $V/paq $V/hispa $V/t $G
export MTOOLS_SKIP_CHECK=1
# ---- 1. en el anfitrión ----
if [ -z "${RETRO_SOLO_QEMU:-}" ]; then
  (cd $V && timeout 5000 bash $OF/retro/pruebas_retro.sh $V/t) > $V/anf.txt 2>&1
  r=$(grep -a "bien, .* mal" $V/anf.txt | tail -1)
  case "$r" in *" 0 mal"*) ok "anfitrión (ASan y UBSan): los documentos de verdad de Hispa-8086 y de Hispa-386 en Pluma, Cuentas, Presentaciones, Publicaciones, Datos y Facturas: ${r#*: }" ;;
    *) ko "anfitrión: la retrocompatibilidad: ${r:-sin resumen}"; grep -a "MAL:" $V/anf.txt | head -8 | sed 's/^/        /' ;; esac
fi
[ -n "${RETRO_SIN_QEMU:-}" ] && return
# los programas de Hispa-Pentium (los .BIN), si no están ya hechos
for p in PRESENTA PUBLICA FACTURAS DATOS; do
  [ -s $V/hispa/$p.BIN ] || OFICINA2_CARPETA=$V/hispa bash $O2/paquete.sh $p $V/paq > $V/paq-$p.txt 2>&1 || mal="$mal $p ($(tail -n 1 $V/paq-$p.txt))"
done
[ -s $V/hispa/PLUMA.BIN ] || PLUMA_CARPETA=$V/hispa bash $OF/pluma/paquete.sh $V/paq > $V/paq-PLUMA.txt 2>&1 || mal="$mal PLUMA ($(tail -n 1 $V/paq-PLUMA.txt))"
[ -s $V/hispa/CUENTAS.BIN ] || CUENTAS_CARPETA=$V/hispa bash $OF/cuentas/paquete.sh $V/paq > $V/paq-CUENTAS.txt 2>&1 || mal="$mal CUENTAS ($(tail -n 1 $V/paq-CUENTAS.txt))"
for p in PRESENTA PUBLICA FACTURAS DATOS PLUMA CUENTAS; do [ -s $V/hispa/$p.BIN ] || mal="$mal $p"; done
if [ -z "$mal" ]; then ok "los seis programas se compilan para Hispa-Pentium con los lectores de las gamas de antes (-march=i586, sin CMOV): $(for p in PRESENTA PUBLICA FACTURAS DATOS PLUMA CUENTAS; do printf '%s %s K, ' $p $(( $(stat -c %s $V/hispa/$p.BIN) / 1024 )); done | sed 's/, $//')"
else ko "no se compilan:$mal"; return; fi
python3 -I $AQUI/ccastel.py $AQUI/nucleo32/semilla.cas -o $V/semilla.asm > /dev/null && nasm -f bin $V/semilla.asm -o $V/SEMILLA.BIN || { ko "semilla.cas no compila"; return; }
# ---- 2. en QEMU: Presentaciones, Publicaciones y Facturas ----
bash $AQUI/nucleo32/disco.sh $V/v.img 32 > $V/disco.txt 2>&1 || { ko "disco.sh: $(tail -n 2 $V/disco.txt)"; return; }
mcopy -i $V/v.img $V/hispa/PRESENTA.BIN $V/hispa/PUBLICA.BIN $V/hispa/FACTURAS.BIN :: && mcopy -i $V/v.img $M/hispa-386/presenta/PASE.PRE $M/hispa-386/publica/CARTEL.PUB :: \
  && mcopy -i $V/v.img $M/hispa-386/facturas/FACTURA1.DAT ::FACTURAS.DAT
CAPTURAS=$G ESCRIBE=1 DISCO=$V/v.img ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 3" ":doble 60 186" ":pausa 4" \
  ":escribe PRESENTA C:\\PASE.PRE" ":tecla ret" ":hasta 120 1 presenta: abierto" ":pausa 4" ":captura re1" ":tecla ctrl-g" ":hasta 30 1 presenta: cuadro" ":pausa 2" ":captura re2" ":tecla ret" ":hasta 60 1 presenta: guardado" \
  ":pausa 1" ":clic 1005 13" ":hasta 30 1 presenta: adiós" ":pausa 2" \
  ":escribe PUBLICA C:\\CARTEL.PUB" ":tecla ret" ":hasta 120 1 publica: abierto" ":pausa 4" ":captura re3" ":tecla ctrl-g" ":hasta 30 1 publica: cuadro" ":pausa 2" ":tecla ret" ":hasta 60 1 publica: guardado" \
  ":pausa 1" ":clic 1005 13" ":hasta 30 1 publica: adiós" ":pausa 2" \
  ":escribe FACTURAS C:\\FACTURAS.DAT" ":tecla ret" ":hasta 120 1 facturas: de Hispa-386" ":pausa 4" ":captura re4" ":tecla ctrl-g" ":hasta 30 1 facturas: cuadro" ":pausa 2" ":captura re5" ":tecla ret" ":hasta 60 1 facturas: guardado" \
  ":pausa 1" ":clic 1005 13" ":pausa 3" \
  > $V/qemu1.sal 2>&1
S=$V/qemu1.sal
[ -n "${RETRO_CAPTURAS:-}" ] && mkdir -p "$RETRO_CAPTURAS" && for t in re1 re2 re3 re4 re5; do [ -f $G/$t.ppm ] && convert $G/$t.ppm "$RETRO_CAPTURAS/$t.png"; done
HB=$V/t/bin
saca $V/v.img PASE.hpre $V/pase.hpre; saca $V/v.img PASE.PRE $V/pase.pre
if grep -a -q "presenta: abierto C:.PASE.PRE: 5 diapositivas" $S && grep -a -q "presenta: cuadro «Guardar en el formato nuevo»" $S && grep -a -q "presenta: guardado C:.PASE.hpre" $S \
   && cmp -s $V/pase.pre $M/hispa-386/presenta/PASE.PRE && unzip -p $V/pase.hpre lamina.txt 2> /dev/null | grep -q "Banco de tiempo"; then
  ok "QEMU (1024 x 768): Presentaciones 2 abre PASE.PRE (de Hispa-386, 5 diapositivas); Guardar pregunta «Guardar en el formato nuevo» y lo deja en PASE.hpre (con su texto, mirado fuera); el .PRE queda octeto a octeto"
else ko "QEMU: el .PRE en Presentaciones 2: $(grep -a 'presenta:' $S | tail -3 | tr -d '\r' | paste -sd '|')"; fi
saca $V/v.img CARTEL.hpub $V/cartel.hpub; saca $V/v.img CARTEL.PUB $V/cartel.pub
if grep -a -q "publica: abierto C:.CARTEL.PUB" $S && grep -a -q "publica: cuadro «Guardar en el formato nuevo»" $S && grep -a -q "publica: guardado C:.CARTEL.hpub" $S \
   && cmp -s $V/cartel.pub $M/hispa-386/publica/CARTEL.PUB && unzip -p $V/cartel.hpub lamina.txt 2> /dev/null | grep -q "GRAN FIESTA"; then
  ok "QEMU: Publicaciones 2 abre CARTEL.PUB (de Hispa-386); Guardar pregunta y lo deja en CARTEL.hpub («GRAN FIESTA», mirado fuera); el .PUB queda octeto a octeto"
else ko "QEMU: el .PUB en Publicaciones 2: $(grep -a 'publica:' $S | tail -3 | tr -d '\r' | paste -sd '|')"; fi
saca $V/v.img FACTURAS.fac $V/facturas.fac; saca $V/v.img FACTURAS.DAT $V/facturas.dat
if grep -a -q "facturas: de Hispa-386 C:.FACTURAS.DAT: 2 emitidas, 0 borradores y 1 recibidas" $S && grep -a -q "facturas: cuadro «Guardar en el formato nuevo»" $S && grep -a -q "facturas: guardado C:.FACTURAS.fac" $S \
   && cmp -s $V/facturas.dat $M/hispa-386/facturas/FACTURA1.DAT && grep -q "^numero=2026-001" $V/facturas.fac && grep -q "^numero=2026-002" $V/facturas.fac && grep -q "^cifras=3" $V/facturas.fac && grep -q "^\[recibida\]" $V/facturas.fac; then
  ok "QEMU: Facturas 2 abre el FACTURAS.DAT de Hispa-386 (2 emitidas y 1 recibida); Guardar pregunta y lo deja en FACTURAS.fac con sus números (2026-001, 2026-002), su serie de tres cifras y la recibida; el FACTURAS.DAT queda octeto a octeto"
else ko "QEMU: el FACTURAS.DAT en Facturas 2: $(grep -a 'facturas:' $S | tail -3 | tr -d '\r' | paste -sd '|')"; fi
if [ -x $HB/FACTURAS ] && [ -s $V/facturas.fac ]; then
  t=$(tr -d '\r' < $V/facturas.fac > $V/f.fac; ASAN_OPTIONS=detect_leaks=0 $HB/FACTURAS --csv $V/f.fac $V/f.csv > /dev/null 2>&1; python3 -I $OF/retro/lee_viejos.py compara-csv386 $M/hispa-386/facturas/EMITIDA1.CSV $V/f.csv 2>&1)
  if [ "$t" = "iguales 2" ]; then ok "y los importes del libro hecho en Hispa-Pentium (32 bits) son los que exportó aquel Facturas (EMITIDAS.CSV): 89,90 + 18,88 = 108,78, las dos"
  else ko "los importes del libro hecho en QEMU: $t"; fi
fi
# ---- 3. en QEMU: Datos, Pluma y Cuentas ----
bash $AQUI/nucleo32/disco.sh $V/w.img 32 > $V/disco.txt 2>&1 || { ko "disco.sh: $(tail -n 2 $V/disco.txt)"; return; }
mcopy -i $V/w.img $V/hispa/DATOS.BIN $V/hispa/PLUMA.BIN $V/hispa/CUENTAS.BIN :: && mcopy -i $V/w.img $M/hispa-386/datos/SOCIOS.BDD $M/hispa-8086/pluma/CARTA.PLU $M/hispa-8086/cuentas/S.CTA ::
CAPTURAS=$G ESCRIBE=1 DISCO=$V/w.img ARRANQUE="escritorio modo=1024x768" PANTALLA=1024x768 MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 3" ":doble 60 186" ":pausa 4" \
  ":escribe DATOS C:\\SOCIOS.BDD" ":tecla ret" ":hasta 120 1 datos: cuadro" ":pausa 3" ":captura re6" ":tecla ret" ":hasta 60 1 datos: convertida" ":pausa 3" ":captura re7" \
  ":clic 1005 13" ":pausa 4" \
  ":escribe PLUMA C:\\CARTA.PLU" ":tecla ret" ":hasta 120 1 pluma: abierto" ":pausa 4" ":tecla ctrl-fin" ":escribe  Año 2026: ñ, \\ y @" ":pausa 1" ":captura re8" ":tecla ctrl-g" ":hasta 30 1 pluma: cuadro" ":pausa 2" ":captura re9" ":tecla ret" ":hasta 60 1 pluma: guardado" \
  ":pausa 1" ":clic 1005 13" ":pausa 4" \
  ":escribe CUENTAS C:\\S.CTA" ":tecla ret" ":hasta 120 1 cuentas: abierto" ":pausa 4" ":captura re10" ":tecla ctrl-g" ":hasta 30 1 cuentas: cuadro" ":pausa 2" ":tecla ret" ":hasta 60 1 cuentas: guardado" \
  ":pausa 1" ":clic 1005 13" ":pausa 3" \
  > $V/qemu2.sal 2>&1
S=$V/qemu2.sal
[ -n "${RETRO_CAPTURAS:-}" ] && for t in re6 re7 re8 re9 re10; do [ -f $G/$t.ppm ] && convert $G/$t.ppm "$RETRO_CAPTURAS/$t.png"; done
saca $V/w.img SOCIOS.sqlite $V/socios.sqlite; saca $V/w.img SOCIOS.BDD $V/socios.bdd
if grep -a -q "datos: cuadro «Guardar en el formato nuevo»" $S && grep -a -q "datos: convertida C:.SOCIOS.BDD a C:.SOCIOS.sqlite: 2 tablas, 4 registros" $S && cmp -s $V/socios.bdd $M/hispa-386/datos/SOCIOS.BDD \
   && [ "$(head -c 15 $V/socios.sqlite 2> /dev/null)" = "SQLite format 3" ] && { [ ! -x $HB/DATOS ] || ASAN_OPTIONS=detect_leaks=0 $HB/DATOS --tablas $V/socios.sqlite 2> /dev/null | grep -q "Socios (3)"; }; then
  ok "QEMU: Datos 2 abre SOCIOS.BDD (de Hispa-386): pregunta «Guardar en el formato nuevo» y hace SOCIOS.sqlite (2 tablas, 4 registros; una base de SQLite de verdad, leída fuera); el .BDD queda octeto a octeto"
else ko "QEMU: el .BDD en Datos 2: $(grep -a 'datos:' $S | tail -3 | tr -d '\r' | paste -sd '|')"; fi
saca $V/w.img CARTA-2.PLU $V/carta2.plu; saca $V/w.img CARTA.PLU $V/carta.plu
t=$([ -x $HB/pluma ] && ASAN_OPTIONS=detect_leaks=0 $HB/pluma --texto $V/carta2.plu 2>&1)
if grep -a -q "pluma: cuadro «Guardar en el formato nuevo»" $S && grep -a -q "pluma: guardado C:.CARTA-2.PLU" $S && cmp -s $V/carta.plu $M/hispa-8086/pluma/CARTA.PLU \
   && { [ ! -x $HB/pluma ] || { grep -q "Año 2026: ñ, \\\\ y @" <<< "$t" && grep -q "Niño á Á € ¡ ¿ç" <<< "$t"; }; }; then
  ok "QEMU: Pluma 2 abre CARTA.PLU (de Pluma de Hispa-8086), se le escribe «Año 2026: ñ, \\ y @» (el teclado español) y Guardar pregunta y lo deja en CARTA-2.PLU, con lo de antes («Niño á Á € ¡ ¿ç») y lo nuevo; el original queda octeto a octeto"
else ko "QEMU: el .PLU de Hispa-8086 en Pluma 2: $(grep -a 'pluma:' $S | tail -3 | tr -d '\r' | paste -sd '|') / $(tail -1 <<< "$t")"; fi
saca $V/w.img S.HOJ $V/s.hoj; saca $V/w.img S.CTA $V/s.cta
if grep -a -q "cuentas: abierto S.CTA" $S && grep -a -q "cuentas: guardado" $S && cmp -s $V/s.cta $M/hispa-8086/cuentas/S.CTA && grep -a -q "=SUMA(A4:C4;5)" $V/s.hoj && grep -a -q "=PROMEDIO(A4:C4)" $V/s.hoj; then
  ok "QEMU: Cuentas 2 abre S.CTA (de Cuentas de Hispa-8086) y Guardar lo deja en S.HOJ con sus fórmulas; el .CTA queda octeto a octeto"
else ko "QEMU: el .CTA de Hispa-8086 en Cuentas 2: $(grep -a 'cuentas:' $S | tail -3 | tr -d '\r' | paste -sd '|')"; fi
# ---- 4. Mi equipo, a 800 x 600, con la oficina de Hispa-386 en el disco ----
if bash $AQUI/nucleo32/disco.sh $V/m.img 32 oficina > $V/disco.txt 2>&1; then
  mmd -i $V/m.img ::HISPA ::HISPA/MENU 2> /dev/null
  for p in PRESENTA PUBLICA DATOS; do mcopy -o -i $V/m.img $V/hispa/$p.BIN ::HISPA/; done
  mcopy -o -i $V/m.img $M/hispa-386/presenta/PASE.PRE ::VACIA/PASE.PRE
  CAPTURAS=$G DISCO=$V/m.img ARRANQUE=escritorio MODULOS= MEMORIA=128 $AQUI/nucleo32/probar.sh $V/SEMILLA.BIN ":pausa 4" ":doble 60 48" ":pausa 4" ":doble 340 150" ":pausa 3" \
    ":busca VA 210 120 790 470 VACIA" ":doble @VA-0-20" ":pausa 3" ":busca PD 210 120 790 470 PASE.PRE" ":doble @PD-0-20" ":hasta 90 1 presenta: abierto" ":pausa 3" ":captura re11" > $V/qemu3.sal 2>&1
  [ -n "${RETRO_CAPTURAS:-}" ] && [ -f $G/re11.ppm ] && convert $G/re11.ppm "$RETRO_CAPTURAS/re11.png"
  if grep -a -q "presenta: abierto .*VACIA.PASE.PRE: 5 diapositivas" $V/qemu3.sal && ! grep -q "^probar.sh: " $V/qemu3.sal; then
    ok "QEMU (800 x 600): con la oficina de Hispa-386 en el disco, Mi equipo abre un .PRE con Presentaciones 2 (dos clics en \\VACIA\\PASE.PRE), no con el de Hispa-386"
  else ko "QEMU: Mi equipo no abre el .PRE con Presentaciones 2: $(grep -a 'presenta:\|^probar.sh' $V/qemu3.sal | head -2 | tr -d '\r' | paste -sd '|')"; fi
else ko "disco.sh (oficina): $(tail -n 2 $V/disco.txt)"; fi
}
