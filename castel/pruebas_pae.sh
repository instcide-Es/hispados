# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_pae.sh - la parte 92 (SOLO=pae) de pruebas.sh, que lee este
# archivo («.»): (PAE, 0.8.31) Hispa-Pentium usa la memoria de encima de los
# 4 GB con la paginación de PAE (paginas.cas, marcos.cas; docs/PENTIUM.md,
# «La memoria de encima de los 4 GB: PAE»); con los ayudantes de pruebas.sh
# (ok, ko, mira) y sus carpetas ($AQUI, $P).
#
# Con QEMU (i440fx, por la BIOS y multiboot; QEMU deja 3 GB debajo de los
# 4 GB y lo demás encima):
#   1. -m 4096 y -m 8192 con un procesador con PAE y NX («-cpu qemu32,+nx»):
#      «PAE: sí, con NX», la memoria de encima de los 4 GB vista y usada (dos
#      PRUEBA.BIN «llena» que escriben, releen y vuelven a releer con el
#      patrón contrario; casi todas sus páginas, encima de los 4 GB), el
#      programa que se carga en marcos superiores (su código copiado por la
#      ventana) y que corre bien, los procesos que acaban y devuelven toda la
#      memoria, el DMA del disco en la memoria baja, el núcleo sano;
#   2. NX: un programa que ejecuta en su pila se acaba con un fallo de
#      página («ejecución, NX») y el intérprete sigue; con «sinnx», o con un
#      procesador sin NX, la pila se ejecuta como siempre;
#   3. «come» con PAE: un programa se come lo que le dejan (el tope) y, al
#      acabar, todo vuelve;
#   4. sin PAE: «-cpu pentium» (no la tiene; QEMU no le da más de 4 GB: con
#      -m 3072), «sinpae» y «termo» (-m 6144): como hasta ahora (3 GB, o 1 GB
#      con «termo»), y «llena» sigue bien;
#   5. por UEFI (OVMF de 64 bits, q35, -m 6G; solo como root: usb.sh hace la
#      memoria USB): PAE y la memoria superior también por multiboot2;
#   6. (P-1) con 2 y 3 GB (nada encima de los 4 GB) PAE no se enciende: la
#      paginación de siempre, igual que con «sinpae»; con «conpae», sí.

# una máquina: $1 nombre, $2 MB, $3 ARRANQUE, $4 QEMU_MAS; lo demás, las órdenes
pae_maquina() {
  local n=$1 m=$2 a=$3 q=$4
  shift 4
  ARRANQUE=$a QEMU_MAS="$q" MEMORIA=$m DISCO=$K/d.img $AQUI/nucleo32/probar.sh "" "$@" > $K/$n.sal 2>&1
  tr -d '\r' < $K/$n.sal > $K/$n.txt
  S=$K/$n.txt
}

# lo de siempre al final de cada máquina: el DMA abajo, el montón sano, nada parado
pae_sano() {
  local que=$1 t d
  t=$(sed -n 's/^dma: ide: tabla 0x\([0-9A-F]*\), datos 0x\([0-9A-F]*\) .*/\1/p' $S | head -1)
  d=$(sed -n 's/^dma: ide: tabla 0x\([0-9A-F]*\), datos 0x\([0-9A-F]*\) .*/\2/p' $S | head -1)
  if [ -n "$t" ] && [ -n "$d" ] && [ $((16#$t)) -gt 0 ] && [ $((16#$t)) -lt $((0x40000000)) ] && [ $((16#$d)) -gt 0 ] && [ $((16#$d)) -lt $((0x40000000)) ]; then
    ok "($que) el DMA del IDE sigue en la memoria baja (tabla 0x$t, datos 0x$d)"
  else ko "($que) dma: $(grep -m2 '^dma:' $S | tr '\n' '|')"; fi
  mira "($que) el núcleo, sano" "^montón: 3000 vueltas de reservar y liberar (y [0-9]* al final), 0 fallos$"
  grep -q "El núcleo se para" $S && ko "($que) el núcleo se ha parado: $(grep -m2 -B2 'se para' $S | tr '\n' '|')"
}

# «llena A B»: los dos, bien; y cuántas páginas encima de los 4 GB (a pae_s1 y pae_s2)
pae_llena() {
  local que=$1 l1=$2 l2=$3 r1 r2 libres0 libres1
  r1=$(grep -m1 "^llena: $l1 MB de $l1 escritos (.*); releídos: 0 palabras mal$" $S)
  if [ "$l1" = "$l2" ]; then r2=$(grep "^llena: $l2 MB de $l2 escritos (.*); releídos: 0 palabras mal$" $S | sed -n 2p)
  else r2=$(grep -m1 "^llena: $l2 MB de $l2 escritos (.*); releídos: 0 palabras mal$" $S); fi
  if [ -n "$r1" ] && [ -n "$r2" ] && [ "$(grep -c '^llena: [0-9]* páginas encima de los 4 GB; con el patrón contrario: 0 palabras mal$' $S)" = 2 ] \
     && [ "$(grep -c '^llena: al acabar, mis [0-9]* MB otra vez: 0 palabras mal;' $S)" = 2 ]; then
    ok "($que) dos programas a la vez, $l1 + $l2 MB: escritos, releídos, con el patrón contrario y releídos otra vez tras el otro, ni una palabra mal"
  else ko "($que) llena: $(grep -m6 '^llena:\|SIN_MEMORIA\|se para\|excepción' $S | tr '\n' '|')"; fi
  pae_s1=$(grep '^llena: [0-9]* páginas encima de los 4 GB' $S | sed -n '1s/^llena: \([0-9]*\) .*/\1/p')
  pae_s2=$(grep '^llena: [0-9]* páginas encima de los 4 GB' $S | sed -n '2s/^llena: \([0-9]*\) .*/\1/p')
  libres0=$(sed -n 's/^Memoria: [0-9]* K en total, \([0-9]*\) K libres.*/\1/p' $S | sed -n 1p)
  libres1=$(sed -n 's/^Memoria: [0-9]* K en total, \([0-9]*\) K libres.*/\1/p' $S | sed -n 2p)
  if [ -n "$libres0" ] && [ "$libres0" = "$libres1" ]; then ok "($que) al acabar los dos, toda la memoria vuelve: $libres0 K libres antes y después"
  else ko "($que) la memoria libre antes y después: ${libres0:-?} K / ${libres1:-?} K"; fi
}

parte_pae() {
echo "== (0.8.31) Hispa-Pentium: la memoria de encima de los 4 GB, con PAE =="
local K=$P/pae S cache0=${CACHE_NUCLEO:-} pae_s1 pae_s2 tot quiere sup
# (MEM-1) con MEMORIA=… en la batería, aquí los QEMU de verdad: esta parte prueba sus tamaños
local -x PATH=$PATH_SIN_MEMORIA
rm -rf $K; mkdir -p $K/cache
export MTOOLS_SKIP_CHECK=1
export CACHE_NUCLEO=$K/cache
$AQUI/nucleo32/disco.sh $K/d.img 16 > $K/disco.txt 2>&1 || { ko "no se puede hacer el disco de prueba: $(tail -n 1 $K/disco.txt)"; return; }

# 1 y 2. con PAE y NX: 4 GB (1 GB encima) y 8 GB (5 GB encima)
for caso in "4096 1024 1500 1500" "8192 5120 1600 1600"; do
  set -- $caso
  local m=$1 encima=$2 l1=$3 l2=$4
  pae_maquina m$m $m "" "-cpu qemu32,+nx" memoria paginas ordenes mem "prueba llena $l1 $l2" ":hasta 2400 2 llena: al acabar" mem "prueba pilaejecuta" ":hasta 60 1 excepción 14" mem salir dma memoria monton apagar
  mira "(-m $m, PAE y NX) arranca con PAE y NX y ve los $m MB ($encima encima de los 4 GB)" "^memoria: $m MB, [0-9]* marcos libres; paginación activa" \
    "^paginación: PAE: sí, con NX$" "^memoria superior (encima de 4 GB, con PAE): $encima MB, [0-9]* marcos libres (para los programas)$" "^  PAE: sí, con NX$" \
    "^  límites del asa (mapear_64, marco_de): bien$" \
    "^PAE: sí, con NX. Encima de los 4 GB: $encima MB ([0-9]* MB libres).$"
  pae_llena "-m $m" $l1 $l2
  tot=$(( ${pae_s1:-0} + ${pae_s2:-0} ))
  # lo superior se da primero: lo que piden (o lo que hay encima), casi todo de ahí
  quiere=$(( (l1 + l2) * 256 )); sup=$(( encima * 256 ))
  [ $sup -lt $quiere ] && quiere=$sup
  if [ $tot -ge $(( quiere * 95 / 100 )) ]; then ok "(-m $m) sus páginas están encima de los 4 GB: ${pae_s1:-?} + ${pae_s2:-?} (de $quiere posibles)"
  else ko "(-m $m) pocas páginas encima de los 4 GB: ${pae_s1:-?} + ${pae_s2:-?} (se esperaban unas $quiere)"; fi
  grep -q "^marcos superiores (encima de 4 GB): [0-9]* libres de [0-9]* ([1-9][0-9]* dados hasta ahora)$" $S \
    && ok "(-m $m) la orden «memoria» de la semilla: $(grep -m1 '^marcos superiores' $S)" || ko "(-m $m) «memoria» no dice los marcos superiores: $(grep -m2 '^marcos' $S | tr '\n' '|')"
  # NX: la pila no se ejecuta; el programa se acaba y el intérprete sigue (el tercer MEM)
  if grep -q "^pilaejecuta: llamo al código de la pila, en 0xBF" $S && grep -q "excepción 14: fallo de página en 0xBF[0-9A-F]* (ejecución, NX, anillo 3, protección)" $S \
     && ! grep -q "^pilaejecuta: la pila se ha ejecutado" $S && [ "$(grep -c '^Memoria: [0-9]* K en total' $S)" -ge 3 ]; then
    ok "(-m $m, NX) un programa que ejecuta en su pila se acaba con un fallo de página (ejecución, NX) y el intérprete sigue"
  else ko "(-m $m, NX) pilaejecuta: $(grep -m3 '^pilaejecuta\|excepción 14' $S | tr '\n' '|')"; fi
  pae_sano "-m $m"
done

# 2b. sin NX (el procesador no lo tiene, y con «sinnx»): la pila se ejecuta, como siempre
for caso in "sinnxcpu|-cpu qemu32,-nx||sí" "sinnx|-cpu qemu32,+nx|sinnx|sí"; do
  IFS='|' read -r n q a pae <<< "$caso"
  pae_maquina $n 6144 "$a" "$q" ordenes mem "prueba pilaejecuta" ":hasta 60 1 pilaejecuta: la pila" salir dma monton apagar
  mira "(-m 6144, $n) PAE sin NX: la pila se ejecuta como siempre" "^paginación: PAE: $pae$" "^memoria: 6144 MB, " "^pilaejecuta: la pila se ha ejecutado (sin NX): 0x12345678$"
  pae_sano "$n"
done

# 3. «come» con PAE: el tope de un programa (su zona: 2 GB) y, al acabar, todo vuelve
pae_maquina come 6144 "" "-cpu qemu32,+nx" ordenes mem "prueba come" ":hasta 900 1 come: me han dado" mem salir dma monton apagar
local c0 c1 cp
c0=$(sed -n 's/^Memoria: [0-9]* K en total, \([0-9]*\) K libres.*/\1/p' $S | sed -n 1p)
c1=$(sed -n 's/^Memoria: [0-9]* K en total, \([0-9]*\) K libres.*/\1/p' $S | sed -n 2p)
cp=$(sed -n 's/^come: me han dado \([0-9]*\) páginas; .*/\1/p' $S | head -1)
if [ -n "$cp" ] && [ "$cp" -gt $((1800 * 256)) ] && [ -n "$c0" ] && [ "$c0" = "$c1" ]; then
  ok "(-m 6144, come) un programa se come $((cp / 256)) MB (su zona entera) y al acabar vuelven todos: $c0 K libres antes y después"
else ko "(-m 6144, come) le dan ${cp:-?} páginas; libres antes y después ${c0:-?} / ${c1:-?}: $(grep -m2 '^come\|se para' $S | tr '\n' '|')"; fi
pae_sano "come"

# 4. sin PAE: como hasta ahora
pae_maquina pentium 3072 "" "-cpu pentium" memoria ordenes mem "prueba llena 1200 1100" ":hasta 2400 2 llena: al acabar" mem salir dma memoria monton apagar
mira "(-m 3072, -cpu pentium) sin PAE en el procesador: 3 GB, como hasta ahora" "^memoria: 3072 MB, [0-9]* marcos libres; paginación activa" \
  "^paginación: PAE: no (el procesador no la tiene)$" "^PAE: no (el procesador no la tiene).$" "^memoria alta: de 0x40000000 a 0x[0-9A-F]*, [0-9]* marcos libres (para los programas)$"
grep -q "^memoria superior\|^marcos superiores" $S && ko "(-cpu pentium) dice memoria superior sin PAE"
pae_llena "-cpu pentium" 1200 1100
[ "${pae_s1:-x}" = 0 ] && [ "${pae_s2:-x}" = 0 ] && ok "(-cpu pentium) ninguna página encima de los 4 GB" || ko "(-cpu pentium) páginas encima de los 4 GB sin PAE: ${pae_s1:-?} ${pae_s2:-?}"
pae_sano "-cpu pentium"
for w in sinpae termo; do
  pae_maquina $w 6144 $w "-cpu qemu32,+nx" memoria ordenes mem salir dma monton apagar
  if [ $w = termo ]; then
    mira "(-m 6144, «termo») el Termómetro: sin PAE y 1 GB, como antes" "^memoria: 1024 MB, " "^paginación: PAE: no (la tiene el procesador; «sinpae» o «termo»)$"
  else
    mira "(-m 6144, «sinpae») sin PAE: 3 GB, como hasta ahora" "^memoria: 3072 MB, " "^paginación: PAE: no (la tiene el procesador; «sinpae» o «termo»)$" "^PAE: no (el procesador la tiene: «sinpae»).$"
  fi
  grep -q "^memoria superior" $S && ko "(«$w») dice memoria superior"
  pae_sano "$w"
done

# 6. (P-1) sin memoria encima de los 4 GB (2 y 3 GB), PAE no se enciende
# aunque el procesador la tenga: la paginación de siempre, igual que con
# «sinpae» (las mismas tablas, la misma memoria; el Termómetro con su
# ventana); con «conpae», PAE a mano; «sinpae» manda sobre «conpae»
local m1 c
for m1 in 2048 3072; do
  pae_maquina p1s$m1 $m1 sinpae "-cpu qemu32,+nx" memoria paginas ordenes mem salir dma monton apagar
  grep -E '^memoria: [0-9]+ MB, |^memoria alta: |^  identidad: |^memoria: se usan [0-9]+ MB ' $S | sed 's/; libres ahora.*//' > $K/p1s$m1.lin
  pae_maquina p1$m1 $m1 "" "-cpu qemu32,+nx" memoria paginas ordenes mem salir dma monton apagar
  mira "(-m $m1, P-1) sin memoria encima de los 4 GB: sin PAE aunque el procesador la tenga, y lo dice" "^memoria: $m1 MB, " \
    "^paginación: PAE: no, no hay memoria por encima de 4 GB (conpae para forzarlo)$" "^  PAE: no, no hay memoria por encima de 4 GB" \
    "^PAE: no, no hay memoria por encima de los 4 GB («conpae» para forzarlo).$"
  grep -E '^memoria: [0-9]+ MB, |^memoria alta: |^  identidad: |^memoria: se usan [0-9]+ MB ' $S | sed 's/; libres ahora.*//' > $K/p1$m1.lin
  if [ -s $K/p1$m1.lin ] && [ "$(wc -l < $K/p1$m1.lin)" -ge 3 ] && cmp -s $K/p1$m1.lin $K/p1s$m1.lin; then
    ok "(-m $m1, P-1) la paginación y la memoria, igual que con «sinpae» (la de siempre): $(grep -m1 '^  identidad' $K/p1$m1.lin | sed 's/^ *//')"
  else ko "(-m $m1, P-1) distinto de «sinpae»: $(diff $K/p1s$m1.lin $K/p1$m1.lin | tr '\n' '|')"; fi
  grep -q "^memoria superior\|^marcos superiores" $S && ko "(-m $m1, P-1) dice memoria superior sin PAE"
  pae_sano "-m $m1, P-1"
done
for c in "conpae|PAE: sí, con NX" "conpae sinpae|PAE: no (la tiene el procesador; «sinpae» o «termo»)"; do
  pae_maquina p1c 2048 "${c%%|*}" "-cpu qemu32,+nx" memoria paginas ordenes mem "prueba llena 600 500" ":hasta 900 2 llena: al acabar" mem salir dma monton apagar
  mira "(-m 2048, «${c%%|*}») ${c#*|}" "^memoria: 2048 MB, " "^paginación: ${c#*|}$"
  [ "${c%%|*}" = conpae ] && pae_llena "-m 2048, conpae" 600 500
  pae_sano "-m 2048, ${c%%|*}"
done

# 5. por UEFI (OVMF de 64 bits): la memoria USB de usb.sh, -m 6G
if [ "$(id -u)" = 0 ] && [ -f /usr/lib/grub/x86_64-efi/multiboot2.mod ] && [ -f /usr/share/OVMF/OVMF_CODE_4M.fd ] && command -v qemu-system-x86_64 > /dev/null; then
  if bash $AQUI/nucleo32/usb.sh $K/usb.img > $K/usb.txt 2>&1; then
    cp /usr/share/OVMF/OVMF_VARS_4M.fd $K/vars.fd
    rm -f $K/mon
    qemu-system-x86_64 -machine q35 -m 6G -fw_cfg name=opt/ovmf/X-PciMmio64Mb,string=0 -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
      -drive if=pflash,format=raw,file=$K/vars.fd -drive file=$K/usb.img,format=raw,if=ide,index=0 -display none -monitor unix:$K/mon,server,nowait -serial file:$K/uefi.sal > /dev/null 2>&1 &
    QPID=$!
    for ((i = 0; i < 240; i++)); do grep -a -q '^escritorio: en marcha' $K/uefi.sal 2> /dev/null && break; sleep 0.5; done
    printf 'quit\n' | socat - UNIX-CONNECT:$K/mon > /dev/null 2>&1; wait $QPID 2> /dev/null; QPID=
    tr -d '\r' < $K/uefi.sal | iconv -f CP437 -t UTF-8 > $K/uefi.txt 2> /dev/null
    S=$K/uefi.txt
    mira "(UEFI, OVMF de 64 bits, -m 6G) por multiboot2: PAE con NX y la memoria de encima de los 4 GB, hasta el escritorio" "^paginación: PAE: sí, con NX$" \
      "^memoria superior (encima de 4 GB, con PAE): [1-9][0-9]* MB" "^memoria: PAE: sí, con NX; por encima de los 4 GB se usan [1-9][0-9]* MB" "^escritorio: en marcha"
  else ko "(UEFI) usb.sh no hace la memoria: $(tail -n 2 $K/usb.txt | tr '\n' '|')"; fi
else echo "  (sin ser root, sin GRUB EFI o sin OVMF: sin la prueba por UEFI)"; fi
if [ -n "$cache0" ]; then export CACHE_NUCLEO=$cache0; else unset CACHE_NUCLEO; fi
}
