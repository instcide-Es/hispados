#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""fatdif.py - (FATDIF) el juez de fuera de la diferencial de fat_a_trozos
(fat.cas: Fat.prueba_trozos; la orden «fatdif» de fatprueba.cas y la palabra
«pruebafatdif» del núcleo), para pruebas_hostil.sh: prepara la FAT de un
volumen FAT16 o FAT32 hecho con mkfs.fat y comprueba, leyendo la imagen por
su cuenta, cada número que dice la diferencial.

    fatdif.py datos IMAGEN INICIO
        en una línea, para el intérprete de órdenes: clase, clusters, fat_lba
        (el sector de la IMAGEN donde empieza la FAT), fat_sectores,
        por_sector, ultimo (el último sector de la FAT con clusters del
        volumen), en_ultimo (cuántas entradas suyas lo son), libres, primero
        (el primer cluster libre; clusters + 2 si no hay), por_cluster (los
        sectores de cada cluster)
    fatdif.py azar IMAGEN INICIO SEMILLA
        la FAT, al azar: rachas de libres y de ocupados (de 1 a miles de
        clusters, para que las haya más largas que un trozo de 32 sectores),
        con ocupados de todas las clases (fin de cadena, siguiente, malo) y,
        en FAT32, entradas LIBRES con los 4 bits de arriba puestos (que no
        cuentan: 0xF0000000 es libre). En las dos copias. Los archivos que
        hubiera dejan de valer: es solo para mirar la FAT.
    fatdif.py llena IMAGEN INICIO [CLUSTER|ultimo ...]
        todo lo libre, ocupado (fin de cadena), menos los clusters que se digan
    fatdif.py sininfo IMAGEN INICIO
        (FAT32) el sector de información deja de decir cuántos hay libres
        (0xFFFFFFFF): el núcleo los tiene que contar en la FAT
    fatdif.py mbr IMAGEN INICIO TIPO SECTORES
        una tabla de particiones con una sola, de ese TIPO (en hexadecimal),
        desde INICIO (como «hostil.py mbr», pero sin leer la imagen entera)
    fatdif.py juzga SALIDA IMAGEN:INICIO [IMAGEN:INICIO ...]
        lee de SALIDA las líneas «fatdif: ...» (o «pruebafatdif: volumen N:
        ...») y comprueba cada número (la cuenta, cada primer libre) con la
        FAT de la imagen de esos mismos clusters, con la entrada del cluster
        sucio cambiada si la línea de cabecera dice que lo había. Los puntos
        al azar no se comprueban uno a uno (solo dice la diferencial cuántos
        difieren). Una línea por volumen: «juez: ... BIEN» o «juez: ... MAL».
        Sale con 1 si alguna está mal o no hay ninguna.
"""
import random, re, struct, sys

u16 = lambda b, o: struct.unpack_from('<H', b, o)[0]
u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]


class Vol:
    def __init__(self, ruta, inicio):
        self.ruta, self.inicio = ruta, inicio
        # (FATDIF2) de la imagen solo se lee, y solo se escribe, hasta el final de las FAT:
        # una de 2 GB con huecos (FAT32 con clusters de 64 sectores) sigue con sus huecos
        with open(ruta, 'rb') as f:
            f.seek(inicio * 512)
            b = f.read(512)
        if len(b) < 512:
            sys.exit('fatdif.py: %s no llega al sector %d' % (ruta, inicio))
        if u16(b, 11) != 512 or b[510:512] != b'\x55\xaa':
            sys.exit('fatdif.py: %s no es un volumen FAT (en el sector %d)' % (ruta, inicio))
        self.spc, self.res, self.nfats, self.raiz = b[13], u16(b, 14), b[16], u16(b, 17)
        total = u16(b, 19) or u32(b, 32)
        self.fatsec = u16(b, 22) or u32(b, 36)
        self.info = u16(b, 48) if u16(b, 22) == 0 else 0
        datos = self.res + self.nfats * self.fatsec + (self.raiz * 32 + 511) // 512
        self.clusters = (total - datos) // self.spc
        self.clase = 12 if self.clusters < 4085 else 16 if self.clusters < 65525 else 32
        self.ancho = {12: 0, 16: 2, 32: 4}[self.clase]
        self.fat = (inicio + self.res) * 512
        with open(ruta, 'rb') as f:
            self.d = bytearray(f.read(self.fat + self.nfats * self.fatsec * 512))

    def lee(self, c):
        if self.clase == 16:
            return u16(self.d, self.fat + c * 2)
        return u32(self.d, self.fat + c * 4) & 0x0FFFFFFF

    def pon(self, c, v, alto=0):
        for k in range(self.nfats):
            o = self.fat + k * self.fatsec * 512
            if self.clase == 16:
                struct.pack_into('<H', self.d, o + c * 2, v & 0xFFFF)
            else:
                struct.pack_into('<I', self.d, o + c * 4, (v & 0x0FFFFFFF) | (alto << 28))

    def tabla(self):
        return [self.lee(c) for c in range(2, self.clusters + 2)]

    def guarda(self):
        with open(self.ruta, 'r+b') as f:
            f.write(self.d)

    def fin(self):
        return 0xFFFF if self.clase == 16 else 0x0FFFFFFF

    def exige(self):
        if self.clase == 12:
            sys.exit('fatdif.py: es una FAT12 (fat_a_trozos no la mira)')


def cuenta(t):
    return sum(1 for v in t if v == 0)


def primero(t, c):
    """el primer libre desde el cluster c (len(t) + 2 si no hay), como reserva_cluster"""
    for i in range(c - 2, len(t)):
        if t[i] == 0:
            return i + 2
    return len(t) + 2


def datos(v):
    if v.clase == 12:
        print('clase=12 clusters=%d fat_lba=%d fat_sectores=%d por_sector=0 ultimo=0 en_ultimo=0 libres=0 primero=0 por_cluster=%d' % (v.clusters, v.fat // 512, v.fatsec, v.spc))
        return
    t = v.tabla()
    por = 512 // v.ancho
    ult = ((v.clusters + 1) * v.ancho) // 512
    print('clase=%d clusters=%d fat_lba=%d fat_sectores=%d por_sector=%d ultimo=%d en_ultimo=%d libres=%d primero=%d por_cluster=%d'
          % (v.clase, v.clusters, v.fat // 512, v.fatsec, por, ult, v.clusters + 2 - ult * por, cuenta(t), primero(t, 2), v.spc))


def azar(v, semilla):
    v.exige()
    r = random.Random(semilla)
    c, libre, n, altos = 2, r.random() < 0.5, 0, 0
    tope = v.clusters + 2
    while c < tope:
        # rachas cortas casi siempre; de vez en cuando, una más larga que un trozo (32 sectores)
        k = r.choice([1, 1, 2, 3, r.randint(1, 40), r.randint(1, 600), r.randint(1, 600), r.randint(3000, 12000)])
        for c in range(c, min(c + k, tope)):
            if libre and not (v.clase == 32 and c == 2):      # (el cluster 2 de una FAT32 es su raíz)
                alto = 0
                if v.clase == 32 and r.random() < 0.08:
                    alto = r.randint(1, 15)                   # libre, con los bits de arriba puestos
                    altos += 1
                v.pon(c, 0, alto)
                n += 1
            else:
                q = r.random()
                v.pon(c, v.fin() if q < 0.4 else (v.fin() - 8) if q < 0.45 else r.randint(2, tope - 1), r.randint(0, 15) if v.clase == 32 and q > 0.9 else 0)
        c += 1
        libre = not libre
    v.guarda()
    print('azar: FAT%d con la FAT al azar (semilla %d): %d libres de %d%s' % (v.clase, semilla, n, v.clusters, ', %d de ellos con los bits de arriba puestos' % altos if altos else ''))


def llena(v, deja):
    v.exige()
    deja = {v.clusters + 1 if x == 'ultimo' else int(x) for x in deja}
    n = 0
    for c in range(2, v.clusters + 2):
        if c in deja:
            v.pon(c, 0)
        elif v.lee(c) == 0:
            v.pon(c, v.fin())
            n += 1
    v.guarda()
    print('llena: FAT%d, %d clusters libres dados por ocupados; libres ahora: %d %s' % (v.clase, n, cuenta(v.tabla()), sorted(deja) if deja else ''))


def sininfo(v):
    if v.clase != 32 or v.info in (0, 0xFFFF):
        sys.exit('fatdif.py: no es una FAT32 con sector de información')
    for s in (v.info, v.info + 6):                            # (y su copia, si está)
        o = (v.inicio + s) * 512
        if u32(v.d, o) == 0x41615252 and u32(v.d, o + 484) == 0x61417272:
            struct.pack_into('<II', v.d, o + 488, 0xFFFFFFFF, 0xFFFFFFFF)
    v.guarda()
    print('sininfo: el sector de información ya no dice cuántos clusters hay libres')


def mbr(v, tipo, sectores):
    b = bytearray(512)
    struct.pack_into('<BBBBBBBBII', b, 446, 0x80, 0, 0, 0, tipo, 0, 0, 0, v.inicio, sectores)
    b[510:512] = b'\x55\xAA'
    v.d[0:512] = b
    v.guarda()
    print('tabla de particiones: una de tipo %02Xh, desde el sector %d, de %d sectores' % (tipo, v.inicio, sectores))


NUM = r'(\d+|NINGUNO|FALLO)'


def juzga(salida, imagenes):
    vols = []
    for x in imagenes:
        ruta, _, ini = x.rpartition(':')
        vols.append(Vol(ruta, int(ini)))
    lineas = []
    for l in open(salida, 'rb').read().decode('utf-8', 'replace').splitlines():
        m = re.match(r'(?:fatdif: |pruebafatdif: volumen \d+: )(.*)', l.rstrip('\r'))
        if m:
            lineas.append(m.group(1))
    bloques, mal_total = 0, 0
    t = v = None
    for l in lineas:
        m = re.match(r'FAT(\d+), (\d+) clusters; el ultimo sector de su FAT, con (\d+) entradas de (\d+); .*sucio, el %s \(cluster %s\)' % (NUM, NUM), l)
        if m:
            clase, clusters = int(m.group(1)), int(m.group(2))
            v = next((x for x in vols if x.clase == clase and x.clusters == clusters), None)
            mal, vistas, quien = [], 0, 'FAT%d de %d clusters' % (clase, clusters)
            t = None
            if v is not None and clase != 12:
                t = v.tabla()
                por = 512 // v.ancho
                ult = ((clusters + 1) * v.ancho) // 512
                if (int(m.group(3)), int(m.group(4))) != (clusters + 2 - ult * por, por):
                    mal.append('el último sector de la FAT: dice %s de %s' % (m.group(3), m.group(4)))
                if m.group(6) not in ('NINGUNO', 'FALLO'):
                    c = int(m.group(6))
                    t[c - 2] = v.fin() if t[c - 2] == 0 else 0  # la entrada sucia, cambiada como la cambia la prueba
                    quien += ', con el cluster %d sucio' % c
            continue
        m = re.match(r'cuenta de libres: a trozos %s, sector a sector %s: (.*)' % (NUM, NUM), l)
        if m and t is not None:
            vistas += 1
            for cual, x in (('a trozos', m.group(1)), ('sector a sector', m.group(2))):
                if x != str(cuenta(t)):
                    mal.append('la cuenta %s es %s y en la imagen hay %d' % (cual, x, cuenta(t)))
            continue
        m = re.match(r'primer libre desde (\d+): a trozos %s, sector a sector %s: (.*)' % (NUM, NUM), l)
        if m and t is not None:
            vistas += 1
            c = int(m.group(1))
            for cual, x in (('a trozos', m.group(2)), ('sector a sector', m.group(3))):
                if x != str(primero(t, c)):
                    mal.append('el primer libre desde %d %s es %s y en la imagen es %d' % (c, cual, x, primero(t, c)))
            continue
        m = re.match(r'(iguales|DISTINTO): (\d+) parejas, (\d+) distintas; a trozos no se puede en (\d+); fat_buf cambiado (\d+) veces', l)
        if m:
            bloques += 1
            if m.group(1) != 'iguales' or m.group(3) != '0' or m.group(5) != '0':
                mal.append('la diferencial dice: ' + l)
            if t is None:
                print('juez: %s: sin imagen con que comparar; la diferencial dice «%s»: %s' % (quien, m.group(1), 'MAL' if mal else 'BIEN'))
            else:
                print('juez: %s: %d números mirados en la imagen, %d no coinciden: %s%s' % (quien, 2 * vistas, len(mal), 'MAL' if mal else 'BIEN', ''.join('\n   ' + x for x in mal[:6])))
            mal_total += 1 if mal else 0
            t = v = None
    if bloques == 0:
        print('juez: no hay ninguna diferencial en %s: MAL' % salida)
        return 1
    return 1 if mal_total else 0


def main():
    a = sys.argv
    if len(a) < 4:
        sys.exit(__doc__)
    if a[1] == 'juzga':
        sys.exit(juzga(a[2], a[3:]))
    v = Vol(a[2], int(a[3]))
    if a[1] == 'datos':
        datos(v)
    elif a[1] == 'azar':
        azar(v, int(a[4]))
    elif a[1] == 'llena':
        llena(v, a[4:])
    elif a[1] == 'sininfo':
        sininfo(v)
    elif a[1] == 'mbr' and len(a) == 6 and v.inicio > 0:
        mbr(v, int(a[4], 16), int(a[5]))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
