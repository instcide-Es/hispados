#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/oficina2/pruebas_facturas.sh [CARPETA]
# Facturas de la Oficina 64 en el anfitrión, con ASan y UBSan (la ventana de
# mentira de oficina/comun/so_anfitrion.c, con guiones; y las órdenes sin
# ventana):
#   1. las cuentas, comprobadas a mano: los cuatro tipos de IVA, el
#      descuento, el recargo de equivalencia, la retención de IRPF y los
#      redondeos (3,333 kg × 1,99 €; 12,5 % de descuento: el medio céntimo);
#   2. el NIF (DNI, NIE y CIF, buenos y malos) y la numeración (auditoría
#      06/12/2026, RD 1619/2012): la factura nace en borrador, sin número;
#      al emitirla, la siguiente de la serie (sin huecos) y la fecha de hoy
#      (FACTURAS_HOY; con el reloj atrasado respecto a la última, no se
#      emite); la fecha de la operación (no posterior a hoy; en el PDF si es
#      otra); lo emitido no se cambia ni se quita (solo el cobro); una
#      rectificativa; un .FAC que no casa no se abre; uno 1 de antes, sin
#      estado, se abre con todas emitidas; se escribe el 2; el 3, no se abre;
#   3. el PDF (qpdf y pdftotext: el total, los NIF, la Ñ; el del borrador,
#      con «BORRADOR» en cada página) y el CSV del libro de facturas
#      emitidas (con «;», la coma decimal y la ñ; sin los borradores);
#   4. la ventana: una factura nueva y sus líneas con el teclado (un producto
#      de la lista y otra escrita a mano, exenta), emitirla (Ctrl+E), que ya
#      no se cambie, guardarla y abrirla otra vez igual; una fecha de antes no
#      se emite; el NIF malo avisa; deshacer y rehacer;
#   5. el guardado automático (5 s), un cierre de golpe y recuperar;
#   6. las capturas (1280 × 800 y 1920 × 1080, claro y oscuro) en
#      CARPETA/cap (y en PNG si hay python3).
# Dice «bien»/«MAL» de cada cosa y acaba con «N bien, M mal». Sin «make -j».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../.." && pwd)
T=${1:-$(mktemp -d)}
mkdir -p "$T"; T=$(cd "$T" && pwd)
rm -rf "$T/cfg" "$T/w" "$T/cap"
mkdir -p "$T/cap" "$T/cfg" "$T/w"
B=$T/bin
nok=0; fail=0
ok() { echo "  bien: $*"; nok=$((nok + 1)); }
ko() { echo "  MAL:  $*"; fail=$((fail + 1)); }
asan() { grep -q "Sanitizer\|runtime error" "$1" && echo " [ASan/UBSan: $(grep -m1 'Sanitizer\|runtime error' "$1")]"; }
echo "== Facturas de la Oficina 64 en el anfitrión (ASan y UBSan) =="
if ! { mkdir -p "$B" && nice "$AQUI/hacer.sh" FACTURAS "$B/FACTURAS" asan; } > "$T/haz.txt" 2>&1; then
  ko "no se compila: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "== Facturas: $nok bien, $fail mal"; exit 1
fi
# ((auditoría 06/12/2026) también los avisos cuyo renglón no dice «facturas»
# pero su «In function ... facturas_libro.c» sí, unas líneas antes)
if grep "facturas" "$T/haz.txt" | grep -q "warning" || grep -B6 "warning" "$T/haz.txt" | grep -q "facturas"; then ko "avisos al compilar: $(grep -m3 warning "$T/haz.txt" | paste -sd '|')"; else ok "se compila sin avisos (-Wall -Wextra): $(tail -1 "$T/haz.txt")"; fi
[ -x "$B/FACTURAS" ] || { ko "no está FACTURAS"; echo "== Facturas: $nok bien, $fail mal"; exit 1; }
export OFI_CARPETA=$T/cfg HOME=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 TZ=CET-1CEST,M3.5.0,M10.5.0/3 ASAN_OPTIONS=detect_leaks=0
# (auditoría 06/12/2026) «hoy» para Facturas (la fecha de expedición es la
# del día en que se emite): fijo, solo en las pruebas; se cambia por orden
# para el reloj atrasado y para emitir otro día
export FACTURAS_HOY=2026-11-22
LOGO=$AQUI/muestras/facturas/logotipo.png
F=$B/FACTURAS
cd "$T/w" || exit 1
"$F" --muestra m.fac "$LOGO" > o.txt 2>&1
# ---- 1. las cuentas ----
t1=$("$F" --totales m.fac 2026-0001 2>&1); t2=$("$F" --totales m.fac 2026-0002 2>&1); t3=$("$F" --totales m.fac 2026-0003 2>&1)
if grep -q "^iva 21: base 216,00 cuota 45,36$" <<< "$t1" && grep -q "^irpf: 32,40$" <<< "$t1" && grep -q "^total: 228,96$" <<< "$t1"; then
  ok "2026-0001: 2 × 120,00 con el 10 % de descuento = 216,00; IVA 21 % 45,36; IRPF 15 % −32,40; total 228,96"
else ko "2026-0001: $(paste -sd '|' <<< "$t1")$(asan o.txt)"; fi
if grep -q "^iva 21: base 120,00 cuota 25,20$" <<< "$t2" && grep -q "^iva 10: base 79,80 cuota 7,98$" <<< "$t2" && grep -q "^iva 4: base 55,50 cuota 2,22$" <<< "$t2" \
   && grep -q "^iva 0: base 60,00 cuota 0,00$" <<< "$t2" && grep -q "^total: 350,70$" <<< "$t2"; then
  ok "2026-0002, los cuatro tipos: 21 % (120,00 → 25,20), 10 % (7 × 12,00 − 5 % = 79,80 → 7,98), 4 % (55,50 → 2,22), exenta (60,00); total 350,70"
else ko "2026-0002: $(paste -sd '|' <<< "$t2")"; fi
if grep -q "^linea 1: 6,63$" <<< "$t3" && grep -q "^linea 2: 161,88$" <<< "$t3" && grep -q "^iva 21: base 6,63 cuota 1,39 recargo 5,2: 0,34$" <<< "$t3" \
   && grep -q "^iva 4: base 161,88 cuota 6,48 recargo 0,5: 0,81$" <<< "$t3" && grep -q "^recargo: 1,15$" <<< "$t3" && grep -q "^total: 177,53$" <<< "$t3"; then
  ok "2026-0003, con recargo de equivalencia y redondeos: 3,333 × 1,99 = 6,63; 10 × 18,50 − 12,5 % = 161,875 → 161,88; recargos 0,34 y 0,81; total 177,53"
else ko "2026-0003: $(paste -sd '|' <<< "$t3")"; fi
# ---- 2. el NIF y la numeración ----
n1=$("$F" --nif 12345678Z); n2=$("$F" --nif X1234567L); n3=$("$F" --nif B12345674); n4=$("$F" --nif "ES B98765431")
n5=$("$F" --nif 12345678A); n6=$("$F" --nif B12345675); n7=$("$F" --nif 1234)
if grep -q "vale$" <<< "$n1$n2$n3$n4" && [ "$(grep -c ': vale$' <<< "$(printf '%s\n' "$n1" "$n2" "$n3" "$n4")")" = 4 ] && grep -q "la letra no cuadra" <<< "$n5" \
   && grep -q "control del CIF no cuadra" <<< "$n6" && grep -q "9 letras" <<< "$n7"; then
  ok "el NIF: 12345678Z, X1234567L, B12345674 y «ES B98765431» valen; 12345678A (la letra), B12345675 (el control) y 1234 no, con su porqué"
else ko "el NIF: $n1 | $n2 | $n3 | $n4 | $n5 | $n6 | $n7"; fi
# (auditoría 06/12/2026) RD 1619/2012, art. 6: la factura nace en borrador
# (sin número) y el número se le pone al emitirla; antes, --nueva daba ya el
# número (2026-0004), se quitaba «la última» y una fecha de antes solo se
# avisaba. Ahora: --nueva da «Borrador N»; ninguna emitida se quita (ni la
# última); un borrador sí, sin dejar hueco.
# (auditoría 06/12/2026, las fechas) la fecha de la factura es la del día en
# que se EMITE (FACTURAS_HOY en las pruebas): ya no se escribe. Por eso
# «--emite FAC ID FECHA» ya no lleva fecha (con ella, no se emite), el FECHA
# de «--nueva FAC SERIE FECHA CLIENTE» pasa a ser la fecha de la OPERACIÓN
# («-», la misma que la de la factura), «--rectifica FAC ID FECHA MOTIVO»
# queda en «--rectifica FAC ID MOTIVO» y «--fecha» pasa a ser «--operacion».
# La prueba de «una fecha de antes no se emite» es ahora la del reloj
# atrasado: hoy (19/11) antes que la última emitida (20/11).
cp m.fac n.fac
q1=$("$F" --nueva n.fac 2026- - 1); q1b=$("$F" --emite n.fac "Borrador 1"); q1c=$("$F" --linea n.fac "Borrador 1" "Encuadernación" 2 10,00)
q1d=$("$F" --emite n.fac "Borrador 1" 22/11/2026)
q2=$("$F" --quita n.fac 2026-0002); q2b=$("$F" --quita n.fac 2026-0003)
q3=$("$F" --nueva n.fac 2026- 01/11/2026 2); "$F" --linea n.fac "Borrador 2" "Algo" 1 5 > /dev/null; q3b=$(FACTURAS_HOY=2026-11-19 "$F" --emite n.fac "Borrador 2")
q3c=$(grep -c "^estado=emitida$" n.fac)
q4=$("$F" --quita n.fac "Borrador 2"); q4b=$("$F" --emite n.fac "Borrador 1"); q5=$("$F" --comprueba n.fac)
q6=$("$F" --rectifica n.fac 2026-0002 "Precio mal puesto"); q6b=$(FACTURAS_HOY=2026-11-23 "$F" --emite n.fac "Borrador 1")
q7=$("$F" --totales n.fac R2026-0001)
if [ "$q1" = "nueva: Borrador 1" ] && [ "$q1b" = "emite: no (el borrador no tiene líneas: añada lo que se factura antes de emitirlo)" ] && [ "$q1c" = "linea: Borrador 1, 1 líneas" ] \
   && [ "$q1d" = "emite: no (la fecha no se escribe: la factura lleva la de hoy)" ] \
   && grep -q "^quita: no (2026-0002 ya está emitida: no se puede quitar" <<< "$q2" && grep -q "^quita: no (2026-0003 ya está emitida" <<< "$q2b" \
   && [ "$q3" = "nueva: Borrador 2" ] && grep -q "^emite: no (hoy, según el reloj del equipo, es 19/11/2026, y la última factura emitida de la serie (2026-0003) es del 20/11/2026; las facturas tienen que ir en orden de fecha. ¿El reloj va atrasado?" <<< "$q3b" \
   && [ "$q3c" = 3 ] && [ "$q4" = "quita: Borrador 2" ] && [ "$q4b" = "emite: Borrador 1 es 2026-0004" ] && [ "$q5" = "comprueba: bien" ] \
   && [ "$q6" = "rectificativa: Borrador 1 de 2026-0002" ] && [ "$q6b" = "emite: Borrador 1 es R2026-0001" ] && grep -q "^total: -350,70$" <<< "$q7" \
   && grep -A3 "^numero=R2026-0001$" n.fac | grep -q "^fecha=2026-11-23$" && grep -A3 "^numero=2026-0004$" n.fac | grep -q "^fecha=2026-11-22$"; then
  ok "borrador y emitir: «Borrador 1» sin número; sin líneas no se emite; con fecha escrita, tampoco (es la de hoy); 2026-0002 y la última, 2026-0003, no se quitan; con el reloj atrasado (hoy 19/11, la 0003 del 20/11) no se emite y se dice por qué; un borrador se quita sin hueco; el otro se emite hoy como 2026-0004; la rectificativa de 2026-0002 nace en borrador y, emitida el 23/11, es R2026-0001 del 23/11 (−350,70)"
else ko "borrador y emitir: $q1 | $q1b | $q1c | $q1d | $q2 | $q2b | $q3 | $q3b | $q3c | $q4 | $q4b | $q5 | $q6 | $q6b | $(tail -1 <<< "$q7")"; fi
# (auditoría 06/12/2026) una emitida no se cambia (ni líneas, ni la fecha de
# la operación) ni se quita: el archivo, igual octeto a octeto; el cobro, sí;
# un borrador no se rectifica (se cambia) ni se cobra; la fecha de la
# operación, posterior a hoy, no se admite
md0=$(md5sum < n.fac)
e1=$("$F" --linea n.fac 2026-0004 "Otra cosa" 1 1); e2=$("$F" --operacion n.fac 2026-0004 20/11/2026); e3=$("$F" --quita n.fac 2026-0004)
e9=$("$F" --nueva n.fac 2026- 30/11/2026 3)
md1=$(md5sum < n.fac)
e4=$("$F" --cobrada n.fac 2026-0004 25/11/2026); e5=$("$F" --nueva n.fac 2026- - 3); e6=$("$F" --rectifica n.fac "Borrador 1" "Nada")
e7=$("$F" --cobrada n.fac "Borrador 1" 24/11/2026); e8=$("$F" --operacion n.fac "Borrador 1" 21/11/2026); e10=$("$F" --operacion n.fac "Borrador 1" 23/11/2026)
if grep -q "^linea: no (2026-0004 ya está emitida: no se puede cambiar; se corrige con una rectificativa)$" <<< "$e1" && grep -q "^operacion: no (2026-0004 ya está emitida" <<< "$e2" \
   && grep -q "^quita: no (2026-0004 ya está emitida" <<< "$e3" && [ "$md0" = "$md1" ] && [ "$e4" = "cobrada: 2026-0004, el 2026-11-25" ] \
   && [ "$e9" = "nueva: no (La fecha de la operación no puede ser posterior a hoy (22/11/2026))" ] \
   && grep -q "^cobro=2026-11-25$" n.fac && [ "$e5" = "nueva: Borrador 1" ] && grep -q "^rectificativa: no (Borrador 1 es un borrador" <<< "$e6" \
   && grep -q "^cobrada: no (Borrador 1 es un borrador" <<< "$e7" && [ "$e8" = "operacion: Borrador 1, 2026-11-21" ] && grep -q "^operacion: no (La fecha de la operación no puede ser posterior a hoy" <<< "$e10" \
   && grep -q "^estado=borrador$" n.fac && grep -q "^operacion=2026-11-21$" n.fac; then
  ok "lo emitido no se cambia: a 2026-0004 no se le añade una línea, ni se le cambia la fecha de la operación, ni se quita (el .FAC, igual); su cobro sí; un borrador no se rectifica ni se cobra; su fecha de la operación sí se cambia, pero no a después de hoy (30/11 y 23/11, no)"
else ko "lo emitido no se cambia: $e1 | $e2 | $e3 | $e9 | $([ "$md0" = "$md1" ] && echo igual || echo CAMBIADO) | $e4 | $e5 | $e6 | $e7 | $e8 | $e10"; fi
# (auditoría 06/12/2026) la fecha de la operación, distinta de la de la
# factura: se guarda y sale en el PDF («Fecha de la operación: 18/11/2026»
# además de «Fecha: 22/11/2026», art. 6.1.n); igual que la de la factura, no
cp m.fac op.fac
"$F" --nueva op.fac 2026- 18/11/2026 2 > /dev/null; "$F" --linea op.fac "Borrador 1" "Libro de texto" 1 18,50 > /dev/null; p1=$("$F" --emite op.fac "Borrador 1")
"$F" --pdf op.fac 2026-0004 fo.pdf > po.txt 2>&1; "$F" --pdf n.fac 2026-0004 f4.pdf > p4.txt 2>&1
if [ "$p1" = "emite: Borrador 1 es 2026-0004" ] && grep -q "^operacion=2026-11-18$" op.fac && [ "$(grep -c '^operacion=' n.fac)" = 1 ] \
   && { ! command -v pdftotext > /dev/null || { pdftotext -layout fo.pdf - | grep -q "Fecha: 22/11/2026" && pdftotext -layout fo.pdf - | grep -q "Fecha de la operación: 18/11/2026" \
        && pdftotext -layout f4.pdf - | grep -q "Fecha: 22/11/2026" && ! pdftotext -layout f4.pdf - | grep -q "Fecha de la operación"; }; } && [ -z "$(asan po.txt)" ]; then
  ok "la fecha de la operación: 18/11 en una emitida el 22/11 se guarda («operacion=2026-11-18») y el PDF da las dos; la 2026-0004 de n.fac (la misma), solo «Fecha: 22/11/2026»"
else ko "la fecha de la operación: $p1 | $(grep '^operacion=' op.fac) | $(cat po.txt)$(asan po.txt)"; fi
python3 -I - n.fac > h.fac << 'PY'
import sys
t = open(sys.argv[1], encoding='utf-8').read().replace('numero=2026-0003\nserie=2026-\nnum=3', 'numero=2026-0007\nserie=2026-\nnum=7')
sys.stdout.write(t)
PY
q8=$("$F" --comprueba h.fac)
if grep -q "falta el número 3" <<< "$q8"; then ok "un hueco en la numeración (la 0003 cambiada a 0007 a mano), descubierto: «$(cut -c1-90 <<< "$q8")»"; else ko "el hueco: $q8"; fi
# (auditoría 06/12/2026) un .FAC que no casa no se abre (ni se arregla a
# ciegas): dos series con el mismo prefijo, un número que no casa con su
# serie y su num, dos emitidas con el mismo número, una serie que no está
python3 -I - m.fac "$T/w" << 'PY'
import sys, os
t = open(sys.argv[1], encoding='utf-8').read()
d = sys.argv[2]
def pon(n, s):
    assert s != t, n
    open(os.path.join(d, n), 'w', encoding='utf-8').write(s)
pon('d1.fac', t.replace('\n[serie]\n', '\n[serie]\nprefijo=2026-\nnombre=Otra\nrectificativa=0\n\n[serie]\n', 1))
pon('d2.fac', t.replace('numero=2026-0002\n', 'numero=2026-0009\n'))
pon('d3.fac', t.replace('numero=2026-0003\nserie=2026-\nnum=3', 'numero=2026-0002\nserie=2026-\nnum=2'))
pon('d4.fac', t.replace('numero=2026-0003\nserie=2026-\n', 'numero=2026-0003\nserie=2025-\n'))
pon('d5.fac', t.replace('numero=2026-0003\nserie=2026-\nnum=3\n', 'serie=2026-\n').replace('[factura]\nestado=emitida\nserie=2026-\n', '[factura]\nestado=borrador\nnumero=2026-0003\nserie=2026-\n'))
PY
r1=$("$F" --comprueba d1.fac); r2=$("$F" --comprueba d2.fac); r3=$("$F" --comprueba d3.fac); r4=$("$F" --comprueba d4.fac); r5=$("$F" --comprueba d5.fac)
if grep -q "no se puede abrir d1.fac: hay dos series con el mismo principio de número, «2026-»" <<< "$r1" \
   && grep -q "no se puede abrir d2.fac: la factura emitida «2026-0009» no casa con su serie «2026-» y su número 2 (tendría que ser «2026-0002»)" <<< "$r2" \
   && grep -q "no se puede abrir d3.fac: hay dos facturas emitidas con el mismo número, 2026-0002" <<< "$r3" \
   && grep -q "no se puede abrir d4.fac: la factura 2026-0003 dice que es de la serie «2025-», que no está en el libro" <<< "$r4" \
   && grep -q "no se puede abrir d5.fac: el borrador 3 del archivo tiene número (2026-0003)" <<< "$r5"; then
  ok "un .FAC que no casa no se abre, y se dice por qué: dos series «2026-»; «2026-0009» con num=2; dos 2026-0002; una de la serie «2025-», que no está; un borrador con número"
else ko "un .FAC que no casa: $r1 | $r2 | $r3 | $r4 | $r5"; fi
# (en la ventana: el cuadro lo dice y Ctrl+G no pisa el archivo: guarda «Libro nuevo.fac» al lado)
md2=$(md5sum < d2.fac); rm -f "Libro nuevo.fac"
printf 'captura no-abre\ntecla ret\ntecla ctrl-g\n' > g0.txt
OFI_GUION=g0.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" d2.fac > s0.txt 2>&1
if grep -q "facturas: no se abre d2.fac: la factura emitida «2026-0009» no casa" s0.txt && grep -q "aviso: No se ha abierto d2.fac" s0.txt && [ "$md2" = "$(md5sum < d2.fac)" ] && [ -s "Libro nuevo.fac" ] && [ -z "$(asan s0.txt)" ]; then
  ok "en la ventana, el .FAC que no casa no se abre (un cuadro dice por qué) y guardar no lo pisa (va a «Libro nuevo.fac»)"
else ko "en la ventana, el .FAC que no casa: $(grep -E 'aviso|guardado' s0.txt | tail -3 | paste -sd '|')$(asan s0.txt)"; fi
# (auditoría 06/12/2026) un .FAC de antes (sin «estado=»): todas, emitidas
# (auditoría 06/12/2026) y la versión: «HISPA-FACTURAS 1» se lee, se escribe
# la 2 y la 3 (de un Facturas más nuevo) no se abre
grep -v "^estado=\|^# Cada factura" m.fac | sed '1s/.*/HISPA-FACTURAS 1/' > viejo.fac
o0=$(grep -c "^estado=" viejo.fac); o1=$("$F" --vuelca viejo.fac | grep -c "^estado=emitida$"); o2=$("$F" --quita viejo.fac 2026-0003); o3=$("$F" --totales viejo.fac 2026-0002 | tail -1)
o4=$("$F" --nueva viejo.fac 2026- - 2); "$F" --linea viejo.fac "Borrador 1" "Libro de texto" 1 18,50 > /dev/null; o5=$(FACTURAS_HOY=2026-12-01 "$F" --emite viejo.fac "Borrador 1")
if [ "$o0" = 0 ] && [ "$(head -1 m.fac)" = "HISPA-FACTURAS 2" ] && [ "$o1" = 3 ] && grep -q "^quita: no (2026-0003 ya está emitida" <<< "$o2" && [ "$o3" = "total: 350,70" ] \
   && [ "$o4" = "nueva: Borrador 1" ] && [ "$o5" = "emite: Borrador 1 es 2026-0004" ] && [ "$(grep -c '^estado=' viejo.fac)" = 4 ] \
   && [ "$(head -1 viejo.fac)" = "HISPA-FACTURAS 2" ] && grep -A3 "^numero=2026-0004$" viejo.fac | grep -q "^fecha=2026-12-01$"; then
  ok "un .FAC 1 de antes, sin «estado=»: se abre con las 3 emitidas (no se quitan; 2026-0002 da 350,70); un borrador nuevo, emitido el 01/12, es la 2026-0004 del 01/12; se guarda como «HISPA-FACTURAS 2», cada factura con su estado"
else ko "un .FAC de antes: $o1 | $o2 | $o3 | $o4 | $o5 | $(head -1 viejo.fac)"; fi
sed '1s/.*/HISPA-FACTURAS 4/' m.fac > v3.fac; md3=$(md5sum < v3.fac)
o6=$("$F" --comprueba v3.fac); o7=$("$F" --nueva v3.fac 2026- - 1)
printf 'captura version-nueva\ntecla ret\ntecla ctrl-g\n' > g0b.txt
rm -f "Libro nuevo.fac"
OFI_GUION=g0b.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" v3.fac > s0b.txt 2>&1
if [ "$o6" = "facturas: no se puede abrir v3.fac: Este archivo es de una versión más nueva de Facturas; no se puede abrir con esta" ] && grep -q "versión más nueva" <<< "$o7" \
   && grep -q "facturas: no se abre v3.fac: Este archivo es de una versión más nueva de Facturas; no se puede abrir con esta" s0b.txt \
   && [ "$md3" = "$(md5sum < v3.fac)" ] && [ -s "Libro nuevo.fac" ] && [ -z "$(asan s0b.txt)" ]; then
  ok "un .FAC 4 (de una versión más nueva: la 3 es la de los libros que vienen de Hispa-386) no se abre: «Este archivo es de una versión más nueva de Facturas; no se puede abrir con esta», sin ventana y en la ventana (en un cuadro), y no se toca"
else ko "un .FAC 4: $o6 | $o7 | $(grep 'no se abre' s0b.txt)$(asan s0b.txt)"; fi
# ---- 3. el PDF y el CSV ----
"$F" --pdf m.fac 2026-0002 f2.pdf > p.txt 2>&1
"$F" --pdf n.fac R2026-0001 fr.pdf > p2.txt 2>&1
if [ -s f2.pdf ] && { ! command -v qpdf > /dev/null || qpdf --check f2.pdf > /dev/null 2>&1; }; then
  if command -v pdftotext > /dev/null; then
    pt=$(pdftotext -layout f2.pdf -); pr=$(pdftotext -layout fr.pdf -)
    if grep -q "350,70 €" <<< "$pt" && grep -q "NIF B98765431" <<< "$pt" && grep -q "NIF B12345674" <<< "$pt" && grep -q "Taller Ñandú, S.L." <<< "$pt" \
       && grep -q "IBAN: ES91 2100 0418 4502 0005 1332" <<< "$pt" && grep -q "Exenta por el art. 20.Uno.9" <<< "$pt" \
       && grep -q "FACTURA RECTIFICATIVA" <<< "$pr" && grep -q "Rectifica la factura 2026-0002 del 15/11/2026" <<< "$pr" && grep -q "\-350,70 €" <<< "$pr"; then
      ok "el PDF (qpdf lo da por bueno): el total 350,70 €, los dos NIF, «Taller Ñandú», el IBAN, la exención; y la rectificativa, que cita la original y da −350,70 €"
    else ko "el PDF dice: $(grep -E 'TOTAL|NIF' <<< "$pt" | paste -sd '|')"; fi
  else ok "el PDF: $(cat p.txt) (sin pdftotext para leerlo)"; fi
else ko "el PDF: $(cat p.txt)$(asan p.txt)"; fi
"$F" --csv n.fac l.csv 2026 > c.txt 2>&1
if [ "$(head -1 l.csv)" = "Fecha;Fecha de la operación;Número;Rectifica a;Cliente;NIF;Base imponible;Cuota de IVA;Recargo de equivalencia;Retención de IRPF;Total;Estado" ] \
   && grep -q "^02/11/2026;;2026-0001;;Begoña Fernández Muñoz;12345678Z;216,00;45,36;0,00;32,40;228,96;Cobrada 10/11/2026$" l.csv \
   && grep -q "^20/11/2026;;2026-0003;;Comercio Peña;X1234567L;168,51;7,87;1,15;0,00;177,53;Pendiente$" l.csv \
   && grep -q "^23/11/2026;;R2026-0001;2026-0002;Librería La Eñe, S.L.;B98765431;-315,30;-35,40;0,00;0,00;-350,70;Pendiente$" l.csv \
   && grep -q "^22/11/2026;;2026-0004;;Begoña Fernández Muñoz;12345678Z;20,00;4,20;0,00;0,00;24,20;Cobrada 25/11/2026$" l.csv \
   && [ "$(wc -l < l.csv)" = 6 ] && ! grep -q ";;;;Comercio Peña;" l.csv; then
  # (auditoría 06/12/2026) solo las emitidas: el borrador (sin número) no sale
  ok "el CSV del libro de facturas emitidas: «;», la coma decimal, la ñ y la rectificativa en negativo; solo las 5 emitidas, el borrador no ($(wc -l < l.csv) renglones)"
else ko "el CSV: $(head -7 l.csv | paste -sd '|')"; fi
# (auditoría 06/12/2026) el PDF de un borrador: en cada página, «BORRADOR —
# sin validez como factura» (uno de 3 páginas); el de una emitida, sin eso
cp m.fac p.fac
"$F" --nueva p.fac 2026- - 2 > /dev/null
for k in $(seq 1 60); do "$F" --linea p.fac "Borrador 1" "Línea $k de un borrador largo, con una descripción que ocupa dos renglones en el PDF para llenar páginas" 1 1,00 > /dev/null; done
"$F" --pdf p.fac "Borrador 1" fb.pdf > pb.txt 2>&1
if [ -s fb.pdf ] && { ! command -v qpdf > /dev/null || qpdf --check fb.pdf > /dev/null 2>&1; }; then
  if command -v pdftotext > /dev/null; then
    pb=$(pdftotext -layout fb.pdf -); np=$(tr -cd '\f' <<< "$pb" | wc -c)
    nb=$(awk 'BEGIN { RS = "\f" } /BORRADOR — sin validez como factura/ { n++ } END { print n + 0 }' <<< "$pb")
    if [ "$np" -ge 2 ] && [ "$nb" = "$np" ] && grep -q "sin número (borrador)" <<< "$pb" && ! pdftotext f2.pdf - | grep -q "BORRADOR"; then
      ok "el PDF de un borrador: «BORRADOR — sin validez como factura» en sus $np páginas y «sin número»; el de 2026-0002 (emitida), sin eso"
    else ko "el PDF del borrador: $np páginas, $nb con «BORRADOR»"; fi
  else ok "el PDF del borrador: $(cat pb.txt) (sin pdftotext para leerlo)"; fi
else ko "el PDF del borrador: $(cat pb.txt)$(asan pb.txt)"; fi
# ---- 4. la ventana: una factura con el teclado ----
cp m.fac v.fac
cat > g1.txt << 'G'
marca factura nueva
tecla ctrl-u
tecla tab
tecla tab
tecla abajo
tecla abajo
tecla ret
marca línea de un producto
tecla ctrl-l
tecla abajo
tecla tab
tecla tab
escribe 3
tecla ret
marca línea a mano
tecla ctrl-l
tecla tab
escribe Encuadernación de 2 ñandús
tecla tab
escribe 2,5
tecla tab
escribe 10,10
tecla tab
escribe 10
tecla tab
tecla abajo
tecla abajo
tecla abajo
tecla abajo
tecla tab
escribe Exenta (prueba)
tecla ret
captura ventana-nueva
tecla ctrl-z
marca deshecho
tecla ctrl-y
marca emitir
tecla ctrl-e
captura emitir
tecla ret
marca emitida
tecla ctrl-l
tecla supr
tecla ctrl-z
captura emitida
tecla ctrl-g
G
# (auditoría 06/12/2026) la factura nace en borrador («nueva Borrador 1»;
# antes, «nueva 2026-0004»): con Ctrl+E (Emitir) e Intro se emite como
# 2026-0004 y se guarda; luego, ni una línea más (Ctrl+L), ni quitar una
# (Supr), ni deshacer la emisión (Ctrl+Z)
OFI_GUION=g1.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" v.fac > s1.txt 2>&1
v1=$("$F" --totales v.fac 2026-0004 2>&1)
if grep -q "facturas: nueva Borrador 1" s1.txt && grep -q "facturas: emitida 2026-0004" s1.txt && grep -q "^linea 1: 360,00$" <<< "$v1" && grep -q "^linea 2: 22,73$" <<< "$v1" && grep -q "^iva 21: base 360,00 cuota 75,60$" <<< "$v1" \
   && grep -q "^total: 458,33$" <<< "$v1" && grep -q "c_nombre=Librería La Eñe, S.L." v.fac && grep -q "Encuadernación de 2 ñandús" v.fac && grep -q "aviso: Deshecho" s1.txt \
   && grep -q "aviso: Rehecho" s1.txt && grep -q "facturas: guardado" s1.txt && grep -q "aviso: Factura 2026-0004 emitida y guardada" s1.txt \
   && [ "$(grep -c "aviso: La factura 2026-0004 ya está emitida: no se puede cambiar. Para corregirla, haga una rectificativa" s1.txt)" = 2 ] \
   && grep -q "aviso: No hay nada que deshacer" s1.txt && [ "$(grep -c '^estado=emitida$' v.fac)" = 4 ] && grep -A3 "^numero=2026-0004$" v.fac | grep -q "^fecha=2026-11-22$" && [ -z "$(asan s1.txt)" ]; then
  ok "en la ventana, con el teclado: un borrador para «Librería La Eñe»; 3 carteles de la lista (360,00) y una línea a mano, exenta (2,5 × 10,10 − 10 % = 22,73); deshacer y rehacer; Emitir (Ctrl+E): 2026-0004, guardada, total 458,33; después, ni añadir ni quitar líneas ni deshacer la emisión"
else ko "la ventana: $(grep -E 'aviso|cambio|nueva|emit' s1.txt | tail -6 | paste -sd '|') | $(tail -1 <<< "$v1")$(asan s1.txt)"; fi
# (auditoría 06/12/2026) en la ventana, con el reloj atrasado (hoy 19/11; la
# última emitida, del 20/11) el borrador NO se emite: un cuadro dice por qué y
# sigue en borrador; y en sus datos, una fecha de la operación posterior a
# hoy no se admite
cp m.fac vb.fac
"$F" --nueva vb.fac 2026- - 2 > /dev/null; "$F" --linea vb.fac "Borrador 1" "Libro de texto" 1 18,50 > /dev/null
printf 'captura borrador-lista\ntecla ctrl-e\ncaptura emitir-hoy\ntecla ret\ncaptura no-se-emite\ntecla esc\ntecla ret\ntecla tab\nescribe 30/11/2026\ntecla ret\ncaptura operacion-posterior\ntecla esc\ntecla ctrl-g\n' > g1b.txt
FACTURAS_HOY=2026-11-19 OFI_GUION=g1b.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" vb.fac > s1b.txt 2>&1
if grep -q "facturas: no se emite: hoy, según el reloj del equipo, es 19/11/2026, y la última factura emitida de la serie (2026-0003) es del 20/11/2026" s1b.txt \
   && grep -q "aviso: La fecha de la operación no puede ser posterior a hoy (19/11/2026)" s1b.txt \
   && ! grep -q "facturas: emitida" s1b.txt && grep -q "^estado=borrador$" vb.fac && ! grep -q "^operacion=" vb.fac && [ "$(grep -c '^estado=emitida$' vb.fac)" = 3 ] && [ -z "$(asan s1b.txt)" ]; then
  ok "en la ventana, con el reloj atrasado (hoy 19/11; la 2026-0003, del 20/11) no se emite: un cuadro «No se puede emitir: …», y sigue en borrador; la fecha de la operación 30/11 (después de hoy), no se admite"
else ko "la ventana, el reloj atrasado: $(grep -E 'aviso|emit' s1b.txt | tail -4 | paste -sd '|')$(asan s1b.txt)"; fi
a1=$("$F" --vuelca v.fac | md5sum); cp v.fac v2.fac
printf 'tecla abajo\ntecla ctrl-g\n' > g2.txt
OFI_GUION=g2.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" v2.fac > s2.txt 2>&1
if [ "$a1" = "$("$F" --vuelca v2.fac | md5sum)" ] && cmp -s v.fac v2.fac && grep -q "abierto .*v2.fac: 4 facturas, 3 clientes, 5 productos" s2.txt; then
  ok "guardar y abrir otra vez: el libro sale igual, octeto a octeto (4 facturas, 3 clientes, 5 productos)"
else ko "guardar y abrir: $(grep abierto s2.txt)"; fi
# el NIF malo avisa (los clientes, con «Ver» > «Clientes»: los menús, donde
# diga el programa: pruebas_menus.sh)
. "$AQUI/pruebas_menus.sh"
menus_lee s1.txt
{ orden 201; printf 'tecla ctrl-u\nescribe Íñigo Pérez\ntecla tab\nescribe 12345678A\ntecla ret\ncaptura cliente-nif\ntecla ret\ncaptura clientes\ntecla ctrl-g\n'; } > g3.txt
OFI_GUION=g3.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" v2.fac > s3.txt 2>&1
if grep -q "aviso: El NIF «12345678A» no parece bueno: la letra no cuadra con las cifras" s3.txt && grep -q "^nombre=Íñigo Pérez$" v2.fac && grep -q "^nif=12345678A$" v2.fac; then
  ok "un cliente con el NIF mal: avisa («la letra no cuadra»), y con Guardar otra vez se queda así (en la lista, «¡no cuadra!» y el trazo ondulado)"
else ko "el NIF malo: $(grep aviso s3.txt | tail -2 | paste -sd '|')$(asan s3.txt)"; fi
# ---- 5. el guardado automático y recuperar ----
cp m.fac r.fac
printf 'tecla ctrl-u\ntecla ret\npasa 6\nmarca copia\n' > g4.txt
OFI_GUION=g4.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" r.fac > s4.txt 2>&1; e4=$?
cop=$(ls "$T/cfg/RECUPERA/"*.FAC "$T/cfg/.config/oficina/recupera/"*.FAC "$T/cfg/oficina/recupera/"*.FAC 2> /dev/null | head -1)
# (auditoría 06/12/2026) la factura nueva es un borrador, sin número: se
# busca «estado=borrador» (antes, «numero=2026-0004»)
intacto=0; grep -q "^estado=borrador$" r.fac || intacto=1
printf 'captura recuperar\ntecla ret\ntecla ctrl-g\n' > g5.txt
OFI_GUION=g5.txt OFI_VENTANA=1024x700 OFI_TEMA=claro "$F" r.fac > s5.txt 2>&1
if grep -q "copia de recuperación" s4.txt && [ "$e4" != 0 ] && [ -n "$cop" ] && [ "$intacto" = 1 ] && grep -q "hay una copia por recuperar" s5.txt \
   && grep -q "recuperada la copia" s5.txt && grep -q "^estado=borrador$" r.fac && [ -z "$(ls "$(dirname "$cop")"/*.FAC 2> /dev/null)" ]; then
  ok "el guardado automático: la copia a los 5 s (el libro sin tocar); cerrado de golpe (sale con $e4), la vez siguiente «Recuperar un documento» → «Abrir la copia» → Ctrl+G: el borrador nuevo en el libro y la copia, borrada"
else ko "recuperar: salida $e4, copia «$cop»; $(grep -E 'copia|recuper' s4.txt s5.txt | tail -3 | paste -sd '|')$(asan s5.txt)"; fi
# ---- 5 b. los menús ----
P=$F
menus_prueba facturas v2.fac
# el menú «Clientes» enseña los clientes: «Cliente nuevo» abre su cuadro y en
# «Ver», «» Clientes»; Ctrl+Tab, lo siguiente (los productos); y los grises
{ echo "tecla alt-e"; echo "elige -1"; orden 17; echo "tecla esc"; echo "tecla alt-v"; echo "elige -1"; echo "tecla ctrl-tab"; echo "tecla alt-v"; echo "elige -1"; } > gm1.txt
OFI_GUION=gm1.txt OFI_VENTANA=1024x700 "$F" v2.fac > sm1.txt 2>&1
g=$(grises sm1.txt 1); o3=$(opciones sm1.txt 3); o4=$(opciones sm1.txt 4)
if [ -n "$g" ] && [ $((g & 0x3)) = 3 ] && grep -q 'cuadro «Cliente nuevo»' sm1.txt && grep -q '^Facturas|» Clientes|Productos' <<< "$o3" && grep -q '^Facturas|Clientes|» Productos' <<< "$o4" \
   && [ -z "$(asan sm1.txt)" ]; then
  ok "los menús: Alt+E con Deshacer y Rehacer en gris ($g); «Clientes» > «Cliente nuevo» abre su cuadro y se ven los clientes («» Clientes» en Ver); Ctrl+Tab, los productos"
else ko "los menús de Facturas: grises «$g», Ver «$o3» y «$o4»$(asan sm1.txt)"; fi
# ---- 6. las capturas ----
cp v2.fac cap.fac
for tam in 1024x700 800x546; do
  for tema in claro oscuro; do
    printf 'tecla abajo\ncaptura facturas-%s-%s\n' "$tam" "$tema" > g6.txt
    if [ "$tam" = 1024x700 ] && [ "$tema" = claro ]; then
      # (la empresa, con «Empresa» de la barra de herramientas)
      printf 'clic %s\ncaptura empresa-%s-%s\ntecla ctrl-l\ncaptura linea-%s-%s\ntecla esc\n' "$(barra 203)" "$tam" "$tema" "$tam" "$tema" >> g6.txt
    fi
    OFI_GUION=g6.txt OFI_VENTANA=$tam OFI_TEMA=$tema "$F" cap.fac > s6.txt 2>&1
  done
done
n=$(ls "$T/cap"/facturas-*.ppm 2> /dev/null | wc -l)
if [ "$n" = 4 ] && [ -z "$(asan s6.txt)" ]; then ok "las capturas: 1280 × 800 y 1920 × 1080, claro y oscuro (y la empresa, una línea, el NIF malo, recuperar) en $T/cap"; else ko "las capturas: $n$(asan s6.txt)"; fi
if command -v python3 > /dev/null; then
  python3 -I - "$T/cap" << 'PY'
import sys, os, zlib, struct
d = sys.argv[1]
for f in sorted(os.listdir(d)):
    if not f.endswith('.ppm'):
        continue
    b = open(os.path.join(d, f), 'rb').read()
    i = c = 0
    while c < 4:
        while b[i:i+1].isspace(): i += 1
        while not b[i:i+1].isspace(): i += 1
        c += 1
    w, h = map(int, b.split()[1:3])
    px = b[i+1:]
    raw = b''.join(b'\0' + px[y*w*3:(y+1)*w*3] for y in range(h))
    ch = lambda t, x: struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x) & 0xffffffff)
    open(os.path.join(d, f[:-4] + '.png'), 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))
PY
fi
# (auditoría 06/12/2026) un borrador con más de 8 tipos de IVA (la base del
# 9.º se sumaba al 8.º, con otro tipo: la cuota salía mal) y otro con un precio
# fuera de los topes (el producto se salía de 64 bits, y de 128): no se emiten
( cd "$T/w" && cp m.fac topes.fac
  "$F" --nueva topes.fac 2026- - 1 > /dev/null 2>&1; "$F" --nueva topes.fac 2026- - 1 > /dev/null 2>&1
  python3 -I - topes.fac << 'PY2'
import sys
p = sys.argv[1]; t = open(p, encoding='utf-8').read().split('\n\n')
b = [i for i, s in enumerate(t) if 'estado=borrador' in s]
t[b[-2]] = t[b[-2]].rstrip('\n') + '\n' + '\n'.join('linea=Cosa %d\t1\t10\t0\t%d\t' % (k, k) for k in range(1, 10))
t[b[-1]] = t[b[-1]].rstrip('\n') + '\nlinea=Isla\t1\t1000000000000\t0\t21\t'
open(p, 'w', encoding='utf-8').write('\n\n'.join(t))
PY2
  ) 
tp1=$(cd "$T/w" && "$F" --emite topes.fac "Borrador 1" 2>&1); tp2=$(cd "$T/w" && "$F" --emite topes.fac "Borrador 2" 2>&1)
if grep -q 'más de 8 tipos de IVA distintos' <<< "$tp1" && grep -q 'fuera de lo que se puede facturar' <<< "$tp2" \
   && ! grep -q -E 'Sanitizer|runtime error' <<< "$tp1$tp2"; then
  ok "(auditoría) no se emite un borrador con más de 8 tipos de IVA ni uno con un precio fuera de los topes"
else ko "(auditoría) los topes: «$(head -c 300 <<< "$tp1")» «$(head -c 300 <<< "$tp2")»"; fi
# (revisión 10/12/2026, USUARIOS) el libro sin decir ruta, con usuarios: en
# los documentos de quien ha entrado, no en \DOCUMENT (de todos)
mkdir -p "$T/u/C:/DOCUMENT" "$T/u/C:/USUARIOS/ANA"
printf 'tecla ctrl-g\npasa 1\n' > "$T/u/g.txt"
(cd "$T/u" && OFI_CARPETA= OFI_USUARIO='C:\USUARIOS\ANA' OFI_GUION=g.txt OFI_VENTANA=1024x700 "$F" > "$T/u.txt" 2>&1)
if [ -f "$T/u/C:/USUARIOS/ANA/DOCUMENT/Facturas.fac" ] && [ ! -f "$T/u/C:/DOCUMENT/Facturas.fac" ] && [ -z "$(asan "$T/u.txt")" ]; then
  ok "(revisión) con usuarios, el libro de facturas va a C:\\USUARIOS\\ANA\\DOCUMENT (no a \\DOCUMENT, de todos)"
else ko "(revisión) el libro con usuarios: $(cd "$T/u" && find . -name '*.fac' | paste -sd ' ')$(asan "$T/u.txt")"; fi
# ---- (revisión 10/12/2026) ----
mkdir -p "$T/rv"
CAB='HISPA-FACTURAS 3\n[serie]\nprefijo=2026-\nnombre=x\nrectificativa=0\ncifras=3\n[serie]\nprefijo=R2026-\nnombre=r\nrectificativa=1\n'
# la rectificativa de una con el IVA incluido (de Hispa-386): −121,00, no −146,41
printf "${CAB}[factura]\nestado=emitida\nnumero=2026-001\nserie=2026-\nnum=1\niva_incluido=1\nfecha=2026-11-01\nlinea=Luz\t1\t121\t0\t21\t\n" > "$T/rv/r1.fac"
r1=$(cd "$T/rv" && "$F" --rectifica r1.fac 2026-001 "Error de precio" 2>&1 && "$F" --totales r1.fac 'Borrador 1' 2>&1)
if grep -q "^total: -121,00$" <<< "$r1" && ! grep -q -E 'Sanitizer|runtime error' <<< "$r1"; then ok "(revisión) la rectificativa de una factura con el IVA incluido: −121,00 (como la original)"
else ko "(revisión) la rectificativa con el IVA incluido: $(grep total <<< "$r1")"; fi
# el CSV de las recibidas no deja fórmulas (=, +, -, @) a la hoja de cálculo
printf "${CAB}[recibida]\nnumero==1+2\nfecha=2026-11-01\nc_nombre=@SUM(1+1)*cmd|' /C calc'!A0\nc_nif=-2+3\nlinea=x\t1\t10\t0\t21\t\n" > "$T/rv/r2.fac"
r2=$(cd "$T/rv" && "$F" --recibidas r2.fac r2.csv 2>&1; cat r2.csv)
if grep -q "^01/11/2026;'=1+2;'@SUM(1+1)\*cmd|' /C calc'!A0;'-2+3;10,00;" <<< "$r2" && ! grep -q -E 'Sanitizer|runtime error' <<< "$r2"; then ok "(revisión) el CSV de las recibidas: «=1+2», «@SUM...» y «-2+3» con el apóstrofo delante"
else ko "(revisión) el CSV de las recibidas: $(tail -1 <<< "$r2")"; fi
# el CSV de las emitidas: la fecha y el cobro de un .FAC ajeno, sin fórmulas ni renglones de más
printf "${CAB}[factura]\nestado=emitida\nnumero=2026-001\nserie=2026-\nnum=1\nfecha==1+1\ncobrada=1\ncobro=x\\\\n=2+2;y\nlinea=x\t1\t10\t0\t21\t\n" > "$T/rv/r3.fac"
r3=$(cd "$T/rv" && "$F" --csv r3.fac r3.csv 2>&1; cat r3.csv)
if [ "$(wc -l < "$T/rv/r3.csv")" = 3 ] && grep -q "^'=1+1;;2026-001;.*;\"Cobrada x$" <<< "$r3" && ! grep -q -E 'Sanitizer|runtime error' <<< "$r3"; then
  ok "(revisión) el CSV de las emitidas: la fecha «=1+1» con su apóstrofo y el cobro con un salto, entre comillas"
else ko "(revisión) el CSV de las emitidas: $(tail -2 <<< "$r3" | paste -sd '|')"; fi
# una retención fuera de 0-100 % en un .FAC ajeno: sin desbordar las cuentas
printf "${CAB}[factura]\nestado=emitida\nnumero=2026-001\nserie=2026-\nnum=1\nfecha=2026-11-01\nirpf=21474836.47\nlinea=x\t10000000\t1000000000\t0\t21\t\n" > "$T/rv/r4.fac"
r4=$(cd "$T/rv" && "$F" --totales r4.fac 2026-001 2>&1)
if grep -q "^total: 12100000000000000,00$" <<< "$r4" && grep -q "^irpf: 0,00$" <<< "$r4" && ! grep -q -E 'Sanitizer|runtime error' <<< "$r4"; then ok "(revisión) una retención del 21474836,47 % no desborda las cuentas (se deja sin retención)"
else ko "(revisión) la retención enorme: $(grep -m1 -E 'irpf|total|runtime' <<< "$r4")"; fi
# la última emitida con «num=2147483647»: no se desborda, se dice que la serie está llena
printf "${CAB}[factura]\nestado=emitida\nnumero=2026-2147483647\nserie=2026-\nnum=2147483647\nfecha=2026-11-01\nlinea=x\t1\t10\t0\t21\t\n[factura]\nestado=borrador\nserie=2026-\nfecha=2026-11-01\nlinea=x\t1\t10\t0\t21\t\n" > "$T/rv/r5.fac"
r5=$(cd "$T/rv" && "$F" --emite r5.fac 'Borrador 1' 2>&1)
if grep -q "ha llegado a su último número" <<< "$r5" && ! grep -q -E 'Sanitizer|runtime error' <<< "$r5"; then ok "(revisión) emitir tras el número 2147483647: «la serie ha llegado a su último número» (sin desbordar)"
else ko "(revisión) el número enorme: $(head -c 300 <<< "$r5")"; fi
# un FACTURAS.DAT de Hispa-386 con la fecha de la operación «31 de febrero»: el .FAC convertido se abre
python3 -I - "$T/rv/OPMAL.DAT" <<'PY'
import struct, sys
out = bytearray(256); out[0:4] = b"HFAC"; struct.pack_into("<III", out, 4, 2, 1, 0)
f = bytearray(780); f[0] = 0; f[2] = 1
struct.pack_into("<III", f, 4, 2100, 0, 20261101)
f[16:24] = b"2026-001"; f[32:35] = b"Cli"; f[144:148] = b"Cosa"
struct.pack_into("<ii", f, 180, 1000, 100)
f[720] = 1
struct.pack_into("<I", f, 724, 20260231)
open(sys.argv[1], "wb").write(out + f)
PY
r7=$(cd "$T/rv" && "$F" --convierte OPMAL.DAT opmal.fac 2>&1 && "$F" --totales opmal.fac 2026-001 2>&1)
if grep -q "^total: " <<< "$r7" && ! grep -q "^operacion=2026-02-31" "$T/rv/opmal.fac" && ! grep -q -E 'Sanitizer|runtime error' <<< "$r7"; then ok "(revisión) un FACTURAS.DAT con la fecha de la operación del 31 de febrero: se deja sin ella y el .FAC se abre"
else ko "(revisión) el 31 de febrero: $(tail -1 <<< "$r7")"; fi
command -v pdftoppm > /dev/null && pdftoppm -r 80 -png -f 1 -l 1 f2.pdf "$T/cap/pdf-2026-0002" && pdftoppm -r 80 -png -f 1 -l 1 "$T/w/fr.pdf" "$T/cap/pdf-R2026-0001"
echo "== Facturas: $nok bien, $fail mal"
[ "$fail" = 0 ]
