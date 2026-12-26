#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/firma-pi/pi/copia_llaves.sh (root, en la Pi pequeña): copia CIFRADA de las
# llaves privadas de firma de Hispa (gpg simétrico AES-256, S2K SHA-512 con
# 65.011.712 vueltas). La frase la hace la primera vez (7 palabras en español,
# ~105 bits) y la deja SOLO en /root/FRASE-LLAVES-HISPA.txt (root, 600) para que
# Carlos la copie a papel. Nada sin cifrar toca el disco: tar | gpg.
# Deja /root/COPIA-LLAVES-HISPA/llaves_hispa_AAAAMMDD_HHMMSS.tar.gpg (+ .sha256) y
# la comprueba: la descifra en memoria (/dev/shm) y mira las huellas públicas.
set -euo pipefail
umask 077
FRASE=/root/FRASE-LLAVES-HISPA.txt
LL=/var/lib/hispa-firma/llaves
SAL=/root/COPIA-LLAVES-HISPA
FPQ=/usr/local/lib/hispa-firma/FIRMAPQ
mkdir -p $SAL
if [ ! -s $FRASE ]; then
  python3 -I - "$FRASE" <<'PY'
import os, re, secrets, sys
w = sorted({l.strip() for l in open('/usr/share/dict/spanish', encoding='utf-8', errors='replace') if re.fullmatch(r'[a-z]{4,8}', l.strip())})
frase = ' '.join(secrets.choice(w) for _ in range(7))
fd = os.open(sys.argv[1], os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
with os.fdopen(fd, 'w') as f:
    f.write('FRASE DE LA COPIA CIFRADA DE LAS LLAVES DE FIRMA DE HISPA\n'
            '==========================================================\n\n'
            'Copia esta frase a PAPEL (a mano, letra a letra) y guarda el papel lejos de\n'
            'las Raspberry y del disco de copias. Sin ella la copia cifrada no sirve a nadie;\n'
            'si se pierde, tampoco a ti.\n\n'
            '7 palabras, en minúsculas, sin tildes, separadas por UN espacio:\n\n'
            '    %s\n\n'
            'Abre: llaves_hispa_AAAAMMDD_HHMMSS.tar.gpg (en la Pi pequeña, /root/COPIA-LLAVES-HISPA,\n'
            'y en el disco COPIAS-DIARIO de la Pi grande, carpeta LLAVES/HISPA).\n'
            'En Windows: Kleopatra > Descifrar/verificar > el .tar.gpg > esta frase.\n'
            'En Linux: gpg -d llaves_hispa_....tar.gpg > llaves.tar\n\n'
            'Cuando la tengas en papel (y probada), este archivo se borra (fase 2).\n' % frase)
PY
  echo "frase nueva en $FRASE (no se enseña)"
fi
PASO=$(sed -n 's/^    \([a-z][a-z ]*\)$/\1/p' $FRASE | head -1)
[ $(echo "$PASO" | wc -w) -eq 7 ] || { echo "la frase de $FRASE no se entiende"; exit 1; }
T=$(mktemp -d /dev/shm/llaves.XXXXXX); trap 'find $T -type f -exec shred -u {} + 2>/dev/null; rm -rf $T' EXIT
G=$T/gnupg; mkdir -m 700 $G
H=$(date +%Y%m%d_%H%M%S); A=$SAL/llaves_hispa_$H.tar.gpg
ED=$(sudo -u hispafirma python3 -I /usr/local/lib/hispa-firma/hispa_firma.py publicas | awk '/^ed25519/{print $2}')
PQ=$(sudo -u hispafirma $FPQ huella $LL/hispa64-catalogo.mldsa65)
mkdir $T/hispa-llaves
cp -p $LL/familia-ed25519.key $LL/hispa64-catalogo.mldsa65 $T/hispa-llaves/
# la PRINCIPAL de Hispa-ARM, si ya existe (la de RESERVA no está en esta Pi: tiene su propia copia, fuera de línea)
ARM=$LL/hispa-arm-principal.pem; ARMPUB='(aún no creada)'
if [ -f $ARM ]; then
  cp -p $ARM $T/hispa-llaves/
  ARMPUB=$(sudo -u hispafirma python3 -I /usr/local/lib/hispa-firma/hispa_firma.py publicas | sed -n 's/^arm-principal //p')
fi
cp /var/lib/hispa-firma/hispa64-catalogo.mldsa65.pub /var/lib/hispa-firma/clave_mldsa65.h $T/hispa-llaves/
cat > $T/hispa-llaves/LEEME_RESTAURAR.txt <<TXT
LLAVES DE FIRMA DE LA FAMILIA HISPA-DOS (copia del $(date '+%d/%m/%Y %H:%M'))

  familia-ed25519.key        la privada Ed25519 de la familia (64 cifras: la semilla, formato
                             de tools/hpq.py). Firma los catálogos de Hispa-Pentium, versiones.txt
                             (Hispa-386/486) y la primera firma del catálogo de Hispa-64.
                             Pública: $ED
                             (castel/nucleo32/clave.cas = lib/clave_firma.inc)
  hispa64-catalogo.mldsa65   la privada ML-DSA-65 (FIPS 204) del catálogo de Hispa-64 (desde la
                             0.17): «ML-DSA-65 » y 64 cifras (la semilla). Huella: $PQ
  hispa64-catalogo.mldsa65.pub, clave_mldsa65.h   sus públicas (no son secretas)
  hispa-arm-principal.pem    la privada Ed25519 PRINCIPAL de Hispa-ARM (PEM de «openssl genpkey»):
                             firma los núcleos de la carga por red (docs/ARM.md). Pública y huella:
                             $ARMPUB
                             (la clave de RESERVA de Hispa-ARM NO está aquí: va aparte, fuera de línea)

RESTAURAR en otra Raspberry (tools/firma-pi/LEEME.TXT del repositorio, «Volver a montar»):
  instalar el firmador (tools/firma-pi/pi/instalar_pi.sh) y después
    install -o hispafirma -g hispafirma -m 600 familia-ed25519.key hispa64-catalogo.mldsa65 /var/lib/hispa-firma/llaves/
    install -o hispafirma -g hispafirma -m 600 hispa-arm-principal.pem /var/lib/hispa-firma/llaves/     (si está en la copia)
  y comprobar: sudo -u hispafirma hispa-firma publicas  (tiene que salir la pública y la huella de arriba)
Al acabar, BORRA lo descifrado (shred -u).
TXT
tar -C $T -cf - hispa-llaves | gpg --homedir $G --batch --quiet --pinentry-mode loopback --passphrase-fd 3 \
   --symmetric --cipher-algo AES256 --s2k-mode 3 --s2k-digest-algo SHA512 --s2k-count 65011712 \
   --compress-algo none -o $A 3<<<"$PASO"
( cd $SAL && sha256sum $(basename $A) > $(basename $A).sha256 )
chmod 640 $A $A.sha256
find $T/hispa-llaves -type f -exec shred -u {} +; rmdir $T/hispa-llaves
# prueba: descifrar en memoria y mirar las huellas
mkdir $T/prueba
gpg --homedir $G --batch --quiet --pinentry-mode loopback --passphrase-fd 3 -d $A 3<<<"$PASO" | tar -C $T/prueba -xf -
unset PASO
ED2=$(python3 -I -c "
from cryptography.hazmat.primitives.asymmetric import ed25519
from cryptography.hazmat.primitives import serialization as s
k=ed25519.Ed25519PrivateKey.from_private_bytes(bytes.fromhex(open('$T/prueba/hispa-llaves/familia-ed25519.key').read().strip()))
print(k.public_key().public_bytes(s.Encoding.Raw,s.PublicFormat.Raw).hex())")
PQ2=$($FPQ huella $T/prueba/hispa-llaves/hispa64-catalogo.mldsa65)
cmp -s $T/prueba/hispa-llaves/familia-ed25519.key $LL/familia-ed25519.key && cmp -s $T/prueba/hispa-llaves/hispa64-catalogo.mldsa65 $LL/hispa64-catalogo.mldsa65 && echo "descifrada: las dos privadas son IGUALES a las de la Pi"
if [ -f $ARM ]; then cmp -s $T/prueba/hispa-llaves/hispa-arm-principal.pem $ARM && echo "descifrada: la principal de Hispa-ARM es IGUAL a la de la Pi" || { echo "la principal de Hispa-ARM de la copia es DISTINTA"; exit 1; }; fi
[ "$ED2" = "$ED" ] && echo "Ed25519 de la copia: $ED2 (bien)" || { echo "Ed25519 DISTINTA"; exit 1; }
[ "$PQ2" = "$PQ" ] && echo "ML-DSA-65 de la copia: huella $PQ2 (bien)" || { echo "ML-DSA-65 DISTINTA"; exit 1; }
gpg --homedir $G --list-packets --batch --pinentry-mode loopback --passphrase-fd 3 $A 3</dev/null 2>&1 | grep -iE 'symkey|aead|encrypted data' | head -3 || true
ls -la $SAL; cat $A.sha256
