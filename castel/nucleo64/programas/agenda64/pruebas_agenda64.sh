#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/agenda64/pruebas_agenda64.sh [CAPTURAS] - las pruebas de
# la Agenda 64 en Linux (con ASan y UBSan): los .ICS difíciles (RRULE con
# BYDAY, UNTIL, COUNT, EXDATE, RECURRENCE-ID, BYMONTHDAY negativo, UTC y
# Europe/Madrid con el cambio de hora, todo el día, renglones doblados,
# UTF-8), escribir e ir y volver, los festivos de 2026 (Cataluña y
# Albinyana), las vCard (2.1 y 4.0, PHOTO y lo raro guardado), la
# sincronización con pruebas/servidor_dav.py (los dos sentidos, conflicto,
# borrados, certificado desconocido, http fuera de casa), el vigía (con
# AVISA_ARCHIVO, posponer, hecho y lo que se pasó con el equipo apagado) y
# la ventana de mentira con guion (escribir «ñ \ @» en una cita) y, si se da
# CAPTURAS, sus capturas en claro y en oscuro a 1280x800 y 1920x1080 (PNG).
# El servidor va en su propio grupo (setsid) y se para con kill -- -PGID.
# Acaba con «N bien, M mal» (y el código 1 si hay alguna mal).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
P=$AQUI/pruebas
CAP=${1:-}
T=$(mktemp -d /tmp/agenda64-pruebas.XXXXXX)
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
mira() { if eval "$2"; then ok "$1"; else ko "$1"; fi; }
PG=""
para() { [ -n "$PG" ] && [ "$PG" -gt 1 ] && kill -- -"$PG" 2> /dev/null; PG=""; }
trap para EXIT
export TZ=Europe/Madrid ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1
unset OFI_TEMA OFI_GUION OFI_CAPTURAS HISPA_CA AGENDA_AHORA AVISA_ARCHIVO
echo "[Agenda 64] compilar en el anfitrión (ASan y UBSan)"
if nice "$AQUI/anfitrion.sh" "$T/sal" asan > "$T/compila.txt" 2>&1; then ok "compila sin errores ($(grep -c 'warning' "$T/compila.txt") avisos)"; else ko "no compila: $(tail -3 "$T/compila.txt" | paste -sd ' ')"; echo "$BIEN bien, $MAL mal"; exit 1; fi
AG=$T/sal/agenda
ag() { "$AG" "$@" 2>> "$T/stderr.txt"; }
san() { ! grep -q 'AddressSanitizer\|runtime error' "$T/stderr.txt"; }

echo "[Agenda 64] los .ICS"
export AGENDA_DATOS=$T/d1 HOME=$T/casa; mkdir -p "$HOME"
ag --orden importa "$P/casos.ics" > "$T/i1.txt"
mira "importa 6 citas de casos.ics (el VTODO, fuera)" "grep -q 'Importadas 6 citas de 6' $T/i1.txt"
ag --orden lista 01/10/2026 31/12/2026 > "$T/l1.txt"
mira "semanal BYDAY=MO,WE con UTC UNTIL: 8 veces (sin el EXDATE del 14/10 ni la del 21/10)" "[ \$(grep -c 'Coro de la asociación, ensayo' $T/l1.txt) = 8 ] && ! grep -q '14/10/2026 18:30' $T/l1.txt && ! grep -q '21/10/2026' $T/l1.txt"
mira "la vez cambiada (RECURRENCE-ID): el jueves 22/10 a las 19:00" "grep -q '^22/10/2026 19:00-20:30 \[Personal\] Coro (cambiado al jueves)' $T/l1.txt"
mira "el aviso (VALARM -PT30M) y el lugar con «;» escapado" "grep -q 'Coro de la asociación, ensayo (Local social; sala 2) \[aviso 30 min\]' $T/l1.txt"
mira "renglón doblado con UTF-8 (ñandú, ü, 漢字) entero" "grep -q 'Vacaciones de Navidad con ñandú y ü y 漢字 y una línea muy larga que hay que doblar porque pasa de setenta y cinco octetos' $T/l1.txt"
ag --orden lista 01/01/2026 31/12/2026 > "$T/l2.txt"
mira "mensual -1FR con COUNT=12 en UTC: 12 veces, a las 10:00 en invierno y a las 11:00 en verano" "[ \$(grep -c 'Junta (último viernes)' $T/l2.txt) = 12 ] && grep -q '^30/01/2026 10:00' $T/l2.txt && grep -q '^26/06/2026 11:00' $T/l2.txt && grep -q '^25/12/2026 10:00' $T/l2.txt"
mira "UTC por el cambio de hora (29/03): 01:30 a 03:30 (una hora de verdad)" "grep -q '^29/03/2026 01:30-03:30 \[Personal\] Cambio de hora (UTC)' $T/l2.txt"
ag --orden lista 01/01/2027 31/12/2028 > "$T/l3.txt"
mira "anual del 29/02: no en 2027, sí en 2028" "! grep -q 'Bisiesto' <(grep '/2027' $T/l3.txt) && grep -q '^29/02/2028 todo el día   \[Personal\] Bisiesto' $T/l3.txt"
ag --orden importa "$P/repite.ics" > /dev/null
ag --orden lista 01/01/2026 31/12/2026 > "$T/l4.txt"
mira "BYMONTHDAY=-1 con COUNT=4: 31/01, 28/02, 31/03, 30/04" "grep -q '^31/01/2026 todo el día.*Cierre' $T/l4.txt && grep -q '^28/02/2026 todo el día.*Cierre' $T/l4.txt && grep -q '^30/04/2026 todo el día.*Cierre' $T/l4.txt && [ \$(grep -c Cierre $T/l4.txt) = 4 ]"
mira "DAILY INTERVAL=2 COUNT=3: 01, 03 y 05/12" "[ \"\$(grep Pastilla $T/l4.txt | cut -c1-10 | paste -sd ' ')\" = '01/12/2026 03/12/2026 05/12/2026' ]"
mira "MONTHLY BYDAY=1MO con UNTIL y DURATION: 05/01, 02/02 y 02/03 de 19:00 a 21:00" "[ \"\$(grep Asamblea $T/l4.txt | cut -c1-22 | paste -sd ' ')\" = '05/01/2026 19:00-21:00 02/02/2026 19:00-21:00 02/03/2026 19:00-21:00' ]"
ag --orden exporta "$T/ex.ics" > /dev/null
mira "exportar: renglones de 75 octetos como mucho, con CR LF, cada uno UTF-8 válido" "python3 -I -c '
import sys
d=open(sys.argv[1],\"rb\").read()
ls=d.split(b\"\r\n\")
assert all(len(l)<=75 for l in ls), max(len(l) for l in ls)
assert b\"\n\" not in d.replace(b\"\r\n\",b\"\")
[l.decode(\"utf-8\") for l in ls]
' $T/ex.ics"
mira "lo que no se entiende se guarda (X-RARO, CATEGORIES)" "grep -q '^X-RARO;PARAM=1:valor raro' $T/ex.ics && grep -q '^CATEGORIES:Música' $T/ex.ics"
export AGENDA_DATOS=$T/d2
ag --orden importa "$T/ex.ics" > /dev/null
ag --orden lista 01/01/2026 31/12/2028 > "$T/l5.txt"
ag() { "$AG" "$@" 2>> "$T/stderr.txt"; }
AGENDA_DATOS=$T/d1 "$AG" --orden lista 01/01/2026 31/12/2028 2>> "$T/stderr.txt" > "$T/l6.txt"
mira "ida y vuelta: lo exportado e importado da la misma lista" "diff -q $T/l5.txt $T/l6.txt > /dev/null"

echo "[Agenda 64] los festivos de 2026 (Cataluña, Albinyana)"
export AGENDA_DATOS=$T/d1
ag --orden festivos 2026 > "$T/f.txt"
mira "16 festivos: 10 nacionales, 4 de Cataluña, 2 de Albinyana" "[ \$(wc -l < $T/f.txt) = 16 ] && [ \$(grep -c ' N ' $T/f.txt) = 10 ] && [ \$(grep -c ' C ' $T/f.txt) = 4 ] && [ \$(grep -c ' L ' $T/f.txt) = 2 ]"
mira "Viernes Santo 03/04, Lunes de Pascua 06/04, Diada 11/09, Sant Bartomeu 24/08" "grep -q '^03/04/2026 N Viernes Santo' $T/f.txt && grep -q '^06/04/2026 C Lunes de Pascua' $T/f.txt && grep -q '^11/09/2026 C Diada' $T/f.txt && grep -q '^24/08/2026 L Sant Bartomeu' $T/f.txt"

echo "[Agenda 64] las vCard"
ag --orden importa "$P/libreta64.vcf" > "$T/v.txt"
ag --orden contactos > "$T/c.txt"
mira "vCard 2.1 (QUOTED-PRINTABLE) y 4.0 (BDAY sin año)" "grep -q 'Importados 2 contactos de 2' $T/v.txt && grep -q '^Ana Pérez <ana@prueba.test> tel. +34 600 000 001 cumple 03/12' $T/c.txt && grep -q '^Luis Gil <luis@prueba.test> cumple 29/02' $T/c.txt"
F=$(grep -l 'Ana Pérez' "$T"/d1/contactos/*.vcf | head -1)
mira "se escribe vCard 3.0, guardando PHOTO y el grupo item1.URL; TYPE de la 2.1 pasado a la 3.0" "grep -q '^VERSION:3.0' $F && grep -q '^PHOTO;ENCODING=BASE64' $F && grep -q '^item1.URL:https://ejemplo.test' $F && grep -q '^EMAIL;TYPE=INTERNET,HOME:ana@prueba.test' $F && grep -q '^NOTE:Socia nº 17' $F"
mira "los cumpleaños salen en el calendario" "ag --orden lista 03/12/2026 | grep -q 'todo el día   \[Cumpleaños\] Cumpleaños de Ana Pérez'"

echo "[Agenda 64] sincronizar con el servidor CalDAV y CardDAV de pruebas"
mkdir -p "$T/dav"
setsid python3 -I "$P/servidor_dav.py" "$T/dav" --semilla > "$T/dav.txt" 2>&1 < /dev/null &
PG=$!
for i in $(seq 1 100); do [ -s "$T/dav/puertos" ] && break; sleep 0.2; done
PS=$(grep '^https=' "$T/dav/puertos" | cut -d= -f2); PX=$(grep '^https_extrano=' "$T/dav/puertos" | cut -d= -f2)
mira "el servidor de pruebas escucha (grupo $PG)" "[ -n '$PS' ]"
export HISPA_CA=$T/dav/raiz.pem AGENDA_DATOS=$T/s1
ag --orden nueva "Ensayo general" 10/12/2026 18:00 90 30 > /dev/null
printf 'BEGIN:VCARD\r\nVERSION:3.0\r\nUID:local-1\r\nFN:Pep Soler\r\nEMAIL:pep@prueba.test\r\nEND:VCARD\r\n' > "$T/pep.vcf"
ag --orden importa "$T/pep.vcf" > /dev/null
ag --orden cuenta "https://localhost:$PS/" ana secreta-dav > /dev/null
mira "la contraseña, en un archivo 0600" "[ \$(stat -c %a $T/s1/agenda/cuenta.txt) = 600 ]"
ag --orden sincroniza > "$T/s1.txt"
mira "1.ª vez: descubre (.well-known, principal, home-set) y trae 2 y sube 2" "grep -q 'Sincronizado. 3 colecciones: 2 traídos, 2 subidos, 0 borrados aquí, 0 borrados allí, 0 conflictos' $T/s1.txt && grep -q 'PROPFIND /.well-known/caldav -> 301' $T/dav/registro.txt"
mira "lo del móvil, aquí: la cita (con su aviso y lo raro guardado) y el contacto" "ag --orden lista 03/12/2026 | grep -q '17:00-18:00 \[Personal\] Médico (del móvil) (Centro de salud) \[aviso 60 min\]' && ag --orden contactos | grep -q '^Rosa Martí <rosa@prueba.test>' && grep -rq 'X-MOVIL-COLOR:verde' $T/s1/agenda/personal/"
mira "la contraseña no queda en el registro del servidor" "! grep -q 'secreta-dav' $T/dav/registro.txt"
ag --orden sincroniza > "$T/s2.txt"
mira "2.ª vez sin cambios: nada" "grep -q '0 traídos, 0 subidos, 0 borrados aquí, 0 borrados allí, 0 conflictos' $T/s2.txt"
# el móvil cambia su cita y borra el contacto de aquí; aquí se cambia otra
movil() {   # MÉTODO RUTA [ARCHIVO]
  python3 -I - "$1" "https://localhost:$PS$2" "$HISPA_CA" "${3:-}" << 'FIN'
import sys, ssl, base64, urllib.request
m, u, ca, f = sys.argv[1:5]
ctx = ssl.create_default_context(cafile=ca)
d = open(f, 'rb').read() if f else None
r = urllib.request.Request(u, data=d, method=m)
r.add_header('Authorization', 'Basic ' + base64.b64encode(b'ana:secreta-dav').decode())
if d: r.add_header('Content-Type', 'text/calendar')
try:
    with urllib.request.urlopen(r, context=ctx) as x: print(x.status); sys.stdout.write(x.read().decode('utf-8', 'replace'))
except urllib.error.HTTPError as e: print(e.code)
FIN
}
sed 's/SUMMARY:Médico (del móvil)/SUMMARY:Médico (cambiado en el móvil)/; s/LAST-MODIFIED:20261101T100000Z/LAST-MODIFIED:20261102T100000Z/' "$T/s1/agenda/personal/movil-1.ics" > "$T/m1.ics"
movil PUT /dav/calendars/ana/personal/movil-1.ics "$T/m1.ics" > /dev/null
PEPH=$(grep 'pep\|local-1' "$T/s1/contactos/.etags" | cut -d'|' -f2)
movil DELETE "$PEPH" > /dev/null
EF=$(grep -l 'Ensayo general' "$T"/s1/agenda/personal/*.ics); sleep 1.1
sed -i 's/SUMMARY:Ensayo general/SUMMARY:Ensayo general (cambiado aquí)/' "$EF"
ag --orden sincroniza > "$T/s3.txt"
mira "los dos sentidos: trae el cambio del móvil, sube el de aquí y borra aquí lo borrado allí" "grep -q '1 traídos, 1 subidos, 1 borrados aquí, 0 borrados allí, 0 conflictos' $T/s3.txt && ag --orden lista 03/12/2026 | grep -q 'Médico (cambiado en el móvil)' && ! ag --orden contactos | grep -q 'Pep Soler' && movil GET /dav/calendars/ana/personal/\$(basename $EF) | grep -q 'Ensayo general (cambiado aquí)'"
# el conflicto: los dos cambian la misma (gana el más nuevo)
sed 's/SUMMARY:.*/SUMMARY:Médico (móvil otra vez)/; s/LAST-MODIFIED:.*/LAST-MODIFIED:20261103T100000Z/' "$T/m1.ics" > "$T/m2.ics"
movil PUT /dav/calendars/ana/personal/movil-1.ics "$T/m2.ics" > /dev/null
sleep 1.1; sed -i 's/SUMMARY:.*/SUMMARY:Médico (aquí, más nuevo)/; s/^LAST-MODIFIED:.*/LAST-MODIFIED:20261130T100000Z/' "$T/s1/agenda/personal/movil-1.ics"
ag --orden sincroniza > "$T/s4.txt"
mira "conflicto: gana lo de aquí (más nuevo) y queda apuntado en conflictos.txt" "grep -q '1 conflictos' $T/s4.txt && grep -q 'gana lo de aquí' $T/s1/agenda/conflictos.txt && movil GET /dav/calendars/ana/personal/movil-1.ics | grep -q 'aquí, más nuevo'"
sed 's/SUMMARY:.*/SUMMARY:Médico (móvil, más nuevo)/; s/LAST-MODIFIED:.*/LAST-MODIFIED:20261230T100000Z/' "$T/m1.ics" > "$T/m3.ics"
movil PUT /dav/calendars/ana/personal/movil-1.ics "$T/m3.ics" > /dev/null
sleep 1.1; sed -i 's/SUMMARY:.*/SUMMARY:Médico (aquí, más viejo)/; s/^LAST-MODIFIED:.*/LAST-MODIFIED:20261201T100000Z/' "$T/s1/agenda/personal/movil-1.ics"
ag --orden sincroniza > "$T/s5.txt"
mira "conflicto: gana el servidor (más nuevo), queda apuntado y lo de aquí se guarda en conflictos/" "grep -q 'gana el servidor (más nuevo)' $T/s1/agenda/conflictos.txt && ag --orden lista 03/12/2026 | grep -q 'Médico (móvil, más nuevo)' && grep -q 'aquí, más viejo' $T/s1/agenda/conflictos/*movil-1.ics"
rm -f "$EF"
ag --orden sincroniza > "$T/s6.txt"
mira "lo borrado aquí se borra en el servidor (DELETE con If-Match)" "grep -q '1 borrados allí' $T/s6.txt && [ \"\$(movil GET /dav/calendars/ana/personal/\$(basename $EF) | head -1)\" = 404 ]"
export AGENDA_DATOS=$T/s2
ag --orden cuenta "https://localhost:$PX/" ana secreta-dav > /dev/null
ag --orden sincroniza > "$T/s7.txt"; r=$?
mira "certificado de una raíz desconocida: se niega y da la huella SHA-256 (para «Confiar»)" "[ $r = 1 ] && grep -q 'autoridad que no se conoce' $T/s7.txt && grep -Eq 'Huella SHA-256: ([0-9A-F]{2}:){31}[0-9A-F]{2}' $T/s7.txt"
ag --orden cuenta "http://nube.ejemplo.test/dav/" ana secreta-dav > /dev/null
ag --orden sincroniza > "$T/s8.txt"
mira "http:// fuera de casa: no manda la contraseña sin cifrar" "grep -q 'va sin cifrar' $T/s8.txt"
para

echo "[Agenda 64] el vigía (los avisos con la Agenda cerrada)"
export AGENDA_DATOS=$T/v1 AVISA_ARCHIVO=$T/avisos.txt
unset HISPA_CA
T0=$(date -d '2026-12-01 09:00' +%s)
AGENDA_AHORA=$T0 ag --orden nueva "Dentista" 01/12/2026 09:20 30 15 > "$T/n.txt"
UID_D=$(grep -o 'Guardada: .*' "$T/n.txt" | cut -d' ' -f2)
AGENDA_AHORA=$T0 ag --orden nueva "Reunión de la junta" 01/12/2026 07:00 60 10 > /dev/null
printf '%s\n' $((T0 - 3 * 3600)) > "$T/v1/agenda/.vigia"
AGENDA_AHORA=$T0 AGENDA_VIGIA_VUELTAS=3 AGENDA_PASO=300 ag --vigia
mira "lo que se pasó con el equipo apagado (07:00 - 10 min)" "grep -q 'Reunión de la junta|Hoy a las 07:00 (se pasó con el equipo apagado)' $T/avisos.txt"
mira "el aviso a las 09:05 (15 min antes), fijo, con Posponer y Hecho" "grep -q '^Agenda|calendario|1|agenda-$UID_D-.*|Dentista|Hoy a las 09:20|Posponer 10 min|Hecho|/AGENDA=--pospon=$UID_D=.*=10|/AGENDA=--hecho=$UID_D=.*|/AGENDA$' $T/avisos.txt"
VEZ=$(grep -o "agenda-$UID_D-[0-9]*" "$T/avisos.txt" | head -1 | sed "s/agenda-$UID_D-//")
AGENDA_AHORA=$((T0 + 600)) ag --pospon "$UID_D" "$VEZ" 10
: > "$T/avisos.txt"
AGENDA_AHORA=$((T0 + 600)) AGENDA_VIGIA_VUELTAS=4 AGENDA_PASO=300 ag --vigia
mira "pospuesto 10 min: vuelve a avisar (y solo una vez)" "[ \$(grep -c 'Dentista' $T/avisos.txt) = 1 ]"
AGENDA_AHORA=$((T0 + 1300)) ag --hecho "$UID_D" "$VEZ"
: > "$T/avisos.txt"
printf '%s\n' $T0 > "$T/v1/agenda/.vigia"
AGENDA_AHORA=$((T0 + 1300)) AGENDA_VIGIA_VUELTAS=2 AGENDA_PASO=300 ag --vigia
mira "«Hecho»: no vuelve a avisar" "! grep -q 'Dentista' $T/avisos.txt"
unset AVISA_ARCHIVO

echo "[Agenda 64] la ventana (de mentira, con guion)"
export AGENDA_DATOS=$T/d1 OFI_CARPETA=$T/ofi AGENDA_AHORA=$(date -d '2026-11-30 11:20' +%s)
mkdir -p "$T/ofi" "$T/cap"
cat > "$T/g.txt" << 'FIN'
escribe m
tecla ctrl-n
escribe Ensayo con ñ \ @ y más
tecla tab
escribe Sala ñ
tecla ret
captura guardada
FIN
OFI_TEMA=claro OFI_GUION=$T/g.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=1280x800 "$AG" 2> "$T/v.txt" > /dev/null
cat "$T/v.txt" >> "$T/stderr.txt"
mira "teclado español: «ñ \\ @» en el título y el lugar, guardado" "grep -q 'agenda: guardada «Ensayo con ñ \\\\ @ y más»' $T/v.txt && ag --orden lista 30/11/2026 | grep -q 'Ensayo con ñ \\\\ @ y más (Sala ñ)'"
mira "la ventana se abre con el tema de hoy y la cinta" "grep -q 'agenda: lista (.*tema claro' $T/v.txt && grep -q 'agenda: cinta: .*Agenda=.*Ver=.*Contactos=' $T/v.txt && [ -s $T/cap/guardada.ppm ]"
if [ -n "$CAP" ]; then
  mkdir -p "$CAP"
  for tamano in 1280x800 1920x1080; do
    an=${tamano%x*}; letra=14; [ "$an" = 1920 ] && letra=16
    for tema in claro oscuro; do
      printf 'tema=%s\nletra=%d\n' "$tema" "$letra" > "$T/ofi/ajustes.txt"
      printf '%s\n' "escribe m" "captura mes" "escribe s" "captura semana" "escribe d" "tecla abajo" "tecla abajo" "captura dia" \
        "escribe m" "tecla der" "tecla der" "tecla der" "tecla tab" "tecla tab" "tecla ret" "captura cita" "tecla esc" "escribe p" "captura proximos" "escribe c" "captura contactos" > "$T/gc.txt"
      rm -f "$T/cap"/*.ppm
      OFI_TEMA=hoy OFI_GUION=$T/gc.txt OFI_CAPTURAS=$T/cap OFI_VENTANA=$tamano "$AG" 2>> "$T/stderr.txt" > /dev/null
      for f in "$T"/cap/*.ppm; do
        [ -f "$f" ] && convert "$f" "$CAP/agenda-$(basename "$f" .ppm)-$tema-$an.png"
      done
    done
  done
  mira "capturas en $CAP" "[ \$(ls $CAP/agenda-*.png 2> /dev/null | wc -l) -ge 24 ]"
fi
mira "sin errores de ASan ni de UBSan en todo lo anterior" "san"
echo "[Agenda 64] $BIEN bien, $MAL mal"
[ "$MAL" = 0 ] && rm -rf "$T" || echo "  (lo de las pruebas, en $T)"
[ "$MAL" = 0 ]
