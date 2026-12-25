# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_memoria.sh - la parte 88 (SOLO=memoria) de pruebas.sh, que lee este
# archivo («.»): (MEMORIA ALTA, 0.8.31) Hispa-Pentium usa la memoria de
# encima de 1 GB (hasta lo que cabe debajo de los 4 GB, en 32 bits y sin
# PAE: marcos.cas y la ventana de paginas.cas); con los ayudantes de
# pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# Con QEMU (i440fx) y -m 256, 1024, 2048, 3072, 3584, 4096 y 8192 (QEMU deja
# 3 GB debajo de los 4 GB y el resto encima, en el E820; (PAE) con PAE, que
# el qemu32 de QEMU tiene, se usa también: la parte 92, pruebas_pae.sh):
#   1. la memoria vista al arrancar («memoria: N MB») y la alta («memoria
#      alta: de 0x40000000 a ...», solo con más de 1 GB);
#   2. que se usa de verdad: PRUEBA.BIN «llena N M» pide N MB, los llena con
#      un patrón suyo (su dirección y su número de tarea) y los relee; lanza
#      otro que pide M MB y hace lo mismo, y al volver relee los suyos (entre
#      los dos, más de 1 GB con 2 GB o más): ni una palabra mal, páginas en
#      la memoria alta, y al acabar todos los marcos vuelven;
#   3. que el DMA del disco sigue en la memoria baja (la orden «dma» de la
#      semilla: la tabla y los búferes del IDE, por debajo de límite) y que
#      el disco se sigue leyendo bien después (TYPE LEEME.TXT);
#   4. que el núcleo sigue sano (el montón: 3000 vueltas, 0 fallos);
#   5. con «sinmemoriaalta» (y con «termo», el Termómetro), solo 1 GB, como
#      antes;
#   6. con 64 MB, arranca como siempre (sin memoria alta);
#   7. (MEM-3) las tablas de páginas de un programa que pone una página cada
#      4 MB no bajan la memoria baja de la mitad del suelo, aunque haya alta;
#   8. (MEM-2) GlobalMemoryStatus topado en 0x7FFFFFFF: el arnés de anfitrión
#      «mem» (nucleo32/win32/anfitrion/mem.c, en la parte win32).

parte_memoria() {
echo "== (0.8.31) Hispa-Pentium: la memoria de encima de 1 GB (hasta los 4 GB, sin PAE) =="
local K=$P/memoria S m vista alta llena1 llena2 libres0 libres1 sal cache0=${CACHE_NUCLEO:-}
# (MEM-1) con MEMORIA=… en la batería, aquí los QEMU de verdad: esta parte prueba sus tamaños
local -x PATH=$PATH_SIN_MEMORIA
rm -rf $K; mkdir -p $K/cache
export MTOOLS_SKIP_CHECK=1
# el núcleo y los programas, una vez (CACHE_NUCLEO de probar.sh)
export CACHE_NUCLEO=$K/cache
$AQUI/nucleo32/disco.sh $K/d.img 16 > $K/disco.txt 2>&1 || { ko "no se puede hacer el disco de prueba: $(tail -n 1 $K/disco.txt)"; return; }
# m: los MB de QEMU; vista: lo que tiene que decir; llena1 y llena2: lo que
# piden los dos PRUEBA.BIN (en MB)
# ((PAE) con 3584, 4096 y 8192, el qemu32 de QEMU tiene PAE: también la de encima
# de los 4 GB (la parte 92): QEMU deja 3 GB debajo y lo demás encima)
for caso in "256 256 80 80" "1024 1024 300 300" "2048 2048 700 700" "3072 3072 1200 1100" "3584 3584 1200 1100" "4096 4096 1200 1100" "8192 8192 1200 1100"; do
  set -- $caso; m=$1; vista=$2; llena1=$3; llena2=$4
  sal=$K/m$m.txt
  MEMORIA=$m DISCO=$K/d.img $AQUI/nucleo32/probar.sh "" memoria ordenes mem "prueba llena $llena1 $llena2" ":hasta 1500 2 llena: al acabar" mem "type leeme.txt" "prueba ficha" salir dma memoria monton apagar > $K/m$m.sal 2>&1
  tr -d '\r' < $K/m$m.sal > $sal
  S=$sal
  mira "(-m $m) arranca y ve $vista MB" "^memoria: $vista MB, [0-9]* marcos libres; paginación activa"
  if [ $vista -gt 1024 ]; then
    alta=$(printf '0x%08X' $((vista * 1048576 - 1)))
    if grep -q "^memoria alta: de 0x40000000 a 0x[0-9A-F]*, [0-9]* marcos libres (para los programas)$" $S; then
      ok "(-m $m) la memoria alta: $(grep -m1 '^memoria alta:' $S)"
    else ko "(-m $m) no dice la memoria alta: $(grep -m2 '^memoria' $S | tr '\n' '|')"; fi
  else
    grep -q "^memoria alta:" $S && ko "(-m $m) dice memoria alta con $vista MB" || ok "(-m $m) sin memoria alta (no pasa de 1 GB)"
  fi
  # lo que piden los dos: todo dado, escrito y releído sin una palabra mal
  local l1 l2 a1 a2 total
  l1=$(grep -m1 "^llena: $llena1 MB de $llena1 escritos (.*); releídos: 0 palabras mal$" $S)
  l2=$(grep -m1 "^llena: $llena2 MB de $llena2 escritos (.*); releídos: 0 palabras mal$" $S | tail -1)
  [ $llena1 = $llena2 ] && l2=$(grep "^llena: $llena2 MB de $llena2 escritos (.*); releídos: 0 palabras mal$" $S | sed -n 2p)
  if [ -n "$l1" ] && [ -n "$l2" ] && [ $(grep -c "^llena: al acabar, mis [0-9]* MB otra vez: 0 palabras mal;" $S) = 2 ]; then
    ok "(-m $m) dos programas a la vez, $llena1 + $llena2 MB: escritos, releídos y releídos otra vez tras el otro, ni una palabra mal"
  else ko "(-m $m) llena: $(grep -m4 '^llena:\|SIN_MEMORIA\|se para\|excepción' $S | tr '\n' '|')"; fi
  a1=$(echo "$l1" | sed -n 's/.*(\([0-9]*\) páginas en la memoria alta).*/\1/p')
  a2=$(echo "$l2" | sed -n 's/.*(\([0-9]*\) páginas en la memoria alta).*/\1/p')
  if [ $vista -gt 1024 ]; then
    total=$(( ${a1:-0} + ${a2:-0} ))
    # con más de 1 GB, casi todo lo de los programas sale de la alta (primero la alta)
    if [ $total -ge $(( (llena1 + llena2) * 256 * 9 / 10 )) ] || [ $total -ge $(( (vista - 1024) * 256 * 9 / 10 )) ]; then
      ok "(-m $m) sus páginas están en la memoria alta: $a1 + $a2"
    else ko "(-m $m) pocas páginas en la memoria alta: ${a1:-?} + ${a2:-?}"; fi
  else
    [ "${a1:-x}" = 0 ] && [ "${a2:-x}" = 0 ] && ok "(-m $m) sin memoria alta, 0 páginas en ella" || ko "(-m $m) páginas altas sin memoria alta: ${a1:-?} ${a2:-?}"
  fi
  # al acabar, todos los marcos vuelven (MEM antes y después, en ORDENES)
  libres0=$(sed -n 's/^Memoria: [0-9]* K en total, \([0-9]*\) K libres.*/\1/p' $S | sed -n 1p)
  libres1=$(sed -n 's/^Memoria: [0-9]* K en total, \([0-9]*\) K libres.*/\1/p' $S | sed -n 2p)
  if [ -n "$libres0" ] && [ "$libres0" = "$libres1" ]; then ok "(-m $m) al acabar, toda la memoria vuelve: $libres0 K libres antes y después"
  else ko "(-m $m) la memoria libre antes y después: ${libres0:-?} K / ${libres1:-?} K"; fi
  # el DMA del IDE, en la memoria baja; y el disco, bien
  local t d
  t=$(sed -n 's/^dma: ide: tabla 0x\([0-9A-F]*\), datos 0x\([0-9A-F]*\) .*/\1/p' $S | head -1)
  d=$(sed -n 's/^dma: ide: tabla 0x\([0-9A-F]*\), datos 0x\([0-9A-F]*\) .*/\2/p' $S | head -1)
  if [ -n "$t" ] && [ -n "$d" ] && [ $((16#$t)) -gt 0 ] && [ $((16#$t)) -lt $((0x40000000)) ] && [ $((16#$d)) -gt 0 ] && [ $((16#$d)) -lt $((0x40000000)) ] \
     && grep -a -q "Este archivo est" $S; then
    ok "(-m $m) el DMA del IDE en la memoria baja (tabla 0x$t, datos 0x$d) y el disco se lee bien después"
  else ko "(-m $m) dma: $(grep -m2 '^dma:' $S | tr '\n' '|')"; fi
  # (MEM-4) el SMBIOS, copiado al arrancar: después de llenar la memoria, la ficha del equipo sigue bien
  if grep -q "^ficha: [1-9][0-9]* octetos$" $S && grep -a -q "=QEMU" $S; then ok "(-m $m) (MEM-4) la ficha del equipo (el SMBIOS copiado al arrancar), bien después de llenar la memoria"
  else ko "(-m $m) (MEM-4) la ficha: $(grep -a -m2 -A2 '^ficha:' $S | tr '\n' '|')"; fi
  mira "(-m $m) y el núcleo, sano" "^montón: 3000 vueltas de reservar y liberar (y [0-9]* al final), 0 fallos$"
  grep -q "El núcleo se para\|excepción" $S && ko "(-m $m) el núcleo se ha parado: $(grep -m2 'se para\|excepción' $S | tr '\n' '|')"
done
# «sinmemoriaalta» y «termo»: solo 1 GB, como antes
for w in sinmemoriaalta termo; do
  ARRANQUE=$w MEMORIA=3072 DISCO=$K/d.img $AQUI/nucleo32/probar.sh "" memoria apagar > $K/$w.sal 2>&1
  tr -d '\r' < $K/$w.sal > $K/$w.txt
  S=$K/$w.txt
  if grep -q "^memoria: 1024 MB, [0-9]* marcos libres; paginación activa" $S && ! grep -q "^memoria alta:\|^marcos altos:" $S; then
    ok "(-m 3072, «$w») solo 1 GB, como antes"
  else ko "(-m 3072, «$w»): $(grep -m2 '^memoria' $S | tr '\n' '|')"; fi
done
# (MEM-3 de Claude 1) las tablas de páginas respetan el suelo aunque haya alta: con
# «pruebasuelo» el núcleo deja en la baja la mitad del suelo y 300 marcos; un programa que
# pone una página cada 4 MB (cada una, una tabla de la baja) se queda sin sitio antes de
# bajar de la mitad del suelo (antes: se comía la baja con la alta llena de sitio)
# (RITMO) Con «pruebasuelo» el arranque tarda varios segundos más (el núcleo se queda
# 256 000 marcos uno a uno, y QEMU va sin KVM): probar.sh empieza a teclear al segundo y
# medio, a ciegas, y las órdenes llegaban con el núcleo aún arrancando. Las teclas que
# caían mientras prepara el teclado (prepara_solo_teclado vacía el 8042 con las
# interrupciones tapadas) se perdían: «salir» llegaba como «slir», no se volvía a la
# consola del núcleo, «monton» no corría y la comprobación fallaba con los números de la
# memoria bien (q=4396, k=245, baja=4098: siempre los mismos). Ahora se espera a la
# consola del núcleo antes de teclear, y a que «dispersa» diga lo suyo antes de salir.
ARRANQUE=pruebasuelo MEMORIA=2048 DISCO=$K/d.img $AQUI/nucleo32/probar.sh "" ":hasta 300 1 Escriba " ordenes ":hasta 120 1 Escriba AYUDA" "prueba dispersa" ":hasta 300 1 dispersa: " salir ":hasta 120 1 ha acabado con el c" monton ":hasta 300 1 vueltas de reservar y liberar" apagar > $K/suelo.sal 2>&1
tr -d '\r' < $K/suelo.sal > $K/suelo.txt
S=$K/suelo.txt
local q su k lb
q=$(sed -n 's/^pruebasuelo: quedan \([0-9]*\) marcos libres de la memoria baja (suelo \([0-9]*\))$/\1 \2/p' $S | head -1)
su=${q#* }
k=$(sed -n 's/^dispersa: \([0-9]*\) páginas, una cada 4 MB; quedan \([0-9]*\) marcos libres de la memoria baja$/\1/p' $S | head -1)
lb=$(sed -n 's/^dispersa: \([0-9]*\) páginas, una cada 4 MB; quedan \([0-9]*\) marcos libres de la memoria baja$/\2/p' $S | head -1)
if [ -n "$q" ] && [ -n "$k" ] && [ -n "$lb" ] && [ "$k" -gt 100 ] && [ "$k" -lt 500 ] && [ "$lb" -gt $((su / 2)) ] \
   && grep -q "^montón: 3000 vueltas de reservar y liberar (y [0-9]* al final), 0 fallos$" $S && ! grep -q "El núcleo se para\|excepción" $S; then
  ok "(MEM-3) una página cada 4 MB con la baja casi en el suelo: le dan $k, y en la baja quedan $lb marcos (más de la mitad del suelo, $su / 2)"
else
  # (RITMO) qué es lo que falla: los números de la memoria o lo de alrededor (el montón
  # que no ha corrido, una orden mal tecleada, el núcleo parado)
  local por=
  { [ -n "$q" ] && [ -n "$k" ] && [ -n "$lb" ]; } || por="$por falta un renglón (pruebasuelo o dispersa);"
  [ -n "$k" ] && { [ "$k" -gt 100 ] && [ "$k" -lt 500 ]; } || por="$por k fuera de 101..499;"
  [ -n "$lb" ] && [ -n "$su" ] && [ "$lb" -gt $((su / 2)) ] || por="$por la baja no pasa de la mitad del suelo;"
  grep -q "^montón: 3000 vueltas de reservar y liberar (y [0-9]* al final), 0 fallos$" $S || por="$por el montón no ha corrido o tiene fallos;"
  grep -q "El núcleo se para\|excepción" $S && por="$por el núcleo se para;"
  ko "(MEM-3) dispersa: q=${q:-?} k=${k:-?} baja=${lb:-?}:$por $(grep -m6 '^pruebasuelo\|^dispersa\|se para\|^montón: 3000\|desconocid\|no conozco\|sigue encendido' $S | tr '\n' '|')"
fi
# con poca memoria (64 MB), como siempre
MEMORIA=64 DISCO=$K/d.img $AQUI/nucleo32/probar.sh "" memoria ordenes mem "prueba come" salir monton apagar > $K/m64.sal 2>&1
tr -d '\r' < $K/m64.sal > $K/m64.txt
S=$K/m64.txt
mira "(-m 64) arranca, ve 64 MB y un programa que se come la memoria deja al núcleo su suelo" "^memoria: 64 MB, [0-9]* marcos libres; paginación activa" \
  "^come: me han dado [0-9]* páginas; quedan [0-9]* marcos libres de [0-9]*$" "^montón: 3000 vueltas de reservar y liberar (y [0-9]* al final), 0 fallos$"
if [ -n "$cache0" ]; then export CACHE_NUCLEO=$cache0; else unset CACHE_NUCLEO; fi
}
