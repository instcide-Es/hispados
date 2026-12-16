#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""hostil.py - (0.8.30, DISCOS DAÑADOS) estropea a propósito, en un sitio
concreto, un volumen sano, para pruebas_hostil.sh (lo que encontró Claude 1
en su auditoría de discos dañados del 16/12/2026: DD-1 a DD-11).

    hostil.py CASO IMAGEN [INICIO]      (INICIO: el primer sector del volumen; 64)

Cambia la imagen en su sitio y dice en una línea qué ha hecho (y, si hace
falta, el número que se espera ver, tras «ESPERA »). Casos:
  fat-primero RUTA       el primer cluster de ese archivo, fuera del volumen (DD-1)
  fat-rota RUTA          su cadena, cortada en el segundo cluster (DD-8)
  fat-ciclo RUTA         su cadena da vueltas (el tercero vuelve al segundo) y dice medir 4 GB ([C], DH-1)
  fat-corta              el volumen dice más clusters de los que caben en su FAT (DD-7)
  fat32-raizmala         la raíz de una FAT32, en un cluster que no existe (DD-7)
  fat32-enraiz RUTA      ese archivo de una FAT32 empieza en el cluster de la raíz (DD-11)
  ex-largo NOMBRE        un archivo exFAT seguido (sin FAT) mide más que el volumen (DD-2)
  nt-sinletras NOMBRE    el $FILE_NAME del registro de ese archivo, con 0 letras (DD-3)
  nt-largoatr NOMBRE [0xL]  el largo del $DATA de su registro, dañado (DD-4): 256 más, o L
  mbr TIPO SECTORES      (no estropea) una tabla de particiones con una sola, desde INICIO (hostil.py mbr IMAGEN 06 N 64)
  nt-reservado NOMBRE [0xR]  lo reservado del registro (de esa carpeta), distinto del de verdad (DD-6)
  nt-raizil NOMBRE       el $INDEX_ROOT de esa carpeta dice medir FFFFFFF8h (SS-2)
  nt-desorden NOMBRE     esa entrada de una hoja del índice, con un nombre que va detrás de la siguiente (DD-5)
  nt-entrada0 NOMBRE     esa entrada del índice, con 0 letras (DD-9)
  iso-registro           un registro de la raíz de un ISO, de 20 octetos (DD-10)
Los nombres de NTFS y exFAT, sin carpeta (el primero que se encuentre).
"""
import struct, sys

u16 = lambda b, o: struct.unpack_from('<H', b, o)[0]
u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]
u64 = lambda b, o: struct.unpack_from('<Q', b, o)[0]

def p16(b, o, v): struct.pack_into('<H', b, o, v)
def p32(b, o, v): struct.pack_into('<I', b, o, v)

# ---------------------------------------------------------------- FAT
class Fat:
    def __init__(s, b, O):
        s.b, s.O = b, O
        s.spc = b[O + 13]; s.res = u16(b, O + 14); s.nf = b[O + 16]; s.re = u16(b, O + 17)
        s.tot = u16(b, O + 19) or u32(b, O + 32)
        s.fz = u16(b, O + 22) or u32(b, O + 36)
        s.raiz = s.res + s.nf * s.fz
        s.dat = s.raiz + (s.re * 32 + 511) // 512
        s.cl = (s.tot - s.dat) // s.spc
        s.clase = 12 if s.cl < 4085 else 16 if s.cl < 65525 else 32
        s.raiz_cl = u32(b, O + 44) if s.clase == 32 else 0
    def fat(s, c, k=0):
        o = s.O + (s.res + k * s.fz) * 512
        if s.clase == 12:
            v = u16(s.b, o + c + c // 2); return v >> 4 if c & 1 else v & 0xFFF
        if s.clase == 16: return u16(s.b, o + c * 2)
        return u32(s.b, o + c * 4) & 0x0FFFFFFF
    def pon(s, c, v):
        for k in range(s.nf):
            o = s.O + (s.res + k * s.fz) * 512
            if s.clase == 12:
                d = o + c + c // 2; w = u16(s.b, d)
                w = (w & 0x000F) | (v << 4) if c & 1 else (w & 0xF000) | v
                p16(s.b, d, w & 0xFFFF)
            elif s.clase == 16: p16(s.b, o + c * 2, v)
            else: p32(s.b, o + c * 4, (u32(s.b, o + c * 4) & 0xF0000000) | v)
    def sector(s, c): return s.O + (s.dat + (c - 2) * s.spc) * 512
    def cadena(s, c):
        r = []
        while 2 <= c < s.cl + 2 and len(r) <= s.cl:
            r.append(c); c = s.fat(c)
        return r
    def entradas(s, carpeta_cl):
        """(sitio, entrada) de las de una carpeta (0: la raíz de FAT12/16)"""
        if carpeta_cl == 0:
            sitios = [s.O + s.raiz * 512 + k * 32 for k in range(s.re)]
        else:
            sitios = [s.sector(c) + k * 32 for c in s.cadena(carpeta_cl) for k in range(s.spc * 16)]
        for e in sitios:
            if s.b[e] == 0: break
            if s.b[e] == 0xE5 or s.b[e + 11] == 0x0F: continue
            yield e
    def busca(s, ruta):
        c = s.raiz_cl
        e = None
        for trozo in ruta.strip('\\').upper().split('\\'):
            nb, _, ext = trozo.partition('.')
            once = (nb.ljust(8) + ext.ljust(3)).encode()
            e = next((x for x in s.entradas(c) if bytes(s.b[x:x + 11]) == once), None)
            if e is None: sys.exit('hostil.py: no está ' + ruta)
            c = s.primero(e)
        return e
    def primero(s, e):
        c = u16(s.b, e + 26)
        if s.clase == 32: c |= u16(s.b, e + 20) << 16
        return c
    def pon_primero(s, e, c):
        p16(s.b, e + 26, c & 0xFFFF)
        if s.clase == 32: p16(s.b, e + 20, c >> 16)

# ---------------------------------------------------------------- NTFS
def corrige(r):
    """deshace las correcciones de secuencia (en r, una copia)"""
    uo, un = u16(r, 4), u16(r, 6)
    for i in range(1, un): r[i * 512 - 2:i * 512] = r[uo + 2 * i:uo + 2 * i + 2]
def recorrige(r):
    uo, un = u16(r, 4), u16(r, 6)
    for i in range(1, un):
        r[uo + 2 * i:uo + 2 * i + 2] = r[i * 512 - 2:i * 512]; r[i * 512 - 2:i * 512] = r[uo:uo + 2]

class Ntfs:
    def __init__(s, b, O):
        s.b, s.O = b, O
        s.bps = u16(b, O + 11); s.cs = s.bps * b[O + 13]
        s.mft = O + u64(b, O + 48) * s.cs
        x = struct.unpack_from('<b', b, O + 64)[0]
        s.rt = x * s.cs if x > 0 else 1 << -x
        x = struct.unpack_from('<b', b, O + 68)[0]
        s.it = x * s.cs if x > 0 else 1 << -x
    def registros(s):
        """(sitio, copia corregida) de los registros de la MFT (los de su
        primer trozo: en un volumen pequeño, todos)"""
        n = 0
        while True:
            o = s.mft + n * s.rt
            if o + s.rt > len(s.b) or s.b[o:o + 4] != b'FILE':
                if n > 64: return
                n += 1; continue
            r = bytearray(s.b[o:o + s.rt]); corrige(r); yield o, r; n += 1
    def atributos(s, r):
        a = u16(r, 20)
        while a + 8 <= u32(r, 24) and u32(r, a) != 0xFFFFFFFF:
            l = u32(r, a + 4)
            if l == 0: return
            yield a; a += l
    def nombre_de(s, r, a):
        v = a + u16(r, a + 20)
        return bytes(r[v + 66:v + 66 + 2 * r[v + 64]]).decode('utf-16le', 'replace')
    def registro_de(s, nombre):
        for o, r in s.registros():
            if not u16(r, 22) & 1: continue
            for a in s.atributos(r):
                if u32(r, a) == 0x30 and r[a + 8] == 0 and s.nombre_de(r, a) == nombre:
                    return o, r, a
        sys.exit('hostil.py: no está ' + nombre)
    def guarda(s, o, r):
        recorrige(r); s.b[o:o + len(r)] = r
    def indx(s):
        for o in range(s.O, len(s.b) - s.it + 1, s.cs):
            if s.b[o:o + 4] == b'INDX':
                r = bytearray(s.b[o:o + s.it]); corrige(r); yield o, r
    def entradas(s, r):
        p = 24 + u32(r, 24)
        while p + 16 <= len(r):
            l, fl = u16(r, p + 8), u16(r, p + 12)
            if fl & 2 or l < 16: return
            yield p; p += l

def main():
    caso, img = sys.argv[1], sys.argv[2]
    arg = sys.argv[3] if len(sys.argv) > 3 and not sys.argv[3].isdigit() and caso != 'mbr' else None
    ini = int(sys.argv[-1]) if sys.argv[-1].isdigit() else 64
    b = bytearray(open(img, 'rb').read()); O = ini * 512
    if caso == 'mbr':
        tipo, sec = int(sys.argv[3], 16), int(sys.argv[4])
        b[0:512] = bytes(512)
        struct.pack_into('<BBBBBBBBII', b, 446, 0x80, 0, 0, 0, tipo, 0, 0, 0, ini, sec)
        b[510:512] = b'\x55\xAA'
        print('tabla de particiones: una de tipo %02Xh, desde el sector %d, de %d sectores' % (tipo, ini, sec))
    elif caso.startswith('fat'):
        f = Fat(b, O)
        if caso == 'fat-primero':
            e = f.busca(arg); viejo = f.primero(e)
            f.pon_primero(e, min(f.cl + 50, {12: 0xFF0, 16: 0xFFF0, 32: 0x0FFFFFF0}[f.clase] - 1))
            print('DD-1: %s empezaba en %d, ahora en %d (el volumen tiene %d clusters)' % (arg, viejo, f.primero(e), f.cl))
        elif caso == 'fat-rota':
            e = f.busca(arg); c = f.cadena(f.primero(e))
            if len(c) < 3: sys.exit('hostil.py: %s es muy corto' % arg)
            f.pon(c[1], 0)
            print('DD-8: la cadena de %s (%d clusters) se acaba en el segundo (FAT[%d] = 0)' % (arg, len(c), c[1]))
        elif caso == 'fat-ciclo':
            e = f.busca(arg); c = f.cadena(f.primero(e))
            if len(c) < 3: sys.exit('hostil.py: %s es muy corto' % arg)
            f.pon(c[2], c[1]); p32(b, e + 28, 0xFFFFF000)
            print('DH-1: la cadena de %s da vueltas (FAT[%d] = %d) y dice medir casi 4 GB' % (arg, c[2], c[1]))
        elif caso == 'fat-corta':
            cabe = {12: f.fz * 512 * 2 // 3, 16: f.fz * 256, 32: f.fz * 128}[f.clase] - 2
            tot = f.tot + (cabe + 1000 - f.cl) * f.spc
            if tot <= 0xFFFF and f.clase != 32: p16(b, O + 19, tot); p32(b, O + 32, 0)
            else: p16(b, O + 19, 0); p32(b, O + 32, tot)
            g = Fat(b, O)
            if g.clase != f.clase: sys.exit('hostil.py: con %d clusters ya no sería FAT%d (pruebe con un volumen más pequeño)' % (g.cl, f.clase))
            print('DD-7: el volumen dice %d clusters y su FAT (%d sectores) llega a %d ESPERA %d' % (g.cl, f.fz, cabe, min(g.cl, cabe)))
        elif caso == 'fat32-raizmala':
            p32(b, O + 44, f.cl + 7)
            print('DD-7: la raíz, en el cluster %d (el volumen tiene %d)' % (f.cl + 7, f.cl))
        elif caso == 'fat32-enraiz':
            if f.clase != 32: sys.exit('hostil.py: no es FAT32')
            e = f.busca(arg); viejo = f.primero(e); f.pon_primero(e, f.raiz_cl)
            print('DD-11: %s empezaba en %d; ahora, en el de la raíz (%d)' % (arg, viejo, f.raiz_cl))
        else: sys.exit('hostil.py: caso ' + caso)
    elif caso.startswith('ex-'):
        # el conjunto del archivo (0x85, 0xC0, 0xC1...) en la carpeta raíz
        bps = 1 << b[O + 108]; cs = bps << b[O + 109]
        heap = O + u32(b, O + 88) * bps; raiz = u32(b, O + 96); cls = u32(b, O + 92)
        o = heap + (raiz - 2) * cs
        for k in range(cs // 32):
            e = o + k * 32
            if b[e] != 0x85: continue
            n = b[e + 1]; nl = b[e + 32 + 3]
            nom = b''.join(bytes(b[e + 64 + j * 32 + 2:e + 64 + j * 32 + 32]) for j in range((nl + 14) // 15)).decode('utf-16le')[:nl]
            if nom != arg: continue
            if not b[e + 33] & 2: sys.exit('hostil.py: %s no va seguido (sin FAT)' % arg)
            prim = u32(b, e + 32 + 20)
            # DataLength de más clusters que los que hay desde el primero (lo
            # válido, como estaba: al abrirlo para escribir, de ahí a lo que
            # mide se pone a cero... encima de los otros archivos)
            largo = (cls + 2 - prim + 40) * cs
            struct.pack_into('<Q', b, e + 32 + 24, largo)
            x = 0
            for i in range((n + 1) * 32):
                if i in (2, 3): continue
                x = ((((x & 1) << 15) | (x >> 1)) + b[e + i]) & 0xFFFF
            p16(b, e + 2, x)
            print('DD-2: %s (seguido, desde el cluster %d) dice medir %d octetos: %d clusters, y el volumen tiene %d' % (arg, prim, largo, largo // cs, cls))
            break
        else: sys.exit('hostil.py: no está ' + arg)
    elif caso.startswith('nt-'):
        n = Ntfs(b, O)
        if caso == 'nt-raizil':
            o, r, a = n.registro_de(arg)
            x = next(y for y in n.atributos(r) if u32(r, y) == 0x90)
            v = x + u16(r, x + 20)
            p32(r, v + 20, 0xFFFFFFF8)
            n.guarda(o, r)
            print('SS-2: el $INDEX_ROOT de %s dice medir FFFFFFF8h' % arg)
        elif caso in ('nt-sinletras', 'nt-largoatr', 'nt-reservado'):
            o, r, a = n.registro_de(arg)
            if caso == 'nt-sinletras':
                v = a + u16(r, a + 20); r[v + 64] = 0
                print('DD-3: el $FILE_NAME de %s (registro %d), con 0 letras' % (arg, (o - n.mft) // n.rt))
            elif caso == 'nt-largoatr':
                d = next(x for x in n.atributos(r) if u32(r, x) == 0x80)
                if len(sys.argv) > 4 and sys.argv[4].startswith('0x'):
                    p32(r, d + 4, int(sys.argv[4], 16))
                    print('DD-4: el $DATA de %s dice medir %s octetos' % (arg, sys.argv[4]))
                else:
                    p32(r, d + 4, u32(r, d + 4) + 0x100)
                    print('DD-4: el $DATA de %s, 256 octetos más largo de lo que es (se sale del registro usado)' % arg)
            else:
                res = int(sys.argv[4], 16) if len(sys.argv) > 4 and sys.argv[4].startswith('0x') else n.rt // 2
                p32(r, 28, res)
                print('DD-6: el registro de %s dice reservar %d octetos (son %d)' % (arg, res, n.rt))
            n.guarda(o, r)
        elif caso in ('nt-desorden', 'nt-entrada0'):
            for o, r in n.indx():
                es = list(n.entradas(r))
                for i, p in enumerate(es[:-1]):
                    if bytes(r[p + 82:p + 82 + 2 * r[p + 80]]).decode('utf-16le', 'replace') == arg:
                        if caso == 'nt-desorden':
                            p16(r, p + 82, 0xFFEE)          # (mayor que cualquier letra de las de detrás)
                            print('DD-5: la entrada %s de la hoja %#x, con su primera letra U+FFEE: ya no va antes de la siguiente' % (arg, o - O))
                        else:
                            r[p + 80] = 0
                            print('DD-9: la entrada %s de la hoja %#x, con 0 letras' % (arg, o - O))
                        n.guarda(o, r)
                        break
                else: continue
                break
            else: sys.exit('hostil.py: no está en ninguna hoja ' + arg)
        else: sys.exit('hostil.py: caso ' + caso)
    elif caso == 'iso-registro':
        raiz = u32(b, 16 * 2048 + 158) * 2048
        p = raiz; k = 0
        while b[p]:
            if k == 3: break
            p += b[p]; k += 1
        b[p] = 20
        print('DD-10: el cuarto registro de la raíz (en %#x), de 20 octetos' % p)
    else: sys.exit('hostil.py: caso ' + caso)
    open(img, 'wb').write(b)

if __name__ == '__main__':
    main()
