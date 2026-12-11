#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""tests/juegos/haz_ttf.py SALIDA.TTF: (INSTALA) una «letra» TrueType de
mentira para INSVEN (AddFontResourceW y EnumFontsW): la cabecera de un
sfnt (0x00010000) con una sola tabla, «name», con la familia (el nombre 1)
«Letra de Prueba» en Windows (3, 1, 0x409: UTF-16BE) y en Mac Roman (1, 0,
0). Sin glifos: WIN32 solo lee su nombre."""
import struct, sys
fam = 'Letra de Prueba'
w = fam.encode('utf-16-be')
m = fam.encode('latin-1')
textos = w + m
regs = [(1, 0, 0, 1, len(m), len(w)), (3, 1, 0x409, 1, len(w), 0)]
name = struct.pack('>HHH', 0, len(regs), 6 + 12 * len(regs))
name += b''.join(struct.pack('>HHHHHH', *r) for r in regs) + textos
cab = struct.pack('>IHHHH', 0x00010000, 1, 16, 0, 0)
off = len(cab) + 16
tabla = struct.pack('>4sIII', b'name', 0, off, len(name))
open(sys.argv[1], 'wb').write(cab + tabla + name)
