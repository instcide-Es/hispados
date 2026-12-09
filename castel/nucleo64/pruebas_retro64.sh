#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/pruebas_retro64.sh PROGRAMAS SALIDA - la retrocompatibilidad de la
# oficina en Hispa-64 de verdad (QEMU, q35, por UEFI): cada gama abre los
# documentos de las anteriores, y Hispa-64, la más nueva, los de todas
# (nucleo32/oficina/retro/LEEME.txt). Una imagen con los programas de
# PROGRAMAS (los de hazlos.sh, con PLUMA, CUENTAS, PRESENTA, PUBLICA, DATOS y
# FACTURAS) y un disco FAT32 con los documentos de verdad de Hispa-8086 y de
# Hispa-386 (oficina/retro/muestras) en /DOCUMENT. Con cada programa
# («VENTANAS PROGRAMA=ARCHIVO»): abre el documento viejo, saca el
# pantallazo, Guardar (Ctrl+G) pregunta «Guardar en el formato nuevo»,
# Intro, y lo deja en el archivo nuevo; después se mira el disco desde
# fuera: el nuevo está y dice lo mismo (con los programas del anfitrión,
# ANFITRION=carpeta de hazoficina64.sh ... asan, y pluma y cuentas de sus
# anfitrion.sh), y el original sigue octeto a octeto. En Pluma se escribe
# antes «Año 2026: ñ, \ y @» con el teclado español (teclas.py).
# Deja en SALIDA los pantallazos (.png) y lo que dijo cada uno
# (.serie.txt); acaba con «retro64: N bien, M mal». Con KVM si lo hay. Los
# QEMU, cada uno en su grupo (setsid) y se paran solo con kill -- -PGID.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2")
H=${ANFITRION:-}
W=$(mktemp -d)
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
M=$AQUI/../nucleo32/oficina/retro/muestras
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
export MTOOLS_SKIP_CHECK=1 ASAN_OPTIONS=detect_leaks=0 OFI_CARPETA=$W/cfg HOME=$W/casa
nb=0; nm=0
ok() { echo "retro64: bien: $*"; nb=$((nb + 1)); }
ko() { echo "retro64: MAL: $*"; nm=$((nm + 1)); }
PROGS_DE="$P" nice "$AQUI/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { echo "retro64: imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; exit 1; }
truncate -s 64M "$W/fat.img" && mkfs.fat -F 32 -n DATOS "$W/fat.img" > /dev/null && mmd -i "$W/fat.img" ::/DOCUMENT
mcopy -i "$W/fat.img" "$M/hispa-386/presenta/PASE.PRE" "$M/hispa-386/publica/CARTEL.PUB" "$M/hispa-386/datos/SOCIOS.BDD" \
  "$M/hispa-8086/pluma/CARTA.PLU" "$M/hispa-8086/cuentas/S.CTA" ::/DOCUMENT/
mcopy -i "$W/fat.img" "$M/hispa-386/facturas/FACTURA1.DAT" ::/DOCUMENT/FACTURAS.DAT
# (RETRO64_SIN_KVM=1: sin KVM, más despacio; en el PC, QEMU 10.2 con KVM bajo WSL2 se cae a veces al arrancar)
KVM="-cpu max"; [ -w /dev/kvm ] && [ -z "${RETRO64_SIN_KVM:-}" ] && KVM="-enable-kvm -cpu host"
# PROGRAMA ARCHIVO NOMBRE «lo que dice al abrir» «lo que dice al acabar» TECLAS...: arranca, abre, pantallazo, las teclas (cada una
# con su espera: «TEXTO|lo que tiene que decir después») y para
# (si QEMU se cae antes de abrir nada -pasa alguna vez en el PC, con QEMU 10-, otra vez: hasta tres)
sesion() {
  local i
  for i in 1 2 3; do
    sesion1 "$@" && return 0
    grep -q "$4" "$S/$3.serie.txt" 2> /dev/null && return 1
    echo "retro64: (QEMU no ha llegado a abrir $2: otra vez)"; sleep 5
  done
  return 1
}
sesion1() {
  local prog=$1 arch=$2 nom=$3 pat=$4 fin=$5 lp i q t
  shift 5
  lp=$(echo "$prog" | tr A-Z a-z)
  rm -f "$W/s.txt" "$W/m.sock"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  setsid timeout 900 qemu-system-x86_64 $KVM -machine q35 -m 2048 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/fat.img",format=raw,if=none,id=d1 -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$W/s.txt" \
    -monitor unix:"$W/m.sock",server,nowait -no-reboot -nic none -rtc base=utc > /dev/null 2>&1 &
  q=$!
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "^/.*> " && break; sleep 0.2; done
  sleep 1
  python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "VENTANAS $prog=$arch{intro}" 2> /dev/null
  for i in $(seq 1 1500); do serie "$W/s.txt" | grep -q "$pat" && break; sleep 0.2; done
  sleep 4
  python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom.ppm" 2> /dev/null
  for t in "$@"; do
    python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "${t%%|*}" 2> /dev/null
    for i in $(seq 1 300); do serie "$W/s.txt" | grep -q "${t#*|}" && break; sleep 0.2; done
    sleep 2
    case "${t#*|}" in *cuadro*) python3 -I "$AQUI/pantallazo.py" foto "$W/m.sock" "$W/$nom-pregunta.ppm" 2> /dev/null ;; esac
  done
  for i in $(seq 1 300); do serie "$W/s.txt" | grep -q "$fin" && break; sleep 0.2; done
  # (que lo escrito llegue al disco: cerrar el programa y esperar)
  sleep 2; python3 -I "$AQUI/programas/teclas.py" "$W/m.sock" "{alt-f4}" 2> /dev/null; sleep 6
  kill -- -"$q" 2> /dev/null; wait "$q" 2> /dev/null
  serie "$W/s.txt" > "$S/$nom.serie.txt"
  for i in "$nom" "$nom-pregunta"; do [ -f "$W/$i.ppm" ] && convert "$W/$i.ppm" "$S/$i.png"; done
  grep -q "$pat" "$S/$nom.serie.txt" && grep -q "$fin" "$S/$nom.serie.txt"
}
saca() { rm -f "$W/$2"; mcopy -n -i "$W/fat.img" "::/DOCUMENT/$1" "$W/$2" > /dev/null 2>&1; }
dice() { grep -E "^$1: " "$S/$2.serie.txt" | tail -3 | paste -sd '|'; }
G="{ctrl-g}|cuadro «Guardar en el formato nuevo»"

if sesion PRESENTA /sata1/DOCUMENT/PASE.PRE presenta "^presenta: abierto .*PASE.PRE: 5 diapositivas" "^presenta: guardado" "$G" "{intro}|^presenta: guardado" \
   && saca PASE.hpre pase.hpre && saca PASE.PRE pase.pre && cmp -s "$W/pase.pre" "$M/hispa-386/presenta/PASE.PRE" && unzip -p "$W/pase.hpre" lamina.txt 2> /dev/null | grep -q "Banco de tiempo"; then
  ok "Presentaciones abre PASE.PRE (de Hispa-386, 5 diapositivas); Guardar pregunta «Guardar en el formato nuevo» y lo deja en PASE.hpre (con su texto, mirado fuera); el .PRE queda octeto a octeto"
else ko "el .PRE en Presentaciones: $(dice presenta presenta)"; fi
if sesion PUBLICA /sata1/DOCUMENT/CARTEL.PUB publica "^publica: abierto .*CARTEL.PUB" "^publica: guardado" "$G" "{intro}|^publica: guardado" \
   && saca CARTEL.hpub cartel.hpub && saca CARTEL.PUB cartel.pub && cmp -s "$W/cartel.pub" "$M/hispa-386/publica/CARTEL.PUB" && unzip -p "$W/cartel.hpub" lamina.txt 2> /dev/null | grep -q "GRAN FIESTA"; then
  ok "Publicaciones abre CARTEL.PUB (de Hispa-386); Guardar pregunta y lo deja en CARTEL.hpub («GRAN FIESTA», mirado fuera); el .PUB queda octeto a octeto"
else ko "el .PUB en Publicaciones: $(dice publica publica)"; fi
if sesion FACTURAS /sata1/DOCUMENT/FACTURAS.DAT facturas "^facturas: de Hispa-386 .*2 emitidas, 0 borradores y 1 recibidas" "^facturas: guardado" "$G" "{intro}|^facturas: guardado" \
   && saca FACTURAS.fac facturas.fac && saca FACTURAS.DAT facturas.dat && cmp -s "$W/facturas.dat" "$M/hispa-386/facturas/FACTURA1.DAT" \
   && grep -q "^numero=2026-001" "$W/facturas.fac" && grep -q "^numero=2026-002" "$W/facturas.fac" && grep -q "^cifras=3" "$W/facturas.fac" && grep -q "^\[recibida\]" "$W/facturas.fac"; then
  ok "Facturas abre el FACTURAS.DAT de Hispa-386 (2 emitidas y 1 recibida); Guardar pregunta y lo deja en FACTURAS.fac con sus números (2026-001, 2026-002), su serie de tres cifras y la recibida; el FACTURAS.DAT queda octeto a octeto"
  if [ -x "$H/FACTURAS" ]; then
    tr -d '\r' < "$W/facturas.fac" > "$W/f.fac"; "$H/FACTURAS" --csv "$W/f.fac" "$W/f.csv" > /dev/null 2>&1
    t=$(python3 -I "$AQUI/../nucleo32/oficina/retro/lee_viejos.py" compara-csv386 "$M/hispa-386/facturas/EMITIDA1.CSV" "$W/f.csv" 2>&1)
    if [ "$t" = "iguales 2" ]; then ok "y los importes del libro hecho en Hispa-64 son los que exportó aquel Facturas (EMITIDAS.CSV): 89,90 + 18,88 = 108,78, las dos"
    else ko "los importes del libro hecho en Hispa-64: $t"; fi
  fi
else ko "el FACTURAS.DAT en Facturas: $(dice facturas facturas)"; fi
if sesion DATOS /sata1/DOCUMENT/SOCIOS.BDD datos "^datos: cuadro «Guardar en el formato nuevo»" "^datos: convertida .*2 tablas, 4 registros" "{intro}|^datos: convertida" \
   && saca SOCIOS.sqlite socios.sqlite && saca SOCIOS.BDD socios.bdd && cmp -s "$W/socios.bdd" "$M/hispa-386/datos/SOCIOS.BDD" && [ "$(head -c 15 "$W/socios.sqlite" 2> /dev/null)" = "SQLite format 3" ] \
   && { [ ! -x "$H/DATOS" ] || "$H/DATOS" --tablas "$W/socios.sqlite" 2> /dev/null | grep -q "Socios (3)"; }; then
  ok "Datos abre SOCIOS.BDD (de Hispa-386): pregunta «Guardar en el formato nuevo» y hace SOCIOS.sqlite (2 tablas, 4 registros; leída fuera); el .BDD queda octeto a octeto"
else ko "el .BDD en Datos: $(dice datos datos)"; fi
if sesion PLUMA /sata1/DOCUMENT/CARTA.PLU pluma "^pluma: abierto .*CARTA.PLU" "^pluma: guardado" "Año 2026: ñ, \\ y @ {pausa}|^pluma: abierto" "$G" "{intro}|^pluma: guardado" \
   && saca CARTA-2.PLU carta2.plu && saca CARTA.PLU carta.plu && cmp -s "$W/carta.plu" "$M/hispa-8086/pluma/CARTA.PLU" \
   && { [ ! -x "$H/pluma" ] || { t=$("$H/pluma" --texto "$W/carta2.plu" 2>&1); grep -q "Año 2026: ñ, \\\\ y @" <<< "$t" && grep -q "Niño á Á € ¡ ¿ç" <<< "$t"; }; }; then
  ok "Pluma abre CARTA.PLU (de Pluma de Hispa-8086), se le escribe «Año 2026: ñ, \\ y @» (el teclado español) y Guardar pregunta y lo deja en CARTA-2.PLU con lo de antes («Niño á Á € ¡ ¿ç») y lo nuevo; el original queda octeto a octeto"
else ko "el .PLU de Hispa-8086 en Pluma: $(dice pluma pluma)"; fi
if sesion CUENTAS /sata1/DOCUMENT/S.CTA cuentas "^cuentas: abierto S.CTA" "^cuentas: guardado" "$G" "{intro}|^cuentas: guardado" \
   && saca S.HOJ s.hoj && saca S.CTA s.cta && cmp -s "$W/s.cta" "$M/hispa-8086/cuentas/S.CTA" && grep -a -q "=SUMA(A4:C4;5)" "$W/s.hoj" && grep -a -q "=PROMEDIO(A4:C4)" "$W/s.hoj"; then
  ok "Cuentas abre S.CTA (de Cuentas de Hispa-8086) y Guardar lo deja en S.HOJ con sus fórmulas; el .CTA queda octeto a octeto"
else ko "el .CTA de Hispa-8086 en Cuentas: $(dice cuentas cuentas)"; fi
echo "retro64: $nb bien, $nm mal"
rm -rf "$W"
[ $nm = 0 ]
