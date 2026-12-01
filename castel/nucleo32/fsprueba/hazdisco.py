#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""hazdisco.py DISCO VOLUMEN[:CLASE] ... - (NTFS-EXFAT) un disco con tabla MBR
y una partición por cada volumen (de 1 MB en 1 MB, desde el sector 2048; la
clase, 07 si no se dice), copiado sin llenar lo que es cero (el disco queda
disperso: uno de 6 GB no ocupa 6 GB). Dice dónde empieza cada partición."""
import struct, sys
disco = sys.argv[1]
vols = []
for a in sys.argv[2:]:
    v, _, c = a.partition(':')
    vols.append((v, int(c or '07', 16)))
mbr = bytearray(512)
s = 2048
partes = []
for i, (v, c) in enumerate(vols):
    with open(v, 'rb') as f:
        f.seek(0, 2)
        n = f.tell() // 512
    partes.append((v, s, n))
    struct.pack_into('<BBBBBBBBII', mbr, 446 + i * 16, 0, 0xFE, 0xFF, 0xFF, c, 0xFE, 0xFF, 0xFF, s, n)
    s += (n + 2047) // 2048 * 2048
mbr[510:512] = b'\x55\xaa'
with open(disco, 'wb') as f:
    f.truncate(s * 512)
    f.write(mbr)
    for v, ini, n in partes:
        with open(v, 'rb') as g:
            k = 0
            while True:
                t = g.read(1 << 20)
                if not t:
                    break
                if t.count(0) != len(t):
                    f.seek(ini * 512 + k)
                    f.write(t)
                k += len(t)
        print(ini)
