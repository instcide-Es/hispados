#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""tests/juegos/repack/haz_arc_grande.py SALIDA.ARC [MEGAS] [--lista LISTA.TXT] [--relleno MEGAS2]

(REPACK, 0.8.27) Hace un archivo .arc de FreeArc GRANDE para medir lo que
tarda la unarc.dll de verdad en extraerlo dentro de Hispa-Pentium (la
lentitud del instalador del Half-Life de Carlos). Sin el FreeArc de nadie:
el formato es el de la documentación y de la lectura de unarc (bloques de
datos «sólidos», el bloque del directorio, el del pie y su descriptor con
«ArC\\1» al final), y cada método se escribe aquí:

  - bloque 1, «rep:96mb+delta+lzma:64mb:normal:bt4:32» (como un «repack»:
    tres métodos encadenados, cada uno en su hilo al extraer): el REP de
    verdad (las repeticiones lejanas que el propio generador sabe dónde ha
    puesto), DELTA (en bloques, sin tablas) y LZMA (el de Python, en crudo
    y con marca de fin, con los lc/lp/pb de FreeArc: 3/0/2);
  - bloque 2, «lzma:16mb:normal:bt4:32» solo;
  - bloque 3, «storing» (lo que ya va comprimido: vídeo, sonido).

El contenido es variado y comprimible (texto, tablas de números, código de
mentira, bloques repetidos lejos, y un 15 % de azar que no comprime), y
siempre el mismo para el mismo tamaño (azar con semilla). Escribe además
LISTA.TXT con «nombre tamaño crc32» de cada archivo, para comprobar lo
extraído. Python sin nada de fuera (lzma, zlib).

(0.8.29, ARCHIVOS GRANDES) Con --relleno MEGAS2, un cuarto bloque «storing»
con MEGAS2 megas más (archivos RELLENOnn.BIN de hasta 1 GB, en
VALVE\\RELLENO), escrito a trozos, sin tenerlo en memoria: para un .arc de
más de 2 GB (el de Carlos, 2,6 GB) o de más de 4 GB. Lo de dentro sale de un
mega al azar girado en cada trozo: no comprime, y cada mega es distinto."""
import lzma, random, struct, sys, zlib

MB = 1 << 20


def entero(n):
    """los enteros de longitud variable de FreeArc (readInteger)"""
    if n < (1 << 7):
        return struct.pack('<B', n << 1)
    if n < (1 << 14):
        return struct.pack('<H', (n << 2) | 1)
    if n < (1 << 21):
        return struct.pack('<I', (n << 3) | 3)[:3]
    if n < (1 << 28):
        return struct.pack('<I', (n << 4) | 7)
    if n < (1 << 35):
        return struct.pack('<Q', (n << 5) | 15)[:5]
    if n < (1 << 42):
        return struct.pack('<Q', (n << 6) | 31)[:6]
    if n < (1 << 49):
        return struct.pack('<Q', (n << 7) | 63)[:7]
    if n < (1 << 56):
        return struct.pack('<Q', (n << 8) | 127)
    return b'\xff' + struct.pack('<Q', n)


def cadena(s):
    return s.encode('ascii') + b'\0'


def crc(d):
    return zlib.crc32(d) & 0xFFFFFFFF


PALABRAS = ('el la de que y en los se del las un por con no una su para es al lo como '
            'mas pero sus le ya o este si porque esta entre cuando muy sin sobre también '
            'me hasta hay donde quien desde todo nos durante todos uno les ni contra otros '
            'motor juego nivel mapa textura sonido modelo arma enemigo puerta laboratorio '
            'cientifico guardia tren radio luz sombra agua fuego camino salida entrada').split()


def texto(r, n):
    out, tam = [], 0
    while tam < n:
        lin = ' '.join(r.choice(PALABRAS) for _ in range(r.randint(4, 14))) + '.\r\n'
        out.append(lin)
        tam += len(lin)
    return ''.join(out).encode('latin-1')[:n]


def tabla(r, n):
    """registros de 16 octetos con números que crecen poco (lo de DELTA)"""
    out = bytearray()
    a, b, c = r.randint(0, 1000), r.randint(0, 1 << 20), 0
    while len(out) < n:
        a += r.randint(0, 3)
        b += r.randint(-8, 8)
        c = (c + 1) & 0xFFFF
        out += struct.pack('<IiHHI', a, b, c, 0x4C41, r.randint(0, 255))
    return bytes(out[:n])


def codigo(r, n):
    """«código máquina» de mentira: pocas instrucciones que se repiten"""
    ops = [b'\x55\x8b\xec', b'\x83\xec\x10', b'\x8b\x45\x08', b'\x89\x45\xfc', b'\xe8',
           b'\x5d\xc3', b'\x33\xc0', b'\x50', b'\x6a\x00', b'\xff\x15']
    out = bytearray()
    while len(out) < n:
        o = r.choice(ops)
        out += o
        if o in (b'\xe8', b'\xff\x15'):
            out += struct.pack('<I', r.randint(0x401000, 0x480000))
    return bytes(out[:n])


def azar(r, n):
    return r.getrandbits(8 * n).to_bytes(n, 'little')


class Rep:
    """los datos, como literales y copias (las de REP: hacia atrás)"""
    def __init__(self):
        self.datos = bytearray()
        self.ops = []          # (literal, distancia, largo)
        self.lit = bytearray()

    def literal(self, d):
        self.datos += d
        self.lit += d

    def copia(self, distancia, largo):
        ini = len(self.datos) - distancia
        for k in range(0, largo, distancia):       # (puede solaparse)
            t = min(distancia, largo - k)
            self.datos += self.datos[ini + k:ini + k + t]
        self.ops.append((bytes(self.lit), distancia, largo))
        self.lit = bytearray()

    def flujo(self, bloque_rep):
        """lo que lee rep_decompress: BlockSize y bloques [tam][num][lens][offsets][datalens][literales], 0 al final"""
        out = bytearray(struct.pack('<I', bloque_rep))
        ops = self.ops + [(bytes(self.lit), None, None)]
        k = 0
        while k < len(ops):
            parte, tam = [], 0
            while k < len(ops) and (not parte or tam < 4 * MB):
                parte.append(ops[k])
                tam += len(ops[k][0])
                k += 1
            # el último grupo de un bloque es el literal final (sin copia)
            if parte[-1][1] is not None:
                parte.append((b'', None, None))
            num = len(parte) - 1
            cab = struct.pack('<I', num)
            cab += b''.join(struct.pack('<i', p[2]) for p in parte[:-1])
            cab += b''.join(struct.pack('<i', p[1]) for p in parte[:-1])
            cab += b''.join(struct.pack('<i', len(p[0])) for p in parte)
            cuerpo = cab + b''.join(p[0] for p in parte)
            out += struct.pack('<I', len(cuerpo)) + cuerpo
        out += struct.pack('<I', 0)
        return bytes(out)


def delta(d):
    """lo que lee delta_decompress: [tam][tablas=0][datos] en bloques de 8 MB"""
    out = bytearray()
    for k in range(0, len(d), 8 * MB):
        t = d[k:k + 8 * MB]
        out += struct.pack('<ii', len(t), 0) + t
    return bytes(out)


def lzma_freearc(d, dic):
    f = [{'id': lzma.FILTER_LZMA1, 'dict_size': dic, 'lc': 3, 'lp': 0, 'pb': 2,
          'mode': lzma.MODE_FAST, 'nice_len': 32, 'mf': lzma.MF_HC4}]
    return lzma.compress(d, format=lzma.FORMAT_RAW, filters=f)


def main():
    args = [a for a in sys.argv[1:]]
    lista = None
    if '--lista' in args:
        k = args.index('--lista')
        lista = args[k + 1]
        del args[k:k + 2]
    relleno = 0
    if '--relleno' in args:
        k = args.index('--relleno')
        relleno = int(args[k + 1])
        del args[k:k + 2]
    salida = args[0]
    megas = int(args[1]) if len(args) > 1 else 300
    r = random.Random(0x0827 + megas)
    total = megas * MB
    # (las partes: 65 % en el bloque de REP+DELTA+LZMA, 20 % solo LZMA, 15 % guardado)
    t1, t2 = total * 65 // 100, total * 20 // 100
    t3 = total - t1 - t2

    archivos = []   # (nombre, carpeta, datos, bloque)

    # ---- bloque 1: varios archivos, con repeticiones lejanas entre ellos ----
    rep = Rep()
    nombres1 = []
    hechos = 0
    k = 0
    while hechos < t1:
        tam = min(t1 - hechos, r.choice((2, 3, 5, 8, 12)) * MB)
        ini = len(rep.datos)
        while len(rep.datos) - ini < tam:
            falta = tam - (len(rep.datos) - ini)
            tipo = r.random()
            n = min(falta, r.randint(64 * 1024, 1 * MB))
            if tipo < 0.18 and len(rep.datos) > 2 * MB:
                # un trozo que ya salió hace mucho (un mapa con las mismas texturas)
                dist = r.randint(1 * MB, min(len(rep.datos), 90 * MB))
                dist = min(dist, len(rep.datos))
                rep.copia(dist, min(n, dist * 4))
            elif tipo < 0.45:
                rep.literal(texto(r, n))
            elif tipo < 0.65:
                rep.literal(tabla(r, n))
            elif tipo < 0.90:
                rep.literal(codigo(r, n))
            else:
                rep.literal(azar(r, n))
        nombres1.append(('PAK%03d.DAT' % k, 'VALVE', tam))
        hechos += tam
        k += 1
    datos1 = bytes(rep.datos[:t1])
    # (lo de más de la última copia se quita del último archivo: no; se ajusta el tamaño)
    if len(rep.datos) != t1:
        ultimo = nombres1[-1]
        nombres1[-1] = (ultimo[0], ultimo[1], ultimo[2] + len(rep.datos) - t1)
        datos1 = bytes(rep.datos)
    pos = 0
    for nom, car, tam in nombres1:
        archivos.append((nom, car, datos1[pos:pos + tam], 0))
        pos += tam
    flujo1 = lzma_freearc(delta(rep.flujo(96 * MB)), 64 * MB)

    # ---- bloque 2: texto y tablas, solo LZMA ----
    datos2 = bytearray()
    k = 0
    while len(datos2) < t2:
        tam = min(t2 - len(datos2), r.choice((1, 2, 4)) * MB)
        d = texto(r, tam) if k % 2 == 0 else tabla(r, tam)
        archivos.append(('DATOS%02d.TXT' % k if k % 2 == 0 else 'TABLA%02d.BIN' % k, 'VALVE\\DATOS', d, 1))
        datos2 += d
        k += 1
    flujo2 = lzma_freearc(bytes(datos2), 16 * MB)

    # ---- bloque 3: lo que no comprime, guardado ----
    datos3 = bytearray()
    k = 0
    while len(datos3) < t3:
        tam = min(t3 - len(datos3), r.choice((3, 6, 9)) * MB)
        d = azar(r, tam)
        archivos.append(('PISTA%02d.WAV' % k, 'VALVE\\MEDIA', d, 2))
        datos3 += d
        k += 1
    flujo3 = bytes(datos3)

    metodos = ['rep:96mb+delta+lzma:64mb:normal:bt4:32', 'lzma:16mb:normal:bt4:32', 'storing']
    flujos = [flujo1, flujo2, flujo3]
    nb = 3
    # (los de --relleno: nombre, carpeta, tamaño, crc; se escriben luego, a trozos)
    grandes = []
    if relleno:
        metodos.append('storing')
        nb = 4
        base_r = azar(r, MB)
        k = 0
        quedan = relleno
        while quedan > 0:
            m = min(quedan, 1024)
            grandes.append(['RELLENO%02d.BIN' % k, 'VALVE\\RELLENO', m * MB, 0])
            quedan -= m
            k += 1

    def trozo_relleno(i):
        g = (i * 4099) % MB
        return base_r[g:] + base_r[:g]

    with open(salida, 'wb') as f:
        # un bloque de cabecera vacío al principio (el primero de la lista
        # del pie marca dónde empieza el archivo: lo de antes sería un SFX)
        cab = b'ArC\x01' + b'\0' * 4
        f.write(cab)
        pos_datos = []
        for fl in flujos:
            pos_datos.append(f.tell())
            f.write(fl)
        largos = [len(fl) for fl in flujos]
        if grandes:
            pos_datos.append(f.tell())
            i = 0
            for g in grandes:
                c = 0
                for _ in range(g[2] // MB):
                    t = trozo_relleno(i)
                    i += 1
                    c = zlib.crc32(t, c)
                    f.write(t)
                g[3] = c & 0xFFFFFFFF
            largos.append(f.tell() - pos_datos[-1])
        # ---- el directorio ----
        carpetas = sorted(set([a[1] for a in archivos] + [g[1] for g in grandes]))
        d = bytearray()
        d += entero(nb)
        for b in range(3):
            d += entero(sum(1 for a in archivos if a[3] == b))
        if grandes:
            d += entero(len(grandes))
        for m in metodos:
            d += cadena(m)
        pos_dir = f.tell()
        for b in range(nb):
            d += entero(pos_dir - pos_datos[b])
        for t in largos:
            d += entero(t)
        d += entero(len(carpetas))
        for c in carpetas:
            d += cadena(c)
        orden = sorted(archivos, key=lambda a: a[3])     # (por bloques, en su orden)
        # (nombre, carpeta, tamaño, crc) de todos, los del relleno al final
        todos = [(a[0], a[1], len(a[2]), crc(a[2])) for a in orden] + [tuple(g) for g in grandes]
        for a in todos:
            d += cadena(a[0])
        for a in todos:
            d += entero(carpetas.index(a[1]))
        for a in todos:
            d += entero(a[2])
        for a in todos:
            d += struct.pack('<I', 1765000000)
        for a in todos:
            d += b'\0'
        for a in todos:
            d += struct.pack('<I', a[3])
        d = bytes(d)
        f.write(d)
        # ---- el pie: la lista de los bloques de control ----
        pos_pie = f.tell()
        p = bytearray()
        p += entero(2)
        p += entero(1) + cadena('storing') + entero(pos_pie - 0) + entero(len(cab)) + entero(len(cab)) + struct.pack('<I', crc(cab))
        p += entero(3) + cadena('storing') + entero(pos_pie - pos_dir) + entero(len(d)) + entero(len(d)) + struct.pack('<I', crc(d))
        p += b'\0'              # sin bloquear
        p += entero(0)          # sin comentario
        p = bytes(p)
        f.write(p)
        # ---- su descriptor, al final, con su CRC detrás ----
        ds = b'ArC\x01' + entero(4) + cadena('storing') + entero(len(p)) + entero(len(p)) + struct.pack('<I', crc(p))
        f.write(ds + struct.pack('<I', crc(ds)))
    if lista:
        with open(lista, 'w') as l:
            for a in todos:
                l.write('%s\\%s %d %08x\n' % (a[1], a[0], a[2], a[3]))
    print('%s: %d archivos, %d MB dentro, %d MB el .arc (%s)' % (
        salida, len(todos), sum(a[2] for a in todos) // MB,
        (pos_pie + len(p) + len(ds) + 4) // MB, ', '.join('%s %d MB' % (m, t // MB) for m, t in zip(metodos, largos))))


if __name__ == '__main__':
    main()
