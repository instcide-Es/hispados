#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/ext4/hazext4.py - lo de fuera de las pruebas de ext2/3/4
# de Hispa-64 (pruebas_ext464.sh): el árbol que se mete en las imágenes, las
# imágenes (con mke2fs -d, sin ser root y sin montar nada), lo que tiene que
# verse, y los retoques a mano de una imagen (con las sumas rehechas aquí,
# por otro camino que el del núcleo).
#   hazext4.py arbol CARPETA [--bloque N] [--grande]
#       el árbol de prueba (lo mismo siempre): archivos de todos los tamaños
#       de frontera, dispersos, troceados (árbol de extents con niveles),
#       una carpeta de miles de nombres (htree), nombres con ñ, acentos y de
#       255 octetos, enlaces cortos, largos, en cadena, en bucle, absolutos,
#       a carpetas y a nada, un tubo, enlaces duros. --grande: además uno
#       de más de 4 GB casi vacío (indirecto triple con bloques de 4 K).
#   hazext4.py esperado CARPETA [--escapado]
#       lo que tiene que decir «E4MIRA imagen arbol» (ordenado); --escapado:
#       como lo escribe EXT4PRB dentro de Hispa-64 (lo que no es ASCII, \xHH)
#   hazext4.py disco SALIDA gpt|mbr IMAGEN[:tipo]...
#       un disco con tabla de particiones (sfdisk, sin ser root) con cada
#       imagen en una partición (tipo: linux, luks o lvm; «luks» y «lvm» no
#       llevan imagen de verdad: solo la marca del principio)
#   hazext4.py variantes
#       los nombres de las imágenes que se saben hacer
#   hazext4.py imagen VARIANTE CARPETA IMAGEN
#       la imagen de esa variante con CARPETA dentro
#   hazext4.py toca IMAGEN sin_cerrar | sin_escribir RUTA | rompe_inodo RUTA |
#                          rompe_carpeta RUTA | cifrado
#       sin_cerrar: pone «needs_recovery» (y rehace la suma del superbloque)
#       sin_escribir RUTA: marca como «pedida y sin escribir» la primera
#           tirada del archivo (en una imagen sin metadata_csum)
#       rompe_inodo RUTA / rompe_carpeta RUTA: cambia un octeto del inodo, o
#           del primer bloque de la carpeta, sin rehacer su suma
#       cifrado: pone la función «encrypt» (y rehace la suma)
#   hazext4.py barra IMAGEN
#       [0.17, H17-3] un ext2 (1 K, sin sumas) con el árbol de siempre, y
#       /malo/bien.txt y una entrada que se llama «../../xyz» (con barras:
#       un disco preparado)
#   hazext4.py vacio64k IMAGEN
#       [0.17, H17-5] un ext4 de 64 K sin metadata_csum con /medianos (el árbol
#       de 65536) y un bloque de carpeta vacío detrás (expand_dir): su entrada
#       vacía mide el bloque entero, 65536, que se guarda como 65535 (o 0)
import os
import re
import struct
import subprocess
import sys
import zlib

SBIN = '/usr/sbin'


def azar_octetos(n, semilla):
    """n octetos que parecen al azar, los mismos siempre."""
    out = bytearray()
    x = (semilla * 2654435761 + 12345) & 0xFFFFFFFF
    while len(out) < n:
        x = (x * 1103515245 + 12345) & 0xFFFFFFFF
        out += struct.pack('<I', x ^ (x >> 15))
    return bytes(out[:n])


def escribe(r, datos):
    os.makedirs(os.path.dirname(r), exist_ok=True)
    with open(r, 'wb') as f:
        f.write(datos)


def haz_arbol(d, bloque, grande):
    os.makedirs(d)
    j = lambda *a: os.path.join(d, *a)
    escribe(j('hola.txt'), b'Hola desde Linux\n')
    escribe(j('vacio'), b'')
    # los tamaños de frontera (lo que cabe en el inodo, un bloque, los 12
    # directos, el indirecto sencillo y el doble)
    for k, n in enumerate([1, 59, 60, 61, 100, 157, 160, 1023, 1024, 1025, 2048, 4095, 4096, 4097, 12 * 1024, 12 * 1024 + 1,
                           48 * 1024, 48 * 1024 + 1, 268 * 1024 - 1, 268 * 1024 + 7, 300 * 1024, 1100 * 1024 + 3]):
        escribe(j('tamanos', 'de_%d.bin' % n), azar_octetos(n, k + 1))
    # dispersos: datos, un hueco grande, y datos al final
    with open(j('disperso.bin'), 'wb') as f:
        f.write(azar_octetos(5000, 77))
        f.seek(9 * 1024 * 1024)
        f.write(azar_octetos(3000, 78))
        f.seek(66 * 1024 * 1024 + 5)             # (pasa del indirecto doble con bloques de 1 K)
        f.write(b'el final')
    with open(j('hueco_al_final.bin'), 'wb') as f:
        f.write(b'principio')
        f.truncate(3 * 1024 * 1024 + 11)
    with open(j('todo_hueco.bin'), 'wb') as f:
        f.truncate(700000)
    # troceado: un bloque sí y otro no, muchas veces (el árbol de extents
    # no cabe en el inodo: con bloques de 1 K, dos niveles)
    with open(j('troceado.bin'), 'wb') as f:
        for i in range(1100):
            f.seek(i * 2 * bloque)
            f.write(azar_octetos(bloque, 1000 + i))
    # nombres
    escribe(j('año nuevo', 'ñandú.txt'), 'El ñandú corre por la pampa\n'.encode())
    escribe(j('año nuevo', 'Canción de cuna.txt'), 'Duérmete, niño\n'.encode())
    escribe(j('año nuevo', 'MAYÚS.txt'), b'una\n')
    escribe(j('año nuevo', 'mayús.txt'), b'otra\n')
    escribe(j('año nuevo', 'con espacios  dobles y punto final.'), b'x\n')
    escribe(j('año nuevo', '😀 cara.txt'), b'cara\n')
    escribe(j('año nuevo', 'ñ' * 127 + 'x'), b'255 octetos\n')
    escribe(j('año nuevo', 'a' * 255), b'255 letras\n')
    os.makedirs(j('carpeta vacía'))
    # hondo
    p = d
    for i in range(18):
        p = os.path.join(p, 'nivel%02d' % i)
    escribe(os.path.join(p, 'fondo.txt'), b'en el fondo\n')
    # una carpeta grande (htree) con algunas carpetas dentro
    os.makedirs(j('muchos'))
    for i in range(2600):
        escribe(j('muchos', 'documento_numero_%04d_de_la_asociacion.txt' % i), b'%d\n' % i)
    for i in range(40):
        escribe(j('muchos', 'carpeta_%02d' % i, 'dentro.txt'), b'c%d\n' % i)
    # una carpeta mediana (varios bloques, sin índice con bloques de 4 K)
    for i in range(150):
        escribe(j('medianos', 'm%03d' % i), b'm' * i)
    # enlaces duros
    os.link(j('hola.txt'), j('año nuevo', 'hola_otra_vez.txt'))
    # un tubo
    os.mkfifo(j('tubo'))
    # enlaces simbólicos
    e = lambda destino, *nombre: os.symlink(destino, j(*nombre))
    os.makedirs(j('enlaces'))
    e('../hola.txt', 'enlaces', 'corto')
    e('../año nuevo/ñandú.txt', 'enlaces', 'con_eñe')
    e('../tamanos', 'enlaces', 'a_carpeta')
    e('a_carpeta/de_4097.bin', 'enlaces', 'por_carpeta')
    e('/hola.txt', 'enlaces', 'absoluto')
    e('/enlaces/a_carpeta/de_100.bin', 'enlaces', 'absoluto_por_enlace')
    e('cadena2', 'enlaces', 'cadena1')
    e('cadena3', 'enlaces', 'cadena2')
    e('corto', 'enlaces', 'cadena3')
    e('bucle_b', 'enlaces', 'bucle_a')
    e('bucle_a', 'enlaces', 'bucle_b')
    e('no_existe', 'enlaces', 'roto')
    e('../hola.txt/dentro', 'enlaces', 'por_archivo')
    e('.', 'enlaces', 'yo_mismo')
    e('..', 'enlaces', 'arriba')
    e('../../../../hola.txt', 'enlaces', 'mas_arriba_que_la_raiz')
    e('./././/../muchos//carpeta_07/./dentro.txt', 'enlaces', 'con_puntos')
    e('x' * 59, 'enlaces', 'de_59')                     # (el más largo que cabe en el inodo)
    e('../' + 'tamanos/../' * 5 + 'tamanos/de_1023.bin', 'enlaces', 'largo')     # (más de 60: en un bloque)
    e('../' + './' * 440 + 'hola.txt', 'enlaces', 'muy_largo')                  # (casi 900 octetos)
    e('/tubo', 'enlaces', 'al_tubo')
    if grande:
        with open(j('enorme.bin'), 'wb') as f:
            f.write(b'el principio de uno enorme')
            f.seek(4 * 1024 ** 3 + 300 * 1024 ** 2)     # (4,3 GB: el indirecto triple con bloques de 4 K)
            f.write(b'y su final, pasados los 4 GB')


# ---- lo que tiene que verse ----
def crc_archivo(r):
    c = 0
    n = 0
    with open(r, 'rb') as f:
        while True:
            b = f.read(1 << 22)
            if not b:
                break
            c = zlib.crc32(b, c)
            n += len(b)
    return n, c


class Arbol:
    """El árbol como lo ve el lector: los enlaces se siguen dentro del
    volumen (los absolutos, desde su raíz), con tope de saltos."""

    def __init__(self, raiz):
        self.raiz = raiz
        self.saltos = 0

    def real(self, partes):
        return os.path.join(self.raiz, *partes) if partes else self.raiz

    def busca(self, carpeta, nombre):
        """El hijo «nombre» de la carpeta (una lista de trozos, sin enlaces):
        su lista de trozos, o None."""
        if nombre == '.':
            return carpeta
        if nombre == '..':
            return carpeta[:-1]
        h = carpeta + [nombre]
        return h if os.path.lexists(self.real(h)) else None

    def sigue(self, carpeta, partes):
        """Sigue «partes» (que está en «carpeta») mientras sea un enlace: a
        dónde se llega (trozos), o None."""
        while True:
            r = self.real(partes)
            if not os.path.islink(r):
                return partes
            self.saltos += 1
            if self.saltos > 40:
                return None
            t = os.readlink(r)
            base = [] if t.startswith('/') else list(carpeta)
            trozos = [x for x in t.split('/') if x]
            if not trozos:
                return base
            hijo = base
            for k, x in enumerate(trozos):
                if not os.path.isdir(self.real(base)) or os.path.islink(self.real(base)):
                    return None
                hijo = self.busca(base, x)
                if hijo is None:
                    return None
                if k + 1 < len(trozos):
                    hijo = self.sigue(base, hijo)
                    if hijo is None:
                        return None
                    base = hijo
            carpeta, partes = base, hijo

    def lineas(self):
        out = []
        self._anda([], out)
        return sorted(out)

    def _anda(self, carpeta, out):
        for n in os.listdir(self.real(carpeta)):
            p = carpeta + [n]
            r = self.real(p)
            ruta = '/' + '/'.join(p)
            if os.path.islink(r):
                self.saltos = 0
                f = self.sigue(carpeta, p)
                if f is None:
                    que = 'N'
                else:
                    fr = self.real(f)
                    if os.path.isdir(fr):
                        que = 'C'
                    elif os.path.isfile(fr):
                        que = 'A\t%d\t%d' % crc_archivo(fr)
                    else:
                        que = 'O'
                out.append('E\t%s\t%s\t-> %s' % (ruta, que, os.readlink(r)))
            elif os.path.isdir(r):
                out.append('C\t' + ruta)
                self._anda(p, out)
            elif os.path.isfile(r):
                out.append('A\t%s\t%d\t%d' % ((ruta,) + crc_archivo(r)))
            else:
                out.append('O\t' + ruta)


# ---- las imágenes ----
# VARIANTE: (megas, bloque, opciones de mke2fs, indexar las carpetas con e2fsck -D)
VARIANTES = {
    'ext4':        (192, 4096, ['-t', 'ext4'], True),
    'ext4-1k':     (192, 1024, ['-t', 'ext4', '-b', '1024'], True),
    'ext4-2k-128': (192, 2048, ['-t', 'ext4', '-b', '2048', '-I', '128'], True),
    'ext4-sin-indice': (192, 4096, ['-t', 'ext4'], False),
    'ext4-crc16':  (192, 4096, ['-t', 'ext4', '-O', '^metadata_csum,uninit_bg'], True),
    'ext4-32':     (192, 4096, ['-t', 'ext4', '-O', '^64bit,^flex_bg'], True),
    'ext4-clasico': (192, 4096, ['-t', 'ext4', '-O', '^has_journal,^extent,^64bit'], True),
    'ext4-en-linea': (192, 4096, ['-t', 'ext4', '-O', 'inline_data'], True),
    'ext4-en-linea-1k': (192, 1024, ['-t', 'ext4', '-b', '1024', '-I', '512', '-O', 'inline_data'], True),
    'ext4-bigalloc': (256, 4096, ['-t', 'ext4', '-O', 'bigalloc', '-C', '16384'], True),
    # [0.17, H17-4] con bloques de 1 K y bigalloc: s_first_data_block es 0, pero el superbloque va en el bloque 1
    'ext4-1k-bigalloc': (256, 1024, ['-t', 'ext4', '-b', '1024', '-O', 'bigalloc', '-C', '16384'], True),
    'ext4-meta-bg': (192, 1024, ['-t', 'ext4', '-b', '1024', '-g', '1024', '-O', 'meta_bg,^resize_inode'], True),
    'ext4-semilla': (192, 4096, ['-t', 'ext4', '-O', 'metadata_csum_seed', '-U', '0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0'], True),
    'ext4-inodo-1024': (192, 4096, ['-t', 'ext4', '-I', '1024'], True),
    'ext4-casefold': (192, 4096, ['-t', 'ext4', '-O', 'casefold', '-E', 'encoding=utf8'], True),
    'ext4-64k':    (320, 65536, ['-t', 'ext4', '-b', '65536'], True),
    'ext4-grupos': (192, 4096, ['-t', 'ext4', '-g', '2048', '-N', '8000', '-O', 'sparse_super2,large_dir'], True),
    'ext3':        (192, 4096, ['-t', 'ext3'], True),
    'ext3-1k':     (192, 1024, ['-t', 'ext3', '-b', '1024'], True),
    'ext2':        (192, 4096, ['-t', 'ext2'], False),
    'ext2-1k':     (192, 1024, ['-t', 'ext2', '-b', '1024'], True),
    'ext2-rev0':   (192, 1024, ['-t', 'ext2', '-b', '1024', '-r', '0'], False),
    # (con --grande: uno de 4,3 GB casi vacío, por el indirecto triple y por los extents)
    'ext3-grande': (256, 4096, ['-t', 'ext3'], True),
    'ext4-grande': (256, 4096, ['-t', 'ext4'], True),
}


def haz_imagen(variante, carpeta, imagen):
    megas, _bloque, ops, indexa = VARIANTES[variante]
    if os.path.exists(imagen):
        os.remove(imagen)
    with open(imagen, 'wb') as f:
        f.truncate(megas << 20)
    r = _mke2fs(variante, ops, carpeta, imagen)
    if r.returncode and '-r' in ops:
        # (los e2fsprogs nuevos ya no tienen «-r 0»: es «-E revision=0»)
        i = ops.index('-r')
        r = _mke2fs(variante, ops[:i] + ops[i + 2:] + ['-E', 'revision=' + ops[i + 1]], carpeta, imagen)
    if r.returncode:
        sys.stderr.write(r.stdout.decode(errors='replace'))
        return r.returncode
    if indexa:
        r = subprocess.run([SBIN + '/e2fsck', '-fyD', imagen], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode not in (0, 1):
            sys.stderr.write(r.stdout.decode(errors='replace'))
            return r.returncode
    # sana, según e2fsck
    r = subprocess.run([SBIN + '/e2fsck', '-fn', imagen], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.stderr.write(r.stdout.decode(errors='replace'))
    return r.returncode


def _mke2fs(variante, ops, carpeta, imagen):
    with open(imagen, 'r+b') as f:
        f.truncate(0)
        f.truncate(VARIANTES[variante][0] << 20)
    return subprocess.run([SBIN + '/mke2fs', '-q', '-F', '-L', 'Linux ' + variante[:10]] + _sin_e(ops) + ['-d', carpeta, imagen],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


def _sin_e(ops):
    """mke2fs solo admite un -E: el de la variante (si lo trae) y el del dueño de la raíz, juntos."""
    e = ['root_owner=1000:1000']
    resto = []
    i = 0
    while i < len(ops):
        if ops[i] == '-E':
            e.append(ops[i + 1])
            i += 2
        else:
            resto.append(ops[i])
            i += 1
    return resto + ['-E', ','.join(e)]


def haz_disco(salida, tabla, partes):
    """Un disco con tabla (GPT o MBR): cada parte, «IMAGEN» (de Linux),
    «luks» o «lvm» (16 MB con la marca)."""
    MB = 1 << 20
    trozos = []
    pos = MB
    for p in partes:
        if p == 'luks':
            d = b'LUKS\xba\xbe\x00\x02' + bytes(504)
            n = 16 * MB
        elif p == 'lvm':
            d = bytes(512) + b'LABELONE' + struct.pack('<QII', 1, 0, 32) + b'LVM2 001' + bytes(480)
            n = 16 * MB
        else:
            d = None
            n = (os.path.getsize(p) + MB - 1) // MB * MB
        trozos.append((pos, n, p, d))
        pos += n
    total = pos + MB
    if os.path.exists(salida):
        os.remove(salida)
    with open(salida, 'wb') as f:
        f.truncate(total)
        for ini, n, p, d in trozos:
            f.seek(ini)
            if d is not None:
                f.write(d)
                continue
            with open(p, 'rb') as g:
                # (sin escribir los huecos: la imagen es casi toda ceros)
                while True:
                    b = g.read(MB)
                    if not b:
                        break
                    if b.count(0) == len(b):
                        f.seek(len(b), 1)
                    else:
                        f.write(b)
    guion = 'label: %s\n' % ('gpt' if tabla == 'gpt' else 'dos')
    for ini, n, p, d in trozos:
        tipo = 'linux'
        if tabla != 'gpt':
            tipo = '83' if p not in ('luks', 'lvm') else ('8e' if p == 'lvm' else '83')
        elif p == 'lvm':
            tipo = 'E6D6D379-F507-44C2-A23C-238F2A3DF928'
        guion += 'start=%d, size=%d, type=%s\n' % (ini // 512, n // 512, tipo)
    r = subprocess.run([SBIN + '/sfdisk', '-q', salida], input=guion.encode(), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.stderr.write(r.stdout.decode(errors='replace'))
    return r.returncode


# ---- los retoques ----
T32C = []
for _i in range(256):
    _c = _i
    for _k in range(8):
        _c = (_c >> 1) ^ 0x82F63B78 if _c & 1 else _c >> 1
    T32C.append(_c)


def crc32c(c, b):
    for x in b:
        c = T32C[(c ^ x) & 0xFF] ^ (c >> 8)
    return c


def debugfs(imagen, orden):
    r = subprocess.run([SBIN + '/debugfs', '-R', orden, imagen], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return r.stdout.decode(errors='replace')


def super_bloque(f):
    f.seek(1024)
    return bytearray(f.read(1024))


def pon_super(f, sb):
    if struct.unpack_from('<I', sb, 0x64)[0] & 0x400:
        struct.pack_into('<I', sb, 0x3FC, crc32c(0xFFFFFFFF, sb[:0x3FC]))
    f.seek(1024)
    f.write(sb)


def sitio_inodo(imagen, ruta):
    """El octeto de la imagen donde empieza el inodo de «ruta»."""
    t = debugfs(imagen, 'imap ' + ruta)
    m = re.search(r'located at block (\d+), offset 0x([0-9a-f]+)', t)
    with open(imagen, 'rb') as f:
        sb = super_bloque(f)
    bloque = 1024 << struct.unpack_from('<I', sb, 0x18)[0]
    return int(m.group(1)) * bloque + int(m.group(2), 16), bloque


def toca(imagen, que, ruta=None):
    with open(imagen, 'r+b') as f:
        if que in ('sin_cerrar', 'cifrado'):
            sb = super_bloque(f)
            v = struct.unpack_from('<I', sb, 0x60)[0]
            struct.pack_into('<I', sb, 0x60, v | (0x4 if que == 'sin_cerrar' else 0x10000))
            pon_super(f, sb)
            return 0
        pos, bloque = sitio_inodo(imagen, ruta)
        if que == 'sin_escribir':
            # la primera tirada, en el inodo: su largo, con el bit de arriba
            f.seek(pos + 0x28)
            n = bytearray(f.read(60))
            if struct.unpack_from('<H', n, 0)[0] != 0xF30A or struct.unpack_from('<H', n, 6)[0] != 0:
                sys.stderr.write('el archivo no tiene sus tiradas en el inodo\n')
                return 1
            largo = struct.unpack_from('<H', n, 12 + 4)[0]
            struct.pack_into('<H', n, 12 + 4, largo | 0x8000)
            f.seek(pos + 0x28)
            f.write(n)
            print(largo * bloque)
            return 0
        if que == 'rompe_inodo':
            f.seek(pos + 0x10)                           # (la hora del último cambio)
            b = f.read(1)
            f.seek(pos + 0x10)
            f.write(bytes([b[0] ^ 0x55]))
            return 0
        if que == 'rompe_carpeta':
            t = debugfs(imagen, 'bmap %s 0' % ruta)
            b = int(t.strip().split()[-1])
            f.seek(b * bloque + 30)
            x = f.read(1)
            f.seek(b * bloque + 30)
            f.write(bytes([x[0] ^ 0x01]))
            return 0
    sys.stderr.write('¿%s?\n' % que)
    return 2


def barra(imagen):
    import tempfile
    t = os.path.join(tempfile.mkdtemp(), 'arbol')
    # (el árbol de siempre, para que EXT4PRB auto lo pruebe como a los demás, y /malo)
    haz_arbol(t, 1024, False)
    escribe(os.path.join(t, 'malo', 'bien.txt'), b'bien\n')
    escribe(os.path.join(t, 'malo', 'barraZZZZ'), b'fuera\n')
    if os.path.exists(imagen):
        os.remove(imagen)
    with open(imagen, 'wb') as f:
        f.truncate(192 << 20)
    r = subprocess.run([SBIN + '/mke2fs', '-q', '-F', '-t', 'ext2', '-b', '1024', '-L', 'barra', '-d', t, imagen],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.stderr.write(r.stdout.decode(errors='replace'))
        return 1
    d = bytearray(open(imagen, 'rb').read())
    if d.count(b'barraZZZZ') != 1:
        sys.stderr.write('«barraZZZZ» no sale una vez en la imagen\n')
        return 1
    i = d.index(b'barraZZZZ')
    d[i:i + 9] = b'../../xyz'
    open(imagen, 'wb').write(d)
    return 0


def vacio64k(carpeta, imagen):
    if os.path.exists(imagen):
        os.remove(imagen)
    with open(imagen, 'wb') as f:
        f.truncate(320 << 20)
    r = subprocess.run([SBIN + '/mke2fs', '-q', '-F', '-t', 'ext4', '-b', '65536', '-O', '^metadata_csum', '-L', 'vacio64k']
                       + _sin_e([]) + ['-d', carpeta, imagen], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.stderr.write(r.stdout.decode(errors='replace'))
        return 1
    debugfs_w = subprocess.run([SBIN + '/debugfs', '-w', '-R', 'expand_dir /medianos', imagen],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    t = debugfs(imagen, 'blocks /medianos').split()
    if debugfs_w.returncode or len(t) < 2:
        sys.stderr.write('expand_dir no ha añadido un bloque: %s\n' % debugfs_w.stdout.decode(errors='replace'))
        return 1
    with open(imagen, 'rb') as f:
        f.seek(int(t[-1]) * 65536 + 4)
        rec = struct.unpack('<H', f.read(2))[0]
    r = subprocess.run([SBIN + '/e2fsck', '-fn', imagen], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.stderr.write(r.stdout.decode(errors='replace'))
        return 1
    print(rec)
    return 0


def main(a):
    if len(a) >= 2 and a[0] == 'arbol':
        bloque = int(a[a.index('--bloque') + 1]) if '--bloque' in a else 4096
        haz_arbol(a[1], bloque, '--grande' in a)
        return 0
    if len(a) >= 2 and a[0] == 'esperado':
        t = ('\n'.join(Arbol(a[1]).lineas()) + '\n').encode('utf-8', 'surrogateescape')
        if '--escapado' in a:
            # como lo escribe EXT4PRB: lo de fuera de ASCII (y la barra), \xHH
            t = b''.join(bytes([c]) if c in (9, 10) or (0x20 <= c < 0x7F and c != 0x5C) else b'\\x%02x' % c for c in t)
        sys.stdout.buffer.write(t)
        return 0
    if a == ['variantes']:
        print(' '.join(VARIANTES))
        return 0
    if len(a) == 4 and a[0] == 'imagen':
        return haz_imagen(a[1], a[2], a[3])
    if len(a) >= 4 and a[0] == 'disco':
        return haz_disco(a[1], a[2], a[3:])
    if len(a) == 2 and a[0] == 'barra':
        return barra(a[1])
    if len(a) == 3 and a[0] == 'vacio64k':
        return vacio64k(a[1], a[2])
    if len(a) >= 3 and a[0] == 'toca':
        return toca(a[1], a[2], a[3] if len(a) > 3 else None)
    sys.stderr.write(__doc__ or 'uso: hazext4.py arbol|esperado|variantes|imagen|toca ...\n')
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
