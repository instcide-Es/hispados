#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""tests/juegos/repack/haz_arc.py BUENO.ARC MALO.ARC: los «archivos» de la
UNARC.DLL de mentira (unarcp.c): el nombre del de dentro en la primera línea,
su suma (la de suma_prueba, con _lrotr) en hexadecimal en la segunda y su
contenido detrás. MALO.ARC, con la suma cambiada (para «failed CRC check»)."""
import sys

def suma(d):
    s = 0x12345678
    for c in d:
        s = ((s >> 3) | (s << 29)) & 0xFFFFFFFF
        s ^= c
    return s

dentro = ''.join('Línea %02d de la prueba de los instaladores repack.\r\n' % k for k in range(1, 41)).encode('cp1252')
for nombre, cambio in ((sys.argv[1], 0), (sys.argv[2], 1)):
    with open(nombre, 'wb') as f:
        f.write(b'REPACK.TXT\r\n%08x\r\n' % (suma(dentro) ^ cambio) + dentro)
