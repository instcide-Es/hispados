#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/firma/firma.sh - Hispa-64, etapa 13 (docs/64/HISPA-64.md, sección
# 32; firma/LEEME.TXT): firma con la clave propia (la de hazclave.sh) lo que
# hace falta para arrancar con Secure Boot sin shim:
#   firma.sh CLAVE grub SALIDA.EFI PREFIJO MÓDULO...
#       el GRUB de UEFI (grub-mkimage, x86_64-efi) con la parte pública de la
#       clave GPG dentro (--pubkey), sin el verificador de shim
#       (--disable-shim-lock: sin shim, con él no arrancaría nada), con su
#       SBAT y una configuración de dentro que pone check_signatures=enforce
#       (todo lo que lee GRUB tiene que llevar su .sig) y cierra la consola y
#       la edición del menú (superusers sin contraseña: nadie entra); firmado
#       con la db (sbsign). Añade los módulos pgp, gcry_sha256, gcry_rsa,
#       regexp y loadenv
#   firma.sh CLAVE sig ARCHIVO...
#       ARCHIVO.sig: la firma GPG separada (binaria, SHA-256) que pide GRUB
#   firma.sh CLAVE efi ENTRADA.EFI SALIDA.EFI
#       firma otro programa de UEFI con la db (sbsign)
#   firma.sh CLAVE comprueba ARCHIVO...
#       los .EFI, con sbverify y la db; los demás, su .sig con gpg
#   firma.sh CLAVE unidad CARPETA
#       (imagen.sh, antes de comprimir) CARPETA/prog/FIRMAS.TAR: las firmas de
#       los programas tal cual llegan a la unidad en memoria (sig/NOMBRE.sig,
#       también HISPA64.BIN y HISPA64.SIM) y los grub.cfg fijos y firmados
#       del sistema instalado (firmado.cfg, efi.cfg, modulos-firmado.cfg): lo que INSTALAR copia
#       al disco con ellos
#   firma.sh CLAVE imagen CARPETA
#       (imagen.sh, después) las .sig de lo que lleva la partición EFI de la
#       imagen: CARPETA/prog/* (las de los .xz, de lo de dentro: GRUB
#       comprueba lo que sale de xzio), HISPA64.BIN, HISPA64.SIM y grub.cfg; y
#       CARPETA/modulos-firmado.cfg (con su .sig), para las actualizaciones
# CLAVE es la carpeta de hazclave.sh (db.key, db.crt, gnupg/, grub.pub).
# Nada de la parte privada sale de CLAVE: en las imágenes van las firmas, la
# parte pública de GPG (dentro de GRUB) y el certificado (dentro de la firma
# de sbsign).
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
K=$1; QUE=$2
[ -n "$K" ] && [ -n "$QUE" ] || { sed -n '3,33p' "$0" | sed 's/^# \{0,1\}//' >&2; exit 2; }
[ -f "$K/db.key" ] && [ -f "$K/db.crt" ] && [ -d "$K/gnupg" ] && [ -s "$K/grub.pub" ] \
  || { echo "firma.sh: $K no es una clave de hazclave.sh (faltan db.key, db.crt, gnupg/ o grub.pub)" >&2; exit 1; }
K=$(cd "$K" && pwd)
shift 2
export GNUPGHOME=$K/gnupg
# (el gpg-agent que arranca gpg, parado al acabar: no queda nada en marcha)
trap 'gpgconf --homedir "$GNUPGHOME" --kill gpg-agent 2> /dev/null || true' EXIT
sig() {   # ARCHIVO...
  local f
  for f in "$@"; do
    gpg --batch --yes --quiet --digest-algo SHA256 --detach-sign -o "$f.sig" "$f"
  done
}
case "$QUE" in
  grub)
    O=$1; P=$2; shift 2
    W=$(mktemp -d "$(dirname "$O")/.grubfirma.XXXXXX")
    # (las órdenes de dentro las lee el intérprete pequeño de GRUB: solo set)
    cat > "$W/dentro.cfg" <<'CFG'
set check_signatures=enforce
export check_signatures
set superusers="hispa64-nadie"
export superusers
CFG
    # el SBAT: el de los módulos de Ubuntu (de los que está hecho) y el nuestro
    # (solo lo mira el shim; sin shim, el firmware no lo usa)
    v=$(dpkg-query -W -f '${Version}' grub-efi-amd64-bin 2> /dev/null || echo 2.12)
    printf 'sbat,1,SBAT Version,sbat,1,https://github.com/rhboot/shim/blob/main/SBAT.md\ngrub,5,Free Software Foundation,grub,2.12,https://www.gnu.org/software/grub/\ngrub.ubuntu,2,Ubuntu,grub2,%s,https://www.ubuntu.com/\ngrub.hispa64,1,Hispa-64,grub2,%s,https://hispados.es/\n' "$v" "$v" > "$W/sbat.csv"
    # [h64-grub214] con relocator.mod arreglado (grubmods.py, sección 70: con
    # el GRUB 2.14 de Ubuntu y el OVMF de Secure Boot, «boot» daba «#PF»)
    GMODS=()
    python3 -I "$AQUI/../grubmods.py" "$W/grubmods" > /dev/null 2>&1 && GMODS=(-d "$W/grubmods")
    # shellcheck disable=SC2068
    grub-mkimage "${GMODS[@]}" -O x86_64-efi -o "$W/grub.efi" -p "$P" --disable-shim-lock --pubkey "$K/grub.pub" \
      -c "$W/dentro.cfg" --sbat "$W/sbat.csv" $@ pgp gcry_sha256 gcry_rsa regexp loadenv
    sbsign --key "$K/db.key" --cert "$K/db.crt" --output "$O" "$W/grub.efi" 2> /dev/null > /dev/null
    rm -rf "$W"
    ;;
  sig) sig "$@" ;;
  efi) sbsign --key "$K/db.key" --cert "$K/db.crt" --output "$2" "$1" > /dev/null 2>&1 ;;
  comprueba)
    m=0
    for f in "$@"; do
      case "$f" in
        *.EFI|*.efi) sbverify --cert "$K/db.crt" "$f" > /dev/null 2>&1 || { echo "firma.sh: $f no va firmado con la db de $K" >&2; m=1; } ;;
        # (la de un .xz, de lo de dentro: lo que comprueba GRUB)
        *.xz) xz -dc "$f" | gpg --batch --quiet --verify "$f.sig" - 2> /dev/null || { echo "firma.sh: la firma de $f ($f.sig) no está bien" >&2; m=1; } ;;
        *) gpg --batch --quiet --verify "$f.sig" "$f" 2> /dev/null || { echo "firma.sh: la firma de $f ($f.sig) no está bien" >&2; m=1; } ;;
      esac
    done
    exit $m
    ;;
  unidad)
    S=$1
    W=$(mktemp -d "$S/.firmas.XXXXXX")
    mkdir -p "$W/sig"
    rm -f "$S/prog/FIRMAS.TAR"
    for f in "$S"/prog/*; do
      case "$f" in *.sig) continue ;; esac
      cp "$f" "$W/sig/$(basename "$f")"
    done
    cp "$S/HISPA64.BIN" "$S/HISPA64.SIM" "$W/sig/"
    (cd "$W/sig" && for f in *; do sig "$f"; rm -f "$f"; done)
    cp "$AQUI/firmado.cfg" "$AQUI/efi.cfg" "$W/"
    # la lista de los programas de la copia instalada (los de la unidad, con
    # su nombre: INSTALAR los copia tal cual, sin FIRMAS.TAR)
    for f in "$S"/prog/*; do
      n=$(basename "$f")
      case "$n" in *.sig|FIRMAS.TAR) continue ;; esac
      printf 'module2 /boot/$c/prog/%s %s\n' "$n" "$n"
    done > "$W/modulos-firmado.cfg"
    sig "$W/firmado.cfg" "$W/efi.cfg" "$W/modulos-firmado.cfg"
    python3 -I -c '
import os, sys, tarfile
w = sys.argv[2]
n = ["firmado.cfg", "firmado.cfg.sig", "efi.cfg", "efi.cfg.sig", "modulos-firmado.cfg", "modulos-firmado.cfg.sig"] + ["sig/" + x for x in sorted(os.listdir(w + "/sig"))]
with tarfile.open(sys.argv[1], "w", format=tarfile.USTAR_FORMAT) as t:
    for x in n:
        i = t.gettarinfo(w + "/" + x, x)
        i.uid = i.gid = 0; i.uname = i.gname = ""; i.mtime = 0; i.mode = 0o644
        with open(w + "/" + x, "rb") as f:
            t.addfile(i, f)
' "$S/prog/FIRMAS.TAR" "$W"
    rm -rf "$W"
    ;;
  imagen)
    S=$1
    rm -f "$S"/prog/*.sig
    for f in "$S"/prog/*; do
      case "$f" in
        # (GRUB comprueba lo que sale de xzio: la firma, de lo de dentro)
        *.xz) xz -dc "$f" > "$S/.dentro"; sig "$S/.dentro"; mv "$S/.dentro.sig" "$f.sig"; rm -f "$S/.dentro" ;;
        *) sig "$f" ;;
      esac
    done
    sig "$S/HISPA64.BIN" "$S/HISPA64.SIM" "$S/grub.cfg"
    # la lista de los programas para una copia del sistema instalado (la que
    # escribe ACTUALIZAR con el sistema de esta imagen: catalogo64.py sistema
    # la lleva con HISPA64.BIN.sig y HISPA64.SIM.sig)
    for f in "$S"/prog/*; do
      n=$(basename "$f")
      case "$n" in *.sig) continue ;; esac
      printf 'module2 /boot/$c/prog/%s %s\n' "$n" "${n%.xz}"
    done > "$S/modulos-firmado.cfg"
    sig "$S/modulos-firmado.cfg"
    ;;
  *) echo "firma.sh: no sé qué es «$QUE» (grub, sig, efi, comprueba, unidad o imagen)" >&2; exit 2 ;;
esac
