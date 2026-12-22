#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo32/grubmods.py - Hispa-Pentium (docs/PENTIUM.md, «El GRUB 2.14 y el
# firmware que protege la memoria»): la carpeta de módulos de GRUB EFI
# (x86_64-efi o i386-efi) con la que uefi.sh hace el GRUB de UEFI
# (grub-mkimage -d), con relocator.mod arreglado.
#
# El GRUB 2.14 de Ubuntu (parches «nx») carga cada sección de un módulo en
# páginas aparte y, si el firmware tiene EFI_MEMORY_ATTRIBUTE_PROTOCOL (el
# edk2 de hoy: el coreboot de MrChromebox del Dell Chromebook 11, el OVMF
# «secboot» con o sin Secure Boot, los portátiles nuevos), deja el código
# (.text) de solo leer y ejecutar. Pero relocator.mod guarda en su .text las
# variables del trampolín con el que «boot» salta al núcleo de multiboot y
# multiboot2 (grub_relocator32_eax, grub_relocator_backward_dest y compañía:
# las rellena antes de copiar el trampolín): al escribirlas, «X64 Exception
# Type 0E (#PF)», una escritura en una página presente de solo leer, antes de
# que el núcleo haya ejecutado nada: la pantalla en negro con el cursor
# quieto (22/12/2026, la memoria de PAE del Chromebook, hecha con GRUB 2.14;
# la misma con GRUB 2.12 arrancaba). Con GRUB 2.12 no pasa (no pone permisos).
#
# El arreglo: en una copia de relocator.mod, la sección de esas variables se
# marca además de escritura (SHF_WRITE); GRUB 2.14 la deja entonces de leer,
# escribir y ejecutar, como estaba toda la memoria de GRUB 2.12. Nada más
# cambia (ni un octeto de código): GRUB 2.12 no mira esa marca. (Es lo mismo
# que hace Hispa-64 con su nucleo64/grubmods.py; aquí, además, con los
# módulos de 32 bits de i386-efi.)
#
#   grubmods.py CARPETA [ORIGEN]    hace CARPETA: enlaces a lo de ORIGEN
#                                   (/usr/lib/grub/x86_64-efi) y la copia
#                                   arreglada de relocator.mod; dice lo hecho
#   grubmods.py --mira MODULO       dice si a ese relocator.mod le hace falta
#                                   el arreglo (código 1), si no (0)
# Código 2: no hay ORIGEN o no se entiende el módulo.
import os
import shutil
import struct
import sys

ORIGEN = "/usr/lib/grub/x86_64-efi"
SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR = 1, 2, 4


def secciones_por_arreglar(d):
    """Los índices de las secciones de código sin escritura que tienen dentro
    una variable (un símbolo OBJECT) grub_relocator*: en las que GRUB escribe.
    Con ellos, dónde está la tabla de secciones, lo que mide cada una y si el
    ELF es de 64 bits."""
    if d[:4] != b"\x7fELF" or d[4] not in (1, 2) or d[5] != 1:
        raise ValueError("no es un ELF de 32 o de 64 bits")
    de64 = d[4] == 2
    if de64:
        shoff = struct.unpack_from("<Q", d, 0x28)[0]
        shentsize, shnum = struct.unpack_from("<HH", d, 0x3A)
    else:
        shoff = struct.unpack_from("<I", d, 0x20)[0]
        shentsize, shnum = struct.unpack_from("<HH", d, 0x2E)

    def sec(i):
        # (nombre, tipo, banderas, dirección, desplazamiento, tamaño, enlace, info, alineación, tamaño de entrada)
        return struct.unpack_from("<IIQQQQIIQQ" if de64 else "<IIIIIIIIII", d, shoff + i * shentsize)

    res = set()
    for i in range(shnum):
        s = sec(i)
        if s[1] != 2:      # SHT_SYMTAB
            continue
        stro = sec(s[6])[4]
        paso = 24 if de64 else 16
        for o in range(s[4], s[4] + s[5], paso):
            if de64:
                nombre, info, _, shndx = struct.unpack_from("<IBBH", d, o)
            else:
                nombre, _, _, info, _, shndx = struct.unpack_from("<IIIBBH", d, o)
            if (info & 15) != 1 or not 0 < shndx < shnum:      # STT_OBJECT
                continue
            fin = d.index(b"\0", stro + nombre)
            if not bytes(d[stro + nombre:fin]).startswith(b"grub_relocator"):
                continue
            fl = sec(shndx)[2]
            if (fl & SHF_EXECINSTR) and not (fl & SHF_WRITE):
                res.add(shndx)
    return sorted(res), shoff, shentsize, de64


def arregla(d):
    """Marca de escritura esas secciones; devuelve cuántas."""
    idx, shoff, shentsize, de64 = secciones_por_arreglar(d)
    forma = "<Q" if de64 else "<I"
    for i in idx:
        o = shoff + i * shentsize + 8
        struct.pack_into(forma, d, o, struct.unpack_from(forma, d, o)[0] | SHF_WRITE)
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
        print("grubmods.py: en %s no están los módulos de GRUB EFI" % origen, file=sys.stderr)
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
