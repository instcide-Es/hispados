#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/biosboot.py - Hispa-64 [h64-real]: que la memoria USB (el disco de
# imagen.sh, con BIOS=1) arranque también por la BIOS, sin montar nada y sin
# grub-install (no hace falta ser root):
#   - core.img de GRUB i386-pc (grub-mkimage) con un early.cfg que busca la
#     partición EFI de ESTA memoria por su marca (/boot/H64U<ID>.ID) y lee
#     su /boot/grub/grub.cfg (el mismo de UEFI);
#   - core.img, en la partición 4 (la de arranque de BIOS, ef02: sectores 34
#     a 2047), con la lista de sus sectores en su primer sector (diskboot);
#   - boot.img en la MBR protectora (los 440 primeros octetos: la tabla de
#     la MBR y su firma se quedan), apuntando al core.img; el salto que
#     comprueba la unidad, con NOP (como grub-bios-setup en un disco duro).
# Lo mismo que hace INSTALAR (programas/instalar/instalar.c) al instalar.
# Uso: biosboot.py IMAGEN ID
import os
import subprocess
import sys
import tempfile

PRIMERO = 34
ULTIMO = 2047
MODS = ("biosdisk part_gpt part_msdos fat normal configfile search search_fs_file echo test sleep "
        "serial terminal halt reboot multiboot2 vbe video_fb gfxterm font cpuid ls xzio").split()


def main():
    img, bid = sys.argv[1], sys.argv[2]
    with tempfile.TemporaryDirectory() as t:
        early = os.path.join(t, "early.cfg")
        with open(early, "w") as f:
            f.write("search --no-floppy --file --set=root /boot/H64U%s.ID\nset prefix=($root)/boot/grub\n" % bid)
        core_f = os.path.join(t, "core.img")
        subprocess.run(["grub-mkimage", "-O", "i386-pc", "-o", core_f, "-c", early, "-p", "/boot/grub"] + MODS, check=True)
        core = bytearray(open(core_f, "rb").read())
    boot = bytearray(open("/usr/lib/grub/i386-pc/boot.img", "rb").read())
    assert len(boot) == 512
    n = (len(core) + 511) // 512
    if n > ULTIMO - PRIMERO + 1:
        sys.exit("biosboot.py: core.img no cabe (%d sectores)" % n)
    core += bytes(n * 512 - len(core))
    # boot.img: dónde está core.img (su primer sector) y sin la comprobación de la unidad
    boot[0x5C:0x64] = PRIMERO.to_bytes(8, "little")
    boot[0x66] = 0x90
    boot[0x67] = 0x90
    # el primer sector de core.img (diskboot.img): el resto, desde el siguiente, a 0x820:0
    core[512 - 12:512 - 4] = (PRIMERO + 1).to_bytes(8, "little")
    core[512 - 4:512 - 2] = (n - 1).to_bytes(2, "little")
    core[512 - 2:512] = (0x0820).to_bytes(2, "little")
    with open(img, "r+b") as f:
        mbr = bytearray(f.read(512))
        assert mbr[510:512] == b"\x55\xAA" and mbr[450] == 0xEE, "no es una MBR protectora de GPT"
        mbr[0:440] = boot[0:440]
        f.seek(0)
        f.write(mbr)
        f.seek(PRIMERO * 512)
        f.write(core)
    print("biosboot.py: boot.img en la MBR, core.img (%d sectores) desde el %d" % (n, PRIMERO))


if __name__ == "__main__":
    main()
