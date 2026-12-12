#!/usr/bin/env python3
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
"""nucleo32/miniat/prueba/hazexe.py CARPETA

Los programas de prueba de los iconos de Mi equipo (ICONOS-EXE): unos .EXE,
.DLL y .ICO de Windows hechos aquí (no se ejecutan: solo traen su
cabecera PE y sus recursos), con iconos dibujados aquí mismo en todos los
formatos (BMP de 1, 4, 8, 24 y 32 bits, con máscara y con alfa, y PNG),
uno de DOS, uno de Windows 3.x, uno sin icono, y unos cuantos rotos o
hechos a mala idea (desplazamientos fuera del archivo, sumas que darían la
vuelta, un árbol de recursos que se apunta a sí mismo, medidas imposibles,
cortados a la mitad...). Deja en CARPETA/ESPERA.TXT lo que debe salir de
cada uno («NOMBRE estado»: 0 su icono, 1 Windows, 2 DOS, 3 Windows 3.x, 4
nada) y, para los que traen icono, el color del centro del de 32
(«NOMBRE 0 RRGGBB»)."""
import os, struct, sys, zlib

# ---------------------------------------------------------------------------
#  Los dibujos (propios): una función (x, y, lado) -> (r, g, b, a)
# ---------------------------------------------------------------------------
def diana(x, y, n):
    """un círculo rojo con un aro blanco, sobre transparente"""
    cx = cy = (n - 1) / 2
    d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 / (n / 2)
    if d > 0.95: return (0, 0, 0, 0)
    if d > 0.80: return (30, 30, 30, 255)
    if 0.45 < d < 0.6: return (255, 255, 255, 255)
    return (220, 40, 40, 255)

def rombo(x, y, n):
    """un rombo verde con el borde oscuro y una sombra a medias"""
    c = (n - 1) / 2
    d = (abs(x - c) + abs(y - c)) / (n / 2)
    if d > 1.0: return (0, 0, 0, 0)
    if d > 0.85: return (10, 70, 20, 255)
    if x > c and y > c: return (40, 160, 60, 160)       # (alfa a medias)
    return (60, 200, 90, 255)

def cuadros(x, y, n):
    """un tablero azul y amarillo, sin transparencia"""
    k = max(1, n // 4)
    return (30, 60, 200, 255) if (x // k + y // k) % 2 else (250, 210, 40, 255)

def gota(x, y, n):
    """una gota azul claro (para el PNG)"""
    cx, cy = (n - 1) / 2, n * 0.6
    d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5
    if d < n * 0.33 or (y < cy and abs(x - cx) < (y - n * 0.05) * 0.5): return (60, 150, 240, 255)
    return (0, 0, 0, 0)

def pinta(f, n):
    return [[f(x, y, n) for x in range(n)] for y in range(n)]

# ---------------------------------------------------------------------------
#  Las imágenes de un icono
# ---------------------------------------------------------------------------
PALETA16 = [(0, 0, 0), (128, 0, 0), (0, 128, 0), (128, 128, 0), (0, 0, 128), (128, 0, 128), (0, 128, 128), (192, 192, 192),
            (128, 128, 128), (255, 0, 0), (0, 255, 0), (255, 255, 0), (0, 0, 255), (255, 0, 255), (0, 255, 255), (255, 255, 255)]

def cercano(pal, c):
    return min(range(len(pal)), key=lambda i: sum((pal[i][k] - c[k]) ** 2 for k in range(3)))

def bmp_icono(img, bpp):
    """el BITMAPINFOHEADER, la paleta, la imagen (de abajo arriba) y la máscara"""
    n = len(img)
    pal = []
    if bpp == 1: pal = [(30, 30, 30), (220, 40, 40)]
    elif bpp == 4: pal = PALETA16
    elif bpp == 8:
        pal = PALETA16 + [(r * 51, g * 51, b * 51) for r in range(6) for g in range(6) for b in range(6)]
        pal = (pal + [(0, 0, 0)] * 256)[:256]
    cab = struct.pack('<IiiHHIIiiII', 40, n, 2 * n, 1, bpp, 0, 0, 0, 0, len(pal) if bpp <= 8 else 0, 0)
    cab += b''.join(struct.pack('BBBB', b, g, r, 0) for (r, g, b) in pal)
    xs = (n * bpp + 31) // 32 * 4
    ms = (n + 31) // 32 * 4
    datos = b''
    mascara = b''
    for y in range(n - 1, -1, -1):
        fila = bytearray(xs)
        mfila = bytearray(ms)
        for x in range(n):
            r, g, b, a = img[y][x]
            if a < 128 and bpp != 32: mfila[x // 8] |= 0x80 >> (x % 8)
            if bpp == 32 and a == 0: mfila[x // 8] |= 0x80 >> (x % 8)
            if bpp == 32: fila[x * 4:x * 4 + 4] = bytes((b, g, r, a))
            elif bpp == 24: fila[x * 3:x * 3 + 3] = bytes((b, g, r))
            else:
                i = cercano(pal, (r, g, b))
                bit = x * bpp
                fila[bit // 8] |= i << (8 - bpp - bit % 8)
        datos += bytes(fila)
        mascara += bytes(mfila)
    return cab + datos + mascara

def png(img):
    n = len(img)
    crudo = b''.join(b'\0' + bytes(v for p in fila for v in p) for fila in img)
    def trozo(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + trozo(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0))
            + trozo(b'IDAT', zlib.compress(crudo)) + trozo(b'IEND', b''))

def grupo(imagenes):
    """(lado, bpp, datos) -> el GRPICONDIR y los RT_ICON (ids 1, 2...)"""
    g = struct.pack('<HHH', 0, 1, len(imagenes))
    for i, (lado, bpp, d) in enumerate(imagenes):
        g += struct.pack('<BBBBHHIH', lado % 256, lado % 256, 16 if bpp == 4 else (2 if bpp == 1 else 0), 0, 1, bpp, len(d), i + 1)
    return g

def ico(imagenes):
    cab = struct.pack('<HHH', 0, 1, len(imagenes))
    pos = 6 + 16 * len(imagenes)
    dir_ = b''
    datos = b''
    for (lado, bpp, d) in imagenes:
        dir_ += struct.pack('<BBBBHHII', lado % 256, lado % 256, 0, 0, 1, bpp, len(d), pos + len(datos))
        datos += d
    return cab + dir_ + datos

# ---------------------------------------------------------------------------
#  Un PE con su .rsrc
# ---------------------------------------------------------------------------
VA_RSRC = 0x1000

def rsrc(arbol, va=VA_RSRC):
    """{tipo: {nombre: datos}} -> la sección .rsrc (tres niveles; idioma 0x0C0A)"""
    tipos = sorted(arbol)
    # el sitio de cada directorio: raíz, los de los tipos, los de los nombres
    dirs = 16 + 8 * len(tipos)
    pos_tipo = {}
    o = dirs
    for t in tipos:
        pos_tipo[t] = o
        o += 16 + 8 * len(arbol[t])
    pos_nombre = {}
    for t in tipos:
        for nm in sorted(arbol[t]):
            pos_nombre[(t, nm)] = o
            o += 16 + 8
    pos_entrada = {}
    for t in tipos:
        for nm in sorted(arbol[t]):
            pos_entrada[(t, nm)] = o
            o += 16
    pos_dato = {}
    for t in tipos:
        for nm in sorted(arbol[t]):
            o = (o + 3) & ~3
            pos_dato[(t, nm)] = o
            o += len(arbol[t][nm])
    b = bytearray(o)
    struct.pack_into('<IIHHHH', b, 0, 0, 0, 0, 0, 0, len(tipos))
    for i, t in enumerate(tipos):
        struct.pack_into('<II', b, 16 + 8 * i, t, 0x80000000 | pos_tipo[t])
        nms = sorted(arbol[t])
        struct.pack_into('<IIHHHH', b, pos_tipo[t], 0, 0, 0, 0, 0, len(nms))
        for j, nm in enumerate(nms):
            struct.pack_into('<II', b, pos_tipo[t] + 16 + 8 * j, nm, 0x80000000 | pos_nombre[(t, nm)])
            struct.pack_into('<IIHHHH', b, pos_nombre[(t, nm)], 0, 0, 0, 0, 0, 1)
            struct.pack_into('<II', b, pos_nombre[(t, nm)] + 16, 0x0C0A, pos_entrada[(t, nm)])
            struct.pack_into('<IIII', b, pos_entrada[(t, nm)], va + pos_dato[(t, nm)], len(arbol[t][nm]), 0, 0)
            b[pos_dato[(t, nm)]:pos_dato[(t, nm)] + len(arbol[t][nm])] = arbol[t][nm]
    return bytes(b), pos_tipo, pos_nombre, pos_entrada, pos_dato

def pe(arbol=None, pe64=False, dll=False, seccion=None, rsrc_dir=None):
    """un PE de una sección (.rsrc) o de ninguna (sin recursos)"""
    sec = seccion if seccion is not None else (rsrc(arbol)[0] if arbol else b'')
    crudo = (len(sec) + 0x1FF) & ~0x1FF
    mz = bytearray(64)
    mz[0:2] = b'MZ'
    struct.pack_into('<I', mz, 0x3C, 64)
    opt_tam = 240 if pe64 else 224
    coff = struct.pack('<HHIIIHH', 0x8664 if pe64 else 0x14C, 1 if sec else 0, 0, 0, 0, opt_tam, 0x2102 if dll else 0x0102)
    dd = [(0, 0)] * 16
    if sec:
        dd[2] = rsrc_dir if rsrc_dir else (VA_RSRC, len(sec))
    if pe64:
        opt = struct.pack('<HBBIIIIIQIIHHHHHHIIIIHHQQQQII', 0x20B, 1, 0, 0, 0, 0, 0x1000, 0x1000, 0x140000000, 0x1000, 0x200,
                          4, 0, 0, 0, 4, 0, 0, 0x2000, 0x200, 0, 2, 0, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    else:
        opt = struct.pack('<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII', 0x10B, 1, 0, 0, 0, 0, 0x1000, 0x1000, 0x1000, 0x400000, 0x1000, 0x200,
                          4, 0, 0, 0, 4, 0, 0, 0x2000, 0x200, 0, 2, 0, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    opt += b''.join(struct.pack('<II', *d) for d in dd)
    assert len(opt) == opt_tam, (len(opt), opt_tam)
    cab = bytes(mz) + b'PE\0\0' + coff + opt
    if sec:
        cab += struct.pack('<8sIIIIIIHHI', b'.rsrc', len(sec), VA_RSRC, crudo, 0x200, 0, 0, 0, 0, 0x40000040)
    cab = cab.ljust(0x200, b'\0')
    return cab + sec.ljust(crudo, b'\0')

def iconos_pe(imagenes):
    rt_icon = {i + 1: d for i, (_, _, d) in enumerate(imagenes)}
    return {3: rt_icon, 14: {1: grupo(imagenes)}}

def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    espera = []
    def escribe(nombre, datos, estado, centro=None):
        with open(os.path.join(out, nombre), 'wb') as f:
            f.write(datos)
        espera.append('%s %d%s' % (nombre, estado, (' %06X' % centro) if centro is not None else ''))

    d16, d32, d48 = pinta(diana, 16), pinta(diana, 32), pinta(diana, 48)
    r16, r32 = pinta(rombo, 16), pinta(rombo, 32)
    c32 = pinta(cuadros, 32)
    g256, g32 = pinta(gota, 256), pinta(gota, 32)
    # ---- los buenos ----
    # 4 bits a 16, 8 bits a 32 y 32 bits (alfa) a 48: de 32 elige el de 32
    escribe('DIANA.EXE', pe(iconos_pe([(16, 4, bmp_icono(d16, 4)), (48, 32, bmp_icono(d48, 32)), (32, 8, bmp_icono(d32, 8))])), 0, 0xDC2828)
    # 32 bits con alfa a medias, 16 y 32
    escribe('ROMBO.EXE', pe(iconos_pe([(32, 32, bmp_icono(r32, 32)), (16, 32, bmp_icono(r16, 32))])), 0, 0x28A03C)
    # 24 bits (con su máscara) y 1 bit
    escribe('TABLERO.EXE', pe(iconos_pe([(32, 24, bmp_icono(c32, 24)), (16, 1, bmp_icono(d16, 1))])), 0, 0xFAD228)
    # 1 bit solo (de 32)
    escribe('UNBIT.EXE', pe(iconos_pe([(32, 1, bmp_icono(d32, 1))])), 0, 0xDC2828)
    # PNG de 256 (el de Vista) y uno de 32 de 32 bits
    escribe('GOTA.EXE', pe(iconos_pe([(256, 32, png(g256)), (32, 32, bmp_icono(g32, 32))])), 0, 0x3C96F0)
    # solo el PNG de 256 (se reduce a 32 y a 16)
    escribe('GOTAPNG.EXE', pe(iconos_pe([(256, 32, png(g256))])), 0, 0x3C96F0)
    # PE32+ (64 bits)
    escribe('DIANA64.EXE', pe(iconos_pe([(32, 32, bmp_icono(d32, 32))]), pe64=True), 0, 0xDC2828)
    # una DLL con icono y un salvapantallas
    escribe('PIEZA.DLL', pe(iconos_pe([(32, 32, bmp_icono(r32, 32))]), dll=True), 0, 0x28A03C)
    escribe('CUADROS.SCR', pe(iconos_pe([(32, 24, bmp_icono(c32, 24))])), 0, 0xFAD228)
    # un .ICO con tres
    escribe('DIANA.ICO', ico([(16, 32, bmp_icono(d16, 32)), (32, 32, bmp_icono(d32, 32)), (48, 8, bmp_icono(d48, 8))]), 0, 0xDC2828)
    escribe('GOTA.ICO', ico([(256, 32, png(g256))]), 0, 0x3C96F0)
    # ---- los que no traen icono ----
    escribe('SINICONO.EXE', pe(None), 1)
    escribe('SOLOVER.EXE', pe({16: {1: b'\0' * 64}}), 1)             # recursos, pero sin iconos
    dos = bytearray(64 + 200)
    dos[0:2] = b'MZ'
    struct.pack_into('<HHHHH', dos, 2, len(dos) % 512, 1, 0, 4, 0)
    dos[64:66] = b'\xB4\x4C'
    escribe('DOSPROG.EXE', bytes(dos), 2)
    escribe('MSDOS.COM', b'\xB4\x09\xBA\x08\x01\xCD\x21\xC3Hola$', 4)  # (un .COM: no hay cabecera; el icono, por la extensión)
    ne = bytearray(0x200)
    ne[0:2] = b'MZ'
    struct.pack_into('<I', ne, 0x3C, 0x80)
    ne[0x80:0x82] = b'NE'
    escribe('WIN16.EXE', bytes(ne), 3)
    # ---- los rotos y los hechos a mala idea ----
    buenos = iconos_pe([(32, 32, bmp_icono(d32, 32)), (16, 32, bmp_icono(d16, 32))])
    sec, pt, pn, pent, pd = rsrc(buenos)
    # el grupo dice 65535 imágenes
    s = bytearray(sec); struct.pack_into('<H', s, pd[(14, 1)] + 4, 0xFFFF)
    escribe('ROTO01.EXE', pe(seccion=bytes(s)), 1)
    # el dato de RT_ICON con la RVA casi al final de los 32 bits (sumas que dan la vuelta)
    s = bytearray(sec); struct.pack_into('<II', s, pent[(3, 1)], 0xFFFFFFF0, 0x100)
    struct.pack_into('<II', s, pent[(3, 2)], 0xFFFFFFF0, 0x100)
    escribe('ROTO02.EXE', pe(seccion=bytes(s)), 1)
    # el directorio del tipo apunta a sí mismo (un ciclo) y a la raíz
    s = bytearray(sec); struct.pack_into('<I', s, pt[14] + 16 + 4, 0x80000000 | pt[14])
    struct.pack_into('<I', s, pt[3] + 16 + 4, 0x80000000)
    escribe('ROTO03.EXE', pe(seccion=bytes(s)), 1)
    # el BMP con medidas imposibles (ancho 100000, alto negativo)
    s = bytearray(sec); struct.pack_into('<ii', s, pd[(3, 1)] + 4, 100000, -64)
    struct.pack_into('<ii', s, pd[(3, 2)] + 4, 16, -32)
    escribe('ROTO04.EXE', pe(seccion=bytes(s)), 1)
    # e_lfanew casi al final de los 32 bits
    b = bytearray(pe(buenos)); struct.pack_into('<I', b, 0x3C, 0xFFFFFFFC)
    escribe('ROTO05.EXE', bytes(b), 2)
    # cortado a la mitad del icono
    b = pe(buenos)
    escribe('ROTO06.EXE', b[:0x200 + pd[(3, 1)] + 200], 1)
    # un PNG que dice 65535 x 65535
    pg = bytearray(png(g32)); struct.pack_into('>II', pg, 16, 65535, 65535)
    escribe('ROTO07.EXE', pe(iconos_pe([(0, 32, bytes(pg))])), 1)
    # el directorio de recursos fuera de la sección y del archivo
    escribe('ROTO08.EXE', pe(buenos, rsrc_dir=(0x7FFFFFF0, 0x7FFFFFFF)), 1)
    # la sección .rsrc dice que su dato crudo empieza más allá del archivo
    b = bytearray(pe(buenos)); struct.pack_into('<I', b, 64 + 4 + 20 + 224 + 20, 0xFFFFFE00)
    escribe('ROTO09.EXE', bytes(b), 1)
    # paleta de 8 bits que dice 4000 colores; un BMP de 4 bits con los índices fuera de la paleta (2 colores)
    sec8, pt8, pn8, pe8, pd8 = rsrc(iconos_pe([(32, 8, bmp_icono(d32, 8)), (16, 4, bmp_icono(d16, 4))]))
    s = bytearray(sec8); struct.pack_into('<I', s, pd8[(3, 1)] + 32, 4000)
    struct.pack_into('<I', s, pd8[(3, 2)] + 32, 2)
    escribe('ROTO10.EXE', pe(seccion=bytes(s)), 0)   # (el de 8 bits no vale: el de 4, agrandado)
    # 200 secciones y una cabecera opcional de 65535
    b = bytearray(pe(buenos)); struct.pack_into('<H', b, 64 + 4 + 2, 200); struct.pack_into('<H', b, 64 + 4 + 16, 0xFFFF)
    escribe('ROTO11.EXE', bytes(b), 1)
    # un .ICO con el desplazamiento y el tamaño que dan la vuelta, y otro con 0 imágenes
    ic = bytearray(ico([(32, 32, bmp_icono(d32, 32))])); struct.pack_into('<II', ic, 6 + 8, 0x20, 0xFFFFFFF0)
    escribe('ROTO12.ICO', bytes(ic), 4)
    escribe('ROTO13.ICO', struct.pack('<HHH', 0, 1, 0), 4)
    # un .EXE vacío y uno que solo dice MZ
    escribe('VACIO.EXE', b'', 4)
    escribe('SOLOMZ.EXE', b'MZ', 2)
    with open(os.path.join(out, 'ESPERA.TXT'), 'w') as f:
        f.write('\n'.join(espera) + '\n')

main()
