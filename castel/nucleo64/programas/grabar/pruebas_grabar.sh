#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/grabar/pruebas_grabar.sh [CARPETA] - grabar discos en
# Linux (docs/64/HISPA-64.md, sección 78), con ASan y UBSan: MGRABAR (la
# lógica contra la grabadora de mentira y el lector de ISO/Joliet/UDF) y el
# servicio GRABAD de verdad con el núcleo de mentira (grabar_anfitrion.c)
# y la orden GRABAR: grabar y comprobar, lo que no se toca, el permiso, los
# fallos, borrar, leer y copiar de un disco de datos. En un espacio de red
# propio (unshare -n: el enchufe abstracto no choca con nada). Dice
# «  bien: ...» y «  MAL: ...»; la última línea, «pruebas_grabar: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:-$(mktemp -d /tmp/grabar-XXXXXX)}
mkdir -p "$T"; T=$(cd "$T" && pwd)
# [0.17] lo del servicio (unshare -n, y GRABAD que deja de ser administrador)
# pide ser root. Sin serlo, solo con sudo si se pide (PRUEBAS_SUDO=1), y
# solo si «nadie» (65534) entra en la carpeta dada; si no, eso no se mira
SERVICIO=1; POR_QUE=""
if [ "$(id -u)" != 0 ]; then
  if [ "${PRUEBAS_SUDO:-0}" != 1 ]; then SERVICIO=0; POR_QUE="sin ser root (con PRUEBAS_SUDO=1, con sudo)"
  elif ! sudo -n true 2> /dev/null; then SERVICIO=0; POR_QUE="PRUEBAS_SUDO=1, pero sudo pide contraseña"
  elif ! sudo -n -u nobody test -x "$T" 2> /dev/null; then SERVICIO=0; POR_QUE="«nadie» no entra en $T (con PRUEBAS_SUDO=1, dé una carpeta en la que entre, como /tmp/...)"; fi
fi
chmod 777 "$T"         # (GRABAD deja de ser administrador: sus cuentas las escribe como «nadie»)
BIEN=0; MAL=0
bien() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
mal() { echo "  MAL: $*"; MAL=$((MAL + 1)); }
mira() { if eval "$2"; then bien "$1"; else mal "$1"; fi; }
CF="-std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined -Wall -Wextra -Wconversion -Wno-sign-conversion"
cd "$AQUI" || exit 1
# shellcheck disable=SC2086
gcc $CF -o "$T/MGRABAR" mgrabar.c mmc.c mmc_modelo.c sha256.c discofs.c || { echo "pruebas_grabar: no compila MGRABAR"; exit 1; }
# shellcheck disable=SC2086
gcc $CF -DGRAB_ANFITRION -pthread -o "$T/GRABAD" grabad.c grab_cliente.c mmc.c sha256.c mmc_modelo.c grabar_anfitrion.c || { echo "pruebas_grabar: no compila GRABAD"; exit 1; }
# shellcheck disable=SC2086
gcc $CF -o "$T/GRABAR" grabar.c grab_cliente.c mmc.c sha256.c discofs.c || { echo "pruebas_grabar: no compila GRABAR"; exit 1; }
python3 -I "$AQUI/haz_isos.py" "$T/isos" 5 > /dev/null || { echo "pruebas_grabar: no hace las imágenes"; exit 1; }
ISO=$T/isos/prueba.iso
timeout 600 "$T/MGRABAR" "$T/isos" > "$T/mgrabar.txt" 2>&1
grep -E '^  MAL' "$T/mgrabar.txt"
L=$(tail -1 "$T/mgrabar.txt")
mira "MGRABAR ($L)" '[[ "$L" == *", 0 mal" ]]'
if [ $SERVICIO = 0 ]; then
  echo "  (el servicio GRABAD, la orden GRABAR y la ventana no se miran: $POR_QUE)"
  echo "pruebas_grabar: $BIEN bien, $MAL mal (en $T)"
  [ "$MAL" = 0 ]; exit
fi

# (sin ser root, con PRUEBAS_SUDO=1: sudo quita el entorno, así que lo de la
# grabadora de mentira, GRABAR_*, va con env)
uns() {
  if [ "$(id -u)" = 0 ]; then unshare -n -- "$@"; return; fi
  local e
  mapfile -t e < <(env | grep -E '^GRABAR_')
  sudo -n env "${e[@]}" unshare -n -- "$@"
}
# una vuelta: el servicio con lo de entorno y la orden GRABAR con sus argumentos
# (dentro de un espacio de red propio); deja la salida en $T/$N.txt, las cuentas en $T/$N.cuentas
vuelta() {
  local n=$1; shift
  rm -f "$T/$n.cuentas" "$T/$n.volcado"
  uns bash -c '
    T=$1; n=$2; shift 2
    export GRABAR_CUENTAS=$T/$n.cuentas GRABAR_VOLCADO=$T/$n.volcado
    "$T/GRABAD" --serie > "$T/$n.serv" 2>&1 &
    S=$!
    timeout 300 "$T/GRABAR" "$@" > "$T/$n.txt" 2>&1 < /dev/null
    echo "salida=$?" >> "$T/$n.txt"
    kill $S 2> /dev/null; wait $S 2> /dev/null
  ' _ "$T" "$n" "$@"
}
c() { grep -s "^$2=" "$T/$1.cuentas" | cut -d= -f2; }
igual_iso() { [ -f "$T/$1.volcado" ] && cmp -s -n "$(stat -c %s "$ISO")" "$ISO" "$T/$1.volcado"; }

GRABAR_DISCO=cd-r vuelta info INFO
mira "INFO: la grabadora y lo que graba" 'grep -q "HL-DT-ST DVDRAM GUE1N" $T/info.txt && grep -q "Graba: CD-R, CD-RW, DVD-R, DVD-RW, DVD-R DL, DVD+R, DVD+RW, DVD+R DL, DVD-RAM" $T/info.txt && grep -q "El disco: CD-R, vacío; caben 702 MB" $T/info.txt'
mira "el servicio cuenta lo de la unidad para el taller (GET CONFIGURATION)" 'grep -q "GRABAD: GET CONFIGURATION: .*0009 CD-R" $T/info.serv && grep -q "GRABAD: CD: pista a pista (TAO) sí, disco de una vez (SAO) sí, sin cortes (BUF) sí" $T/info.serv'
mira "la regla del núcleo (la prueba de GRABAD al empezar): sin permiso no pasa" 'grep -q "una orden de cambiar el disco no pasa: bien" $T/info.serv'
mira "INFO no manda ni una orden de cambiar el disco" '[ "$(c info de_escribir)" = "" ] || [ "$(c info de_escribir)" = 0 ]'

for d in cd-r dvd-r dvd+r dvd+rw; do
  GRABAR_DISCO=$d vuelta "graba-$d" IMAGEN "$ISO" --si
  mira "IMAGEN en un $d: «Grabado y comprobado: correcto»" 'grep -q "GRABAR: GRABADO Y COMPROBADO: CORRECTO" $T/graba-$d.txt'
  mira "IMAGEN en un $d: lo grabado es la imagen, octeto a octeto" 'igual_iso graba-$d'
  mira "IMAGEN en un $d: el SHA-256 del disco es el de la imagen" 'grep -q "$(sha256sum "$ISO" | cut -c1-64)" $T/graba-$d.txt'
  mira "IMAGEN en un $d: una pregunta, y nada pasa sin ella (0 negadas)" '[ "$(c graba-$d permisos)" = 1 ] && [ "$(c graba-$d negadas)" = 1 ] && [ "$(c graba-$d bloqueada)" = 0 ]'
done
GRABAR_UNIDAD=bd GRABAR_DISCO=bd-r vuelta graba-bd IMAGEN "$ISO" --si
mira "IMAGEN en un BD-R (una grabadora de Blu-ray)" 'grep -q "GRABAR: GRABADO Y COMPROBADO: CORRECTO" $T/graba-bd.txt && igual_iso graba-bd'
GRABAR_DISCO=cd-r vuelta graba-tao IMAGEN "$ISO" --si --tao
mira "IMAGEN --tao: pista a pista" 'grep -q "pista a pista (TAO)" $T/graba-tao.txt && igual_iso graba-tao'

# lo que no se toca
GRABAR_DISCO=cd-r:datos vuelta novacio IMAGEN "$ISO" --si
mira "un CD-R ya grabado: lo dice, no pregunta y no lo toca" 'grep -q "no está vacío (tiene «VIEJO»)" $T/novacio.txt && [ "$(c novacio permisos)" = "" ] && [ ! -s $T/novacio.volcado ] || { [ "$(c novacio de_escribir)" = 0 ] && [ "$(c novacio permisos)" = 0 ]; }'
GRABAR_DISCO=dvd+rw:datos vuelta novacio2 IMAGEN "$ISO" --si
mira "un DVD+RW con datos: lo dice y propone borrarlo" 'grep -q "bórrelo antes con «Borrar el disco»" $T/novacio2.txt && [ "$(c novacio2 de_escribir)" = "" ]'
GRABAR_DISCO=cd-r GRABAR_FALLO=abierta vuelta abierta IMAGEN "$ISO" --si
mira "la bandeja abierta: lo dice y no hace nada" 'grep -q "La bandeja está abierta. Ciérrela con el disco dentro." $T/abierta.txt && [ "$(c abierta permisos)" = "" ]'
GRABAR_DISCO= vuelta sindisco IMAGEN "$ISO" --si
mira "sin disco: lo dice" 'grep -q "No hay ningún disco en la grabadora" $T/sindisco.txt'
GRABAR_DISCO=dvd-rom vuelta dvdrom IMAGEN "$ISO" --si
mira "un DVD-ROM: no se puede grabar" 'grep -q "esta grabadora no puede grabarlo" $T/dvdrom.txt'
GRABAR_UNIDAD=dvdrom GRABAR_DISCO=cd-r vuelta lector IMAGEN "$ISO" --si
mira "un lector que no graba: lo dice" 'grep -q "no puede grabarlo" $T/lector.txt'
dd if=/dev/zero of="$T/grande.iso" bs=1M count=0 seek=800 2> /dev/null
GRABAR_DISCO=cd-r vuelta nocabe IMAGEN "$T/grande.iso" --si
mira "una imagen de 800 MB en un CD-R: no cabe" 'grep -q "no cabe en este CD-R" $T/nocabe.txt && [ "$(c nocabe permisos)" = "" ]'

# el permiso
GRABAR_DISCO=cd-r GRABAR_PERMISO=no vuelta sinpermiso IMAGEN "$ISO" --si
mira "el usuario dice que no: no se graba nada" 'grep -q "No se ha dado permiso para grabar" $T/sinpermiso.txt && [ "$(c sinpermiso de_escribir)" = 0 ] && [ "$(c sinpermiso negadas)" = 1 ]'
GRABAR_DISCO=cd-r GRABAR_PERMISO=nadie vuelta nadie IMAGEN "$ISO" --si
mira "nadie contesta: no se graba nada" 'grep -q "Nadie ha contestado" $T/nadie.txt && [ "$(c nadie de_escribir)" = 0 ]'
mira "la pregunta dice lo que va a pasar" 'grep -Eq "Se va a grabar «prueba.iso» \([0-9]+ MB\) en el CD-R vacío que hay en la grabadora. Lo que se grabe ya no se podrá cambiar ni borrar." $T/graba-cd-r.serv'

# los fallos
GRABAR_DISCO=cd-r GRABAR_FALLO=distinto=1000 vuelta distinto IMAGEN "$ISO" --si
mira "lo leído no es igual: lo dice, con el sector" 'grep -q "GRABAR: MAL: Se ha grabado, pero al leerlo no es igual" $T/distinto.txt && grep -q "el sector 1000" $T/distinto.txt'
GRABAR_UNIDAD=dvdram-sin-buf GRABAR_DISCO=cd-r GRABAR_FALLO=corte=500 vuelta corte IMAGEN "$ISO" --si
mira "el corte del chorro de datos (sin BUF): lo dice" 'grep -q "buffer underrun" $T/corte.txt && [ "$(c corte bloqueada)" = 0 ]'
GRABAR_DISCO=cd-r GRABAR_FALLO=corte=500 vuelta cortebuf IMAGEN "$ISO" --si
mira "el corte con BUF: la unidad lo salva y se graba bien" 'grep -q "CORRECTO" $T/cortebuf.txt && [ "$(c cortebuf cortes_salvados)" = 1 ]'
GRABAR_DISCO=dvd-r GRABAR_FALLO=espere=3 vuelta espere IMAGEN "$ISO" --si
mira "«espere» (02/04/08) una y otra vez: se graba bien" 'grep -q "CORRECTO" $T/espere.txt && igual_iso espere'
GRABAR_DISCO=dvd+r GRABAR_FALLO=defecto=300 vuelta defecto IMAGEN "$ISO" --si
mira "un defecto del disco: lo dice" 'grep -q "defectuoso o sucio" $T/defecto.txt'

# borrar
GRABAR_DISCO=cd-rw:datos vuelta borra BORRAR --si
mira "BORRAR un CD-RW con datos" 'grep -q "GRABAR: BORRADO" $T/borra.txt && [ "$(c borra permisos)" = 1 ]'
GRABAR_DISCO=cd-r:datos vuelta noborra BORRAR --si
mira "BORRAR un CD-R: no se puede, y no se toca" 'grep -q "no se puede borrar" $T/noborra.txt && [ "$(c noborra permisos)" = "" ]'
GRABAR_DISCO=dvd+rw:datos GRABAR_PERMISO=no vuelta noborra2 BORRAR --si
mira "BORRAR sin permiso: no" 'grep -q "No se ha dado permiso" $T/noborra2.txt && [ "$(c noborra2 de_escribir)" = 0 ]'
# [0.17, H17-6] el disco cambia mientras se pregunta: lo aceptado no vale para el nuevo
GRABAR_DISCO=dvd+rw:datos GRABAR_PERMISO=cambia=cd-rw:datos vuelta borracambia BORRAR --si
mira "BORRAR: si el disco cambia mientras se pregunta, no se borra el nuevo" 'grep -q "ha cambiado mientras se preguntaba" $T/borracambia.txt && [ "$(c borracambia de_escribir)" = 0 ]'
GRABAR_DISCO=cd-r GRABAR_PERMISO=cambia=dvd-r vuelta grabacambia IMAGEN "$ISO" --si
mira "GRABAR: si el disco cambia mientras se pregunta, no se graba en el nuevo" 'grep -q "ha cambiado mientras se preguntaba" $T/grabacambia.txt && [ "$(c grabacambia de_escribir)" = 0 ]'

# leer discos de datos (el servicio da los sectores; discofs.c los entiende)
for f in joliet udf iso9660; do
  GRABAR_DISCO=cd-r GRABAR_CARGA=$T/isos/$f.iso vuelta "lista-$f" LISTA /
done
mira "LISTA de un disco con Joliet" 'grep -q "ISO 9660 con Joliet, «PRUEBA_JOL»" $T/lista-joliet.txt && grep -q "\[carpeta\]     Carpeta con ñ" $T/lista-joliet.txt'
mira "LISTA de un disco UDF" 'grep -q "UDF, «PRUEBA_UDF»" $T/lista-udf.txt && grep -q "1048576  grande.bin" $T/lista-udf.txt'
mira "LISTA de un ISO 9660 a secas" 'grep -q "1048576  GRANDE.BIN" $T/lista-iso9660.txt'
GRABAR_DISCO=cd-r GRABAR_CARGA=$T/isos/udf.iso vuelta copia COPIAR "/Carpeta con ñ/LEEME.txt" "$T/leeme-copiado.txt"
mira "COPIAR un archivo de un disco UDF" 'grep -q "Hola desde Hispa-64 ñ" $T/leeme-copiado.txt'
GRABAR_DISCO=cd-r GRABAR_CARGA=$ISO vuelta comprueba COMPROBAR "$ISO"
mira "COMPROBAR un disco con la imagen" 'grep -q "GRABAR: COMPROBADO: IGUAL" $T/comprueba.txt'
GRABAR_DISCO=cd-r vuelta saca SACAR
mira "SACAR la bandeja" 'grep -q "GRABAR: SACAR bien" $T/saca.txt'
# la ventana «Grabar disco» (GRABADISCO), con la ventana de mentira de la
# oficina (su guion y sus capturas, en $T/cap; en claro y en oscuro)
"$AQUI/hazgrabar.sh" "$T/v" asan > "$T/hazgrabar.txt" 2>&1 || { mal "no compila GRABADISCO"; }
mkdir -p "$T/cap"; chmod 777 "$T/cap"
ventana() {   # NOMBRE GUION ARGUMENTOS... (con el entorno del servicio)
  local n=$1 g=$2; shift 2
  printf '%b' "$g" > "$T/$n.guion"
  uns bash -c '
    T=$1; n=$2; shift 2
    "$T/v/GRABAD" --serie > "$T/$n.serv" 2>&1 &
    S=$!
    sleep 0.5
    OFI_GUION=$T/$n.guion OFI_CAPTURAS=$T/cap timeout 300 "$T/v/GRABADISCO" "$@" > "$T/$n.txt" 2>&1 < /dev/null
    kill $S 2> /dev/null; wait $S 2> /dev/null
  ' _ "$T" "$n" "$@"
}
PASA=""; for i in $(seq 1 12); do PASA="${PASA}pasa 1\n"; done
MUCHO=""; for i in $(seq 1 90); do MUCHO="${MUCHO}pasa 1\n"; done
for tema in claro oscuro; do
  GRABAR_DISCO=cd-r GRABAR_LENTO=40 ventana "v-graba-$tema" "pasa 1\ncaptura grabar-1-listo-$tema\nescribe g\n${PASA}captura grabar-2-grabando-$tema\n${MUCHO}captura grabar-3-correcto-$tema\n" --$tema --imagen "$ISO"
  mira "la ventana ($tema): grabar y comprobar, «correcto»" 'grep -q "grabadisco: el trabajo 1 acaba: BIEN" $T/v-graba-$tema.txt && [ -s $T/cap/grabar-3-correcto-$tema.ppm ] && [ -s $T/cap/grabar-2-grabando-$tema.ppm ]'
done
GRABAR_DISCO=cd-r:datos ventana v-novacio "pasa 1\ncaptura grabar-4-no-vacio\nescribe g\npasa 1\n" --imagen "$ISO"
mira "la ventana: con un disco grabado, «Grabar» no hace nada" '[ -s $T/cap/grabar-4-no-vacio.ppm ] && ! grep -q "grabadisco: pide GRABAR" $T/v-novacio.txt'
GRABAR_DISCO= ventana v-sindisco "pasa 1\ncaptura grabar-5-sin-disco\n"
mira "la ventana: sin disco y sin imagen" '[ -s $T/cap/grabar-5-sin-disco.ppm ]'
GRABAR_DISCO=cd-r GRABAR_PERMISO=no ventana v-sinpermiso "pasa 1\nescribe g\npasa 1\npasa 1\npasa 1\ncaptura grabar-6-sin-permiso\n" --imagen "$ISO"
mira "la ventana: el usuario dice que no" 'grep -q "grabadisco: no: No se ha dado permiso" $T/v-sinpermiso.txt'
GRABAR_DISCO=dvd+rw:datos GRABAR_LENTO=5 ventana v-borra "pasa 1\ncaptura grabar-7-borrar\nescribe b\n${MUCHO}captura grabar-8-borrado\n"
mira "la ventana: borrar un DVD+RW" 'grep -q "grabadisco: el trabajo 1 acaba: BIEN" $T/v-borra.txt'
for f in "$T"/cap/*.ppm; do pnmtopng "$f" > "${f%.ppm}.png" 2> /dev/null && rm -f "$f"; done
# ASan/UBSan: nada en ningún registro
mira "ASan y UBSan: nada" '! grep -l -E "ERROR: AddressSanitizer|runtime error|LeakSanitizer" $T/*.txt $T/*.serv 2> /dev/null | grep -q .'
echo "pruebas_grabar: $BIEN bien, $MAL mal (en $T)"
[ "$MAL" = 0 ]
