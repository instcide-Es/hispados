#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/prueba_arranque64.sh [SALIDA] - Hispa-64, el arranque seguro
# (arranque64.cas; docs/64/HISPA-64.md, sección 86): el driver que tumba el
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
#   j) (A-3) un arranque normal cambia el estado 3 veces, en su sitio (la
#      entrada de ARRANQUE.EST, igual);
#   k) (A-3) el 1.er sector cortado a medias: no se le culpa a ninguno;
#   l) (A-1) WIFID sin estar listo («prueba=tarda=WIFID») y NVIDIAD cuelga al
#      lanzarse, dos veces: se desactiva WIFID (no el último), «puede que no
#      sea este»;
#   m) (A-2) apagar como es debido antes de llegar no cuenta como bueno;
#   n) sin tarjeta de red, ni Wi-Fi, ni Bluetooth (NVIDIAD simulado, GRABAD
#      con un lector vacío): tras arrancar, nadie pendiente;
#   o) (H-2) otro programa pide el aviso antes que VENTANAS: no se lo come;
#   p) (H-3) otro guarda al lado mientras tanto: se espera y se reintenta;
#   q) con «sistema=» (lo instalado), «prueba=ocupado» no hace nada.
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
est() { rm -f "$T/est.txt"; mcopy -n -i "$PRB" ::ARRANQUE.EST "$T/est.txt" 2> /dev/null; tr -d '\r' < "$T/est.txt" 2> /dev/null | sed 's/ *$//'; }
# un ARRANQUE.EST hecho como el núcleo: dos sectores con su suma (haz SALIDA FASE PENDIENTES DESACTIVADOS CUENTA [roto0|roto1])
cat > "$T/est.py" <<'PY'
import sys
def suma(b):
    s = 0x48535345
    for i, c in enumerate(b):
        s = ((s << 5) | (s >> 27)) & 0xFFFFFFFF
        s = (s + c + i) & 0xFFFFFFFF
    return s
def campo(t, n): return (t + ' ' * n)[:n]
def sector(cuerpo, roto):
    b = cuerpo.encode()
    b += b'suma=%08X\r\n' % (suma(b) ^ (1 if roto else 0))
    return b + b' ' * (510 - len(b)) + b'\r\n'
_, sal, fase, pend, des, cuenta, *mas = sys.argv
s0 = campo('; Hispa-64: el estado del arranque (lo escribe el nucleo; la orden ARRANQUE)', 84) + '\r\nfase=' + campo(fase, 14) + '\r\npendientes=' + campo(pend, 64) + '\r\n'
s1 = 'desactivado=' + campo(des, 64) + '\r\ncuenta=' + campo(cuenta, 80) + '\r\n'
open(sal, 'wb').write(sector(s0, 'roto0' in mas) + sector(s1, 'roto1' in mas))
PY
haz() { python3 -I "$T/est.py" "$@"; }
Q=
arranca() {   # CASO: un arranque (la imagen, guardando lo escrito)
  D="$T/$1"; mkdir -p "$D"; rm -f "$D/serie.txt" "$D/mon.sock"
  setsid qemu-system-x86_64 -machine q35,accel=$ACEL -m 1024 -smp 2 \
    -drive file="$I",format=raw,if=none,id=d0 -device ide-hd,drive=d0,bus=ide.0 \
    ${QMAS:-} -display none -serial file:"$D/serie.txt" -monitor unix:"$D/mon.sock",server,nowait -no-reboot -nic none -rtc base=utc > "$D/qemu.txt" 2>&1 &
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
if est | grep -qx "fase=arrancando" && est | grep -qx "pendientes=WIFID" && [ "$(stat -c %s "$T/est.txt")" = 1024 ]; then ok "a) ARRANQUE.EST (en la partición de pruebas, al lado de ARRANQUE.TXT; 1024 octetos): «fase=arrancando», «pendientes=WIFID», escrito antes de colgarse"
else ko "a) ARRANQUE.EST: $(est | paste -sd '|')"; fi
# b) normal: la cuenta, a cero
linea "$LINEA_N"
arranca b
if espera '^/> ' 180 && espera 'Arranque seguro: escritorio OK' 40; then
  hay '^Arranque seguro: el arranque anterior no llegó al escritorio; sin terminar de lanzarse: WIFID$' && hay '^Arranque seguro: WIFID, 1 seguidos sin terminar de lanzarse$' && hay '^Arranque seguro: WIFID, listo$' \
    && ok "b) el siguiente (normal) ve el fallo (WIFID sin terminar, 1), lanza WIFID (listo: su primera llamada), llega al intérprete y a los 10 s: «escritorio OK»" || ko "b) $(serie | grep 'Arranque seguro' | paste -sd '|' | cut -c1-400)"
  if est | grep -qx "fase=escritorio OK" && est | grep -qx "pendientes=" && est | grep -qx "cuenta="; then ok "b) el contador se pone a cero al llegar al escritorio"; else ko "b) ARRANQUE.EST: $(est | paste -sd '|')"; fi
  hay 'Wi-Fi: el servicio («WIFID --simula») en marcha' && ok "b) (WIFID, en marcha)" || ko "b) WIFID no se ha lanzado: $(serie | grep -i 'wi-fi' | head -2 | paste -sd '|')"
  apaga
else ko "b) no llega al intérprete o a «escritorio OK»: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; fi
# c), d) dos seguidos
linea "$LINEA_C"
cuelga c
hay 'Arranque seguro: el arranque anterior llegó al escritorio' && ok "c) cuelga otra vez (tras el arranque bueno no cuenta lo de antes)" || ko "c) $(serie | grep 'Arranque seguro' | paste -sd '|')"
cuelga d
hay '^Arranque seguro: WIFID, 1 seguidos sin terminar de lanzarse$' && ok "d) y otra: el segundo seguido" || ko "d) $(serie | grep 'Arranque seguro' | paste -sd '|')"
if est | grep -qx "cuenta=WIFID:1" && est | grep -qx "pendientes=WIFID"; then ok "d) ARRANQUE.EST lleva la cuenta (cuenta=WIFID:1) y WIFID, pendiente"; else ko "d) ARRANQUE.EST: $(est | paste -sd '|')"; fi
# e) el tercero: no lo lanza, llega; ARRANQUE; ARRANQUE REACTIVAR
arranca e
if espera '^/> ' 180; then
  if hay '^Arranque seguro: WIFID, 2 seguidos sin terminar de lanzarse$' && hay 'Arranque seguro: WIFID SE DESACTIVA' && hay 'Arranque seguro: WIFID no se lanza: está desactivado' && ! hay 'se cuelga al lanzarse'; then
    ok "e) el tercer arranque lo desactiva (dos seguidos sin llegar), no lo lanza (con «prueba=cuelga» aún puesto) y llega al intérprete"
  else ko "e) $(serie | grep 'Arranque seguro' | paste -sd '|' | cut -c1-400)"; fi
  espera 'Arranque seguro: escritorio OK' 40
  teclas 'ARRANQUE{intro}{indicador}'
  hay '^Desactivados por un fallo de arranque: WIFID$' && ok "e) ARRANQUE dice lo desactivado" || ko "e) ARRANQUE: $(serie | grep -A3 'ARRANQUE$' | tail -3 | paste -sd '|')"
  teclas 'ARRANQUE REACTIVAR wifid{intro}{indicador}'
  hay '^WIFID: activado otra vez; se lanzará en el próximo arranque.$' && ok "e) ARRANQUE REACTIVAR WIFID (uid 0) lo vuelve a activar" || ko "e) REACTIVAR: $(serie | tail -3 | paste -sd '|')"
  if est | grep -qx "desactivado="; then ok "e) y ARRANQUE.EST ya no lo lleva desactivado"; else ko "e) ARRANQUE.EST: $(est | paste -sd '|')"; fi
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
haz "$T/h.est" arrancando WIFID "" WIFID:1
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
haz "$T/i.est" arrancando WIFID "" WIFID:1
mcopy -o -i "$PRB" "$T/i.est" ::ARRANQUE.NUE
linea "$LINEA_N"
arranca i
if espera '^/> ' 180; then
  hay 'Arranque seguro: WIFID SE DESACTIVA' && ok "i) la corriente se fue entre borrar ARRANQUE.EST y cambiar de nombre ARRANQUE.NUE: se lee ARRANQUE.NUE (y cuenta)" || ko "i) $(serie | grep 'Arranque seguro' | paste -sd '|')"
  apaga
else ko "i) no llega"; fin; fi
if est | grep -qx "desactivado=WIFID" && ! mdir -i "$PRB" ::ARRANQUE.NUE > /dev/null 2>&1; then ok "i) y queda un ARRANQUE.EST entero (sin ARRANQUE.NUE)"; else ko "i) ARRANQUE.EST: $(est | paste -sd '|')"; fi
# j) (A-3) el estado, en su sitio: un arranque normal (WIFID se lanza y está listo) cambia solo el 1.er sector
haz "$T/j.est" "escritorio OK" "" "" ""
mcopy -o -i "$PRB" "$T/j.est" ::ARRANQUE.EST
mdir -i "$PRB" ::ARRANQUE.EST > "$T/j-antes.txt" 2>&1
linea "$LINEA_N"
arranca j
if espera '^/> ' 180 && espera 'Arranque seguro: escritorio OK' 40; then
  hay '^Arranque seguro: escritorio OK (en .*; 3 cambios en este arranque: 3 en su sitio, de un sector, y 0 con el archivo entero)$' \
    && ok "j) (A-3) un arranque normal: 3 cambios del estado (WIFID empieza, está listo, escritorio OK), los 3 en su sitio (un sector), ninguno con el archivo entero" \
    || ko "j) $(serie | grep 'escritorio OK' | tail -1)"
  apaga
else ko "j) no llega"; fin; fi
mdir -i "$PRB" ::ARRANQUE.EST > "$T/j-despues.txt" 2>&1
if [ "$(grep -i 'ARRANQUE *EST' "$T/j-antes.txt")" = "$(grep -i 'ARRANQUE *EST' "$T/j-despues.txt")" ] && est | grep -qx "fase=escritorio OK"; then ok "j) (A-3) desde fuera: la entrada de ARRANQUE.EST (tamaño, fecha y hora) igual; lo de dentro, al día"
else ko "j) la entrada de ARRANQUE.EST ha cambiado: $(grep -i 'ARRANQUE *EST' "$T/j-antes.txt") / $(grep -i 'ARRANQUE *EST' "$T/j-despues.txt")"; fi
# k) (A-3) el 1.er sector cortado a medias (la suma, mal): no se le culpa a ninguno; lo desactivado (el 2.º) sigue
haz "$T/k.est" arrancando WIFID GRABAD WIFID:1 roto0
mcopy -o -i "$PRB" "$T/k.est" ::ARRANQUE.EST
arranca k
if espera '^/> ' 180; then
  hay '^Arranque seguro: el 1.er sector de ARRANQUE.EST no está entero' && hay '^Arranque seguro: desactivados por un fallo de arranque: GRABAD$' && ! hay 'WIFID SE DESACTIVA' \
    && ok "k) (A-3) el 1.er sector roto: no se le culpa a ninguno (WIFID no se desactiva) y lo desactivado (el 2.º sector) sigue" || ko "k) $(serie | grep 'Arranque seguro' | paste -sd '|' | cut -c1-300)"
  apaga
else ko "k) no llega"; fin; fi
# l) (A-1) dos drivers y el culpable no es el último: WIFID no llega a estar listo («prueba=tarda=WIFID») y luego NVIDIAD cuelga al lanzarse
haz "$T/l.est" "escritorio OK" "" "" ""
mcopy -o -i "$PRB" "$T/l.est" ::ARRANQUE.EST
linea "$LINEA_N prueba=tarda=WIFID prueba=cuelga=NVIDIAD nvidia=simula"
arranca l1
espera 'NVIDIAD se cuelga al lanzarse' 180 && sleep 2; fin
if est | grep -qx "pendientes=WIFID NVIDIAD"; then ok "l) (A-1) al colgarse NVIDIAD, WIFID sigue pendiente: los dos, por el orden en que empezaron"; else ko "l) ARRANQUE.EST: $(est | paste -sd '|')"; fi
arranca l2
espera 'NVIDIAD se cuelga al lanzarse' 180 && sleep 2; fin
linea "$LINEA_N nvidia=simula"
arranca l3
if espera '^/> ' 240; then
  if hay '^Arranque seguro: WIFID SE DESACTIVA' && hay '^Arranque seguro: (se estaban lanzando otros a la vez: puede que no sea este)$' && ! hay 'NVIDIAD SE DESACTIVA' && hay 'NVIDIA: se arranca el servicio'; then
    ok "l) (A-1) al tercero se desactiva WIFID (pendiente en los dos y el primero que empezó), no NVIDIAD (el último, que se lanza), y se dice que puede que no sea este"
  else ko "l) $(serie | grep 'Arranque seguro\|NVIDIA:' | paste -sd '|' | cut -c1-500)"; fi
  apaga
else ko "l) no llega"; fin; fi
# m) (A-2) apagar como es debido antes de llegar (el intérprete, antes de sus 10 s, con WIFID sin estar listo): no cuenta como bueno
haz "$T/m.est" "escritorio OK" "" "" ""
mcopy -o -i "$PRB" "$T/m.est" ::ARRANQUE.EST
linea "$LINEA_N prueba=tarda=WIFID"
arranca m
if espera '^/> ' 180; then
  apaga
  if est | grep -qx "fase=arrancando" && est | grep -qx "pendientes=WIFID" && ! hay 'escritorio OK'; then ok "m) (A-2) apagado como es debido antes de llegar (sin escritorio, antes de 10 s), con WIFID sin estar listo: no se da por bueno"
  else ko "m) ARRANQUE.EST: $(est | paste -sd '|')"; fi
else ko "m) no llega"; fin; fi
# n) sin tarjeta de red, ni Wi-Fi, ni Bluetooth: NVIDIAD («nvidia=simula»: acaba) y GRABAD (un lector de CD vacío: se queda
#    esperando un disco) dicen que están listos; tras el arranque, nadie pendiente
haz "$T/n.est" "escritorio OK" "" "" ""
mcopy -o -i "$PRB" "$T/n.est" ::ARRANQUE.EST
linea "apagar sinpruebas sincasa escribir ordenes grabar nvidia=simula"
QMAS="-device ide-cd,bus=ide.1" arranca n
if espera '^/> ' 240 && espera 'Arranque seguro: escritorio OK' 40; then
  if hay '^Arranque seguro: NVIDIAD, listo$' && hay '^Arranque seguro: GRABAD, listo$' && ! hay 'aún sin decir que estaban listos'; then
    ok "n) sin tarjeta de red, ni Wi-Fi, ni Bluetooth: NVIDIAD (acaba) y GRABAD (sigue vivo, sin disco) dicen que están listos; nadie se queda pendiente"
  else ko "n) $(serie | grep 'Arranque seguro\|GRABAD\|NVIDIA:' | paste -sd '|' | cut -c1-500)"; fi
  apaga
  est | grep -qx "pendientes=" && ok "n) ARRANQUE.EST: la lista de pendientes, vacía" || ko "n) ARRANQUE.EST: $(est | paste -sd '|')"
else ko "n) no llega: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fin; fi
# o) (H-2) otro programa pide el aviso antes que VENTANAS: no se lo da, y el aviso sigue saliendo en el escritorio
haz "$T/o.est" arrancando WIFID "" WIFID:1
mcopy -o -i "$PRB" "$T/o.est" ::ARRANQUE.EST
linea "$LINEA_N"
arranca o
if espera '^/> ' 180; then
  teclas 'ARRANQUE AVISO{intro}{indicador}'
  hay '^El aviso del arranque es solo para el escritorio (VENTANAS).$' && ok "o) (H-2) un programa que no es el escritorio (ARRANQUE, aunque sea uid 0) pide el aviso: no se lo da" || ko "o) ARRANQUE AVISO: $(serie | tail -3 | paste -sd '|')"
  teclas 'VENTANAS{intro}'
  if espera 'VENTANAS: aviso de «Arranque seguro» (aviso): «WIFID (el Wi-Fi) se ha desactivado»' 120; then ok "o) (H-2) y el aviso sigue ahí: VENTANAS, lanzado después, lo da"
  else ko "o) VENTANAS no avisa: $(serie | grep 'VENTANAS: \|Arranque seguro' | tail -3 | paste -sd '|' | cut -c1-300)"; fi
else ko "o) no llega"; fi
fin
# p) (H-3) otro guarda al lado (ARRANQUE.TXT) 5 s justo cuando se lanza WIFID («prueba=ocupado»): se espera, se
#    reintenta en el cambio siguiente y el arranque seguro sigue llevando la cuenta (nunca «sin efecto» por eso)
haz "$T/p.est" "escritorio OK" "" "" ""
mcopy -o -i "$PRB" "$T/p.est" ::ARRANQUE.EST
linea "$LINEA_N prueba=ocupado"
arranca p
if espera '^/> ' 180 && espera 'Arranque seguro: escritorio OK' 40; then
  if hay 'Registro: (prueba, «prueba=ocupado») tomo lo de guardar' && hay 'Registro: (prueba, «prueba=ocupado») suelto lo de guardar' \
     && ! hay 'sin efecto (no se lleva la cuenta)' && hay '^Arranque seguro: escritorio OK (en '; then
    ok "p) (H-3) con otro guardando al lado 5 s: el arranque seguro espera (hasta 3 s), reintenta y sigue llevando la cuenta: «escritorio OK» escrito"
  else ko "p) $(serie | grep 'Registro: (prueba\|Arranque seguro' | paste -sd '|' | cut -c1-400)"; fi
  apaga
  est | grep -qx "fase=escritorio OK" && ok "p) ARRANQUE.EST: fase=escritorio OK" || ko "p) ARRANQUE.EST: $(est | paste -sd '|')"
else ko "p) no llega"; fin; fi
# q) las palabras de prueba no valen en lo instalado («sistema=»): con «sistema=» y «prueba=ocupado», nadie toma lo de guardar
linea "$LINEA_N sistema=NOESTA prueba=ocupado"
arranca q
if espera 'Arranque seguro: ' 180; then
  sleep 3
  ! hay '«prueba=ocupado»' && ok "q) con «sistema=» (lo instalado), «prueba=ocupado» no hace nada" || ko "q) «prueba=ocupado» ha valido con «sistema=»"
else ko "q) no llega al arranque seguro: $(serie | tail -3 | paste -sd '|' | cut -c1-300)"; fi
fin
if ! cat "$T"/*/serie.txt | iconv -f CP437 -t UTF-8 2> /dev/null | grep -q 'PARADO\|Excepción del núcleo'; then ok "en esos arranques, ninguna parada del núcleo"; else ko "una parada del núcleo"; fi
echo "RESULTADO: $BIEN bien, $MAL mal (lo dicho, en $T)"
[ "$MAL" = 0 ]
