#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/licencias/pruebas_licencias.sh - [licencias] las pruebas de las
# licencias de Hispa-64 e Hispa-Servidor (docs/64/HISPA-64.md, «Las licencias
# de lo que va en la imagen»; docs/64/SERVIDOR.md, sección 21). En el
# anfitrión, sin QEMU (segundos):
#   - paquetes/terceros.py comprueba: la tabla de SERVIDOR.md es la de las
#     recetas y todo lo que bajan tiene su licencia;
#   - terceros.py oferta de cada paquete: lo GPL lleva la oferta con
#     hispados.es/fuentes, su URL y su SHA-256;
#   - licencias64.py hace LICENCIAS: la GPL-3.0 de GRUB (su SHA-256, la de la
#     FSF), la GPL-2.0 de Hispa, GRUB.TXT con la versión de los paquetes y las
#     fuentes en Launchpad, el cambio de relocator.mod, y cada carpeta de
#     terceros/ que puede ir en Hispa-64 con su licencia (y las crates de Rust
#     «dentro», con el Navegador);
#   - en terceros/, cada «ver ARCHIVO» de un LEEME.txt existe;
#   - grubmods.py --explica dice el octeto que cambia (con el GRUB del equipo).
# Con IMAGEN (hispa64.img o -servidor.img) y/o CD (.iso): LICENCIAS está en
# la partición EFI (mtools) y en el CD (xorriso), con lo de arriba.
#   pruebas_licencias.sh CARPETA [IMAGEN] [CD]
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(dirname "$AQUI")
R=$(dirname "$(dirname "$N64")")
T=${1:?uso: pruebas_licencias.sh CARPETA [IMAGEN] [CD]}
IMG=${2:-}; CD=${3:-}
mkdir -p "$T"; T=$(cd "$T" && pwd)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
echo "== licencias de Hispa-64 e Hispa-Servidor =="

o=$(python3 -I "$N64/paquetes/terceros.py" comprueba 2>&1); c=$?
if [ $c = 0 ]; then ok "$o"; else ko "terceros.py comprueba: $(paste -sd ' ' <<< "$o")"; fi

# lo que pide las fuentes, con su oferta
for p in nginx php acme mariadb; do
  o=$(python3 -I "$N64/paquetes/terceros.py" oferta $p 2>&1)
  case $p in nginx) gpl="" ;; php) gpl="autoridades de Mozilla" ;; acme) gpl="BusyBox" ;; mariadb) gpl="MariaDB Server" ;; esac
  url=$(grep -m1 -oE 'https://[^ ]+\.(tar\.gz|tar\.xz|tar\.bz2|zip)' <<< "$o")
  if [ -n "$url" ] && grep -qE '^    SHA-256: [0-9a-f]{64}$' <<< "$o" \
     && { [ -z "$gpl" ] && ! grep -q "^OFERTA" <<< "$o" || { [ -n "$gpl" ] && grep -q "^OFERTA DE LAS FUENTES. .*$gpl" <<< "$o" && grep -q "https://hispados.es/fuentes/" <<< "$o"; }; }; then
    ok "terceros.py oferta $p: la URL ($(basename "$url")), su SHA-256$([ -n "$gpl" ] && echo " y la oferta (hispados.es/fuentes) por $gpl")"
  else ko "terceros.py oferta $p no dice lo que debe: $(head -12 <<< "$o" | paste -sd '|')"; fi
done
# una receta cambiada sin cambiar la tabla: comprueba tiene que fallar
F=$T/doc-viejo.md
sed 's/f867314ada32e717b949930859656c48a72dc6657aec598db58af2f98a40e1c1/0000000000000000000000000000000000000000000000000000000000000000/' "$R/docs/64/SERVIDOR.md" > "$F"
if ! python3 -I "$N64/paquetes/terceros.py" comprueba "$F" > "$T/viejo.txt" 2>&1 && grep -q "no es la de las recetas" "$T/viejo.txt"; then
  ok "terceros.py comprueba: con una suma de la tabla que no es la de la receta, falla («$(head -1 "$T/viejo.txt" | cut -c1-80)…»)"
else ko "terceros.py comprueba no ve la tabla desincronizada: $(paste -sd ' ' "$T/viejo.txt")"; fi

# LICENCIAS, con una unidad de mentira con el Navegador
P=$T/prog; mkdir -p "$P"; : > "$P/WebContent"
if python3 -I "$AQUI/licencias64.py" "$T/LICENCIAS" "$P" > "$T/l64.txt" 2> "$T/l64-err.txt"; then
  ok "licencias64.py: $(cat "$T/l64.txt")"
else ko "licencias64.py falla: $(paste -sd ' ' "$T/l64.txt" "$T/l64-err.txt")"; fi
L=$T/LICENCIAS
mira_lic() {   # CARPETA QUÉ: lo de dentro de una LICENCIAS sacada
  local L=$1 q=$2 falta="" f n
  for f in LEEME.TXT HISPA/GPL-2.0.TXT GRUB/GPL-3.0.TXT GRUB/GRUB.TXT GRUB/RELOCATOR-CAMBIO.TXT \
           TERCEROS/sinonimos/LGPL-2.1.txt TERCEROS/libde265/COPYING TERCEROS/autoridades-mozilla/MPL-2.0.txt \
           TERCEROS/noto-emoji/OFL.txt TERCEROS/musl/COPYRIGHT TERCEROS/lua/LICENCIA-lua.h.txt TERCEROS/freetype/FTL.TXT; do
    [ -s "$L/$f" ] || falta="$falta $f"
  done
  [ "$(sha256sum < "$L/GRUB/GPL-3.0.TXT" | cut -c1-64)" = 3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986 ] || falta="$falta (GPL-3.0.TXT no es la de la FSF)"
  cmp -s "$L/HISPA/GPL-2.0.TXT" "$R/LICENSE" || falta="$falta (GPL-2.0.TXT no es LICENSE)"
  tr -d '\r' < "$L/GRUB/GRUB.TXT" | grep -qE "^      https://launchpad.net/ubuntu/\+source/grub2(-unsigned)?/[0-9]" || falta="$falta (GRUB.TXT sin Launchpad)"
  tr -d '\r' < "$L/LEEME.TXT" | grep -q "https://hispados.es/fuentes/" || falta="$falta (LEEME.TXT sin la oferta)"
  for d in "$R"/terceros/*/; do
    n=$(basename "$d")
    case " nanosvg netsurf quickjs " in *" $n "*) continue ;; esac
    [ -n "$(ls -A "$L/TERCEROS/$n" 2> /dev/null)" ] || falta="$falta TERCEROS/$n"
  done
  if [ -z "$falta" ]; then ok "$q: LEEME.TXT, la GPL-2.0 de Hispa, la GPL-3.0 de GRUB (la de la FSF) y GRUB.TXT (Launchpad), el cambio de relocator.mod, y las $(ls "$L/TERCEROS" | wc -l) carpetas de terceros con su licencia"
  else ko "$q: falta:$falta"; fi
}
mira_lic "$L" "LICENCIAS (licencias64.py)"
nc=$(grep -cE '^\S+ \S+ +dentro' "$R/terceros/rust-crates/LEEME.txt")
nh=$(find "$L/TERCEROS/rust-crates" -mindepth 1 -maxdepth 1 -type d | wc -l)
sin=$(for d in "$L"/TERCEROS/rust-crates/*/; do ls "$d" | grep -qivE '^LICENCIA.TXT$' || tr -d '\r' < "$d/LICENCIA.TXT" | grep -qE "^(La licencia MIT|  *Apache License)" || basename "$d"; done | paste -sd ' ')
if [ "$nc" = "$nh" ] && [ -z "$sin" ]; then ok "con el Navegador, las licencias de las $nh crates de Rust de dentro (sacadas de su .crate)"
else ko "las crates de Rust: $nh de $nc; sin licencia sacada: $sin"; fi
# y sin el Navegador, sin ellas
rm -f "$P/WebContent"
python3 -I "$AQUI/licencias64.py" "$T/L2" "$P" > /dev/null 2>&1
if [ -d "$T/L2/TERCEROS/rust-crates" ] && [ "$(find "$T/L2/TERCEROS/rust-crates" -mindepth 1 -type d | wc -l)" = 0 ]; then ok "sin el Navegador, sin las licencias de cada crate (solo el LEEME de rust-crates)"
else ko "sin el Navegador también van las crates"; fi
# [nada de otros entra callado] una carpeta nueva de terceros/ sin archivo de
# licencia, o una .crate nueva sin su línea en rust-crates/LEEME.txt: no se hace
F3=$(mktemp -d "$T/terceros-falso.XXXXXX")
for d in "$R"/terceros/*/; do [ "$(basename "$d")" = rust-crates ] || ln -s "$d" "$F3/$(basename "$d")"; done
mkdir "$F3/rust-crates" "$F3/nuevo"
for f in "$R"/terceros/rust-crates/*; do ln -s "$f" "$F3/rust-crates/"; done
printf 'Una biblioteca nueva, con su licencia sin traer.\n' > "$F3/nuevo/LEEME.txt"
printf 'int nuevo(void) { return 0; }\n' > "$F3/nuevo/nuevo.c"; printf 'Fulano\n' > "$F3/nuevo/AUTHORS"
o1=$(LICENCIAS_TERCEROS=$F3 python3 -I "$AQUI/licencias64.py" "$T/L4" "$P" 2>&1); c1=$?
rm -r "$F3/nuevo"
# pl_mpeg pasa solo por estar en EN_EL_LEEME: lo mismo con otro nombre, para
ln -s "$R/terceros/pl_mpeg" "$F3/pl_mpeg_fuera_de_la_lista"
o4=$(LICENCIAS_TERCEROS=$F3 python3 -I "$AQUI/licencias64.py" "$T/L7" "$P" 2>&1); c4=$?
rm "$F3/pl_mpeg_fuera_de_la_lista"; cp "$R"/terceros/rust-crates/adler2-2.0.1.crate "$F3/rust-crates/nueva-9.9.9.crate"
o2=$(LICENCIAS_TERCEROS=$F3 python3 -I "$AQUI/licencias64.py" "$T/L5" "$P" 2>&1); c2=$?
rm -f "$F3/rust-crates/nueva-9.9.9.crate"
o3=$(LICENCIAS_TERCEROS=$F3 python3 -I "$AQUI/licencias64.py" "$T/L6" "$P" 2>&1); c3=$?
if [ $c1 != 0 ] && grep -q "terceros/nuevo no trae archivo de licencia" <<< "$o1" && [ $c4 != 0 ] && grep -q "pl_mpeg_fuera_de_la_lista no trae" <<< "$o4" && [ $c2 != 0 ] && grep -q "nueva-9.9.9" <<< "$o2" && [ $c3 = 0 ]; then
  ok "nada de otros entra callado: una carpeta nueva con código, LEEME y AUTHORS pero sin licencia, pl_mpeg fuera de EN_EL_LEEME y una .crate sin su línea en el LEEME paran licencias64.py; sin ellas, va"
else ko "lo nuevo de terceros/ sin licencia entra callado: ($c1) $(tail -1 <<< "$o1") | ($c4) $(tail -1 <<< "$o4") | ($c2) $(tail -1 <<< "$o2") | ($c3) $(tail -1 <<< "$o3")"; fi

# GRUB_FIJO=1 con un GRUB distinto del fijado: no se hace
v=$(python3 -I "$AQUI/licencias64.py" --grub 2>&1); cv=$?
if [ $cv = 0 ]; then ok "el GRUB de este equipo es el de grub.fijo: $(head -1 <<< "$v")"
else
  if GRUB_FIJO=1 python3 -I "$AQUI/licencias64.py" "$T/L3" "$P" > /dev/null 2>&1; then ko "GRUB_FIJO=1 con otro GRUB ($(head -1 <<< "$v")) y se hace igual"
  else ok "GRUB de este equipo distinto del fijado ($(grep -m1 distinto <<< "$v")): con GRUB_FIJO=1 no se hace"; fi
fi

# grubmods.py --explica
RM=/usr/lib/grub/x86_64-efi/relocator.mod
if [ -f $RM ]; then
  e=$(python3 -I "$N64/grubmods.py" --explica $RM 2>&1)
  if grep -qE "^  sección [0-9]+ \(\.text\): sh_flags 0x6 -> 0x7" <<< "$e" && grep -qE "^  [0-9]+: 06 -> 07$" <<< "$e" && [ "$(grep -cE '^  [0-9]+: [0-9a-f]{2} -> ' <<< "$e")" = 1 ]; then
    ok "grubmods.py --explica: $(grep -m1 '^  sección' <<< "$e" | sed 's/^ *//'); un solo octeto ($(grep -m1 -E '^  [0-9]+: ' <<< "$e" | sed 's/^ *//'))"
  elif grep -q "^Sin cambios" <<< "$e"; then ok "grubmods.py --explica: este relocator.mod no necesita el cambio"
  else ko "grubmods.py --explica no dice lo esperado: $(head -14 <<< "$e" | paste -sd '|')"; fi
else echo "  (sin $RM: no se prueba grubmods.py --explica)"; fi

# terceros/: cada «ver ARCHIVO» de un LEEME.txt existe
falta=$(cd "$R/terceros" && for f in */LEEME.txt; do
  d=$(dirname "$f")
  grep -oE "ver [A-Z][A-Za-z0-9_.-]*[A-Za-z0-9]" "$f" | cut -c5- | while read -r x; do
    [ -n "$(find "$d" -name "$x" -print -quit)" ] || echo "$d:$x"
  done
done | paste -sd ' ')
if [ -z "$falta" ]; then ok "terceros/: cada «ver ARCHIVO» de los LEEME.txt está ($(cd "$R/terceros" && grep -ohE "ver [A-Z][A-Za-z0-9_.-]*[A-Za-z0-9]" */LEEME.txt | wc -l) referencias)"
else ko "terceros/: los LEEME.txt dicen «ver» archivos que no están: $falta"; fi

# [L-2] la fecha del cambio de relocator.mod (la de la imagen), en GRUB.TXT y
# RELOCATOR-CAMBIO.TXT de una LICENCIAS sacada de una imagen
mira_fecha() {   # CARPETA QUÉ
  local f; f=$(tr -d '\r' < "$1/GRUB/RELOCATOR-CAMBIO.TXT" | grep -oE '^Cambiado por Hispa-64 el [0-9]{4}-[0-9]{2}-[0-9]{2}')
  if [ -n "$f" ] && tr -d '\r' < "$1/GRUB/GRUB.TXT" | grep -q "CAMBIADO EL ${f##* el }"; then ok "$2: la fecha del cambio de relocator.mod, la de la imagen (${f##* el }), en RELOCATOR-CAMBIO.TXT y en GRUB.TXT"
  else ko "$2: sin la fecha del cambio de relocator.mod en RELOCATOR-CAMBIO.TXT o GRUB.TXT"; fi
}
# [L-7] cada .H64P, el texto de cada licencia de lo que lleva (de LICENCIAS/PAQUETES)
mira_paquetes() {   # CARPETA (LICENCIAS/PAQUETES)
  local P=$1 falta="" l p a t
  while read -r p a t; do
    [ -d "$P/$p" ] || continue
    grep -qF -- "$t" "$P/$p/$a" 2> /dev/null || falta="$falta $p/$a(«$t»)"
  done <<'L'
nginx nginx-LICENSE.txt Redistribution and use in source and binary forms
nginx openssl-LICENSE.txt Apache License
nginx pcre2-LICENCE.md PCRE2 Licence
nginx zlib-LICENSE.txt Jean-loup Gailly
nginx musl-COPYRIGHT.txt musl as a whole is licensed under the following standard MIT license
nginx gcc-RUNTIME-EXCEPTION-3.1.txt GCC RUNTIME LIBRARY EXCEPTION
nginx gcc-GPL-3.0.txt GNU GENERAL PUBLIC LICENSE
nginx FUENTES.TXT SHA-256:
php php-LICENSE.txt The PHP License, version 3.01
php openssl-LICENSE.txt Apache License
php curl-COPYING.txt COPYRIGHT AND PERMISSION NOTICE
php zlib-LICENSE.txt Jean-loup Gailly
php autoridades-mozilla-MPL-2.0.txt Mozilla Public License Version 2.0
php musl-COPYRIGHT.txt musl as a whole is licensed under the following standard MIT license
php gcc-RUNTIME-EXCEPTION-3.1.txt GCC RUNTIME LIBRARY EXCEPTION
php gcc-GPL-3.0.txt GNU GENERAL PUBLIC LICENSE
php FUENTES.TXT OFERTA DE LAS FUENTES
acme acme.sh-LICENSE.md GNU GENERAL PUBLIC LICENSE
acme busybox-LICENSE.txt GNU GENERAL PUBLIC LICENSE
acme openssl-LICENSE.txt Apache License
acme musl-COPYRIGHT.txt musl as a whole is licensed under the following standard MIT license
acme gcc-RUNTIME-EXCEPTION-3.1.txt GCC RUNTIME LIBRARY EXCEPTION
acme gcc-GPL-3.0.txt GNU GENERAL PUBLIC LICENSE
acme FUENTES.TXT OFERTA DE LAS FUENTES
mariadb MARIADB-LICENCIA.TXT ========== COPYING de MariaDB
mariadb MARIADB-LICENCIA.TXT MariaDB Server
mariadb MARIADB-LICENCIA.TXT ========== COPYING de ncurses
mariadb MARIADB-LICENCIA.TXT ========== LICENSE de {fmt}
mariadb MARIADB-LICENCIA.TXT ========== LICENCE.md de PCRE2
mariadb MARIADB-LICENCIA.TXT musl as a whole is licensed under the following standard MIT license
mariadb MARIADB-LICENCIA.TXT GCC RUNTIME LIBRARY EXCEPTION
mariadb MARIADB-FUENTES.TXT OFERTA DE LAS FUENTES
L
  # (y la excepción de wolfSSL, tal cual)
  if [ -d "$P/mariadb" ] && ! grep -qF "When this wolfSSL Software is combined with the" "$P/mariadb/MARIADB-LICENCIA.TXT"; then falta="$falta mariadb/MARIADB-LICENCIA.TXT(la excepción de wolfSSL)"; fi
  if [ -z "$falta" ]; then ok "LICENCIAS/PAQUETES: cada paquete con el texto de cada licencia de lo que lleva (nginx BSD-2, OpenSSL Apache-2.0, PCRE2, zlib, PHP-3.01, curl, MPL-2.0, acme.sh y BusyBox GPL, MariaDB, la excepción de wolfSSL, ncurses, {fmt}, musl y la excepción de GCC) y su oferta"
  else ko "LICENCIAS/PAQUETES: falta:$falta"; fi
}

# la imagen y el CD
if [ -n "$IMG" ]; then
  E=$T/img-licencias; rm -rf "$E"; mkdir -p "$E"
  off=$(( $(sgdisk -i 1 "$IMG" | awk '/First sector/ {print $3}') * 512 ))
  if MTOOLS_SKIP_CHECK=1 mcopy -s -n -i "$IMG@@$off" ::LICENCIAS "$E/" 2> "$T/mcopy.txt"; then
    mira_lic "$E/LICENCIAS" "la imagen $(basename "$IMG") (partición EFI, \\LICENCIAS: $(find "$E/LICENCIAS" -type f | wc -l) archivos)"
    mira_fecha "$E/LICENCIAS" "la imagen $(basename "$IMG")"
    [ -d "$E/LICENCIAS/PAQUETES" ] && mira_paquetes "$E/LICENCIAS/PAQUETES"
    if MTOOLS_SKIP_CHECK=1 mdir -i "$IMG@@$off" ::LICENCIAS/PAQUETES > /dev/null 2>&1; then
      ok "la imagen lleva LICENCIAS/PAQUETES: $(ls "$E/LICENCIAS/PAQUETES" | paste -sd ' ') ($(ls "$E"/LICENCIAS/PAQUETES/*/ | grep -c 'FUENTES.TXT') con FUENTES.TXT)"
    fi
  else ko "la imagen no lleva \\LICENCIAS en la partición EFI: $(paste -sd ' ' "$T/mcopy.txt")"; fi
fi
if [ -n "$CD" ]; then
  E=$T/cd-licencias; rm -rf "$E"; mkdir -p "$E"
  if xorriso -osirrox on -indev "$CD" -extract /LICENCIAS "$E/LICENCIAS" > "$T/xorriso.txt" 2>&1; then
    mira_lic "$E/LICENCIAS" "el CD $(basename "$CD") (/LICENCIAS: $(find "$E/LICENCIAS" -type f | wc -l) archivos)"
    mira_fecha "$E/LICENCIAS" "el CD $(basename "$CD")"
  else ko "el CD no lleva /LICENCIAS: $(tail -3 "$T/xorriso.txt" | paste -sd ' ')"; fi
fi

echo "== licencias: $BIEN bien, $MAL mal =="
[ $MAL = 0 ]
