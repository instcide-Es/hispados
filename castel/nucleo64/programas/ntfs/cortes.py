#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""cortes.py - el corte de luz de NTFS en TODOS los puntos (pruebas_ntfs64.sh).

    cortes.py BASE.img REGISTRO SALIDA N [--inicio SECTOR] [--cada K] [--desde A] [--hasta B] [--solo-orden]

BASE.img es el volumen de antes de la copia («NTFSPRB copia RUTA N»);
REGISTRO, lo que QEMU apuntó de esa copia con su controlador blklogwrites
(el formato de dm-log-writes de Linux): cada escritura que el invitado mandó
al disco, en su orden. Con las p primeras escrituras puestas sobre BASE.img
se tiene, exacto, el disco como quedaría si se fuese la luz justo después de
la escritura p. Aquí se hace eso para cada p (o cada K) y en cada disco se
miran los invariantes del controlador (ntfses64.cas):

  1. LIMPIO NUNCA A MEDIAS. Si $Volume dice «limpio», el volumen está entero:
     los jueces (juez.sh: ntfsmira con 0 errores, $MFTMirr igual que la MFT,
     ntfsfix -n, ntfsresize --check, ntfs-3g lo monta y ve lo mismo).
  2. SUCIO, PERO SIN DAÑO. Si dice «sucio»: ntfsmira no ve clusters cruzados
     ni más errores que los de una operación a medias (la marca; UN registro
     de $MFTMirr aún sin copiar, que cada registro se escribe en dos veces; y
     un archivo recién creado que aún no está en el índice de su carpeta: la
     entrada del índice es la última al crear); ntfsfix lo arregla (y
     ntfsfix -n lo procesa, salvo con el espejo a medias, que sin escribir no
     puede) y ntfs-3g lo monta después con lo ya cerrado, entero.
  3. LO CERRADO NO SE PIERDE. Los archivos de \\Copia que en un punto limpio
     están enteros (64 KB y su CRC), lo están en todos los puntos de después,
     limpios o sucios; en un punto limpio los enteros son 0..j seguidos y,
     como mucho, uno más recién creado (vacío o a medias no: vacío); y al
     final están los N.
  4. EL ORDEN DE LA MARCA. El registro 3 de la MFT nunca dice «limpio»
     mientras su copia de $MFTMirr dice «sucio» (al ensuciar, primero la MFT;
     al limpiar, primero la copia): con la MFT se decide, y así un corte entre
     las dos escrituras deja siempre «sucio», nunca un «limpio» con el espejo
     distinto (que ntfs-3g no monta y ningún Windows revisaría).

  5. LAS BARRERAS. Entre las dos escrituras de la marca al limpiar ($MFTMirr
     y luego la MFT) hay una orden de vaciar la caché del disco, y otra
     después de ensuciar, antes de la primera escritura que cambia algo: un
     disco de verdad puede asentar en otro orden lo que no va separado por
     esa orden, y aquí solo se rehacen los cortes en el orden mandado.

Dice «CORTES: ... P puntos de corte (L limpios, S sucios: ...), N archivos;
0 mal» y sale con 0; o cada punto malo y con 1.
"""
import os, re, struct, subprocess, sys, zlib

AQUI = os.path.dirname(os.path.abspath(__file__))
MAGIA = 0x6a736677736872           # «jsfwshr», la de dm-log-writes
F_DESCARTE, F_MARCA = 4, 8


def lee_registro(ruta):
    """las escrituras del registro: [(sector, octetos, posición de los datos en el registro)]"""
    f = open(ruta, 'rb')
    cab = f.read(512)
    magia, versión, n, tam_sec = struct.unpack_from('<QQQI', cab, 0)
    if magia != MAGIA:
        raise SystemExit('cortes.py: %s no es un registro de blklogwrites' % ruta)
    fin = os.path.getsize(ruta)
    pos = tam_sec
    esc = []
    vaciado = False             # ¿una orden de vaciar desde la última escritura?
    while pos + 32 <= fin:
        f.seek(pos)
        sector, nsec, marcas, largo = struct.unpack('<QQQQ', f.read(32))
        pos += tam_sec
        if marcas & F_MARCA:
            pos += (largo + tam_sec - 1) // tam_sec * tam_sec
            continue
        if marcas & F_DESCARTE:
            continue
        if nsec == 0:
            if marcas == 0 and sector == 0:
                break                   # (lo de después del final: ceros)
            vaciado = True              # (una orden de vaciar, sin datos)
            continue
        if pos + nsec * tam_sec > fin:
            break
        esc.append((sector * tam_sec, nsec * tam_sec, pos, vaciado or bool(marcas & 1)))
        vaciado = False
        pos += nsec * tam_sec
    return f, esc


def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def u64(b, o): return struct.unpack_from('<Q', b, o)[0]


class Vol:
    """lo justo para leer el registro 3 de la MFT y de $MFTMirr"""
    def __init__(self, f, inicio):
        self.f, self.ini = f, inicio * 512
        b = self.lee(0, 512)
        bps, spc = u16(b, 11), b[13]
        if spc > 0x80:
            spc = 1 << (256 - spc)
        self.cs = bps * spc
        x = struct.unpack_from('<b', b, 64)[0]
        self.reg = (1 << -x) if x < 0 else x * self.cs
        self.mft, self.mirr = u64(b, 48) * self.cs, u64(b, 56) * self.cs

    def lee(self, o, n):
        self.f.seek(self.ini + o)
        return self.f.read(n)

    def marca(self, base):
        """la marca de sucio del registro 3 que empieza en base: True, False, o None (ilegible: a medias)"""
        r = bytearray(self.lee(base + 3 * self.reg, self.reg))
        if r[:4] != b'FILE':
            return None
        uo, un = u16(r, 4), u16(r, 6)
        for i in range(1, un):                      # las correcciones de secuencia
            if r[i * 512 - 2:i * 512] != r[uo:uo + 2]:
                return None
            r[i * 512 - 2:i * 512] = r[uo + i * 2:uo + i * 2 + 2]
        o = u16(r, 20)
        while o + 8 <= self.reg and u32(r, o) != 0xFFFFFFFF:
            if u32(r, o) == 0x70 and r[o + 8] == 0:
                return bool(u16(r, o + u16(r, o + 20) + 10) & 1)
            if u32(r, o + 4) == 0:
                break
            o += u32(r, o + 4)
        return None

    def espejo_igual(self, n):
        return self.lee(self.mft + n * self.reg, self.reg) == self.lee(self.mirr + n * self.reg, self.reg)


def patrón2(i, k):
    return (i * 7 + k * 13 + (i >> 9)) & 0xFF


def corre(orden, **kw):
    return subprocess.run(orden, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', **kw)


def archivos(ruta):
    """{número: (tamaño, crc)} de los \\Copia\\archivo NNNN.bin de una lista «A ruta|tamaño|CRC»"""
    r = {}
    for l in open(ruta, encoding='utf-8', errors='replace'):
        if l.startswith('A \\Copia\\archivo ') and '|' in l:
            c = l.rstrip('\n').split('|')
            try:
                r[int(c[0][17:21])] = (int(c[1]), c[2] if len(c) > 2 else '')
            except ValueError:
                r[-1] = (0, 'ERROR')
    return r


def main():
    a = sys.argv[1:]
    def opción(n, d):
        if n in a:
            i = a.index(n); v = int(a[i + 1]); del a[i:i + 2]; return v
        return d
    solo_orden = '--solo-orden' in a        # solo los invariantes 4 y 5 (sin jueces: rápido)
    if solo_orden:
        a.remove('--solo-orden')
    inicio, cada = opción('--inicio', 0), opción('--cada', 1)
    desde, hasta = opción('--desde', 0), opción('--hasta', -1)
    base, registro, sal, total = a[0], a[1], a[2], int(a[3])
    os.makedirs(sal, exist_ok=True)
    flog, esc = lee_registro(registro)
    crc = [None] * total
    def crc_de(k):
        if crc[k] is None:
            crc[k] = '%08X' % (zlib.crc32(bytes(patrón2(i, k) for i in range(65536))) & 0xFFFFFFFF)
        return crc[k]
    w = os.path.join(sal, 'corte.img')
    subprocess.run(['cp', '--sparse=always', base, w], check=True)
    f = open(w, 'r+b')
    vol = Vol(f, inicio)
    if hasta < 0 or hasta > len(esc):
        hasta = len(esc)
    malos, limpios, sucios, medias, limpiezas, huérfanos = [], 0, 0, 0, 0, 0
    enteros = -1            # el mayor j con 0..j enteros en un punto limpio
    def mal(p, qué):
        malos.append((p, qué))
        print('MAL en el corte %d (tras la escritura %d de %d): %s' % (p, p, len(esc), qué), flush=True)
        # (el disco de ese punto se guarda, para mirarlo)
        if len(malos) <= 3:
            f.flush()
            subprocess.run(['cp', '--sparse=always', w, os.path.join(sal, 'malo-%d.img' % p)])
    def juez(img, más, ini=None):
        r = corre(['bash', os.path.join(AQUI, 'juez.sh'), img, '--inicio', str(inicio if ini is None else ini)] + más)
        return r.returncode == 0, r.stdout
    p = 0
    while True:
        # ---- el disco tras las p primeras escrituras ----
        if p >= desde and (p % cada == 0 or p == hasta):
            m, e = vol.marca(vol.mft), vol.marca(vol.mirr)
            # 4. el orden de la marca
            if m is False and e is not False:
                mal(p, 'la MFT dice «limpio» y $MFTMirr %s' % ('«sucio»' if e else 'tiene el registro 3 ilegible'))
            if m is None:
                mal(p, 'el registro 3 de la MFT, ilegible (¿escrito a medias?)')
            elif solo_orden:
                limpios += m is False
                sucios += m is True
            elif m is False:
                # 1. limpio: entero
                limpios += 1
                bien, dicho = juez(w, [])
                if not bien:
                    mal(p, 'limpio y los jueces no lo dan por bueno: ' + ' | '.join(dicho.strip().split('\n')[:6]))
                v = archivos(w + '.juez.ntfs3g')
                j = -1
                while j + 1 in v and v[j + 1] == (65536, crc_de(j + 1)):
                    j += 1
                resto = {k: x for k, x in v.items() if k > j}
                if len(resto) > 1 or any(x[0] != 0 for x in resto.values()) or any(k != j + 1 for k in resto):
                    mal(p, 'limpio con archivos a medias: enteros 0..%d y además %s' % (j, sorted(resto.items())[:3]))
                if j < enteros:
                    mal(p, 'limpio con menos archivos enteros (%d) que en un corte anterior (%d)' % (j + 1, enteros + 1))
                enteros = max(enteros, j)
            else:
                # 2. sucio: sin daño, y ntfsfix lo procesa
                sucios += 1
                if any(not vol.espejo_igual(n) for n in range(4)):
                    medias += 1
                x = os.path.join(sal, 'sucio.img')
                subprocess.run(['cp', '--sparse=always', w, x], check=True)
                juez(x, ['--sucio-vale'])
                mira = open(x + '.juez.mira', encoding='utf-8', errors='replace').read()
                # lo que sí puede verse a medias de una operación (y por eso va sucio):
                # un registro del espejo aún sin copiar (uno solo: cada registro va a la
                # MFT y, acto seguido, a $MFTMirr) y un archivo recién creado que aún no
                # está en el índice de su carpeta (la entrada del índice, la última al crear)
                errores = []
                for l in mira.split('\n'):
                    if not l.startswith('MAL'):
                        continue
                    if re.fullmatch(r'MAL \$MFTMirr: el registro \d+ no es igual que en la MFT', l):
                        continue
                    if re.fullmatch(r'MAL archivo \d+: «.*» no está en el índice de su carpeta \d+', l):
                        huérfanos += 1
                        continue
                    errores.append(l)
                if 'cruzad' in mira.lower() or errores:
                    mal(p, 'sucio y con daño: ' + ' | '.join(errores[:5]))
                distintos = [n for n in range(4) if not vol.espejo_igual(n)]
                if len(distintos) > 1:
                    mal(p, '$MFTMirr distinto en más de un registro a la vez: %s' % distintos)
                # (ntfsfix -n, que no cambia nada, no puede con el espejo distinto: ahí, solo el de verdad)
                if not distintos and 'processed successfully' not in open(x + '.juez.fix', errors='replace').read():
                    mal(p, 'sucio y ntfsfix -n no lo procesa')
                # (ntfsfix de verdad, en la copia; y entonces ntfs-3g ha de montarlo y lo cerrado, estar)
                vx = x + '.vol'
                subprocess.run(['dd', 'if=' + x, 'of=' + vx, 'bs=512', 'skip=%d' % inicio, 'status=none', 'conv=sparse'], check=True)
                r = corre(['ntfsfix', vx], env=dict(os.environ, PATH=os.environ['PATH'] + ':/usr/sbin'))
                if 'processed successfully' not in r.stdout:
                    mal(p, 'sucio y ntfsfix no lo arregla: ' + ' '.join(r.stdout.strip().split('\n')[-2:]))
                bien, dicho = juez(vx, ['--sucio-vale'], 0)
                v = archivos(vx + '.juez.ntfs3g') if os.path.exists(vx + '.juez.ntfs3g') else {}
                if 'ntfs-3g no lo monta' in dicho:
                    mal(p, 'sucio y, tras ntfsfix, ntfs-3g no lo monta')
                for k in range(enteros + 1):
                    if v.get(k) != (65536, crc_de(k)):
                        mal(p, 'sucio y un archivo ya cerrado no está entero: el %d: %s' % (k, v.get(k)))
                        break
                for q in os.listdir(sal):
                    if q.startswith('sucio.img'):
                        os.remove(os.path.join(sal, q))
            if len(malos) > 20:
                print('CORTES: demasiados puntos malos; se deja aquí')
                break
        if p >= hasta:
            break
        pos, n, dónde, vaciado = esc[p]
        antes = vol.marca(vol.mft)
        flog.seek(dónde)
        f.seek(pos)
        f.write(flog.read(n))
        p += 1
        # 5. las barreras
        f.flush()
        ahora = vol.marca(vol.mft)
        if antes is True and ahora is False:
            limpiezas += 1
            if not vaciado:
                mal(p, 'la MFT pasa a «limpio» sin una orden de vaciar entre la escritura de $MFTMirr y la suya')
        if antes is False and ahora is True:
            # (la siguiente, p, es la de $MFTMirr: antes de ella, vaciar; si no, un disco
            # de verdad puede asentar el espejo antes que la MFT)
            if p < len(esc) and not esc[p][3] and not solo_orden:
                mal(p, 'tras ensuciar la MFT no hay una orden de vaciar antes de la escritura de $MFTMirr')
            # (después viene la de $MFTMirr, p; la siguiente, p + 1, ya cambia algo: antes, vaciar)
            if p + 1 < len(esc) and not esc[p + 1][3]:
                mal(p, 'tras ensuciar no hay una orden de vaciar antes de la primera escritura que cambia algo')
    f.close()
    if hasta == len(esc) and enteros != total - 1 and not solo_orden:
        mal(hasta, 'al final, %d archivos enteros y no %d' % (enteros + 1, total))
    for q in os.listdir(sal):
        if q.startswith('corte.img'):
            os.remove(os.path.join(sal, q))
    print('CORTES: %d escrituras en el registro; %d puntos de corte (%d limpios, %d sucios: %d de ellos con un registro de $MFTMirr a medias y %d con un archivo recién creado aún fuera del índice), %d veces limpiado, %d archivos; %d mal'
          % (len(esc), limpios + sucios, limpios, sucios, medias, huérfanos, limpiezas, enteros + 1, len(malos)))
    sys.exit(1 if malos else 0)


if __name__ == '__main__':
    main()
