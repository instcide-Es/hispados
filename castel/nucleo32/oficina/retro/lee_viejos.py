# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# oficina/retro/lee_viejos.py - lectores APARTE (en Python, sin nada del C de
# la oficina) de los formatos de las gamas de antes, para las pruebas de la
# retrocompatibilidad (pruebas_retro.sh): leen el archivo de entonces y lo
# comparan con lo que dice el programa de hoy. Si los dos lectores, hechos
# cada uno por su lado a partir de la documentación del formato, dicen lo
# mismo, la conversión no ha perdido nada.
#   compara-cta S.TXT hoy.csv          lo que imprimió Cuentas de Hispa-8086 contra el CSV de Cuentas 2
#   compara-dif S.DIF hoy.csv          el .DIF contra el CSV de Cuentas 2
#   compara-lamina X.PRE|X.PUB vuelca  el .PRE o .PUB contra «--vuelca» de Presentaciones o Publicaciones
#   tablas-bdd X.BDD                   los nombres de sus tablas
#   compara-bdd X.BDD TABLA hoy.csv    la tabla (con su diario .BDJ) contra «--exporta» de Datos
#   compara-fac X.DAT hoy.fac emitidas.csv recibidas.csv
#   compara-csv386 EMITIDAS.CSV emitidas.csv
#   estropea MUESTRA CARPETA N         copias cortadas y con octetos cambiados (con semilla)
import csv, io, os, random, re, struct, sys


def u16(d, o):
    return struct.unpack_from('<H', d, o)[0]


def u32(d, o):
    return struct.unpack_from('<I', d, o)[0]


def i32(d, o):
    return struct.unpack_from('<i', d, o)[0]


def lee_csv(ruta):
    t = open(ruta, 'rb').read().decode('utf-8-sig')
    return [f for f in csv.reader(io.StringIO(t), delimiter=';')]


def numero(s):
    s = s.strip().replace('\u2212', '-')
    for suf in (' €', '€', ' pts', '%'):
        if s.endswith(suf):
            s = s[:-len(suf)]
    s = s.replace('.', '').replace(',', '.')
    return float(s)


# ---------------------------------------------------------------- Cuentas
def compara_cta(txt, hoy):
    lineas = open(txt, 'rb').read().decode('cp437').replace('\r', '').split('\n')
    filas = lee_csv(hoy)
    n = 0
    for f, lin in enumerate(lineas):
        if not lin.strip():
            continue
        for c in range(4):
            viejo = lin[c * 10:(c + 1) * 10].strip()
            nuevo = filas[f][c].strip() if f < len(filas) and c < len(filas[f]) else ''
            n += 1
            if viejo and set(viejo) == {'#'}:
                continue  # (no cabía en la columna de entonces)
            if viejo == nuevo:
                continue
            if viejo.startswith('#') and nuevo.replace('¡', '').replace('!', '') == viejo:
                continue
            try:
                a, b = numero(viejo), numero(nuevo)
                if abs(a - b) <= 1e-5 * max(1.0, abs(a)):
                    continue
            except ValueError:
                pass
            return 'la celda %s%d: allí «%s», aquí «%s»' % ('ABCD'[c], f + 1, viejo, nuevo)
    return 'iguales %d' % n


def lee_dif(ruta):
    lin = open(ruta, 'rb').read().decode('cp437').replace('\r', '').split('\n')
    i = 0
    while i < len(lin) and lin[i] != 'DATA':
        i += 3
    i += 3
    filas = []
    while i + 1 < len(lin):
        a, b = lin[i], lin[i + 1]
        i += 2
        if a.startswith('-1'):
            if b == 'EOD':
                break
            filas.append([])
            continue
        if a.startswith('0,'):
            if b == 'V':
                filas[-1].append(('n', float(a[2:])))
            elif b in ('TRUE', 'FALSE'):
                filas[-1].append(('t', 'VERDADERO' if b == 'TRUE' else 'FALSO'))
            elif b == 'NA':
                filas[-1].append(('t', ''))
            else:
                filas[-1].append(('t', '#ERROR' if b == 'ERROR' else b))
        else:
            t = b
            if len(t) >= 2 and t[0] == '"' and t[-1] == '"':
                t = t[1:-1].replace('""', '"')
            filas[-1].append(('t', t))
    return filas


def compara_dif(dif, hoy):
    viejo = lee_dif(dif)
    filas = lee_csv(hoy)
    n = 0
    for f, fila in enumerate(viejo):
        for c, (clase, v) in enumerate(fila):
            nuevo = filas[f][c].strip() if f < len(filas) and c < len(filas[f]) else ''
            n += 1
            if clase == 't':
                if v != nuevo:
                    return 'la celda %d,%d: allí «%s», aquí «%s»' % (f + 1, c + 1, v, nuevo)
                continue
            try:
                b = numero(nuevo)
            except ValueError:
                return 'la celda %d,%d: allí %r, aquí «%s»' % (f + 1, c + 1, v, nuevo)
            if abs(v - b) > 1e-7 * max(1.0, abs(v)):
                return 'la celda %d,%d: allí %r, aquí «%s»' % (f + 1, c + 1, v, nuevo)
    return 'iguales %d' % n


# ---------------------------------------------------------------- láminas
ADORNOS = {0: [(0, 572, 800, 28), (0, 572, 120, 28)], 1: [(0, 0, 22, 600), (22, 0, 4, 600)],
           2: [(0, 560, 800, 40), (640, 560, 160, 40), (620, 560, 12, 40)],
           3: [(0, 0, 26, 600), (26, 578, 774, 6), (0, 540, 26, 60)],
           4: [(10, 10, 780, 3), (10, 587, 780, 3), (10, 10, 3, 580), (787, 10, 3, 580),
               (17, 17, 766, 1), (17, 582, 766, 1), (17, 17, 1, 566), (782, 17, 1, 566)],
           5: [(0, 586, 800, 4)]}


def num3(v):
    t = ('%.3f' % v).rstrip('0').rstrip('.')
    return '0' if t in ('-0', '') else t


def escapa(t):
    return t.replace('\\', '\\\\').replace('\n', '\\n').replace('\t', '\\t')


def texto_lamina(b, numeros):
    if b.endswith(b'\n'):
        b = b[:-1]
    sal = []
    cuenta = [0, 0, 0]
    for par in b.split(b'\n') if b else []:
        nivel = 0
        while nivel < 2 and par[nivel:nivel + 1] == b'\t':
            nivel += 1
        cuerpo = par[nivel:]
        t = '\t' * nivel
        if numeros and cuerpo:
            cuenta[nivel] += 1
            for k in range(nivel + 1, 3):
                cuenta[k] = 0
            t += ('%d. ' % cuenta[0]) if nivel == 0 else ('%s) ' % chr(ord('a') + (cuenta[nivel] - 1) % 26))
        t += ''.join(ch for ch in cuerpo.decode('cp437') if ch == '\t' or ord(ch) >= 32)
        sal.append(t)
    return '\n'.join(sal)


def lee_lamina(ruta):
    d = open(ruta, 'rb').read()
    assert d[:8] in (b'PRESENT\x1a', b'PUBLICA\x1a')
    pres = d[:8] == b'PRESENT\x1a'
    an, al, margen, npag, nobj, tf = (u16(d, o) for o in (8, 10, 12, 14, 16, 18))
    nd = u32(d, 20)
    base = 24 + nobj * tf
    tema = d[base + nd] if pres and len(d) >= base + nd + 4 else 0
    if tema > 5:
        tema = 0
    pags = [{'obj': [], 'notas': None} for _ in range(npag)]
    if pres and (an, al) == (800, 600):
        for p in pags:
            for (x, y, w, h) in ADORNOS[tema]:
                p['obj'].append(('forma', x * .75, y * .75, w * .75, h * .75, ''))
    for i in range(nobj):
        f = d[24 + i * tf:24 + (i + 1) * tf]
        tipo, pag, band, papel = f[0], f[1], f[31], f[30]
        x, y, w, h = (i32(f, o) for o in (4, 8, 12, 16))
        dat, largo = u32(f, 32), u32(f, 36)
        datos = d[base + dat:base + dat + largo]
        if tipo == 1 and band & 2:
            if papel == 9 and largo and pags[pag]['notas'] is None:
                pags[pag]['notas'] = texto_lamina(datos, False)
            continue
        if tipo == 1 and band & 4:
            continue
        if tipo != 4:
            if w < 0:
                x, w = x + w, -w
            if h < 0:
                y, h = y + h, -h
            w, h = max(w * .75, 1), max(h * .75, 1)
        else:
            w, h = w * .75, h * .75
        clase = 'texto' if tipo == 1 else 'imagen' if tipo == 5 else 'forma'
        t = texto_lamina(datos, bool(band & 8)) if tipo == 1 else ''
        pags[pag]['obj'].append((clase, x * .75, y * .75, w, h, t))
    return pags


def compara_lamina(ruta, vuelca):
    pags = lee_lamina(ruta)
    hoy = []
    for lin in open(vuelca, encoding='utf-8').read().split('\n'):
        m = re.match(r'^pagina (\d+): (\d+) objetos', lin)
        if m:
            hoy.append({'obj': [], 'notas': None})
            continue
        if lin.startswith('  notas: '):
            hoy[-1]['notas'] = lin[9:]
            continue
        m = re.match(r'^  (texto|imagen|forma) \d+(?: \([^)]*\))? caja ([-0-9.]+) ([-0-9.]+) ([-0-9.]+) ([-0-9.]+)(.*)$', lin)
        if m:
            resto = m.group(6)
            resto = re.sub(r'^ sigue \d+', '', resto)
            resto = re.sub(r'^ DESBORDA', '', resto)
            t = resto[2:] if resto.startswith(': ') else ''
            t = re.sub(r' \[ve: .*\]$', '', t) if not resto.startswith(': ') else t
            hoy[-1]['obj'].append((m.group(1), m.group(2), m.group(3), m.group(4), m.group(5), t))
    if len(hoy) != len(pags):
        return 'allí %d páginas, aquí %d' % (len(pags), len(hoy))
    n = 0
    for k, (a, b) in enumerate(zip(pags, hoy)):
        if (a['notas'] or None) != (None if b['notas'] is None else b['notas']) and escapa(a['notas'] or '') != (b['notas'] or ''):
            return 'página %d: las notas: allí «%s», aquí «%s»' % (k + 1, a['notas'], b['notas'])
        if len(a['obj']) != len(b['obj']):
            return 'página %d: allí %d objetos, aquí %d' % (k + 1, len(a['obj']), len(b['obj']))
        for j, (x, y) in enumerate(zip(a['obj'], b['obj'])):
            esperado = (x[0], num3(x[1]), num3(x[2]), num3(x[3]), num3(x[4]), escapa(x[5]))
            if esperado != y:
                return 'página %d, objeto %d: allí %r, aquí %r' % (k + 1, j + 1, esperado, y)
            n += 1
    return 'iguales %d' % n


# ---------------------------------------------------------------- Datos
def suma(b):
    s = 0
    for c in b:
        s = (s + c) & 0xFFFFFFFF
        s = ((s << 1) | (s >> 31)) & 0xFFFFFFFF
    return s


def lee_bdd(ruta):
    d = open(ruta, 'rb').read()
    assert d[:4] == b'HBDD' and u32(d, 4) == 1
    tam, ntab = u32(d, 8), u32(d, 16)
    assert suma(d[32:tam]) == u32(d, 12), 'la suma del .BDD no cuadra'
    tablas = []
    o = 32
    for _ in range(ntab):
        tt, nr, nc = u32(d, o), u32(d, o + 4), d[o + 8]
        nombre = d[o + 16:o + 40].split(b'\0')[0].decode('cp437')
        campos = []
        for k in range(nc):
            c = d[o + 40 + k * 32:o + 72 + k * 32]
            campos.append((c[:20].split(b'\0')[0].decode('cp437'), c[20], c[21]))
        q = o + 40 + nc * 32
        regs = []
        for _ in range(nr):
            largo = u16(d, q)
            regs.append(d[q:q + largo])
            q += largo
        tablas.append({'nombre': nombre, 'campos': campos, 'regs': regs})
        o += tt
    # el diario
    rj = ruta[:-1] + ('j' if ruta[-1] == 'd' else 'J')
    if os.path.exists(rj):
        j = open(rj, 'rb').read()
        if j[:4] == b'HBDJ' and u32(j, 8) == tam and u32(j, 12) == u32(d, 12):
            o = 16
            while o + 12 <= len(j):
                largo, nreg = u16(j, o + 2), u32(j, o + 4)
                if o + 12 + largo > len(j) or suma(j[o:o + 8 + largo]) != u32(j, o + 8 + largo):
                    break
                t = tablas[j[o + 1]]
                if j[o:o + 1] == b'P':
                    if nreg == 0xFFFFFFFF:
                        t['regs'].append(j[o + 8:o + 8 + largo])
                    else:
                        t['regs'][nreg] = j[o + 8:o + 8 + largo]
                else:
                    del t['regs'][nreg]
                o += 12 + largo
    for t in tablas:
        filas = []
        for r in t['regs']:
            o = 2
            fila = []
            for (_, tipo, dec) in t['campos']:
                if tipo in (0, 4):
                    largo = u16(r, o)
                    fila.append(('t', ''.join(ch for ch in r[o + 2:o + 2 + largo].decode('cp437') if ch in '\t\n' or ord(ch) >= 32)))
                    o += 2 + largo
                elif tipo == 1:
                    v = i32(r, o)
                    fila.append(('n', None if v == -0x80000000 else v / 10 ** dec))
                    o += 4
                elif tipo == 2:
                    v = u32(r, o)
                    fila.append(('t', '%02d/%02d/%04d' % (v % 100, v // 100 % 100, v // 10000) if v else ''))
                    o += 4
                else:
                    fila.append(('t', 'Sí' if r[o] else 'No'))
                    o += 1
            filas.append(fila)
        t['filas'] = filas
    return tablas


def compara_bdd(ruta, tabla, hoy):
    t = [x for x in lee_bdd(ruta) if x['nombre'] == tabla][0]
    filas = lee_csv(hoy)
    if [c[0] for c in t['campos']] != filas[0]:
        return 'los campos: allí %r, aquí %r' % ([c[0] for c in t['campos']], filas[0])
    filas = filas[1:]
    if len(filas) != len(t['filas']):
        return 'allí %d registros, aquí %d' % (len(t['filas']), len(filas))
    for k, (a, b) in enumerate(zip(t['filas'], filas)):
        for c, (clase, v) in enumerate(a):
            nuevo = b[c] if c < len(b) else ''
            if clase == 'n':
                if v is None:
                    bien = nuevo == ''
                else:
                    try:
                        bien = abs(numero(nuevo) - v) < 1e-9
                    except ValueError:
                        bien = False
            else:
                bien = v == nuevo
            if not bien:
                return 'registro %d, campo «%s»: allí %r, aquí %r' % (k + 1, t['campos'][c][0], v, nuevo)
    return 'iguales %d' % len(filas)


# ---------------------------------------------------------------- Facturas
def redondea(num, den):
    neg = num < 0
    r = (abs(num) + den // 2) // den
    return -r if neg else r


def txt437(b):
    return ''.join(ch for ch in b.split(b'\0')[0].decode('cp437') if ord(ch) >= 32).rstrip(' ')


def lee_fac386(ruta):
    d = open(ruta, 'rb').read()
    assert d[:4] == b'HFAC'
    ver, nf = u32(d, 4), u32(d, 8)
    tam = 780 if ver == 2 else 720
    facs = []
    for i in range(nf):
        f = d[256 + i * tam:256 + (i + 1) * tam]
        iva, ret = u32(f, 4), u32(f, 8)
        iva = 0 if iva > 5000 else iva
        ret = 0 if ret > 5000 else ret
        lineas = []
        s = 0
        for k in range(min(f[2], 12)):
            lin = f[144 + k * 48:192 + k * 48]
            cant, pre = i32(lin, 36), i32(lin, 40)
            lineas.append((txt437(lin[:36]), cant, pre))
            im = redondea(cant * pre, 1000)
            if abs(im) > 99999999:
                im = 0
            s += im
        if f[3] & 1:
            base = redondea(s * 10000, 10000 + iva)
            cuota = s - base
        else:
            base = s
            cuota = redondea(s * iva, 10000)
        reten = redondea(base * ret, 10000)
        v = u32(f, 12)
        facs.append({
            'recibida': f[0] & 1, 'pagada': f[1] != 0, 'incl': f[3] & 1, 'iva': iva, 'ret': ret,
            'fecha': '%04d-%02d-%02d' % (v // 10000, v // 100 % 100, v % 100) if v else '',
            'numero': txt437(f[16:32]), 'cliente': txt437(f[32:72]), 'nif': txt437(f[72:88]), 'lineas': lineas,
            'emitida': (not f[0] & 1) and (ver < 2 or f[720] & 1),
            'base': base, 'cuota': cuota, 'reten': reten, 'total': base + cuota - reten})
    return facs


def lee_fac_hoy(ruta):
    secs = []
    for lin in open(ruta, encoding='utf-8').read().split('\n'):
        if lin.startswith('['):
            secs.append((lin.strip('[]'), {'lineas': []}))
        elif '=' in lin and secs and not lin.startswith('#'):
            k, v = lin.split('=', 1)
            if k == 'linea':
                secs[-1][1]['lineas'].append(v.split('\t'))
            else:
                secs[-1][1][k] = v
    return secs


def cent(s):
    return int(round(float(s.replace('.', '').replace(',', '.')) * 100))


def compara_fac(dat, hoy, emitidas, recibidas):
    viejas = lee_fac386(dat)
    secs = lee_fac_hoy(hoy)
    fac = [s[1] for s in secs if s[0] == 'factura']
    rec = [s[1] for s in secs if s[0] == 'recibida']
    v_fac = [f for f in viejas if not f['recibida']]
    v_rec = [f for f in viejas if f['recibida']]
    if len(fac) != len(v_fac) or len(rec) != len(v_rec):
        return 'allí %d emitidas o borradores y %d recibidas; aquí %d y %d' % (len(v_fac), len(v_rec), len(fac), len(rec))
    for a, b in list(zip(v_fac, fac)) + list(zip(v_rec, rec)):
        quien = a['numero'] or a['cliente']
        if a['recibida'] or a['emitida']:
            esperado = a['numero'] if (a['numero'] or a['recibida']) else '(sin número)'
            if b.get('numero', '') != esperado:
                return 'el número: allí «%s», aquí «%s»' % (a['numero'], b.get('numero'))
        if not a['recibida']:
            if b.get('estado') != ('emitida' if a['emitida'] else 'borrador'):
                return '%s: allí %s, aquí %s' % (quien, 'emitida' if a['emitida'] else 'borrador', b.get('estado'))
            if not a['emitida'] and b.get('numero'):
                return '%s: un borrador con número' % quien
        if b.get('fecha', '') != a['fecha']:
            return '%s: la fecha: allí %s, aquí %s' % (quien, a['fecha'], b.get('fecha'))
        if b.get('c_nombre', '') != a['cliente'] or b.get('c_nif', '') != a['nif']:
            return '%s: el cliente: allí %r, aquí %r' % (quien, (a['cliente'], a['nif']), (b.get('c_nombre'), b.get('c_nif')))
        if int(b.get('iva_incluido', '0')) != a['incl'] or cent(b.get('irpf', '0')) != a['ret'] or int(b.get('cobrada', '0')) != int(a['pagada']):
            return '%s: IVA incluido, retención o pagada no coinciden' % quien
        if len(b['lineas']) != len(a['lineas']):
            return '%s: allí %d líneas, aquí %d' % (quien, len(a['lineas']), len(b['lineas']))
        for x, y in zip(a['lineas'], b['lineas']):
            if (x[0], x[1], x[2], a['iva']) != (y[0], int(round(float(y[1]) * 1000)), int(round(float(y[2]) * 100)), int(round(float(y[4]) * 100))):
                return '%s: la línea: allí %r, aquí %r' % (quien, x + (a['iva'],), y)
    # los importes, al céntimo: los de las emitidas, del libro de emitidas; los de las recibidas, del suyo
    filas = lee_csv(emitidas)[1:]
    hoy_e = sorted((f[2], cent(f[6]), cent(f[7]), cent(f[9]), cent(f[10])) for f in filas)
    alli_e = sorted((f['numero'] or '(sin número)', f['base'], f['cuota'], f['reten'], f['total']) for f in v_fac if f['emitida'])
    if hoy_e != alli_e:
        return 'los importes de las emitidas: allí %r, aquí %r' % (alli_e, hoy_e)
    filas = lee_csv(recibidas)[1:]
    hoy_r = [(f[1], cent(f[4]), cent(f[5]), cent(f[6]), cent(f[7])) for f in filas]
    alli_r = [(f['numero'], f['base'], f['cuota'], f['reten'], f['total']) for f in v_rec]
    if hoy_r != alli_r:
        return 'los importes de las recibidas: allí %r, aquí %r' % (alli_r, hoy_r)
    return 'iguales %d' % len(viejas)


def compara_csv386(viejo, hoy):
    t = open(viejo, 'rb').read().decode('cp437').replace('\r', '')
    alli = []
    for f in list(csv.reader(io.StringIO(t), delimiter=';'))[1:]:
        if f:
            alli.append((f[0].replace(' repetida (v1)', ''), f[1], f[2], f[3], cent(f[4]), cent(f[5]), cent(f[6]), cent(f[7])))
    aqui = [(f[2], f[0], f[4], f[5], cent(f[6]), cent(f[7]), cent(f[9]), cent(f[10])) for f in lee_csv(hoy)[1:]]
    if sorted(alli) != sorted(aqui):
        return 'allí %r, aquí %r' % (sorted(alli), sorted(aqui))
    return 'iguales %d' % len(alli)


# ---------------------------------------------------------------- estropear
def estropea(muestra, carpeta, n):
    d = open(muestra, 'rb').read()
    ext = os.path.splitext(muestra)[1]
    azar = random.Random(20261209)
    largos = set(range(0, min(len(d), 140))) | {azar.randrange(len(d)) for _ in range(n)} | {len(d) - 1, len(d) - 2, len(d) - 4}
    k = 0
    for largo in sorted(x for x in largos if 0 <= x < len(d)):
        open(os.path.join(carpeta, 'c%04d%s' % (k, ext)), 'wb').write(d[:largo])
        k += 1
    for _ in range(n * 2):
        b = bytearray(d)
        for _ in range(azar.choice((1, 1, 2, 4, 8))):
            p = azar.randrange(len(b))
            b[p] = azar.choice((0, 0xFF, 0x80, 0x7F, azar.randrange(256), (b[p] + 1) & 255))
        open(os.path.join(carpeta, 'm%04d%s' % (k, ext)), 'wb').write(bytes(b))
        k += 1
    # los números de las cabeceras, a lo bruto
    for p in range(0, min(len(d) - 4, 64), 2):
        for v in (0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x00010000):
            b = bytearray(d)
            b[p:p + 4] = struct.pack('<I', v)
            open(os.path.join(carpeta, 'n%04d%s' % (k, ext)), 'wb').write(bytes(b))
            k += 1
    print(k)


def main():
    a = sys.argv[1:]
    if a[0] == 'compara-cta':
        print(compara_cta(a[1], a[2]))
    elif a[0] == 'compara-dif':
        print(compara_dif(a[1], a[2]))
    elif a[0] == 'compara-lamina':
        print(compara_lamina(a[1], a[2]))
    elif a[0] == 'tablas-bdd':
        print(' '.join(t['nombre'] for t in lee_bdd(a[1])))
    elif a[0] == 'compara-bdd':
        print(compara_bdd(a[1], a[2], a[3]))
    elif a[0] == 'compara-fac':
        print(compara_fac(a[1], a[2], a[3], a[4]))
    elif a[0] == 'compara-csv386':
        print(compara_csv386(a[1], a[2]))
    elif a[0] == 'estropea':
        estropea(a[1], a[2], int(a[3]))
    else:
        sys.exit('¿' + a[0] + '?')


try:
    main()
except Exception as e:  # (que la prueba lo diga, sin traza)
    print('no se ha podido comparar: %s: %s' % (type(e).__name__, e))
    sys.exit(1)
