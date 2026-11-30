#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""hazvhd.py IMAGEN SALIDA.vhd - (NTFS-ESCRITURA) una imagen de disco (con su
tabla de particiones), como disco virtual VHD «fijo» (la imagen tal cual y, al
final, el pie de 512 octetos del formato VHD, que Windows monta sin más: el
Administrador de discos > Acción > Conectar VHD, o Mount-DiskImage). Para que
chkdsk de Windows (sin /f: solo mirar) juzgue lo que escribe Hispa-Pentium."""
import shutil, struct, sys, time, uuid

ent, sal = sys.argv[1], sys.argv[2]
shutil.copyfile(ent, sal)
with open(sal, 'r+b') as f:
    f.seek(0, 2)
    tam = f.tell()
    if tam % 512:
        f.write(bytes(512 - tam % 512))
        tam += 512 - tam % 512
    # la geometría (CHS) que pide el formato, de los sectores
    sec = tam // 512
    if sec > 65535 * 16 * 255:
        sec = 65535 * 16 * 255
    if sec >= 65535 * 16 * 63:
        spt, heads = 255, 16
        cth = sec // spt
    else:
        spt = 17
        cth = sec // spt
        heads = max((cth + 1023) // 1024, 4)
        if cth >= heads * 1024 or heads > 16:
            spt, heads = 31, 16
            cth = sec // spt
        if cth >= heads * 1024:
            spt, heads = 63, 16
            cth = sec // spt
    cil = cth // heads
    pie = bytearray(512)
    pie[0:8] = b'conectix'
    struct.pack_into('>II', pie, 8, 2, 0x00010000)
    struct.pack_into('>Q', pie, 16, 0xFFFFFFFFFFFFFFFF)
    struct.pack_into('>I', pie, 24, int(time.time()) - 946684800)
    pie[28:32] = b'hisp'
    struct.pack_into('>I', pie, 32, 0x00010000)
    pie[36:40] = b'Wi2k'
    struct.pack_into('>QQ', pie, 40, tam, tam)
    struct.pack_into('>HBB', pie, 56, cil, heads, spt)
    struct.pack_into('>I', pie, 60, 2)          # fijo
    pie[68:84] = uuid.uuid4().bytes
    suma = (~sum(pie)) & 0xFFFFFFFF
    struct.pack_into('>I', pie, 64, suma)
    f.write(pie)
print('%s: %d octetos de disco, más el pie VHD' % (sal, tam))
