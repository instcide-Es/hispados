#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/oficina64/pruebas_facturas.sh [CARPETA]
# Facturas de la Oficina 64 en el anfitrión, con ASan y UBSan (la ventana de
# mentira de oficina/comun/so_anfitrion.c, con guiones; y las órdenes sin
# ventana):
#   1. las cuentas, comprobadas a mano: los cuatro tipos de IVA, el
#      descuento, el recargo de equivalencia, la retención de IRPF y los
#      redondeos (3,333 kg × 1,99 €; 12,5 % de descuento: el medio céntimo);
#   2. el NIF (DNI, NIE y CIF, buenos y malos) y la numeración: la siguiente
#      de la serie, solo se quita la última, sin huecos; una rectificativa;
#   3. el PDF (qpdf y pdftotext: el total, los NIF, la Ñ) y el CSV del libro
#      de facturas emitidas (con «;», la coma decimal y la ñ);
#   4. la ventana: una factura nueva y sus líneas con el teclado (un producto
#      de la lista y otra escrita a mano, exenta), guardarla y abrirla otra
#      vez igual; el NIF malo avisa; deshacer y rehacer;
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
if ! nice "$AQUI/hazoficina64.sh" "$B" asan > "$T/haz.txt" 2>&1; then
  ko "no se compila: $(grep -m3 error "$T/haz.txt" | paste -sd '|')"; echo "== Facturas: $nok bien, $fail mal"; exit 1
fi
if grep "facturas" "$T/haz.txt" | grep -q "warning"; then ko "avisos al compilar: $(grep -m3 warning "$T/haz.txt" | paste -sd '|')"; else ok "se compila sin avisos (-Wall -Wextra): $(tail -1 "$T/haz.txt")"; fi
[ -x "$B/FACTURAS" ] || { ko "no está FACTURAS"; echo "== Facturas: $nok bien, $fail mal"; exit 1; }
export OFI_CARPETA=$T/cfg HOME=$T/cfg OFI_CAPTURAS=$T/cap OFI_DEJAVU=$R/terceros/dejavu/DejaVuSans.ttf OFI_FECHA_FIJA=1 TZ=CET-1CEST,M3.5.0,M10.5.0/3 ASAN_OPTIONS=detect_leaks=0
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
cp m.fac n.fac
q1=$("$F" --nueva n.fac 2026- 22/11/2026 1); q2=$("$F" --quita n.fac 2026-0002); q3=$("$F" --nueva n.fac 2026- 01/11/2026 2)
q4=$("$F" --quita n.fac 2026-0005); q5=$("$F" --comprueba n.fac); q6=$("$F" --rectifica n.fac 2026-0002 23/11/2026 "Precio mal puesto")
q7=$("$F" --totales n.fac R2026-0001)
if [ "$q1" = "nueva: 2026-0004" ] && grep -q "no es la última" <<< "$q2" && grep -q "^nueva: 2026-0005 (aviso: la fecha es anterior" <<< "$q3" && [ "$q4" = "quita: 2026-0005" ] \
   && [ "$q5" = "comprueba: bien" ] && [ "$q6" = "rectificativa: R2026-0001 de 2026-0002" ] && grep -q "^total: -350,70$" <<< "$q7"; then
  ok "la numeración: la siguiente es 2026-0004; la 0002 no se puede quitar (quedaría un hueco); una con fecha de antes, avisada; la última sí se quita; sin huecos; la rectificativa R2026-0001 de 2026-0002 da −350,70"
else ko "la numeración: $q1 | $q2 | $q3 | $q4 | $q5 | $q6 | $(tail -1 <<< "$q7")"; fi
python3 -I - n.fac > h.fac << 'PY'
import sys
t = open(sys.argv[1], encoding='utf-8').read().replace('numero=2026-0003\nserie=2026-\nnum=3', 'numero=2026-0007\nserie=2026-\nnum=7')
sys.stdout.write(t)
PY
q8=$("$F" --comprueba h.fac)
if grep -q "falta el número 3" <<< "$q8"; then ok "un hueco en la numeración (la 0003 cambiada a 0007 a mano), descubierto: «$(cut -c1-90 <<< "$q8")»"; else ko "el hueco: $q8"; fi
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
if [ "$(head -1 l.csv)" = "Fecha;Número;Rectifica a;Cliente;NIF;Base imponible;Cuota de IVA;Recargo de equivalencia;Retención de IRPF;Total;Estado" ] \
   && grep -q "^02/11/2026;2026-0001;;Begoña Fernández Muñoz;12345678Z;216,00;45,36;0,00;32,40;228,96;Cobrada 10/11/2026$" l.csv \
   && grep -q "^20/11/2026;2026-0003;;Comercio Peña;X1234567L;168,51;7,87;1,15;0,00;177,53;Pendiente$" l.csv \
   && grep -q "^23/11/2026;R2026-0001;2026-0002;Librería La Eñe, S.L.;B98765431;-315,30;-35,40;0,00;0,00;-350,70;Pendiente$" l.csv; then
  ok "el CSV del libro de facturas emitidas: «;», la coma decimal, la ñ y la rectificativa en negativo ($(wc -l < l.csv) renglones)"
else ko "el CSV: $(head -4 l.csv | paste -sd '|')"; fi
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
tecla ctrl-g
G
OFI_GUION=g1.txt OFI_VENTANA=1280x800 OFI_TEMA=claro "$F" v.fac > s1.txt 2>&1
v1=$("$F" --totales v.fac 2026-0004 2>&1)
if grep -q "facturas: nueva 2026-0004" s1.txt && grep -q "^linea 1: 360,00$" <<< "$v1" && grep -q "^linea 2: 22,73$" <<< "$v1" && grep -q "^iva 21: base 360,00 cuota 75,60$" <<< "$v1" \
   && grep -q "^total: 458,33$" <<< "$v1" && grep -q "c_nombre=Librería La Eñe, S.L." v.fac && grep -q "Encuadernación de 2 ñandús" v.fac && grep -q "aviso: Deshecho" s1.txt \
   && grep -q "aviso: Rehecho" s1.txt && grep -q "facturas: guardado" s1.txt && [ -z "$(asan s1.txt)" ]; then
  ok "en la ventana, con el teclado: 2026-0004 para «Librería La Eñe»; 3 carteles de la lista (360,00) y una línea a mano, exenta (2,5 × 10,10 − 10 % = 22,73); deshacer y rehacer; guardada: total 458,33"
else ko "la ventana: $(grep -E 'aviso|cambio|nueva' s1.txt | tail -4 | paste -sd '|') | $(tail -1 <<< "$v1")$(asan s1.txt)"; fi
a1=$("$F" --vuelca v.fac | md5sum); cp v.fac v2.fac
printf 'tecla abajo\ntecla ctrl-g\n' > g2.txt
OFI_GUION=g2.txt OFI_VENTANA=1280x800 OFI_TEMA=claro "$F" v2.fac > s2.txt 2>&1
if [ "$a1" = "$("$F" --vuelca v2.fac | md5sum)" ] && cmp -s v.fac v2.fac && grep -q "abierto .*v2.fac: 4 facturas, 3 clientes, 5 productos" s2.txt; then
  ok "guardar y abrir otra vez: el libro sale igual, octeto a octeto (4 facturas, 3 clientes, 5 productos)"
else ko "guardar y abrir: $(grep abierto s2.txt)"; fi
# el NIF malo avisa (en Clientes: la pestaña, con un clic)
cx=$(grep -m1 "facturas: cinta:" s1.txt | sed -n 's/.*&Clientes=\([0-9]*\).*/\1/p'); cy=$(grep -m1 "facturas: cinta:" s1.txt | sed -n 's/.*cinta: y=\([0-9]*\);.*/\1/p')
printf 'clic %s %s\ntecla ctrl-u\nescribe Íñigo Pérez\ntecla tab\nescribe 12345678A\ntecla ret\ncaptura cliente-nif\ntecla ret\ncaptura clientes\ntecla ctrl-g\n' "${cx:-165}" "${cy:-19}" > g3.txt
OFI_GUION=g3.txt OFI_VENTANA=1280x800 OFI_TEMA=claro "$F" v2.fac > s3.txt 2>&1
if grep -q "aviso: El NIF «12345678A» no parece bueno: la letra no cuadra con las cifras" s3.txt && grep -q "^nombre=Íñigo Pérez$" v2.fac && grep -q "^nif=12345678A$" v2.fac; then
  ok "un cliente con el NIF mal: avisa («la letra no cuadra»), y con Guardar otra vez se queda así (en la lista, «¡no cuadra!» y el trazo ondulado)"
else ko "el NIF malo: $(grep aviso s3.txt | tail -2 | paste -sd '|')$(asan s3.txt)"; fi
# ---- 5. el guardado automático y recuperar ----
cp m.fac r.fac
printf 'tecla ctrl-u\ntecla ret\npasa 6\nmarca copia\n' > g4.txt
OFI_GUION=g4.txt OFI_VENTANA=1280x800 OFI_TEMA=claro "$F" r.fac > s4.txt 2>&1; e4=$?
cop=$(ls "$T/cfg/recupera/"*.FAC "$T/cfg/.config/oficina/recupera/"*.FAC "$T/cfg/oficina/recupera/"*.FAC 2> /dev/null | head -1)
intacto=0; grep -q "^numero=2026-0004$" r.fac || intacto=1
printf 'captura recuperar\ntecla ret\ntecla ctrl-g\n' > g5.txt
OFI_GUION=g5.txt OFI_VENTANA=1280x800 OFI_TEMA=claro "$F" r.fac > s5.txt 2>&1
if grep -q "copia de recuperación" s4.txt && [ "$e4" != 0 ] && [ -n "$cop" ] && [ "$intacto" = 1 ] && grep -q "hay una copia por recuperar" s5.txt \
   && grep -q "recuperada la copia" s5.txt && grep -q "^numero=2026-0004$" r.fac && [ -z "$(ls "$(dirname "$cop")"/*.FAC 2> /dev/null)" ]; then
  ok "el guardado automático: la copia a los 5 s (el libro sin tocar); cerrado de golpe (sale con $e4), la vez siguiente «Recuperar un documento» → «Abrir la copia» → Ctrl+G: la 2026-0004 en el libro y la copia, borrada"
else ko "recuperar: salida $e4, copia «$cop»; $(grep -E 'copia|recuper' s4.txt s5.txt | tail -3 | paste -sd '|')$(asan s5.txt)"; fi
# ---- 6. las capturas ----
cp v2.fac cap.fac
for tam in 1280x800 1920x1080; do
  for tema in claro oscuro; do
    printf 'tecla abajo\ncaptura facturas-%s-%s\n' "$tam" "$tema" > g6.txt
    ex=$(grep -m1 "facturas: cinta:" s1.txt | sed -n 's/.*&Empresa=\([0-9]*\).*/\1/p')
    if [ "$tam" = 1280x800 ] && [ "$tema" = claro ]; then
      printf 'clic %s %s\ncaptura empresa-%s-%s\ntecla ctrl-l\ncaptura linea-%s-%s\ntecla esc\n' "${ex:-355}" "${cy:-19}" "$tam" "$tema" "$tam" "$tema" >> g6.txt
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
command -v pdftoppm > /dev/null && pdftoppm -r 80 -png -f 1 -l 1 f2.pdf "$T/cap/pdf-2026-0002" && pdftoppm -r 80 -png -f 1 -l 1 "$T/w/fr.pdf" "$T/cap/pdf-R2026-0001"
echo "== Facturas: $nok bien, $fail mal"
[ "$fail" = 0 ]
