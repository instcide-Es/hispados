#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""indxhostil.py - (DISCO HOSTIL, DH-2) un NTFS con una entrada del índice de
una carpeta más larga que MAX_ENT (1024, ntfsesc.cas) en una hoja casi llena:
al crear ahí un archivo, la hoja se parte y la entrada del medio sería esa.

    indxhostil.py libre IMAGEN       cuántas entradas más caben en la hoja
                                     del nombre más alto (las INDX del disco)
    indxhostil.py estropea IMAGEN    la segunda entrada de esa hoja se traga
                                     las de detrás (su largo, > 1032 y donde
                                     cae la mitad al meter una más)
    indxhostil.py hojas IMAGEN       las hojas: dónde, lo usado y sus nombres
    indxhostil.py cadena IMAGEN      (0.8.29, pega de DH-2) hasta 6 hojas de
                                     la carpeta, en cadena: cada una pasa a ser
                                     un nodo interno cuyas entradas tienen
                                     todas por hijo a la siguiente: recorrerlo
                                     sin contar los bloques son k^5 visitas

Solo mira los bloques INDX (4096, alineados a 4096) de un volumen hecho con
mkntfs -c 4096 y ntfs-3g; los nombres, los de $FILE_NAME.
"""
import struct, sys

def fix(b):
    uo, un = struct.unpack_from('<HH', b, 4)
    b = bytearray(b)
    for i in range(1, un):
        b[i * 512 - 2:i * 512] = b[uo + 2 * i:uo + 2 * i + 2]
    return b

def unfix(b):
    uo, un = struct.unpack_from('<HH', b, 4)
    b = bytearray(b)
    usn = b[uo:uo + 2]
    for i in range(1, un):
        b[uo + 2 * i:uo + 2 * i + 2] = b[i * 512 - 2:i * 512]
        b[i * 512 - 2:i * 512] = usn
    return b

def entradas(b):
    eo, usado, reservado = struct.unpack_from('<III', b, 0x18)
    o, es = 0x18 + eo, []
    while o < 0x18 + usado:
        l, kl, f = struct.unpack_from('<HHI', b, o + 8)
        if l < 16:
            break
        nombre = ''
        if not f & 2 and kl >= 66:
            n = b[o + 16 + 64]
            nombre = b[o + 16 + 66:o + 16 + 66 + n * 2].decode('utf-16le', 'replace')
        es.append((o, l, f, nombre))
        if f & 2:
            break
        o += l
    return usado, reservado, es

def hojas(d):
    for off in range(0, len(d), 4096):
        if d[off:off + 4] == b'INDX':
            b = fix(d[off:off + 4096])
            usado, reservado, es = entradas(b)
            if b[0x18 + 12] & 1 == 0 and len(es) > 1:
                yield off, b, usado, reservado, es

def la_mas_alta(d):
    # (la de la raíz lleva $MFT, $AttrDef...: esa no, es la de CARPETA)
    return max((h for h in hojas(d) if not any(x[3].startswith('$') for x in h[4])), key=lambda h: h[4][-2][3])

def main():
    que, img = sys.argv[1], sys.argv[2]
    d = bytearray(open(img, 'rb').read())
    if que == 'hojas':
        for off, b, usado, reservado, es in hojas(d):
            print('%#x %d/%d %d %s-%s' % (off, usado, reservado, len(es) - 1, es[0][3], es[-2][3]))
        return
    if que == 'cadena':
        # las hojas de CARPETA (sin las de la raíz del volumen), por su sitio
        hs = sorted((h for h in hojas(d) if not any(x[3].startswith('$') for x in h[4])), key=lambda h: h[0])[:6]
        if len(hs) < 3:
            print('cadena: solo %d hojas' % len(hs))
            sys.exit(1)
        vcns = [struct.unpack_from('<Q', h[1], 0x10)[0] for h in hs]
        ks = []
        for (off, b, usado, reservado, es), hijo in zip(hs[:-1], vcns[1:]):
            eo = struct.unpack_from('<I', b, 0x18)[0]
            o0 = 0x18 + eo
            nuevas, sitio, k = bytearray(), reservado - eo - 24, 0      # (con la del final: 16 + 8)
            for o, l, f, nombre in es[:-1]:
                if len(nuevas) + l + 8 > sitio:
                    break
                x = bytearray(b[o:o + l]) + struct.pack('<Q', hijo)
                struct.pack_into('<H', x, 8, l + 8)
                struct.pack_into('<I', x, 12, struct.unpack_from('<I', x, 12)[0] | 1)
                nuevas += x
                k += 1
            fin = bytearray(16) + struct.pack('<Q', hijo)
            struct.pack_into('<H', fin, 8, 24)
            struct.pack_into('<I', fin, 12, 3)
            cuerpo = nuevas + fin
            b[o0:o0 + len(cuerpo)] = cuerpo
            struct.pack_into('<I', b, 0x1C, eo + len(cuerpo))
            b[0x18 + 12] |= 1                                   # con hijos
            d[off:off + 4096] = unfix(b)
            ks.append(k + 1)
        open(img, 'wb').write(d)
        n = 1
        for k in ks: n *= k
        print('cadena: %d hojas en cadena (VCN %s), %s entradas con el mismo hijo: %d caminos hasta la última' % (len(hs), ' -> '.join(map(str, vcns)), '/'.join(map(str, ks)), n))
        return
    off, b, usado, reservado, es = la_mas_alta(d)
    e = es[0][1]
    if que == 'libre':
        print((reservado - usado) // e)
        return
    n = len(es) - 1                         # las de verdad (sin la del final)
    if reservado - usado >= e or any(x[1] != e for x in es[:-1]):
        print('hostil: la hoja no está casi llena o sus entradas no miden lo mismo')
        sys.exit(1)
    mitad = (n + 1) * e // 2                # con la nueva
    k = 1
    while not (k * e > 1032 and e + k * e > mitad):
        k += 1
    if 1 + k > n - 1:
        print('hostil: no hay entradas para tragarse')
        sys.exit(1)
    o = es[1][0]
    struct.pack_into('<H', b, o + 8, k * e)
    d[off:off + 4096] = unfix(b)
    open(img, 'wb').write(d)
    print('hostil: %s (hoja %#x) mide %#x: se traga %d' % (es[1][3], off, k * e, k - 1))

main()
