#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/firma/hazclave.sh - Hispa-64, etapa 13 (docs/64/HISPA-64.md,
# sección 32; firma/LEEME.TXT): la clave PROPIA para arrancar con Secure Boot
# sin shim. La deja en CARPETA, que NO puede estar dentro de un repositorio
# de git (la parte privada no se publica nunca):
#   db.key, db.crt      la clave que firma GRUB (sbsign): X.509, RSA de 2048
#                       (la que aceptan todos los firmwares)
#   db.cer              el mismo certificado en DER: el que se inscribe en la
#                       «db» del firmware («Append», añadir a lo que hay)
#   db.esl              lo mismo como EFI_SIGNATURE_LIST (algunos firmwares la
#                       quieren así)
#   db.auth             la lista firmada con la KEK (para escribirla desde un
#                       sistema en «User Mode», o en «Setup Mode» después de la PK)
#   db-anade.auth       la misma, para añadir (APPEND_WRITE) sin quitar lo de antes
#   KEK.*, PK.*         (con --todo) una KEK y una PK propias, para quien quiera
#                       quitar las del fabricante (no hace falta: lo normal es
#                       añadir solo db.cer); PK.auth y KEK.auth, firmadas con la PK
#   noPK.auth           (con --todo) borra la PK propia: el firmware vuelve al
#                       «Setup Mode» (para volver atrás)
#   GUID.txt            el dueño de las firmas (SignatureOwner) de esta clave
#   gnupg/              la clave GPG (RSA de 3072, sin contraseña) con la que se
#                       firman los archivos que carga GRUB (las .sig); GRUB lleva
#                       dentro su parte pública
#   grub.pub            esa parte pública (gpg --export): va dentro del GRUB firmado
#   MOK.cer             (= db.cer) para quien arranque con el shim de otro: mokutil --import
# Uso:
#   hazclave.sh [CARPETA] [--nombre "NOMBRE"] [--todo] [--db-de CLAVE.key CERT.pem]
# CARPETA, si no se dice: /root/.claude/Secretos/hispa64-firma. --db-de: la db
# es esa clave (las pruebas: la «snakeoil» de OVMF) en vez de una nueva.
set -e
umask 077
AQUI=$(cd "$(dirname "$0")" && pwd)
K=""; NOMBRE="Hispa-64, clave propia"; TODO=0; DBK=""; DBC=""
while [ $# -gt 0 ]; do
  case "$1" in
    --nombre) NOMBRE=$2; shift 2 ;;
    --todo) TODO=1; shift ;;
    --db-de) DBK=$2; DBC=$3; shift 3 ;;
    -h|--help) sed -n '3,30p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) echo "hazclave.sh: no sé qué es «$1»" >&2; exit 2 ;;
    *) K=$1; shift ;;
  esac
done
K=${K:-/root/.claude/Secretos/hispa64-firma}
for o in openssl gpg python3; do
  command -v $o > /dev/null || { echo "hazclave.sh: falta $o" >&2; exit 1; }
done
# (nunca dentro de un repositorio: la parte privada no se publica; se mira
# antes de crear nada, en la primera carpeta que ya existe)
A=$K; while [ ! -d "$A" ]; do A=$(dirname "$A"); done
if git -C "$A" rev-parse --is-inside-work-tree > /dev/null 2>&1; then
  echo "hazclave.sh: $K está dentro de un repositorio de git: la clave privada no puede ir ahí. Use otra carpeta (p. ej. /root/.claude/Secretos/hispa64-firma)." >&2
  exit 1
fi
mkdir -p "$K"
K=$(cd "$K" && pwd)
if [ -e "$K/db.key" ] || [ -e "$K/gnupg" ]; then
  echo "hazclave.sh: en $K ya hay una clave (db.key o gnupg/): no se toca. Para hacer otra, use otra carpeta." >&2
  exit 1
fi
chmod 700 "$K"
GUID=$(python3 -I -c 'import uuid; print(uuid.uuid4())')
echo "$GUID" > "$K/GUID.txt"
cert() {   # NOMBRE CN
  openssl req -new -x509 -newkey rsa:2048 -sha256 -days 7300 -nodes -subj "/CN=$2/" \
    -keyout "$K/$1.key" -out "$K/$1.crt" 2> /dev/null
}
if [ -n "$DBK" ]; then
  cp "$DBK" "$K/db.key"; cp "$DBC" "$K/db.crt"
else
  cert db "$NOMBRE (db)"
fi
openssl x509 -in "$K/db.crt" -outform DER -out "$K/db.cer"
cp "$K/db.cer" "$K/MOK.cer"
python3 -I "$AQUI/efivar.py" esl "$K/db.cer" "$GUID" "$K/db.esl"
if [ "$TODO" = 1 ]; then
  cert PK "$NOMBRE (PK)"
  cert KEK "$NOMBRE (KEK)"
  for n in PK KEK; do
    openssl x509 -in "$K/$n.crt" -outform DER -out "$K/$n.cer"
    python3 -I "$AQUI/efivar.py" esl "$K/$n.cer" "$GUID" "$K/$n.esl"
  done
  python3 -I "$AQUI/efivar.py" auth PK "$K/PK.esl" "$K/PK.crt" "$K/PK.key" "$K/PK.auth"
  python3 -I "$AQUI/efivar.py" auth KEK "$K/KEK.esl" "$K/PK.crt" "$K/PK.key" "$K/KEK.auth"
  python3 -I "$AQUI/efivar.py" auth db "$K/db.esl" "$K/KEK.crt" "$K/KEK.key" "$K/db.auth"
  python3 -I "$AQUI/efivar.py" auth db "$K/db.esl" "$K/KEK.crt" "$K/KEK.key" "$K/db-anade.auth" --anade
  : > "$K/vacio.esl"
  python3 -I "$AQUI/efivar.py" auth PK "$K/vacio.esl" "$K/PK.crt" "$K/PK.key" "$K/noPK.auth"
  rm -f "$K/vacio.esl"
fi
# la clave GPG de GRUB (las .sig de lo que carga)
mkdir -m 700 "$K/gnupg"
cat > "$K/gnupg/genera.txt" <<GPG
%no-protection
Key-Type: RSA
Key-Length: 3072
Key-Usage: sign
Name-Real: $NOMBRE (GRUB)
Expire-Date: 0
%commit
GPG
GNUPGHOME="$K/gnupg" gpg --batch --quiet --gen-key "$K/gnupg/genera.txt" 2> /dev/null
rm -f "$K/gnupg/genera.txt"
GNUPGHOME="$K/gnupg" gpg --batch --quiet --export > "$K/grub.pub"
gpgconf --homedir "$K/gnupg" --kill gpg-agent 2> /dev/null || true
[ -s "$K/grub.pub" ] || { echo "hazclave.sh: gpg no ha hecho la clave" >&2; exit 1; }
chmod 600 "$K"/*.key
chmod 644 "$K"/*.cer "$K"/*.crt "$K"/*.esl "$K/grub.pub" "$K/GUID.txt" "$K"/*.auth 2> /dev/null || true
echo "La clave, en $K:"
echo "  db.cer (y db.esl): lo que se inscribe en la «db» del firmware (añadir, «Append»)"
[ "$TODO" = 1 ] && echo "  PK.auth, KEK.auth, db.auth: para poner las tres propias en «Setup Mode»; noPK.auth: volver atrás"
echo "  gnupg/ y grub.pub: la de GRUB (firma.sh)"
echo "Guarde la carpeta (una copia fuera de este equipo): sin ella no se pueden firmar las versiones nuevas."
