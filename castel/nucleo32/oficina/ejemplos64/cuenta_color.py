#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# cuenta_color.py IMAGEN.png RRGGBB [MARGEN]: cuántos puntos de la imagen (un
# PNG de 8 bits RGB o RGBA, como los de pdftoppm) son de ese color (con
# MARGEN de diferencia en cada componente, 40 de ordinario). Sin nada más
# que zlib (para pruebas_cuentas64.sh).
import struct
import sys
import zlib

b = open(sys.argv[1], 'rb').read()
col = int(sys.argv[2], 16)
mar = int(sys.argv[3]) if len(sys.argv) > 3 else 40
cr, cg, cb = col >> 16, (col >> 8) & 255, col & 255
i = 8
w = h = 0
bpp = 3
dat = b''
while i < len(b):
    n, t = struct.unpack('>I4s', b[i:i + 8])
    c = b[i + 8:i + 8 + n]
    i += 12 + n
    if t == b'IHDR':
        w, h, bd, ct = struct.unpack('>IIBB', c[:10])
        bpp = 4 if ct == 6 else 3
    if t == b'IDAT':
        dat += c
r = zlib.decompress(dat)
st = w * bpp
prev = bytearray(st)
k = 0
cuenta = 0
for y in range(h):
    f = r[k]
    k += 1
    row = bytearray(r[k:k + st])
    k += st
    for x in range(st):
        a = row[x - bpp] if x >= bpp else 0
        up = prev[x]
        c2 = prev[x - bpp] if x >= bpp else 0
        if f == 1:
            row[x] = (row[x] + a) & 255
        elif f == 2:
            row[x] = (row[x] + up) & 255
        elif f == 3:
            row[x] = (row[x] + (a + up) // 2) & 255
        elif f == 4:
            p_ = a + up - c2
            pa, pb, pc = abs(p_ - a), abs(p_ - up), abs(p_ - c2)
            row[x] = (row[x] + (a if pa <= pb and pa <= pc else up if pb <= pc else c2)) & 255
    for x in range(0, st, bpp):
        if abs(row[x] - cr) <= mar and abs(row[x + 1] - cg) <= mar and abs(row[x + 2] - cb) <= mar:
            cuenta += 1
    prev = row
print(cuenta)
