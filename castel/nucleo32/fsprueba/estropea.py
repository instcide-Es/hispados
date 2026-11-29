#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""estropea.py IMAGEN SALIDA SEMILLA N [--zonas A-B,C-D] - (NTFS-EXFAT) una
copia de la imagen con N octetos cambiados al azar (en los sectores de esas
zonas: donde están el arranque, la FAT, la MFT, las carpetas...), para ver
que exfat.cas y ntfs.cas no se cuelgan ni se salen con un disco hecho para
romper."""
import random, shutil, sys
img, sal, semilla, n = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
zonas = [(0, 64)]
if '--zonas' in sys.argv:
    zonas = [tuple(int(x) for x in z.split('-')) for z in sys.argv[sys.argv.index('--zonas') + 1].split(',')]
random.seed(semilla)
if img != sal:
    shutil.copyfile(img, sal)
with open(sal, 'r+b') as f:
    for _ in range(n):
        a, b = random.choice(zonas)
        o = random.randrange(a * 512, b * 512)
        f.seek(o)
        x = random.choice([0, 0xFF, random.randrange(256), 0x80, 0x7F, 1])
        f.write(bytes([x]))
