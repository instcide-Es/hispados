#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""hazntfs64.py - (h64-discos; copia de nucleo32/fsprueba/hazntfs.py de la rama
ntfs-escritura, con --prueba) volúmenes NTFS para las pruebas, con mkntfs y
ntfs-3g (que ya están en el VPS: no se instala nada). Se usan para hacer la
imagen y mirar lo que lleva; el código de Hispa-Pentium (ntfs.cas) no lleva
nada de ellos.

    hazntfs.py IMAGEN MB ESPERADO [--inicio S] [--cluster K] [--sucio]
               [--hiberna] [--sin-cifrado] [--pequeño]

Lleva: nombres con ñ y acentos, largos (con su nombre DOS de 8+3, que
Windows hace y aquí se pone con ntfs-3g), una carpeta con 2000 archivos (el
índice en un árbol B+ de dos niveles), un archivo grande (o el que quepa),
uno muy partido y con muchos nombres (con $ATTRIBUTE_LIST), una carpeta
comprimida (LZNT1: unos de texto, que comprimen, y uno al azar, que no), uno
disperso, uno pequeño (residente) y uno «cifrado» (se le pone a mano la
marca de EFS: ntfs-3g no cifra). Con --sucio, $Volume queda sucio; con
--hiberna, \\hiberfil.sys empieza por «hibr» (Windows con el inicio rápido).
En ESPERADO deja el árbol que tiene que ver Hispa-Pentium («A ruta|tamaño|CRC»,
el cifrado con FFFFFFF0: no se abre).
"""
import os, random, struct, subprocess, sys, tempfile, zlib

def main():
    a = sys.argv[1:]
    def opcion(n, d=None):
        if n in a:
            i = a.index(n); x = a[i + 1]; del a[i:i + 2]; return x
        return d
    def bandera(n):
        if n in a:
            a.remove(n); return True
        return False
    inicio = int(opcion('--inicio', '0'))
    cluster = int(opcion('--cluster', '4096'))
    sucio = bandera('--sucio')
    hiberna = bandera('--hiberna')
    sin_cifrado = bandera('--sin-cifrado')
    pequeño = bandera('--pequeño')
    # (NTFS-ESCRITURA) --diario: el diario de Windows con cambios sin pasar;
    # --diario-limpio: con sus páginas de reinicio, limpio; --enorme: un
    # archivo disperso de 5 GB; --sector N: sectores de N (con 4096, los
    # registros de la MFT son de 4 K)
    diario = bandera('--diario')
    diario_limpio = bandera('--diario-limpio')
    enorme = bandera('--enorme')
    vistas = bandera('--vistas')
    # (Hispa-64) --prueba: la marca de los discos de prueba (HISPA64.PRB) y lo
    # que lee ARCHIVOS (LEEME.TXT, PATRON.BIN, un nombre largo con acentos)
    prueba = bandera('--prueba')        # uno con identificador de objeto y uno que es un punto de análisis
    sector = int(opcion('--sector', '512'))
    imagen, mb, esperado = a[0], int(a[1]), a[2]
    random.seed(2026)
    vol = imagen + '.vol'
    with open(vol, 'wb') as f:
        f.truncate(mb * 1024 * 1024)
    subprocess.run([('/usr/sbin/mkntfs' if os.path.exists('/usr/sbin/mkntfs') else 'mkntfs'), '-F', '-Q', '-q', '-c', str(cluster), '-s', str(sector), '-L', 'Datos de María', vol], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    m = tempfile.mkdtemp(prefix='hazntfs')
    subprocess.run(['ntfs-3g', '-o', 'compression,streams_interface=windows', vol, m], check=True)
    try:
        def escribe(ruta, datos):
            with open(os.path.join(m, ruta), 'wb') as f:
                f.write(datos)
        os.makedirs(os.path.join(m, 'Documentos', 'Cartas de la abuela'))
        escribe('Año nuevo.txt', 'Feliz año, señora\r\n'.encode())
        escribe('Documentos/Cartas de la abuela/Querida María, ¿qué tal está usted?.txt', ('Querida María:\r\n' * 50).encode('utf-8'))
        escribe('Documentos/Árbol genealógico de la familia Sanz.txt', b'abuelo, abuela\r\n' * 1000)
        escribe('pequeño.txt', b'cabe en el registro')
        # una carpeta con muchos archivos: el índice, en árbol
        os.makedirs(os.path.join(m, 'Muchos'))
        for i in range(2000 if not pequeño else 300):
            escribe('Muchos/archivo número %04d con nombre largo.txt' % i, b'%d\n' % i)
        # uno grande
        g = os.path.join(m, 'grande.bin')
        with open(g, 'wb') as f:
            for k in range((40 if not pequeño else 4)):
                f.write(random.randbytes(1 << 20))
        # comprimidos
        c = os.path.join(m, 'Comprimidos')
        os.makedirs(c)
        os.setxattr(c, 'system.ntfs_attrib_be', struct.pack('>I', 0x10 | 0x800))
        escribe('Comprimidos/texto.txt', ('En un lugar de la Mancha, de cuyo nombre no quiero acordarme %d.\r\n' * 1 % 0).encode() * 3000)
        escribe('Comprimidos/al azar.bin', random.randbytes(200000))
        texto = b''.join(b'linea %d: ' % i + bytes(random.choice(b'abcde') for _ in range(40)) + b'\n' for i in range(5000))
        escribe('Comprimidos/mezcla.txt', texto)
        # disperso
        with open(os.path.join(m, 'disperso.bin'), 'wb') as f:
            f.write(b'principio')
            f.seek(5 * 1024 * 1024)
            f.write(b'en medio')
            f.seek(12 * 1024 * 1024 - 3)
            f.write(b'fin')
        # muy partido: dos archivos a trozos alternos
        with open(os.path.join(m, 'partido.bin'), 'wb') as f1, open(os.path.join(m, 'relleno.bin'), 'wb') as f2:
            for k in range(300):
                f1.write(random.randbytes(cluster)); f1.flush(); os.fsync(f1.fileno())
                f2.write(random.randbytes(cluster)); f2.flush(); os.fsync(f2.fileno())
        os.remove(os.path.join(m, 'relleno.bin'))
        # muchos nombres para uno (enlaces): no le caben en un registro
        os.makedirs(os.path.join(m, 'Enlaces'))
        escribe('Enlaces/original con un nombre bastante largo.txt', b'uno con muchos nombres\n' * 100)
        for k in range(40):
            os.link(os.path.join(m, 'Enlaces/original con un nombre bastante largo.txt'),
                    os.path.join(m, 'Enlaces/otro nombre más largo todavía para el mismo archivo %02d.txt' % k))
        if not sin_cifrado:
            escribe('secreto cifrado.txt', b'esto no se ve' * 10)
        if vistas:
            escribe('con identificador.txt', b'tiene $OBJECT_ID\r\n')
            os.setxattr(os.path.join(m, 'con identificador.txt'), 'system.ntfs_object_id', bytes(range(1, 17)))
            escribe('punto de análisis.txt', b'tiene $REPARSE_POINT\r\n')
            d = b'datos de prueba'
            os.setxattr(os.path.join(m, 'punto de análisis.txt'), 'system.ntfs_reparse_data', struct.pack('<IHH', 0x00000099, len(d), 0) + bytes(range(16)) + d)
        if enorme:
            with open(os.path.join(m, 'enorme.bin'), 'wb') as f:
                f.write(b'INICIO DEL ENORME\r\n')
                f.seek(0xFFFFFFE0)
                f.write(b'CERCA DE 4 GB!!!MAS ALLA DE 4 GB')
                f.seek(5 * 1024 * 1024 * 1024 - 4)
                f.write(b'FIN.')
        if hiberna:
            escribe('hiberfil.sys', b'hibr' + bytes(8188))
        if prueba:
            escribe('HISPA64.PRB', b'Disco de prueba de Hispa-64: se puede escribir en el.\n')
            escribe('LEEME.TXT', 'Hola desde el anfitrión: este disco es de prueba.\n'.encode())
            escribe('PATRON.BIN', bytes(((i * 131 + (i >> 8)) & 255) for i in range(300000)))
            os.makedirs(os.path.join(m, 'Carpeta con nombre largo'))
            escribe('Carpeta con nombre largo/Canción de cuna ñandú.txt', 'Un nombre largo, con acentos y eñe.\n'.encode())
        # lo esperado
        sal = []
        for raiz, dirs, archs in os.walk(m):
            for n in archs:
                p = os.path.join(raiz, n)
                r = '\\' + os.path.relpath(p, m).replace('/', '\\')
                if n == 'punto de análisis.txt':
                    continue
                # (a trozos: enorme.bin mide 5 GB)
                c, tam = 0, 0
                with open(p, 'rb') as f:
                    while True:
                        t = f.read(1 << 22)
                        if not t:
                            break
                        c = zlib.crc32(t, c); tam += len(t)
                crc = '%08X' % (c & 0xFFFFFFFF)
                if n == 'secreto cifrado.txt':
                    crc = 'FFFFFFF0'
                sal.append('A %s|%d|%s' % (r, tam, crc))
        open(esperado, 'w', encoding='utf-8').write('\n'.join(sal) + '\n')
        if not sin_cifrado:
            st = os.stat(os.path.join(m, 'secreto cifrado.txt'))
            cifrado = st.st_ino
        else:
            cifrado = None
    finally:
        subprocess.run(['fusermount', '-u', m], check=True)
        os.rmdir(m)
    # las marcas a mano: EFS en $STANDARD_INFORMATION, sucio en $Volume
    with open(vol, 'r+b') as f:
        b = f.read(512)
        bps = struct.unpack_from('<H', b, 11)[0]
        spc = b[13]
        cs = bps * spc
        mft = struct.unpack_from('<Q', b, 48)[0] * cs
        x = struct.unpack_from('<b', b, 64)[0]
        reg = 1 << -x if x < 0 else x * cs
        def parchea(n, tipo, despl, o_bits):
            f.seek(mft + n * reg)
            r = bytearray(f.read(reg))
            assert r[:4] == b'FILE'
            off = struct.unpack_from('<H', r, 20)[0]
            while True:
                t, l = struct.unpack_from('<II', r, off)
                if t == 0xFFFFFFFF:
                    raise SystemExit('hazntfs: no está el atributo %X en %d' % (tipo, n))
                if t == tipo:
                    vo = struct.unpack_from('<H', r, off + 20)[0]
                    p = off + vo + despl
                    assert p % 512 < 510
                    v = struct.unpack_from('<I', r, p)[0] | o_bits
                    struct.pack_into('<I', r, p, v)
                    break
                off += l
            f.seek(mft + n * reg)
            f.write(r)
        if cifrado is not None:
            parchea(cifrado, 0x10, 32, 0x4000)
        if sucio:
            f.seek(mft + 3 * reg)
            parchea(3, 0x70, 8, 0x00010000)     # (los flags, en el octeto 10: los 16 bits de arriba de esa palabra)
        if diario or diario_limpio:
            # las dos páginas de reinicio de $LogFile (el registro 2): «RSTR»,
            # con un cliente en uso (sucio) o con la marca de limpio
            f.seek(mft + 2 * reg)
            r = f.read(reg)
            r = bytearray(r)
            off = struct.unpack_from('<H', r, 20)[0]
            lcn = None
            while True:
                t, l = struct.unpack_from('<II', r, off)
                if t == 0xFFFFFFFF:
                    break
                if t == 0x80 and r[off + 8]:
                    mp = off + struct.unpack_from('<H', r, off + 32)[0]
                    h = r[mp]; nl, no = h & 15, h >> 4
                    lcn = int.from_bytes(r[mp + 1 + nl:mp + 1 + nl + no], 'little', signed=True)
                off += l
            for k in (0, 1):
                pg = bytearray(b'\xff' * 4096)
                pg[0:4] = b'RSTR'
                struct.pack_into('<HHQIIHhh', pg, 4, 0x1E, 9, 0, 4096, 4096, 0x30, 1, 1)
                ra = 0x30
                cur = 0x1000 + k
                struct.pack_into('<QHHHHHHI', pg, ra, cur, 1, 0xFFFF, 0xFFFF if diario_limpio else 0, 2 if diario_limpio else 0, 0x40, 0, 4096)
                pg[ra + 24:ra + 0x40 + 160] = bytes(0x40 + 160 - 24)
                # las correcciones: el número 1 al final de cada 512; lo de antes, a su sitio
                usn = 1
                struct.pack_into('<H', pg, 0x1E, usn)
                for i in range(1, 9):
                    pg[0x1E + i * 2:0x1E + i * 2 + 2] = pg[i * 512 - 2:i * 512]
                    struct.pack_into('<H', pg, i * 512 - 2, usn)
                f.seek(lcn * cs + k * 4096)
                f.write(pg)
    # la imagen: el volumen, tal cual o tras una tabla MBR (clase 07)
    if inicio:
        with open(imagen, 'wb') as f:
            mbr = bytearray(512)
            struct.pack_into('<BBBBBBBBII', mbr, 446, 0x80, 0, 0, 0, 0x07, 0, 0, 0, inicio, mb * 2048)
            mbr[510:512] = b'\x55\xaa'
            f.write(mbr)
            f.seek(inicio * 512)
            with open(vol, 'rb') as g:
                while True:
                    t = g.read(1 << 20)
                    if not t:
                        break
                    f.write(t)
        os.remove(vol)
        # el sector de arranque de NTFS dice dónde empieza (los «ocultos»); y
        # su copia, en el último sector del volumen, igual (ntfsfix las compara)
        with open(imagen, 'r+b') as f:
            f.seek(inicio * 512 + 11)
            bps = struct.unpack('<H', f.read(2))[0]      # (h64: con sectores de 4096, la copia va en el último de 4096)
            f.seek(inicio * 512 + 40)
            total = struct.unpack('<Q', f.read(8))[0]
            for s_ in (0, total):
                f.seek(inicio * 512 + s_ * bps + 28)
                f.write(struct.pack('<I', inicio * 512 // bps))
    else:
        os.replace(vol, imagen)

if __name__ == '__main__':
    main()
