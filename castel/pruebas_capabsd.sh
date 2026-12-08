# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# pruebas_capabsd.sh - (CAPA-BSD) la parte de pruebas.sh de la capa BSD
# (SOLO=capabsd), que lee este archivo («.»): la función parte_capabsd, con
# los ayudantes de pruebas.sh (ok, ko, mira) y sus carpetas ($AQUI, $P). Se
# puede correr sola: bash castel/pruebas_capabsd.sh (con SIN_QEMU=1, solo lo
# del anfitrión).
#
# La capa BSD (nucleo32/bsd/, bsd/LEEME.md) deja usar en SONIDO.BIN
# controladores de sonido de OpenBSD sin tocarlos, como módulos (.HBD):
#   1. lo traído de fuera (terceros/bsd/): idéntico a lo apuntado en
#      ORIGEN.md (SHA-256) y sin ninguna licencia con la cláusula de la
#      «publicidad» (BSD de 4 cláusulas: no casa con la GPL);
#   2. bsd/hacer.sh hace AUTRI.HBD y AUICH.HBD (ELF de 32 bits reubicables,
#      con su ficha) y no piden a la capa ningún nombre que no tenga;
#   3. en el anfitrión (bsd/prueba/, con ASan): autri.c y ac97.c de OpenBSD
#      contra un ALi M5451 imitado (QEMU no lo tiene): emparejar por 10B9:5451,
#      match y attach, el códec, el anillo, las voces, por dónde va la tarjeta
#      de las tres maneras (leída del aparato, por la cuenta de avisos y por
#      el reloj), callar, sin aparato y con un códec mudo;
#   4. en QEMU, con su AC'97 (8086:2415), lo mismo que la parte del sonido
#      (tonos por la izquierda y por la derecha, dos programas a la vez) con
#      nuestro ac97.c («sonido=nuestro») y con auich de OpenBSD
#      («sonido=solobsd»: la posición por la cuenta de avisos; «sonido=bsdreloj»:
#      por el reloj): suena lo mismo, al mismo nivel, y el Administrador de
#      dispositivos dice quién lleva la tarjeta;
#   5. sin decir nada, con los módulos puestos: manda el nuestro; con
#      «sonido=bsd» y sin módulos: el nuestro; un .HBD roto y uno que pide un
#      nombre que la capa no tiene: no se cargan, se dice, y suena el nuestro.
parte_capabsd() {
echo "== (CAPA-BSD) Hispa-Pentium: la capa BSD (controladores de sonido de OpenBSD sin tocar, como módulos) =="
local Y=$P/capabsd N=$AQUI/nucleo32 R T S n f v b m modo arr
R=$(readlink -f $AQUI/..)
T=$R/terceros/bsd
rm -rf $Y; mkdir -p $Y
export MTOOLS_SKIP_CHECK=1
# ---- 1. lo de fuera: sin tocar y con licencias que valen ----
v=1
while read -r f; do
  n=$(sha256sum < $T/openbsd/b7eb02e1/$f | cut -d' ' -f1)
  grep -q "^| \`$f\` | .* | \`$n\` |$" $T/ORIGEN.md || { v=0; echo "        $f no es el de ORIGEN.md"; }
done < <(cd $T/openbsd/b7eb02e1 && find sys -type f | sort)
if [ $v = 1 ] && [ "$(find $T/openbsd -type f | wc -l)" = "$(grep -c '^| `sys/' $T/ORIGEN.md)" ]; then
  ok "terceros/bsd: los $(find $T/openbsd -type f | wc -l) archivos de OpenBSD, idénticos a los de ORIGEN.md (SHA-256): sin tocar"
else ko "terceros/bsd: algún archivo no es el apuntado en ORIGEN.md (o falta, o sobra)"; fi
if ! grep -rl -i "advertising materials" $T/openbsd $N/bsd/include > /dev/null 2>&1 && ! grep -rL "Redistribution and use in source and binary forms" $T/openbsd | grep -q .; then
  ok "terceros/bsd: todos con su licencia BSD al principio, y ninguno con la cláusula de la «publicidad» (4 cláusulas); en bsd/include, tampoco"
else ko "terceros/bsd: hay un archivo sin licencia BSD o con la cláusula de la publicidad: $(grep -rl -i 'advertising materials' $T/openbsd $N/bsd/include | head -3)"; fi
# ---- 2. los módulos ----
if bash $N/bsd/hacer.sh $Y > $Y/hacer.txt 2>&1 && [ -s $Y/AUTRI.HBD ] && [ -s $Y/AUICH.HBD ]; then
  ok "bsd/hacer.sh: AUTRI.HBD ($(stat -c %s $Y/AUTRI.HBD) octetos) y AUICH.HBD ($(stat -c %s $Y/AUICH.HBD)), con autri.c, auich.c y ac97.c de OpenBSD tal cual; no piden a la capa ningún nombre que no tenga"
else ko "bsd/hacer.sh falla: $(tail -n 3 $Y/hacer.txt)"; fi
if [ "$(readelf -h $Y/AUTRI.HBD 2> /dev/null | grep -c 'REL (Relocatable file)\|Intel 80386\|ELF32')" = 3 ] && readelf -S $Y/AUTRI.HBD | grep -q '\.hispa\.modulo' \
   && [ -z "$(readelf -r $Y/AUTRI.HBD $Y/AUICH.HBD | awk '$3 ~ /^R_386_/ { print $3 }' | sort -u | grep -v -x 'R_386_32\|R_386_PC32\|R_386_PLT32')" ] \
   && strings $Y/AUTRI.HBD | grep -q "^OpenBSD b7eb02e1 sys/dev/pci/autri.c" && strings $Y/AUICH.HBD | grep -q "^BSD-2-Clause$"; then
  ok "un .HBD: ELF de 32 bits (i386) reubicable, con su ficha en «.hispa.modulo» (de dónde viene y su licencia) y solo reubicaciones de las que el cargador lleva (R_386_32, R_386_PC32 y R_386_PLT32)"
else ko "un .HBD no es como se espera: $(readelf -h $Y/AUTRI.HBD 2>&1 | grep 'Type\|Machine' | tr '\n' ' ')"; fi
# ---- 3. en el anfitrión, contra un M5451 imitado ----
if bash $N/bsd/prueba/hacer.sh $Y/anf > $Y/anf.txt 2>&1; then
  for modo in aparato:31 cuenta:29 reloj:33; do
    m=${modo%%:*}
    $Y/anf/prueba_autri $m > $Y/anf-$m.txt 2>&1
    b=$(grep -c "^  OK" $Y/anf-$m.txt); f=$(grep -c "^  FAIL\|runtime error\|AddressSanitizer" $Y/anf-$m.txt)
    if [ "$f" = 0 ] && [ "$b" -ge ${modo##*:} ]; then
      ok "autri.c y ac97.c de OpenBSD contra un ALi M5451 imitado (anfitrión, con ASan), la posición «$m»: $b comprobaciones bien"
    else ko "autri en el anfitrión («$m»): $b bien, $f mal:"; grep "FAIL\|ERROR\|runtime" $Y/anf-$m.txt | head -6 | sed 's/^/        /'; fi
  done
else ko "bsd/prueba/hacer.sh no compila: $(grep -m3 'error' $Y/anf.txt)"; fi
[ -n "${SIN_QEMU:-}" ] && return
# ---- 4 y 5. en QEMU, con su AC'97 ----
if ! bash $N/sonido/hacer.sh $Y > $Y/sonido.txt 2>&1; then ko "nucleo32/sonido/hacer.sh no hace SONIDO.BIN: $(tail -n 2 $Y/sonido.txt)"; return; fi
ok "SONIDO.BIN ($(stat -c %s $Y/SONIDO.BIN) octetos) se hace con la capa dentro (y sin ningún controlador de BSD dentro: son módulos)"
python3 -I $AQUI/ccastel.py $N/semilla.cas -o $Y/semilla.asm > $Y/cc.txt 2>&1 && nice nasm -f bin $Y/semilla.asm -o $Y/SEMILLA.BIN \
  || { ko "el núcleo no compila: $(tail -n 2 $Y/cc.txt)"; return; }
for f in uordenes:ORDENES udisposi:DISPOSIT; do
  python3 -I $AQUI/ccastel.py $N/${f%%:*}.cas -o $Y/${f%%:*}.asm > /dev/null && nasm -f bin $Y/${f%%:*}.asm -o $Y/${f##*:}.BIN
done
# un .HBD roto (la cabecera de uno bueno y basura detrás) y uno que pide un
# nombre que la capa no tiene (con la ficha de auich: 8086:2415)
mkdir -p $Y/malos $Y/falta
{ head -c 3000 $Y/AUICH.HBD; head -c 20000 /dev/urandom; } > $Y/malos/ROTO.HBD
head -c 100 $Y/AUICH.HBD > $Y/malos/CORTO.HBD
printf 'extern int no_esta_en_la_capa(int);\nint falta_algo(int a) { return no_esta_en_la_capa(a); }\n' > $Y/falta/falta.c
( cd $R && gcc -m32 -march=i586 -O2 -ffreestanding -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables -fno-builtin -fno-common -c $Y/falta/falta.c -o $Y/falta/falta.o \
  && ld -m elf_i386 -r -o $Y/falta/FALTA.HBD build/bsd-pentium/auich.o $Y/falta/falta.o ) > $Y/falta/cc.txt 2>&1
local SIS=$Y/SONIDO.BIN,$Y/INICIO.WAV,$Y/APAGAR.WAV,$Y/AVISO.WAV,$Y/ERROR.WAV
local BSD=$Y/AUICH.HBD,$Y/AUTRI.HBD
cumple() {
  local a=$1 n=$2 e=$3 q=$4 l; shift 4
  l=$(grep "^ráfaga $n " $a)
  if [ -n "$l" ] && echo "$l" | awk "$@" "{ ini=\$3; fin=\$4; dura=\$5; hz=\$6; izq=\$7; der=\$8; cortes=\$9; for (i = 10; i <= NF; i++) { split(\$i, x, \"=\"); f[i - 9] = x[2] + 0 } } END { exit !($e) }"
  then ok "$q"; else ko "$q: ${l:-no hay esa ráfaga} (se esperaba $e)"; sed 's/^/        /' $a | head -10; fi
}
campo() { grep "^ráfaga $2 " $1 | awk -v c=$3 '{ print $c }'; }
# sesion NOMBRE "lo del arranque" MÓDULOS_DE_MÁS: los mismos tonos que la parte del sonido
sesion() {
  local n=$1 arr=$2 mas=$3
  rm -f "${Y:?}/$n.wav"
  MODULOS=$Y/ORDENES.BIN,$Y/DISPOSIT.BIN,$SIS${mas:+,$mas} ARRANQUE="ordenes $arr" QEMU_MAS="-audiodev wav,id=snd0,path=$Y/$n.wav -device AC97,audiodev=snd0" \
    nice $N/probar.sh $Y/SEMILLA.BIN "sonido" ":pausa 2" "sonido /tono 440 1200 I" ":pausa 1" "sonido /tono 660 1200 D" ":pausa 1" "sonido /tono 523 6000 /suelto" ":pausa 1" \
    "sonido /tono 1000 1500" ":pausa 6" "sonido" "disposit /informe" ":pausa 6" > $Y/$n.sal 2>&1
  tr -d '\r' < $Y/$n.sal > $Y/$n.txt
  python3 -I $N/sonido/oye.py $Y/$n.wav 523,1000 > $Y/$n.oye 2>&1
  S=$Y/$n.txt
}
suena() {   # NOMBRE quién: los tres sonidos, enteros y sin cortes
  local n=$1 q=$2 r0
  r0=$(campo $Y/$n.oye 0 7); r0=${r0:-1}
  cumple $Y/$n.oye 0 'hz >= 420 && hz <= 460 && dura >= 1100 && dura <= 1400 && izq > 3000 && der < 200 && cortes == 0' "$q: «SONIDO /TONO 440 1200 I»: 440 Hz, 1,2 s, solo por la izquierda y sin cortes"
  cumple $Y/$n.oye 1 'hz >= 630 && hz <= 690 && dura >= 1100 && dura <= 1400 && der > 3000 && izq < 200 && cortes == 0' "$q: «/TONO 660 1200 D»: 660 Hz, solo por la derecha y sin cortes"
  cumple $Y/$n.oye 2 'dura >= 5500 && dura <= 6800 && f[1] > 0.6 * r0 && f[2] > 0.6 * r0 && izq > 1.6 * r0 && cortes == 0' "$q: dos programas a la vez (523 Hz 6 s y 1.000 Hz encima): los dos se oyen y se suman, sin cortes" -v r0=$r0
  if [ "$(grep -c '^ráfaga' $Y/$n.oye)" = 3 ]; then ok "$q: ni una ráfaga de más"; else ko "$q: $(grep -c '^ráfaga' $Y/$n.oye) ráfagas (se esperaban 3)"; fi
  if ! grep -a -q "excepción\|\*\*\*\|panic" $Y/$n.txt; then ok "$q: ni una excepción, ni una queja del núcleo, ni un «panic» del controlador"
  else ko "$q: hay quejas:"; grep -a "excepción\|\*\*\*\|panic" $Y/$n.txt | head -4 | sed 's/^/        /'; fi
}
# 4a. el nuestro
sesion nuestro "sonido=nuestro" $BSD
mira "«sonido=nuestro» (con los módulos de BSD puestos): la tarjeta la lleva nuestro ac97.c, y los módulos ni se miran" "^Tarjeta:   Intel AC'97 (ICH) (AC'97)$" "^Códec:     SigmaTel STAC9700$"
if grep -a -q "sonido: bsd:" $S; then ko "con «sonido=nuestro» se ha tocado la capa BSD"; else ok "con «sonido=nuestro», la capa BSD no hace nada"; fi
suena nuestro "nuestro ac97.c"
# 4b. auich de OpenBSD, la posición por la cuenta de avisos
sesion bsd "sonido=solobsd" $BSD
mira "«sonido=solobsd»: la capa encuentra los dos módulos, empareja AUICH.HBD con el 8086:2415 (AUTRI.HBD ni se carga), lo carga, y match y attach de OpenBSD van" \
  "^sonido: bsd: 2 controladores de BSD instalados" "^sonido: bsd: capa: M:.*AUICH\.HBD: [0-9]* K en [0-9a-f]*$" \
  "^sonido: bsd: capa: cargado el controlador auich (OpenBSD b7eb02e1 sys/dev/pci/auich.c + sys/dev/ic/ac97.c; BSD-2-Clause)$" \
  "^sonido: bsd: auich0 at pci0 dev [0-9]* function 0 (8086:2415): irq [0-9]* (por sondeo), ICH$" "^sonido: bsd: ac97: codec id 0x83847600 (SigmaTel STAC9700)$"
if grep -a -q "AUTRI\.HBD: [0-9]* K en" $S; then ko "se ha cargado AUTRI.HBD sin que haya un aparato suyo"; else ok "AUTRI.HBD (que no tiene aparato en QEMU) no se carga: solo se lee su ficha"; fi
mira "y la orden SONIDO dice quién lleva la tarjeta y cómo sabe por dónde va" "^Tarjeta:   Driver de BSD «auich» (8086:2415) (AC'97)$" "^Códec:     0x83847600 (SigmaTel STAC9700)$" \
  "^Salida:    altavoces; 48000 Hz, 16 bits, estéreo$" "^Detalle:   driver de BSD auich (capa BSD); 48000 Hz; posición por la cuenta de avisos$"
mira "el Administrador de dispositivos: la tarjeta de sonido, con controlador (SONIDO.BIN) y el códec que ha leído el AC'97 de BSD" \
  "^       Detalle: 0x83847600 (SigmaTel STAC9700); por los altavoces, a 48000 Hz$" "^       Controlador: SONIDO.BIN (un servicio del anillo 3)$"
suena bsd "auich de OpenBSD (por la cuenta)"
# los niveles, iguales a los del nuestro (el mezclador del códec, igual de abierto)
for n in 0:7 1:8 2:7; do
  v=$(campo $Y/nuestro.oye ${n%%:*} ${n##*:}); b=$(campo $Y/bsd.oye ${n%%:*} ${n##*:})
  if [ -n "$v" ] && [ -n "$b" ] && [ "$v" -gt 1000 ] && awk -v a=$v -v b=$b 'BEGIN { exit !(b >= a * 0.95 && b <= a * 1.05) }'; then ok "el sonido ${n%%:*} sale al mismo nivel con el nuestro ($v) que con el de BSD ($b)"
  else ko "el sonido ${n%%:*} no sale al mismo nivel: el nuestro $v, el de BSD $b"; fi
done
# 4c. auich, la posición por el reloj
sesion reloj "sonido=bsdreloj" $BSD
mira "«sonido=bsdreloj»: lo mismo, pero por dónde va la tarjeta lo lleva el reloj (un aviso por vuelta del anillo)" \
  "^Detalle:   driver de BSD auich (capa BSD); 48000 Hz; posición por el reloj$" "bloque de 65536 octetos; la posición, por el reloj$"
suena reloj "auich de OpenBSD (por el reloj)"
# 5a. sin decir nada, con los módulos: el nuestro
sesion nada "" $BSD
mira "sin «sonido=»: primero los nuestros (la tarjeta la lleva nuestro ac97.c aunque haya módulos de BSD)" "^Tarjeta:   Intel AC'97 (ICH) (AC'97)$"
# 5b. «sonido=bsd» sin módulos: el nuestro
sesion sinmod "sonido=bsd" ""
mira "«sonido=bsd» sin ningún módulo instalado: la lleva el nuestro" "^Tarjeta:   Intel AC'97 (ICH) (AC'97)$"
if grep -a -q "excepción\|\*\*\*" $S; then ko "«sonido=bsd» sin módulos: el núcleo se queja"; else ok "«sonido=bsd» sin módulos: ni una queja"; fi
# 5c. módulos que no valen: uno roto, uno cortado y uno que pide un nombre que no hay
sesion malos "sonido=bsd" $Y/malos/ROTO.HBD,$Y/malos/CORTO.HBD,$Y/falta/FALTA.HBD
mira "un .HBD roto y uno cortado: se dice que no valen, y no pasa nada" "^sonido: bsd: capa: M:.*ROTO\.HBD no es un modulo de controlador que valga$" "^sonido: bsd: capa: M:.*CORTO\.HBD no es un modulo de controlador que valga$"
mira "un .HBD que pide un nombre que la capa no tiene: no se carga, y se dice cuál falta" "^sonido: bsd: capa: auich pide «no_esta_en_la_capa», que la capa no tiene$" \
  "^sonido: bsd: capa: el controlador auich (M:.*FALTA\.HBD) no se ha podido cargar$"
mira "y entonces la tarjeta la lleva el nuestro («sonido=bsd»: si los de BSD no pueden, los nuestros)" "^Tarjeta:   Intel AC'97 (ICH) (AC'97)$"
cumple $Y/malos.oye 0 'dura >= 1100 && dura <= 1400 && izq > 3000 && der < 200' "y suena"
if grep -a -q "excepción\|\*\*\*" $S; then ko "con módulos que no valen, el núcleo se queja"; else ok "con módulos que no valen: ni una excepción ni una queja del núcleo"; fi
}

# sola: bash castel/pruebas_capabsd.sh
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
  set -u
  AQUI=$(dirname "$(readlink -f "$0")")
  P=${PRUEBAS_DIR:-$(mktemp -d)}; G=${CAPTURAS:-$P/capturas}; mkdir -p $G
  nok=0; fail=0
  ok() { echo "  OK   $1"; nok=$((nok + 1)); }
  ko() { echo "  FAIL $1"; fail=$((fail + 1)); }
  mira() { local que=$1 l; shift; for l in "$@"; do if ! grep -a -q -- "$l" $S; then ko "$que: falta «$l»"; return; fi; done; ok "$que"; }
  parte_capabsd
  echo "== La capa BSD: $nok bien, $fail mal (en $P) =="
  [ $fail = 0 ]
fi
