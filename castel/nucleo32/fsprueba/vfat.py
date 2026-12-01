#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""vfat.py - (VFAT) lo de los nombres largos de la FAT, visto desde fuera, para
las pruebas de castel/pruebas_vfat.sh. Sin nada del núcleo: lo hace otra vez
desde la norma (y desde docs/PENTIUM.md, «VFAT»), para comparar.

  vfat.py mira IMAGEN [--inicio SECTOR]
      Recorre la FAT12/16/32 entera y escribe cada entrada como
      «E ruta-larga|CORTO.EXT|nt|tamaño» (la ruta, con los nombres largos, en
      UTF-8). Comprueba cada nombre largo: los trozos en orden, del último al
      primero (0x40), su suma igual a la del corto, el 0 y los FFFF del
      relleno, que ningún trozo quede suelto (sin su entrada) y que no haya dos
      nombres iguales (ni cortos, ni largos sin distinguir mayúsculas) en una
      carpeta. Lo que no cuadra sale como «MAL ...». Acaba con «carpetas N,
      entradas N, largos N, mal N» y sale con 1 si hay algo mal.
  vfat.py suma NOMBRE
      La suma de 16 bits del nombre largo (la de los cortos «con suma»), en
      hexadecimal, y el principio del corto con ella (dos letras y 4 cifras).
  vfat.py corto NOMBRE [CORTO_YA_USADO...]
      El nombre corto que tiene que dar el núcleo a NOMBRE en una carpeta donde
      ya están esos cortos; «-» si no le hace falta nombre largo (con sus bits
      NT detrás).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'tools'))
import hispa437  # noqa: E402

VALE_CORTO = set("!#$%&'()-@^_`{}~")


def a_437(ch):
    """el octeto de la 437 de Hispa de una letra (lo que teclea Hispa-Pentium)"""
    c = hispa437.codigo(ch)
    if c is None:
        raise ValueError('sin 437: %r' % ch)
    return c


def mayus(c):
    """la mayúscula de un octeto de la 437 de Hispa, como fat.cas (y el DOS)"""
    if ord('a') <= c <= ord('z'):
        return c - 32
    tabla = {0xA4: 0xA5, 0x87: 0x80, 0x81: 0x9A, 0x82: 0x90, 0x84: 0x8E, 0x94: 0x99, 0x86: 0x8F, 0x91: 0x92, 0x98: ord('Y')}
    for letra, cs in (('A', (0xA0, 0x85, 0x83, 0xB5, 0xB6, 0xB7, 0xB8, 0xDD)), ('E', (0x8A, 0x88, 0x89, 0xBD, 0xBE, 0xC6)),
                      ('I', (0xA1, 0x8D, 0x8C, 0x8B, 0xC7, 0xCF, 0xD0, 0xD1)), ('O', (0xA2, 0x95, 0x93, 0xD2, 0xD3, 0xD4, 0xD5, 0xDE)),
                      ('U', (0xA3, 0x97, 0x96, 0xD6, 0xD7, 0xD8))):
        for x in cs:
            tabla[x] = ord(letra)
    return tabla.get(c, c)


def suma_larga(u):
    """la suma de 16 bits de un nombre largo (UTF-16, como lista de números)"""
    n = len(u)
    if n == 0:
        return 0
    if n == 1:
        return u[0]
    h = ((u[0] << 8) + u[1]) & 0xFFFF
    if n == 2:
        return h
    antes = h
    i = 2
    while i < n:
        h = ((h << 7) + u[i]) & 0xFFFF
        h = ((antes >> 1) + (h << 8)) & 0xFFFF
        if i + 1 < n:
            h = (h + u[i + 1]) & 0xFFFF
        antes = h
        i += 2
    return h


def utf16(nombre):
    return list(struct.unpack('<%dH' % len(nombre), nombre.encode('utf-16-le')))


def letra_corta(c):
    if c in (0x20, 0x2E):
        return None
    c = mayus(c)
    if c >= 0x80 or chr(c).isdigit() or ord('A') <= c <= ord('Z') or chr(c) in VALE_CORTO:
        return c
    return ord('_')


def once_de(b):
    """los once de un nombre de la 437 si cabe en 8+3 (como a_once y
    nombre_vale de fat.cas); None si no"""
    if b.count(b'.') > 1 or b'.' in b[:1] or b' ' in b:
        return None
    base, _, ext = b.partition(b'.')
    if len(base) > 8 or len(ext) > 3 or not base:
        return None
    once = bytes(mayus(c) for c in base).ljust(8) + bytes(mayus(c) for c in ext).ljust(3)
    for c in once:
        if c < 0x20 or c == 0x7F or chr(c) in '"*+,/:;<=>?[\\]|':
            return None
    return once


def corto(nombre, usados=()):
    """(corto de 11, nt, con_largo) que da el núcleo al nombre (UTF-8)"""
    b = bytes(a_437(ch) for ch in nombre)
    while len(b) and b[-1:] in (b' ', b'.') and b.strip(b'.'):
        b = b[:-1]
    once = once_de(b)
    if once is not None:
        if any(c >= 0x80 for c in b):
            return once, 0, True
        partes = b.split(b'.') + [b'']
        nt = 0
        for k, p in enumerate(partes[:2]):
            bajas = any(ord('a') <= c <= ord('z') for c in p)
            altas = any(ord('A') <= c <= ord('Z') for c in p)
            if bajas and altas:
                return once, 0, True
            if bajas:
                nt |= 0x08 if k == 0 else 0x10
        return once, nt, False
    usados = set(u.ljust(11) if len(u) == 11 else u for u in usados)
    punto = b.rfind(b'.')
    i = 0
    while i < len(b) and b[i] == 0x2E:
        i += 1
    if punto < i:
        punto = -1
    ext = b''
    if punto >= 0:
        for c in b[punto + 1:]:
            x = letra_corta(c)
            if x is not None and len(ext) < 3:
                ext += bytes([x])
    else:
        punto = len(b)
    base = b''
    for c in b[:punto]:
        x = letra_corta(c)
        if x is not None and len(base) < 6:
            base += bytes([x])
    if not base:
        base = b'_'
    ext = ext.ljust(3)

    def cand(pre, m):
        t = b'~' + str(m).encode()
        pre = pre[:8 - len(t)]
        o = (pre + t).ljust(8) + ext
        if o[0] == 0xE5:
            o = b'\x05' + o[1:]
        return o
    for m in range(1, 5):
        c = cand(base, m)
        if c not in usados:
            return c, 0, True
    s = suma_larga(utf16(nombre_437_a_unicode(b)))
    pre = base[:2] + ('%04X' % s).encode()
    m = 1
    while True:
        c = cand(pre, m)
        if c not in usados:
            return c, 0, True
        m += 1


def nombre_437_a_unicode(b):
    return ''.join(hispa437.letra(c) if c >= 0x80 else chr(c) for c in b)


def de_once(o, nt=0):
    base = o[:8].rstrip(b' ')
    ext = o[8:].rstrip(b' ')
    if base[:1] == b'\x05':
        base = b'\xe5' + base[1:]
    t = lambda x: ''.join(hispa437.letra(c) if c >= 0x80 else chr(c) for c in x)
    bs, es = t(base), t(ext)
    if nt & 0x08:
        bs = bs.lower()
    if nt & 0x10:
        es = es.lower()
    return bs + ('.' + es if es else '')


# ------------------------------------------------------------------ mirar
class Fat:
    def __init__(self, f, inicio):
        self.f = f
        self.base = inicio * 512
        bs = self.lee(0, 512)
        self.bps, = struct.unpack_from('<H', bs, 11)
        self.spc = bs[13]
        res, = struct.unpack_from('<H', bs, 14)
        nfats = bs[16]
        self.nraiz, = struct.unpack_from('<H', bs, 17)
        tot16, = struct.unpack_from('<H', bs, 19)
        fat16, = struct.unpack_from('<H', bs, 22)
        tot32, = struct.unpack_from('<I', bs, 32)
        fat32, = struct.unpack_from('<I', bs, 36)
        fats = fat16 or fat32
        tot = tot16 or tot32
        self.fat_ini = res
        self.raiz_ini = res + nfats * fats
        rsec = (self.nraiz * 32 + self.bps - 1) // self.bps
        self.datos = self.raiz_ini + rsec
        self.nclus = (tot - self.datos) // self.spc
        self.clase = 12 if self.nclus < 4085 else 16 if self.nclus < 65525 else 32
        self.raiz_clus = struct.unpack_from('<I', bs, 44)[0] if self.clase == 32 else 0
        self.fat = self.lee(self.fat_ini * self.bps, fats * self.bps)

    def lee(self, pos, n):
        self.f.seek(self.base + pos)
        return self.f.read(n)

    def sig(self, c):
        if self.clase == 12:
            v, = struct.unpack_from('<H', self.fat, c + c // 2)
            v = v >> 4 if c & 1 else v & 0xFFF
            return None if v >= 0xFF8 else v
        if self.clase == 16:
            v, = struct.unpack_from('<H', self.fat, c * 2)
            return None if v >= 0xFFF8 else v
        v = struct.unpack_from('<I', self.fat, c * 4)[0] & 0x0FFFFFFF
        return None if v >= 0x0FFFFFF8 else v

    def carpeta(self, c):
        if c == 0:
            return self.lee(self.raiz_ini * self.bps, self.nraiz * 32)
        out = b''
        vistos = 0
        while c is not None and 2 <= c < self.nclus + 2 and vistos <= self.nclus:
            out += self.lee((self.datos + (c - 2) * self.spc) * self.bps, self.spc * self.bps)
            c = self.sig(c)
            vistos += 1
        return out


def suma_corto(o):
    s = 0
    for c in o:
        s = (((s & 1) << 7) + (s >> 1) + c) & 0xFF
    return s


def mira(imagen, inicio=0):
    f = open(imagen, 'rb')
    fs = Fat(f, inicio)
    cuenta = {'carpetas': 0, 'entradas': 0, 'largos': 0, 'mal': 0}
    salida = []

    def mal(t):
        cuenta['mal'] += 1
        salida.append('MAL ' + t)

    def recorre(clus, ruta):
        cuenta['carpetas'] += 1
        if clus is None:
            d = fs.carpeta(0 if fs.clase != 32 else fs.raiz_clus)
        else:
            d = fs.carpeta(clus)
        trozos = {}
        espera = 0
        suma = None
        cortos = set()
        largos = set()
        hijos = []
        for i in range(0, len(d), 32):
            e = d[i:i + 32]
            if e[0] == 0:
                if trozos:
                    mal('%s: trozos de nombre largo sin su entrada al final' % ruta)
                break
            if e[0] == 0xE5:
                if trozos:
                    mal('%s: trozos de nombre largo sueltos (antes de una borrada)' % ruta)
                trozos, espera = {}, 0
                continue
            if e[11] & 0x3F == 0x0F:
                n = e[0] & 0x3F
                if e[0] & 0x40:
                    if trozos:
                        mal('%s: un nombre largo empieza antes de acabar otro' % ruta)
                    trozos, espera, suma = {}, n, e[13]
                elif n != espera or e[13] != suma:
                    mal('%s: trozo %d fuera de su sitio (esperaba %d)' % (ruta, n, espera))
                    trozos, espera = {}, 0
                    continue
                if e[26] or e[27]:
                    mal('%s: trozo con cluster' % ruta)
                u = struct.unpack_from('<5H', e, 1) + struct.unpack_from('<6H', e, 14) + struct.unpack_from('<2H', e, 28)
                trozos[n] = u
                espera = n - 1
                continue
            if e[11] & 0x08:
                trozos, espera = {}, 0
                continue
            o = e[:11]
            largo = None
            if trozos:
                if espera != 0:
                    mal('%s: faltan trozos del nombre largo de %r' % (ruta, o))
                elif suma != suma_corto(o):
                    mal('%s: la suma del nombre largo de %r no es la suya' % (ruta, o))
                else:
                    u = []
                    for k in sorted(trozos):
                        u += trozos[k]
                    if 0 in u:
                        z = u.index(0)
                        if any(x != 0xFFFF for x in u[z + 1:]):
                            mal('%s: el relleno del nombre largo de %r no es FFFF' % (ruta, o))
                        u = u[:z]
                    largo = struct.pack('<%dH' % len(u), *u).decode('utf-16-le', 'replace')
                    cuenta['largos'] += 1
                trozos, espera = {}, 0
            if o[:2] in (b'. ', b'..'):
                continue
            cuenta['entradas'] += 1
            nombre = largo if largo is not None else de_once(o, e[12])
            if o in cortos:
                mal('%s: el corto %r está dos veces' % (ruta, o))
            cortos.add(o)
            if nombre.upper() in largos:
                mal('%s: el nombre %r está dos veces' % (ruta, nombre))
            largos.add(nombre.upper())
            tam, = struct.unpack_from('<I', e, 28)
            cl = struct.unpack_from('<H', e, 26)[0] | (struct.unpack_from('<H', e, 20)[0] << 16 if fs.clase == 32 else 0)
            r = ruta + '/' + nombre
            salida.append('E %s|%s|%02X|%d' % (r, de_once(o), e[12] & 0x18, tam if not e[11] & 0x10 else -1))
            if e[11] & 0x10:
                hijos.append((cl, r))
        for cl, r in hijos:
            recorre(cl, r)

    recorre(None, '')
    for l in salida:
        print(l)
    print('carpetas %(carpetas)d, entradas %(entradas)d, largos %(largos)d, mal %(mal)d' % cuenta)
    return 1 if cuenta['mal'] else 0


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__)
        return 2
    if a[0] == 'mira':
        ini = int(a[a.index('--inicio') + 1]) if '--inicio' in a else 0
        return mira(a[1], ini)
    if a[0] == 'suma':
        s = suma_larga(utf16(a[1]))
        o, _, _ = corto(a[1], ())
        print('%04X' % s)
        return 0
    if a[0] == 'corto':
        usados = [u.encode('cp437') for u in a[2:]]
        usados = [(x.split(b'.')[0].ljust(8) + (x.split(b'.')[1] if b'.' in x else b'').ljust(3)) for x in usados]
        o, nt, con = corto(a[1], usados)
        print('%s %s %02X' % (de_once(o), 'largo' if con else '-', nt))
        return 0
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main())
