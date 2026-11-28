#!/usr/bin/env python3
# Hispa-DOS - un CD de música de prueba: tres pistas de tonos generados (nada
# con derechos), en crudo (2352 octetos por sector: PCM de 16 bits, estéreo,
# 44.100 Hz, «little endian», como un CD-DA) con su hoja .CUE.
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
#
# Cada pista lleva un tono distinto en cada canal (el izquierdo y el derecho)
# para ver que no se cambian: la 1, 440 Hz | 660 Hz; la 2, 523 | 784; la 3,
# 880 | 1320. Y en el primer sector de cada pista, una marca (los primeros 16
# octetos: «HISPACD PISTA nn»): así la prueba sabe qué sector ha llegado.
#
# Uso: haz_cd.py SALIDA.BIN [segundos1 segundos2 segundos3]
#   escribe SALIDA.BIN, SALIDA.CUE (FILE "SALIDA.BIN" BINARY) y
#   SALIDA.TOC (una línea por pista: número lba sectores hz_izq hz_der)
import math
import os
import struct
import sys

SECTOR = 2352
TRAMAS = SECTOR // 4          # 588 tramas estéreo por sector
TONOS = [(440, 660), (523, 784), (880, 1320)]


def pista(n, segundos, fi, fd):
    sectores = segundos * 75
    out = bytearray()
    amp = 12000
    for t in range(sectores * TRAMAS):
        i = int(amp * math.sin(2 * math.pi * fi * t / 44100))
        d = int(amp * math.sin(2 * math.pi * fd * t / 44100))
        out += struct.pack('<hh', i, d)
    marca = ('HISPACD PISTA %02d' % n).encode()
    out[0:len(marca)] = marca
    return bytes(out)


def main():
    if len(sys.argv) < 2:
        sys.exit('uso: haz_cd.py SALIDA.BIN [s1 s2 s3]')
    sal = sys.argv[1]
    segs = [int(x) for x in sys.argv[2:5]] or [8, 6, 5]
    base = os.path.splitext(sal)[0]
    nombre = os.path.basename(sal)
    lba = 0
    toc = []
    with open(sal, 'wb') as f:
        for k, s in enumerate(segs):
            fi, fd = TONOS[k % len(TONOS)]
            datos = pista(k + 1, s, fi, fd)
            f.write(datos)
            toc.append((k + 1, lba, len(datos) // SECTOR, fi, fd))
            lba += len(datos) // SECTOR
    with open(base + '.CUE', 'w', newline='\r\n') as f:
        f.write('FILE "%s" BINARY\n' % nombre)
        for n, l, _, _, _ in toc:
            m, r = divmod(l, 75 * 60)
            s, fr = divmod(r, 75)
            f.write('  TRACK %02d AUDIO\n' % n)
            f.write('    INDEX 01 %02d:%02d:%02d\n' % (m, s, fr))
    with open(base + '.TOC', 'w') as f:
        for t in toc:
            f.write('%d %d %d %d %d\n' % t)


if __name__ == '__main__':
    main()
