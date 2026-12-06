#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/grubmods.py - Hispa-64 (docs/64/HISPA-64.md, sección 70): la
# carpeta de módulos de GRUB x86_64-efi con la que imagen.sh, hazins.sh y
# firma.sh hacen el GRUB de UEFI (grub-mkimage -d), con relocator.mod
# arreglado.
#
# El GRUB 2.14 de Ubuntu (parches «nx») carga cada sección de un módulo en
# páginas aparte y, si el firmware tiene EFI_MEMORY_ATTRIBUTE_PROTOCOL (el
# OVMF «secboot», con o sin Secure Boot, y los portátiles de hoy), deja el
# código (.text) de solo leer y ejecutar. Pero relocator.mod guarda en su
# .text las variables del trampolín con el que «boot» salta al núcleo de
# multiboot/multiboot2 (grub_relocator64_rax y compañía, de relocator64.S:
# las rellena antes de copiar el trampolín): al escribirlas, «X64 Exception
# Type 0E (#PF)», una escritura en una página presente de solo leer, antes de
# que el núcleo haya ejecutado nada. Con GRUB 2.12 no pasa (no pone permisos).
#
# El arreglo: en una copia de relocator.mod, la sección de esas variables se
# marca además de escritura (SHF_WRITE); GRUB 2.14 la deja entonces de leer,
# escribir y ejecutar, como estaba toda la memoria de GRUB 2.12. Nada más
# cambia (ni un octeto de código): GRUB 2.12 no mira esa marca.
#
#   grubmods.py CARPETA [ORIGEN]    hace CARPETA: enlaces a lo de ORIGEN
#                                   (/usr/lib/grub/x86_64-efi) y la copia
#                                   arreglada de relocator.mod; dice lo hecho
#   grubmods.py --mira MODULO       dice si a ese relocator.mod le hace falta
#                                   el arreglo (código 1), si no (0)
# Código 2: no hay ORIGEN o no se entiende el módulo (quien llama sigue sin
# «-d», con los módulos del sistema).
import os
import shutil
import struct
import sys

ORIGEN = "/usr/lib/grub/x86_64-efi"
SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR = 1, 2, 4


def secciones_por_arreglar(d):
    """Los índices de las secciones de código sin escritura que tienen dentro
    una variable (un símbolo OBJECT) grub_relocator*: en las que GRUB escribe."""
    if d[:6] != b"\x7fELF\x02\x01":
        raise ValueError("no es un ELF de 64 bits")
    shoff = struct.unpack_from("<Q", d, 0x28)[0]
    shentsize, shnum = struct.unpack_from("<HH", d, 0x3A)

    def sec(i):
        return struct.unpack_from("<IIQQQQIIQQ", d, shoff + i * shentsize)

    res = set()
    for i in range(shnum):
        s = sec(i)
        if s[1] != 2:      # SHT_SYMTAB
            continue
        stro = sec(s[6])[4]
        for o in range(s[4], s[4] + s[5], 24):
            nombre, info, _, shndx = struct.unpack_from("<IBBH", d, o)
            if (info & 15) != 1 or not 0 < shndx < shnum:      # STT_OBJECT
                continue
            fin = d.index(b"\0", stro + nombre)
            if not bytes(d[stro + nombre:fin]).startswith(b"grub_relocator"):
                continue
            fl = sec(shndx)[2]
            if (fl & SHF_EXECINSTR) and not (fl & SHF_WRITE):
                res.add(shndx)
    return sorted(res), shoff, shentsize


def arregla(d):
    """Marca de escritura esas secciones; devuelve cuántas."""
    idx, shoff, shentsize = secciones_por_arreglar(d)
    for i in idx:
        o = shoff + i * shentsize + 8
        struct.pack_into("<Q", d, o, struct.unpack_from("<Q", d, o)[0] | SHF_WRITE)
    return len(idx)


def main(a):
    if len(a) == 2 and a[0] == "--mira":
        try:
            n = len(secciones_por_arreglar(open(a[1], "rb").read())[0])
        except (OSError, ValueError, struct.error) as e:
            print("grubmods.py: %s: %s" % (a[1], e), file=sys.stderr)
            return 2
        print("%s: %s" % (a[1], "le hace falta el arreglo (las variables del trampolín, en el código de solo leer)" if n
                          else "bien (las variables del trampolín, en una sección de escritura)"))
        return 1 if n else 0
    if not 1 <= len(a) <= 2 or a[0].startswith("-"):
        print("uso: grubmods.py CARPETA [ORIGEN] | grubmods.py --mira MODULO", file=sys.stderr)
        return 2
    dest, origen = a[0], (a[1] if len(a) == 2 else ORIGEN)
    rel = os.path.join(origen, "relocator.mod")
    if not os.path.isfile(rel) or not os.path.isfile(os.path.join(origen, "kernel.img")):
        print("grubmods.py: en %s no están los módulos de GRUB x86_64-efi" % origen, file=sys.stderr)
        return 2
    try:
        d = bytearray(open(rel, "rb").read())
        n = arregla(d)
    except (ValueError, struct.error, IndexError) as e:
        print("grubmods.py: %s: %s" % (rel, e), file=sys.stderr)
        return 2
    shutil.rmtree(dest, ignore_errors=True)
    os.makedirs(dest)
    origen = os.path.abspath(origen)
    for f in os.listdir(origen):
        if f != "relocator.mod":
            os.symlink(os.path.join(origen, f), os.path.join(dest, f))
    with open(os.path.join(dest, "relocator.mod"), "wb") as f:
        f.write(d)
    print("grubmods.py: %s, con relocator.mod %s" % (dest, "arreglado (su código, también de escritura)" if n else "como está (no le hace falta)"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
