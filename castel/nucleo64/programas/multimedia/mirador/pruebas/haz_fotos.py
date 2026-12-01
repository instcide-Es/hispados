#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/mirador/pruebas/haz_fotos.py CARPETA - las fotos de prueba del
# Mirador (y de imagenes.c), hechas aquí con ImageMagick («convert») y ffmpeg
# (libx265 y libaom) del anfitrión, sin nada de fuera:
#   paisaje.png          el dibujo de partida (640 x 480), y paisaje.ppm
#   foto.jpg             paisaje en JPEG con EXIF hecho a mano: la cámara,
#                        la exposición, la fecha, el GPS y la orientación 6
#                        (la cámara estaba girada: se enseña girada a la derecha)
#   alfa.png             con transparencia (un círculo sobre nada)
#   anim.gif             3 cuadros de 10, 20 y 30 centésimas
#   foto.avif, anim.avif AVIF fija (ImageMagick) y animada (ffmpeg, 4 cuadros)
#   rejilla.heic         HEIC como las de los iPhone: 2 x 2 trozos HEVC de
#                        256 x 256 (libx265) en una rejilla de 480 x 400, con
#                        irot (90 grados al revés de las agujas), colr nclx y
#                        EXIF; nuestro escritor de HEIF (ImageMagick, con
#                        libheif, la lee: así se sabe que el archivo es bueno)
#   sola.heic            HEIC de un solo trozo (320 x 240), sin colr
#   esperadas/           lo que se debe ver, hecho por ImageMagick (.ppm/.pam)
# Sale con 1 si ImageMagick no entiende el contenedor de los HEIC.
import os
import struct
import subprocess
import sys

S = sys.argv[1]
os.makedirs(S, exist_ok=True)
E = os.path.join(S, 'esperadas')
os.makedirs(E, exist_ok=True)


def run(*a):
    subprocess.run(a, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def p(n):
    return os.path.join(S, n)


# ---- el dibujo ----
run('convert', '-size', '640x480', 'gradient:#5B8FD9-#F6D29A',
    '-fill', '#FFE066', '-draw', 'circle 470,140 470,190',
    '-fill', '#3E7D3A', '-draw', 'polygon 0,330 120,250 260,320 400,230 640,330 640,480 0,480',
    '-fill', '#2B5A28', '-draw', 'polygon 0,400 180,330 330,390 520,320 640,380 640,480 0,480',
    '-fill', '#7A4A1E', '-draw', 'rectangle 90,350 104,420',
    '-fill', '#245E2A', '-draw', 'circle 97,335 97,300',
    '-fill', '#1A212B', '-pointsize', '34', '-draw', "text 30,60 'Hispa-64'",
    p('paisaje.png'))
run('convert', p('paisaje.png'), '-depth', '8', p('paisaje.ppm'))


# ---- EXIF hecho a mano (TIFF «II») ----
def exif_tiff(orientacion):
    ent0, entx, entg = [], [], []
    datos = bytearray()

    def asc(s):
        return s.encode('utf-8') + b'\0'

    def rac(*pares):
        return b''.join(struct.pack('<II', a, b) for a, b in pares)
    ent0 += [(0x010F, 2, asc('Hispa')), (0x0110, 2, asc('Cámara de prueba')), (0x0112, 3, struct.pack('<H', orientacion)),
             (0x0132, 2, asc('2026:11:30 10:00:00'))]
    entx += [(0x829A, 5, rac((1, 250))), (0x829D, 5, rac((18, 10))), (0x8827, 3, struct.pack('<H', 200)),
             (0x9003, 2, asc('2026:11:29 18:05:12')), (0x9209, 3, struct.pack('<H', 0)), (0x920A, 5, rac((42, 10))),
             (0xA405, 3, struct.pack('<H', 26)), (0xA434, 2, asc('Objetivo 4,2 mm f/1,8'))]
    entg += [(1, 2, b'N\0'), (2, 5, rac((40, 1), (25, 1), (0, 1))), (3, 2, b'W\0'), (4, 5, rac((3, 1), (42, 1), (1368, 100))),
             (5, 1, b'\0'), (6, 5, rac((657, 1)))]
    cuenta = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8}
    # sitios: cabecera 8, IFD0, IFD de EXIF, IFD del GPS, datos
    n0 = len(ent0) + 2      # + los punteros a EXIF y GPS
    o_ifd0 = 8
    o_exif = o_ifd0 + 2 + 12 * n0 + 4
    o_gps = o_exif + 2 + 12 * len(entx) + 4
    o_dat = o_gps + 2 + 12 * len(entg) + 4

    def ifd(ents, extra=()):
        b = bytearray(struct.pack('<H', len(ents) + len(extra)))
        for etq, tipo, v in sorted(list(ents) + list(extra)):
            n = len(v) // cuenta[tipo]
            if len(v) <= 4:
                b += struct.pack('<HHI', etq, tipo, n) + v.ljust(4, b'\0')
            else:
                b += struct.pack('<HHII', etq, tipo, n, o_dat + len(datos))
                datos.extend(v)
                if len(datos) % 2:
                    datos.append(0)
        b += b'\0\0\0\0'
        return b
    t = bytearray(b'II*\0' + struct.pack('<I', o_ifd0))
    t += ifd(ent0, [(0x8769, 4, struct.pack('<I', o_exif)), (0x8825, 4, struct.pack('<I', o_gps))])
    t += ifd(entx)
    t += ifd(entg)
    t += datos
    return bytes(t)


# ---- foto.jpg: el JPEG con la APP1 de EXIF detrás de SOI ----
run('convert', p('paisaje.png'), '-quality', '92', p('foto_sin.jpg'))
j = open(p('foto_sin.jpg'), 'rb').read()
app1 = b'Exif\0\0' + exif_tiff(6)
open(p('foto.jpg'), 'wb').write(j[:2] + b'\xff\xe1' + struct.pack('>H', len(app1) + 2) + app1 + j[2:])
os.remove(p('foto_sin.jpg'))
run('convert', p('foto.jpg'), '-auto-orient', '-depth', '8', os.path.join(E, 'foto.ppm'))

# ---- alfa.png, anim.gif ----
run('convert', '-size', '320x240', 'xc:none', '-fill', '#C62828C0', '-draw', 'circle 160,120 160,30',
    '-fill', '#1F5FC4', '-draw', 'rectangle 20,20 120,80', p('alfa.png'))
run('convert', p('alfa.png'), '-depth', '8', os.path.join(E, 'alfa.pam'))
run('convert', '-delay', '10', '-size', '160x120', 'xc:#D32F2F', '-delay', '20', 'xc:#388E3C', '-delay', '30', 'xc:#1976D2', '-loop', '0', p('anim.gif'))

# ---- AVIF ----
run('convert', p('paisaje.png'), '-quality', '85', p('foto.avif'))
run('convert', p('foto.avif'), '-depth', '8', os.path.join(E, 'foto_avif.ppm'))
run('ffmpeg', '-hide_banner', '-loglevel', 'error', '-f', 'lavfi', '-i', 'testsrc=size=320x240:rate=5', '-frames:v', '4',
    '-c:v', 'libaom-av1', '-cpu-used', '8', '-y', p('anim.avif'))


# ---- HEIC: el HEVC de cada trozo con libx265, el contenedor aquí ----
def hevc(png, w, h):
    out = png + '.hevc'
    run('ffmpeg', '-hide_banner', '-loglevel', 'error', '-i', png, '-vf', 'scale=%d:%d' % (w, h), '-pix_fmt', 'yuv420p',
        '-c:v', 'libx265', '-x265-params', 'log-level=0:keyint=1:info=0', '-frames:v', '1', '-f', 'hevc', '-y', out)
    d = open(out, 'rb').read()
    os.remove(out)
    nals, i = [], 0
    pos = []
    while True:
        k = d.find(b'\0\0\1', i)
        if k < 0:
            break
        pos.append(k + 3)
        i = k + 3
    for a, b in zip(pos, pos[1:] + [len(d) + 3]):
        n = d[a:b - 3]
        while n.endswith(b'\0'):
            n = n[:-1]
        nals.append(n)
    return nals


def rbsp(n):
    o, ceros = bytearray(), 0
    for b in n:
        if ceros >= 2 and b == 3:
            ceros = 0
            continue
        o.append(b)
        ceros = ceros + 1 if b == 0 else 0
    return bytes(o)


def hvcc(nals):
    ps = {32: [], 33: [], 34: []}
    for n in nals:
        t = (n[0] >> 1) & 0x3F
        if t in ps:
            ps[t].append(n)
    sps = rbsp(ps[33][0])
    ptl = sps[3:15]
    b = bytes([1, ptl[0]]) + ptl[1:5] + ptl[5:11] + bytes([ptl[11]]) + struct.pack('>H', 0xF000) + bytes([0xFC, 0xFD, 0xF8, 0xF8])
    b += struct.pack('>H', 0) + bytes([(1 << 3) | (1 << 2) | 3, 3])
    for t in (32, 33, 34):
        b += bytes([0x80 | t]) + struct.pack('>H', len(ps[t]))
        for n in ps[t]:
            b += struct.pack('>H', len(n)) + n
    datos = b''.join(struct.pack('>I', len(n)) + n for n in nals if ((n[0] >> 1) & 0x3F) not in ps)
    return b, datos


def caja(t, d):
    return struct.pack('>I', 8 + len(d)) + t + d


def llena(t, v, f, d):
    return caja(t, bytes([v]) + f.to_bytes(3, 'big') + d)


def heif(nombre, trozos, ancho, alto, filas, cols, irot=None, nclx=None, exif=None):
    """trozos: [(hvcC, datos, w, h)]; con más de uno, una rejilla (item 1)"""
    items = []          # (id, tipo, datos, oculto)
    rejilla = len(trozos) > 1
    if rejilla:
        items.append((1, b'grid', bytes([0, 0, filas - 1, cols - 1]) + struct.pack('>HH', ancho, alto), 0))
        for k, t in enumerate(trozos):
            items.append((2 + k, b'hvc1', t[1], 1))
    else:
        items.append((1, b'hvc1', trozos[0][1], 0))
    if exif:
        items.append((100, b'Exif', struct.pack('>I', 0) + exif, 1))
    props = []           # (caja)

    def prop(c):
        props.append(c)
        return len(props)
    asoc = {}
    hv = {}
    for k, t in enumerate(trozos):
        if t[0] not in hv:
            hv[t[0]] = prop(caja(b'hvcC', t[0]))
    ispe_t = prop(llena(b'ispe', 0, 0, struct.pack('>II', trozos[0][2], trozos[0][3])))
    ispe_g = prop(llena(b'ispe', 0, 0, struct.pack('>II', ancho, alto))) if rejilla else ispe_t
    pc = prop(caja(b'colr', b'nclx' + struct.pack('>HHH', *nclx[:3]) + bytes([nclx[3] << 7]))) if nclx else None
    pr = prop(caja(b'irot', bytes([irot]))) if irot is not None else None
    principal = [ispe_g] + ([pc] if pc else []) + ([pr | 0x80] if pr else [])
    if rejilla:
        asoc[1] = principal
        for k, t in enumerate(trozos):
            asoc[2 + k] = [hv[t[0]] | 0x80, ispe_t] + ([pc] if pc else [])
    else:
        asoc[1] = [hv[trozos[0][0]] | 0x80] + principal
    ipco = caja(b'ipco', b''.join(props))
    ipma = b''
    for i in sorted(asoc):
        ipma += struct.pack('>HB', i, len(asoc[i])) + bytes(asoc[i])
    ipma = llena(b'ipma', 0, 0, struct.pack('>I', len(asoc)) + ipma)
    iprp = caja(b'iprp', ipco + ipma)
    hdlr = llena(b'hdlr', 0, 0, struct.pack('>I', 0) + b'pict' + b'\0' * 12 + b'\0')
    pitm = llena(b'pitm', 0, 0, struct.pack('>H', 1))
    infe = b''.join(llena(b'infe', 2, oc, struct.pack('>HH', i, 0) + t + b'\0') for i, t, _, oc in items)
    iinf = llena(b'iinf', 0, 0, struct.pack('>H', len(items)) + infe)
    refs = b''
    if rejilla:
        refs += caja(b'dimg', struct.pack('>HH', 1, len(trozos)) + b''.join(struct.pack('>H', 2 + k) for k in range(len(trozos))))
    if exif:
        refs += caja(b'cdsc', struct.pack('>HHH', 100, 1, 1))
    iref = llena(b'iref', 0, 0, refs) if refs else b''

    def iloc(base):
        b = bytes([0x44, 0x00]) + struct.pack('>H', len(items))
        o = base
        for i, t, d, _ in items:
            b += struct.pack('>HHHII', i, 0, 1, o, len(d))
            o += len(d)
        return llena(b'iloc', 0, 0, b)
    ftyp = caja(b'ftyp', b'heic' + struct.pack('>I', 0) + b'mif1heic')
    meta = llena(b'meta', 0, 0, hdlr + pitm + iloc(0) + iinf + iref + iprp)
    base = len(ftyp) + len(meta) + 8
    meta = llena(b'meta', 0, 0, hdlr + pitm + iloc(base) + iinf + iref + iprp)
    mdat = caja(b'mdat', b''.join(d for _, _, d, _ in items))
    open(p(nombre), 'wb').write(ftyp + meta + mdat)


# rejilla.heic: el paisaje a 480 x 400 en 2 x 2 trozos de 256 (lo que sobra, cortado)
run('convert', p('paisaje.png'), '-resize', '480x400!', '-background', '#808080', '-extent', '512x512', p('grande.png'))
trozos = []
for f in range(2):
    for c in range(2):
        run('convert', p('grande.png'), '-crop', '256x256+%d+%d' % (c * 256, f * 256), '+repage', p('t.png'))
        h, d = hvcc(hevc(p('t.png'), 256, 256))
        trozos.append((h, d, 256, 256))
os.remove(p('t.png'))
os.remove(p('grande.png'))
heif('rejilla.heic', trozos, 480, 400, 2, 2, irot=1, nclx=(1, 13, 6, 0), exif=exif_tiff(1))
# sola.heic: un trozo de 320 x 240, sin colr (los colores, los del HEVC)
h, d = hvcc(hevc(p('paisaje.png'), 320, 240))
heif('sola.heic', [(h, d, 320, 240)], 320, 240, 1, 1)
# lo que se debe ver: el dibujo de partida (el HEVC pierde algo: se compara
# con la PSNR), girado como dice irot; y que ImageMagick (con libheif) entiende
# el contenedor: las medidas, ya giradas (el HEVC no lo sabe descodificar si
# falta el «plugin» de libde265 de libheif, que en el anfitrión no está)
run('convert', p('paisaje.png'), '-resize', '480x400!', '-rotate', '-90', '-depth', '8', os.path.join(E, 'rejilla.ppm'))
run('convert', p('paisaje.png'), '-resize', '320x240!', '-depth', '8', os.path.join(E, 'sola.ppm'))
for n, m in (('rejilla', '400x480'), ('sola', '320x240')):
    r = subprocess.run(['identify', '-ping', '-format', '%wx%h', p(n + '.heic')], capture_output=True, text=True)
    if r.stdout.strip() != m:
        print('haz_fotos: MAL: ImageMagick ve %s de %s (no %s)' % (n, r.stdout.strip(), m))
        sys.exit(1)
print('haz_fotos: hechas en', S)
