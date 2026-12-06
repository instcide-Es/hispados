#!/bin/bash
# Prueba de Facturas (FACTURAS.HVP), del grupo «Productividad».
#
# Abre Hispa Ventanas con Facturas (clave «Reabrir=» de CENTRO.INI) y:
#  - rellena «Mis datos» y hace una factura emitida con tres líneas (una con
#    cantidad decimal que redondea al medio céntimo y un descuento negativo);
#    comprueba los importes, la base, el IVA y el total;
#  - la guarda como texto y mira el archivo;
#  - apunta una factura recibida (un gasto), la marca pagada y mira la lista
#    y el resumen del año;
#  - arranca otra vez: los datos siguen ahí (FACTURAS.DAT); imprime la factura
#    y mira lo que ha salido por la impresora (LPT1 a un archivo);
#  - [versión 2 de FACTURAS.DAT] (RD 1619/2012, art. 6) una emitida nueva es
#    un BORRADOR (sin número) que se cambia y se borra; «Emitir» le pone el
#    número siguiente de su serie y la fecha de hoy, y desde ahí ni se
#    cambia ni se borra (sí se marca cobrada); la rectificativa, serie R, con
#    su referencia y el motivo; la fecha de la operación, nunca posterior a
#    hoy; un FACTURAS.DAT de la versión 1 se lee como todo emitido y se
#    guarda como versión 2; si trae emitidas con el número repetido, se
#    avisa una vez y se conservan con la marca «repetida (v1)»; uno de la
#    versión 3 no se toca; un v2 con repetidos sin la marca: dañado; con el
#    reloj atrasado (QEMU -rtc) no se emite.
#
# (Desde la versión 2 una emitida nueva nace borrador: en el diálogo de sus
# datos el número ya no es un cuadro de texto; el primero es la fecha de la
# operación y el segundo, el botón «...» de elegir el cliente: el cliente
# sigue a dos Tab. Las pruebas de antes que miraban el número de una emitida,
# o la sacaban en Cuentas, ahora la emiten primero.)
#
# Necesita qemu-system-i386, mtools, socat e ImageMagick (como las demás).
set -u
IMG=${1:-build/hispados.img}
. tests/tools/hvp_arnes.sh
HVP=$B/FACTURAS.HVP
[ -f $HVP ] || NASM=${NASM:-nasm} python3 tests/../tools/mkhvp.py programas/facturas.asm $HVP > /dev/null

echo "== Facturas: una emitida, una recibida, texto y resumen =="
prepara $HVP
{ arranca
  shot v0
  clic 506 96; sleep 1                  # «Mis datos»
  escribe "Taller Rescoldo"; tecla tab; escribe "12345678Z"; tecla tab
  escribe "Calle Mayor 1"; tecla tab; escribe "43700 Albinyana"; tecla tab
  escribe "Pago por transferencia"; tecla ret; sleep 1.2
  tecla insert; sleep 1.2               # nueva: un borrador (el número, al emitirla)
  tecla tab tab; escribe "Ana Soler"; tecla tab; escribe "11111111H"; tecla tab
  escribe "Plaza 2"; tecla ret; sleep 2     # sin importe: pide sola la primera línea
  shot l0
  escribe "Reparar portatil"; tecla tab; escribe "1,5"; tecla tab
  escribe "33,33"; tecla ret; sleep 1.2
  tecla insert; sleep 1; escribe "Disco duro"; tecla tab tab; escribe "49,90"; tecla ret; sleep 1.2
  tecla insert; sleep 1; escribe "Descuento"; tecla tab tab; escribe "-10"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; tecla ret; sleep 1.5   # «Emitir»: el número 2026-001
  aparca; shot f1
  clic 474 96; sleep 1.2; tecla ret; sleep 2; shot f2; tecla ret; sleep 1   # «Texto»
  tecla esc; sleep 1
  clic 322 96; sleep 1                  # «Recibidas»
  # la recibida, con su importe en el mismo diálogo y el IVA incluido (lo
  # normal en un recibo): 65,70 que se pagan = 54,30 + 11,40 de IVA
  tecla insert; sleep 1.2; escribe "A77"; tecla tab tab; escribe "Luz y Fuerza"
  tecla tab tab tab tab tab tab tab; escribe "Luz noviembre"; tecla tab; escribe "65,70"; shot r0; tecla ret; sleep 1.5
  tecla p; sleep 0.8
  aparca; shot r1
  tecla esc; sleep 1; shot r2
  clic 418 96; sleep 1.2; shot s1; tecla ret; sleep 1   # «Resumen»
  sal; } | run 240 -vga std

chk $T/v0.ppm titulo 50 36 activa "Facturas"
chk $T/v0.ppm busca 56 120 400 160 1 8 "No hay facturas emitidas."
# la factura, como en el papel (tinta sobre blanco)
chk $T/f1.ppm busca 60 138 400 160 0 9 "12345678Z"
chk $T/f1.ppm busca 400 135 740 160 0 9 "2026-001"
chk $T/f1.ppm busca 100 195 400 220 0 9 "Ana Soler"
chk $T/f1.ppm busca 400 265 740 285 0 9 "50,00"       # 1,5 x 33,33 = 49,995
chk $T/f1.ppm busca 400 281 740 301 0 9 "49,90"
chk $T/f1.ppm busca 400 297 740 317 0 6 "-10,00"      # (la línea elegida)
chk $T/f1.ppm busca 400 318 740 345 0 9 "89,90"       # la base
chk $T/f1.ppm busca 400 336 740 363 0 9 "IVA 21 %:"
chk $T/f1.ppm busca 400 336 740 363 0 9 "18,88"       # 18,879
chk $T/f1.ppm busca 60 380 400 410 0 9 "Pago por transferencia"
chk $T/l0.ppm titulo 180 205 activa "Línea de la factura"
chk $T/r0.ppm busca 190 150 640 480 0 8 "Los precios llevan el IVA incluido"
chk $T/r0.ppm busca 190 150 640 480 0 8 "Importe:"
# la recibida: pagada
chk $T/r1.ppm busca 400 140 740 160 0 9 "A77"
chk $T/r1.ppm busca 100 195 400 220 0 9 "Taller Rescoldo"  # el cliente soy yo
chk $T/r1.ppm busca 400 170 740 195 0 9 "Estado: Pagada"
chk $T/r1.ppm busca 400 280 740 310 0 9 "54,30"       # la base: 65,70 / 1,21
chk $T/r1.ppm busca 400 300 740 330 0 9 "11,40"       # y el IVA, lo que falta
chk $T/r1.ppm busca 60 280 400 310 1 9 "(precios con el IVA incluido)"
# la lista de recibidas y el resumen de abajo
chk $T/r2.ppm busca 52 130 400 152 8 2 "A77"
chk $T/r2.ppm busca 400 130 748 152 8 2 "65,70"
chk $T/r2.ppm busca 52 530 748 552 0 6 "1 factura    Total: 65,70    Pendiente: 0,00"
chk $T/r2.ppm busca 52 548 748 572 0 6 "ingresos 108,78    gastos 65,70    saldo 43,08"
chk $T/s1.ppm busca 90 300 720 330 0 8 "89,90"       # 4º trimestre: ingresos
chk $T/s1.ppm busca 90 300 720 330 0 8 "7,48"        # IVA repercutido - soportado
muestra v0 facturas_vacia; muestra f1 facturas_emitida; muestra f2 facturas_texto
muestra l0 facturas_linea; muestra r0 facturas_datos; muestra r1 facturas_recibida; muestra r2 facturas_lista; muestra s1 facturas_resumen

# el archivo de texto
mtype -i $T/f.img ::2026001.TXT 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 > $T/fac.txt
ct() { if grep -qE -- "$1" $T/fac.txt; then ok "texto: $1"; else ko "texto: falta «$1»"; fi; }
ct '^Taller Rescoldo +FACTURA$'
ct 'Número: 2026-001$'
ct '^Cliente: Ana Soler$'
ct '^Reparar portatil +1,5 +33,33 +50,00$'
ct '^Descuento +1 +-10,00 +-10,00$'
ct 'Base imponible: +89,90$'
ct 'IVA 21 %: +18,88$'
ct 'TOTAL: +108,78$'
ct '^Pago por transferencia$'
if mdir -i $T/f.img ::HISPADOS/PROGS/FACTURAS.DAT > /dev/null 2>&1; then ok "FACTURAS.DAT guardado"; else ko "falta FACTURAS.DAT"; fi

echo "== Facturas: los datos siguen al volver a arrancar; imprimir =="
printf '[Centro]\r\nReabrir=A:\\HISPADOS\\PROGS\\FACTURAS.HVP\r\n' > $T/CENTRO.INI
mcopy -o -i $T/f.img $T/CENTRO.INI ::HISPADOS/CENTRO.INI
rm -f $T/prn.txt
{ arranca
  shot p0
  tecla ret; sleep 1.2
  clic 500 96; sleep 3; shot p1; tecla ret; sleep 1     # «Imprimir»
  sal; } | PARALELO=file:$T/prn.txt run 120 -vga std
chk $T/p1.ppm busca 216 270 586 310 0 8 "La factura se ha enviado a la impresora."
chk $T/p0.ppm busca 52 130 400 152 8 2 "2026-001"
chk $T/p0.ppm busca 400 130 748 152 8 2 "108,78"
muestra p1 facturas_impresa
if [ -s $T/prn.txt ] && tr -d '\r' < $T/prn.txt | iconv -f CP437 -t UTF-8 | grep -qE 'TOTAL: +108,78$'; then
  ok "impresora: sale la factura con su total"
else
  ko "impresora: no ha salido la factura"
fi
if tail -c 1 $T/prn.txt 2>/dev/null | od -An -tu1 | grep -qw 12; then ok "impresora: salto de página al final"; else ko "impresora: falta el salto de página"; fi

echo "== Facturas: sin impresora, lo dice =="
mcopy -o -i $T/f.img $T/CENTRO.INI ::HISPADOS/CENTRO.INI
{ arranca
  tecla ret; sleep 1.2
  clic 500 96; sleep 3; shot n1; tecla ret; sleep 1
  sal; } | run 120 -vga std
chk $T/n1.ppm busca 150 250 650 300 0 8 "No se ha podido imprimir."
muestra n1 facturas_sin_impresora

echo "== Facturas: duplicar una factura; exportar la lista a Cuentas =="
mcopy -o -i $T/f.img $T/CENTRO.INI ::HISPADOS/CENTRO.INI
{ arranca
  ir 166 96; shot u0                    # el ratón sobre un botón: abajo, lo que hace
  clic 114 96; sleep 1.5; tecla ret; sleep 2     # «Duplicar»: sus datos, y aceptar (un borrador)
  clic 554 96; sleep 1.2; tecla ret; sleep 1.5; aparca; shot u1   # y se emite: el número siguiente
  tecla esc; sleep 1
  clic 166 96; sleep 1.5; tecla ret; sleep 2.5; shot u2; tecla ret; sleep 1   # «Exportar»: el nombre que propone
  tecla insert; sleep 1.5; clic 584 190; sleep 1.5; shot c1; tecla ret; sleep 1.2; shot c2; tecla esc; sleep 1   # nueva: «...» elige el cliente de antes
  sal; } | run 150 -vga std
chk $T/u0.ppm busca 52 548 700 590 0 6 "Exportar esta lista a un archivo para Cuentas"
chk $T/u1.ppm busca 400 135 740 160 0 9 "2026-002"        # la copia, con el número siguiente
chk $T/u1.ppm busca 100 195 400 220 0 9 "Ana Soler"
chk $T/u1.ppm busca 400 318 740 345 0 9 "89,90"           # y las mismas líneas
chk $T/u1.ppm busca 400 170 740 195 13 9 "Pendiente de cobro"
chk $T/u2.ppm busca 150 250 650 300 0 8 "La lista se ha guardado. Se abre con Cuentas."
muestra u1 facturas_duplicada; muestra u0 facturas_pie
chk $T/c2.ppm busca 300 180 340 205 0 9 "Ana Soler"          # el cliente elegido de la lista...
chk $T/c2.ppm busca 300 210 340 236 0 9 "11111111H"          # ...con su NIF
chk $T/c2.ppm busca 300 242 340 268 0 9 "Plaza 2"            # y su dirección
muestra c1 facturas_clientes; muestra c2 facturas_cliente_puesto
mtype -i $T/f.img ::EMITIDAS.CSV 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 > $T/emi.csv
if [ "$(head -1 $T/emi.csv)" = "Número;Fecha;Nombre;NIF;Base;IVA;Retención;Total;Pagada" ] \
   && grep -qE '^2026-001;[0-9]{2}/[0-9]{2}/[0-9]{4};Ana Soler;11111111H;89,90;18,88;0,00;108,78;no$' $T/emi.csv \
   && grep -qE '^2026-002;[0-9]{2}/[0-9]{2}/[0-9]{4};Ana Soler;11111111H;89,90;18,88;0,00;108,78;no$' $T/emi.csv \
   && [ "$(wc -l < $T/emi.csv)" = 3 ]; then
  ok "EMITIDAS.CSV: una fila por factura, con importes que Cuentas entiende"
else
  ko "EMITIDAS.CSV no es lo esperado"; cat $T/emi.csv
fi

echo "== Facturas: el botón secundario (el menú contextual) =="
prepara $HVP
{ arranca
  derecho 300 300; shot y0; tecla esc       # la lista vacía: Nueva y las listas
  tecla insert; sleep 1.2
  tecla tab tab; escribe "Ana Soler"; tecla ret; sleep 2
  escribe "Cosa"; tecla tab; escribe "1"; tecla tab; escribe "10"; tecla ret; sleep 1.2
  derecho 300 272; shot y1                  # la factura abierta, sobre su línea
  tecla esc; tecla esc; sleep 1
  derecho 300 150; shot y2                  # en la lista, sobre la factura
  tecla p; sleep 0.8; aparca; shot y3       # Pagada
  tecla shift-f10; sleep 0.6; shot y4       # con el teclado: debajo de la factura elegida
  tecla esc
  derecho 300 96; sleep 0.5; shot y5        # en la barra de botones no hay menú
  sal; } | run 150 -vga std
chk $T/y0.ppm busca 300 300 400 420 0 8 "ueva factura..." busca 300 300 400 420 7 8 "mitidas" \
  busca 300 300 400 420 0 8 "ecibidas (gastos)" busca 300 300 400 420 7 8 "portar la lista a Cuentas..."
# (versión 2: el menú lleva dos más, «Emitir la factura...» y «Rectificativa...»:
# «Volver a la lista» baja dos filas, y se mira hasta 500 en vez de 460)
chk $T/y1.ppm busca 300 272 400 500 0 8 "atos de la factura..." busca 300 272 400 500 0 8 "ambiar l" \
  busca 300 272 400 500 0 8 "uitar l" busca 300 272 400 500 0 8 "olver a la lista" \
  busca 300 272 400 500 0 8 "mitir la factura..." busca 300 272 400 500 7 8 "ectificativa..."   # (un borrador: en gris)
chk $T/y2.ppm busca 300 150 400 340 0 8 "brir" busca 300 150 400 340 0 8 "plicar factura" busca 300 150 400 340 0 8 "orrar factura" \
  busca 400 130 748 152 8 2 "Pendiente"
chk $T/y3.ppm busca 400 130 748 152 8 2 "Cobrada"
chk $T/y4.ppm busca 60 150 200 340 0 8 "orrar factura"
chk $T/y5.ppm nobusca 280 90 420 300 0 8 "ueva factura..."
muestra y2 facturas_contexto; muestra y1 facturas_contexto_abierta

# ---- [versión 2] borrador y emitida, rectificativa, fechas, el archivo ----
# FACTURAS.DAT a mano: mkdat ARCHIVO VERSIÓN FACTURA... con cada factura así:
# tipo:número:aaaammdd:nombre:estado (1 emitida, 0 borrador): una línea de
# 10,00 (IVA 21 %); en la versión 1 las facturas miden 720 y no hay estado
mkdat() {
python3 - "$@" <<'PY'
import sys, struct
ruta, ver = sys.argv[1], int(sys.argv[2])
facs = []
for f in sys.argv[3:]:
    tipo, num, fecha, nom, est = f.split(':')
    b = bytearray(720 if ver < 2 else 780)
    b[0] = int(tipo); b[2] = 1
    struct.pack_into('<III', b, 4, 2100, 0, int(fecha))
    b[16:16+len(num)] = num.encode(); b[32:32+len(nom)] = nom.encode()
    b[144:148] = b'Cosa'; struct.pack_into('<ii', b, 144+36, 1000, 1000)
    if ver >= 2: b[720] = int(est)
    facs.append(bytes(b))
cab = bytearray(256); cab[0:4] = b'HFAC'; struct.pack_into('<II', cab, 4, ver, len(facs))
open(ruta, 'wb').write(bytes(cab) + b''.join(facs))
PY
}
suma() { mtype -i $T/f.img ::HISPADOS/PROGS/FACTURAS.DAT 2>/dev/null | md5sum | cut -c1-32; }
saca() { mcopy -o -n -i $T/f.img ::HISPADOS/PROGS/FACTURAS.DAT $T/sal.dat 2>/dev/null; }
# lo que se ha guardado: versión, cuántas y, de cada una, «número/estado»
leedat() {
python3 - $T/sal.dat <<'PY'
import struct, sys
d = open(sys.argv[1], 'rb').read()
ver, n = struct.unpack_from('<II', d, 4)
fs = [d[256+i*780:256+(i+1)*780] for i in range(n)]
print(ver, n, len(d), ' '.join(f[16:32].split(b'\0')[0].decode() + '/' + str(f[720]) for f in fs))
PY
}

echo "== Facturas: borrador, emitir; lo emitido no se cambia ni se borra =="
prepara $HVP
{ arranca
  tecla insert; sleep 1.2; tecla tab tab; escribe "Ana Soler"; tecla ret; sleep 2
  escribe "Cosa"; tecla tab; escribe "1"; tecla tab; escribe "10"; tecla ret; sleep 1.2
  aparca; shot b0                           # nace borrador: sin número
  tecla esc; sleep 1; shot b1
  tecla delete; sleep 1; tecla ret; sleep 1.2; shot b2   # y un borrador se borra
  tecla insert; sleep 1.2; tecla tab tab; escribe "Ana Soler"; tecla ret; sleep 2
  escribe "Cosa"; tecla tab; escribe "1"; tecla tab; escribe "10"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; shot e0; tecla ret; sleep 1.5; aparca; shot e1   # «Emitir»
  tecla f2; sleep 1; shot e2; tecla ret; sleep 1          # sus datos: no
  tecla delete; sleep 1; shot e3; tecla ret; sleep 1      # quitar una línea: no
  tecla p; sleep 0.8; aparca; shot e4                     # cobrada: sí
  tecla esc; sleep 1
  tecla delete; sleep 1; shot e5; tecla ret; sleep 1      # borrarla: no
  tecla insert; sleep 1.2; tecla tab tab; escribe "Bea Ruiz"; tecla ret; sleep 2
  escribe "Arreglo"; tecla tab; escribe "2"; tecla tab; escribe "25"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; tecla ret; sleep 1.5; aparca; shot e6   # la segunda
  tecla esc; sleep 1
  tecla delete; sleep 1; shot e7; tecla ret; sleep 1      # la última tampoco se borra
  tecla ret; sleep 1.2                                    # se abre: «Rectificar»
  clic 633 96; sleep 1.5; shot r0
  tecla tab tab tab tab tab tab tab tab tab; sleep 0.5      # (al motivo)
  escribe "Precio mal puesto"; tecla ret; sleep 2
  aparca; shot r1
  clic 554 96; sleep 1.2; shot r2; tecla ret; sleep 1.5; aparca; shot r3
  clic 474 96; sleep 1.2; tecla ret; sleep 2; tecla ret; sleep 1   # como texto
  tecla esc; sleep 1
  # la fecha de la operación: posterior a hoy, no; una anterior sale en la factura
  tecla insert; sleep 1.2; escribe "1/1/2099"; tecla tab tab; escribe "Carla"; tecla ret; sleep 1.2
  shot o0; tecla ret; sleep 1.2; tecla esc; sleep 1
  tecla insert; sleep 1.2; escribe "1/11/2026"; tecla tab tab; escribe "Carla"; tecla ret; sleep 2
  escribe "Pieza"; tecla tab; escribe "1"; tecla tab; escribe "5"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; shot o1; tecla ret; sleep 1.5; aparca; shot o2
  sal; } | run 360 -vga std
chk $T/b0.ppm busca 400 135 740 160 0 9 "Número: borrador" texto 476 125 0 9 negrita "BORRADOR DE FACTURA"
chk $T/b1.ppm busca 52 130 400 152 8 2 "borrador"
chk $T/b2.ppm busca 56 120 400 160 1 8 "No hay facturas emitidas."
chk $T/e0.ppm busca 50 150 750 450 0 8 "Se le pondrá el número 2026-001 y la fecha de hoy," \
  busca 50 150 750 450 0 8 "Después NO se podrá cambiar ni borrar (para corregirla"
chk $T/e1.ppm busca 400 135 740 160 0 9 "Número: 2026-001"
chk $T/e2.ppm busca 50 150 750 450 0 8 "Esta factura ya está emitida: no se puede cambiar;"
chk $T/e3.ppm busca 50 150 750 450 0 8 "Esta factura ya está emitida: no se puede cambiar;"
chk $T/e4.ppm busca 400 170 740 195 0 9 "Estado: Cobrada"
chk $T/e5.ppm busca 50 150 750 450 0 8 "Esta factura ya está emitida: no se puede borrar;"
chk $T/e6.ppm busca 400 135 740 160 0 9 "Número: 2026-002"
chk $T/e7.ppm busca 50 150 750 450 0 8 "Esta factura ya está emitida: no se puede borrar;"
chk $T/r0.ppm texto 198 398 0 8 negrita "Rectifica a la factura 2026-002" busca 100 150 700 500 0 8 "Motivo:"
chk $T/r1.ppm busca 400 135 740 160 0 9 "Número: borrador" texto 476 125 0 9 negrita "BORRADOR DE RECTIFICATIVA" \
  busca 400 185 740 205 0 9 "Rectifica a la factura 2026-002" \
  busca 400 200 740 222 0 9 "Motivo: Precio mal puesto" \
  busca 400 260 740 290 0 6 "-50,00"      # (la línea, elegida)
chk $T/r2.ppm busca 50 150 750 450 0 8 "Se le pondrá el número R2026-001"
chk $T/r3.ppm busca 400 135 740 160 0 9 "Número: R2026-001" texto 476 125 0 9 negrita "FACTURA RECTIFICATIVA"
chk $T/o0.ppm busca 50 150 750 450 0 8 "La fecha de la operación no puede ser posterior a hoy."
chk $T/o1.ppm busca 50 150 750 450 0 8 "Se le pondrá el número 2026-003"   # el 2 no se reutiliza
chk $T/o2.ppm busca 400 185 740 205 0 9 "Fecha de la operación: 01/11/2026"
muestra b0 facturas_borrador; muestra e0 facturas_emitir; muestra e2 facturas_no_cambia
muestra r0 facturas_rectificativa_datos; muestra r3 facturas_rectificativa
mtype -i $T/f.img ::R2026001.TXT 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 > $T/rec.txt
cr() { if grep -qE -- "$1" $T/rec.txt; then ok "rectificativa en texto: $1"; else ko "rectificativa en texto: falta «$1»"; fi; }
cr 'FACTURA RECTIFICATIVA$'
cr 'Número: R2026-001$'
cr '^Rectifica a la factura 2026-002$'
cr '^Motivo: Precio mal puesto$'
cr '^Arreglo +-2 +25,00 +-50,00$'
saca; r=$(leedat)
if [ "$r" = "2 4 3376 2026-001/1 2026-002/1 R2026-001/1 2026-003/1" ]; then
  ok "FACTURAS.DAT: versión 2, cuatro emitidas con su número"
else ko "FACTURAS.DAT: «$r»"; fi

echo "== Facturas: un FACTURAS.DAT de la versión 1 =="
prepara $HVP
mkdat $T/fac.dat 1 0:2026-005:20261201:Ana:1 1:A1:20261202:Luz:1
mcopy -o -i $T/f.img $T/fac.dat ::HISPADOS/PROGS/FACTURAS.DAT
{ arranca
  shot v0
  tecla delete; sleep 1; shot v1; tecla ret; sleep 1     # emitida: no se borra
  tecla insert; sleep 1.2; tecla tab tab; escribe "Bea"; tecla ret; sleep 2
  escribe "Otra"; tecla tab; escribe "1"; tecla tab; escribe "20"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; shot v2; tecla ret; sleep 1.5
  sal; } | run 150 -vga std
chk $T/v0.ppm busca 52 130 400 152 8 2 "2026-005" busca 52 530 748 552 0 6 "1 factura    Total: 12,10"
chk $T/v1.ppm busca 50 150 750 450 0 8 "Esta factura ya está emitida: no se puede borrar;"
chk $T/v2.ppm busca 50 150 750 450 0 8 "Se le pondrá el número 2026-006"
saca; r=$(leedat)
if [ "$r" = "2 3 2596 2026-005/1 A1/1 2026-006/1" ]; then
  ok "FACTURAS.DAT de la versión 1: leído como emitido y guardado como versión 2"
else ko "FACTURAS.DAT de la versión 1: «$r»"; fi

echo "== Facturas: la versión 1 con números repetidos (se conservan, marcados) =="
# (decisión de Claude 2) ni dañado ni callado: se abre, se avisa UNA vez con la
# lista, se trabaja (la nueva: el más alto + 1) y se guarda como versión 2 con
# la marca «repetida (v1)», que sale en la lista y en el CSV; al volver a
# abrirlo, ni aviso ni dañado. (Un v2 con repetidos SIN la marca sigue siendo
# dañado: más abajo.)
prepara $HVP
mkdat $T/fac.dat 1 0:2026-007:20260203:Ana:1 0:2026-007:20260205:Bea:1 \
  0:2026-009:20260301:Carla:1 0:2026-009:20260302:Dani:1 0:2026-009:20260303:Eva:1
mcopy -o -i $T/f.img $T/fac.dat ::HISPADOS/PROGS/FACTURAS.DAT
{ arranca
  shot z0; tecla ret; sleep 1.2; aparca; shot z1
  tecla insert; sleep 1.2; tecla tab tab; escribe "Fede"; tecla ret; sleep 2
  escribe "Otra"; tecla tab; escribe "1"; tecla tab; escribe "20"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; shot z2; tecla ret; sleep 1.5
  sal; } | run 150 -vga std
chk $T/z0.ppm busca 20 100 780 500 0 8 "Las facturas 2026-007 del 03/02/2026 y del 05/02/2026;" \
  busca 20 100 780 500 0 8 "las 2026-009 del 01/03/2026, del 02/03/2026 y del 03/03/2026" \
  busca 20 100 780 500 0 8 "tienen el mismo número; las hizo una versión anterior de Facturas." \
  busca 20 100 780 500 0 8 "Se conservan tal cual (no se pueden renumerar: ya están emitidas)." \
  busca 20 100 780 500 0 8 "Las nuevas seguirán desde el número más alto."
chk $T/z1.ppm busca 52 148 748 240 0 8 "repetida (v1)"
chk $T/z2.ppm busca 50 150 750 450 0 8 "Se le pondrá el número 2026-010"
muestra z0 facturas_repetidas_v1
saca; r=$(leedat)
m=$(python3 -c "import sys; d=open(sys.argv[1],'rb').read(); print(''.join(str(d[256+i*780+722]) for i in range(6)))" $T/sal.dat 2>/dev/null)
if [ "$r" = "2 6 4936 2026-007/1 2026-007/1 2026-009/1 2026-009/1 2026-009/1 2026-010/1" ] && [ "$m" = 111110 ]; then
  ok "repetidas de la versión 1: guardadas como versión 2, con su marca (la nueva, sin ella)"
else ko "repetidas de la versión 1: «$r» marcas «$m»"; fi
mcopy -o -i $T/f.img $T/CENTRO.INI ::HISPADOS/CENTRO.INI
{ arranca
  shot z3
  clic 166 96; sleep 1.5; tecla ret; sleep 2.5; shot z4; tecla ret; sleep 1   # «Exportar»
  sal; } | run 120 -vga std
chk $T/z3.ppm nobusca 20 100 780 500 0 8 "tienen el mismo número; las hizo una versión anterior de Facturas." \
  nobusca 20 100 780 500 0 8 "está dañado:" busca 52 148 748 260 0 8 "repetida (v1)"
chk $T/z4.ppm busca 150 250 650 300 0 8 "La lista se ha guardado. Se abre con Cuentas."
mtype -i $T/f.img ::EMITIDAS.CSV 2>/dev/null | tr -d '\r' | iconv -f CP437 -t UTF-8 > $T/rep.csv
if grep -qE '^2026-007 repetida \(v1\);03/02/2026;Ana;' $T/rep.csv && grep -qE '^2026-009 repetida \(v1\);03/03/2026;Eva;' $T/rep.csv \
   && grep -qE '^2026-010;' $T/rep.csv; then
  ok "EMITIDAS.CSV: las repetidas, con «repetida (v1)» junto al número"
else ko "EMITIDAS.CSV de las repetidas: no es lo esperado"; cat $T/rep.csv; fi

echo "== Facturas: el punto de los millares (auditoría 06/12/2026) =="
# «1.500» es mil quinientos (antes se guardaba 1,50), «1.234,56» vale (antes,
# error) y «0.250» y «12.5» siguen siendo decimales
prepara $HVP
{ arranca
  tecla insert; sleep 1.2; tecla tab tab; escribe "Ana Soler"; tecla ret; sleep 2
  escribe "Mil"; tecla tab; escribe "1"; tecla tab; escribe "1.500"; tecla ret; sleep 1.2
  tecla insert; sleep 1; escribe "Otro"; tecla tab tab; escribe "1.234,56"; tecla ret; sleep 1.2
  tecla insert; sleep 1; escribe "Kilo"; tecla tab; escribe "0.250"; tecla tab; escribe "12.5"; tecla ret; sleep 1.2
  sal; } | run 120 -vga std
saca; r=$(python3 - $T/sal.dat <<'PY2'
import struct, sys
d = open(sys.argv[1], 'rb').read()
n = struct.unpack_from('<I', d, 8)[0] if len(d) > 12 else 0
f = d[256:256+780] if n else b''
print(' '.join('%d/%d' % struct.unpack_from('<II', f, 144 + i*48 + 36) for i in range(f[2])) if f else 'nada')
PY2
)
if [ "$r" = "1000/150000 1000/123456 250/1250" ]; then
  ok "el punto de los millares: 1.500 = mil quinientos, 1.234,56 vale; 0.250 y 12.5, decimales"
else ko "el punto de los millares: «$r» (cantidad/precio de cada línea; se esperaba «1000/150000 1000/123456 250/1250»)"; fi

echo "== Facturas: guardar como texto no pisa nada sin preguntar (auditoría 06/12/2026) =="
# antes, «Texto» con el nombre FACTURAS.DAT escribía la factura encima de
# los datos (y se perdían todas), y encima de otro archivo, sin preguntar
prepara $HVP
{ arranca
  tecla insert; sleep 1.2; tecla tab tab; escribe "Ana Soler"; tecla ret; sleep 2
  escribe "Cosa"; tecla tab; escribe "1"; tecla tab; escribe "10"; tecla ret; sleep 1.2
  clic 554 96; sleep 1.2; tecla ret; sleep 1.5          # emitida: 2026-001
  # (el nombre sin la carpeta, en minúsculas: «escribe» no sabe mandar «\» ni
  # «:» con el teclado español; no_pisar mira solo el nombre)
  clic 474 96; sleep 1.2; escribe 'facturas.dat'; tecla ret; sleep 2; shot p0; tecla ret; sleep 1
  clic 474 96; sleep 1.2; tecla ret; sleep 2; tecla ret; sleep 1     # 2026001.TXT
  clic 474 96; sleep 1.2; tecla ret; sleep 2; shot p1; tecla tab ret; sleep 1   # otra vez: ¿reemplazarlo? No
  sal; } | run 150 -vga std
chk $T/p0.ppm busca 50 150 750 450 0 8 "Ese es el archivo de las facturas (o su copia):"
chk $T/p1.ppm busca 50 150 750 450 0 8 "Ya hay un archivo con ese nombre:"
saca; r=$(leedat 2>&1)
if [ "$r" = "2 1 1036 2026-001/1" ]; then ok "FACTURAS.DAT sigue siendo el de las facturas tras «Texto» con su nombre"
else ko "FACTURAS.DAT tras «Texto» con su nombre: «$(head -c 200 <<< "$r")»"; fi

echo "== Facturas: un FACTURAS.DAT de una versión más nueva; números repetidos =="
prepara $HVP
mkdat $T/fac.dat 3 0:2026-001:20261201:Ana:1
mcopy -o -i $T/f.img $T/fac.dat ::HISPADOS/PROGS/FACTURAS.DAT
s3=$(suma)
{ arranca
  shot w0; tecla ret; sleep 1.2; shot w1
  tecla insert; sleep 1.2; tecla tab tab; escribe "Ana Soler"; tecla ret; sleep 2.5; shot w2
  sal; } | run 120 -vga std
chk $T/w0.ppm busca 50 150 750 450 0 8 "Este archivo es de una versión más nueva de Facturas"
chk $T/w1.ppm busca 56 120 400 160 1 8 "No hay facturas emitidas."
chk $T/w2.ppm busca 50 150 750 450 0 8 "No se guarda: FACTURAS.DAT está dañado"
if [ "$(suma)" = "$s3" ]; then ok "FACTURAS.DAT de la versión 3: sigue igual"; else ko "FACTURAS.DAT de la versión 3: se ha escrito encima"; fi
muestra w0 facturas_version_nueva
mkdat $T/fac.dat 2 0:2026-001:20261201:Ana:1 0:2026-001:20261202:Bea:1
mcopy -o -i $T/f.img $T/fac.dat ::HISPADOS/PROGS/FACTURAS.DAT
mcopy -o -i $T/f.img $T/CENTRO.INI ::HISPADOS/CENTRO.INI
s3=$(suma)
{ arranca
  shot x0; tecla ret; sleep 1
  tecla ret; sleep 1; tecla p; sleep 1; shot x1; tecla ret; sleep 1   # cobrada: no se guarda
  sal; } | run 120 -vga std
chk $T/x0.ppm busca 50 150 750 450 0 8 "tiene dos facturas emitidas con el mismo número."
chk $T/x1.ppm busca 50 150 750 450 0 8 "No se guarda: FACTURAS.DAT está dañado"
if [ "$(suma)" = "$s3" ]; then ok "números repetidos: FACTURAS.DAT sigue igual"; else ko "números repetidos: se ha escrito encima"; fi

echo "== Facturas: con el reloj atrasado no se emite =="
prepara $HVP
mkdat $T/fac.dat 2 0:2026-001:20261201:Ana:1 0::20260301:Bea:0
mcopy -o -i $T/f.img $T/fac.dat ::HISPADOS/PROGS/FACTURAS.DAT
s3=$(suma)
{ arranca
  tecla down; sleep 0.5; tecla ret; sleep 1.2             # el borrador
  clic 554 96; sleep 1.5; shot k0; tecla ret; sleep 1
  sal; } | run 120 -vga std -rtc base=2026-03-01T10:00:00
chk $T/k0.ppm busca 50 150 750 450 0 8 "No se puede emitir: la fecha de hoy (01/03/2026) es anterior" \
  busca 50 150 750 450 0 8 "a la de la última factura emitida (01/12/2026)."
if [ "$(suma)" = "$s3" ]; then ok "reloj atrasado: no se ha emitido"; else ko "reloj atrasado: FACTURAS.DAT ha cambiado"; fi
muestra k0 facturas_reloj

if [ $fail -ne 0 ] || [ -n "${VERBOSE:-}" ]; then cat $T/fac.txt; fi
rm -rf $T
exit $fail
