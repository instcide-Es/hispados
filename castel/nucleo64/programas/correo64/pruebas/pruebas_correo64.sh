#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/correo64/pruebas/pruebas_correo64.sh [CARPETA] - Correo 64
# en Linux (con ASan y UBSan): el motor con la capa de Hispa-64
# (so_correo64.c, tls64.c con BearSSL) contra el servidor de pruebas del
# Correo (castel/nucleo32/correo/pruebas/servidor_correo.py: IMAP, SMTP,
# POP3, con su raíz de prueba), la bandeja con sus notificaciones
# (AVISA_ARCHIVO) y la ventana de hoy con la ventana de mentira de la
# oficina (OFI_GUION, con capturas en claro y en oscuro): recibir, leer,
# buscar, escribir con ñ, \ y @, el borrador que se guarda solo y enviar.
# Deja en CARPETA las capturas (.ppm y .png) y lo que dice cada cosa.
# El servidor va en su propio grupo (setsid) y se para con kill -- -PGID.
# Acaba con «N bien, M mal» (y el código 0 si M es 0).
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
C64=$(dirname "$AQUI")
R=$(cd "$C64/../../../.." && pwd)
T=${1:-$R/build/pruebas-correo64}
mkdir -p "$T"
T=$(readlink -f "$T")
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
echo "[Correo 64] en el anfitrión"
if ! nice "$C64/anfitrion.sh" "$T/sal" asan > "$T/compila.txt" 2>&1; then
  ko "no compila: $(grep -m3 -E 'error|undefined' "$T/compila.txt" | paste -sd ' ')"
  echo "$BIEN bien, $MAL mal"; exit 1
fi
ok "compila con ASan y UBSan ($(grep -c 'warning' "$T/compila.txt") avisos)"
CO=$T/sal/correo
# el servidor de pruebas, en su grupo
S=$T/servidor; mkdir -p "$S"; rm -f "$S/puertos"
setsid python3 -I "$R/castel/nucleo32/correo/pruebas/servidor_correo.py" "$S" > "$T/servidor.txt" 2>&1 < /dev/null &
SPID=$!
PGID=""
for i in $(seq 1 100); do [ -s "$S/puertos" ] && break; sleep 0.2; done
PGID=$(ps -o pgid= -p "$SPID" 2> /dev/null | tr -d ' ')
para() {
  # solo nuestro grupo (el del servidor que hemos lanzado), nunca otro
  if [ -n "$PGID" ] && [ "$PGID" -gt 1 ] && [ "$PGID" = "$SPID" ]; then kill -- "-$PGID" 2> /dev/null; fi
}
trap para EXIT
[ -s "$S/puertos" ] || { ko "el servidor de pruebas no arranca: $(tail -3 "$T/servidor.txt" | paste -sd ' ')"; echo "$BIEN bien, $MAL mal"; exit 1; }
eval "$(sed 's/^/P_/' "$S/puertos")"
export HISPA_CA=$S/raiz.pem CORREO_ZONA=60 OFI_FECHA_FIJA=1
unset HOME_VIEJO
D1=$T/datos-ana; D2=$T/datos-luis; D3=$T/datos-raro
rm -rf "$D1" "$D2" "$D3" "$T/casa"
mkdir -p "$T/casa"

# ---- el motor: TLS desde el principio, STARTTLS, SMTP, los certificados ----
v=$(CORREO_DATOS=$D1 "$CO" --orden cuenta ana@prueba.test secreta1 localhost "$P_imaps" tls localhost "$P_smtps" tls 2>&1; CORREO_DATOS=$D1 "$CO" --orden al-dia 2>&1)
if grep -q 'TLS 1.2, ECDHE' <<< "$v" && grep -q '^Bandeja de entrada: [0-9]* mensajes' <<< "$v"; then
  ok "IMAP con TLS (BearSSL): $(grep -o 'TLS 1.2, ECDHE, [^)]*' <<< "$v" | head -1); $(grep -o '^Bandeja de entrada: [0-9]* mensajes, [0-9]* sin leer' <<< "$v")"
else ko "IMAP con TLS: $(tail -3 <<< "$v" | paste -sd ' ')"; fi
v=$(CORREO_DATOS=$D2 "$CO" --orden cuenta luis@prueba.test clave-luis localhost "$P_imap" starttls localhost "$P_submission" starttls 2>&1; CORREO_DATOS=$D2 "$CO" --orden al-dia 2>&1)
if grep -q 'conectado con localhost' <<< "$v" && grep -q '^Bandeja de entrada' <<< "$v"; then ok "IMAP con STARTTLS"; else ko "STARTTLS: $(tail -3 <<< "$v" | paste -sd ' ')"; fi
n0=$(ls "$S/enviados"/*.eml 2> /dev/null | wc -l)
v=$(CORREO_DATOS=$D2 "$CO" --orden envia ana@prueba.test "Prueba de Hispa-64" "Hola, ñandú \\ y @ desde Hispa-64" 2>&1)
n1=$(ls "$S/enviados"/*.eml 2> /dev/null | wc -l)
if [ "$n1" -gt "$n0" ] && grep -q 'Enviado' <<< "$v"; then ok "SMTP con STARTTLS: enviado ($n1 en el servidor)"; else ko "SMTP: $(tail -2 <<< "$v" | paste -sd ' ')"; fi
for raro in imaps_extrano imaps_otro; do
  rm -rf "$D3"
  eval "p=\$P_$raro"
  v=$(CORREO_DATOS=$D3 "$CO" --orden cuenta x@prueba.test secreta1 localhost "$p" tls localhost "$P_smtps" tls 2>&1; CORREO_DATOS=$D3 "$CO" --orden al-dia 2>&1)
  if grep -qi 'certificado' <<< "$v" && ! grep -q '^Bandeja de entrada: [0-9]* mensajes' <<< "$v"; then
    ok "$raro: rechazado ($(grep -o 'El certificado [^.]*' <<< "$v" | head -1))"
  else ko "$raro: no se rechaza: $(tail -2 <<< "$v" | paste -sd ' ')"; fi
done
if grep -q 'LOGIN SIN CIFRAR' "$S/registro.txt" 2> /dev/null; then ko "alguna clave ha ido sin cifrar"; else ok "ninguna clave sin cifrar en el registro del servidor"; fi

# ---- la bandeja: el aviso del correo nuevo ----
rm -f "$T/avisos.txt"
CORREO_DATOS=$D1 "$CO" --orden lista > /dev/null 2>&1
( CORREO_DATOS=$D1 AVISA_ARCHIVO=$T/avisos.txt CORREO_BANDEJA_VUELTAS=2 CORREO_BANDEJA_ESPERA=6 timeout 120 "$CO" --bandeja > "$T/bandeja.txt" 2>&1 ) &
BP=$!
for i in $(seq 1 100); do grep -q 'bandeja: mirando' "$T/bandeja.txt" 2> /dev/null && break; sleep 0.2; done
sleep 2
CORREO_DATOS=$D2 "$CO" --orden envia ana@prueba.test "Reunión del lunes" "Nos vemos a las 10." > /dev/null 2>&1
wait $BP
if grep -q '^Correo|correo|0|correo-1|Correo de .*|Reunión del lunes|Leer||/CORREO||/CORREO$' "$T/avisos.txt" 2> /dev/null; then
  ok "la bandeja avisa del correo nuevo: $(cut -d'|' -f5,6 "$T/avisos.txt" | head -1)"
else ko "la bandeja no avisa: $(cat "$T/avisos.txt" 2> /dev/null | head -2 | paste -sd ' ') / $(tail -3 "$T/bandeja.txt" | paste -sd ' ')"; fi

# ---- la ventana de hoy (la de mentira de la oficina, con un guion) ----
ventana() {   # NOMBRE TEMA TAMAÑO GUION
  local n=$1 tema=$2 tam=$3 g=$4
  mkdir -p "$T/cap"
  printf '%b' "$g" > "$T/guion-$n.txt"
  HOME=$T/casa CORREO_DATOS=$D1 OFI_TEMA=$tema OFI_VENTANA=$tam OFI_GUION=$T/guion-$n.txt OFI_CAPTURAS=$T/cap OFI_CARPETA=$T/casa/oficina \
    timeout 300 "$CO" > "$T/ventana-$n.txt" 2>&1
  echo $?
}
# recibir, abrir el primero, buscar «caso 4», capturas
G1='tecla f5\npasa 1\ncaptura lista-claro\nclic 400 200\npasa 1\ncaptura mensaje-claro\nclic 600 90\nescribe caso 4\npasa 1\ncaptura busca-claro\ntecla esc\n'
c=$(ventana claro claro 1280x800 "$G1")
if [ "$c" = 0 ] && grep -q '^correo: lista (' "$T/ventana-claro.txt" && [ -f "$T/cap/lista-claro.ppm" ] && [ -f "$T/cap/busca-claro.ppm" ]; then
  ok "la ventana (claro, 1280x800): $(grep -m1 '^correo: lista (' "$T/ventana-claro.txt" | sed 's/^correo: //'); recibir, abrir, buscar"
else ko "la ventana (claro): código $c; $(grep -E 'ERROR|runtime error|correo: ' "$T/ventana-claro.txt" | tail -4 | paste -sd ' ')"; fi
c=$(ventana oscuro oscuro 1920x1080 'clic 600 300\npasa 1\ncaptura mensaje-oscuro\n')
if [ "$c" = 0 ] && grep -q 'tema oscuro' "$T/ventana-oscuro.txt" && [ -f "$T/cap/mensaje-oscuro.ppm" ]; then ok "la ventana (oscuro, 1920x1080)"
else ko "la ventana (oscuro): código $c; $(grep -E 'ERROR|runtime error' "$T/ventana-oscuro.txt" | tail -3 | paste -sd ' ')"; fi
# escribir con ñ, \ y @ y el borrador que se guarda solo; luego cerrar de golpe (el guion se acaba)
G3='tecla ctrl-n\npasa 1\nescribe luis@prueba.test\ntecla tab\nescribe Año nuevo: ñ \\ y @\ntecla tab\ntecla ctrl-n\nescribe Hola\ntecla ctrl-n\nescribe , esto es ñ, \\ y @ (barra y arroba).\npasa 6\ncaptura escribir-claro\n'
c=$(ventana escribe claro 1280x800 "$G3")
if ls "$T/casa/oficina/recupera/"correo-*.BOR > /dev/null 2>&1 && grep -q 'ñ' "$T/casa/oficina/recupera/"correo-*.BOR && grep -q '\\ y @' "$T/casa/oficina/recupera/"correo-*.BOR; then
  ok "el borrador se guarda solo (5 s), con «ñ», «\\» y «@»: $(ls "$T/casa/oficina/recupera/" | paste -sd ' ')"
else ko "el borrador no se guarda solo: $(ls "$T/casa/oficina/recupera/" 2> /dev/null | paste -sd ' '); $(grep -E 'correo: ' "$T/ventana-escribe.txt" | tail -3 | paste -sd ' ')"; fi
# la vez siguiente: «Recuperar un mensaje» -> seguir con él -> enviar
n0=$(ls "$S/enviados"/*.eml 2> /dev/null | wc -l)
c=$(ventana recupera claro 1280x800 'pasa 1\ncaptura recuperar-claro\ntecla ret\npasa 1\ncaptura recuperado-claro\ntecla ctrl-ret\npasa 2\n')
n1=$(ls "$S/enviados"/*.eml 2> /dev/null | wc -l)
ult=$(ls "$S/enviados"/*.eml 2> /dev/null | tail -1)
if [ "$n1" -gt "$n0" ] && python3 -I -c '
import email, sys
m = email.message_from_bytes(open(sys.argv[1], "rb").read())
asunto = str(email.header.make_header(email.header.decode_header(m["Subject"])))
assert asunto == "Año nuevo: ñ \\ y @", asunto
texto = html = None
for p in m.walk():
    if p.get_content_type() == "text/plain": texto = p.get_payload(decode=True).decode(p.get_content_charset() or "utf-8")
    if p.get_content_type() == "text/html": html = p.get_payload(decode=True).decode(p.get_content_charset() or "utf-8")
assert texto and "Hola, esto es ñ, \\ y @" in texto, texto
assert html and "<b>Hola</b>" in html, html
' "$ult" 2> "$T/eml.txt"; then
  ok "recuperado y enviado: el asunto «Año nuevo: ñ \\ y @», el texto y el HTML con <b>Hola</b>"
else ko "recuperar y enviar: $n0 -> $n1; $(tail -2 "$T/eml.txt" | paste -sd ' '); $(grep -E 'correo: ' "$T/ventana-recupera.txt" | tail -4 | paste -sd ' ')"; fi
if ls "$T/casa/oficina/recupera/"correo-*.BOR > /dev/null 2>&1; then ko "la copia del borrador sigue después de enviar"; else ok "la copia del borrador se borra al enviar"; fi
# ASan y UBSan: nada
if grep -l -E 'ERROR: AddressSanitizer|runtime error|LeakSanitizer' "$T"/ventana-*.txt "$T"/bandeja.txt > /dev/null 2>&1; then
  ko "ASan/UBSan: $(grep -h -m2 -E 'ERROR: AddressSanitizer|runtime error' "$T"/ventana-*.txt "$T"/bandeja.txt | paste -sd ' ')"
else ok "sin avisos de ASan ni UBSan"; fi
for f in "$T"/cap/*.ppm; do [ -f "$f" ] && convert "$f" "${f%.ppm}.png" 2> /dev/null; done
echo "$BIEN bien, $MAL mal"
[ "$MAL" = 0 ]
