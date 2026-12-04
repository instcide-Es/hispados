#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# haz_letras_sis.py LETRAS SALIDA [--comprueba]: las letras del sistema de
# Hispa-64 (docs/64/HISPA-64.md, «Las letras del sistema»), de terceros/letras
# (su LISTA.txt dice cada archivo, el juego -básico o completo-, la clase y la
# licencia), en dos tar sin comprimir para la unidad:
#   SALIDA/LETRAS.TAR   el juego básico (también en la imagen web)
#   SALIDA/LETRAS2.TAR  el resto (solo el CD y lo instalado)
# Cada tar lleva INDICE.TXT (una línea por letra: «archivo|familia|negrita|
# cursiva|clase|licencia», con la familia, la negrita y la cursiva leídas
# como las lee oficina/comun/ttf.c: así la oficina las apunta sin leerlas) y
# licencias/*.txt. Con --comprueba, solo mira: TrueType (glyf, no CFF), con
# todas las letras del español y del catalán (ñ, ¿, ¡, €, l·l, ŀ...), y el
# SHA-256 de LEEME.txt; sale con 1 si algo falla.
import hashlib
import io
import os
import struct
import sys
import tarfile

NECESARIAS = 'áéíóúüñÁÉÍÓÚÜÑ¿¡€·çÇàèòÀÈÒïÏ«»ºª'


def tablas(b):
    n = struct.unpack_from('>H', b, 4)[0]
    t = {}
    for i in range(n):
        tag, _, off, ln = struct.unpack_from('>4sIII', b, 12 + 16 * i)
        t[tag.decode('latin-1')] = (off, ln)
    return t


def nombre(b, tb, id_):
    off, ln = tb['name']
    cuantos, base = struct.unpack_from('>HH', b, off + 2)
    base += off
    mejor = mac = None
    for i in range(cuantos):
        pl, en, la, nid, l, o = struct.unpack_from('>HHHHHH', b, off + 6 + 12 * i)
        if nid != id_:
            continue
        if pl == 3 and en in (1, 10):
            mejor = (l, o)
            if la == 0x409:
                break
        elif pl == 1 and mac is None:
            mac = (l, o)
    if mejor:
        l, o = mejor
        return b[base + o:base + o + l].decode('utf-16-be', 'replace')
    if mac:
        l, o = mac
        return ''.join(chr(c) if c < 0x80 else '?' for c in b[base + o:base + o + l])
    return ''


def cmap(b, tb):
    off, ln = tb['cmap']
    n = struct.unpack_from('>H', b, off + 2)[0]
    sub = None
    for i in range(n):
        pl, en, o = struct.unpack_from('>HHI', b, off + 4 + 8 * i)
        if (pl == 3 and en in (1, 10)) or pl == 0:
            if sub is None or (pl == 3 and en == 10):
                sub = off + o
    cs = set()
    if sub is None:
        return cs
    f = struct.unpack_from('>H', b, sub)[0]
    if f == 4:
        segx2 = struct.unpack_from('>H', b, sub + 6)[0]
        ends = sub + 14
        starts = ends + segx2 + 2
        for s in range(segx2 // 2):
            e = struct.unpack_from('>H', b, ends + 2 * s)[0]
            a = struct.unpack_from('>H', b, starts + 2 * s)[0]
            cs.update(range(a, e + 1))
    elif f == 12:
        ng = struct.unpack_from('>I', b, sub + 12)[0]
        for g in range(ng):
            a, e, _ = struct.unpack_from('>III', b, sub + 16 + 12 * g)
            cs.update(range(a, min(e, 0x10FFFF) + 1))
    return cs


def lee(ruta):
    b = open(ruta, 'rb').read()
    tb = tablas(b)
    if 'glyf' not in tb or 'loca' not in tb:
        raise ValueError('no es TrueType (glyf): ¿OpenType con CFF?')
    fam = nombre(b, tb, 16) or nombre(b, tb, 1) or 'Sin nombre'
    head = tb['head'][0]
    ms = struct.unpack_from('>H', b, head + 44)[0]
    neg, cur = bool(ms & 1), bool(ms & 2)
    if 'OS/2' in tb and tb['OS/2'][1] >= 78:
        o = tb['OS/2'][0]
        sel = struct.unpack_from('>H', b, o + 62)[0]
        neg |= bool(sel & 0x20)
        cur |= bool(sel & 0x01)
        if struct.unpack_from('>H', b, o + 4)[0] >= 600:
            neg = True
    return b, fam, int(neg), int(cur), cmap(b, tb)


def lista(carpeta):
    r = []
    for ln in open(os.path.join(carpeta, 'LISTA.txt'), encoding='utf-8'):
        ln = ln.strip()
        if not ln or ln.startswith('#'):
            continue
        a, juego, clase, lic = [x.strip() for x in ln.split('|')]
        if clase not in ('sans', 'serif', 'mono', 'mano', 'deco', 'antigua'):
            raise SystemExit('LISTA.txt: %s: la clase «%s» no existe' % (a, clase))
        r.append((a, juego, clase, lic))
    return r


def main():
    carpeta, sal = sys.argv[1], sys.argv[2]
    solo_mira = '--comprueba' in sys.argv
    leeme = open(os.path.join(carpeta, 'LEEME.txt'), encoding='utf-8').read()
    mal = 0
    juegos = {'basico': [], 'completo': []}
    lics = {'basico': set(), 'completo': set()}
    for a, juego, clase, lic in lista(carpeta):
        ruta = os.path.join(carpeta, a)
        try:
            b, fam, neg, cur, cs = lee(ruta)
        except Exception as e:  # noqa: BLE001
            print('MAL: %s: %s' % (a, e))
            mal += 1
            continue
        faltan = [c for c in NECESARIAS if ord(c) not in cs]
        if faltan:
            print('MAL: %s (%s) no tiene: %s' % (a, fam, ''.join(faltan)))
            mal += 1
        h = hashlib.sha256(b).hexdigest()
        if h not in leeme:
            print('MAL: %s: su SHA-256 (%s) no está en LEEME.txt' % (a, h))
            mal += 1
        if not os.path.isfile(os.path.join(carpeta, 'licencias', lic)):
            print('MAL: %s: sin su licencia licencias/%s' % (a, lic))
            mal += 1
        juegos[juego].append((a, b, fam, neg, cur, clase, lic))
        lics[juego].add(lic)
        if solo_mira:
            print('bien: %s: %s%s%s, %s, %s' % (a, fam, ' negrita' if neg else '', ' cursiva' if cur else '', clase, lic))
    if mal or solo_mira:
        print('haz_letras_sis: %d letras, %d mal' % (sum(len(v) for v in juegos.values()), mal))
        sys.exit(1 if mal else 0)
    os.makedirs(sal, exist_ok=True)
    for juego, nom in (('basico', 'LETRAS.TAR'), ('completo', 'LETRAS2.TAR')):
        ind = ''.join('%s|%s|%d|%d|%s|%s\n' % (a, fam, neg, cur, clase, lic) for a, _, fam, neg, cur, clase, lic in juegos[juego])
        with tarfile.open(os.path.join(sal, nom), 'w', format=tarfile.USTAR_FORMAT) as t:
            def mete(n, d):
                ti = tarfile.TarInfo(n)
                ti.size = len(d)
                ti.mtime = 1764806400  # (fijo: la imagen sale igual cada vez)
                ti.mode = 0o644
                ti.uname = ti.gname = 'hispa'
                t.addfile(ti, io.BytesIO(d))
            mete('INDICE.TXT', ind.encode('utf-8'))
            for a, b, *_ in juegos[juego]:
                mete(a, b)
            for lic in sorted(lics[juego]):
                mete('licencias/' + lic, open(os.path.join(carpeta, 'licencias', lic), 'rb').read())
        print('haz_letras_sis: %s: %d letras, %d octetos' % (nom, len(juegos[juego]), os.path.getsize(os.path.join(sal, nom))))


main()
