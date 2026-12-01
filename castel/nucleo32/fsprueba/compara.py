#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""compara.py ESPERADO SALIDA - (NTFS-EXFAT) compara el árbol que da fsprueba
(en la página 437, o en UTF-8 lo de probar.sh) con el esperado («A ruta|tamaño|CRC», en UTF-8: el de
exfat.py mira --arbol o el de hazntfs.py). Dice lo que falta, lo que sobra y
lo que no cuadra; sale con 0 si todo cuadra."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools'))
import hispa437     # (VFAT) la 437 de Hispa: Á es B6h (nombres.cas)

def a437(t):
    out = []
    for ch in t:
        if ch in hispa437.DE_LETRA:
            out.append(bytes([hispa437.DE_LETRA[ch]]).decode('cp437'))
            continue
        try:
            out.append(ch.encode('cp437').decode('cp437'))
        except UnicodeEncodeError:
            lo = ch.lower()
            try:
                out.append(lo.encode('cp437').decode('cp437') if len(lo) == 1 else '_')
            except UnicodeEncodeError:
                out.append('_')
    return ''.join(out)

esp = {}
for l in open(sys.argv[1], encoding='utf-8'):
    l = l.rstrip('\n')
    if l.startswith('A '):
        r, tam, crc = l[2:].rsplit('|', 2)
        esp[a437(r).upper()] = (int(tam), crc.upper())
sal = {}
errores = 0
for l in open(sys.argv[2], 'rb'):
    try:
        l = l.decode('utf-8')           # (lo de probar.sh, ya en UTF-8)
    except UnicodeDecodeError:
        l = l.decode('cp437')           # (lo de corre32, en la 437)
    l = l.rstrip('\n')
    if l.startswith('A '):
        c = l[2:].split('|')
        if ':' in c[1]:
            hi, lo = c[1].split(':')                # (el de fsprueba)
            sal[c[0].upper()] = (int(hi) << 32 | int(lo), c[3].upper(), int(c[4]))
        else:
            sal[c[0].upper()] = (int(c[1]), c[2].upper(), 0)        # (el de FSMIRA)
    elif l.startswith('ERROR'):
        print(l)
        errores += 1
for r in sorted(esp):
    if r not in sal:
        print('falta:', r)
        errores += 1
    elif sal[r][0] != esp[r][0] or sal[r][1] != esp[r][1]:
        print('no cuadra:', r, esp[r], sal[r])
        errores += 1
for r in sorted(sal):
    if r not in esp:
        print('sobra:', r)
        errores += 1
print('%d archivos, %d mal' % (len(esp), errores))
sys.exit(1 if errores else 0)
