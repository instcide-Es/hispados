#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/instalar/hazins.sh - Hispa-64, etapa 12 (docs/64/HISPA-64.md,
# sección 29): HISPA64.INS, lo que INSTALAR necesita para instalar el sistema
# en un disco y que no está en la unidad en memoria (un tar, ustar):
#   HISPA64.BIN   el núcleo (el de la imagen)
#   HISPA64.SIM   los nombres de sus funciones (el módulo de GRUB que no va a
#                 la unidad: lo toma Nombre64)
#   GRUBX64.EFI   el GRUB de UEFI para la partición EFI del disco
#                 (\EFI\HISPA64\GRUBX64.EFI; con «-p /EFI/HISPA64»: lee el
#                 grub.cfg corto de esa carpeta, que escribe INSTALAR y que
#                 busca la partición del sistema por su número de serie)
#   BOOT.IMG      el sector de arranque de GRUB para la BIOS (boot.img)
#   CORE.IMG      su segunda parte (core.img, con lo que hace falta dentro):
#                 busca en el disco del arranque la partición con
#                 /HISPA64.ID y lee su /boot/grub/grub.cfg
#   VERSION       la versión del sistema (la del núcleo)
# Lo usa imagen.sh, que lo deja con los programas de la unidad (así lo carga
# GRUB como los demás: también desde el CD).
# [etapa 13] Con FIRMA=CARPETA (la clave de firma/hazclave.sh), GRUBX64.EFI
# es el GRUB firmado (firma/firma.sh grub: la clave GPG dentro, sin shim,
# check_signatures=enforce y firmado con la db) para arrancar con Secure Boot.
# Uso: hazins.sh CARPETA_DE_IMAGEN SALIDA   (en la carpeta, HISPA64.BIN)
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
S=$1; O=$2
[ -n "$S" ] && [ -n "$O" ] && [ -f "$S/HISPA64.BIN" ] && [ -f "$S/HISPA64.SIM" ] || { echo "uso: hazins.sh CARPETA SALIDA (con CARPETA/HISPA64.BIN y HISPA64.SIM)" >&2; exit 2; }
W=$(mktemp -d "$S/.ins.XXXXXX")
MODS_EFI="normal configfile part_gpt part_msdos fat multiboot2 efi_gop efi_uga video_fb gfxterm font echo test sleep cpuid serial terminal reboot halt efifwsetup ls search search_fs_uuid search_fs_file loadenv chain xzio"
# [h64-archivos] sin los módulos que no trae el GRUB de este equipo (efi_uga no está en GRUB 2.14)
if [ -d /usr/lib/grub/x86_64-efi ]; then
  M0=""; for m in $MODS_EFI; do [ -f "/usr/lib/grub/x86_64-efi/$m.mod" ] && M0="$M0 $m"; done; MODS_EFI=${M0# }
fi
if [ -n "${FIRMA:-}" ]; then
  # shellcheck disable=SC2086
  "$(dirname "$(dirname "$AQUI")")/firma/firma.sh" "$FIRMA" grub "$W/GRUBX64.EFI" /EFI/HISPA64 $MODS_EFI
else
  # shellcheck disable=SC2086
  # [h64-grub214] con relocator.mod arreglado (grubmods.py, sección 71)
  GMODS=()
  python3 -I "$(dirname "$(dirname "$AQUI")")/grubmods.py" "$W/grubmods" > /dev/null 2>&1 && GMODS=(-d "$W/grubmods")
  grub-mkimage "${GMODS[@]}" -O x86_64-efi -o "$W/GRUBX64.EFI" -p /EFI/HISPA64 $MODS_EFI
  rm -rf "$W/grubmods"
fi
cat > "$W/early.cfg" <<'CFG'
search --no-floppy --file --set=root --hint ${root}, /HISPA64.ID
set prefix=($root)/boot/grub
CFG
MODS_BIOS="biosdisk part_msdos part_gpt fat ntfs normal configfile search search_fs_file search_fs_uuid echo test sleep serial terminal halt reboot multiboot2 chain vbe video_fb gfxterm font cpuid ls loadenv xzio"
# shellcheck disable=SC2086
grub-mkimage -O i386-pc -o "$W/CORE.IMG" -c "$W/early.cfg" -p /boot/grub $MODS_BIOS
cp /usr/lib/grub/i386-pc/boot.img "$W/BOOT.IMG"
cp "$S/HISPA64.BIN" "$W/HISPA64.BIN"
cp "$S/HISPA64.SIM" "$W/HISPA64.SIM"
v=$(grep -o 'constante VERSIÓN = "[^"]*"' "$(dirname "$(dirname "$AQUI")")/hispa64.cas" | cut -d'"' -f2)
printf '%s\n' "$v" > "$W/VERSION"
rm -f "$O"   # (puede ser un enlace duro a la carpeta de PROGS_DE)
python3 -I -c '
import sys, tarfile
with tarfile.open(sys.argv[1], "w", format=tarfile.USTAR_FORMAT) as t:
    for n in ("VERSION", "HISPA64.BIN", "HISPA64.SIM", "GRUBX64.EFI", "BOOT.IMG", "CORE.IMG"):
        i = t.gettarinfo(sys.argv[2] + "/" + n, n)
        i.uid = i.gid = 0; i.uname = i.gname = ""; i.mtime = 0; i.mode = 0o644
        with open(sys.argv[2] + "/" + n, "rb") as f:
            t.addfile(i, f)
' "$O" "$W"
rm -rf "$W"
