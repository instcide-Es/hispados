#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/correo64/pruebas/qemu_correo64.sh PROGRAMAS SALIDA - Correo 64
# en Hispa-64 de verdad (QEMU, q35, UEFI, 1280 x 800, la tableta USB, la red
# de usuario: el anfitrión es 10.0.2.2), contra el servidor de pruebas del
# Correo en el anfitrión (en su grupo: setsid, y kill -- -PGID al acabar).
# En el intérprete: CORREO --importa-autoridad /sata1/CA.PEM (un disco FAT aparte), la cuenta (IMAP y
# SMTP con TLS) y «al-dia»; luego «VENTANAS CORREO=--bandeja CORREO»: la
# lista, un mensaje, buscar, el aviso del correo nuevo (lo manda el
# anfitrión: IDLE y la notificación del escritorio) y escribir con el
# teclado español de verdad (ñ, \ y @, por el monitor: teclas.py) y
# enviar; el servidor tiene que recibir el asunto y el texto tal cual. Otra
# vez con --oscuro. PROGRAMAS: los de hazlos.sh (con CORREO). Deja en
# SALIDA los pantallazos (.png) y la salida de cada arranque.
# Acaba con «N bien, M mal».
set -u
AQUI=$(cd "$(dirname "$0")" && pwd)
N64=$(cd "$AQUI/../../.." && pwd)
R=$(cd "$N64/../.." && pwd)
P=$(readlink -f "$1"); S=$(mkdir -p "$2" && readlink -f "$2")
W=$S/trabajo; rm -rf "$W"; mkdir -p "$W"
OVMF_C=/usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_V=/usr/share/OVMF/OVMF_VARS_4M.fd
BIEN=0; MAL=0
ok() { echo "  bien: $*"; BIEN=$((BIEN + 1)); }
ko() { echo "  MAL:  $*"; MAL=$((MAL + 1)); }
serie() { iconv -f CP437 -t UTF-8 "$1" 2> /dev/null | tr -d '\r'; }
echo "[Correo 64] en Hispa-64 (QEMU)"
# el servidor de pruebas
SV=$W/servidor; mkdir -p "$SV"
setsid python3 -I "$R/castel/nucleo32/correo/pruebas/servidor_correo.py" "$SV" > "$W/servidor.txt" 2>&1 < /dev/null &
SPID=$!
for i in $(seq 1 100); do [ -s "$SV/puertos" ] && break; sleep 0.2; done
QPID=""
para() {
  [ -n "$QPID" ] && kill "$QPID" 2> /dev/null
  [ "$SPID" -gt 1 ] && kill -- "-$SPID" 2> /dev/null
}
trap para EXIT
[ -s "$SV/puertos" ] || { ko "el servidor de pruebas no arranca"; echo "$BIEN bien, $MAL mal"; exit 1; }
eval "$(sed 's/^/P_/' "$SV/puertos")"
# la imagen: los programas y la autoridad de prueba en la unidad
mkdir -p "$W/prog"; cp "$P"/* "$W/prog/"
# la autoridad de prueba (nueva en cada vuelta), en un disco FAT aparte: /sata1/CA.PEM
truncate -s 34M "$W/ca.img" && mkfs.fat -F 32 -n CA "$W/ca.img" > /dev/null && MTOOLS_SKIP_CHECK=1 mcopy -i "$W/ca.img" "$SV/raiz.pem" ::/CA.PEM
export MTOOLS_SKIP_CHECK=1
# (IMAGEN=hispa64.img: una ya hecha con estos programas y CA.PEM, p. ej. en
# otro equipo sin los módulos de GRUB; si no, imagen.sh)
if [ -n "${IMAGEN:-}" ]; then mkdir -p "$W/img"; cp "$IMAGEN" "$W/img/hispa64.img"; else
PROGS_DE="$W/prog" nice "$N64/imagen.sh" "$W/img" prueba "apagar sinpruebas escribir ordenes sincasa" > "$W/img.txt" 2>&1 \
  || { ko "imagen.sh no hace la imagen: $(tail -2 "$W/img.txt" | paste -sd ' ')"; echo "$BIEN bien, $MAL mal"; exit 1; }
fi
KVM=""; F=4; [ -w /dev/kvm ] && KVM="-enable-kvm -cpu host" && F=1   # (sin KVM, los plazos por 4)
envia_anfitrion() {   # ASUNTO: luis manda un correo a ana (desde el anfitrión, con el Correo de Linux si está)
  python3 -I - "$P_smtps" "$SV/raiz.pem" "$1" <<'PY'
import smtplib, ssl, sys
from email.message import EmailMessage
c = ssl.create_default_context(cafile=sys.argv[2]); c.check_hostname = False
m = EmailMessage(); m["From"] = "Luis Pérez <luis@prueba.test>"; m["To"] = "ana@prueba.test"; m["Subject"] = sys.argv[3]
m.set_content("Nos vemos el lunes a las 10 en la sede.")
with smtplib.SMTP_SSL("127.0.0.1", int(sys.argv[1]), context=c) as s:
    s.login("luis@prueba.test", "clave-luis"); s.send_message(m)
PY
}
arranca() {   # TEMA: arranca Hispa-64 y hace todo; deja los pantallazos
  local tema=$1 se=$W/serie-$1.txt m=$W/mon-$1.sock q=$W/qmp-$1.sock i op=""
  [ "$tema" = oscuro ] && op="=--oscuro"
  rm -f "$se" "$m" "$q"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  timeout $(( 600 * F )) qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -drive file="$W/ca.img",format=raw,if=none,id=d1,snapshot=on -device ide-hd,drive=d1,bus=ide.1 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$se" \
    -monitor unix:"$m",server,nowait -qmp unix:"$q",server,nowait -no-reboot -nic user,model=e1000 -rtc base=localtime > /dev/null 2>&1 &
  QPID=$!
  espera() { for i in $(seq 1 $(( $2 * 5 * F ))); do serie "$se" | grep -q -- "$1" && return 0; sleep 0.2; done; echo "  (no llega «$1»)"; return 1; }
  teclas() { python3 -I "$N64/programas/teclas.py" "$m" "$@" 2> /dev/null; sleep 0.3; }
  foto() { python3 -I "$N64/pantallazo.py" foto "$m" "$W/$1.ppm" 2> /dev/null; convert "$W/$1.ppm" "$S/$1.png" 2> /dev/null; }
  espera "^/.*> " 150 || return 1
  sleep 1
  teclas "CORREO --importa-autoridad /sata1/CA.PEM{intro}"; espera "autoridades de /sata1/CA.PEM" 60
  teclas "CORREO --orden cuenta ana@prueba.test secreta1 10.0.2.2 $P_imaps tls 10.0.2.2 $P_smtps tls{intro}"; espera "^Cuenta 1: ana@prueba.test" 60
  teclas "CORREO --orden al-dia{intro}"; espera "^Bandeja de entrada: [0-9]* mensajes" 120 || return 1
  teclas "VENTANAS CORREO=--bandeja CORREO$op{intro}"; espera "^correo: lista (" 120 || return 1
  espera "bandeja: mirando" 60
  sleep $(( 4 * F )); foto "correo-lista-$tema"
  teclas "{abajo}"; sleep $(( 3 * F )); foto "correo-mensaje-$tema"
  teclas "{ctrl-b}"; sleep 0.5; teclas "caso 4"; sleep 2; foto "correo-busca-$tema"; teclas "{esc}"; sleep 1
  envia_anfitrion "Reunión del lunes (de $tema)" > "$W/envia-$tema.txt" 2>&1
  espera "VENTANAS: aviso de Correo" 120 && { sleep 1.5; foto "correo-aviso-$tema"; }
  teclas "{ctrl-n}"; espera "^correo: escribiendo" 30
  sleep 1
  teclas "luis@prueba.test{tab}Año nuevo: ñ \\ @ ($tema){tab}Hola, Luis: ñandú, barra \\ y arroba @."
  sleep $(( 7 * F )); foto "correo-escribir-$tema"
  teclas "{ctrl-e}"; espera "^correo: enviado" 60
  sleep 2; foto "correo-enviado-$tema"
  kill "$QPID" 2> /dev/null; wait "$QPID" 2> /dev/null; QPID=""
  return 0
}
for tema in claro oscuro; do
  arranca $tema; v=$(serie "$W/serie-$tema.txt"); cp "$W/serie-$tema.txt" "$S/" 2> /dev/null
  if grep -q '^Bandeja de entrada: [0-9]* mensajes' <<< "$v" && grep -q "^correo: lista (.*tema $tema" <<< "$v"; then
    ok "$tema: la cuenta por TLS (BearSSL) desde Hispa-64 ($(grep -m1 -o 'TLS 1.2, ECDHE, [^)]*' <<< "$v")), $(grep -m1 -o '^Bandeja de entrada: [0-9]* mensajes, [0-9]* sin leer' <<< "$v"); la ventana: $(grep -m1 -o '^correo: lista ([^)]*)' <<< "$v")"
  else ko "$tema: sin cuenta o sin ventana: $(grep -E '^correo|^Correo|^Bandeja|VENTANAS: (arranca|ventana)' <<< "$v" | tail -5 | paste -sd '|')"; fi
  if grep -q "VENTANAS: aviso de Correo .*«Correo de Luis Pérez» — «Reunión del lunes (de $tema)»" <<< "$v"; then
    ok "$tema: la notificación del correo nuevo (IDLE en la bandeja, el aviso de VENTANAS)"
  else ko "$tema: sin notificación: $(grep -E 'bandeja|aviso' <<< "$v" | tail -3 | paste -sd '|')"; fi
  ult=$(ls "$SV/enviados"/*.eml 2> /dev/null | tail -1)
  if [ -n "$ult" ] && python3 -I -c '
import email, email.header, sys
m = email.message_from_bytes(open(sys.argv[1], "rb").read())
a = str(email.header.make_header(email.header.decode_header(m["Subject"])))
assert a == "Año nuevo: ñ \\ @ (%s)" % sys.argv[2], a
t = [p.get_payload(decode=True).decode(p.get_content_charset() or "utf-8") for p in m.walk() if p.get_content_type() == "text/plain"][0]
assert "Hola, Luis: ñandú, barra \\ y arroba @." in t, t
' "$ult" "$tema" 2> "$W/eml-$tema.txt"; then
    ok "$tema: escrito con el teclado español (ñ, \\ y @ por el monitor) y enviado por SMTP con TLS: el asunto y el texto llegan tal cual"
  else ko "$tema: lo enviado no llega bien: $(tail -1 "$W/eml-$tema.txt"); $(grep -E '^correo: (enviado|escribiendo)' <<< "$v" | tail -2 | paste -sd '|')"; fi
done
# ---- la Agenda: una cita con «ñ \ @» escrita por el teclado, el vigía y su aviso, la ventana ----
agenda() {   # TEMA
  local tema=$1 se=$W/serie-agenda-$1.txt m=$W/mon-a$1.sock i op="" cuando dia
  [ "$tema" = oscuro ] && op="=--oscuro"
  rm -f "$se" "$m"; cp $OVMF_V "$W/vars.fd"
  # shellcheck disable=SC2086
  timeout $(( 600 * F )) qemu-system-x86_64 $KVM -machine q35 -m 1536 -smp 2 -drive if=pflash,format=raw,readonly=on,file=$OVMF_C \
    -drive if=pflash,format=raw,file="$W/vars.fd" -drive file="$W/img/hispa64.img",format=raw,if=none,id=d0,snapshot=on -device ide-hd,drive=d0,bus=ide.0 \
    -device qemu-xhci,id=xhci -device usb-tablet,bus=xhci.0 -display none -serial file:"$se" \
    -monitor unix:"$m",server,nowait -no-reboot -nic none -rtc base=localtime > /dev/null 2>&1 &
  QPID=$!
  espera() { for i in $(seq 1 $(( $2 * 5 * F ))); do serie "$se" | grep -q -- "$1" && return 0; sleep 0.2; done; echo "  (no llega «$1»)"; return 1; }
  teclas() { python3 -I "$N64/programas/teclas.py" "$m" "$@" 2> /dev/null; sleep 0.3; }
  foto() { python3 -I "$N64/pantallazo.py" foto "$m" "$W/$1.ppm" 2> /dev/null; convert "$W/$1.ppm" "$S/$1.png" 2> /dev/null; }
  espera "^/.*> " 150 || return 1
  sleep 1
  dia=$(date +%d/%m/%Y); cuando=$(date -d "+3 min" +%H:%M)
  teclas "AGENDA --orden nueva \"Junta: ñ \\ @ ($tema)\" $dia $cuando 60 2{intro}"; sleep 2
  teclas "AGENDA --orden lista $dia{intro}"; espera "Junta: ñ" 60
  teclas "VENTANAS AGENDA=--vigia AGENDA$op{intro}"; espera "^agenda: lista\|ventana nueva «.*Agenda" 120
  sleep $(( 4 * F )); foto "agenda-mes-$tema"
  espera "VENTANAS: aviso de Agenda" $(( 200 )) && { sleep 1.5; foto "agenda-aviso-$tema"; }
  kill "$QPID" 2> /dev/null; wait "$QPID" 2> /dev/null; QPID=""
}
for tema in claro oscuro; do
  agenda $tema; v=$(serie "$W/serie-agenda-$tema.txt"); cp "$W/serie-agenda-$tema.txt" "$S/" 2> /dev/null
  if grep -qF "Junta: ñ \\ @ ($tema)" <<< "$v"; then ok "$tema: la Agenda guarda la cita escrita con el teclado español («Junta: ñ \\ @»)"
  else ko "$tema: la cita no sale bien: $(grep -iE 'agenda|junta' <<< "$v" | tail -3 | paste -sd '|')"; fi
  if grep -q "VENTANAS: aviso de Agenda" <<< "$v"; then ok "$tema: el vigía de la Agenda avisa (la notificación fija de VENTANAS): $(grep -m1 -o 'aviso de Agenda.*' <<< "$v" | cut -c1-120)"
  else ko "$tema: el vigía no avisa: $(grep -iE 'vig|aviso' <<< "$v" | tail -3 | paste -sd '|')"; fi
done
echo "$BIEN bien, $MAL mal"
[ "$MAL" = 0 ]
