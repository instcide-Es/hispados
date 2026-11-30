#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""azarntfs.py SEMILLA N CARPETA - (NTFS-ESCRITURA) N órdenes al azar para
fsprueba (crear, añadir, cortar, alargar con hueco, borrar, cambiar de nombre,
carpetas: en nombres con ñ y acentos, en carpetas que se hacen y se borran),
y lo que tiene que quedar. En CARPETA deja az*.bin (lo que se copia adentro),
azar.ord (las órdenes, en UTF-8) y azar.esp («A ruta|tamaño|CRC», como
ntfsmira.py --arbol)."""
import os, random, sys, zlib

random.seed(int(sys.argv[1]))
N, X = int(sys.argv[2]), sys.argv[3]
fuentes = {}
for t in (0, 1, 100, 5000, 70000, 300000):
    n = 'az%d.bin' % t
    d = bytes(random.getrandbits(8) for _ in range(t))
    open(os.path.join(X, n), 'wb').write(d)
    fuentes[n] = d
dirs = {'\\'}
arch = {}
nombres = ['a.txt', 'Bé ñ.bin', 'largo nombre con espacios y acentos ó.dat', 'X', 'datos', 'NOMBRE.TXT', 'zz.zz']
ords = []
for _ in range(N):
    op = random.choice(['pon', 'pon', 'añade', 'corta', 'hueco', 'borra', 'ren', 'md', 'rd', 'pon'])
    d = random.choice(sorted(dirs))
    p = d.rstrip('\\') + '\\' + random.choice(nombres)
    if op in ('pon', 'añade'):
        if p in dirs:
            continue
        f = random.choice(sorted(fuentes))
        arch[p] = fuentes[f] if op == 'pon' or p not in arch else arch[p] + fuentes[f]
        ords.append('%s:%s=%s' % (op, p, f))
    elif op == 'corta' and arch:
        p = random.choice(sorted(arch))
        n = random.choice([0, 1, 10, 4096, 5000, 100000, 400000])
        a = arch[p]
        arch[p] = a[:n] if n <= len(a) else a + bytes(n - len(a))
        ords.append('corta:%s=%d' % (p, n))
    elif op == 'hueco' and arch:
        p = random.choice(sorted(arch))
        n = random.choice([0, 7, 5000, 70001, 500000])
        a = bytearray(arch[p])
        if n >= len(a):
            a += bytes(n + 1 - len(a))
        a[n] = ord('X')
        arch[p] = bytes(a)
        ords.append('hueco:%s=%d' % (p, n))
    elif op == 'borra' and arch:
        p = random.choice(sorted(arch))
        del arch[p]
        ords.append('borra:%s' % p)
    elif op == 'ren' and arch:
        p = random.choice(sorted(arch))
        q = random.choice(sorted(dirs)).rstrip('\\') + '\\' + random.choice(nombres)
        if q in arch or q in dirs or q.upper() == p.upper():
            continue
        arch[q] = arch.pop(p)
        ords.append('ren:%s=%s' % (p, q))
    elif op == 'md':
        q = d.rstrip('\\') + '\\' + random.choice(['Carpeta', 'Otra ñ', 'C3'])
        if q in dirs or q in arch or q.count('\\') > 3:
            continue
        dirs.add(q)
        ords.append('md:%s' % q)
    elif op == 'rd':
        q = random.choice(sorted(dirs))
        if q == '\\' or any(x.startswith(q + '\\') for x in list(arch) + list(dirs)):
            continue
        dirs.discard(q)
        ords.append('rd:%s' % q)
open(os.path.join(X, 'azar.ord'), 'w', encoding='utf-8').write('\n'.join(ords) + '\n')
with open(os.path.join(X, 'azar.esp'), 'w', encoding='utf-8') as f:
    for p, a in sorted(arch.items()):
        f.write('A %s|%d|%08X\n' % (p, len(a), zlib.crc32(a) & 0xFFFFFFFF))
print('%d órdenes, %d archivos, %d carpetas' % (len(ords), len(arch), len(dirs)))
