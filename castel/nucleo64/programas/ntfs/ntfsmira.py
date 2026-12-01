#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""ntfsmira.py - (NTFS-ESCRITURA) un «chkdsk» de solo mirar, para las pruebas
de lo que escribe ntfsesc.cas: escrito aquí, desde la documentación pública
de NTFS (no usa nada de ntfs-3g; ntfs-3g es otro juez, aparte).

    ntfsmira.py IMAGEN [--inicio SECTOR] [--arbol] [--sucio-vale]

Mira, sin cambiar nada:
  - el arranque; la MFT entera (las correcciones de secuencia de cada
    registro, sus atributos: el orden, los números, las medidas, los runs de
    los no residentes, sus trozos de registro seguidos y los tamaños);
  - los clusters: cada uno de un solo dueño (ninguno «cruzado»), todos los
    usados marcados en $Bitmap (y los marcados sin dueño: perdidos, aviso);
  - $MFT:$BITMAP con los registros en uso; $MFTMirr igual a la MFT;
  - las carpetas: su índice $I30 (la raíz y los bloques INDX, con sus
    correcciones), en orden (por $UpCase, como manda NTFS), un árbol B de
    verdad (todas las hojas a la misma altura, cada bloque usado una vez y
    con su bit en $BITMAP), cada entrada apuntando a un registro en uso con
    ese nombre en esa carpeta; y cada $FILE_NAME de cada archivo, en el índice
    de su carpeta; el número de nombres (hard links);
  - la marca de sucio de $Volume (error, salvo con --sucio-vale).
Con --arbol saca también «A ruta|tamaño|CRC» de cada archivo (como hazntfs.py).
Sale con 0 si no hay errores.
"""
import struct, sys, zlib

errores = []
avisos = []

def err(t):
    errores.append(t)

def aviso(t):
    avisos.append(t)

class Vol:
    pass

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def u64(b, o): return struct.unpack_from('<Q', b, o)[0]

def corrige(b, n, que):
    b = bytearray(b)
    ofs, cnt = u16(b, 4), u16(b, 6)
    if cnt != n // 512 + 1 or ofs < 8 or ofs + cnt * 2 > 510:
        raise ValueError('%s: la cabecera de las correcciones no vale' % que)
    usn = b[ofs:ofs + 2]
    for i in range(1, cnt):
        if b[i * 512 - 2:i * 512] != usn:
            raise ValueError('%s: la corrección del sector %d no cuadra (registro roto)' % (que, i))
        b[i * 512 - 2:i * 512] = b[ofs + i * 2:ofs + i * 2 + 2]
    return bytes(b)

def runs(a, que):
    """los runs de un atributo no residente: [(vcn, lcn o None, len)]"""
    p = u16(a, 32)
    vcn = u64(a, 16)
    lc = 0
    r = []
    while p < len(a) and a[p] != 0:
        h = a[p]
        nl, no = h & 15, h >> 4
        if nl == 0 or nl > 8 or no > 8 or p + 1 + nl + no > len(a):
            raise ValueError('%s: un run que no vale' % que)
        l = int.from_bytes(a[p + 1:p + 1 + nl], 'little', signed=True)
        if l <= 0:
            raise ValueError('%s: un run de %d clusters (la longitud va con signo: el bit de arriba, a 0)' % (que, l))
        if no:
            d = int.from_bytes(a[p + 1 + nl:p + 1 + nl + no], 'little', signed=True)
            lc += d
            if lc < 0:
                raise ValueError('%s: un run en un LCN negativo' % que)
            r.append((vcn, lc, l))
        else:
            r.append((vcn, None, l))
        vcn += l
        p += 1 + nl + no
    return r

def atributos(rec, que, tam):
    """[(off, tipo, nombre, no_residente, a)]: los atributos del registro (comprobados)"""
    out = []
    off = u16(rec, 20)
    usado = u32(rec, 24)
    if usado > tam or u32(rec, 28) != tam:
        err('%s: bytes_in_use %d / bytes_allocated %d no valen' % (que, usado, u32(rec, 28)))
        return out
    if off < 0x30 or off % 8:
        err('%s: los atributos empiezan en %d' % (que, off))
        return out
    ids = set()
    while True:
        if off + 8 > usado:
            err('%s: se acaban los atributos sin el final' % que)
            return out
        t = u32(rec, off)
        if t == 0xFFFFFFFF:
            if off + 8 != usado and (off + 8 + 7) // 8 * 8 != usado:
                err('%s: el final de los atributos (%d) no cuadra con bytes_in_use (%d)' % (que, off + 8, usado))
            break
        l = u32(rec, off + 4)
        if l < 24 or l % 8 or off + l > usado:
            err('%s: el atributo %X en %d mide %d' % (que, t, off, l))
            return out
        a = rec[off:off + l]
        nl, no = a[9], u16(a, 10)
        if nl and no + nl * 2 > l:
            err('%s: el nombre del atributo %X se sale' % (que, t))
        nombre = a[no:no + nl * 2].decode('utf-16-le', 'replace')
        nr = a[8]
        inst = u16(a, 14)
        if inst in ids:
            err('%s: el número de atributo %d repetido' % (que, inst))
        ids.add(inst)
        if inst >= u16(rec, 40):
            err('%s: el atributo %X lleva el número %d y el siguiente libre es %d' % (que, t, inst, u16(rec, 40)))
        if nr == 0:
            vl, vo = u32(a, 16), u16(a, 20)
            if vo > l or vo + vl > l or vo % 8:
                err('%s: el valor del atributo %X no cabe' % (que, t))
        else:
            if l < 64:
                err('%s: no residente de %d octetos' % (que, l))
                return out
            mp = u16(a, 32)
            if mp > l:
                err('%s: los runs del atributo %X empiezan fuera' % (que, t))
        out.append((off, t, nombre, nr, a))
        off += l
    # el orden: por tipo; con el mismo, por nombre (y los no residentes por VCN)
    for i in range(1, len(out)):
        x, y = out[i - 1], out[i]
        if x[1] > y[1]:
            err('%s: los atributos no van en orden (%X antes que %X)' % (que, x[1], y[1]))
    return out

def mayus(v, c):
    return v.upcase[c] if c < len(v.upcase) else c

def colacion(v, a, b):
    """compara dos nombres (listas de UTF-16) como el índice $I30"""
    n = min(len(a), len(b))
    for i in range(n):
        x, y = mayus(v, a[i]), mayus(v, b[i])
        if x != y:
            return -1 if x < y else 1
    if len(a) != len(b):
        return -1 if len(a) < len(b) else 1
    for i in range(n):
        if a[i] != b[i]:
            return -1 if a[i] < b[i] else 1
    return 0

def main():
    args = sys.argv[1:]
    inicio = 0
    if '--inicio' in args:
        i = args.index('--inicio'); inicio = int(args[i + 1]); del args[i:i + 2]
    arbol = '--arbol' in args
    sucio_vale = '--sucio-vale' in args
    args = [a for a in args if not a.startswith('--')]
    f = open(args[0], 'rb')
    v = Vol()
    def lee(o, n):
        f.seek(inicio * 512 + o)
        d = f.read(n)
        if len(d) != n:
            raise ValueError('lectura fuera de la imagen: %d' % o)
        return d
    boot = lee(0, 512)
    if boot[3:11] != b'NTFS    ':
        print('ntfsmira: no es NTFS'); sys.exit(2)
    bps = u16(boot, 11)
    spc = boot[13]
    if spc > 0x80:
        spc = 1 << (256 - spc)
    v.cs = bps * spc
    v.total = u64(boot, 40)
    v.clusters = v.total * bps // v.cs
    mft_lcn = u64(boot, 48)
    mirr_lcn = u64(boot, 56)
    x = struct.unpack_from('<b', boot, 64)[0]
    v.reg = (1 << -x) if x < 0 else x * v.cs
    x = struct.unpack_from('<b', boot, 68)[0]
    v.indx = (1 << -x) if x < 0 else x * v.cs
    # el registro 0, para los runs de la MFT
    r0 = corrige(lee(mft_lcn * v.cs, v.reg), v.reg, 'registro 0')
    mft_runs = []
    for (o, t, nm, nr, a) in atributos(r0, 'registro 0', v.reg):
        if t == 0x80 and nm == '':
            mft_runs = runs(a, '$MFT')
            mft_tam = u64(a, 48)
    def lee_vcn(rl, vcn, n):
        """n octetos desde el VCN vcn (por los runs rl)"""
        out = b''
        while n > 0:
            for (vv, lc, l) in rl:
                if vv <= vcn < vv + l:
                    k = min(n, (vv + l - vcn) * v.cs)
                    if lc is None:
                        out += bytes(k)
                    else:
                        out += lee((lc + vcn - vv) * v.cs, k)
                    n -= k
                    vcn += k // v.cs
                    break
            else:
                raise ValueError('VCN %d fuera de los runs' % vcn)
        return out
    def lee_valor(rl, pos, n):
        """n octetos desde la posición pos (cualquiera)"""
        c0 = pos // v.cs
        c1 = (pos + n + v.cs - 1) // v.cs
        d = lee_vcn(rl, c0, (c1 - c0) * v.cs)
        return d[pos - c0 * v.cs:pos - c0 * v.cs + n]
    v.nregs = mft_tam // v.reg
    # todos los registros
    regs = {}
    crudos = {}
    for n in range(v.nregs):
        try:
            b = lee_valor(mft_runs, n * v.reg, v.reg)
        except ValueError as e:
            err('registro %d: %s' % (n, e)); continue
        crudos[n] = b
        if b[:4] != b'FILE':
            continue
        try:
            regs[n] = corrige(b, v.reg, 'registro %d' % n)
        except ValueError as e:
            if u16(b, 22) & 1:
                err(str(e))
    en_uso = {n for n, r in regs.items() if u16(r, 22) & 1}
    # $MFT:$BITMAP
    mb = None
    for (o, t, nm, nr, a) in atributos(regs[0], 'registro 0', v.reg):
        if t == 0xB0:
            mb = lee_valor(runs(a, '$MFT:$BITMAP'), 0, u64(a, 48)) if nr else a[u16(a, 20):u16(a, 20) + u32(a, 16)]
    for n in range(v.nregs):
        bit = (mb[n >> 3] >> (n & 7)) & 1 if mb and n >> 3 < len(mb) else 0
        if (n in en_uso) and not bit:
            err('registro %d: en uso y libre en $MFT:$BITMAP' % n)
        if bit and n not in en_uso and n >= 24:
            aviso('registro %d: ocupado en $MFT:$BITMAP y sin usar' % n)
    # $MFTMirr
    nm_ = 4 if v.cs <= 4 * v.reg else v.cs // v.reg
    for n in range(nm_):
        if lee(mirr_lcn * v.cs + n * v.reg, v.reg) != crudos.get(n):
            err('$MFTMirr: el registro %d no es igual que en la MFT' % n)
    # $UpCase
    v.upcase = []
    for (o, t, nm, nr, a) in atributos(regs[10], 'registro 10', v.reg):
        if t == 0x80 and nm == '' and nr:
            d = lee_valor(runs(a, '$UpCase'), 0, u64(a, 48))
            v.upcase = list(struct.unpack('<%dH' % (len(d) // 2), d))
    # los atributos de cada archivo (base + extensiones), y los clusters
    archivo = {}            # base -> [(registro, off, tipo, nombre, nr, a)]
    for n in sorted(en_uso):
        r = regs[n]
        base = u64(r, 32) & 0xFFFFFFFFFFFF
        if n >= 16 and u32(r, 44) != n:
            err('registro %d: dice ser el %d' % (n, u32(r, 44)))
        b = n if base == 0 else base
        if base and base not in en_uso:
            err('registro %d: extensión del %d, que no está en uso' % (n, base))
        for (o, t, nm, nr, a) in atributos(r, 'registro %d' % n, v.reg):
            archivo.setdefault(b, []).append((n, o, t, nm, nr, a))
    dueño = {}
    def ocupa(lc, l, que):
        for c in range(lc, lc + l):
            if c >= v.clusters:
                err('%s: el cluster %d está fuera del volumen' % (que, c)); return
            if c in dueño:
                err('%s: el cluster %d también es de %s (cruzado)' % (que, c, dueño[c])); return
            dueño[c] = que
    datos = {}
    for b, ats in archivo.items():
        # los no residentes: trozos seguidos, tamaños
        grupos = {}
        for (n, o, t, nm, nr, a) in ats:
            if nr:
                grupos.setdefault((t, nm), []).append(a)
        for (t, nm), trozos in grupos.items():
            que = 'archivo %d, atributo %X %s' % (b, t, nm)
            trozos.sort(key=lambda a: u64(a, 16))
            vcn = 0
            todos = []
            for a in trozos:
                if u64(a, 16) != vcn:
                    err('%s: el trozo empieza en el VCN %d y tocaba el %d' % (que, u64(a, 16), vcn))
                try:
                    rl = runs(a, que)
                except ValueError as e:
                    err(str(e)); continue
                fin = rl[-1][0] + rl[-1][2] if rl else u64(a, 16)
                hv = u64(a, 24)
                if (hv == 0xFFFFFFFFFFFFFFFF and fin != 0) or (hv != 0xFFFFFFFFFFFFFFFF and hv + 1 != fin):
                    err('%s: highest_vcn %d y los runs llegan a %d' % (que, hv, fin))
                for (vv, lc, l) in rl:
                    if lc is not None:
                        ocupa(lc, l, que)
                todos += rl
                vcn = fin
            a0 = trozos[0]
            if u64(a0, 16) == 0:
                asig, tam, ini = u64(a0, 40), u64(a0, 48), u64(a0, 56)
                if asig != vcn * v.cs and not (u16(a0, 12) & 1):
                    err('%s: allocated_size %d y tiene %d clusters' % (que, asig, vcn))
                if not (ini <= tam <= asig) and not (u16(a0, 12) & 1):
                    err('%s: initialized %d, data %d, allocated %d no van en orden' % (que, ini, tam, asig))
                if u16(a0, 12) & 0x8001:
                    comp = sum(l for (vv, lc, l) in todos if lc is not None) * v.cs
                    if u64(a0, 64) != comp and not (u16(a0, 12) & 1):
                        err('%s: compressed_size %d y tiene %d' % (que, u64(a0, 64), comp))
            if t == 0x80 and nm == '':
                datos[b] = (todos, u64(a0, 48), u64(a0, 56), u16(a0, 12))
        for (n, o, t, nm, nr, a) in ats:
            if t == 0x80 and nm == '' and not nr:
                datos[b] = (None, u32(a, 16), u32(a, 16), 0, a[u16(a, 20):u16(a, 20) + u32(a, 16)])
    # los clusters del propio arranque (el 0) y del $Bitmap
    bmp = None
    for (n, o, t, nm, nr, a) in archivo.get(6, []):
        if t == 0x80 and nm == '' and nr:
            bmp = lee_valor(runs(a, '$Bitmap'), 0, u64(a, 48))
    malos_bm = perdidos = 0
    for c in range(v.clusters):
        bit = (bmp[c >> 3] >> (c & 7)) & 1
        if c in dueño and not bit:
            malos_bm += 1
            if malos_bm < 6:
                err('cluster %d: en uso (%s) y libre en $Bitmap' % (c, dueño[c]))
        if bit and c not in dueño:
            perdidos += 1
    if malos_bm >= 6:
        err('... y %d clusters más en uso y libres en $Bitmap' % (malos_bm - 5))
    if perdidos:
        aviso('%d clusters ocupados en $Bitmap sin dueño (perdidos)' % perdidos)
    # los nombres de cada archivo
    nombres = {}    # base -> [(padre, nombre (lista), espacio, crudo)]
    for b, ats in archivo.items():
        for (n, o, t, nm, nr, a) in ats:
            if t == 0x30 and not nr:
                fv = a[u16(a, 20):u16(a, 20) + u32(a, 16)]
                nl = fv[64]
                nombre = list(struct.unpack_from('<%dH' % nl, fv, 66))
                nombres.setdefault(b, []).append((u64(fv, 0) & 0xFFFFFFFFFFFF, nombre, fv[65], fv))
    for b in archivo:
        r = regs[b]
        if b >= 16 and b in nombres and u16(r, 18) != len(nombres[b]):
            err('archivo %d: dice %d nombres y tiene %d' % (b, u16(r, 18), len(nombres[b])))
        if b >= 24 and b not in nombres and u32(r, 32) == 0:
            err('archivo %d: en uso y sin nombre' % b)
    # las carpetas
    vistos = {}     # (carpeta, nombre en mayúsculas...) -> archivo
    entradas_de = {}  # carpeta -> [(archivo, nombre, espacio, clave)]
    carpetas = 0
    for b, ats in sorted(archivo.items()):
        if not u16(regs[b], 22) & 2:
            continue
        carpetas += 1
        que = 'carpeta %d' % b
        raiz = ia = bm = None
        for (n, o, t, nm, nr, a) in ats:
            if t == 0x90 and nm == '$I30':
                raiz = a[u16(a, 20):u16(a, 20) + u32(a, 16)]
            if t == 0xA0 and nm == '$I30' and u64(a, 16) == 0:
                ia = (a, [])
            if t == 0xB0 and nm == '$I30':
                bm = (lee_valor(runs(a, que), 0, u64(a, 48)) if nr else a[u16(a, 20):u16(a, 20) + u32(a, 16)])
        if raiz is None:
            err('%s: sin $INDEX_ROOT' % que); continue
        ia_rl = []
        for (n, o, t, nm, nr, a) in ats:
            if t == 0xA0 and nm == '$I30':
                ia_rl += runs(a, que)
        if u32(raiz, 0) != 0x30 or u32(raiz, 4) != 1 or u32(raiz, 8) != v.indx:
            err('%s: la raíz no es la de un $I30 (%X %X %d)' % (que, u32(raiz, 0), u32(raiz, 4), u32(raiz, 8)))
        grande = raiz[16 + 12] & 1
        if grande and not ia_rl:
            err('%s: raíz grande sin $INDEX_ALLOCATION' % que)
        if ia_rl and bm is None:
            err('%s: $INDEX_ALLOCATION sin $BITMAP' % que)
        bloques_vistos = set()
        orden = []
        hojas = set()
        def nodo(ents, hondo, quien):
            """recorre un nodo: sus entradas (comprobadas) y, en orden, sus hijos"""
            p = 0
            hijos = None
            while True:
                if p + 16 > len(ents):
                    err('%s: %s: se acaban las entradas sin la del final' % (que, quien)); return
                l, kl, fl = u16(ents, p + 8), u16(ents, p + 10), u32(ents, p + 12)
                if l < 16 or l % 8 or p + l > len(ents):
                    err('%s: %s: entrada de %d octetos' % (que, quien, l)); return
                tiene = fl & 1
                if hijos is None:
                    hijos = tiene
                elif hijos != tiene:
                    err('%s: %s: unas entradas con hijo y otras sin él' % (que, quien))
                if tiene:
                    vcn = u64(ents, p + l - 8)
                    if v.indx >= v.cs:
                        bl = vcn // (v.indx // v.cs)
                    else:
                        bl = vcn // (v.indx // 512)
                    if bl in bloques_vistos:
                        err('%s: el bloque %d se usa dos veces' % (que, bl)); return
                    bloques_vistos.add(bl)
                    if bm is None or bl >> 3 >= len(bm) or not (bm[bl >> 3] >> (bl & 7)) & 1:
                        err('%s: el bloque %d está libre en $BITMAP y se usa' % (que, bl))
                    try:
                        blq = lee_valor(ia_rl, bl * v.indx, v.indx)
                        if blq[:4] != b'INDX':
                            raise ValueError('el bloque %d no es INDX' % bl)
                        blq = corrige(blq, v.indx, '%s bloque %d' % (que, bl))
                        if u64(blq, 16) != vcn:
                            err('%s: el bloque %d dice ser el VCN %d' % (que, bl, u64(blq, 16)))
                        eo, il, al = u32(blq, 24), u32(blq, 28), u32(blq, 32)
                        if al != v.indx - 24 or il > al or eo < 16:
                            err('%s: el bloque %d: cabecera mala (%d %d %d)' % (que, bl, eo, il, al))
                        sub = blq[24 + eo:24 + il]
                        if blq[36] & 1 != (1 if sub and (u32(sub, len(sub) - 24 + 12) & 1 if len(sub) >= 24 else 0) else 0) and False:
                            pass
                        nodo(sub, hondo + 1, 'bloque %d' % bl)
                    except ValueError as e:
                        err('%s: %s' % (que, e))
                if fl & 2:
                    if not tiene:
                        hojas.add(hondo)
                        if p == 0 and quien != 'raíz':
                            aviso('%s: %s: una hoja vacía (solo el final)' % (que, quien))
                    elif p == 0 and quien != 'raíz':
                        err('%s: %s: un nodo con solo el final (y su hijo)' % (que, quien))
                    break
                if kl < 66 or 16 + kl > l:
                    err('%s: %s: clave de %d octetos' % (que, quien, kl)); return
                fv = ents[p + 16:p + 16 + kl]
                nl = fv[64]
                nombre = list(struct.unpack_from('<%dH' % nl, fv, 66))
                orden.append((nombre, u64(ents, p) & 0xFFFFFFFFFFFF, u16(ents, p + 6), fv[65], fv))
                p += l
        nodo(raiz[16 + u32(raiz, 16):16 + u32(raiz, 20)], 0, 'raíz')
        if len(hojas) > 1:
            err('%s: hojas a alturas distintas %s (no es un árbol B)' % (que, sorted(hojas)))
        if bm is not None:
            for bl in range(len(bm) * 8):
                if (bm[bl >> 3] >> (bl & 7)) & 1 and bl not in bloques_vistos:
                    err('%s: el bloque %d está ocupado en $BITMAP y no se usa' % (que, bl))
        for i in range(1, len(orden)):
            if colacion(v, orden[i - 1][0], orden[i][0]) >= 0:
                err('%s: fuera de orden: «%s» antes que «%s»' % (que, ''.join(map(chr, orden[i - 1][0])), ''.join(map(chr, orden[i][0]))))
        for (nombre, ref, sec, esp, fv) in orden:
            t = ''.join(map(chr, nombre))
            if ref not in en_uso:
                err('%s: «%s» apunta al registro %d, que no está en uso' % (que, t, ref)); continue
            if u16(regs[ref], 16) != sec:
                err('%s: «%s»: la secuencia %d y el registro tiene la %d' % (que, t, sec, u16(regs[ref], 16)))
            if not any(p == b and n == nombre and e == esp for (p, n, e, x) in nombres.get(ref, [])):
                err('%s: «%s» (registro %d) no tiene ese $FILE_NAME' % (que, t, ref))
            entradas_de.setdefault(b, []).append((ref, nombre, esp, fv))
            # lo que se repite: el tamaño
            if ref in datos and ref >= 24 and not u16(regs[ref], 22) & 2 and u64(fv, 48) != datos[ref][1]:
                aviso('%s: «%s»: el índice dice %d octetos y tiene %d' % (que, t, u64(fv, 48), datos[ref][1]))
    # cada nombre, en su carpeta
    for b, ns in nombres.items():
        for (p, nombre, esp, fv) in ns:
            if b < 16 and b != 5:
                continue
            if p not in entradas_de and p not in archivo:
                err('archivo %d: su carpeta %d no existe' % (b, p)); continue
            if not any(r == b and n == nombre and e == esp for (r, n, e, x) in entradas_de.get(p, [])):
                err('archivo %d: «%s» no está en el índice de su carpeta %d' % (b, ''.join(map(chr, nombre)), p))
    # las vistas de $Extend: $ObjId:$O (los identificadores de objeto) y $Reparse:$R
    def vista(rec, nombre_idx):
        """las entradas (clave, datos) de un índice de vista, en orden (comprobado)"""
        que = 'registro %d, índice %s' % (rec, nombre_idx)
        ats = archivo.get(rec, [])
        raiz = None
        rl = []
        bmv = None
        for (n, o, t, nm, nr, a) in ats:
            if t == 0x90 and nm == nombre_idx:
                raiz = a[u16(a, 20):u16(a, 20) + u32(a, 16)]
            if t == 0xA0 and nm == nombre_idx:
                rl += runs(a, que)
            if t == 0xB0 and nm == nombre_idx:
                bmv = (lee_valor(runs(a, que), 0, u64(a, 48)) if nr else a[u16(a, 20):u16(a, 20) + u32(a, 16)])
        if raiz is None:
            return None
        out = []
        vistos_b = set()
        def nodo(ents, hondo):
            p = 0
            while p + 16 <= len(ents):
                l, kl, fl = u16(ents, p + 8), u16(ents, p + 10), u32(ents, p + 12)
                if l < 16 or l % 8 or p + l > len(ents):
                    err('%s: entrada de %d octetos' % (que, l)); return
                if fl & 1:
                    vcn = u64(ents, p + l - 8)
                    bl = vcn // (v.indx // v.cs) if v.indx >= v.cs else vcn // (v.indx // 512)
                    if bl in vistos_b:
                        err('%s: el bloque %d dos veces' % (que, bl)); return
                    vistos_b.add(bl)
                    if bmv is None or not (bmv[bl >> 3] >> (bl & 7)) & 1:
                        err('%s: el bloque %d libre en su $BITMAP' % (que, bl))
                    try:
                        blq = corrige(lee_valor(rl, bl * v.indx, v.indx), v.indx, que)
                        nodo(blq[24 + u32(blq, 24):24 + u32(blq, 28)], hondo + 1)
                    except ValueError as e:
                        err('%s: %s' % (que, e))
                if fl & 2:
                    return
                out.append((ents[p + 16:p + 16 + kl], ents[p + u16(ents, p):p + u16(ents, p) + u16(ents, p + 2)]))
                p += l
        nodo(raiz[16 + u32(raiz, 16):16 + u32(raiz, 20)], 0)
        claves = [struct.unpack('<%dI' % (len(k) // 4), k) for (k, d) in out]
        for i in range(1, len(claves)):
            if claves[i - 1] >= claves[i]:
                err('%s: fuera de orden' % que)
        return out
    extend = {''.join(map(chr, n)): r for (r, n, e, x) in entradas_de.get(11, [])}
    objs = {}
    reps = {}
    for b, ats in archivo.items():
        for (n, o, t, nm, nr, a) in ats:
            if t == 0x40 and not nr:
                objs[bytes(a[u16(a, 20):u16(a, 20) + 16])] = b
            if t == 0xC0:
                tag = u32(a, u16(a, 20)) if not nr else None
                reps[b] = tag
    if '$ObjId' in extend:
        ents = vista(extend['$ObjId'], '$O') or []
        vistos_o = set()
        for (k, d) in ents:
            ref = u64(d, 0) & 0xFFFFFFFFFFFF if len(d) >= 8 else None
            if objs.get(bytes(k)) != ref:
                err('$ObjId: un identificador apunta al registro %s, que no lo tiene' % ref)
            vistos_o.add(bytes(k))
        for g, b in objs.items():
            if g not in vistos_o:
                err('archivo %d: su identificador de objeto no está en $ObjId' % b)
    if '$Reparse' in extend:
        ents = vista(extend['$Reparse'], '$R') or []
        vistos_r = set()
        for (k, d) in ents:
            tag, ref = u32(k, 0), u64(k, 4) & 0xFFFFFFFFFFFF
            if ref not in reps or (reps[ref] is not None and reps[ref] != tag):
                err('$Reparse: una entrada apunta al registro %d, que no es un punto de análisis (o no de esa clase)' % ref)
            vistos_r.add(ref)
        for b in reps:
            if b not in vistos_r:
                err('archivo %d: es un punto de análisis y no está en $Reparse' % b)
    # la marca de sucio
    sucio = False
    for (n, o, t, nm, nr, a) in archivo.get(3, []):
        if t == 0x70:
            fl = u16(a, u16(a, 20) + 10)
            sucio = bool(fl & 1)
    if sucio and not sucio_vale:
        err('el volumen está marcado sucio')
    # el árbol (como hazntfs.py)
    if arbol:
        def recorre(d, ruta, hondo):
            if hondo > 20:
                return
            for (ref, nombre, esp, fv) in entradas_de.get(d, []):
                if esp == 2 or ref < 24:
                    continue
                t = ruta + '\\' + ''.join(map(chr, nombre))
                if u16(regs[ref], 22) & 2:
                    recorre(ref, t, hondo + 1)
                elif ref in datos:
                    dd = datos[ref]
                    if dd[0] is None:
                        cont = dd[4]
                    elif dd[3] & 0xFF:
                        try:
                            cont = descomprime(dd[0], dd[1])
                        except ValueError as e:
                            err('%s: %s' % (t, e)); continue
                    else:
                        try:
                            cont = lee_valor(dd[0], 0, dd[2]) + bytes(dd[1] - dd[2]) if dd[1] < 200 << 20 else b''
                        except ValueError as e:
                            err('%s: %s' % (t, e)); continue
                    print('A %s|%d|%08X' % (t, dd[1], zlib.crc32(cont) & 0xFFFFFFFF))
        def lznt1(c):
            out = bytearray()
            p = 0
            while p + 2 <= len(c):
                h = u16(c, p)
                if h == 0:
                    break
                tam = (h & 0xFFF) + 1
                trozo = c[p + 2:p + 2 + tam]
                p += 2 + tam
                if not h & 0x8000:
                    out += trozo.ljust(4096, b'\0')
                    continue
                d = bytearray()
                q = 0
                while q < len(trozo):
                    marcas = trozo[q]; q += 1
                    for bit in range(8):
                        if q >= len(trozo):
                            break
                        if not (marcas >> bit) & 1:
                            d.append(trozo[q]); q += 1
                        else:
                            tok = u16(trozo, q); q += 2
                            n = len(d) - 1
                            sh = 12
                            while n >= 0x10:
                                n >>= 1; sh -= 1
                            l = (tok & ((1 << sh) - 1)) + 3
                            dist = (tok >> sh) + 1
                            for _ in range(l):
                                d.append(d[-dist])
                out += d.ljust(4096, b'\0')
            return bytes(out)
        def descomprime(rl, tam):
            u = 16 * v.cs
            out = bytearray()
            k = 0
            while len(out) < tam:
                vcn0 = k * 16
                trozos = [(vv, lc, l) for (vv, lc, l) in rl if vv < vcn0 + 16 and vv + l > vcn0]
                llenos = sum(min(vv + l, vcn0 + 16) - max(vv, vcn0) for (vv, lc, l) in trozos if lc is not None)
                if llenos == 0:
                    out += bytes(u)
                elif llenos == 16:
                    out += lee_vcn(rl, vcn0, u)
                else:
                    out += lznt1(lee_vcn(rl, vcn0, llenos * v.cs)).ljust(u, b'\0')[:u]
                k += 1
            return bytes(out[:tam])
        recorre(5, '', 0)
    for t in errores[:40]:
        print('MAL', t)
    if len(errores) > 40:
        print('MAL ... y %d más' % (len(errores) - 40))
    for t in avisos[:20]:
        print('AVISO', t)
    print('ntfsmira: %d registros en uso, %d carpetas, %d clusters usados de %d, %s, %d errores, %d avisos' % (
        len(en_uso), carpetas, len(dueño), v.clusters, 'SUCIO' if sucio else 'limpio', len(errores), len(avisos)))
    sys.exit(1 if errores else 0)

if __name__ == '__main__':
    main()
