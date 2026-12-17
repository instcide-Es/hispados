#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/prueba_arranque64.sh [SALIDA] - Hispa-64, el arranque seguro
# (arranque64.cas; docs/64/HISPA-64.md, sección 85): el driver que tumba el
# arranque se desactiva solo. Idea de LiberNT 660491d4 (sin código).
# En QEMU (BIOS, q35, un disco IDE que guarda lo escrito: la imagen de
# prueba de imagen.sh, con su partición de pruebas HISPA64.PRB, donde van
# ARRANQUE.TXT y ARRANQUE.EST). «wifi=simula» lanza WIFID; con
# «prueba=cuelga=WIFID» el núcleo se queda colgado, sin interrupciones, al ir
# a lanzarlo (el driver de prueba que tumba el arranque):
#   a) cuelga: ARRANQUE.EST dice «estado=empezando WIFID»;
#   b) sin «prueba=cuelga» (la línea de GRUB, cambiada en la imagen): llega
#      al intérprete y a los 10 s «escritorio OK»: la cuenta, a cero;
#   c), d) cuelga dos veces seguidas (la segunda, «van 1»);
#   e) el tercero no lo lanza (WIFID SE DESACTIVA), llega al intérprete;
#      ARRANQUE lo dice; ARRANQUE REACTIVAR WIFID (uid 0: «sincasa») lo
#      vuelve a activar;
#   f) y el siguiente lo lanza otra vez (y vuelve a colgarse: estaba activado);
#   g) «minimo»: ni WIFID; ARRANQUE lo dice;
#   h) el escritorio (VENTANAS) con WIFID desactivado: el aviso fijo, en
#      español, del sistema;
#   i) solo ARRANQUE.NUE (la corriente se fue a medias): se lee.
# Para no rehacerlo todo: NUCLEO_DE=CARPETA y PROGS_DE=CARPETA (como
# programas/wddm/prueba_wddm_salida.sh). Con KVM si lo hay.
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
T=${1:-$(mktemp -d /tmp/arranque64.XXXXXX)}; mkdir -p "$T"
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
export MTOOLS_SKIP_CHECK=1
P="$T/prog"; rm -rf "$P"; mkdir -p "$P"
if [ -n "${PROGS_DE:-}" ]; then cp "$PROGS_DE"/* "$P/"; else "$AQUI/programas/hazlos.sh" "$P" > "$T/hazlos.txt" 2>&1 || ko "hazlos.sh no hace los programas"; fi
for f in ORDENES ARRANQUE WIFID VENTANAS; do [ -x "$P/$f" ] || ko "falta $f entre los programas"; done
ACEL=tcg; [ -w /dev/kvm ] && ACEL=kvm:tcg
LINEA_C="apagar sinpruebas sincasa escribir ordenes wifi=simula prueba=cuelga=WIFID"
LINEA_N="apagar sinpruebas sincasa escribir ordenes wifi=simula"
echo "== [arranque seguro] Hispa-64: el driver que tumba el arranque se desactiva solo =="
if ! PROGS_DE="$P" NUCLEO_DE="${NUCLEO_DE:-}" BIOS=1 "$AQUI/imagen.sh" "$T/img" prueba "$LINEA_C" > "$T/imagen.txt" 2>&1; then
  ko "imagen.sh no hace la imagen: $(tail -2 "$T/imagen.txt" | paste -sd ' ')"; echo "RESULTADO: $BIEN bien, $MAL mal"; exit 1
fi
I="$T/img/hispa64.img"
ESP="$I@@$((2048 * 512))"
PRB="$I@@$(( $(sgdisk -i 2 "$I" | awk '/First sector/ {print $3}') * 512 ))"
linea() {   # la línea de la entrada de GRUB (en la imagen)
  mcopy -n -i "$ESP" ::boot/grub/grub.cfg "$T/grub.cfg" && sed -i "s|^\(  multiboot2 /boot/HISPA64.BIN\) .*|\1 $1|" "$T/grub.cfg" && mcopy -o -i "$ESP" "$T/grub.cfg" ::boot/grub/grub.cfg
}
est() { rm -f "$T/est.txt"; mcopy -n -i "$PRB" ::ARRANQUE.EST "$T/est.txt" 2> /dev/null; tr -d '\r' < "$T/est.txt" 2> /dev/null; }
Q=
arranca() {   # CASO: un arranque (la imagen, guardando lo escrito)
  D="$T/$1"; mkdir -p "$D"; rm -f "$D/serie.txt" "$D/mon.sock"
  setsid qemu-system-x86_64 -machine q35,accel=$ACEL -m 1024 -smp 2 \
    -drive file="$I",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
    -display none -serial file:"$D/serie.txt" -monitor unix:"$D/mon.sock",server,nowait -no-reboot -nic none -rtc base=utc > "$D/qemu.txt" 2>&1 &
  Q=$!
}
fin() { [ -n "$Q" ] && { kill -- -"$Q" 2> /dev/null; wait "$Q" 2> /dev/null; }; Q=; }
serie() { iconv -f CP437 -t UTF-8 "$D/serie.txt" 2> /dev/null | tr -d '\r'; }
hay() { serie | grep -q -- "$1"; }
espera() { local i; for i in $(seq 1 $(( $2 * 4 ))); do hay "$1" && return 0; kill -0 "$Q" 2> /dev/null || { hay "$1"; return; }; sleep 0.25; done; return 1; }
teclas() { python3 -I "$AQUI/programas/teclas.py" --serie "$D/serie.txt" "$D/mon.sock" "$@" 2> /dev/null; sleep 0.3; }
apaga() {   # «salir» del intérprete: Hispa-64 apaga (con «apagar»)
  teclas 'salir{intro}'
  local i; for i in $(seq 1 120); do kill -0 "$Q" 2> /dev/null || break; sleep 0.25; done
  fin
}
cuelga() {   # CASO: arranca con «prueba=cuelga=WIFID» y lo espera colgado
  arranca "$1"
  if espera 'Arranque seguro: (prueba, «prueba=cuelga») WIFID se cuelga al lanzarse' 180; then sleep 2; else ko "$1: no llega a colgarse: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fi
  fin
}
# a) cuelga
cuelga a
if hay 'se cuelga al lanzarse' && ! hay '^/> '; then ok "a) el driver de prueba cuelga el arranque al ir a lanzar WIFID (no llega al intérprete)"; else ko "a) $(serie | tail -2 | paste -sd '|')"; fi
if est | grep -qx "estado=empezando WIFID"; then ok "a) ARRANQUE.EST (en la partición de pruebas, al lado de ARRANQUE.TXT): «estado=empezando WIFID», escrito antes de colgarse"
else ko "a) ARRANQUE.EST: $(est | paste -sd '|')"; fi
# b) normal: la cuenta, a cero
linea "$LINEA_N"
arranca b
if espera '^/> ' 180 && espera 'Arranque seguro: escritorio OK' 40; then
  hay 'Arranque seguro: el arranque anterior no llegó al escritorio: se quedó lanzando WIFID (van 1 seguidos)' && ok "b) el siguiente (normal) ve el fallo (1), lanza WIFID, llega al intérprete y a los 10 s: «escritorio OK»" || ko "b) no dice «van 1»"
  if est | grep -qx "estado=escritorio OK" && ! est | grep -q "sospechoso\|veces\|desactivado"; then ok "b) el contador se pone a cero al llegar al escritorio"; else ko "b) ARRANQUE.EST: $(est | paste -sd '|')"; fi
  hay 'Wi-Fi: el servicio («WIFID --simula») en marcha' && ok "b) (WIFID, en marcha)" || ko "b) WIFID no se ha lanzado: $(serie | grep -i 'wi-fi' | head -2 | paste -sd '|')"
  apaga
else ko "b) no llega al intérprete o a «escritorio OK»: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; fi
# c), d) dos seguidos
linea "$LINEA_C"
cuelga c
hay 'Arranque seguro: el arranque anterior llegó al escritorio' && ok "c) cuelga otra vez (tras el arranque bueno no cuenta lo de antes)" || ko "c) $(serie | grep 'Arranque seguro' | paste -sd '|')"
cuelga d
hay 'se quedó lanzando WIFID (van 1 seguidos)' && ok "d) y otra: el segundo seguido" || ko "d) $(serie | grep 'Arranque seguro' | paste -sd '|')"
if est | grep -qx "sospechoso=WIFID" && est | grep -qx "veces=1"; then ok "d) ARRANQUE.EST lleva la cuenta (sospechoso=WIFID, veces=1)"; else ko "d) ARRANQUE.EST: $(est | paste -sd '|')"; fi
# e) el tercero: no lo lanza, llega; ARRANQUE; ARRANQUE REACTIVAR
arranca e
if espera '^/> ' 180; then
  if hay 'van 2 seguidos' && hay 'Arranque seguro: WIFID SE DESACTIVA' && hay 'Arranque seguro: WIFID no se lanza: está desactivado' && ! hay 'se cuelga al lanzarse'; then
    ok "e) el tercer arranque lo desactiva (dos seguidos sin llegar), no lo lanza (con «prueba=cuelga» aún puesto) y llega al intérprete"
  else ko "e) $(serie | grep 'Arranque seguro' | paste -sd '|' | cut -c1-400)"; fi
  espera 'Arranque seguro: escritorio OK' 40
  teclas 'ARRANQUE{intro}{indicador}'
  hay '^Desactivados por un fallo de arranque: WIFID$' && ok "e) ARRANQUE dice lo desactivado" || ko "e) ARRANQUE: $(serie | grep -A3 'ARRANQUE$' | tail -3 | paste -sd '|')"
  teclas 'ARRANQUE REACTIVAR wifid{intro}{indicador}'
  hay '^WIFID: activado otra vez; se lanzará en el próximo arranque.$' && ok "e) ARRANQUE REACTIVAR WIFID (uid 0) lo vuelve a activar" || ko "e) REACTIVAR: $(serie | tail -3 | paste -sd '|')"
  if ! est | grep -q "desactivado="; then ok "e) y ARRANQUE.EST ya no lo lleva desactivado"; else ko "e) ARRANQUE.EST: $(est | paste -sd '|')"; fi
  apaga
else ko "e) no llega al intérprete: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; fi
# f) activado otra vez: se lanza (y, con «prueba=cuelga», se cuelga)
cuelga f
hay 'se cuelga al lanzarse' && ok "f) reactivado, el siguiente arranque lo lanza otra vez" || ko "f) no lo ha lanzado"
# g) minimo
linea "$LINEA_N minimo"
arranca g
if espera '^/> ' 180; then
  hay 'Arranque seguro: ARRANQUE MINIMO' && hay 'Arranque seguro: WIFID no se lanza (el arranque mínimo)' && ok "g) «minimo» (a prueba de fallos): WIFID no se lanza y llega al intérprete" || ko "g) $(serie | grep 'Arranque seguro' | paste -sd '|')"
  espera 'Arranque seguro: escritorio OK' 40
  teclas 'ARRANQUE{intro}{indicador}'
  hay '^ARRANQUE MINIMO (a prueba de fallos)' && ok "g) ARRANQUE lo dice" || ko "g) ARRANQUE: $(serie | tail -3 | paste -sd '|')"
  apaga
else ko "g) no llega al intérprete"; fin; fi
# h) el escritorio con WIFID desactivado: el aviso
printf 'estado=empezando WIFID\r\nsospechoso=WIFID\r\nveces=1\r\n' > "$T/h.est"
mcopy -o -i "$PRB" "$T/h.est" ::ARRANQUE.EST
linea "apagar sinpruebas sincasa escribir ordenes escritorio wifi=simula"
arranca h
if espera 'VENTANAS: aviso de «Arranque seguro» (aviso): «WIFID (el Wi-Fi) se ha desactivado» . El equipo no llegó a arrancar dos veces seguidas' 240; then
  ok "h) el escritorio (VENTANAS) avisa, con un aviso fijo del sistema en español: «WIFID (el Wi-Fi) se ha desactivado»"
  hay '(fijo)' && ok "h) (fijo: no se va solo)" || ko "h) el aviso no es fijo"
else ko "h) VENTANAS no avisa: $(serie | grep 'VENTANAS: \|Arranque seguro' | tail -4 | paste -sd '|' | cut -c1-400)"; fi
fin
# i) solo ARRANQUE.NUE
mdel -i "$PRB" ::ARRANQUE.EST 2> /dev/null
printf 'estado=empezando WIFID\r\nsospechoso=WIFID\r\nveces=1\r\n' > "$T/i.est"
mcopy -o -i "$PRB" "$T/i.est" ::ARRANQUE.NUE
linea "$LINEA_N"
arranca i
if espera '^/> ' 180; then
  hay 'Arranque seguro: WIFID SE DESACTIVA' && ok "i) la corriente se fue entre borrar ARRANQUE.EST y cambiar de nombre ARRANQUE.NUE: se lee ARRANQUE.NUE (y cuenta)" || ko "i) $(serie | grep 'Arranque seguro' | paste -sd '|')"
  apaga
else ko "i) no llega"; fin; fi
if est | grep -qx "desactivado=WIFID" && ! mdir -i "$PRB" ::ARRANQUE.NUE > /dev/null 2>&1; then ok "i) y queda un ARRANQUE.EST entero (sin ARRANQUE.NUE)"; else ko "i) ARRANQUE.EST: $(est | paste -sd '|')"; fi
if ! cat "$T"/*/serie.txt | iconv -f CP437 -t UTF-8 2> /dev/null | grep -q 'PARADO\|Excepción del núcleo'; then ok "en esos arranques, ninguna parada del núcleo"; else ko "una parada del núcleo"; fi
echo "RESULTADO: $BIEN bien, $MAL mal (lo dicho, en $T)"
[ "$MAL" = 0 ]
