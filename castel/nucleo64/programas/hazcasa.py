#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/hazcasa.py - Hispa-64, etapa 11 a (docs/64/HISPA-64.md,
# sección 27): pone la marca de la casa (Casa64) en el sector 32 de una
# partición FAT32 ya hecha (mkfs.fat -F 32 -R 32832: el diario, los sectores
# 64 a 32831, dentro de los reservados).
#   hazcasa.py PARTICIÓN [INI [SECTORES]]       (la imagen de la partición sola)
#   hazcasa.py --mira PARTICIÓN                 dice el estado de la marca
#   hazcasa.py --estropea PARTICIÓN             (pruebas) la deja como un corte sin diario
#   hazcasa.py --formatea PARTICIÓN SECTORES [HASTA_MB [INICIO [ETIQUETA]]]
#       [etapa 12] hace el FAT32 de la casa (cúmulos de 4 KB, 32.832 sectores
#       reservados: el diario) con las FAT del tamaño de HASTA_MB (32 GB, si
#       no se dice; como poco, las de la partición): así la casa puede crecer
#       hasta llenar la memoria USB en la que se copie la imagen (Casa64.crece:
#       solo cambia el número de sectores). INICIO, el primer sector de la
#       partición en el disco (los «ocultos»). Y la marca, como sin --formatea
import struct
import sys
import zlib


def marca(ini, n):
    b = bytearray(512)
    b[0:16] = b'HISPA64 CASA' + bytes(4)
    struct.pack_into('<IIII', b, 16, 1, ini, n, 0)
    struct.pack_into('<I', b, 508, zlib.crc32(bytes(b[:508])) & 0xFFFFFFFF)
    return bytes(b)


def estropea(p):
    # (pruebas) lo que deja un corte sin diario: 3 cúmulos perdidos (ocupados
    # y de nadie), el primer archivo de la raíz 3 cúmulos más largo que su
    # cadena, y la marca «en uso» (no se cerró bien)
    with open(p, 'r+b') as f:
        bs = f.read(512)
        bps, spc, res, nf = struct.unpack_from('<HBHB', bs, 11)
        fsz = struct.unpack_from('<I', bs, 36)[0]
        raiz = struct.unpack_from('<I', bs, 44)[0]
        fat = res * bps
        datos = (res + nf * fsz) * bps
        oc = bps * spc
        f.seek(fat)
        t = bytearray(f.read(fsz * bps))
        total = struct.unpack_from('<I', bs, 32)[0]
        n = min(len(t) // 4, (total - datos // bps) // spc + 2)
        perdidos = []
        c = n - 1
        while len(perdidos) < 3 and c > 2:
            if struct.unpack_from('<I', t, c * 4)[0] & 0x0FFFFFFF == 0:
                perdidos.append(c)
            c -= 1
        for c in perdidos:
            for k in range(nf):
                f.seek(fat + k * fsz * bps + c * 4)
                f.write(struct.pack('<I', 0x0FFFFFFF))
        f.seek(datos + (raiz - 2) * oc)
        d = f.read(oc)
        hecho = None
        for i in range(0, oc, 32):
            e = d[i:i + 32]
            if e[0] == 0:
                break
            if e[0] == 0xE5 or e[11] & 0x3F == 0x0F or e[11] & 0x18:
                continue
            tam = struct.unpack_from('<I', e, 28)[0]
            f.seek(datos + (raiz - 2) * oc + i + 28)
            f.write(struct.pack('<I', tam + 3 * oc))
            hecho = e[:11].decode('latin-1').strip()
            break
        f.seek(32 * 512)
        m = bytearray(f.read(512))
        struct.pack_into('<I', m, 28, 1)
        struct.pack_into('<I', m, 508, zlib.crc32(bytes(m[:508])) & 0xFFFFFFFF)
        f.seek(32 * 512)
        f.write(m)
    print('estropeado: %d cúmulos perdidos, %s 3 cúmulos más largo; la marca, en uso' % (len(perdidos), hecho))
    return 0


def formatea(p, sectores, hasta_mb=32768, inicio=0, etiqueta='CASA'):
    spc, res, nf = 8, 32832, 2
    cum = lambda fsz: (sectores - res - nf * fsz) // spc
    # las FAT: para HASTA_MB, y como poco para los cúmulos de la partición
    fsz = ((hasta_mb * 1048576 // (spc * 512)) + 2) * 4
    fsz = (fsz + 511) // 512
    while fsz * 128 < cum(fsz) + 2:
        fsz += 1
    n = cum(fsz)
    if n < 65525:
        print('hazcasa.py: la casa es pequeña para FAT32 (%d cúmulos)' % n, file=sys.stderr)
        return 1
    import os
    import random
    b = bytearray(512)
    b[0:3] = b'\xeb\x58\x90'
    b[3:11] = b'HISPA64 '
    struct.pack_into('<HBHBHHBHHHII', b, 11, 512, spc, res, nf, 0, 0, 0xF8, 0, 32, 64, inicio, sectores)
    struct.pack_into('<IHHIHH', b, 36, fsz, 0, 0, 2, 1, 6)
    b[64] = 0x80
    b[66] = 0x29
    struct.pack_into('<I', b, 67, random.getrandbits(32))
    b[71:82] = etiqueta.encode('ascii')[:11].ljust(11)
    b[82:90] = b'FAT32   '
    b[510:512] = b'\x55\xaa'
    fi = bytearray(512)
    struct.pack_into('<I', fi, 0, 0x41615252)
    struct.pack_into('<III', fi, 484, 0x61417272, n - 1, 3)
    struct.pack_into('<I', fi, 508, 0xAA550000)
    with open(p, 'wb') as f:
        f.truncate(sectores * 512)
        for base in (0, 6):
            f.seek(base * 512)
            f.write(b)
            f.write(fi)
            f.write(bytes(510) + b'\x55\xaa')
        for k in range(nf):
            f.seek((res + k * fsz) * 512)
            f.write(struct.pack('<III', 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF))
        # la raíz (el cúmulo 2) con la etiqueta
        f.seek((res + nf * fsz) * 512)
        e = bytearray(32)
        e[0:11] = etiqueta.encode('ascii')[:11].ljust(11)
        e[11] = 0x08
        f.write(e + bytes(spc * 512 - 32))
    f = None
    with open(p, 'r+b') as f:
        f.seek(32 * 512)
        f.write(marca(64, 32768))
        f.seek(64 * 512)
        f.write(bytes(16 * 4096))
    return 0


def main():
    if sys.argv[1] == '--formatea':
        a = sys.argv[2:]
        return formatea(a[0], int(a[1]), int(a[2]) if len(a) > 2 else 32768, int(a[3]) if len(a) > 3 else 0,
                        a[4] if len(a) > 4 else 'CASA')
    if sys.argv[1] == '--mira':
        with open(sys.argv[2], 'rb') as f:
            f.seek(32 * 512)
            b = f.read(512)
        if b[:12] != b'HISPA64 CASA' or zlib.crc32(b[:508]) & 0xFFFFFFFF != struct.unpack_from('<I', b, 508)[0]:
            print('sin la marca de la casa')
            return 1
        v, ini, n, estado = struct.unpack_from('<IIII', b, 16)
        veces, cortes = struct.unpack_from('<QQ', b, 40)
        print('casa: versión %d, el diario en %d (+%d sectores), %s, montada %d veces, %d sin cerrar'
              % (v, ini, n, 'cerrada bien' if estado == 0 else 'EN USO (no se cerró)', veces, cortes))
        return 0
    if sys.argv[1] == '--estropea':
        return estropea(sys.argv[2])
    p = sys.argv[1]
    ini = int(sys.argv[2]) if len(sys.argv) > 2 else 64
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 32768
    with open(p, 'r+b') as f:
        bs = f.read(512)
        res = struct.unpack_from('<H', bs, 14)[0]
        if bs[82:90] != b'FAT32   ' or ini + n > res:
            print('hazcasa.py: no es FAT32 o el diario no cabe en los %d sectores reservados' % res, file=sys.stderr)
            return 1
        f.seek(32 * 512)
        f.write(marca(ini, n))
        # (el diario, a cero: sin transacción)
        f.seek(ini * 512)
        f.write(bytes(16 * 4096))
    return 0


sys.exit(main())
