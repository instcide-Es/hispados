#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""esperado64.py - (h64-discos) lo que tiene que haber en un volumen NTFS de
prueba después de las pruebas de Hispa-64, y compararlo.

  esperado64.py hecho ESP SALIDA [--sin-enorme]
      ESP (el de hazntfs64.py) más lo que deja NTFSPRB auto en «Prueba NTFS»
      (y lo que cambia de enorme.bin): «A \\ruta|tamaño|CRC», a SALIDA. Los
      CRC de los de 6 y 7 GB se sacan sin hacerlos (los ceros, a trozos).
  esperado64.py compara ESPERADO VISTO [--ignora PREFIJO]... [--grandes-sin-crc]
      VISTO: «A ruta|tamaño|CRC» (el de ntfs-3g, el de ntfsmira o el de
      NTFSPRB arbol, con %XX). Lo que falta, lo que sobra y lo que no cuadra;
      sale con 0 si todo cuadra (--solo PREFIJO: solo lo de ahí). Con --grandes-sin-crc, de los de más de 200 MB
      solo el tamaño (ntfsmira y NTFSPRB no los leen enteros).
  esperado64.py copia N SALIDA
      lo que deja «NTFSPRB copia RUTA N» (archivos 0..N-1 de 64 KB).
"""
import sys, zlib

GB = 1 << 30


def patrón(i):
    return (i * 131 + (i >> 8)) & 255


def patrón2(i, k):
    return (i * 7 + k * 13 + (i >> 9)) & 255


def crc_disperso(tam, trozos):
    """el CRC de tam octetos a cero menos los trozos [(posición, datos)]"""
    c = 0
    pos = 0
    cero = bytes(1 << 20)
    for p, d in sorted(trozos):
        while pos < p:
            n = min(p - pos, len(cero))
            c = zlib.crc32(cero[:n], c)
            pos += n
        c = zlib.crc32(d, c)
        pos += len(d)
    while pos < tam:
        n = min(tam - pos, len(cero))
        c = zlib.crc32(cero[:n], c)
        pos += n
    return '%08X' % (c & 0xFFFFFFFF)


def nombre_largo(i):
    return 'Nombre largo número %03d con eñe ñ y acentos áéíóú, para ver el índice.txt' % i


def hecho(esp, sal, con_enorme):
    lin = [l.rstrip('\n') for l in open(esp, encoding='utf-8') if l.startswith('A ')]
    out = []
    for l in lin:
        if l.startswith('A \\enorme.bin|'):
            if not con_enorme:
                continue
            t = [(0, b'INICIO DEL ENORME\r\n'), (0xFFFFFFE0, b'CERCA DE 4 GB!!!CAMBIADO DE 4 GB'),
                 (4 * GB + GB // 2, b'HISPA-64 ESCRIBE AQUI'), (5 * GB - 4, b'FIN.+COLA')]
            out.append('A \\enorme.bin|%d|%s' % (5 * GB + 5, crc_disperso(5 * GB + 5, t)))
        else:
            out.append(l)
    b = '\\Prueba NTFS'
    for i in range(1, 300, 2):
        d = b'%03d\n' % i
        out.append('A %s\\Nombres\\%s|4|%08X' % (b, nombre_largo(i), zlib.crc32(d) & 0xFFFFFFFF))
    d = bytearray(3000001)
    d[:70000] = bytes(patrón(i) for i in range(70000))
    d[3000000] = ord('X')
    out.append('A %s\\Carpeta renombrada áé\\Sub\\MOVIDO.BIN|3000001|%08X' % (b, zlib.crc32(bytes(d)) & 0xFFFFFFFF))
    t = [(4 * GB - 32768, bytes(patrón2(i, 1) for i in range(65536))), (6 * GB + 100, b'MAS ALLA DE 6 GB')]
    out.append('A %s\\grande de 6 GB.bin|%d|%s' % (b, 7 * GB, crc_disperso(7 * GB, t)))
    open(sal, 'w', encoding='utf-8').write('\n'.join(out) + '\n')


def copia(n, sal):
    out = []
    for k in range(n):
        d = bytes(patrón2(i, k) for i in range(65536))
        out.append('A \\Copia\\archivo %04d.bin|65536|%08X' % (k, zlib.crc32(d) & 0xFFFFFFFF))
    open(sal, 'w', encoding='utf-8').write('\n'.join(out) + '\n')


def lee(arch):
    r = {}
    for l in open(arch, 'rb'):
        l = l.decode('utf-8', 'replace').rstrip('\r\n')
        if not l.startswith('A '):
            continue
        ruta, resto = l[2:].split('|', 1)
        if '%' in ruta:
            b = bytearray()
            i = 0
            while i < len(ruta):
                if ruta[i] == '%' and i + 2 < len(ruta) + 1:
                    b.append(int(ruta[i + 1:i + 3], 16)); i += 3
                else:
                    b += ruta[i].encode('utf-8'); i += 1
            ruta = b.decode('utf-8', 'replace')
        c = resto.split('|')
        r[ruta] = (c[0], c[1] if len(c) > 1 else '')
    return r


def compara(esp, visto, ignora, grandes, solo=None):
    e = lee(esp)
    v = lee(visto)
    def fuera(r):
        return any(r.startswith(p) for p in ignora) or (solo is not None and not r.startswith(solo))
    mal = 0
    for r in sorted(e):
        if fuera(r):
            continue
        if r not in v:
            print('falta:', r); mal += 1
            continue
        te, ce = e[r]
        tv, cv = v[r]
        if te != tv or (ce != cv and not (grandes and int(te) > 200 << 20)):
            print('no cuadra:', r, e[r], v[r]); mal += 1
    for r in sorted(v):
        if r not in e and not fuera(r):
            print('sobra:', r); mal += 1
    print('%d archivos esperados, %d mal' % (len([r for r in e if not fuera(r)]), mal))
    return mal


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[0] == 'hecho':
        hecho(a[1], a[2], '--sin-enorme' not in a)
    elif a[0] == 'copia':
        copia(int(a[1]), a[2])
    elif a[0] == 'compara':
        ign = [a[i + 1] for i in range(len(a)) if a[i] == '--ignora']
        solo = a[a.index('--solo') + 1] if '--solo' in a else None
        sys.exit(1 if compara(a[1], a[2], ign, '--grandes-sin-crc' in a, solo) else 0)
