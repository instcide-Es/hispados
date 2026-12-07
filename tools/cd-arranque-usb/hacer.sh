#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# tools/cd-arranque-usb/hacer.sh ISO [PRUEBA]
# Hace el CD «Arranque desde USB»: GRUB 2 para BIOS (i386-pc, El Torito) que
# pone en marcha el USB con sus controladores y carga el menú de la memoria
# USB (grub.cfg, de aquí). Para los PC que solo arrancan del CD (el Acer
# TravelMate 632XV). GRUB es GPL-3 y va en el CD como programa aparte, sin
# mezclarse con nada de Hispa: \GRUB-LICENCIA.TXT y \GPL-3.TXT.
# Con PRUEBA=1 (segundo argumento), GRUB escribe también en el puerto serie
# (para las pruebas en QEMU).
# MEMDISK (de SYSLINUX, GPL-2, otro programa aparte): para arrancar las
# imágenes de disquete de \ARRANQUE de la memoria (Hispa-DOS, Hispa-8086). Se
# toma de MEMDISK=ruta (por omisión /usr/lib/syslinux/memdisk; está en el
# paquete syslinux-common: «apt download syslinux-common» y dpkg-deb -x, sin
# instalarlo). Sin él, el CD sale igual pero sin esas entradas.
# Necesita grub-pc-bin (grub-mkimage, /usr/lib/grub/i386-pc), xorriso, tar
# y msgfmt.
set -eu
ISO=$(readlink -f "${1:?uso: hacer.sh ISO [PRUEBA]}")
PRUEBA=${2:-0}
AQUI=$(dirname "$(readlink -f "$0")")
G=/usr/lib/grub/i386-pc
W=$(mktemp -d /tmp/cdusb.XXXXXX)
trap 'rm -rf "$W"' EXIT
VERSION_GRUB=$(grub-mkimage --version | sed 's/.*(GRUB) //')

# 1) TODO lo de GRUB va DENTRO de su imagen de arranque (memdisk): el menú,
#    los textos en español y los módulos. Hace falta así porque en cuanto GRUB
#    carga un controlador USB (ehci, ohci, uhci) deja de usar los discos de la
#    BIOS («grub_disk_firmware_fini») y ya no puede leer nada del CD (visto en
#    QEMU: «no server is specified»). Los módulos: los de MODULOS y lo que
#    piden (moddep.lst), unos 750 KB (comprimidos, unos 270 KB).
MODULOS="part_msdos part_gpt part_bsd fat exfat ext2 ntfs iso9660
 all_video vbe vga video_bochs video_cirrus videoinfo videotest gfxterm
 gfxterm_background font gfxmenu png jpeg tga
 multiboot multiboot2 linux linux16 chain
 loadenv test echo read sleep halt reboot probe regexp minicmd cat ls help
 lspci lsmmap lsacpi configfile search search_fs_file search_fs_uuid
 search_label gettext gzio xzio lzopio cpuid keystatus hdparm true date
 usb usbms usb_keyboard usbtest ehci ohci uhci pata ahci serial normal"
mkdir -p $W/md/boot/grub/i386-pc $W/md/boot/grub/locale
python3 -I - $G $W/md/boot/grub/i386-pc $MODULOS <<'PY'
import sys, shutil, os
g, dst, want = sys.argv[1], sys.argv[2], sys.argv[3:]
deps = {}
for l in open(os.path.join(g, 'moddep.lst')):
    a, b = l.split(':'); deps[a] = b.split()
hechos, pila = set(), list(want)
while pila:
    m = pila.pop()
    if m in hechos: continue
    hechos.add(m); pila += deps.get(m, [])
for m in sorted(hechos):
    shutil.copy(os.path.join(g, m + '.mod'), dst)
print('módulos en el memdisk:', len(hechos))
# las listas (*.lst), solo con lo que hay: si no, GRUB intenta cargar los
# sistemas de archivos que faltan y llena la pantalla de errores
for f in os.listdir(g):
    if not f.endswith('.lst'): continue
    fuera = []
    for l in open(os.path.join(g, f)):
        if f == 'moddep.lst': m = l.split(':')[0].strip()
        else: m = l.split(':')[-1].strip()
        if m in hechos: fuera.append(l)
    open(os.path.join(dst, f), 'w').writelines(fuera)
PY
cp $AQUI/grub.cfg $W/md/boot/grub/grub.cfg
if [ "$PRUEBA" = 1 ]; then
  { printf 'serial --unit=0 --speed=115200\nterminal_output --append serial\nterminal_input --append serial\n'; cat $AQUI/grub.cfg; } > $W/md/boot/grub/grub.cfg
fi
msgfmt -o $W/md/boot/grub/locale/es.mo $AQUI/es.po
MEMDISK=${MEMDISK:-/usr/lib/syslinux/memdisk}
if [ -f "$MEMDISK" ]; then
  cp "$MEMDISK" $W/md/boot/memdisk
  echo "MEMDISK: $(strings "$MEMDISK" | grep -m1 '^MEMDISK [0-9]')"
else
  echo "AVISO: sin MEMDISK ($MEMDISK): el CD no arrancará imágenes de disquete"
fi
(cd $W/md && tar -cf $W/memdisk.tar boot)

# 2) la configuración de dentro de la imagen: todo, del memdisk
cat > $W/early.cfg <<'CFG'
set root=memdisk
set prefix=(memdisk)/boot/grub
set cd_cfg=(memdisk)/boot/grub/grub.cfg
export cd_cfg
normal (memdisk)/boot/grub/grub.cfg
CFG

# 3) el CD: GRUB (eltorito.img, con el memdisk dentro)
mkdir -p $W/cd/boot/grub/i386-pc
grub-mkimage -O i386-pc-eltorito -p /boot/grub -c $W/early.cfg -m $W/memdisk.tar \
  -o $W/cd/boot/grub/i386-pc/eltorito.img \
  biosdisk iso9660 memdisk tar normal configfile echo test
# el mismo menú, a la vista en el CD (para leerlo; GRUB usa el del memdisk)
cp $AQUI/grub.cfg $W/cd/boot/grub/grub.cfg
cp $AQUI/LEEME-CD.TXT $W/cd/LEEME.TXT
cat > $W/cd/GRUB-LICENCIA.TXT <<TXT
Este CD lleva GRUB $VERSION_GRUB (GNU GRUB, el cargador de arranque), un
programa aparte con su propia licencia: la GNU GPL, version 3 o posterior
(\\GPL-3.TXT). Es el GRUB de Ubuntu (paquete grub-pc-bin), sin cambios.
Su codigo fuente: https://www.gnu.org/software/grub/ y el paquete fuente
«grub2» de Ubuntu (https://launchpad.net/ubuntu/+source/grub2).

Lo demas (el menu \\boot\\grub\\grub.cfg y los textos en espanol):
Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
TXT
cp /usr/share/common-licenses/GPL-3 $W/cd/GPL-3.TXT
if [ -f "$MEMDISK" ]; then
  cat > $W/cd/MEMDISK-LICENCIA.TXT <<TXT
Dentro de GRUB (en su memdisk, \boot\memdisk) va tambien MEMDISK, de
SYSLINUX ($(strings "$MEMDISK" | grep -m1 '^MEMDISK [0-9]')), Copyright (C) H. Peter Anvin y
otros: un programa aparte, con su licencia, la GNU GPL version 2 o posterior
(\GPL-2.TXT). Es el de Ubuntu (paquete syslinux-common), sin cambios. Su
codigo fuente: https://www.syslinux.org/ y el paquete fuente «syslinux» de
Ubuntu (https://launchpad.net/ubuntu/+source/syslinux).
TXT
  cp /usr/share/common-licenses/GPL-2 $W/cd/GPL-2.TXT
fi
rm -f "$ISO"
xorriso -as mkisofs -quiet -R -J -V ARRANQUE_USB -A "Arranque desde USB (Hispa-DOS)" \
  -b boot/grub/i386-pc/eltorito.img -no-emul-boot -boot-load-size 4 -boot-info-table \
  -o "$ISO" $W/cd
ls -la "$ISO"
