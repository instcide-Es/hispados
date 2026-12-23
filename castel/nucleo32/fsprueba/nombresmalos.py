#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nombresmalos.py - (NOMBRES-DISCO) discos hechos a mano con nombres que no
pueden ser: «..\\..\\FUERA.TXT», «A\\B», «a/b», «c:d», con ? * " < > |, con
letras de control, acabados en punto o en espacio... Un disco normal no los
trae (Windows, Linux y Hispa-Pentium no dejan crearlos en una FAT); uno
preparado, sí. Para pruebas_nombres.sh (la parte 95).

    nombresmalos.py fat IMAGEN
        una FAT32 (sin tabla de particiones: el volumen solo), escrita aquí
        octeto a octeto con la norma pública de Microsoft («FAT: General
        Overview of On-Disk Format»): así se le pueden poner nombres largos y
        cortos que mkfs.fat y mtools no dejan.
    nombresmalos.py arbol CARPETA
        lo mismo como archivos de Linux (donde «\\», «:», «?»... son letras
        como otras), para exfat.py (exFAT), ntfs-3g (NTFS) y genisoimage
        (ISO 9660 con Rock Ridge).
    nombresmalos.py joliet IMAGEN
        en una ISO con Joliet hecha con el árbol de «arbolj», cambia los
        nombres de relleno (genisoimage no deja poner los malos) por los malos.
    nombresmalos.py arbolj CARPETA
        el árbol para la ISO con Joliet: los malos, con nombres de relleno.
    nombresmalos.py buenos
        los nombres que SÍ tienen que verse en \\MALOS\\DENTRO (uno por línea).
    nombresmalos.py fatmuchos IMAGEN N
        (ND-3) una FAT32 con \\MUCHOS (N entradas de nombre malo y una buena
        detrás: el tope de entradas saltadas) y \\POCAS (tres malas entre
        dos buenas: la cuenta de las que no se enseñan).
    nombresmalos.py fatamb IMAGEN
    nombresmalos.py arbolamb CARPETA
        (NOMBRES-DISCO 2, para pruebas_ambiguos.sh, la parte 96) una FAT32 y
        un árbol con nombres que no se distinguen: \\AMBI (dos archivos y dos
        carpetas cuyas letras no están en la 437 y se ven «__.txt» y «__»;
        «foto№1.jpg», que se ve «foto_1.jpg»; dos «Informe anual», con el
        mismo nombre corto donde se calcula; uno de más de 63 letras; y en
        la FAT, «A B.TXT» y «AB.TXT» sin nombre largo), \\CORTOS (parejas con
        el mismo nombre corto calculado) y \\DOS (los dos «__.txt», solos).

En todos: \\FUERA.TXT y \\HISPA\\X.BIN (adonde llevan «..\\..\\FUERA.TXT» y
«..\\..\\HISPA\\X.BIN» desde \\MALOS\\DENTRO), \\NORMAL (nombres largos de
verdad: tildes, eñes, espacios) y \\MALOS\\DENTRO (los malos, entre cuatro
buenos: el último bueno va detrás de todos los malos).
"""
import os, struct, sys

# los que no valen: (nombre, lo que lleva dentro)
MALOS = [
    '..\\..\\FUERA.TXT', '..\\..\\HISPA\\X.BIN', 'A\\B', 'a/b', 'c:d', 'C:\\FUERA2.TXT',
    'que?.txt', 'est*.txt', 'comi"llas.txt', 'men<or.txt', 'may>or.txt', 'tu|bo.txt',
    'con\x01trol.txt', 'con\x7fdel.txt', 'acaba en punto.', 'acaba en espacio ', '...', ' ',
    '..', '.',
]
# una carpeta mala (su nombre saca de la de destino) con un archivo dentro
CARPETA_MALA = '..\\..\\CARPMALA'
BUENOS = ['bueno.txt', 'Otro bueno con eñe.txt', 'A', 'último de la lista.txt']
NORMAL = ['Carta número 1.txt', 'Año nuevo.txt', 'LEEME.TXT', 'notas.txt', 'a+b c.txt',
          'Un nombre bastante más largo de lo normal, con comas y (paréntesis).txt', '.oculto', 'dos..puntos.txt']
NORMAL_CARPETA = 'Música española'
NORMAL_DENTRO = 'Canción de cuna.txt'


def texto(n):
    return ('soy ' + n + '\r\n').encode('cp437', 'replace')


# ----------------------------------------------------------------------------
#  La FAT32, a mano
# ----------------------------------------------------------------------------
SEC = 512
RESERVADOS = 32
CLUSTERS = 70000
FAT_SEC = ((CLUSTERS + 2) * 4 + SEC - 1) // SEC
TOTAL = RESERVADOS + 2 * FAT_SEC + CLUSTERS


class Fat32:
    def __init__(self):
        self.fat = [0x0FFFFFF8, 0x0FFFFFFF]
        self.datos = {}                 # cluster -> 512 octetos
        self.cortos = 0

    def guarda(self, b):
        """b, en clusters seguidos; da el primero (0 si no hay nada)"""
        if not b:
            return 0
        n = (len(b) + SEC - 1) // SEC
        primero = len(self.fat)
        for i in range(n):
            self.datos[primero + i] = b[i * SEC:(i + 1) * SEC].ljust(SEC, b'\0')
            self.fat.append(primero + i + 1 if i + 1 < n else 0x0FFFFFFF)
        return primero

    def corto_nuevo(self, nombre):
        """un nombre corto de 11 letras, único, para un nombre largo"""
        self.cortos += 1
        base = ''.join(c for c in nombre.upper() if c.isascii() and c.isalnum())[:4] or 'N'
        ext = ''
        if '.' in nombre.strip('.'):
            ext = ''.join(c for c in nombre.rsplit('.', 1)[1].upper() if c.isascii() and c.isalnum())[:3]
        return (base + '~%d' % self.cortos).ljust(8).encode('ascii') + ext.ljust(3).encode('ascii')

    @staticmethod
    def suma(once):
        s = 0
        for c in once:
            s = (((s & 1) << 7) + (s >> 1) + c) & 0xFF
        return s

    def entrada(self, once, atr, cluster, tam, largo=None):
        """los 32 octetos de una entrada, con los trozos de su nombre largo
        delante (largo: un texto, o una lista de números de 16 bits)"""
        e = b''
        if largo is not None:
            u = [ord(c) for c in largo] if isinstance(largo, str) else list(largo)
            if len(u) % 13:
                u.append(0)
                while len(u) % 13:
                    u.append(0xFFFF)
            n = len(u) // 13
            s = self.suma(once)
            for k in range(n, 0, -1):
                t = u[(k - 1) * 13:k * 13]
                e += struct.pack('<B10sBBB12sH4s', k | (0x40 if k == n else 0), struct.pack('<5H', *t[0:5]), 0x0F, 0, s,
                                 struct.pack('<6H', *t[5:11]), 0, struct.pack('<2H', *t[11:13]))
        # (fechas: 22/12/2026, 12:00)
        fecha = (46 << 9) | (12 << 5) | 22
        hora = 12 << 11
        e += struct.pack('<11sBBBHHHHHHHI', once, atr, 0, 0, hora, fecha, fecha, cluster >> 16, hora, fecha, cluster & 0xFFFF, tam)
        return e

    def carpeta(self, hijos, padre, raiz=False):
        """hijos: lista de (once o None, largo o None, atributos, datos o lista de hijos).
        Da el primer cluster de la carpeta."""
        # el sitio de la carpeta se reserva antes (para el «.» de dentro) y se llena después
        n_ent = (0 if raiz else 2)
        hechos = []
        for once, largo, atr, que in hijos:
            if once is None:
                once = self.corto_nuevo(largo)
            hechos.append([once, largo, atr, que])
            n_ent += 1 + (0 if largo is None else (len(largo) + 13) // 13 if len(largo) % 13 else len(largo) // 13)
        n_cl = max(1, (n_ent * 32 + SEC - 1) // SEC)
        yo = len(self.fat)
        for i in range(n_cl):
            self.datos[yo + i] = bytes(SEC)
            self.fat.append(yo + i + 1 if i + 1 < n_cl else 0x0FFFFFFF)
        b = b''
        if not raiz:
            b += self.entrada(b'.          ', 0x10, yo, 0)
            b += self.entrada(b'..         ', 0x10, 0 if padre == 2 else padre, 0)
        for once, largo, atr, que in hechos:
            if isinstance(que, list):
                cl = self.carpeta(que, yo)
                b += self.entrada(once, atr | 0x10, cl, 0, largo)
            elif isinstance(que, int):
                b += self.entrada(once, atr, que, 0, largo)     # (una entrada que apunta a un cluster dado)
            else:
                b += self.entrada(once, atr, self.guarda(que), len(que), largo)
        assert len(b) <= n_cl * SEC, (len(b), n_cl)
        for i in range(n_cl):
            self.datos[yo + i] = b[i * SEC:(i + 1) * SEC].ljust(SEC, b'\0')
        return yo

    def escribe(self, imagen):
        arr = bytearray(SEC)
        arr[0:3] = b'\xEB\x58\x90'
        arr[3:11] = b'HISPAMAL'
        struct.pack_into('<HBHBHHBHHHII', arr, 11, SEC, 1, RESERVADOS, 2, 0, 0, 0xF8, 0, 63, 255, 0, TOTAL)
        struct.pack_into('<IHHIHH12sBBBI11s8s', arr, 36, FAT_SEC, 0, 0, 2, 1, 6, bytes(12), 0x80, 0, 0x29, 0x4D414C4F, b'NOMBRESMAL ', b'FAT32   ')
        arr[510:512] = b'\x55\xAA'
        info = bytearray(SEC)
        struct.pack_into('<I', info, 0, 0x41615252)
        struct.pack_into('<III', info, 484, 0x61417272, CLUSTERS + 2 - len(self.fat), len(self.fat))
        struct.pack_into('<I', info, 508, 0xAA550000)
        fat = struct.pack('<%dI' % len(self.fat), *self.fat).ljust(FAT_SEC * SEC, b'\0')
        with open(imagen, 'wb') as f:
            f.truncate(TOTAL * SEC)
            for base in (0, 6):
                f.seek(base * SEC)
                f.write(arr)
                f.write(info)
            f.seek(RESERVADOS * SEC)
            f.write(fat)
            f.write(fat)
            ini = RESERVADOS + 2 * FAT_SEC
            for cl, b in self.datos.items():
                f.seek((ini + cl - 2) * SEC)
                f.write(b)


def haz_fat(imagen):
    v = Fat32()
    A = 0x20
    dentro = [(None, BUENOS[0], A, texto(BUENOS[0])), (None, BUENOS[1], A, texto(BUENOS[1])),
              (b'A          ', None, 0, [(b'B          ', None, A, texto('A\\B, el de verdad'))])]
    for n in MALOS:
        dentro.append((None, n, A, texto('MALO ' + n)))
    # una carpeta cuyo nombre largo saca de la carpeta de destino
    dentro.append((None, CARPETA_MALA, 0, [(b'DENTRO  TXT', None, A, texto('MALO dentro de la carpeta mala'))]))
    # solo de la FAT: el corto, tal cual viene (sin nombre largo)
    dentro.append((b'F\\G     TXT', None, A, texto('MALO corto con barra')))
    dentro.append((b'X:Y     TXT', None, A, texto('MALO corto con dos puntos')))
    dentro.append((b'CT\x01L    TXT', None, A, texto('MALO corto con letra de control')))
    dentro.append((b'P?Q*    TXT', None, A, texto('MALO corto con comodines')))
    # el largo bueno y el corto malo (los programas usan los dos)
    dentro.append((b'M/L     TXT', 'largo bueno de corto malo.txt', A, texto('MALO largo bueno, corto malo')))
    # un «..» que no es carpeta, y un «.» con nombre largo
    dentro.append((b'..         ', None, A, texto('MALO dos puntos que es archivo')))
    dentro.append((b'.          ', 'punto con largo', 0x10, 2))
    # un nombre largo con un cero en medio: se queda en lo de antes del cero
    # («cero» es un nombre bueno: se ve)
    dentro.append((b'CERO~99 TXT', [ord(c) for c in 'cero'] + [0] + [ord(c) for c in '\\..\\X'], A, texto('cero')))
    dentro.append((None, BUENOS[3], A, texto(BUENOS[3])))
    normal = [(None, n, A, texto(n)) for n in NORMAL if n != 'LEEME.TXT']
    normal.append((b'LEEME   TXT', None, A, texto('LEEME.TXT')))
    normal.append((None, NORMAL_CARPETA, 0, [(None, NORMAL_DENTRO, A, texto(NORMAL_DENTRO))]))
    raiz = [
        (b'FUERA   TXT', None, A, texto('FUERA: esto no se pidió copiar')),
        (b'FUERA2  TXT', None, A, texto('FUERA2')),
        (b'HISPA      ', None, 0, [(b'X       BIN', None, A, texto('X.BIN de la carpeta HISPA del disco malo'))]),
        (b'CARPMALA   ', None, 0, [(b'DENTRO  TXT', None, A, texto('CARPMALA de la raíz'))]),
        (b'NORMAL     ', None, 0, normal),
        (b'MALOS      ', None, 0, [(b'DENTRO     ', None, 0, dentro)]),
    ]
    r = v.carpeta(raiz, 0, raiz=True)
    assert r == 2
    v.escribe(imagen)


# ----------------------------------------------------------------------------
#  El árbol de Linux (exFAT, NTFS, ISO con Rock Ridge)
# ----------------------------------------------------------------------------
def pon(ruta, b):
    with open(ruta, 'wb') as f:
        f.write(b)


def haz_arbol(c, relleno=False):
    os.makedirs(c + '/HISPA')
    os.makedirs(c + '/CARPMALA')
    os.makedirs(c + '/NORMAL/' + NORMAL_CARPETA)
    d = c + '/MALOS/DENTRO'
    os.makedirs(d + '/A')
    pon(c + '/FUERA.TXT', texto('FUERA: esto no se pidió copiar'))
    pon(c + '/FUERA2.TXT', texto('FUERA2'))
    pon(c + '/HISPA/X.BIN', texto('X.BIN de la carpeta HISPA del disco malo'))
    pon(c + '/CARPMALA/DENTRO.TXT', texto('CARPMALA de la raíz'))
    for n in NORMAL:
        pon(c + '/NORMAL/' + n, texto(n))
    pon(c + '/NORMAL/' + NORMAL_CARPETA + '/' + NORMAL_DENTRO, texto(NORMAL_DENTRO))
    for n in BUENOS:
        if n != 'A':
            pon(d + '/' + n, texto(n))
    pon(d + '/A/B', texto('A\\B, el de verdad'))
    k = 0
    for n in MALOS:
        if '/' in n or n in ('.', '..'):
            continue                    # (Linux no deja)
        if relleno:
            k += 1
            if nombre_relleno(k, n) is not None:
                pon(d + '/' + nombre_relleno(k, n), texto('MALO ' + n))
        else:
            pon(d + '/' + n, texto('MALO ' + n))
    m = d + '/' + (nombre_relleno(99, CARPETA_MALA) if relleno else CARPETA_MALA)
    os.makedirs(m)
    pon(m + '/DENTRO.TXT', texto('MALO dentro de la carpeta mala'))


def nombre_relleno(k, n):
    """un nombre que genisoimage deja en Joliet, del mismo largo que n"""
    return ('zq%02d' % k + 'w' * 64)[:max(len(n), 4)] if len(n) >= 4 else None


def joliet(imagen):
    """los nombres de relleno de la ISO (en UCS-2, primero el octeto alto), por los malos"""
    with open(imagen, 'rb') as f:
        b = bytearray(f.read())
    k = 0
    cambios = []
    for n in MALOS:
        if '/' in n or n in ('.', '..'):
            continue
        k += 1
        cambios.append((k, n))
    cambios.append((99, CARPETA_MALA))
    hechos = 0
    for k, n in cambios:
        r = nombre_relleno(k, n)
        if r is None:
            continue
        viejo = r.encode('utf-16-be')
        nuevo = n.encode('utf-16-be')
        assert len(viejo) == len(nuevo)
        i = b.find(viejo)
        veces = 0
        while i >= 0:
            b[i:i + len(viejo)] = nuevo
            veces += 1
            i = b.find(viejo, i + len(nuevo))
        if veces == 0:
            sys.exit('joliet: no está el relleno de ' + repr(n))
        hechos += 1
    with open(imagen, 'wb') as f:
        f.write(b)
    print('joliet: %d nombres cambiados' % hechos)


# ----------------------------------------------------------------------------
#  (NOMBRES-DISCO 2) Los nombres que no se distinguen: letras que no están en
#  la 437 (se enseñan con «_») y nombres cortos calculados que coinciden
# ----------------------------------------------------------------------------
LARGUISIMO = 'Un nombre muy largo de mas de sesenta y tres letras para ver que la busqueda no lo corta al abrirlo.txt'
# (nombre, lo que dice): en \AMBI
AMBIGUOS = [
    ('\u65e5\u672c.txt', 'soy el de Japon'),           # los dos se ven «__.txt»
    ('\u4e2d\u56fd.txt', 'soy el de China'),
    ('foto\u21161.jpg', 'soy la foto con el signo de numero'),   # «foto_1.jpg»
    ('solo\u2116.txt', 'soy el unico con signo'),       # «solo_.txt», y no hay otro
    ('Informe anual 2025.txt', 'soy el de 2025'),       # los dos, INFORM~1.TXT (donde el corto se calcula)
    ('Informe anual 2026.txt', 'soy el de 2026'),
    ('\u00faltimo d\u00eda.txt', 'soy el ultimo dia'),
    (LARGUISIMO, 'soy el larguisimo'),
    ('normal.txt', 'soy el normal'),
]
# dos carpetas que se ven «__»
AMBIGUAS = [('\u65e5\u672c', 'soy el de dentro de Japon'), ('\u4e2d\u56fd', 'soy el de dentro de China')]


# \CORTOS: parejas con el mismo nombre corto calculado (y sin letras raras:
# al copiarlas a otra carpeta no hay nada que reemplazar); \DOS: solo los dos
# que se ven «__.txt». Para Mi equipo (copiar la carpeta, borrar uno)
CORTOS = [
    ('Informe anual 2025.txt', 'soy el de 2025'),
    ('Informe anual 2026.txt', 'soy el de 2026'),
    ('IMG_20261201_101010.jpg', 'soy la foto de las 10:10:10'),
    ('IMG_20261201_101011.jpg', 'soy la foto de las 10:10:11'),
]
DOS = AMBIGUOS[:2]
# (ND-8) \CAMARA: setenta archivos con «_» en su nombre de verdad (las fotos
# de una cámara) y, DESPUÉS, los dos que se ven «__.txt»: COPY *.* no puede
# dejar de verlos por haber apuntado antes los otros setenta.
CAMARA = [('IMG_%04d.txt' % k, 'soy la foto %d' % k) for k in range(1, 71)] + DOS
# \RAYAS: un nombre con letras de fuera y otro que se llama DE VERDAD como
# se ve el primero, en los dos órdenes (en la FAT, el orden es este)
RAYAS = [
    ('\u65e5x.txt', 'soy el de Japon con x'),          # «_x.txt»
    ('_x.txt', 'soy el que se llama raya x'),
    ('_y.txt', 'soy el que se llama raya y'),
    ('\u2116y.txt', 'soy el del signo con y'),          # «_y.txt»
    ('a_b.txt', 'soy a raya b'),                        # y uno con raya, solo
]

# (ND-8a) \ACENTO (solo en la FAT, hecha a mano: los otros sistemas no dejan
# tener los dos): dos nombres con una letra de fuera que solo se distinguen
# por la caja de una letra con acento («_á.txt» y «_Á.txt»): para el disco de
# destino son el mismo nombre
ACENTO = [
    ('\u65e5\u00e1.txt', 'soy el de la a minuscula'),
    ('\u65e5\u00c1.txt', 'soy el de la A mayuscula'),
]


def dice(t):
    return (t + '\r\n').encode('ascii')


def haz_fat_amb(imagen):
    v = Fat32()
    A = 0x20
    ambi = [(None, n, A, dice(t)) for n, t in AMBIGUOS]
    for n, t in AMBIGUAS:
        ambi.append((None, n, 0, [(b'DENTRO  TXT', None, A, dice(t))]))
    # solo de la FAT: un nombre corto con un espacio en medio, sin nombre
    # largo, y otro que se llama como él sin el espacio
    ambi.append((b'A B     TXT', None, A, dice('soy A B, con espacio')))
    ambi.append((b'AB      TXT', None, A, dice('soy AB, sin espacio')))
    cortos = [(None, n, A, dice(t)) for n, t in CORTOS]
    dos = [(None, n, A, dice(t)) for n, t in DOS]
    camara = [(None, n, A, dice(t)) for n, t in CAMARA]
    rayas = [(None, n, A, dice(t)) for n, t in RAYAS]
    acento = [(None, n, A, dice(t)) for n, t in ACENTO]
    raiz = [(b'AMBI       ', None, 0, ambi), (b'CORTOS     ', None, 0, cortos), (b'DOS        ', None, 0, dos),
            (b'CAMARA     ', None, 0, camara), (b'RAYAS      ', None, 0, rayas), (b'LEE        ', None, 0, [(None, n, A, dice(t)) for n, t in DOS]),
            (b'RAIZ    TXT', None, A, dice('soy el de la raiz')), (b'ACENTO     ', None, 0, acento)]
    assert v.carpeta(raiz, 0, raiz=True) == 2
    v.escribe(imagen)


def haz_fat_muchos(imagen, n):
    """(ND-3) \\MUCHOS: n entradas con «?» en el nombre (no se dan) y una
    buena detrás de todas; \\POCAS: tres malas entre dos buenas"""
    v = Fat32()
    A = 0x20
    muchos = [(b'M%05d? TXT' % k, None, A, b'') for k in range(n)]
    muchos.append((b'BUENO   TXT', None, A, dice('soy el bueno de detras')))
    pocas = [(b'UNO     TXT', None, A, dice('uno')), (b'A?      TXT', None, A, b''), (b'B*      TXT', None, A, b''),
             (b'C|      TXT', None, A, b''), (b'DOS     TXT', None, A, dice('dos'))]
    raiz = [(b'MUCHOS     ', None, 0, muchos), (b'POCAS      ', None, 0, pocas)]
    assert v.carpeta(raiz, 0, raiz=True) == 2
    v.escribe(imagen)


LLENA = 330


def haz_arbol_amb(c):
    os.makedirs(c + '/AMBI')
    for n, t in AMBIGUOS:
        pon(c + '/AMBI/' + n, dice(t))
    for n, t in AMBIGUAS:
        os.makedirs(c + '/AMBI/' + n)
        pon(c + '/AMBI/' + n + '/DENTRO.TXT', dice(t))
    for carpeta, lista in (('CORTOS', CORTOS), ('DOS', DOS), ('CAMARA', CAMARA), ('RAYAS', RAYAS), ('LEE', DOS)):     # (\LEE: los dos «__.txt», para ponerlos de solo lectura: ND-5 y ND-10)
        os.makedirs(c + '/' + carpeta)
        for n, t in lista:
            pon(c + '/' + carpeta + '/' + n, dice(t))
    # (ND-8) \LLENA (no en la FAT32): más nombres con letras de fuera, todos
    # distintos, de los que caben en la lista de COPY (32768 octetos; cada
    # uno, sus 100 letras y 2 más: caben 321). Los que no caben no se copian,
    # y se dice
    os.makedirs(c + '/LLENA')
    for k in range(LLENA):
        pon(c + '/LLENA/\u65e5' + 'x' * 91 + '%04d.txt' % k, dice('soy el %d' % k))
    pon(c + '/RAIZ.TXT', dice('soy el de la raiz'))


def bmp(ancho, alto, r, g, b):
    """una imagen BMP de 24 bits de un solo color"""
    fila = bytes((b, g, r)) * ancho
    fila += b'\0' * (-len(fila) % 4)
    datos = fila * alto
    return (b'BM' + struct.pack('<IHHI', 54 + len(datos), 0, 0, 54)
            + struct.pack('<IiiHHIIiiII', 40, ancho, alto, 1, 24, 0, len(datos), 2835, 2835, 0, 0) + datos)


def haz_arbol_abrir(c):
    """(ND-9) lo que abre Mi equipo con otros programas: \\VER, dos imágenes
    «Informe anual» (el mismo nombre corto), una roja y otra verde; y
    \\LARGA, un archivo con una ruta de 253 letras (E:\\LARGA\\ y cuatro
    carpetas de 58), que no cabe en los argumentos de un programa"""
    os.makedirs(c + '/VER')
    pon(c + '/VER/Informe anual 2025.bmp', bmp(160, 120, 0xFF, 0x00, 0x00))
    pon(c + '/VER/Informe anual 2026.bmp', bmp(160, 120, 0x00, 0xC0, 0x00))
    # cada carpeta, con una hermana que tiene su mismo nombre corto
    # (ABBBBB~1): Mi equipo, entonces, da la ruta con los nombres largos
    def baja(d, nivel):
        if nivel == 4:
            pon(d + '/zeta.txt', dice('soy el de la ruta larga'))
            return
        for ultima in 'bc':
            os.makedirs(d + '/a' + 'b' * 56 + ultima)
            baja(d + '/a' + 'b' * 56 + ultima, nivel + 1)
    os.makedirs(c + '/LARGA')
    baja(c + '/LARGA', 0)


def main():
    a = sys.argv[1:]
    if len(a) == 3 and a[0] == 'fatmuchos':
        return haz_fat_muchos(a[1], int(a[2]))
    if len(a) == 2 and a[0] == 'fatamb':
        return haz_fat_amb(a[1])
    if len(a) == 2 and a[0] == 'arbolabrir':
        return haz_arbol_abrir(a[1])
    if len(a) == 2 and a[0] == 'arbolamb':
        return haz_arbol_amb(a[1])
    if len(a) == 2 and a[0] == 'fat':
        haz_fat(a[1])
    elif len(a) == 2 and a[0] == 'arbol':
        haz_arbol(a[1])
    elif len(a) == 2 and a[0] == 'arbolj':
        haz_arbol(a[1], relleno=True)
    elif len(a) == 2 and a[0] == 'joliet':
        joliet(a[1])
    elif a == ['buenos']:
        print('\n'.join(BUENOS))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
