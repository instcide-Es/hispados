#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""exfat.py - (NTFS-EXFAT) volúmenes exFAT para las pruebas, escrito desde
cero con la norma pública de Microsoft («exFAT file system specification»).
En el VPS no hay mkfs.exfat ni fsck.exfat (y no se instala nada): esto hace
las dos cosas.

    exfat.py haz IMAGEN MB CARPETA [--cluster K] [--etiqueta X] [--inicio S]
                 [--fragmenta] [--sucio]
        un volumen exFAT nuevo (en el sector S: con --inicio, el disco lleva
        una tabla MBR con una partición de la clase 07) con lo que hay en
        CARPETA (los nombres, tal cual: UTF-8 en Linux, UTF-16 dentro). Con
        --fragmenta, los archivos van a trozos (con su cadena en la FAT); si
        no, seguidos y sin FAT (NoFatChain). Los archivos dispersos de Linux
        (los de más de 4 GB, hechos con truncate) no ocupan sitio en la imagen.

    exfat.py mira IMAGEN [--inicio S] [--arbol]
        lo comprueba todo, como un fsck: la suma del arranque, la tabla de
        mayúsculas, cada conjunto de entradas (su suma, la del nombre, sus
        tipos), las cadenas (en la FAT o seguidas), que ningún cluster sea
        de dos, que el mapa de bits diga justo los que están en uso, la marca
        de sucio. Con --arbol, cada archivo con su tamaño y su CRC-32 (como
        lo da fsprueba). Sale con 0 si está sano.
"""
import os, struct, sys, zlib

SECTOR = 512


def gira16(s):
    return ((s & 1) << 15 | s >> 1) & 0xFFFF


def gira32(s):
    return ((s & 1) << 31 | s >> 1) & 0xFFFFFFFF


def suma_arranque(sectores):
    s = 0
    for k, sec in enumerate(sectores):
        for i, b in enumerate(sec):
            if k == 0 and i in (106, 107, 112):
                continue
            s = (gira32(s) + b) & 0xFFFFFFFF
    return s


def suma_set(b):
    s = 0
    for i, x in enumerate(b):
        if i in (2, 3):
            continue
        s = (gira16(s) + x) & 0xFFFF
    return s


def tabla_mayus():
    """la tabla de mayúsculas (las 65536 letras del plano básico) y su forma
    comprimida (0xFFFF y un número: tantas letras que se quedan como están)"""
    t = []
    for c in range(0x10000):
        u = c
        if not (0xD800 <= c < 0xE000):
            x = chr(c).upper()
            if len(x) == 1 and ord(x) < 0x10000:
                u = ord(x)
        t.append(u)
    out = []
    i = 0
    while i < 0x10000:
        j = i
        while j < 0x10000 and t[j] == j:
            j += 1
        if j - i >= 4:
            out += [0xFFFF, j - i]
            i = j
        else:
            out.append(t[i])
            i += 1
    datos = struct.pack('<%dH' % len(out), *out)
    s = 0
    for b in datos:
        s = (gira32(s) + b) & 0xFFFFFFFF
    return t, datos, s


MAYUS, MAYUS_DATOS, MAYUS_SUMA = tabla_mayus()


def suma_nombre(nombre):
    s = 0
    for ch in nombre.encode('utf-16-le'):
        pass
    for u in struct.unpack('<%dH' % (len(nombre.encode('utf-16-le')) // 2), nombre.encode('utf-16-le')):
        u = MAYUS[u]
        s = (gira16(s) + (u & 0xFF)) & 0xFFFF
        s = (gira16(s) + (u >> 8)) & 0xFFFF
    return s


class Volumen:
    def __init__(self, f, inicio, mb, cluster):
        self.f = f
        self.inicio = inicio
        self.sectores = mb * 2048
        self.cs = cluster
        self.spc_shift = (cluster // SECTOR).bit_length() - 1
        self.fat_off = 128
        n = self.sectores
        # clusters: los que caben tras la FAT
        cc = (n - self.fat_off) // (cluster // SECTOR)
        while True:
            fat_len = ((cc + 2) * 4 + SECTOR - 1) // SECTOR
            heap = self.fat_off + fat_len
            heap = (heap + (cluster // SECTOR) - 1) // (cluster // SECTOR) * (cluster // SECTOR)
            if heap + cc * (cluster // SECTOR) <= n:
                break
            cc -= 1
        self.fat_len = fat_len
        self.heap = heap
        self.clusters = cc
        self.fat = [0] * (cc + 2)
        self.fat[0] = 0xFFFFFFF8
        self.fat[1] = 0xFFFFFFFF
        self.uso = bytearray((cc + 7) // 8)
        self.pista = 2

    def esc(self, sector, datos):
        self.f.seek((self.inicio + sector) * SECTOR)
        self.f.write(datos)

    def sector_cl(self, c):
        return self.heap + (c - 2) * (self.cs // SECTOR)

    def libre(self, c):
        return not self.uso[(c - 2) // 8] & (1 << ((c - 2) % 8))

    def marca(self, c):
        self.uso[(c - 2) // 8] |= 1 << ((c - 2) % 8)

    def da(self, n, seguidos=True, salto=False):
        """n clusters: seguidos (sin FAT) o a trozos (con FAT)"""
        if n == 0:
            return [], False
        if seguidos:
            c = self.pista
            while True:
                if c + n - 2 > self.clusters:
                    raise SystemExit('exfat.py: no cabe')
                if all(self.libre(c + k) for k in range(n)):
                    break
                c += 1
            l = list(range(c, c + n))
            for x in l:
                self.marca(x)
            self.pista = c + n
            return l, True
        l = []
        c = self.pista
        while len(l) < n:
            if c - 2 >= self.clusters:
                raise SystemExit('exfat.py: no cabe')
            if self.libre(c):
                l.append(c)
                self.marca(c)
                c += 2 if salto else 1
            else:
                c += 1
        self.pista = c
        for a, b in zip(l, l[1:]):
            self.fat[a] = b
        self.fat[l[-1]] = 0xFFFFFFFF
        return l, False

    def escribe_cadena(self, cadena, datos):
        cs = self.cs
        for k, c in enumerate(cadena):
            t = datos[k * cs:(k + 1) * cs]
            if t and any(t):
                self.esc(self.sector_cl(c), t)


def conjunto(nombre, atr, primero, sin_fat, tam, ts=0x5B7D6451):
    nu = nombre.encode('utf-16-le')
    nl = len(nu) // 2
    nn = (nl + 14) // 15
    b = bytearray(32 * (2 + nn))
    b[0] = 0x85
    b[1] = 1 + nn
    struct.pack_into('<H', b, 4, atr)
    struct.pack_into('<III', b, 8, ts, ts, ts)
    b[32] = 0xC0
    b[33] = 1 | (2 if sin_fat else 0)
    b[35] = nl
    struct.pack_into('<H', b, 36, suma_nombre(nombre))
    struct.pack_into('<Q', b, 40, tam)
    struct.pack_into('<I', b, 52, primero)
    struct.pack_into('<Q', b, 56, tam)
    for k in range(nn):
        b[64 + k * 32] = 0xC1
        t = nu[k * 30:(k + 1) * 30]
        b[64 + k * 32 + 2:64 + k * 32 + 2 + len(t)] = t
    struct.pack_into('<H', b, 2, suma_set(b))
    return bytes(b)


def haz(imagen, mb, carpeta, cluster=4096, etiqueta='PRUEBA', inicio=0, fragmenta=False, sucio=False):
    total = mb * 2048 + inicio
    with open(imagen, 'wb') as f:
        f.truncate(total * SECTOR)
    f = open(imagen, 'r+b')
    if inicio:
        mbr = bytearray(512)
        struct.pack_into('<BBBBBBBBII', mbr, 446, 0x80, 0, 0, 0, 0x07, 0, 0, 0, inicio, mb * 2048)
        mbr[510:512] = b'\x55\xaa'
        f.seek(0)
        f.write(mbr)
    v = Volumen(f, inicio, mb, cluster)
    # el mapa de bits, la tabla de mayúsculas y la raíz (con FAT, como manda la norma)
    bm, _ = v.da((len(v.uso) + cluster - 1) // cluster, seguidos=False)
    up, _ = v.da((len(MAYUS_DATOS) + cluster - 1) // cluster, seguidos=False)

    def carpeta_datos(ruta, es_raiz):
        ents = []
        if es_raiz:
            e = bytearray(32)
            e[0] = 0x83
            et = etiqueta.encode('utf-16-le')[:22]
            e[1] = len(et) // 2
            e[2:2 + len(et)] = et
            ents.append(bytes(e))
            e = bytearray(32)
            e[0] = 0x81
            struct.pack_into('<IQ', e, 20, bm[0], len(v.uso))
            ents.append(bytes(e))
            e = bytearray(32)
            e[0] = 0x82
            struct.pack_into('<I', e, 4, MAYUS_SUMA)
            struct.pack_into('<IQ', e, 20, up[0], len(MAYUS_DATOS))
            ents.append(bytes(e))
        for nombre in sorted(os.listdir(ruta)):
            p = os.path.join(ruta, nombre)
            if os.path.isdir(p):
                d = carpeta_datos(p, False)
                n = max(1, (len(d) + cluster - 1) // cluster)
                cad, sf = v.da(n, seguidos=not fragmenta, salto=fragmenta)
                v.escribe_cadena(cad, d)
                ents.append(conjunto(nombre, 0x10, cad[0], sf, n * cluster))
            else:
                tam = os.path.getsize(p)
                n = (tam + cluster - 1) // cluster
                cad, sf = v.da(n, seguidos=not fragmenta, salto=fragmenta)
                with open(p, 'rb') as g:
                    k = 0
                    while True:
                        t = g.read(cluster * 256)
                        if not t:
                            break
                        v.escribe_cadena(cad[k:k + 256], t)
                        k += 256
                ents.append(conjunto(nombre, 0x20, cad[0] if cad else 0, sf, tam))
        return b''.join(ents)

    raiz_datos = carpeta_datos(carpeta, True)
    n = max(1, (len(raiz_datos) + 32 + cluster - 1) // cluster)
    raiz, _ = v.da(n, seguidos=False)
    v.escribe_cadena(raiz, raiz_datos)
    v.escribe_cadena(bm, bytes(v.uso))
    v.escribe_cadena(up, MAYUS_DATOS)
    # la FAT
    fat = struct.pack('<%dI' % len(v.fat), *v.fat)
    v.esc(v.fat_off, fat)
    # el arranque (y su copia)
    b = bytearray(512)
    b[0:3] = b'\xEB\x76\x90'
    b[3:11] = b'EXFAT   '
    struct.pack_into('<QQIIIIIIH', b, 64, inicio, mb * 2048, v.fat_off, v.fat_len, v.heap, v.clusters, raiz[0], 0x1234ABCD, 0x0100)
    struct.pack_into('<H', b, 106, 2 if sucio else 0)
    b[108] = 9
    b[109] = v.spc_shift
    b[110] = 1
    b[111] = 0x80
    b[112] = 0xFF
    b[510:512] = b'\x55\xaa'
    secs = [bytes(b)]
    for i in range(8):
        e = bytearray(512)
        e[508:512] = b'\x00\x00\x55\xaa'
        secs.append(bytes(e))
    secs += [bytes(512), bytes(512)]
    s = suma_arranque(secs)
    secs.append(struct.pack('<I', s) * 128)
    for base in (0, 12):
        for i, t in enumerate(secs):
            v.esc(base + i, t)
    f.close()


# -----------------------------------------------------------------------------
#  Mirar (el fsck)
# -----------------------------------------------------------------------------
class Mal(Exception):
    pass


def mira(imagen, inicio=0, arbol=False):
    f = open(imagen, 'rb')
    problemas = []

    def lee(s, n=1):
        f.seek((inicio + s) * SECTOR)
        return f.read(n * SECTOR)

    b = lee(0)
    if b[3:11] != b'EXFAT   ' or b[510:512] != b'\x55\xaa':
        print('no es exFAT')
        return 2
    vlen, fat_off, fat_len, heap, cc, raiz = struct.unpack_from('<QIIIII', b, 72)
    flags = struct.unpack_from('<H', b, 106)[0]
    bps, spc = b[108], b[109]
    if bps != 9:
        print('(solo sectores de 512)')
        return 2
    cs = 1 << (bps + spc)
    secs = [lee(i) for i in range(12)]
    if struct.unpack_from('<I', secs[11])[0] != suma_arranque(secs[:11]):
        problemas.append('la suma del arranque no cuadra')
    if flags & 2:
        problemas.append('el volumen está marcado sucio (VolumeFlags = %04X)' % flags)
    fat = struct.unpack('<%dI' % (cc + 2), lee(fat_off, ((cc + 2) * 4 + 511) // 512)[:(cc + 2) * 4])
    dueño = {}

    def datos_cl(c):
        if not (2 <= c < cc + 2):
            raise Mal('cluster %d fuera del volumen' % c)
        f.seek((inicio + heap + (c - 2) * (cs // SECTOR)) * SECTOR)
        return f.read(cs)

    def cadena(primero, sin_fat, n, quien):
        if primero == 0:
            if n:
                raise Mal('%s: sin cluster y con %d' % (quien, n))
            return []
        if sin_fat:
            l = list(range(primero, primero + n))
        else:
            l = []
            c = primero
            while c != 0xFFFFFFFF:
                if not (2 <= c < cc + 2):
                    raise Mal('%s: la cadena va a %X' % (quien, c))
                if len(l) > cc:
                    raise Mal('%s: la cadena hace un bucle' % quien)
                l.append(c)
                c = fat[c]
            if n is not None and len(l) != n:
                raise Mal('%s: la cadena tiene %d clusters y le tocan %d' % (quien, len(l), n))
        for c in l:
            if not (2 <= c < cc + 2):
                raise Mal('%s: cluster %d fuera' % (quien, c))
            if c in dueño:
                raise Mal('%s: el cluster %d es también de %s' % (quien, c, dueño[c]))
            dueño[c] = quien
        return l

    def lee_cadena(l, tam):
        return b''.join(datos_cl(c) for c in l)[:tam]

    salida = []
    bm_info = None
    up_info = None

    def recorre(datos, ruta, es_raiz):
        nonlocal bm_info, up_info
        i = 0
        n = len(datos) // 32
        nombres = set()
        while i < n:
            e = datos[i * 32:(i + 1) * 32]
            t = e[0]
            if t == 0:
                for k in range(i, n):
                    if datos[k * 32] != 0:
                        problemas.append('%s: hay entradas tras el final (la %d)' % (ruta, k))
                        break
                break
            if t & 0x80 == 0:
                i += 1
                continue
            if t == 0x81 and es_raiz:
                bm_info = struct.unpack_from('<IQ', e, 20)
            elif t == 0x82 and es_raiz:
                up_info = struct.unpack_from('<IQ', e, 20) + (struct.unpack_from('<I', e, 4)[0],)
            elif t == 0x83 and es_raiz:
                pass
            elif t == 0x85:
                sec = e[1]
                s = datos[i * 32:(i + 1 + sec) * 32]
                if len(s) < (1 + sec) * 32:
                    problemas.append('%s: un conjunto cortado' % ruta)
                    break
                if suma_set(s) != struct.unpack_from('<H', s, 2)[0]:
                    problemas.append('%s: la suma del conjunto %d no cuadra' % (ruta, i))
                if s[32] != 0xC0:
                    problemas.append('%s: sin entrada de flujo' % ruta)
                    i += 1 + sec
                    continue
                nl = s[35]
                nom = b''.join(s[64 + k * 32 + 2:64 + k * 32 + 32] for k in range((nl + 14) // 15))[:nl * 2].decode('utf-16-le')
                for k in range((nl + 14) // 15):
                    if s[64 + k * 32] != 0xC1:
                        problemas.append('%s: falta un trozo del nombre de %s' % (ruta, nom))
                if struct.unpack_from('<H', s, 36)[0] != suma_nombre(nom):
                    problemas.append('%s: la suma del nombre de %s no cuadra' % (ruta, nom))
                clave = ''.join(chr(MAYUS[ord(ch)]) if ord(ch) < 0x10000 else ch for ch in nom)
                if clave in nombres:
                    problemas.append('%s: %s está dos veces' % (ruta, nom))
                nombres.add(clave)
                atr = struct.unpack_from('<H', s, 4)[0]
                fl = s[33]
                vdl, primero, tam = struct.unpack_from('<QxxxxIQ', s, 40)
                if vdl > tam:
                    problemas.append('%s\\%s: lo válido pasa del tamaño' % (ruta, nom))
                hijo = ruta.rstrip('\\') + '\\' + nom
                try:
                    if atr & 0x10:
                        if tam % cs or tam == 0:
                            problemas.append('%s: una carpeta de %d octetos' % (hijo, tam))
                        l = cadena(primero, fl & 2, tam // cs, hijo)
                        salida.append('D %s' % hijo)
                        recorre(lee_cadena(l, tam), hijo, False)
                    else:
                        nc = (tam + cs - 1) // cs
                        l = cadena(primero, fl & 2, nc, hijo)
                        if arbol:
                            c = 0
                            hecho = 0
                            for cl in l:
                                t2 = datos_cl(cl)[:max(0, min(cs, tam - hecho))]
                                if hecho + len(t2) > vdl:
                                    t2 = t2[:max(0, vdl - hecho)] + bytes(len(t2) - max(0, vdl - hecho))
                                c = zlib.crc32(t2, c)
                                hecho += len(t2)
                            salida.append('A %s|%d|%08X' % (hijo, tam, c & 0xFFFFFFFF))
                except Mal as m:
                    problemas.append(str(m))
                i += 1 + sec
                continue
            elif t & 0x40 == 0 and t & 0x20 == 0:
                problemas.append('%s: una entrada crítica que no se conoce (%02X)' % (ruta, t))
            i += 1

    try:
        rl = cadena(raiz, False, None, '\\')
        recorre(lee_cadena(rl, len(rl) * cs), '\\', True)
    except Mal as m:
        problemas.append(str(m))
    if up_info is None:
        problemas.append('sin tabla de mayúsculas')
    else:
        try:
            l = cadena(up_info[0], False, (up_info[1] + cs - 1) // cs, '(mayúsculas)')
            d = lee_cadena(l, up_info[1])
            s = 0
            for x in d:
                s = (gira32(s) + x) & 0xFFFFFFFF
            if s != up_info[2]:
                problemas.append('la suma de la tabla de mayúsculas no cuadra')
        except Mal as m:
            problemas.append(str(m))
    if bm_info is None:
        problemas.append('sin mapa de bits')
    else:
        try:
            l = cadena(bm_info[0], False, (bm_info[1] + cs - 1) // cs, '(mapa de bits)')
            bm = lee_cadena(l, bm_info[1])
            malos = 0
            for c in range(2, cc + 2):
                en = bool(bm[(c - 2) // 8] & (1 << ((c - 2) % 8)))
                if en != (c in dueño):
                    if malos < 5:
                        problemas.append('el cluster %d: en el mapa %s, y %s' % (c, 'en uso' if en else 'libre', ('es de ' + dueño[c]) if c in dueño else 'no es de nadie'))
                    malos += 1
            if malos >= 5:
                problemas.append('... %d clusters mal en el mapa de bits' % malos)
            libres = cc - len(dueño)
            if b[112] != 0xFF and b[112] > 100:
                problemas.append('PercentInUse = %d' % b[112])
        except Mal as m:
            problemas.append(str(m))
    for l in salida:
        print(l)
    for p in problemas:
        print('MAL: ' + p)
    if not problemas:
        print('sano: %d clusters de %d, %d en uso' % (cc, cs, len(dueño)))
    return 1 if problemas else 0


def main():
    a = sys.argv[1:]
    if not a:
        print(__doc__)
        return 2
    def opcion(n, d=None):
        if n in a:
            i = a.index(n)
            x = a[i + 1]
            del a[i:i + 2]
            return x
        return d
    def bandera(n):
        if n in a:
            a.remove(n)
            return True
        return False
    if a[0] == 'haz':
        cl = int(opcion('--cluster', '4096'))
        et = opcion('--etiqueta', 'PRUEBA')
        ini = int(opcion('--inicio', '0'))
        fr = bandera('--fragmenta')
        su = bandera('--sucio')
        haz(a[1], int(a[2]), a[3], cl, et, ini, fr, su)
        return 0
    if a[0] == 'mira':
        ini = int(opcion('--inicio', '0'))
        ar = bandera('--arbol')
        return mira(a[1], ini, ar)
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main())
