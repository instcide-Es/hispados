#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# ppm2png.py ENTRADA.ppm SALIDA.png - las capturas del anfitrión (P6) a PNG,
# sin bibliotecas de fuera (zlib y struct).
import sys, zlib, struct
d = open(sys.argv[1], 'rb').read()
p = d.split(b'\n', 3)
an, al = map(int, p[1].split())
px = p[3]
filas = b''.join(b'\x00' + px[y * an * 3:(y + 1) * an * 3] for y in range(al))
def trozo(t, x):
    return struct.pack('>I', len(x)) + t + x + struct.pack('>I', zlib.crc32(t + x) & 0xffffffff)
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + trozo(b'IHDR', struct.pack('>IIBBBBB', an, al, 8, 2, 0, 0, 0)) + trozo(b'IDAT', zlib.compress(filas, 9)) + trozo(b'IEND', b''))
