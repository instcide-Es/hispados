#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/prueba_copia_nueva.sh - Hispa-Servidor: la
# prueba de copia_nueva.sh en el anfitrión, sin Hispa (con el sh de BusyBox,
# el mismo que lo corre en Hispa), en un /sistema de mentira en una carpeta
# temporal: un sistema bueno se escribe en la otra copia con su modulos.cfg y
# el grubenv; uno con un nombre en prog/ que no vale para GRUB (un espacio,
# un salto de línea, una «;») no: MAL, y el grubenv y la copia de ahora sin
# tocar. No hace falta ser root (el «id -u» se finge).
# Última línea: «copia_nueva: N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
BB=$(command -v busybox) || { echo "prueba_copia_nueva: sin busybox"; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
mkdir -p "$W/bin"; printf '#!/bin/sh\necho 0\n' > "$W/bin/id"; chmod +x "$W/bin/id"
sed "s|^S=/sistema$|S=$W/sistema|" "$AQUI/copia_nueva.sh" > "$W/copia_nueva.sh"
grep -q "^S=$W/sistema$" "$W/copia_nueva.sh" || { echo "prueba_copia_nueva: no se encuentra «S=/sistema» en copia_nueva.sh"; exit 2; }
prepara() {   # el /sistema de mentira: en marcha la A
  rm -rf "$W/sistema"; mkdir -p "$W/sistema/boot/A/prog"
  echo "HISPA64-VIEJO" > "$W/sistema/boot/A/HISPA64.BIN"
  printf 'actual=A\nnueva=\nprobar=\n' > "$W/sistema/boot/grubenv"
  head -c 1024 /dev/zero | tr '\0' '#' | head -c $((1024 - $(wc -c < "$W/sistema/boot/grubenv"))) >> "$W/sistema/boot/grubenv"
}
haz_h64() {   # SALIDA NOMBRE_RARO(vacío: ninguno)
  rm -rf "$W/t"; mkdir -p "$W/t/prog"
  echo "0.16.9" > "$W/t/VERSION"; echo "NUCLEO-NUEVO" > "$W/t/HISPA64.BIN"; echo "simbolos" > "$W/t/HISPA64.SIM"
  echo a > "$W/t/prog/ENTRAR"; echo b > "$W/t/prog/SSHD.xz"; echo c > "$W/t/prog/nginx.H64P"; echo d > "$W/t/prog/ENTRAR.sig"
  echo e > "$W/t/prog/libstdc++.so.6"   # (la del compilador cruzado: su «+» vale)
  (cd "$W/t" && find . -type f ! -name SUMAS.TXT | sed 's|^\./||' | LC_ALL=C sort | while IFS= read -r f; do sha256sum "$f"; done > SUMAS.TXT)
  # (el raro, fuera de SUMAS.TXT: que lo pare el filtro de nombres, no la suma)
  [ -n "$2" ] && echo x > "$W/t/prog/$2"
  (cd "$W/t" && tar -cf "$1" .)
}
corre() { PATH="$W/bin:$PATH" "$BB" sh "$W/copia_nueva.sh" "$1" 2>&1; }
# 1. el bueno
prepara; haz_h64 "$W/bueno.H64" ""
o=$(corre "$W/bueno.H64"); c=$?
m=$(cat "$W/sistema/boot/B/modulos.cfg" 2> /dev/null)
if [ $c = 0 ] && grep -q "^copia_nueva: bien (la copia B" <<< "$o" && grep -q "^module2 /boot/B/prog/SSHD.xz SSHD$" <<< "$m" \
   && grep -q "^module2 /boot/B/prog/ENTRAR ENTRAR$" <<< "$m" && grep -q "^module2 /boot/B/prog/libstdc++.so.6 libstdc++.so.6$" <<< "$m" && ! grep -q "sig" <<< "$m" && [ "$(grep -c . <<< "$m")" = 4 ] \
   && grep -q "^nueva=B$" "$W/sistema/boot/grubenv" && grep -q "^probar=1$" "$W/sistema/boot/grubenv"; then
  ok "un sistema bueno: la copia B escrita, modulos.cfg con sus 4 módulos (sin las .sig; SSHD.xz como SSHD; libstdc++.so.6, con su «+») y el grubenv (nueva=B probar=1)"
else ko "el bueno (código $c): $(tail -n 3 <<< "$o" | paste -sd '|') | $(paste -sd '|' <<< "$m")"; fi
# 1 bis. el mutante: con el comprobador de nombres de antes (sin el «+»), ese
# mismo sistema bueno se rechazaba entero («un nombre que no vale»): ningún
# sistema hecho con el compilador cruzado (libstdc++.so.6) se podía actualizar
sed 's/\*\[!A-Za-z0-9\._+-\]\*/*[!A-Za-z0-9._-]*/' "$W/copia_nueva.sh" > "$W/copia_vieja.sh"
if cmp -s "$W/copia_nueva.sh" "$W/copia_vieja.sh"; then ko "el mutante no se ha podido hacer (el comprobador de nombres de copia_nueva.sh ha cambiado de forma)"
else
  prepara; cp "$W/sistema/boot/grubenv" "$W/grubenv.antes"
  o=$(PATH="$W/bin:$PATH" "$BB" sh "$W/copia_vieja.sh" "$W/bueno.H64" 2>&1); c=$?
  if [ $c = 1 ] && grep -q "^copia_nueva: MAL: un programa con un nombre que no vale para GRUB" <<< "$o" && cmp -s "$W/grubenv.antes" "$W/sistema/boot/grubenv" && [ ! -e "$W/sistema/boot/B/modulos.cfg" ]; then
    ok "con el comprobador de antes (sin el «+»), ese mismo sistema se rechaza: la prueba lo ve"
  else ko "el mutante (el comprobador sin el «+») no falla (código $c): $(tail -n 2 <<< "$o" | paste -sd '|')"; fi
fi
# 2. nombres que no valen para GRUB
for raro in "CON ESPACIO" "$(printf 'DOS\nmultiboot2 x')" "A;B" "ñandú"; do
  prepara; cp "$W/sistema/boot/grubenv" "$W/grubenv.antes"
  haz_h64 "$W/raro.H64" "$raro"
  o=$(corre "$W/raro.H64"); c=$?
  if [ $c = 1 ] && grep -q "^copia_nueva: MAL: un programa con un nombre que no vale para GRUB" <<< "$o" && cmp -s "$W/grubenv.antes" "$W/sistema/boot/grubenv" \
     && [ ! -e "$W/sistema/boot/B/modulos.cfg" ] && [ ! -e "$W/sistema/boot/B/modulos.cfg.nuevo" ] && [ "$(cat "$W/sistema/boot/A/HISPA64.BIN")" = HISPA64-VIEJO ]; then
    ok "un nombre que no vale («$(tr '\n' '/' <<< "$raro")»): MAL, sin modulos.cfg, el grubenv y la copia A sin tocar"
  else ko "el nombre «$(tr '\n' '/' <<< "$raro")» (código $c): $(tail -n 2 <<< "$o" | paste -sd '|')"; fi
done
echo "copia_nueva: $BIEN bien, $MAL mal"
[ $MAL = 0 ]
