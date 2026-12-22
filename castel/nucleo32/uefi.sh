#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/uefi.sh: (UEFI) lo del arranque por UEFI que comparten la memoria
# USB (usb.sh) y el CD (cd.sh). Se lee con «. uefi.sh» con $AQUI (la carpeta
# nucleo32). Deja:
#   $EFI_PLAT  las plataformas de GRUB EFI que hay en este equipo, de entre
#              x86_64-efi (los PC de 64 bits: BOOTX64.EFI) e i386-efi (los de
#              firmware de 32 bits, como los Bay Trail: el Acer One 10, el
#              Medion: BOOTIA32.EFI); vacío si no hay ninguna (entonces la
#              imagen arranca solo por la BIOS, como antes de la 0.8.9). Vienen
#              de los paquetes grub-efi-amd64-bin y grub-efi-ia32-bin.
# y las funciones:
#   haz_efi CARPETA   pone en CARPETA/EFI/BOOT/ el GRUB de cada plataforma,
#                     con todo lo que usa el menú dentro (no hace falta la
#                     carpeta de módulos); busca su grub.cfg en /boot/grub de
#                     la misma partición de la que lo ha cargado el firmware
#   menu_efi TITULO NUCLEO LINEA MODULOS2 GFXPAYLOAD [DESPUÉS]
#                     una entrada del menú para UEFI: multiboot2 y module2
#   a_module2 TEXTO   los «module» de $MODULOS o $INSTALA, como «module2»
#   leeme_uefi CARPETA  pone LEEME-UEFI.TXT (Secure Boot y lo demás)
#   efi_mods PLATAFORMA dice la carpeta de módulos de GRUB con relocator.mod
#                     arreglado (grubmods.py: el GRUB 2.14 y el firmware que
#                     protege la memoria); efi_cd CARPETA lo deja para el CD
#
# Con UEFI: GRUB EFI arranca el núcleo por multiboot2 (la segunda cabecera
# que pone Castel: ccastel.py, C_multiboot2) y le da la pantalla que deja el
# firmware (GOP), el mapa de memoria, la RSDP de ACPI y los módulos, y sale
# de los servicios de arranque del firmware antes de entrar. Sin firmar: con
# Secure Boot encendido el firmware no lo arranca (LEEME-UEFI.TXT).
EFI_PLAT=
for _p in x86_64-efi i386-efi; do
  [ -f /usr/lib/grub/$_p/multiboot2.mod ] && [ -f /usr/lib/grub/$_p/efi_gop.mod ] && EFI_PLAT="$EFI_PLAT $_p"
done
EFI_PLAT=${EFI_PLAT# }
[ -n "${SIN_UEFI:-}" ] && EFI_PLAT=      # (para las pruebas: la imagen de antes, solo BIOS)
EFI_MODULOS="normal configfile part_msdos part_gpt fat iso9660 multiboot2 efi_gop efi_uga video_fb videoinfo read echo test loadenv search search_fs_uuid sleep ls cat reboot halt efifwsetup lsmmap lspci lsacpi lsefisystab cpuid"

# (0.8.13) los que haya de EFI_MODULOS: el GRUB de Ubuntu 26.04 ya no trae
# efi_uga (la pantalla UGA de los Mac viejos); sin él, grub-mkimage fallaba y
# con él el GRUB.CFG lo pide con «insmod efi_uga», que, si no está, no pasa nada
efi_modulos() {
  local m
  for m in $EFI_MODULOS; do [ -f /usr/lib/grub/$1/$m.mod ] && printf '%s ' $m; done
}

# (GRUB 2.14, 22/12/2026) la carpeta de módulos de la plataforma $1 con la
# que se hace el GRUB EFI (grub-mkimage -d): los del sistema, con
# relocator.mod arreglado (grubmods.py). El GRUB 2.14 de Ubuntu deja de solo
# leer el código de sus módulos si el firmware protege la memoria
# (EFI_MEMORY_ATTRIBUTE_PROTOCOL: el coreboot/edk2 del Dell Chromebook 11, el
# OVMF «secboot»), y relocator.mod escribe en el suyo al hacer «boot»: una
# excepción del firmware antes de entrar en el núcleo (la pantalla en negro
# con el cursor quieto). Con GRUB 2.12 la copia es igual que el original en
# todo lo que GRUB mira. Si no se puede hacer, no hay GRUB EFI (falla)
# (GU-2, nota de Claude 1) sin $W (la carpeta de trabajo del guion que nos
# lee), la copia va a una carpeta PROPIA hecha con mktemp -d bajo $TMPDIR
# (EFI_MODS_TMP), no a un nombre fijo en /tmp que otro usuario de la máquina
# pudiera haber puesto antes. La prepara efi_mods_tmp en el guion (no en el
# $(...) de efi_mods, que es otro proceso); quien no tenga $W la borra al acabar
efi_mods_tmp() {
  [ -n "${W:-}" ] && return 0
  [ -n "${EFI_MODS_TMP:-}" ] && [ -d "$EFI_MODS_TMP" ] && return 0
  EFI_MODS_TMP=$(mktemp -d "${TMPDIR:-/tmp}/grubmods.XXXXXX") || { echo "uefi.sh: no se puede hacer una carpeta de trabajo (mktemp -d)" >&2; return 1; }
}
efi_mods() {
  local g
  if [ -n "${W:-}" ]; then g=$W/grubmods-$1
  elif [ -n "${EFI_MODS_TMP:-}" ] && [ -d "$EFI_MODS_TMP" ]; then g=$EFI_MODS_TMP/grubmods-$1
  else echo "uefi.sh: efi_mods sin carpeta de trabajo (ni \$W ni efi_mods_tmp)" >&2; return 1; fi
  # (GU-2, Claude 1) se rehace si falta o si algún módulo del sistema es más
  # nuevo que la copia (grub actualizado entre construcciones con $W fijo):
  # un relocator.mod viejo con un kernel.img nuevo no arranca
  if [ ! -f "$g/relocator.mod" ] || [ -n "$(find /usr/lib/grub/$1 -name '*.mod' -newer "$g/relocator.mod" -print -quit 2>/dev/null)" ]; then
    rm -rf "$g"
    python3 -I "$AQUI/grubmods.py" "$g" /usr/lib/grub/$1 > /dev/null || { echo "uefi.sh: no se puede hacer la carpeta de módulos de GRUB $1 (grubmods.py)" >&2; return 1; }
  fi
  printf '%s' "$g"
}

haz_efi() {
  local d=$1/EFI/BOOT p n g
  mkdir -p "$d"
  for p in $EFI_PLAT; do
    case $p in x86_64-efi) n=BOOTX64.EFI ;; i386-efi) n=BOOTIA32.EFI ;; esac
    efi_mods_tmp || return 1
    g=$(efi_mods $p) || return 1
    # shellcheck disable=SC2086
    grub-mkimage -d "$g" -O $p -o "$d/$n" -p /boot/grub $(efi_modulos $p) || return 1
  done
}

# (GRUB 2.14) en el CD, grub-mkrescue hace él los GRUB de EFI, con lo
# mínimo dentro: lo demás (relocator.mod también) lo cargan de
# /boot/grub/PLATAFORMA del CD. Lo que haya en CARPETA va encima de lo que
# pone grub-mkrescue: se deja ahí el relocator.mod arreglado
efi_cd() {
  local p g
  for p in $EFI_PLAT; do
    efi_mods_tmp || return 1
    g=$(efi_mods $p) || return 1
    mkdir -p "$1/boot/grub/$p"
    cp "$g/relocator.mod" "$1/boot/grub/$p/relocator.mod" || return 1
  done
}

a_module2() { printf '%s' "$1" | sed 's/^  module /  module2 /'; }

# (RASTRO, 22/12/2026) GRUB dice lo que va haciendo («echo»): si se queda
# parado antes de entrar en el núcleo, en la pantalla se ve dónde
menu_efi() {
  printf 'menuentry "%s" {\n  echo "Hispa-Pentium: GRUB lee el nucleo (/%s) y los programas..."\n  multiboot2 /%s %s\n%s' "$1" "$2" "$2" "$3" "$4"
  [ -n "${5:-}" ] && printf '  set gfxpayload=%s\n' "$5"
  [ -n "${6:-}" ] && printf '%s\n' "$6"
  printf '  echo "Hispa-Pentium: leido. GRUB entra en el nucleo (si se queda aqui, el fallo es del cargador)..."\n  boot\n}\n'
}

# (SDHCI) el arranque por UEFI del disco instalado (o de la tarjeta SD: las
# tabletas Bay Trail solo arrancan por UEFI): pone en CARPETA (la $W/i, lo de
# \INSTALA) EFI/BOOTX64.EFI y EFI/BOOTIA32.EFI, un GRUB EFI que va derecho a
# /HISPA/GRUB.CFG (lo lleva escrito dentro: -c), los añade a $INSTALA y le
# dice a CARPETAS.TXT que van a \EFI\BOOT. INSTALAR, al verlos, escribe el
# GRUB.CFG con las entradas de las dos maneras (multiboot y multiboot2).
instala_efi() {
  local p n g
  [ -n "$EFI_PLAT" ] || return 0
  mkdir -p "$1/EFI"
  printf 'configfile /HISPA/GRUB.CFG\n' > "$1/EFI/inicio.cfg"
  for p in $EFI_PLAT; do
    case $p in x86_64-efi) n=BOOTX64.EFI ;; i386-efi) n=BOOTIA32.EFI ;; esac
    efi_mods_tmp || return 1
    g=$(efi_mods $p) || return 1
    # shellcheck disable=SC2086
    grub-mkimage -d "$g" -O $p -o "$1/EFI/$n" -p /HISPA -c "$1/EFI/inicio.cfg" $(efi_modulos $p) || return 1
    INSTALA="$INSTALA  module /INSTALA/EFI/$n $n
"
    printf '%s=EFI\\BOOT\r\n' $n >> "$1/CARPETAS.TXT"
  done
  rm -f "$1/EFI/inicio.cfg"
}

leeme_uefi() {
  sed 's/$/\r/' "$AQUI/uefi/LEEME-UEFI.TXT" > "$1/LEEME-UEFI.TXT"
}
